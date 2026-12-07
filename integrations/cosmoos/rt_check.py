#!/usr/bin/env python3
"""
rt_check.py -- the hosted runtime still compiles for CosmoOS (ADR 0330 §2.4).

Compiles every runtime/hosted/ file a CosmoOS program can use (core, hosted, io, thread, async) with a CosmoOS
checkout's own USER_CFLAGS (debug: -Werror and its warning set) and -DCEE_COSMOOS, for x86-64 and AArch64, and fails
on any error. The checkout is only read: its Make is asked for the flags, nothing is built in it.

Usage:
    python3 integrations/cosmoos/rt_check.py --cosmoos ~/dev/CosmoOS [--arch x86_64] [--arch aarch64]
Prints one line per file and architecture, then "rt_check: PASS" or "rt_check: FAIL".
"""
import argparse
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

CEESAFE_ROOT = Path(__file__).resolve().parents[2]
FILES = ["ceesafe_rt_core", "ceesafe_rt_hosted", "ceesafe_rt_io", "ceesafe_rt_thread", "ceesafe_rt_async"]


def cosmo_flags(root, arch, out):
    """CosmoOS's USER_CFLAGS for `arch`'s debug build, from its own Make (never copied by hand)."""
    result = subprocess.run(
        ["gmake", "-s", "--no-print-directory", "-C", str(root), f"ARCH={arch}", "BUILD=debug", f"OUT={out}",
         "--eval", 'rt-check-print-%: ; @printf "%s\\n" "$($*)"', "rt-check-print-USER_CFLAGS"],
        check=True, capture_output=True, text=True)
    return shlex.split(result.stdout.strip())


def source(name):
    for part in ("hosted", "core"):
        path = CEESAFE_ROOT / "runtime" / part / f"{name}.c"
        if path.exists():
            return path
    raise SystemExit(f"rt_check: no runtime source {name}.c")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--cosmoos", required=True, type=Path, help="a CosmoOS checkout (read only)")
    parser.add_argument("--arch", action="append", choices=["x86_64", "aarch64"])
    args = parser.parse_args()
    root = args.cosmoos.expanduser().resolve()
    failed = False
    with tempfile.TemporaryDirectory(prefix="rt_check-") as work:
        for arch in args.arch or ["x86_64", "aarch64"]:
            cflags = cosmo_flags(root, arch, Path(work) / arch)
            for name in FILES:
                result = subprocess.run(
                    ["clang", *cflags, "-DCEE_COSMOOS", "-I", CEESAFE_ROOT / "runtime" / "include",
                     "-I", CEESAFE_ROOT / "runtime" / "hosted", "-fsyntax-only", source(name)],
                    capture_output=True, text=True)
                errors = [line for line in result.stderr.splitlines() if "error:" in line]
                print(f"rt_check: {arch} {name}: {'ok' if result.returncode == 0 else f'{len(errors)} error(s)'}")
                for line in errors[:10]:
                    print(f"  {line}")
                failed |= result.returncode != 0
    print(f"rt_check: {'FAIL' if failed else 'PASS'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

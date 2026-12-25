#!/usr/bin/env python3
"""File calls with noSymbolicLinks on a Linux without openat2 (ADR 0299 §2.4).

A kernel before 5.6 has no openat2, and the runtime then walks the path one name at a time. This runs the corpus's
adr0299-file-system-operations.cee twice: as the system is, and with a seccomp filter that gives openat2 ENOSYS, as
such a kernel does. Both must print what the file's annotations say. The filter is tried first, so a run in which
openat2 still works is a problem, not a pass. Linux on x86-64 and arm64 only; elsewhere it does nothing.

usage: python3 tools/no_links_check.py --ceesafec CEESAFEC
"""
import argparse
import ctypes
import errno
import os
import platform
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEST = os.path.join(ROOT, "tests/reference/tests/corpus/run-pass/adr0299-file-system-operations.cee")
OPENAT2 = 437  # the same number on every architecture


def without_openat2():
    """In the child, before the program starts: openat2 gives ENOSYS from here on."""
    libc = ctypes.CDLL(None, use_errno=True)
    code = [
        (0x20, 0, 0, 0),  # load the system call's number
        (0x15, 0, 1, OPENAT2),  # not openat2: skip one
        (0x06, 0, 0, 0x00050000 | errno.ENOSYS),  # SECCOMP_RET_ERRNO
        (0x06, 0, 0, 0x7FFF0000),  # SECCOMP_RET_ALLOW
    ]
    filters = ctypes.create_string_buffer(b"".join(struct.pack("HBBI", *c) for c in code))
    program = ctypes.create_string_buffer(struct.pack("HxxxxxxP", len(code), ctypes.addressof(filters)))
    if libc.prctl(38, 1, 0, 0, 0) != 0 or libc.prctl(22, 2, program, 0, 0) != 0:  # NO_NEW_PRIVS, SECCOMP
        os._exit(97)
    if libc.syscall(OPENAT2, -100, b"/", None, 0) != -1 or ctypes.get_errno() != errno.ENOSYS:
        os._exit(98)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ceesafec", required=True)
    args = parser.parse_args()
    if platform.system() != "Linux" or platform.machine() not in ("x86_64", "aarch64"):
        print("no_links_check: not Linux on x86-64 or arm64, nothing to check")
        return 0
    mark = "// expect-stdout: "
    with open(TEST) as f:
        expected = "".join(line[len(mark):] for line in f if line.startswith(mark))
    problems = 0
    with tempfile.TemporaryDirectory() as work:
        program = os.path.join(work, "program")
        subprocess.run([os.path.abspath(args.ceesafec), "build", "-o", program, TEST], check=True)
        for name, before in (("as it is", None), ("without openat2", without_openat2)):
            run = subprocess.run([program], preexec_fn=before, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 universal_newlines=True, env=dict(os.environ, TMPDIR=work))
            if run.returncode != 0 or run.stdout != expected:
                problems += 1
                print(f"{name}: exit code {run.returncode}, printed\n{run.stdout}")
    print(f"no_links_check: 2 runs, {problems} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

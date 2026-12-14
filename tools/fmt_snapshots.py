#!/usr/bin/env python3
"""Formatter snapshots (formatting.md): each tests/formatting/NAME.cee, formatted with `ceesafec fmt --stdout`, must
equal the reviewed NAME.formatted.cee, and that snapshot must format to itself (a fixed point).

And the formatter's time: a generated file of 3200 structs (35,200 lines), each with one line that must be wrapped,
formats within SCALE_SECONDS, and its result is a fixed point (formatting.md §3.4). It took cubic time once
(cee-whatsapp's F3: 800 structs took 120 s, 52,000 lines did not finish in ten minutes); now well under a second.

usage: python3 tools/fmt_snapshots.py --compiler out/ceesafec
"""

import argparse
import glob
import os
import subprocess
import sys
import tempfile
import time

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))


def fmt(compiler, path):
    p = subprocess.run([compiler, "fmt", "--stdout", path], capture_output=True)
    return p.returncode, p.stdout, p.stderr.decode("utf-8", "replace")


SCALE_STRUCTS = 3200
SCALE_SECONDS = 60


def scale_text():
    parts = []
    for i in range(SCALE_STRUCTS):
        parts.append(f"""struct S{i} {{
    a: u32?;
    b: u32?;

    fn create() -> S{i} => S{i} {{ a: null, b: null }};

    fn longSignatureThatNeedsWrapping(borrow this, first: u32, second: u32, third: u32, fourth: u32) -> Result<u32, u32> => Ok(first);

    fn sum(borrow this) -> u32 => (this.a ?? 0) + (this.b ?? {i});
}}

""")
    return "".join(parts) + "fn main() {}\n"


def scale(compiler, problems):
    """The generated file formats in time, to a fixed point."""
    with tempfile.TemporaryDirectory(prefix="ceesafe-fmt-scale-") as work:
        source = os.path.join(work, "scale.cee")
        with open(source, "w", encoding="utf-8", newline="\n") as f:
            f.write(scale_text())
        started = time.monotonic()
        try:
            p = subprocess.run([compiler, "fmt", "--stdout", source], capture_output=True, timeout=SCALE_SECONDS)
        except subprocess.TimeoutExpired:
            problems.append(f"scale: {SCALE_STRUCTS} structs did not format within {SCALE_SECONDS} s")
            return f"over {SCALE_SECONDS} s"
        took = time.monotonic() - started
        if p.returncode != 0:
            problems.append(f"scale: status {p.returncode} {p.stderr.decode('utf-8', 'replace')[:300]}")
            return f"{took:.1f} s"
        formatted = os.path.join(work, "formatted.cee")
        with open(formatted, "wb") as f:
            f.write(p.stdout)
        status, again, err = fmt(compiler, formatted)
        if status != 0 or again != p.stdout:
            problems.append(f"scale: the result is not a fixed point (status {status}) {err[:300]}")
        return f"{took:.1f} s"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    problems = []
    inputs = sorted(p for p in glob.glob(os.path.join(ROOT, "tests", "formatting", "*.cee"))
                    if not p.endswith(".formatted.cee"))
    for source in inputs:
        name = os.path.relpath(source, ROOT)
        snapshot = source[:-len(".cee")] + ".formatted.cee"
        with open(snapshot, "rb") as f:
            expected = f.read()
        status, out, err = fmt(compiler, source)
        if status != 0 or out != expected:
            problems.append(f"{name}: differs from its .formatted.cee (status {status}) {err[:300]}")
        status, out, err = fmt(compiler, snapshot)
        if status != 0 or out != expected:
            problems.append(f"{name}: its .formatted.cee is not a fixed point (status {status}) {err[:300]}")
    took = scale(compiler, problems)
    print(f"fmt_snapshots: {len(inputs)} files, and {SCALE_STRUCTS} generated structs in {took}; "
          f"{len(problems)} problems")
    for problem in problems:
        print("  FAIL " + problem)
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()

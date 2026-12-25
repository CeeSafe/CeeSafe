#!/usr/bin/env python3
"""Does the time of `ceesafec check` grow in proportion to a program's size (ADR 0444 §2.1)?

usage: python3 tools/check_scaling.py --compiler out/ceesafec [--verbose]

Each shape is a program of a kind whose check once took quadratic time: the compiler searched a list of the whole
program for each of its calls, impls, functions or names. It is generated at a size and at four times that, and both are
checked. The CPU time of an empty program's check is taken off, and the larger may then take at most LIMIT times the
smaller: 4 is proportional, 16 quadratic. CPU time and the least of the runs, since other work shares the computer; a
shape over the limit is measured again before it fails."""

import argparse
import os
import subprocess
import sys
import tempfile

LIMIT = 6.0
RUNS = 2
TIMES = 4


def bounded_calls(n):
    """Many calls through a bound, and as many method calls, each of which asks whether a bound named it."""
    out = ["interface Shape {\n    fn area(borrow this) -> i64;\n}\n"]
    sums = " + ".join(["s.area() / 7"] * 40)
    pushes = "\n".join(["    v.push(1)!;"] * 40)
    for k in range(n):
        out.append(f"fn g{k}<T: Shape>(s: borrow T) -> i64 => {sums};\n")
        out.append(f"fn f{k}(v: borrow mut Vector<i64>) {{\n{pushes}\n}}\n")
    return "\n".join(out) + "\nfn main() {}\n"


def impls(n):
    """Many types with an impl of one interface, each asked for its method."""
    out = ["interface Shape {\n    fn area(borrow this) -> i64;\n}\n"]
    for k in range(n):
        out.append(f"struct S{k} {{\n    side: i64;\n}}\n\nimpl Shape for S{k} {{\n"
                   f"    fn area(borrow this) -> i64 => this.side;\n}}\n\n"
                   f"fn f{k}(s: borrow S{k}) -> i64 => s.area() - s.area();\n")
    return "\n".join(out) + "\nfn main() {}\n"


def functions(n):
    """One struct with many functions, each calling another by name."""
    out = ["struct Big {\n    x: i64;\n"]
    for k in range(n):
        out.append(f"    fn f{k}(borrow this) -> i64 => if (this.x > {k}) this.f{(k * 7 + 1) % n}() else Big.s{k}();\n\n"
                   f"    fn s{k}() -> i64 => {k};\n")
    return "\n".join(out) + "}\n\nfn main() {}\n"


def imports(n):
    """A package of many files that each import another package and name its items, and the libraries'."""
    files = {"ceesafe.toml": '[package]\nname = "app"\nversion = "0.1.0"\nkind = "executable"\n\n'
                             '[dependencies]\nother = { path = "../other" }\n',
             "src/main.cee": "fn main() {}\n"}
    for k in range(n):
        uses = "\n".join(["    total = total + (seven() as i64) / 3;", "    v.push(total)!;"] * 60)
        files[f"src/f{k}.cee"] = (f"import other;\n\nfn f{k}(v: borrow mut Vector<i64>) {{\n    var total: i64 = 0;\n"
                                  f"{uses}\n    let w = Vector<String>.create();\n}}\n")
    return files


SHAPES = [("calls through bounds", bounded_calls, 1500), ("impls", impls, 8000), ("functions of a struct", functions, 10000),
          ("imports", imports, 1200)]


def cpu(compiler, path):
    """The least user CPU time of a check of a file or package, in seconds; exits if the check fails."""
    folder = path if os.path.isdir(path) else os.path.dirname(path)
    command = [compiler, "check"] + ([] if folder == path else [path])
    best = None
    for _ in range(RUNS):
        child = subprocess.Popen(command, cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        text = child.stdout.read()
        _, status, usage = os.wait4(child.pid, 0)
        child.returncode = os.waitstatus_to_exitcode(status)
        if child.returncode != 0:
            sys.exit(f"check_scaling: {os.path.basename(path)} does not check:\n" + text.decode("utf-8", "replace")[:2000])
        best = usage.ru_utime if best is None else min(best, usage.ru_utime)
    return best


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--verbose", action="store_true")
    options = parser.parse_args()
    compiler = os.path.abspath(options.compiler)
    if not hasattr(os, "wait4"):
        print("check_scaling: skipped: no os.wait4 here")
        return 0
    problems = 0
    worst = 0.0
    with tempfile.TemporaryDirectory(prefix="ceesafe-scaling-") as folder:
        os.environ["CEESAFE_HOME"] = os.path.join(folder, "home")

        def write(path, text):
            path = os.path.join(folder, path)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)
            return path

        def make(stem, program):
            """Writes a program, or a package beside the one it depends on; returns what to check."""
            if isinstance(program, str):
                return write(stem + ".cee", program)
            write("other/ceesafe.toml", '[package]\nname = "other"\nversion = "0.1.0"\nkind = "library"\n')
            write("other/src/lib.cee", "public fn seven() -> i32 => 7;\n")
            for name, text in program.items():
                write(f"{stem}/{name}", text)
            package = os.path.join(folder, stem)
            subprocess.run([compiler, "fetch"], cwd=package, check=True, stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
            return package

        empty = cpu(compiler, make("empty", "fn main() {}\n"))
        for name, shape, size in SHAPES:
            paths = [make(f"{name.replace(' ', '-')}-{times}", shape(size * times)) for times in (1, TIMES)]
            for _ in range(3):
                small, large = [max(cpu(compiler, path) - empty, 0.01) for path in paths]
                ratio = large / small
                if ratio <= LIMIT:
                    break
            worst = max(worst, ratio)
            if options.verbose or ratio > LIMIT:
                print(f"  {'FAIL' if ratio > LIMIT else 'ok'} {name}: {small:.2f} s at {size}, {large:.2f} s at "
                      f"{TIMES * size}: {ratio:.1f} times")
            problems += ratio > LIMIT
    print(f"check_scaling: {len(SHAPES)} shapes, at most {worst:.1f} times the time for {TIMES} times the size; "
          f"{problems} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

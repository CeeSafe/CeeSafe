#!/usr/bin/env python3
"""An executable without the code it does not use (ADR 0360), built and run.

- A program that prints one line is under LIMIT bytes once stripped, whole and with --split, and over it with
  --keep-unused, with -g, and (ELF) with --cflag -Wl,--no-gc-sections.
- A linked C file's constructor runs, though nothing calls it.
- A C function that only dlsym names is gone by default (macOS, where an executable's own functions are found by name
  without -rdynamic), and found with --keep-unused, and by default when it is marked `used`.
- A package's own C file: the function the program calls works, and the one it does not call is gone.

Exit status 2: not checked here (Windows, where the link is as it was).

usage: python3 tools/unused_code_check.py --ceesafec out/ceesafec [--cc CC]
"""
import argparse
import os
import platform
import shutil
import subprocess
import sys
import tempfile

LIMIT = 80_000  # 50 960 on macOS arm64 and 18 776 on Linux x86-64 when ADR 0360 was written; 144 048 and 134 384 before

HELLO = 'fn main() {\n    Console.writeLine("hello");\n}\n'

NAMED_C = """#include <dlfcn.h>
#include <stdint.h>
#include <stddef.h>
static int32_t started = 0;
__attribute__((constructor)) static void at_start(void) { started = 41; }
int32_t only_by_name(void) { return 1; }
__attribute__((used)) int32_t marked_used(void) { return 1; }
int32_t check_started(void) { return started; }
int32_t check_named(void) { return dlsym(RTLD_DEFAULT, "only_by_name") != NULL ? 1 : 0; }
int32_t check_used(void) { return dlsym(RTLD_DEFAULT, "marked_used") != NULL ? 1 : 0; }
"""

NAMED = """extern "C" {
    fn check_started() -> i32;
    fn check_named() -> i32;
    fn check_used() -> i32;
}

/// Safety: the C functions take nothing and return an integer.
fn main() {
    Console.writeLine(unsafe { check_started() });
    Console.writeLine(unsafe { check_named() });
    Console.writeLine(unsafe { check_used() });
}
"""

PACKAGE_C = """#include <stdint.h>
int32_t package_called(void);
int32_t package_not_called(void);
int32_t package_called(void) { return 7; }
int32_t package_not_called(void) { return 8; }
"""

PACKAGE = """extern "C" {
    fn package_called() -> i32;
}

/// Safety: the C functions take nothing and return an integer.
fn main() {
    Console.writeLine(unsafe { package_called() });
}
"""


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ceesafec", required=True)
    parser.add_argument("--cc", default=None)
    args = parser.parse_args()
    if platform.system() == "Windows":
        print("unused_code_check: not checked on Windows (ADR 0360 §2.5)")
        return 2
    ceesafec = os.path.abspath(os.path.expanduser(args.ceesafec))
    mac = platform.system() == "Darwin"
    problems = []
    checks = 0

    def build(work, name, inputs, *options):
        out = os.path.join(work, name)
        cc = ["--cc", args.cc] if args.cc else []
        done = subprocess.run([ceesafec, "build"] + cc + list(options) + inputs + ["-o", out], cwd=work,
                              capture_output=True, text=True)
        if done.returncode != 0:
            problems.append(f"{name} {' '.join(options)}: does not build: {(done.stdout + done.stderr)[:600]}")
            return None
        return out

    def said(exe):
        return subprocess.run([exe], capture_output=True, text=True).stdout.split()

    def expect(what, ok, detail=""):
        nonlocal checks
        checks += 1
        if not ok:
            problems.append(f"{what}: {detail}")

    with tempfile.TemporaryDirectory(prefix="ceesafe-unused-") as work:
        def write(name, text):
            path = os.path.join(work, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)

        write("hello.cee", HELLO)
        cases = [((), True), (("--split",), True), (("--keep-unused",), False), (("--split", "--keep-unused"), False),
                 (("-g",), False)]
        if not mac:
            cases.append((("--cflag", "-Wl,--no-gc-sections"), False))
        for options, small in cases:
            exe = build(work, "hello", ["hello.cee"], *options)
            if exe is None:
                continue
            expect(f"hello {options} runs", said(exe) == ["hello"], said(exe))
            stripped = exe + ".stripped"
            shutil.copyfile(exe, stripped)
            subprocess.run(["strip", stripped], check=True, capture_output=True)
            size = os.path.getsize(stripped)
            expect(f"hello {options}", (size < LIMIT) == small, f"{size} bytes stripped; the limit is {LIMIT}")

        write("named.c", NAMED_C)
        write("named.cee", NAMED)
        for options, named in (((), False), (("--keep-unused",), True)):
            exe = build(work, "named", ["named.cee", "named.c"], *options)
            if exe is None:
                continue
            out = said(exe)
            expect(f"a constructor {options}", out[:1] == ["41"], out)
            if mac:
                expect(f"dlsym {options}", out[1:2] == ["1" if named else "0"], out)
                expect(f"dlsym of a used function {options}", out[2:3] == ["1"], out)

        write("pkg/ceesafe.toml", '[package]\nname = "pkg"\nversion = "0.1.0"\nkind = "executable"\n'
                                  'c = ["c/part.c"]\n')
        write("pkg/src/main.cee", PACKAGE)
        write("pkg/c/part.c", PACKAGE_C)
        for options, there in (((), False), (("--keep-unused",), True)):
            done = subprocess.run([ceesafec, "build"] + (["--cc", args.cc] if args.cc else []) + list(options),
                                  cwd=os.path.join(work, "pkg"), capture_output=True, text=True)
            exe = os.path.join(work, "pkg", "out", "pkg")
            if done.returncode != 0 or not os.path.exists(exe):
                problems.append(f"the package {options}: does not build: {(done.stdout + done.stderr)[:600]}")
                continue
            expect(f"the package {options} runs", said(exe) == ["7"], said(exe))
            names = subprocess.run(["nm", exe], capture_output=True, text=True).stdout
            expect(f"a package's unused C function {options}", ("package_not_called" in names) == there,
                   "kept" if not there else "gone")

    for p in problems:
        print("FAIL " + p)
    print(f"unused_code_check: {checks} checks, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

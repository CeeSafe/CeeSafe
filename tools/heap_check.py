#!/usr/bin/env python3
"""ADR 0307: on Linux with glibc, a program's heap keeps a few MiB it has freed, so a large block freed and allocated
again is not given back to the kernel and faulted in each time.

A program allocates four 64 KiB vectors, fills them, frees them, 3000 times. Its page faults (the children's
`ru_minflt`) are counted:

1. as built, under glibc's defaults otherwise: fewer than 2000 (measured about 120; glibc's own thresholds give
   about 48 000);
2. with CEESAFE_MALLOC_DEFAULTS=1: glibc's defaults, more than 10 000;
3. with MALLOC_TRIM_THRESHOLD_=131072 in the environment, and with GLIBC_TUNABLES=glibc.malloc.trim_threshold=131072:
   the environment's choice is kept, more than 10 000.

Elsewhere (not glibc) it says so and passes: the runtime does nothing there.

usage: python3 tools/heap_check.py --compiler out/ceesafec
"""

import argparse
import os
import platform
import resource
import subprocess
import sys
import tempfile

PROGRAM = """
fn main() {
    var round: usize = 0;
    var total: u64 = 0;
    while (round < 3000) {
        var blocks = Vector<Vector<u8>>.create();
        for (i in 0usize..4) {
            var v = Vector<u8>.create();
            match (v.resize(65536, truncate<u8>(round + i))) {
                Ok() => {}
                Err(_) => { return; }
            }
            total += v[100] as u64;
            match (blocks.push(v)) {
                Ok() => {}
                Err(_) => { return; }
            }
        }
        round += 1;
    }
    Console.writeLine(total);
}
"""

ALLOCATOR_VARIABLES = ("MALLOC_MMAP_THRESHOLD_", "MALLOC_TRIM_THRESHOLD_", "MALLOC_TOP_PAD_", "MALLOC_MMAP_MAX_",
                       "GLIBC_TUNABLES", "CEESAFE_MALLOC_DEFAULTS")


def faults(binary, extra):
    env = {k: v for k, v in os.environ.items() if k not in ALLOCATOR_VARIABLES}
    env.update(extra)
    before = resource.getrusage(resource.RUSAGE_CHILDREN).ru_minflt
    p = subprocess.run([binary], env=env, capture_output=True, text=True)
    if p.returncode != 0:
        raise SystemExit(f"heap_check: the program failed ({p.returncode}): {p.stderr.strip()}")
    return resource.getrusage(resource.RUSAGE_CHILDREN).ru_minflt - before


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compiler", required=True)
    args = ap.parse_args()
    if platform.system() != "Linux" or not platform.libc_ver()[0].startswith("glibc"):
        print("heap_check: not glibc, nothing to check (ADR 0307 changes nothing here)")
        return 0
    with tempfile.TemporaryDirectory(prefix="ceesafe-heap-") as work:
        source = os.path.join(work, "heap.cee")
        binary = os.path.join(work, "heap")
        with open(source, "w") as f:
            f.write(PROGRAM)
        p = subprocess.run([args.compiler, "build", source, "-o", binary], capture_output=True, text=True)
        if p.returncode != 0:
            raise SystemExit(f"heap_check: build failed:\n{p.stdout}{p.stderr}")
        cases = [
            ("tuned", {}, lambda n: n < 2000),
            ("CEESAFE_MALLOC_DEFAULTS=1", {"CEESAFE_MALLOC_DEFAULTS": "1"}, lambda n: n > 10000),
            ("MALLOC_TRIM_THRESHOLD_ kept", {"MALLOC_TRIM_THRESHOLD_": "131072"}, lambda n: n > 10000),
            ("GLIBC_TUNABLES kept", {"GLIBC_TUNABLES": "glibc.malloc.trim_threshold=131072"}, lambda n: n > 10000),
        ]
        failed = 0
        for name, extra, ok in cases:
            n = faults(binary, extra)
            good = ok(n)
            failed += 0 if good else 1
            print(f"heap_check: {name}: {n} faults {'ok' if good else 'FAIL'}")
        print(f"heap_check: {len(cases) - failed} of {len(cases)} cases ok")
        return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

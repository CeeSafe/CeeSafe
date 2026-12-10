#!/usr/bin/env python3
"""Checks of lib/std's Montgomery on the runtime's kernels (ADR 0340) that the corpus cannot make: the corpus runs each
program in the interpreter too, where 128-limb products take long, so it has ten sizes only.

Parity. A program holds lib/std's Montgomery and a copy of its own code (`montgomeryMultiply`, which runs where the
runtime answers 0). For every modulus length from 1 to 128 limbs, three moduli each (random, all-ones limbs, and
sparse: only the top and bottom bits), with a random `a` below R and a random `b` below m, and b = m - 1 for the third:
- `Montgomery.multiply(a, b)`, `Montgomery.square(b)` and the copy's a·b and b² give the same limbs;
- each equals a·b·R⁻¹ mod m (b²·R⁻¹ mod m) from Python's integers.
The program prints a digest of each result, and this script computes the same digests with Python's integers.

It is built and run compiled only:
- for this machine: MULX and ADX on x86-64 where the CPU has them, the column kernel on AArch64, else lib/std's own
  code (then the parity compares that code with its copy);
- on macOS on Apple silicon, for x86-64 too (`--cflag -arch --cflag x86_64`), run by Rosetta, which reports no BMI2
  and ADX: lib/std's own code. hanan or CI's Linux job runs the ADX kernel.

usage: python3 tools/montgomery_check.py --compiler out/ceesafec
"""

import argparse
import os
import platform
import subprocess
import sys
import tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
M64 = (1 << 64) - 1
SEED = 88172645463325252
MOST = 128


def copy_of_code():
    """lib/std's own multiplication, renamed so that it is the program's."""
    with open(os.path.join(ROOT, "lib", "std", "montgomery.cee"), encoding="utf-8") as f:
        text = f.read()
    start = text.index("/// a·b·R⁻¹ mod m into `out` (CIOS)")
    return text[start:].replace("fn montgomeryMultiply(", "fn copyMultiply(")


MAIN = r'''
struct Xorshift {
    s: u64;

    fn next(borrow mut this) -> u64 {
        this.s = this.s ^ (this.s << 13);
        this.s = this.s ^ (this.s >> 7);
        this.s = this.s ^ (this.s << 17);
        return this.s;
    }
}

fn digest(x: Slice<u64>) -> u64 {
    var d: u64 = 0;
    for (j in 0..x.length) {
        d = d.wrappingAdd(x[j].wrappingMul(j as u64 + 1));
    }
    return d;
}

fn same(x: Slice<u64>, y: Slice<u64>) -> bool {
    var differ: u64 = 0;
    for (j in 0..x.length) {
        differ = differ | (x[j] ^ y[j]);
    }
    return differ == 0;
}

fn main() {
    var r = Xorshift { s: SEED };
    var cases: u64 = 0;
    var differences: u64 = 0;
    for (n in 1..MOST + 1) {
        for (kind in 0..3usize) {
            var m = Vector<u64>.create();
            var a = Vector<u64>.create();
            var b = Vector<u64>.create();
            var out = Vector<u64>.create();
            var copy = Vector<u64>.create();
            for (j in 0..n) {
                let x = r.next();
                m.push(if (kind == 0) x else (if (kind == 1) 0xFFFFFFFFFFFFFFFF else 0))!;
                a.push(r.next())!;
                b.push(r.next())!;
                out.push(0)!;
                copy.push(0)!;
            }
            m[n - 1] = m[n - 1] | 0x8000000000000000;
            m[0] = m[0] | 1;
            b[n - 1] = b[n - 1] >> 1;
            if (kind == 2) {
                for (j in 0..n) {
                    b[j] = m[j];
                }
                b[0] = b[0] - 1;
            }
            let m0 = Montgomery.factor(m[0]);
            Montgomery.multiply(mut out[..], a[..], b[..], m[..], m0);
            copyMultiply(mut copy[..], a[..], b[..], m[..], m0);
            if (!same(out[..], copy[..])) { differences += 1; }
            Console.write("multiply ");
            Console.write(n);
            Console.write(" ");
            Console.writeLine(digest(out[..]));
            Montgomery.square(mut out[..], b[..], m[..], m0);
            copyMultiply(mut copy[..], b[..], b[..], m[..], m0);
            if (!same(out[..], copy[..])) { differences += 1; }
            Console.write("square ");
            Console.write(n);
            Console.write(" ");
            Console.writeLine(digest(out[..]));
            cases += 2;
        }
    }
    Console.write(cases);
    Console.write(" cases, ");
    Console.write(differences);
    Console.writeLine(" differences from lib/std's own code");
}
'''


def program():
    return copy_of_code() + MAIN.replace("SEED", str(SEED)).replace("MOST", f"{MOST}usize")


def expected():
    s = SEED

    def nxt():
        nonlocal s
        s ^= (s << 13) & M64
        s ^= s >> 7
        s ^= (s << 17) & M64
        return s

    def num(limbs):
        return sum(x << (64 * i) for i, x in enumerate(limbs))

    def digest(v, n):
        return sum(((v >> (64 * j)) & M64) * (j + 1) for j in range(n)) & M64

    lines = []
    for n in range(1, MOST + 1):
        for kind in range(3):
            m, a, b = [], [], []
            for _ in range(n):
                x = nxt()
                m.append(x if kind == 0 else (M64 if kind == 1 else 0))
                a.append(nxt())
                b.append(nxt())
            m[n - 1] |= 1 << 63
            m[0] |= 1
            b[n - 1] >>= 1
            M, A, B = num(m), num(a), num(b)
            if kind == 2:
                B = M - 1
            inverse = pow(1 << (64 * n), -1, M)
            lines.append(f"multiply {n} {digest(A * B * inverse % M, n)}")
            lines.append(f"square {n} {digest(B * B * inverse % M, n)}")
    lines.append(f"{2 * 3 * MOST} cases, 0 differences from lib/std's own code")
    return lines


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True)
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    targets = [("native", [])]
    if sys.platform == "darwin" and platform.machine() == "arm64":
        targets.append(("x86-64", ["--cflag", "-arch", "--cflag", "x86_64"]))
    lines = expected()
    problems = 0
    summary = []
    with tempfile.TemporaryDirectory(prefix="ceesafe-montgomery-") as work:
        source = os.path.join(work, "montgomery_parity.cee")
        with open(source, "w", encoding="utf-8", newline="\n") as f:
            f.write(program())
        for name, flags in targets:
            exe = os.path.join(work, f"parity-{name}")
            built = subprocess.run([compiler, "build", source, "-o", exe] + flags, capture_output=True, text=True)
            if built.returncode != 0:
                problems += 1
                print(f"montgomery_check: {name}: the build failed:\n{built.stdout}{built.stderr}")
                continue
            ran = subprocess.run([exe], capture_output=True, text=True, timeout=600)
            printed = ran.stdout.splitlines()
            if ran.returncode != 0 or printed != lines:
                problems += 1
                wrong = [k for k in range(max(len(printed), len(lines)))
                         if k >= len(printed) or k >= len(lines) or printed[k] != lines[k]]
                k = wrong[0] if wrong else 0
                print(f"montgomery_check: {name}: exit status {ran.returncode}, {len(wrong)} of {len(lines)} lines "
                      f"differ; the first, line {k + 1}:\n"
                      f"  expected: {lines[k] if k < len(lines) else '(nothing)'}\n"
                      f"  printed:  {printed[k] if k < len(printed) else '(nothing)'}\n{ran.stderr}")
                continue
            summary.append(f"{name}: {printed[-1]}")
    print("montgomery_check: " + "; ".join(summary) + f"; {problems} problems" if summary else
          f"montgomery_check: {problems} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

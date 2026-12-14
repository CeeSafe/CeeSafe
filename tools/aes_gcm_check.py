#!/usr/bin/env python3
"""Checks of lib/std's Aes256Gcm and Aes128Gcm (ADRs 0135 and 0305), and of Aes128 and Aes256 (ADRs 0329, 0341 and 0354), that the
corpus cannot make: the corpus runs each program in the interpreter too, where lib/std's bit-sliced AES takes seconds
for a kilobyte, so its programs are short.

1. The long list. The same program (tools/oracles/gen_aes_gcm_cases.py's `program`) is built with the long list: the
   four test cases of the GCM specification for the key size (13 to 16 for AES-256, 1 to 4 for AES-128), and
   associated data of 0 to 257 bytes with texts of every length around one, four and eight blocks, then of 4 KiB and
   64 KiB and a byte either side. Each case is sealed, opened and tampered with, and what it prints is compared with
   the oracle's lines (tools/oracles/aes_gcm_model.py, itself checked against `cryptography`, which is OpenSSL).
2. Parity. A program holds both ciphers and a copy of lib/std's ciphers.cee whose probe answers 0, so that the copy
   runs lib/std's own constant-time code: for random keys, nonces, associated data and texts of 0 to 1 MiB + 17
   bytes, both give the same ciphertext and tag, each opens the other's, and a changed tag is refused. For both key
   sizes.
3. The block cipher alone (tools/oracles/gen_aes_block_cases.py's `program`): AESAVS's VarTxt and VarKey for every
   number of leading one bits, FIPS 197's and RFC 9001's blocks and 300 random keys and blocks a key size, each
   encrypted by lib/std's Aes128 or Aes256 and by the copy of item 2, against OpenSSL's AES-ECB.
4. Counter mode (tools/oracles/gen_aes_ctr_cases.py's `program`, ADR 0341): SP 800-38A's and RFC 3711's known
   answers, every length to 300 bytes, then lengths to 3000, 64 KiB and 1 MiB + 17 bytes, and counters about to carry
   into the high 64 bits and to wrap, each by lib/std's counterMode and by the copy of item 2, against OpenSSL's
   AES-CTR, and decrypted again.
5. Decryption and CBC (tools/oracles/gen_aes_cbc_cases.py's `program`, ADR 0354): every block of item 3 decrypted
   from OpenSSL's ciphertext, SP 800-38A's CBC examples and texts of 0 to 40 blocks and of 64 KiB encrypted and
   decrypted, a text done in parts, and Pkcs7, each by lib/std and by the copy of item 2, against OpenSSL's AES-CBC.

Each is built and run compiled only:
- for this machine: the CPU's instructions where it has them, else lib/std's own code (then the parity compares
  that code with its copy, and says so);
- on macOS on Apple silicon, for x86-64 too (`--cflag -arch --cflag x86_64`), run by Rosetta: AES-NI and PCLMULQDQ.

usage: python3 tools/aes_gcm_check.py --compiler out/ceesafec
"""

import argparse
import os
import platform
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(HERE, "oracles"))
import gen_aes_block_cases  # noqa: E402
import gen_aes_cbc_cases  # noqa: E402
import gen_aes_ctr_cases  # noqa: E402
import gen_aes_gcm_cases  # noqa: E402
from aes_gcm_model import self_check  # noqa: E402

# lib/std's top-level names in ciphers.cee, renamed in the copy so that it stands beside lib/std's own.
COPIED_NAMES = ["aesGcmMostBytes", "Aes256Gcm", "Aes128Gcm", "ConstantTime", "AesGcmState", "stateSeal", "stateOpen",
                "hardExpand", "hardSeal", "hardOpen", "softExpand", "softSubBytes", "softXtime", "softEncrypt4",
                "SoftHash", "softHashBlock", "softHash", "softStream", "softCtr", "softTag", "Aes128", "Aes256",
                "blockExpand", "blockEncrypt", "hardBlock", "blockCounter", "hardCounter", "Pkcs7", "blockDecrypt",
                "blockCbcEncrypt", "blockCbcDecrypt", "hardCbcEncrypt", "hardCbcDecrypt", "softInverseAffine",
                "softDecrypt4"]

PARITY = '''
// The parity of lib/std's ciphers with their own constant-time code (tools/aes_gcm_check.py): `Fallback…` is a copy
// of lib/std/ciphers.cee whose probe answers 0.

/// A fixed sequence (xorshift64*), so that a failure is repeated by running the program again.
struct Draw {
    state: u64;

    fn next(borrow mut this) -> u64 {
        this.state = this.state ^ (this.state >> 12);
        this.state = this.state ^ (this.state << 25);
        this.state = this.state ^ (this.state >> 27);
        return this.state.wrappingMul(0x2545F4914F6CDD1D);
    }

    fn below(borrow mut this, n: usize) -> usize {
        return (this.next() % (n as u64)) as usize;
    }

    fn fill(borrow mut this, n: usize) -> Vector<u8> {
        var v = Vector<u8>.create();
        for (k in 0..n) {
            v.push(truncate<u8>(this.next() >> 32))!;
        }
        return v;
    }
}

fn same(a: Slice<u8>, b: Slice<u8>) -> bool {
    if (a.length != b.length) {
        return false;
    }
    for (i in 0..a.length) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

fn nonceFrom(d: borrow mut Draw) -> [u8; 12] {
    var n = [0u8; 12];
    for (i in 0..12) {
        n[i] = truncate<u8>(d.next() >> 40);
    }
    return n;
}

fn main() {
    var d = Draw { state: 0x0305C0FFEE135A5A };
    let fixed: [usize; 12] = [0, 1, 15, 16, 17, 63, 64, 127, 128, 129, 65536 + 3, 1048576 + 17];
    let cases: usize = CASE_COUNT;
    var problems: usize = 0;
    var bytes: usize = 0;
    var hardNanos: u64 = 0;
    var softNanos: u64 = 0;
    for (size in 0..2) {
        let keyBytes: usize = if (size == 0) 32 else 16;
        for (c in 0..cases) {
            let n = if (c < fixed.length) fixed[c] else if (c % 4 == 0) d.below(1048576 + 18) else d.below(5000);
            let key = d.fill(keyBytes);
            let nonce = nonceFrom(mut d);
            let aad = d.fill(d.below(100));
            let text = d.fill(n);
            var a = d.fill(0);
            a.extend(text.view())!;
            var b = d.fill(0);
            b.extend(text.view())!;
            var opened = false;
            var refused = false;
            if (size == 0) {
                let hw = Aes256Gcm.create(key.view())!;
                let sw = FallbackAes256Gcm.create(key.view())!;
                let t0 = Clock.monotonicNanos();
                let tagA = hw.seal(nonce, aad.view(), a.viewMut());
                let t1 = Clock.monotonicNanos();
                let tagB = sw.seal(nonce, aad.view(), b.viewMut());
                hardNanos += t1 - t0;
                softNanos += Clock.monotonicNanos() - t1;
                if (same(a.view(), b.view()) && same(tagA[..], tagB[..])) {
                    var bad = tagB;
                    bad[c % 16] = bad[c % 16] ^ 0x10;
                    var copy = d.fill(0);
                    copy.extend(b.view())!;
                    opened = hw.open(nonce, aad.view(), a.viewMut(), tagB) && sw.open(nonce, aad.view(), b.viewMut(), tagA);
                    refused = !hw.open(nonce, aad.view(), copy.viewMut(), bad);
                }
            } else {
                let hw = Aes128Gcm.create(key.view())!;
                let sw = FallbackAes128Gcm.create(key.view())!;
                let t0 = Clock.monotonicNanos();
                let tagA = hw.seal(nonce, aad.view(), a.viewMut());
                let t1 = Clock.monotonicNanos();
                let tagB = sw.seal(nonce, aad.view(), b.viewMut());
                hardNanos += t1 - t0;
                softNanos += Clock.monotonicNanos() - t1;
                if (same(a.view(), b.view()) && same(tagA[..], tagB[..])) {
                    var bad = tagB;
                    bad[c % 16] = bad[c % 16] ^ 0x10;
                    var copy = d.fill(0);
                    copy.extend(b.view())!;
                    opened = hw.open(nonce, aad.view(), a.viewMut(), tagB) && sw.open(nonce, aad.view(), b.viewMut(), tagA);
                    refused = !hw.open(nonce, aad.view(), copy.viewMut(), bad);
                }
            }
            if (!opened || !refused || !same(a.view(), text.view()) || !same(b.view(), text.view())) {
                problems += 1;
                Console.write("DIFFERENT: AES-");
                Console.write(keyBytes * 8);
                Console.write(" case ");
                Console.write(c);
                Console.write(", ");
                Console.write(n);
                Console.writeLine(" bytes");
            }
            bytes += n;
        }
    }
    // lib/std's ciphers ran the CPU's instructions if they took a tenth of the copy's time or less (about 3 GB/s
    // against 15 MB/s); a program may not ask the runtime's probe itself.
    Console.write(if (hardNanos * 10 < softNanos) "instructions:" else "no instructions:");
    Console.write(" ");
    Console.write(cases * 2);
    Console.write(" cases, ");
    Console.write(bytes);
    Console.write(" bytes, ");
    Console.write(problems);
    Console.writeLine(" problems");
}
'''

PARITY_CASES = 40

# The copy's functions that call the runtime, never reached with the probe answering 0.
HARD_STUBS = """// ---- With the CPU's instructions: not in the copy ----

fn hardExpand(rounds: usize, key: Slice<u8>, schedule: SliceMut<u8>) {
    panic("the copy has no instructions");
}

fn hardSeal(
    rounds: usize,
    schedule: Slice<u8>,
    nonce: Slice<u8>,
    associated: Slice<u8>,
    data: SliceMut<u8>,
    tag: SliceMut<u8>,
) {
    panic("the copy has no instructions");
}

fn hardOpen(
    rounds: usize,
    schedule: Slice<u8>,
    nonce: Slice<u8>,
    associated: Slice<u8>,
    data: SliceMut<u8>,
    tag: Slice<u8>,
) -> bool {
    panic("the copy has no instructions");
}

fn hardBlock(rounds: usize, schedule: Slice<u8>, block: SliceMut<u8>) {
    panic("the copy has no instructions");
}

fn hardCounter(rounds: usize, schedule: Slice<u8>, counter: Slice<u8>, data: SliceMut<u8>) {
    panic("the copy has no instructions");
}

fn hardCbcEncrypt(rounds: usize, schedule: Slice<u8>, iv: SliceMut<u8>, data: SliceMut<u8>) {
    panic("the copy has no instructions");
}

fn hardCbcDecrypt(rounds: usize, schedule: Slice<u8>, iv: SliceMut<u8>, data: SliceMut<u8>) {
    panic("the copy has no instructions");
}

"""


def copy_of_ciphers():
    """lib/std/ciphers.cee with its names renamed `Fallback…` (`fallback…` for functions), its probe answering 0, and
    its calls of the runtime (whose names a program may not declare) left out."""
    with open(os.path.join(ROOT, "lib", "std", "ciphers.cee"), encoding="utf-8") as f:
        text = f.read()
    start = text.index('extern "C" {')
    text = text[:start] + text[text.index("\n}\n", start) + 3:]
    hard = text.index("// ---- With the CPU's instructions ----")
    text = text[:hard] + HARD_STUBS + text[text.index("// ---- Without the CPU's instructions ----"):]
    text = re.sub(r"\b(" + "|".join(COPIED_NAMES) + r")\b",
                  lambda m: ("Fallback" if m.group(1)[0].isupper() else "fallback") + m.group(1)[0].upper()
                  + m.group(1)[1:], text)
    for bits in ("256", "128"):
        probe = "unsafe { ceesafe_aes%sgcm_available() } != 0" % bits
        if probe not in text:
            raise SystemExit("aes_gcm_check: lib/std/ciphers.cee no longer asks the runtime's probe as expected")
        text = text.replace(probe, "false")
    return text


def parity_program():
    """The copy of lib/std's ciphers and the parity program."""
    return copy_of_ciphers() + PARITY.replace("CASE_COUNT", str(PARITY_CASES))


def build(compiler, source, work, name, flags):
    """Builds `source` with `flags` and returns the executable, or None with the reason printed."""
    exe = os.path.join(work, name)
    built = subprocess.run([compiler, "build", source, "-o", exe] + flags, capture_output=True, text=True)
    if built.returncode != 0:
        print(f"aes_gcm_check: {name}: the build failed:\n{built.stdout}{built.stderr}")
        return None
    return exe


def run(exe, name):
    """What the program prints, or None with the reason printed."""
    ran = subprocess.run([exe], capture_output=True, text=True, timeout=600)
    if ran.returncode != 0:
        print(f"aes_gcm_check: {name}: exit status {ran.returncode}:\n{ran.stdout}{ran.stderr}")
        return None
    return ran.stdout.splitlines()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True)
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    model = (self_check() + "; " + gen_aes_block_cases.self_check() + "; "
             + gen_aes_ctr_cases.self_check() + "; " + gen_aes_cbc_cases.self_check())
    lists = [("AES-256", gen_aes_gcm_cases.LONG_CASES, 32), ("AES-128", gen_aes_gcm_cases.LONG_CASES_128, 16)]
    targets = [("native", [])]
    if sys.platform == "darwin" and platform.machine() == "arm64":
        targets.append(("x86-64", ["--cflag", "-arch", "--cflag", "x86_64"]))
    problems = 0
    summary = []
    with tempfile.TemporaryDirectory(prefix="ceesafe-aes-gcm-") as work:
        for label, cases, key_bytes in lists:
            source_text, lines = gen_aes_gcm_cases.program(cases, gen_aes_gcm_cases.LONG_ROUNDS, key_bytes)
            source = os.path.join(work, f"aes_gcm_{key_bytes * 8}.cee")
            with open(source, "w", encoding="utf-8", newline="\n") as f:
                f.write(source_text)
            for name, flags in targets:
                exe = build(compiler, source, work, f"{label}-{name}", flags)
                printed = run(exe, f"{label} {name}") if exe else None
                if printed is None:
                    problems += 1
                elif printed != lines:
                    problems += 1
                    wrong = [k for k in range(max(len(printed), len(lines)))
                             if k >= len(printed) or k >= len(lines) or printed[k] != lines[k]]
                    k = wrong[0]
                    print(f"aes_gcm_check: {label} {name}: {len(wrong)} of {len(lines)} lines differ; the first, line "
                          f"{k + 1}:\n  expected: {lines[k] if k < len(lines) else '(nothing)'}\n"
                          f"  printed:  {printed[k] if k < len(printed) else '(nothing)'}")
            summary.append(f"{label}: {len(cases)} specification cases and {len(gen_aes_gcm_cases.LONG_ROUNDS)} "
                           f"rounds (sealed, opened, tampered with), {len(lines)} lines")
        source = os.path.join(work, "aes_gcm_parity.cee")
        with open(source, "w", encoding="utf-8", newline="\n") as f:
            f.write(parity_program())
        for name, flags in targets:
            exe = build(compiler, source, work, f"parity-{name}", flags)
            printed = run(exe, f"parity {name}") if exe else None
            if printed is None:
                problems += 1
                continue
            last = printed[-1] if printed else ""
            if not last.endswith(" 0 problems") or len(printed) != 1:
                problems += 1
                print(f"aes_gcm_check: parity {name}:\n" + "\n".join(printed))
            summary.append(f"parity with lib/std's own code, {name}: {last}")
        cases = gen_aes_block_cases.long_cases()
        source_text, lines = gen_aes_block_cases.program(cases, copy_of_ciphers())
        source = os.path.join(work, "aes_block.cee")
        with open(source, "w", encoding="utf-8", newline="\n") as f:
            f.write(source_text)
        for name, flags in targets:
            exe = build(compiler, source, work, f"block-{name}", flags)
            printed = run(exe, f"block {name}") if exe else None
            if printed is None:
                problems += 1
            elif printed != lines:
                problems += 1
                wrong = [k for k in range(max(len(printed), len(lines)))
                         if k >= len(printed) or k >= len(lines) or printed[k] != lines[k]]
                k = wrong[0]
                print(f"aes_gcm_check: block {name}: {len(wrong)} of {len(lines)} lines differ; the first, line "
                      f"{k + 1}:\n  expected: {lines[k] if k < len(lines) else '(nothing)'}\n"
                      f"  printed:  {printed[k] if k < len(printed) else '(nothing)'}")
        summary.append(f"the block cipher: {len(cases)} blocks, lib/std's and the copy's against OpenSSL")
        cases = gen_aes_ctr_cases.long_cases()
        source_text, lines = gen_aes_ctr_cases.program(cases, copy_of_ciphers())
        source = os.path.join(work, "aes_ctr.cee")
        with open(source, "w", encoding="utf-8", newline="\n") as f:
            f.write(source_text)
        for name, flags in targets:
            exe = build(compiler, source, work, f"ctr-{name}", flags)
            printed = run(exe, f"counter mode {name}") if exe else None
            if printed is None:
                problems += 1
            elif printed != lines:
                problems += 1
                wrong = [k for k in range(max(len(printed), len(lines)))
                         if k >= len(printed) or k >= len(lines) or printed[k] != lines[k]]
                k = wrong[0]
                print(f"aes_gcm_check: counter mode {name}: {len(wrong)} of {len(lines)} lines differ; the first, "
                      f"line {k + 1}:\n  expected: {lines[k] if k < len(lines) else '(nothing)'}\n"
                      f"  printed:  {printed[k] if k < len(printed) else '(nothing)'}")
        summary.append(f"counter mode: {len(cases)} texts, lib/std's and the copy's against OpenSSL")
        cases = gen_aes_cbc_cases.long_cases()
        source_text, lines = gen_aes_cbc_cases.program(cases, copy_of_ciphers())
        source = os.path.join(work, "aes_cbc.cee")
        with open(source, "w", encoding="utf-8", newline="\n") as f:
            f.write(source_text)
        for name, flags in targets:
            exe = build(compiler, source, work, f"cbc-{name}", flags)
            printed = run(exe, f"cbc {name}") if exe else None
            if printed is None:
                problems += 1
            elif printed != lines:
                problems += 1
                wrong = [k for k in range(max(len(printed), len(lines)))
                         if k >= len(printed) or k >= len(lines) or printed[k] != lines[k]]
                k = wrong[0]
                print(f"aes_gcm_check: cbc {name}: {len(wrong)} of {len(lines)} lines differ; the first, line "
                      f"{k + 1}:\n  expected: {lines[k] if k < len(lines) else '(nothing)'}\n"
                      f"  printed:  {printed[k] if k < len(printed) else '(nothing)'}")
        summary.append(f"decryption and CBC: {len(cases['blocks'])} blocks and {len(cases['texts'])} texts, "
                       "lib/std's and the copy's against OpenSSL")
    print(f"aes_gcm_check: the model: {model}; " + "; ".join(summary) + "; compiled for "
          f"{' and '.join(n for n, _ in targets)}: {problems} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

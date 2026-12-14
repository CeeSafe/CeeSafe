#!/usr/bin/env python3
"""Writes tests/reference/tests/corpus/run-pass/aes-cbc.cee: lib/std's Aes128 and Aes256 decryptBlock, cbcEncrypt and
cbcDecrypt, and Pkcs7 (ADR 0354), against oracles outside the code under test: AES-ECB, AES-CBC and PKCS7(128) of
`cryptography` (OpenSSL), itself checked here against FIPS 197's known answers (Appendix C.1 and C.3) and NIST
SP 800-38A's CBC examples (F.2.1, F.2.2, F.2.5 and F.2.6).

Compiled, the program runs the CPU's instructions where the machine has them; interpreted, lib/std's own
constant-time code: both must print these lines. The cases:
1. decryptBlock: FIPS 197's blocks, and gen_aes_block_cases's cases, each decrypted from OpenSSL's ciphertext;
2. CBC: SP 800-38A's examples, then texts of 0, 1, 2, 4, 8 and 9 blocks with random keys and IVs, each encrypted
   (the ciphertext and the returned chaining value printed) and decrypted again;
3. a text of 20 blocks done in parts of 3, 8 and 9 blocks, each call given the block the last returned;
4. lengths that are not whole blocks: null, and the data unchanged;
5. Pkcs7: padding of every length 0 to 33, taken off again; unpaddedLength of malformed and well-formed texts.

The long list (every block cipher case of gen_aes_block_cases's long list, texts of 0 to 40 blocks and of 64 KiB) is
tools/aes_gcm_check.py's, which builds `program(long_cases(), copy)` with a copy of lib/std's ciphers whose probe
answers 0, compiled only: the instructions and lib/std's own code then give each text in one run.

usage: python3 tools/oracles/gen_aes_cbc_cases.py   (formats with $CEESAFEC, default out/ceesafec)
"""

import os
import random
import subprocess
import sys

from cryptography.hazmat.primitives import padding
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_aes_block_cases  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT = os.path.join(ROOT, "tests", "reference", "tests", "corpus", "run-pass", "aes-cbc.cee")

SP800_PLAIN = ("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
               "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710")
SP800_IV = "000102030405060708090a0b0c0d0e0f"
# F.2.1 CBC-AES128.Encrypt (F.2.2 decrypts it back).
F21 = ("2b7e151628aed2a6abf7158809cf4f3c",
       "7649abac8119b246cee98e9b12e9197d5086cb9b507219ee95db113a917678b2"
       "73bed6b8e3c1743b7116e69e222295163ff1caa1681fac09120eca307586e1a7")
# F.2.5 CBC-AES256.Encrypt (F.2.6 decrypts it back).
F25 = ("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4",
       "f58c4c04d6e5f1ba779eabfb5f7bfbd69cfc4e967edb808d679f777bc6702c7d"
       "39f23369a9d9bacfa530e26304231461b2eb05e2c39be9fcda6c19078c6a9d1b")


def cbc(key, iv, text):
    """AES-CBC by OpenSSL, through `cryptography`, without padding."""
    e = Cipher(algorithms.AES(bytes.fromhex(key)), modes.CBC(bytes.fromhex(iv))).encryptor()
    return (e.update(bytes.fromhex(text)) + e.finalize()).hex()


def uncbc(key, iv, text):
    d = Cipher(algorithms.AES(bytes.fromhex(key)), modes.CBC(bytes.fromhex(iv))).decryptor()
    return (d.update(bytes.fromhex(text)) + d.finalize()).hex()


def pad(data):
    p = padding.PKCS7(128).padder()
    return p.update(data) + p.finalize()


def unpadded_length(data):
    """The length without padding, or None where OpenSSL's unpadder refuses."""
    u = padding.PKCS7(128).unpadder()
    try:
        return len(u.update(data) + u.finalize())
    except ValueError:
        return None


def self_check():
    if cbc(F21[0], SP800_IV, SP800_PLAIN) != F21[1] or cbc(F25[0], SP800_IV, SP800_PLAIN) != F25[1]:
        raise SystemExit("gen_aes_cbc_cases: the oracle disagrees with NIST SP 800-38A F.2.1 and F.2.5")
    if uncbc(F21[0], SP800_IV, F21[1]) != SP800_PLAIN or uncbc(F25[0], SP800_IV, F25[1]) != SP800_PLAIN:
        raise SystemExit("gen_aes_cbc_cases: the oracle disagrees with NIST SP 800-38A F.2.2 and F.2.6")
    gen_aes_block_cases.self_check()
    if pad(b"") != bytes([16]) * 16 or unpadded_length(b"\x00" * 15 + b"\x01") != 15:
        raise SystemExit("gen_aes_cbc_cases: the padding oracle disagrees with RFC 5652 §6.3")
    return "FIPS 197 C.1 and C.3, SP 800-38A F.2.1, F.2.2, F.2.5 and F.2.6, RFC 5652 §6.3"


def fixed_cases():
    return [("sp800 f21", F21[0], SP800_IV, SP800_PLAIN), ("sp800 f25", F25[0], SP800_IV, SP800_PLAIN)]


def length_cases(blocks, seed):
    r = random.Random(seed)
    cases = []
    for n in blocks:
        for key_bytes in (16, 32):
            cases.append((f"cbc{key_bytes * 8} {n}", r.randbytes(key_bytes).hex(), r.randbytes(16).hex(),
                          r.randbytes(16 * n).hex()))
    return cases


def unpad_cases():
    """Texts for unpaddedLength, as (label, hex): refusals and well-formed ones."""
    r = random.Random(5652)
    body = r.randbytes(16)
    cases = [("empty", ""), ("partial", r.randbytes(15).hex()), ("last0", (body[:15] + b"\x00").hex()),
             ("last17", (body[:15] + b"\x11").hex()), ("last255", (body[:15] + b"\xff").hex()),
             ("one", (body[:15] + b"\x01").hex()), ("sixteen", ("10" * 16)),
             ("two-blocks five", (r.randbytes(27) + b"\x05" * 5).hex())]
    for i in range(1, 16):
        block = bytearray(b"\x10" * 16)
        block[i - 1] ^= 1 << (i % 8)
        cases.append((f"sixteen wrong {i}", bytes(block).hex()))
    block = bytearray(r.randbytes(27) + b"\x05" * 5)
    block[27] = 4
    cases.append(("two-blocks five wrong", bytes(block).hex()))
    return cases


def block_cases(cases):
    """decryptBlock's cases: (label, key, ciphertext block, plaintext block)."""
    return [(label, key, gen_aes_block_cases.encrypt(key, block), block) for label, key, block in cases]


def corpus_cases():
    return {
        "blocks": block_cases(gen_aes_block_cases.fixed_cases() + gen_aes_block_cases.random_cases(16, 2, 354)
                              + gen_aes_block_cases.random_cases(32, 2, 3541)),
        "texts": fixed_cases() + length_cases([0, 1, 2, 4, 8, 9], 3542),
        "parts": [16, 32],
    }


def long_cases():
    return {
        "blocks": block_cases(gen_aes_block_cases.long_cases()),
        "texts": fixed_cases() + length_cases(list(range(0, 41)) + [4096], 3543),
        "parts": [16, 32],
    }


HEADER = """// GENERATED by tools/oracles/gen_aes_cbc_cases.py: edit that, not this file.
// lib/std's Aes128 and Aes256 decryptBlock, cbcEncrypt and cbcDecrypt, and Pkcs7 (ADR 0354). Every expected line
// comes from an oracle outside the code under test: OpenSSL's AES-ECB, AES-CBC and PKCS7(128), checked against
// FIPS 197, NIST SP 800-38A and RFC 5652. Compiled, this runs the CPU's instructions where the machine has them;
// interpreted, lib/std's constant-time code. tools/aes_gcm_check.py runs the same program with the long list of
// cases, compiled only.

fn nibble(c: u8) -> u8 {
    if (c >= 97) { return c - 87; }
    return c - 48;
}

fn fromHex(text: StringView) -> Vector<u8> {
    let b = text.bytes();
    var v = Vector<u8>.create();
    var i: usize = 0;
    while (i + 1 < b.length) {
        v.push((nibble(b[i]) << 4) | nibble(b[i + 1]))!;
        i += 2;
    }
    return v;
}

/// An empty text as "-"; a short one as hex; a long one as the hex of its first and last 16 bytes and of the XOR of
/// all its 16-byte columns, so that the long list's lines stay short.
fn writeText(d: Slice<u8>) {
    let digits = "0123456789abcdef".bytes();
    var out = Vector<u8>.create();
    if (d.length == 0) {
        out.push(45)!;
    } else if (d.length <= 64) {
        for (i in 0..d.length) {
            out.push(digits[(d[i] >> 4) as usize])!;
            out.push(digits[(d[i] & 15) as usize])!;
        }
    } else {
        var fold = [0u8; 16];
        for (i in 0..d.length) { fold[i % 16] = fold[i % 16] ^ d[i]; }
        var parts = Vector<u8>.create();
        for (i in 0..16) { parts.push(d[i])!; }
        for (i in 0..16) { parts.push(d[d.length - 16 + i])!; }
        for (i in 0..16) { parts.push(fold[i])!; }
        for (i in 0..parts.length) {
            out.push(digits[(parts[i] >> 4) as usize])!;
            out.push(digits[(parts[i] & 15) as usize])!;
        }
    }
    Console.write(StringView.fromUtf8(out.view()) ?? "?");
}

fn blockOf(input: Slice<u8>) -> [u8; 16] {
    var block = [0u8; 16];
    for (i in 0..16) {
        block[i] = input[i];
    }
    return block;
}

fn same(a: Slice<u8>, b: Slice<u8>) -> bool {
    if (a.length != b.length) { return false; }
    for (i in 0..a.length) {
        if (a[i] != b[i]) { return false; }
    }
    return true;
}

fn cbc(key: Slice<u8>, iv: [u8; 16], data: SliceMut<u8>, decrypt: bool) -> [u8; 16]? {
    if (key.length == 16) {
        let c = Aes128.create(key) ?? { panic("a 16-byte key refused"); };
        return if (decrypt) c.cbcDecrypt(iv, data) else c.cbcEncrypt(iv, data);
    }
    let c = Aes256.create(key) ?? { panic("a 32-byte key refused"); };
    return if (decrypt) c.cbcDecrypt(iv, data) else c.cbcEncrypt(iv, data);
}

fn decrypt(key: Slice<u8>, input: Slice<u8>) -> [u8; 16] {
    var block = blockOf(input);
    if (key.length == 16) {
        let c = Aes128.create(key) ?? { panic("a 16-byte key refused"); };
        c.decryptBlock(mut block);
    } else {
        let c = Aes256.create(key) ?? { panic("a 32-byte key refused"); };
        c.decryptBlock(mut block);
    }
    return block;
}
"""

COPY_FUNCTIONS = """
fn cbcCopy(key: Slice<u8>, iv: [u8; 16], data: SliceMut<u8>, decrypt: bool) -> [u8; 16]? {
    if (key.length == 16) {
        let c = FallbackAes128.create(key) ?? { panic("a 16-byte key refused"); };
        return if (decrypt) c.cbcDecrypt(iv, data) else c.cbcEncrypt(iv, data);
    }
    let c = FallbackAes256.create(key) ?? { panic("a 32-byte key refused"); };
    return if (decrypt) c.cbcDecrypt(iv, data) else c.cbcEncrypt(iv, data);
}

fn decryptCopy(key: Slice<u8>, input: Slice<u8>) -> [u8; 16] {
    var block = blockOf(input);
    if (key.length == 16) {
        let c = FallbackAes128.create(key) ?? { panic("a 16-byte key refused"); };
        c.decryptBlock(mut block);
    } else {
        let c = FallbackAes256.create(key) ?? { panic("a 32-byte key refused"); };
        c.decryptBlock(mut block);
    }
    return block;
}

/// Whether the copy of lib/std's own code gives the same ciphertext and chaining value, and decrypts it back.
fn copyAgrees(key: Slice<u8>, iv: [u8; 16], plain: Slice<u8>, cipher: Slice<u8>, chain: [u8; 16]) -> bool {
    var again = Vector<u8>.create();
    for (i in 0..plain.length) { again.push(plain[i])!; }
    let forward = cbcCopy(key, iv, again.viewMut(), false) ?? { return false; };
    if (!same(again.view(), cipher) || !same(forward[..], chain[..])) { return false; }
    let back = cbcCopy(key, iv, again.viewMut(), true) ?? { return false; };
    return same(again.view(), plain) && same(back[..], chain[..]);
}
"""

CASES = """
/// Prints the block decrypted; COPY_NOTE
fn blockCase(label: StringView, key: StringView, input: StringView) -> bool {
    let k = fromHex(key);
    let b = fromHex(input);
    let out = decrypt(k.view(), b.view());
    Console.write("block ");
    Console.write(label);
    Console.write(" ");
    writeText(out[..]);
    Console.writeLine("");
    BLOCK_COPY
    return true;
}

/// Prints the text encrypted and the chaining value returned, and checks that cbcDecrypt gives both back; COPY_NOTE
fn textCase(label: StringView, key: StringView, iv: StringView, text: StringView) -> bool {
    let k = fromHex(key);
    let v = blockOf(fromHex(iv).view());
    let plain = fromHex(text);
    var data = fromHex(text);
    let chain = cbc(k.view(), v, data.viewMut(), false) ?? { panic("whole blocks refused"); };
    Console.write(label);
    Console.write(" ");
    writeText(data.view());
    Console.write(" ");
    writeText(chain[..]);
    Console.writeLine("");
    TEXT_COPY
    let back = cbc(k.view(), v, data.viewMut(), true) ?? { panic("whole blocks refused"); };
    if (!same(data.view(), plain.view()) || !same(back[..], chain[..])) {
        Console.write("not decrypted: ");
        Console.writeLine(label);
        return false;
    }
    return true;
}

/// A text of 20 blocks in parts of 3, 8 and 9 blocks, each call from the block the one before returned: the
/// ciphertext is printed whole, and decrypting in the same parts gives the text back.
fn partsCase(key: StringView, iv: StringView, text: StringView) -> bool {
    let k = fromHex(key);
    let plain = fromHex(text);
    var chain = blockOf(fromHex(iv).view());
    var whole = Vector<u8>.create();
    var at: usize = 0;
    for (blocks in [3usize, 8, 9]) {
        var part = Vector<u8>.create();
        for (i in 0..blocks * 16) { part.push(plain[at + i])!; }
        chain = cbc(k.view(), chain, part.viewMut(), false) ?? { panic("whole blocks refused"); };
        for (i in 0..part.length) { whole.push(part[i])!; }
        at += blocks * 16;
    }
    Console.write("parts");
    Console.write(k.length * 8);
    Console.write(" ");
    writeText(whole.view());
    Console.writeLine("");
    var back = blockOf(fromHex(iv).view());
    at = 0;
    for (blocks in [3usize, 8, 9]) {
        var part = Vector<u8>.create();
        for (i in 0..blocks * 16) { part.push(whole[at + i])!; }
        back = cbc(k.view(), back, part.viewMut(), true) ?? { panic("whole blocks refused"); };
        if (!same(part.view(), plain.view()[at..at + blocks * 16])) {
            Console.writeLine("parts not decrypted");
            return false;
        }
        at += blocks * 16;
    }
    return same(back[..], chain[..]);
}

/// Lengths that are not whole blocks: null from both calls, and the data as it was.
fn partial() {
    let key = [7u8; 32];
    let c = Aes256.create(key[..]) ?? { panic("a 32-byte key refused"); };
    for (n in [1usize, 15, 17, 33]) {
        var data = Vector<u8>.create();
        for (i in 0..n) { data.push(truncate<u8>(i))!; }
        let encrypted = c.cbcEncrypt([0u8; 16], data.viewMut());
        let decrypted = c.cbcDecrypt([0u8; 16], data.viewMut());
        var unchanged = true;
        for (i in 0..n) {
            if (data[i] != truncate<u8>(i)) { unchanged = false; }
        }
        Console.write("partial ");
        Console.write(n);
        Console.writeLine(if (encrypted.isNull() && decrypted.isNull() && unchanged) " refused" else " taken");
    }
}

/// Pkcs7.pad of `n` bytes, printed, and unpaddedLength of the result.
fn padCase(n: usize) {
    var v = Vector<u8>.create();
    for (i in 0..n) { v.push(170)!; }
    Pkcs7.pad(mut v)!;
    Console.write("pad ");
    Console.write(n);
    Console.write(" ");
    writeText(v.view());
    Console.writeLine(if (Pkcs7.unpaddedLength(v.view()) == Some(n)) " back" else " lost");
}

fn unpadCase(label: StringView, text: StringView) {
    let d = fromHex(text);
    let found = Pkcs7.unpaddedLength(d.view());
    Console.write("unpad ");
    Console.write(label);
    if (found.isNull()) {
        Console.writeLine(" null");
    } else {
        Console.write(" ");
        Console.writeLine(found ?? 0);
    }
}
"""

COPY_NOTE = "false if the copy of lib/std's own code gave another result."
BLOCK_COPY = """let again = decryptCopy(k.view(), b.view());
    if (!same(again[..], out[..])) {
        Console.write("the copy differs: ");
        Console.writeLine(label);
        return false;
    }"""
TEXT_COPY = """if (!copyAgrees(k.view(), v, plain.view(), data.view(), chain)) {
        Console.write("the copy differs: ");
        Console.writeLine(label);
        return false;
    }"""


def expected(text_hex):
    d = bytes.fromhex(text_hex)
    if not d:
        return "-"
    if len(d) <= 64:
        return d.hex()
    fold = bytearray(16)
    for i, b in enumerate(d):
        fold[i % 16] ^= b
    return (d[:16] + d[-16:] + bytes(fold)).hex()


def program(cases, copy=None):
    """The program's text and the lines it must print. With `copy` (lib/std's ciphers renamed `Fallback…`, from
    tools/aes_gcm_check.py), each block and text also goes through the copy, and a last line counts the
    differences."""
    text = HEADER
    body = CASES
    if copy is None:
        body = (body.replace("COPY_NOTE", "true.").replace("    BLOCK_COPY\n", "").replace("    TEXT_COPY\n", ""))
    else:
        text += COPY_FUNCTIONS
        body = (body.replace("COPY_NOTE", COPY_NOTE).replace("BLOCK_COPY", BLOCK_COPY)
                .replace("TEXT_COPY", TEXT_COPY))
    text += body
    text += "\nfn main() {\n    var problems: usize = 0;\n"
    lines = []
    for label, key, cipher, plain in cases["blocks"]:
        text += f'    if (!blockCase("{label}", "{key}", "{cipher}")) {{ problems += 1; }}\n'
        lines.append(f"block {label} {plain}")
    for label, key, iv, plain in cases["texts"]:
        text += f'    if (!textCase("{label}", "{key}", "{iv}", "{plain}")) {{ problems += 1; }}\n'
        c = cbc(key, iv, plain)
        lines.append(f"{label} {expected(c)} {c[-32:] if c else iv}")
    r = random.Random(3544)
    for key_bytes in cases["parts"]:
        key, iv, plain = r.randbytes(key_bytes).hex(), r.randbytes(16).hex(), r.randbytes(320).hex()
        text += f'    if (!partsCase("{key}", "{iv}", "{plain}")) {{ problems += 1; }}\n'
        lines.append(f"parts{key_bytes * 8} {expected(cbc(key, iv, plain))}")
    text += "    partial();\n"
    lines += [f"partial {n} refused" for n in (1, 15, 17, 33)]
    text += "    for (n in 0usize..34) { padCase(n); }\n"
    for n in range(34):
        lines.append(f"pad {n} {expected(pad(bytes([170]) * n).hex())} back")
    for label, hex_text in unpad_cases():
        text += f'    unpadCase("{label}", "{hex_text}");\n'
        found = unpadded_length(bytes.fromhex(hex_text))
        lines.append(f"unpad {label} {'null' if found is None else found}")
    if copy is None:
        text += "    if (problems != 0) { panic(\"a case failed\"); }\n}\n"
    else:
        text += ("    Console.write(\"the copy: \");\n    Console.write(problems);\n"
                 "    Console.writeLine(\" problems\");\n}\n" + copy)
        lines.append("the copy: 0 problems")
    return text, lines


def main():
    self_check()
    text, lines = program(corpus_cases())
    # The interpreter runs lib/std's bit-sliced AES: some 10 s alone, past the runner's 60 s with eight at once.
    text += "\n// interp-timeout: 180\n" + "".join(f"// expect-stdout: {line}\n" for line in lines)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    compiler = os.environ.get("CEESAFEC", os.path.join(ROOT, "out", "ceesafec"))
    subprocess.run([compiler, "fmt", OUT], check=True)
    print(f"gen_aes_cbc_cases: wrote {os.path.relpath(OUT, ROOT)} ({len(lines)} lines)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

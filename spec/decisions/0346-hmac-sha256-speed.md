# ADR 0346 — HMAC-SHA-256 at two blocks a code, and PBKDF2

- Status: **Accepted** by the owner, 2026-12-12 ("Yes, I accept ADR 0346"). Raised by ceevpn (the ceevpn session): its panel hashes admin passwords with
  PBKDF2-HMAC-SHA-256, 600,000 rounds, over lib/std, and a sign-in took 1.5 s on its gateway (AMD EPYC 7551) where
  OpenSSL's `PKCS5_PBKDF2_HMAC` takes 0.71 s; on Apple silicon 182 ms against 75 ms.
- Scope: lib/std's `Sha256` and `HmacSha256` (`lib/std/checksums.cee`; ADR 0075 §2.5, ADR 0194 §2.1, ADR 0337), a new
  `Pbkdf2HmacSha256`, `tools/sha256_check.py`, the corpus. No change of language, runtime or public signature.

## 1. Context

1. **`HmacSha256.finish` hashed the outer padded key every time.** The code kept the 64-byte `outerKey` and, in
   `finish`, made a new `Sha256`, fed it the key block, then the inner digest: three SHA-256 blocks a code where RFC
   2104 §4's precomputation (and OpenSSL) takes two. PBKDF2's 600,000 rounds were 1.8 M blocks, not 1.2 M.
2. **`Sha256`'s per-call work was comparable to a block.** With the CPU's instructions (ADR 0337) a block costs about
   60 ns. `update` copied a partial block byte by byte, with a check per byte; `finish` built a 72-byte pad and fed it
   through `update`, byte by byte again. For a 32-byte message (each round of PBKDF2 has two) that was most of the
   time. Whether the CPU has the instructions was already asked once (`cee_sha256_state` in the runtime): not a cost.
3. **A program cannot do better through the public API.** ceevpn's stopgap (ceevpn#13) keeps two `Sha256` states
   after the key blocks and copies them each round: 134 ms instead of 182 on Apple silicon, still short of 75, as
   finding 2 is inside `Sha256`, whose compression is private (and `ceesafe_sha256_compress` is reserved, N0292).
4. Measured before the change, ceesafec 0.95.85, `--cflag -O2`, the 600,000-round key of ceevpn's password:

   | machine | through `HmacSha256` | two kept states (ceevpn#13) | OpenSSL `PKCS5_PBKDF2_HMAC` |
   |---|---|---|---|
   | Apple M-series, macOS | 180 ms | 135 ms | 76 ms (OpenSSL 3, Homebrew) |
   | AMD Ryzen 5 PRO 3600 (hanan, SHA extensions) | 200 ms | 163 ms | 215 ms (OpenSSL 3.0, Debian 12) |

## 2. Decision

1. **`HmacSha256` keeps its outer state**: the `Sha256` that has absorbed the padded key XOR 0x5C, made once in
   `create`, in place of the 64-byte `outerKey`. `finish` copies it, feeds it the inner digest and pads it: two
   blocks a code. `clone` copies the two states; `drop` wipes both, and `finish` wipes its copies and the inner
   digest (ADR 0194 §2.1, G34), as before. A key longer than a block is still hashed first; its digest is now wiped
   too.
2. **`Sha256.update` copies a partial block with one `copyFrom`**, at the start and at the end; whole blocks are
   compressed from the caller's bytes as before (ADR 0337), by one private `compressBlocks` that picks the
   instructions or CeeSafe's own code.
3. **`Sha256.finish` pads in place** (FIPS 180-4 §5.1.1) in a copy of the state: the 0x80, the zeros by `fill`, the
   length by `writeBE`, then one block (two where the partial block has 56 bytes or more). A private `finishHere`
   does it on a state that is spent; `HmacSha256.finish` uses it on its copies.
4. **`Pbkdf2HmacSha256.derive(password, salt, iterations, into)`** (RFC 8018 §5.2) fills `into` with the derived key.
   Each round's inner and outer messages are a 32-byte digest after the 64-byte padded key, so both are one last
   block with the same padding (96 bytes in all): it keeps one such block, and a round is two copies of eight words,
   two compressions and the XOR. The first round of each block is `HmacSha256`'s own. It panics where `iterations` is
   0 (RFC 8018 §5.2: a positive count) or `into` is longer than (2^32 - 1)·32 bytes, and wipes what it held of the key.
5. **Unchanged**: every public signature of `Sha256` and `HmacSha256`, their bytes, and that `finish` leaves the state
   to go on with. lib/std has no SHA-384, SHA-512 or HMAC over another digest; `Sha1` and `Md5` are not on a hot path
   of a caller and keep their code.

Why a `Pbkdf2HmacSha256` of lib/std's own: it is the usual password hash, its loop is all of the time, and the two
blocks a round need `Sha256`'s private compression; a program's own loop over `HmacSha256` stays a struct copy and a
padding per call behind it (1 and 2 make that loop about a third slower than `derive`, not twice).

## 3. Results

After the change, the same programs (`sha256_check.py`'s key and ceevpn's benchmark), the same bytes:

| machine | through `HmacSha256` | `Pbkdf2HmacSha256.derive` | OpenSSL |
|---|---|---|---|
| Apple M-series, macOS | 106 ms | 82 ms | 80 ms |
| AMD Ryzen 5 PRO 3600 (hanan) | 101 ms | 75 ms | 215 ms |

## 4. Consequences and tests

- `tools/sha256_check.py` (the contract suite's `sha256` step) also derives keys: nine cases (passwords of 0 to 100
  bytes, so one past a block; salts of 0 to 80; 1 to 80,000 rounds; keys of 1 to 100 bytes, cut blocks and more than
  one block) and ceevpn's 600,000-round key, from lib/std and from its copy without the instructions, against Python's
  `hashlib.pbkdf2_hmac`. Run on macOS arm64 (the instructions), x86-64 under Rosetta (no SHA extensions: lib/std's
  own code) and hanan's Ryzen (the x86-64 SHA extensions): 40 messages and 10 keys, 0 problems. With the padding's
  length broken in the copy, it reports 15 lines that differ.
- Corpus `run-pass/adr0346-pbkdf2.cee`: RFC 7914 §11's first vector (two blocks), a cut block, a password past a
  block, an empty password and salt, no key asked for, and an `HmacSha256` that goes on after `finish`; expected
  lines from Python's hashlib and hmac. `run-fail/adr0346-pbkdf2-no-rounds.cee`: 0 rounds panic.
- ceevpn can call `Pbkdf2HmacSha256.derive` and drop its own two-state loop.
- Appendix C lists `Pbkdf2HmacSha256` (tools/gen_appendix_c.py).

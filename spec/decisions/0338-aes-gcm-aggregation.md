# ADR 0338 — AES-GCM: eight blocks per GHASH reduction, Karatsuba, and one pass on AArch64

- Status: **Accepted** by the owner, 2026-12-10 ("Yes, I accept ADR 0338 as recommended. Go ahead."), §6's
  questions as recommended. Proposed the same day.
- Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, docs/decisions/0006-x86-performance.md, ask C1's second half: "the
  one-pass AES-GCM"), and by ceevpn, whose TLS 1.3 tunnel on ceetls trails the same tunnel on OpenSSL 3.0 by 18–21% in
  throughput on a CPU-bound Xeon D-2123IT. ADR 0135 §3 left "one pass on long buffers" for "when a profile asks for
  it"; this ADR answers that profile.
- Scope: `runtime/hosted/ceesafe_rt_io.c` (the AES-GCM section's GHASH and its seal and open) and
  `lib/std/ciphers.cee` (the key schedule's size, 304 → 368 bytes). No language, checker, emitter or interpreter
  change. Every result is unchanged: the same ciphertexts, tags and refusals.
- Release: one release after acceptance, its number agreed with the other sessions.

## 1. Context

- **Where the time goes.** ceetls's AES-128-GCM benchmark (16 KiB TLS 1.3 records) on hanan (AMD Zen 2), built with
  ceesafec 0.95.74, under `perf`: `cee_gh_update` (GHASH) 45%, `cee_aesgcm_ctr` (the CTR pass) 34%,
  `RecordProtection.open` 9%. GHASH is the larger half.
- **How GHASH is computed now.** Four blocks are multiplied by H⁴…H¹ and added before one reduction (ADR 0135), each
  product with four carry-less multiplies (low, high and two middle halves). The four-block step is a chain: each
  step's input is the previous step's reduced result, so the reduction's latency is paid every 64 bytes.
- **What OpenSSL and BoringSSL do.** Eight blocks per reduction (H⁸…H¹ stored with the key), each product with three
  multiplies by Karatsuba (the middle term from (a.lo ⊕ a.hi)·(b.lo ⊕ b.hi), with b.lo ⊕ b.hi precomputed), and on
  most targets CTR and GHASH in one loop ("stitched"), so the AES and the carry-less multiplier units run side by side.
- **Measured** (§7): the runtime's own helpers in a C test, against the current seal and open.

## 2. Proposal

1. **H's powers up to eight in the key schedule.** `cee_aesgcm_expand` stores H¹…H⁸ (128 bytes) after the round
   keys: the schedule grows from 304 to 368 bytes (AES-256: 240 + 128; AES-128 uses 176 + 128 of them). lib/std's
   `AesGcmState.schedule` becomes `[u8; 368]` and its Safety comments say 368. The Karatsuba halves (H^i.lo ⊕ H^i.hi)
   are made from the powers when seal or open loads them: eight XORs a call, not stored.
2. **GHASH eight blocks per reduction, by Karatsuba.** A `cee_gh_fold8` step: eight products added into low, middle
   and high, then one reduction. `cee_gh_update` uses it for 128 bytes at a time, then its present four-block and
   one-block steps for what is left. The reduction is unchanged.
3. **One pass on AArch64.** Seal: each 8-block chunk's AES runs while the previous chunk's ciphertext is hashed.
   Open: each chunk is hashed before its AES output overwrites it. The tag is checked after the whole pass; on a
   mismatch the buffer is cleared, as now,, so no unauthenticated plaintext is given back: the caller sees zeros and
   a failure. On x86-64, seal and open keep two passes, now with step 2's GHASH:
   in C, one pass gave nothing there (§7).
4. **No new entry points.** `ceesafe_aes{128,256}gcm_{expand,seal,open}` keep their signatures; only the schedule's
   size changes, and lib/std and the runtime are built together.

## 3. Alternatives considered

- **A. One pass everywhere.** Simpler, one code path. On Zen 2 with clang it is 10% slower than two passes for sealing
  (§7); with gcc the same. Rejected for x86-64 until a hand-scheduled loop (as OpenSSL's `aesni_gcm_encrypt`) shows
  a gain; that is assembly, which the runtime does not have.
- **B. Compute H⁵…H⁸ at each call.** No schedule change, but four field multiplications per record: about 3% of a
  1 KiB record. Rejected: the schedule is private to lib/std and the runtime.
- **C. VAES / VPCLMULQDQ (AVX-512 or AVX2 with 256-bit lanes).** Four blocks per instruction on Ice Lake and Zen 3+.
  A larger gain on those CPUs, none on Skylake-SP or Zen 2, and a third probe. Left for a later ADR.
- **D. A clmul-based reduction (Gueron's, with H stored shifted).** Fewer instructions than the present shift-based
  reduction, but with eight blocks per reduction the reduction is a small part; not measured worth its change.

## 4. Not in this ADR

- AES-CTR's own speed: it is eight blocks wide already.
- ChaCha20-Poly1305 (ceetls ADR 0006 ask C5).
- The 32-bit and big-endian AArch64 paths keep their present code if they cannot take the new one; the portable
  (lib/std) AES-GCM is unchanged.

## 5. Testing

- The cipher corpus program and `tools/aes_gcm_check.py` (the contract suite's cipher step), compiled and
  interpreted: every NIST vector and the random seal/open round trips, with lengths across 128-byte
  boundaries (0–3000 in steps of 7 in the experiment; the suite's own lengths).
- A tampered tag or ciphertext still fails and clears the buffer, at lengths below, at and above 128 bytes.
- Run on the M1 (one pass) and hanan (Zen 2: two passes, gcc 12 and clang 14), and the four CI workflows.

## 6. Questions for the owner

1. Accept §2 as written: eight blocks with Karatsuba everywhere, one pass on AArch64 only? **Recommended: yes.**
2. Release it with ADR 0337 as 0.95.75, or on its own? **Recommended: together**, if this is accepted before 0337's
   release is cut; otherwise the next one.

## 7. Evidence (2026-12-10)

A C test (`#include` of the runtime's AES-GCM section, its helpers unchanged) with three seal/open pairs: the
current `ceesafe_aes128gcm_seal`/`open`; two passes with eight-block Karatsuba GHASH; one pass with the same.
Against the current functions: 0 mismatches in ciphertext, tag and round trip for every length 0–3000 in steps of 7,
and every tampered ciphertext refused. Throughput at 16 KiB, AES-128-GCM, 13-byte AAD, MB/s; open measured as open
followed by a CTR pass that re-encrypts, minus the CTR pass alone:

| | M1 seal | M1 open | Zen 2 gcc 12 seal | open | Zen 2 clang 14 seal | open |
|---|--:|--:|--:|--:|--:|--:|
| now (0.95.74) | 4,012 | 4,396 | 3,094 | 3,074 | 3,540 | 3,554 |
| two passes, 8 blocks, Karatsuba | 5,508 | 6,052 | 3,588 | 3,533 | 4,291 | 4,267 |
| one pass, 8 blocks, Karatsuba | **6,191** | **8,497** | 3,603 | 3,599 | 3,890 | 4,135 |

GHASH alone on Zen 2 over 16 KiB: four per reduction 5,825 (gcc) / 5,830 (clang) MB/s; eight 6,741 / 6,788; eight
with Karatsuba 7,528 / 7,788; four with Karatsuba 5,909 / 6,311. The CTR pass alone: 7,520 / 9,363.

For comparison, OpenSSL 3.6.4 on hanan in ceetls's harness: 3,372 MB/s sending and 3,463 receiving; ceetls on 0.95.74
2,723 and 2,329.

## 8. Implementation (2026-12-10)

- `runtime/hosted/ceesafe_rt_io.c`: `cee_gh_kara`, `cee_gh_keys` (H¹…H⁸ and their Karatsuba halves, made when seal
  or open loads the schedule) and `cee_gh_fold8`; `cee_gh_update` takes eight blocks a reduction, then four, then
  one. `cee_aesgcm_expand` stores eight powers. `cee_aesgcm_seal` and `cee_aesgcm_open` run in one pass under
  `CEE_AESGCM_ARM` and in two elsewhere; `cee_aesgcm_ctr_from` and `cee_aesgcm_finish` are the pieces both share.
- `lib/std/ciphers.cee`: `AesGcmState.schedule` is `[u8; 368]`; the Safety comments say 368 (AES-256) and 304
  (AES-128).
- `tools/aes_gcm_check.py`, unchanged, covers it: the GCM specification's cases, texts around one, four and eight
  blocks and of 4 KiB and 64 KiB, associated data of 0 to 257 bytes, and parity with lib/std's own code for 80 random
  cases to 1 MiB + 17 bytes. 0 problems on the M1 (one pass), under Rosetta (x86-64, two passes) and on hanan (Zen 2,
  gcc 12, two passes).
- ceetls's harness (16 KiB TLS 1.3 records), five alternating runs of each build, medians, MB/s:

  | | 0.95.74 send | ADR 0338 send | 0.95.74 receive | ADR 0338 receive |
  |---|--:|--:|--:|--:|
  | M1, AES-128-GCM | 3,618 | 5,899 (×1.63) | 3,134 | 4,803 (×1.53) |
  | M1, AES-256-GCM | 3,332 | 5,213 (×1.56) | 2,938 | 4,346 (×1.48) |
  | Zen 2, AES-128-GCM | 2,708 | 3,028 (×1.12) | 2,316 | 2,556 (×1.10) |
  | Zen 2, AES-256-GCM | 2,513 | 2,771 (×1.10) | 2,167 | 2,354 (×1.09) |

  ChaCha20-Poly1305, which this does not touch, moved by 1% or less on both.

# ADR 0341 — AES counter mode: `counterMode` on `Aes128` and `Aes256`

- Status: **Accepted** by the owner, 2026-12-11 ("I accept ADR 0341 as recommended."), §6's questions as
  recommended: both key sizes, each call from its counter, released on its own. Proposed the same day.
- Raised by ceeui-e8, which studied moving Marivil off OpenSSL. Marivil's API traffic already runs on ceetls. For
  calls, DTLS runs on ceetls_dtls. AES counter mode is the last thing Marivil needs from OpenSSL: CeeSafeLibs' `srtp`
  calls `EVP_aes_128_ctr` for SRTP's AES-CM, and that is its only use of libcrypto (its HMAC-SHA1 is already lib/std's
  `Sha1`). Written by the ceetls session, at the owner's word, beside ADRs 0329 and 0338.
- Scope:
  - `lib/std/ciphers.cee`: one method on each of `Aes128` and `Aes256`;
  - `runtime/hosted/ceesafe_rt_io.c` and `runtime/include/ceesafe/rt.h`: one function, with
    `src/library/runtime.cee` regenerated;
  - the interpreter's C library model (`src/interpreter/io.cee`);
  - `spec/api/std.md`, the guide and the book's appendix on lib/std.
  - No language, checker or emitter change.
- Release: one release after acceptance, its number agreed with the other sessions.

## 1. Context

- **What SRTP needs.** SRTP's default cipher, AES_CM_128 (RFC 3711 §4.1.1, and SRTP_AES128_CM_HMAC_SHA1_80 as
  DTLS-SRTP negotiates it), is AES in counter mode. Its key stream is E(k, IV), E(k, IV + 1), E(k, IV + 2) and so
  on, where the sum is taken mod 2^128.
  - The 16-byte IV is made per packet from the session salt, the SSRC and the packet index. Its low 16 bits are the
    block counter, so a packet's blocks never carry past them. Every bit of the IV can still be anything.
  - RFC 6188 adds AES_256_CM with the same construction.
- **Why the GCM types cannot stand in.** A GCM counter block is a 12-byte nonce followed by a 32-bit counter that
  starts at 2. `seal` therefore cannot begin at an arbitrary 16-byte IV, and bytes 12–15 of an SRTP IV are not
  free. `Aes128.encryptBlock` (ADR 0329) can stand in, one block and one call at a time: about 75 calls for a
  1,200-byte packet. Outside the runtime it cannot run eight blocks in a row, as GCM's counter pass does.
- **What is already there.** The runtime's GCM code has a counter-mode pass, `cee_aesgcm_ctr_from`. It encrypts
  eight blocks at a time on AES-NI and on ARMv8's AES instructions, picked by the same probe as the GCM types (CPUID
  on x86-64; `sysctl` FEAT_AES on Apple and `getauxval` HWCAP on Linux and Android). lib/std's constant-time software
  AES, `softEncrypt4`, takes four blocks at a time. The new pass needs only a different counter: the whole 16 bytes,
  rather than the last four after a 12-byte nonce.
- **Who else gains.** Every program that needs plain AES-CTR under a protocol that authenticates it some other way.
  Examples are SRTP and SRTCP, ZRTP's media, and AES-CTR-based formats such as encrypted ZIP's AE-2 or an
  application's own encrypt-then-MAC. Today such programs can only link libcrypto.

## 2. Proposal

### 2.1 The method (`lib/std/ciphers.cee`)

```
public struct Aes128 {
    …
    /// XORs `data` with the key stream E(k, counter), E(k, counter + 1), …, the counter being the 16 bytes read as
    /// one big-endian number and wrapping mod 2^128 (NIST SP 800-38A's counter mode, and OpenSSL's AES-CTR).
    /// Encrypting and decrypting are the same call.
    public fn counterMode(borrow this, counter: [u8; 16], data: SliceMut<u8>);
}
public struct Aes256 {
    … the same, fourteen rounds.
}
```

- **On the block types, not a new type.** The key schedule, its wiping on drop (ADR 0197) and the hardware choice
  are already in `Aes128` and `Aes256`. A third pair of types would copy all of them. QUIC's header-protection key
  and an SRTP session key are both "an AES key", so one value serves either use.
- **The whole counter is the caller's.** It is the full 16 bytes with a 128-bit increment, so neither SRTP's split
  (salt ⊕ SSRC ⊕ index ⊕ block counter) nor any other layout is built into lib/std. This matches OpenSSL's
  `EVP_aes_128_ctr`, so srtp's port changes only the call. A protocol that needs a narrower counter (RFC 3686's
  32-bit one for IPsec) keeps its own block count inside the range it allows.
- **In place, no allocation, no `Result`.** This follows the GCM types' `data` and `encryptBlock`'s block. A
  partial last block uses as much of its key-stream block as it needs. Each call starts a fresh stream at
  `counter`; nothing is kept between calls (§6 question 3).
- **The documentation says what it does not do.** Counter mode is unauthenticated: a flipped ciphertext bit flips
  the same plaintext bit. A counter used twice under one key gives away the XOR of the two texts. The doc comment
  therefore says three things:
  - use it only where the protocol authenticates the ciphertext (SRTP's HMAC, an encrypt-then-MAC);
  - never let counter ranges overlap under one key;
  - for data of one's own, use `Aes256Gcm`.

  This is the same wording ADR 0329 gave `encryptBlock`.

### 2.2 The runtime

One function, declared in `rt.h`:

```
void ceesafe_aes_ctr(const uint8_t *schedule, uint32_t rounds, const uint8_t *counter, uint8_t *data,
                     uint64_t length);
```

- **The counter.** It is loaded as two 64-bit halves. Counter blocks are made by a 128-bit add, carrying from the
  low half into the high half. The counter is public, so its arithmetic need not be constant time. It has no branch
  on data and no table indexed by a secret, as in the rest of the AES section.
- **The pass.** It is `cee_aesgcm_ctr_from`'s loop with the new counter blocks: eight blocks through
  `cee_aes_block8`, then single blocks, then a partial block. GCM's own pass keeps its 32-bit counter and is not
  touched. `rounds` other than 14 is taken as 10, as `ceesafe_aes_encrypt_block` does.
- **When it is called.** Only after the probe said yes, as for every function of the section. On a target without
  the section, the function's body is empty.

### 2.3 Without the instructions, and in the interpreter

- **Without the instructions.** lib/std's `counterMode` runs `softEncrypt4` on four counter blocks at a time and
  XORs them in. It uses the same increment, in CeeSafe on two `u64` halves.
- **In the interpreter.** The probe answers 0, so the CeeSafe path runs there. The C library model gains
  `ceesafe_aes_ctr` with 0329's treatment: declared, and never reached while the probe answers 0.

## 3. Alternatives considered

- **A. A separate `Aes128Ctr` type that keeps the stream position between calls** (OpenSSL's `EVP_EncryptUpdate`
  style). It would handle streaming of unaligned pieces, but it carries state and a cursor to get wrong. SRTP, the
  case at hand, encrypts each packet from a fresh IV. A caller that streams can track its own block count with
  whole-block pieces. Left for when someone asks (§6 question 3).
- **B. Only GCM's layout, a 12-byte nonce and a 32-bit counter starting where the caller says.** That would need a
  smaller change to the runtime, but SRTP's IV is 16 bytes with no free 32-bit field. Rejected.
- **C. srtp builds counter mode from `encryptBlock`.** It needs no lib/std change. Its cost is one runtime call
  and one block per 16 bytes, so it gives up the eight-block pipelining, which §7 will measure. The bigger cost is
  that every user of AES-CTR rewrites the same loop outside lib/std's review. Rejected.
- **D. Only AES-128.** ceeui-e8 asked only for AES-128. AES-256 is the same function with fourteen rounds, and
  RFC 6188's AES_256_CM uses it. Offering both costs one method. Recommended: both (question 2).
- **E. Decryption, other modes (CBC, CFB, OFB, XTS).** Counter mode needs only encryption. Nothing asks for the
  others, and CBC needs the inverse cipher. Not in this ADR.

## 4. Not in this ADR

- SRTP itself. It stays in CeeSafeLibs' `srtp`, which moves from `EVP_aes_128_ctr` to `Aes128.counterMode` once a
  release carries this ADR.
- VAES and wider vectors (ADR 0338's alternative C).
- A one-pass CTR + HMAC for SRTP: HMAC-SHA1 is lib/std's `Sha1`, and the two stay separate calls.

## 5. Testing

- **Known answers.** NIST SP 800-38A F.5.1 and F.5.2 (CTR-AES128 encrypt and decrypt) and F.5.5 and F.5.6
  (CTR-AES256). RFC 3711 Appendix B.2 (AES-CM's key stream from its session key and IV). RFC 6188's AES_256_CM test
  vector. Each is run compiled and interpreted, so with the instructions and without.
- **The carry.** Counters ending in 0xFF…FF for the last 1, 7, 8 and 9 blocks before a 64-bit carry and before
  the 2^128 wrap, checked against a 128-bit reference sum. These cover a carry inside an eight-block group and one
  between groups.
- **Agreement with OpenSSL.** A `tools/aes_ctr_check.py`, beside `aes_gcm_check.py`, runs random keys, counters and
  lengths 0–3000 (every length up to 300), plus 64 KiB and 1 MiB + 17 bytes. It compares the result with OpenSSL's
  AES-CTR, and the hardware path with the CeeSafe path.
- **Platforms.** The M1, x86-64 under Rosetta, hanan (Zen 2, gcc 12 and clang 14), and the four CI workflows. On
  the contract suite's cipher step, CI is relied on.
- **The port.** CeeSafeLibs' `srtp` on the new method passes its tests, and ceeui-e8's Marivil call test against
  the MAUI app, before `srtp` drops libcrypto.

## 6. Questions for the owner

1. Accept §2: a `counterMode(counter, data)` method on the block types, with a full 128-bit counter, a runtime
   eight-block pass, and the CeeSafe path elsewhere? **Recommended: yes.**
2. Both `Aes128` and `Aes256`, or `Aes128` only? **Recommended: both.** It is the same code, and RFC 6188's
   AES_256_CM uses the second.
3. Each call starting from `counter` with no kept position, leaving a streaming type (alternative A) for a later
   ADR? **Recommended: yes.**
4. Release on its own as the next release after acceptance, its number agreed with ceeui-e8 and ceevm-d0?
   **Recommended: yes.**

## 7. Evidence

To be filled in during implementation, in the form of ADR 0338 §8. The measurements will be MB/s at 1,200 bytes
(an SRTP packet) and at 16 KiB, on the M1 and on hanan, for four cases:

- `counterMode`;
- a loop of `encryptBlock` calls (alternative C);
- the CeeSafe path;
- OpenSSL 3.6's `EVP_aes_128_ctr`.

For scale: ADR 0338 §7 measured GCM's counter pass alone, which is the same loop, at 7,520 MB/s (gcc 12) and 9,363
MB/s (clang 14) at 16 KiB on Zen 2.

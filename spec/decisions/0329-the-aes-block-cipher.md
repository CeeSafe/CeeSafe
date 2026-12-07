# ADR 0329 — `Aes128` and `Aes256`: the AES block cipher, beside the GCM types

- Status: **Accepted** by the owner, 2026-12-07 ("I accept ADR 0329 as written"): two types, encryption only,
  released as 0.95.68 after 0.95.67. Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, its ADR 0004 §2.5 and §4
  question 2, accepted by the owner as written). ceetls's stage 4b, QUIC, waits on it.
- Scope:
  - `lib/std/ciphers.cee` (two new types, `Aes128` and `Aes256`);
  - `runtime/hosted/ceesafe_rt_io.c` and `runtime/include/ceesafe/rt.h` (two functions; `src/library/runtime.cee`
    regenerated);
  - the interpreter's C library model (`src/interpreter/io.cee`);
  - `spec/api/std.md`, the guide and the book's Appendix on lib/std.
  - No language, checker or emitter change.

## 1. Context

- **lib/std has AES only inside GCM.** ADR 0135 gave `Aes256Gcm` and ADR 0305 gave `Aes128Gcm`. Each one runs on
  the CPU's AES instructions where there are any, and on constant-time CeeSafe where there are none. Neither one
  exposes the block cipher on its own.
- **QUIC needs one AES block per packet.** QUIC's header protection for its AES suites (RFC 9001 §5.4.3) is
  AES-ECB of one 16-byte sample, taken from the packet's ciphertext under the header-protection key. The output
  masks the first byte and the packet number.
  - The sample is any 16 bytes. GCM's counter blocks are a 12-byte nonce followed by a 32-bit counter. No call to
    `seal` encrypts an arbitrary block, so the GCM types can't produce this mask.
  - The suites involved are TLS_AES_128_GCM_SHA256 and TLS_AES_256_GCM_SHA384. Every QUIC stack offers
    TLS_AES_128_GCM_SHA256 by default, so a QUIC peer can't decline AES.
- **What ceetls does today:** it calls no C for its cryptography, and lib/std is where its AES comes from
  (ceetls's ADR 0001 §6). Writing a bitsliced AES in ceetls would take about a week. It would be much slower than
  the instructions and would sit outside lib/std's constant-time review: the same reasons ADR 0305 gave for not
  putting AES-128 in CosmoStore.

## 2. Proposal

### 2.1 `Aes128` and `Aes256` (`lib/std/ciphers.cee`)

```
public struct Aes128 {
    public fn create(key: Slice<u8>) -> Aes128?;                  // null unless the key is 16 bytes
    public fn encryptBlock(borrow this, block: borrow mut [u8; 16]);
    drop;                                                         // the schedule wiped (ADR 0197)
}
public struct Aes256 {
    public fn create(key: Slice<u8>) -> Aes256?;                  // null unless the key is 32 bytes
    public fn encryptBlock(borrow this, block: borrow mut [u8; 16]);
    drop;
}
```

- **Only encryption, one block at a time.** QUIC needs nothing more. Decryption would need the inverse
  schedule and the inverse S-box in both paths, and nothing asks for it (question 2).
- **The block is changed in place.** This is the same convention as the GCM types' `data`. There is no allocation
  and no `Result`.
- **The documentation says what the type is for.** It is a primitive for protocols that specify a single AES block
  (header protection, key wrapping, CMAC built by the caller). It is not a way to encrypt data: for that, use
  `Aes256Gcm`. ECB over a message leaks which of its blocks are equal.

### 2.2 The state

Each type holds the private `AesGcmState` that the GCM types already use: the schedule, `hardware` and `rounds`.
`h0` and `h1` stay zero.

- `create` expands the key exactly as `Aes128Gcm.create` and `Aes256Gcm.create` do, through `hardExpand` or
  `softExpand`, without computing the GHASH powers. Those come after the round keys in the schedule (from byte 176
  or 240), so the block cipher never reads them.
- `drop` wipes the schedule with `Secret.wipe`, as the GCM types' `drop` does.

### 2.3 Two runtime functions

- **`ceesafe_aes_encrypt_block(const uint8_t *schedule, uint32_t rounds, uint8_t *block)`** is one call to the
  existing `cee_aes_block` (AES-NI on x86-64, `aese`/`aesmc` on AArch64), behind `CEE_AESGCM_TARGET`. It is called
  only after `ceesafe_aes256gcm_available()` has said 1, as the GCM functions are. Elsewhere it does nothing.
- **The key expansion needs no new runtime function.** `ceesafe_aes128gcm_expand` and `ceesafe_aes256gcm_expand`
  already write the round keys first. The GHASH powers they also write cost one block encryption and a few
  multiplies, once per key.
- That is one exported function, plus its declaration in `rt.h`. `src/library/runtime.cee` is regenerated on top of
  88ae432b, which regenerated it last.

### 2.4 Without the instructions

`softEncrypt4` encrypts four blocks in constant time. `encryptBlock` copies its block into the first 16 bytes of a
64-byte buffer whose other 48 are zero, runs `softEncrypt4`, and copies the first 16 bytes back. That is one call
of the existing code: no new table and no new branch on secret data. The three extra blocks waste time, but only on
CPUs without AES instructions, which is the case the fallback is for.

### 2.5 The interpreter

Its C library model gains `ceesafe_aes_encrypt_block`. `available` already answers 0 in the interpreter, so the
model is never reached. Like the GCM functions, it exists so that a program which names the function still loads.

## 3. Alternatives considered

- **`AesGcm.encryptBlock` on the existing types.** This would avoid two new types, but QUIC's header-protection key
  is not the packet key. A GCM value built just for its block cipher would carry a GHASH key nobody uses and the
  wrong name.
- **`Aes` taking 16 or 32 bytes.** This would mean one type, but the GCM types are split by key size (ADR 0305
  question 1), and the same split keeps the API predictable.
- **`encryptBlocks(SliceMut<u8>)`, i.e. ECB over many blocks.** A bulk ECB API is the API people misuse. QUIC encrypts
  one sample per packet; the hardware path already runs one block in a few cycles.
- **AES in ceetls.** Rejected in §1, as AES-128 in CosmoStore was in ADR 0305.

## 4. Not in this ADR

- Decryption (`decryptBlock`) and AES-192.
- CTR, CBC, CMAC, key wrap (RFC 3394) and other modes. Each can be built on `encryptBlock` by its user, or asked
  for in an ADR of its own.
- ChaCha20 as a bare stream, which QUIC's ChaCha20 suite uses for header protection. ceetls already has it.

## 5. Testing

- **FIPS 197's known answers:** Appendix C.1 (AES-128) and C.3 (AES-256), together with the Appendix A key
  expansions checked through a block.
- **NIST AESAVS:** the GFSbox, KeySbox, VarKey and VarTxt ECB vectors for 128- and 256-bit keys, encryption only.
  These are generated into `run-pass/aes-block.cee`, which runs compiled and interpreted.
- **Both paths for every vector:** the instructions, and the CeeSafe fallback through a copy of `ciphers.cee` whose
  probe answers 0, as `tools/aes_gcm_check.py`'s parity program does. The parity program runs for arm64 and for
  x86-64 under Rosetta.
- **RFC 9001 Appendix A's header-protection samples:** the client Initial's mask (sample `d1b1c98dd7689fb8ec11d242
  b123dc9b` under the `hp` key, giving `437b9aec36`) as a `run-pass` case.
- **The cross-check:** OpenSSL's AES-ECB (through `cryptography`) agrees on 300 random keys and blocks for each size.
- **`check-fail/aes-block-arguments.cee`:** a block that is not `[u8; 16]`, and a `create` result used without
  handling null.
- **`tools/wipe_check.py`** gains `aes128block` and `aes256block`. The sanitizer, leak and fault tests run as for
  the GCM types, and the contract tests run before the release.

## 6. Questions for the owner

1. Two types, `Aes128` and `Aes256`, beside the GCM types (recommended), or one `Aes` of either key size?
2. Encryption only (recommended), or `decryptBlock` too?
3. Release it as the next patch after 0.95.67 (ADRs 0327 and 0328), 0.95.68 (recommended, as ADR 0305's was)?

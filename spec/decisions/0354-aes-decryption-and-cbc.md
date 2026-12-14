# ADR 0354 — AES decryption and CBC: `decryptBlock`, `cbcEncrypt`, `cbcDecrypt` and `Pkcs7`

- Status: **Accepted** by the owner, 2026-12-14 ("Yes, I accept ADR 0354 as recommended"), §6's questions as
  recommended: methods on `Aes128` and `Aes256`, the chaining value returned, `Pkcs7` for 16-byte blocks, released
  as the next free patch. Proposed the same day; the owner chose its scope ("Yes, go ahead and write ADR 0354"): the
  inverse block cipher, plus CBC with PKCS#7. ADR 0353 is CeeVPS's.
- Raised by cee-whatsapp (`~/dev/CeeSafeApps/cee-whatsapp/CEESAFE_FINDINGS.md`, F2, found with ceesafec 0.95.90;
  repro `repros/f2-aes-decrypt/main.cee`, N0200 on `decryptBlock`), passed on by the "Merge request" session with
  the owner's approval. Revisits ADR 0329 §4 ("Decryption (`decryptBlock`)") and §6 question 2.
- Scope:
  - `lib/std/ciphers.cee`: three methods on each of `Aes128` and `Aes256`, and a new `Pkcs7`;
  - `runtime/hosted/ceesafe_rt_io.c` and `runtime/include/ceesafe/rt.h`: two functions, with
    `src/library/runtime.cee` regenerated;
  - the interpreter's C library model (`src/interpreter/io.cee`);
  - `spec/api/std.md`, the book's Appendix C (`tools/gen_appendix_c.py`).
  - No language, checker or emitter change.

## 1. Context

- **lib/std's AES only goes forwards.** `Aes128` and `Aes256` (ADR 0329) encrypt one block, and `counterMode`
  (ADR 0341) needs only the forward cipher. ADR 0329 left decryption out because nothing asked for it: decryption
  needs the inverse S-box and InvMixColumns in the constant-time code, and the inverse round keys on the CPU's
  instructions.
- **CBC needs it.** AES-256-CBC with PKCS#7 padding carries Signal's message bodies (`WhisperMessage`) and WhatsApp's
  media. Encrypting CBC can be built on `encryptBlock`; decrypting cannot.
  - In both protocols an HMAC-SHA256 over the ciphertext is checked before anything is decrypted, so CBC's lack of
    authentication and padding-oracle attacks are the protocol's concern, which it has met.
  - The same holds for other formats a CeeSafe program may need to read: PDF's and ZIP's AES encryption, JWE's
    `A256CBC-HS512`, the TLS 1.2 CBC suites an older peer offers.
- **What cee-whatsapp does today:** a constant-time AES inverse cipher of its own, in safe CeeSafe, in
  `pkgs/wa_crypto`. It is slow beside the instructions and outside lib/std's constant-time review: the reasons
  ADR 0329 gave against AES in ceetls.

## 2. Proposal

### 2.1 The methods (`lib/std/ciphers.cee`)

On each of `Aes128` and `Aes256`, beside `encryptBlock` and `counterMode`:

```
/// Decrypts `block` in place: the inverse of `encryptBlock`.
public fn decryptBlock(borrow this, block: borrow mut [u8; 16]);

/// CBC (NIST SP 800-38A §6.2) in place, from `iv`: each block XORed with the previous ciphertext block (the first
/// with `iv`) and encrypted. The block to give as `iv` to a call over the data that follows; null, and `data`
/// unchanged, unless `data.length` is a multiple of 16.
public fn cbcEncrypt(borrow this, iv: [u8; 16], data: SliceMut<u8>) -> [u8; 16]?;

/// The inverse of `cbcEncrypt`, in place. The block to give as `iv` to a call over the data that follows (the last
/// ciphertext block, which this call overwrites); null, and `data` unchanged, unless `data.length` is a multiple
/// of 16.
public fn cbcDecrypt(borrow this, iv: [u8; 16], data: SliceMut<u8>) -> [u8; 16]?;
```

- **No padding inside.** The calls take whole blocks. Padding is `Pkcs7`'s (§2.2), so a format with other padding
  (none, zeros, ciphertext stealing) can still use them.
- **A length that is not whole blocks is null, not a panic.** A ciphertext's length comes from the network, and a
  malformed one must be a refusal the program handles.
- **The chaining value comes back.** A file or a media stream can be done in parts of any multiple of 16 bytes,
  each call taking the block the last one returned, without the caller copying a ciphertext block aside before it
  is overwritten.
- **The documentation says what CBC is not.** It does not authenticate: a changed ciphertext block garbles its own
  plaintext block and flips chosen bits of the next one. Use it only to read and write formats that specify it and
  check a MAC over the ciphertext first. For data of one's own, `Aes256Gcm`. The `iv` must be unpredictable for
  each message under a key (SP 800-38A Appendix C); `Random.fill` gives one.

### 2.2 `Pkcs7` (`lib/std/ciphers.cee`)

```
/// PKCS#7 padding for 16-byte blocks (RFC 5652 §6.3), as CBC uses it.
public struct Pkcs7 {
    /// Appends 1 to 16 bytes, each the count, so that `data`'s length becomes a multiple of 16.
    public fn pad(data: borrow mut Vector<u8>) -> Result<void, AllocError>;
    /// The length of `data` without its padding; null unless `data` is a non-empty multiple of 16 bytes whose last
    /// byte `n` is 1 to 16 and whose last `n` bytes are each `n`.
    public fn unpaddedLength(data: Slice<u8>) -> usize?;
}
```

- **`unpaddedLength` is constant time in the last block.** It reads all 16 of its bytes and combines the checks
  with masks, so its time does not say which byte was wrong. The length it returns is what the caller truncates to,
  and so not a secret it keeps.
- It takes a `Slice<u8>` and returns a length, so it allocates nothing and works on a `Vector`, an array or part of
  a buffer: `data.truncate(Pkcs7.unpaddedLength(data[..]) ?? { return Err(…); })`.

### 2.3 The runtime

Two functions, declared in `rt.h`:

```
void ceesafe_aes_cbc_encrypt(const uint8_t *schedule, uint32_t rounds, uint8_t *iv, uint8_t *data, uint64_t length);
void ceesafe_aes_cbc_decrypt(const uint8_t *schedule, uint32_t rounds, uint8_t *iv, uint8_t *data, uint64_t length);
```

- **`iv` in and out.** Each reads the 16 bytes at `iv` and leaves there the chaining value for the next call. lib/std
  checks the length before the call; the runtime takes whole blocks only.
- **Encrypting** is one `cee_aes_block` per block, one after another: CBC encryption cannot run blocks side by side.
- **Decrypting** derives the inverse round keys once per call, into a local array: on x86-64 `_mm_aesimc_si128` of
  round keys 1 to `rounds - 1`, used in reverse with `_mm_aesdec_si128` and `_mm_aesdeclast_si128`; on AArch64
  `vaesimcq_u8`, with `vaesdq_u8` and `vaesimcq_u8` in the rounds. Then eight blocks at a time, as `cee_aes_block8`
  runs eight forwards, then single blocks. The local keys are wiped with `ceesafe_wipe` before the call returns.
- **`decryptBlock` is `cbcDecrypt` of one block with a zero `iv`**, so no third function: D(C) XOR 0 is D(C).
- As in the rest of the section: called only after the probe said yes; `rounds` other than 14 is taken as 10; no
  branch on data and no table indexed by a secret; an empty body on a target without the instructions.

### 2.4 Without the instructions, and in the interpreter

- **`softDecrypt4`** decrypts four blocks at once in place, with the same round keys `softExpand` wrote (the
  straightforward inverse cipher of FIPS 197 §5.3 needs no other schedule): AddRoundKey with the last key, then
  InvShiftRows, InvSubBytes, AddRoundKey and InvMixColumns, rounds in reverse.
  - **InvSubBytes reuses the S-box circuit.** S(x) = A(x⁻¹) ⊕ 0x63, so S⁻¹(y) = A⁻¹(S(A⁻¹(y ⊕ 0x63)) ⊕ 0x63): the
    inverse affine map A⁻¹, which is XORs of the eight bit planes, around `softSubBytes`'s existing Boyar–Peralta
    circuit. No new non-linear code and no table.
  - **InvMixColumns** multiplies by 0x0e, 0x0b, 0x0d and 0x09 through `softXtime`, whose reduction is a mask.
- **`cbcDecrypt`** runs `softDecrypt4` on four ciphertext blocks at a time (they are independent), then XORs.
  **`cbcEncrypt`** runs one block at a time in the first slot of `softEncrypt4`, as `encryptBlock` does.
  **`decryptBlock`** is the first slot of `softDecrypt4`. Every buffer that held key-dependent bytes is wiped.
- **The interpreter** answers 0 to the probe, so this code runs there. Its C library model gains the two runtime
  functions with ADR 0329's treatment: declared, never reached.

## 3. Alternatives considered

- **`decryptBlock` alone,** with CBC left to its users. It answers F2, but each user rewrites the chaining, the
  padding and its checks, and on the instructions a block at a time derives the inverse keys for each block and
  cannot run eight side by side.
- **An `Aes256Cbc` type** (F2's second suggestion). CBC is a mode of the same key, as counter mode is; ADR 0341 put
  `counterMode` on `Aes128` and `Aes256`, and one value per key keeps one schedule and one wipe.
- **Padding inside the calls** (`cbcEncryptPadded`, returning a `Vector`). It allocates, ties CBC to one padding,
  and hides the check whose failure the caller must handle.
- **An inverse S-box circuit of its own** (Canright's, or a combined forward and inverse one). Smaller per byte,
  but it is new non-linear code to review; the affine sandwich reuses the reviewed circuit at the cost of two
  linear layers, only on CPUs without the instructions.
- **Inverse round keys stored in the schedule at `create`.** It would save some 13 `aesimc` per call, but grow
  every `Aes128` and `Aes256`, and their GCM state, for programs that never decrypt.

## 4. Not in this ADR

- AES-192, and ECB over many blocks (ADR 0329 §3).
- Other modes: CBC with ciphertext stealing, CFB, OFB, XTS, CMAC, key wrap (RFC 3394).
- `decrypt` on the GCM types beyond `open`, and any authenticated CBC construction (encrypt-then-MAC as one call).
- Padding other than PKCS#7, and PKCS#7 for block sizes other than 16.

## 5. Testing

- **Known answers:** FIPS 197 Appendix C.1 and C.3 backwards; NIST SP 800-38A F.2.1, F.2.2, F.2.5 and F.2.6
  (CBC-AES128 and CBC-AES256, encrypt and decrypt).
- **The oracle:** OpenSSL's AES-ECB and AES-CBC through Python's `cryptography`, checked first against those
  vectors, generating `run-pass/aes-cbc.cee` (`tools/oracles/gen_aes_cbc_cases.py`): `decryptBlock` of the
  VarTxt and VarKey cases of `run-pass/aes-block.cee`, CBC of 0 to 8 blocks and of 100 random lengths per key size,
  a message done in parts whose returned chaining values are fed back, and lengths that are not whole blocks (null,
  data unchanged).
- **`Pkcs7`:** padding of every length 0 to 33 against `cryptography`'s `PKCS7(128)`; `unpaddedLength` refusing an
  empty slice, a partial block, a last byte of 0 and of 17 to 255, and each single wrong padding byte.
- **Both paths for every case,** through `tools/aes_gcm_check.py`'s copy of `ciphers.cee` whose probe answers 0:
  arm64, x86-64 under Rosetta, and interpreted, with `--check-leaks`; ASan and UBSan.
- **`check-fail/aes-cbc-arguments.cee`:** a block that is not `[u8; 16]`, a chaining value used without handling
  null, an IV of the wrong type.
- **`tools/wipe_check.py`** sees `ceesafe_wipe` after the last use of the runtime's inverse keys and of
  `softDecrypt4`'s buffers, at -O0, -O2, -O3 and -O2 -flto.
- **A fault sweep** over `Pkcs7.pad` (`tests/support/fault/`), and cee-whatsapp's own Signal and media vectors,
  run by that session against the release.

## 6. Questions for the owner

1. The three methods on `Aes128` and `Aes256` (recommended, as `counterMode` is), or a separate `Aes256Cbc` type?
2. `cbcEncrypt` and `cbcDecrypt` return the chaining value, null for a partial block (recommended), or a `bool`
   with the caller keeping the last ciphertext block?
3. `Pkcs7` for 16-byte blocks only (recommended), or with a block size?
4. Release it as the next free patch after 0.95.92 and ADR 0353's release (recommended), on its own?

## 7. Implementation (2026-12-14)

- **lib/std** (`lib/std/ciphers.cee`):
  - `decryptBlock`, `cbcEncrypt` and `cbcDecrypt` on `Aes128` and `Aes256`, through `blockDecrypt`,
    `blockCbcEncrypt` and `blockCbcDecrypt`, beside `blockEncrypt` and outside the "With the CPU's instructions"
    section.
  - Without the instructions: `softDecrypt4` (§2.4) and `softInverseAffine`, the map L(y) = A⁻¹(y XOR 0x63) as three
    rotations of the byte and a constant. InvSubBytes is `softInverseAffine`, `softSubBytes` and `softInverseAffine`
    again. InvMixColumns is the forward column step after the x² pre-step (§2.4). Both identities were checked
    over every byte and 2000 random columns in Python before they were written.
  - `Pkcs7`, as §2.2.
- **The runtime** (`ceesafe_rt_io.c`, `rt.h`): `ceesafe_aes_cbc_encrypt` and `ceesafe_aes_cbc_decrypt`.
  - Decryption uses the equivalent inverse cipher. On x86-64 that is `aesdec` and `aesdeclast`. On AArch64 it is
    `aesd` with `aesimc` before each later round, whose keys go through `aesimc` too.
  - It runs eight blocks side by side (`cee_aes_unblock8`, named variables as in `cee_aes_block8`).
  - The decryption keys and the blocks are wiped with `ceesafe_wipe` before the call returns.
  - `src/library/runtime.cee` and `sources.cee` are regenerated.
- **The interpreter** (`src/interpreter/io.cee`) models both functions as `PuPPs:-`: never reached while the probe
  answers 0.
- **Tests:**
  - **Corpus, run-pass:** `run-pass/aes-cbc.cee` is generated by `tools/oracles/gen_aes_cbc_cases.py`. The oracle is
    OpenSSL through `cryptography`, checked first against FIPS 197 C.1 and C.3, SP 800-38A F.2.1, F.2.2, F.2.5 and
    F.2.6, and RFC 5652 §6.3. The program has 85 lines:
    - decryptBlock of 7 blocks;
    - CBC of SP 800-38A's two texts and of 0, 1, 2, 4, 8 and 9 blocks for each key size;
    - a text done in parts for each key size;
    - four partial lengths refused;
    - padding of 0 to 33 bytes, and 24 `unpaddedLength` cases (a wrong bit in each byte of a full padding block
      among them).
    It passes compiled, interpreted with `--check-leaks`, and under ASan and UBSan. Interpreted it takes some
    10 s alone, so it has `// interp-timeout: 180`, as the corpus's other long programs do.
  - **Corpus, check-fail:** `check-fail/aes-cbc-arguments.cee` checks:
    - a short block, and a block declared with `let`;
    - an IV of 12 bytes;
    - the returned optional given as an IV;
    - `unpaddedLength`'s optional used as a number.
  - **`tools/aes_gcm_check.py`:** a fifth step runs the same program with the long list against OpenSSL. Each block
    and text goes through lib/std and through the copy whose probe answers 0. The list is gen_aes_block_cases's 1243
    blocks decrypted, and 86 texts: 0 to 40 blocks and 4096 blocks (64 KiB) for each key size, plus SP 800-38A's.
    It ran for arm64 (`aesd`) and x86-64 under Rosetta (AES-NI) with 0 problems.
  - **`tools/wipe_check.py`:** gains `aes256cbc`, with 28 builds and 0 problems.
  - **`tests/support/fault/pkcs7-sweep.cee`:** 22 of 22 failure points handled.
- **Documentation:** `spec/api/std.md` (`ceesafec doc`), the book's Appendix C row (`tools/gen_appendix_c.py`), and
  ROADMAP.
- **Deviation from §5:** the runtime's own wipe of its decryption keys is not one of `wipe_check.py`'s analyses.
  It is a call of `ceesafe_wipe`, which is out of line (`noinline`), so the compiler cannot drop it.

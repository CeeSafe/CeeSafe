# ADR 0337 — Sha256 on the CPU's SHA-256 instructions

- Status: **Accepted** by the owner, 2026-12-10 ("Yes, I accept ADR 0337 as recommended"), §6's questions as
  recommended. Proposed the same day.
- Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, docs/decisions/0006-x86-performance.md, ask C3). Its owner accepted
  that ADR on 2026-12-09, and with it the rule that compiler and library work found on the way goes to a CeeSafe ADR.
  ADR 0089 §4 set "SHA-256 … by instruction (SHA-NI, ARMv8 SHA2)" aside for a later ADR; this is that ADR, and it
  follows ADR 0089's mechanism.
- Scope: `lib/std/checksums.cee` (`Sha256.update`), `runtime/hosted/ceesafe_rt_io.c` and `runtime/include/ceesafe/rt.h`
  (two functions), the interpreter's C library model (`src/interpreter/io.cee`). No language, checker or emitter
  change. Every result is unchanged.
- Release: one release after acceptance, its number agreed with the other sessions.

## 1. Context

- **What it costs today.** `Sha256` is FIPS 180-4's compression written in CeeSafe: 64 rounds of rotations and adds,
  with a 64-word schedule in an array. TLS 1.3 runs it all through a handshake: the transcript hash, and HKDF's and
  HMAC's many short inputs. In ceetls's profile of resumed handshakes on x86-64 (ceetls ADR 0006 §1.2), SHA-256 is
  18% of the time; in full P-256 handshakes, 5%.
- **What the CPU offers.**
  - **x86-64:** the SHA extensions (`sha256rnds2`, `sha256msg1`, `sha256msg2`): AMD since Zen (2017), Intel since
    Goldmont (2016) and in its cores from Ice Lake and Rocket Lake (2019–2021). With SSSE3 and SSE4.1 for the shuffles.
  - **AArch64:** the SHA2 extension (`sha256h`, `sha256h2`, `sha256su0`, `sha256su1`), part of the ARMv8 Cryptography
    Extension: every Apple arm64 CPU, Graviton, Ampere, and most Cortex-A cores.
- **What stops lib/std using it** is what stopped `Crc32c` (ADR 0089 §1): CeeSafe has no intrinsics, neither baseline
  target guarantees the instructions, and lib/std reaches the machine only through the runtime.
- **Measured** (§7): the compression function in C, portable against the instructions, FIPS 180-4's vectors and 300
  random messages giving the same digests; then ceetls's benchmark harness, its generated C changed so that
  `Sha256.compress` calls the instruction version, five alternating 2-second runs of each, medians.

  | | M1 (Apple clang 21) | AMD Zen 2 (gcc 12, one core pinned) |
  |---|---:|---:|
  | one 64-byte block, portable C | 299 ns | 217 ns |
  | one 64-byte block, the instructions | **47 ns** (×6.4) | **39 ns** (×5.5) |
  | TLS 1.3 resumption, client / server | **×1.30 / ×1.30** | **×1.18 / ×1.17** |
  | full handshake with P-256, client / server | ×1.11 / ×1.24 | ×1.04 / ×1.13 |
  | full handshake with RSA-2048, client / server | ×1.16 / ×1.02 | ×1.10 / ×1.02 |

  Resumption reaches 8,300 a second on the M1, above OpenSSL 3.6.4's 8,123 in the same harness.

## 2. Proposal

### 2.1 Two runtime functions (`ceesafe_rt_io.c`, declared in `rt.h`)

| Function | Does |
|---|---|
| `uint32_t ceesafe_sha256_available(void)` | 1 when the CPU has the instructions, else 0. Asked once per process, then a relaxed atomic load (as `ceesafe_crc32c_available`) |
| `void ceesafe_sha256_compress(uint32_t *state, const uint8_t *blocks, uint64_t count)` | compresses `count` 64-byte blocks into the eight words of `state`, in order |

- **How the CPU is asked**, with no helper library (as ADR 0089 §2.1):
  - x86-64: `cpuid` leaf 7, subleaf 0, EBX bit 29 (SHA), and leaf 1, ECX bits 9 (SSSE3) and 19 (SSE4.1); `__cpuidex`
    on MSVC;
  - AArch64, where the compiler's target already has it (`__ARM_FEATURE_SHA2`): yes;
  - AArch64 macOS otherwise: `sysctlbyname("hw.optional.arm.FEAT_SHA256")`;
  - AArch64 Linux: `getauxval(AT_HWCAP) & HWCAP_SHA2` (bit 6);
  - Windows ARM64: `IsProcessorFeaturePresent(PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE)`;
  - anything else (CosmoOS userland, other systems or architectures): 0, and lib/std's own code.
- **How the instructions are reached:** compiler intrinsics in one function with a target attribute, as the AES-GCM
  section does (`CEE_AESGCM_TARGET`): `target("sha,ssse3,sse4.1")` on x86-64, `target("sha2")` (or `+sha2`) on
  AArch64; MSVC's intrinsics. So no file needs a `-msha` or `+sha2` flag, and the rest of the runtime is built for the
  baseline.
- **Many blocks per call.** `update` passes every whole block of its slice in one call, so a long input pays one call
  and one probe, and the state stays in two vector registers between blocks.
- **Contract** (AGENTS.md, a small C adapter behind a documented one): reads `blocks[0..64·count)` and reads and writes
  `state[0..8)` during the call only, keeps no pointer, allocates nothing, cannot fail. `@effects()`.

### 2.2 `Sha256.update` (`lib/std`)

`update` asks `ceesafe_sha256_available()`. On 1, it compresses a completed partial block and then all whole blocks
of the slice through `ceesafe_sha256_compress`, in one `unsafe` call each (the safety comment: the runtime reads at
most `64·count` bytes of the slice and the eight words of the state, during the call). On 0 it runs `compress` as
today. `Sha256`'s fields, `create`, `finish` and `of` are unchanged, and so `HmacSha256` gains with no change of its
own. `Sha1` is unchanged (§4).

### 2.3 Constant time

Neither path branches on, or indexes memory by, the data: lib/std's `compress` uses rotations and adds and a fixed
schedule, and the instructions have fixed latencies. The probe's answer is the same for every message. So the choice
of path does not depend on a secret, and HMAC keys keep the timing they have today.

### 2.4 The interpreter

Its C library model answers `ceesafe_sha256_available` with 0, so interpreted programs run lib/std's own code, as on a
CPU without the instructions. `ceesafe_sha256_compress` is modelled all the same, so no call can fault. Outputs are
the same in both.

## 3. Alternatives considered

- **A. Intrinsics in the language** (ADR 0089's alternative A). Still not needed for one hash; lib/std could move onto
  them later without an API change.
- **B. Compile-time selection only** (`#if __SHA__` / `__ARM_FEATURE_SHA2`). No probe, but a default x86-64 build would
  never use the instructions: only macOS arm64 would gain, and hanan's ×1.17 would be lost.
- **C. A faster portable `compress`** (the schedule in 16 rotating words, no bounds checks through `unsafe`). Perhaps
  ×1.3, against ×5.5–6.4, and still the code CPUs without the instructions run. Not ruled out as a later change.
- **D. A field in `Sha256` for the probe's answer**, set in `create` (as `AesGcmState.hardware`). It saves one relaxed
  load per `update`, which costs about a nanosecond, and changes the struct's size. Not worth it.

## 4. Not in this ADR

- **SHA-1** by the same instructions (x86-64's `sha1rnds4`, AArch64's SHA1 extension). It is ADR 0089's other half,
  and nothing here is waiting on it.
- **SHA-512** by instruction (AArch64's SHA512 extension, on the M1; x86-64's `vsha512*`, only on 2024 and later
  Intel cores). lib/std has no `Sha512`; ceetls has its own (ceetls `src/crypto/sha512.cee`).
- **Several messages at once** (multi-buffer SHA-256 on AVX2), for servers hashing many connections together.

## 5. Testing

- **The corpus:** `run-pass/checksums.cee` (generated by `tools/oracles/gen_checksum_cases.py`, expectations from
  Python's `hashlib`) covers lengths around every block boundary and incremental feeds that start at odd offsets.
  Compiled, it now runs the instructions on any CPU that has them; interpreted, lib/std's own code. Both must print
  the oracle's lines. Its SHA-256 cases gain lengths of 55, 56, 63, 64, 119, 120 and 4,096 + 1 bytes, and feeds that
  split a long input into pieces of 1, 63 and 65 bytes, if they are not already there.
- **Parity:** a program holding `Sha256` and a copy of lib/std's `Sha256` whose probe answers 0, as
  `tools/aes_gcm_check.py`'s parity program does for AES-GCM: random inputs of 0 to 1 MiB + 17 bytes, fed whole and in
  random pieces, give the same digests and the same `HmacSha256` codes. Run for this machine and, on Apple silicon,
  for x86-64 under Rosetta (Rosetta translates SHA-NI; if it does not, the x86-64 run is on hanan or CI).
- **The runtime functions alone:** 200,000 random block counts and states against a portable compression, on arm64
  (Apple clang, with and without `__ARM_FEATURE_SHA2`) and x86-64 (gcc 12 and clang 14).
- **Strict warnings:** `ceesafe_rt_io.c` compiles under c-backend.md §1's set with `-Werror` on Apple clang, gcc and
  clang.
- **Not covered by a machine here:** MSVC (x64, ARM64) and AArch64 Linux, as for ADR 0089; CI's Windows job builds
  and runs the corpus there.

## 6. Questions for the owner

1. **Mechanism:** runtime functions with a run-time probe, as ADR 0089 does for `Crc32c`. ***Recommended.***
2. **SHA-1 in the same ADR?** ***Recommended: no.*** Nothing measured asks for it; it can follow the same way.
3. **Release:** in the next ceesafec, alone or with whatever is ready. ***Recommended: whichever comes first.***
   ceetls adopts it with no code change: it uses lib/std's `Sha256` and `HmacSha256`.

## 7. Evidence (2026-12-10)

- **The compression function in C** (portable, as lib/std's code compiles; and the instruction versions for x86-64
  and AArch64): FIPS 180-4's "", "abc", the 448-bit and the 896-bit messages and 300 messages of 0 to 100,000 bytes
  give the same digests on both paths; "abc" is `ba7816bf…f20015ad`. On the M1, Apple clang 21 `-O2`; on hanan (AMD
  Ryzen 5 PRO 3600, Zen 2), gcc 12.2 and clang 14 at `-O2`, one core pinned.
- **ceetls's harness** (`tools/bench/ceetls`, ceetls main c43bb4d, ceesafec 0.95.74): its C from `ceesafec build
  --emit c`, built twice, unchanged and with `ceeM_6Sha256_compress`'s body replaced by a call to the instruction
  version. Five alternating 2-second runs of `resume`, `handshake-ecdsa` and `handshake-rsa` each; the medians are
  §1's table. On hanan, `taskset -c 2`; on the M1, load average 3 to 5.

## 8. Implementation (2026-12-10)

- `runtime/hosted/ceesafe_rt_io.c`: `ceesafe_sha256_available` (CPUID leaf 7's SHA bit with SSSE3 and SSE4.1;
  `__ARM_FEATURE_SHA2`, `hw.optional.arm.FEAT_SHA256`, `HWCAP_SHA2` or `PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE`, asked
  once) and `ceesafe_sha256_compress`, by intrinsics under a target attribute; `rt.h` declares both.
- `lib/std/checksums.cee`: `Sha256.update` passes a completed partial block, then all whole blocks in one call, to
  the runtime where it answers 1; elsewhere, and in the interpreter (whose model answers 0 and computes FIPS 180-4's
  compression should it be called), lib/std's own code runs as before.
- `tools/sha256_check.py`, the contract suite's `sha256` step: lib/std's `Sha256` and `HmacSha256` against a copy
  whose probe answers 0 and against Python's `hashlib`/`hmac`, 40 messages to 1 MiB + 17 bytes, whole and in random
  pieces, native and x86-64 under Rosetta (which has no SHA extensions: lib/std's own code). Passed on the M1
  (SHA2) and on hanan (Zen 2, SHA-NI); a run told to expect wrong digests failed, as it must.
- The runtime's compression alone against portable C: 200,000 random block counts with no mismatch on arm64 (with and
  without `__ARM_FEATURE_SHA2`) and x86-64 (gcc 12, clang 14). Strict compile clean with Apple clang, gcc 16 and
  clang 14.
- ceetls's harness, five alternating runs of each build, against 0.95.74: resumption ×1.29 / ×1.29 on the M1 and
  ×1.17 / ×1.17 on Zen 2; P-256 handshakes ×1.10 / ×1.24 and ×1.04 / ×1.12; RSA-2048 ×1.17 / ×1.03 and
  ×1.10 / ×1.02 (client / server).
- The contract suite with the release chain from stage 0 0.95.10: every step passed (fortify, io_uring and the
  CosmoOS runtime skipped, as on a Mac). CI on 8d715127: checks, windows, freebsd and linux32 green.

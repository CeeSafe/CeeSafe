# ADR 0340 — Montgomery multiplication in lib/std, on MULX and ADX where the CPU has them

- Status: **Accepted** by the owner, 2026-12-10 ("I accept the ADR as recommended"): option A, and §6's questions 2
  and 3 as recommended. Proposed the same day.
- Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, docs/decisions/0006-x86-performance.md §2.5). After ceesafec 0.95.76,
  one of its rows is still more than 2× behind OpenSSL: RSA-2048 handshakes on the server, 2.4× on x86-64 and 2.1×
  on the M1. ADR 0006 named the lever: "MULX and ADX (two carry chains), a CeeSafe proposal". This is that
  proposal.
- Scope (recommended option A):
  - a new `Montgomery` in lib/std, with `multiply` and `square` on limb slices;
  - in `runtime/hosted/ceesafe_rt_io.c`, a probe and two kernels;
  - the interpreter's model.
  - No language, checker or emitter change.
- Release: one release after acceptance, its number agreed with the other sessions.

## 1. Context

- **Where ceetls stands.** RSA-2048 handshakes a second, server side, one core (ceetls docs/benchmark.md, "The latest
  run", ceesafec 0.95.74; nothing since has touched RSA):

  | | ceetls | OpenSSL 3.6.4 | ratio |
  |---|--:|--:|--:|
  | hanan (Zen 2) | 617 | 1,455 | 2.36× |
  | M1 | 672 | 1,416 | 2.11× |

  2× needs ×1.18 on hanan and ×1.06 on the M1. The profile's run below, on a busier hanan, gave 577.

- **Where the time goes** (hanan, `perf`, the RSA handshake run, ceetls main 3acd8a4 on 0.95.76):

  | function | share |
  |---|--:|
  | `CtModulus.squareInto` | 52% |
  | `CtModulus.mulInto` | 13% |
  | `RsaPublicKey.montMul` (the client's verification) | 8% |
  | `CtModulus.power` | 6% |
  | `ctReduceOnce` | 4% |

  About 87% of the server's time is the two 1024-bit exponentiations of RSA's CRT.
- **What the compiled loop is.** One `mulq`, then `add`/`adc`/`adc` on a single carry chain. The accumulator lives in
  memory, and nothing is unrolled. CeeSafe's `carryingMulAdd` and `carryingAdd` (ADRs 0332, 0336) already give one
  product and one add-with-carry each; what is left is the chain.
- **What the others do.** On x86-64 with BMI2 and ADX, OpenSSL, BoringSSL and aws-lc run Montgomery rows in assembly:
  - `mulx` takes the product without touching the flags;
  - `adcx` adds the low halves on the carry flag;
  - `adox` adds the high halves on the overflow flag.

  That is two independent carry chains through one row. On AArch64 they accumulate columns in registers
  (`bn_mul8x_mont`, `sqr8x`), rather than rows in memory.
- **What stops ceetls doing it.**
  - C has no way to name the overflow flag. Built from `_mulx_u64` and `_addcarryx_u64`, a row compiles to a single
    `adc` chain with gcc 12 and clang 14: no `adcx` and no `adox` (§7).
  - BMI2 and ADX are not in x86-64's baseline, so their use needs a run-time question, which only the runtime can ask
    (ADR 0089).

## 2. Options

- **A. `Montgomery` in lib/std, as `ChaCha20Poly1305` is (ADR 0339) — recommended.**
  - **lib/std's own code:**
    - `Montgomery.multiply(out, a, b, m, m0)` and `Montgomery.square(out, a, m, m0)`, on `Slice<u64>` limbs, least
      significant first;
    - `out` is `a·b·R⁻¹ mod m`, fully reduced, for `a` and `b` below `m`, with R = 2^(64·n) and n = `m.length`;
    - constant time: no branch on, or memory index by, the values;
    - a mismatched length panics.
    - It is ceetls's `mulInto`/`squareInto`, written by the same owner.
  - **The runtime:**
    - `ceesafe_montgomery_available` answers, on x86-64, CPUID leaf 7's BMI2 and ADX bits; on AArch64, always.
    - `ceesafe_montgomery_multiply` and `ceesafe_montgomery_square` run the kernels.
    - On x86-64, MULX/ADCX/ADOX assembly in a function under a target attribute: inline assembly for GCC and clang.
      MSVC has no inline assembly on x64, so there it answers 0 and lib/std's code runs.
    - On AArch64, column-wise products accumulated in three registers, in C (§7: ×1.40 on the M1).
    - Sizes: any n from 1 to 128 limbs (8,192 bits). The rows loop four limbs at a time; `lea`/`jrcxz` keep both
      flags across the loop.
    - Squaring: the cross products once, doubled, the diagonal added, then the reduction rows, as ceetls's
      `squareInto`.
  - **ceetls** replaces its `CtModulus` inner loops, and `RsaPublicKey.montMul`, by lib/std's.
- **B. The overflow-flag chain in the language:** for example `u64.carryingAddX` and `carryingAddO`, kept apart by
  the emitter. C compilers merge the two chains into one, as measured (§7). The emitter would need assembly of its
  own, and every target a fallback. Much larger than A, for no more speed. Rejected.
- **C. Column-wise Montgomery in ceetls's own CeeSafe code, no compiler change.** Measured in C (§7):
  - ×1.40 on the M1 and ×1.31 on Zen 2 with clang;
  - ×0.69 on Zen 2 with gcc, which keeps the three-word accumulator in memory.

  The C compiler is the user's choice, so ceetls could not count on it. It would be enough for the M1's row (which
  needs ×1.06), and for x86-64's (×1.18) only with clang. It is A's AArch64 kernel; not alone.

## 3. Not in this ADR

- A general big-integer type in lib/std: only the Montgomery step, on limbs the caller owns.
- Exponentiation in lib/std. The window, the constant-time table and blinding are ceetls's, and stay there.
- AVX-512 IFMA (`vpmadd52luq`, Ice Lake and Zen 4; OpenSSL's RSAZ-AVX512): a later ADR, as ADR 0338 left VAES.
- OpenSSL's AVX2 RSAZ code, 1024-bit only. It is ×1.05 over its MULX/ADX code on Zen 2 (§7), not worth a second
  kernel.

## 4. Testing

- **Corpus program:**
  - `multiply` and `square` against a schoolbook reference for n = 1, 2, 4, 16, 17, 32, 64, 128;
  - edge values: 0, 1, m − 1, all-ones limbs;
  - moduli with all-ones and all-zeros limbs;
  - interpreted and compiled.
- **`tools/montgomery_check.py`,** as `chacha_check.py`: lib/std's `Montgomery` against a copy whose probe answers 0,
  and against Python's own integers, with random moduli and operands for every n from 1 to 128. Run natively, on
  x86-64 under Rosetta (no ADX), and on hanan (ADX).
- **An exponentiation's result** against OpenSSL's `BN_mod_exp` for 1024-, 1536- and 2048-bit moduli, as §7's
  experiment does.
- **The constant-time rule:** the kernels' loops run over n only. ceetls's `tools/asm_scan.py` reads the kernels'
  assembly for branches.

## 5. Estimate

Three days: lib/std and the x86-64 kernel two, the AArch64 kernel and the tests one. One release.

## 6. Questions for the owner

1. Option A (lib/std `Montgomery`, runtime MULX/ADX and AArch64 columns), B or C? **Recommended: A.**
2. On AArch64, use the runtime's column kernel only where it beats lib/std's own code, measured in the
   implementation, as ADR 0339 did with NEON? **Recommended: yes.**
3. Sizes beyond RSA's (n up to 128 limbs) in the runtime, or only n = 16, 24, 32, 48, 64 (RSA-2048 to -4096, CRT and
   public), with lib/std's code for the others? **Recommended: any n**, if its loop is within 10% of the unrolled 16-limb
   kernel. Otherwise the five sizes.

## 7. Evidence (2026-12-10)

A 1024-bit Montgomery exponentiation in C, the size of one CRT half of an RSA-2048 signature:
- a 5-bit fixed window over a 1024-bit exponent;
- a constant-time table select;
- CIOS rows `t[i..i+17] += x·y` with four row kernels;
- every result equal to OpenSSL's `BN_mod_exp`.

Best of five, ms per exponentiation:

| kernel | hanan, gcc 12 | hanan, clang 14 | M1, Apple clang |
|---|--:|--:|--:|
| portable C, n at run time (ceetls's shape) | 0.718 | 0.606 | 0.612 |
| portable C, n = 16 at compile time | 0.704 (×1.02) | 0.569 (×1.07) | 0.618 (×0.99) |
| MULX/ADCX/ADOX assembly, 16 limbs unrolled | **0.355 (×2.02)** | **0.335 (×1.81)** | — |
| columns in three registers (product scanning) | 1.037 (×0.69) | 0.461 (×1.31) | **0.436 (×1.40)** |
| OpenSSL 3.6.4 `BN_mod_exp_mont_consttime` | 0.237 | 0.239 | 0.264 |

- **The portable row is ceetls.** About 0.7 ms per exponentiation, two per signature: ceetls's server spends about
  1.5 ms of its 1.73 ms handshake in them.
- **Unrolling alone gives nothing.** The chain is the limit.
- **The intrinsics.** A row from `_mulx_u64` and two `_addcarryx_u64` chains compiles with gcc 12 to `mulx` and five
  `adcq` with three `setc`; with clang 14 to seven `adcq` with six `setb`. No `adcx` and no `adox`: the chains are
  merged.
- **OpenSSL's own code on hanan**, RSA-2048 signatures a second (`openssl speed`, `OPENSSL_ia32cap` hiding
  features), each the middle of three runs:

  | OpenSSL path | signs/s |
  |---|--:|
  | plain 64-bit assembly | 1,417 |
  | MULX/ADX | 1,960 (×1.38) |
  | AVX2 RSAZ | 2,064 (×1.46) |
  | default (all features visible) | 1,414 |

  So the 1,456 handshakes a second ceetls is measured against are OpenSSL's plain assembly; MULX/ADX would put
  OpenSSL itself further ahead.
- **What A should give** (estimates from the kernels' speeds, not measurements of the whole):
  - hanan: exponentiation ×1.8–2.0, plus squaring's saving as now. The server goes from about 1.73 ms to about
    1.0 ms a handshake: about 1,000 a second, 1.45× behind OpenSSL, within 2×.
  - M1: ×1.4 on the exponentiation, about ×1.3 on the server, within 2×.

  The client's verification (`RsaPublicKey.montMul`) gains as well.
- **Sources.** `tools/montgomery_bench/montgomery_bench.c` (the four kernels against OpenSSL) and
  `tools/montgomery_bench/intrinsics_row.c` (the intrinsics row).

## 8. Implementation (2026-12-10)

- **`lib/std/montgomery.cee`.**
  - `Montgomery.multiply(out, a, b, m, m0)`, `Montgomery.square(out, a, m, m0)`, and `Montgomery.factor(x)`, which
    gives m0 (−x⁻¹ mod 2^64, Newton's iteration).
  - Both functions panic, before reading or writing, unless the lengths agree, n is from 1 to 128, and m0·m[0] ≡ −1.
  - Its own code is CIOS on `carryingMulAdd` and `carryingAdd` in `out` itself, with no scratch array. It ends in a
    masked subtraction behind `Secret.barrier`. `square` is `multiply(a, a)`.
- **`runtime/hosted/ceesafe_rt_io.c`:**
  - **The probe:** `ceesafe_montgomery_available` answers 1 on x86-64 where CPUID leaf 7 has BMI2 and ADX (GCC and
    clang; not CosmoOS), and on little-endian AArch64.
  - **x86-64: CIOS rows in assembly.** Each product is a MULX; the low halves go into an ADCX chain and the high
    halves into an ADOX chain.
    - **Rows unrolled for 16, 24, 32, 48 and 64 limbs** (RSA-2048 to RSA-4096: CRT halves and moduli).
    - **Other lengths take a general row:** products 1, 2 and 4 at a time as the length's low bits say, then eight at
      a time. Only MOV, LEA, JRCXZ and JMP come between products, so both flags live through the row.
    - **§6.3, measured on hanan** (the same harness, n = 16). The general row's branches made it 12–22% slower than
      the unrolled one, past §6.3's 10%. So the five sizes are unrolled, as §6.3's other answer says, and the general
      row stays for every other length. That is still 1.7 to 2.9 times lib/std's own code.
    - **A square is the product a·a.** With the rows unrolled, squaring's saved products cost more than they save:
      the doubling, and the shorter cross-product rows, which take the general row. Unrolled, 0.342 ms for an
      exponentiation's work against 0.371 as squares, with gcc.
  - **AArch64: columns** (product scanning) in three registers, in C, with a squaring of its own (×1.10 over a·a on
    the M1).
  - **Every kernel** ends in a masked subtraction and wipes its stack scratch.
  - MSVC, other CPUs and the interpreter answer 0, so lib/std's code runs there.
- **§6.2, measured on the M1** (a compiled CeeSafe program, an exponentiation's work at n = 16: 1,024 squares and
  205 products): the column kernel took 0.374–0.382 ms, lib/std's own code 0.565–0.579 ms. That is ×1.52, so the
  runtime path is used on AArch64.
- **Speed of the kernels,** an exponentiation's work at n = 16, ms:

  | | runtime | lib/std's own code |
  |---|--:|--:|
  | hanan, gcc 12 | 0.330 | 0.971 |
  | hanan, clang 14 | 0.318 | 0.541 |
  | M1, Apple clang | 0.377 | 0.572 |

- **Tests.**
  - **`tests/reference/tests/corpus/run-pass/montgomery.cee`:** n = 1, 2, 4, 16, 17, 24, 32, 48, 64, 128, with
    random operands, b = m − 1, 0 and 1, and an all-ones modulus, plus `factor`. Expected values come from Python's
    integers. It passes interpreted, compiled on the M1 (columns), compiled for x86-64 under Rosetta (no ADX:
    lib/std's code), and compiled on hanan (ADX, gcc and clang).
  - **`tools/montgomery_check.py`, the contract suite's `montgomery` step:** every n from 1 to 128, three moduli each
    (random, all-ones limbs, sparse); 768 results against Python's integers and against a copy of lib/std's code.
    0 problems on the M1, under Rosetta, and on hanan with gcc and with clang. A run told to expect one wrong digest
    failed, as it must.
  - **The runtime section alone,** from C with OpenSSL's `BN_mod_mul` as the reference: 12,800 cases (every n from 1
    to 128; moduli random, all-ones, top-only and sparse; operands random, 0, 1 and m − 1). 0 wrong on the M1, and on
    hanan with gcc 12 and clang 14.
  - **Strict compile** (`-Wall -Wextra -Werror`): clean with Apple clang and gcc 16 (AArch64), and clang for x86-64.
- **ceetls with lib/std's `Montgomery`.** `CtModulus.mulInto` and `squareInto`, and `RsaPublicKey.montMul`, call it.
  ceetls's harness, RSA-2048 handshakes a second, the same compiler for both builds, seven alternating rounds,
  medians:

  | | client | server | OpenSSL 3.6.4 server |
  |---|--:|--:|--:|
  | hanan (Zen 2, ADX) | 3,517 → 4,473 (×1.27) | 577 → 967 (×1.68) | 1,455 |
  | M1 (columns) | 4,081 → 4,948 (×1.21) | 685 → 946 (×1.38) | 1,416 |

  The server row is now 1.50× behind OpenSSL on both machines, within ceetls ADR 0006 §2.5's 2×.


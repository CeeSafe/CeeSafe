# ADR 0332 — Carry and borrow: `x.carryingAdd(y, carry)` and `x.borrowingSub(y, borrow)`

- Status: **Accepted** by the owner, 2026-12-09 ("I accept ADRs 0332 and 0333 as written"), §6's questions as
  proposed. Proposed the same day. Implemented 2026-12-09 on branch `impl/0324-0332-0333` with ADRs 0324 and 0333
  (§7); not yet released.
- Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, docs/decisions/0005-performance.md §4 question 6 and §6), whose
  owner accepted that ADR on 2026-12-09: compiler work found on the way goes to a CeeSafe ADR. ADR 0092 §4 left
  these two methods for later.
- Scope: `spec/type-system.md` §6 (two integer methods, beside `mulHigh`), the checker's integer methods, the C
  emitter and `rt.h` (one inline function per width and method), the interpreter. No library change.
- Release: one release after acceptance, its number agreed with the other sessions; in one stage.

## 1. Context

- **What programs need.** Multi-word arithmetic (RSA, elliptic curves, Poly1305, big integers in general) adds and
  subtracts numbers of many 64-bit limbs. Each limb's sum takes the carry from the limb below and gives one to the
  limb above. Every 64-bit CPU does this in one instruction (`adc`/`sbb` on x86-64, `adcs`/`sbcs` on AArch64).
- **What CeeSafe has.** `wrappingAdd` gives the sum, but nothing gives the carry. A program computes it from the bits:

  ```ceesafe
  /// The carry out of a + b, whose 64-bit sum is s: 0 or 1.
  fn carryOut(a: u64, b: u64, s: u64) -> u64 => ((a & b) | ((a | b) & ~s)) >> 63;
  ```

  That is right and branch-free, but about ten instructions where the hardware needs one, and no C compiler turns it
  back into `adc`. The other way to write it, `(s < a) as u64`, is shorter and faster, but the compiler then knows
  the value is a comparison, which is the problem below.
- **What it costs.** A 2048-bit Montgomery multiplication (32 limbs, CIOS), in C, as ceesafec emits it today (the
  formula) and with a 128-bit sum in its place (what this ADR emits on GCC and clang), the same inputs, nanoseconds:

  | Compiler, machine | The formula | A 128-bit sum | |
  |---|---:|---:|---:|
  | gcc 12, x86-64 (Ryzen 5 3600) | 4,000 | 1,967 | ×2.04 |
  | clang 14, x86-64 (same) | 3,983 | 1,764 | ×2.26 |
  | Apple clang, arm64 (a laptop, busy) | 3,794–5,325 | 2,228–2,637 | ×1.4–2.0 |

  RSA signing and P-256 are mostly this multiplication. In ceetls, the comparison form gave RSA signing ×1.7 and
  P-256 ×1.85 on arm64; ceetls's benchmark against OpenSSL 3.6.4 has RSA-2048 server handshakes 3.4× behind and P-256
  client handshakes 3.3× behind, mostly for this reason.
- **Why ceetls did not take the comparison form.** With it, x86-64 clang 14 compiled P-384's modular subtraction's
  final borrow into a branch (`jae`), and that borrow is a secret. A carry the compiler can see as a comparison is a
  carry it may branch on.
- **Rust** has `carrying_add` and `borrowing_sub` (unstable, `bigint_helper_methods`), and the `core::arch` intrinsics
  `_addcarry_u64`/`_subborrow_u64`; C has `__builtin_addcll` (clang; GCC from 14) and the same `<immintrin.h>`
  intrinsics.

## 2. Proposal

### 2.1 The methods

On every unsigned fixed-width type and `usize`:

```ceesafe
let (sum, carryOut) = a.carryingAdd(b, carryIn);       // a + b + carryIn
let (difference, borrowOut) = a.borrowingSub(b, borrowIn); // a - b - borrowIn
```

- `x.carryingAdd(y, carry) -> (T, T)`: `x + y + (carry & 1)`, as its value modulo 2^n and the carry out, 0 or 1.
- `x.borrowingSub(y, borrow) -> (T, T)`: `x - y - (borrow & 1)`, as its value modulo 2^n and the borrow out, 0 or 1.
- Both arguments are of the receiver's type, and a flexible literal adapts, as for `wrappingAdd`.
- The carry is a `T`, not a `bool`. Multi-word code turns carries into masks (`0 - carry`) and adds them to the next
  limb; a `bool` would need a conversion each time, and a `bool` is what a C compiler most readily branches on. Only
  the carry's lowest bit counts, so any `T` is a valid argument and nothing can panic.
- Not on signed types (N0234, as `unsignedAbs` on unsigned ones): signed carries are a different operation, and
  multi-word arithmetic does not use them.

### 2.2 The C

One `static inline` function per width and method in `rt.h`, returning the value and writing the carry through a
pointer, so that the emitted C does not depend on a pattern being recognised:

| Width | Emitted |
|---|---|
| 8, 16, 32 bits | the sum in the next wider type, then its top bit |
| 64 bits, x86-64 (GCC, clang, MSVC) | `_addcarry_u64` and `_subborrow_u64` (`<immintrin.h>`, `<intrin.h>` on MSVC) |
| 64 bits, other targets, clang, and GCC 14 or later | `__builtin_addcll` and `__builtin_subcll` |
| 64 bits, other targets, older GCC (`__SIZEOF_INT128__`) | `unsigned __int128 s = (unsigned __int128)x + y + (c & 1);` |
| 64 bits, anything else (MSVC ARM64, 32-bit targets) | the bit formula above, which is what programs write today |

What each form compiles to, for a four-limb addition at `-O2` (checked 2026-12-09):

| Form | gcc 12, x86-64 | clang 14, x86-64 | Apple clang, arm64 |
|---|---|---|---|
| `_addcarry_u64` | 1 `add`, 3 `adc` | 1 `add`, 3 `adc` | — |
| `__builtin_addcll` | (GCC 14 and later) | | 1 `adds`, 3 `adcs`/`adc` |
| 128-bit sum | 7 `add`, 5 `adc`, extra moves | 5 `add`, 3 `adc`, 3 `setb` | `adds`/`adcs` with `cmn`/`cset` |

The 128-bit sum is what §1's measurement used, so the intrinsics should do at least as well; §5 measures it again.

### 2.3 Constant time

- The methods are branch-free in every form in §2.2: they are additions and shifts.
- The carry out is still a value the C compiler knows to be 0 or 1. Code that makes a mask of it and chooses with
  that mask should still pass the mask through `Secret.barrier` (ADR 0324, accepted, not yet implemented), exactly
  as it should with any 0-or-1 value. This ADR's guide text says so, and ADR 0324 should land in the same release:
  together they give multi-word code both the speed and the guarantee.
- type-system.md §42.3's sentence on what the secret tools do not promise applies unchanged.

### 2.4 The interpreter

The sum in the next wider type for widths below 64 bits; for 64 bits, the formula in §1, so native and interpreted
results agree by construction.

## 3. Alternatives considered

- **Only ADR 0324's barrier, with carries written as comparisons.** It closes the branch that stopped ceetls, and
  gives most of the comparison form's ×1.7–1.85. It does not give `adc`: each carry is still a comparison and an
  add, and the C compiler still cannot chain them. Both are wanted; this ADR does not replace 0324.
- **`u128`.** The general answer, and ADR 0092 §3 already set it aside as too large for what is asked.
- **A `bool` carry, as Rust has.** See §2.1: masks want an integer, and a `bool` invites a branch.
- **A `carryingMul` (x · y + a + carry, as two halves).** Multi-word multiplication wants it too, but it is
  `wrappingMul`, `mulHigh` and two `carryingAdd`s, which GCC and clang already merge. Left out until a measurement
  says otherwise.

## 4. Not in this ADR

- `u128`.
- Signed carrying arithmetic.
- `carryingMul` (§3).

## 5. Testing

- **Corpus, run-pass:** every unsigned width, both methods, against values computed independently: the corners (0,
  1, the maximum, carry 0, 1 and other values), and random triples checked against the next wider type, or for 64
  bits against the formula; native and interpreted.
- **Corpus, check-fail:** a signed receiver (N0234), a float receiver, an argument of another type, a result used
  as a single value.
- **The C:** the fixture compiled with clang, gcc and MSVC (the Windows VM); on x86-64 and AArch64 at `-O2`, a
  four-limb addition disassembles to one `add` and three `adc` (`adds` and `adcs`), as §2.2's table shows.
- **Evidence rerun:** ceetls's `adc`, `sbb` and `mac` written with the methods; its benchmark's RSA and P-256 rows,
  and `tools/asm_scan.py`'s branch-free list on clang, gcc-16 and x86-64 clang 14.

## 6. Questions for the owner

1. **The names `carryingAdd` and `borrowingSub`.** Rust's, and ADR 0092 §4's. **Proposed: yes.**
2. **A carry of type `T`, not `bool`** (§2.1). **Proposed: yes.**
3. **A tuple result, `(T, T)`.** No built-in method returns a tuple yet; programs already take tuples apart with
   `let (a, b) = …`. **Proposed: yes.**
4. **ADR 0324 in the same release** (§2.3). **Proposed: yes.**

## 7. Implementation (2026-12-09)

- **Checker:** built-ins 186 and 187, among the integer methods (`src/check/io.cee`, `checkIntegerCarry`): a signed or
  float receiver is N0234, a count other than two N0209, and the arguments are checked against the receiver's type;
  the result is lib/core's `Tuple2<T, T>`.
- **C:** an assignment of the result writes the first item from rt.h's `cee_carrying_add_<T>` or
  `cee_borrowing_sub_<T>` and the second through the helper's pointer, one statement per call. For `u64`:
  `_addcarry_u64`/`_subborrow_u64` on x86-64, `__builtin_addcll`/`__builtin_subcll` where `__has_builtin` reports
  them, a 128-bit sum, else the formula; `u8`, `u16` and `u32` compute in a wider type.
- **Interpreter:** `carryArithmetic`, a wider sum below 64 bits and comparisons at 64.
- **The C measured:** a four-limb sum compiles to `add` and three `adc` with clang 14 on x86-64, and to `adds`,
  `adcs`, `adcs`, `adc` with Apple clang on arm64; gcc 12 on x86-64 keeps the loop, with `adc` in it.
- **Spec and docs:** type-system.md §6, guide/builtins.md's integer table.
- **Tests:** corpus `run-pass/carrying-add.cee` (corners from Python, 10,000 random triples, a four-limb sum; native
  and interpreted), `check-fail/carrying-add.cee` (§5's cases, and a method of the same name declared by a program,
  N0228), `emit-c/adr0332-carrying-add.cee`.
- **Not yet done:** MSVC (the Windows VM) is not built; §5's evidence rerun in ceetls waits for the release.

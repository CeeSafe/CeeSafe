# ADR 0324 — A value barrier for constant-time code: `Secret.barrier` and `ConstantTime.select`

- Status: **Accepted** by the owner, 2026-12-06 ("I accept ADRs"), §4's questions as recommended. Proposed the same
  day. Implemented 2026-12-09 on branch `impl/0324-0332-0333` with ADRs 0332 and 0333 (§6); not yet released.
- Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, docs/decisions/0001-plan-and-stage-1.md §4 and §6): TLS 1.3's
  cryptography written in CeeSafe, with no C library. Its rule is that arithmetic on secrets uses masks and the
  wrapping operations, never a branch. `tools/asm_scan.py` reads the generated assembly to check that the C compiler
  kept it that way.
- Scope: one built-in function `Secret.barrier` in lib/core (beside `Secret.wipe`, type-system.md §42); the C
  backend's emission of it and one inline function in `rt.h`; the interpreter (the identity); `ConstantTime.select`
  and `ConstantTime.isZero` in lib/std, written with it, and `ConstantTime.equal` moved onto it; the guide; the
  corpus. No change to the IR, the borrow checker or the optimiser.

## 1. Context

- Constant-time code chooses with masks: `m = 0 - bit` is all ones or all zero, and `(a & m) | (b & ~m)` is `a` or
  `b` with no branch. CeeSafe compiles to C, and the C compiler sees the same thing a human does: `m` can only be 0
  or all ones, so the expression is a select. It may then emit a select instruction, or a branch.
- What ceetls found (ceesafec 0.95.59, `-O2`, arm64):
  - Apple clang keeps most masks as written (`bic`, `orr`, NEON `bit` for a 16-entry table read). It turns one
    modular addition's mask into `csel`.
  - GCC 16.2 rebuilds selects from the masks: X25519's conditional swap becomes 8 `csel`, and P-256's masked table
    read becomes 12.
  - Clang for x86-64 turns the same modular addition's mask into `cmov`.
  - No compiler has yet turned a mask into a **branch**. `csel` and `cmov` do not branch, and Arm lists `csel` among
    its data-independent-timing instructions, so the code is still constant time today. A dudect-style test agrees
    (every |t| below 2.7, against a threshold of 4.5, with a positive control caught at 262).
- So nothing is broken. But a compiler has already shown that it recognises the masks as selects. Whether a select
  then becomes a `cmov` or a jump is a cost heuristic: GCC on x86-64 emits a jump when it judges the condition
  predictable, and that judgment can change between compiler releases. Nothing in CeeSafe lets the code tell the
  compiler "this value is unknown to you".
- Other projects have the same problem and solve it the same way:
  - BoringSSL's `value_barrier_w`, `value_barrier_u32` and `value_barrier_u64`: `__asm__("" : "+r"(a))`.
  - Rust's `subtle` crate: `black_box` over a volatile read, then `core::hint::black_box`.
  - libsodium: an empty `asm` on the mask.

  The empty `asm` costs nothing at run time. It only stops the compiler from knowing what the value is.

## 2. Decision

### 2.1 `Secret.barrier(x)`

```ceesafe
// All ones when bit is 1, zero when it is 0; the compiler cannot tell which, so cannot make a select of it.
let mask = Secret.barrier(0u64.wrappingSub(bit));
let r = (a & mask) | (b & ~mask);
```

- `Secret.barrier(x: T) -> T` for `T` one of `u8`, `u16`, `u32`, `u64`, `usize`. It returns `x` unchanged.
- **C backend:** a call of `ceesafe_barrier_u64(x)` (and the `u8`, `u16`, `u32` and `usize` versions), static
  inline in `rt.h`. On GCC and clang it is `__asm__("" : "+r"(x)); return x;`, with no `volatile` and no clobbers, so
  it costs no instruction and only hides the value. On MSVC without clang, it is a store to and a load from a
  `volatile` local, as `ceesafe_wipe` already does for cl.
- **Interpreter:** the identity.
- Any other type is an error: a new N code, given when this is implemented, saying "`Secret.barrier` takes an
  unsigned integer".
- `@effects()`: none. It is allowed in the freestanding profile and in a `drop`, like `Secret.wipe`.
- It is a guide for the C compiler, not a guarantee about the hardware. Whether a given instruction takes constant
  time is the CPU's business (on Arm: DIT; on x86-64: Intel's DOIT list). type-system.md §42.3, which lists what the
  secret tools do not promise, gains that sentence.

### 2.2 lib/std's `ConstantTime`, on the barrier

- `ConstantTime.select(choice: u64, a: u64, b: u64) -> u64`, where `choice` is 0 or 1: `a` when it is 1, `b` when it
  is 0, through a barrier on the mask. Plus the same for `u32` and `u8` (`selectU32`, `selectU8`), and
  `selectBytes(choice, a: Slice<u8>, b: Slice<u8>, into: SliceMut<u8>)` for byte arrays.
- `ConstantTime.isZero(x: u64) -> u64`: 1 when `x` is 0, else 0, the barrier applied to the result.
- `ConstantTime.equal`, which already exists, keeps its signature. Its `diff == 0` moves onto `isZero`, so the
  comparison of a tag is not the one place in lib/std where a compiler could choose a branch.
- ceetls replaces its own `select4`, `zeroMask` and `feSwap` masks with these, keeping its own names over them.

## 3. Alternatives weighed

- **Nothing, and keep scanning the assembly.** That is ceetls's position today. Its scan catches a branch after a
  compiler release makes one, in the C compilers ceetls's CI happens to run. A user who builds with another
  compiler or version gets no scan. *Not taken: the scan stays, as a check of the barrier, not a substitute.*
- **A `@constantTime` attribute on a function, making the backend wrap every value.** Too coarse: it would also hide
  public loop counters and lengths, making every loop slower. And it is a language change for what one function
  does. *Not taken.*
- **`volatile` reads, as early versions of `subtle` did.** They cost a store and a load each time, which matters in
  a field multiplication run millions of times a second, and on GCC and clang the empty `asm` does the same job.
  *Kept only for MSVC.*

## 4. Questions for the owner

1. **The name.** `Secret.barrier` sits beside `Secret.wipe`: both are built-ins for code that holds secrets, and
   both talk to the C compiler. `ConstantTime.barrier` would put it with `select`, but `ConstantTime` is a lib/std
   struct and the barrier must be a lib/core built-in. *Recommended: `Secret.barrier`.*
2. **Which types.** The unsigned integers cover every use in ceetls and in BoringSSL's barriers. Signed integers are
   left out because masks are unsigned in CeeSafe (`& | ^ ~` take unsigned integers only). *Recommended: unsigned
   integers only.*
3. **Release.** It adds one built-in and one diagnostic, and changes no existing behaviour. *Recommended: the next
   minor. ceetls adopts it before its stage 2 (the TLS 1.3 record layer).*

## 5. How it will be checked

- The corpus: an emit-c case for each width, showing the `asm`, and an interpreter case.
- ceetls's `tools/asm_scan.py` with GCC 16 and clang on arm64, and GCC on x86-64 in CI. After the change, X25519's
  ladder and P-256's table read must show neither `csel` nor `cmov` on the masks.
- ceetls's timing test and benchmarks before and after: the barrier must not slow X25519 or P-256 by more than 2%,
  or the ADR is revisited.

## 6. Implementation (2026-12-09)

- **Checker:** `Secret.barrier(x)` is built-in 185 (`src/check/builtin_functions.cee`, `checkSecretBarrier`); the
  argument is checked against the expected type and must be an unsigned integer, `usize` included, else **N0366**,
  "'Secret.barrier' takes an unsigned integer, not 'T': masks are unsigned (ADR 0324 §2.1)".
- **C:** `ceesafe_barrier_u8`, `_u16`, `_u32` and `_u64` in `rt.h` (`CEE_BARRIER`): the empty `asm` with `"+r"` on GCC
  and clang, a `volatile` local elsewhere; `usize` takes its width's. Allowed in the freestanding profile (built with
  `--profile freestanding --emit obj`).
- **Interpreter:** the identity.
- **lib/std:** `ConstantTime.select`, `selectU32`, `selectU8`, `selectBytes` (which panics when the three lengths
  differ) and `isZero`, as §2.2; `ConstantTime.equal` ends in `isZero`.
- **Spec and docs:** type-system.md §42 (the introduction, §42.3's "constant time" bullet, and §42.5 on the barrier),
  diagnostics.md N0366, the guide (`guide/builtins.md`, and `guide/memory.md`'s secrets section with an example),
  spec/api/std.md, the book's Appendix F.
- **Tests:** corpus `run-pass/secret-barrier.cee` (native and interpreted), `check-fail/secret-barrier.cee`,
  `emit-c/adr0324-secret-barrier.cee` (all four widths and `usize`).
- **Not yet done:** §5's ceetls steps (`tools/asm_scan.py` on the X25519 ladder and P-256's table read, the timing
  test, the 2% benchmark bound) wait for the release, when ceetls adopts the barrier.

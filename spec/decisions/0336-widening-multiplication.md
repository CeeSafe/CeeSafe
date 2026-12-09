# ADR 0336 — The whole product: `x.wideningMul(y)` and `x.carryingMulAdd(y, a, c)`

- Status: **Accepted** by the owner, 2026-12-09 ("I accept ADR 0336 as written"), §6's questions as proposed.
  Proposed the same day. Implemented 2026-12-09 on branch `adr/0336-widening-mul` (§7); not yet released.
- Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, docs/decisions/0006-x86-performance.md, ask C2). Its owner accepted
  that ADR on 2026-12-09, and with it the rule that compiler work found on the way goes to a CeeSafe ADR. ADR 0092
  gave `mulHigh`; ADR 0332 gave the carries. This is the step between them.
- Scope:
  - `spec/type-system.md` §6: two integer methods, beside `mulHigh` and `carryingAdd`;
  - the checker's integer methods;
  - the C emitter and `rt.h`;
  - the interpreter;
  - how the emitter writes a call whose result is a tuple of integers (§2.3).
  No library change.
- Release: one release after acceptance, its number agreed with the other sessions; in one stage.

## 1. Context

Multi-word arithmetic is built from one step, the multiply-accumulate: `a + x·y + c`, which always fits in two words.
Today a program writes it with three methods:

```ceesafe
fn mac(a: u64, x: u64, y: u64, c: u64) -> (u64, u64) {
    let (s1, c1) = x.wrappingMul(y).carryingAdd(a, 0);
    let (s2, c2) = s1.carryingAdd(c, 0);
    return (s2, x.mulHigh(y).wrappingAdd(c1).wrappingAdd(c2));
}
```

ceetls's profiles on x86-64 (AMD Zen 2, gcc 12 at `-O2`) find two costs in it:

1. **Two multiplications per product.** `wrappingMul` is C's `a * b`, and `mulHigh` is `(u128)a * b >> 64`. gcc
   emits an `imul` for the first and a `mul` for the second; it does not see that they are one product. X25519's
   `feMul` has 25 products and compiles to 25 `imul` and 15 `mul`.
2. **The carry through memory.** `cee_carrying_add_u64(a, b, c, &out)` writes its carry through a pointer. The emitter
   gives it the address of a field of the tuple temporary. In a loop that also stores to an array through a pointer,
   gcc cannot show that the two do not alias. The tuple stays in memory, and each carry is stored and loaded again on
   the loop's critical path. In ceetls's RSA squaring, that one reload is 27% of the function's samples. Straight-line
   code with no array stores (P-256's written-out field multiplication) does not show it.

**The measurement.** ceetls's `mac` and X25519's `productParts`, rewritten in the generated C as one `unsigned
__int128` expression, measured A/B on the same machine:

| Operation | Gain |
|---|---|
| RSA-2048 signing (TLS server handshakes) | ×1.29 |
| RSA-2048 verification (TLS client handshakes) | ×1.26 |
| P-256 handshakes | ×1.04–1.06 |
| X25519 (resumption) | ×1.01 |

Both costs go away in that experiment: there is one `mul` per product, and no tuple in memory.

## 2. Proposal

### 2.1 The methods

On the unsigned integer types (`u8` to `u64`, `usize`), with `T` the receiver's type:

| Method | Result | Meaning |
|---|---|---|
| `x.wideningMul(y)` | `(T, T)` | the whole product `x·y`, as (low half, high half) |
| `x.carryingMulAdd(y, a, c)` | `(T, T)` | `x·y + a + c`, as (low, high); it is at most 2^2n - 1, so it fits |

- The arguments are of the receiver's type, and a flexible literal adapts, as for `carryingAdd`.
- Neither can overflow or panic.
- They are not on signed types (N0234, as for `carryingAdd`). Signed multi-word products are a different operation.
- `mulHigh` and `wrappingMul` stay. `wideningMul` is the two of them computed together.

`mac` above becomes `x.carryingMulAdd(y, a, c)`.

### 2.2 The C

One `static inline` function per width and method in `rt.h`. As in ADR 0332, the emitted C does not depend on a
compiler recognising a pattern:

| Width | Emitted |
|---|---|
| 8, 16, 32 bits | the product in the next wider type, split |
| 64 bits, GCC and clang (`__SIZEOF_INT128__`) | `unsigned __int128 p = (unsigned __int128)x * y + a + c;`, split |
| 64 bits, MSVC x86-64 | `_umul128`, then `_addcarry_u64` twice |
| 64 bits, MSVC ARM64 | `x * y` and `__umulh`, then the additions |
| 64 bits, anything else | four 32-bit products, as `mulHigh` does today |

### 2.3 Tuple results without a pointer into the tuple

The emitter now writes `(t).f_item0 = f(…, &(t).f_item1)` for `carryingAdd`, `borrowingSub` and the two new
methods. It changes to this form:

```c
uint64_t carry_k;                        /* a scalar temporary of the call's own */
uint64_t sum_k = cee_carrying_add_u64(a, b, c, &carry_k);
t.f_item0 = sum_k;
t.f_item1 = carry_k;
```

- A scalar whose address goes only to an inlined function is promoted to a register by GCC and clang. A struct field
  whose address escapes is not, when the loop also stores through another pointer.
- For the two new methods, `rt.h`'s functions return a struct of two words by value, so no pointer is passed at all.
- The change applies to every call of these four methods, so existing code (ceetls's carries since 0.95.71) gains
  without being changed.

### 2.4 Constant time

- The methods are branch-free in every form in §2.2: a multiplication and additions. On x86-64 (`mul`) and
  AArch64 (`mul`, `umulh`), they take the same time whatever their operands.
- The 32-bit fallback in §2.2 also takes the same time for all operands.
- type-system.md §42.3's caveat on what the secret tools do not promise applies unchanged.

### 2.5 The interpreter

The interpreter computes both methods exactly from 32-bit halves, as it does `mulHigh`.

## 3. Alternatives considered

- **Have the emitter merge a `wrappingMul` and a `mulHigh` of the same operands.** That needs no change in programs.
  But it is a pattern match, which any reordering or an intervening statement defeats, and it does nothing for the
  carry in memory (§1, item 2).
- **A `u128` type.** It is the most general, but it brings a new type to every target, its literals, formatting and
  division. Multi-word code needs only these two operations.
- **Only `wideningMul`.** The accumulate would then go through two `carryingAdd`s, so the 64-bit C would be three
  additions, not one 128-bit sum. `carryingMulAdd` is the step every bignum loop is made of, as Rust's
  `carrying_mul_add` is.

## 4. Not in this ADR

- MULX and ADX (two independent carry chains on x86-64), which a C compiler does not produce from portable code.
  ceetls's RSA signing may need them to come within 2× of OpenSSL. That would be a later proposal, measured on its
  own.
- Signed widening products.

## 5. Testing

- **The corpus:**
  - run-pass: both methods on every unsigned width, against `wrappingMul`, `mulHigh` and `carryingAdd`, at the
    extremes (0, 1, 2^n - 1 in every position) and on random values;
  - compiled and interpreted;
  - check-fail: signed receivers (N0234), and a wrong number of arguments.
- **emit-c snapshots** for §2.3's form.
- **ceetls:**
  - its 825 tests built with the new compiler;
  - `tools/asm_scan.py --branch-free` on gcc 12, clang 14 (x86-64), Apple clang and gcc-16 (arm64);
  - the A/B measurement of §1 repeated with `mac` and `productParts` on `carryingMulAdd` and `wideningMul`.

## 6. Questions for the owner

1. **The two methods, with these names.** ***Proposed: yes.*** The names follow Rust's
   (`widening_mul`, `carrying_mul_add`) and ADR 0332's.
2. **§2.3, changing how every carry call is emitted.** ***Proposed: yes.*** It is not visible in the language, and
   ceetls measured the cost it removes.

## 7. Implementation (2026-12-09)

- **The methods.** `bfIntWideningMul` (204) and `bfIntCarryingMulAdd` (205). The checker's integer methods take
  them through `checkIntegerCarry`, which now knows each method's number of arguments (1, 2 or 3). `rt.h` has
  `cee_widening_mul_*` and `cee_carrying_mul_add_*` for u8 to u64. The interpreter computes them from a u64 below 64
  bits, and from `wrappingMul`, `mulHigh` and comparisons at 64 bits; it uses no method newer than the release
  chain's stage 0.
- **§2.3, as built.** Each call of the four methods is one C block:
  `{ T cee_second; T cee_first = helper(…, &cee_second); place.f_item0 = cee_first; place.f_item1 = cee_second; }`.
  The two new helpers also write through a pointer, not return a struct as §2.3 proposed, but always to the block's
  own scalar. That is the property §2.3 is about, and it keeps one calling form for all four methods.
- **Tests.**
  - run-pass `widening-mul`: nine corners computed in Python, then 2,000 random values on every width, against
    `wrappingMul`, `mulHigh` and `carryingAdd` at 64 bits and against a wider type below. Compiled and interpreted.
  - check-fail `widening-mul`: argument counts, operand types, signed and float receivers.
  - emit-c `adr0336-widening-mul`; `adr0332-carrying-add`'s snapshot regenerated for §2.3's form.
  - The whole corpus (1,301 files) passes. `tools/spec_check.py` reports 0 problems.
- **Measured in ceetls** on hanan (AMD Zen 2, gcc 12 `-O2`), A/B with this compiler. `mac` became
  `b.carryingMulAdd(c, a, d)`, and RSA's squaring diagonal became one `wideningMul`:

  | Scenario (client / server) | Gain |
  |---|---|
  | RSA-2048 handshakes | ×1.25 / ×1.82 (343 → 623 server) |
  | P-256 handshakes | ×1.08 / ×1.05 (1,400 → 1,510 client) |
  | Resumption, ChaCha20-Poly1305 | ×1.00 |

  - **Where not to use it.** In X25519's `feMul`/`feSquare` and in Poly1305, all of whose products are independent,
    `wideningMul` was ×0.95 on resumption and ×0.97 on ChaCha20-Poly1305. The `mul` instruction writes a fixed
    register pair, and there `imul` plus `mul` scheduled better. ceetls keeps `wrappingMul` and `mulHigh` there. The
    gain is in chains of multiply-accumulates, where §1's second cost (the carry in memory) was.

# ADR 0333 — Vectors of four `u32` and two `u64`: `U32x4` and `U64x2`

- Status: **Accepted** by the owner, 2026-12-09 ("I accept ADRs 0332 and 0333 as written"), §6's questions as
  proposed. Proposed the same day.
- Raised by ceetls (`~/dev/CeeSafeApps/ceetls`, docs/decisions/0005-performance.md §4 question 5 and §6), whose
  owner accepted that ADR on 2026-12-09: if the C compilers do not vectorize ChaCha20's portable four-block code,
  ceetls proposes vector types for CeeSafe. They did not.
- Builds on ADR 0308 (`CU8x16`, a 128-bit vector at the C boundary, which says that a SIMD type in the language
  converts to and from it), and answers ADRs 0089 §3 (A) and 0135 §3 (D), which name the language as SIMD's home.
- Scope: two built-in value types (type-system.md, beside `CU8x16`), the checker (their methods and bit operators),
  the C emitter and `rt.h` (their C types and operations), the interpreter (four or two lanes), `spec/api/std.md`'s
  built-in types, the corpus. No change to the borrow checker, NIR's shape or the optimiser.
- Release: one release after acceptance, its number agreed with the other sessions; in one stage.

## 1. Context

- **What programs need.** Ciphers and hashes built from 32-bit additions, rotations and xors (ChaCha20, BLAKE2s,
  BLAKE3, SHA-256's message schedule, Salsa20) run four or more independent instances at once on 128-bit vector
  registers. Every 64-bit CPU has them: SSE2 is part of x86-64, and NEON (Advanced SIMD) is part of AArch64.
- **What CeeSafe has.** Scalar integers, and `CU8x16` (ADR 0308), which crosses the C boundary but has no
  arithmetic. So a program writes four lanes as four scalars and hopes the C compiler joins them.
- **The C compilers do not.** ceetls's ChaCha20 computes four blocks at once, each state word as four lanes
  (`[[u32; 4]; 16]`). clang (arm64) kept every lane scalar; gcc-16 vectorized part of it. Writing the state as sixteen
  four-lane values did not change clang's choice, and writing the rotation as two shifts and an or (which vector
  instructions have) made it ×0.57 slower: clang stayed scalar and lost its one-instruction rotate.
- **What vectors would give.** The same four-block ChaCha20 in C, scalar and with GCC's and clang's
  `vector_size(16)` type for the lanes (what this ADR emits), MB/s of keystream:

  | Compiler, machine | Scalar | Vector | |
  |---|---:|---:|---:|
  | gcc 12, x86-64 (Ryzen 5 3600), `-O2` | 598 | 1,240 | ×2.07 |
  | the same, `-mavx2` | 596 | 1,246 | ×2.09 |
  | Apple clang, arm64, `-O2` | 615 | 1,022 | ×1.66 |

  AVX2 adds nothing at four lanes; eight would need a 256-bit type (§4). ceetls's ChaCha20-Poly1305 runs at about 450
  MB/s against OpenSSL 3.6.4's 1,530 on the same machine; ChaCha20 is 55% of that time.
- **Other languages.** Rust has `core::arch` (per-target intrinsics) and the unstable portable `core::simd`
  (`u32x4`, operators lane-wise). Zig has `@Vector(4, u32)` with operators. C has GCC's `vector_size` and
  per-target intrinsics. Go has none and writes assembly.

## 2. Proposal

### 2.1 The types

Two built-in value types, in lib/core beside `CU8x16`:

- **`U32x4`**: four `u32` lanes, 16 bytes, aligned to 16, Copy.
- **`U64x2`**: two `u64` lanes, 16 bytes, aligned to 16, Copy.

They are portable: their meaning is the same on every target, and only their speed depends on it.

### 2.2 Their operations

For `V` either type and `T` its lane type (`u32`, `u64`), every operation lane by lane:

| Operation | Result | Meaning |
|---|---|---|
| `V.of(lanes: [T; N])`, `V.splat(x: T)`, `V.zero()` | `V` | from lanes (lane 0 first), one value in every lane, zeros |
| `v.lanes()` | `[T; N]` | the lanes, lane 0 first |
| `a.wrappingAdd(b)`, `a.wrappingSub(b)` | `V` | modulo 2^bits in each lane, as the integer methods |
| `a & b`, `a \| b`, `a ^ b`, `~a` | `V` | the bit operators, as on unsigned integers |
| `v.rotateLeft(n)`, `v.rotateRight(n)` | `V` | every lane by the same `u32` amount, modulo the lane width |
| `v.wrappingShl(n)`, `v.wrappingShr(n)` | `V` | the same, shifting in zeros |
| `V.fromBits(c: CU8x16)`, `v.toBits()` | `V`, `CU8x16` | the same 16 bytes, lanes little-endian (lane 0 in bytes 0 to 3) |

- **Methods for the arithmetic, operators for the bits.** On integers, `+` panics on overflow; on a vector it would
  have to wrap, so `+` would mean two things. The bit operators cannot overflow and mean the same in both.
- **No `==`, no comparisons, no lane-dependent choice** in this ADR. A comparison returning a lane mask is the next
  thing a program wants; its constant-time story (a mask, never a branch) deserves its own decision (§4).
- **No multiplication** in this ADR. 32-bit lane products need SSE4.1 (`pmulld`), and Poly1305's vector form wants
  the 32 × 32 → 64-bit product of even lanes (`pmuludq`, `umull`), a different operation (§4).

```ceesafe
/// ChaCha20's quarter round on four blocks at once: x[i] holds word i of each block, one block a lane.
fn quarterRound(x: borrow mut [U32x4; 16], a: usize, b: usize, c: usize, d: usize) {
    x[a] = x[a].wrappingAdd(x[b]);
    x[d] = (x[d] ^ x[a]).rotateLeft(16);
    x[c] = x[c].wrappingAdd(x[d]);
    x[b] = (x[b] ^ x[c]).rotateLeft(12);
    x[a] = x[a].wrappingAdd(x[b]);
    x[d] = (x[d] ^ x[a]).rotateLeft(8);
    x[c] = x[c].wrappingAdd(x[d]);
    x[b] = (x[b] ^ x[c]).rotateLeft(7);
}
```

### 2.3 The C

| Compiler | `U32x4`, `U64x2` | The operations |
|---|---|---|
| GCC and clang | `typedef uint32_t ceesafe_u32x4 __attribute__((vector_size(16)));`, and `uint64_t` likewise | C's operators on the vector type; a rotation is `(v << n) \| (v >> (32 - n))` with `n` reduced, which both compilers lower to the target's rotate or shuffle where it has one |
| MSVC | a struct of four `uint32_t` (two `uint64_t`), aligned to 16 | static inline functions in `rt.h`, lane by lane |

- The emitter emits each operation as a call of a `static inline` function in `rt.h` (`ceesafe_u32x4_add` and so
  on), as it does for `mulHigh`, so that what the C compiler sees does not depend on the emitter's expression shapes.
- MSVC gets the portable struct, so programs build everywhere and only lose speed there. SSE2 and NEON intrinsics for
  MSVC are a later step with a target of its own to test, as ADR 0308 left MSVC's `__m128i`.
- `CU8x16` (ADR 0308) and these types are the same 16 bytes in a register; `fromBits` and `toBits` compile to nothing
  on little-endian targets.

### 2.4 The interpreter

Four (two) lanes, each operation lane by lane with the integer methods it is defined by, so native and interpreted
results agree by construction. The constant evaluator does the same, so `const` vectors work.

### 2.5 Constant time

Every operation in §2.2 is lane-wise arithmetic, a bit operation or a shift by an amount the same in every lane: none
depends on a lane's value to choose what to do, on any target. They are fit for secrets, and ceetls's
`tools/asm_scan.py` can keep them in its branch-free list.

## 3. Alternatives considered

- **Nothing: rely on the C compiler's auto-vectorizer.** §1 shows that clang does not, for this code, however it is
  written; and nothing tells the programmer which they got.
- **Per-target intrinsics (`Cpu.x86.paddd(…)`, ADR 0089's alternative A).** As fast as possible, but a program needs
  one version for each target and a feature query to choose, and the interpreter has to model each instruction. The
  portable types cover what ChaCha20 and the BLAKE family need; intrinsics can come later for what they do not.
- **A general `Simd<T, N>`.** The shape Rust and Zig chose, and where this could grow. Today it needs const generic
  parameters, C types for every lane type and width, and rules for floats, with nothing asking for them. Two
  concrete types answer the need and do not stand in its way.
- **Operators for the arithmetic too (`a + b`, wrapping).** Shorter, as in Zig, but `+` would wrap on vectors and panic
  on integers.

## 4. Not in this ADR

- 256-bit types (`U32x8`, AVX2), and other lane types (`u8`, `u16`, `i32`, floats).
- Lane comparisons and masks, lane shuffles, lane insertion and extraction by index.
- Lane multiplication, and the even-lane widening product.
- Intrinsics for MSVC (§2.3).

## 5. Testing

- **Corpus, run-pass:** every operation on both types against the integer methods lane by lane, on corner lanes (0,
  1, the maximum, the top bit alone) and random ones, every rotation and shift amount (0 to the width and beyond),
  native and interpreted; `fromBits`/`toBits` against `CU8x16.bytes()`; a `const` vector; a struct and an array of
  vectors (alignment).
- **Corpus, check-fail:** `+` on a vector; `==`; `as` to or from a vector; a lane of the wrong type; a signed shift
  amount.
- **The C:** built with clang, gcc and MSVC (the Windows VM); on x86-64 and AArch64 at `-O2`, `quarterRound` above
  compiles to vector instructions and no scalar lane code (`paddd`/`pxor`/`pshufb` or `prold`; `add.4s`/`eor`/`rev32`
  or `ushr`+`sli`).
- **Evidence rerun:** ceetls's `chachaBlocks4` written with `U32x4`; its benchmark's ChaCha20-Poly1305 rows, and its
  scan's branch-free list on clang, gcc-16 and x86-64 clang 14.

## 6. Questions for the owner

1. **The names `U32x4` and `U64x2`**, following `CU8x16` without its `C` (they are the language's own, not C's).
   **Proposed: yes.**
2. **Methods for the arithmetic, operators for the bits** (§2.2). **Proposed: yes.**
3. **These two types only**, with 256-bit types, other lanes and comparisons later (§4). **Proposed: yes.**
4. **MSVC: a portable struct** rather than a `#error` as ADR 0308 has (§2.3). **Proposed: the struct.**

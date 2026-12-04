# ADR 0304 — A 128-bit vector of bytes across the C boundary (`CU8x16`)

- Status: **Accepted** by the owner, 2026-12-04 ("I accept as proposed"), its two questions as proposed (the name
  `CU8x16`; MSVC a later step); implemented for GCC and clang, with MSVC (`__n128`, `__m128i`) a later step. Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), a virtual machine manager written
  in CeeSafe: suspending a running VM must save and restore each virtual CPU's 32 SIMD and floating-point registers
  (Q0 to Q31), and Hypervisor.framework's two calls for them take a 16-byte vector, which CeeSafe cannot express.
- Scope: a new FFI-safe built-in type (type-system.md §28.3), the C emitter (its C type), cbind (which maps the C
  vector types to it), the interpreter (a value of 16 bytes; it calls no C), `spec/api/std.md`'s built-in types, the
  corpus. No change to anything else in the language.

## 1. Context

Hypervisor.framework (macOS 11 and later, Apple silicon):

```c
typedef __attribute__((ext_vector_type(16))) uint8_t hv_simd_fp_uchar16_t;
hv_return_t hv_vcpu_get_simd_fp_reg(hv_vcpu_t vcpu, hv_simd_fp_reg_t reg, hv_simd_fp_uchar16_t *value);
hv_return_t hv_vcpu_set_simd_fp_reg(hv_vcpu_t vcpu, hv_simd_fp_reg_t reg, hv_simd_fp_uchar16_t value);
```

cbind leaves both out ("a function with a parameter CeeSafe cannot take, `hv_simd_fp_uchar16_t`"), and nothing in
§28.3 can stand in:

- **The setter takes the vector by value.** AArch64's procedure call standard passes a 16-byte short vector in a SIMD
  register (v0 here); a `@repr(C)` struct of two `u64` goes in two general registers, and two `f64` in d0 and d1 (the
  low halves of v0 and v1). No CeeSafe type reaches the callee's v0 whole.
- **The getter takes a pointer to one.** A hand-written declaration with `*mut u8` or `*mut void` either conflicts
  with the header's prototype in the same C file or depends on an implicit pointer conversion the C compiler may warn
  about or reject; and it would be wrong for the setter anyway.

The same type is NEON's `uint8x16_t` (and, on x86-64, what `_mm_loadu_si128` gives as `__m128i`): libraries that hand
vectors across their C API use it, and ADRs 0089 and 0135 note that SIMD has no home in the language yet. This ADR
does not give it one: it adds only what crosses the boundary, a value with no arithmetic, as `CChar` (ADR 0080) is
for C's `char`.

## 2. Decision

```ceesafe
extern "C" {
    @header("Hypervisor/hv_vcpu.h")
    fn hv_vcpu_get_simd_fp_reg(vcpu: u64, reg: hv_simd_fp_reg_t, value: *mut CU8x16) -> i32;
    fn hv_vcpu_set_simd_fp_reg(vcpu: u64, reg: hv_simd_fp_reg_t, value: CU8x16) -> i32;
}

var q = CU8x16.zero();
check(unsafe { hv_vcpu_get_simd_fp_reg(id, HV_SIMD_FP_REG_Q0, borrow mut q as *mut CU8x16) })?;
let bytes: [u8; 16] = q.bytes();                       // to save
let back = CU8x16.of(bytes);                           // to restore
check(unsafe { hv_vcpu_set_simd_fp_reg(id, HV_SIMD_FP_REG_Q0, back) })?;
```

- **`CU8x16`**, a built-in value type: 16 bytes, aligned to 16, copyable. It is FFI-safe (§28.3): a parameter, a
  result, a pointer's target (`*CU8x16`, `*mut CU8x16`) and a field of a `@repr(C)` struct (at a 16-byte aligned
  offset, which the layout computes and asserts like any other). Its C type is
  `typedef uint8_t ceesafe_u8x16 __attribute__((vector_size(16)));` on GCC and clang, which is the same type and
  calling convention as Clang's `ext_vector_type(16) uint8_t`, NEON's `uint8x16_t` and x86-64's 16-byte vectors.
- **Its operations, and only these**: `CU8x16.of(bytes: [u8; 16]) -> CU8x16`, `CU8x16.zero() -> CU8x16`,
  `v.bytes() -> [u8; 16]` (element 0 first: the lowest-addressed byte in memory, lane 0), and `==` / `!=` (all 16
  bytes). No arithmetic, no lanes, no other conversion (N0207, N0208 as for `CChar`). The constant evaluator and the
  interpreter treat it as its 16 bytes.
- **cbind** maps a C vector type of 16 `uint8_t` or `unsigned char` (`ext_vector_type(16)` or `vector_size(16)`, a
  typedef of one included) to `CU8x16`, wherever it maps types: parameters, results, pointers, struct fields. Other
  vector shapes (`float32x4_t`, `__m256`, 8-byte vectors) are still left out with their note.
- **MSVC**: not in this ADR. A program that uses `CU8x16` and is built with MSVC stops at a `#error` in the generated C
  ("CU8x16 needs GCC or clang", ADR 0304), since MSVC has no `vector_size` (its `__n128` and `__m128i` are a later
  step, with a target of its own to test).
- **The name** follows `CChar`, `CLong` and `CULong`: C's own type, as the boundary sees it. A future SIMD type in the
  language (ADR 0089's alternative A) converts to and from it.

## 3. Alternatives

- **A C shim in CeeVM** (a function taking a pointer to 16 bytes and calling the setter): CeeVM is pure CeeSafe by its
  owner's decision, and the shim would be needed again by the next program that meets a vector in a C API.
- **A guest-run stub** (CeeVM has the guest's vCPU store or load its own registers through memory, with its MMU off):
  works without any language change, but borrows guest memory and runs code in the guest at the worst moment, and only
  CeeVM could use it.
- **A general `CVector<T, N>`**: the right shape once SIMD is in the language; today it would need generic
  const parameters at the boundary and C types for every lane type and width, with nothing asking for them.
- **`[u8; 16]` as an FFI type with an attribute** (`@vector`): arrays do not cross the boundary today (§28.3), and an
  attribute that changes how a type is passed is easier to get wrong than a type of its own.

## 4. Questions

1. The name: `CU8x16` (proposed: C's type, its lanes and width, as NEON names it), or something like `Simd128`?
2. MSVC: leave it for later as proposed (a `#error`), or include `__n128` / `__m128i` now?

## 5. Testing

- The corpus: run-pass (a program declares a C function in a test header that takes and returns `CU8x16` by value and
  through a pointer, and checks the bytes come back as sent, lane 0 first); compile-fail (arithmetic on it, `as` to or
  from it, an `[u8; 16]` where it is wanted: N0207, N0208, N0205); a `@repr(C)` struct with one, its size and offsets
  asserted.
- cbind: a header with `ext_vector_type(16) uint8_t`, `vector_size(16) unsigned char`, `uint8x16_t` and a
  `float32x4_t` (still left out, with its note).
- CeeVM: its bindings regenerated (`hv_vcpu_get_simd_fp_reg` and `hv_vcpu_set_simd_fp_reg` appear), and a vCPU's
  Q registers written, read back and compared, then saved and restored across a suspend.

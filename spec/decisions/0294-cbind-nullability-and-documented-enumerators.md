# ADR 0294 — `cbind` reads Apple's headers: nullability qualifiers and documented enumerators

- Status: **Accepted** by the owner, 2026-12-01 ("Start phase 0, and yes, fix gaps upstream", for CeeVM, a virtual
  machine manager written in CeeSafe whose phase 0 binds Hypervisor.framework). Raised by `ceesafec cbind` on
  `Hypervisor/hv_vm.h`, `hv_vcpu.h`, `hv_vcpu_types.h` and `hv_gic.h` (macOS 27 SDK).
- Scope: tooling.md §11.2; `src/tooling/cbind.cee` and its oracle `tools/cbind.py`; `tools/cbind_check.py` and its
  fixture. No language change.
- Released: ceesafec 0.95.47, 2026-12-02.

## 1. Context

`ceesafec cbind` (ADR 0095, ADR 0127) maps a C type's spelling, as clang's AST gives it, to CeeSafe's. Two things
that Apple's SDK headers have on nearly every declaration made it leave those declarations out:

1. **Nullability qualifiers.** Clang's `_Nonnull`, `_Nullable`, `_Nullable_result` and `_Null_unspecified` are part of
   the spelled type (`uint32_t * _Nonnull`, `hv_vm_config_t _Nullable`). No rule of §11.2 matched such a spelling, so
   every function with one was "a function with a parameter CeeSafe cannot take". From Hypervisor.framework this left
   out `hv_vm_create`, `hv_vm_map`, `hv_vcpu_create`, `hv_vcpu_get_reg`, `hv_gic_create` and every getter: 40 functions
   across the four headers, which is the framework's whole use.
2. **Documented enumerators.** An enumerator with a documentation comment (`/*! … */`, `/** … */`) has a
   `FullComment` child in clang's AST. Both implementations read any child of an enumerator as an initialiser whose
   value clang did not give, so the whole enum was left out as "an enum whose values clang does not give":
   `hv_reg_t`, `hv_exit_reason_t`, `hv_interrupt_type_t` and four more, whose constants every program needs.

## 2. Decision

- A type's spelling is read without its nullability qualifiers: each of the four words, whole, is removed before
  the spelling's spaces are collapsed. A nullability qualifier says what values a pointer may have; CeeSafe's raw
  pointers say nothing of that (any raw pointer may be null, type-system.md §27.2), so the binding is the one written
  for the same type without them. `uint32_t * _Nonnull` is `*mut u32`, `const char * _Nullable` is `*CChar`.
- An enumerator has an initialiser when it has a child whose kind ends in neither `Comment` nor `Attr`. A documented
  enumerator without one takes the value before it plus one, as C gives it.
- Both implementations change together: `tools/cbind_check.py` requires the same bytes from both.

## 3. Consequences

- A binding of an Apple framework is generated rather than written by hand: Hypervisor.framework's four headers give
  every function but the four whose parameters are clang vector types (`hv_simd_fp_uchar16_t`,
  `hv_sme_zt0_uchar64_t`), which CeeSafe has no spelling for and which stay listed as left out.
- A binding generated before this ADR stays valid: what it declared is declared the same way.
- Nothing is checked of nullability: passing a null pointer where the header says `_Nonnull` is the unsafe code's to
  avoid, as for any C precondition.

## 4. Testing

- `tests/cbind/fixture.h` gains `fx_fill`, with a parameter of each of `_Nonnull`, `_Nullable` and
  `_Null_unspecified` (one through a typedef of a pointer), `fx_handle`, whose result is `_Nullable`, and `enum fx_doc`,
  whose three enumerators are documented, the second with an initialiser. `tools/cbind_check.py` expects their lines,
  written from this ADR. The program over the binding calls `fx_fill`, so the C compiler checks the declaration
  against the header; it exits 50. The qualifiers are defined away for a C compiler that is not clang.

## 5. Implementation notes (2026-12-01)

- `cbCollapse` (src/tooling/cbind.cee) and `collapse` (tools/cbind.py, used by `top_const` and `type_of`, the two
  places that collapsed spaces) remove the qualifiers first; `cbNullabilityAt` is the script's
  `\b(?:_Nonnull|_Nullable_result|_Nullable|_Null_unspecified)\b`. `cbInitialised` and `initialised` replace the
  truth of `inner` in `cbValuesOf` and `values_of`.
- **Verified** (macOS arm64, Apple clang, 2026-12-01): `python3 tools/cbind_check.py --ceesafec out/ceesafec`,
  0 problems. `ceesafec cbind` and `tools/cbind.py` on the macOS 27 SDK's `hv_vcpu_types.h` write the same bytes
  (287 constants, `hv_vcpu_exit_t`); on `hv_vm.h`, `hv_vm_config.h`, `hv_vm_allocate.h`, `hv_vcpu.h`,
  `hv_gic.h` and `hv_gic_config.h` nothing is left out but the four vector-typed functions of `hv_vcpu.h`.

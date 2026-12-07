# ADR 0328 — Importing C symbols whose names C reserves

- Status: **Accepted** by the owner, 2026-12-07 ("I accept ADR 0328, commit it and release."). Proposed and
  implemented the same day on the branch `adr/0327-freestanding-llp64` (from 0.95.66), at the owner's instruction to
  fix this gap ("Also fix all the gaps", with ADR 0327 accepted). Met porting CosmoOS's kernel C on 2026-12-07.
- Scope: type-system.md §28.2 (the names rule), §39 (imported statics); `checkCName` and its callers for imported
  statics and functions (`src/check/ffi.cee`); the corpus. No change to what a program may define.

## 1. Context

type-system.md §28.2 requires every C name a program uses to be a valid C identifier, not a keyword, not reserved by
the C standard (`__x`, `_X`), and not one of CeeSafe's own prefixes (N0292). The reserved-name rule protects the
implementation's names from a program that *defines* one: an export, a C type CeeSafe declares, a static it owns.

It is applied to imports too, where it protects nothing: an `extern "C"` static or function defines no symbol, it
names one that the platform already defines. Linkers and C implementations define such symbols under reserved names,
and C code reads them as ordinary externs:

- section bounds a linker script defines: CosmoOS's `__ex_table_start` and `__ex_table_end` (its exception fixup
  table), `__ksymtab_start` and `__ksymtab_end` (its exported symbols), and in general `__start_SECTION` and
  `__stop_SECTION`, which GNU ld and lld define for every section whose name is a C identifier;
- `__bss_start`, `__executable_start`, `__dso_handle`, compiler-rt and libgcc entry points.

Porting CosmoOS's `kernel/core/extable.c` and `kernel/module/ksym.c` on 2026-12-07 met it: `static __ex_table_start:
ex_entry;` is N0292, and so is `@cname("__ex_table_start")` on a static of another name. CosmoOS renamed the
symbols in its linker scripts (`kernel_ex_table_start`, …) to import them. A program that does not own the linker
script, or whose symbols are the linker's own (`__start_SECTION`), has no such way out but C.

## 2. Decision

1. **Imports may name reserved symbols.** In an `extern "C"` block, the C symbol of a static or of a function, given
   by its name or by `@cname("symbol")`, may be a name the C standard reserves (`__x`, `_X`). It must still be a valid
   C identifier, not a C keyword, and not one of CeeSafe's prefixes (N0292 for each, as before): `ceesafe_`, `cee_`,
   `CEE_`, `ceeX…` are the generated code's, and an import of one could capture a runtime or generated name.
2. **Nothing else changes.** An `@export` function's or static's symbol, a C type's or struct's name, a member name,
   an imported enum's name and a configuration macro (`@cfg`) are checked as before: a program still defines no
   reserved name, and the C types and members it declares are matched by the C compiler against the headers, whose
   own reserved members (`__pad`) are left out of a CeeSafe declaration rather than named.
3. **The lowering is unchanged.** An imported static is named by its symbol and declared by its headers (§39.6); an
   imported function by its symbol. The C compiler checks the use against the header's declaration, as for any import.

## 3. Alternatives considered

- **Allow reserved names only through `@cname`.** It would make the reserved spelling explicit, but the CeeSafe name
  of an import is already its C symbol by default, and `static __start_data: u8;` reads as plainly as the C it
  matches. Refused as a distinction without a safety difference: the import defines nothing in either spelling.
- **A list of known linker symbols.** Incomplete by nature (`__start_SECTION` is open-ended, and every linker script
  adds its own). Refused.
- **Keep the rule; rename in the linker script.** What CosmoOS did. It works only where the program owns the script,
  and it changes a public symbol to suit the language. Refused as the general answer; CosmoOS may keep its names.

## 4. Consequences

- A port of C that reads linker-defined bounds imports them as the C did, by the same names.
- The diagnostic for a reserved *definition* is unchanged; its message now says, for an import of a CeeSafe prefix,
  why the prefix is refused even there.

## 5. Testing

- check-pass: an `extern "C"` block importing `static __ex_table_start: u8;`, `@cname("__start_data") static
  START: u8;` and `fn __builtin_like_helper() -> i32;`, each used.
- check-fail (N0292, written from this ADR, each passing on 0.95.66 as a refusal it should keep): an `@export("__x")`
  function, an `@export("__x")` static, an import named `cee_thing` and one whose `@cname` is `ceesafe_x`, and an
  import named `int` (a keyword).
- emit-c / ffi: a program whose C harness defines `__ex_table_start` and `__ex_table_end` as arrays and whose
  CeeSafe code counts the elements between them through imports of those names; built and run on the host.

## 6. Implementation and evidence

`checkImportedCName` (`src/check/ffi.cee`) is `checkCName` without its reserved-name reason; imported statics and
`extern` functions use it, every definition and `@export` keeps `checkCName`. The corpus programs are
`check-fail/adr0328-reserved-names.cee` (the refusals that stay) and `ffi/adr0328-reserved-imports` (`__rsv_table_start`,
`__rsv_flag` and `__rsv_sum` imported and used, run on the host); `check-fail/ffi-declarations.cee`'s `fn
__reserved();` is no longer an error. Both new programs fail on 0.95.66. See ROADMAP §10's row for the tests that were
run.

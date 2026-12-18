# ADR 0382 — A package's tests have a scope of their own

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "One namespace per package, tests included: … a test file's helper
  (`failure`, `contains`, `Registered`) collides with a library's private one. `Scratch` is a built-in name").
- Scope: type-system.md §2 (name lookup: one scope more), tooling.md §10.1 (where tests are); the checker's scopes
  (`src/check/declare.cee`, `packages.cee`, `suggest.cee`), C names of test items (`src/backend/c_names.cee`);
  diagnostics.md (N0201's message); the guide's testing page; the corpus.

## 1. Context

1. **What the port met, re-checked with 0.95.102** (2026-12-17, a package with `src/a.cee`, `src/b.cee` and
   `tests/t.cee`):
   - a `private enum Command` in one file beside a `public interface Command` in another: **accepted** since ADR 0230
     (each file's private items have a scope of their own). That half of the row is fixed;
   - a test helper `fn failure()` in `tests/t.cee` beside `private fn failure()` in `src/a.cee`: accepted, for the same
     reason;
   - a test helper `fn contains()` (internal, the default) beside an internal `fn contains()` of the library:

     ```text
     tests/t.cee:2:4: error[N0201]: 'contains' is already defined
     ```

   - a library file calling an item of `tests/`: N0200, "cannot find function". So test items already occupy the
     package's scope without being visible to its sources: a test file can break the library's names and never serve
     them.
2. **Workaround today**: mark every test helper `private` (one file each), or name them apart.
3. `Scratch` is one of the built-in names no item may take (§2, "Reserved names"); that is by design and not this
   ADR's subject.

## 2. Decision

- **The test scope.** The items of the files under a package's test directories (`tests = [...]`, by default
  `tests`), other than `private` ones, share a scope of their own, the package's **test scope**. Items of the package's
  sources never see it (as today, now by rule).
- **Lookup in a test file**, in this order: a local, parameter or type parameter; the file's own private item; the
  **test scope**; the package's item; `dep.X` and the file's imports; lib/core's item and a built-in function. So a test
  helper may have the name of a package item, and hides it in test files only, as a private item hides a package item
  in its file (ADR 0230).
- **Lookup in a source file** is unchanged (the test scope is not on it).
- Two test items of one name in the test scope are N0201, as two package items are. `@test` functions are in the test
  scope; their names are the test names, so they stay unique across the package's tests.
- **No warning** for a test item that hides a package item: a private item hiding one in its file has none either
  (ADR 0230). A test that wants the library's item names its helper apart, as today.
- **C names.** Test items get a prefix of their own in C (`ceeF_test_…`), so a test and a library item of one name
  never meet in the generated program.

  *Implementation note (2026-12-17).* The mark is `0t_` (`ceeF_0t_contains`, c-backend.md §2.1), not `test_`: a
  package function named `test_contains` would have met `ceeF_test_contains`, and no name has `0t` where the mark
  goes. The generated harness, which calls the tests, is one of the test files (its directory counts as a test
  directory); its entry function keeps the package scope and its C name. The fixture is tests/packages/test-scope,
  checked by tools/package_tests.py (check 50).

## 3. Alternatives considered

- **Test files' items private by default.** Simple, but helpers shared between test files (a fixture builder) would
  then need a visibility word that means "the tests", which the language does not have.
- **No change; write `private`.** It works per file, and leaves the asymmetry of §1.1 (items invisible to the
  library that still collide with it).
- **Per-file scopes for every file** (no package scope). Changes every package, for a problem that tests have.

## 4. Consequences

- **Compatibility.** Every package that checks today checks after: the change only turns N0201 into accepted
  programs, and no source file loses a name.
- **Safety, ownership, determinism.** Unaffected: a naming rule. `build` already leaves tests out.
- **Interface records** (ADR 0082) describe the package's sources only, as today; the test scope is never exported.

## 5. Testing

- run-pass (a package test with `tests/`): a test helper named like an internal library function, used by a test;
  two test files sharing a helper; the library's own function still used by the library; `ceesafec test` natively
  and with `--interp`.
- check-fail: two test helpers of one name in two test files (N0201); a library file naming a test helper (N0200).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Give a package's tests a scope of their own, consulted before the package's in test files (§2)? Recommended:
   **yes**.
2. Keep `Scratch` and the other built-in names reserved for items (§1.3)? Recommended: **yes** (by design, §2 of
   type-system.md).

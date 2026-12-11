# ADR 0342 — Test dependencies: `[test-dependencies]`, built only for the tests

- Status: **Accepted** by the owner, 2026-12-11 ("I accept the ADR as written"), §6's questions as recommended:
  `[test-dependencies]`, the test directories only, released on its own as 0.95.80. Proposed the same day.
- Raised by cee-proxy-6a, moving cee-proxy off OpenSSL (ceetls ADR 0007). cee-proxy's `cp_tls` and `cp_acme` kept
  CeeSafeLibs' `pkey` (OpenSSL) only so their tests could check ceetls's signatures against an independent verifier.
  Their tests were the only users, yet `pkey`'s C and `-lcrypto` went into the `ceeproxy` binary. Written by the
  ceetls session at the owner's word ("go ahead").
- Scope:
  - the manifest (`src/packages/manifest.cee`): a new table;
  - resolution (`src/packages/resolve.cee`, `src/packages/workspace.cee`) and the build's package list
    (`src/main.cee`);
  - one check on imports, and one new diagnostic, N0409 (`src/diagnostics/catalog.cee`);
  - `publish` (`src/packages/publishing.cee`): the table is not part of an index entry;
  - `spec/tooling.md`, the guide's manifest page and the book.
  - No language, type-system or emitter change.
- Release: 0.95.80, agreed with ceeui-e8 and ceevm-d0, once accepted and implemented.

## 1. Context

A package's tests are part of the package (ADR 0049 §3.1). `check`, `fix` and `test` add the root's test directories
(`tests = ["tests"]`) to its sources; `build` and `run` leave them out and emit no `@test` function. The tests can
use only the dependencies in `[dependencies]`, and those are the program's dependencies too.

Every resolved dependency is part of every build (`src/main.cee`, the loop over `workspace.resolved`). Each brings
its sources, its C files, its `links` and its `[target.*]` links, whether or not the program's code imports it.
`includeTests` gates only the root's test directories, not what they import.

So a dependency that only the tests need costs the program:

- **Its C and its libraries are linked.** In cee-proxy, CeeSafeLibs' `pkey` put OpenSSL's libcrypto into the release
  binary. Nothing outside the tests called it.
- **It is compiled every time.** A large test-only dependency, a fixture generator or a reference implementation,
  slows every `build`.
- **The workaround loses access.** cee-proxy moved the tests into a new package, `pkgs/cp_xcheck`, that depends on
  `cp_tls` and `cp_acme`. Its tests now see only their public API, not the private items a test directory sees.
  ceetls does the same for its OpenSSL comparisons (`tools/differential`, `tools/tls_against_tls`).

Other package managers have this split: Cargo's `[dev-dependencies]`, npm's `devDependencies`, Go's test-only
imports (by file name).

## 2. Proposal

### 2.1 The table

```toml
[dependencies]
ceetls_pkey = { git = "https://github.com/CeeSafe/ceetls.git", rev = "f57159e…", dir = "pkey" }

[test-dependencies]
pkey = { git = "https://github.com/CeeSafe/CeeSafeLibs.git", rev = "34b0a54…", dir = "pkey" }
```

- Entries are written as in `[dependencies]`: a path, a git source or a registry version, and the same checks apply
  (N0321, N0322).
- A name in both tables is N0321: one name has one meaning.
- **Only the root's table counts**, as with `[patch]` (ADR 0174). A dependency's tests are never built, so its test
  dependencies are never read, fetched or locked.

### 2.2 Which builds have them

| Command | The root's tests | Its test dependencies |
|---|---|---|
| `check`, `fix` | yes | yes |
| `test` | yes | yes |
| `build`, `run` (and `run --interp`) | no | no |
| `fetch` | — | resolved and locked |

When they are left out, they are not resolved for that build either. Their sources, C files and links are absent
from the build, and its output cannot differ because a test dependency exists.

### 2.3 Who may import them

Only files in the root's test directories may import a test dependency. An import of one from the package's
sources is **N0409**: "'pkey' is a test dependency: only the tests (`tests = [...]`) may import it; move the test to
a test directory, or move 'pkey' to [dependencies]".

`check` reports N0409, so a mistake is found before `build`. Without the rule, `check` would pass and `build`
would fail with an unknown package, because `build` has no test dependencies.

`@test` functions in the package's sources keep working, with `[dependencies]` only. Imports are per file, so a test
that needs a test dependency goes in a test directory.

### 2.4 The lock and conflicts

- `fetch` resolves both tables and writes one `ceesafe.lock` with all of them. `build` looks up only what it
  reaches, so the entries it does not use are harmless and the lock is the same for every command.
- A package reached through both tables from two sources is N0326, as today, reported by `fetch`, `check` and
  `test`. `[patch]` resolves it.
- A test dependency's own dependencies are ordinary dependencies of it, as any package's are.

### 2.5 Publishing

`publish` leaves `[test-dependencies]` out of the index entry's requirements, since no dependent builds them. The
manifest in the published archive keeps the table, so the package's own tests still build from it.

## 3. Alternatives considered

- **A separate test package (cee-proxy's `cp_xcheck`).** It works today, but its tests reach only the public API,
  and each project needs another manifest and directory for it. This ADR keeps it possible.
- **Linking only what the program imports.** This would mean pruning the resolved graph by imports before building.
  Imports name packages, but a package's C and links are package-wide, and a test still needs its dependency
  declared somewhere. A declared table is explicit and cheap; pruning could come later for `[dependencies]` too.
- **`@cfg(test)` on imports.** CeeSafe has `@cfg`, but a file-level condition on imports is new language. The
  dependency would still be declared in `[dependencies]` and resolved for `build`, which does not fix the link.
- **Cargo's name, `[dev-dependencies]`.** Recognisable, but "dev" says less: in CeeSafe these are used by the tests
  and nothing else. There is no `examples` or `benches` target that a wider name would cover (§6, question 2).

## 4. Not in this ADR

- Tests limited to the public API (ADR 0049 §3.1's later addition), which would be another kind of test directory.
- Benchmarks and examples, and dependencies for them.
- Pruning `[dependencies]` by what is imported.
- `[target.*]`-specific test dependencies. `[target.OS]` tables keep their current meaning; test dependencies are
  for every system.

## 5. Testing

- `tests/packages/test-dependencies`: an executable whose test directory imports a library listed in
  `[test-dependencies]`. The library has a C file and a `links` entry.
  - `test` passes, and the test uses the library.
  - `build`'s emitted C and link line have neither the library's C nor its link.
  - `check` passes.
- `tests/packages/package-errors`:
  - an import of a test dependency from `src/` is N0409, with `check` and with `build`;
  - a name in both tables is N0321.
- A dependent of that executable's package builds without fetching its test dependency (the dependent's lock has
  no entry for it).
- `fetch` then `build --offline` with test dependencies never fetched: the build needs no test dependency, so
  `--offline` succeeds.
- The corpus and the self-host build unchanged: no existing manifest has the table.

## 6. Questions for the owner

1. Accept §2: a root-only table, built for `check`, `fix` and `test` only, importable only from test directories
   (N0409), in the one lock? **Recommended: yes.**
2. Call it `[test-dependencies]`, or Cargo's `[dev-dependencies]`? **Recommended: `[test-dependencies]`.** It says
   exactly when they are built. Accepting `dev-dependencies` as a second spelling would make two names for one thing.
3. Should `@test` functions in the package's sources also be allowed to use test dependencies, through a
   file-level marker? **Recommended: no, not now.** A test directory already has the package's private items, so
   moving such a test costs little.
4. Release on its own as 0.95.80, agreed with ceeui-e8 and ceevm-d0? **Recommended: yes.**

## 7. Implementation (2026-12-11)

- `src/packages/manifest.cee`: `[test-dependencies]` is a manifest table, read by `readDependency` into
  `Manifest.testDependencies`; a name also in `[dependencies]`, or given twice, is N0321.
- `src/packages/resolve.cee`: `resolveWorkspace` takes whether the root's tests are in the build, and `fetch` always
  has them. `resolveAll` queues the root's test dependencies as its own dependencies only then. The lock is required
  for them only then, and an unused `[patch]` is reported only when everything is reached. `Workspace.packageInfo`
  gives every package its test dependencies' names and its test directories (absolute), and the root alone
  `testsIncluded`.
- `src/check/packages.cee`: `fileDependencies` is a file's dependencies: its package's, and in a test directory its
  test dependencies when they are included. `rewritePackageNames` takes the package and the file's disk path; an
  import of a test dependency from another file is N0409. `dependencyNamedIn` gives the same answer to qualified
  names `dep.X` (`checkQualified`, the package model, `visiblePackageItem`, shadowing).
- `src/host/package_check.cee` (`check` per package, ADR 0082): the root's test dependencies are edges of its
  closure, at their manifest lines for N0364. `check --all` leaves out the tests of another package that has test
  dependencies, which are never resolved. The MCP server's copy of the packages is `copyPackageInfo`.
- `main.cee`, `tooling/compile.cee` (the language server), `commands.cee` (`fetch`) and `publishing.cee` pass whether
  the tests are in. `publish` writes only `[dependencies]` into the index entry, as before.
- N0409 in `spec/diagnostics.md` (the catalog regenerated) and the book's Appendix F. `spec/tooling.md` §4.2 and
  §4.5, and the guide's packages page.

Evidence: `tools/package_tests.py`'s case 47 on `tests/packages/test-dependencies`. `test` in app passes through
`checker`, a library with a C file. `check` is clean per package, with `--whole-program` and with `--deny-warnings`.
`build --emit c` has neither checker's C nor a link file, and the program runs. misuse's import from `src/` is N0409
with `check` and with `build`. both's name in two tables is N0321. user, depending on lib whose test dependency does
not exist, fetches, builds and passes `check --all`, and its lock has no entry for it.

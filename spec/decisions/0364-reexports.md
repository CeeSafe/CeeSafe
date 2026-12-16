# ADR 0364 — Re-exports: `public import` hands a dependency's items on

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/lang`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for the
  owner are §7.
- Scope: grammar.md §2 (`ImportDecl`), type-system.md §2 (a new paragraph, "Re-exports", and the imports and lookup
  paragraphs), diagnostics.md (N0415, new; N0313's and N0100's wording), the parser and AST (`Unit.publicImports`), the
  AST dump, the formatter, the checker's package model (src/check/packages.cee), the Tree-sitter grammar, the guide's
  Packages chapter, tools/package_tests.py §49 and the corpus. No NIR, interpreter, C backend, runtime, manifest or
  lock change: a re-exported name is resolved to the item it names before anything else sees it.

## 1. Context

1. The gap: "No re-exports. A package can't hand on a dependency's types." Laravel for Rust gives an app everything
   with `use laravel::prelude::*;`. The CeeSafe port's app skeleton lists `httpserver`, `web_http` and `json` in its
   own manifest, beside `laravel`, only to write `import httpserver.Handler;` and the like: the framework's own
   signatures name those types (`Handler<AppState>`, `Context`, `Reply`), and an app cannot name a type of a
   package it does not depend on directly (N0310).
2. CeeSafe's model (type-system.md §2, ADR 0013): a package is one scope of items; `dep.X` names a dependency's public
   item; `import dep;` brings every public item of `dep` into one file, `import dep.X;` one; a name two imports
   provide is N0313 where it is used. A package has no modules inside it, so the "prelude" is the package itself:
   `import laravel;` already gives an app every public item of laravel. What it cannot give is another package's.
3. Listing the dependencies again in the app ties the app to the framework's choice of libraries and their versions,
   which the lock resolves once anyway: the app's manifest only repeats them.

## 2. Decision

### 2.1 The declaration

```text
ImportDecl = 'public'? 'import' Identifier ('.' Identifier)? ';'
```

```cee
// laravel/src/prelude.cee
public import httpserver;            // every public item of httpserver
public import web_http.Request;      // one item
public import json.Value;
```

`public import dep;` and `public import dep.X;` are an import (the file sees the items, as before) and a
**re-export**: the items become names of the package for every package that depends on it. `dep` must be a dependency
of the package (N0310), and `X` one of its public items (N0311, N0312), as for any import. `internal import` and
`private import` are N0100: a plain import is already its file's alone, and the package's own files see a dependency
directly.

### 2.2 What a dependent sees

A package's names, as another package sees them, are its own public items and the names it re-exports. A re-exported
name is **the same item**, not a copy or an alias: `laravel.Handler` is `httpserver.Handler`, with its type identity,
its impls, its methods' visibility, and its messages and C names written as `httpserver.Handler`. So with only
`laravel` in its manifest an app writes:

```cee
import laravel;                       // laravel's own items and every name it re-exports

impl Handler<AppState> for Home { … } // httpserver's interface
fn show(v: laravel.Value) { … }       // json's struct, through laravel
```

`laravel.X` in a type, an expression, a pattern or a struct literal, `import laravel.X;` and `import laravel;` all see
re-exported names. A re-export of a re-export works the same: the dependency graph has no cycles (tooling.md §4), so
following re-exports always ends at the package that declares the item.

What a package declares itself and what it re-exports by name settle a name; a whole-package re-export provides the
rest. In order:

1. an item the package declares (`public` or not) means that item; a whole-package re-export that provides the name
   does not export it;
2. else `public import dep.X;` means `dep`'s `X`;
3. else the whole-package re-exports that provide `X` publicly, which must all mean one item (§2.3).

### 2.3 One item for each name: N0415

A package gives other packages one item for each name, decided when the package itself is checked, not where a
dependent uses the name. **N0415**, at the later `public import`:

- a re-export by name of a name the package declares (its `public` or `internal` items; a file's `private` items are
  that file's, ADR 0230, and do not count): "'Context' is an item of this package, so it cannot also be re-exported
  from 'server'";
- two re-exports by name of one name that mean two items;
- two whole-package re-exports that both provide a name as two items, which the package neither declares nor
  re-exports by name: "'PORT' is a public item of both 'server' and 'http', which this package both re-exports:
  choose one with 'public import server.PORT;'".

The same item re-exported twice (two files, or by name and whole) is no error.

The check is in the re-exporting package and not at each use (as N0313 is for imports) so that the author of the
library sees it, once, and a library's users never meet an ambiguity they cannot fix. Its cost: a dependency that adds
a public name that another whole re-export already provides makes the re-exporting package fail until it chooses. A
re-export by name settles it, and an author who wants stability re-exports by name.

### 2.4 Imports beside it

- **One item through two imports is not ambiguous.** An app that imports `laravel` and also `httpserver` (a direct
  dependency of its own) sees `Handler` through both; N0313 now compares the items, not the packages that provide
  them.
- **An import of one item settles its name in its file.** `import server.Reply;` beside `import server;` and
  `import http;`, which both have a `Reply`, means server's, and is not N0313. This is the rule §2.2 gives a package's
  names, applied to a file's: it lets the file that re-exports write the names it re-exports, and it changes no
  program that was accepted.

## 3. Alternatives

- **`export` or `pub use`, a new keyword.** `public` already says "visible to other packages", and an import already
  says what is brought in; their combination says exactly "hand these on". No new word.
- **Aliases (`public import json.Value as JsonValue;`).** A second name for one item, in messages and errors, and
  nothing the gap needs. Left out; a later ADR can add `as` if a package needs to rename around a clash.
- **Implicit transitive visibility** (a dependency's dependencies' public items visible to its dependents). Every
  package's names would grow with its dependencies' and change when they do; a library would no longer choose its
  interface.
- **N0313 at the use for two whole re-exports** (Rust's rule for glob re-exports). An app would meet an ambiguity it
  can only resolve by naming the library's dependency, which it does not list. Rejected for §2.3.
- **A `prelude` package by convention, made by a generator.** Writing a struct of the same fields in a second package
  makes another type; the types must be the same items for `impl Handler<AppState>` to mean httpserver's interface.

## 4. Consequences

- An app lists `laravel` alone; `import laravel;` gives it httpserver's `Handler`, `Context` and `Reply`, web_http's
  types and json's, as far as laravel re-exports them.
- A library's re-exports are part of its interface: removing one, or a re-exported dependency removing an item, breaks
  its dependents as removing a public item would.
- Messages name an item by the package that declares it (`httpserver.Reply`), as they did.
- `ceesafec doc` lists a package's own items; re-exported names are not listed (a later change can list them under
  their declaring package).

## 5. Implementation

- Parser: `Unit.publicImports` (one `bool` for each import), `public import` before the items, `internal`/`private`
  before `import` N0100; the AST dump writes `(public import …)`, the formatter starts the line at `public`.
- Checker (src/check/packages.cee): `Checker.reexports`, every `public import` of a package of the build;
  `exportOrigin(package, name)` follows §2.2 to the package that declares the item; `sharedOrPrivate` (for `dep.X` and
  `import dep.X;`), `exportedEntity` (for `import dep;`), `checkQualified` (N0311/N0312) and N0401 (ADR 0074 §2.10)
  look through it; `exportedNames` lists a package's names for N0313, which keeps one provider per item and leaves out
  the names a file imports by name; `checkReexports` is N0415. Everything is by name and package before any item is
  declared, so it costs nothing where no package re-exports.
- The Tree-sitter grammar: `import_declaration` takes a visibility.

## 6. Tests

- `tests/packages/reexports` (tools/package_tests.py §49): `frame` re-exports `server` and `http` whole, server's
  `Reply` and `PORT` by name (both have them) and json's `Value`; `outer` re-exports `frame`. `app` lists only `outer`
  and uses an interface (implemented), structs (literal, field, `outer.Reply { … }`), an enum in a pattern, a generic
  struct's static function, a function, a constant and `import outer.Request;`: clean on `check` (twice: the second
  from the interface records, and `--whole-program`), and it prints 8239 and 12 interpreted and compiled. `both`
  imports `frame` and `server`: not N0313. `clash`: N0415 three ways and N0312. `hidden`: N0311 for an item the
  re-exported package keeps.
- `parse-pass/adr0364-reexports.cee` (the AST dump), `parse-fail/adr0364-import-visibility.cee` (N0100).

## 7. Questions for the owner

1. Re-export with `public import dep;` and `public import dep.X;` (§2.1)? Recommended: **yes**.
2. Report two whole re-exports of one name in the re-exporting package (N0415), not at a dependent's use (§2.3)?
   Recommended: **yes**.
3. Let an import of one item settle its name over whole-package imports in a file (§2.4)? Recommended: **yes**.

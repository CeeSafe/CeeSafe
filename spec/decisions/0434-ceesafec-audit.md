# ADR 0434 — `ceesafec audit`: the trusted code a package and its dependencies bring

- Status: **Accepted** by the owner, 2026-12-22 ("I accept ADR 0433 as recommended", its number then), and implemented the
  same day, §7: every question of §6 answered as recommended. Proposed the same day, asked for by `ASSURANCE_ROADMAP.md` (Phase 0, item 3), whose recommendation this
  works out; §2.8 says where it departs from it.
- Scope: a new command (`src/main.cee`, a new file under `src/tooling/`), a manifest reading that keeps every system's
  `[target.OS]` table (`src/packages/manifest.cee`), tooling.md (a new §14; §4.4, §6.3, §12.1), threat-model.md §3 and
  §5, the MCP server (`ceesafe_audit`), the guide. No change to the language, and none to what `check` or `build` do.

## 1. Context

1. **What is missing.** threat-model.md §5 tells a package's reviewer to read its `unsafe` blocks, its `extern "C"`
   declarations, its `.c` files and whether its manifest says `trusted = true`. Nothing lists them. For the libraries
   `tools/trust_count.py` counts them, but it is this repository's tool, not installed with `ceesafec`, and it knows
   nothing of manifests or dependencies.
2. **`unsafe` alone is the wrong count.** CeeSafeLibs' `ngtcp2` has one `.cee` file with no `unsafe` block, and its
   manifest compiles 49 C files into the program. A search for `unsafe` calls it clean.
3. **The syntax tree is enough.** A throwaway script over `ceesafec parse --dump-ast=json` (0.95.118, 2026-12-22)
   gives, for `lib/core`, `lib/kernel` and `lib/std`, the numbers `trust_count.py` finds by patterns, in every
   column: 707 `unsafe` blocks, 23 `unsafe fn`, 513 C functions, 406 of them with `@effects`, 16 `@threadSafe`
   types. No type check is needed, so a package that does not check can still be audited. Parsing
   laravel (148 files, and its tests) and writing the trees took 0.8 s on the owner's Mac.
4. **What the manifest reader drops today.** Only the build's `[target.OS]` table is kept: another system's is checked
   and forgotten (`readNativeField`'s `apply`). A leading `$NAME` is replaced when the manifest is read, and an unset
   one is N0321. So a summary made with today's reader would differ between macOS and Linux, and between two machines.
5. **What the lock's hash covers.** The manifest, the `.cee` files under `sources` and the files `c` names
   (`packageHash`, `src/packages/workspace.cee`). Not the headers those C files include, nor a `.c` file included by
   another, nor a library in the checkout that `lib-dirs` points at. The locked commit names their contents when they
   are fetched, but N0325 does not notice one changed in the cache afterwards.

## 2. Decision

### 2.1 The command

`ceesafec audit` reads the package of the nearest `ceesafe.toml` and every package a build of it links, and prints the
trusted code each one brings. It counts and lists; it does not judge. There is no score, no threshold and no warning,
and no other command prints any of it.

```text
tls 0.1.0 (this package)
  unsafe: 60 blocks, 47 unsafe fn
  C declarations: 67 functions in 1 block, 67 state @effects
  links: ssl, crypto
  [target.macos] lib-dirs: /opt/homebrew/opt/openssl@3/lib

pkey (path ../pkey, no hash)
  unsafe: 8 blocks, 14 unsafe fn
  C declarations: 24 functions in 1 block, 24 state @effects
  links: crypto
  [target.macos] lib-dirs: /opt/homebrew/opt/openssl@3/lib

ceesafec 0.95.118: the libraries and the runtime are trusted too (spec/threat-model.md §3.1)
```

The numbers are those packages' on 2026-12-22, by §1.3's script; the layout is the proposal. A package with nothing to
list has the one line `no trusted code of its own`.

### 2.2 What is counted

For the root package, then each package of the lock in the lock's order:

| Line | What it says |
|---|---|
| the heading | the name, the version if it has one, and the source: `this package`; a git repository, commit and `dir`; a registry index and version; or a path, with `no hash` (tooling.md §4.3) |
| `trusted = true` | the manifest says it, with the number of `@threadSafe` types |
| `unsafe` | `unsafe { }` blocks, statements and expressions together, nested ones each; and `unsafe fn`, methods and interface methods included |
| C declarations | functions declared in `extern "C"` blocks, and how many state `@effects`; imported statics; the headers `@header` names |
| `c` | the C files the manifest compiles in: their number, and with `--list` their paths |
| `links`, `frameworks`, `lib-dirs`, `include-dirs` | as the manifest writes them |

- **`@effects` on a C function is the claim, not the absence of one**: a declaration without it is taken to have `sleep`
  and `alloc` (type-system.md §32.1). The guide says so beside the example.
- **Counts are of the text.** A generic function counts once, code the program never calls counts, and so does a
  function under `@cfg`.
- **Left out:** the test directories and the root's `[test-dependencies]`, which a build does not link; a
  dependency's own test dependencies, which are never read.
- **Every system's table is listed**, under its name, whatever the machine. A `$NAME` is printed as written, never
  replaced, and an unset one is not an error here. So the output depends on the package and its lock only (§1.4).

### 2.3 `--list`

Each site after its package's lines: `file:line`, what it is, and for `unsafe` the first line of the `Safety:` text of
the function or `drop` block it is in (N0283 requires one). A file is named by the path a `Location` has (ADR 0389):
relative to its package's root, a dependency's after its package's name. No path of the machine is printed.

### 2.4 `--format json`

One document: `version` (1), `ceesafec`, and `packages`, each with `name`, `version`, `source`, the counts of §2.2, the
manifest's fields by table, and `sites` (always, with the whole `Safety:` text). New members may be added within a
version; one is removed or changed only in a new one, as for the tree's JSON (ADR 0393 §2.3).

### 2.5 `--write FILE` and `--check FILE`

`ceesafec audit --write ceesafe.audit` writes the summary to a file the package commits. `--check ceesafe.audit` exits 1
when the file is not what `--write` would write now, and prints the lines that differ. In a package's CI, a
dependency's update that adds `unsafe` or a C file is then a reviewed edit of that file.

The file is §2.1's text with three differences, so that it changes when trusted code does and not otherwise:
- no commit, version or hash: the lock has them, and every update would change the file;
- no line for `ceesafec`: another compiler version is not a change to the package;
- the C files' paths, one a line, since one file replaced by another leaves the number as it was.

**What it does not show.** Equal counts are not equal code: an update that rewrites the inside of an `unsafe` block, or
of a C file, passes `--check`. The guide says this where it describes the option: the check says that there is
something new to read, never that there is nothing.

### 2.6 Files, errors and exit statuses

- With file arguments, `audit` counts those files as one package, with no manifest, as `parse` does. §4's test needs it.
- Packages are resolved as `check` resolves them: from the lock (N0324 if it does not match), fetching a locked commit
  that is missing unless `--offline`. Nothing runs but `git` (ADR 0013).
- A file that does not parse is reported with its diagnostics, and no summary is printed: a partial count would read
  as a whole one.
- Status 0, or 1 for diagnostics or a `--check` that differs, or 2 for a usage error, which `--check` with `--write` is,
  and either of them with `--list` or `--format json`.

### 2.7 What it cannot see

The command prints none of this, and tooling.md §14 and threat-model.md say it:
- what a C file includes, or what is inside a linked library: they are named, not read;
- flags given to one build (`--cflag`, `--ld`), which are not the package's;
- whether a `Safety:` line or an `@effects` is true.

It is not a search for known vulnerabilities, which is what `cargo audit` and `npm audit` do. The first line of its help
says so (§6, question 1).

### 2.8 Where this departs from the roadmap's recommendation

- **`tools/trust_count.py` stays independent.** The roadmap would have it take lib/'s numbers from the compiler. Two
  counts made in different ways check each other, and AGENTS.md wants expected values from outside the code under
  test: the contract suite compares them instead (§4).
- **The committed file leaves out the commit** (§2.5), which the printed summary has.

### 2.9 The MCP tool

`ceesafe_audit`, with `package`, `files` or `paths` as tooling.md §6.2 has them, returns §2.4's document. An agent that
adds a dependency can then say what it brings. Like the server's other tools it fetches and writes nothing.

## 3. Options not taken

- **A tool beside the compiler.** Users have `ceesafec` and not this repository's `tools/`, and a second reader of
  manifests, locks and checkouts would drift from the first.
- **Print it on every build**, as Rattle prints its axioms. A build here is quiet, and a line seen every time is read
  once.
- **A score or a limit** (`--max-unsafe 10`). One block may be a line or a page; a limit teaches a package to write
  larger blocks.
- **A digest of the trusted code in the committed file**, which would close §2.5's gap. Every edit inside a function
  with an `unsafe` block, and every edit of a C file, would then need the file written again, and a file rewritten
  that often is not read. It can be added later as a line of its own.
- **Refuse a dependency** that has `unsafe` unless the root allows it. That is a rule of the language's package system,
  not a report, and needs its own ADR.

## 4. Proposed tests (none has been run)

- `tools/cli_check.py`: the command, its help, its options against tooling.md §12.1, and each exit status of §2.6.
- `tools/package_tests.py`: a root with a path dependency and a git dependency, with one of each line of §2.2; the same
  output from another directory, with `$NAME` unset, and with a table for each system; test directories and test
  dependencies left out; a file that does not parse.
- `--check`: passes on what `--write` wrote; fails, naming the line, after a block, a C file, a link or
  `trusted = true` is added; passes after a comment is added, and after a dependency's commit changes and its trusted
  code does not.
- The contract suite's `trust count` step also runs `ceesafec audit --format json` on each library's files and compares
  it with `trust_count.py`'s numbers.
- The MCP tool in `tools/mcp_package_check.py`.

## 5. Consequences

- The manifest reader gets a form that keeps each table as written, beside the resolved one that builds use. This is the
  only change to existing code of any size.
- threat-model.md §5 names the command in place of a list to look for by hand, and §4.3 gains the hash's limit (§1.5).
- Closing that limit, by hashing more of a checkout or by checking it against its commit, changes every lock file or
  costs a `git` call for each package. It is left to an ADR of its own.
- The book's appendices of commands and of MCP tools each gain a row.

## 6. Questions for the owner

1. **The name:** `audit`, or another, such as `trust`? In cargo and npm `audit` looks up known vulnerabilities, and a
   reader may take a clean run for that. Recommended: **`audit`**, as the roadmap has it, with the help's first line
   saying what it is not. It is the word threat-model.md's readers will look for.
2. **`--write` and `--check` in the first version**, or the report alone first? Recommended: **both together**. The
   report is read once; the committed file is what catches an update.
3. **Counts only in the committed file** (§2.5), or a digest of the trusted code as well (§3)? Recommended: **counts
   only**.
4. **The hash's limit** (§1.5): record it in threat-model.md now and decide on a fix separately? Recommended: **yes**.

**Answers (the owner, 2026-12-22):** 1. `audit`; 2. both together; 3. counts only; 4. yes: threat-model.md §4.3.

## 7. As implemented (2026-12-22)

- `src/tooling/audit.cee`, specified in tooling.md §14; `ceesafe_audit` in `src/tooling/mcp_server.cee`. The manifest
  reader keeps each table's fields as written (`WrittenField`), and `PackageReport.asWritten` makes an unset `$NAME` no
  error for `audit` alone.
- The tree is not walked: the parser keeps every expression, statement, function and item in tables, so a scan of a
  file's rows finds each `unsafe` wherever it is nested.
- **Changes from §2:** a report line `C headers` for the names `@header` gives (§2.2 put them with the declarations);
  `--check` reads CRLF as LF, for a checkout that converts line ends; file arguments may be directories, as for `fmt`.
- **Changes from §4:** the tests are a tool of their own, `tools/audit_check.py` (contract step `audit`), in place of
  cases in `tools/package_tests.py` and `tools/mcp_package_check.py`: they share one fixture. It imports
  `trust_count.py`'s count of each library, so that comparison is there and not in the `trust count` step.
- **Its number:** accepted as ADR 0433 on 2026-12-22 and renumbered before it was merged: main had taken 0433 for file
  locks on CosmoOS.
- **Found on the way:** N0283 was checked where a function's body is, so an `unsafe fn` of an interface, which has none,
  could lack a `Safety:` line though type-system.md §27.4 asks one of every `unsafe fn`. `Allocator.deallocate`
  (`lib/core/alloc.cee`) had the word in the middle of a line. Both are fixed with this command.

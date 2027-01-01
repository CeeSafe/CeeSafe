# Tooling (M10)

The commands of `ceesafec` beside `build`, `check` and `run`. The formatter has its own document (`formatting.md`).

## 1. Documentation generator (T2)

```sh
ceesafec doc file.cee...                 # Markdown for the files' public items, on standard output
ceesafec doc lib/core -o spec/api/core.md --title "lib/core"
ceesafec doc --missing file.cee...       # list the public items without a doc comment; exit 1 if there are any
ceesafec doc ByteString.fromString       # the embedded reference's entries for a name (§1.5)
```

The files are one package, as for `check` (a directory means every `.cee` file under it, in ordinal path order).
`lib/core` is documented only when it is named. A file with a syntax error stops the command: its diagnostics are
printed and nothing is written. The package does not have to type-check: documentation is made from the syntax, so it
can be written for code that does not build yet.

### 1.1 What is documented

- Every item declared `public`: a function, a constant, a struct, an enum, an interface, and a function in an
  `extern "C"` block.
- Inside a public struct: its `public` fields, its `public` methods, and whether it has a `drop` block. Inside a public
  enum: every variant. Inside a public interface: every associated type, constant and method (ADR 0086 §2.4,
  §2.5), in source order.
- An `impl I for T` block, listed under `T` as "Implements `I`" when `T` is a public struct or enum of the package.

Nothing else is listed. Items in a `namespace` are listed under their simple names, as the language names them today
(type-system.md §1).

### 1.2 The page

The output is deterministic: the same files give the same bytes.
- A title (`--title`, or the first file's name without its extension) as a level-1 heading, then a list of the
  documented items, each a link to its section.
- One level-2 section per item, in the order of the files as given and of the items in each file. Its heading is the
  item's kind and name (`struct Volatile`, `fn sortBy`).
- The item's **signature** in a `ceesafe` code block: the item's attributes and its declaration up to its body (the
  `{ … }` or `=> …` of a function, the members of a struct), as `ceesafec fmt` prints them (formatting.md). A struct's
  block lists its public fields; an enum's, its variants; an interface's, its associated types, constants and
  methods.
- The item's **doc comment** (grammar.md §1.2): its lines as written, which are Markdown. An item without one has
  only its signature.
- A struct's public methods follow as level-3 sections (`StructName.method`), each with its signature and doc
  comment; then "Implements `I`" for each `impl`.

### 1.3 Missing documentation

`--missing` writes nothing but a line per public item without a doc comment, `path:line: kind name`, and exits 1 if
there is any. It is a lint for a package's public surface; nothing requires it to pass.

### 1.4 In the repository

`spec/api/core.md` is generated from `lib/core` with `ceesafec doc lib/core -o spec/api/core.md --title "lib/core"`, run
on the embedded `lib/core` (its sources under CeeSafe's names). `tools/spec_check.py` fails if it is out of date.

### 1.5 A name (ADR 0236 §2.5)

`ceesafec doc NAME`, with one argument and no option, where `NAME` is an identifier or two joined by one `.`
(`ByteString`, `ByteString.fromString`, `appendHex`), does not end in `.cee` or `.c`, and is not an existing file or
directory, prints what `ceesafe_api` (§6.3) finds for it in the embedded `spec/api/core.md`, `spec/api/std.md` and
`guide/builtins.md`: a type's whole section, a member's entries, or the built-in table rows naming it. Each entry is
preceded by a line `<!-- document: heading -->`, and entries are separated by a blank line; the exit status is 0.
With no entry, it writes `no entry for 'NAME'` and ceesafe_api's suggestions (`; did you mean 'a', 'b'`) on standard
error, and exits 1. Any other argument is a path, as above; a package's own items are documented as a page, not looked
up by name.

## 2. Language server (T3)

```sh
ceesafec lsp        # a Language Server Protocol server on standard input and output
```

The server speaks LSP 3.17 over JSON-RPC 2.0, with `Content-Length` framing, on standard input and output. It is part
of `ceesafec` and has no dependency beyond CeeSafe's own libraries. The editor starts it; `editors/vscode` is a VS Code
extension that does (§2.4).

### 2.1 What a document is checked with

A document that is a source of a package (a `ceesafe.toml` above it whose sources include it) is checked with its
package, as `ceesafec check` in the package would check it (§4.4): the editor's text for the document and for every
other file of the package that is open, the package's remaining files from disk, and the dependencies its
`ceesafe.lock` names, never fetching; the manifest's profile and `float` apply. Any other document, or one whose package does not resolve, is checked as a package of its own, with
`lib/core`, as `ceesafec check file.cee` would check it, using the text the editor holds. Its profile is hosted, unless
its first line is `// profile: freestanding` (the corpus convention, `testing.md` §3).

Checking reads the files the document's `embed` and `embedText` calls name (`type-system.md` §10.1, ADR 0087 §2.8),
under the same rules as the command line: inside the package's directory and its `[embed] roots`, or, for a document
checked alone, below the document's own directory. A document whose URI is not a file on disk embeds nothing. An
embedded file is read again at each check, so a change to it shows at the document's next change or save.

**When a document is checked again.** Its own open or change checks it. A save of any open document, and a change on
disk that the client reports (`workspace/didChangeWatchedFiles`: a source, a manifest or a lock), check every open
document again, each with the others' texts, and publish their diagnostics: a function renamed in one file shows in
the file that calls it. A change typed into one open document and not saved does not check the others until then:
each check is a whole compilation of the package.

### 2.2 Capabilities

| Request or notification | What the server does |
|---|---|
| `initialize` | Answers with the capabilities below: full-text synchronisation with open, close and save, hover, definition, document symbols, formatting, quick fixes |
| `initialized` | If the client registers file watchers on request (`workspace.didChangeWatchedFiles.dynamicRegistration`), the server asks it to watch `**/*.cee`, `**/ceesafe.toml` and `**/ceesafe.lock` (`client/registerCapability`) |
| `textDocument/didSave`, `workspace/didChangeWatchedFiles` | Checks every open document again and publishes their diagnostics (§2.1) |
| `textDocument/didOpen`, `didChange`, `didClose` | Keeps the text; after an open or change, checks the document (§2.1) and publishes its diagnostics. A close clears them |
| `textDocument/publishDiagnostics` (sent) | Every diagnostic of the check: its range, severity, code (`N0205`) and message, with each note as related information |
| `textDocument/hover` | On a name or an expression: its type, as CeeSafe writes it. On a local or parameter, `let x: T` or `var x: T`; on a function or method, its signature; on a field, `name: T` |
| `textDocument/definition` | On a local, parameter, function, method, field, struct, enum or interface name: the location of its declaration, if it is in the document |
| `textDocument/documentSymbol` | The document's items and their members, as a tree: functions, structs (fields and methods), enums (variants), interfaces, constants |
| `textDocument/formatting` | The document formatted by `ceesafec fmt` (`formatting.md`), as one edit; nothing if it has a syntax error |
| `textDocument/codeAction` | The fixes (§5.2) of the diagnostics in the requested range, as `quickfix` actions (§5.5) |
| `shutdown`, `exit` | Stops |

Anything else is answered with the JSON-RPC error `MethodNotFound` (requests) or ignored (notifications).

Positions are LSP positions: zero-based lines, and columns in UTF-16 code units, which the server converts to and from
the documents' UTF-8 bytes. Hover and definition use the typed tree of the last check; if the document does not parse,
they answer null and only the diagnostics are shown.

### 2.3 Errors

The server never stops on a bad document. A request that fails inside the compiler is answered with the JSON-RPC
error `InternalError` and the exception's message, and the server goes on. A message that is not valid JSON-RPC is
answered with `ParseError` when it has an id.

### 2.4 The VS Code extension

`editors/vscode` holds:
- a TextMate grammar for `.cee` files (keywords, literals, comments, attributes), whose keyword list is the
  compiler's (`editors/vscode/test/keywords.test.mjs` compares them);
- a language configuration (comments, brackets, auto-closing pairs);
- the client, which starts `ceesafec lsp` (the `ceesafe.server.path` setting, default `ceesafec` on the `PATH`) through the
  `vscode-languageclient` library, bundled with it into `dist/extension.cjs`.

It is built with [Vite+](https://viteplus.dev/) (`vp`), not with `ceesafec`:

```sh
cd editors/vscode
vp install            # the dependencies, pinned by pnpm-lock.yaml
vp test               # the grammar and the server tests below
vp run check          # lint and formatting
vp run package        # bundle the client (vp pack) and make ceesafe-language-0.1.0.vsix (vsce)
```

Its tests: `test/grammar.test.mjs` tokenizes CeeSafe lines with `vscode-textmate`, as VS Code does, and checks the scope
each token gets; `test/server.test.mjs` drives a built `ceesafec lsp` through `vscode-jsonrpc`, the library under VS
Code's client (diagnostics, hover, definition, an unknown method, shutdown and exit).

### 2.5 The Zed extension

`editors/zed` holds a Zed extension (`extension.toml`, schema 1):
- `languages/ceesafe`: the language's configuration (`.cee`, comments, brackets) and its Tree-sitter queries:
  highlighting, brackets, indentation and the outline;
- `src/ceesafe.rs`, built to WebAssembly (`wasm32-wasip2`) against `zed_extension_api` 0.7: it starts `ceesafec lsp`
  (the `ceesafec` on the worktree's `PATH`, or `lsp.ceesafec.binary.path` and `.arguments` from Zed's settings),
  with the worktree's shell environment.

`editors/zed` is under the MIT licence (its `LICENSE`), as Zed's registry requires of an extension's own code, and so is
the grammar, `editors/tree-sitter-ceesafe` (its `LICENSE`; Decision 0012), which other editors bundle too; the rest of
the repository keeps its own (`COPYING.RUNTIME`).

The grammar is `editors/tree-sitter-ceesafe` (`grammar.js`, the generated `src/parser.c`, and `src/scanner.c` for raw
string literals, whose end a longest-match token cannot find). It follows `grammar.md` and type-system.md §15.2, and is
more permissive than the compiler where an editor should be. `extension.toml` names it by the repository, a commit and
the path, so the commit must be a pushed one that has the grammar.

`tools/tree_sitter_check.py` parses every `.cee` file of `src/`, `lib/` and the corpus's run-pass, run-fail and
check-pass families with the grammar, and compiles the queries against it: a parse error or a query that names a node
the grammar does not have is a problem. It needs the Tree-sitter CLI (`--tree-sitter`), so it is not in the contract
suite: `.github/workflows/tests.yml` runs it on every pull request and every push to `main`, and the release's workflow
before it publishes.

## 3. Debugging (T4)

A CeeSafe program is debugged as the C it compiles to, with the C mapped back to CeeSafe lines. No debugger needs to
know about CeeSafe.

### 3.1 A debug build

`ceesafec build -g file.cee -o program` writes `#line` directives into the C (`c-backend.md`, source maps) and compiles
it with `-g -O0`. A debugger then shows CeeSafe files and lines: breakpoints set by CeeSafe line stop there, and stepping
goes from one CeeSafe statement to the next. A line can take more than one step, since one CeeSafe statement can be several
C statements (a checked addition, a temporary).

A debug build also turns debug assertions on (ADR 0087 §2.5): `debugAssert(…)` is evaluated, and a false one panics.
`--no-debug-assertions` turns them off in a `-g` build, `--debug-assertions` on in any `build` or native `run`.
`ceesafec test` and the interpreter (`run --interp`) evaluate them unless given `--no-debug-assertions`. The C names the
choice once, `#define CEE_DEBUG_ASSERTIONS 1` (or `0`), in a program that has a `debugAssert`; each assertion is in an
`#if CEE_DEBUG_ASSERTIONS` block.

A function's `requires` and `ensures` (type-system.md §44, ADR 0440) are checked where debug assertions are, by the
same two options, and so is a struct's `invariant`. An `ensures` or an invariant's check is in an `#if CEE_DEBUG_ASSERTIONS` block too; a `requires` has a macro of its own,
`CEE_CHECK_REQUIRES`, since `contracts = "requires"` (§4.1) turns it on in a build without debug assertions.

| | lldb | gdb |
|---|---|---|
| Stop at a CeeSafe line | `breakpoint set -f demo.cee -l 12` (`b demo.cee:12`) | `break demo.cee:12` |
| Stop when a check fails, before the program aborts | `b ceesafe_panic` | `break ceesafe_panic` |
| Where am I | `bt` | `bt` |

### 3.2 Names

The C names follow `c-backend.md` §2.1, so a CeeSafe name can be found in the debugger:

| CeeSafe | C |
|---|---|
| function `length` | `ceeF_length` |
| method `Counter.bump` | `ceeM_7Counter_bump` (the type's name, prefixed by its length) |
| local or parameter `sum` | `v_sum_1` (a number makes each local's name unique in its function) |
| a temporary the compiler made | `t_3` |
| field `x` | `f_x` |
| struct `Point` | `ceeT_Point` |

### 3.3 CeeSafe names in the debugger

`editors/debug/ceesafe_lldb.py` and `editors/debug/ceesafe_gdb.py` add three commands, which print with CeeSafe names:
- `ceesafe-locals`: the current frame's locals and parameters, `name = value`, without the compiler's temporaries; struct
  values show their fields by their CeeSafe names;
- `ceesafe-bt`: the backtrace, one frame a line, `CeeSafe name at file:line` (`Counter.bump at demo.cee:3`); an async
  fn's resume function shows as the fn (`async closure` for a closure);
- `ceesafe-tasks`: the stopped thread's async tasks (type-system.md §40), one a line, from the runtime's
  `ceesafe_async_tasks()` (c-backend.md §6): `gather at demo.cee:18 (waiting for its scope)`, a scope's children
  indented under it.

Load them with `command script import editors/debug/ceesafe_lldb.py` (lldb) or `source editors/debug/ceesafe_gdb.py` (gdb).

Split C (`--split`, c-backend.md §2.4) renames the program's functions to `ceeF_<program>_…`: set `CEESAFE_PROGRAM` to
the program's name before starting the debugger, and the helpers read them as before.

### 3.4 What is checked

`tools/debugger_check.py` builds a program with `-g` and runs it under lldb (macOS) or gdb (Linux), in batch mode. A breakpoint
at a CeeSafe line must stop at that line, `ceesafe-locals` must show the locals by their CeeSafe names, and a breakpoint on
`ceesafe_panic` must give a backtrace whose frames are CeeSafe functions at CeeSafe lines. In an async program stopped
inside a child task, `ceesafe-tasks` must list the awaiting task, the running child and its waiting sibling at the
lines they wait at. On a machine with neither debugger,
the test does nothing, and the run log says which debugger ran.

## 4. Packages (T6, ADR 0013)

### 4.1 The manifest

A package is a directory with `ceesafe.toml`. Its sources are the `.cee` files under the directories `sources` names
(default `src`), in ordinal path order. A file whose name starts with `._` is not one: macOS writes `._name` beside
`name` (AppleDouble) on a volume, or into an archive, that keeps no extended attributes, and it is not text. The manifest is a subset of TOML: `[table]` headers, `key = value` lines
whose value is a string, a boolean, an array of strings or an inline table of strings, and `#` comments.

```toml
[package]
name = "app"                 # required: an identifier, not a keyword and not "core"
version = "0.1.0"            # optional; required to publish (§4.8), MAJOR.MINOR.PATCH
kind = "executable"          # "executable" (default), "library", or "object" (profiles.md §4.3)
profile = "hosted"           # or "freestanding"
float = true                 # false is --no-float (type-system.md §35.9)
kernel = "cosmoos"           # with profile = "freestanding": include lib/kernel, as --kernel cosmoos (ADR 0025)
trusted = true               # its types may be declared @threadSafe (ADR 0025 §3.2); listed for reviewers
out-of-memory = "panic"      # its own allocating calls stop the program on failure, no `!` (ADR 0261); or "result"
contracts = "requires"       # check each `requires` in every build, its dependencies' too (ADR 0440); or "off"
windowed = true              # an executable with a window: on Windows no console window (ADR 0151)
polls = true                 # built with polls: Async.runBound can bound its tasks (ADR 0186, ADR 0190)
sources = ["src"]
c = ["src/shim.c"]           # C files compiled and linked with an executable (type-system.md §28.6)
tests = ["tests"]            # test directories (§10): default "tests"; their files are sources for check and test only
ceesafec = ">=0.20.0"        # the compiler this package needs (ADR 0076): a requirement, as a dependency's (§4.7)
links = ["ssl", "crypto"]    # system libraries to link (ADR 0047): -lssl -lcrypto; ssl.lib crypto.lib with cl
lib-dirs = ["$OPENSSL_DIR/lib"]          # where they are; absolute, or relative to the package
include-dirs = ["$OPENSSL_DIR/include"]  # headers for this package's own C files and its @headers (ADR 0120)

[target.windows]             # also [target.macos], [target.linux], [target.freebsd] (ADR 0149), [target.ios] and
                             # [target.android] (ADR 0171): added after [package]'s in a build for that system
links = ["libssl", "libcrypto"]

[embed]                      # where `embed` may read besides the package's directory (ADR 0087 §2.8)
roots = ["../build/codegen"]

[dependencies]
geometry = { path = "../geometry" }
framework = { path = "../framework", patches = true }   # the root takes framework's [patch] as its own (ADR 0392)
lz4 = { git = "https://example.org/lz4-cee.git", tag = "v1.2.0" }      # or rev = "<commit>", or branch = "main"
widgets = { git = "https://example.org/ui.git", tag = "v0.3.0", dir = "widgets" }   # a package in a subdirectory
shapes = "2.1"               # from the registry (§4.6): a version requirement
json = { version = "0.9", index = "https://example.org/my-index.git" }   # from another index

[test-dependencies]          # the root's only: for its tests, never in `build` or `run` (ADR 0342)
reference = { path = "../reference-impl" }

[patch]                      # the root's only: a package's source wherever the build reaches it (ADR 0174)
geometry = { path = "../geometry-fork" }
```

**The compiler requirement** (ADR 0076). When a manifest is read (the root's, and each dependency's, by every command
that reads it), a ceesafec whose version does not satisfy `ceesafec` reports N0321 at the value, before anything is
checked: `this package needs ceesafec >=0.20.0; this is ceesafec 0.19.1`. A development version (`0.20.0-dev`) counts
as its MAJOR.MINOR.PATCH. A compiler older than the field reports it as an unknown field at the same line.

**What `build` makes** without `--emit` follows the root package's `kind`: an executable for `executable`, a static
library for `library` (`--emit lib`, §8, ADR 0187: `out/<name>.a` and the host's headers beside it), one relocatable
object for `object` (`--emit obj`, profiles.md §4.3). An `--emit` on the command line is kept: `--emit exe` in a library
without `main` is N0300.

A dependency's key is its package's `name`: a dependency is known by the name its own manifest gives it. A
dependency of kind `executable` is N0321: only a library's items are used. Errors in the manifest are N0320 (its
syntax) and N0321 (a missing, unknown or invalid field), with the line.

**Out of memory** (ADR 0261). `out-of-memory = "panic"` makes a call of the package's own whose type is
`Result<T, AllocError>` a `T` that stops the program if the allocation fails, unless `?`, `!`, `let _ =`, an expected
`Result`, a `match` or `is` on it, or a `Result` method keeps it a `Result` (type-system.md §17.7). `"result"`, the default, is the rule everywhere else.
- It is the package's own: a dependency follows its own manifest, so a library's `v.push(x)` means the same whoever
  depends on it. A library or an object may say `"panic"`; it then stops its host when memory runs out.
- `out-of-memory = "panic"` with `profile = "freestanding"`, and a value that is neither, are N0321 at the value. It
  is a field of `[package]` only, not of a `[target.OS]` table.
- `--out-of-memory=panic` and `--out-of-memory=result` are the root package's setting for one command, over its
  field, or the setting of files given alone.

**Contracts** (ADR 0440). `contracts = "requires"` in the root's `[package]` checks every `requires` (type-system.md
§44.3) in a `build` without `-g` too, those of its dependencies and the libraries among them; a dependency's own key
does nothing. `"off"` is the default; another value is N0321. `--no-debug-assertions` turns the checks off all the same.

**Windowed executables** (ADR 0151). `windowed = true` says that the executable is a program with a window. On
Windows it is linked for the Windows subsystem, with `main` still its entry (§8.3), so Windows gives it no console
window when it is started from Explorer, a shortcut or a scheduled task; its standard streams are as type-system.md
§26.3 says. On macOS, Linux and FreeBSD it changes nothing. `--windowed` is the same for one build.
- `windowed = true` with `kind = "library"` or `"object"`, or with `profile = "freestanding"`, is N0321 at the value
  (a library, an object and a freestanding program are linked by their host); a value that is not a boolean is N0321.
  It is a field of `[package]` only, not of a `[target.OS]` table.
- It applies to `build`'s executable and to `--emit c` (whose `main` starts as a windowed one; whoever links the C
  passes §8.3's flags). It does nothing for `--emit obj` and `--emit lib` and for `--profile freestanding` given on
  the command line, where `--windowed` itself is a usage error (status 2), and nothing for `test`, whose test program
  is a console program, for `check` and for `run --interp`.

**Polls** (ADR 0190). `polls = true` builds the program with polls (ADR 0186, type-system.md §40.11): its loops and
the functions that may recurse poll, and `Async.runBound` can bound how long a task runs without waiting. `false`,
the default, builds without them, at no cost. `--polls` and `--no-polls` override the key for one build.
- **The root's key decides**, as for `profile`, `float` and `windowed`. A dependency's `polls` is read and checked
  and has no effect on a build whose root it is not: a library cannot turn on a cost in its users' loops, nor turn
  off a bound they asked for. It applies to a library's own tests and examples, where it is the root.
- With polls on, **every C file the build writes starts with `#define CEE_POLLS 1`** (c-backend.md §3b): the
  generated files and the runtime's, with `--emit c`, `--split`, `--emit obj` and `--emit lib` alike, so the C of
  `--emit c` builds with polls with no flag. The program's own C files (`c = [...]`) and the packages' separately
  compiled ones are not the build's and do not get it. `--cflag -DCEE_POLLS=1` does what it did, and with the key it
  is the same definition again, which C allows.
- It applies to `build` and to `test`, whose test program then has polls. It changes nothing for `check`, `fix`,
  `fmt`, `doc` and the language server, which make no C, and nothing for `run --interp` and `test --interp`: the
  interpreter bounds a task by fuel whatever the key says (ADR 0186 §2.5).
- A value that is not a boolean is N0321, and so is `polls` in a `[target.OS]` table (polls do not depend on the
  system) and with `profile = "freestanding"` (no monitor thread: ADR 0186 §3). A freestanding build of a hosted
  package (`--profile freestanding`) has no polls, whatever its key; `--polls` there is a usage error (status 2).

**System libraries** (ADR 0047):
- `links` names libraries: letters, digits, `_`, `.`, `+` and `-`, not starting with `-`. `lib-dirs` and `include-dirs`
  are directories, absolute or relative to the package, not starting with `-`.
- A directory may start with `$NAME` or `${NAME}`: the environment variable's value, read when the manifest is. An
  unset one is N0321. Nothing runs (ADR 0013), and the hash (§4.3) is of the manifest's text, not the value.
- A `[target.OS]` table (`linux`, `macos` or `windows`) holds the same three fields. The host's is added after
  `[package]`'s; every one is checked.
- **Frameworks** (ADR 0184). `[target.macos]` and `[target.ios]` also take `frameworks`, the Apple frameworks to link
  (`frameworks = ["IOKit", "CoreFoundation"]`: `-framework IOKit -framework CoreFoundation`), named as `links` are.
  They reach the link as libraries do, each once. In `[package]`, or another system's table, `frameworks` is N0321:
  only Apple's linkers have them.
- **Entitlements** (ADR 0295). `[target.macos]` also takes `entitlements`, a property-list file relative to the
  package (a leading `$NAME` as for directories; not starting with `-`). After `build` or `test` links an executable for
  macOS, it is signed: `codesign --force --sign <identity> --entitlements <file> <executable>`. Only the root
  package's applies; a dependency's is checked and has no effect. The identity is `--sign`'s (a certificate's name or
  its SHA-1), else `$CEESAFE_SIGN_IDENTITY`'s, else `-` (ad hoc); a certificate adds `--options runtime --timestamp`,
  which notarization needs. With neither entitlements nor an identity nothing is signed beyond what the linker does.
  `--emit c`, `obj` and `lib` sign nothing, and `--sign` with them, or for another `--target`, is a usage error
  (status 2). A file that cannot be read, a `codesign` that cannot be run or that fails, fails the build and leaves
  the executable unsigned. In `[package]` or another system's table, or not a string, `entitlements` is N0321.
- The libraries and library directories of every package in the build reach the executable's link, a library's
  included. Packages are taken dependents first (by their longest path from the root). A library named twice keeps
  its last place, so it follows what uses it; a directory keeps its first.
- A package with `include-dirs` has its own C files compiled apart, with `-c` and those directories, and the objects
  join the build.
- The generated C has every package's include directories on its include path (ADR 0120), since it includes every
  package's `@header`s (type-system.md §31.2): `-I<dir>` (`/I<dir>`) after the runtime's directory and the `--cflag`s,
  dependents first, a repeated directory at its first place. The C files of packages without `include-dirs`, which
  are compiled with the generated C, find them too; another package's separately compiled C files do not. With
  `--emit c`, whoever compiles the C passes them.
- `--emit c` writes the link line as `ceesafe_link.txt` beside the C, and `--emit obj` and `--emit lib` as
  `<output>.link.txt`, when the
  manifests name any: one argument per line, each separately compiled C file after its include directories, then the
  library directories and the libraries (`cl`'s spelling when `--cc` is `cl`).

**Embed roots** (ADR 0087 §2.8, `type-system.md` §10.1). A package's files may embed files inside the package's
directory (the one holding `ceesafe.toml`), and inside each directory `[embed] roots` lists:
- A root is relative to the package's directory, with `/` separators, and nothing in it is expanded: an absolute path,
  a drive, a `\`, `:`, `$` or `%`, or a leading `~` is N0321 at the array, and so is any other field in `[embed]`.
  It may use `..`. Roots are resolved when a file is embedded, not when the manifest is read: one that does not exist
  (yet: a build's generated directory) reaches nothing, and an `embed` below it is N0362 until it does.
- A root is its real path: every symbolic link in it is followed, so a root that is a symbolic link stands for the
  directory it leads to.
- **Only the root package and the path dependencies it reaches through path dependencies alone may have roots
  outside their directory.** They are code the user works on, whose manifests the user wrote. A git or registry
  dependency, and every package reached through one (its path dependencies, at any depth), embeds only inside that
  checkout: a root counts only when its real path is inside it, so a checkout reaches nothing outside itself, through
  `..`, through a symbolic link it holds, or through a path dependency it names. The checkout is the whole commit's,
  also for a package in one of its directories (`dir`, ADR 0152): such a package may embed from a sibling directory
  of its repository, and from nothing outside it. So does a package whose directory lies in the package cache
  (`$CEESAFE_HOME`, §4.3), even as the root package: the language server going to a definition in a checkout, or
  `check` run there, gives it no more than the build that fetched it, and the path dependencies such a root reaches
  are kept inside the checkout that holds it (`$CEESAFE_HOME/git/checkouts/<repository>/<commit>`), or inside its
  own directory when it lies in no checkout, wherever they lie.


From the package being built, every dependency is resolved, and then its dependencies, recursively:
- `path` is a directory relative to the manifest that names it, holding the dependency's `ceesafe.toml`;
- `git` is a repository; `rev` names a commit, `tag` and `branch` are resolved to one (§4.3). The commit is
  checked out into the cache, `$CEESAFE_HOME/git/checkouts/<repository>/<commit>` (default `~/.ceesafe`), and the
  dependency is the package at the checkout's root, or in its directory `dir` (ADR 0152). A command fetches each
  repository once, so one tag or branch written by two dependencies names one commit.

**`dir`** (ADR 0152) goes with `git` and any of `rev`, `tag` and `branch`; on a path or registry dependency it is
N0321. It is a directory relative to the checkout's root, with `/` separators, and nothing in it is expanded: an
empty string, an absolute path, a drive, a `\`, `:`, `$` or `%`, a NUL, a leading `~`, and a `..` that leaves the
checkout are N0321 at the value. `.` and empty parts are dropped and `a/../b` is `b`; `.` is the root. When the
package is loaded, a directory without a `ceesafe.toml`, or whose real path lies outside the checkout's (through a
symbolic link), is N0322 at the dependency.

**A git package's source is its repository, its commit and its directory.** A path dependency of a git package (or
of a package that is one by this rule, at any depth) is a directory of the same checkout: the same repository and
commit, and the dependent's directory joined with the path, in the normal form above. So a package of one
repository that names a sibling `{ path = "../core" }`, and an application that names the same sibling `{ git = …,
dir = "core" }` at the same commit, reach one package. Such a path that leaves the checkout (`..` past its root, or
absolute) is N0322 at the dependency.

**Patches** (ADR 0174). The root manifest's `[patch]` gives a package's source for the whole build: each dependency
named like a patch, wherever it is reached, is resolved as the patch says instead, as if the root had named it (a
patch's `path` is relative to the root's directory, its errors are at the patch, its package is code the user works
on). A dependency's own `[patch]` is applied only when the root takes it with `patches = true` (below). A patch with
a version requirement instead of a source, a package patched twice, and a patch that names no package of the build are
N0321.

**Taken patches** (ADR 0392). `patches = true` on a `[dependencies]` entry makes the root take that dependency's
patches as its own. A manifest's *patches in effect* are its own `[patch]` entries, then, for each of its dependencies
marked `patches = true`, that dependency's patches in effect, recursively; only a chain of `patches = true` from the
root reaches a manifest, so a library still changes no build unasked. A name the manifest patches itself keeps its own
entry; taken entries for one name that give the same source are one, and two different sources are N0321 at the
root's dependency through which the second is taken, naming both manifests: the root chooses by patching the name
itself. The build applies the root's patches in effect as it applies the root's `[patch]`. A taken patch's `path` is
relative to the manifest that holds it; in a git checkout it must stay inside the checkout (N0322 otherwise), as a
git package's path dependency does. The chain's manifests are read after the root's own patches are applied to
them, so the root can still choose the source of a dependency it takes patches from. A taken patch that names no
package of the build is not an error. `patches` on a `[test-dependencies]` entry or a `[patch]` entry, and a value
that is not `true` or `false`, are N0321. A dependency's `[patch]` that changes changes the resolution, so `check` and
`build` report N0324 until `fetch`.

**Test dependencies** (ADR 0342). The root manifest's `[test-dependencies]` are written as dependencies are, and are
part of a build only when the root's test directories are: `check`, `fix` and `test` resolve them as the root's own
dependencies, and `build` and `run` neither resolve, compile nor link them, so the program cannot differ because one
exists. `fetch` resolves and locks them, so one `ceesafe.lock` serves every command. Only files in the root's test
directories (`tests`) may name one; an import of one from another file of the package is N0409, with `check` and
with `build`. A name in both `[dependencies]` and `[test-dependencies]` is N0321. A dependency's own
`[test-dependencies]` are never read: its tests are not built (`check --all` leaves out the tests of a package that
has test dependencies, other than the root's), and `publish` leaves the table out of the index entry. Without the
root's tests, a `[patch]` that names no package of the build is not reported, since it may be for a package that
only the test dependencies reach; `fetch`, `check` and `test` report it.

A package name reached by two different sources (two paths, two commits, two directories of a repository, a path and
a commit) is N0326, naming both dependents, and each source's directory; a `[patch]` in the root manifest chooses
one. A package that depends on itself, directly
or not, is N0327. A missing directory or manifest is N0322. Nothing runs during resolution except `git` (ADR 0013
D5).

### 4.3 The lock file

`ceesafe.lock`, beside `ceesafe.toml`, records the resolution so that every build uses the same code:

```toml
# Written by ceesafec fetch. Commit it with ceesafe.toml.
[[package]]
name = "lz4"
source = "git+https://example.org/lz4-cee.git"
commit = "3f2a9c0d…"         # the full commit id
hash = "sha256:…"            # of the checkout's manifest and sources
files = "sha256:…"           # of every file of the package (ADR 0435)

[[package]]
name = "widgets"
source = "git+https://example.org/ui.git"
commit = "9e8d7c6b…"
dir = "widgets"              # the package's directory in the checkout (ADR 0152); none at the root
hash = "sha256:…"            # of its manifest and sources, by their paths in its directory
files = "sha256:…"

[[package]]
name = "geometry"
source = "path+../geometry"
```

- A git or registry package not at its checkout's root has `dir`, its directory in normal form (§4.1); an entry
  without `dir` is at the root. A path dependency of a git package is locked as the git package it is: `git+` its
  repository, the dependent's `commit`, its `dir` and its hashes. A git dependency whose `dir` differs from the
  lock's is N0324, as one whose repository or `rev` does.

- `ceesafec fetch` resolves every dependency, fetching git repositories and resolving tags and branches (`git
  ls-remote`, `git fetch`), and writes the lock. A `rev` is used as written; a `tag` or `branch` is the commit it names
  at that moment, until the next `ceesafec fetch`.
- Every other command reads the lock. It fails with N0324 if the manifest has a dependency the lock lacks or
  records differently (run `ceesafec fetch`), and with N0325 if a git checkout's manifest and sources no longer have the
  lock's hash. A missing checkout of a locked commit is fetched, unless `--offline` is given (N0323 if it cannot be).
- A registry package's `source` is `registry+` and its index (§4.6), so a lock written with `$CEESAFE_INDEX` set
  matches only while the variable names that index. Read with another index, the lock's entry is N0324 at the
  dependency, naming the lock's index, the command's, and the three ways out: set `CEESAFE_INDEX` as it was for
  `ceesafec fetch`, name the index in the dependency (`index = "…"`), or run `ceesafec fetch` to resolve from the
  command's index.
- A path dependency has no hash: it is code being worked on beside the package.
- `hash` is SHA-256 over, for the manifest, each `.cee` source and each file of `c` in ordinal order, the path relative
  to the package root, a zero byte, the file's bytes and a zero byte.
- `files` (ADR 0435) is SHA-256 over, for every file of the package in ordinal order of its path relative to the
  package root (with `/`), the path, a zero byte, the file's length in decimal, a zero byte and its bytes. The files
  are all those under the package's directory, at any depth; and all those that lie elsewhere in the checkout under
  a directory of `include-dirs`, `lib-dirs` (of `[package]` and of every `[target.OS]`, whatever the system) or
  `[embed] roots`, or that `c` names. `.git` is left out. A symbolic link counts as a file that holds its target's
  text and is not followed; on Windows git makes a checkout's links as such files. An absolute path or a `$NAME` is the
  machine's and not the package's.
- A checkout whose `files` differs from the lock's is N0325 too, which names the checkout's directory: deleted, it is
  fetched again. So is a checkout that holds what no commit can (a pipe, a socket), or a file that cannot be read. A
  lock entry without `files`, written before ADR 0435, is checked by `hash` alone; `ceesafec fetch` adds the field.

### 4.4 Commands

- `ceesafec new <name>` makes `<name>/ceesafe.toml` and `<name>/src/main.cee` (a `main` that prints a line); `--lib`
  makes a library with `src/lib.cee` instead. It also writes `.gitignore` (`out/`) and the agent instructions of
  §7: `AGENTS.md` by default, others with `--agent`, none with `--no-agent`.
- `ceesafec agents [--agent …]` writes or refreshes the agent instructions of the package in the current directory or
  above it (§7.3).
- `ceesafec fetch [--offline] [--update [name]]` resolves and writes `ceesafe.lock` (§4.7).
- `ceesafec publish` checks that the package can be published and prints its index entry (§4.8).
- `ceesafec test` runs the package's `@test` functions (§10).
- `ceesafec audit` lists the trusted code the package and its dependencies bring (§14).
- `ceesafec <command> --help` (or `-h`), before any `--`, prints the usage text of `ceesafec --help` and exits with
  status 0; `ceesafec test --help` prints `test`'s own (§10.2). A usage error (status 2) prints its message and then
  the usage text on standard error. A failure of the environment, not of the command line, prints its message
  alone and also exits with status 2: a C compiler or archiver that cannot be run (`ceesafec: cannot run the C
  compiler '<path>': <reason>`), a file or directory that cannot be written. A C compiler that runs and fails is
  status 1.
- A command with nothing to work on is a usage error, with status 2 and the usage text like any other, in every
  command that works on files or on a package (`parse`, `check` with any of its options, `build`, `run`, `fix`,
  `test`, `fmt`, `doc`):
  - no file arguments and no `ceesafe.toml` in the current directory or above it: `no CeeSafe input files, and no
    ceesafe.toml here or above` (`fmt` and `doc`: `no CeeSafe input files`; `fetch` and `publish`, which take no
    files: `no ceesafe.toml here or above`; `agents`: `no ceesafe.toml here or above, and no package directly
    below`, since it also works in a directory that holds packages, §7.3);
  - a package with no `.cee` file under its source directories: `package '<name>' has no .cee files under <dirs>`;
  - a C file that cannot be read, or two of one name, whether the command line names it or the manifest's `c` does.

  Until 0.42.0 `parse`, `check`, `build`, `run`, `fix` and `test` printed the first two with the usage text but
  exited with status 1, and so did a C file of the manifest; `tools/cli_check.py` now holds every command to 2.
- `ceesafec parse`, `check`, `build`, `run`, `fix`, `doc` and `fmt` without file arguments use the package of the nearest `ceesafe.toml` in
  the current directory or above it. `build` writes `out/<name>` (an executable, or `out/<name>.o` for `object`), the
  C sources in `out/<name>-c/` with `--emit c`, or `out/<name>.a` with `--emit lib` (§8.3); the manifest's profile, `float` and C files apply, and command-line options add to
  them. `fmt` formats the package's own sources, not its dependencies'. `fmt` and `fix` (§5.3) write each file where
  they read it, from whatever directory of the package they are run; `fmt --check` lists each file by its path from
  the working directory (`../src/main.cee` from a directory beside `src`), a path that names the file.
  `tools/fix_paths_check.py` holds both to it.
- `ceesafec check` in a package (ADR 0082 §2.7, §8.5) is one check of that package, its tests included, and of every
  package it depends on. A dependency whose **interface record** (§4.4.1) is valid is parsed and its declarations
  resolved, but its bodies are checked again only where a dependent compiles or reads them (generic code, async
  functions, functions with a closure or function parameter or `@effectsOf`, `@constant` functions, what `@derive`
  writes, functions with a `requires`); every other body's effects come from the record, with whether it only reads
  (optimisations.md §2.3, ADR 0441). Any other dependency is checked in full in the same check: one without a
  record, and one with errors, which is never taken from a record.
  - **Never slower, never weaker than `--whole-program`.** `check --whole-program` checks every package in full as one
    program (ADR 0013 D4) and reads no record. Plain `check` does no more work than it: where there is no usable cache
    (no owners and modes to check, Windows, a `$CEESAFE_HOME` that is not writable) or no record is valid (a cold
    cache), it is that same check. It rejects whatever `--whole-program` rejects: the oracle
    `tools/package_tests.py` §23 compares the two for every package of its fixtures, cold, warm and without a cache.
  - **The same report whatever the cache holds.** The diagnostics are the package's own, as `--whole-program` gives
    them, and, for each package of its closure with errors, at any depth, one N0364 at the line of the package's
    manifest that leads to it (the first such dependency), with a note at its first error and the command that
    shows them all, `ceesafec check --package <name>`. A dependency's own diagnostics, its warnings too, are not
    repeated. As in any check, errors before the effect checks stop what follows: a dependency's type error hides
    another's ownership error, as it does in `--whole-program`.
  - **The records are made by the checks.** Once the report is out, each dependency the check checked in full whose
    closure has no error gets its record, from what the check found: the effect checker records every such
    package's functions, so the next check finds them. Before the check, a few missing records low in the graph are
    made first (each such dependency checked alone, without its tests or entry function), but only while that costs
    at most a twentieth of the whole check and lets the cache's other records be found: after an edit in a package
    that leaves its interface (§4.4.1), such as a comment or a body, the records of the packages above it hold again.
  - `--package <name>` checks another package of the lock as from its directory; `--record` makes the package's
    record in that way and prints it. `check` runs in one process and takes no `--jobs`.
- `ceesafec check --all` checks every package of the lock together, each one's tests included, and prints one report
  (§5.1): its diagnostics sorted by package, file and position, in both forms, then, as text, a line per package with
  errors or warnings, or as JSON a `packages` summary of the diagnostics by their package. Where errors stop the
  check before the effect checks, it checks again the packages none of whose closure has errors, so that each
  package's own errors are found as its own check would find them; a package's diagnostics are those of the last
  round that checked it. Each package's tests are a program of their own, which no other package's tests are part
  of (an impl over an interface's arguments is made for one argument list in a program, ADR 0165): a package whose
  tests had errors in a round that checked other packages' tests too is checked once more with its closure and its
  own tests only, and its tests' diagnostics are that round's. No N0364 is added: the failing package's own diagnostics are in the report. It exits with 1
  if any package has an error. Its cost is about one `--whole-program` check (ADR 0082 §8.5).
- `build`, `run`, `test` and `fix` check every package as one program and read no record: a record is a cache of a
  result `check` proved, and only `check` uses it (ADR 0082 §2.7, §8).
- The language server (§2.1) checks a document that belongs to a package (a `ceesafe.toml` above it, whose sources
  include it) with that package: the open document's text, the package's other files from disk, and its locked
  dependencies. Without a lock, or outside a package, the document is checked alone as before.

### 4.4.1 Embedded files and what is cached

`embed` and `embedText` (`type-system.md` §10.1) make a program depend on files that are not sources. Every command
that checks a package reads them afresh, so a file changed after `check` is what `build` compiles, and the language
server sees a change at its next check. Within one compilation each file is read once, by its real path. The lock's
`files` (§4.3) covers those of a git or registry package; those of the root and of a path dependency have no hash.

**Interface records** (ADR 0082 §2.7, §8.5) are what `check` keeps of a package between runs, in
`$CEESAFE_HOME/cache/records/<package>-<key>.rec`:
- **The key** is a SHA-256 of the record format, `ceesafec --version`'s banner, the identity of the `ceesafec` that
  runs (the SHA-256 of its executable, read once per process: builds of one version share a banner), the profile
  (hosted or freestanding, `--kernel`, `--no-float`), the package's name, manifest and sources (each with its path in
  the package), as read for the check that uses or makes the record, and its direct dependencies' interface hashes.
  Any change to one of them is another key: a miss, and a check in full.
- **Embedded files** (ADR 0444 §2.2). Which files a package embeds is known only once it is checked, so the record lists
  them: the source file, the path as written, and the SHA-256 of what was read, or that it could not be. A record is used
  only while each reads the same, by the rules of `type-system.md` §10.1; otherwise it is a miss. The interface hash
  covers the list, so a changed file is a changed key for every dependent.
- **The record** says whether the package checked and the stage of its first error; and for each function whose body
  dependents skip, where it is declared, its inferred effects (`type-system.md` §32.1), the explanation of each
  (the steps an N0295 or N0360 names through it, and its rank), and what it stores through what its parameters hold
  (ADR 0464).
- **The interface hash** covers the package's tokens, with those skipped bodies left out, what the record says, and
  its dependencies' interface hashes. It holds no position: a comment, a blank line, or a declaration moved leaves it,
  and so every dependent's key, as it was, while the diagnostics, made from the sources as they are, keep their
  positions. Nothing a dependent's check can say of the package holds one either: an explanation names a closure by
  its place in its function (`{closure environment 2 in Lexer.scan}`), not by its line. A change inside a skipped body
  that changes neither the effects nor whether the package checks leaves the hash as it was too.
- **Bodies checked all the same** (ADR 0444 §2.2). A `dyn` table of an interface with an async method, and an
  `async fn(…)` value, belong to the whole program: its frames, and recursion through `await`, depend on every one. A
  body that makes one, itself or through a generic instance or closure that it needs, is named in the record as one that
  dependents check, so they make the same tables and answer as a check of the whole program. The interface hash covers
  such a body's tokens. The package's other bodies are skipped as ever.
- **Trust.** A record is a cache of a result this compiler proved, never a promise from outside, and any doubt is a
  miss. `$CEESAFE_HOME/cache` and `cache/records` are made with mode 0700, then opened once, each never through a
  symbolic link (`O_NOFOLLOW`), and used only if both belong to the user running `ceesafec` and no one else may write
  to them; `$CEESAFE_HOME` itself and the directories above it are trusted as they are named. A record is opened from
  the descriptor of `records`, never through a symbolic link, and read only if it belongs to that user and no one
  else may write to it, from the descriptor whose owner and mode were checked; one that cannot be read, is cut short
  (its last field is the SHA-256 of the rest), or names another key, banner, profile or package is a miss. A record
  is written to a new name created for it alone (mode 0600) in that directory and renamed there, so agents that check
  at once share the cache and none reads half a record. The compiler is identified by its own executable as the
  system knows it (`/proc/self/exe` on Linux, the kernel's path of the process on macOS), never by the name it was
  started with. Owners and modes are read where `ceesafec` knows `fstat`'s layout, macOS and Linux on arm64 and
  x86-64; elsewhere, Windows included, no record is read or written, and `check` is the whole program's check.

### 4.4.2 Locations in programs (ADR 0389)

A `Location` (`type-system.md` §43.5) names its file by the path relative to the root of the package the file is in,
with `/` separators, a dependency's after its package's name (`httpserver/src/router.cee`), whatever the working
directory and wherever the packages are on disk; a library's file keeps its `lib/core/…` path, and files given alone
their source path (`c-backend.md` §7). A program's C therefore holds no host path for them, and two checkouts of the
same sources at different paths give the same C, byte for byte (tools/package_tests.py §51).

### 4.5 Errors

| Code | Meaning |
|---|---|
| N0320 | `ceesafe.toml` or `ceesafe.lock` is not valid in the TOML subset of §4.1 |
| N0321 | A manifest field is missing, unknown, or has an invalid value; a `[patch]` without a source, given twice, or naming no package of the build; two taken patches (ADR 0392) giving one name two sources; a name in both `[dependencies]` and `[test-dependencies]` |
| N0322 | A dependency's directory or manifest is missing, a git package's `dir` or path dependency leads out of its checkout (ADR 0152), or a dependency is named differently from its key |
| N0323 | A git dependency cannot be fetched or resolved, or is needed with `--offline` and absent |
| N0324 | The lock file is missing or does not match the manifest: run `ceesafec fetch` |
| N0325 | A git checkout's files do not match the lock's `hash` or `files` |
| N0326 | One package name reached through two different sources |
| N0327 | A dependency cycle |
| N0328 | An invalid version, version requirement, or index entry |
| N0329 | No versions satisfy the requirements: the chain of requirements that conflict |
| N0335 | `ceesafec publish`: the package cannot be published as it is |
| N0409 | A file outside the root's test directories imports one of its `[test-dependencies]` (ADR 0342) |

### 4.6 The registry (M13 G6, ADR 0017)

A **registry dependency** names a package and a **version requirement**. The package is found in an **index**: a git
repository, by default `https://github.com/CeeSafe/CeeSafe-index`, or `$CEESAFE_INDEX`, or the dependency's `index`.

- **Versions** are `MAJOR.MINOR.PATCH`, three decimal numbers with no leading zeros, compared numerically. There
  are no pre-release or build suffixes in v1.
- **Requirements** are one or more comparators separated by commas, all of which must hold:
  - `"1.4"`, `"^1.4"` and `"^1.4.2"` are caret requirements: at least that version, below the next major version, or
    below the next minor for `0.x` (`"0.3"` is `>=0.3.0, <0.4.0`) and the next patch for `0.0.x`.
  - `"=1.4.2"` means exactly that version.
  - `">=1.4"`, `">1.4"`, `"<2"` and `"<=1.9.3"` compare. A missing minor or patch is 0.
  - `"*"` means any version.
- **The index** holds `packages/<name>.toml`, with one `[[version]]` table per published version, in publishing order:
  ```toml
  [[version]]
  version = "1.4.0"
  git = "https://github.com/someone/geometry.git"
  commit = "3f2a9c0d…"                      # a full commit id
  dir = "geometry"                          # optional: the package's directory in the commit (ADR 0152)
  hash = "sha256:…"                         # of the commit's manifest and sources (§4.3)
  files = "sha256:…"                        # of every file of the package (§4.3); none in an entry from before ADR 0435
  dependencies = { shapes = "2.1" }         # its registry requirements, as its ceesafe.toml writes them
  yanked = false                            # optional; a yanked version is never chosen for a new resolution
  ```
  Entries are only appended. A published package's dependencies are all registry dependencies, and those without
  an `index` come from the index that published the package. `dir`, as a git dependency's (§4.1), says where in the
  commit the package is; without it, at the root. An invalid `dir` is N0328, as any other invalid field.

### 4.7 Version solving

`ceesafec fetch` resolves path and git dependencies as before (§4.2), gathering the registry requirements of the root
and of every path and git package. It then chooses one version of each registry package, transitively, from the
index's entries:

- The **newest** version that satisfies every requirement on it is chosen, and so on through its own dependencies.
  On a conflict, the solver backtracks.
- A version the lock already records is preferred while it satisfies the requirements, so `ceesafec fetch` changes
  nothing that needs no change. `--update` prefers the newest for every package, and `--update <name>` for that one.
- **One version per package name** (OD-26). A name reached through a path or git dependency and through the registry
  is N0326.
- If no choice satisfies every requirement, N0329 shows the requirements on the package that could not be chosen,
  and where each came from:
  `no version of 'shapes' satisfies ^2.1 (from geometry 1.4.0) and ^1.0 (from plot 0.3.0)`.
- Each chosen version's commit is checked out as for a git dependency (§4.2). Its `hash`, and its `files` when the entry has it, must be the index's (N0325),
  and its manifest's name and version must be the entry's (N0328).
- The lock records each as `source = "registry+<index>"` with `version`, `repository` (the git URL), `commit`,
  `dir` when the entry has one, `hash` and `files` (made from the commit when the entry has none). Other commands use the lock: an entry whose version no longer satisfies the manifest's requirement is
  N0324.

### 4.8 Publishing

`ceesafec publish` (no network but `git`, and nothing written) checks the package in the current directory:

- it is a library with a valid `version`;
- every dependency is a registry dependency;
- it type-checks with its dependencies;
- its git working tree is clean, and its commit is on a remote branch.

A package that fails a check is N0335, at what is wrong where the manifest has it: the `kind` that is not a library,
`[package]` without a version, the dependency that is not a registry one; otherwise at the manifest's start.

It then prints the index entry for the version: the remote's URL, the commit, the package's directory in the
repository when it is not at the top (`dir`, from `git rev-parse --show-prefix`; ADR 0152), the hashes and the
requirements. The hashes are of a checkout of the commit, made in a temporary directory and removed, so what git ignores
in the working tree is not in them. To
publish, add that entry to `packages/<name>.toml` in the index by pull request. The index's continuous integration
runs `ceesafec index-check`, which checks every new entry:
- the commit exists;
- its manifest, at the entry's `dir`, has the entry's name and version;
- its `hash`, its `files` when the entry has it, and its dependencies are the entry's;
- the version is newer than every earlier entry.

Each failure is reported at the entry's `[[version]]` line in `index:packages/<name>.toml`.

A new package name is reviewed by the index's maintainers. Later versions from the same repository merge after the
checks pass.

## 5. Diagnostics for programs (M12 A1)

People read diagnostics as text (`diagnostics.md`, "Format"). Programs, AI agents and editors among them, read the
same diagnostics as JSON, and can apply the fixes the compiler is sure of.

### 5.1 `--diagnostics-format=json`

`check`, `build`, `run`, `parse`, `fmt` and `fix` (§5.3) accept `--diagnostics-format=json` (or `=text`, the
default; the value may also be a separate argument, `--diagnostics-format json`). With `json`,
diagnostics are not written to standard error; instead one JSON document is written to standard output, as one line,
after the command's own work. `build` still writes its outputs, and `run` still runs the program, if there are no
errors; the program's own output then precedes the document. The exit status is unchanged. `"severity"` is `"error"` or `"warning"`,
and `"warnings"` counts the warnings (`diagnostics.md`, "Warnings"): a successful `build` or `run` writes the document
only when there are warnings, and a warning never changes the exit status unless `--deny-warnings` is given.

```json
{
  "version": 1,
  "errors": 1,
  "warnings": 0,
  "diagnostics": [
    {
      "code": "N0249",
      "severity": "error",
      "file": "src/main.cee",
      "package": "app",
      "start": { "line": 7, "column": 10 },
      "end": { "line": 7, "column": 11 },
      "message": "this parameter is 'borrow mut': write 'mut' before the argument to let the call modify it",
      "summary": "`mut` argument marker missing or misplaced",
      "notes": [ { "file": "src/main.cee", "start": { … }, "end": { … }, "message": "…" } ],
      "fixes": [
        { "title": "write 'mut' before the argument",
          "edits": [ { "file": "src/main.cee", "start": { "line": 7, "column": 10 }, "end": { "line": 7, "column": 10 },
                       "newText": "mut " } ] }
      ]
    }
  ]
}
```

- `version` is the format's version: fields may be added within a version, never removed or changed.
- Positions are 1-based lines and columns, columns in UTF-16 code units, as in the text form. `end` is exclusive.
- `file` is the path as the text form prints it: a path given on the command line, or a file of the root package, as
  given (relative to the current directory when it is under it); a dependency's file as its path from the current
  directory, `../alpha/src/util.cee`, so that it can be opened (ADR 0082 §2.1).
- `package` (added in version 1 by ADR 0082 §2.1) is the name of the package the file belongs to, in package mode
  (`build`, `check` or `run` without file arguments): the root package's or a dependency's. It is left out for a build
  of files, and for lib/core's and lib/std's files.
- `summary` is the code's "Meaning" in `diagnostics.md`, which `ceesafec` embeds.
- Diagnostics are in the order the text form prints them. Keys are written in the order shown.
- A package of the closure with errors (N0364, §4.4) is reported in the manifest of the package checked: `file` is
  `ceesafe.toml` from the current directory, and `package` that package's name; its note is at the failing package's
  first error.
- `check --all` (§4.4; added in version 1 by ADR 0082 §2.7) writes one document for every package of the lock. Its
  diagnostics are sorted by `package`, then `file`, then position (a diagnostic's order of discovery breaks ties), the
  order the text form prints them in too, and `errors` and `warnings` count them all. Each diagnostic is there once,
  and none is an N0364. After `diagnostics` comes `packages`: one entry per package, by name, with its `name` and the
  number of `errors` and `warnings` among the diagnostics whose `package` it is:

```json
  "packages": [ { "name": "app", "errors": 1, "warnings": 0 }, { "name": "mid", "errors": 0, "warnings": 0 } ]
```

### 5.2 Fixes

A fix is a list of edits that the compiler is sure resolves the diagnostic. It is offered only where the
intent is unambiguous; a diagnostic with several plausible repairs offers none. Applying a fix removes that
diagnostic and introduces none at the edited place. The kinds:

| Code | When | Edit |
|---|---|---|
| N0249 | an argument for a `borrow mut` parameter lacks `mut`, and is a place that can be borrowed mutably | insert `mut ` before the argument; if the place is a `let` local, also `let` → `var` at its declaration (one fix) |
| N0249 | an argument for a shared parameter has `mut` | delete the `mut ` |
| N0249 | an argument with `mut` is already the optional reference, `(borrow mut T)?`, that the parameter takes (ADR 0420) | delete the `mut ` |
| N0290 | `Location.caller()` in the body of a function or method without `@tracksCaller` (not `main`, an export, an `extern` function or a drop block) | insert `@tracksCaller ` before the function's declaration (ADR 0389 §2.2) |
| N0290 | an impl method lacks the `@tracksCaller` its interface method has | insert `@tracksCaller ` before the impl method's declaration (ADR 0389 §2.2) |
| N0378 | a struct has a field of a linear type and is not `@linear` (type-system.md §14.8) | insert `@linear` on a line of its own before the struct's declaration |
| N0245 | a function with several reference parameters returns a view (`StringView`, `Slice<T>`, `SliceMut<T>`) and names no source; for a `SliceMut<T>` result, every reference parameter is mutable | insert `borrow(a, b) ` before the result type, naming every reference parameter (ADR 0377) |
| N0295 | an async fn or task calls a `dyn` method whose interface method has no `@effects` list, and none of the program's implementations of it (the types coerced to that `dyn`) may sleep | insert `@effects(…) ` before the interface method's `fn`, with the `alloc` and `suspend` its implementations have (often `@effects()`), in the interface's file (ADR 0381 §2.3) |
| N0211 | assignment to a `let` local declared in the function | `let` → `var` at its declaration |
| N0248 | `borrow mut` (or a `borrow mut this` call) of a `let` local declared in the function | `let` → `var` at its declaration |
| N0208 | `e as T` between integer types that can lose information | `truncate<T>(e)` (wrap-around, as the message says) |
| N0205 | a `borrow (T?)` (or a local of type `T?`) where a `borrow T?` is expected, the value being a local or a borrow of one (type-system.md §13; ADR 0195) | the expression → `x.asBorrow()`, or `x.asBorrowMut()` for a `borrow mut T?` |
| N0205 | a variable or field (or a box) where a `borrow T` or `borrow mut T` of its type is expected and no argument is being passed: `let r: borrow T = x;` (type-system.md §13.2) | insert `borrow ` (`borrow mut `) before the value |
| N0205 | a variable or field of a number type where another number type is expected that holds every value of it (`i32` for `i64`, `u8` for `f64`; `as` without loss, type-system.md §7) | insert ` as T` after the value. Any other expression gets the message's hint and no fix |
| N0246 | `var x = e;` without a declared type, where `e` is a reference to a Copy value that is not itself a reference, a view or a slice | insert `: T` after the name, which copies the value read through the reference (§13.3) |
| N0343 | an awaited call that makes an async function's frame contain itself, the edge being one call (ADR 0031 §3.1.4) | the call → `Async.boxed(SystemHeap {}, <call>)!` |
| N0201 | an extern declaration whose C name a dependency's `public` extern declaration has, identical to it in CeeSafe (type-system.md §28.2; ADR 0081 §2.2) | remove the declaration, with its doc comment and attributes; its call sites are left as they are |
| N0100 | `expected ';'`, with no earlier error in the file, after a declaration, assignment, `return`, or a call statement (not after an expression that cannot be a statement, N0225) | insert `;` after the previous token |
| N0100 | `let mut n` (one space between the words), with no earlier syntax error being recovered from | `let mut` → `var` |
| N0200 | `None`, undeclared, where an optional is expected | `None` → `null` |
| N0204, N0200 | `Vec`, undeclared, as a type with arguments (`Vec<T>`, `Vec<T>.f()`), or `Vec.f()` where a vector is expected | `Vec` → `Vector` |
| N0200 | `String.new()`, and `Vector<T>.new()` or `Vector.new()` where a vector is expected | `new` → `create` |
| N0200 | `Box.new(x)` where a box is expected | `Box.create(x)!`, which panics when memory runs out, as Rust's does |
| N0205 | in a package that says `out-of-memory = "panic"`, a `let` without a type that holds an unwrapped allocating call's value, used as a `Result` (a `match` on `Ok` or `Err`, `is Ok`/`is Err`, a `Result` method), or a `Result<void, AllocError>` it unwrapped to nothing (type-system.md §17.7, ADR 0261 §8) | insert `: Result<T, AllocError>` after the local's name, which keeps the call a `Result` |
| N0205 | a `Result<T, AllocError>` where its `T` is expected, in an executable or files given alone, not a library or an object (ADR 0261 §2.4) | insert `!` after the value, which stops the program when memory runs out |
| N0200 | `x.len()`, without arguments and not a statement by itself, on a vector, a `String`, a slice, an array or a `StringView` | `len()` → `length` |
| N0100 | `::` (`grammar.md` §1.7), wherever it stands and whatever else the file has | `::` → `.`; before `<` (`f::<T>()`), remove it |
| N0267 | `x.m(args)` where two interfaces' impls give `x`'s type a method `m` and exactly one of them is a method taking that many arguments, the call having no type arguments of its own (type-system.md §21.4, ADR 0229) | `x.m(` → `I.m(x, ` (`I.m(mut x, ` for a `borrow mut this` method), or `x.m()` → `I.m(x)`: two edits, one fix |

### 5.3 `ceesafec fix`

`ceesafec fix [FILES]` (or the package, without files) applies every fix, writes the files, checks again, and repeats
until no fix applies or after 8 rounds. It then prints the remaining diagnostics, as text or with
`--diagnostics-format=json`, and exits 1 if errors remain. With `--dry-run` it changes no file and prints the
edits of the first round. Edits to one file never overlap: when two fixes would, the later one waits for the next
round.

Each file is written in place: at the path it was read from, as it was given on the command line or found in the
package, whatever the working directory is and whatever shorter path the diagnostics name it by (`c-backend.md` §7
names a file outside the working directory by its file name alone). A symbolic link is followed, and stays a link.
No other file is written or created. `ceesafec fmt` writes the same way (§4.4).

A round that writes prints `ceesafec fix: applied N fix(es) to M file(s)` on standard error (not with
`--diagnostics-format=json`), so a run prints one such line for each round that changed a file. A fix has taken
when the file, read again, has the fixed text and that text differs from what the round read. If it has not, `fix`
prints the round's diagnostics and `the fixes written to 'PATH' did not take`, counts nothing as applied, tries no
further round and exits 1.

### 5.4 `ceesafec explain`

`ceesafec explain N0249` prints the code's row of `diagnostics.md` (its meaning and example) and the paragraphs of
`diagnostics.md` that mention it. An unknown code is exit status 2.

### 5.5 In the language server

`textDocument/codeAction` returns the fixes of the diagnostics that touch the requested range as `quickfix` actions,
each with its diagnostic and a `WorkspaceEdit` for the document (§2.2). A fix that would edit another file is not
offered.

## 6. The MCP server (M12 A2)

`ceesafec mcp` serves the [Model Context Protocol](https://modelcontextprotocol.io) on standard input and output, so an
AI agent's host (Claude Code, an IDE, any MCP client) can use CeeSafe's compiler, interpreter and documentation as
tools. It is part of `ceesafec`, with no other dependency, and serves the documents embedded in that `ceesafec`, so the
answers always match the compiler that gives them.

```json
{ "mcpServers": { "ceesafe": { "command": "ceesafec", "args": ["mcp"] } } }
```

### 6.1 Protocol

- JSON-RPC 2.0, one message per line of UTF-8 on standard input and output; nothing else is written to standard
  output. The server stops at the end of its input.
- `initialize` negotiates the protocol version: the client's, if it is one the server supports (`2025-06-18`,
  `2025-03-26`, `2024-11-05`), otherwise the newest of those. The server declares `tools`, `resources` and `prompts`,
  none of which change while it runs, and gives brief usage `instructions`.
- `ping`, `tools/list`, `tools/call`, `resources/list`, `resources/read`, `prompts/list` and `prompts/get` are
  answered; other requests are `MethodNotFound` (-32601); notifications are ignored.
- With version `2025-06-18`, each tool declares an `outputSchema` and its result carries `structuredContent`, with the
  same data as JSON text in `content`. With earlier versions, only `content`.
- A tool call that the tool cannot carry out (a file it cannot read, a source that does not parse when it needs to)
  is a result with `isError: true` and the reason. Unknown tools and invalid arguments are `InvalidParams` (-32602).
  The server never stops on a bad request.

### 6.2 Sources

Every tool that compiles takes its program as either
- `files`: an array of `{ "path": "main.cee", "text": "…" }`, compiled as one package, with nothing read from disk; or
- `paths`: an array of `.cee` file paths, read from disk relative to the server's working directory; or
- `package` (ADR 0208): a directory, relative to the server's working directory (`"."` is it). The program is the
  package of the nearest `ceesafe.toml` at or above it, with every package of its lock: their sources read from disk,
  never fetching, as `check --offline` resolves them (§4.4).

With `files` or `paths`, also `profile` (`hosted`, the default, or `freestanding`) and `noFloat` (default false), and
paths in results are the paths given. The files are one package of their own: no manifest is read, so a package with
dependencies is given as `package`.

With `package`:
- the profile, `no-float` and the kernel are the root manifest's; `profile`, `noFloat` or `paths` beside it is
  `InvalidParams`;
- a `files` entry whose path, taken from the server's working directory, names a source of the root package replaces
  that file's text for the call (an edit checked before it is written); one that names no such source is a tool error;
- a file is named in results by its path relative to the server's working directory, with `/`;
- no manifest, or a manifest or lock that does not resolve (N0324, a dependency not fetched), is a tool error with the
  first diagnostic's message. Nothing is fetched or written.

`embed` and `embedText` (`type-system.md` §10.1) read files relative to the source's file on disk: a `paths` file
embeds below its own directory, and a `files` source, which is no file, embeds nothing (N0362). The server reads
nothing else for them.

### 6.3 Tools

| Tool | Input (besides §6.2) | Result |
|---|---|---|
| `ceesafe_check` | | the diagnostics document of §5.1, with fixes |
| `ceesafe_fix` | | `files`: each file's text with every fix applied, over rounds as `ceesafec fix` does (§5.3), and with `package` only the root package's files that a fix changed (fixes in a dependency are not applied); `applied`: the number of fixes; `diagnostics`: what remains. Nothing is written to disk |
| `ceesafe_format` | `text`, `path` (optional) | `text`: formatted (`formatting.md`); or an error with the syntax diagnostics |
| `ceesafe_run` | `stdin` (text), `args`, `maxSteps` (default 10,000,000), `maxOutputBytes` (default 65,536) | `outcome` (`exited`, `panicked`, `fault`, `not-compiled`), `exitCode`, `stdout`, `stderr`, `truncated`, and the diagnostics if it did not compile |
| `ceesafe_emit_c` | `explain`: any of `allocations`, `bounds-checks`, `overflow-checks` | `files`: the generated C (`main.c`, and `ceesafe_exports.h` when there is one; not the runtime); `explanations`: the `--explain-*` text |
| `ceesafe_explain` | `code` | `code`, `meaning`, `example`, `paragraphs` of `diagnostics.md` (§5.4) |
| `ceesafe_spec_search` | `query`, `limit` (default 10) | `results`: the sections whose heading or text contain every word of the query, best first: `document`, `heading`, `snippet`, `uri` |
| `ceesafe_spec_section` | `document` (`type-system`, `grammar`, …), `section` (`31.2`, or heading text) | `text` of that section, with its subsections |
| `ceesafe_symbol` | `path`, `line`, `column` (1-based) | the type or signature under the position, and its declaration's location, as hover and definition give them (§2.2) |
| `ceesafe_api` | `name`: a type (`TextWriter`), a member (`TextWriter.decimal`) or a bare member name (`decimal`) | `results`: the entries of `spec/api/core.md`, `spec/api/std.md` and `guide/builtins.md` that document the name (`document`, `heading`, `text`): a type's whole section, a member's entry, or the built-in table rows naming it. With no entry, `suggestions`: up to eight names, the closest by edit distance (for `Type.member`, that type's close members first: `Console.WriteLine` gives `Console.writeLine`), the type's real members for `Type.member`, and the entries whose text mentions the member's name |
| `ceesafe_test` | `filter` (as `test --filter`), `maxSteps` and `maxOutputBytes` per test (defaults as `ceesafe_run`'s) | the root package's `@test` functions (with `package`, its test directories too), each in a fresh sandboxed interpreter in the order of their names (ADR 0240): `version`, `tests` (each `name`, `outcome`, `steps` the statements it ran, `message`, `stdout`, `stderr`, `truncated`), `passed`, `failed`, `skipped`, as `ceesafec test --interp --format json` gives them. An outcome is one of §10.2's, or `fault`: the interpreter stopped the test (a sandbox refusal, the step budget spent, uninitialised memory), with the end of its standard error as the message; so a test that would time out is a `fault`, and none crashes. Not compiled: `outcome: "not-compiled"` and the diagnostics. A `filter` no name contains is a tool error |
| `ceesafe_doc` | `missing` (default false) | `markdown`: the page `ceesafec doc` writes for the root package's public items (§1.2), titled with the package's name, or for `files`/`paths` the first file's; with `missing`, `missing`: each public item without a doc comment as `path`, `line`, `kind`, `name` (§1.3). A file that does not parse is a tool error with its diagnostics |
| `ceesafe_parse` | | the document of `ceesafec parse --dump-ast=json` (§13, ADR 0393) for the root package's files (with `package`) or the files given: `version`, `files` (each `file`, `package`, `role` and its `tree`, or `null` if it does not parse), `diagnostics` |
| `ceesafe_stack` | `package` (required: it is built from disk; not `files` or `paths`), `entry` (names, as `--entry`), `limit`, `top` | `status`, `report` (the document of `ceesafec stack --format json`, §15.5, or null when the build failed or the options were refused) and `messages` (its standard error). This ceesafec runs `ceesafec stack --format json` in the package's directory, through `sh` (POSIX) or a batch file (Windows), as lib/std cannot set a child's directory; so this tool, unlike the others, runs the C compiler (ADR 0455 §8). A result with no report is a tool error |
| `ceesafe_audit` | | the document of `ceesafec audit --format json` (§14.3, ADR 0434) for the package and its lock's packages (with `package`), or for the files given as one package: the trusted code each one brings. A `$NAME` of a manifest need not be set. A file that does not parse is a tool error with its diagnostics |

`ceesafe_run` runs the program in the interpreter (`run --interp`) **sandboxed**:
- files, sockets and processes are refused (a fault that names the refusal);
- `maxSteps` statements at most (a fault), and `maxOutputBytes` of each output kept (`truncated` says if more was
  written; the program goes on);
- 256 MiB of interpreter memory at most: the heap then reports out of memory, which the program sees as
  `AllocError.OutOfMemory`; a local or static allocation beyond it is a fault;
- standard input is `stdin`, the arguments are `args`, and the run has no access to the server's environment.
  `Console.read` and `Console.readLine` read `stdin`; `Console.flush()` has nothing to write, the output being
  kept for the result (ADR 0106: until 0.40.0 the sandbox refused it as host I/O, a defect).

`ceesafec run --interp` itself writes the program's output as the program goes: each line as it ends, and
everything written so far before the program waits for standard input and at `Console.flush()`, so a program that
asks and reads can be played in it (ADR 0106; intermediate-representation.md §5.1).

A fault's exit code is 70 and a panic's 134, as for `run --interp`.

### 6.4 Resources

Each embedded document is a resource `ceesafe://docs/<path>`, with its path in the repository (for example
`ceesafe://docs/spec/type-system.md`, `ceesafe://docs/guide/basics.md`), `text/markdown`, named by its first heading.
`resources/list` lists them all, and `resources/read` returns one's text.
An unknown URI is the error -32002 (resource not found).

### 6.5 Prompts

| Prompt | Arguments | What it asks |
|---|---|---|
| `write-ceesafe` | `task` | To write CeeSafe for the task: the agent guide (`guide/for-agents.md`), then the task, with the edit-check loop of `ceesafe_check` and `ceesafe_fix` |
| `port-c-to-ceesafe` | `file`, `api` | To port a C file to CeeSafe as C6 and C9 did: imported C structs from the header, safe code over slices, `unsafe` only at the exported boundary, and the C's own tests, a differential test and a benchmark (`cosmoos/c9-report.md`) |

## 7. Agent instructions in packages (M12 A4)

AI coding agents read a file of instructions at the root of a project. `ceesafec new` writes one, so that an agent
working in a new CeeSafe package knows from the start what CeeSafe is, which commands check its work, and the mistakes to
avoid. The convention follows Vite+'s (`vp create`).

### 7.1 The CeeSafe section

`AGENTS.md` holds the **CeeSafe section**, between the lines `<!--CEESAFE START-->` and `<!--CEESAFE END-->`: what CeeSafe is and
where its guide for agents is; the package's layout; the commands (`check`, `fix`, `run --interp`, `build`, `fmt`,
`explain`, `--diagnostics-format=json`); how to use the MCP server; a checklist before finishing; and the common
mistakes of the agent guide. The text is embedded in `ceesafec` (`templates/AGENTS.md`) and is the same for every
package. Everything outside the markers belongs to the package's authors: ceesafec never changes it.

### 7.2 Agents

`--agent` takes one or more of these names, separated by commas or by repeating the option; the default is `agents`.
Each name writes the files below; `AGENTS.md` is written whenever any agent is chosen, since the others refer to it.

| Name | Agent | Instructions | MCP configuration (`ceesafec mcp`, §6) |
|---|---|---|---|
| `agents` | Codex, Amp, OpenCode and others that read `AGENTS.md` | `AGENTS.md` | — |
| `claude` | Claude Code | `CLAUDE.md`: `@AGENTS.md` (Claude Code's import) | `.mcp.json` |
| `gemini` | Gemini CLI | `GEMINI.md`: `@AGENTS.md` (Gemini CLI's import) | `.gemini/settings.json` |
| `copilot` | GitHub Copilot | `.github/copilot-instructions.md`: a copy of the CeeSafe section | `.vscode/mcp.json` |
| `cursor` | Cursor | `.cursor/rules/ceesafe.mdc`: a copy of the CeeSafe section, applied always | `.cursor/mcp.json` |

An unknown name is a usage error (exit status 2), and so is `--agent` with `--no-agent`. The MCP configurations name
the server `ceesafe`, with command `ceesafec` and argument `mcp`, in each tool's format: `{"mcpServers": {"ceesafe": …}}`, or
`{"servers": {"ceesafe": {"type": "stdio", …}}}` for VS Code.

### 7.3 `ceesafec agents`

In a package, `ceesafec agents [--agent …]` writes the chosen agents' files (default `agents`):
- a missing file is written as `ceesafec new` writes it;
- in an instructions file that has the markers, the text between them is replaced with the current CeeSafe section,
  and the rest is kept; a file without them gets the CeeSafe section appended, after a blank line; a file that only
  imports `AGENTS.md` (`@AGENTS.md`) is left as it is;
- an MCP configuration that exists is left as it is, and the command says so: it may hold the authors' other servers.

It prints what it wrote and what it left. Run it after updating `ceesafec`, so the instructions match the compiler.

In a directory that is no package and lies in none, but has a package directly below it (a directory with a
`ceesafe.toml`), it writes the same files in that directory: a root that keeps several packages side by side has
one set of them, for the agents that work on all its packages. With no package there either, it is the usage error
of §4.4.

## 8. The C compiler (`ceesafec build`)

`ceesafec build` writes C and gives it to a C compiler. It needs no configuration when a usual compiler is installed.

### 8.1 Which compiler

`--cc <compiler>` names it; otherwise `$CC`; otherwise:
- on Linux and macOS, `cc`;
- on Windows, the first of these that exists: `clang` on `PATH`; `%ProgramFiles%\LLVM\bin\clang.exe` (where the LLVM
  installer, `winget install LLVM.LLVM`, puts it); `gcc` on `PATH` (MinGW-w64); `cl` on `PATH`; Visual Studio's `cl`
  (§8.2). clang and gcc are fully supported; MSVC is best effort (`c-backend.md` §1.1).

With none, the error names what was looked for and how to install one.

### 8.2 Visual Studio's environment (Windows)

clang on Windows and `cl` compile against Visual Studio's C library and the Windows SDK, which they find through the
environment that Visual Studio's developer prompt sets (`INCLUDE`, `LIB`, `PATH`). When that environment is missing
(`INCLUDE` unset) and the compiler is clang or `cl`, `ceesafec build` sets it up for the compiler, as the developer prompt
would:
1. find Visual Studio, or its Build Tools, with the C++ tools for this machine: `vswhere -latest -products *
   -requires Microsoft.VisualStudio.Component.VC.Tools.ARM64` on an ARM64 Windows,
   `…VC.Tools.x86.x64` otherwise (other products that `vswhere` knows, such as SQL Server Management Studio, have no
   C++ tools and are not taken);
2. run its `VC\Auxiliary\Build\vcvarsall.bat` for the machine's architecture (`arm64` or `x64`) and take the
   environment it leaves;
3. run the compiler in that environment. The user's own environment is not changed.

Without Visual Studio, clang still works where the environment is already set; otherwise the error says to install
Visual Studio's "Desktop development with C++" workload (or the Build Tools), or MinGW-w64.

### 8.3 Flags

| Compiler | Flags |
|---|---|
| clang, gcc, `cc` | `c-backend.md` §1's: `-std=c11`, the strict warnings, `-ffp-contract=off -fno-math-errno`, `-O2` (or `-g -O0`), `--cflag`s, the C files and the separately compiled packages' objects, the manifests' `-L<dir>` and `-l<name>` (§4.1), `-lm` when the program has `ceesafe_rt_math.c` (a float method of libm's, ADR 0218) and is not for Windows, `-o <output>`; on Windows also the 8 MiB stack, `-Wl,/STACK:8388608` for clang and `-Wl,--stack,8388608` for gcc, and for gcc (MinGW-w64) the system libraries the hosted runtime calls, `-lws2_32 -lgdi32 -lbcrypt -ladvapi32`, which the runtime names with `#pragma comment(lib)` for clang and `cl` and which MinGW's gcc does not follow; on FreeBSD `-lpthread`, since its threads are libthr, not libc (ADR 0149). A windowed executable (§4.1, ADR 0151) is linked for the Windows subsystem with `main` kept as its entry: `-mwindows` for gcc, `-Wl,/SUBSYSTEM:WINDOWS -Wl,/ENTRY:mainCRTStartup` for clang. With `--split`, each C file is compiled alone with the same flags and `-c`, at most `--jobs` at once, and the objects are linked with `-g` (for `-g`), the `--cflag`s, the libraries, the stack and the subsystem (`c-backend.md` §2.4) |
| `cl` (MSVC) | `/nologo /std:c11 /W3 /O2` (or `/Zi /Od` with `-g`), `--cflag`s, `/Fo:` the build directory (so no `.obj` lands in the project), `/Fe:<output>`, `/link /STACK:8388608` (`c-backend.md` §1.1), for a windowed executable `/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup` (ADR 0151), then the manifests' `/LIBPATH:<dir>` and `<name>.lib` (§4.1) |

A compiler is MSVC when its file name is `cl` or `cl.exe`. `--emit obj` (one relocatable object) needs clang or gcc.

**`--emit lib`** (ADR 0088 §2.1) writes a static library for a host program whose `main` is not CeeSafe's
(type-system.md §28.6): each C file of the build compiled with `-c` and `--emit obj`'s flags (`--cflag`s included),
then archived with `<archiver> rcs` into `<output>.partial.<pid>` (ceesafec's process id, so two builds never share
it), made afresh, and renamed over the output, so a failing
archiver (`ceesafec: the archiver '<path>' failed`) leaves an earlier archive as it was. The members are one per C
file: the runtime's keep their names (`ceesafe_rt_core.o`, …); every other one is `<program>_` and the C file's path
without `.c`, each `_` written `__` and each directory separator `_s` (`main.c` gives `<program>_main.o`;
with `--split`, `c/embed/src/lib.c` gives `<program>_c_sembed_ssrc_slib.o`), so two paths never give one name; a
package's separately compiled C files are `<program>_ceesafe_package_<k>.o`. Two C files whose member names differ
only in case would be one file on macOS and Windows, so such a build fails (status 1) naming the member. The default
output is `<name>.a` (`out/<name>.a` in a package). Unlike `-r`, an archive keeps the host's LTO: with `--cflag
-flto=thin` (or `-flto`) every member is bitcode, which the host's link optimises with its own code (a ThinLTO host
that builds its own C with `-fno-split-lto-unit`, as Bun does, needs `--cflag -fno-split-lto-unit` too). One archive
per host binary: two archives built separately each carry the runtime and clash as two objects do (ADR 0088 §2.7).
- **The C `main`.** A package with a CeeSafe `main` gets no C `main` in its archive, since the host has its own (two
  would not link); `--lib-main` keeps it, for an archive linked into an executable alone.
- **The host's headers**, with `--emit lib`, are written beside the output: `ceesafe/embed.h` (its
  freestanding form in a freestanding build), and, when the program has exports, the exports header, named by
  `--exports-header <name>` (default `ceesafe_exports.h`). `-o build/libtext.a` gives `build/ceesafe/embed.h` and
  `build/ceesafe_exports.h`, so a host compiles with `-I build`. `--emit c` writes the same two into its output
  directory, beside `main.c` (the exports header again only when the program has exports). Each starts with `/* Generated by ceesafec`, and a
  file already at either path is replaced only if it starts so too: otherwise the build fails (status 1) before
  compiling, naming the file, and leaves it as it was. `--emit obj` writes the same headers beside its object, and in a
  freestanding build `ceesafe/rt.h` and `ceesafe/foreign.h` too (ADR 0121, profiles.md §4.3); there a file that does
  not start so is left as it is, with a line saying so, and the build succeeds.
- **Position-independent on ELF systems** (ADR 0202): for Linux, FreeBSD and Android (`--target`, else the host),
  `--emit lib` compiles with `-fPIC`, before the user's `--cflag`s, so the archive goes into an executable, a PIE (a
  Linux distribution's default, and Rust's) and a shared library (a JNI library, a Python extension) alike;
  `--cflag -fno-pic` still wins. macOS, iOS and Windows are unchanged, as are `--emit obj` and `--emit exe`.
- `--ar <archiver>` names the archiver, a path or a name looked up on `PATH`; by default it is `llvm-ar` beside an
  LLVM clang (`clang-18` beside `llvm-ar-18`, and a clang named for its target, as the Android NDK's
  `aarch64-linux-android25-clang` beside `llvm-ar`; the C compiler found as for `--emit obj`, on `PATH` when it has no
  directory), else `ar` on `PATH` (Apple's `ar` indexes bitcode members).
- Usage errors (status 2): `--ar` or `--lib-main` without `--emit lib`; `--ld` with `--emit lib`, which archives
  instead of linking; `--emit lib` when no archiver is found, or `--ar`'s is not, naming `--ar`.

`--jobs N` (`build --split`, ADR 0082 §2.5) compiles at most `N` C files at once; the default is the number of CPUs
(`getconf _NPROCESSORS_ONLN`, or `NUMBER_OF_PROCESSORS` on Windows), and `--jobs 1` compiles them one at a time in the
bytewise order of their paths. The objects are linked in that order, and the C compiler's output is printed in it,
whatever finishes first, so neither the C nor the output depends on `N`; an output identical to an earlier file's
(a bad `--cflag`'s error, printed by every compile) is printed once, then `ceesafec: the C compiler printed the same
for <n> of the C files`. `--jobs` without `--split` is a usage error (status 2), since the C is then one command.

**Unused code** (ADR 0360). The link of an executable (`--emit exe`, whole or `--split`, and `test`'s) leaves out the
functions and data that nothing in it uses, the runtime's among them. `<cc>` with the build's `--cflag`s and
`-dumpmachine` says what it makes: for Apple's systems the link gets `-Wl,-dead_strip`; for Linux, FreeBSD and Android
each compile gets `-ffunction-sections -fdata-sections` and the link `-Wl,--gc-sections`; for another target, or a
compiler that does not say, nothing is added. `cl`'s `/O2` and its linker do it already. The flags come before the
`--cflag`s, so `--cflag -Wl,--no-gc-sections` wins. Nothing is added with `-g`, in the freestanding profile, or for
`--emit c`, `obj` and `lib`. Constructors of linked C stay, and so does what a shared library exports (`--cflag
-shared`). A function found only by name at run time (`dlsym`) goes unless it is marked `__attribute__((used))` (on ELF
`retain` too): `--keep-unused` keeps everything.

`--lto` (`build --split`, ADR 0082 §2.4) compiles and links with link-time optimisation, so the C compiler can inline a
call from one C file into another as it did in one `main.c`: `-flto=thin` (ThinLTO) for clang and `-flto=auto` for gcc,
from what `<cc> --version` says, given to each compile and to the link; `/GL` to each compile and `/LTCG` after `/link`
with `cl`. A compiler whose `--version` names neither clang nor gcc fails the build with `ceesafec: --lto knows clang's
and gcc's flags, and '<cc> --version' names neither`. Without `--split`, or with an `--emit` other than `exe`, it is a
usage error (status 2): one C file is optimised whole already. It is off by default: the link then does the work the
compiles skipped.
With `cl`, each file is compiled with `/c`, `/Fo:` its own object and, for `-g`, `/FS`, and the objects are linked by
`cl /Fe:`. On macOS a `-g` build's debug
information is gathered into `<output>.dSYM` by `dsymutil` after the link, as the compiler driver does when it compiles
and links in one command, since the objects are removed with the build directory. A build without `--split` is one
`main.c` and the runtime's files in one compiler command, as before.

### 8.4 The output

The executable is `out/<name>` in a package, or `-o <path>`. On Windows, a path without an extension gets `.exe`, so
`ceesafec build` makes `out\hello.exe`. The output's directory is created if it does not exist.

The C is written to a temporary directory, compiled there and removed with it, whether the C compiler succeeds or
fails. A C compiler's message is at a `.cee` line where the C has one (`c-backend.md` §7); when a failed compiler
names a file of that directory instead (the generated C between two such lines, or the runtime's `rt.h`; not the
copy of a C file of the program's own, which is the program's to read where it is), `ceesafec` adds a note after its
own "failed (exit code N)" line: `build --emit c -o <directory>` writes the same C and runtime, to keep and read.

## 9. Porting C to CeeSafe: `c2cee`

CosmoOS's roadmap 2.0 moves kernel C into CeeSafe one file at a time (SA2, SA3), and
every port repeats the same mechanical steps: map the C types, declare each function the file calls, choose `@header`s
that do not include the port's own header back, find what must stay in a C floor, rename members that are keywords,
wire the build, and run the same checks. `integrations/cosmoos/c2cee.py` does the analysis and the checks, and drafts
the `.cee` file, the floor and the build lines (§9.4). Since 2026-10-31 CosmoOS's kernel language
is CeeSafe: a finished port lands in its tree as a `.cee` file, and its build generates the C with the ceesafec it pins
(its `scripts/cee-gen.py` and `build/cee.mk`; the C is not committed). It reads C through clang's own front end (`-Xclang -ast-dump=json`), so
it needs nothing but clang and Python 3, and never edits a file. It parses with the kernel's include path (CosmoOS's `KERNEL_CFLAGS`), the headers the build generates
from CeeSafe (`out/cee/kernel/include`, written by `make cee`) first.

### 9.1 `c2cee.py analyse <file.c> [--header <h>] [--cosmoos <tree>] [--arch x86_64|aarch64] [--json]`

Parses `<file.c>` twice, as a debug build and as a release one (`CONFIG_DEBUG=1`, `0`), with CosmoOS's include paths
for `--arch` (default x86_64), and reports:

- **Functions** the file defines: their C and CeeSafe signatures, and whether a module export (`EXPORT_SYMBOL`) names them.
- **Calls**, each callee with the header that declares it and what that means for the port:
  - a function: an `extern "C"` declaration;
  - `static inline` in a header: callable through that header (type-system §28.2);
  - an ordinary function in one build and `static inline` in the other (lockdep's hooks): it **must** be declared
    through its header, or the build where it is inline fails to link (CosmoOS #499);
  - variadic (`panic`, `klog`): a C floor;
  - through a function pointer: a C floor when the pointer is a member of an imported struct (§31.1).
- **Builtins**: `__builtin_return_address` (CeeSafe's `callerAddress()` in an export), `__atomic_*` (an atomic view of the
  field; a `bool` field needs a `u32`, since lib/core's `AtomicBool` is four bytes), `__atomic_thread_fence` (a floor:
  CeeSafe has no fence).
- **Macros** expanded in the file's functions, from their expansion locations: `wait_event*` (wait_floor.c's helpers),
  `list_for_each_entry*` (a loop over lib/kernel's `List` or `offsetOf`), `might_sleep` (`wait_floor_check_sleep`),
  `KASSERT`, `WARN`, `EXPORT_SYMBOL` (a floor).
- **Locals of struct type** that hold C state (a wait entry, a timer): a CeeSafe local cannot (§33.1), so a floor helper.
- With `--header <h>`, the **structs it defines**, field by field: the CeeSafe type, members whose names are CeeSafe keywords
  (renamed, or `@cname` on an imported struct), `const` pointer members (a `@repr(C)` struct's carry no `const`),
  fields used atomically, and every other file in the tree that names a member.
- **`@header` candidates**: the headers that declare what the file uses, each marked unusable when it includes `<h>`,
  directly or not, since the generated types' header is included from `<h>` (ADR 0030; `thread.h` → `completion.h` →
  `wait.h`).

The report is text, or JSON with `--json`. It exits 0 unless clang fails.

### 9.2 `c2cee.py verify [--cosmoos <tree>] [--arch x86_64|aarch64|both] [--no-boot] [--max-load <n>] [--ceesafec <path>]`

Runs a port's checks in a CosmoOS tree, in order, with `CEESAFEC` set to `--ceesafec` (default `$CEESAFEC`, else
`ceesafec` on `PATH`, else `~/.ceesafe/bin/ceesafec`: the release CosmoOS pins, which its Make runs on the tree's
CeeSafe sources), and prints one line per step and a summary. A tree without `scripts/cee-gen.py` (from before
CosmoOS's move to CeeSafe) is refused.
1. `make cee-check` (every CeeSafe source compiles with the pinned ceesafec, and the negative sources are refused as
   annotated);
2. `make host-test`, with every recorded trace digest it prints;
3. `make check-docs`;
4. per architecture: the debug and the release build, `make analyze` (and, for the first architecture, `make
   fuzz-build`, whose shims define some of a port's functions over its types), and unless `--no-boot` a debug and a release boot
   (`make test`). Before each boot it waits until the one-minute load average is under `--max-load` (default 8),
   since the boot tests' time bounds fail on a loaded host. A boot that fails after the load average reached the
   bound at any point during it (another job started meanwhile; it is sampled every five seconds) is run once more
   on a quiet host: both lines are printed, and the second
   decides.

It exits 1 if any step failed, naming the first.

### 9.3 Checks of the tool

`c2cee.py selftest` analyses `integrations/cosmoos/c2cee/fixture.c` with `fixture.h` and compares the report with
`fixture.expected.json`, and drafts its port (§9.4) and compares that with `fixture.draft.cee` and
`fixture_floor.draft.c`. The fixture holds one of each case of §9.1.

### 9.4 `c2cee.py port <file.c> --header <h> --out <dir> [--cosmoos <tree>] [--arch …]`

Writes a **draft** of the port into `<dir>`, never into the tree: `<name>.cee`, `<name>_floor.c` and `BUILD.md` (the
`ceesafec check` of the finished port, CosmoOS's `cee-gen.py`, `kernel.mk` and `host.mk` lines, where the `.cee` file goes
and the C it replaces, and what to change in
`<h>`). The draft is unsafe CeeSafe that mirrors the
C, statement by statement, for a person to finish and review; every place it could not translate, or translated with a
decision someone must check, carries `TODO(c2cee)` with the reason, and it never drops a construct silently.

- **Names** stay C's (functions, parameters, locals, statics), so the draft reads beside the original; a name that is a
  CeeSafe keyword gets `_` appended. Each function's body is one `unsafe` block, and its doc comment has a `Safety:` line
  marked `TODO(c2cee)`. A function `EXPORT_SYMBOL` names, or that the header declares, is `@export("name")`; one the
  file passes as a function pointer is `@callback`.
- **Types**: `<h>`'s structs become `@repr(C)` structs (a keyword member renamed, `fn` to `callback`, `class` to
  `lock_class`, otherwise with `_` appended, and listed in `BUILD.md`); every other struct the file uses is imported,
  with the fields it reads; typedefs of integers are their CeeSafe integer, of structs `@ctype` imports.
- **Declarations**: an `extern "C"` block per kind: callees whose headers may be `@header`s (§9.1), and the rest without
  a header; the floor's functions; `@constant` macros used in static initialisers.
- **Statics**: integer, `bool`, pointer and array statics, and those initialised by a C constant macro (`SPINLOCK_INIT`),
  are CeeSafe `static mut`s; a static of a C struct type, or one whose initialiser names the static itself
  (`WAITQUEUE_INIT(name)`), stays in the floor, and the draft reaches it through a floor function that returns its
  address.
- **Statements and expressions**: blocks, declarations, `if`, `while`, `for` (as a `while`, unless its body has a
  `continue`), `do` (as a `loop`), `return`, `break`, `continue`, assignments and compound assignments, `++`/`--` as
  statements, calls, `?:` (an `if` expression), casts (`as` when it cannot lose information, else `truncate`), pointer
  comparisons with null (`isNull()`), `*p` (`read`/`write`), `p->f` (`Ptr.toBorrow`, and for a write a `let` of
  `Ptr.toBorrowMut` first), `&x` (`borrow mut … as *mut T`), `sizeof` (`layoutOf`), string literals, the `__atomic`
  builtins on integers and pointers (an atomic view), `__builtin_return_address` (`callerAddress()`). Anything else,
  `switch`, `goto` and `continue` in a `for` among them, is a `TODO(c2cee)` with the C text.
- **Macros**: `KASSERT(c)` becomes `if (!(c))` and a floor call that panics with the condition's text; `might_sleep()`
  `wait_floor_check_sleep`; `wait_event(q, c)` and `wait_event_timeout(q, c, t)` `wait_floor_until(_timeout)` with the
  condition as a `@callback` over a context struct of the locals it reads; other macros are translated from their
  expansion.
- **The floor**: one C function per call of a variadic function (`panic`, `klog`, `kwarn`), with the format fixed and
  the other arguments as parameters; the statics that stay in C, with their accessors; file-scope `STATIC_ASSERT`s; the
  `EXPORT_SYMBOL` lines.
- **Builds**: a function that differs between the debug and the release build (an `#if CONFIG_DEBUG` inside it, or
  present in one build only) is drafted from the debug build with a `TODO(c2cee)` naming the difference: a draft from
  one build alone would change the other.

## 10. Tests: `ceesafec test` (ADR 0049)

### 10.1 Declaring tests

A test is a top-level function marked `@test` (type-system.md §28.1): no parameters, not generic, not exported,
`async` or not, returning `void` or `Result<void, E>`, where an `Err` is its failure. Any other shape, and a call of a
test from anything but the generated harness, is N0348.

- **Where tests are.** Beside the code in the package's sources, or in its test directories (`tests = ["tests"]` in
  `[package]`, by default `tests`). They are part of the same package and see its items that are not public; an item
  marked `private` stays within its own file (type-system.md §2, ADR 0109). The test directories' items are the
  package's test scope (ADR 0382): seen by the test files (and the generated harness) only, before the package's
  items, so a test helper may have the name of a package item.
- **Build and check.** `check` checks the test directories too. `build` leaves them out, and emits no `@test`
  function. Only the root package's tests are run; a dependency's are not.
- **Checks** (lib/std's `testing.cee`): `Check.isTrue`, `isFalse`, `equalU64`, `equalI64`, `equalText`, `equalBytes`
  and `fail`, and `CheckResult<T, E>.isOk` and `isErr`. Each returns `Result<void, TestFailure>`, used with `?`; a
  failure holds its message. Generic equality waits for an equality interface.

### 10.2 The command

`ceesafec test [--filter TEXT] [--list] [--interp] [--jobs N] [--timeout SECONDS] [--sweep alloc|cancel]
[--sweep-strict] [--scan-freed] [--show-output] [--format text|json]`, in a package:

1. It checks the package with its tests and writes the harness and the list of tests to `out/ceesafe-test/`.
2. It builds the harness once, as `out/<name>-tests`.
3. It runs each test whose name contains `--filter` (all by default), in the order of their names (bytewise), `--jobs`
   at a time (default 1), each as its own process. `--list` prints the names instead. A `--filter` that no name
   contains is an error (exit status 1), so a mistyped filter cannot pass. `ceesafec test --help` lists the options.

Steps 1 and 2 are a check and a build, so `test` also takes `--deny-warnings`, `--offline`,
`--diagnostics-format` and the options of `build`: the C compiler and its flags (`--cc`, `--cflag`), `-g` and the
other options that change the generated C. §12.1 lists them all, with the ones that do nothing in `test` because
its output is always the executable `out/<name>-tests` (`-o`, `--emit`, `--ar`, `--ld`, `--lib-main`).

Each test's outcome:

| Outcome | When |
|---|---|
| passed | it returned `Ok`, or `void` |
| failed | it returned `Err`; its message is shown (`IoError`'s and `AsyncError`'s message, a `TestFailure`'s, or for the test's own enum the variant: `returned Err(Mine.Broke)`), and its captured output |
| panicked | the runtime's panic report, with its location; not an isolated task's, whose line says `ended alone)` (ADR 0175 amendment 1) |
| crashed | a signal or exception: `abort`, a fault (a status of 129 to 192 on POSIX, as `Process.capture` reports a signal; an exception's code on Windows) |
| exited | the test ended the process itself with another status (`Process.exit(3)`) |
| timed out | it ran past `--timeout` (default 60 s) |
| leaked | it passed, but allocations were live at the end (`CEESAFE_ALLOC_REPORT`), less those isolated tasks that trapped left (`isolated leaked`) |
| skipped | with `--interp`, it calls C, which the interpreter cannot run |

- **`--show-output`** (ADR 0185) shows the captured standard output of tests that passed too, under their names, as
  a failed test's is shown; without it a passing test's output is not shown. `--format json` has every test's output
  either way.
- **Exit status.** 1 if any test is not passed or skipped, else 0.
- **JSON.** `--format json` prints one document: each test's name, outcome, milliseconds, message, standard output and
  error; the sweeps' failures and runs; and the counts.
- **`--interp`** runs each test with `ceesafec run --interp` on the harness: the virtual clock and the seeded run order
  of type-system.md §40.8. The timeout holds there too, and so does the leak check: the interpreter counts allocations as
  the runtime does. The sweeps are native only: `--interp --sweep` is a usage error (exit status 2).
- **`--sweep alloc`** runs each passing test again once per allocation attempt, the k-th failing. **`--sweep cancel`**
  runs it once per suspension point, the k-th cancelling its root task, sampled past 200 as `tools/cancel_sweep.py`
  is. A run may fail; it may not panic, crash, time out or leak.
- **A sweep failure's own words.** Each sweep failure is one line, `name: allocation K outcome` (or `cancellation at
  suspension K`), then the run's message when it has one (a panic's, a leak's). A run that crashed, exited, timed out
  or ended without a result has none: its line ends `; its standard error ends:` and the last 40 lines of the run's
  standard error follow (at most 4,000 bytes, each line indented by four spaces, without the harness protocol's lines
  or blank ones). There a sanitizer's report or a C library's message says what ended the run, since a sweep does not
  run it again. The JSON's `sweepFailures` holds the same text.
- **A sweep's unwraps** (ADR 0075 §2.16 and §7 item 6). Under `--sweep alloc`, a run that panics with "unwrapped an
  Err value" or "unwrapped null" at a position in a file that declares an `@test` function (of the root package) is
  not a sweep failure: it is counted apart, and the summary ends `(N unwrapped by the test itself)`
  (`sweepUnwrappedByTest` in the JSON). The rule is by file, not by function: the tests' helpers count, and so does
  any other function of such a file, the code under test included when a source file holds its own `@test`s. An
  unwrap in a file without tests is a sweep failure. **`--sweep-strict`** makes every such panic a sweep failure:
  the sweep for code that must return the error.
- **A sweep's stacked awaits** (ADR 0147). Under `--sweep alloc`, a run that panics with "async frame stack: out of
  memory" (a stacked await whose chunk could not be allocated: ADR 0056 §3.3, the outcome type-system.md defines for
  it, as a stack overflow is a sync program's) is not a sweep failure either: it is counted apart, and the summary's
  parenthesis says `N stopped by a stacked await out of memory` (after the unwraps, when there are both;
  `sweepFrameStackOutOfMemory` in the JSON). It is the rule `tools/fault_injection.py` has followed since ADR 0056.
  `--sweep-strict` makes such a panic a sweep failure too: the sweep for code that must not stop where memory runs
  out, which then keeps such recursion behind `Async.boxed`.
- **The freed-block scan** (ADR 0197 §4.3, `type-system.md` §42.4). **`--scan-freed`** runs each test with the
  runtime keeping every freed block of every CeeSafe allocator, as it was at its free and never reused, and growing
  every buffer by allocate, copy and free, so that lib/std's `Testing.freedHolds(pattern)` can say whether a secret
  was left behind. Natively and with `--interp`; `CEESAFE_SCAN_FREED=1` does the same for a built program.

### 10.3 The harness protocol (version 1)

The generated function `ceesafeTestMain` is the harness's entry. An executable package's own `main` is checked and
compiled but not run. The harness is written into the package under test, and in its functions (`ceesafeTestMain` and
`ceesafeTest…`) the names `TestRun`, `Process`, `Console`, `Async` and `AsyncError` are lib's items, whatever the
package declares by them: a package with a `TestRun` or a `Process` of its own is tested like any other. A test whose
error type is the package's own enum of one of those names is reported as `returned Err`, without the variant.

- **Listing.** `--ceesafe-list` prints `ceesafe-test 1` and then one name a line.
- **Running.** `--ceesafe-test <name> <fail-alloc-at> <cancel-at> <timeout-ms> [1]` runs one test (0: none for the
  three numbers; a last `1` for `--scan-freed`, which `TestRun.begin` passes to `ceesafe_scan_begin`):
  - lib/std's `TestRun.begin` turns on the runtime's allocation and cancellation reports and the two points
    (`ceesafe_test_begin`), and arms a watchdog thread (`ceesafe_thread_watchdog`). The watchdog prints
    `ceesafe-test 1 timeout` and ends the process with status 124.
  - The harness then writes `ceesafe-test 1 passed`, or `ceesafe-test 1 failed`, the message and `ceesafe-test 1 end`,
    to standard error.
  - The runner reads these lines, the panic report, the allocation report (`ceesafe alloc: attempts=… live=…`), the
    cancellation report (`points=…`) and the exit status.
- **In the interpreter.** `test --interp` runs one test as `ceesafec run --interp --ceesafe-harness <harness> --
  --ceesafe-test <name> …` in the package's directory. `--ceesafe-harness <file>` is `run`'s internal option
  (§12.2): it adds the generated harness and the package's tests to the program and makes `ceesafeTestMain` its
  entry.

## 11. Bindings from C headers: `ceesafec cbind` (ADR 0095, ADR 0127)

```sh
ceesafec cbind --header clock.h -I c -o src/clock.cee
ceesafec cbind --header kernel/handle.h --header kernel/socket.h -I kernel/include --out-dir kernel/bind \
    --config x86_64="--target=x86_64-unknown-none-elf -DCONFIG_DEBUG=1" \
    --config aarch64="--target=aarch64-unknown-none-elf -DCONFIG_DEBUG=1"
```

The command writes a `.cee` file holding one `extern "C"` block with `@header("<header>")` (type-system.md §28,
§31) for each header. It runs clang's front end on a file that includes the header and reads the preprocessor's
output and the AST (`-Xclang -ast-dump=json`). Nothing is compiled or run, so a header for a target the host cannot
execute is read like any other. The file is laid out as `ceesafec fmt` lays it out, and begins
`// GENERATED by ceesafec cbind (CeeSafe ADR 0095) from <header>: do not edit, regenerate it.`

### 11.1 Options

| Option | Meaning |
|---|---|
| `--header <h>` | the header, as C code includes it, found under the `-I` directories (else as a path); repeat it for several, written to `--out-dir` as one file each, which compile together |
| `-I <dir>` | an include directory (repeatable) |
| `-D <name>[=<value>]` | a macro (repeatable) |
| `--target <triple>` | clang's target triple |
| `--config <name>=<flags>` | a configuration: its name, and its clang flags, split as a shell splits them; repeat it, and only what is the same in all of them is written (§11.3) |
| `--only <name>,…` | write only these names, and the types they mention (repeatable); a name that is then not written is an error |
| `--with <file.cee>` | a CeeSafe file compiled with the output: the names it declares are left to it (repeatable) |
| `--leave <name>,…` | names declared elsewhere, such as by lib/kernel (ADR 0081): they are not written (repeatable) |
| `--cc <compiler>` | the C compiler (§11.4) |
| `--no-fmt` | write the generator's own layout: one declaration a line, however long |
| `-o <file>` | the file to write, for one header |
| `--out-dir <dir>` | the directory to write `<header's name without its extension>.cee` into, for one header or several |

A value is the next argument or is attached: `--header=h`, `-Idir`, `-DNAME`, `-ofile`. Exactly one of `-o` and
`--out-dir` is given, and `--out-dir` for several headers. `ceesafec cbind --help` prints the options.

### 11.2 What is written

The declarations whose definition is in the named header, not in the headers it includes:

| C | CeeSafe |
|---|---|
| a function declaration, `static inline` included (ADR 0030) | `fn name(p: T, …) -> R;`; variadic as `...`; a parameter without a name is `p0`, `p1`, … |
| a struct with only representable members | `struct name { field: T; … }`, every member, in order |
| a struct with a bit-field, an anonymous union or struct, a flexible array, or a member of an unrepresentable type | `struct name;` (opaque), with a comment naming the member that made it so |
| a typedef of a struct or an enum without a tag | the same, with `@ctype("name")` |
| a typedef of a union | `@ctype("name") struct name;` (opaque) |
| an enum | `enum name: T;` and `const E: name = value;` per enumerator; `T` is the enum's fixed type if it has one, else `u32`, `i32` with a negative value or for a Windows target, `i64` or `u64` when the values need it |
| an enum without a name | `const E: T = value;` per enumerator, `T` the smallest of `i32`, `u32`, `i64`, `u64` that holds it |
| a typedef of a function pointer | `@ctype("name") struct name;` |
| an object-like macro whose value is an integer constant expression | `const NAME: T = value;`, `T` the expression's C type |
| an object-like macro that is a string literal | `const NAME: *CChar;` |
| `extern T name;` | `static name: T;` (`static mut` unless the object is `const` or atomic) |
| a member, parameter or function whose name is a CeeSafe keyword | `@cname("type") type_: …` (a parameter: `in_`) |

Types: the C integer and floating types and `<stdint.h>`'s names by §28.3's table (`size_t` and `uintptr_t` are
`usize`; `long` and `unsigned long` are `CLong` and `CULong`, of the target's width, ADR 0241; `long long` is `i64`),
`bool`, `char *` as `*mut CChar`, `const T *` as `*T`, `T *` as `*mut T`, `void *` as `*mut void`, `T name[N]` as
`[T; N]`, `_Atomic` integers as `AtomicU8`, `AtomicU32`, `AtomicU64`, `AtomicUSize` (not of `long`, which is left
out: there is no atomic of `CLong`), a function pointer as `extern "C" fn(…) -> R`, and a vector of 16 `uint8_t` or
`unsigned char` (clang's `ext_vector_type(16)` or `neon_vector_type(16)`, GCC's `vector_size(16)`, or a typedef of one
such as NEON's `uint8x16_t`) as `CU8x16` (ADR 0308); every other vector type is left out. A `char` member is `u8` (§31.1 has no
`CChar` member). A pointer to a function pointer's typedef is a pointer to the typedef's name. Clang's nullability
qualifiers (`_Nonnull`, `_Nullable`, `_Nullable_result`, `_Null_unspecified`) are left out of a type: `uint32_t *
_Nonnull` is `*mut u32` (ADR 0294). An enumerator's documentation comment is not an initialiser (ADR 0294).

A struct member that is volatile (`volatile uint32_t`, `T *volatile`) or points to volatile one level down
(`volatile void *`, `const volatile uint8_t *`) is declared without the `volatile` (ADR 0345; type-system.md §31.1);
one volatile deeper (`volatile int **`) or an array of volatile makes the struct opaque.

A declaration that CeeSafe cannot spell is left out, never guessed: a function that takes or returns a struct by
value or a type with no spelling, `union name`, anything `volatile` but a struct member's (below), a macro that is not an integer constant or a
string literal, a function-like macro (silently). Each one but the last is listed after the block, in a comment
`// Not declared:` with the reason. A type whose name the C standard reserves (`__…`, or `_` and an uppercase
letter; type-system.md §28.2, N0292) has no spelling: it is not declared, opaque or otherwise, and what needs it is
left out or, for a struct with such a member, opaque (`struct __va_list_tag`, which is `va_list` on x86-64).

A type of another header that a declaration mentions is declared opaque (`struct kobject;`), unless a `--with`
file or `--leave` names it. Among several headers given together, a name is declared once: a type by the header
that defines it, anything else by the first header that has it.

The declarations are in this order: opaque types of other headers (by name), this header's types (structs, then
enums, then typedefs of function pointers, each in the header's order), constants (enumerators of enums without a
name, then macros), data, functions.

### 11.3 Several configurations

With `--config` given more than once, clang reads the header once per configuration, each with the common flags
(`-I`, `-D`, `--target`) and its own. What every configuration declares alike is written. A type whose members or
values differ is declared by what they agree on (a struct opaque, an enum its integer), with a comment. The rest is
not declared: it is listed at the end of the file (`name (not the same in each)`, `name (absent in <names>)`), to
be written by hand with `@cfg`.

### 11.4 The C compiler

The compiler is the one `build` runs (§8.1): `--cc`, else `$CC`, else `cc`, or on Windows clang, gcc or cl; on
Windows it runs in Visual Studio's environment when it needs it (§8.2). It must be clang, since only clang writes
the AST: the command runs it with `--version` and looks for `clang` in what it prints. When it is not clang and
neither `--cc` nor `$CC` named one, `clang` from `PATH` is used if it is there and is clang. Otherwise the command
refuses:

```text
ceesafec: cbind reads clang's AST (-Xclang -ast-dump=json), and the C compiler 'cc' is not clang: install clang, or name it with --cc (tooling.md §11)
```

Clang is run with `-std=c11 -ffreestanding -fsyntax-only -w -ferror-limit=0 -fno-caret-diagnostics`, then the common
flags and the configuration's, on files in a temporary directory, which is removed.

### 11.5 Errors

| Exit status | When |
|---|---|
| 0 | the files are written |
| 2 | a usage error: the message and the command's usage on standard error. Also a C compiler that is not found, cannot be run or is not clang: the message alone, as for `build` |
| 1 | the header is not under any `-I` directory; clang cannot read or preprocess it (clang's words follow, at most 4,000 characters); `--only` names what is not declared or not written; a `--with` file or the output cannot be read or written |

Nothing is written unless the status is 0.

### 11.6 In the repository

`src/tooling/cbind.cee` is `tools/cbind.py` (ADR 0095) in CeeSafe, and reads clang's dump with
`src/support/json_tree.cee`, a reader for large documents: a node is a span of the document, members whose keys the
command does not read have no node, and the pass is one loop without recursion (ADR 0127 §2.1). The script stays as
the oracle of `tools/cbind_check.py` (in the contract suite as `cbind`), which runs both on `tests/cbind/` and on the
book's header and requires the same bytes apart from the generator's name in the first line, and checks the
command's options, errors and choice of compiler. A change of what is generated is made in both.

## 12. The command line's options

`ceesafec --help` prints the usage text: every command, and every public option with the commands it is for;
`ceesafec test --help` and `ceesafec cbind --help` print those commands' own. This section says which command
accepts which option, as the compiler behaves, which options are internal, and what the allocation variables of the
environment apply to. `tools/cli_check.py` (in the contract suite as `cli`) runs the commands and compares them
with this section, with the two help texts and with the exit statuses of §4.4.

### 12.1 Which command accepts which option

`parse`, `check`, `build`, `run`, `fix`, `test` and `stack` read their options with one reader, so each of them **accepts**
(does not answer `unknown option`) some options that do nothing in it. The table is how the compiler behaves, not
a promise: an option a command accepts without its doing anything there may become a warning or a usage error in a
later release, by a decision of its own. A script should give a command only the options the third column names
for it.

`test` checks the package and then builds its test program as `build` does (§10.2), so it accepts every option of
`build`. So does `stack` (§15), which builds as `build` does: an option that decides the C or how it is compiled acts
as in `build`; one that names what a build writes (`-o`, `--sign`, `--ar`, `--exports-header`, `--program`) does
nothing, since `stack` writes no program, and `--emit c` is a usage error.

| Option | Accepted by | Does its work in | Elsewhere |
|---|---|---|---|
| `--all` | check | check | |
| `--ar` | build, test, stack | build, with `--emit lib` | test: nothing, no library is made. Without `--emit lib` it is a usage error in both |
| `--arch` | parse, check, build, run, fix, test, stack | check, build, test: the processor the build is for, whose pointer width lays out every type (ADR 0192 §2.1); without it, this machine's | NAME is `arm64`, `x86_64` (64-bit), `armv7` or `x86` (32-bit), and anything else is a usage error. A 32-bit one is accepted only with `--target android`, or `--target linux` for tests; elsewhere it is a usage error, there being nothing to run it on. claywind-pack passes the ABI's: `arm64-v8a` `arm64`, `armeabi-v7a` `armv7`. `--cc` and `--cflag` still choose the C compiler and what it builds for: `--arch x86` on an x86_64 Linux takes `--cflag -m32`, and `--cflag -msse2 --cflag -mfpmath=sse` so that floats are computed in their own precision, which `rt.h` checks (`FLT_EVAL_METHOD == 0`; x87's is refused) |
| `--cc` | build, test, stack | build, test | |
| `--ceesafe-harness` | run | run | internal (§12.2) |
| `--cflag` | build, test, stack | build, test | |
| `--debug-assertions` | build, run, test, stack | build | run, test: nothing, since they evaluate `debugAssert` unless `--no-debug-assertions` is given |
| `--deny-warnings` | parse, check, build, fix, test, stack | check, build, fix, test | parse: nothing |
| `--diagnostics-format` | parse, check, build, run, fix, test, stack | all six | `fmt`, `doc`, `fetch`, `publish` and `index-check` take it too; `new`, `agents` and `explain` accept it and have no diagnostics to print |
| `--dry-run` | fix | fix | |
| `--dump-ast` | parse, check, build, run, fix, test, stack | parse: `--dump-ast=json` (or `--dump-ast json`) the trees as JSON (§13), `--dump-ast` or `=sexpr` the unspecified S-expressions | check, without files: prints nothing, and the package is checked as `--whole-program` checks it. build, run, fix, test: nothing |
| `--dump-hir` | parse, check, build, run, fix, test, stack | check | run, fix (in each round) and test (in its check) print the HIR too. build prints nothing. parse: nothing. With it, build, run and test do not report the warnings of a program without errors |
| `--dump-nir` | build, test, stack | build, test (the test program's) | |
| `--dump-stores` | parse, check, build, run, fix, test, stack | check, build, test | internal (§12.2). parse: nothing |
| `--dump-tokens` | parse, check, build, run, fix, test, stack | parse | internal (§12.2). Elsewhere as `--dump-ast` |
| `--emit` | build, test, stack | build | test: nothing, the test program is an executable; a value that is not `c`, `exe`, `obj` or `lib` is still a usage error |
| `--entry` | stack | stack: a root of its own, by its C name or its CeeSafe name (§15.2) | |
| `--explain-allocations`, `--explain-bounds-checks`, `--explain-closure-calls`, `--explain-frames`, `--explain-overflow-checks` | build, test, stack | build, test (the test program's) | |
| `--exports-header` | build, test, stack | build, test | |
| `--target` | parse, check, build, run, fix, test, stack | check, build, test, run: the manifests' `[target.NAME]` tables that apply are the named system's and no other (ADR 0171); without it, this machine's | NAME is `linux`, `macos`, `windows`, `freebsd`, `ios`, `android` or `uefi`, and anything else is a usage error. C's `long`, `CLong`, is that system's: 32 bits for `windows` (type-system.md §28.3, ADR 0438). It chooses no C compiler: `--cc` and `--cflag` choose it and what it builds for. With `run` or `test`, `ios`, `android` and `uefi` are usage errors: this machine cannot run what it builds for a phone or for UEFI. `uefi` is for `--profile freestanding` only (a usage error with a hosted build, from the command line or the manifest), and makes the target LLP64: C's `long`, `CLong`, is 32 bits (type-system.md §28.3, ADR 0327) |
| `--filter`, `--list`, `--scan-freed`, `--show-output`, `--sweep`, `--sweep-strict`, `--timeout` | test | test | |
| `--format` | test, stack | test, stack: `text` or `json` (§10.2, §15.5) | |
| `--flat-c` | build, test, stack | build, test | |
| `--interp` | run, test | run, test | |
| `--jobs` | build, test, stack | build, with `--split` (without it a usage error); test: the tests run at once, and with `--split` the C files compiled at once | check answers `unknown option`: it is one process |
| `--keep-unused` | build, run, test, stack | build, with `--emit exe`, and test: the link keeps the code nothing uses (ADR 0360) | run: nothing with `--interp`. With `--emit c`, `obj` or `lib`: nothing, the host's link decides |
| `--lto` | build, stack | build, with `--split` and `--emit exe` (otherwise a usage error) | test answers `unknown option` |
| `--kernel`, `--profile`, `--no-float` | parse, check, build, run, fix, test, stack | check, build, fix, test | parse: nothing. run: nothing, the interpreter runs hosted code with floats |
| `--ld` | build, test, stack | build, with `--emit obj` | test: nothing. With `--emit lib` it is a usage error in both |
| `--sign` | build, test, stack | build and test: signs the macOS executable with this identity (ADR 0295; §4.1) | with `--emit c`, `obj` or `lib`, or for another `--target`, a usage error |
| `--lib-main` | build, test, stack | build, with `--emit lib` | test: nothing. Without `--emit lib` it is a usage error in both |
| `--library-diagnostics` | parse, check, build, run, fix, test, stack | check, build, run, fix, test | internal (§12.2). parse: nothing |
| `--limit` | build, stack | stack: exit 1 past it (§15.4); build: checks its stack (§15.4.1); `--limit 0` checks nothing | |
| `--line-directives`, `-g` | build, test, stack | build, test | |
| `--no-bce`, `--no-closure-specialisation`, `--no-constant-tables`, `--no-debug-assertions`, `--no-fill-elision`, `--no-oce`, `--no-placement`, `--no-shared-temporaries`, `--no-temporary-forwarding` | build, run, test, stack | build, run, test | |
| `--out-of-memory=panic`, `--out-of-memory=result` | parse, check, build, run, fix, test, stack | check, build, run, fix, test: the root package's (or the files') setting (§4.1, ADR 0261), over its manifest's | parse: nothing |
| `--offline` | parse, check, build, run, fix, test, stack | all six, in a package | `fetch` and `index-check` have their own |
| `--package`, `--record`, `--whole-program` | check | check | |
| `--polls`, `--no-polls` | build, test, stack | build, test (§4.1, ADR 0190): polls on or off for one build, over the root manifest's `polls` | Both, `--no-polls` with a `--cflag` that defines `CEE_POLLS`, and `--polls` with `--profile freestanding` (or in a freestanding package) are usage errors |
| `--program`, `--split` | build, test, stack | build, test | |
| `-o` | build, test, stack | build | test: nothing, the test program is `out/<name>-tests` |
| `--top` | stack | stack: how many frames and functions the C calls are listed (§15.3) | |
| `--windowed` | build, test, stack | build, with `--emit exe` or `--emit c` in the hosted profile (§4.1) | test: nothing, the test program is a console program. With `--emit obj`, `--emit lib` or `--profile freestanding` it is a usage error in both |

`--help` and `-h`, before any `--`, are every command's (§4.4). The other commands read their own options and
answer any other with a usage error: `fmt` (`--check`, `--stdout`), `doc` (§1), `fetch` (§4.7), `index-check`
(§4.8), `new` and `agents` (§7), `explain` and `publish` (none), `cbind` (§11.1), `audit` (§14).

### 12.2 Internal options

Four options are for the compiler's own tests and tools. `ceesafec --help` does not list them, no test pins what
they print for a user, and they may change or go in any release:

| Option | What it does | Used by |
|---|---|---|
| `--dump-tokens` | with `parse`, prints each file's tokens on standard output | the lexer's development (`docs/p2-frontend.md`) |
| `--dump-stores` | prints what each function stores through what its parameters hold (`type-system.md` §25.7 rule 7), and where a caller takes a loan for it | the borrow checker's development (ADR 0464) |
| `--library-diagnostics` | reports the diagnostics in the embedded libraries' own files too, which are otherwise dropped | the contract suite's `library` step (`testing.md` §1) |
| `--ceesafe-harness <file>` | with `run`, adds the generated test harness and the package's tests, with the harness's entry | `ceesafec test --interp` (§10.3) |

Every other option the compiler accepts is public: the usage text lists it, or `ceesafec test --help` does.

### 12.3 The allocation variables

`CEESAFE_ALLOC_REPORT` and `CEESAFE_FAIL_ALLOC_AT` (ADR 0059) are for the program under test: a built program's
runtime reads them when `main` starts, and under `ceesafec run --interp` the interpreter reads them for the
interpreted program and numbers its attempts as the runtime would (`intermediate-representation.md` §5.1, §5.4).
`ceesafec` is itself a built CeeSafe program, so its own runtime reads them as well. What that means:

- **`CEESAFE_FAIL_ALLOC_AT=k` never fails an allocation `ceesafec` needs**, in any command. Before it reads its
  arguments, `ceesafec` makes allocation attempts of its own whose failure it takes, until its k-th has failed; no
  later attempt of the compiler has that number. Under `run --interp` the interpreted program's k-th attempt then
  fails, as the built program's does. The cost is those k attempts, which is time only for a very large k (about
  2.5 s for 100,000,000 where it was measured). Until 0.42.0 the compiler's own k-th attempt failed and it panicked
  (`unwrapped an Err value at src/main.cee:…`).
- **`CEESAFE_ALLOC_REPORT=1` prints two reports under `run --interp`**: first the interpreted program's, when it
  ends, and then, as the last line, `ceesafec`'s own, whose `attempts` are the compiler's and include the ones
  above. The program's report is the first `ceesafe alloc: attempts=` line of standard error, which is what
  `tools/run_corpus.py --interp --check-leaks` reads. The other commands print the compiler's report alone. The
  compiler cannot turn its own report off: the runtime has read the variable before `main` runs.
- Under `ceesafec test` a test's report and its failing attempt are the harness's (`ceesafe_test_begin`, §10.3),
  which override the variables in the test's process.

## 13. The syntax tree as JSON (ADR 0393)

`ceesafec parse --dump-ast=json [files…]` (also `--dump-ast json`) writes one JSON document, as one line, on
standard output: the syntax tree of each file, with positions and doc comments. It is for tools that read CeeSafe
source, such as code generators. Without files, in a package, it is the root package's files. `--dump-ast` alone (or
`--dump-ast=sexpr`) prints the S-expressions the compiler's own tests compare (`tests/…/parse-pass/*.ast`): that
form is not specified and may change in any release; tools read this one.

```json
{"version":1,"files":[{"file":"src/main.cee","package":"app","role":"source","tree":{"kind":"unit","span":{…},…}}],"diagnostics":[]}
```

- **The document.** `version` is 1. `files` has one object per file, in the order read: `file`, the path as
  diagnostics print it (§5.1); `package`, the package's name, in package mode only; `role`, `"test"` for a file in
  the package's test directories and `"source"` otherwise; `tree`, the file's `unit` node, or `null` if the file has
  a syntax error. `diagnostics` holds every diagnostic, in §5.1's form; the exit status is 1 if there is an error, as
  for `parse`. `--diagnostics-format=json` with it changes nothing.
- **Nodes.** Every node is an object whose first members are `kind`, a string, and `span`; its other members follow
  in the order of the tables below. A member that may be absent is `null` (marked *or null*). Lists are arrays, in
  source order. A `_` among a variant pattern's bindings is a `wildcardPattern` whose `span` is `null`; every other
  node has a span.
- **Positions.** A span is `{"start": P, "end": P}`, `end` exclusive; a position `P` is `{"line": L, "column": C,
  "offset": O}`: a 1-based line, a 1-based column in UTF-16 code units (as diagnostics count them, §5.1), and the
  0-based byte offset in the file (after a byte order mark, if any). `nameSpan` is a declaration's name's span.
- **Doc comments.** `doc` is the `///` comment directly before the declaration (before its attributes, if any), as
  grammar.md §1.2 defines it: each line's text after `///` and the spaces and tabs that follow it, the lines joined by
  `\n`; `null` if there is none. Other comments are not in the tree.
- **Text.** Names, literal values and doc comments are JSON strings. A string, C string, interpolation or character
  literal's `value` is its value, escapes applied (an interpolation's holes are kept as written). An integer's `text`
  is its digits as written, without the suffix, and `value` its value in decimal; a float's `text` is its digits
  without `_` separators. `suffix` is the literal's type suffix (`u8`, `f32`), or `null`.
- **Stability.** Within a version, kinds and members may be added, never removed, renamed or given another type: a
  reader ignores members and kinds it does not know. A change that removes or renames is version 2, and
  `--dump-ast=json1` then writes version 1 for one minor release more. `tools/ast_json_check.py` (in the contract
  suite as `astjson`) checks the output for the corpus's programs against these tables: every node's kind is listed,
  with exactly these members in this order.

### 13.1 The unit and items

| Kind | Members after `kind` and `span` |
|---|---|
| `unit` | `namespace` (string or null), `imports`, `items` |
| `import` | `name` (string, `a.b.c`), `public` (bool) |
| `function` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `async` (bool), `unsafe` (bool), `extern` (bool), `typeParameters`, `regionParameters`, `receiver` (a `receiver` or null), `parameters`, `variadic` (bool), `returnType` (type or null), `clauses` (`requires` and `ensures`), `body` (`block` statement or null), `expressionBody` (expression or null) |
| `requires`, `ensures`, `invariant` | `condition` (expression), `message` (expression or null) |
| `receiver` | `mode` (`"value"`, `"borrow"` or `"borrowMut"`) |
| `parameter` | `name`, `nameSpan`, `type`, `default` (its default value, an expression, or null; ADR 0428) |
| `extern` | `doc`, `attributes`, `visibility`, `abi` (string), `functions`, `items` |
| `struct` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `form` (`"struct"`, `"cStruct"` or `"cUnion"`), `opaque` (bool), `typeParameters`, `regionParameters`, `fields`, `functions`, `constants` (`const` items), `invariants` (`invariant`), `drop` (a `drop` or null) |
| `field` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `type`, `inUnion` (bool) |
| `drop` | `doc`, `attributes`, `body` (`block`) |
| `enum` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `typeParameters`, `regionParameters`, `variants` |
| `variant` | `doc`, `name`, `nameSpan`, `from` (bool, `@from`), `payload` (types) |
| `interface` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `typeParameters`, `regionParameters`, `supertraits` (types), `functions`, `constants`, `associatedTypes` |
| `impl` | `doc`, `attributes`, `visibility`, `interface` (type, or null for `impl S { … }`), `type`, `typeParameters`, `regionParameters`, `functions`, `constants`, `associatedTypes` |
| `associatedType` | `doc`, `name`, `nameSpan`, `bounds` (types), `type` (type or null) |
| `const` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `type` (type or null), `value` (expression or null) |
| `static` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `mutable` (bool), `type` (type or null), `value` (expression or null) |
| `importedEnum` | `doc`, `attributes`, `visibility`, `name`, `nameSpan`, `type` |
| `attribute` | `name`, `parentheses` (bool), `arguments` (expressions) |
| `typeParameter` | `name`, `nameSpan`, `bounds` (types) |
| `constParameter` | `name`, `nameSpan`, `type` |
| `regionParameter` | `name`, `nameSpan`, `bounds` (types: the regions it outlives) |

`visibility` is `"default"`, `"public"`, `"internal"` or `"private"`. `typeParameters` holds `typeParameter` and
`constParameter` nodes.

### 13.2 Statements

| Kind | Members after `kind` and `span` |
|---|---|
| `block` | `statements` |
| `local` | `binding` (`"let"`, `"var"` or `"using"`), `name`, `nameSpan`, `type` (type or null), `value` (expression or null) |
| `letElse` | `pattern`, `value`, `else` (`block`) |
| `defer` | `body` |
| `match` | `scrutinee`, `arms` (`matchArm`s) |
| `matchArm` | `pattern`, `guard` (expression or null), `body` (`block`) |
| `if` | `condition`, `then` (`block`), `else` (`block`, `if` or null) |
| `while` | `condition`, `body` |
| `for` | `variable` (string), `variableSpan`, `from` (the range's start, or the value iterated), `to` (the range's end, or null), `body` |
| `loop` | `body` |
| `break` | |
| `continue` | |
| `return` | `value` (expression or null) |
| `assign` | `target`, `operator` (`"="`, `"+="`, …, `">>="`), `value` |
| `expression` | `expression` |
| `unsafe` | `body` |
| `value` | `value`: a value block's last expression, written without `;` |

### 13.3 Expressions

| Kind | Members after `kind` and `span` |
|---|---|
| `integer` | `text`, `value` (string), `suffix` (string or null) |
| `float` | `text`, `suffix` (string or null) |
| `string`, `cString`, `interpolation`, `char` | `value` (string) |
| `bool` | `value` (bool) |
| `null`, `this`, `error` | |
| `name` | `name`, `typeArguments` (types) |
| `paren` | `expression` |
| `unary` | `operator` (`"-"`, `"!"` or `"~"`), `operand` |
| `binary` | `operator` (`"+"`, `"&&"`, `"??"`, …), `left`, `right` |
| `cast` | `operand`, `type` |
| `call` | `callee`, `arguments` |
| `member` | `target`, `name`, `nameSpan`, `typeArguments` (types) |
| `unsafeExpression` | `expression` |
| `ifExpression` | `condition`, `then`, `else` |
| `matchExpression` | `scrutinee`, `arms` (`valueArm`s) |
| `valueArm` | `pattern`, `guard` (expression or null), `value` |
| `closure` | `move` (bool), `async` (bool), `trailing` (bool), `parameters`, `block` (`block` statement or null), `expression` (or null) |
| `closureParameter` | `name`, `nameSpan`, `type` (type or null) |
| `blockExpression` | `block` (a `block` statement) |
| `borrow` | `mutable` (bool), `operand` |
| `move`, `deref`, `mutArgument`, `try`, `unwrap`, `await` | `operand` |
| `structLiteral` | `name`, `nameSpan`, `typeArguments`, `fields` |
| `fieldInit` | `name`, `nameSpan`, `value` |
| `array` | `elements` |
| `arrayIndexed` | `indexes`, `values` (as many) |
| `arrayRepeat` | `value`, `count` |
| `index` | `target`, `index` |
| `slice` | `target`, `low` (or null), `high` (or null) |
| `is` | `operand`, `pattern` |

### 13.4 Patterns

| Kind | Members after `kind` and `span` |
|---|---|
| `wildcardPattern`, `nullPattern` | |
| `literalPattern` | `value` (expression) |
| `variantPattern` | `path` (string, `E.V`), `parentheses` (bool), `bindings` (patterns) |
| `bindingPattern` | `name`, `nameSpan`, `mutable` (bool) |
| `orPattern` | `alternatives` |
| `rangePattern` | `low`, `high` (expressions), `inclusive` (bool) |
| `atPattern` | `name`, `nameSpan`, `pattern` |
| `slicePattern` | `items` |
| `restPattern` | `name`, `nameSpan` (or null) |
| `structPattern` | `path`, `fields`, `rest` (bool) |
| `fieldPattern` | `name`, `nameSpan`, `mutable` (bool), `pattern` (or null for the shorthand) |

### 13.5 Types

| Kind | Members after `kind` and `span` |
|---|---|
| `namedType` | `name` (string, `a.b.C`), `arguments` (types; region arguments are `namedType`s too) |
| `missingType` | |
| `functionType` | `attributes`, `async` (bool: `async fn(…)`, ADR 0375), `parameters` (types), `result` (type or null) |
| `functionPointerType` | `abi` (string), `attributes`, `parameters`, `result` (type or null) |
| `pointerType` | `mutable` (bool), `pointee` |
| `referenceType` | `mutable` (bool), `sources` (strings, or null when none are written), `pointee` |
| `dynType` | `interface`, `mutable` (bool), `marker` (`"Send"`, `"Share"` or null) |
| `optionalType` | `inner` |
| `arrayType` | `element`, `length` (expression) |
| `constantType` | `value` (expression): a const argument written as a value |

## 14. Trusted code: `ceesafec audit` (ADR 0434)

```text
ceesafec audit [--offline] [--list | --format text|json] [file.cee...]
ceesafec audit [--offline] --write FILE
ceesafec audit [--offline] --check FILE
```

`audit` lists what the checker takes on trust in a package and in every package of its lock that a build links: the
additions they make to `threat-model.md` §3. It counts and lists, and judges nothing. It is not a search for known
vulnerabilities. No other command prints any of it.

Packages are resolved as `check` resolves them (§4.4), without the root's test dependencies: a locked commit that is
missing is fetched, unless `--offline`. Nothing is type-checked, so a package with errors in its types can be audited.
With file arguments (or directories, as `fmt` takes them) those files are one package without a manifest.

### 14.1 What is listed

The root package, then the packages in the lock's order. Each has a heading with its name, its version and its source
(`this package`; a git repository or a registry's index, with the directory and the commit; or a path, `no hash`:
§4.3), and a line for each of these it has:

| Line | What it counts |
|---|---|
| `trusted = true` | the package's `@threadSafe` types (ADR 0025). `not trusted` if it has such types without the field, which `check` rejects (N0290) |
| `@neverPanics(trusted)` | the functions, methods and `drop` blocks that claim not to panic, which nothing checks (type-system.md §32.6) |
| `@recursionDepth` | the functions and methods that state how deep their recursion goes, which nothing checks (type-system.md §32.7, ADR 0458) |
| `unsafe` | `unsafe { }` blocks, as statements and as expressions, a nested one too; and `unsafe fn`, methods and interface methods among them |
| `C declarations` | the functions its `extern "C"` blocks declare, the blocks, how many functions state `@effects`, how many `@neverPanics` (if any does), and the statics. Both on a C function are claims nothing checks; one without the first is taken to have `sleep` and `alloc` (type-system.md §32.1), and one without the second to panic (§32.6) |
| `C headers` | the names its `@header`s give |
| `C files` | the files the manifest's `c` names, which are compiled into the program |
| `links`, `lib-dirs`, `include-dirs`, `frameworks` | as the manifest writes them, of `[package]` and of every `[target.OS]` table, whichever system `ceesafec` runs on |

A package with none has the line `no trusted code of its own`. A last line names `ceesafec`, whose libraries and
runtime every program trusts (`threat-model.md` §3.1).

- The counts are of the text: a generic function counts once, and code that no program calls counts.
- Test directories are left out, and the root's `[test-dependencies]`: a build links neither.
- A directory's `$NAME` is printed as written and never looked up, so an unset one is no error here (§4.1), and the
  report is the same on every machine.
- `--list` adds the C files' paths and each place, by the path a `Location` gives (§4.4.2) and its line: what it is,
  and for `unsafe` the first line of the `Safety:` text of the function or `drop` block it is in, if it has one, and
  for a claim the first line of its `Never panics:` text (N0283 requires both), or of its `Recursion depth:` text
  (N0379).

**What it does not see:** what a C file includes, what is in a linked library, the flags of one build (`--cflag`,
`--ld`), and whether a `Safety:` or `Never panics:` text, an `@effects` or a C function's `@neverPanics` is true.

### 14.2 The committed file

`--write FILE` writes the report as a file for the package to commit (`ceesafe.audit`, by convention). `--check FILE`
exits 1 when the file is not what `--write` would write now, and prints the lines that differ under their package's
heading, `-` for the file's and `+` for today's. A dependency's update that adds an `unsafe` block or a C file is then
a reviewed edit of that file.

- It has no versions, no commits and no line for `ceesafec`, so that it changes only when trusted code does. It has the
  C files' paths, since one file in place of another leaves the number as it was. CRLF line ends are read as LF.
- **Equal counts are not equal code.** An update that rewrites the inside of an `unsafe` block or of a C file passes. A
  check that fails says there is something new to read; one that passes does not say there is nothing.

### 14.3 `--format json`

One object: `version` (1), `ceesafec` (as `--version` prints it) and `packages`, in §14.1's order. Members may be added
within a version; one is removed or changed only in a new version. A package has:

| Member | Value |
|---|---|
| `name`, `version` | strings, or null (`name` for files given alone) |
| `source` | null for the root; else `kind` (`"path"`, `"git"` or `"registry"`), `location` (the path, repository or index), and `directory`, `commit` and `hash`, each a string or null |
| `files` | the number of `.cee` files read |
| `trusted` | bool |
| `threadSafeTypes`, `unsafeBlocks`, `unsafeFunctions`, `externBlocks`, `cFunctions`, `cFunctionsWithEffects`, `cStatics`, `neverPanicsClaims`, `cFunctionsWithNeverPanics` | numbers |
| `headers`, `cFiles` | strings |
| `manifest` | objects with `table` (`"target.macos"`, or null for `[package]`), `field` and `values` |
| `sites` | objects with `kind` (`"unsafeBlock"`, `"unsafeFunction"`, `"cFunction"`, `"cStatic"`, `"threadSafe"` or `"neverPanics"`, a claim), `file`, `line` (from 1) and `name` (for a block, its function's, or `drop`; or null). `unsafe` ones have `safety`, the whole text after `Safety:` (or null); `neverPanics` has `reason`, the text after `Never panics:`. `cFunction` has `effects` and `neverPanics`, whether it states them |

### 14.4 Exit statuses

0; 1 for diagnostics (a manifest or lock that does not resolve, a file that does not parse), when no report is printed,
and for a `--check` that differs; 2 for a usage error and for a file that cannot be read or written, as in §4.4.
`--write` and `--check` exclude each other, `--list` and `--format json`. `--diagnostics-format=json` is for the
diagnostics (§5.1). `tools/audit_check.py`, in the contract suite, holds the command to this section.

## 15. Frame sizes and the deepest call path: `ceesafec stack` (ADR 0455)

```text
ceesafec stack [build's options] [--top N] [--entry FUNCTION]... [--limit BYTES] [--format text|json] [file.cee...]
```

`stack` builds the package, or the files given, as `build` builds them (§8), with the same options, so the report is
of the build that would run. It prints the largest frames and each root's deepest call path, then removes what it
built. It writes no program. With `--emit obj` or `lib` nothing is linked: a kernel module or a library is measured
from its `--entry` functions (§15.2). `--emit c` is a usage error, and so is a `cl` compiler, which gives no frame
sizes: `stack: cl gives no frame sizes; use clang or gcc (--cc)`.

### 15.1 What is measured

- **Sizes** are the C compiler's: each C file is compiled apart with `-c` and `-fstack-usage`, as `--split` compiles
  its units (without `--split`, the files are the ones a build compiles in one command), and each `.su` line gives
  a function's frame in bytes. A function with no line was inlined into every caller or removed: it costs 0, and
  what it calls is counted from its callers. A function inlined into some callers and kept for others is counted
  again on those paths. gcc's pieces of a function (`.part`, `.cold`) add to it; its specialised copies
  (`.constprop`, `.isra`) count as the function, the larger frame taken.
- **Calls** are read from the C after the C compiler's preprocessor (`-E -P -C`, with the build's flags), so a branch
  of `#if` that the target does not compile is not read. A direct call is an edge to the function it names. In a
  `stack` build the backend writes a comment at each indirect call, `/*cee:dyn …*/`, `/*cee:fn …*/` or
  `/*cee:closure …*/`, and before each function whose address it takes as a value, `/*cee:addr …*/`. The
  comments change no code the C compiler makes. A call through `dyn I` reaches every entry for that method in a
  table of `I`; a call of a function or closure value reaches every function whose address is taken with that C
  type. That can be more than the program does, which only makes a path deeper.
- **Open ends.** A call of a name the program's C does not define, other than a C keyword or a function-like macro
  the C defines, is counted 0: a C library's function, or a call through a C pointer. A frame the C compiler gives
  as `dynamic` is marked. ceesafec emits no variable-length arrays and no `alloca`, so such a frame comes from C.
  Past an open end or a `dynamic` frame, a path's size is no bound.
- **Recursion.** Functions that call one another are one recursion: its depth is not known, a path through it counts
  each of its functions once, and the report says that the path reaches recursion. The calls are the C's as ceesafec
  wrote it, so a call the C compiler turns into a loop is still one.
- **A stated depth** (`@recursionDepth(N)`, type-system.md §32.7; ADR 0458). A recursion is bounded when every cycle
  of it goes through a function that states a depth, each instance of a generic one on its own. With S the sum of
  those functions' depths and W the sum of the recursion's frames (one round), the path counts S × W for a recursion
  of one function and (S + 1) × W for one of several: before the first stated frame, and between two of them, the
  path is a simple path through the others. Otherwise it counts one round, as above.
  - A recursion that states a depth that a cycle avoids stays unbounded, with `note: a recursion states a depth, but
    the cycle <f> -> <g> -> <f> goes through no function with @recursionDepth, so its depth is not known`.
  - A function that states a depth and is in no recursion: `warning: '<f>' states @recursionDepth, but it is in no
    recursion: no call in the C reaches it again`.

A path's size is an upper bound for that C compiler and those flags, except past an open end or a `dynamic` frame:
tail calls and frames that a link-time optimiser merges only make the real stack smaller. With `--lto`, the sizes are
those of the compile, before the link inlines across files, and so too can only be larger than the program's.

### 15.2 Roots and their stacks

- `main`, the C `main` that starts the program, on the main thread's stack: 8 MiB on a hosted system (the usual limit
  of Linux, macOS, FreeBSD and Android, and what a Windows program is linked with, §8.3). With `--kernel cosmoos` it
  is 16 KiB (`profiles.md` §1); in another freestanding build it is not known.
- Each `--entry FUNCTION`, named by its C name or its CeeSafe name (`ErpApp.close`), on the main thread's stack.
- Each `@export` function, by the symbol C calls it by: the roots of an object or a library, a kernel module's
  among them. It runs on the kernel profile's 16 KiB with `--kernel cosmoos`, on a CeeSafe thread's stack on a
  hosted system (it may be called from any thread), and on a stack not known in another freestanding build.
- Each function whose address the C uses other than to call it and that no other root reaches: a thread's entry, a
  callback, a task's poll. It runs on a stack the C chose: it is measured against a CeeSafe thread's, at least
  512 KiB (`c-backend.md` §4.3).

The report counts only the functions the roots reach. The runtime's functions that the program does not use, which
the link leaves out (§8.3), are not reported.

### 15.3 The report

```text
ceesafec stack: <program> (<C compiler>), <n> functions it can reach, <m> with a frame

largest frames
    <bytes>  <CeeSafe name, or C name>        <file:line>

deepest path from main: <bytes> bytes (an upper bound), of a stack of 8 MiB
    <bytes>  <function>                       <file:line>    calls at <file:line>
    …

functions the C calls (a thread's entry, a callback, a task's poll), on a stack of at least 512 KiB: deepest paths
    <bytes>  <function>                       <file:line>

open ends: <n> calls of <m> functions outside the program's C (…), counted 0: <names>; <k> indirect calls that reach no
function the C takes; <d> frames the C compiler gave as dynamic
```

- `--top N` (10 by default) is how many of the largest frames, and of the functions the C calls, are listed.
- A function ceesafec wrote is shown by its CeeSafe name (`Type.method`) and the line of its name; a piece of an async
  function as that function, `(async, ceeAR)`; a closure as `a closure in` its function; anything else by its C name
  and its `.su` line's place, relative to the build's directory.
- In a path, a step that calls the next says where: `calls at src/app.cee:840`, the CeeSafe line of the statement that
  makes the call. In a `stack` build the backend writes `/*cee:at <file:line>*/` on the first C line of each
  statement whose line differs from the last one written, and the report keeps the first place of each call from one
  function to another. A step has no place when its call is not in its own C: when the C compiler inlined the
  function that makes it, or when it is in the runtime's C (`main.c`'s `main` calling the program's `main`).
- A path whose recursions are all bounded says `(an upper bound, with each recursion at its stated depth)`, and a
  bounded recursion's rows `(recursion, at most S)`. One that reaches a recursion without a bound says `(an upper
  bound, for one round of each recursion)`, and its rows `(recursion)`.
- In a path, a recursion of more than four functions shows the one the path enters and its three largest frames, then
  one line for the rest: `… and N more functions of this recursion`.
- A path deeper than its root's stack is a warning after the report: `warning: the deepest path from <f> takes <n>
  bytes, more than its stack of <s> (an upper bound: see the path)`.

### 15.4 `--limit`

`--limit BYTES` makes a root whose deepest path takes more than BYTES, or reaches a recursion with no bound
(§15.1's stated depth), an error, printed after
the report: `error: the deepest path from <f> takes <n> bytes, past --limit <BYTES> bytes`, or `… reaches recursion,
whose depth is not known, past --limit <BYTES> bytes`. The exit status is then 1. `--limit 0` checks nothing.

With `--kernel cosmoos` the limit is 16 KiB unless `--limit` is given (`… past the kernel's stack of 16,384 bytes`).
Under that default a recursion with no bound is a warning, not an error: `warning: the deepest path from <f> reaches
recursion, whose depth is not known: its <n> bytes count one round of it: state its depth with @recursionDepth
(type-system.md §32.7)`. A kernel's recursions are mostly ones its data bounds, a page table's levels or an index's
depth, and the report cannot know the bound unless it is stated (ADR 0455 §8, ADR 0458). A path past 16 KiB,
counting one round of each recursion without a bound and each stated one at its depth, is an error either way.

### 15.4.1 `build` checks its stack

`ceesafec build` makes the same check, without the report, when it compiles C (`--emit exe`, `obj` or `lib`) and has
`--kernel cosmoos`, or has `--limit BYTES`. Its C files are compiled apart with `-fstack-usage`, which changes no
code, and the check runs after they compile. When a root is past the limit the build prints §15.4's errors, then
`note: \`ceesafec stack\` with the same options prints each path; --limit 0 turns the check off`, removes what it
built, so that a later make does not take it for up to date, and exits with status 1. Otherwise it prints nothing of
the check. Warnings are `stack`'s only.

- `--emit c` compiles no C, so it has no frame sizes: the kernel profile's check does not run, and a `--limit` given
  with it is a usage error (`--limit measures compiled C: --emit c compiles none`). A kernel that compiles the C
  itself checks it with `ceesafec stack` and the flags it compiles with.
- With `cl`, which gives no frame sizes, the build warns that its stack is not checked.
- A hosted build without `--limit` is not checked, and is built as before.
- `test` does not check.

### 15.5 `--format json`

One document: `version` (2; 1 before ADR 0458), `ceesafec` (its banner), `program`; `frames`, the frames the roots reach, largest first,
each `{"c", "name", "place", "bytes", "dynamic"}`; `roots`, each `{"kind": "main" | "entry" | "c", "function", "stack"
(bytes, or null when not known), "bytes", "recursive", "bounded", "path"}` (`bounded`: the path reaches no
recursion without a bound, so `bytes` is a bound) (`"export"` for an `@export` function), the path's steps being frames with `"recursion"` and `"callsAt"` (the
place of the call to the next step, or null);
`openEnds`, `{"outside": [{"name", "calls"}], "untargetedCalls", "dynamicFrames"}`; and `cycles`, each recursion the
roots reach as `{"functions", "depth"}`: its functions' C names, and S when it is bounded, else null. A warning or error of §15.3 and §15.4 goes to standard error.

### 15.6 Exit statuses

0 for a report; 1 when a root is past `--limit`, when the build fails, or when the C compiler writes no `.su` file; 2
for a usage error, among them an `--entry` that names no function of the program's C.

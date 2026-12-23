# Packages

A package is a directory with a `ceesafe.toml`: a program or a library, its sources, and the packages it depends on.
Dependencies come from local paths or git repositories, pinned to exact commits in `ceesafe.lock`. The full rules are in
[Tooling §4](../spec/tooling.md#_4-packages-t6-adr-0013) and [ADR 0013](../spec/decisions/0013-m10-modules-and-packages.md).

## The manifest

```toml
[package]
name = "app"                 # an identifier: what other packages call this one
version = "0.1.0"
kind = "executable"          # "executable", "library", or "object" (one .o for a kernel's build)
profile = "hosted"           # or "freestanding"
float = true                 # false is --no-float
windowed = true              # a program with a window: on Windows no console window opens for it (--windowed)
sources = ["src"]            # the default
c = ["src/shim.c"]           # C files built with an executable
ceesafec = ">=0.20.0"        # the compiler this package needs: an older one stops here, naming both versions

[dependencies]
geometry = { path = "../geometry" }
lz4 = { git = "https://example.org/lz4-cee.git", tag = "v1.2.0" }      # or rev = "<commit>", or branch = "main"
widgets = { git = "https://example.org/ui.git", tag = "v0.3.0", dir = "widgets" }   # a package in a directory
```

Only `name` is required. `ceesafec` takes a version requirement like a dependency's (`>=0.20.0, <0.21.0`); a compiler
older than the field reports it as unknown, at the same line. A dependency's key must be the name its own manifest gives it, and a dependency must be a
library.

A repository may hold several packages, each in its own directory: `dir` names it, relative to the repository's top
and inside it. A path dependency between two packages of one repository (`{ path = "../layout" }` in `widgets`)
means the same commit's directory, so an application that names both by `git` and `dir` at one tag gets one of
each, and the lock records each package's `dir` ([ADR 0152](../spec/decisions/0152-git-subdirectories.md)).

## C libraries

A package that wraps a C library names it, and every program that depends on the package links it:

```toml
[package]
name = "tls"
kind = "library"
c = ["c/shim.c"]
links = ["ssl", "crypto"]                # -lssl -lcrypto (ssl.lib crypto.lib with cl)
lib-dirs = ["$OPENSSL_DIR/lib"]          # an environment variable, or a literal path
include-dirs = ["$OPENSSL_DIR/include"]  # for this package's own C files and its @header files

[target.windows]                         # added on Windows; also [target.macos], [target.linux], [target.freebsd]
links = ["libssl", "libcrypto"]

[target.macos]                           # and [target.ios]: Apple's frameworks, -framework IOKit
frameworks = ["IOKit", "CoreFoundation"]
entitlements = "app.entitlements"        # macOS only: the executable is signed with them (ADR 0295)
```

`frameworks` exists only in `[target.macos]` and `[target.ios]`, since only Apple's linkers have frameworks
([ADR 0184](../spec/decisions/0184-apple-frameworks.md)). `entitlements` names a property list the macOS
executable is signed with when `build` or `test` links it, as a program that uses Hypervisor.framework needs
(`com.apple.security.hypervisor`). It is signed ad hoc unless `--sign "Developer ID Application: …"` (or
`$CEESAFE_SIGN_IDENTITY`) names a certificate, which also turns on the hardened runtime that notarization needs. Only
the package being built is signed, so a library's `entitlements` has no effect: put them in the program's manifest
([ADR 0295](../spec/decisions/0295-signing-macos-executables.md)). Nothing runs to find the library: no pkg-config, no scripts. A directory is literal, or starts with an environment
variable, which must be set. The include directories are where the package's C files find their headers, and where
the program's generated C finds the headers the package names with `@header`. `ceesafec build --emit c` writes the link line to `ceesafe_link.txt`, for building by hand.

## Embedded files

`embed("path")` and `embedText("path")` ([Basics](basics.md#embedded-files)) read files inside the package's directory.
To embed what a build generates elsewhere, list the directory:

```toml
[embed]
roots = ["../build/codegen"]             # relative to the package; no absolute paths or environment variables
```

A root may be outside the package in your own package and in a path dependency you reach through path dependencies
alone. A git or registry dependency, and every package reached through one, embeds only from that checkout, whatever
its roots say: a symbolic link it holds, or a path dependency it names, that leads outside is refused (N0362). So is
any package in the package cache, even when you open its files in the editor or run `check` there. A missing file and
one outside get the same message, which names the path only as you wrote it.

## Using a dependency

All files of one package share one scope. Another package's items are reached through its name, and only its
`public` items are visible:

<!-- ceesafe: skip -->
```ceesafe
// geometry/src/lib.cee
public struct Point {
    public x: i64;
    public y: i64;

    public fn create(x: i64, y: i64) -> Point => Point { x: x, y: y };
    public fn norm(this) -> i64 => this.x * this.x + this.y * this.y;
}

public fn origin() -> Point => Point.create(0, 0);

fn helper() -> i64 => 1;          // internal: only geometry can call it
```

<!-- ceesafe: skip -->
```ceesafe
// app/src/main.cee
import geometry.Point;            // one item; `import geometry;` brings all its public items

fn main() {
    let p = Point.create(3, 4);   // imported
    let q = geometry.origin();    // qualified
    Console.writeLine(p.norm() + q.norm());
}
```

- `geometry.X` names a dependency's public item, in types, expressions and patterns.
- `import geometry.X;` brings one item into the file's scope, and `import geometry;` all its public items. Imports
  apply to their file only. A name two imports provide is an error where it is used.
- Within a package, the name of a dependency is reserved: nothing else in the package may be called `geometry`.
- A public function may not expose a type its users cannot see (a public function returning an internal struct).
- There are three levels. `public` is visible to other packages. `internal`, which is what an item is when it says
  nothing, is visible in every file of its package and nowhere else. `private` is visible only in the file that
  declares it: a `private fn`, struct, enum, interface, constant or static, a `private` method or associated
  constant, and a `private` field. Using one from another file is an error (N0296) that names the file it belongs
  to. A value of a private type may travel to other files, which only cannot write its name.
- Each file's private items have a scope of their own. Two files written apart may each have a `private fn
  helper` (or a private struct `Row`, a private constant, …), and each file means its own; in the generated C their
  names carry their file. A private item may even have the name of an item of another file, or of lib/core, and
  hides it in its own file only. In one file, two items of one name are still an error (N0201). So helpers a file
  keeps to itself can have short names:

  <!-- ceesafe: skip -->
  ```ceesafe
  // printf.cee
  private fn appendInteger(out: borrow mut Vector<u8>, n: i64) { … }

  // datetime.cee: another function, written apart from printf.cee's
  private fn appendInteger(out: borrow mut Vector<u8>, n: i64) { … }
  ```
- Two packages may declare the same name: in the generated C, a dependency's items carry its package's name.

## Re-exports

A package can hand on its dependencies' items as its own public names, so that its users depend on it alone. A
`public import` imports as `import` does and also re-exports what it imports:

<!-- ceesafe: skip -->
```ceesafe
// frame/src/prelude.cee: frame depends on server, http and json
public import server;             // every public item of server, as frame.X
public import http;               // and of http
public import server.Reply;       // one item; settles `Reply`, which http has too
public import json.Value;

public fn version() -> u32 => 3;
```

<!-- ceesafe: skip -->
```ceesafe
// app/src/main.cee: app depends on frame only
import frame;

fn main() {
    let reply = Reply.text("hello");    // server's Reply, through frame
    let v: frame.Value = frame.Value.Number(2);
    Console.writeLine(version());
}
```

- A re-exported name is the item itself, not a copy: `frame.Reply` and `server.Reply` are one type, so a package
  that reaches it both ways may use either name.
- A package's own public items come first, then the items it re-exports by name, then what its whole re-exports
  provide. Re-exports of re-exports are followed to the package that declares the item.
- A name that two re-exports give different meanings, or a by-name re-export of a name the package declares itself,
  is error N0415 in the re-exporting package. Settle it with a by-name `public import` of the one you mean.
- Only public items are re-exported; `public import geometry.Hidden;` of an internal item is N0312.
- In a file, an import of a name itself (`import server.Reply;`) settles that name against whole imports that also
  provide it.

## Working on a dependency

A package reaches each library through one source: a path, a git commit, or a registry version. When an
application is developed beside a library it uses, it names the library by path, and a published library it also
uses names the same one by git: two sources, error N0326. The application's `[patch]` chooses one for the whole
build:

```toml
[dependencies]
ceeui = { path = "../CeeUI/ceeui" }
reporting = { git = "https://example.org/reporting.git", rev = "4805743" }   # it names ceeui by git

[patch]
ceeui = { path = "../CeeUI/ceeui" }    # every package of the build takes this one
```

- A patch is a path or git source, written as a dependency is; a path is relative to the application's directory.
- Only the package being built applies its `[patch]`: a library's patches are for its own development and do not
  reach its users, unless a user asks for them (below).
- `ceesafec fetch` records the patched source in `ceesafe.lock`. A patch that names no package of the build is an
  error (N0321): usually a misspelt name.

A library whose own build needs a `[patch]` (one of its dependencies names a package by a path that only works
beside its authors' checkout, say) would make every user copy it. Instead, a user takes the library's patches with
`patches = true` on the dependency:

```toml
[dependencies]
laravel = { git = "https://example.org/laravel.git", rev = "9c41d07", patches = true }
```

- The library's `[patch]` then applies to the whole build, as if the application had written it, and so do the
  patches the library itself takes with `patches = true`. When the library moves to another source for a patched
  package, so does the application, at its next `ceesafec fetch`.
- The application's own `[patch]` of the same name wins. Two taken patches that give one name two sources are an
  error (N0321) until the application patches that name itself.
- A taken patch's path is relative to the library's directory; a taken patch that names no package of the build is
  not an error.

## Dependencies for the tests only

A package whose tests need another package, an independent implementation to compare with or a test fixture, lists
it under `[test-dependencies]`. The tests use it, and the program never contains it:

```toml
[dependencies]
ceetls_pkey = { git = "https://github.com/CeeSafe/ceetls.git", rev = "f57159e", dir = "pkey" }

[test-dependencies]
pkey = { git = "https://github.com/CeeSafe/CeeSafeLibs.git", rev = "34b0a54", dir = "pkey" }   # OpenSSL, to compare
```

- `check`, `fix` and `test` include the test dependencies; `build` and `run` leave them out. Their C files and
  `links` never reach the program.
- Only files in the test directories (`tests/` by default) may import one. An import from `src/` is error N0409:
  move that test into `tests/`, where it still sees the package's private items.
- `ceesafec fetch` records them in `ceesafe.lock` with the other dependencies.
- Only the package being built reads its `[test-dependencies]`. A library's test dependencies never reach the
  packages that use it.

## The lock file

```sh
ceesafec fetch          # resolves dependencies and writes ceesafe.lock
ceesafec build          # uses ceesafe.lock; fails if it does not match ceesafe.toml
```

`ceesafe.lock` records every dependency, direct and indirect: where it comes from, and for a git dependency the exact
commit and a SHA-256 of its files. Commit it with `ceesafe.toml`, so that every build of the package uses the same code.

- A `tag` or `branch` is resolved to a commit by `ceesafec fetch` and stays that commit until the next fetch, even if the
  branch moves.
- Every build checks each git dependency's files against the lock's hashes, so a checkout changed behind your back is
  an error. `hash` is of its manifest and sources, `files` of every file, C headers and libraries included. A lock
  written before ceesafec had `files` still works; the next `ceesafec fetch` adds it.
- Git repositories and checkouts are cached in `~/.ceesafe` (or `$CEESAFE_HOME`). `--offline` builds never touch the network.
- Nothing runs during a fetch or a build except `git` and the C compiler: packages have no build scripts.
- Two path or git dependencies that need the same package must agree on its source and commit.

## The registry

A dependency can also be a version requirement, looked up in the package index:

```toml
[dependencies]
shapes = "2.1"                # any 2.x from 2.1.0 on
geometry = "=1.4.0"           # exactly
json = { version = "0.9", index = "https://example.org/my-index.git" }
```

`ceesafec fetch` chooses the newest version of each package that satisfies every requirement on it, and records its
commit and hashes in `ceesafe.lock`, so builds stay pinned until the next fetch. A version already locked is kept while it
still fits; `ceesafec fetch --update` (or `--update shapes`) chooses afresh. When no choice works, the error says which
requirements clash and where each came from.

To publish a library, give its manifest a `version`, commit and push it, and run `ceesafec publish`. It checks the package
and prints the entry to add to the index by pull request.

## Building

```sh
ceesafec check          # the package and its dependencies, checked together
ceesafec build          # out/<name>
ceesafec run --interp
ceesafec fmt            # the package's own sources
ceesafec doc -o api.md  # its public items
```

A build compiles the package and all its dependencies together into one C program, so generic code from a dependency
is specialised for its users and checked like the rest.

## Files without a package

Everything also works on files: `ceesafec build a.cee b.cee -o tool`. Files given together are one package with no
dependencies.

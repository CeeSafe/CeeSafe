# ADR 0455 — A report of frame sizes and the deepest call path: `ceesafec stack`

- Status: **Accepted**, 2026-12-27, by the owner: "Yes, I accept ADR 0455 with those answers", to the proposal and
  the recommended answer to each question of §7. It was written at the owner's "Go ahead" to the recommendation that
  followed the assurance roadmap's review, "an ADR for a report of real frame sizes and the deepest call path",
  before anything was built.
- It was first offered on 2026-12-26 with ADR 0450, at MurshiSoft's request, relayed by the session "CeeUI SwiftUI
  compatibility upgrade plan" (its G7). It also delivers what `profiles.md` §1 and §3.3 promise the `cosmoos-kernel`
  profile and never built: "`-fstack-usage` output parsed by `ceesafec`", "call-graph depth check against 16 KiB".
- Numbers in §1 come from ADR 0450, ADR 0452 and ADR 0454, which measured with Apple clang 21 `-O2 -fstack-usage` on
  macOS arm64. Nothing new was measured for this proposal.

## 1. Context

Three ADRs this week made frames smaller: ADR 0450 (shared temporaries), ADR 0452 (of several types) and ADR 0454
(small ones join a large one's, with its 64-mention cap). Each one was found and checked the same way, by hand:
- build the C with `--emit c`;
- compile it again with `-fstack-usage`;
- sort the `.su` files by size;
- map the C names (`ceeM_S13VectorEditing1S11TrialScreen_remove`) back to CeeSafe;
- then guess which calls lead where.

The questions people asked were always the same two: which functions have the largest frames, and how deep can the
stack get from `main`.

What that found, and what a tool would have found at once:
- **One frame.** CeeUI's users panel had a frame of 19,408 bytes, which had been 2,480 (ADR 0450 §1).
- **A frame that grew.** MurshiSoft's `ErpApp_close` grew from 86,784 to 113,248 bytes with ADR 0454 as first built.
  The cause was clang's capture tracking giving up after 100 uses, which nothing in NIR shows (ADR 0454 §9). Only
  the C compiler's own numbers showed it.
- **A path.** After ADR 0454, `close` takes 60,640 bytes. The deepest close still calls `VectorEditing<T>.remove`,
  which takes 112,192 bytes for the largest screen, twice the screen (ADR 0454 §9.4). Only a path shows that the
  real cost is the two frames together.

The stack is a limit a program can hit:
- A thread's stack is at least 512 KiB on every host (`c-backend.md` §4.3, ADR 0436). macOS gives exactly that.
- `threat-model.md` §2.1 says a checked build does not guarantee "that the stack suffices": an overflow is stopped by
  the guard page, not by a check.
- A kernel has 16 KiB, shared with interrupts (`profiles.md` §1).

A report makes that limit something to read before the program runs into it.

## 2. Decision

### 2.1 The command

`ceesafec stack [files] [build's options]` builds the package as `build` would and prints a report. Then it removes
what it built.

- **Options.** It takes the options that decide the C and how it is compiled: `--target`, `--profile`, `--cc`,
  `--cflag`, `-g`, `--split`, `--lto`, the manifest's settings. So the report describes the build that
  will run.
- **How it compiles.** Each C file is compiled with `-c` and `-fstack-usage`, as `--split` does, into the build
  directory. That way each `.su` file is where `ceesafec` reads it.
- **Its own options:**
  - `--top N`: how many of the largest frames to list (10 by default).
  - `--entry NAME`: a root of its own (§2.4).
  - `--limit BYTES`: an error past a stack size (§2.5).
  - `--format json`: the report as one JSON document (§2.6).
- **The MCP server** gets it as a tool, `ceesafe_stack`, beside `ceesafe_audit`.

The sizes are the C compiler's, never ceesafec's estimate (§4, alternative 3):
- clang and gcc write `-fstack-usage`'s `<file>.su`, one line per emitted function: its name, its frame in bytes, and
  `static`, `dynamic` or `dynamic,bounded`.
- `cl` has no such output. With it, the command stops with: `ceesafec stack: cl gives no frame sizes; use clang or
  gcc (--cc)`. clang-cl is §7's question 4.

### 2.2 The call graph

The calls come from ceesafec. Neither clang nor Apple's toolchain writes a call graph (`-fcallgraph-info` is gcc's
only). ceesafec knows every call it emitted, because it generated the C. It also has each C name's CeeSafe name and
place, since it made the name (`c-backend.md` §2.1).

- **Direct calls**, including generic instances and methods, are edges.
- **Indirect calls** are given every function they can reach:
  - a call through `dyn I` reaches every impl of that method in the program;
  - a call of a function value reaches every function of that type whose address is taken, closures included.

  Safe code cannot cast a function value to another type, so this is complete for CeeSafe code. It may be more than
  the program does, which can only make a path deeper than it is.
- **Async.**
  - A task's frame lives in its task frame, on the heap or a per-task stack (ADR 0056), so it is not counted.
  - A poll function's C frame is on the thread's stack, so it is counted.
  - The executor's call of a task's poll is indirect: it reaches the polls of the tasks the program spawns.
- **Calls into C**, whether the runtime's C, libc or a package's `c` files, are open ends:
  - A function whose `.su` line exists (the runtime's, a package's C) counts its own frame. What it calls is not
    known.
  - One with no line (libc) counts 0.
  - Both are listed (§2.3), so the reader sees where the bound stops being one.

### 2.3 What is counted and printed

**Inlining** is what makes a C compiler's sizes differ from a function-by-function sum. It is handled from what the
`.su` files say:
- **A function with no line** was inlined everywhere or removed. Its locals are already in its callers' frames, so
  it costs 0, and its callees become its callers' callees.
- **A function with a line that was also inlined into some callers** is counted again on those paths. This is an
  overestimate.

So a path's size is an upper bound for the program as compiled, except past an open end or a `dynamic` frame. Tail
calls and frames that LTO merges only make the real stack smaller. With `--lto`, the `.su` lines are from the compile
before the link inlines across files, so they too can only overestimate.

**Recursion.** A cycle in the graph is recursion, and its depth is not known:
- the report names the cycle, with the place of each call;
- it gives the size of one round;
- it marks the path "unbounded".

The report:

```text
ceesafec stack: ErpApp (clang 21.0.0, -O2, arm64-apple-macos), 4,812 functions

largest frames
   113,248  ErpApp.close                        src/app.cee:812
   112,192  VectorEditing<VoucherScreen>.remove  lib/std/vector_editing.cee:144
       …

deepest path from main: 236,104 bytes (an upper bound), of a stack of 8 MiB
     2,480  main                                src/main.cee:3
   113,248  ErpApp.close                        src/app.cee:812       calls at src/app.cee:840
   112,192  VectorEditing<VoucherScreen>.remove  lib/std/vector_editing.cee:144
       …

open ends: 14 calls into C (6 counted with their own frame, 8 counted 0); no recursion
```

The figures above are illustrative. They are made from §1's numbers and are not a measurement.

- Each row names the CeeSafe function, generic arguments included, and its place.
- A frame that clang gave as `dynamic` is marked. ceesafec emits no variable-length arrays and no `alloca`, so it
  comes only from C.
- Both lists are ordered by size, then by name, so the output does not depend on the order of the C files.

### 2.4 Roots

Each thread starts with a stack of its own, so each root's deepest path is printed against that root's stack.

**What is a root:**
- `main`.
- Each function given to `Thread.spawn` or its kin.
- The executor's worker loops (`Async.runWorkers`, `Async.blocking`).
- A window's or a callback's entry, which the system calls on a thread it owns.
- `--entry NAME` adds one: a library's exported function, or a kernel module's entry.

**What each root's stack is:**
- The main thread's is the system's: `getrlimit(RLIMIT_STACK)` on the build's host when it is the target, and the
  target's documented default otherwise. Windows' is the linker's 1 MiB.
- A thread's is the runtime's: at least 512 KiB (`c-backend.md` §4.3).
- In the freestanding profiles it is what the profile says. For `cosmoos-kernel` that is 16 KiB.

### 2.5 `--limit`

`--limit BYTES` makes a path deeper than BYTES an error (status 1), with the path. Without `--limit`, a path deeper
than its root's stack is a warning in the report and the status stays 0: the bound is an upper bound, and the warning
can be a false alarm. Whether `cosmoos-kernel` builds check 16 KiB by default, as `profiles.md` §1 says, is §7's
question 2.

### 2.6 `--format json`

One document holds:
- the compiler and target;
- `frames`: an array of `{c, name, file, line, bytes, kind}`;
- `roots`: for each root, its stack and its path, each step with the call's place;
- `openEnds`;
- `cycles`.

The JSON is described in `tooling.md`, like §14.3's for `audit`. It is the form a test or CI reads to fail when a
frame grows.

## 3. How it is checked

- **Corpus.** A new family, or a `run_corpus.py` mode like `emit-c`'s, builds small programs and compares the report
  with an expected one:
  - nested calls of known frame sizes;
  - a `dyn` call with two impls;
  - a closure call;
  - recursion;
  - a call into C;
  - a function clang inlines everywhere.

  Sizes depend on the compiler, so the expectation names the frames and the path, and gives sizes as ranges or
  orders.
- **An oracle outside the code under test.** A Python script in `tools/oracles/` reads the same `.su` files and the
  `--format json` call graph, and computes the deepest path on its own.
- **On a real program.** The compiler itself (about 26,865 functions), and MurshiSoft's application. The check is
  that the report names `close` and `VectorEditing<T>.remove` on one path, as §1 found by hand.
- **The fixed point** is unaffected: the command emits the same C as `build`.

## 4. Alternatives considered

1. **A script in `tools/`.** This repository's tools are not installed with `ceesafec`, and a script would have to
   rebuild the C-name-to-CeeSafe-name table that the compiler already has. Rejected, as `audit` rejected it
   (ADR 0434).
2. **`-Wframe-larger-than=N` alone.** It flags one frame at a time and cannot see a path, so it would have missed §1's
   third case. It stays available through `--cflag`. CosmoOS already uses it at 2 KiB per frame.
3. **Frame sizes estimated from NIR.** These are cheaper and work without a C compiler. But they would be wrong in
   exactly the cases that mattered: clang's inlining, its register allocation, and its capture-tracking limit, which
   made one frame 26 KB larger with no change visible in NIR (ADR 0454 §9). Rejected: the report would only be
   believed if it were right.
4. **Reading the binary.** Disassembling each function's prologue gives the frame after the link. But it needs a
   decoder per architecture, it is fragile against hand-written prologues, and it still needs the call graph.
   Rejected for the first version.
5. **gcc's `-fcallgraph-info=su`.** It gives both sizes and calls, but only with gcc, and macOS builds with clang.
   Its calls are also C's, not `dyn`'s.
6. **Printing frame sizes on every build**, as Rattle prints its axioms. A build here is quiet, as ADR 0434 §3
   decided for `audit`.

## 5. Consequences

- **A command and an MCP tool.** No change to the language, the C that is emitted, or a default build.
- **Its cost** is one more build of the package, with `-c` per file.
- **Its honesty depends on two things it states:** the open ends and the `dynamic` frames. A path through neither is
  a bound for that compiler and those flags, and for no other.
- **`profiles.md` §3.3's promise** of a stack check for `cosmoos-kernel` gets its tool. Making it a default check is
  §7's question 2.
- **`threat-model.md` §2.1** keeps "that the stack suffices" as not guaranteed, and names the command as the way to
  check it.

## 6. Tests

These are proposed, not run, because nothing is built:
- §3's corpus programs and their expected reports;
- the oracle in `tools/oracles/`;
- `cl` refused with its message;
- `--limit` failing with status 1 and the path;
- `--format json` validated against its description.

## 7. Recommendation and questions

Recommended: accept §2 as written, and answer:

1. **The spelling.** Should it be a command, `ceesafec stack`, or a `build` option such as `build --stack-report`?
   Recommended: the command, like `audit`. It prints a report rather than a program, and it removes what it built.
2. **`cosmoos-kernel`.** Should its builds check the 16 KiB of `profiles.md` §1 by default, so that every kernel
   build fails past it? Recommended: yes. It is what that profile's table says, a kernel cannot survive an overflow,
   and it can be turned off with `--limit 0`. Other profiles get the warning only.
3. **Indirect calls.** Should every function of the call's type be counted (§2.2), or should indirect calls be left
   as open ends? Recommended: counted. Through `dyn` and closures this is CeeSafe's own code, which the report can
   see, and leaving it out would hide the async poll paths.
4. **clang-cl on Windows.** Should the command pass `/clang:-fstack-usage` there? Recommended: yes if it works.
   It has not been tried, so the first version refuses `cl` only and records clang-cl's result when the Windows
   session runs it.
5. **Which build.** Should the report always measure an optimised build, or the one its options name (`-O2` by
   default, `-g -O0` with `-g`)? Recommended: the one its options name, as `build` would make it, so the report is
   about the build that will actually be run. A `-g` report says it is of an unoptimised build.

## 8. As built (2026-12-27)

`ceesafec stack` is `src/tooling/stack_report.cee`, wired through `src/main.cee` (the command and its options),
`src/host/build.cee` (the compile and the report) and the C backend (`src/backend/c_body.cee`, the comments).
`tooling.md` §15 describes it, §12.1 lists its options, and the book's appendix E and the guide's command table
name it. Where it differs from §2, or settles what §2 left open:

1. **The calls are read from the C after the C compiler's preprocessor** (`-E -P -C`, with the build's flags).
   §2.2 has the calls come from ceesafec, which emitted them. Reading the C ceesafec wrote gives exactly that, plus
   the runtime's C, the C files of packages and every helper the backend writes, which NIR does not have. The first
   version read the raw text. On the compiler itself it took the Windows branches of the runtime's `#if` for calls,
   and gave roots such as `cee_wsa_start` that no macOS build compiles. The preprocessor removes them, and `-C` keeps
   ceesafec's comments.
2. **Indirect calls are marked by comments in a `stack` build only**: `/*cee:dyn <dyn type> <slot>*/`,
   `/*cee:fn <type>*/`, `/*cee:closure <type>*/`, and `/*cee:addr <type>*/` before a function whose address is taken
   as a value. A dyn call reaches the entries of that slot in every table of the dyn type (`ceeDT_…` initialisers); a
   function or closure call reaches every function whose address is taken with the same C type. The comments change
   no code: `build` writes none, and emit-c's 47 snapshots are unchanged.
3. **Each C file is compiled apart**, as §2.1 says. One reason found while building it: clang, given several files in
   one compile-and-link command, writes a single `.su` file that the last one overwrites. gcc names one per file.
4. **The report counts what the roots reach.** The runtime's functions that the program does not use, which the link
   leaves out, otherwise led the largest frames of a 30-line program.
5. **Roots.** "A window's or a callback's entry" (§2.4) is found, not listed: a function whose address the C uses
   other than to call it, and that no other root reaches, is a root on a CeeSafe thread's stack. That covers thread
   entries, callbacks and the executor's polls. On the compiler itself it finds 156, led by the closures that
   `Thread.both` runs for `test --jobs` and `build --split`. `--entry` takes a CeeSafe name too (`Screen.close`).
   Each `@export` function is a root by its C symbol (`"kind": "export"`). Without that, a kernel module or a
   library had no root unless `--entry` named one, and a check of it checked nothing. It runs on the kernel's
   16 KiB, on a thread's 512 KiB when hosted, and on a stack not known when otherwise freestanding.
6. **The main thread's stack is 8 MiB on every hosted system.** §2.4 said Windows' is the linker's 1 MiB. ceesafec
   links a Windows program with `/STACK:8388608` (`tooling.md` §8.3), so it is 8 MiB there too. The program's own
   `getrlimit` is not asked: the report describes the program, not the shell it was built in.
7. **`--emit obj` and `lib` are measured too**, without a link. That is how a kernel module or a library is built, so
   §7's answer to question 2 needs it. `--emit c` is a usage error.
8. **Question 2, as built** (the owner, after the first build: "build the MCP tool and the kernel build check").
   `stack --kernel cosmoos` has a `--limit` of 16 KiB unless one is given, and `--limit 0` checks nothing.
   `ceesafec build --kernel cosmoos` makes the same check without the report when it compiles C (`--emit exe`, `obj`
   or `lib`; `tooling.md` §15.4.1). It prints only what is past the limit, then removes what it built, so that make
   does not take it for up to date, and exits with status 1. `build --limit N` makes the check in any profile.
   Two choices came from measuring CosmoOS's kernel code first (§8.1):
   - **Under the kernel's default, a recursion is a warning, not an error.** 7 of CosmoOS's 241 kernel ports reach a
     recursion, and every one is bounded by its data: `freeLevel` by a page table's levels (`kernel/iommu/pt.cee`),
     `csum` and `walkExtentIndex` by an index's depth (cosmofs), `bytesOf` by one call for the keypad
     (`kernel/tty/contty.cee`), and TCP's send path by its segments. An error there would fail those builds with no
     way to say the bound. A path past 16 KiB, counting one round of each recursion, is an error either way, and a
     `--limit` given keeps recursion an error, as §2 says.
   - **`--emit c` is not checked.** It runs no C compiler, so there are no frame sizes, and CosmoOS builds every
     port that way, compiling the C in its own make with the kernel's flags. So the default check does not reach
     CosmoOS's build as it stands. CosmoOS can run `ceesafec stack --kernel cosmoos --emit lib` with its kernel
     flags, as §8.1 did, which is CosmoOS's change to make. A `--limit` given with `--emit c` is a usage error.
9. **A recursion of many functions** is printed as the one the path enters, its three largest frames, and one line
   for the rest. The compiler's checker is one recursion of 360 functions.
10. **The MCP tool `ceesafe_stack`** (§2.1; built on the owner's word, as item 8). It takes `package`, and `entry`,
    `limit` and `top` as the options. It answers `status`, `report` (the `--format json` document) and `messages`
    (standard error). It is the only tool that runs the C compiler. The server runs its own executable as
    `ceesafec stack --format json`, as a child in the package's directory: the report goes to standard output, which
    in the server carries the protocol, so it cannot run in-process. lib/std's `ChildOptions` cannot set a child's
    directory, so the child goes through `sh -c 'cd -- "$1" && shift && exec "$@"'` on POSIX systems, as
    `runToolWith` already goes through `env`, and through its batch file's `cd /d` on Windows (`runToolIn`,
    `src/host/toolchain.cee`). A working directory in `ChildOptions` would make that direct; it is a lib/std change
    of its own. `files` and `paths` are refused: the package is built from disk.
11. **The place of each call** (§2.3's `calls at src/app.cee:840`): not built in 0.95.131, built 2026-12-28 (pull
    request 122). The C has no CeeSafe line at a call unless it is built with `--line-directives`, so a `stack` build
    writes one more comment, `/*cee:at <file:line>*/`, on the first C line of each statement whose CeeSafe line
    changes (`CEmitter.writeLine`, `src/backend/c_emitter.cee`; not on a line that is a preprocessor directive, which
    a comment before `#` would end). The reader keeps the place of the first call from one function to another
    (`StackGraph.edge`), a function's first line included for a one-line body (`=> f(n)`). The text form says
    `calls at …` after the place of each step that calls the next, and the JSON gives `callsAt`. A step has no place
    when its call is not in its own C: when the C compiler inlined the function that makes it, or in the runtime's C.
    `tools/stack_check.py` checks the places of a direct call, a `dyn` call and a call through a function value, and
    the text form's. On ceesafec itself (2026-12-28) `main`'s deepest path names a place at 8 of its first 12 steps.

### 8.1 What was run (2026-12-27, macOS arm64, Apple clang 21)

- `tools/stack_check.py` (in the contract suite as `stack`) passes with clang and with gcc 16. It checks:
  - the frames of eight functions against the script's own compile of `build --emit c`'s C with `-fstack-usage`;
  - `main`'s path, as the sum of its steps;
  - a `dyn Shape` call reaching the larger impl, a function value reaching the larger of two functions, and a
    closure reached with closure specialisation off;
  - a recursion of two functions, the text form, `--limit` both ways, `--entry` of no function (2), `--emit c` (2),
    and `--emit obj` with `--entry`;
  - `build --kernel cosmoos --emit lib` of a module past 16 KiB (1, with nothing left built), with `--limit 0` (0),
    and of one with only a bounded recursion (0, silent; `stack` warns); `--emit c` (0) and `--emit c --limit 5`
    (2); a hosted build without `--limit` (0, silent) and with `--limit 1000` (1);
  - `ceesafe_stack` on a package: the command's roots and bytes, then with `limit` and `entry` status 1 and the
    error in `messages`, and `files` refused as InvalidParams.
- `audit_check.py`, `mcp_package_check.py`, `mcp_test_check.py`, `mcp_api_check.py`, `spec_check.py` and
  `guide_check.py` pass with the 15 tools.
- `cli_check.py` passes with `stack` among its commands: 65 options against the help texts and §12.1.
- `book_appendix_check.py` passes (appendix E).
- emit-c is 47 of 47.
- **On the compiler itself**, `ceesafec stack` takes 108 s.
  - Its frames are the ones ADR 0454 §8 measured by hand: `checkProgramWith` 26,896, `compileInMemoryFrom` 22,736,
    `checkInPackage` 20,960.
  - The largest frame is `packageCheckCommand`'s, 73,840 bytes.
  - The deepest path from `main` is 335,152 bytes, an upper bound counting the checker's recursion once. It goes
    through `checkProgramWith` and that recursion to `descriptorBytes` (65,696 bytes: the 64 KiB read buffer of
    `src/host/embedding.cee`, on the stack).
- **A freestanding object**, built with `--kernel cosmoos --emit obj` and two `--entry` functions: one path of
  24,352 bytes is past the 16 KiB limit, so the status is 1 and the error names it; the other passes.
- **CosmoOS's kernel code** (its `main`, 6ae17e3f, 2026-12-27, copied with `git archive`). The headers were made by its
  pinned ceesafec 0.95.69 (`scripts/cee-gen.py`). Every port its `cee-gen.py` builds with `--kernel cosmoos` was
  measured with `stack --profile freestanding --no-float --kernel cosmoos --emit lib`, with Homebrew's clang 21 and
  the kernel's x86-64 flags from `build/toolchain.mk` (`-O2 -mcmodel=kernel -mno-red-zone -mgeneral-regs-only`, its
  include directories, and each port's own).
  - All 241 were measured. 232 used those flags. The other 9 needed more: the architecture's header directory
    (`kernel/arch/x86_64/include`, and for `kernel/arch/aarch64/spec.cee` the `aarch64` target and its own),
    `compat/linux` and the `CONFIG_*` macros the kernel's make defines. Every port has its `@export` functions as
    roots, and 104 of the first 232 also have functions the C calls.
  - The deepest path of all is 4,696 bytes (`selftest_net_bench`), then `iso_mount` 3,504 and `fw_flush` 3,200.
    No path is near 16 KiB.
  - 7 ports reach a recursion, each one bounded by its data, as item 8 lists.
  - A port's build takes the same time with the check and without it: `tcp.cee`, 1.1 s either way.
- **Not run:** MurshiSoft's application, which is the session's own to run; and Linux and Windows, which run on
  GitHub CI.

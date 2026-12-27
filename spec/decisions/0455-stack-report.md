# ADR 0455 — A report of frame sizes and the deepest call path: `ceesafec stack`

- Status: **Proposed**, 2026-12-27, at the owner's "Go ahead" to the recommendation that followed the assurance
  roadmap's review: "an ADR for a report of real frame sizes and the deepest call path". Nothing is built.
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

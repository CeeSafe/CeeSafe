# CeeSafe Assurance Roadmap: what to take from Rattle

Written 2026-12-22 against `main` at `e7e36233` (ceesafec 0.95.117), and tracked from `d5f4099b` (0.95.118), with
each phase's state brought up to date (last 2026-12-27, ceesafec 0.95.131: every phase is decided, and all are built
but 2d, an experiment, and Phase 4's named impls, left out; the stack, which Phase 1 leaves out, has a report and a
check of its own, ADR 0455). The ideas come from
[anthropics/rattle](https://github.com/anthropics/rattle) (a research preview, Apache-2.0, x86-64 Linux only), read at
its `README.md`, `rattle/README.md`, `rattle/docs/GUIDE.md` and `rattle/docs/THREAT_MODEL.md`. Its compiler source was
not read and it was not built. Only ideas are taken: no Rattle code is copied (CeeSafe is GPL-2.0-only with a runtime
exception; a licence check comes first if that ever changes).

Every item follows AGENTS.md: an ADR in `spec/decisions/` (`main` ends at 0430; open pull requests 48 and 50 hold
0431 and 0432 on 2026-12-22, so take the next free number, and check open branches and worktrees first), then the
spec, the compiler, the libraries, the corpus, the guide, the fixed point. Nothing here is accepted: each ADR is the
owner's to accept. Sizes are estimates, not measurements.

## Overview

| Phase | What | Rattle's form | Language change | Size |
|---|---|---|---|---|
| 0 | A threat model: **done**: the page, the count, `ceesafec audit` | `docs/THREAT_MODEL.md` | none | days |
| 1 | Code that cannot panic: **built** (ADR 0439, 0.95.124) | `#[never_panics]` | one attribute | 1 to 2 weeks |
| 2 | Contracts, executable first: **built**, 2a to 2c (ADR 0440, 0441, 0.95.124); 2d tried, no decision | `requires { }`, `ensures { }`, invariants | new clauses | 3 to 5 weeks, in four steps |
| 3 | Linear types: **built** (ADR 0443, 0.95.124; sqlite's `Transaction`) | linear unless `Drop` | one attribute | 2 to 3 weeks |
| 4 | Smaller items | named impls, open goals, incremental checks | mixed | each its own ADR |
| 5 | The stack: **built** (ADR 0455; `ceesafec stack` in 0.95.131, the kernel's check and `ceesafe_stack` after it) | none: Rattle leaves it out | none | 1 week |
| 6 | Testing the borrow checker: **6a built** (`tools/ownership_fuzz.py`); 6b in parts (ADR 0462 §2.1 and ADR 0464 built; generic code's bounds left); 6c to 6e proposed | how it tests itself: `THREAT_MODEL_DETAILS.md` | none | each its own |

What CeeSafe keeps that Rattle does not have: seven platforms through C, an interpreter, checked overflow and bounds
at run time, a package manager. What Rattle has that this roadmap does not chase: machine-checked proofs.

## Phase 0: a threat model

**State, 2026-12-22.** Items 1 and 2 are done (pull request 49, ROADMAP §10): `spec/threat-model.md`, and
`tools/trust_count.py` as the contract suite's `trust count` step. The guide links to the page from its unsafe
chapter and has no page of its own, so that there is one text to keep right. Item 3 is ADR 0434, accepted and
implemented the same day: `ceesafec audit`, tooling.md §14.

**Why first.** It changes no code, and every later phase needs its vocabulary: "what does a clean `check` guarantee,
and what is trusted". December's two gcc 15 miscompiles (`-foptimize-crc`, `-fipa-bit-cp`) are exactly what such a
page should have named in advance.

1. Write `spec/threat-model.md` (and a short guide page), in Rattle's three parts:
   - **What a checked build guarantees**: no use after free, no data race through safe code, bounds and overflow
     trap, effects and contexts hold (type-system.md §32.4). State what it does not: logic errors, termination,
     stack overflow, timing.
   - **What is trusted**: the checker and borrow checker (`src/check`, `src/nir`), the C backend, the C compiler and
     linker, the runtime (`runtime/`), `lib/`'s `unsafe` blocks, every `extern` prototype and its `@effects` (R-2),
     C adapters, the release stage 0 and the seed (Decision 0009), GitHub's runners and the signing keys.
   - **Known holes**: an honest list, each with its ROADMAP row or issue.
2. Add a count that keeps it honest: a tool (in the contract suite) that lists the `unsafe` blocks and `extern`
   declarations of `lib/` and `runtime/` adapters, so the page's numbers cannot go stale.
3. Decide whether packages get the same summary: `ceesafec audit` that prints a package's `unsafe`, `extern`, C
   files and `@threadSafe` claims, dependencies included. Rattle prints its axioms on every verified build; this is
   CeeSafe's equivalent.

**Gate:** `spec_check` passes with the page linked; the count tool runs in the contract suite. Met by items 1 and 2.

### Item 3: the recommendation (accepted as ADR 0434, which departs from it in §2.8)

**Yes, and in the compiler**: a command, `ceesafec audit`, specified by an ADR in `spec/decisions/` and a section of
`tooling.md`, as `test` and `cbind` are. It is the compiler's behaviour, so it is an ADR and not a project decision.

Why in the compiler and not a tool beside it:
- A user has `ceesafec` and nothing else: `tools/*.py` is this repository's and is not installed.
- The compiler already has what the count needs: the parser, the manifest, the lock, the checkouts under
  `$CEESAFE_HOME`. A tool beside it would do each a second time and drift. `tools/trust_count.py` reads text with
  patterns, which is enough for one repository with one style and not for any package.
- The MCP server gets it as a tool (`ceesafe_audit`), so an agent that adds a dependency can read what it brings.

What it prints, for the root package and each package of the lock, in the lock's order:
- where the package comes from: a git commit whose hash matched, or a path, which has no hash (`tooling.md` §4.3);
- `trusted = true`, its C files (`c`), the libraries it links (`links`), each target's table named;
- `unsafe { }` blocks, `unsafe fn`, the C functions it declares and how many state `@effects`, `@threadSafe` types;
- one last line for the toolchain: lib/ and the runtime, with the page that counts them.

`--list` gives each site as `file:line` with its `Safety:` line, for the reviewer who reads them. There is a JSON
form. The counts are of the text: a generic function counts once however often it is instantiated. Test directories
are not counted, since a build does not link them.

Two things it should not do:
- **Print on every build**, as Rattle does. A build here is quiet, and a line of numbers on each one is read once.
- **Judge.** No score and no threshold: it counts and lists, and the reviewer decides.

A second step, worth more than the first: `ceesafec audit --check FILE` compares the summary with one the package
commits and fails when they differ. A dependency's update that adds `unsafe` or a C file is then a reviewed edit of
that file, as a change to lib/ is a reviewed edit of the threat model's table. With it `tools/trust_count.py` can
take its numbers for lib/ from the compiler.

Size: days, not weeks. A walk of syntax trees that exist, the manifest's keys, `tooling.md`, a `cli_check` case,
the MCP tool, a guide paragraph.

## Phase 1: code that cannot panic

**State, 2026-12-24.** ADR 0439, accepted; its four steps are built: the attribute, `get` on slices, the trusted claim with
its place in `ceesafec audit`, the marks on lib/core and lib/std (type-system.md §32.6), function types and interface
methods (§36.3, §37.3), and the guide's section (guide/errors.md). The gate's handler is json's `Json.parse`, in a copy
until a release has the attribute (ADR 0439 §12, which also lists three gaps it showed).
**2026-12-27:** releases have had the attribute since 0.95.124, so the copy went into json itself as 0.3.1
(CeeSafeLibs pull request 13): `Json.parse` and `parseWith` are `@neverPanics`, with one claim that `ceesafec audit`
lists, and its 50 tests pass. Of §12's three gaps, ADR 0441 (accepted and built 2026-12-24) closed two, a field's
length and `range` on text. The third, `get` lending so that `?? 0` was refused, is closed by ADR 0457 (accepted and built
2026-12-28), with the length of a generic `[T; N]` in `@neverPanics` code.

**Why.** A panic aborts the process (OD-5). Servers feel it most: Laravel's findings list "a panic stops the whole
worker", httpserver isolates requests at a measured cost (its S3 and S17). A caller-side guarantee is cheaper than
isolation where it can be had.

**What exists.** The effect checker infers `sleep`, `alloc` and `suspend` over the package, explains the chain to the
operation (N0295), and already carries an internal fourth fact, `write`, that no list names
(`src/nir/effect_check.cee`, ADR 0087 §2.5). Panic is a fifth fact on the same machinery.

**Design questions for the ADR.**
1. **Spelling.** `@effects()` today means "none of sleep, alloc, suspend". Making `panic` a listed effect would break
   every `@effects()` function that indexes a slice. Recommended: a separate bound, `@neverPanics`, on a function,
   a method signature in an interface, or a function type; no change to `@effects`.
2. **What panics.** `!`, `panic`, `assert`, an index or slice out of bounds, checked arithmetic, division by zero,
   `truncate` forms that trap, a `RefCell` borrow, `never`-typed library calls, allocation under
   `out-of-memory = "panic"`, an `extern` or `dyn` call without the bound.
3. **What does not count.** The rule must be the specification's, not the optimiser's: an index the *checker* can
   show in bounds by a stated rule (a `for (i in 0..v.length)` index, a constant index into an array) does not count;
   one that only the C compiler happens to remove does.
4. **Not covered.** Stack overflow and the kernel's out-of-memory kill, as Rattle also says of itself. (Stack
   overflow has a report and a check since ADR 0455: Phase 5.)

**Work.**
- Spec §32 and N-codes (one for the bound, the chain explanation reused); `debugAssert` stays off in release and so
  does not count there (say so).
- Library: non-panicking forms where they are missing (`checkedAdd` and `wrappingAdd` exist; an element access that
  gives an optional instead of a trap was not found for `Vector` and `Slice` on 2026-12-22, so it is likely new),
  and `@neverPanics` on lib/core's functions that qualify, checked by the compiler.
- Interface records carry the fact across packages (ADR 0082 §2.7).
- Guide page with the patterns: `?` instead of `!`, `get` instead of `[]`, wrapping or checked arithmetic.

**Gate:** corpus `check-fail` cases for each panicking operation and `check-pass` for each exempt one; lib/core and
lib/std annotated; one real handler (httpserver's static file handler or CeeSafeLibs' json parser) carries the bound.

## Phase 2: contracts, executable first

**State, 2026-12-24.** ADR 0440, accepted, decides 2a, 2b and 2c; its four steps are built (`requires`, `ensures`, `old`, an interface's clauses, `invariant`,
what shows a `requires`, and lib/core's own: type-system.md §44).
It differs from 2c's second point: a
function's own `requires` may remove its bounds check only in a build that checks the `requires`, since a wrong call
would otherwise read out of bounds.

**Why.** Rattle's contracts are propositions a prover discharges. CeeSafe has no prover and should not grow one. But
most of the value arrives earlier: a contract that is written down, shown in the documentation, and checked while
tests run.

**What exists.** `debugAssert` already requires a condition free of writes (N0360). `@tracksCaller` gives a callee
its caller's location (ADR 0389). The interpreter runs any package's tests.

### 2a. `requires` and `ensures` clauses

```ceesafe
public fn at(borrow this, index: usize) -> borrow(this) T
    requires (index < this.length)
    ensures (result == this.items[index])
{ … }
```

- Conditions are ordinary `bool` expressions, checked like `debugAssert`'s: no writes, no `alloc`, no `sleep`.
  `result` names the returned value; `old(e)` is `e` evaluated at entry (Copy values only in the first version).
- **When they run:** always in the interpreter and in `ceesafec test`; in `build` under a manifest key
  (`contracts = "on" | "requires" | "off"`), default `requires` in debug builds and `off` with `--release`. A failed
  `requires` panics at the **caller's** location, a failed `ensures` at the function's.
- They are part of the signature: an interface method's clauses bind every `impl` (an impl may not add a `requires`),
  `ceesafec doc` and the MCP `ceesafe_api` tool print them, and the interface record carries them.
- Phase 1 interaction: a compiled-in contract check is a panic; decide whether `@neverPanics` code may call a
  function with a `requires` (recommended: yes only where 2c proves it).

### 2b. Type invariants

`invariant (this.length <= this.capacity);` in a struct. Checked where a contract-checking build can observe a
change: at the end of a constructor (a struct literal outside the struct's file is already impossible for private
fields) and at the end of each method that takes `borrow mut this`. Rattle's "model" of a type (the mathematical
value a contract sees) is not taken; a plain method serves.

### 2c. Static use, without a prover

In order of cost:
1. A `requires` whose arguments are constants at a call is evaluated by the constant evaluator: a false one is a
   compile error, not a run-time trap.
2. A callee may assume its `requires`: feed the facts to the existing bounds and overflow check elision
   (optimisations.md), so `at` above has no second bounds check. This is Rattle's "operators need proofs" turned
   round: the proof obligation becomes one check at the boundary.
3. A caller's own `requires`, loop ranges and preceding comparisons discharge a callee's `requires` by the same
   simple range facts; what cannot be shown stays a run-time check. No SMT solver.

### 2d. A spike, not a commitment: checking the generated C

Rattle carries proofs to machine code; CeeSafe ends at C. One cheap experiment: emit the clauses as assertions in
the C and run a bounded model checker (CBMC) over one small library (a ring buffer, the json tokenizer). Record what
it finds and what it costs; decide then. No release depends on it.

**State, 2026-12-26.** Tried, with no change to the compiler; the owner has had the report, and what follows is not
decided. CBMC on the generated C suits small functions with contracts and no allocation: a ring buffer was proven and
every bug planted in it found, and the runtime's UTF-8 validator equals RFC 3629 for every length from 1 to 31. It
does not suit whole libraries: json's parser gave no verdict for one byte of input in 14 GB. What was learned about
setting it up: one exact length per run, the `requires` taken from the clause and never typed again in the harness,
`--object-bits 12`, and a memory limit (`ulimit -v`).

**Gate:** corpus families for the clauses (parse, check-fail, run-pass, run-fail with the caller's location), the
formatter, the tree-sitter grammar, `ceesafec doc`; lib/core's `Vector`, `Slice` and `String` carry contracts; the
contract suite runs lib's tests with contracts on.

## Phase 3: linear types

**State, 2026-12-24.** ADR 0443, accepted and built, but for sqlite's `Transaction`: `@linear`, and lib/std's
`FileReplacement`. **2026-12-25:** sqlite's `Transaction` too (sqlite pull request 4, `beginTransaction()`, a
`@linear` `Transaction` that is committed or rolled back), so the gate is met; sqlite has no async `Transaction` yet. It answers the hard question below otherwise than this page expected: a
cancelled task is not destroyed where it waits, so a value held across an `await` is not lost.

**Why.** Rattle's values must be consumed exactly once unless the type opts into `Drop`. CeeSafe's default is right
for CeeSafe (values drop), but some values must not be silently dropped: a database transaction, a file being
written durably, a half-built request, a guard whose release can fail. Today the only tools are a `drop` block,
which cannot return an error and cannot do blocking work in async code (Laravel's findings: "no async drop"), and
N0402, a warning for an unused `Result`.

**Design.** `@linear` on a struct or enum:
- A value of the type must be moved out on every path: passed by value to a function, returned, or taken apart by a
  pattern that names every field. Going out of scope, `let _ =`, and an early `?` return while one is live are
  errors, with a message naming the functions that consume the type.
- A `@linear` type has no `drop` block. A struct or enum that holds one is itself `@linear` (inferred, and said in
  the error).
- **Generics:** type parameters stay droppable by default; a `@linear` type is a type argument only where the
  parameter says so (`T: Linear`, or `?Drop` in Rattle's sense; the ADR picks the spelling). First version: allow
  `T?`, `Result<T, E>`, `Box<T>` and tuples, nothing else.
- **Panics:** abort runs no drops (OD-5), so a panic leaks a linear value as it leaks everything; say so.
- **Async:** a linear value live across an `await` is cancelled with its task. Either forbid that outside
  `Async.shield`, or accept and document it; the ADR decides. This is the hard question of the phase.

**Where it lands.** Drop elaboration (`elaborateDrops`, `src/nir`) already knows every point where a value would be
dropped: a drop of a `@linear` type becomes the error. The move checker's paths give the message its "moved here, not
there".

**Gate:** corpus cases per rule; sqlite's `Transaction` (commit or rollback, never neither) and one lib/std type
(`File`'s durable writer, if the owner agrees) converted as proof of use.

## Phase 4: smaller items, each independent

1. **Named impls** (`impl Ordered for Point as ByX`). Would ease two recorded gaps: one impl of a generic interface
   per type (N0228) and the orphan rule (N0267). Touches impl lookup, coherence and `dyn` tables: an ADR of its own,
   after ADR 0229's qualified calls (`I.m(x)`), which already name an interface at a call.
   **State, 2026-12-25:** ADR 0447, accepted: left out. A type that carries the impl does the same today, and the
   gaps that packages recorded are two others: one generic interface for several argument lists (ADR 0165 §7;
   ADR 0448, accepted and built), and generic impls for built-in types (ADR 0449, accepted and built, 0.95.124; json
   0.2 uses them, and since 2026-12-27 lib/std's `HashKey` and `OrderKey` for arrays close the keys' row).
2. **"What is known" in diagnostics.** Rattle prints the facts in scope at an open goal. For CeeSafe: a borrow or
   move error that already lists the conflicting loan could also show the path (which branch, which iteration);
   Phase 2c's failures must show which fact was missing. Tooling only.
   **State, 2026-12-25:** ADR 0446, accepted and built: the loop, the variables between, the part that was moved and the
   branch without a value, in the notes of the ownership errors (`lifetimes.md` §9).
3. **Incremental checking.** Rattle aims at under 100 ms from edit to binary. After 0.95.118's fixes Laravel's check
   is about half a minute; the next step is not another search removed but reuse: per-file or per-function results
   keyed by content, starting with the interface records that already exist across packages (ADR 0082). Then
   `ceesafec check --watch`. Measure first (the owner's `OPTIMIZATION_AND_DX_ROADMAP.md`, not in the repository on 2026-12-22, has a
   method in its Phase 2).
   **State, 2026-12-25:** ADR 0444, accepted. Built: repeated work removed (stage A, Laravel's check from 33 s to 10 s of
   CPU), and records that hold for packages that embed files (stage B, an application on Laravel from 23 s to under 5 s).
   Results kept per function (stage C) would save at most about half of what is left (§6.3): dropped.

## Phase 5: the stack (not from Rattle)

**State, 2026-12-27.** ADR 0455, accepted and built.
- `ceesafec stack` (0.95.131, pull request 113) builds as `build` does, with the C compiler's frame sizes
  (`-fstack-usage`). It prints the largest frames and each root's deepest call path against its stack. The roots
  are `main`, `@export` functions, `--entry` functions, and functions the C calls such as thread entries.
- `build --kernel cosmoos` makes the same check at 16 KiB, and `build --limit N` in any profile. Both came after
  0.95.131, in pull request 114, which also added the MCP tool `ceesafe_stack`.
- **What it measured.** On ceesafec itself, `main`'s deepest path is 335,152 bytes, counting one round of the
  checker's recursion. On CosmoOS's 241 kernel ports the deepest path is 4,696 bytes, and 7 ports reach a
  recursion that their data bounds.
- **Open.**
  - CosmoOS builds its ports with `--emit c`, which is not checked: its build would run `stack` itself. That is
    CosmoOS's change to make.
  - ~~A path does not name the place of each call.~~ Built 2026-12-28 (pull request 122): `calls at src/app.cee:840`.
  - ~~A recursion's bound cannot be stated, so a kernel recursion is a warning, not an error.~~ ADR 0458 (accepted
    and built 2026-12-28): `@recursionDepth(N)`, a claim that `stack` counts and `audit` lists. A recursion with no
    stated depth stays a warning under the kernel's default until CosmoOS's 7 ports state theirs (CosmoOS's change);
    then a release can make it an error.

**Why.** Phases 0 to 3 say what a checked program does not do. A stack overflow still stops it, with a guard page
on a hosted system and nothing to stop it in a kernel. The kernel profile already asks for a check of the whole call
chain against 16 KiB (`spec/profiles.md`).

## Phase 6: testing the borrow checker (proposed)

**State, 2026-12-30.** 6a is built. Of 6b, ADR 0462 is accepted and its §2.1 is built; ADR 0464 is built, but for its §2.5, what a bound's method stores in generic code. 6c to 6e are
proposals: none is accepted.

**Why.** Phases 1 to 5 took language features from Rattle. What it does about its own mistakes was not looked at: it
compared its front end with a second compiler on about 26,000 generated programs, had its parts attacked, and does not
trust its borrow checker, whose output a proof checker checks (`rattle/docs/THREAT_MODEL_DETAILS.md`, "How it has been
tested"; `rattle/compiler/borrowck/README.md`; read at `3237c149`). CeeSafe's worst faults have been programs without
`unsafe` that pass `check` and use freed memory: ADR 0131's families, found by reviews, and issues 13 and 76, found by
people writing other programs. The random tests looked at removed checks, clauses, `@linear`, method choice and unassigned
variables, and the mutation suite's oracle is for straight-line code. None looked for a loan that the checker loses.

### 6a. An ownership fuzzer: built

`tools/ownership_fuzz.py`, a step of the contract suite (`ownership`) and of the pull requests' workflow. It writes
random programs of owners, loans, regions, methods, generic functions and closures; takes out the lines that `check`
refuses until it accepts the rest; and runs that in the interpreter. A fault is a hole, and so is a value that changes
while an immutable variable borrows it. What it finds is reduced to a few lines.

It is worth what it can find, so it was run on releases with known holes: ROADMAP §10 has the numbers. It finds
issue 76 in 0.95.120, by both signs, and ADR 0131's holes in 0.37.0. It does not write async code, threads, `Rc`, `Arc`,
cells, boxes or `defer`; those are the next forms to add.

### 6b. Close ADR 0131 §10

**The first thing to do:** ADR 0462, accepted 2026-12-29. Ten small programs without `unsafe` use freed memory in
0.95.135: a store by `swap`, `replace`, `fill`, `copyFrom`, `extend` or `resize`, what `replace` returns, a `borrow
mut` in a value passed by value (ADR 0131 §10, known since 0.42.1), and two of a type parameter that stands for such a
value. The fix, the fourth round, was reverted for 0.43.0 because a review found a regression in it; it is on the
branch `fix/interface-result-loans`, with a fifth round after it. The ten are `KNOWN` in the fuzzer, which leaves
their forms out and fails when one of them is closed, so that the fix takes its entry away. It refuses programs that
compile today.

**2026-12-30:** the built-ins (seven of the ten) are closed by ADR 0462 §2.1. The rest, a `borrow mut` inside a value, was
built as §2.2 and not released: four reviews each found a hole in what a caller may assume of a function. ADR 0464 works out
from a function's body what it stores, and is built. One of the ten is left, a type parameter with two bounds. The review of
2027-01-01 found two more that were there before, an `async move` closure's own storage lent into a local of its maker, and a
closure called again while a loan it stored is live (ADR 0464 §10): `KNOWN` has all three.

**2027-01-02:** ADR 0471, accepted and not built, is for the closure called again. Writing it found that the fault is wherever the type of what is
called hides its body: a `borrow mut dyn` called again, and a bound's method called again in generic code, fault in the same way, and
are in `KNOWN` too, which has five. Its rule closes three of them; the two of generic code wait for ADR 0464 §2.5.

**2027-01-02, later:** ADR 0471 is built (§2.2 and §2.3; its §8). The three entries are out of `KNOWN`, and the fuzzer makes their
forms (`again`): it finds a hole in 40 of 40 files of 0.95.141, and none in the build. `KNOWN` has three, all of generic code: the
two, and a `dyn` made of a type parameter's value, which the review of ADR 0471 found.

**The second review of ADR 0471** found no way round its rule, and two holes that are older and need no closure: a `borrow mut` taken
in a loop and kept (the base checker, in every release since 0.42.1), and a view got through a shared reference that a function made
of its own handle (one of ADR 0464's rules for plain types, so the owner's limit of 2026-12-31 applies: with those rules off, the
eight programs are refused, 17 corpus programs written for the rules are too, and no error changes in 915 packages). Both are in
`KNOWN`, which has five, and wait for the owner.

**The loop** (the owner: "Start D.") is closed in `lifetimes.md` §5: the loan made at a statement is live there where a loop brings it
back. `KNOWN` has four, and the fuzzer makes the form (`kept`). Three review rounds: the first found a way round the first
form of the rule (a list handed back to an outer one), the second and the third none. The third found one more that is older and
needs no loop: a value whose `drop` writes through its `borrow mut`, overwritten while a view is live. `KNOWN` has five.

**Gate:** `KNOWN` is empty, the forms are generated without `--known`, and the fuzzer finds nothing in an hour.

### 6c. Loans in the interpreter

The interpreter knows what is live and not what is lent (`threat-model.md` §4.1), so a write behind a shared loan that
stays in live memory passes. 6a sees that only where a program compares hashes, and `unsafe` code gets no help. Rattle has
no aliasing model to take (`rattle/logic/semantics/README.md`); the design would be CeeSafe's own, and needs an ADR.

### 6d. A review of each change to the rules of loans

ADR 0131's rounds were each broken by an independent review of the one before. A release that changes `src/nir/borrow.cee`,
`src/check/references.cee` or lifetimes.md would have one that tries to break it, with 6a run for an hour. A line in
`docs/release.md`; no code.

### 6e. A second, small checker: decide after 6b

In Rattle a mistake in the borrow checker cannot make a false theorem, since something smaller checks what it says. The
same shape here: the borrow checker writes down each loan and where it ends, and a small separate pass checks that against
the NIR. Worth it only if 6a goes on finding holes after 6b.

## Not taken

| Rattle feature | Why not |
|---|---|
| AnTT, the proof assistant, and handwritten proofs | Larger than CeeSafe itself; a second language for every user |
| The verified backend and the x86 and Linux model | CeeSafe compiles through C for seven platforms; the theorems cover one |
| `#[total]` (termination, deadlock freedom by lock levels) | Needs measures and a prover; lock levels could return later as a lint |
| Operators that need proofs instead of run-time checks | CeeSafe keeps the trap; Phase 2c removes checks only where a stated rule shows them dead |
| Optional monomorphization | A real compile-time and size idea, but a backend redesign; out of scope here |
| The Rust dialect | CeeSafe is not a Rust dialect |

## Suggested order

Phase 6, in its own order (6b first), comes before anything still open in the others. For those: Phase 0, then Phase 1, then 2a and 2b together, then Phase 3, then 2c; 2d and Phase 4 whenever there is a free
week. Phases 1 and 3 do not depend on Phase 2 and can be swapped. One release per phase, each with its ROADMAP §10
row and the usual gate: contract suite, fixed point, the five branch workflows.

## Open questions for the owner

1. Is `@neverPanics` the spelling, or should `panic` join `@effects` with a migration of existing `@effects()`?
2. Should release builds keep `requires` checks on by default (safer) or off (Phase 2a's proposal, faster)?
3. For `@linear` values across an `await`: forbid, or accept cancellation as a leak?
4. Does `ceesafec audit` (Phase 0, item 3) belong in the compiler, or as a tool beside it? **Answered, 2026-12-22**: the
   compiler (ADR 0434).

# Testing

Status: describes CeeSafe's tests. Tests that were run are recorded, with dates and results, in the repository's
`ROADMAP.md` §10 and the plans under `docs/`; they are never mixed with proposals.

Sanitizer results are supporting evidence, never proof of the language's safety.

## 1. Test kinds

| Kind | Where | Oracle |
|---|---|---|
| Corpus (§2) | `tests/reference/tests/corpus/*`, `tools/run_corpus.py` | the files' own annotations and snapshots |
| Support library | `tests/support`, `tools/fault_sweep.py` | independent oracles (Python, .NET) for each structure, and an allocation-failure sweep |
| Fixed point | `tools/fixed_point.py`, `bootstrap/fixed-point/` | ceesafec built by itself emits byte-identical C, generation after generation |
| Mutation suite (M2) | `tools/mutation_suite.py` | mutants of seed programs; the expected (code, line) diagnostics come from an independent oracle, not from the checker |
| Ownership fuzzer | `tools/ownership_fuzz.py` | random programs of loans, cut down to what `check` accepts, run in the interpreter: no fault, and nothing that an immutable variable borrows changes. The built-ins that store are among its statements; a `borrow mut` in a value given to a call only with `--known`. The holes that are known and open are listed in it and must still be open |
| Fault-injection sweep (M3) | `tools/fault_injection.py` | every run-pass program that allocates, built with ASan+UBSan, run once per allocation attempt *k* with attempt *k* failing; each run returns from `main` with `live=0` or panics with "unwrapped an Err value", with no sanitizer report |
| Collection properties (M6) | `tools/collection_properties.py` | a model of each built-in collection predicts the exact output of random operation programs (values, lengths, the growth rule of `type-system.md` §23.1, stale handles, drop order), also under the fault sweep |
| Freestanding | `tools/freestanding_check.py` | the freestanding programs build with `-ffreestanding -nostdinc` for `x86_64-` and `aarch64-unknown-none-elf` and run against their C harnesses |
| Debugging | `tools/debugger_check.py` | a `-g` build under lldb or gdb with `editors/debug`'s commands (`tooling.md` §3) |
| CosmoOS (C1–C9, K3) | `integrations/cosmoos/c*.py`, `k3.py` | ceesafec's C under CosmoOS's own flags, host tests, fuzz targets and module loader rules, and in its QEMU boots; CosmoOS's tree is only read |
| Same C on another host | `tools/host_c_check.py` | ceesafec built on Windows (MSVC, clang) emits the same C as on macOS and Linux |
| Trusted code, counted | `tools/trust_count.py --check` | the count of the libraries' `unsafe` blocks, `extern "C"` declarations, `@threadSafe` types and `@neverPanics(trusted)` claims, and of the runtime's C and Java, in `threat-model.md` §3.1 is the tree's |
| The runtime's panics (ADR 0439) | `tools/runtime_panics_check.py` | no C function that `lib/` declares `@neverPanics` reaches a panic, a stop of the process or a call through a pointer in `runtime/`, read as text, in every `#if` branch |
| Trusted code, listed | `tools/audit_check.py` | `ceesafec audit` and `ceesafe_audit` (`tooling.md` §14): the libraries' counts against `trust_count.py`'s, a package with a path and a git dependency against counts written by hand, `--check`, the exit statuses |
| Specification (§4) | `tools/spec_check.py`, `tools/guide_check.py` | every diagnostic code is explained; the guide's examples do what the pages say; links resolve |
| Frame reports (L1 A3) | `tools/run_corpus.py`, family `frames` | `--explain-frames` against its `.frames` snapshot; every build asserts each frame's size in C. `large-values` is the report of sync functions' large values (ADR 0163 §2.1) |
| Interpreter agreement (L1 A1) | `tools/run_corpus.py --interp` | every run-pass and run-fail program run with `ceesafec run --interp` meets the same expectations (output, exit, panic, leak check) as its C build |
| Library diagnostics (Decision 0008) | `ceesafec check --library-diagnostics` on an empty program | `lib/` reports no diagnostic: since lib/ is CeeSafe's, its errors are no longer assumed to be porting gaps |
| Cancellation sweep (L1 A2b) | `tools/cancel_sweep.py` | every async run-pass program, built with ASan+UBSan, run once per suspension point *k* with `CEESAFE_CANCEL_AT=k`; each run exits cleanly with `live=0` and no sanitizer report |

`tools/contract_tests.py --ceesafec PATH` runs all of these but CosmoOS and the host check, against one ceesafec.
`--steps "NAME,NAME"` runs only the steps named, and `--shard K/N` gives its `corpus` step the K-th of N parts of the
corpus (`tools/run_corpus.py --shard`), each file in exactly one part.

On a pull request and on every push to `main`, `.github/workflows/tests.yml` builds ceesafec from the merged tree with
the release's stage 0 and runs these steps on Linux x64, on several machines at once: the corpus with leak checks, the package and test-command
tests, the compiler's tools, `@neverPanics`, the specification, the guide and the book; and, beside the suite, the
editors' grammar (tooling.md §2.5). The sanitizers, the sweeps, the
mutation suite, the fixed point, the other builds of the corpus and the other systems are not in it: the whole suite
runs before a release.

`tools/package_tests.py --compiler PATH` (in the contract suite) builds packages that link a C static library it makes,
through two levels of dependency, and checks the link file, an unset variable, the locked hash and N0321 (ADR 0047).

`tools/dns_check.py` (ADR 0048's timed and sanitizer cases) and `tools/wake_check.py` (a cancellation wakes only the
tasks it reaches: 200 races beside 100 idle sockets wake at most 200) are in the contract suite too.

`tools/console_input_check.py` (ADR 0106, in the contract suite; POSIX) plays a dialogue with a program through
pipes, built and with `run --interp`: it reads each prompt before it writes the answer, with a deadline; and it
checks that `Console.flush()` writes through a pipe and that a finished line reaches a terminal (a pty) while the
program waits for something else.

`tools/isolated_check.py` (ADR 0175, in the contract suite) builds two programs. One runs natively, with the
sanitizers and in the interpreter, with the same thirteen lines: six isolated children that each trap another way
beside three that work; a unit with a scope's children, a race and a nested task set under it, whose root traps,
and again with one of those tasks trapping, none of which runs again; a `Mutex` and an `AsyncMutex` held at the
trap, poisoned, recovered and healed. The other is run a case at a time: a trap in an isolated child (the program
goes on), and in a `Critical`, under a `@callback` that C's `qsort` calls, on `Async.blocking`'s thread and in a
`spawn` child (each ends the process); ten thousand crashes, with what each and all of them leaked; and a
connection handed to a child that traps, shut by its owner's `closer`. They are not corpus tests: the corpus
counts leaks, and a trapped task leaks what it held.

`tools/bound_check.py` (ADR 0186, in the contract suite) builds its programs with `--cflag -DCEE_POLLS=1`. One runs
natively and in the interpreter, with the same seven lines: a unit's own bound ends its spinning child; seven ways to
spin (a `while` and a `for` in an async body, a `loop`, a recursion with no loop, a sync helper's `while` and
counted `for`, a recursion through a function value) each end their isolated child alone with `Overran`, beside a
task that waits on a timer; a child that waits often is never ended; a `Critical` held past the bound is ended
after it, not in it. The other needs the clock and runs natively, a case at a time: a task in no unit counted, not
ended (`RunBound.Count`), or ending the process (`RunBound.Panic`); a `Critical` and a `qsort` callback that each
compute for longer than the bound, ended only after them; a unit's own longer bound; a child that computes 20 ms at
a time under a 50 ms bound, never ended; and a waiting task's longest wait beside a spinning one, between the bound
and three times it. A build without the macro answers `false` from `Async.runBound`; and each of CeeSafe's benchmarks
compiles, without the macro, to the same assembly as its C with every poll taken out (with `--cc cl`, the same `/FA`
listing). The Windows workflow runs it with MSVC.

`tools/slice_check.py` (ADR 0189, in the contract suite natively and under ASan with UBSan and under TSan) builds one
program with `--cflag -DCEE_POLLS=1` and one without, and runs a case at a time with the allocation report: two
isolated units computing 300 ms under a 10 ms slice both finish while a task on a 1 ms timer beside them waits far
less than 300 ms (without a slice, the whole 300); units under a 1 ms slice keeping twelve integers and six floats
live across their polls, and a recursion through Fibonacci's tree, paused hundreds of times, print what the build
without a slice prints; a unit that never ends, under a 100 ms bound, is paused and then ended with `Overran`; a unit
holding a `Mutex`, a `Critical`, under a `qsort` callback, or in a function that calls C is not paused there (its
neighbour waits) and is paused once out of it; under a 50 ms bound, a unit that never leaves a function that calls C
is ended, never paused; a unit paused and then trapped ends alone; a task paused when another task of its unit traps
never runs again; a unit paused when its task set is cancelled goes on to its next wait; units on every worker of
`Async.runWorkers(4, …)` are paused and right. Without the macro `Async.runSlice` is `false`, and in the interpreter it
is `true`, nothing is paused and the numbers are the native ones. The Windows workflow runs it with MSVC.

`tools/handover_check.py` (ADR 0173, in the contract suite) builds one program and runs it as several processes:
three workers started with a listener and unnamed memory handed over answer 300 connections and count them
together, after the parent has dropped its own listener, and the port is free once they have ended; a UDP socket
handed to two children; a child started while every kind of descriptor is open has none above 2, and one handed
two has exactly 3 and 4 (POSIX); a place taken twice, of the other kind or past the end is `NotFound`; a grandchild
is handed nothing; and the interpreter answers `Unsupported` and is handed nothing.

`tools/shared_check.py` (ADR 0172, in the contract suite) builds one program and runs it as several processes:
three children add to two words of a parent's memory, 300 000 in each afterwards; the name is gone when the creator
has ended; a word past the end panics; a creator that is killed leaves its name, which `remove` takes (POSIX); and
the interpreter answers `Unsupported`.

`tools/budget_check.py` (ADR 0170, in the contract suite) builds two programs, each also with the sanitizers: one
without tasks (4 KiB blocks refused near the 256th under 1 MiB, frees taken off, no limit outside) and one with (a
task stopped beside one that is not, two tasks under one budget, a budget inside a budget); and runs a third in the
interpreter, where a budget holds nothing back.

`tools/child_check.py` (ADR 0169, in the contract suite; POSIX) builds a program that starts itself again as its
children with `Process.spawn`: one exits with a status, one subscribes to `ProcessSignals` and is told by
`terminate`, one is ended by `kill` (`Signal(9)`), one is dropped while it runs and must be gone, not a zombie, after
its parent; a program that does not exist is an error; and the interpreter answers `Unsupported`. With piped streams
(ADR 0280) a child echoes what it is sent, and a write to a child that has ended, or that read a part of a megabyte
and then ended, is `BrokenPipe` with the parent still running.

`tools/process_check.py` (type-system.md §26.5, §26.7, §26.16; in the contract suite, and on Windows in
windows.yml) builds a program that runs a Python script and itself with awkward arguments (spaces, quotes,
backslashes before quotes and at the end, empty arguments, tabs, newlines, `%name%`, cmd.exe's metacharacters,
non-ASCII text, which only the script is given) through `Process.run`, `Process.capture` and `Process.spawn`; each
child writes what it received in hex, and every argument must arrive as one and unchanged, and `capture`'s input of
every byte value byte for byte. A missing program is `NotFound`. On Windows a `.bat` or `.cmd` program, under each
spelling Windows reads as one (`T.CMD`, `t.bat.`, `t.cmd. .`, `t.bat::$DATA`), is refused by all three
(`InvalidInput`), and `cmd.exe /d /c "exit 3"` runs.

`tools/signal_check.py` (ADR 0125 and 0126, in the contract suite; POSIX) sends `SIGINT` and `SIGTERM` to programs,
built and with `run --interp`: a server of tasks with a request half sent stops accepting, answers that request and
exits 0 (built, with each reactor the host has); a server of threads does the same through `listener.shutdown()`
(in the interpreter, which runs one thread at a time, with no client); a program takes one signal and, after its
subscription's drop, is ended by the next; and a program with no subscription is ended at once.
`--write DIR` writes the programs, to try by hand where there is no `os.kill` (Windows: Ctrl+C in a console).

`tools/child_terminal_check.py` (ADR 0470, type-system.md §26.36; in the contract suite and the pull request's tools
job; POSIX) builds a program that starts others in terminals of their own and tells what it typed, read and learnt,
which is compared byte for byte: a shell that sees a terminal of the size given, reads a typed line and ends with
its status; the program itself as the child, with a `RawTerminal`, which gets a key and Ctrl+C as bytes and a
`resize` as `Resized`; `sleep` ended by a typed Ctrl+C (SIGINT), by `hangUp` (SIGHUP) and by `kill` (SIGKILL); a
shell that ends and leaves a program behind, whose later output is read before the terminal's end; a child that is
gone after its terminal's drop; a child that has none of the program's other descriptors (Linux); eight terminals
on one channel of notices; a `readAsync` that loses a race to a timer and takes nothing; 84,000 bytes through a
buffer of five; a program that does not exist; the child's environment; sizes outside 1 to 32,767; `poll` and
`readTimeout` with nothing printed; and `Unsupported` under `run --interp`. `run-pass/adr0470-child-terminal.cee`
is the part every system can run, with `cmd` on Windows, where only `.github/workflows/windows.yml` runs it.

`tools/raw_terminal_check.py` (ADR 0468, type-system.md §26.35; in the contract suite and the pull request's tools
job; POSIX) runs a program on a pseudo-terminal, which is its controlling terminal, and types, resizes and closes
it: `Console.terminalSize` for a stream that is the terminal and for a pipe; a second `open` (`AlreadyExists`); `poll`
and `readTimeout` with nothing typed; a key, Ctrl+C, an arrow key and a two-byte character as bytes (bytes typed
together may come in one wait or in several: the check joins them); thirteen bytes into a buffer of eight; a new
size, the same size told again, and two sizes nobody took as one; the terminal's end (`Closed`, twice); `readAsync`
against a timer, and the `readAsync` of a task cancelled while a key waits, which leaves the key; the terminal's settings while raw, and equal to those from before
after a drop, after `Process.exit` and after a panic; a second `open` after the drop; and, with standard input a
pipe and under `run --interp`, `Unsupported`. `--write DIR` writes the program, to try by hand in a Windows console.

`tools/test_command_check.py` runs `ceesafec test` (ADR 0049) on `tests/packages/test-command`, whose tests have every
outcome, and compares each with `expected.tsv` (reviewed by hand), natively and with `--interp`; it also checks
`--list`, both sweeps against the harness's own counts, and that `build` leaves the tests out.

`tools/cli_check.py` (in the contract suite as `cli`) holds the command line to `tooling.md` §4.4 and §12: every
command with nothing to work on is a usage error with status 2; every option the compiler's sources read is in
`ceesafec --help` or `ceesafec test --help`, or is one of §12.2's internal options, and none of those is in a
help text; the table of §12.1 names, for each option, exactly the commands that accept it; and with
`CEESAFE_FAIL_ALLOC_AT=k` a program run with `run --interp` gives what its build gives for every k, the compiler
never panicking, in `check` and `build` too, while `CEESAFE_ALLOC_REPORT=1` gives the program's report first. It also checks C's
`long` for every hosted `--target` (ADR 0438): the width the generated C asserts for `CLong` is clang's for that
system, and `i64 as CLong` is N0208 exactly where it is 32 bits.

`tools/scan_freed_check.py` runs `ceesafec test --scan-freed` (ADR 0197 §4.3) on `tests/packages/scan-freed`,
natively and with `--interp`: a test for each guarantee of ADR 0197 §3 finds no SecretHeap secret in a freed block,
and two controls find the system heap's; without the scan the controls fail; and a built program does the same with
`CEESAFE_SCAN_FREED=1`. `tools/wipe_check.py` builds two programs that wipe a key on the stack with `Secret.wipe`
at `-O0`, `-O2`, `-O3` and `-O2 -flto`, with clang and with gcc where it is installed, and checks in the
disassembly that `ceesafe_wipe` is called after the key's last use; a control with a loop of plain stores instead
must never reach it, and the check reports whether the C compiler removed those stores.

Both sweeps also take an executable package instead, built in its directory with its manifest:
`tools/cancel_sweep.py --compiler PATH --package DIR` (repeatable) and `tools/fault_sweep.py --compiler PATH
--package DIR`. That is how a package outside this repository (CeeSafe.Web's gates) uses them.

## 2. Corpus format

Runner: `tools/run_corpus.py --compiler out/ceesafec --corpus tests/reference/tests/corpus`.

- `parse-pass/*.cee`: must parse with **no** diagnostics. The AST dump (`ceesafec parse --dump-ast`) must equal the
  sibling `.ast` snapshot. **Every new or changed snapshot is reviewed by hand before it is committed.** A snapshot is
  an expected value, not a recording.
- `parse-fail/*.cee`: annotate each expected diagnostic on the line where it is reported, as `// error[N0100]`, or
  `// error[N0100]@14` to also pin the column. A missing **or extra** diagnostic fails the test, so it also checks
  error recovery.
- `check-pass/*.cee`: must type-check with no diagnostics. The HIR dump (`ceesafec check --dump-hir`) must equal the
  sibling `.hir` snapshot.
- `check-fail/*.cee`: must **parse** cleanly and produce exactly the annotated semantic diagnostics. `// note: TEXT`
  names a note that starts on its line and says exactly TEXT; in a file that has one, every note of every diagnostic must
  be named so (ADR 0446).
- A file with a line `// profile: freestanding` is checked in the freestanding profile (`profiles.md` §4), and one with
  `// option: no-float` as if built with `--no-float` (`type-system.md` §35.9); `// option: out-of-memory panic` is
  `--out-of-memory=panic` (ADR 0261).
- `run-pass/*.cee` and `run-fail/*.cee` are compiled to C, built with strict warnings and `-Werror`, and run.
  Directives:
  - `// expect-stdout: text`: one per output line, in order; `// expect-stdout:` alone is an empty line.
  - `// expect-exit: N`: the exit status (default 0).
  - `// expect-panic: reason`: placed on the line where the panic must be reported. The test requires exit status
    134 (SIGABRT) and `ceesafe panic: <reason> at <file>:<line>:` on standard error.
  - `// expect-library-panic: reason`: the same for a panic an embedded library raises at its own line (ADR 0075
    §4: an OrderedMap cursor used after a change), so `ceesafe panic: <reason> at lib/`.
  - `// stdin: text` (ADR 0106): the program's standard input is the texts of these directives, joined with nothing
    between them; `\n`, `\r`, `\\` and `\xNN` (one byte) are the escapes, so an input may lack a last line ending
    or hold bytes that are not UTF-8. A test without one inherits the runner's input, as before.
  - `// interp-timeout: S`: an interpreted run (`--interp`) of this program may take S seconds, when that is more than
    the runner's `--timeout` (60 by default, 600 in the contract suite); a native run keeps `--timeout`. For the few
    programs whose work is long in the interpreter, so that a loaded machine does not fail them.
  - `// env: NAME=value` (ADR 0256): `NAME` is set to `value` (the rest of the line) in the program's environment,
    natively and under `--interp`, beside the runner's own variables: a runtime's switch such as
    `CEESAFE_LOCK_RULES=strict`.
- `ffi/` programs are linked with their C harness (`NAME.c`, and `NAME.types.h` for imported C types,
  `type-system.md` §31); `freestanding/` programs with their environment.
- `emit-c/*.cee` have reviewed snapshots of the generated `main.c`; `placement/`, `bounds-checks/`,
  `overflow-checks/` and `closure-calls/` have snapshots of the `--explain-…` reports (`optimisations.md`).
- The C configurations: the contract suite builds the run families under the host's `cc` with `-Werror`, with
  `-O2 --split --jobs 4` (each file's unit compiled to its own object, four at once; ADR 0082), and under clang
  `-O1` with ASan+UBSan, `-fno-sanitize-recover=all` and the runtime's allocation report (`--check-leaks`: a program
  that exits normally with live allocations fails). On Linux, also under gcc with `-O2 -D_FORTIFY_SOURCE=2
  -Wall -Werror`, the flags Ubuntu's gcc applies by default: glibc's `warn_unused_result` and gcc's own flow warnings
  then reach the runtime and the generated C. Every configuration must meet the expectations, so the run corpus is
  also a differential test.

A change to the language adds corpus files, with snapshots written by ceesafec run from the corpus root. Adding
library code (`lib/`, Decision 0008) can renumber closures in `.hir` snapshots and reorder types in `.c` ones, since
library items are declared first: such an update is a reviewed edit that changes nothing else (L1 A1: `check-pass/effects-of.hir`,
`emit-c/slice-bulk.c`).

## 3. Snapshots

The corpus's snapshots are CeeSafe's own: an intended change to what ceesafec emits updates them by a reviewed edit,
recorded with the change, and never by regenerating them to make a run pass. `tools/run_corpus.py --reference PATH`
also requires a second compiler to give identical observable outcomes.

## 4. The specification's own checks

- `tools/spec_check.py`: every diagnostic code `ceesafec` reports has a row that `ceesafec explain` finds; every
  relative link in `spec/` and `guide/` resolves; `spec/api/core.md` is what `ceesafec doc` writes for `lib/core`; no
  tracked file uses a retired name.
- `tools/guide_check.py`: every `ceesafe` code block of `guide/` is compiled as a file named `main.cee`:
  - a block must type-check; with a `main`, it is also run in the interpreter, and a `text` block right after it must be
    exactly its output;
  - an HTML comment directly before the block changes that:
    - `<!-- ceesafe: fail N0241 -->`: the block must fail with exactly these codes, and a `text` block after it must be
      exactly the compiler's messages;
    - `<!-- ceesafe: freestanding -->`: checked with the freestanding profile, not run;
    - `<!-- ceesafe: check -->`: type-checked, not run (it calls C);
    - `<!-- ceesafe: panics -->`, `<!-- ceesafe: exits 1 -->`: the run's exit status;
    - `<!-- ceesafe: skip -->`: not checked, for a block that cannot stand alone (a second package's file, a fragment).
      Use it sparingly, and check the example some other way.

## 5. Not yet done

A random program generator (M7d, K7) and a 24-hour differential campaign with it are ROADMAP P9 items.

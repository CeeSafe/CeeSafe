# Threat Model — What a Checked Build Guarantees, and What It Trusts

Status: **descriptive** (2026-12-22). This page adds no rule. It gathers, in one place, what the normative documents
promise and what those promises rest on, and it points to the rule for each line. Where this page and a normative
document differ, the normative document is right and this page has a fault.

A program is *checked* when `ceesafec check` reports no error for it and for every package it depends on. A *safe*
program is a checked one with no `unsafe` code of its own and no C of its own. This page answers three questions
about such a program: what cannot happen (§2), what was taken on trust for that to be true (§3), and where the
answer is known to be weaker than it reads (§4).

## 1. Who and what this is for

- **The reader** is someone deciding how far to rely on a CeeSafe program: its author, a reviewer of a dependency,
  or an agent that wrote it.
- **The property** is memory safety as `ownership.md` §0 defines it, with the checks of effects and contexts
  (`type-system.md` §32) beside it.
- **Not the subject:** what a program does with its input. CeeSafe does not sandbox a program, and a checked
  program can still delete a file it was asked to delete. The interpreter's sandbox (`ceesafe_run`, `tooling.md`)
  limits what a run may reach; it is a tool's limit and not a property of the language.

## 2. What a checked build guarantees

For a safe program, built by a correct toolchain (§3) for a supported target:

| Guarantee | Rule |
|---|---|
| No use after free, double free or dangling reference | `ownership.md` §0, O1 to O5, B1 to B5, E1 to E4 |
| No access out of bounds: the index is proven in range, or checked when it runs | `ownership.md` §0, §5 |
| No read of uninitialised memory and no type-confused access | `ownership.md` §0, O3 |
| No data race: two threads write the same memory only through a mutex or an atomic | `ownership.md` T1 to T4, `type-system.md` §38 |
| No operation whose effects (`sleep`, `alloc`, `suspend`) its context or `@effects` bound forbids | `type-system.md` §32.4 |
| A dependency fetched from git is the text its lock names (SHA-256 of manifest and sources, and of every file; N0325) | `tooling.md` §4.3 |

Conditions that are not memory errors have a defined result instead of undefined behaviour (`ownership.md` §0):

| Condition | What happens |
|---|---|
| Integer overflow, division by zero, `MIN / -1`, a shift of the width or more | panic |
| An index out of bounds, `!` on `null` | panic |
| A narrowing conversion | not written with `as`; `truncate`, `checkedTruncate`, `saturatingTruncate` say which |
| Allocation failure | a value, `Result<_, AllocError>`; a panic for a package's own calls where its manifest says `out-of-memory = "panic"` (`tooling.md`, ADR 0261) |
| A panic | the program stops: abort, no unwinding, destructors do not run (OD-5). In an isolated task it ends that unit alone, and what the unit held is neither freed nor dropped (`type-system.md` §40.10) |

### 2.1 What it does not guarantee

- **That the program is right.** Logic errors, wrong results and unmet intentions are outside every check here.
- **That it ends, or ends in time.** Termination, deadlock, lock order and resource exhaustion are not prevented
  (`ownership.md` §0; `type-system.md` §32.4 for deadlock).
- **That it never panics.** A checked program may stop at any of the conditions above. The compiler removes a check
  only where it proves the condition cannot occur (`ownership.md` §5).
- **That the stack suffices.** A hosted program that overflows its stack is stopped by the guard page, not by a
  check (`ownership.md` §0). `ceesafec stack` (`tooling.md` §15, ADR 0455) reports the C compiler's frame sizes and
  each root's deepest call path, an upper bound that stops at C the program does not define and at recursion: a
  report to read, and with `--limit` a check, not a guarantee.
- **That nothing leaks.** A leak is memory-safe (`ownership.md` §0).
- **That it runs in constant time.** No rule speaks of timing or of any other side channel.
- **Anything about C.** The effect check "proves nothing about C code" (`type-system.md` §32.4), and neither does
  any other check.

## 3. What is trusted

Each line below is something a safe program's guarantee rests on and no check in `ceesafec check` establishes for
the program at hand. The right column says what stands behind the trust today. None of it is a proof.

| Trusted | Why it matters | What stands behind it |
|---|---|---|
| The checker and the borrow checker (`src/check`, `src/nir`) | a rule they fail to apply is a guarantee that does not hold | the corpus's rejected programs (`tests/reference/tests/corpus`), the contract suite (`testing.md`) |
| Lowering and the C backend (`src/nir`, `src/backend`) | checked source can still become wrong C | the corpus run natively and in the interpreter with the same expected output; ASan and UBSan runs; the fixed point |
| The C compiler and linker | valid C can still become a wrong program (§4.2) | the generated C's rules (`c-backend.md` §1, §1.1); `tests/c-compilers/`; CI builds with gcc 13 and 15 and with MSVC; the macOS builds use clang |
| The runtime (`runtime/`, C; Java on Android) | every program links it; it is not checked by `ceesafec` at all | its tests in the contract suite; sanitizer runs; counted in §3.1 |
| The libraries' `unsafe` code (`lib/`) | each block must keep `unsafe.md` §2's contract for every safe caller | a `Safety:` comment on each (N0283), which the compiler checks exists and reviews check is true (`unsafe.md` §3); counted in §3.1 |
| Each `extern "C"` declaration and its `@effects` | "a wrong declaration is a wrong binding" (`type-system.md` §32.2, R-2) | review; `ceesafec cbind` writes declarations from headers (`tooling.md`) |
| `@threadSafe` types | they are `Send` and `Share` by declaration, not by check (T3) | accepted only in the libraries and in a package that says `trusted = true` (N0290, ADR 0025); counted in §3.1 |
| `@neverPanics(trusted)` claims, and `@neverPanics` on a C function | a wrong one makes `@neverPanics` accept a function that can end the program. No memory safety rests on them: every check stays (`type-system.md` §32.6) | a `Never panics:` reason on each claim (N0283), which reviews check is true; for the libraries' C functions `tools/runtime_panics_check.py`, which looks for a way to a panic in `runtime/`; counted in §3.1 |
| `@recursionDepth(N)` claims | a wrong one makes `ceesafec stack` count a recursion as shallower than it is, so a stack check passes a path that can overflow. No memory safety rests on them: a hosted system's guard page still stops the program (`type-system.md` §32.7) | a `Recursion depth:` reason on each claim (N0379), which reviews check is true; listed by `ceesafec audit`; counted in §3.1 |
| A dependency's `unsafe` code, `extern "C"` declarations and `.c` files, and the program's own where it has them | as the libraries' `unsafe` and `extern "C"` lines above, without this project's review | the program's reviewers; `trusted = true` is in the manifest "for reviewers" (`tooling.md`) |
| The interpreter (`run --interp`, `ceesafe_run`) | it is the second opinion on what a program does | the corpus, run both ways |
| The release stage 0 and the seed | a release is built by an earlier release, so a fault there can be carried forward | the stage 0's SHA-256 is fixed in the workflows; the fixed point (the compiler's C equals the C of its own rebuild, Decision 0009 §3) |
| The release's machines and keys | the published archives are built on GitHub's runners; macOS binaries are signed with the project's Developer ID | `SHA256SUMS` covers every archive; the workflow checks that the built compiler emits the seed byte for byte |
| The target's kernel and C library | system calls and libc are called through the runtime | nothing in this repository |

The fixed point shows that the compiler reproduces itself. It does not show that the compiler is honest: a fault
that reproduces itself passes it.

### 3.1 The count

How much trusted code the libraries and the runtime hold, counted from the tree by `tools/trust_count.py`. The
contract suite fails when this table is not the tree's, so a change to these numbers is always a reviewed edit of
this page.

<!-- trust-count:begin (tools/trust_count.py --write) -->
| Library | Files | `unsafe { }` | `unsafe fn` | `extern "C" { }` | Functions declared | With `@effects` | With `@neverPanics` | `@threadSafe` | `@neverPanics(trusted)` | `@recursionDepth` |
|---|---|---|---|---|---|---|---|---|---|---|
| `lib/core` | 28 | 101 | 10 | 4 | 62 | 62 | 62 | 6 | 55 | 0 |
| `lib/kernel` | 7 | 37 | 12 | 7 | 34 | 32 | 0 | 5 | 0 | 0 |
| `lib/std` | 39 | 595 | 1 | 26 | 437 | 332 | 223 | 5 | 62 | 0 |

| Runtime | Files | Lines, to the nearest thousand |
|---|---|---|
| C (`runtime/**/*.c`) | 17 | 72000 |
| C headers (`runtime/**/*.h`) | 4 | 3000 |
| Java, Android only (`runtime/android`) | 25 | 6000 |
<!-- trust-count:end -->

"With `@effects`" counts the declared C functions that state their effects; a call of one that does not is taken to
have `sleep` and `alloc` (`type-system.md` §32.1). "With `@neverPanics`" counts those that say they cannot panic, and
`@neverPanics(trusted)` the libraries' functions whose body claims it (§32.6), and `@recursionDepth` those that state how deep
their recursion goes (§32.7, ADR 0458). The runtime's lines are to the nearest thousand, so that a line
added there is not an edit here. The table counts code, not risk: one block may be a line or a page.

## 4. Known holes

What is known today to be weaker than §2 reads. An entry leaves this list when the rule or the check that closes it
is in a release.

### 4.1 Unsafe code that the tools do not catch

From `unsafe.md` §5:

- The `Safety:` comment's truth is not checked, only its presence.
- The type invariants of `unsafe.md` §2 are not checked: a bad `bool` written through a pointer is caught only when
  it misbehaves.
- The interpreter does not track loans, so it does not detect a write through a raw pointer while safe code holds a
  loan of the target.

### 4.2 C compilers that miscompile valid C

Each was found in a program that passed every check, and each is worked around in the generated C or its flags, not
fixed in the C compiler. A new compiler version can add to this list without warning.

| Compiler | Fault | Workaround | Record |
|---|---|---|---|
| gcc 15 and later, `-O2` | `-foptimize-crc` compiled a CRC loop to a function with no code | `rt.h` turns the pass off | `c-backend.md` §1 |
| gcc 15 and later, `-O2` | `-fipa-bit-cp` took a maximum with a constant for one value (GCC PR 128092) | `rt.h` turns the pass off | `c-backend.md` §1; `tests/c-compilers/gcc-ipa-bit-cp-max.c` |
| MSVC 19.44 to 19.51, `/O2` | a store loop through a slice copy, then a `memmove` into the same array | builds pass `/O2 /Oi-` | `c-backend.md` §1.1; `tests/c-compilers/msvc-o2-store-through-copy.c` |

A program compiled by hand from emitted C, with flags of its own, has `rt.h`'s pragmas but not the flags `ceesafec`
passes.

### 4.3 Things a program can do that read as safe

- **A wrong `@effects` on an `extern` function** makes the effect check accept what the context forbids, silently
  (`type-system.md` §32.4).
- **A wrong `@neverPanics(trusted)`, or a wrong `@neverPanics` on an `extern` function,** makes `@neverPanics` promise
  what does not hold (`type-system.md` §32.6). The program then panics where it said it could not; its checks are all
  still there.
- **Deadlock** is possible in safe code (`type-system.md` §32.4).
- **A path dependency has no hash** (`tooling.md` §4.3): it is whatever is in the directory when the build runs.
- **A lock written before ADR 0435 does not cover all of a dependency's C** (`tooling.md` §4.3): its `hash` is of the
  manifest, the `.cee` sources and the files `c` names. A header they include, a `.c` file another includes, or a
  library in the checkout, changed in the package cache after it was fetched, is noticed (N0325) only through `files`,
  which `ceesafec fetch` adds.
- **`ceesafec fetch` trusts the package cache**: it writes the lock's hashes of a git dependency from the checkout that
  is there. A file changed in the cache before the fetch is locked as it is.
- **A C flag the build adds** (`--cflag`, `tooling.md`) goes to the C compiler as given. One that breaks the rules
  the generated C is written for (`c-backend.md` §1), `-ffast-math` for one, is accepted without a word.

### 4.4 Safe programs that use freed memory

The borrow checker does not follow these, so a program without `unsafe` passes `check` and reads freed memory.
`tools/ownership_fuzz.py` has a program for each (`KNOWN`, five). The others of their kind, known since 0.42.1 (ADR 0131 §10) or
found by the reviews since, are closed: a store by a built-in by ADR 0462 §2.1, one through a handle inside a value or through a lent
`StableVector` by ADR 0464, and a closure or a `borrow mut dyn` that is called again after a call of it stored, with an `async move`
closure that keeps a view of what it owns, by ADR 0471; a `borrow mut` taken in a loop and kept, which left two live at once in
every release from 0.42.1 to 0.95.142, by `lifetimes.md` §5.

- **A value whose `drop` changes what its `borrow mut` refers to, overwritten while a view is live** (found by the third
  review of the loop rule of `lifetimes.md` §5; older than it): `var last = Closing { s: borrow mut s }; let v = s.view();
  last = …;` is accepted, and the `drop` of the old value, which the assignment runs, changes `s` under `v`. The end of
  such a value's storage is a use of its loans (type-system.md §25.7 rule 6); the overwrite of a whole local is not
  taken for one.
- **A view got through a shared reference that a function made of its own handle** (the same review; since 0.95.141, a rule of
  ADR 0464 for plain types): a function, a method or a closure that keeps `w.s.view()[1..]`, or a view got through
  `let o: borrow Own = w.s`, a `match` payload or a `for` variable, in what `w` refers to. The view is taken for one that no longer
  needs `w`, so a second call, or a change of `w`, is not refused. Without the slice or the named reference it is (N0241).
- **What a bound's method stores in generic code** (ADR 0462 §1, ADR 0464 §2.5): a type parameter with a method that stores
  through the value, or one that stands for a `borrow mut`, a `SliceMut` or a value that holds one. The generic function may bring
  it together with a borrow that the method then stores, or call the method again after it stored a view of what it changes,
  itself or through a `dyn` that it makes of the value (ADR 0471 §1.2, §8), and neither the function nor its instance is told.

A program is not affected by the first if no type of it has a `drop` that writes through a `borrow mut` it holds. It is not
affected by the second if no function of it stores, through what an argument holds, a view of what that argument refers to
(`check --dump-stores` prints `lends of taken handles`). It is not affected by the third if it gives generic code no type
argument which holds a `borrow mut`, a `SliceMut` or a lent `StableVector` of something that can hold a borrow.

## 5. Using this page

- A reviewer of a package reads its `unsafe` blocks, its `extern "C"` declarations, its `.c` files and whether its
  manifest says `trusted = true`: those are the package's additions to §3. `ceesafec audit` lists them, for the package
  and for each package of its lock (`tooling.md` §14).
- A report of a program that is checked, has no `unsafe` or C of its own, and still shows one of §2's memory
  errors is a fault in something §3 lists. It is fixed there, and if it cannot be fixed at once it is listed in §4.

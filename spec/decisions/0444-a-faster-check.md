# ADR 0444 — A faster `check`: repeated work removed, whole records used, then results kept per function

- Status: **Accepted** by the owner, 2026-12-25 ("I accept ADR 0444 as recommended"), with §4 answered as recommended.
  Stages A and B are built (§6); stage C is dropped (§6.3).
  Phase 4, item 3 of `ASSURANCE_ROADMAP.md`. The figures marked "tried" come from a throwaway copy (§1.4).
- Scope: `src/check/`, `src/nir/`, `src/host/package_check.cee`, `record_cache.cee`; tooling.md §4.4 and §4.4.1.
  Extends ADR 0082 (stage D, interface records). No change to the language, to a diagnostic or to the C emitted.

## 1. Context

### 1.1 What a check costs

Measured on 2026-12-25 on macOS arm64 (8 cores, shared with other work, so user CPU is what to compare), `ceesafec`
0.95.123 built from 348d9d3f, `ceesafec check` with every dependency's record already made:

| Package | Lines under `src/` | User CPU | Peak memory |
|---|---|---|---|
| Laravel port | 100,467 | 30.9 s | 1,387 MB |
| `ceesafec` itself | 161,929 | 6.0 s | 412 MB |
| `nats_core` | 113,488 | 4.3 s | 309 MB |
| editor (`app`) | 49,527 | 4.3 s | 277 MB |
| `httpserver` | 6,809 | 0.6 s | 89 MB |

A second run costs the same as the first: records save the work of *dependencies*, and nothing is kept for the package
being edited.

### 1.2 Where it goes

A sampling profile of each run found causes that are not the checking itself:

1. **The initialisation states** (`computeInit`, `src/nir/move_paths.cee`). The state before every statement is copied,
   each copy four growing vectors, though most statements change nothing. 36 to 44% of `ceesafec`'s and `nats_core`'s
   check.
2. **`recordedInterface`** (`src/check/same_name_methods.cee`) searches a list of every call made through a bound, in
   the whole program, at each method call. Quadratic, and about half of Laravel's check.
3. **Smaller searches**: a type's methods among all impls' methods (`implMethodFor`, `chooseImplMethod`), a struct's
   functions by name, a file's imports among all files' (`visiblePackageItem`), and the walk that asks whether a type
   holds a `RefCell` guard, begun again for each type (`holdsCellGuard`, 10% of what is left of Laravel's).
4. **Ownership checks of a recorded dependency's kept bodies.** Its generic and async bodies are lowered again for the
   dependent, which is needed, and then go through the move and borrow checks again, which the record already covers.

### 1.3 Why records do not help Laravel

Laravel's record is *opaque*: dependents ignore it and check all of Laravel. One `embed`, or one body that makes a
`dyn` table of an interface with an async method, makes the whole package so (ADR 0082 §8.2). An application that
depends on Laravel therefore pays for all of it on every check: 20.2 s for a three-line program.

### 1.4 What was tried

Causes 1 to 4 were changed in a throwaway copy (16 files, about 220 lines). User CPU:

| Package | Now | Causes 1–4 removed |
|---|---|---|
| Laravel port | 30.9 s | **12.9 s** |
| `ceesafec` itself | 6.0 s | **3.2 s** |
| `nats_core` | 4.3 s | **2.5 s** |
| editor (`app`) | 4.3 s | **1.8 s** |
| three lines that depend on Laravel | 20.2 s | 9.2 s |
| the same, Laravel's opaque mark ignored | | **4.4 s** |

The copy with causes 1 to 4 removed passes the 545 programs of `check-fail`, and emits the same C for `ceesafec` as
the compiler it was made from, byte for byte. Its peak memory is higher for `ceesafec` (607 MB against 412) and
`nats_core` (474 against 309): the cause was not looked for. The last row ignores a mark that is there for soundness,
so it says what §2.2 can reach and is not a change to make.

With those causes gone, a check divides so:

| | Read, parse, declare | Types of bodies | Lowering | Ownership and drops | Effects |
|---|---|---|---|---|---|
| Laravel port | 9% | 28% | 6% | 47% | 4% |
| editor (`app`) | 19% | 11% | 6% | 56% | 8% |
| `nats_core` | 13% | 5% | 3% | 71% | 9% |

(The rest is unassigned.) So results kept per function could save most of a check, and could not bring Laravel's
under about a second: reading, parsing and declaring it is 1.1 s. Rattle's "under 100 ms from edit to binary" is not a
goal here.

## 2. Proposal

Three stages, each useful alone and released alone.

### 2.1 Stage A: remove the repeated work

- `InitState` is one block of words; a state is stored once and shared by the statements that do not change it.
- The calls through bounds, the impls' methods, the structs' functions and the files' imports are found through maps,
  which give the first entry in declaration order, as the searches do.
- Whether a type holds a guard is remembered for the types met on the way. For recursive types an answer is remembered
  only once the walk that began it is complete.
- The move, `@linear` and borrow checks skip a function whose file comes from a valid record.
- The higher peak memory is explained and brought back to within 10% of today's, or the ADR says why not.
- **So that it stays so:** `tools/check_scaling.py`, in the contract suite, generates one program at two sizes for each
  shape that was quadratic (calls through bounds, impls, functions of one struct, imports, statements in a function)
  and fails when twice the size takes more than three times the CPU.

### 2.2 Stage B: a record is not opaque as a whole

- **`embed`**: the record's key takes the digest of each embedded file. A changed file is then a changed key, and the
  package is not opaque.
- **`dyn` tables of interfaces with async methods**: the record lists each one a skipped body makes, by the type and
  the interface, and the dependent makes the same tables before it checks recursion through `await` (N0343) and frame
  sizes (N0406).
- What still cannot be recorded leaves only that function's body to be checked by dependents.

### 2.3 Stage C: results kept for the package being edited

A function whose text and surroundings did not change is not checked again.

- **What is kept**, in one file per package beside the records, for each ordinary function (what `keepsBody` skips) and
  each non-generic async function that gave **no** diagnostic, warnings included: that it passed, and what its body
  gives the rest of the program: its own operations and calls (for the effects, `@neverPanics` and recursion through
  `await`, whose fixed points run again over everything), the instances it asks for, the `dyn` tables and coercions it
  makes, and the items it names (for unused code).
- **The key** of an entry: the function's tokens; the package's interface hash and its dependencies' (ADR 0082 §8.5:
  every token but those of skipped bodies); the profile, the target and the compiler's identity. An edit inside one
  body checks that body. An edit to a signature, a type, a constant or a generic body checks the package again: coarse,
  but there is no list of dependencies to get wrong.
- **Never less sound.** A function with a finding, or whose body gives something the entry cannot hold, is not kept.
  `check --whole-program` uses no entry and stays the oracle.
- **The test** is a program that edits: `tools/incremental_check.py` applies random edits (a body, a signature, a type,
  a moved or removed function, one that adds an error, one that takes it back) to packages of the corpus, and requires
  the JSON of a check with entries to be byte for byte that of a check without, after each.
- `build`, `run` and `test` are unchanged: they need every body's code.

Stage C is designed in detail, and its gain measured again, after A and B; if a package of 100,000 lines then gains
less than half, it is not built.

## 3. Alternatives

- **Results kept first, as the roadmap has it.** It would hide causes 1 to 3 on a second run and leave them in every
  first run, every signature edit, CI and `build`, which do the same checks. Stage A helps all of these.
- **The ownership checks on several threads.** They are per function and nearly half of what is left, so Laravel's 13 s
  might become 8 on eight cores. But they share one table of types that they add to, and an agent's machine often runs
  several checks at once. Not now; stage A makes it no harder.
- **A finer key** (the declarations each body names). It would save the re-check after a signature edit, and a missed
  dependency would accept a wrong program. Not before stage C has run for some releases.
- **`check --watch`**, a process that keeps the parsed package. It saves at most the 9 to 19% that the first column
  shows, once stage C exists. Later, if at all.

## 4. Questions for the owner

1. **Build stage A now, and B after it?** Recommended: yes. Both change speed only.
2. **Stage C only after A and B are measured, by the rule in §2.3?** Recommended: yes.
3. **Is it right that an edit to a signature checks the whole package again in stage C?** Recommended: yes, for the
   safety of the simple key.

## 5. How the figures were made

`/usr/bin/time -l ceesafec check`, a warm run after one not counted, with a `$CEESAFE_HOME` of its own;
`sample <pid> 60 2` for the profiles, on a compiler built with `--cflag -g`. "Three lines that depend on Laravel" is a
package with an empty `main`, Laravel by path, and Laravel's own `[patch]` table. The load of the computer was between 6
and 50 during the runs.

## 6. As built

### 6.1 Stage A (2026-12-25)

User CPU of a warm check, before and after, one after the other on a computer shared with other work:

| Package | Before | After |
|---|---|---|
| Laravel port (944b43e) | 32.9 s | **10.0 s** |
| `ceesafec` (348d9d3f) | 7.4 s | **2.1 s** |
| `nats_core` | 5.3 s | **1.8 s** |
| editor (`app`) | 4.5 s | **1.5 s** |
| three lines that depend on Laravel | 22.6 s | 7.5 s |

- More than §2.1 lists, each found by a profile or by the new test. The borrow check's liveness (`computeLiveness`)
  finds what each statement does once, and keeps the positions' sets only when the blocks' are final; it was the
  largest part left. Also indexed: impls by interface and type, a type's bound methods, a struct's member names, the
  `@noncopy` declarations, and the locals a function assigns.
- **Memory.** The try-out kept a state for every visit of a block, which explains its higher peak. States are now kept in
  one block of words, once the analysis has settled. The peak footprint is the same for Laravel (1,722 MB); for `ceesafec`
  it is 454 MB against 381, of which 46 MB or more are empty blocks that macOS's allocator keeps: the memory in use is
  lower (350 MB against 402, by `vmmap`).
- **The scaling test** compares a size with four times that, and allows 6 times the CPU: at twice the size the constant
  part hid what is quadratic. Its shapes are calls through bounds, impls, functions of a struct, and imports; they take
  3.9 to 4.2 times. The compiler before takes 9.5, 11.5 and 9.8 times for the first three. For imports it takes 5.5,
  so that shape guards less. A function's own statements are not a shape: its states are bits per statement, so one
  function of 80,000 statements takes 9 times one of 20,000 (0.4 s).
- **One diagnostic changed**, against "no change to a diagnostic": N0405 looked for a guard at most 16 types deep, a limit
  that an answer kept per type cannot have. It now finds one at any depth (`check-pass/refcell-await-deep.cee`).
- **Checked:** the JSON reports of the 599 programs of `check-fail` and `check-pass`, and of Laravel, are byte for byte
  those of the compiler before; so is the C of `ceesafec` (1,163,475 lines) and of the editor (775,680 lines).

### 6.2 Stage B (2026-12-25)

The three lines that depend on Laravel: 7.5 s after stage A, **4.4 to 4.8 s** now, what §1.4's try-out gave with the
mark ignored. Laravel's record names 21 of its 4,673 recorded bodies as checked by dependents, and lists four files.

- **Bodies, not tables.** §2.2 has the record list each `dyn` table by its type and interface. Instead the record names
  the body that makes one (`RecordedEffects.kept`), and dependents check that body, which makes the table again. A type
  then needs no written form that another check could read wrongly, and `async fn(…)` values and closures need nothing
  of their own. For 21 bodies the cost is not measurable.
- **Embedded files are checked, not keyed.** §2.2 puts their digests in the record's key. The key is computed before the
  check that finds which files are embedded, so the record lists them and is used only while each reads the same. The
  interface hash covers the list, so they are in the key of every dependent, as intended.
- **A defect it repairs.** A table made in a generic instance that only a skipped body needs did not make the record
  opaque, as a table made in the body itself did. `check` then reported nothing for recursion through `await` that
  `check --whole-program` and `build` refuse with N0343. A body is now named also for what its instances and closures
  make (`keepProgramBodies`). `package_tests.py` §57 has both forms, and the `async fn(…)` value.
- **The record format is 4**: records made before are misses, once.
- **Checked:** the reports of `check-fail`, `check-pass` and Laravel and the C of `ceesafec` and the editor are those of
  the compiler before both stages, but for the program added with N0405's depth.

### 6.3 What is left for stage C

The best stage C could do for Laravel is what its dependents already get: its bodies skipped and its declarations kept.
That is 4.4 s of the 10.0 s, a saving of 55% before any cost of reading and writing the entries, and only for an edit
inside one body. By §2.3's rule (at least half), it is at the line at best. **Dropped** by the owner,
2026-12-25.

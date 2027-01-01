# ADR 0082 — Separate compilation at scale: units that never merge, per-unit preludes, parallel and cached builds, per-package check

- Status: **Accepted** by the owner, 2026-11-09 ("Accept all ADRs as recommended": every question for the owner answered as recommended), the day it was proposed. Raised by the Bun port's M0 (`~/dev/CeeSafeApps/bun/ROADMAP.md` §3, M0). Its compiler
  scale test (`~/dev/CeeSafeApps/bun/analysis/scale/README.md`, findings 3 and 4; `scale_test.py`) found that the C step,
  not ceesafec, now bounds a Bun-sized build, and that `--split` does not yet help. The evidence: that README's
  measurements (Mac, 8 cores, Apple clang 21; hanan, Debian 12 x86-64, 12 cores, gcc 12.2); probes compiled on
  2026-11-09 with `~/dev/CeeSafe/out/ceesafec` 0.24.2 built from `fe4d0ca` (Mac), kept in
  `~/dev/CeeSafeApps/bun/analysis/adr-evidence/0082/` (below, `evidence/`); and counts of Bun 1.4.4 (`bun-v1.4.4`,
  `38afee6c84fc`) made by a small script (`evidence/bun_files2.py`, run with `python3 -I`) that groups every `.rs`
  file under the nearest `Cargo.toml`. The generated 100k program was not kept: `analysis/scale/scale_test.py`
  regenerates it.
- Release: stage A ships in 0.24.3, with ADR 0081's diagnostics and the bug of §4. Stages B–F are tooling work, with
  no language change, that can land with any later release; D first. **Stage D is implemented** (branch `impl/0082d`,
  2026-11-10, released in 0.28.0): per-package `check` with interface records and `check --all` (§8). **Stage B's
  preludes (§2.2) are implemented** (2026-11-24, branch `dx/roadmap-phase0`, released in 0.95.8; §9), and **its content
  names and stage F's `--lto`** (§10); per-package instances (§2.3) are not.
- Scope: c-backend.md §2.1 (names), §2.4 (split output), §7 (location tables); tooling.md §4.4 (commands), §5.1 (the
  JSON diagnostics), §8.3 (flags); type-system.md §32.1 (effects across packages); the C backend (`c_split.cee`,
  `c_skeleton.cee`, `c_names.cee`, `c_program.cee`, `c_backend.cee`), closure-call specialisation's variant names, the
  checker's package loop, and `src/host/build.cee`, `toolchain.cee`. **Extends** ADR 0022 (it is OD-29's second step,
  which ADR 0022 §1 left for later) and **amends** ADR 0013 D4 (building stays one program, but its C and its checking
  become per package). No language change.

## 1. Context

### 1.1 What M0 measured

| Lines | C | One `main.c`, one core | `--split`, 8 jobs by hand |
|---|---|---|---|
| 304,176 (Mac) | 109.5 MB | 134.9 s, 1.7 GB | 30.9 s emit + 68.9 s cc (199.6 s CPU) |
| 304,176 (hanan, fixed compiler) | same program | 225 s (222 CPU-s) | 12 units, 12 jobs: 292 s wall, 2,353 CPU-s |
| 707,469 (hanan, release 0.24.2) | 255.4 MB | 1,287 s, 7.9 GB; gcc turns off column tracking | not run |

On hanan with gcc, today's split output compiled in parallel is **slower** than one file: each of the 12 units parses
the 54.7 MB `ceesafe_program.h` (§1.2.4), so the CPU time is ten times one file's. The shared header must go. A
Bun-sized port is about 1.7M lines in about 120 packages: one C file of about 540 MB on one core.

### 1.2 Why `--split` does not scale yet

1. **Serial.** `compileExecutable` (`src/host/toolchain.cee:235`) puts every C file on one compiler command line
   (`:291–295`). clang and gcc compile them one after another. The scale test got its 8-way speed-up only by running
   `xargs -P` itself (`scale_test.py:267–286`). Only a package's own C files (ADR 0047 §3.3, `compileSeparate`, `:120`)
   get separate objects, still one at a time.
2. **Units merge.** `nameUnits` (`src/backend/c_split.cee:72–100`) adds directories to a file's stem until names
   differ. A dependency's file path is its path inside its package's sources, with no package, so `alpha/src/util.cee`
   and `beta/src/util.cee` never differ. After depth 32 the loop gives up silently (`:93`), and `unitOf` (`:103`) sends
   both files' functions into one `util.c`. The probe `evidence/p1` (two libraries, each with `util.cee` and
   `lib.cee`) gives `util.c` holding `ceeF_alpha_helper` and `ceeF_beta_helper`, and `lib.c` both `run`s. At 100k lines
   (generated with `scale_test.generate`), 833 source files became **8** units; at 300k, 2,500 became 12. c-backend.md
   §2.4 promises one unit per source file.
3. **The same ambiguity reaches people.** The location table names both files `"util.cee"` (`cee_file_3`, `cee_file_5`
   in the probe's header), so a panic cannot say which package it is in. `check --diagnostics-format=json` reports an
   error in `beta/src/util.cee` as `"file":"util.cee"` too: an agent cannot tell which of 120 packages to open.
4. **One header for everything.** `ceesafe_program.h` holds every type, prototype, `dyn` table, location constant and
   `static inline` per-type helper (c-backend.md §2.4; `c_skeleton.cee:301–302`), and every unit includes it. At 100k
   lines it is 17.7 MB of 36.5 MB of C, with 40,162 lines that start `static inline`. **clang -O2 takes 1.20 s to
   compile a unit that only includes it** (Mac). With one unit per file, as §2.4 intends, that is 833 × 1.2 s ≈ 1,000
   CPU seconds of header alone, against about 37 s of C compile for the whole program as one file (52.0 s build less
   15.0 s emit, release 0.24.2). The cost is units × program
   size: quadratic. At 300k lines the header is 54.7 MB.
5. **Global numbering.** Several C names are numbered across the whole program: closure bodies `ceeCB_<id>` and async
   instances `ceeAS<index>_` (`c_names.cee:470–482`), variants `ceeXS<n>_` from a per-callee counter in worklist order
   (`src/nir/closure_specialisation.cee:53–60`), location constants `ceeL_<n>` and file ids `cee_file_<id>`
   (`c_program.cee:566–582`), long literals `ceeLS_<k>`. A closure added in one package renumbers the C of every
   package after it, so no cache could ever hit. Generic instances and per-type helpers are already named from their
   content (`ceeG_<len><name><mangled arguments>`, `ceeVP_VUu64S10SystemHeap`).

### 1.3 Checking

`ceesafec check` in a package checks it **with all its dependencies, as one program** (ADR 0013 D4). In the 100k
program, checking the leaf `p000` takes 0.05 s, but `p119`, whose lock lists 110 dependencies, takes 1.35 s, more
than `app` (1.12 s). Parsing all 833 files takes 0.14 s. The work is the checking, and every agent pays the whole
program on every check. Bun's own rewrite used `cargo check` per crate as its work queue (ROADMAP.md §1).

### 1.4 Bun's shape (measured; `bun_files2.py`)

- 129 crates with Rust code, 3,248 `.rs` files; median 4 files per crate, the largest `src/runtime` with 470.
- 766 files share their file name with another file: 126 `lib.rs`, 91 `mod.rs`, 38 `error.rs`
  (`src/dotenv/error.rs`, `src/watcher/error.rs`, `src/sql_jsc/error.rs`). 239 clash inside one crate.
- 10,226 `#[inline]` or `#[inline(always)]` attributes, for example `src/collections/hive_array.rs:60`:
  `#[inline] pub(crate) fn is_set(&self, index: usize) -> bool`. 8,340 functions with type or lifetime parameters
  (regex `\bfn\s+\w+\s*<`); `ArrayHashMap<K, V>`
  (`src/collections/array_hash_map.rs:382`) is named in 22 crates.
- Bun's release build makes each crate one ThinLTO unit and runs LTO over all of them at the link, because without it
  there is "NO cross-crate inlining beyond `#[inline]`-annotated leaf fns" (`upstream/Cargo.toml:136–145`).

### 1.5 Which analyses are whole-program today

| Analysis | Where | Scope | Per package? |
|---|---|---|---|
| type, move, borrow checks | `src/check/`, `src/nir/passes.cee` | per function; generic code checked once (type-system.md §20.4) | yes, given the dependencies' declarations |
| effect inference | type-system.md §32.1 | "inferred over the whole package", fixed point | yes, given each dependency function's inferred effects |
| instance checks (N0222) | §20.4 | per instance | in the package that instantiates |
| closure-call specialisation | `closure_specialisation.cee` | per function; variants of callees anywhere | yes, if a variant of another package's function is made in the caller's package |
| check elimination | `check_elimination.cee:458–511` | per function | yes, as is |
| placement | `placement.cee`; memory-model.md §5.1 | per function | yes, as is |
| used library functions | `c_program.cee:337`, `usedLibrary` | reachability over the program | the union of each package's needs |
| generic and async instances | `unitOf`, all into `ceesafe_instances.c` | program | per package (§2.3) |
| `dyn` tables, per-type helpers | `c_dyn.cee:150`, `c_helpers.cee` | program, in the header | per unit that uses them |
| async frames through `dyn I` | `c_async.cee:353`, `dynFrameParts`; type-system.md §40.1 | the union of the frames of every type coerced to `dyn I` anywhere in the program | **no**: a program-level input to each package that awaits through `dyn I` (§2.7) |
| runtime file selection | `c_backend.cee:132–180` | a search of all the C | the union of each package's needs |
| the trial emission | `c_backend.cee:83–123` | the program, twice | per unit |

Nothing whole-program decides *what a program does*: every analysis that does is per function or per package. What is
whole-program is naming, placement of shared code, reachability, and one layout: an async frame through `dyn I`, which
a coercion in any package can grow. That is what makes this ADR possible without a language change, provided the
build tracks that one layout (§2.7).

## 2. Proposal

### 2.1 Units that never merge

- A unit is one CeeSafe source file, at `c/<package>/<path in the package>.c` in the build directory:
  `c/alpha/src/util.c`, `c/beta/src/util.c`. Package names are unique in a build (ADR 0013 D1) and paths are unique
  in a package, so two units never share a path. The embedded libraries are packages `core`, `std`, `kernel`; a build
  of files without a manifest is the package `--program`. (In a build of files two files can still map to one path:
  §7 says how they are told apart.)
- Program-level files stay at the top: `ceesafe_main.c` (C's `main`, callbacks, `@export` constants), the runtime.
- Two unit paths that differ only in letter case are an error at `build --split`, **N0363** (new), since macOS and
  Windows file systems would merge them.
- The location table, `#line` and panics name a dependency's file by its package: `alpha/src/util.cee`. The JSON
  diagnostics gain `"package"` (tooling.md §5.1 allows new fields within version 1), and `file` is the path from the
  current directory (`../alpha/src/util.cee`), so it can be opened (Question 6).

### 2.2 Per-unit preludes instead of one header

Each unit starts with `#include "ceesafe/rt.h"` and a **prelude** holding exactly what its functions use, transitively:
the types it names and those they contain by value; prototypes of the functions it calls or takes the address of;
the per-type helpers it calls; the `dyn` tables it coerces to; its own location constants and file names. The order
is the program's one deterministic order, filtered. `ceesafe_program.h` goes away in split mode, except for the
`#define`s that rename external symbols with the program's name (ADR 0022 §3.2), which every unit still includes.

- **Per-type helpers stay `static inline`**, copied into each unit that uses one. ADR 0022 §6 measured 1.7–1.9× slower
  `vector-growth` and `string-building` when they left the header. Their names are mangled from their type, so copies
  are identical text and, being internal, never collide.
- A struct defined in several units is the same text in each: compatible types across translation units (C11
  §6.2.7). So type names, generic type instances included (`ceeT_7Grouped1Lusize5_`), stay program-wide content
  names, **never** named per package (§2.3): a `ceeT_` struct passed between two packages' units must have the same tag
  in both.
- The prelude is text inside the unit, not a separate header: one generated input per compiler run, so a unit's hash,
  with the `@header` files it includes, is the key of its object (§2.6).
- **Content names.** Every C name becomes a function of what it names, never of a program-wide counter:
  `ceeCB_<enclosing function's name>_<k>` (the k-th closure written in it), `ceeAS_<original>_<mangled bindings>`,
  `ceeXS_<callee>_<mangled bound bodies>`; `ceeL_<n>`, `cee_file_<n>` and `ceeLS_<k>` numbered within their unit.

### 2.3 Generic instances, variants and library code

- **Instantiated in the using package** (Rust's default). Each package has `c/<package>/ceesafe_instances.c` holding
  the generic and async instances, and the closure variants of other packages' functions, that its own code needs,
  named with that package, length-prefixed like the rest of the name: `ceeG_<len><package>_<len><name><mangled
  arguments>`, the same for `ceeAS_` and `ceeXS_`. The arguments keep today's mangling, value arguments included
  (ADR 0083's `L<type><value>_`): `run<true>` used in `alpha` is `ceeG_5alpha_3run1Lbool1_`, still prefix-free. Two
  packages that both use `ArrayHashMap<K, V>.put` for the same `K`, `V` each have a copy under its own name: no
  duplicate symbols, no weak linkage (MSVC's C has none for functions), and a package's C depends only on its own
  sources and its dependencies' interfaces. Only functions are named per package; types are not (§2.2). The cost is
  code size. The linker's identical-code folding can recover it: `-Wl,--icf=safe` with lld, which folds only
  functions whose address is not taken (from clang's address-significance tables), so function-pointer comparisons
  stay true; `--icf=all` would break them. §5 measures it.
- A variant of a function of the same package goes in that function's unit, as today.
- **Library code** (non-generic functions of `core`, `std`): their own units, holding the union of the functions each
  package reaches. Each package records what it reaches (§2.7), so the union is cheap and deterministic. Runtime
  files are chosen by the union of each unit's needs instead of a search of all the C.
- **Not now:** reusing an instance a dependency already defines (Rust's `share-generics`). It saves code, but moves
  an instance's home whenever a dependency stops using it. It can follow, measured, without changing this layout.

### 2.4 Inlining across units

A call from one unit to a CeeSafe function in another is not inlined without LTO. One `main.c` inlined everything,
so a mechanical Bun port, which leans on 10,226 `#[inline]` hints, would slow down. The sharpest case is small
functions called from other packages, above all ADR 0081 §2.4's safe C wrappers (about 1,000 one-line CeeSafe
functions, each calling an extern in `unsafe`, defined in the package that owns the C library): without LTO every
call to one becomes a real call to a call.
- **`build --lto`**: `-flto=thin` (clang), `-flto=auto` (gcc), `/GL` and `/LTCG` (MSVC), at compile and link. It is
  how Bun builds its release, and it keeps parallel compiles. Off by default; Bun's release builds turn it on.
- No `@inline` attribute here: it is a language change (today N0290) and would get its own ADR if the measurements
  of §5 show split + LTO is not enough.

### 2.5 Parallel compilation: `--jobs N`

`build` compiles each unit to its own object, at most `N` at once (default: the number of CPUs), then links the
objects **in the order of their unit paths**, bytewise. Diagnostics from the C compiler are printed in that order too,
whatever finishes first. `--jobs 1` is today's order. The host already starts processes; the jobs follow
`ceesafec test --jobs` (ADR 0049).

### 2.6 The object cache

- An object's key is a SHA-256 of: the unit's text; ceesafec's banner; the C compiler's path and its `--version`
  output; every flag; the target; and the contents of every header the unit reads besides the runtime's (the `@header`
  files, c-backend.md §2.3, and what they include). As in ccache's direct mode, a miss compiles with the compiler's
  dependency list (`-MD`; MSVC `/showIncludes`) and stores the list with the entry; a lookup hashes the listed files
  again, and any that changed or vanished is a miss. A changed header with the same unit text never reuses an object.
  A hit copies the object; a miss compiles and stores it.
- The cache is content-addressed, under `$CEESAFE_HOME/cache/objects/` (Question 5). An entry is written to a temporary
  name and renamed, so agents that build at once can share it: two writers of one key write the same bytes, and a
  reader never sees half a file. An entry that cannot be read is a miss.
- Each `build` works in its own temporary directory and renames its output into `out/` at the end, so two agents
  building the same package do not overwrite each other's C.
- The cache never changes output: the C is generated in full on every build and is byte-identical; only the C
  compiler's run is skipped.

### 2.7 Per-package checking with interface records

- **An interface record** is what a dependent needs from a package that its sources cannot give cheaply: whether it
  checked without errors; the inferred effects (§32.1) of every function another package can reach (public items, and
  internal ones a public generic body calls); what it reaches in the libraries; the instances and variants it needs
  from others; the coercions to `dyn I` it makes, with each impl's async frame size, and the `dyn I` async methods it
  awaits. Declarations and bodies are **not** serialised: they are parsed again from the package's sources (0.14 s
  for 100k lines), so there is no second format of the language to keep in step.
- Its key is a SHA-256 of the package's sources and manifest, ceesafec's banner, the profile, and its dependencies'
  **interface hashes**. Its own interface hash covers its declarations, effects and coercions to `dyn`, and every
  body a dependent compiles into its own C: generic bodies, the bodies of functions with a closure parameter
  (dependents build `ceeXS_` variants of them, §2.3) and of async functions (dependents build `ceeAS_` instances). A
  change inside any other non-generic body does not invalidate its dependents.
- **Async frames through `dyn I`** are the one layout that depends on the whole program (§1.5): the frame `ceeAF_` of
  `I.m` is the union of the frames of every type coerced to `dyn I` in any package. A build computes these sizes from
  all the records (a cheap union), and a package's C depends on the sizes of the `dyn I` methods it awaits as on its
  dependencies' interface hashes: a coercion added in another package re-emits every package that awaits through that
  `dyn I`, even when no interface record it depends on changed. The frame is in the unit's prelude, so the object
  cache (§2.6) sees the change in the unit's text.
- `ceesafec check` in a package fully checks that package; each dependency comes from its record, checked and
  recorded first if missing. A dependency with errors is one diagnostic, at its line in the manifest. Records live
  beside the objects, with the same atomic writes.
- **`ceesafec check --all`**: every package of the lock, in dependency order, with up to `--jobs` independent ones
  at once; one JSON document whose diagnostics are sorted by package, file and position, with a `"packages"` summary
  (name, errors, warnings). This is the work queue for many agents.
- **Safety stays whole-program.** `build` links only packages whose record says "checked" for this compiler and these
  inputs; any doubt is a recheck. A record is a cache of a result ceesafec proved, never a promise from outside.
  `$CEESAFE_HOME` is per user: ceesafec creates its cache with mode 0700 and ignores (as a miss) any record or object
  not owned by the user or writable by group or others. Sharing is between that user's agents only; a process running
  as the same user could as well replace ceesafec itself.

### 2.8 The staged plan

| Stage | What | Needs | Measured by |
|---|---|---|---|
| A | §2.1 naming and package paths; §2.5 `--jobs` | — | 300k split units = files; C step ≤ the hand-run 69 s |
| B | §2.2 preludes and content names; §2.3 per-package instances | A | header bytes per unit; CPU of a split build ≤ 1.5 × one file |
| C | §2.6 object cache | B | one-body change at 700k: one unit (and maybe its package's instances) recompiled |
| D | §2.7 interface records; `check --all` | A's paths | leaf-package check < 1 s at 1.5M; JSON grouped |
| E | per-package C generation: emit only packages whose record, dependencies' interface hashes or awaited `dyn` frame sizes changed; drop the trial pass per unit | B, D | rebuild after a one-file change at 1.5M < 30 s |
| F | §2.4 `--lto`; then decide `share-generics` and `@inline` | B | `benchmarks/run.py`: split + LTO within 5% of one file |

Stage A ships in 0.24.3. B–F are tooling work, not language, and can land with any later release (0.25.0–0.27.0
carry the other ADRs of this set); D comes first, because the next M0 item, the agents' work queue, needs it, then B
and C. Split output becomes the default for package builds after B (Question 2).

## 3. Alternatives considered

- **One unit per package.** Inlines within a package and has 120 units, not 3,000. But `src/runtime` alone would be a
  unit of about 200,000 lines: one core again, and any change recompiles it. Per file, with LTO for release, is what
  Bun's own build approximates.
- **Fix the names only and keep one header.** Restores 3,000 units, each paying the whole header: 1.2 s per unit at
  100k lines, growing with the program (§1.2.4). It makes the split build slower than one file: on hanan, 12 units
  of the 300k program already take 292 s and 2,353 CPU-s against one file's 225 s (§1.1).
- **Precompiled headers.** clang and gcc each have a format, MSVC another; they are tied to the exact compiler build,
  cannot hold `static inline` copies cheaply across many units, and leave determinism to the C compiler.
- **One home for each instance** (the first package, in a fixed order, that uses it), or **weak symbols.** A home
  moves when a use is added elsewhere, rebuilding unrelated packages; weak functions do not exist in MSVC's C, and a
  stale object with an old weak body would link silently.
- **Helpers out of line, in one unit.** Measured 1.7–1.9× slower (ADR 0022 §6).
- **A serialised interface (HIR or a "header" language).** Faster to load, but a second representation of the
  language for every change to keep exact. Parsing is cheap; checking is what the record saves.
- **Leave caching to `ccache` and the build system.** It would cache objects, but cannot see packages, interfaces or
  effects, so it cannot make `check` per package, and every agent would need it set up.

## 4. Not in this ADR

- `@inline` or any other inlining control in the language (§2.4).
- Sharing instances between packages (`share-generics`, §2.3), and the instance unit split by size.
- One C symbol declared in several packages: ADR 0081.
- Separate compilation for CosmoOS's kernel images: their own build keeps passing `--split` and flags, unchanged.
- The language server's per-package checking: it can use the records once D lands.
- **A bug found while probing, to fix on its own (0.24.3, with stage A):** explicit type arguments on a call through a package are ignored.
  In `evidence/p1`, `alpha.twice<u64>(5, inc)` fails with N0205 "expected 'fn(i32) -> i32'", and
  `let a: u64 = alpha.pick<u64>(1, 2, true);` with "expected 'u64', found 'i32'"; in one file, `twice<u64>(5, inc)`
  checks. Bun writes such calls everywhere (`crate::f::<T>()`).

## 5. Testing

- **Contract tests (proposed):**
  - two packages with the same file names, and one with `a/mod.cee` and `b/mod.cee`: one unit per file, named by
    package path; a case-only clash is N0363;
  - every corpus program built split twice, with `--jobs 1` and `--jobs 8`, cold and warm cache: byte-identical C, and
    the same executable where the linker is deterministic;
  - each unit compiled alone with `-fsyntax-only` and the strict warnings (c-backend.md §1): a prelude that misses
    anything fails here;
  - JSON diagnostics in a dependency carry `"package"` and an openable path; `check --all` against a reviewed file;
  - per-package check against whole-program check: for every package of the corpus and of the scale test, the same
    diagnostics (the whole-program check is the oracle);
  - a stale record (sources changed, compiler banner changed, a dependency's interface changed) is never used; nor
    is a record or object not owned by the user or writable by others;
  - a dependent rebuilt after a change only in a body it compiles itself (a function with a closure parameter, an
    async function): its `ceeXS_` variants and `ceeAS_` instances are regenerated;
  - an `async` call through `dyn I` in package `a`, then a larger impl coerced to `dyn I` in package `b` only: `a` is
    re-emitted with the larger frame, and the program runs under the sanitizers;
  - an `@header` file changed with the same unit text: the object is a miss.
- **Run corpus:** the `clang -O2 split` configuration stays; add `gcc -O2 split --jobs 4` and `clang -O2 split --lto`.
- **Benchmarks:** `benchmarks/run.py` with one file, split, and split + LTO; `vector-growth` and `string-building`
  must stay as fast as one file (ADR 0022 §6). A new one calls, in a hot loop, small functions of another package,
  shaped like ADR 0081 §2.4's safe C wrappers: split without LTO measures what those calls cost, split + LTO must
  match one file.
- **Scale:** `scale_test.py` at 300k, 700k and 1.5M lines, Mac and hanan: build wall and CPU time, peak memory under
  hanan's 12 GB cap, bytes of C per unit, binary size with and without ICF, a one-body rebuild, a leaf `check`.

## 6. Questions for the owner

1. **Unit layout:** one unit per source file at `c/<package>/<path>.c`, never merged, with a case-only clash an
   error? **Proposed: yes.**
2. **Default:** `build` of a package splits by default once stage B lands (`--single-file` keeps one `main.c`;
   single-file builds and CosmoOS's flags unchanged)? This reverses ADR 0022 §3.4's default. **Proposed: yes**: at
   Bun's size one file is 21 minutes on one core.
3. **Instances:** a copy per using package, named with it, rather than one home or weak symbols? **Proposed: yes**;
   sharing from dependencies later, if the binary sizes of §5 ask for it.
4. **`--jobs`:** default the number of CPUs (like `make -j` in a build system, or Cargo), `--jobs 1` serial?
   **Proposed: yes.** Output does not depend on it.
5. **Cache location:** `$CEESAFE_HOME/cache/`, shared by every package and agent on the machine, rather than each
   package's `out/`? **Proposed: `$CEESAFE_HOME`**: entries are content-addressed and safe to share, and a dependency
   checked for one package is then checked for all.
6. **Diagnostic paths:** a dependency's `file` as the path from the current directory, plus `"package"`? It changes
   the text form for dependency files only. **Proposed: yes.**
7. **`--lto`:** opt-in, used by Bun's release builds, not the default? **Proposed: yes**, until §5's benchmarks say
   otherwise.
8. **Order of work:** stages A and D first (the scale test and the agents' queue need them), then B, C, E, F?
   **Proposed: yes.**

## 7. Implementation notes: stage A (2026-11-09, for 0.24.3)

- §2.1 as decided. `nameUnits` (`c_split.cee`) gives each user file the unit `c/<package>/<path in the package>.c`
  from its `SourceText`'s package and path in the package; a build of files is the package `--program`, and a `..` in
  a given path becomes `__`. N0363 is checked in `generateC` before any C is made, at the later of the two files.
- **Identical unit paths** (after review). In a build of files, two files can give one path: files outside the working
  directory are named by their file names (so `/p/util.cee` and `/q/util.cee` are both `c/<program>/util.c`), and
  `../x.cee` and `__/x.cee` are both `c/<program>/__/x.c`. 0.24.3's first build called them N0363, though they do not
  differ in letter case, and 0.24.2 built them. `unitPaths` now gives a path identical to an earlier file's the suffix
  `-2`, `-3`, … before `.c` (`c/util/util-2.c`), the first number no earlier unit has, ignoring case: in the order of
  the files, so deterministic. N0363 stays for paths that differ only in letter case. A package's units cannot be
  identical (§2.1), so its paths never get a suffix.
- **`--jobs` without `--split`** is a usage error (status 2): the C is then compiled in one command, and a `--jobs`
  that did nothing would mislead.
- **The compilers' output.** Each C file's compiler output is printed in the order of the files' paths; an output
  identical to an earlier file's (a bad `--cflag` makes every compile print the same error) is printed once, followed
  by `ceesafec: the C compiler printed the same for N of the C files`. The run corpus is built with `--split --jobs 4`
  at `-O2` in the contract suite, and `package_tests.py` §16 checks through a logging C compiler that each file is
  compiled alone to its own object and the objects are linked, and that a failure's output keeps the paths' order.
- **Exported data in split builds** (found by that configuration; older than stage A). The header renamed every C
  datum with the program's name, `@export` ones too, so C code naming `data_ops` (`ffi/c-data.cee`) failed to link
  with `--split`. An exported static now keeps its C name, as an exported function does (c-backend.md §2.4).
- **The host's temporary directories.** `ceesafe_host_temporary`'s name counter is atomic, since parallel compiles
  (`cl` on Windows) call it from several threads.
- **Debuggers and dependencies** (open). `#line` names a dependency's file `alpha/src/util.cee`, by its package,
  while the C compiler runs in the current directory, which becomes DWARF's `comp_dir`. A debugger therefore finds
  the root package's files (`src/main.cee` from the package's directory) but looks for a dependency's at
  `<current directory>/alpha/src/util.cee`, where it is not, unless pointed at it (`settings set target.source-map`
  in lldb, `directory` in gdb). Emitting the path from the current directory, or an absolute one, would make the C
  depend on where the build runs, which the reproducible C (c-backend.md §2.4, §7) rules out; a later stage fixes it
  (each package's units compiled from its own directory, or a source map in the debug information).
  `ceesafe_program.h` and `ceesafe_instances.c` stay at the top as before (no `ceesafe_main.c` yet: C's `main`,
  callbacks and `@export` constants stay in `ceesafe_instances.c` until stage B's per-package instances).
- A dependency's source path is `<package>/<path in it>` (the location table, `#line`, panics); its diagnostics name
  it by its path from the working directory, and the JSON document gains `"package"` for every file of a package build.
  The root package's paths, and lib/core's and lib/std's (`lib/core/…`), are unchanged.
- §2.5 as decided, with `cl` too: a split build compiles each C file with `-c` (`cl /c /Fo:`, `/FS` with `-g`), at
  most `--jobs` at once on Thread.both workers that each take the next file (the largest first), and links the
  objects in the bytewise order of their paths; the outcomes are joined in that order. The default is the number of
  CPUs (`getconf _NPROCESSORS_ONLN`, `NUMBER_OF_PROCESSORS` on Windows): lib/std has no query for it. On macOS a `-g`
  split build runs `dsymutil` after the link (the debugger check's `split` case found the debug information missing
  without it: it stayed in the removed objects). `--emit obj`
  and builds without `--split` are unchanged.
- **Measured** (Mac, 8 cores, Apple clang 21; the 304,176-line scale program, 821 source files): `build --split --emit
  c` writes 821 units, one per file, plus `ceesafe_instances.c` and three runtime files, in 29.9 s. `build --split
  --jobs 8` takes **698.7 s** wall (3,724.6 s user CPU) and the program prints `300946541`. Stage A's target, a C step
  under the hand-run 69 s, is **not met**: the hand run compiled 12 merged units, and each of today's 825 units parses
  the 54.7 MB `ceesafe_program.h` (§1.2.4), about 4.5 CPU-s each. As §3 predicted for "fix the names only", more units
  make the build slower until stage B's preludes remove the shared header; stage B is what the C step's target needs.

## 8. Implementation notes: stage D (2026-11-10)

§8.1 to §8.4 describe stage D as first built; two adversarial reviews then found a soundness hole, a poisoned cache
and a check up to 7× slower than 0.27.0's, and §8.5 says what replaced it for 0.28.0: where they differ, §8.5 holds.

### 8.1 What was built

- **`check` in a package** checks that package fully, its tests included, and takes each dependency from its
  interface record. A dependency is still parsed and its declarations resolved; its bodies are checked again only
  where a dependent compiles or reads them (`keepsBody`, `src/check/interface_records.cee`): generic code and its
  instances, async functions, functions with a closure or function parameter or `@effectsOf`, `@constant`
  functions, closures, C functions and `dyn` methods. Every other body is skipped: it gets no HIR and no NIR, and its
  inferred effects come from the record (`seedRecordedEffects`). A dependency without a valid record is checked
  first, alone, in **dependency mode** (no tests, no entry function, its files and items named as dependents name
  them), with its own dependencies from their records, level by level, `--jobs` at once. `--whole-program` is the
  check of ADR 0013 D4, kept as the oracle; `--package <name>` checks another package of the lock; `--record` is
  the dependency-mode check, which prints the record (what the parallel checks run).
- **A dependency with errors** is one **N0364** at its line in the manifest, and the package's check stops where the
  whole program's would: a record keeps the stage of its package's first error (parse, types, the per-function
  ownership checks, the instances' checks, later), and the N0364 is added at that stage (`afterNirErrors`), so the
  package's own diagnostics are those of `check --whole-program` in its files.
- **`check --all`** runs each package's own check in its own process, after making the records; one JSON document
  sorted by package, file and position, with a `packages` summary (tooling.md §5.1), or text with a line per package.
- **The record** (`src/host/record_cache.cee`), `$CEESAFE_HOME/cache/records/<package>-<key>.rec`, is a sequence of
  length-prefixed fields: format, key, banner, package, profile, errors, warnings, the stage of the first error,
  opaque, the interface hash, then per skipped function its path in the package, its declaration's offset, its
  effects, and for each of sleep, alloc, suspend and write the explanation from it (the steps' texts, its end, and its
  full length); last, the SHA-256 of the rest. Declarations and bodies are not serialised.
- **The key** is a SHA-256 of the format, the banner, **the executable** (size, modification time, inode), the
  profile, the package's name, manifest and sources with their paths, and the direct dependencies' interface hashes.
  **The interface hash** covers the sources with the skipped bodies left out (their line breaks and last line's
  length kept, so positions after them hold), what the record says (offsets aside), and the dependencies' interface
  hashes: `package_tests.py` §25 checks that a change inside a skipped body leaves a dependent's record valid.
- **Trust**, as §2.7: the directories are made 0700; a record is read from the descriptor whose owner (this user) and
  mode (no group or other write) were checked, in directories that pass the same test; a cut, altered or foreign
  record is a miss; writes go to a new name created exclusively (0600) and are renamed. Any record a check makes is
  also used from memory, so the cache is never needed for correctness.

### 8.2 Departures from §2.7, and why

1. **The record holds what `check` needs, not yet what `build` needs.** It has the effects and the status; not the
   libraries reached, the instances and variants needed, or the coercions to `dyn I` with frame sizes. Those serve
   stage E's per-package C. Instead a package whose skipped bodies make a `dyn` table of an interface with an async
   method, or that embeds a file (whose contents the key does not cover, tooling.md §4.4.1), has an **opaque** record:
   dependents check its bodies, and its own diagnostics, not N0364, say whether it fails. So does a package whose own
   check found errors in such a dependency (its checks may have stopped early).
2. **The key adds the executable's identity** to the banner: builds of one version share a banner, and a record one
   build proved is not the next build's to trust.
3. **Explanations are canonical.** The effect checker's chains (N0295, N0360) named the operation found first by the
   fixed point, which depends on the order functions and packages are visited; a record could not reproduce the
   whole program's. Each function's witness is now the operation with the shortest chain, the first among equals
   (`chooseWitnesses`; type-system.md §32.1). Interface bounds are named from their declaration with their package,
   not by whichever use came first (`interfaceDisplayName`).
4. **Parallel checks are processes, not threads.** Thread.both's threads have the system's default stack (512 KiB on
   macOS), and a dependency with an expression nested 900 deep overflowed it (SIGBUS); a process has the main
   thread's stack and gives its memory back.
5. **Where owners and modes cannot be read** (Windows, systems other than macOS and Linux on arm64 and x86-64), no
   record is read or written; checks then run one after another in one process, each dependency's record used from
   memory. The "not owned by this user" case is not in the tests: it needs a second user; the mode cases are.
6. **`build` is unchanged**: it, `run`, `test` and `fix` still check the whole program and read no record. Using
   records there is stage E's, with the build-side facts of item 1.

### 8.3 Found on the way: four quadratic passes in the checker

Profiling the 1.5M check found the declaration phase quadratic, in the whole program's check as in a package's:
`implRegionsOf` scanned every impl for every function; an impl's overlap check, `implements` and
`attachGenericImpls` scanned every implementation or template; `checkStructRecursion` and `computeCopyAndDrop`
copied their state and revisited every struct after each instantiation; an instance was found by scanning every
struct or enum. Each is now indexed or incremental, with the same diagnostics. The whole program's `check` of `app`
at 1.5M went from 65.8 s to 16.4 s.

### 8.4 Measured

Mac, 8 cores, 16 GB, shared with other work (load averages from 15 to 140 during the runs, so wall times are
approximate; user CPU is steadier). `scale_test.generate` with 120 packages; `p000` is the leaf (no dependency),
`p119` the package with the most (110 in its lock), `app` depends on all. Cold: an empty `$CEESAFE_HOME`; warm: the
same command again.

| Lines | Check | Whole program | Cold | Warm |
|---|---|---|---|---|
| 304,176 | leaf `p000` | 0.06 s | 0.06 s | **0.06 s** |
| 304,176 | `p119` | 2.3 s | 13.4 s wall, 32.4 s CPU (8 jobs) | 0.63 s |
| 304,176 | `app` | 2.7 s, 360 MB | 4.0 s | 0.67 s |
| 304,176 | `check --all` (121 packages) | — | 24.9 s wall, 83 s CPU | 10.1 s wall, 44 s CPU |
| 1,514,176 | leaf `p000` | 0.13 s | 0.13 s | **0.13 s** |
| 1,514,176 | `p119` | 14.6 s, 1.3 GB | 64.6 s wall, 167 s CPU (8 jobs) | 4.0 s, 0.7 GB |
| 1,514,176 | `app` | 16.4 s, 1.25 GB | 23.2 s | 4.4 s |
| 1,514,176 | `check --all` | — | 129 s wall, 418 s CPU | 52.8 s wall, 226 s CPU |

(`p119` cold followed `p000`'s; `app` cold followed `p119`'s, so it made only the records still missing.) Before
§8.3 the same 1.5M program took 53.5 s for `p119`'s whole check, 19.1 s warm, 375 s cold.

- **Stage D's target, a leaf-package check under 1 s at 1.5M, is met**: 0.13 s, cold or warm. The JSON of
  `check --all` is grouped as specified. A package high in the graph pays for parsing and resolving its whole
  closure (1.5M lines: about 1 s hashing and reading, 2 s parsing, the rest declarations), a quarter of the whole
  program's check when warm.
- **`check --all` warm** is about 3× the whole program's check, since each of 121 packages re-parses its closure.
  Caching each package's own report beside its record (keyed also by its tests and the current directory) would
  make it a lookup; not done here.
- The records of all 120 libraries at 300k lines take 4.2 MB.

### 8.5 Revised after two reviews (0.28.0)

The owner's rule: **plain `check` is never meaningfully slower than `check --whole-program`, never accepts what it
rejects, and reports the same whatever the cache holds** (tooling.md §4.4). What changed to meet it, finding by
finding:

- **One check, never a cascade of them.** `check` is now one check of the package and its whole closure, in one
  process. A dependency with a valid record that has no error and is not opaque is taken from it (parsed and
  declared, its skipped bodies not checked); every other one (no record, an opaque record, errors) is checked in full
  in that same check. With no usable cache (Windows, an unknown `fstat` layout, a `$CEESAFE_HOME` that cannot be
  written: review B's 0555 case) or a cold one, that is the whole program's check, at its cost: the review measured
  7× 0.27.0's there, from one dependency-mode check per package, each parsing its closure. The child processes,
  `--jobs` for `check`, and `checkInProcesses` are gone, and with them review A's `argv[0]`/`PATH` spawn (A3).
- **N0364 for every failed package of the closure** (A1, critical). A package with errors is never taken from a
  record: it is checked in full, so its errors are found at the stage they occur, and the report replaces each
  failed package's diagnostics with one N0364 at the line of the root manifest that leads to it (the first such
  direct dependency), whatever its depth and whether the path goes through an opaque package. The staged N0364s
  (`afterNirErrors`, `PendingError`) are gone: the stages are the whole program's because the failed packages are in
  the check. The N0364's message says `ceesafec check --package <name>` (which works from anywhere in the lock; the old
  "run 'ceesafec check' in ../mid" failed with N0324 where only the workspace's root has a lock, B4), and its note is
  at the failed package's first error, with its code and message. A dependency's own diagnostics, its warnings too,
  are never repeated, so cold, warm and cacheless reports are identical (`package_tests.py` §23 checks all three
  against `--whole-program` for every package of the fixtures, among them the new `transitive-failures`: a failure
  through an opaque package, through an ordinary one, through both, an opaque package's own failure, two failures at
  different stages).
- **Records are made from the check itself.** The effect checker records every package marked for it, not only the
  root (`recordedPackages`, `opaquePackages` per package). Once the report is printed and flushed, each dependency
  the check checked in full whose closure has no error gets its record from what was found; three ways of making
  `p000`…`p005`'s records (their own dependency-mode checks, from `app`, from `app`'s whole check) gave byte-identical
  files. Before the check, a missing record low in the graph is made first by a dependency-mode check of that package
  alone, but only if a package depending on it has had a record (in a cold cache none has), within a twentieth of the
  whole check's estimated cost, and while it lets more records be found.
- **The key hashes exactly the bytes checked** (A2). Each package's sources are read once (`loadTexts`); the key's
  digest and the parse use the same bytes, so an edit during a check cannot file a record under the new sources' key.
  Review A's race (`p4/race.sh`) now reports the N0295 that `--whole-program` reports. No child's record is accepted
  any more: there is no child.
- **The compiler's identity** (A3, A5) is the SHA-256 of its executable, read once per process and only when a record
  is wanted, from the executable as the system knows it: `/proc/self/exe` on Linux; on macOS the kernel's path of the
  process (`proc_info`'s `PROC_PIDPATHINFO` through `syscall`, since `_NSGetExecutablePath` would not link on Linux
  and 0.8.0 cannot configure an extern), then `realpath`. Never `argv[0]` or `PATH`.
- **The directories are opened once** (A4): `cache`, then `records` from its descriptor, each with
  `O_DIRECTORY | O_NOFOLLOW` and checked by `fstat`; records are opened with `openat(records, name, O_NOFOLLOW)`,
  written with `O_CREAT | O_EXCL | O_NOFOLLOW` and renamed with `renameat` in it. `$CEESAFE_HOME` and its parents are
  trusted by path (tooling.md §4.4.1). Windows' `rt.h` names failing stand-ins for `fstat`, `pwrite`, `renameat`,
  `unlinkat` and `syscall`, which `ceesafec` never calls there.
- **The interface hash holds no position** (B2). It hashes the package's tokens by their bytes, a skipped body as one
  `{}`, not the text with its line breaks: a comment or a moved declaration leaves the dependents' keys. Two texts
  could still carry positions into a dependent's record, so they changed: a closure environment's type was named by
  a global count (`{closure environment 1168}`, which also made a record depend on what was checked before it), and
  an explanation named a closure by its line (`with the closure at main.cee:12`). Both now name it by its place in its
  function, `{closure environment 2 in Lexer.scan}`, `with the closure 1 in main` (type-system.md §32.1).
- **`check --all`** (B3, B5) is one check of every package of the lock, every package's tests included, reported by
  package, with records where they cut work (a package without tests whose record has no error or warning). Where an
  error stops it before the effect checks, it checks again the packages none of whose closure failed, so that each
  package's own errors are still found (`borrowfail`'s ownership error behind `broken`'s type error); a package's
  diagnostics are those of the last round that checked it. The JSON's `packages` summary counts the diagnostics by
  their `package`, each diagnostic appears once, no N0364 is added, and the text is in the JSON's sorted order.
- **Explanations prefer an operation to "may do anything"** (B6): `chooseWitnesses` ranks a chain that ends in a call
  that may do anything (a C function or `dyn` method without an effect list, or any of them for a write) after every
  chain that ends in an operation, then by length (`vagueEnd`); a record's chain `length` is that rank (record
  format 2).
- **The rest** (B7): `--help` describes `check`'s modes; `--package nope` names the lock's packages (status 2,
  without the usage); `ceesafe_exports.h` has the `extern "C"` guards of ADR 0088 §2.6 and spells `_Alignas` for C++
  (`package_tests.py` §28 compiles a C++11 caller with `-Wall -Werror` and links it); `ceesafe_lldb.py` turns off
  lldb's `objc` category, whose `Rect` and `Point` summaries matched a dependency's `@repr(C)` structs. A child
  that failed to start no longer exists to report.

Measured on the same Mac, again shared (load averages from 10 to 130 during the runs, so the CPU seconds are the
figures to compare), `scale_test.generate` with 120 packages, 0.28.0 as first built ("before") against this one.
Cold: an empty `$CEESAFE_HOME`; warm: the same command again; no cache: a `$CEESAFE_HOME` with mode 0555.

CPU seconds (wall in brackets where the load made them differ much); "before" at 1.5M is §8.4's, but for no cache:

| Lines | Check | Before | After |
|---|---|---|---|
| 304,176 | `app --whole-program` | 2.7 | 2.6–3.1 |
| 304,176 | leaf `p000` | 0.06 | 0.06–0.07 |
| 304,176 | `app` cold | 45.6 (14.9 wall, 8 jobs) | 2.9–3.3 |
| 304,176 | `app` warm | 0.65 | 0.67–0.78 |
| 304,176 | `app` after a comment at the top of `p000` | a cold check | 0.72–0.86 |
| 304,176 | `p119` cold / warm | 43.6 (18.1 wall) / 0.66 | 2.8–3.2 / 0.71 |
| 304,176 | `check --all` cold / warm | 98.0 (22.4 wall) / 55.7 (9.1 wall) | 3.2–3.3 / 0.71–0.74 |
| 304,176 | `app`, no usable cache | 26.6 | 2.8–2.9 |
| 1,514,176 | `app --whole-program` | 16.4 | 16.1–20.4 |
| 1,514,176 | leaf `p000` | 0.13 | 0.15 |
| 1,514,176 | `app` cold / warm | 23.2 wall / 4.4 | 18.1–23.5 / 4.4–5.1 |
| 1,514,176 | `app` after a comment at the top of `p000` | a cold check | 4.8–5.2 |
| 1,514,176 | `p119` cold / warm | 167 (64.6 wall) / 4.0 | 19.7–20.2 / 4.7–5.0 |
| 1,514,176 | `check --all` cold / warm | 418 (129 wall) / 226 (52.8 wall) | 22.6–23.2 / 5.2–5.4 |
| 1,514,176 | `app`, no usable cache | 196.6 (217 wall) | 18.6–22.7 |

- **Cold** is the whole program's check plus making the records, which comes after the report is printed and
  flushed (5–15% more in all, at 1.5M about 1.7 s after the report); the report itself arrives within a few percent
  of `--whole-program`'s, the keys' hashing and the effect checker's recording before it.
- **No usable cache** is the whole program's check: 7–9× faster than before.
- **Warm** is about a quarter of the whole program's check, as before; `check --all` warm is now one such check.
- **A comment at the top of `p000`**, which every package depends on, used to invalidate every record; now `p000`
  alone is checked again (in dependency mode, before the check), its interface hash is unchanged, and the check is
  warm.
- The cache is never pruned: every edit leaves the records of the old keys. Pruning is left to stage E's object
  cache, which needs the same policy.

## 9. Implementation notes: stage B, the preludes (2026-11-24)

Done under the optimization and DX roadmap's item 2.7 (the owner: "continue"), measured first.

### 9.1 Measured before

The compiler's own sources (164 units), on the Mac (8 cores, Apple clang, load 5–11 from other work), CPU is user
plus system of the build and every compiler it starts:

| Build | Wall | CPU |
|---|---|---|
| one file | 65.1 s | 64.8 s (of which 9.1 s emitting the C) |
| `--split --jobs 8`, one header | 31.6 s | 136.2 s: **2.1×** one file, past §2.8's 1.5× |

`ceesafe_program.h` is 3.8 MB (4,479 `static inline` helpers); a unit that only includes it costs 0.22 s of CPU to
compile, about 36 s over 164 units. A prototype (a Python pass over the emitted split C) gave each unit the items it
names transitively: its units compiled in 74.6 s of CPU against 127.1 s with the header, the program linked, and the
compiler built from it emitted its own C byte for byte as the usual one does.

### 9.2 What was built

- `c_prelude.cee`: `preludeIndex` cuts `ceesafe_program.h`'s text into items once (a column-0 declaration or
  definition, to the line where its braces balance, outside literals, ending in `;` or `}`; a preprocessor line, or a
  block to its `#endif`, always kept) and interns the names each defines; `appendUnitPrelude` gives each unit the
  kept items and the closure of the items its text names, in the header's order, then each `_Static_assert` whose
  names are all chosen. `splitFiles` writes each unit as the banner, the renames, its prelude and its code; the header
  is still written whole, and nothing includes it (tools/package_tests.py reads its location table).
- **Derived from the emitted text, not from the emitter's records.** §2.2 lists what a prelude holds (types,
  prototypes, helpers, `dyn` tables, location constants); the emitter does not record per unit what it used, and
  threading that through it touches every place a name is written. Every C name the backend writes is an identifier in
  the unit's text, so the text says what the unit uses. A name the text mentions that no item defines (a C library
  function from `rt.h`) is left alone; an item mentioned by none is left out. The cost: 0.3 s more emitting the
  compiler's C (9.2 → 9.5 s).
- **A test's expectation, edited** (tools/package_tests.py, `embed-large`): it counted the `extern` declarations of
  the two large embedded arrays in every file, expecting two, one each in the header every unit included. Each unit
  that uses one now has the declaration in its prelude (5 in all for that program). What the test protects, each
  array **defined** once, is unchanged; it now counts the declarations in `ceesafe_program.h`, and the definitions
  everywhere, as before.
- Not done: content names (§2.2's last item) and per-package instances (§2.3), which stage C's cache needs; C's `main`
  still in `ceesafe_instances.c`.

### 9.3 Measured after

The same machine and sources: `--split --jobs 8` takes **24.6 s wall and 83.3 s CPU, 1.29×** the one-file build (the
gate is 1.5×), against 31.6 s and 136.2 s before; the compiler built that way emits its own C byte for byte as the
one-file build's does. The runs are in ROADMAP §10.

## 10. Implementation notes: content names and `--lto` (2026-11-24)

Done under the same roadmap item (the owner: "Go ahead to those still open items"). Measured on rq (Ubuntu 24.04,
x86-64, 8 cores, gcc 13.3 and clang 18.1, load under 2), the compiler's own sources.

### 10.1 Content names (§2.2's last item)

- **Closures** are `ceeCB_<place>`, their environments `ceeCE_<place>` (and `CE<len><place>` inside a mangled
  name): `<place>` is the C name of the function the closure is written in, the outermost one's for a nested closure,
  then `_<k>` for its k-th closure. The checker already numbered closures that way (`placeClosure`, for the
  environment's diagnostic name); the environment struct now records its closure's function. A closure in a static's
  initialiser is `S<k>`, still counted in the program's order: rare, and left for stage C.
- **Variants** are `ceeXS_<len><callee>` then `B<index>_<len><body>` for each bound parameter, from the NIR
  function's bindings; **async instances** `ceeAS_<len><original>` and the same for their bindings, which the instance's
  HIR function now keeps. Both were numbered by the order the program's calls made them.
- **`ceeL_` and `cee_file_`** are numbered within each split unit (`renumberUnitLocals`, after its prelude): they are
  static, copied per unit, so a unit's own numbers, in the program's order, make its text independent of other units.
  One-file builds keep their numbers, so no snapshot of them changed.
- **`ceeLS_` is not renamed**: a split build defines each long literal once, in `ceesafe_instances.c`, and every unit
  declares it `extern`; numbering it per unit would copy an embedded file into each unit that uses it. Naming it by its
  bytes needs a hash and a collision check; stage C can decide.
- **A unit's renames are only those it mentions.** Every unit had a `#define` for every function the program defines,
  so its text depended on all the others: 40.5 MB of the compiler's 108.6 MB of units, of which 0.6 MB were names the
  unit used. Units are now 68.7 MB. The CPU of a split build did not change measurably (gcc 362.7 → 365.0 s, clang
  235.9 → 238.6 s): the preprocessor reads `#define`s cheaply. It is kept for the cache, whose keys are a unit's text.
- **Expectations edited** (reviewed): `emit-c/arrays-of-atomics.c`'s closure, `ceeCB_1549`/`ceeCE_1549`, is now
  `ceeCB_ceeF_build_1`/`ceeCE_ceeF_build_1`. Its number had changed whenever the libraries gained a function. The
  book's chapter 13.4 shows the new names; `tools/debugger_check.py` demangles an async closure's resume function in
  the new form.

### 10.2 `--lto` (stage F, §2.4)

`build --split --lto` adds `-flto=thin` (clang) or `-flto=auto` (gcc), chosen from `<cc> --version`, to each compile
and the link; `/GL` and `/LTCG` with `cl` (tooling.md §8.3). Without `--split`, or with another `--emit`, it is a usage
error. One test found a fault the ADR did not foresee: an `@export` that uses `callerAddress()` takes the address in
its C wrapper (ADR 0030 §3.3, "it does not depend on inlining"), but LTO inlined the wrapper into its C caller in
`ffi/includes-exports`, which then printed `callers 0 0 1`. That wrapper is now `CEE_NOINLINE`.

| rq, the compiler | gcc: build wall / CPU | emitting its own C | clang: build wall / CPU | emitting its own C |
|---|---|---|---|---|
| one file | 209.7 s / 207.4 s | 26.71 s | 187.4 s / 186.0 s | 21.54 s |
| `--split` | 73.5 s / 365.0 s (1.76×) | 29.10 s (+8.9%) | 57.2 s / 238.6 s (1.28×) | 22.51 s (+4.5%) |
| `--split --lto` | 82.9 s / 397.5 s | 25.47 s (−4.6%) | 91.3 s / 330.5 s | 19.86 s (−7.8%) |

Emitting is the median of 5 runs of `build --emit c` of the compiler's sources by each build. So split + LTO is faster
than one file with both compilers, within §2.8's 5%. ThinLTO's link takes 34 s of the clang build's wall time; gcc's
partitions run in parallel.

`benchmarks/run.py` (clang, 5 runs, CeeSafe's wall time against the same programs built as one file): `--split`
0.987 and `--split --lto` **1.000** in geometric mean over the 17 workloads, so the gate holds on the mean. Not on each
workload: `parsing` is 1.145 with LTO and 1.141 without, `numeric` 1.055 and `large-objects` 1.053; the rest are within
5%, `heap-alloc` 0.889 and `recursion` 0.924 the fastest. A benchmark is one source file, so its split build is that
unit, `ceesafe_instances.c` and the runtime: LTO has little to join. `parsing`'s gap is the same without LTO, so it
comes from splitting; its cause was not measured.

**Stage B's gate with gcc seemed missed** at 1.76× the one-file CPU (1.28× with clang; §9.3 measured clang only).
It is the machine, not the split: rq has 4 cores of 2 threads, and 8 compiles at once share each core, so each one's
CPU seconds grow while the work does not. User CPU of the split build by `--jobs` (each includes ceesafec emitting the
C), against one file's 207.4 s (gcc) and 186.0 s (clang):

| `--jobs` | gcc: wall / user | clang: wall / user |
|---|---|---|
| 1 | 210.7 s / 204.3 s (0.99×) | 146.9 s / 141.6 s (0.76×) |
| 4 | 81.4 s / 230.4 s (1.11×) | 63.0 s / 157.8 s (0.85×) |
| 8 | 73.7 s / 365.2 s (1.76×) | 57.3 s / 238.5 s (1.28×) |

So compiled one at a time the units cost no more CPU than one file, and with one job per core 1.11× and 0.85×, within
the gate. What was looked at first, and ruled out: copies of `static` functions in the objects (0.6 MB of local
function code in all the split objects with gcc, mostly drop glue) and the program's size (gcc's split executable has
9% more text). gcc's `-ftime-report`, summed over units compiled 8 at once, put the extra in code generation and
parsing alike, as sharing cores would.

### 10.3 Not done

Per-package instances (§2.3): each package's copy of the generic and async instances and variants it uses, named
with it, its `dyn` tables and frames, and C's `main` out of `ceesafe_instances.c`. It serves stage C's cache alone,
and nothing measures it before that cache exists; it is left to be done with stage C.

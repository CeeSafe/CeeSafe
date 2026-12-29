# ADR 0459 — Constant tables: a constant array is read where it is

- Status: **Proposed**, 2026-12-29. The owner asked for the recorded gaps to be fixed ("We need to fix bugs/gaps
  found in CeeSafe") and picked this one to be written first ("Constant tables"). Nothing is built.
- It comes from number 11 of CeeSafe/ceesafe-editor's `CEESAFE_GAPS.md`: a binary search in a `const` table of 36 KB
  copied the table at each step, and drawing a line of 1,000 bytes took seconds. The editor's tables are `static`
  since.
- §1's numbers are mine: ceesafec 0.95.134 with the fixes of 2026-12-29 (main `2329092f`), Linux x64, Ubuntu 24.04,
  gcc 13.3.0 and clang 18.1.3. No Mac or Windows compiler was used.
- **Recommended:** every constant of array type gets one read-only object, as a `static` has, and a use that only
  reads an element reads it there. Nothing a program can observe changes, and nothing more is accepted (§6).
- Scope:
  - `spec/optimisations.md`, a new §9;
  - `spec/type-system.md` §10 (one sentence: what a use costs) and `spec/c-backend.md` §2 (the object's name);
  - `spec/intermediate-representation.md` §5.2 (the interpreter's object);
  - the checker, where a constant's value is placed at a use (`namedConstantValue`, `src/check/expr.cee`);
  - lowering (`src/nir/nir_builder.cee`), the C backend's statics (`src/backend/c_skeleton.cee`) and the
    interpreter;
  - `tooling.md` §12's table of options, one switch;
  - no change to the grammar, to a diagnostic, to a library or to the runtime.

## 1. Context

### 1.1 What a use of a constant array is today

type-system.md §10: "A use is the whole array's value, like an array literal". The checker does exactly that: at
each place a constant array is named it puts the array's literal (`constantArrayAt`). So `TABLE[i]` builds the whole
array in a temporary and then reads one element of it:

```c
t_6 = ((ceeA9000_u32){ .e = { ((uint32_t)1), ((uint32_t)4), … 9,000 values … } });
t_7 = v_mid_3;
t_8 = (t_6.e[t_7] < v_want_0);
```

Whether the copy remains is the C compiler's choice, and the interpreter always makes it.

### 1.2 What it costs

A binary search in `const TABLE: [u32; 9000]` (36 KB, the editor's size), called 200,000 times, about 2.8 million
index reads. The same program with `static TABLE` is the other column.

| Build | `const` | `static` |
|---|---|---|
| gcc 13.3 `-O2` (the default build) | 2.41 s | 0.01 s |
| gcc 13.3 `-O3` | 2.46 s | — |
| clang 18.1 `-O2` | 0.012 s | 0.013 s |
| gcc 13.3 `-g` (`-O0`) | 2.46 s | 0.045 s |
| clang 18.1 `-g` (`-O0`) | 4.77 s | 0.029 s |
| `run --interp` | stopped at 120 s | 9.9 s |

- **gcc keeps the copy at every level**, about 240 times slower. That is the usual `cc` on Linux, and MinGW's on
  Windows.
- **clang removes it only when it optimises.** A `-g` build, which is how a debugger and many tests are built, is
  slower than gcc's.
- **The interpreter**, which runs tests with `--interp` and the MCP tools' programs, is slower by more than 12 times.
- **The C grows with each use.** The program's `main.c` is 170,592 bytes with one index of the table and 338,658
  with two: each use repeats the 9,000 values. The `static` form has them once.

### 1.3 Why `static` is not the whole answer

`static TABLE` is what §10 points to ("A table to be sliced where it is named is a `static` instead"), and it is
what the editor did. But nothing tells the writer. `const` is the natural word for a table, the program is correct,
`check` is silent, and on a Mac with clang the release build is fast, so the cost shows up later, on Linux or in a
debug build, as a program that is slow for no visible reason.

## 2. Decision (proposed)

### 2.1 One object for each constant array

A constant whose type is an array (§10's "Constant arrays", every element type it allows) has one read-only object
in the program, made as a `static`'s is (type-system.md §39.2): in C a `static const` definition with the
constant's values, written once, in the unit that declares the constant and declared in the units that use it
(c-backend.md §2.4). A constant that is `@export`ed already is such an object (§28.4), and that object serves.

The language's rule does not change: a use is the array's value. What changes is where the value comes from.

### 2.2 Uses that read it where it is

These uses read the object and copy nothing but what they read:

1. **An index**, `TABLE[i]`, with its bounds check as today, and a field of the element, `ROWS[i].high`.
2. **A `for` over it**, `for (v in TABLE)`, whose elements are copied one at a time as they are for an array local.
3. **A shared slice or a shared borrow for the statement it is written in**, `total(TABLE[..])`,
   `find(TABLE[a..b], x)`: the slice is of the object. Its life is the statement's, as the temporary's was, so
   `let r = borrow TABLE;` used in a later statement stays N0243 (§6, question 3).

`TABLE.length` is the constant `N` already.

### 2.3 Every other use copies from it

Where the whole value is needed (bound to a local, passed or returned by value, assigned, compared, lent `mut`), it
is copied from the object: one assignment from it, in place of the literal. The value is the same, the copy is one `memcpy`
of read-only data, and the C has the values once.

A `mut` slice or `borrow mut` of a constant's value keeps writing to a copy, never to the object.

### 2.4 What a program can observe

Nothing. An element read from the object is the element of the value the program would have built. The bounds check
is the same check against the same `N`, and bounds-check elimination (§2 of optimisations.md) sees the same index.
No allocation is made before or after. Element types need no drop (§10 allows none that does). A constant has no
address a safe program can keep past the statement, before or after, so no program can tell one object from many
temporaries. Unsafe code that writes through a pointer made from a shared borrow of the temporary would fault
instead of writing a temporary; no safe program can do that.

### 2.5 Struct constants with array fields

A plain struct constant (ADR 0180) may hold an array, and `KEY.data[i]` builds the whole struct today. The same
rule covers it: a constant whose type holds an array at any depth has an object, and a field path that ends in an
index, a `for` or a shared slice reads it there. A struct constant without an array stays a folded literal at each
use, as now.

### 2.6 Switch and diagnostics

- On by default. `ceesafec build --no-constant-tables` and `ceesafec run --no-constant-tables` place the literal at
  every use, as 0.95.134 does: the oracle the rules of optimisations.md §1 ask for.
- It is decided in lowering from what the checker records: which constant a value is, and whether the use is one of
  §2.2's. No size, no count of uses and no guess about loops enters it.
- `--dump-hir` shows the constant's name at a use, where it shows the literal today.

### 2.7 The interpreter

The interpreter makes each constant's object once, when the program starts, in memory it marks read-only
(intermediate-representation.md §5.2), and lowers the same uses to reads of it. A write to it is a fault, exit
status 70, on every program it runs, which is how it checks §2.3's last line.

## 3. Checks

- **`run-pass/constant-tables.cee`**: each use of §2.2 and §2.3, for each element type §10 allows (an integer, a
  float, `bool`, `CChar`, `StringView`, `Slice<u8>`, a plain struct), a struct constant with an array field, a
  constant of another package (`dep.TABLE`), a constant used in two files of a `--split` build, and an index that
  panics out of bounds with the same message and place as today.
- **`emit-c/constant-tables.c`**, a reviewed snapshot: the object once, an index that reads it, a whole use that
  copies from it, and a `mut` use that copies before it writes.
- **`check-fail`**: `let r = borrow TABLE;` used in a later statement is still N0243.
- **The run corpus and the fuzzers** run with the switch on and off, natively and interpreted, as for the other
  optimisations, and the fault sweep takes `--no-constant-tables` among its switches.
- **A measurement**, recorded with the change in the ROADMAP: §1.2's table again, and the size of the C.
- **The fixed point**: the compiler has a constant array of its own (`JSON_ESCAPED_RANGES`,
  `src/support/json_escapes.cee`), so stage 2 and stage 3 must be the same bytes.

## 4. Alternatives

- **A warning** when a constant array is indexed with a value that is not constant, saying to write `static`. It
  tells the writer, which is what the editor asked for first ("without a warning"). But it would fire on every small
  lookup table in every program, where the C compiler does fine, and a warning that is mostly noise gets turned
  off. It also leaves the interpreter and the size of the C as they are.
- **Leaving it to the C compiler.** clang does it at `-O2`; gcc, both compilers at `-O0`, and the interpreter do
  not (§1.2). CeeSafe's speed would depend on which compiler a machine has.
- **Only large arrays** (say, past 1 KiB, as ADR 0199 does for large values). A threshold makes the C for a
  15-element table and a 300-element table differ in kind, and a program one element past it behave differently
  under a profiler. With no threshold the rule is one sentence. Small tables lose nothing: a `static const` of 16
  bytes is folded by the C compiler as the literal is.
- **Only the index** (§2.2's first use). It is the measured case. The `for` and the slice are the same reading of a
  place in lowering, and leaving them out would keep the repeated literal in the C for them.
- **Making `const` arrays `static`s in the language**: a constant array would have an address, and
  `let r = borrow TABLE;` would be valid for the program's life. That is a change to what is accepted, and it makes
  the two words mean the same for arrays. It is §6's question 3, not this ADR.

## 5. Consequences

- A table written as `const` costs what the same table as `static` costs, with every compiler and in the
  interpreter. The editor, and any package that changed `const` to `static` for speed alone, could change back, but
  need not.
- The generated C is smaller where a constant array is used more than once, and a `--split` build compiles the
  values in one unit.
- The checker must keep which constant a value came from, which the HIR does not record today
  (`namedConstantValue` places the literal). That is the larger part of the work.
- A program that was slow for this reason becomes fast without a change, so its measurements move. Nothing else a
  user can see changes.

## 6. Recommendation and questions

**Build §2 as written.** Questions for the owner:

1. **Which uses read in place: the index alone, or all of §2.2?** *Recommended:* all three. They are one case in
   lowering, and the slice is how a table is searched by a library function.
2. **Struct constants with array fields (§2.5): now or later?** *Recommended:* now. It is the same object and the
   same uses, and a GUID table or a key schedule in a struct has the same cost.
3. **Should a borrow of a constant array live as long as the program,** so that `let r = borrow TABLE;` is valid?
   *Recommended:* no, not here. It changes what is accepted and belongs in an ADR of its own, if it is wanted at
   all: `static` says it already.
4. **The switch's name.** *Recommended:* `--no-constant-tables`, beside `--no-fill-elision` and the others.
5. **A threshold?** *Recommended:* none (§4).

## 7. Tests

§3's, each with its expected output written by hand. The run-pass test passes on 0.95.134 too, since nothing it can
observe changes; what fails there is the `emit-c` snapshot and the measurement, which a new step of
`tools/contract_tests.py` holds to a bound (the `const` program within a small multiple of the `static` one's time
would be flaky, so the step counts instead: the object's values appear once in the C, and no function's C names the
array's literal).

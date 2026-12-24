# ADR 0441 — Facts about fields and calls, and a checked range of text

- Status: **Accepted** by the owner, 2026-12-24, as recommended in §7. ADR 0440 §7, 6 asked for it before step 3 of that ADR (accepted 2026-12-24).
- Scope: optimisations.md §2 and §3 (terms and where facts end), type-system.md §16.5 and §22.2 (`range` on text), §32.6
  (what `@neverPanics` accepts), diagnostics.md (N0374's hints). A program that is accepted today stays accepted, and
  prints what it did: only checks that cannot fail go.

## 1. Context

`@neverPanics` accepts an index that the check elimination shows to be in range, and step 3 of ADR 0440 shows a
`requires` in the same way. What it can name decides what both can do. With ceesafec at step 2 of ADR 0440:

```ceesafe
struct Ring {
    items: Vector<u32>;
    head: usize;

    @neverPanics
    fn at(borrow this, at: usize) -> u32 => if (at < this.items.length) this.items[at] else 0;
}
```

is N0374, and so is `if (at < size(s)) s[at]`, where `size` returns `s.length`.

1. **A field is not a term** (optimisations.md §2.3 tracks locals). A method's condition is nearly always about `this`, so
   nearly no `requires` of a method could be shown. ADR 0439 §12 met it first in the json parser; the way round is a view
   in a local, `let items = this.items.view();`.
2. **A call is not a term.** ADR 0440's own example is `requires (at < this.length())`. A caller that tests
   `at < ring.length()` first has shown nothing, since two calls of `length` are two unknown numbers.
3. **Text has no `range`.** Slices have one (type-system.md §16.5). A slice of text also panics inside a character, so a
   test of the length is not enough, and nothing else can be written: N0374's hint says "'range' gives an optional",
   and a `StringView` has none.

**How much it is.** `build --explain-bounds-checks` of the compiler itself, 2026-12-24: 11,479 index checks, 1,397 removed.
Of the 10,082 kept, 8,010 index a path of fields (`c.types.structs[k]`). At most 805 of those have a named index and the
same path's `.length` read in the twelve lines before, which a rule about fields could reach. 6,378 have an index such as
`id as usize` with no test: they stay. So for speed this is worth a little; for what can be shown it is what is missing.

## 2. Decision

### 2.1 A path of fields is a term

A **path** is a tracked local followed by fields, `x.f.g`, where the local is a struct or a reference to one, which is
read through once at the start: `this.items` in a method. It has no index, no variant's payload, no box and no second
reference. A fact may name:

- the value of a path of integer or `bool` type;
- the length of a path whose type is a slice, a `StringView`, a `Vector` or a `String`.

**Two paths overlap** if one begins with the other. Facts about a path end where optimisations.md §2.3 ends a local's, read
for paths:

- at an assignment to a place that overlaps it, and at an `Unpack` into one;
- at a mutable borrow of a place that overlaps it, `mut *p` of the whole struct among them, as in a call of a method that
  takes `borrow mut this`;
- where the local ends, is assigned or is moved.

**Why that holds.** Behind a shared reference nothing writes the struct while the reference is still used (rules B1 and
B2), and a fact about a path is read only where the reference is. Behind a mutable one, or in a local, a write goes
through a place that begins with that local, or through a borrow made from one, and that borrow ended the facts. While it
lives, the path cannot be read. ADR 0010's rule is, as now, what is assumed of `unsafe` code.

**What is no path:** anything inside a cell (type-system.md §41), whose contents change behind shared references; a
field of a union; and a `static`. `Volatile<T>` and the atomic types are structs that only their methods read, so they are
never a term.

### 2.2 A call is a term, if it only reads

`f(a, b)` has the same value each time while nothing it reads has changed. It is a term if:

- its result is an integer or a `bool`;
- each argument is a term, or a shared borrow of a tracked local or a path;
- `f` changes nothing (what N0360 asks of a condition) and reads no `static mut`, no cell, no raw pointer and nothing
  through a function value or `dyn`.

Facts about it end where the facts of any of its arguments do. So after `if (at < ring.length())`, `ring.at(at)` with
`requires (at < this.length())` is shown, and after `ring.push(1)!` it is not.

**What `f` does is looked at only in its own package**, and the library's is one. In another package it is a term only if
a `requires` there names it: that package's own check has then made sure of the conditions above (§2.3). Otherwise a
change inside a dependency's function, which its signature does not show, could make a program stop compiling.

**In its own package a function that only returns a term is that term.** `fn length(borrow this) -> usize =>
this.items.length;` makes `ring.length()` the length of `ring.items`. So in `Ring.at` the `requires` shows
`this.items[at]`. Only a function whose body is `=> e`, with `e` a path, a length, a constant or a call of another such
function, to a depth of four; not `this.end - this.start`.

### 2.3 What a `requires` may read

A function that a `requires` calls must meet §2.2's third point. It does nearly always, since N0360 holds already. One
that reads a `static mut` or a cell is **N0375** at the clause: a caller's test before the call would say nothing about
the call.

### 2.4 `range` on text

`t.range(low, high) -> StringView?` for a `StringView`, and so for a `String`: the bytes from `low` to before `high`, or
null if `low > high`, if `high > t.length`, or if either is inside a character. It never panics. `t[low..high]` stays as it
is and panics.

A slice of text whose range is shown is still N0374 in a `@neverPanics` function unless both ends are shown to be
character boundaries: 0, the text's length, or any index in text known to be ASCII (optimisations.md §2.9).

### 2.5 What is removed

Facts about paths and calls serve the elimination of index and overflow checks too, under the switches that exist
(`--no-bce`, `--explain-bounds-checks`) and with the same guard: the interpreter evaluates each removed check, and stops
with a fault if one fails. The budget of 128 facts a proof stays.

## 3. What it costs

- **Compile time.** More facts in functions that work on fields, and the closure is cubic in them. Measured before it is
  merged on ceesafec, lib and CosmoOS: if `check` of ceesafec takes over 3 % longer, a path is a term only in a function
  that is `@neverPanics` or meets a `requires`.
- **Soundness.** A fact that outlives a write removes a check that would have failed, in safe code. That is the risk, and
  §5 is mostly about it.
- **To learn.** One sentence in the guide: a test on a field counts until something may change the field.

## 4. Alternatives

- **Only paths, not calls.** Smaller. Then `requires (at < this.items.length)` works inside the package, but a public
  function's `requires` may not name a private field (type-system.md §44.1), so no public `requires` about a private
  field could ever be shown.
- **Look into another package's functions.** More would be shown, and a dependency's patch release could break a
  program that did nothing.
- **An attribute, `@pure`,** that a function declares. It would be a promise in the signature, which is right for a
  dependency. It is one more thing to write, where a `requires` that names the function already says it. It can come
  later.
- **Copy the field to a local**, as now. It works, and nobody guesses it.
- **`tryRange`, or a `Result`, for text.** Slices have `range` with null.

## 5. Tests

- **`bounds-checks/fields.cee`**, a snapshot: a test then an index on `this`, a loop over `this.v`, a cursor
  `this.at < this.text.length`, two levels of fields. Its near misses must keep their check: an assignment to the field, to a
  field above it and to the whole struct between test and index; a method with `borrow mut this`; a call given `mut
  this.items`; a closure that lends it; another field; another value of the struct; a cell; a loop that pushes.
- **Never too much**: every program of the corpus with and without the elimination, as now; the fuzzer gets struct fields,
  methods that change them, and calls between test and use. It runs for a night before the merge.
- **`@neverPanics`**: each example of §1 accepted, each near miss N0374.
- **Two packages**: a dependency's `length` that a `requires` names is a term, and one that none names is not.
- **`range` on text**: every pair of ends over text with characters of one to four bytes, against Python.

## 6. Order of work

1. `range` on text and the hint.
2. Paths.
3. Calls, and N0375 for what a `requires` may read.

Then step 3 of ADR 0440.

## 7. Questions for the owner

1. **Paths of fields as terms** (§2.1), for the elimination too and not only for `@neverPanics`? *Recommended:* yes,
   unless the measurement of §3 says otherwise.
2. **Calls that only read as terms** (§2.2)? ADR 0440 asked for two things, and this is a third. *Recommended:* yes. The
   example in ADR 0440 itself cannot be shown without it.
3. **In another package, only functions a `requires` there names?** *Recommended:* yes: what a dependency's body does is
   no promise.
4. **`range` on text gives null inside a character**, as it does outside the text? *Recommended:* yes; one answer for
   "that is no piece of this text".

## 8. As built

Where the work found more than §2 says, 2026-12-24:

1. **A path may have no field.** In `fn f(v: borrow Vector<u8>)` the vector that `v` lends is a path of its own, by the same
   rule. The snapshot `kept.cee` had this case as one the elimination missed; it is removed now.
2. **More is no path**: a value of a `@threadSafe` type, whose methods change it behind a shared reference, and a struct
   imported from C, which C code may write.
3. **What only reads** (§2.2) also excludes an allocation, which can fail one time and not the next; a `StableVector`, whose
   `push` takes `borrow this`; an arena; and a function with a `requires`. The first draft missed the `StableVector`: a test
   written for it had its check removed wrongly.
4. **An element ends a call's facts**, and not a path's: `this.items[0] = 1` leaves the length of `this.items`, but a
   function that counts elements may give another number.
5. **A call made once in a function is no term**: it could show nothing. **A call that gives a `bool`** is one for
   `@neverPanics` alone, since it shows no index.
6. **A second run without paths and calls**, where the first passes the budget of facts, so that nothing that was shown
   before is lost (optimisations.md §2.5).
7. **`a == b` of two temporaries** now counts for the paths and calls that they equal, as `a < b` did.
8. **The record of a package** (tooling.md §4.4) says of each function whether it only reads, and a function with a
   `requires` is checked again by its dependents, so that `check` answers the same with records and without.
9. `check-fail/adr0439-interfaces.cee` was edited: its divisor was a function that returns 4, which is now shown not to be
   zero. It is a field there now, and the constant is an accepted case in `run-pass/adr0441-calls.cee`.

**What it cost** (§3), in processor instructions of `ceesafec build --emit c` on ceesafec, which do not depend on what else
the machine does, 2026-12-24: 182.5 billion before this ADR, 177.7 with paths, 191.3 with calls, 177.1 at the end. ceesafec
writes its codes as functions (`fn bfPanic() -> u32 => 119`), so that a chain of `==` became hundreds of facts, as it would
with literals. Facts are now compared by reference, and a local that no fact names ends without a copy of them; the C is the
same byte for byte. Of ceesafec's 11,625 index checks 3,930 go; before this ADR 1,401 did.

**Tests against mistakes**: `tools/facts_fuzz.py` writes programs that test, change and index, and compares each removed check
with a guard that the compiler cannot see through. Six compilers with a planted mistake each, and the draft of item 3, were
each caught within eight programs.

# ADR 0462 — Stores the borrow checker does not see

- Status: **Accepted**, 2026-12-29 (the owner: "I accept ADR 0462 with those 4 recommendations", §6). **The plan changed on
  2026-12-30**: §2.1 is built and goes out by itself (§8). §2.2 was built with it, reviewed four times, and taken out again:
  callers guessed what a function stores, and each review found a hole in the guess. ADR 0464, accepted, takes its place
  (the owner: "Go ahead", to a separate §2.1 and a redesign of §2.2 for review). §2.3 comes after that.
- It closes ADR 0131 §10, open since 0.42.1, and what that ADR's fifth round left open. It is Phase 6b of
  `ASSURANCE_ROADMAP.md`.
- §1's findings are of 2026-12-29, with 0.95.135 and ceesafec built from its sources, macOS arm64.
- Proposed: a store is recorded for every built-in that makes one (§2.1); a value that holds a `borrow mut` is a place
  that a store reaches, however it is passed (§2.2); and a generic function that may store one of its type parameters'
  values through another's is refused where it is given a type that can be stored through (§2.3).
- **It refuses programs that compile today**, as ADR 0131 and issue 76's fix did: those that use freed memory, and some
  that do not (§5).
- Scope: `src/nir/borrow.cee`, `src/check/references.cee`, `src/check/generics.cee`, `src/types/types.cee`, a table beside
  `src/hir/builtins.cee`; type-system.md §25.6 and §25.7; `threat-model.md` §4.4; the corpus; `tools/ownership_fuzz.py`.
  No new syntax and no new diagnostic code (N0243, N0272, N0274, N0298).

## 1. Context

A program without `unsafe` that passes `check` must not use freed memory (`ownership.md` §0). These do.

### 1.1 A built-in stores, and nothing records it

```ceesafe
fn main() {
    var keep = Vector<StringView>.create();
    if (true) {
        let t = String.from("a local's text, long enough")!;
        keep.resize(2, t.view())!;
    }
    Console.writeLine(keep[0]); // freed
}
```

`collectWrites` (`src/nir/borrow.cee`, "Rule 3") records a store for `push` on a vector and a stable vector and for a slot
map's `insert`. It has none for `replace`, `swap`, `fill`, `copyFrom`, `extend` and `resize`; and what `replace` returns carries no
loan. With `push` in the place of `resize` the program is N0243.

### 1.2 A `borrow mut` inside a value is not seen

```ceesafe
struct Sink<region r> { out: borrow mut(r) Vector<StringView<r>>; }
fn put(s: Sink, v: StringView) { s.out.push(v)!; }
```

Only a `borrow mut` parameter is a target of flows (type-system.md §25.6). `put(Sink { out: borrow mut keep }, t.view())`
stores a view of `t` in `keep`, and neither `put` nor its caller is told.

### 1.3 In generic code, a type parameter may stand for such a value

ADR 0131's fifth review found this family (its F4). It is written down only on the branch
`fix/interface-result-loans`, not in `main`'s ADR 0131:

```ceesafe
struct Pr<A, B> { a: A; b: B; }
fn mk<A, B>(a: A, b: B, f: fn(Pr<A, B>)) { f(Pr<A, B> { a: a, b: b }); }
fn store(p: Pr<SliceMut<StringView>, StringView>) { p.a[0] = p.b; }
```

`mk(keep.viewMut(), t.view(), store)` stores a view of `t` in `keep`. In a second form a `D: Acc<StringView> + Do` keeps a
view of the function's own local by one bound's method and writes it out by the other's.

### 1.4 How much is open

The rejected programs that rounds four and five of ADR 0131 added (99 `check-fail` files, taken from that branch), on
today's compiler:

| Today | Files |
|---|---|
| accepted, and the interpreter faults on freed memory | 58 |
| accepted, no fault in the run (some do not call the function) | 12 |
| refused | 29 |

Both programs of §1.3 are accepted and fault.

### 1.5 Why the last fix was taken out

Rounds four and five wrote §2.1 and §2.2 once. Round four was reverted before 0.43.0 (`a4704080`):
- its test of "can be stored through" looked at fields and payloads and not at type arguments, so a `Vector` of
  `SliceMut` handles passed by value was missed: six programs that 0.42.1 refused were accepted;
- one `if` of 124 `||` terms made the compiler's own source take about nine times as long to compile.

Round five repaired both and was not released. It left §1.3 open, since each of the three rules it tried refused
lib/std's generic collections (120, 82 and 93 errors in building the compiler).

## 2. Decision (proposed)

### 2.1 Every built-in says what it stores

A table beside the built-ins gives each one class:

| Class | Built-ins | What is recorded |
|---|---|---|
| stores its other operands through its first | `push`, `insert`, `extend`, `resize`, `fill`, `copyFrom` | a store, as `push` has now |
| exchanges | `replace`, `swap` | `swap`: a store each way. `replace`: a store, and its result carries what the place held |
| calls | a call through a function value or a closure | as now |
| raw | what works on raw pointers | nothing (§25.7 rule 5: a raw pointer carries no loan) |
| neither | the rest | nothing |

Where the stored operand is a slice or a reference (`extend`, `copyFrom`), what is stored is what it refers to holds, not the
loan of the slice: `keep.extend(views[..])` keeps the views and not a loan of `views`.

The class is read by the built-in's number from a table that is filled once, and not decided by a chain of conditions.
**A built-in that has no class is N0216 in the function that uses it**, so a new one cannot be added without the choice.

### 2.2 A value that can be stored through is a store target

A type is **written through** when a write through a value of it can reach memory that outlives the value and that can
hold a loan:
- a `borrow mut` or a `SliceMut` of something that can hold a loan. A `borrow mut Vector<u64>` is not one;
- a shared reference to a `StableVector` whose elements can hold one, since its `push` takes `borrow this`;
- any type that mentions such a type: in a field, an element, a payload, a pointee or a type argument. The walk visits a
  type once, and answers yes past its depth.

Every parameter of such a type, by value or not, is a target of flows, under its type's flow names. One predicate
decides the callee's N0272, the store that the caller records, and N0298. A call that is given one value that both can be
stored through and holds a loan (`fn put(s: Two) { s.a.push(s.b)!; }`) is a store of what it holds through it.

### 2.3 Generic code: refused at the instance, not in the declaration

The three rules of round five asked the declaration to be right for every type argument. That refuses `HashMap.put`, which
is right for every key and value but a written-through one. So the question is asked where the answer is known:

1. The declaration's body is checked as now. Beside that, the checker **notes** which of its type parameters would have
   to be not written through for the body to be right: those whose value comes to hold, or is passed on in one value or
   one call together with, a loan that it did not come with.
2. The note goes through generic calls: a function that hands its `A` to a callee's noted parameter has `A` noted.
   This is a fixed point over the call graph, as flows and effects are.
3. **An instance whose type argument for a noted parameter is written through is N0274**, at the call, and says which
   parameter and why.

`HashMap<StringView, StringView>` is as it was: a `StringView` is not written through. `HashMap<u32, SliceMut<StringView>>` is
N0274 if `put` is noted. §1.3's `mk` is N0274 at `A = SliceMut<StringView>`. An interface's method has the note of its
declaration: any of its parameters that a `T` can reach is noted, since an impl is not known.

The interface record of a package carries the notes (ADR 0082), so a caller in another package is told too.

### 2.4 What stays

- `replace`, `swap` and the rest on values that hold no loan: nothing changes.
- A `borrow mut` of a plain value in a struct passed by value, such as a `Holder` of a `borrow mut Vector<u64>`: no change.
- Raw pointers and what is read through them are `unsafe` code's to answer for.

## 3. Checks

In this order, each before the next is started:

1. **The 99 rejected programs of §1.4 are refused**, and `run-pass/builtin-stores-sound` runs. They come back into the
   corpus from the branch, their expectations read again against today's messages.
2. **The fuzzer**: its `KNOWN` list is empty, the forms it leaves out are always written, and it gets generic functions
   with two type parameters given handles. An hour finds nothing. Each of §2.1 to §2.3 switched off by itself makes it
   find a hole again.
3. **What sound code pays**, measured and written here: new errors in the corpus, `lib/`, ceesafec itself, the guide and
   the book, CosmoOS's ports, and the packages of the index and Laravel. Rounds four and five had none in the first five
   for §2.1 and §2.2 as they were then; §2.3 has never been measured.
4. **The time** of `check` and `build` on ceesafec: no more than 3 % over main.
5. **An independent review** that tries to break it, before it is merged. Each round of ADR 0131 was broken by one.

## 4. Alternatives

- **Merge the old branch.** It is from November; since then `borrow.cee` and `references.cee` changed by about 1,150 lines, and
  regions on interfaces (ADR 0427), capture stores (ADR 0210) and issue 76's rule came. Its tests are taken whole and its
  design mostly; its code is a guide, not a patch.
- **Refuse the six built-ins on values that hold a loan.** A few lines, and sound for §1.1. It refuses sound programs
  that have no other way to write them (a `Vector<StringView>` extended by another), and leaves §1.2 and §1.3.
- **`K: Send, V: Send` on lib/std's maps** (round five's price for its rules): forbids maps of views.
- **Refuse every written-through type argument to generic code**, with no notes: simple, and the fallback if §2.3's notes
  turn out not to be computable at a fair cost. It refuses `same<SliceMut<StringView>>(s)`, which is sound.
- **Leave §1.3 and say so.** What round five did. It leaves a hole that is known, in safe code.

## 5. Consequences

- Programs that use freed memory stop compiling. So do some that are right: a store that `check` cannot follow, such as a
  `swap` of two holders of views whose owners live long enough but end in the wrong order for the loans joined by it.
  The release notes say so, with the way to write it.
- `threat-model.md` §4.4 and ADR 0131 §10 are closed.
- A type parameter's note is part of what a function promises: a new store in a generic function's body can make a
  caller's instance an error. Only for written-through arguments, which are rare; the message names the function.

## 6. Recommendation and questions

Build §2.1 and §2.2 first and release them; §2.3 after, by itself. The first two are the plain cases, their design was
tested by two rounds, and most of the open programs are theirs.

1. **Two releases, or one?** Two (recommended), as above; or wait and close all three at once?
2. **§2.3's rule:** notes and N0274 at the instance (recommended), or the simple refusal of every written-through type
   argument?
3. **Errors at once** (recommended, as for issue 76: a program refused here may be using freed memory), or a warning
   for one release?
4. **If sound code pays more than expected in §3's third check** (more than a handful of places outside the tests):
   come back to you with the list (recommended), or go on?

## 7. Tests

As §3. None of it has been run but §1's measurements.

## 8. As built: §2.1 (2026-12-30)

- **The table** is `builtinLoans` (`src/nir/borrow.cee`), by the built-in's number: stores, exchanges, reads. A built-in past
  the last one classified is N0216 in the function that uses it.
- **A built-in writes the place its receiver names** (`directWrite`), not all that the receiver's local has loans of. Without
  that, `o.take()` and a list taken out of its place and changed were refused. `push`, `insert` and `append` were stores
  already and reach further; that is narrowed only for a local that holds views and nothing else (`TypeTable.holdsOnlyViews`),
  since some programs that are wrong for §2.2's reason are refused today for this one.
- **A `SliceMut<T>` parameter is a target of flows**, which §2.1 did not foresee: `fn fillAll<T: Copy>(d: SliceMut<T>, v: T)` is
  how one wraps `fill`. Only these built-ins and calls use it. `d[0] = v` into one is N0272 as before.
- **What is stored does not borrow from storage made of the same** (`TypeTable.madeOf`): a `StringView`, or a struct of them and
  numbers, is no view of a list of such. Without that, `keep.extend(s)` borrowed the list behind `s` when `s` was one of two
  slices. It was first said of a type parameter too, which is wrong: a `T` may own text that another `T` views.

**Three reviews' worth of programs** were kept from the work on §2.2, and §2.1 had its own review, in two rounds. The first
found two programs that were refused before and accepted then, ten sound ones newly refused, and a function of 800
`replace` that took 54 s to check. The second refuted the rule for type parameters. All are fixed but these, which stay refused:

- a closure that resizes or fills a captured list with a captured view, and a generic impl's method that stores its argument
  in a `SliceMut`: `push` is refused in the same places today;
- `fn count<T: Copy>(s: SliceMut<T>, v: T, …)` that only reads: its signature says that `v` may flow into `s`;
- `swap(mut h.left[0], mut h.right[0])` for the halves of a `SliceMut<T>` in generic code: bound it, `T: Send`;
- `swap(mut list, mut old)` where `old` gets a view later in the function: `replace` is the way to write it.

**Found on the way, and fixed**: a view of what an element of a `Vector` *passed by value* owns could be stored where the
elements' region may flow, though the list ends with the function (`derefOfParameter`). It has nothing to do with the built-ins.
**Found and left** to ADR 0464: a `borrow StableVector` parameter is no target of flows.

**Measured** (macOS arm64, 2026-12-30, the candidate against 0.95.135): `check` of 1,119 packages gives the same errors in
each; the outputs of the corpus's 665 `run-pass` programs do not differ; `check` of the compiler takes 25.50 G instructions
against 26.20 G; an hour of `tools/ownership_fuzz.py` (560 files of 16 programs, `--seed 40000`) found no hole but the five
`KNOWN` ones.

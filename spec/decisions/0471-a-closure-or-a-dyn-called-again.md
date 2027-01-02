# ADR 0471 — A closure or a `dyn` called again while what a call stored is live

- Status: **Accepted**, 2027-01-02 (the owner: "Yes, go ahead. I accept the ADR.", with §7's five questions as
  recommended), and **built**: §8 says how the steps of §3 went, what the review found, and the one sentence of §2.2
  that was corrected after it (the owner: "Go ahead with your recommendation."). §1's findings are of ceesafec 0.95.141
  as released (main `e98b038d`), macOS arm64.
- It is Phase 6b of `ASSURANCE_ROADMAP.md`: two of the five programs in `tools/ownership_fuzz.py`'s `KNOWN` are this
  ADR's, two more are of its kind and were found while writing it (§1.2), and the gate of 6b is an empty `KNOWN`.
- Found by the second review of ADR 0464 (its §10, 2027-01-01) and older than that ADR: 0.95.140 accepts the programs
  too. ADR 0464 works out what a function stores and applies it at each call. This ADR is about the calls where the
  caller cannot see the function.
- **It refuses programs that compile today**: those that use freed memory, and some that do not (§5). It accepts no
  program that is refused today.
- Scope: type-system.md §25.7 (rule 7, where ADR 0464's rule is), §36.2 (closures: calls, conversions), §37.2 (`dyn`:
  coercions); `spec/diagnostics.md` (N0298's paragraph); `src/nir/stores.cee` and `src/nir/borrow.cee`; the corpus;
  `tools/ownership_fuzz.py`; `spec/threat-model.md` §4.4. No new syntax, no new type, no change to a signature, to the
  interpreter or to the back end.

## 1. Context

### 1.1 The hole

```ceesafe
struct Two<region r> { a: borrow mut(r) Vector<StringView<r>>; b: StringView<r>; }
fn join(t: Two) { t.a.push(t.b)!; }
fn local() -> String => String.from("a local text, long enough to be on the heap")!;
fn main() {
    var s = local();
    var keep = Vector<StringView>.create();
    let f = () => {
        s.append(" and more, and more, and more, and more, and more, and more, and more")!;
        join(Two { a: borrow mut keep, b: s.view() });
    };
    f();
    f();
    Console.writeLine(keep[0]);
}
```

`check` accepts it. The second call grows `s`, whose text moves, and `keep[0]` is a view of where it was:

```
ceesafe interp: fault: access to ended memory (a heap allocation) at k0.cee:14:5
```

With one call of `f` the program is correct, and runs.

### 1.2 It is not only closures

The same work, written in each way a call can be made. "Once": the call is made once; "again": twice, or after
another call that stores. Each program was checked and run in the interpreter.

| The call | Once | Again |
|---|---|---|
| a function, with a struct: `step(mut w); step(mut w);` | accepted, runs | **refused**, N0241 at the second call |
| the same in a helper, `fn both(w: borrow mut W) { step(w); step(w); }`, or in a loop | accepted, runs | **refused**, N0241 |
| a closure by its own name: `f(); f();`, or in a loop | accepted, runs | accepted, **faults** |
| a closure given on: `run2(f)`, a field `j.step(); j.step();`, `items.forEach(…)`, `f(); run(f);` | accepted, runs | accepted, **faults** |
| a `borrow mut dyn I`, a local or a parameter: `d.go(); d.go();` | accepted, runs | accepted, **faults** |
| a `borrow mut dyn I`: `d.a(); d.b();`, where `a` takes `borrow this` and stores, and `b` changes | — | accepted, **faults** |
| a `borrow dyn I`: `d.a(); d.a();` | accepted, runs | accepted, **runs**: nothing can change through it |
| a type parameter: `fn both<T: Step>(d: borrow mut T) { d.go(); d.go(); }` | — | accepted, **faults** |

So the fault is wherever **the type of what is called hides its body**: a closure type, a `dyn`, a type parameter.
Where the callee is known, the checker is right.

A closure cannot return a view of what it captures (N0245, §36.2), so a call's result is no part of this.

### 1.3 Why the known call is right

`step` keeps a view of `*w.s` in `*w.keep`. ADR 0464 finds that (`effect step: lends of w into handles of w`), and its
rule is: *a view got through a handle that a value holds is a loan of that value too; the value may end, but not
change or move, while the view is held* (type-system.md §25.7 rule 7). The call `step(mut w)` borrows `w` for the
call; the store keeps that borrow alive for as long as `keep` holds the view (`applyStore`,
`src/nir/stores.cee:3170`). The second `step(mut w)` borrows `w` mutably again, and that is N0241:

```
error[N0241]: cannot borrow 'w' as mutable while 'w' is borrowed
   = note: 'w' is borrowed here (15:10)
   = note: 'step' keeps what it is given, here: it stores it through a reference it is given, so the borrow outlasts the call (7:5)
```

The first call is not refused, because its borrow of `w` begins with it.

### 1.4 Why the hidden call is not

**A closure.** Its summary is found too (`effect closure: lends of env into handles of env`), and is applied once,
**where the closure is made** (§36.2; `applySelf`, `stores.cee:1686`, `:1916`): `keep` takes a loan of `s` there. No
call of it is looked at again. The call itself borrows the closure, as §36.2 says ("a `borrow mut fn` is unique and
reborrowed at each call"), and the checker sees that borrow:

```
_6 = {closure environment 1 in main} { _3, _4, _5 };
_2(f) = &mut _6.0code;
…
_7 = &mut (*_2(f));
CallClosure(_7);
```

But nothing keeps it alive after the call. The rule of §1.3 does not find it as a holder: `*f` is the environment's
first member and has the type `fn()`, which holds no handle by its type. And at the call the checker has no callee:
that the call is of this closure is found later, by an optimisation of the back end (`c_backend.cee:90`,
optimisations.md §5), which a check must not depend on.

**A `dyn`.** The summaries of the type's methods are applied once, **where the value becomes a `dyn`** (ADR 0464
§2.4). `d.go()` is a call of nobody that is known, so nothing is applied at it, and the second `d.go()` meets no
borrow.

**A type parameter.** Nothing is applied in the generic body, and nothing at the instance yet: ADR 0464 §2.5.

In each case the store is applied at one place for a body that may run many times. That is right for what is
stored, which is the same every time. It is not enough for what the **next run changes**.

### 1.5 What the programs have in common

Each of them has a body whose summary says that it stores **what its own holder lends, into what its own holder
refers to**: an effect of parameter 0 (the environment, or `this`) into the handles or the regions of parameter 0,
of a kind that lends the holder (`lendsHolder`, `stores.cee:22`). A store of such a view into the holder's own
fields (`this.cache = this.s.view()`) is N0272 in the body already, for a method of a known type and through a
`dyn` alike. `check --dump-stores` prints them:

| Program | The effect |
|---|---|
| §1.1, and through `run2`, a field, `forEach` | `closure: lends of env into handles of env` |
| a closure that stores the same `borrow mut` at each call: two live `borrow mut` of one `String` (`check-fail/stores-0464-closure-twice-handle`, refused today only for a store that it does not make) | `closure: handles of env into handles of env` |
| a closure in a closure, the inner one made anew at each call of the outer | both: `lends of env into handles of env` |
| an `async move` closure that stores a view of a text it owns (`KNOWN`, ADR 0464 §10) | `closure: a view of it of env into handles of env` |
| the `dyn` and the type parameter | `W.go: lends of this into handles of this` |

Below, such an effect is a **store that lends its holder**. A store of a view that the holder only holds
(`views of env into handles of env`: a `StringView` captured, and put into a captured list by `join`) is not one:
the next call cannot change what that view is of. Such a closure given to `run2` is accepted, and runs.

The fourth row is not a second call: the closure is given away and ended while the view of its own text is kept.
It is the same lack, that nothing of the closure is lent by what it stores, and the same rule closes it (§2.3).

### 1.6 How much code has such a store

Measured with `check --dump-stores`, which decides nothing:

| Code | Result |
|---|---|
| 856 packages under `~/dev` (713 check; 143 have errors of their own, as before) | **no closure** has a store that lends its holder. Two types have a method with such an effect, each in its generic version, where a type parameter is taken for a handle (ADR 0464 §2.5): CeeUI's `FixedList<T>.insert`, which moves its elements on, and ceessh's `RsyncCage<F>`, which calls its `F`. A search of their packages finds neither made a `dyn` |
| the second review's pairs, a program with one call of a closure and the same with the call made again, 1,000 of each | with one call 529 are accepted, and all run. With the call made again the same 529 are accepted: **466 fault**, and 63 run without harm |
| the corpus, 1,868 files | three programs that are accepted today: `run-pass/stores-0464-arena-closure` and `-arena-shared-context`, each a closure called once by its own name, and `run-pass/stores-0464-h5`, a method that takes `borrow this` and is called on its own type. §2 leaves all three accepted |

So the rule of §2 is expected to refuse nothing in the packages. That is an expectation from the summaries, not a
run of the rule: §3's second step measures it. Of the 63 pairs that do no harm, it will refuse those whose closure
has such a store; how many they are is measured in §3's first step.

## 2. Decision

### 2.1 The rule

**A call through a closure or a `dyn` lends it as a call of a known function lends its argument.** Where the checker
can see the body, it applies what the body stores at the call, and the rule of §1.3 does the rest. Where it cannot,
the value must be one that can be called again whatever the last call stored: a value with a store that lends its
holder does not get a type that hides its body and lets it change.

Both parts only refuse. Nothing that is applied today is taken away: a closure's stores are still applied where it
is made, and a type's where it becomes a `dyn`.

### 2.2 A closure called by the function that made it

At a call through a closure reference, the loans of the reference say which environments it may refer to. For each
closure among them that this function made, the call is a call of that closure's body with its environment as the
argument, and:

- the summary of each is applied **at the call**, as a function's is (§25.7 rule 7);
- the call's reborrow of the closure (`&mut (*f)`, or `&(*f)` for a `borrow fn`) is a borrow of the environment, with
  its captures: the holder that the rule of §1.3 keeps alive.

What else the reference may be is left out: a closure that is a parameter, or read from a field, was answered for by
whoever gave it (§2.3), and one that stores nothing has nothing to apply. The closures made here are applied all the
same (`let f = if (c) g else q; f(); f();`). The first text of this ADR said that nothing is applied where one candidate
is not made here: the review found that wrong (§8), and the owner chose this correction over the rule of §4's first row.

So `f(); f();` is N0241 at the second call while `keep` is live, a call in a loop is N0241, and `f();` once is
accepted as today. It is what `step(mut w)` does, with the closure in the place of `w`. A `borrow fn`, whose
captures are all shared, is reborrowed shared at each call, and two shared borrows do not conflict: such a closure
may be called again, as a method that takes `borrow this` may.

The two corpus programs of §1.6 call their closure once, and stay accepted.

### 2.3 A value whose type hides its body

A value with a store that lends its holder may be called only where the call is seen (§2.2, or a method of its own
type). It is **N0298** to give it a type through which it can be called, and changed, by code that does not know it:

| The value | Refused | Not refused |
|---|---|---|
| a closure with a mutable capture (a `borrow mut fn`) | given to anything but a call of it: an argument of a function or of a library method (`forEach`, `sortBy`, a spawn), a field, an element, a capture of another closure | called by the function that made it (§2.2); copied to another local there |
| a `move` closure (§36.5) | always: it is made to be given away, and is ended by who takes it | — |
| a closure whose captures are all shared (a `borrow fn`) | never | given on: every call of it is a shared one |
| a `borrow mut T` that becomes a `borrow mut dyn I`, where a method of `T` for `I` has such a store, whatever receiver that method takes | at the coercion | `borrow T` to `borrow dyn I`: only methods that take `borrow this` can be called |
| a type argument for a type parameter with a bound `I`, where a method of the type for `I` has such a store | at the instance, with ADR 0464 §2.5, which builds what an instance is told (§7, question 3) | — |

A `Box<dyn I>` holds no type with a region (N0246, §37.2), so it holds no such value.

What the stores are is not changed: ADR 0464's summaries, with a closure's captures as one parameter. So a closure
that stores a view got through one capture, and changes only another, is refused as a value though a second call
of it is harmless. Telling captures apart was built and taken out (ADR 0464 §10), and is not tried again here.

### 2.4 Why this is enough

A fault of §1.2 needs a call that stores a loan of what the holder lends, and then a use of the holder that changes
it, or that stores the same handle again. After §2.2 and §2.3 the second use is one of these:

- a call that the checker sees: N0241 by §2.2, or by ADR 0464 for a method of a known type;
- a call that it does not see: then the value got a hiding type, which §2.3 refused;
- a use of what was captured, or of the value behind the `dyn`, by its own name: refused today, by the loans
  applied where the closure was made or the value became a `dyn` (checked: `w.b()` after a shared `dyn` that stored
  is N0241). **Not in generic code**, where a `dyn` made of a type parameter's value is not told what the type
  argument's methods store (§8): that is the last row of §2.3's table, and waits with it.

Through a shared closure or a shared `dyn` nothing changes but a cell, a lock, a `StableVector` or an arena. A
`StableVector` and an arena do not move what they hold, and a view got through a cell's or a lock's guard may not
outlive the guard (ADR 0464 §10, round 7). That the shared forms need no rule rests on those two, and is the first
thing a review is asked to break (§3).

### 2.5 Messages

- §2.2 is N0241 or N0242 as for any second borrow, with ADR 0464's note that names the line in the body that stores,
  and one new note: "a call of a closure borrows it, and this call keeps that borrow: it stores, through a capture, a
  view of what another capture refers to".
- §2.3 is N0298 with its own text, at the closure, or at the value that becomes a `dyn`: "this closure cannot be
  given to 'run2': a call of it keeps a borrow of what it captures (the store is here), and 'run2' may call it
  again, which would change that. Call it here, or store a value that holds no borrow", and "'W' cannot become a
  'borrow mut dyn Step' here: 'W.go' keeps a borrow of what 'this' holds (the store is here), and a caller of a
  'dyn Step' cannot know that". For a method that takes `borrow this`, it names `borrow dyn Step` as the way out.

No new code: both are the errors of today, at one place more.

## 3. How it is built, and when it is given up

As ADR 0464 §3 was, since a rule of loans found wrong late costs a release. Each step can stop it.

1. **§2.2 alone**, as a prototype. All of §6's "again" programs with a closure called by name are refused, all its
   "once" programs accepted, and **no program that is refused today is accepted**: the errors of the corpus and of the
   packages are compared one by one with 0.95.141's.
2. **What it costs.** `check` of ceesafec at most 1 % over main. New errors in correct code of the packages in more
   than a handful of places stop it, with the list. §1.6 expects none.
3. **§2.3**, for closures and then for `dyn`. All of §6 refused or accepted as it says.
4. **The fuzzer learns the forms first** (`tools/ownership_fuzz.py`): a closure and a `dyn` called again, in a
   loop, through a function, a field and a library method; a `move` closure that stores a view of what it owns.
   It must find the holes in 0.95.141 by itself before an hour without one counts. The second review's pairs
   (§1.6) become one of its forms.
5. **An independent review**, asked first for §2.4's last paragraph, and for a closure that reaches a second call
   by a way §2.3 does not list. A hole that is a slip in the code is fixed. **A hole in §2.2 or §2.3 as written is
   closed by the stricter rule of §4's first row**, which needs neither, and the owner is told.

The entries leave `KNOWN` as their programs are refused: "a closure called twice" and "a dyn's method called after
one that stored" with steps 1 and 3, "an `async move` closure's own storage" with step 3, and "a bound's method
called again in generic code" with ADR 0464 §2.5.

## 4. Alternatives

| Alternative | Why not |
|---|---|
| **Refuse the body**: a closure, or a method of a type, with a store that lends its holder is an error where it is written, as Rust refuses a reborrow of a captured `&mut` that leaves an `FnMut`. No §2.2 and no §2.3: one rule | It refuses the two correct corpus programs and every closure called once, which are most of such closures, and for methods it takes back what ADR 0464 accepts (`step(mut w)` once). It is sound and simple, and it is what §3's step 5 falls back to, for closures only |
| **Assume the worst at the call**: a call through a `borrow mut fn` or a `borrow mut dyn` lends it to the end of the function, so a second call is an error | It refuses every function that calls a closure parameter twice (`for (v in values) { visit(v); }`, type-system.md §36.2's own example) and every `w.write(a); w.write(b);` on a `dyn` |
| **Say it in the type**: a closure type that may be called once (`borrow once fn()`), or a count of the calls of each parameter in a function's summary, so that `run` may take what `run2` may not | New syntax, or a new kind of effect through every function that passes a closure on, for programs of which the packages have none (§1.6). It can be added later without taking anything back, since §2.3 only refuses |
| **Only closures**, as the finding was named | The `dyn` form faults in the same way (§1.2) and is as short to write |
| **Tell the captures apart**, so that fewer closures have such a store | Built, reviewed twice, unsound twice, taken out (ADR 0464 §10) |

## 5. Consequences

- The programs of §1.2 that fault are refused, and with them two entries of `KNOWN` from the reviews of ADR 0464
  ("a closure called twice", "an `async move` closure's own storage") and the `dyn` entry added with this ADR.
  The entry of the type parameter waits for ADR 0464 §2.5.
- **Correct programs that are refused**, each with a store that lends its holder:
  - a closure called a second time, or in a loop, by its own name, whose second call does no harm: it only reads
    what the first viewed, or changes a capture that nothing was viewed through;
  - such a closure given to a function that calls it once (`run(f)`), or to a spawn, and a `move` closure that
    stores a view got through a reference it was given;
  - a type with such a method made a `borrow mut dyn`, and then called once, or called only by its methods that
    change nothing;
  - a closure that puts a view of a text it captures shared into a lent `StableVector`, and also counts in a local, given
    on: the count makes it a `borrow mut fn`, and the lent list is a handle that the view is got beside (§8).

  The first has its like today with structs (`step(mut w)` twice is N0241, whatever `step` changes). For the others
  the way out is to call the closure where it is made, to call the method on its own type, or to store a value
  that holds no borrow (a copy of the text, an index).
- Nothing in the packages is expected to change (§1.6). The three corpus programs stay accepted.
- No program refused today is accepted: §2.2 adds loans, and §2.3 adds an error.
- `spec/threat-model.md` §4.4 names these programs as open from now on (changed with this ADR), and loses them
  as each step is released.

## 6. Tests

The programs of §1.2 were written for this ADR (36 files, each checked and run with 0.95.141;
`tools/ownership_fuzz.py`'s `KNOWN` has one of each kind that faults). With the build they become corpus files, `check-fail/adr0471-*` for those that fault
today, with the error of §2.5 at the line §2 names, and `run-pass/adr0471-*` for those that stay accepted:

| Refused after this ADR | Accepted as today |
|---|---|
| a closure called twice; in a loop; called, then given to `run` | a closure with such a store called once |
| such a closure given to `run`, to `run2`, to a field, to `forEach` | a closure that stores a view it captured (`views`), given to `run2` |
| a closure that stores the same `borrow mut` twice | a closure whose captures are all shared, called twice and given on |
| a closure in a closure, the outer called twice | the struct forms of §1.2's first rows, as they are today |
| an `async move` closure that stores a view of a text it owns | a `borrow dyn I` whose method stores, called twice |
| a `borrow mut dyn I`, local or parameter, called twice; `d.a(); d.b();`; such a coercion never called | a type with no such store made a `borrow mut dyn I` and called in a loop |

And: the three corpus programs of §1.6 unchanged; the whole corpus, with its expectations read again where an
error moves; the fuzzer's pairs (§3, step 4).

## 7. Questions

Answered by the owner on 2027-01-02, each as recommended: a closure called once by its maker stays accepted (1); a
`dyn` is refused at the coercion (2); the type parameter is built with ADR 0464 §2.5 (3); no exception for a
function known to call once (4); N0298 with its own text (5).

1. **A closure called once by its maker** stays accepted (§2.2, recommended: it is the rule structs have, and the
   corpus has two such programs), or every closure with such a store is refused where it is written (§4's first
   row: one rule less, and the two programs refused)?
2. **A `dyn`** is refused at the coercion to `borrow mut dyn I` (§2.3, recommended), though a program that then
   calls it once is correct? Nothing narrower is known that a caller of a `dyn` could rely on.
3. **The type parameter** of §1.2's last row is built with ADR 0464 §2.5 (recommended: that ADR decided that what
   an instance is told is built by itself, and this rule is one line of it), or here, as a check at the instance
   alone?
4. **A function that is known to call a closure once** (a spawn, `Async.timeout`): no exception now (recommended:
   no package needs one, and a `move` closure that stores a view of what it owns must be refused there in any
   case), or an exception for closures that store only through references they were given?
5. **N0298** for §2.3, with its own text (recommended: it is "cannot be taken as a value" already, for a store its
   type does not tell), or a new code?

## 8. As built (2027-01-02)

macOS arm64, against ceesafec 0.95.141 as released.

**§2.2** is one change in `rvalueAtoms` (`src/nir/stores.cee`, `closuresCalled`): at a `CallClosure` the closures are found by what
the reference borrows, and their summaries applied as a function's are. Nothing else was needed: the call's reborrow of `*f` is
found as the holder by the rule of §1.3, since a closure type may hold anything. **§2.3** is `noteGivenOn` for closures
(`closuresHeld`, `lendsItself`, `closureChanges`), the `Cast` case for a `dyn`, and N0298's three texts in `checkStores`, each
with a note at the store. Where N0272 is reported for the same store at the same place, N0298 is not. A call of a closure
has its own note in N0241 (§2.5).

| Step of §3 | Result |
|---|---|
| 1. §2.2 alone | of the 1,000 pairs, the 529 accepted with one call are accepted still; with the call made again, 233 of the 466 that fault are refused, and the other 233 give the closure on (§2.3's). No program refused before is accepted. The errors of the corpus (1,868 files) and of 915 packages, one by one: the corpus differs in the reduced programs of ADR 0464's reviews alone, the packages in nothing |
| 2. Cost | `check` of ceesafec: 26.86 to 26.93 G instructions with it and without, the same within what two runs differ |
| 3. §2.3 | all 466 refused. Of the 529 with one call, 262 call the closure by its name and are accepted; 267 give it to `run`, which calls it once, and are N0298, as decided (§7, question 4). The 63 that call again without harm are refused |
| 4. The fuzzer | `again` in `tools/ownership_fuzz.py`: by name, in a loop, given to a function, in a field, captured, a library method, one of two candidates, a `dyn` local and through a function, the known function, the `async move` closure. On 0.95.141 it finds a hole in 40 of 40 files; on the build, an hour each before and after the correction below: 1,872 and 864 files, none. The three entries left `KNOWN` |
| 5. The review | two rounds, one independent reviewer, about 2,650 and 8,000 programs; below |

**Five corpus programs change their error**, each read: `check-fail/stores-0464-closure-twice-handle`, `-twice-view`,
`-twice-view-nested` and `-twice-view-parameters` were refused for a store that they do not make (N0272 at the closure), and are
N0241 at the second call now; `-twice-view-through` has N0298 where the closure is given on, beside its N0272. The corpus has
19 `check-fail/adr0471-*` and 6 `run-pass/adr0471-*`.

**The first round** found nothing that the change accepts and 0.95.141 refuses, and nothing in the shared forms. It found:

- **A: one of several candidates.** `let f = if (c) g else q; f(); f();` was accepted where `q` was anything but a closure made
  here with a summary: one that stores nothing, a function, a parameter, a field. For the first two it was a slip in the code; for
  the last two it was §2.2 as first written. §3 gives such a hole to the rule of §4's first row. The owner, told, chose the
  correction instead ("Go ahead with your recommendation."): the candidates that are made here are applied, each with the loans
  of its own environments, and the others left out. It only refuses more: the reviewer's 182 programs that fault are refused,
  none is newly accepted, and the pairs and the corpus are as before it.
- **B: a `dyn` made in generic code**, of a type parameter's value or of `this` in a default method. It is the last row of
  §2.3's table, which waits for ADR 0464 §2.5; §2.4 now says so, and `KNOWN` has the program.
- A correct program that is refused, now in §5: a view of a shared capture put into a lent `StableVector`, beside a count.

**The second round** found no way round the correction, and nothing newly accepted. It found two holes that are **older than
this ADR and need no closure and no `dyn`**; both are in `KNOWN` and in `threat-model.md` §4.4, and neither is closed here:

- **C: a view got through a shared reference that the body made of its own handle** (`w.s.view()[1..]`; a named `borrow` of
  `w.s`; a `match` payload; a `for` variable). ADR 0464 takes such a view for one that no longer needs its holder (`takenAtom`,
  "lends of taken handles"), so `step(mut w); step(mut w);` is accepted with a known function, and the `dyn` of §2.3 is not
  refused. It is one of ADR 0464's rules for plain types, for which the owner set a limit on 2026-12-31 (ADR 0464 §10). Measured
  for that decision: with those rules off (`isPlain` false) the eight programs are refused, 17 corpus programs that were written
  for the rules are refused too, and no error changes in 915 packages.
- **D: a `borrow mut` taken in a loop and kept.** `for (_ in 0..2) { keep.push(borrow mut s)!; }` is accepted, in every release
  since 0.42.1: the loan made at a statement is left out of what is live there (`addLiveLoan`, `src/nir/borrow.cee`), though a
  local may hold it from the round before. §2.2's "a call in a loop is N0241" holds where a view is stored, which gets a loan
  of its own, and not where the `borrow mut` itself is.

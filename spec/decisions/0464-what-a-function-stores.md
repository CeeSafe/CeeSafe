# ADR 0464 — What a function stores, worked out from its body

- Status: **Accepted**, 2026-12-30 (the owner: "I accept ADR 0464 with those 3 recommendations", §7). Built
  in the steps of §3 (§8 to §10), but for what a bound's method stores in generic code (§2.5).
- It takes the place of ADR 0462 §2.2, which was built, reviewed four times and not released (§1.2). ADR 0462 §2.1, the
  built-ins, goes on by itself. §2.5 says what becomes of ADR 0462 §2.3, generic code.
- **It refuses programs that compile today**: those that use freed memory, and some that do not (§5).
- Scope: a new pass beside `src/nir/borrow.cee`, `src/check/references.cee`, `src/check/interfaces.cee`, the interface
  record (ADR 0082); type-system.md §25.6 and §25.7; `threat-model.md` §4.4; the corpus; `tools/ownership_fuzz.py`. No new
  syntax.

## 1. Context

### 1.1 The hole

```ceesafe
struct Two<region r> { out: borrow mut(r) Vector<StringView<r>>; text: StringView<r>; }
fn join(t: Two) { t.out.push(t.text)!; }
```

`join(Two { out: borrow mut keep, text: local.view() })` puts a view of `local` into `keep`. One value holds the place that
is written and the borrow that is stored, and the signature `fn join(t: Two)` does not say that the one goes into the
other. The same is so of `this` in a method, a `drop`, a closure's captures and a `dyn`.

One case is plainer still: a `borrow StableVector<StringView>` parameter. Its `push` takes `borrow this`, and only a `borrow mut`
or a `SliceMut` parameter is a target of flows, so `fn put(l: borrow StableVector<StringView>, v: StringView)` stores `v` unseen.

### 1.2 What was tried

ADR 0462 §2.2 let the **caller** assume the worst: a call that is given such a value stores all that it holds through
all that it holds. That refuses very common sound code:

```ceesafe
struct Context<region r> { out: borrow mut(r) Vector<StringView<r>>; scratch: borrow mut(r) Vector<u8>; }
```

Lending a local buffer as `scratch` beside the caller's `out` would be an error, though a `Vector<u8>` cannot get into a list of
views. So exceptions were added: a mutable reference "stays out" where none fits, unless it came by a call, or is a view
on another path, and so on. Eighteen candidates and four independent reviews later:

| Review | What it found in the candidate before it |
|---|---|
| 1 and 2 | stores through references, `drop`, captures; results that hold a handle and a view |
| 3 | four causes of holes, all in the exceptions |
| 4 | a function that makes a view of a mutable reference **and stores it itself**; a value behind a `dyn`; one program that 0.95.135 refuses and the candidate accepted |

The last candidate broke none of 1,118 packages and passed an hour of fuzzing, and still had 14 known programs that fault.
It also refused sound code: a `push` into a shared `StableVector` arena, and an error list beside a file name.

**The cause is one:** the caller guesses what the body does. A loose guess is a hole and a strict one refuses sound
code. The body knows.

The candidate is on the local branch `wip/0462-values`. Its `tests/open-0462/` has the programs that this design has to
answer: `holes/` (14, to be refused) and `sound/` (14, to be accepted).

## 2. Decision

### 2.1 A function has a summary of its stores

For each function, method, closure and `drop`, the compiler works out which of these its body may do **with what one
parameter holds**, for each parameter whose type holds a mutable handle (a `borrow mut`, a `SliceMut`, or a lent
`StableVector`) of something that can hold a loan:

| Effect | Meaning | Example |
|---|---|---|
| **views** | a view that the parameter holds is stored through a handle that it holds | `t.out.push(t.text)` |
| **handles** | a handle that it holds is stored through another | `n.a.next = Some(n.b)` |
| **lends** | a view of what a handle in it refers to is stored through a handle in it | `t.out.push(t.buffer.view())` |

The same three are worked out for each **pair** of parameters where today there is one flow or none: what `j` holds, stored
through a handle in `i`. Today's flows (§25.6) stay as what a signature allows between a `borrow mut` parameter and another; a
summary says what is in fact done where no signature speaks.

A summary is a few bits for each pair. It has no field names. (§4 has the finer form.)

### 2.2 The caller applies the summary, and guesses nothing

At a call, for each effect that the callee has:
- **views**: the loans of views in the argument are added to what its handles refer to;
- **handles**: those of its mutable references are, where one fits by type;
- **lends**: both are.

No effect, no store: `Context` above costs nothing, and neither does a method that only pushes a literal beside a file
name. The loans of a value are told apart, as views or as handles, by where they came from, which candidate 18 does
already and which is the part of it worth keeping.

A lent `StableVector` counts as a handle here and in the signature: `put` of §1.1 then stores `v` through `l` as a pair effect,
and its caller is told.

### 2.3 The body

- A store of what a parameter holds through what the same parameter holds is **no longer an error in the body**. It is an
  effect of the function. Today it is N0272 for some shapes and unseen for others.
- **An arena is a handle** (added after the review, §10): what `alloc` puts in it is held by it, and what `alloc` gives reaches it.
- **A flow that the signature declares says only what that flow lets through.** A deep flow (§25.6) carries what the source's referent
  holds, so a view of the referent's own storage is not declared by it, and is N0272 (added after the review, §10).
- What a body calls adds the callee's effects to its own, through the arguments. So summaries are a **fixed point over the
  call graph**, from "nothing", growing only; recursion ends since the bits are finite. Flows and effects (ADR 0022) are
  computed so today.
- A view made of a taken-out handle (`conv(p.b.take()!)`) is **lends** when it is stored, wherever it is stored: in the
  body, or in a function that the body hands the handle to. This is the hole that review 4 found, and here it needs no
  rule of its own.

- **What was stored lasts as long as the body.** Once the body, or what it calls, has stored a loan of what a parameter reaches
  through that parameter, the caller may read it after the call. So the loan is live to the end of the body, and
  `tie(h); h.name.append("…")` is an error there (N0241). Added in step 3 (§9): the first text of this ADR did not say it. The owner
  agreed to go on with it (2026-12-30): one local rule, which leaves the summaries as they are, and not the hole of §3 that ends the design.

### 2.4 Where the body is not known

| Callee | What is assumed |
|---|---|
| a method through a `dyn` | nothing at the call. **At the coercion** `T` to `dyn I`, where `T` is known, the effects of all of `T`'s methods for `I` are applied to the value |
| a method of an interface in generic code | nothing in the generic body; at the instance, the effects of the type argument's methods |
| a function value or a closure in a field or a parameter | nothing at the call. A function that has an effect on what one parameter holds cannot be taken as a value (N0298, as for flows today) |
| a closure called where it is made | its own summary, over its captures too |
| a function of another package | its summary, from the package's interface record |
| `extern "C"` | as today: `unsafe` code's to answer for |

### 2.5 Generic code

ADR 0462 §2.3 notes which type parameters must not be written through. A summary for a generic function, computed with each
type parameter taken as a handle, says the same and more, so the two are one pass: at an instance whose type argument is
or holds a handle, the summary applies. Where the result is a store that the caller would refuse, it is refused there, as
the owner decided for ADR 0462 (N0274 at the instance). This is built after the rest and by itself, as decided.

What a generic function stores without its type parameters' methods is no part of that: such a function has a summary as any other
(the review, §10, found it left out, with `T = i32`). What is left is what a **bound's method** stores.

### 2.6 Messages

The error is at the call, where the loan ends too soon (N0243, N0240) or goes where the signature does not let it (N0272).
A note names the line in the callee that stores: "'join' stores what 't' holds through it, here". Through several
functions it names the first and the last.

## 3. How it is built, and when it is given up

The last design was found wrong late. So, in this order, and each step can stop it:

1. **A prototype of the summaries alone**, that prints them and refuses nothing. It is checked by hand on the 28 programs of
   `tests/open-0462/` and on the attack programs of the four reviews: each hole must have an effect, and each sound
   program none, or one that harms nobody.
2. **What it costs:** `check` on ceesafec at most 3 % over main, and the packages: new errors in sound code in more than a
   handful of places stop it, with the list, as decided for ADR 0462.
3. **Then the callers.** All of `holes/` refused, all of `sound/` accepted, no program refused today accepted.
4. **The fuzzer first learns** what the reviews found and it did not: a `dyn` behind which a value holds both, functions
   that store a view they make, `StableVector`, values joined over branches. It must find the holes of today's release by
   itself before an hour without one counts.
5. **An independent review.** A hole that is a slip in the code is fixed. **A hole in this design ends it**, and the
   fallback is §4's second row.

## 4. Alternatives

- **Go on with the caller's guess** (candidate 18 and a fifth review). Each review found a hole in the exceptions made for
  the one before. Advised against.
- **Regions told apart, as Rust does.** `out: borrow mut(a) Vector<StringView<b>>` with two regions says that the handle may
  be short and what goes into it long. Sound, local, and with no inference. But CeeSafe's structs are written with one
  region for both, so most of the packages' `Context`-like structs would have to be changed, or one region would have to be
  taken for two by the compiler. It is the fallback.
- **The effects written in the signature**, and not worked out: `fn join(t: Two) stores t`. The caller then depends on
  nothing hidden, and a body cannot break its callers unseen. It is one more thing to learn and to write, for a fact that
  the compiler can find. §7 asks.
- **Summaries by field** (`t.text` into `t.out`). It accepts more: an iterator with a source and a list of what it has
  seen. It needs loans by field in the caller too, which the checker does not have. It can come later without changing
  what is accepted by then.
- **Leave the hole and say so.** What is done until this is built (`threat-model.md` §4.4).

## 5. Consequences

- Programs that use freed memory stop compiling. So do some sound ones: where an effect is there but harms nobody in this
  call, since a summary does not say under which condition the body stores.
- **A function's body becomes part of what it promises.** A new store between two things that one parameter holds can make
  a caller's program an error, also in another package. The note of §2.6 says where it is. This is so of `Send` and of
  `@neverPanics` today.
- The interface record of a package carries the summaries, so records are made again once.
- What generic code and a `dyn` may do is decided where the type is known, so such errors come at the use.

## 6. Tests

Those of §3; none has been run. The corpus of `wip/0462-values` (its files for §2.2) comes back with the callers' step,
each expectation read again.

## 7. Questions

1. **Worked out, or written?** The compiler finds the effects by itself (recommended: nothing to write, and no package
   changes), or they are written in the signature?
2. **`dyn` at the coercion** (recommended: the only place where the type is known), or refuse to make a `dyn` of any value
   that holds a handle and a view? The second is simpler and refuses sound code.
3. **Stop as §3 says?** A prototype that decides nothing comes first, and a hole found in the design, not in the code, ends
   it (recommended).

## 8. Step 1: the prototype (2026-12-30)

`src/nir/stores.cee` works the summaries out, and `check --dump-stores` prints them. It refuses nothing. Measured on macOS arm64 against
0.95.138:

| Programs | Result |
|---|---|
| `holes/` (14) | each has an effect, and the store that faults is found at the caller |
| `sound/` (14) | six have no such store; in the other eight what is stored outlives the place it goes to |
| the programs of the reviews that 0.95.138 accepts and that fault (194) | the store is found in 192. The other two are another hole (below) |
| packages (730, of which 649 could be looked at) | no function has an effect that its signature does not tell |
| `check` of ceesafec | 6 of 9,335 functions are looked at; the cost is not measurable |

The other 79 packages did not check, for reasons that were there before, so nothing is known of them.

What it taught, which §2 does not say or says too narrowly:

- **Only a function with a parameter that holds a handle of something that can hold a loan is looked at.** Of any other the signature
  says all. The first prototype looked at every function and took 4.5 times as long as the whole check.
- **A lent `dyn` is a handle**, as a lent `StableVector` is (§2.2): one may be behind it. `fn go(d: borrow dyn Src, v: StringView)`
  that pushes `v` into `d.out()` is a store of `v` into `d`.
- **What an argument gives follows the parameter's type.** A list of byte slices leads to nothing that can be written, whatever the
  slices were made of, and a `borrow mut` behind a shared borrow is not written through. Without that, nearly every method of a type
  with a `borrow mut dyn` in it seemed to store.
- **A function or a closure taken as a value** (§2.4) is refused for an effect between two of its parameters too, not only for one
  within a parameter: `(s, v) => { s.out.push(v)!; }`.

**Found on the way, and not of this design:** `TypeTable.dropReadsLoans` does not look into arrays, so the `drop` of an element may read
a text that has ended: `var a = [R { v: "s" }]; let t = …; a[0].v = t.view();`. It is so in 0.95.138.

## 9. Step 3: the callers (2026-12-30)

`checkBorrows` adds the loans that a summary tells of to what the caller's locals hold (`applyStores`), and its own rules find what
ends or changes too soon. A package's record has the summaries of the bodies that its dependents skip, and its interface hash covers
them, so a body that begins to store has its dependents checked again. Measured on macOS arm64 against `main` at c89cdffa:

| Programs | Result |
|---|---|
| `holes/` (14) | all refused, at the caller |
| `sound/` (14) | all accepted |
| the programs of the reviews that `main` accepts and that fault (191) | 190 refused; the last (`review1/d5`) is generic code (§2.5) |
| those that `main` refuses (388) | all still refused |
| packages (1,366) | no new error |
| `check` of ceesafec | 26.94 G instructions, and 26.97 G before |

**Correct programs that are refused now.** Of 13 newly refused programs that did not fault, ten do store what dangles or aliases. Three
are correct:

- `link(Two { a: borrow mut x, b: borrow mut y })`, which stores `b` in `a.next`, and then `x.next` is used: a summary does not say
  which handle went where (§4 has the finer form). Two parameters with a shared region say it.
- A closure that stores a field which is given a shorter-lived view only after the closure's last call: loans do not know the order.
- A `dyn` method that takes `borrow this` and stores its argument in a `StableVector`: no signature says so, and it is N0298.

**Open:** what a bound's method stores in generic code (§2.5). The note of §2.6 names the line in the callee that stores; through several
functions it names the first only.

## 10. Steps 4 and 5: the fuzzer and the review (2026-12-30)

**The fuzzer** (`tools/ownership_fuzz.py`) learned values that hold a handle and a view, functions, methods, closures and `drop`s that store
through them, a `dyn` behind which one is, a lent `StableVector`, and values joined over branches. It then found the holes of `main` in every
file by itself, and an hour on step 3's build found two bad files in 1,180. The review had found more, so it learned two of the
review's forms as well: a view got through a reference to the owner or through a value that holds one, and a value kept in an arena. With
those, 28 of 40 files are bad on step 3's build. After round 6 it learned to take a handle out of an argument (`take`, `replace`, `pop`),
and then found that round's hole by itself on the build that had it.

**The review** was one independent reviewer in rounds, each on the build that had the last round's fixes. Every cause was read as a slip in
the code: none is a case that a summary for each function cannot express, so §3 does not end the design. `main` accepts every one of the
programs too.

| Round | Programs that fault and were accepted | Causes |
|---|---|---|
| 1 | 36 | a reborrow's loan; an arena; generic versions; deep flows; a `drop`'s own field; a lent `StableVector` behind a `dyn`; a function taken as a value where no local holds a loan |
| 2 | 4 | the end of a holder whose `drop` changes what is viewed; a holder that is an argument too; a `dyn` made in generic code |
| 3 | 17 | an arena over bytes; a pointer into an arena read after the arena; an arena lent by a field; an instance of a generic function that stores for its callers |
| 4 | 9 | an arena that a struct, a box or a vector owns. It also found correct programs refused: arena nodes, text interners, lists of observers |
| 5 | 5 | a fixed buffer over bytes that a parameter lends. It also found that the usual linked list in an arena was refused, and three rarer forms |
| 6 | 30 | a `borrow mut` taken out of a parameter: a rule added after round 4, so that arena nodes are accepted, lost its loan |
| 7 | 74 | a view got through a guard of a `RefCell` or a `Mutex` (14), and one stored through a `borrow mut dyn` (60): both let through by a rule added to accept more |

What the rounds added to §2, beside what is noted there:

- **A view got through a handle** is a loan of the value that holds the handle too. That value may end, unless a `drop` of it reaches what is
  viewed; it may not change or move.
- **What a region holds** is held by every pointer into it, since such a pointer may be read where the region is not.
- **What goes into a region** is an effect of its own, and only what the program allocates in regions is taken to be in one.
- **A `borrow dyn I`** refers only to types that implement `I`, or to what those hold.
- **What is taken is told from what is lent.** A handle that was exchanged for something else (`take`, `replace`), copied, or got through a
  shared reference no longer needs what held it; a `borrow mut` that is read through a reference is a reborrow, and does. A list whose
  `add` takes the old head and puts it in a new node depends on this.
- **A call passes on only what fits**: a reference of the argument counts only if what the store goes into can hold one of its type.
- **A `drop`, a closure and a `dyn` allocate too**: a function whose value's `drop` puts something in a region puts it there itself.

**The rules that accept more.** The holes of rounds 6 and 7 came from them: each reason below was
true of plain data, and was used beyond it. So since round 7 they apply only to **plain types** (`isPlain` in `src/nir/stores.cee`): numbers,
text, slices, arrays, vectors, structs, enums, arenas, and references to those, all the way down. A cell, a lock, a guard, a `dyn`, a closure,
a raw pointer, a type parameter, or a type that is not on that list, has the stricter rule. The rule about regions applies only where every type
the program allocates in a region is plain.

The limit is checked as a whole, and not rule by rule: a compiler built with `isPlain` always false accepts none of the 7,090 programs of
the reviews that the build before these rules refuses. The first such build found four rules that had been missed.

This was agreed with the owner on 2026-12-31, as a limit: if one more review finds a hole that comes from one of these rules, the rules go,
and with them the programs they accept (linked lists in an arena among them); they are not repaired once more.

| Rule | Why nothing is lost by it | Tests (`check-fail/stores-0464-…`) |
|---|---|---|
| Only a `borrow mut` lends its holder | a view got through a shared reference lives as long as that reference's region, whatever held it. Not so for a guard, which gives a view only while it lives | `chain-*`, `holder-*`, `guard-*` |
| A handle that is exchanged or copied does not lend its holder | the holder has another value then, or the reference was shared; read in place it is a reborrow and does | `handle-*`, `taken-*` |
| A region holds only the types that the program allocates in regions | nothing else puts a value there; where a dependency's body is not seen, a region may hold anything | `arena-*`, `drop-allocates` |
| A call passes on only what fits the type it goes into | a view has another type than what it views only for text and bytes, which count as one, and over a fixed buffer, where the rule is off. What is behind a `dyn` is not in its type | `kept-*`, `bytes-*`, `taken-bytes`, `dyn-sink*` |
| A reference leads only to loans of what it can refer to | the same; a `borrow mut` counts whatever the loan is known as (round 6) | `taken-*` |
| A plain reference is not lent to itself | a reference variable cannot be pointed at anything else (N0246) | |

**Cost.** The first builds of this step took 16 times as long as `main` on one package with large types (60.6 G instructions became 946 G);
the packages' comparison showed it, and ceesafec's own `check` did not. What a type stores is now worked out once for each type, and a
function is looked at again only when a summary it asked for has grown. That package takes 5 % more than `main` now (69.0 G against 65.6 G, 2026-12-31), and
ceesafec's own `check` 26.4 G, 1.6 % more.

**Correct programs that are refused**, beside those of §9: a second store of a `dyn` reference into the same list, or the same node of an
arena, through a struct or a method (`observers`, `observers-function`, `observers-struct`, `arena-dyn-slot`; no package in the comparison
does this); a view of an allocation that a loop makes anew each time, and a struct of
references that is assigned again on a branch while a view got through the first one is kept: loans do not know which assignment a
later use follows.

**2026-12-31: the two corpus files that failed.** The whole corpus on the build of steps 4 and 5 (macOS arm64) passed but for two:

- `run-pass/adr0210-capture-store-sources` was refused (N0272): the captures of a closure were one parameter, its environment, so
  `local.keep(v)` in its body seemed to store `v` through every capture that can hold it, `into` among them. ADR 0210 told the
  captures apart; its record (`captureStoreSources`) could not be used, since it does not see the stores a summary adds. Now, where
  a closure is made, its body is looked at once more with each capture a parameter of its own (`captureEffects`, `applyMade`): a
  store between two captures goes between those two. What goes through the environment as a whole, a borrow of a capture itself or
  a write to it, is applied as before, through every capture. Its summary, which calls and values read, is unchanged. The captures
  are taken by the stricter rules (`plain` is false for them), so none of the rules that accept more (§10) applies to them anew.
- `check-fail/store-targets-e4-sink-mut-param` had a second error, N0243 at the caller, for the store that is N0272 in `put`. A store
  of a body that has an error already is not applied at its callers (`applyStores`), as `checkStores` does not report it.

Checked: of the 1,520 review programs kept in the worktree and the 1,818 of the corpus, the change accepts one that the build before
refuses, `adr0210-capture-store-sources`, and refuses none that it accepts.
On this build, macOS arm64, 2026-12-31: the whole corpus with leak checks, 1,818 files, 0 failures; the compiler builds itself, and
its C is the same built again; `tools/ownership_fuzz.py --seconds 3600 --seed 41000`, 2,032 files, no hole but the one known
(a type parameter with two bounds, §2.5).

**The review of 2027-01-01** (one independent reviewer, on the build above; about 24,100 programs, 24,026 of them generated) found the
change unsound: 295 programs that the build before refuses were accepted and used ended memory. All have a closure that **owns** a
capture (`async move`, given to `Async.timeout`, `Async.all` or a `spawn`) and holds a loan to store through; in closures that capture
by reference it found nothing. Two causes, both in the new code: a deref of an owner (a `String`, a `Vector`, a `Box`) was taken for one
of a reference, so a view of what the closure owns was not the environment's; and a store from the environment into the environment
was left out as "there already", which it is not once captures are told apart.

As the owner decided ("B"), the rule is **narrowed, not repaired**: captures are told apart only where the closure owns none, each
being a reference or a view (`ownsCapture`); a closure that owns one is as before, its environment one parameter. The two corrections
the reviewer proposed are kept as well, since each only sends more to the rule before. The eight reduced programs are in the corpus
(`check-fail/stores-0464-owned-*`), refused with the error and at the place of the build before. If one more review finds a hole in
this rule, it goes, and `adr0210-capture-store-sources` is refused again.

**Found by the review, and older than this change:** an `async move` closure's own storage lent into a local of the function that makes
it is accepted by both builds and faults. It is in the fuzzer's `KNOWN` now; not closed here. Correct programs that both builds refuse:
a built-in `push` into a captured local, the same for a `StableVector`, a view of a capture by reference assigned into a captured
holder's field, and a store between captures of a closure made in a closure.

Checked on the narrowed rule, macOS arm64, 2027-01-01: of 28,026 programs (the review's 24,680, the 1,520 kept of the rounds before,
the corpus), it accepts 1,589 that the build before the change refuses, and every one of them runs without a fault; it refuses none
that the build before accepts, and the 295 are refused. The whole corpus with leak checks, 1,826 files, 0 failures; the compiler
builds itself, and its C is the same built again; `tools/ownership_fuzz.py --seconds 3600 --seed 42000`, 1,984 files, no hole but the
two known.

**The second review of 2027-01-01, and the rule taken out.** The same reviewer, on the narrowed rule (about 66,400 programs, 66,200
generated): 5 programs that the build before refuses were accepted and used ended memory, with closures that capture only references.
The cause is not in the per-capture analysis, which missed no store: it is older. A closure's stores are applied where it is made,
and nothing makes a second call of it conflict with the loan the first stored (a closure that grows a captured `String` and stores
a view of it, called twice). The build before refused some such programs only for a store into a bystander capture that is never
made (`into.n += 1`), which is the error that telling captures apart took away: of 2,000 paired programs, those that call the closure
once never fault; of those that call it again 655 fault, and the build before refuses 189 of them.

As agreed before the round, a hole found in the narrowed rule takes it out: **captures are not told apart**, as in the build before
(the commits of 2026-12-31 and 2027-01-01 that did so are undone in `stores.cee`; what stays is that a wrong body's stores are not
applied at its callers). So `adr0210-capture-store-sources`'s third form, a view of a local stored into a local holder beside a
parameter only counted in, is refused, a correct program: it is `check-fail/adr0210-capture-store-local-holder` now, a reviewed
change of expectation; the two forms of httpserver's S16 are still accepted. The 13 reduced programs of both rounds are in the corpus
(`stores-0464-owned-*`, `stores-0464-closure-twice-*`), each refused as by the build before.

**Open, found by the reviews, older than this ADR's steps, in the fuzzer's `KNOWN`:** a closure called again while a loan it stored
is live (the reviewer's idea, not built: what a closure stores out of a mutable capture lends the closure value too, so that a second
call conflicts); and an `async move` closure's own storage lent into a local of its maker. Correct programs both builds refuse, beside
those above: a view taken from a captured holder into a captured local one; a store between two captured local holders, or a `swap`
of them, then a read of one.

Checked with the rule taken out, macOS arm64, 2027-01-01: the whole corpus with leak checks, 1,832 files, 0 failures; the compiler
builds itself, and its C is the same built again; `tools/ownership_fuzz.py --seconds 3600 --seed 43000`, 2,112 files, no hole but the
three known; the 14 reduced programs of both rounds refused, the two older ones accepted, as by the build before.

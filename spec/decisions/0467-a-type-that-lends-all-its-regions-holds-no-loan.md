# ADR 0467 — A type that lends all its regions, and holds nothing else, holds no loan

- Status: **Accepted**, 2026-12-31 ("Build it", to "Should it build ADR 0467 as drafted?", with §6's four questions
  as recommended), and built: §8 says what the build adds to the draft. The owner asked for the recorded gaps to be
  fixed ("We need to fix bugs/gaps found in CeeSafe") and picked this one ("Wider lent region").
- The entry is ADR 0465 §1.4, "A wider case, which this ADR leaves".
- §1's findings were made with ceesafec built from main `f3c5b2be` (0.95.138 with pull requests 142 to 145),
  Linux x64. §3's were made with a scratch compiler built from the same tree with the rule in it.
- **Decision, one part:** a struct or an enum that declares regions, lends every one of them (ADR 0357 §2.6), and
  has no field or payload whose type may hold a loan, holds no loan. A value of such a type is then like a `usize`
  to the borrow checker: it is no source of a result, and storing it anywhere is no flow.
- Scope:
  - `mayHoldLoans` (`src/check/references.cee`) and one new function beside it, `holdsNoLoan`;
  - `spec/type-system.md` §25.6's lent-regions bullet and §25.7 rule 4's sentence on which values carry loans;
  - a note in ADR 0465's §1.4 and §4 (its third alternative is this rule) and in ADR 0357 §2.6;
  - the corpus: one run-pass and one check-fail program, and the last case taken out of
    `check-fail/adr0465-unnamed-region.cee` (it is this case);
  - no new syntax, no new diagnostic, no change to a type's layout, to `isScoped`, or to the back end.

## 1. Context

### 1.1 The fault

A struct whose region is named only in the parameters of a plain function value lends that region (ADR 0357 §2.6):

```ceesafe
struct Frame<region f> { depth: i32; }
struct Cb<region r> { run: fn(borrow mut Frame<r>); }     // r is lent
enum One<region r> { Text(StringView<r>), Action(Cb<r>) }  // r is not lent: Text holds it
struct Holder<region r> { one: One<r>?; }
```

A `Cb<r>` can be passed, called and kept in a local. It cannot be put into anything that holds `r` for real. On
main:

```ceesafe
fn wrap<region r>(c: Cb<r>) -> Holder<r> => Holder { one: Some(One.Action(c)) };
// N0245: the returned reference may be derived from parameter 'c', which the return type does not list; ...
//        give the function a region parameter and write it in that parameter's type and the result's

fn put<region r>(c: Cb<r>, out: borrow mut Vector<One<r>>) { out.push(One.Action(c))!; }
// N0272: this stores a value borrowed from parameter 'c' into what 'out' refers to ...
//        e.g. with a shared region: 'fn f<region r>(out: borrow mut X<r>, v: Y<r>)'

struct Plain<region f> { content: fn(borrow mut Ui<f>); }
fn pick<region f>(a: Plain<f>, b: Plain<f>, c: bool) -> Plain<f> => if (c) a else b;
// N0245: this function has several reference parameters: give the function a region parameter and write it in
//        the result's type and in the type of each parameter the result borrows from
```

In each, the message's advice is what the program already does. Nothing the author can write in the signature
makes it check: the same holds for a method (`fn into(this) -> One<r>` in `impl<region r> Cb<r>`), for an
optional (`Cb<r>?`), for a vector of them, and for a generic struct with a plain type argument (`W<r, i32>`).

### 1.2 Why

A function's flows go by names (§25.6). A lent region is no flow name, which is ADR 0357's point: a function that
is handed a `Plain<a>` and a `borrow mut Ui<b>` must be able to call one with the other. So `c: Cb<r>` has no
name. It is still a scoped type (it declares a region, §25.3), so `resolveFlows` gives it an elided name of its
own, as it does for a `StringView` written without a region. Now the borrow checker treats `c` as a value that
may hold a loan, under a name that nothing else has: it is no source of a result that names `r`, and it may not
be stored through a `borrow mut` that names `r`.

But `c` holds no loan at all. A plain `fn(..)` value is a code address (§36.1); regions are erased from types
(§25.5), so `r` in `Cb<r>` only says what the function may be called with. The loan that the checker protects is
a phantom.

### 1.3 How often

Not at all in what was looked at. A survey of the library, the compiler's sources, the corpus and fourteen
repositories of packages (CeeUI, Laravel, the editor, ceessh, cosmostore, CeeDocker, ceeusb, the AWS, HTTP, MySQL
and Redis clients, the mail server, RexCee and CosmoOS) for a struct or enum that declares a region, lends it and
holds a plain function value found one: `Cb` in
`check-fail/adr0465-unnamed-region.cee`, which is this case's own test. Every other type with regions and a
function field holds a closure reference (`borrow mut(r) fn(..)`), which is a loan and is not touched here. The
survey is a text search, so a type spread over unusual line breaks could be missed. No package's findings list
records the case. It is a hole in the rules that the compiler's own advice walks into, not something a package
waits for.

## 2. Decision

### 2.1 The rule

A struct or an enum **holds no loan** when all of these hold:

1. it declares at least one region parameter;
2. it lends every region it declares (ADR 0357 §2.6, ADR 0424): each is named by some field or payload, and only
   in the parameter types of function types or as a region that another type lends. A region that no field names
   is the type's own (ADR 0465) and is not lent, so a type with one is outside this rule;
3. no field or payload has a type that may hold a loan: each is a type that is not scoped, or one that itself
   holds no loan by this rule.

The rule goes through `T?`, `Result<T, E>`, arrays, `Vector<T>` and `StableVector<T>`: each holds no loan when
what it is made of holds none. A closure's environment is never such a type. In generic code a type that mentions
a type parameter keeps §25.7 rule 5: it may hold a loan.

§25.7 rule 4 says "a value carries loans only if its type can hold one (a scoped type, or rule 5's)". The rule
adds: "and not a type that holds no loan (§25.6)".

### 2.2 What follows

- `wrap`, `put`, `pick`, `pair`, the method forms, the optional, the vector and `W<r, i32>` of §1.1 check.
- A parameter of such a type gets no elided name, and a result of such a type has no sources.
- ADR 0357's shape is untouched: `fn show(p: Plain, ui: borrow mut Ui) { draw(p, mut ui); }` checks as today.

### 2.3 What stays

- The type is still scoped (§25.3): where a scoped type may not go (a static, another thread), it still may not.
  Only the question "may a value of this type hold a loan" changes.
- A field that omits its region is a scoped type, so it keeps the struct a loan holder:
  `struct Named<region r> { run: fn(borrow mut Frame<r>); label: StringView; }` stays as today (N0272 and N0245
  where `label` would escape).
- A type argument that holds a loan does too: `W<r, StringView<s>>` stays as today.
- A closure reference is a loan: `Stack<r, f>` with `content: borrow mut(r) fn(borrow mut Frame<f>)` stays as today.
- A token whose region no field names (ADR 0465's `Guard<region r> { index: usize; }`) stays as today: what it
  was made from stays borrowed while it lives.

### 2.4 Why it is sound

Under conditions 2 and 3 there is no place in the value where a reference, a view, a slice, a closure reference
or a value of a type parameter's type could be: each of those is a scoped type or mentions a type parameter, and
condition 3 rules both out, at every depth. What is left is scalars, owned values, raw pointers (no loan,
§27.1) and plain function values (no loan, §36.1). ADR 0465 set this rule aside for one reason: "no field names a
region" does not mean "no field holds a loan", since a field may omit its region. Condition 3 is the look through
every field's type that it said would be needed.

## 3. Checks before the build

On a scratch compiler built from main with the rule in `mayHoldLoans` (nothing committed, nothing public):

| Check | Result |
| --- | --- |
| §1.1's shapes: result, store, two parameters, pair | all check |
| Method receiver, enum, `Cb<r>?`, `Vector<Cb<r>>`, `W<r, i32>` | all check (six errors on main) |
| ADR 0357's `show` and `show2` | check, as on main |
| Omitted-region field, loan-holding type argument, closure reference (§2.3) | refused with main's four errors |
| Token whose region no field names | refused as on main (N0241) |
| A program of the new shapes, built and interpreted | prints the same two lines both ways |
| Corpus, check-pass | 55 of 55 |
| Corpus, check-fail | 632 of 633: only `adr0465-unnamed-region.cee` line 50, which is this case |
| 100 package directories of the 14 repositories, whole-program check | same output as main in all 100 |

The full suite was not run on the scratch copy: it was run once on the built compiler, and the ROADMAP's row says
what it gave. The package comparison shows that nothing that checked is
refused and no message changed. It cannot show a borrow that is no longer kept (§5, point 1); §1.3's survey is
what speaks to that.

## 4. Alternatives

1. **Give such a type its lent regions as names, where it has no other name.** Tried on a scratch compiler. It
   fixes `wrap`, `put`, `pick` and `pair`, the corpus and the 100 package directories are as with the proposed
   rule, but it refuses `show` and `show2` (N0272 at the call of `draw`): the shape ADR 0357 §2.6 was made for,
   for a type whose regions are all lent. Not proposed.
2. **Count lent regions for a result's sources only** (ADR 0465's second alternative). It leaves `put`, and a
   result would carry a closure's environment whenever it names the lent region. Not tried.
3. **Ask whether the target's type could hold the parameter's type at all**, store by store. More code in the
   borrow checker for the same programs. Not tried.
4. **The same rule without condition 2** (any type with no loan-holding field). Wrong: it would end the borrow
   of every token whose region no field names, which ADR 0465 just made the way to write one.
5. **Leave it.** §1.3 found no package that needs it. What it costs to leave: three messages whose advice does
   not work, and a kind of value that cannot be collected.

## 5. Consequences

1. **A type of this kind can no longer serve as a borrow token.** On main, with
   `struct G<region r> { index: usize; run: fn(borrow mut Frame<r>); }` and
   `fn lock<region r>(v: borrow mut(r) Vector<i32>) -> G<r>`, the vector stays borrowed while the `G` lives
   (N0241 on a `push` in between). With the rule it does not: a `G` holds no loan. No safe program becomes
   unsound, since a `G` has nothing to dangle. Code that builds a token on `unsafe` and wants the borrow kept
   declares a region that no field names (ADR 0465). §1.3 found no such type today.
2. `check-fail/adr0465-unnamed-region.cee` loses its last case; it moves to the new run-pass test.
3. **Overlap with ADR 0464** (Proposed), which lists `src/check/references.cee` and `src/nir/borrow.cee` in its
   scope. This change is one line in `mayHoldLoans` and a new function beside it; whichever lands second merges
   main first.
4. The three messages' advice stays as it is: with the rule, it works for these types too.

## 6. Questions, answered as recommended

1. **Should a raw pointer field keep the type a loan holder?** Recommended: no. A raw pointer is no loan (§27.1),
   and a token over one already has a way to keep its borrow (a region that no field names). The other answer is
   the careful one for `unsafe` code and costs a common shape, a callback with a `data: *mut u8` beside it.
2. **Through which containers does the rule go?** Recommended: `?`, `Result`, arrays, `Vector` and
   `StableVector`, as built in the scratch copy. A user's own generic container of such values holds a type
   argument that holds no loan, and its own regions decide the rest.
3. **Should the rule apply in generic code to a type that mentions a type parameter?** Recommended: no. `W<r, T>`
   with an open `T` keeps rule 5; each use with a plain type argument is judged where it is written.
4. **A new diagnostic or a note on the old ones?** Recommended: neither.

## 7. Tests

- `run-pass/adr0467-all-lent-holds-no-loan.cee`: a result, a store through a vector with the region written and
  omitted, the two-parameter pick and pair, a method that consumes `this`, an optional, a vector of them, an enum
  that lends its region, `Tagged<r, i32>`, and ADR 0357's `show` and `show2`; each function held is called, and
  the fifteen numbers printed are the expected output.
- `check-fail/adr0467-all-lent-holds-no-loan.cee`: §2.3's four shapes with main's errors (N0272, N0245 three
  times), and ADR 0465's token still keeping its borrow (N0241).
- `check-fail/adr0465-unnamed-region.cee`: the `wrap` case and its types removed.

## 8. As built

The change is §2.1's: `mayHoldLoans` asks `holdsNoLoan` last, which is the scratch copy's function of §3 with its
comment written. What the build adds to the draft or does otherwise:

1. **No check-pass program.** The draft's §7 put ADR 0357's `show` and `show2` in a check-pass program. A
   check-pass program carries its expected tree beside it; the two functions are in the run-pass program instead,
   where they are also called, so the first alternative of §4 still cannot come back unnoticed.
2. **More shapes in the run-pass program** than the draft listed: the store with the regions omitted
   (`putElided`), `pair`, an enum that itself lends its region (`Act`, with a variant that names nothing), and
   `maybe(null)`.
3. **The generic struct is called `Tagged`**, not `W`, in the tests.
4. **§2.3's first point was not tried** beyond reading: `isScoped` is not changed, so where a scoped type may not
   go, such a type still may not.
5. **The note in ADR 0465** is in two places: a sentence at the end of its §1.4 and one in its §4, alternative 3.

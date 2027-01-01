# ADR 0465 — A region that no field names is the type's own, not lent

- Status: **Accepted**, 2026-12-30 ("Build it", to "Should it build ADR 0465 as drafted?", with §6's four questions
  as recommended), and built: §8 says what the build adds to the draft. The owner asked for the recorded gaps to be
  fixed ("We need to fix bugs/gaps found in CeeSafe") and picked this one ("CeeUI region fields").
- It comes from CeeSafe/CeeUI's `CEESAFE-FINDINGS.md`, R11: "A type whose region no field uses is taken as borrowing
  from itself through an interface. An impl of `Modified<r>` for `ShapeView<r>` (a region no field names) whose
  `boxed` puts `this` in the box is N0245 […] ADR 0357 §2.6's `lendsRegion` finds the region lent (no field names it
  outside a function type's parameters, vacuously) […] A region that no field names at all could count as held, not
  lent."
- §1's findings were made with ceesafec built from main `9b67e7ff` (0.95.137 with pull requests 140 and 139), Linux
  x64.
- **Decision:** a struct or an enum lends a region only when a field names it, and names it only where ADR 0357 §2.6
  says. A region that no field names is an ordinary region of the type: a flow name of its receiver, of a parameter
  and of a result of its type, and of `Self`.
- Scope:
  - `lendsRegion` and `lendsEnumRegion` (`src/check/builder.cee`): one more condition each;
  - `spec/type-system.md` §25.6, the bullet on lent regions; a line in ADR 0357 §2.6 and in ADR 0424;
  - the corpus: one run-pass and one check-fail program (§7);
  - no new syntax, no new diagnostic, no change to the borrow checker, to a type or to the back end.
- ADR 0464 (proposed the same day: what a function stores, worked out from its body) has
  `src/check/references.cee` in its scope, whose `resolveFlows` asks `lendsRegion`. This ADR changes the answer and
  no line of that file (§5).

## 1. Context

### 1.1 The fault

```ceesafe
interface Boxed<region r> {
    fn boxed(this) -> Holder<r>;
}
enum One<region r> { Text(TextV<r>), Shape(ShapeV<r>) }
struct Holder<region r> { one: One<r>?; }
struct TextV<region r> { text: StringView<r>; }
struct ShapeV<region r> { kind: i32; }          // no field names r

impl<region r> Boxed<r> for TextV<r> {
    fn boxed(this) -> Holder<r> => Holder { one: Some(One.Text(this)) };     // checks
}
impl<region r> Boxed<r> for ShapeV<r> {
    fn boxed(this) -> Holder<r> => Holder { one: Some(One.Shape(this)) };    // N0245
}
```

Main says of the second `boxed`: "the result may be derived from parameter 'this', but the interface's method
declares no such flow, so a caller through the interface would not know of the borrow". The interface does declare
it: its receiver has the interface's region `r` (ADR 0427 §2.6) and so has the result.

It needs no interface. Each of these is refused on main too:

```ceesafe
struct ShapeV<region r> {
    kind: i32;
    fn boxed(this) -> Holder<r> => Holder { one: Some(One.Shape(this)) };    // N0245
}
fn wrap<region r>(s: ShapeV<r>) -> Holder<r> => Holder { one: Some(One.Shape(s)) };   // N0245

struct Mark<region u> { id: i32; label: StringView; }    // a field that omits its region (§25.2)
fn label<region u>(m: Mark<u>) -> StringView<u> => m.label;                  // N0245
fn keeps<region u>(m: Mark<u>, ui: borrow mut Ui<u>) { ui.names.push(m.label)!; }    // N0272
```

The last message advises "a shared region: `fn f<region r>(ui: borrow mut X<r>, v: Y<r>)`", which is what `keeps`
is written with. So a region that no field names can be written on a type and then used for nothing: no result and
no `borrow mut` parameter can take, under that name, what a value of the type holds.

### 1.2 Why

`resolveFlows` (`src/check/references.cee`) leaves a region that the type lends out of the flow names of a receiver,
of a parameter and of a result of that type (ADR 0357 §2.6). `lendsRegion` answers that a region is lent when no
field names it outside the parameter types of function types. With no field that names it at all, that holds
vacuously. The parameter is still of a scoped type, so it gets a fresh name of its own, as an elided region does
(§25.6); the borrow checker then finds the result, or the store, derived from a parameter under a name that the
signature gives to nothing else. For an impl the flows are narrowed to the interface's (§21.1), hence the wording
of the first message.

ADR 0357 §2.6's reason for a lent region is that "a value of such a type holds no loan under `f`". That is so of
`Stack<r, f>` with `content: borrow mut(r) fn(borrow mut Frame<f>)`. It is not known of a region no field names:

- regions in fields may be omitted and are then not checked (§25.2), so `Mark<u>` above holds a view under no name,
  and `u` is the only name a signature has for it;
- or the region marks the family a value belongs to, as `ShapeView<r>` is one of the views that `OneView<r>` holds:
  the value holds nothing, and its author wrote `r` so that it goes where the others go.

In both, the author's `r` means "what this value holds", which is what a region of a type means everywhere else.

### 1.3 How often

Counted in the sources, by a script that reads each `struct` and `enum` with region parameters and its fields:

| Where | Types with region parameters | With a region no field names |
| --- | --- | --- |
| The 14 package repositories cloned here (CeeUI, laravel, ceesafe-editor, ceessh, cosmostore, CeeDocker, ceeusb, awsclient, httpclient, mailserver, mysqlclient, redisclient, RexCee, CosmoOS) | 187 | 2: CeeUI's `DividerView<r>` and `SymbolView<r>` |
| CeeSafe's `lib` | | 7: `SliceAccess`, `SliceSplitting`, `SliceIteration`, `SliceValueIteration`, `TextSearch`, `ByteSearch`, `ByteAppend` |
| The corpus | | `Stack<r, u>` in three ADR 0427 programs, `Point<r>` in one, `Holder<r>` in one, and five in `check-fail/region-declarations.cee` |

`ShapeView<r>` was a third in CeeUI when R11 was written (0.95.114); its fields name `r` since. CeeUI rebuilt it
field by field in `boxed`, and gives `SymbolView` a `kept()` for the same reason.

The library's seven are holders of static functions ("the struct is never made"): their functions have no receiver
and name `r` on their own parameters, so nothing of theirs asks whether the struct lends `r`.

### 1.4 A wider case, which this ADR leaves

A region that is lent for real has the same wall on one side:

```ceesafe
struct Cb<region r> { run: fn(borrow mut Frame<r>); }          // r is lent: named only in a parameter
enum One<region r> { Text(TextV<r>), Action(Cb<r>) }
fn wrap<region r>(c: Cb<r>) -> Holder<r> => Holder { one: Some(One.Action(c)) };   // N0245 on main
```

`Cb<r>` holds no loan under `r`, and `Holder<r>` holds `r` through its other variant, so the result names `r` and
the parameter does not. No package's list records it. §4 says what would take it away and why that is not proposed
here. ADR 0467 took it away since.

## 2. Decision

### 2.1 The rule

A region parameter of a struct is **lent** when **at least one field's type names it**, and every field's type that
names it does so only in the parameter types of function or closure types, or as a region that another type lends.
An enum lends a region in the same way over its variants' payloads (ADR 0424).

A region parameter that no field names is **not lent**. It is a region of the type as any other.

### 2.2 What follows

- A receiver, a parameter and a result of the type have the region as a flow name, and so has `Self` in the type's
  own functions. §1.1's five functions check: each has the flow it was written with.
- A type that holds such a type holds the region: `struct Outer<region f> { inner: ShapeV<f>; }` does not lend `f`.
- A caller sees the flows: `s.boxed()` may hold what `s` holds, and `keeps(m, mut ui)` may store what `m` holds in
  what `ui` refers to. Where the value holds nothing, nothing is carried.

### 2.3 What stays

- A region named only in parameter positions is lent as before: ADR 0357's probe, `VStack(c).spacing(2).draw(mut ui)`
  with `this: Stack<r, f>` and `ui: borrow mut Ui<f>`, and ADR 0424's `Content<r, u>`.
- An imported struct lends nothing, as before.
- §1.4's case is as it is on main.

### 2.4 Why it is sound

The rule only adds flow names to signatures. A flow that a signature declares is one that every caller is held to,
and a body may do only what its signature declares. So a body that this accepts has a flow its callers know of, and
nothing that was refused for a missing flow is let through without one.

## 3. Checks before the build

Measured on 2026-12-30 with a copy of the compiler that had §2.1's rule and nothing else, over main at `9b67e7ff`.
§8 has the checks of the build itself.


- §1.1's programs check, and the first builds and runs.
- **CeeUI with its workaround taken out** (`boxed` of `ShapeView` and of `SymbolView` moving `this` into the box):
  main says N0245 for `SymbolView`; the copy checks `ceeui` clean.
- **The packages**, `check --whole-program --offline` with main's compiler and with the copy: of 100 package
  directories in the 14 repositories, 44 check clean with both, 23 of CeeUI's 24 among them and all 10 of ceeusb's.
  The other 56 stop with both at a dependency that is not fetched here (N0323, N0322) or at a pinned compiler
  version (N0321), so they say nothing; §1.3's count says that none of them has such a type.
- **The corpus**, its check-pass, check-fail, run-pass, run-fail and ffi families, 1,466 files: every one gives what
  it gives on main. 55, 630, 87 and 28 pass, and of run-pass 662 pass and the four that need IPv6 fail, as they do
  on main on this machine. So no program of the corpus is newly refused, and no error that a check-fail program
  expects is lost; the ADR 0427 programs' `Stack<r, u>`, whose `u` no field names, among them.
- **What is newly refused** is a caller that had no flow to answer for:

  ```ceesafe
  fn draw<region u>(m: Mark<u>, ui: borrow mut Ui<u>) { … }
  fn elided(m: Mark, ui: borrow mut Ui) { draw(m, mut ui); }     // N0272 with the rule; checks on main
  ```

  `draw` now says that it may store what `m` holds, and `elided` does not let its `m` flow to its `ui`. Writing
  `elided` with the shared region, as the message says, checks.

## 4. Alternatives

1. **Leave it, and keep the workarounds.** CeeUI's two are a dozen lines. But the fault is not CeeUI's alone: the
   message's own advice does not work for such a type (§1.1's `keeps`), and a field that omits its region has no
   name at all.
2. **Count a lent region for a result's sources** (a parameter's lent regions would be names when the result's
   sources are worked out, and not for stores). It would take §1.4's case away too. It is not proposed: a result
   would then carry everything a `Stack<r, f>` holds, its closure's environment under `r` included, whenever the
   result names `f`, which is what ADR 0357 §2.6 removed. Not tried.
3. **Say that a type which lends all its regions holds no loan**, so that the borrow checker gives such a parameter
   nothing to carry. It reads well for `Cb<r>` and for a marker. It is wrong for `Mark<u>`: a field may omit its
   region (§25.2), so "no field names a region" does not mean "no field holds a loan". It would need every field's
   type looked through for an omitted region. Not tried. (ADR 0467 is this rule with that look: every field's type
   must be one that may hold no loan, and a region that no field names is not lent, so `Mark<u>` is outside it. It
   takes §1.4's case away.)
4. **Refuse a region parameter that no field names** (a new error). It would break the library's seven holders and
   CeeUI's two markers, which are written on purpose.

## 5. Consequences

- A program that compiles today can be refused: a call that gives a value of such a type and a `borrow mut` under
  the same region, from a function that does not let the one flow to the other (§3). None was found in the 44
  packages that check here, in the library or in the corpus (§3).
- CeeUI can take its two workarounds out once it needs a ceesafec with this; that is CeeUI's change.
- Interface records (ADR 0082) are keyed by the compiler's executable, so no record made before is used after.
- ADR 0464, proposed the same day, works out what a function stores from its body and lists
  `src/check/references.cee` in its scope. This ADR changes what `lendsRegion` answers, which that file asks in
  `resolveFlows`; it changes no line there. Whichever is built second reads the other's result.

## 6. Questions, answered as recommended

The recommendation was to build §2.1 as written, and each question's recommended answer is the one taken.

1. **The rule itself**: a region no field names is the type's own (recommended), against alternative 2 or 3.
2. **§1.4's case** (a region lent for real, put into a type that holds it): leave it, with a line in the ROADMAP's
   record of what is not done (recommended), or take it up as an ADR of its own.
3. **The library's seven holders** stay as they are (recommended): nothing of theirs changes.
4. **CeeUI's workarounds**: say in the pull request that they can go, and leave the change to CeeUI (recommended).

## 7. Tests

- `tests/reference/tests/corpus/run-pass/adr0465-unnamed-region.cee`: §1.1's programs, with the interface (called
  directly and through a bound `T: Boxed<r>`) and without; a type that holds such a type; an enum with a region that
  no payload names; a field that omits its region, returned and stored under the type's region, with a caller that
  shares the region; and ADR 0357's shape beside them, to show that a region lent for real still is. Twelve expected
  lines, worked out by hand.
- `tests/reference/tests/corpus/check-fail/adr0465-unnamed-region.cee`: §3's `elided` (N0272); a temporary's view
  given to the same function (N0272); a result under another region (N0245); and §1.4's case (N0245), so that a
  later change to it is seen.

## 8. As built

The rule is §2.1's, in `lendsRegion` and `lendsEnumRegion` with the new `namesRegionAnywhere`
(`src/check/builder.cee`); nothing else of the compiler changes. What the build adds to the draft:

1. **`namesRegionAnywhere` counts every place a type can name a region**: a type argument, a reference's sources, a
   function or function pointer type's parameters and result, and through `?`, arrays, pointers and `dyn`. The draft
   said "a field names it" and did not list them.
2. **Two tests the draft did not name**: an enum whose region no payload names (`Level<r>`), since
   `lendsEnumRegion` has the condition too, and a temporary's view given to a function that stores it
   (`local`, N0272), which is the flow the rule makes a caller answer for.
3. **Notes where the old wording stood**: ADR 0357 §2.6 and ADR 0424 §2 each say that a region is lent only when
   something names it. type-system.md §25.6's bullet on lent regions has the rule and both of §1.2's cases.
4. **Main had moved** to 0.95.138 (the release of ADR 0462 §2.1) when this was built, so §3's checks were made again
   on the build: the corpus, the 100 package directories (the same answer as the compiler before the change in every
   one, 44 of them clean) and CeeUI's `ceeui` without its two workarounds (clean). ROADMAP.md §10's row has them
   with the rest of what was run. Main moved once more before the pull request, with the drop of an array's
   element (pull request 142); the row says what was run again on it.

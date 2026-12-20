# ADR 0427 — Interfaces with region parameters, and interface methods with regions of their own

- Status: **Accepted** by the owner, 2026-12-20 ("Yes, I accept ADRs 0425–0430 as recommended"): every question for the
  owner answered as recommended. Proposed the same day; **implemented** in PR #33 and released in ceesafec 0.95.114
  (§6). Raised by CeeUI (its CEESAFE-FINDINGS R2): its 13 views that are not containers each carry one-line copies of 37
  modifiers, about 820 generated lines, because no interface can give them the modifiers once. ADR 0086 gave interfaces
  default methods; the limit is regions, not defaults.
- Scope: type-system.md §21.1–§21.2 (interfaces, impls, bounds), §25 (regions), §37.1 (dyn compatibility),
  `src/check` (interface declarations, impl matching, method lookup through an impl), the guide's interfaces page.
  The largest of the proposals from CeeUI's findings: an owner's choice, and a release of its own if accepted.

## 1. Context

CeeUI's views are values with a region: `TextView<r>` shows a `StringView<r>`. A modifier puts a view in a box and
styles the box. For `Text` it is written, by `tools/gen_view_modifiers.py`, as:

```ceesafe
impl<region r> TextView<r> {
    public fn padding<region u>(this, v: f32) -> Stack<r, u> => boxAround(false, OneView.Text(this)).padding(v);
    public fn frame<region u>(this, width: f32, height: f32) -> Stack<r, u> =>
        boxAround(false, OneView.Text(this)).frame(width, height);
    // … 35 more, and the same 37 for Button, Toggle, Slider, TextField, Picker, …
}
```

Each line differs only in how the view becomes a `OneView`. The natural code is one interface with one required
method and 37 default ones (ADR 0086 §2.1):

```ceesafe
interface Modified<region r> {
    fn boxed<region u>(this) -> Stack<r, u>;
    fn padding<region u>(this, v: f32) -> Stack<r, u> => this.boxed().padding(v);
    fn frame<region u>(this, width: f32, height: f32) -> Stack<r, u> => this.boxed().frame(width, height);
}

impl<region r> Modified<r> for TextView<r> {
    fn boxed<region u>(this) -> Stack<r, u> => boxAround(false, OneView.Text(this));
}
```

Today neither half checks (probes, ceesafec 0.95.113, 2026-12-20):

- `interface Modified<region r>`: N0216 "interfaces cannot have region parameters".
- `fn boxed<region u>(this) -> …` in an interface: N0216 "an interface's methods, and the methods that implement one,
  cannot declare region parameters of their own; use the type's regions (type-system.md §25.1)".

An interface without regions and with default methods checks and runs (`interface Modified { fn boxed(this) ->
Boxed; fn padding(this, p: u32) -> Boxed { … } }` printed 8), so this is the whole gap.

## 2. Decision

1. **An interface may declare region parameters**, `interface I<region r, …>`, after the type parameters' rules
   (§21.1). Its methods' signatures may name them. A bound names them as a generic type does: `T: Modified<r>`.
2. **An impl gives them**: `impl<region r> Modified<r> for TextView<r>`. The usual coherence rule (one impl of an
   interface for a type) counts `Modified<r>` for every `r` as one interface: a type cannot implement `Modified<a>`
   and `Modified<b>` separately.
3. **An interface method may declare region parameters of its own**, `fn boxed<region u>(this) -> Stack<r, u>`. An
   impl's method declares the same number in the same order; they are matched by position, as type parameters are.
   A default method's body is checked once, generically, against the interface's declarations; each impl's copy is
   then an instance, as for a default method today (ADR 0086 §2.1).
4. **Method lookup is unchanged.** `Text("x").padding(8)` finds `padding` through the impl, with `r` taken from the
   receiver's type and `u` inferred at the call (§20.2), as for an inherent method with a region parameter today.
5. **No `dyn`.** An interface with region parameters, or with a method that has region parameters, is not dyn
   compatible (§37.1; N0268 with a message naming the region). A table holds one function per method, and a method
   with its own region parameter would need one per region. Bounds (static calls) cover CeeUI's case.
6. **Flows (§25.6).** A region parameter of an interface is a region of the bound type for flow purposes: a call
   through `T: Modified<r>` sees the same flow names as a call to the impl's method would. ADR 0357 §2.6's lent
   regions are decided on the concrete type, after the impl is chosen, so nothing new is lent through an interface.

## 3. Options not taken

- **Forward a set of methods to a conversion** (`@forward(Stack, boxed)`: every method of `Stack` that takes `this`
  and returns `Stack<r, u>` is given to `TextView<r>` as `this.boxed().m(…)`). It solves CeeUI's case without
  touching interfaces, but adds a second kind of method reuse beside interfaces, and does not help a generic
  function that wants any view (`fn card<V: Modified<r>>(v: V)`).
- **Only §2.3** (method-level regions, no interface regions). The required method then cannot name the view's own
  region, so `boxed` cannot return `Stack<r, u>`.
- **Leave it to the generator.** It works, and CeeUI's `--check` keeps it honest, but each new modifier is 13 more
  lines, and each new view 37.

## 4. Consequences

- Tests (run, §6): `run-pass/adr0427-interface-region-parameters.cee` (CeeUI's case in small: two views with a
  region, a required `boxed` and two default modifiers, used through the impl and through a bound);
  `check-fail/adr0427-interface-regions-refused.cee` (§2.2, §2.3's count, both halves of §2.5);
  `check-fail/adr0427-flow-through-a-bound.cee` (§2.6, beside the same flow through the impl).
- CeeUI could replace the 820 generated lines with 13 impls of one method each, and remove
  `tools/gen_view_modifiers.py`.

## 5. Questions for the owner

1. Accept the feature at all, given its size (recommended: yes, as its own release), or keep CeeUI's generator?
2. Coherence (§2.2): one impl per interface for every region (recommended), or allow impls for different regions
   apart?
3. `dyn` (§2.5): refuse such interfaces (recommended), or allow `dyn` when only the interface, and no method, has
   region parameters?

## 6. As implemented (2026-12-20)

- **§2.1.** The parser keeps an interface's region parameters apart from its type parameters (`InterfaceParts.regions`;
  `regionParameters` of an `interface` node in `--dump-ast=json`, which tooling.md §13 already listed). They are in
  scope in its methods' signatures and default bodies (`regionScope`), and in the bounds of its type parameters. A
  reference `I<r, T>` checks the region arguments and erases them, as a struct's (`resolveInterface`); all of them
  may be left out. A bound's own regions are in scope where it is written: the bounds of a generic function's,
  method's, struct's, enum's and interface's type parameters may name that declaration's regions
  (`fn card<region r, V: Modified<r>>`), which they could not before.
- **§2.2** needed no code: regions are erased, so a second impl for other region arguments is the duplicate impl it
  always was (N0267, "already implements").
- **§2.3.** The two N0216 refusals are gone. An impl's method with another number of region parameters of its own is
  N0267, beside the rule for type parameters. `check-fail/method-regions.cee` now expects that N0267 instead of two
  N0216s, and `parse-fail/region-on-interface.cee`, which pinned the old refusal, is removed: the run-pass test
  covers the opposite.
- **§2.5** is N0331 (the dyn-compatibility diagnostic, §37.1), not N0268 as §2.5 said: "it has the region parameter
  'r', …" for an interface with regions (checked first, with its supertraits), "has region parameters of its own"
  for a method.
- **§2.6.** An interface method's receiver carries the interface's regions as flow names, as a struct's method's
  carries the struct's (`resolveFlows`), and a bound `V: Modified<r>` gives a `V` the name `r`
  (`collectFlowNames`). So the impl's `boxed`, whose result is derived from `this`, conforms, and a view of a local
  returned through a bound is N0244, as through the impl.
- Checked (2026-12-20): the three tests natively, interpreted and with `--check-leaks`; the whole corpus;
  `fmt --check`; `tools/ast_json_check.py`.
- **The formatter** (found by CeeUI; fixed in PR #35, released in 0.95.115): `ceesafec fmt` passed an interface's
  region parameters over,
  so they were spaced as loose tokens, `interface Modified < region r > {`. It writes them as a struct's now,
  `interface Modified<region r> {`; tests/formatting/interface-regions is the snapshot.

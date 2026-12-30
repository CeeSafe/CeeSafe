# ADR 0424 — An enum lends a region as a struct does

- Status: **Accepted** by the owner, 2026-12-19 ("Yes, I accept ADRs 0420-0424"). Proposed the same day; **implemented**
  in PR #30 and released in ceesafec 0.95.113. Found by CeeUI (its CEESAFE-FINDINGS R1): a view that keeps its content
  block in an enum (`Block(…)` or `Empty`) could not be drawn into the `Ui` beside it, so CeeUI keeps such blocks in
  optional struct fields.
- Scope: type-system.md §25.6 (lent regions), `src/check/builder.cee` (`lendsEnumRegion`, `typeLendsRegion`) and
  `src/check/references.cee` (flow names of a parameter, and of `this` in an enum's `impl`), two corpus tests.

## 1. Context

ADR 0357 §2.6 made a struct's region parameter **lent** when every field's type names it only in the parameter types
of function or closure types, or as a region another struct lends. A value of the struct holds no loan under a lent
region, so that region is no flow name of a parameter, receiver or result of the struct's type. That is what lets
`VStack(c).draw(mut ui)` check: `Stack<r, f>` and `ui: borrow mut Ui<f>` share no flow name.

The rule names structs only. A block that may be missing is naturally an enum:

```ceesafe
enum Content<region r, region u> {
    Block(borrow mut(r) fn(borrow mut Ui<u>)),
    Empty,
}
struct Stack<region r, region u> { content: Content<r, u>; }

draw(stackOf((x: borrow mut Ui<u>) => { n += 1; }), mut ui);
// N0272: this stores a value borrowed from a temporary value into what 'ui' refers to
```

`u` is named by the enum, not by a struct that lends it, so `Stack` does not lend `u` either. The temporary closure
then seems to flow into `ui`. A method of the enum's own `impl` (`content.into(mut ui)`) has the same problem
through `this`. The reasoning of ADR 0357 §2.6 never depended on the value being a struct: what a closure is given
is given at the call, and a payload is a field.

## 2. Decision

1. **An enum lends its region parameter `u` when every variant's payload names `u` only where a struct's field
   could while lending it**: in the parameter types of function or closure types, or as a region that a struct or
   enum lends (`lendsEnumRegion`). `Content<r, u>` above lends `u`. It does not lend `r`, which is the closure
   reference's own region.
2. **The places that ask whether a type lends a region ask the same of an enum** (`typeLendsRegion`):
   1. A struct field or payload of type `Content<r, u>` names `u` as a region that another type lends, so
      `Stack<r, u>` lends `u` too (`namesRegionOutsideParameters`).
   2. A lent region is no flow name of a parameter or result of the enum's type (`collectFlowNames`).
   3. In a function of the enum's own `impl`, it is no flow name of `this` or `Self`, as for a struct's methods
      (`ownerLends`).
3. **What does not lend stays as it was.** A variant that holds a `StringView<u>`, a reference under `u`, or a
   function type that returns something under `u` means the enum does not lend `u`. Nor does any struct that holds
   the enum. The depth limit (8) and imported types (never lent) are as for structs.
4. Since ADR 0465 an enum, like a struct, lends a region only when some payload names it: a region that no payload
   names is the enum's own, and a flow name.

## 3. Options not taken

- **Leave it, and keep blocks in optional struct fields.** This is CeeUI's workaround. It works for one block, but a
  view with two kinds of content (a block, or a fixed list) has to spread one choice over several optional fields.
- **Lend type parameters too** (a `T` used only in parameter positions; ADR 0357 §2.6 leaves it out). This is a
  separate question, about types, not regions, and has no finding behind it.

## 4. Consequences

- `tests/reference/tests/corpus/run-pass/adr0424-an-enum-lends-a-region.cee`: CeeUI's case, a block kept in an enum
  behind a struct and drawn into a `borrow mut Ui<u>`; an empty one; a method of the enum's `impl` (expected 11 and
  7, counted by hand). With the released compiler it fails, N0272 twice. Checked with `--check-leaks`.
- `tests/reference/tests/corpus/check-fail/adr0424-an-enum-that-holds-the-region.cee`: an enum with a variant that
  holds a `StringView<u>` does not lend `u`, and the view still cannot flow into `sink` (N0272).
- As with ADR 0357 §2.6, this only removes flows: it accepts more programs and rejects none. The whole corpus passes
  unchanged.

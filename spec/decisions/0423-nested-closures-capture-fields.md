# ADR 0423 — A closure inside a closure captures the fields it names

- Status: **Accepted** by the owner, 2026-12-19 ("Yes, I accept ADRs 0420-0424"). Proposed the same day; **implemented**
  in PR #30 and released in ceesafec 0.95.113. Found by CeeUI (its CEESAFE-FINDINGS R6): SwiftUI's presentations with a
  binding could not be written, so CeeUI keeps its sheets', alerts', tab views' and navigation stacks' state in its
  `Ui`, by name.
- Scope: type-system.md §36.2 (field-precise captures), the checker's capture walk (`src/check/closures.cee`,
  `fieldPrecise`'s `walkExpr`), the building of a closure's environment (`src/nir/nir_builder.cee`), three corpus
  tests. No new syntax.

## 1. Context

A closure captures a struct local field by field when its body reaches it only through its fields (§36.2, M13 G5):

```ceesafe
hold(mut app.shown) { app.count += 1; }        // checks: the block lends app.count, the call app.shown
```

The rule stopped at a nested closure. If the block holds another closure that names the local, the outer one
captured it whole, whatever the inner one named:

```ceesafe
hold(mut app.shown) { twice { app.count += 1; } }
// N0241: cannot borrow 'app' as mutable while 'app.shown' is borrowed
```

Nesting is what a UI written with blocks is made of: a sheet's block holds buttons, and each button's action is a
block. So SwiftUI's `.sheet(isPresented: $app.showing) { Button("Save") { app.saved = true; } }` could not be written
in CeeSafe, and neither could two blocks of one statement that act on different fields, `VStack { … }.sheet { … }`.

The restriction had no reason of soundness. The inner closure's own capture was already field-precise, and the outer
closure could capture the same fields. Only the environment's construction assumed that the local itself was
reachable where the inner closure is made. Inside the outer closure it is not: only the fields the outer closure
captured are there.

## 2. Decision

1. **A nested closure's field-precise capture names those fields in the closure around it.** When the walk of an
   outer closure's body (`fieldPrecise`) meets an inner closure that captures the local field by field, it notes those
   fields, as it would note `app.count` written in the body itself. An inner closure that captures the local whole
   still makes the outer capture whole. The rule holds at any depth, since each closure is finished before the one
   around it, and through a reference (`app: borrow mut App`) as directly.
2. **The inner environment is built from the outer one.** Where a field-precise capture's reference is made for an
   environment, inside a closure that captured the same field, it is that closure's capture (its environment's
   reference to the field), not a projection of the local.
3. **Modes are unchanged.** Whether a capture is shared or mutable is still decided per local, and an inner closure's
   write still makes the outer capture mutable (§36.2).
4. **Nothing else changes:** the borrow checker sees narrower loans, and that is all. A method call on the local
   (`app.save()`) or passing it whole still captures it whole. That is right, since the method may reach every field.

## 3. Options not taken

- **Bindings in the UI library instead** (keep state in the `Ui`, by name). CeeUI does this today. It works, but it
  moves the app's state out of the app's struct, and it is the workaround this ADR removes the need for. CeeUI can
  keep both.
- **Capture by place path in general**, paths deeper than one field (`app.settings.volume`). A larger change to
  environments and the borrow checker. One field covers the case found, and this rule extends to deeper paths later
  without changing what it allows now.
- **Let the programmer list captures** (`[mut app.count] { … }`). This is new syntax for what the compiler can work
  out, and builder blocks would need it at every level.

## 4. Consequences

- `tests/reference/tests/corpus/run-pass/adr0423-nested-closures-capture-fields.cee`: blocks two and three deep and
  through a reference, beside a binding of another field (expected output 423, false and 1, counted by hand).
- `tests/reference/tests/corpus/run-pass/adr0423-blocks-beside-a-binding.cee`: two blocks of one call, one holding a
  nested closure, each reaching its own field, beside a binding of a third (21).
- `tests/reference/tests/corpus/check-fail/adr0423-nested-closures-still-conflict.cee`: a nested closure that passes
  the struct whole, and one that writes the field lent beside it, are still N0241.
- All three are checked with `--check-leaks`. The whole corpus passes unchanged: programs that checked still do,
  with the same environments wherever no nested closure named a field.
- CeeUI may now offer `.sheet(mut app.showing) { … }` and `TabView(mut app.tab) { … }` beside its named state, for
  blocks whose buttons act on fields of `app` other than the bound one.

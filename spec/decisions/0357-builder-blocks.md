# ADR 0357 — Builder blocks: a block whose values are drawn, as SwiftUI's view builders

- Status: **Accepted** by the owner, 2026-12-15 ("Yes, I accept ADRs 0356 and 0357 with these recommendations"), §5's
  questions as recommended: the target names the method (`@builder(draw)`), a view not drawn is a warning, and lent
  regions are part of this ADR. Proposed the same day. Raised by the owner for CeeUI ("SwiftUI is concise and clear. Most users are well
  versed in it. So I would prefer to adopt it."; "Go ahead with the ADRs"). Needs ADR 0356 (trailing closures).
- Scope: grammar.md §2 (an attribute before a parameter's `fn`), type-system.md §28.1 (`@builder`), §36 (a new
  §36.6), §25.6 (flows: a struct's lent regions, §2.6 here), diagnostics.md (N0203's exception; new codes), the
  checker (a rewrite beside ADR 0350's, src/check/builder.cee) and the borrow checker's flow names, the guide, the
  book and the corpus. No NIR, interpreter or C change: a builder block is rewritten into calls the language has.

**Implemented in 0.95.97, 2026-12-15** (type-system.md §25.6, §28.1, §36.6; src/check/builder.cee, body.cee,
closures.cee, references.cee). Where the implementation settles what the text left open: (1) the codes are
**N0371** and **N0372** for the errors and **N0410** for the warning: N0400–N0499 are warnings, so the errors take
the next free codes below them. (2) `@builder` on a function type that is not a parameter's is N0371, not N0290. (3)
The drawing method is looked up among the value's own methods, not an interface's: an interface method cannot take
a region parameter (N0216), so a target with a region could not be named there anyway. (4) A lent region is also
left out of `Self`'s names in the struct's own functions, which a method's receiver reaches through (§25.6); without
that the receiver kept the region. (5) In a builder body a struct literal is a statement (a component); N0225
still refuses one elsewhere.

## 1. Context

1. **The goal.** The owner wants CeeUI written as SwiftUI is, because it is concise and most UI programmers know it:
   ```swift
   VStack(spacing: 8) {
       Text(title).font(.title3).bold()
       if showBadge { Badge(badgeLabel) }
       Button("Save") { save() }
   }
   .padding(16)
   .background(Color("Surface"))
   ```
   CeeUI today (rewritten with `ui.nest` on 2026-12-14, Marivil's Contacts screen) writes:
   ```cee
   var saved = false;
   ui.nest(Style.col().p(4).gap(2).bg(ui.ink(SURFACE)), (card) => {
       card.label(state.title, Text.inherit().lg().bold());
       if (state.showBadge) { badge(card, state.badgeLabel); }
       saved = textButton(card, "Save");
   });
   if (saved) { save(); }
   ```
   Two things make it longer than SwiftUI, and both are the language's, not CeeUI's: each level needs a closure
   parameter with a new name (`card`, `row`; N0203 forbids reusing `ui`), and a button's click is a result carried
   out of the closure in a `var`. The rewrite with them came out 20 lines longer than the code it replaced.
2. **What Swift does.** A `@ViewBuilder` closure's statements are values: Swift's result builders collect each
   expression statement's value with `buildExpression`, and `if`, `switch` and loops with `buildEither`,
   `buildOptional` and `buildArray`, into one value: a tree that SwiftUI keeps, compares with the last one and
   renders. Kotlin's Compose instead calls functions inside a lambda with an implicit receiver; a call draws.
3. **CeeUI draws each frame anew** and keeps no tree. So a builder block needs no tree either: each statement's value
   can be drawn **when the statement ends**. That is simpler than Swift's (no `buildEither`: an `if` statement draws
   what its branch's statements made), and it keeps CeeUI's model, in which a frame is a function of the state.
4. **A probe** (ceesafec 0.95.94, 2026-12-15) wrote by hand what §2 would write: views as small structs (`Label`
   with `bold()`, a `Press` holding its action closure), drawn by `v.draw(mut ui)` into a frame with a region, as
   CeeUI's `Ui<r>`. It checks, and runs the same in the interpreter and in C (the action ran on a click). One part
   does not check: a container that **keeps its content closure** (`struct Stack<region r, region f> { content:
   borrow mut(r) fn(borrow mut Frame<f>); … }`) and draws it, `VStack(c).spacing(2).draw(mut ui)`, is N0272,
   "this stores a value borrowed from a temporary value into what 'ui' refers to". §25.6's flows are per parameter:
   `this: Stack<r, f>` and `ui: borrow mut Frame<f>` share the name `f`, so the checker lets anything `this` holds,
   the closure's environment included, flow into the frame. Nothing can: a `Stack` holds loans of `r` only, and a
   call through a closure stores nothing between its arguments (§36.1). §2.6 makes the checker see that.
5. **Interfaces cannot help**: an interface and its methods take no region parameters (N0216), so `interface View
   { fn draw(this, ui: borrow mut Ui<…>); }` cannot be written for a `Ui<r>`. A builder therefore calls a method by
   name on each value (§2.3), as a `for` calls `next`, and each view type's `draw` is its own.

## 2. Decision

### 2.1 What a builder is

A **builder target** is a struct marked with the method that draws a value into it:

```cee
@builder(draw)
public struct Ui<region r> { … }
```

A **builder body** is a function body or a closure body whose statements are drawn into one target, written:

- on a function or method: `@builder fn screen<region u>(app: borrow mut App, ui: borrow mut Ui<u>) { … }`. Its
  target is its one parameter of type `borrow mut T<…>` with `T` a builder target;
- on a parameter's function type: `content: borrow mut(r) @builder fn(borrow mut Ui<u>)`. A closure literal written
  for that parameter, in the parentheses or as a trailing block (ADR 0356), is a builder body whose target is its
  one parameter. `@builder` changes how such a literal is checked, not the type: `@builder fn(X)` is `fn(X)`, and
  values convert both ways.

A builder function or closure returns `void`, and has exactly one target. Otherwise, and for `@builder` elsewhere
(a field's, a local's or a result's type), **N0371**.

### 2.2 The rewrite

In a builder body with target `t` (of type `borrow mut T<…>`, `T` marked `@builder(m)`), each **expression
statement whose value is not `void`** is drawn: `e;` is `e.m(mut t);`. Its temporaries live to the end of that
statement, as any statement's, so a view may borrow what it shows.

- It applies to the statements of the body's blocks at any depth, through `if`, `else`, `match` arms, `for`,
  `while`, `loop` and `unsafe` blocks. So `if (x) { Text("a"); } else { Text("b"); }` draws one of the two, and
  `for (c in contacts) { Row { contact: c }; }` draws one row for each. No `ForEach` and no `buildEither`.
- It does not apply inside a closure literal (that closure's statements are its own), unless that literal is itself a
  builder body (§2.1), nor to a `defer`'s statement, nor to a `let`, an assignment, `return` or a `void` call:
  `app.save();` and `let n = items.len();` are statements as anywhere.
- `let _ = e;` keeps a value without drawing it.
- `m` is found and checked as any method call `e.m(mut t)`: a value whose type has no `m` taking `borrow mut T<…>`,
  or an `m` that returns a value, is **N0372**: "`Label` cannot be drawn into `Ui`: it has no method `draw(this, ui:
  borrow mut Ui<…>)`; keep it with `let _ =`".

### 2.3 The target's name in a trailing block

A trailing builder block (ADR 0356) writes no parameter. Its parameter is named as the target of the builder body
it is written in, so within `@builder fn screen(…, ui: borrow mut Ui<u>)`, `VStack { … }`'s block has a `ui` too, and
a statement there may use it (`ui.containerWidth()`). This is the one case where a closure's parameter may have the
name of a local in scope (an exception to N0203), and it hides nothing usable: the outer `ui` is lent to the call
that draws the container while the block runs, so the block could not use it (N0240). Outside a builder body the
trailing block's parameter has no name; its statements are still drawn into it.

### 2.4 A view is a value

Nothing in §2.1 to §2.3 is particular to UI. What follows is how CeeUI would use it; CeeUI's own API is decided in
its repository, not here:

```cee
public fn Text<region r>(s: StringView<r>) -> Label<r>;                      // Label has bold(), draw(…)
public fn Button<region r>(title: StringView<r>, action: borrow mut(r) fn()) -> Press<r>;
public fn VStack<region r, region u>(content: borrow mut(r) @builder fn(borrow mut Ui<u>)) -> Stack<r, u>;

struct ContactRow<region r> {
    contact: borrow(r) Contact;
    @builder fn draw<region u>(this, ui: borrow mut Ui<u>) {
        HStack {
            Avatar(this.contact.name);
            Text(this.contact.name).bold();
        }
        .spacing(2);
    }
}

@builder fn contacts<region u>(app: borrow mut App, ui: borrow mut Ui<u>) {
    VStack {
        Text("Contacts").bold();
        if (app.showBadge) { Badge(app.badgeLabel); }
        for (c in app.contacts.view()) { ContactRow { contact: c }; }
        Button("Add") { app.add(); }
    }
    .spacing(2)
    .padding(4)
    .background(SURFACE);
}
```

- A **modifier** returns a changed copy (`fn bold(this) -> Label<r>`); since the value is drawn at the end of the
  statement, a modifier after a container's block applies before the block's statements draw, as an immediate-mode
  container must open with its style.
- A **component** is a struct with a `@builder fn draw`, made with a struct literal: `ContactRow { contact: c };`.
- A **button's action** is a closure it keeps and calls from `draw` when it was clicked, during the statement. Nothing
  outlives the statement, so a frame keeps no views, no closures and no tree.
- State stays in the program's own values (`app`), as in CeeUI today; there is no `@State`.

### 2.5 A view made and not drawn

Outside a builder body, `Text("x");` would make a value and drop it, which compiles today without a word (probe,
2026-12-15). An expression statement whose value has the drawing method of a builder target the program can see
(a method `m(this, _: borrow mut T<…>)` of a type with `T` marked `@builder(m)`) is the warning **N0410**: "this
`Label` is made and not drawn: this is not a builder body; mark the function `@builder`, or keep it with
`let _ =`".

### 2.6 Flows: a struct's lent regions (§25.6)

A region parameter `f` of a struct is **lent** when every field's type names `f` only in the **parameter types** of
function or closure types (or as a lent region of another struct): `Stack<region r, region f>` with the one field
`content: borrow mut(r) fn(borrow mut Frame<f>)` lends `f`. A value of such a type holds no loan under `f`: a
closure's loans are its environment's, under the closure reference's own region (`r`), and a call through a
function type stores nothing between its arguments (§36.1). So **a lent region is not a flow name** of a parameter
or receiver of that type, nor of a result. A region named in a function type's **result** is not lent
(`fn() -> StringView<f>` gives out what it holds).

The probe's `VStack(c).spacing(2).draw(mut ui)` then checks: `this: Stack<r, f>` and `ui` share no flow name.
Everything else of §25.6 stands. The same reasoning holds for a type parameter used only in parameter positions; it
is not in this ADR.

Since ADR 0465 a region is lent only when some field names it: "every field's type names `f` only in the parameter
types" held of a region that no field names at all, of which the reasoning above says nothing (a field may omit its
region, §25.2). Such a region is not lent.

Since ADR 0467 a struct or an enum that lends every region it declares, and has no field that may hold a loan, holds
no loan at all: a value of it is stored and returned without a flow. The reasoning above already says that it holds
none under a lent region; that ADR adds that nothing else in it can hold one.

## 3. Consequences

- CeeUI can offer SwiftUI's vocabulary (`VStack`, `HStack`, `ZStack`, `Text`, `Button`, `.padding`, `.background`,
  `.frame`), written as SwiftUI is, with CeeSafe's `;` and `for`/`if` statements. ADR 0356 removes `(card) =>` and
  the `});`; §2.2 removes the `var saved` and the `if (saved)`; §2.3 removes the new name at each level.
- The rewrite is the checker's: a builder body is lowered to the method calls that a person would write, so the NIR,
  the interpreter, the C and the debugger see ordinary calls (the probe's C).
- `@builder` is a new attribute (§28.1): `@builder(m)` on a struct, `@builder` on a function or method, and before a
  parameter's `fn`. Grammar: `Attribute* 'fn'` in a parameter's type takes `@builder` beside `@effects` (N0371
  elsewhere).
- New codes: **N0371** (a builder declared wrongly, §2.1), **N0372** (a value that cannot be drawn, §2.2), **N0410**
  (warning: a view made and not drawn, §2.5). N0203 gains §2.3's exception.
- §25.6 gains lent regions (§2.6). It only removes flows, so it accepts more programs and rejects none; it is a
  change of the borrow checker and is tested as one (below).
- Other builders: an HTML or PDF writer, or a test's expected tree, can be a target (`@builder(write) struct Html`),
  with no UI in them.

### Tests (proposed)

- run-pass: a builder function and a builder closure; values drawn through `if`/`else`, `match`, `for`, `while`; a
  `void` call, a `let` and `let _ =` in a body, not drawn; a trailing builder block naming its target; a component
  with a `@builder fn draw`; a button's action run from `draw`; the probe's container that keeps its closure (§2.6);
  an HTML builder; the same output in C.
- check-fail: N0371 (no target, two targets, a result, `@builder` on a field type), N0372 (no method, a method with
  a result, a `Result` statement), N0240 for the outer target in a trailing block, a builder closure literal's
  statement in a nested non-builder closure not drawn (a `void` check).
- warn: N0410 outside a builder body; none inside one or with `let _ =`.
- borrow: §2.6's lent region with a stored closure (accepted); a region in a closure's result (still a flow, N0272);
  a lent region of a nested struct.

## 4. Not in this ADR

- **Named arguments** (`VStack(spacing: 8)`): a modifier says it, `VStack { … }.spacing(2)`.
- **`@State` and `@Binding`**: state is the program's values; a field takes `borrow mut String` as its binding.
- **Keeping views between frames** (SwiftUI's diffing, identity-based animation): CeeUI's ids and transitions do it.
- **Implicit members** (`.title3` for `Font.title3`).
- **Semicolons**: an expression statement still ends with `;` unless it ends with a block (ADR 0356 §2.3).

## 5. Questions for the owner

1. The method name: answered, chosen by the target, `@builder(draw)`.
2. N0410 (§2.5): answered, a warning.
3. §2.6 lent regions: answered, in this ADR.

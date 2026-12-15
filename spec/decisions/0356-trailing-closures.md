# ADR 0356 — Trailing closures: `f(x) { … }`, a call's last closure written after it

- Status: **Accepted** by the owner, 2026-12-15 ("Yes, I accept ADRs 0356 and 0357 with these recommendations"), §5's
  questions as recommended: the paren-less form, and no `;` after a statement that ends with a block. Proposed the
  same day. Raised by the owner for CeeUI ("SwiftUI is concise and clear. Most users are well
  versed in it. So I would prefer to adopt it."; "Go ahead with the ADRs"). One of two: ADR 0357 (builder blocks)
  needs this one, and this one stands without 0357.
- Scope: grammar.md §2 and §2.1 (`Postfix`, `Primary`, the struct-literal note), type-system.md §36.2 (a literal's
  forms), formatting.md (where the block goes), the parser, the checker's call rules (src/check), `ceesafec fmt`,
  diagnostics.md (one new code), the guide, the book and the corpus.
- No change to closures' types, captures, loans or C: a trailing block *is* a closure literal, written elsewhere.

**Implemented in 0.95.96, 2026-12-15** (grammar.md §2, §2.1; type-system.md §36.2; formatting.md §4, §6;
src/syntax/parser.cee, src/check/builder.cee, src/formatting). Where the implementation settles what the text left
open: (1) the diagnostic is **N0370**, not N0410: N0400–N0499 are warnings (diagnostics.md). (2) A statement that
ends with `Name {}` (a struct literal to the parser, a call when `Name` is a function) needs no `;` either. (3) The
formatter's token check (formatting.md §6) does not compare a `;` that follows a `}`, which is the one it removes;
the tree check still holds every statement in place. (4) `Name { x, …` and `Name { x }` are struct literals too, as
Rust's shorthand, which the literal refuses with its own N0100 (`expected ':'`); no block starts with a name and `,`
or is a name alone. (5) A block given to a call that takes no argument there (`literals { }` for `fn literals()`)
is one error, N0370, not also N0209.

## 1. Context

1. A call whose last argument is a closure with no parameters ends in `() => { … })`:
   ```cee
   ui.nest(Style.row().gap(2), (row) => { … });
   Timer.after(500, () => { app.refresh(); });
   button(ui, "Save", () => { app.save(); });
   ```
   Swift, Kotlin, Groovy and Ruby write that block after the call, `button("Save") { app.save() }`, and SwiftUI's
   whole surface is written so: `VStack { … }`, `Button("Save") { … }`, `.onTapGesture { … }`. The owner wants
   CeeUI written as SwiftUI is (ADR 0357 §1); without trailing closures every container and every button reads
   `(…) => {` and ends `});`.
2. The grammar already leaves the room. grammar.md §2.1: "every `{` that opens a block follows a keyword (`else`,
   `loop`), a `)` (conditions are parenthesised) or a type (`-> T {`), never an expression". A `{` right after a
   call's `)` is today always N0100 (`expected ';'`), so giving it a meaning changes no program that compiles.
3. An identifier followed by `{` is a struct literal. Its braces hold `name: value` pairs or nothing; a block holds
   statements, and no statement starts with `name :` (there are no labels; a declaration starts with `let` or `var`).

## 2. Decision

### 2.1 The form

```
Postfix  = Primary ( '(' ArgList? ')' TrailingBlock? | '.' Identifier | '[' IndexOrRange ']' | '?' | '!' )*
TrailingBlock = Block
```

`f(a, b) { statements }` is the call `f(a, b, () => { statements })`: the block is a closure literal with no written
parameters, given as the **last** argument, after those in the parentheses. Everything §36.2 says of a literal holds
for it: captures by reference, its type taken from the parameter (`fn()`, `borrow fn()`, `borrow mut fn()`, with a
result if the parameter's type has one, returned with `return`), its loans, `?` and `return` leaving the closure,
N0214 for `break` and `continue`. It works for functions, methods (`ui.nest(style) { … }`, ADR 0357), generic calls
(`f<T>(x) { … }`) and calls of function values.

The parameter must be of a closure or function type taking **no parameters**, or one ADR 0357 names (a builder
closure, whose one parameter is not written). Any other, a call with no parameter left for the block, or a
parameter that is not a function type is **N0370**: "a trailing block is a closure with no parameters; write this
one in the parentheses, `(x) => { … }`". A `move` closure (§36.5) and an `async` one (§40.3) are written in the
parentheses too.

### 2.2 Without parentheses

When the block is the only argument, the parentheses may go: `VStack { … }` is `VStack() { … }`, and
`timer.onFire { … }` is `timer.onFire() { … }`. A name (or `a.b`) followed by `{` is read by what follows the
brace:

- `}` (an empty pair), or a name then `:` (`Point { x: 1, … }`): a **struct literal**, as today;
- anything else: a **call** with a trailing block.

An empty pair, `Name {}`, is a struct literal when `Name` is a type and a call with an empty block when it is a
function; the checker decides, since only it knows. Generic arguments come before the brace in both
(`Pair<u8> { … }`, `make<u8> { … }`). `Self {` stays a struct literal.

### 2.3 After the block

- `.name`, `?` and `!` continue the expression: `VStack { … }.padding(4)` is `(VStack { … }).padding(4)`, and a
  `.` on the next line continues it, as it would after `)`.
- `(` and `[` do not: `f { … }(x)` is N0100. A block followed by parentheses reads as a second call, which no one
  means.
- An expression statement that ends with a trailing block needs no `;`, as an `if` or a `loop` needs none:
  `button("Save") { app.save(); }` is a statement. A `;` there is allowed, and `ceesafec fmt` removes it. One that
  continues after the block (`VStack { … }.padding(4);`) ends with `;`, as any expression statement.

### 2.4 Where it is not taken

- In an `await` operand: `await f(x) { … }` is N0100 (an async call's block is §40.3's, in the parentheses).
- In a condition's parentheses nothing changes: `if (f(x)) {` is the `if`'s block, since the `)` before it closes
  the condition, not the call.

### 2.5 Formatting

`ceesafec fmt` writes the block's `{` on the call's line, its statements indented one level, and its `}` at the
call's indentation; an empty block is `{}`. A `() => { … }` given as a call's last argument is **not** rewritten:
both forms stay, and the formatter keeps the one written.

## 3. Consequences

- `button(ui, "Save") { app.save(); }`, `Timer.after(500) { app.refresh(); }`, and ADR 0357's
  `VStack { … }.padding(4)`.
- No program that compiles changes meaning (§1.2, §1.3): every new form was N0100 or, for `Name {}` with `Name` a
  function, N0200.
- A trailing block takes no parameters. A closure with parameters is still written in the parentheses; ADR 0357's
  builder blocks are the one exception, and their parameter has no name to write.
- **N0370** (new): a trailing block given to a parameter that does not take a closure without parameters (§2.1).

### Tests (proposed)

- run-pass: a function, a method, a generic call and a function value each with a trailing block; a result
  returned from one; `?` inside one; `.m()`, `?` and `!` after one, and `.m()` on the next line; the paren-less form;
  `Name {}` as a struct literal and as a call; the same output in C.
- parse-fail: `f { … }(x)`, `f { … }[0]`, `await f(x) { … }` (N0100).
- check-fail: a block for a parameter that takes a parameter, for none, for a non-function (N0370); `break` in one
  (N0214).
- fmt: the block's placement; a written `;` after it removed; `() => { … }` left as written.

## 4. Not in this ADR

- Several trailing blocks (Swift's `Button { … } label: { … }`): without argument labels the second has no name.
- A trailing block with written parameters (Swift's `{ x in … }`, Kotlin's `{ x -> … }`): it would need a new
  token or reading the block's start twice; `(x) => { … }` in the parentheses says it.
- Trailing `move` and `async` closures (§2.1).

## 5. Questions for the owner

1. The paren-less form (§2.2): answered, `VStack { … }` as SwiftUI writes it.
2. The `;` after a statement that ends with a block (§2.3): answered, not needed.

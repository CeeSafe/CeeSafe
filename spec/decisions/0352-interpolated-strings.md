# ADR 0352 — Interpolated strings: `$"…"`, a `format` template as a value

- Status: **Accepted** by the owner, 2026-12-14 ("Add $"..." interpolation as a shorthand for format"; of the three
  meanings put to them, "Text that doesn't allocate": the literal is a `Display` value that borrows what its holes
  name, and the console prints it). Raised by the owner ("Does CeeSafe now support this:
  `Console.writeLine($"User: {name}, age: {age}");`").
- Scope: grammar.md §1.6 (the `$` prefix), type-system.md §26.31 (ADR 0350's section) and §26.3 (`Console`), lib/core
  (`Interpolation`), the lexer and parser, the checker (src/check/interpolation.cee, beside ADR 0350's rewrite),
  diagnostics.md (N0367's, N0207's and N0400's messages), the guide, the book and the corpus.
- Revisits ADR 0217 §2.2 and ADR 0350 §4, which left interpolation out: "If the owner wants it later, it would be sugar
  over §2.5." This is that sugar, and it keeps their reason: a literal still does not say where its text goes or what a
  failed allocation does, because a `$"…"` goes nowhere and allocates nothing until something shows it.

**Implemented in 0.95.92, 2026-12-14** (type-system.md §26.31; src/check/interpolation.cee, lib/core/display.cee).
Where the implementation settles what the text left open: (1) the closure writes into a `TextOut`, not a `dyn
TextSink`: the first draft's `dyn` put a table and a counting sink into every program's C, which every emit-c snapshot
showed; with `TextOut` a program that writes no `$"…"` is unchanged. (2) There is no `toString()`: as a non-generic
method of lib/core it made `display`'s instance and its closures part of every program (the closure-calls
explanations listed them); `String.format($"…")` and `String.format("{}", line)` make the `String`. (3) A value that
`Console.write` cannot print is shown through its `Display` only when the call's ordinary check has found that it
cannot print it, so a program that prints only numbers and text is checked as before (a trial check of every argument
registered each closure in it twice). (4) A `ByteString` keeps ADR 0231's N0207 (§2.4). (5) The diagnostics are
N0367 for `{}` and computed holes, N0100 for `$"""` and for `$"…"` where a plain literal stands.

## 1. Context

1. ADR 0350 (0.95.91) checks `Console.formatLine("User: {name}, age: {age}")`: `{name}` names a value in scope, and
   the template is checked against the values' types when the program is. What C#, TypeScript and Kotlin programmers
   write is `$"User: {name}, age: {age}"`, given to whatever takes text. In CeeSafe that was N0001 (`$` is no
   character of the language), and the same text without the `$` printed its braces (N0400).
2. A literal that is a `String` (C#'s meaning) would make every interpolation a fallible allocation: `$"…"` would be
   a `Result<String, AllocError>`, printed as `Console.writeLine($"…"!)`, and a log line would allocate. ADR 0217 §2.2
   rejected interpolation for that.
3. Everything a `$"…"` needs already exists: ADR 0350's template parser and checks, `Display` and `TextSink`, and
   closures that borrow what they capture (type-system.md §36). A probe (2026-12-14) showed a struct holding a
   `borrow(r) fn(borrow mut dyn TextSink)` implementing `Display`, kept in a `let`, used twice, given to a generic
   `T: Display` and to `format`, the same in the interpreter and in C.

## 2. Decision

### 2.1 The literal

`$"…"` is an interpolated string: a one-line string literal with `$` right before its opening quote (no space). Its
escapes are a string literal's; `\{` and `\}` are braces, and every unescaped `{…}` is a hole (§2.2). A raw literal
cannot take the `$` (N0100: "an interpolated string is a one-line literal"); for several lines, a raw literal is a
`format` template (ADR 0350), as `Console.format("""` … `""")`. Where only a plain literal stands (an `extern` ABI, an
attribute's argument, a pattern), `$"…"` is N0100.

### 2.2 Holes

A hole names its value: `{name}`, a local, parameter, constant or static, `{this}`, or a path of fields after one of
them, `{user.name}`, `{this.count}`; then, as in ADR 0350, a spec after `:`, `{age:>5}`, `{total:.2}`, `{flags:08b}`.
`{}` takes nothing (there are no values after the literal) and is N0367. A computed value, `{a + b}` or `{f()}`, is
N0367: it goes into a local first. So a hole has no call in it, and showing the literal twice shows the same text
without running anything twice.

Field paths are ADR 0350's holes too: `Console.formatLine("{user.name}")` is the same hole.

### 2.3 What it is: `Interpolation`

lib/core:

```cee
public struct Interpolation<region r> {
    public fn of(show: borrow(r) fn(borrow mut TextOut)) -> Interpolation<r>;
}
impl<region r> Display for Interpolation<r> { … }

/// The sink the closure writes into: each piece goes to `write`, which passes it on.
public struct TextOut<region r> {
    public fn over(write: borrow mut(r) fn(StringView)) -> TextOut<r>;
}
impl<region r> TextSink for TextOut<r> { … }
```

`$"User: {name}, age: {age}"` is `Interpolation.of((out) => { out.put("User: "); Show.text(mut out, name, plain);
out.put(", age: "); age.display(mut out, plain); })`: each hole shown as ADR 0350 §2.5 shows a value, by its type, with
the hole's spec, and every check of ADR 0350 (N0368 for a type that cannot be shown or a spec that does not fit).
`display<S>` makes a `TextOut` over a closure that puts each piece into its `S`, and runs `show` into it. There is no
`dyn`: a `dyn TextSink` in lib/core would put its table, and every non-generic `TextSink`'s methods, into every
program's C (the emitter emits each recorded `dyn` signature and table). The closure borrows what the holes name, so:

- nothing is allocated, and nothing can fail, until something shows it;
- it lives no longer than those values (it is not returned from the function that writes it: N0244), and a value it
  names cannot change while it is alive (N0240);
- it is a `Display`: `Console.formatLine("[{:>30}]", line)` pads it as a text (width, fill and alignment; the rest of
  a spec does not apply), and a generic `T: Display` takes it.

Its text in a new `String` is `String.format($"…")?`, the template itself (§2.4), or `String.format("{}", line)?` for
one kept in a `let`: the allocation is said by the call. There is no `toString()`: a non-generic method of lib/core
that shows an `Interpolation` would make every program's NIR hold `display`'s instance and its closures.

### 2.4 Where it goes

- `Console.write`, `writeLine`, `writeError` and `writeErrorLine` take it: `Console.writeLine($"User: {name}")` is
  `Console.formatLine("User: {name}")`, rewritten as ADR 0350 §2.5's block, with no closure.
- `Console.write` and the others also take any other value that implements `Display` (N0207 before), except a
  `ByteString` (ADR 0231 §2.6): `Console.writeLine(price)` is `Console.formatLine("{}", price)`. Integers, floats,
  `bool`, `StringView` and `String` print as they always did.
- As a `format` template: `dest.format($"…")`, `String.format($"…")` are the same template as without the `$`.
- Anywhere a `Display` is taken: `{}` holes, `T: Display` parameters, a program's own `display`.

### 2.5 What stays

- A plain literal means what it says: `"x = {x}"` prints `{x}`, and N0400 still warns, now pointing to the `$`.
- `format` (ADR 0350) is unchanged: positional `{}` holes and computed values are its, and a destination that is not
  the console (a `String`, a `TextWriter`, a `Writer`) is written with it, or with `dest.format($"…")`.

## 3. Consequences

- A C# or TypeScript line, `Console.writeLine($"User: {name}, age: {age}");`, is CeeSafe as written, checked, and
  compiles to the same direct calls as `formatLine`.
- `$` is a character of the language, only before `"`.
- `Console.writeError` and `writeErrorLine`, which took only text (N0205), take what `write` takes: `writeError(5)`
  prints `5`.
- N0207's message names `Display`; N0400's names the `$`. A `ByteString` is still N0207 for `Console.writeLine`,
  whose message says to write its bytes with `writeBytes` (ADR 0231 §2.6): printing it is not made lossy. A `{}` hole
  shows it as ADR 0350 does.

### Tests (proposed)

- run-pass: every place of §2.4 (each Console form, stderr, a `format` template, `String.format`, a
  `T: Display`, padding the whole), field paths and `this`, specs, escapes, the same output in C.
- check-fail: `{}` and a computed hole (N0367), an unknown name (N0200), a spec that does not fit and a type without
  `Display` (N0368), returning one (N0244), changing a value it names (N0240).
- parse-fail: a raw `$"""`, `$"…"` as an ABI and as a pattern (N0100).
- emit-c: `Console.writeLine($"…")` is the same C as `Console.formatLine("…")`.

## 4. Not in this ADR

- Computed holes (`{a + b}`, `{f()}`): they would make a value that runs code each time it is shown, or one that must
  keep what it computed (a `Box`). A local says when it is computed.
- Raw interpolated literals (`$"""`): the formatter moves a raw literal by its first token; a `format` with a raw
  template covers them.
- `AsyncConsole` and the async writers: as ADR 0350 §4, formatted into a `String` (`String.format($"…")`) and written.

## 5. Questions for the owner

1. The meaning of `$"…"`: answered, "Text that doesn't allocate" (§2.3).

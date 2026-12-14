# ADR 0350 — Checked formatting: `format` with holes the compiler checks

- Status: **Accepted** by the owner, 2026-12-13 ("Yes, I accept ADRs 0349 and 0350 as recommended"): §5's questions as
  recommended. Raised by the owner ("What we really miss in CeeSafe?"; "Go ahead with ADRs for
  both"), from the gap analysis of the same day and the N0200 behind ADR 0348 (`.decimal` on a `TextAppender`): text
  is built a piece at a time, through several APIs that name the same step differently.
- Scope: grammar.md §1.6 (holes in a template), type-system.md §23 (`String`), §26.3 (`Console`) and a new section,
  lib/core (`Display`, `TextSink`, the implementations for the built-in types, `TextWriter`), lib/std (`String`, the
  `Writer`s of ADR 0349, `Console`), the checker (a rewrite where the HIR is made, as ADR 0285's tuples are),
  diagnostics.md (new errors; N0400's message), the guide and the corpus.

**Implemented in 0.95.91, 2026-12-14** (type-system.md §26.31; src/check/format.cee, lib/core/display.cee). Where the
implementation settles what the text left open: (1) a value with a call in it is computed into a local before any of
the template's text is written, as a call's arguments are before the call, so what it prints comes first (found by the
destinations test: "file has " was printed before the call that computed the value); names, fields and literals are
shown where they are. (2) `x.format(…)` is this form when its first argument is a string literal, so a program's own
method named `format` keeps any other first argument (none of the repositories has one). (3) A `TextSink` is a
destination too, through a `SinkRun`, so `TextWriter` (and a program's own sink) needs no `FormatTarget` and its
`format` is `void`. (4) The diagnostics are N0367 (the template), N0368 (a value that cannot be shown, or a spec that
does not fit) and N0369 (a receiver that is not a destination); `{name}` naming nothing is the ordinary N0200 at the
hole. (5) `bool` is the text `true`/`false`; `Infinity` and `NaN` keep their §35.7 text with a precision; `{:c}` of a
value that is no Unicode scalar value is U+FFFD. (6) A float's text comes from a hosted runtime function,
`ceesafe_float_text` (§35.7's digits, from the IEEE bits), modelled by the interpreter; `{:.N}` digits are computed in
lib/core from the exact value. Python's `format` is the oracle (tools/oracles/gen_display_cases.py, 1,020 cases).

## 1. Context

### 1.1 What there is

- `Console.write(x)` / `writeLine(x)`: one value, an integer, float, `bool`, `StringView` or `String` (§26, N0207 for
  anything else).
- `String`: `append(text)`, `appendNumber(n)`; lib/core's `AppendFormatted` (`appendHex`, `appendOctal`,
  `appendFixed`, `appendPadded`), `AppendDecimal`, `AppendText` (`appendChar`, `appendUtf8`).
- ADR 0217's chains: `line.add().text("status ").number(code).done()?` (and, since ADR 0348, `.decimal(code)`).
- lib/core's `TextWriter` (a caller's buffer, as `snprintf`): `text`, `decimal`, `signed`, `hex`, with different
  names and arguments from the others (its `hex` has no `upper`).
- No placeholder text at all: `"x = {x}"` prints `{x}`, and N0400 warns that it does.

### 1.2 How programs build text (census, 2026-12-13)

Over `~/dev/CeeSafeApps` (3,464 `.cee` files, worktrees, upstream copies and build output left out): 14,556
`.append(` calls, 1,511 `appendNumber(`, 1,617 `Console.write`/`writeLine` and 885 `writeError` calls, 316
`.add().text(` chains, 238 `TextWriter.create(`, and 151 functions named `format…`/`toText…`/`render…`/`describe…`
that a program wrote to turn a value into text. lib/core's `Formatted` helpers are never called directly. A line of
output with three values is typically six statements, each with its own `?` or `!`.

### 1.3 What a design must keep

- **No macros** (ADR 0087 §2.1): a reader sees what runs, and diagnostics stay exact. ADR 0087 allowed fixed,
  specified compiler features (`debugAssert`, `embed`, `c"…"`); `format` is one more, specified once (§2.5).
- **No allocation that the destination does not need**: formatting into a `TextWriter` allocates nothing, which a
  kernel needs; into a `String`, only the string's own growth.
- **Every error is the destination's**: a `String` fails with `AllocError`, a `Writer` with `IoError`, a
  `TextWriter` never (it cuts and says so).
- **Checked before it runs**: a hole without a value, a value without a hole, a value that cannot be shown, a spec
  that does not fit its value: each a compile error, never a run-time surprise.

## 2. Decision

### 2.1 The form

```ceesafe
out.format("user {} is {} years old", name, age)?;          // into a String: Result<void, AllocError>
Console.formatLine("{} of {} done ({:.1}%)", done, total, pct); // standard output: void, as writeLine
let s = String.format("{:08x}", crc)?;                       // a new String
file.format("{}\n", record)?;                                // any Writer (ADR 0349): Result<void, IoError>
writer.format("irq {} on cpu {}", irq, cpu);                 // a TextWriter: void, cut if it does not fit
```

`format` takes a **template**, a string literal (not a constant, not a computed text), then one value per hole. It
appends to its receiver; `String.format` returns a new string. `Console.format` and `Console.formatLine` write to
standard output, `Console.formatError`/`formatErrorLine` to standard error, as `write` and `writeError` do.

### 2.2 Holes

- `{}` takes the next value, in order. `{name}` takes the local, parameter, constant or static `name` in scope where
  the template stands (question 1): the case N0400 warns about today.
- A hole may have a spec after a colon, as in Rust and Python: `{:x}`, `{:X}` (hexadecimal), `{:o}`, `{:b}`,
  `{:.3}` (digits after the point), `{:8}` (width), `{:<8}`, `{:>8}`, `{:^8}` (alignment), `{:08}` (zeros), `{:*>8}`
  (a fill character), and `{:c}` (an integer as the character it is). They combine in that order:
  `{name:*>10.2}`.
- A brace meant as text is `\{` and `\}` in an ordinary literal, as today (grammar.md §1.6). In a raw `"""` literal,
  which has no escapes, it is `{{` and `}}` (question 2).

### 2.3 Which values: `Display`

A value shows through lib/core's interface:

```ceesafe
/// Where formatted text goes. A sink keeps the first failure and takes no more text after it.
public interface TextSink {
    fn put(borrow mut this, text: StringView);
}

/// A value that can be shown as text.
public interface Display {
    fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec);
}
```

- lib/core implements `Display` for every integer type, `f32` and `f64` (§35.7's shortest digits by default),
  `bool`, `StringView`, `String`, `ByteString` (its UTF-8, with replacements), and optionals of these (`null`
  printed as `null`; question 3).
- **A program implements `Display` for its own types**, as it implements `HashKey`. There is no `@derive(Display)`:
  ADR 0087 §2.3 allows three derives, and what a type looks like as text is the type's author's choice.
- `FormatSpec` is a small struct the compiler fills from the hole's spec (width, fill, alignment, precision, radix,
  upper case). A type's `display` may honour it or ignore it; the built-in types honour every part that applies.
- **A spec that cannot apply is a compile error** for the built-in types (`{:x}` on a `StringView`, `{:.2}` on an
  integer, `{:c}` on a float). For a program's own types, the compiler cannot know: every spec is allowed and passed
  on.

**Amendment, 2026-12-14, while implementing (the owner: "Go ahead and amend ADR 0350").** A view cannot implement
`Display`: `display` takes `borrow this`, and a `borrow` of a `StringView`, itself a reference, would be a reference
to a reference (N0246, §25.4). So the rewrite of §2.5 shows a value of a view type, `StringView` or `ByteStringView`,
through lib/core's `Show.text(out, view, spec)` instead of `value.display(…)`; `String` and `ByteString`, which are
values, implement `Display` as above, and an optional of a view is shown by `Show.optionalText`. A program's own
`Display` shows a `StringView` field the same way, `Show.text(out, this.name, spec)`. The same holds for every spec:
what §2.3 says a text accepts, `Show.text` accepts. (While this was probed, an N0274 named no cause where an instance
failed for another reason, a lossy `as` in a draft; its message now names the instance's first error, type-system.md
§25.4.)

### 2.4 Destinations: `FormatTarget`

What `format` can be called on is any type that implements lib/core's

```ceesafe
/// A destination of formatted text: each piece appended, or the destination's own error.
public interface FormatTarget<E> {
    fn put(borrow mut this, text: StringView) -> Result<void, E>;
}

/// One `format` in progress over a destination: a `TextSink` that keeps the first error and appends nothing after
/// it, as ADR 0217's appenders keep `failed`.
public struct FormatRun<region r, T, E> { … }   // start(mut dest), the TextSink impl, end() -> Result<void, E>
```

- lib/core implements `FormatTarget<AllocError>` for `String` and `Vector<u8>`, and `TextWriter`'s (which never
  fails: it cuts, and `truncated()` says so), whose `format` the rewrite makes a `void` statement.
- For ADR 0349's `Writer`s (`E = IoError`), lib/core's `WriterTarget<W: Writer>` wraps the writer with a 256-byte
  buffer on the stack, written when full and at the end: one `write` per 256 bytes, not one per piece. A blanket
  `impl<W: Writer> FormatTarget<IoError> for W` would be simpler and is not allowed (N0267, ADR 0054), so the
  rewrite wraps a receiver whose type implements `Writer` and not `FormatTarget` itself.
- A library type (a TLS stream, a log) becomes a destination by implementing `FormatTarget` or `Writer`.
- Why not a `FormatTarget` that hands out its own sink type: the sink borrows the destination, so its type would
  need a region the interface cannot name (an associated type with a region parameter, a generic associated type,
  is not in the language, ADR 0086 §4). `FormatRun`, a struct generic over the destination, needs none, and was
  checked on 0.95.88 (2026-12-13): a hand-written rewrite into a `String` printed `a 255 b ff`; the same over a
  `File` waits for ADR 0349 §2.1's fix of impl methods on built-in types. A caller generic over the destination
  bounds its error `E: Send` (§25.7), as the probe needed.

### 2.5 What the compiler does

`dest.format("a {} b {:x}", x, y)` is rewritten where the checker makes HIR into calls a reader could have written:

```ceesafe
{
    var run = FormatRun.start(borrow mut dest);
    run.put("a ");
    x.display(mut run, FormatSpec.plain());
    run.put(" b ");
    y.display(mut run, FormatSpec { radix: 16, … });
    run.end()
}
```

- Nothing after the checker knows the word `format`: NIR, the borrow checker, the C backend and the interpreter see
  ordinary calls. Each value is **borrowed**, not moved, for the statement.
- The literal pieces are static `StringView`s; nothing is built at run time that the template already knew.
- `ceesafec explain` and the guide show the rewrite, so what runs is on the page (ADR 0087 §2.1's first reason).

### 2.6 New diagnostics

Each with the template's span and the hole's own column:

- a template that is not a string literal;
- more holes than values, and more values than holes (a value no hole takes);
- `{name}` naming nothing in scope, or used beside `{}` holes and values in a way that leaves a value unused;
- a value whose type does not implement `Display` ("`Point` cannot be shown: implement `Display` for it");
- a spec that does not parse, or that does not fit a built-in value's type;
- `format` on a receiver that is not a `FormatTarget`.

N0400's message then suggests `format` (`Console.formatLine("x = {x}")`) instead of the appender chain.

### 2.7 What stays

`append`, `appendNumber`, the `Append…` interfaces, ADR 0217's appenders and `TextWriter`'s own methods all stay,
unchanged: 14,556 calls use them, and they remain the way to build text a piece at a time in a loop. `format` is the
way to write a line whose shape is known.

## 3. Consequences

- One spelling for "this text, with these values in it", the same on a `String`, a buffer, a file, a socket and the
  console, checked at compile time, allocating only what the destination needs.
- `Display` gives libraries a common "show this" (an `HttpStatus`, an `IpAddress`), which today each names its own
  way (`toText`, `describe`, `render`, `message`).
- It depends on ADR 0349 only for `Writer` destinations (`WriterTarget`, and §2.1's fix so that a `File` is one);
  `String`, `Vector<u8>`, `TextWriter` and `Console` can come first.

### Tests (proposed)

- run-pass, native and interpreted, with Python's `format` as the oracle for every spec on integers (each width and
  sign, `i64` and `u64` extremes), floats (shortest digits, `.0`…`.17`, infinities, NaN, negative zero), text and
  alignment with multi-byte characters (width counts characters, as Python's does: question 4); `{name}` holes;
  `\{` and `{{`.
- Each destination: `String` (and a failed allocation through `tools/fault_sweep.py`), `Vector<u8>`, `TextWriter`
  cut at every length, a `File`, `Console` (stdout and stderr order with `write`).
- check-fail: one file per diagnostic of §2.6.
- emit-c: a `format` into a `TextWriter` compiles to the direct calls of §2.5, with no allocation.
- A program's own `Display` that writes through the sink, used at several specs.

## 4. Not in this ADR

- String interpolation in ordinary literals (`$"…{x}…"`): `format` covers it with an explicit call, and ordinary
  literals keep meaning what they say (N0400 stays a warning). If the owner wants it later, it would be sugar over
  §2.5.
- Formatting into an async writer: `await w.format(…)` needs an async sink; formatted into a `String` and written
  meanwhile.
- Locale-aware numbers and dates, and `Debug`-style structure dumps.

## 5. Questions for the owner

1. **`{name}` holes** naming a local in scope (recommended: it is what N0400 sees people write, and it is checked),
   or positional `{}` only?
2. **Braces in raw literals**: `{{` and `}}` (recommended), or no `format` on raw literals?
3. **Optionals**: `Display` for `T?` printing `null` (recommended), or a compile error so that the program chooses?
4. **Width**: counted in characters (Unicode scalar values, Python's rule; recommended), or in bytes?
5. **Names**: `format`/`formatLine` and `Display` (recommended), or `print`/`printLine` on `Console`, or another
   interface name?
6. **Order**: after ADR 0349's synchronous half (so `Writer` destinations come with it; recommended), or first, with
   `String`, `Vector<u8>`, `TextWriter` and `Console` only?

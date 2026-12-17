# ADR 0391 — `toString`, float classification, `String.appendAscii`, and ordering text by `compare`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md).
- Scope: lib/core/display.cee (a default method of `Display`); the checker's float methods (src/check/io.cee), the
  interpreter (src/interpreter/math.cee) and the C backend (three float methods); lib/core/text.cee (`String`'s
  `appendAscii`); the text of N0207 for an ordering operator on a view; guide/builtins.md and type-system.md
  §26.31; the corpus. No change to the language.
- Not in scope: `<`, `<=`, `>` and `>=` on `StringView` as **operators**, which another ADR proposes as a language
  change. This one covers the library side only.

## 1. Context

The gap is one row: "`StringView` has no `<` (N0207); `u32` has no `toString`; `String` has no `pushByte`; `f64` has
no `isFinite`", for sorting connection names, error codes in messages, escaping SQL text byte by byte, and refusing an
infinite default. The port's workarounds: `a.compare(b) < 0`, `String.format($"{n}")`, appending one-byte slices
(`out.append(digits[high..high + 1])`), and `x - x != 0.0`.

Each, checked with ceesafec 0.95.102 (2026-12-17):

1. **Ordering text.** `a < b` on two `StringView`s is N0207, "views compare with '==' and '!='". But
   `a.compare(b) -> i32` **exists**: it is `TextView`'s default method (lib/core/text_view.cee, bytewise, so UTF-8 text
   orders by code point), with `compareIgnoreAsciiCase`, and the port already uses it (`src/migrations.cee`,
   `src/database.cee`). The guide lists it only under `TextView` and `ByteString`, not in the `StringView` and `String`
   table where a reader looks, and N0207's message does not name it. **This part is documentation.**
2. **`u32` to `String`.** `n.toString()` is N0234 on every integer and float type. What exists: `String.format($"{n}")`
   and `String.format("{}", n)` (a `Result<String, AllocError>`), `t.appendNumber(n)` on a `String` (every integer
   type, `u64::MAX` included), and lib/core's `TextWriter` without allocating. So the value can be had; the name a
   programmer from C#, Java, Kotlin, JavaScript or Rust (`to_string`) reaches for is missing, and the guide never
   says what to use instead.
3. **`String.pushByte`.** N0200, and correctly so: a `String` is UTF-8, and an arbitrary byte would break that.
   `appendByte(b)` exists on `ByteString`, `OsString` and `Vector<u8>`, which have no such rule. On a `String`,
   `t.appendChar(c: u32) -> Result<bool, AllocError>` appends any character (so any ASCII byte, `b as u32`), but its
   `bool` (false for a value that is not a Unicode scalar) must then be discarded: `let _ = t.appendChar(b as u32)?;`.
   Every use in the port is an ASCII byte (hexadecimal digits in `src/cookie.cee`, letters in `src/faker.cee`, quotes
   in SQL), for which neither form says what is meant.
4. **`f64.isFinite`.** N0234, and `isNaN` and `isInfinite` too; `f64` has `bits()` and the C library's functions,
   nothing that classifies. `x - x != 0.0` is true for NaN and both infinities, which only a reader who knows IEEE 754
   sees.

## 2. Decision

### 2.1 `toString` on everything that is `Display`

A default method of lib/core's `Display`:

```ceesafe
public interface Display {
    fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec);
    /// The text `$"{this}"` would show, in a new `String`.
    fn toString(borrow this) -> Result<String, AllocError> => String.format("{}", this);
}
```

So every type that implements `Display` has it: the integer types, `f32`, `f64`, `bool`, `String`, `ByteString` (as
`Display` shows it), and every program's own `Display` type, ADR 0390's dates included.

```ceesafe
let code: u32 = 23505;
let text = code.toString()?;          // "23505"
let ratio: f64 = 2.5;
let shown = ratio.toString()?;        // "2.5", the shortest text that reads back, as `{}` shows it
```

It allocates, so it returns a `Result`, like `String.from` and `clone` (in a package with `out-of-memory = "panic"`,
`code.toString()` is a `String`). A type that already has a method `toString` of its own keeps it: a type's own
method is the one `x.toString()` calls, also through a bound `T: Display` (so ceesafec 0.95.102 does for an
inherited default today, checked 2026-12-17), so no program changes meaning.

### 2.2 Classifying floats

Three methods of `f32` and `f64`, in the table with `abs` and `floor`:

| Method | True when |
|---|---|
| `x.isNaN() -> bool` | `x` is a NaN |
| `x.isInfinite() -> bool` | `x` is `+∞` or `-∞` |
| `x.isFinite() -> bool` | `x` is neither: zero, subnormal or normal |

They are tests of the bits (the exponent all ones, and the fraction), so they are available wherever floats are,
the freestanding profile included, unlike the C library's functions, which are hosted only. The backend writes them
as those tests on the value's bits (no `<math.h>` and no libm), and the interpreter does the same on `bits()`.

### 2.3 `String.appendAscii`

```ceesafe
/// Appends the ASCII character `b` (0 to 127). Panics for any other byte: a `String` holds UTF-8, and a byte of 128
/// or more is part of a character, not one; use `appendChar` for a character, or a `ByteString` for bytes.
public fn appendAscii(borrow mut this, b: u8) -> Result<void, AllocError>
```

On `String`, and so in `TextBuffer` for code generic over text. Escaping SQL text, a cookie's `%XX`, or a slug is
then `out.appendAscii('\'')?;` and `out.appendAscii(HEX[n])?;`. No `pushByte` or `appendByte` is added to `String`:
those names mean any byte on every type that has them, and a `String` cannot take any byte.

### 2.4 Ordering text: documentation and a diagnostic

- guide/builtins.md's `StringView` and `String` table gains the row `s.compare(t)`, `s.compareIgnoreAsciiCase(t)` |
  `i32`: negative, zero or positive, bytewise (code point order for UTF-8), and an example sorting names with
  `names.sortBy((a, b) => a.compare(*b))`.
- N0207 for `<`, `<=`, `>` or `>=` on a `StringView`, `String`, `ByteString` or `OsString` gains a note: "order them
  with `a.compare(b) < 0`". If the language ADR that makes these operators valid on text is accepted, this note is
  moot for the types it covers and is dropped there.

## 3. Alternatives

- **`toString` on the built-in number types only**, as a checker method like `abs`. It would leave every other
  `Display` type without it, and need its own code in the checker, the interpreter and the backend where a default
  method is ten lines of CeeSafe.
- **No `toString`; document `String.format` and `appendNumber`.** Cheaper, but `toString` is what every newcomer
  types first, and N0234 would keep meeting them.
- **`String.pushByte(b)` that panics on non-ASCII.** The name says "any byte" and the panic says otherwise.
- **`appendChar` returning `Result<void, AllocError>` and panicking on a non-scalar.** It would change a published
  signature that programs use.
- **`isFinite` as `!isNaN() && !isInfinite()` in a library**, with no compiler change. Floats' methods are the
  checker's today (`abs`, `floor`, `copySign`), and three more there cost less than a new lib/core type for them.

## 4. Consequences

- The port writes `code.toString()?`, `out.appendAscii(b)?`, `default.isFinite()`, and finds `compare` in the guide.
- Every `Display` type gains a method name, `toString`. A program with a free function or a field named `toString`
  is unaffected; a type with its own `toString` method keeps calling its own (§2.1). The corpus and the CeeSafe
  repositories' packages have no method `toString` (searched 2026-12-17).
- `f32` and `f64` gain three method names; `String` gains one.
- Implementation size: **small**: about 40 lines of library, the three float methods through the checker, interpreter
  and backend (as `copySign` went), the N0207 note, the guide rows and tests.

## 5. Testing

- `run-pass/adr0391-to-string.cee` (natively and with `--interp`): `toString` of each integer type at its minimum
  and maximum, `f64` values that need 17 digits, `-0.0`, NaN and the infinities, `bool`, `String`, a program's own
  `Display` struct, and a type with its own `toString` (its own is called).
- `run-pass/adr0391-float-classes.cee`: the three methods on 0, `-0.0`, the smallest subnormal, `f64` max, both
  infinities and a NaN with a payload, for `f32` and `f64`, natively, with `--interp`, and in a freestanding build.
- `run-pass/adr0391-append-ascii.cee` and `panic/adr0391-append-ascii-non-ascii.cee` (byte 200 panics with the
  message, the `String` unchanged).
- `compile-fail/adr0391-view-order.cee`: `a < b` on views is N0207 with the new note.

## 6. Questions for the owner

1. Add `toString` as a **default method of `Display`** (§2.1)? Recommended: **yes**.
2. Add **`isNaN`, `isInfinite` and `isFinite`** to `f32` and `f64`, available in every profile (§2.2)? Recommended:
   **yes**.
3. Add **`String.appendAscii(b)`**, panicking above 127, and no `pushByte` on `String` (§2.3)? Recommended: **yes**.
4. For ordering text, only **document `compare`** and name it in N0207's note here, leaving operators to the language
   ADR (§2.4)? Recommended: **yes**.

**Answers (the owner, 2026-12-17):** 1. yes, as recommended; 2. yes, as recommended; 3. yes, as recommended; 4. yes, as recommended.

## 7. Implementation (2026-12-17)

- §2.1: `Display.toString` is a default method in lib/core/display.cee, `String.format("{}", this)`.
- §2.2, *a reviewed change of route*: the three float methods are lib/core's, an interface `FloatClass`
  (lib/core/numbers.cee) implemented for `f32` and `f64` with the bit tests §2.2 describes, not new checker builtins.
  A method of an interface implemented for a built-in type is found by `x.isNaN()` as the checker's own are, and is
  compiled and interpreted as any library code, so the checker, the interpreter and the backend are unchanged; it is
  available in the freestanding profile (checked: a `--profile freestanding --emit obj` build of a function that calls
  `isNaN` and `isFinite`).
- §2.3: `String.appendAscii` is lib/std's, an interface `AppendAscii` implemented for `String` in lib/std/format.cee,
  beside `appendChar` (`AppendText`), which is where `String`'s library methods are.
- §2.4: the guide's `StringView` and `String` table names `compare` and `compareIgnoreAsciiCase`. N0207's note was not
  added: the owner accepted the language ADR 0383 (`<` on text) the same day, which makes the operators valid, so the
  note would be moot (§2.4's own condition).
- Docs: guide/builtins.md (the text table, `appendAscii`, the float rows), type-system.md §26.31.
- Tests (run 2026-12-17 with out/ceesafec built from this tree; `run_corpus.py --filter adr0391`, natively with
  `--check-leaks` and with `--interp`: 4 of 4 pass): `run-pass/adr0391-to-string.cee`,
  `run-pass/adr0391-float-classes.cee`, `run-pass/adr0391-append-ascii.cee`,
  `run-fail/adr0391-append-ascii-non-ascii.cee`.
- Snapshots (testing.md §2: a library change that moves them, a reviewed edit that changes nothing else), found by the
  whole corpus run on 2026-12-17: `emit-c/adr0350-text-writer.c` and `emit-c/adr0352-console.c`, whose locations in
  lib/core/display.cee move down four lines (the `toString` default and its doc comment), checked line by line to be
  the only difference; `closure-calls/known.calls` and `closure-calls/fields.calls` gain two variants of
  `TextOut.over` for `Interpolation`'s `toString` (its `display` into a `String`), which the program never calls and
  the link drops.

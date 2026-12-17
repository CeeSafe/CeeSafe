# ADR 0383 — `<`, `<=`, `>` and `>=` on text: byte order of `StringView` and `String`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "`StringView` has no `<` (N0207)", for sorting connection names). The
  same row's `u32.toString`, `String.pushByte` and `f64.isFinite` are library methods, not this ADR's.
- Scope: type-system.md §6 (the operator table), §22.2 (`StringView`), §23.2 (`String`); the checker's operator rule
  (`src/check/expr.cee`, `equality.cee`), NIR lowering to lib/core's comparison, the C backend and the interpreter
  (through that call); N0207's message; the guide's text page; the corpus.

## 1. Context

1. **The gap.** Sorting names and comparing keys reads `if (a < b)` in every language the port's readers know:

   ```text
   Console.writeLine(a < b);          // a, b: StringView
   error[N0207]: operator '<' cannot be applied to type 'StringView'; views compare with '==' and '!='
   ```

   (0.95.102, 2026-12-17). The port writes `a.compare(b) < 0`, lib/core's `TextView.compare`
   (`lib/core/text_view.cee`), which returns a negative, zero or positive `i32`.
2. **What the language orders today.** `< <= > >=` take integers (§6) and floats (§35.3). `==` and `!=` take more:
   views, slices, arrays, `String` (its text), and types with `@derive(Equal)`. Ordering a struct goes through
   `@derive(OrderKey)` (ADR 0087 §2.3), and sorting through `sortBy` with a comparison.
3. **Text has one order that needs no choice**: byte order of UTF-8, which is the order of code points. It is what
   `compare` computes, what Rust's `str: Ord`, Go's `<` on strings and C's `strcmp`/`memcmp` give, and what a
   database's binary collation gives. A locale's order is not it, and is not wanted from an operator.

## 2. Decision

- `< <= > >=` apply to two text operands: `StringView`s, or `String`s (their text, as `==` compares it).
  `a < b` is `a.compare(b) < 0`: bytewise, the shorter prefix first, no normalisation, no locale.
- A `String` and a `StringView` may be mixed, as `==` accepts them today (`s == v` checks with 0.95.102).
- `ByteStringView`, `OsStringView` and `CStr` are not included (§6 question 2).
- N0207 on another type that has `compare` (a slice of bytes) says to call it.
- In a `@constant` function or a constant's initialiser, two literal operands fold, as `==` on them does.

## 3. Alternatives considered

- **No operator; keep `compare`.** It works, and the gap is a papercut; but `==` already treats text as a value, and
  the asymmetry is what the port tripped on.
- **An ordering interface the operators use** (`<` for any `T: Ordered`). That is operator overloading for one
  interface, which language-spec.md §6 omits by design; text is a built-in type and can be given the operator
  directly, as floats were.
- **Ordering of all slices and arrays** (lexicographic by element). A larger change (elements of every type, floats'
  NaN), with no request behind it.

## 4. Consequences

- **Safety, ownership.** None: both operands are lent for the comparison, as for `==`.
- **Determinism.** Byte order is the same on every target and in the interpreter.
- **C backend.** A call of lib/core's comparison (a `memcmp` over the shorter length, then the lengths), as `==` on
  text already lowers.
- **Compatibility.** Only N0207 programs change.

## 5. Testing

- run-pass: `<`, `<=`, `>`, `>=` on views and on `String`s: a prefix, equal text, a byte beyond ASCII (`"é" > "z"`),
  empty text; sorting a vector of views with `(a, b) => if (a < b) -1 else if (a > b) 1 else 0`; expected values from
  Python's `bytes` comparison; natively and with `--interp`.
- run-pass: `String < StringView`. check-fail: `<` on `Slice<u8>` (N0207 naming `compare`); `StringView < u8` (N0205).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Give `StringView` and `String` the four ordering operators, by byte order (§2)? Recommended: **yes**.
2. Leave `ByteStringView`, `OsStringView`, `CStr` and slices without them? Recommended: **yes**, until asked.

## 7. Implementation (2026-12-17)

- The checker accepts the four operators on two `StringView`s, two `String`s, or a `String` and a `StringView`
  (`src/check/expr.cee`, the `String` side lent as `==` lends it); `<` on a slice or a `ByteStringView` keeps N0207
  and its message names `a.compare(b)`. `StringView < u8` is N0207, the operator's mismatch, not N0205 as §5 guessed.
- The C backend calls a new `ceesafe_str_cmp` in `ceesafe/rt.h` (a `memcmp` over the shorter length, then the
  lengths), and the interpreter compares the bytes the same way; neither goes through lib/core's `compare`, which
  gives the same order.
- Not done: folding two literal operands in a constant's initialiser (§2's last point). Such a comparison is
  evaluated when the program runs, as before; no request needs it.
- Tests: `run-pass/adr0383-text-ordering.cee` (expected values from Python's `bytes` comparison) and
  `check-fail/adr0383-text-ordering.cee`. The book's strings chapter (§8.2) says text is ordered.

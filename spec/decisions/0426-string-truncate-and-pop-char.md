# ADR 0426 — `String.truncate` and `String.popChar`

- Status: **Proposed**, 2026-12-20. Raised by CeeUI (its CEESAFE-FINDINGS R3): a text field that edits a `String`
  has no way to take one character off its end, so backspace would rebuild the string from its prefix, an allocation
  for each key.
- Scope: type-system.md §23.2 (members of `String<A>`), lib/core (the two methods, beside the formatting helpers of
  ADR 0087 §2.9), two corpus tests and the guide's strings page.

## 1. Context

A `String` can grow (`append`, `appendChar`, `appendNumber`, the appender of ADR 0217) and can be emptied
(`clear()`), but it cannot get shorter by part of its text. `ByteString` can (`truncate(length)`, lib/core
`bytestring.cee:132`), and so can `Vector` (`truncate`). `String` cannot, because of its UTF-8 invariant (§23.2): any
length that ends inside a scalar's encoding would leave its bytes ill-formed.

So a program that edits text in a `String` has to write:

```ceesafe
let keep = lastScalarStart(s.view());      // its own walk back over continuation bytes
var shorter = String.withCapacity(s.capacity)?;
shorter.append(s.view()[0..keep])?;
s = shorter;
```

That is an allocation and a copy for each backspace, and a walk over UTF-8 that every such program writes again.
CeeUI's own `TextField` avoids it by editing a fixed `FieldText` buffer (the library is freestanding), but a host
program's `String` fields cannot.

## 2. Decision

1. **`s.truncate(length)`** (`borrow mut this`, `length: usize`) keeps the first `length` bytes, and all of them if
   there are no more. It never allocates, and the capacity stays as it was.
   - `length` must be a **scalar boundary**: `0`, `s.length` or more, or the index of a byte that does not begin
     `0b10` (a continuation byte). Otherwise it **panics** with "string truncated not on a character boundary", as
     `s[lo..hi]` panics with "string slice not on a character boundary" (§22.2). The invariant then holds after
     every call.
2. **`s.popChar()`** (`borrow mut this`) → `u32?`: removes the last Unicode scalar and returns it, or returns null
   for an empty string. It is the inverse of `appendChar` and what backspace needs. It cannot panic, since a
   `String`'s bytes are always UTF-8.
3. Both are lib/core methods of `String<A>`, for every allocator. They change only the length and need no new
   runtime function.

## 3. Options not taken

- **Round a length inside a scalar down** to that scalar's start, without panicking. This is gentler, but a length
  that falls inside a character is almost always a bug in the caller's arithmetic, and hiding it gives text that is
  shorter than asked for without a word. `s[lo..hi]` already panics at a non-boundary (§22.2), and `truncate`
  agrees with it.
- **Only `popChar`**. It covers backspace, but not "keep the first n bytes" or undoing an `append` whose length
  the caller saved, which `truncate` does in one call.
- **`removeLast(n)` in characters.** Counting characters means walking the text, and the length to keep is usually
  known in bytes already (a saved `s.length`).

## 4. Consequences

- `run-pass/adr0426-string-truncate-and-pop-char.cee` (proposed): `truncate` to a saved length; `popChar` over ASCII,
  a two-byte, a three-byte and a four-byte scalar; `popChar` of an empty string; the capacity unchanged.
- `run-fail/adr0426-truncate-inside-a-character.cee` (proposed): `"é".truncate(1)` panics with the message above.
- CeeUI can offer a `TextField` that edits a program's `String` with no allocation per key.

## 5. Questions for the owner

1. Panic at a non-boundary (recommended), or round down?
2. The name `popChar`, after `appendChar` (recommended), or `removeLastChar`?

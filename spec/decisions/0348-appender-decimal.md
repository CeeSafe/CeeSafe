# ADR 0348 — `decimal` on the text appenders

- Status: **Accepted** by the owner, 2026-12-13 ("Yes, I accept ADR 0348"). Raised by the owner, from the error `'borrow mut TextAppender' has no method named
  'decimal'; did you mean 'number', 'signed' or 'hex'?`.
- Scope: lib/std's `TextAppender` and `ByteAppender` (`lib/std/format.cee`; ADR 0217), type-system.md's `s.add()`
  bullet, the corpus. No change of language, runtime or compiler.

## 1. Context

1. lib/core's `TextWriter` (a caller's buffer, as `snprintf`) appends an unsigned integer with `decimal(n)` and a
   signed one with `signed(n)`. ADR 0217's appenders, from `s.add()` on a `String` or a `Vector<u8>`, name the same
   steps `number(n)` and `signed(n)`. `ByteAppender.number` is itself written with `TextWriter.decimal`.
2. Code moves between the two (a kernel or freestanding writer and a hosted `String`), and `decimal` is the name
   `TextWriter` has taught: it is used across the owner's packages (sqlclient, CeeSupport, CosmoOS ports). On an
   appender it is error N0200, with the right suggestion, but an error all the same.

## 2. Decision

1. `TextAppender` and `ByteAppender` gain `decimal(borrow mut this, n: u64) -> borrow mut <Appender>`, the step
   `number(n)` under the other name: it calls `number`, so the two cannot drift apart.
2. `number` stays, as every existing chain uses it; neither is deprecated. Only the unsigned step has two names:
   `signed` is already the same on all three types.
3. No other appender changes: `String.appendNumber` and `Vector<u8>.appendNumber`/`appendUnsigned` (ADR 0237) are
   methods of their own interfaces, not steps of a chain.

## 3. Consequences and tests

- type-system.md's `s.add()` bullet names `decimal` beside `number`; the API page lists it.
- Corpus `run-pass/adr0348-appender-decimal.cee`: `decimal` chained on a `String` and on a `Vector<u8>` with 0, 200
  and `u64`'s largest value, on an appender kept in a variable beside `number`, and `TextWriter.decimal` for
  comparison; the expected lines are Python's `str` of the same values.

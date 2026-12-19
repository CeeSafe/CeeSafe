# ADR 0421 — `for (_ in …)`: a loop that names no variable

- Status: **Accepted** by the owner, 2026-12-19 ("Yes, I accept ADRs 0420-0424"). Proposed the same day; **implemented**
  in PR #30 and released in ceesafec 0.95.113. Found by CeeUI, which draws a drag handle's three lines with `for (_ in
  0..3)` and got N0100.
- Scope: the grammar (grammar.md, the `for` statement), type-system.md §16.4, the parser and the checker's `for`
  (`src/syntax/parser.cee`, `src/check/body.cee`), the guide's basics, two corpus tests.

## 1. Context

A loop that repeats something `n` times has no use for its variable: `for (i in 0..3) { drawLine(); }`. CeeSafe
requires a name there (grammar.md: `'for' '(' Identifier 'in' …`), and `_`, which every other place that binds
nothing accepts (`let _ = e;`, ADR 0072 §2.5; a wildcard pattern, §15.2), is N0100 "expected identifier, found '_'".
So a program names a variable it never reads (`line`, `unused`), and the reader must check that it is never read.
Two such loops cannot nest with one name either: locals cannot be shadowed (N0203).

## 2. Decision

1. **Grammar.** A `for` statement's variable is an identifier or `_`:
   `'for' '(' (Identifier | '_') 'in' Expr ('..' Expr)? ')' Block`.
2. **Meaning.** `for (_ in e)` runs as `for (x in e)` with a name that nothing can read (§16.4): a range is
   evaluated once, an iterator's `next` is called until it returns `null`, and each array, slice or vector element
   is read, copied or borrowed, and destroyed as for a named variable. Nothing about what is evaluated changes.
3. **Binding.** `_` binds no name. It cannot be read (`_` is not an expression: N0102), it does not clash with
   another local, and two `_` loops nest.
4. Patterns stay where they are: a `for` variable is still a name or `_`, not a pattern (the parser's message about
   taking an item apart with `let … else` is unchanged).

## 3. Options not taken

- **`for (0..3) { … }`, a loop with no `in`.** It covers only ranges, and it is a second form of the statement for
  what `_` already says everywhere else in the language.
- **A `repeat (n) { … }` statement.** A new keyword for one case; `_` covers ranges, iterators and collections.
- **A warning for a named variable that is never read**, and no new syntax. CeeSafe has no unused-variable lint, and
  one would still leave the program with no way to say "none".

## 4. Consequences

- `tests/reference/tests/corpus/run-pass/adr0421-for-without-a-variable.cee`: nested `_` loops over ranges, an
  iterator and an array (expected output 6, 46, 346, from counting the passes by hand).
- `tests/reference/tests/corpus/parse-fail/adr0421-underscore-is-not-a-value.cee`: `let k = _;` in the body is
  N0102.
- The formatter prints `_` as written. The interpreter and the C backend need no change: the loop still has its
  local, whose name is `_`.
- A program that used to check still checks; `for (_ in …)` used to be N0100.

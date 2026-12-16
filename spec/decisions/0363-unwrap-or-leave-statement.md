# ADR 0363 — `a ?? { … };` as a statement: unwrap or leave, the value discarded

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/lang`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for the
  owner are §6.
- Scope: type-system.md §8 (expression statements), §22.1 (`??`), §15.5 (a pointer from `??` to `let … else` for a
  `Result`); diagnostics.md (N0225's and N0262's wording; N0213 for the new block); the checker
  (src/check/body.cee, src/check/options.cee); the corpus and the guide. No grammar, AST, NIR, interpreter, C backend
  or runtime change: the parser already read the statement, and the formatter and the Tree-sitter grammar already
  format and parse it.

## 1. Context

1. The gap, as the port wrote it: "`expr ?? { return ...; };` can't stand as a statement (N0225), and there's no
   `let ... else`. Unwrapping a result whose error is dropped needs a match or a helper."
2. Half of it is not so. `let P = e else { … };` exists since ADR 0117 (0.42.0, type-system.md §15.5), for any
   pattern, a `Result`'s included: `let Ok(value) = Json.parse(bytes) else { return Err(ManifestError.Unreadable); };`
   is what the port wrote as a four-line `match` in `src/vite.cee`, and `let Ok(_) = w.write(text) else { … };`
   or `if (w.write(text) is Err(_)) { … }` replaces `match (…) { Ok() => {} Err(_) => { return …; } }` in
   `src/view.cee`. Nothing in the guide's chapter on errors pointed there from `??`, which is where the port looked.
3. The other half is so. `a ?? { return …; }` (ADR 0138 §2) is an expression; written as a statement, to check that an
   optional holds a value and leave if not, it is N0225, "only calls can be used as statements":

   ```cee
   fn serve(path: StringView) -> Result<void, ViewError> {
       manifest.chunk(path) ?? { return Err(ViewError.NotFound); };   // N0225
       …
   }
   ```

   N0225 (ADR 0138 §5) keeps a statement from computing a value and dropping it unseen (`x == 1;`, `a + b;`). It
   already lets `x?;` and `x!;` stand, which also test and discard: their point is the test, not the value. A `??`
   whose block leaves is the same test with the program's own way out.
4. `??` takes only an optional. On a `Result` it is N0262, "'??' needs an optional value on its left", which said
   nothing of what to write instead.

## 2. Decision

### 2.1 The statement

```text
Statement = … | Expr '??' Block ';'      (* already parsed as `Expr ';'`; type-system.md §8 *)
```

An expression statement may be `a ?? { … }` whose right operand is a block. `a` is evaluated once; when it holds a
value, the value is discarded (destroyed at the end of the statement, as `a?;` destroys it); when it is `null`, the
block runs, and **the block must leave**: its end must not be reachable (`return`, `break`, `continue`, a call that
returns `never`, or an `if`/`match` whose every path does one of these). That is ADR 0117's rule for a `let … else`
block, with its code:

- a block whose end is reachable is **N0213**, "the block of an 'a ?? { … };' statement must leave";
- a block that ends with a value (`o ?? { 5 };`) is **N0225**: the value would be dropped unseen, which is what N0225
  is for. The message says to keep it with `let x = a ?? { … };` or discard it with `let _ = a ?? { … };`.

Everything else is `??`'s (type-system.md §22.1, ADR 0072, ADR 0139): `a` may be a `T?` or a `borrow (T?)` (lent, not
moved), `a` is a complete operand of the lowest level (`f() ?? { … };`, `x.y? ?? { … };`), and a `??` with a value
right operand (`a ?? b;`) stays N0225.

Lowered as the expression is, `{ let t = a; if (t == null) { … } else { } }`, of type `void`. No new node.

### 2.2 Why the statement, and not a new form

- `??` with a leaving block is the form CeeSafe programmers already write for "unwrap or leave" (ADR 0138 §2, the
  AGENTS.md line "a block that leaves, `o ?? { return Err(e); }`"); the statement is the same text without the `let`.
- `let … else` already exists for the general case. A third form (`guard`, `else return`) would say the same again.
- Accepting the statement only for a block that leaves keeps N0225's reason: no statement discards a value it
  computed for nothing.

### 2.3 A `Result` on the left

`??` stays for optionals: a `Result`'s error is information, and dropping it should be written. N0262's message on a
`Result` now says how: "a 'Result' is taken apart by a pattern, 'let Ok(v) = … else { … };' or a 'match'", and in a
statement "to leave on an error, write 'let Ok(_) = … else { … };' or 'if (… is Err(_)) { … }'"
(type-system.md §15.5). `r.ok() ?? { … }` keeps working where the success type is not `void`.

## 3. Alternatives

- **`??` on a `Result`**, dropping the error: one character instead of a pattern, and a dropped error nobody sees in
  review. C#, Swift and Kotlin keep their `??` for null alone. Rejected; the pattern says what is dropped.
- **Any `a ?? b;` as a statement**: `a ?? log();` reads as "log if null", but `a ?? 0;` is the dropped value N0225
  exists for. The block form is unambiguous.
- **Nothing**: the gap's other half is already solved, and `let _ = a ?? { return …; };` works today. But `let _ =`
  before a guard reads as discarding the guard's point, and the port's authors, who had found `??` blocks, did not
  find it.

## 4. Implementation

- `checkExpressionStatement` (src/check/body.cee): an `ExprNode.Binary` with `Coalesce` and a block on the right goes to
  `checkCoalesceStatement` (src/check/options.cee), which shares `synthCoalesce`'s code (`coalesce(…, statement)`): the
  block is checked as a block (`checkBlock`), and `completes` (ADR 0117's check) decides N0213; the present branch is
  an empty block.
- N0262's hint for a `Result` (both forms).

## 5. Tests

- `run-pass/adr0363-coalesce-statement.cee`: the statement with `return`, `break`, `continue` and a `never` call, on a
  call, a local and a `borrow (T?)`; a payload with a `drop` block destroyed once; in a `void` closure's body. Natively
  and with `--interp`.
- `check-fail/adr0363-coalesce-statement.cee`: a block that completes (N0213), a value block (N0225), `a ?? b;`
  (N0225), a `Result` on the left in both forms (N0262 with its hint).

## 6. Questions for the owner

1. Accept `a ?? { … };` as a statement when its block leaves (§2.1)? Recommended: **yes**.
2. Keep `??` for optionals only, with N0262 pointing a `Result` to `let Ok(v) = … else { … };` (§2.3)? Recommended:
   **yes**.

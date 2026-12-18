# ADR 0380 — A closure's result type from its block, wherever its parameters are known

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "A block closure given to `Async.blocking` can't infer its result
  type (N0236)").
- Scope: type-system.md §36.2 (a closure literal's result type), §40.4 (`Async.blocking`'s `T`); the checker
  (`src/check/closures.cee`: `checkClosureGiven`; `src/check/async.cee`); N0236's message; the guide's closures page;
  the corpus.

## 1. Context

1. **The gap.** Each blocking SQLite call returns a result or an error, and is several statements:

   ```text
   let r = await Async.blocking(() => {
       let a = query(n)?;
       return Ok(a + 1);
   });
   error[N0236]: this closure's block returns a value, but its result type is unknown: use it where a function or
                 closure type is expected (type-system.md §36.2)
   ```

   So is `let f = () => { let a = 3; return a + 1; };` (both 0.95.102, 2026-12-17). With a written type,
   `let r: Result<i32, DbError> = await Async.blocking(() => { … });`, it checks.
2. **The port's workaround.** Expression closures only: `() => if (…) a else b`, `() => match (…) { … }`, which bend
   the code to fit.
3. **The rule exists, in three places.** A closure's result type is the expected type's, else an expression body's
   type, else `void` for a block (§36.2). But a block's **first `return`** already gives the type of:
   - a spawned thread's body (§38.2);
   - a `race` child or a `timeout` body that is `async move` (§40.4);
   - a closure matched in generic inference once its parameters are known (ADR 0209 §2.2, accepted with "one rule is
     easier to teach than two", its §6 question 2).

   `Async.blocking`'s closure and a closure bound to a `let` are the cases left out.

## 2. Decision

- A closure literal whose parameter types are all known (written, or given by an expected type) and that has **no
  expected result type** takes its result type from its body: an expression body's type, as today; for a block, its
  **first `return`**'s type, every other `return` having that type (N0205), and `void` for a block that returns no
  value. This is ADR 0209 §2.2's rule, applied to every such literal.
- So `Async.blocking(() => { … return Ok(a + 1); })` has `T` from that `return`, and `let f = () => { …; return
  a + 1; };` is a `fn() -> i32` (or a closure type, if it captures).
- **A `Result` built in the first `return`.** `return Ok(x)` gives the payload type and leaves the error open, and
  `return Err(e)` the reverse; today that is N0260 in a thread's body too ("the 'Result' type of 'Ok(...)' is
  unknown here", checked with `Thread.spawn(move () => { let a = query(2)?; return Ok(a + 1); })`). The open half is
  taken from the block's **first `?`** on a `Result` (its operand's error type, the one error that leaves the block
  without a conversion), and for `Err(e)` from nothing: N0260 as today. So the gap's closure is a
  `fn() -> Result<i32, DbError>`. The same rule applies wherever the first-`return` rule does (§38.2, §40.4, ADR 0209
  §2.2), so there is still one rule.
- Otherwise a first `return` without a complete type is N0236 (or N0260), whose message says to give the call or the
  `let` an expected type.
- N0236 stays for a parameter without a type and without an expected type.

## 3. Alternatives considered

- **Infer from every `return`** (a join of their types, so that `return Ok(1); … return Err(e);` gives both halves).
  More programs infer, and the closure's type then depends on returns far below the first; §38.2, §40.4 and ADR 0209
  chose the first `return`, and one rule is the point.
- **Only `Async.blocking`.** It fixes the reported case and leaves `let f = () => { … }` as the next report; the rule
  is the same.
- **A written result type on a closure literal** (`() -> T => { … }`). A new form, which the expected type already
  provides wherever one is needed.

## 4. Consequences

- **Compatibility.** Only programs that are N0236 today change; one that compiles keeps its types, since an expected
  type still wins.
- **Safety, ownership.** Unchanged: the closure's type is what it would be with the type written.
- **Checking cost.** None new: the body is checked once with known parameter types, as ADR 0209's closures are.
- C backend and interpreter: unaffected.

## 5. Testing

- run-pass: `Async.blocking` with a block body that uses `?` and returns a `Result` of a typed first return; a `let`
  closure with a block; a block that returns nothing (`void`); natively and with `--interp`.
- run-pass: `Thread.spawn(move () => { let a = query(2)?; return Ok(a + 1); })`, N0260 today.
- check-fail: two returns of different types (N0205); a first `return Ok(1)` in a block with no `?` (N0260); a
  parameter without a type (N0236, unchanged).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Apply the first-`return` rule to every closure literal whose parameter types are known and that has no expected
   result type (§2)? Recommended: **yes**.
2. Complete a first `return Ok(x)`'s error type from the block's first `?`, in every place the rule applies (§2)?
   Recommended: **yes**; without it the rule does not reach the reported case.
3. Keep "first `return`" rather than a join of all returns (§3)? Recommended: **yes**, as ADR 0209 decided.

## 7. Implementation (2026-12-17)

- `src/check/closures.cee`: a block body with no expected result type is always checked with its result type
  inferred from its first `return` (before, only for `move` literals and closures matched in generic inference).
- `src/check/body.cee` (`inferredOk`): a first `return Ok(x)` or `return Ok()` after a `?` on a `Result` is a
  `Result<T, E>` with `T` from `x` and `E` from that `?`'s operand; the payload is checked once.
- N0236 now only reports a parameter without a type. `return Ok(1)` with no `?` before it, in an `async` child of
  `Async.race` or `Async.timeout`, is N0260 where it was N0236 (two corpus tests changed).
- type-system.md §36.2, diagnostics.md's N0236 row; the guide's closures page.
- Tests: `run-pass/adr0380-closure-block-results.cee` (a `let` closure, a typed parameter, a `void` block,
  `Ok()` after `?`, `Async.blocking` with `?` and `return Ok(…)`, the same in `Thread.spawn`) and
  `check-fail/adr0380-closure-block-results.cee`.

# ADR 0379 — `Async.blocking(move () => …)` owns what it captures; `o.take()` on an optional

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "`Async.blocking` lends its closure's captures, so an owned value
  can't be moved into the blocking call; a `move` closure is refused there (N0209), and an optional has no `take()`").
- Scope: type-system.md §40.4 (`Async.blocking`), §36.5 (run-once environments), §22.1 (optionals' methods); the
  checker's `Async.blocking` rule (`src/check/async.cee`), the coroutine and NIR lowering of its closure, the C
  backend's and the interpreter's worker hand-off; N0209's and N0234's messages; the guide's async page; the corpus.

## 1. Context

1. **The need.** A SQLite connection is closed by `close(this)`, which consumes it and blocks. From async code, a
   blocking call goes through `Async.blocking` (§32.3: "the bridge"), whose closure lends its captures (§38.6's rule).
   A lent capture cannot be moved out of a closure that might run again (N0251), and a `move` literal is refused:

   ```text
   return await Async.blocking(move () => c.close());
   error[N0209]: 'Async.blocking' takes a closure literal with no parameters: 'Async.blocking(() => …)'

   return await Async.blocking(() => c.close());      // c: Conn, a move type
   error[N0251]: cannot move the captured 'c', a 'Conn', out of this closure: the closure may be called again, …;
                 the body of 'Thread.spawn(move () => …)' or of an 'async move' child runs once and may move it
   ```

   (0.95.102, 2026-12-17).
2. **The port's workaround.** The connection is pushed into a one-element `Vector`, which the closure `pop()`s. The
   shorter way, `var slot: Conn? = c; await Async.blocking(() => replace(mut slot, null)!.close())`, compiles today
   and runs, but the port did not find `replace` (§3): it looked for `slot.take()`, which is N0234.
3. **Why a move is safe here.** `Async.blocking`'s closure runs exactly once (§40.4: on a worker, or on the calling
   thread if none can start; the wait is not cancelled). That is the property ADR 0112 and §36.5 use for
   `Thread.spawn(move () => …)` and `async move` children: a run-once body may move each capture out, once.

## 2. Decision

### 2.1 `Async.blocking(move () => body)`

- The argument may be a `move` literal with no parameters. Its captures are moved (or copied) into the closure when
  the call is evaluated, as for any `move` literal (§36.5).
- It is a **run-once environment** (§36.5): the body may move each capture out once (N0250 for a second move; N0252
  for part of a value with a `drop` block), and drops the captures it did not move as it returns.
- **Threads.** The body may run on a worker thread, so each moved capture must be `Send` (N0334, naming the capture);
  the result `T` must be `Send`, as today.
- **Effects and cancellation** as today: the body's effects are the worker's; the task has `suspend`. Since the wait
  is not cancelled, the body always runs, so its captures are always dropped by it, never by the task.
- A non-`move` literal keeps today's rule (§38.6's captures, lent for the call).

```ceesafe
async fn close(connection: Connection) -> Result<void, SqliteError> =>
    await Async.blocking(move () => connection.close());
```

### 2.2 `o.take()` on an optional place

- `o.take()`, with `o` a mutable place of type `T?` (a `var`, a field reached through `borrow mut`, an element), is
  `replace(mut o, null)`: it returns the value the place held, `Some` or `null`, and leaves `null`. N0248 on a place
  that is not mutable, N0247 on a value that is no place (as for `borrow mut`).
- It is a method of the optional built-in (§22.1), listed in N0234's message for optionals beside `isSome()` and the
  rest. `replace` stays, for any type.

## 3. Alternatives considered

- **Only `take()`** (§2.2), and keep the closure lending. With `take`, `() => slot.take()!.close()` works, as `replace`
  does today; but the value then sits in an optional for no reason other than the closure's rule, and the program
  carries an unwrap that cannot fail.
- **Only `move`** (§2.1). It removes the need here; `take` is still the name every reader from Rust, C# or Swift looks
  for, and costs one line in the checker.
- **Infer the move** (a lent capture that the body moves out becomes a move, since the closure runs once). Implicit
  moves are what `move` literals exist to make visible (§36.5).

## 4. Consequences

- **Ownership.** A moved capture belongs to the closure; the task cannot use it after the call (N0250). Nothing is
  lent across the thread boundary by a `move` literal, so §38.6's extended `Share`/`Send` rules for references do not
  apply to it: every capture is owned and must be `Send`.
- **C backend and interpreter.** The environment struct holds the captures by value, as a `Thread.spawn` closure's
  does; the worker hand-off copies its address as today. A drop flag per capture the body may or may not move.
- **Compatibility.** Both forms are errors today (N0209, N0234).
- **Determinism.** Unchanged: the result is the same whether a worker runs the body or the calling thread does.

## 5. Testing

- run-pass: `Async.blocking(move () => conn.close())` with a `String`-holding connection, natively, with `--interp`
  and `--check-leaks`; a body that moves one capture and leaves another (dropped by the body); `--sweep alloc` and
  `--sweep cancel` (a cancelled task still waits; the capture is dropped once).
- check-fail: a non-`Send` capture (N0334); a capture moved twice (N0250); the local used after the call (N0250).
- run-pass: `o.take()` on a `var`, a field through `borrow mut`, a vector element; check-fail on a `let` (N0248) and on
  a call's result (N0247).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Accept `Async.blocking(move () => …)` as a run-once environment (§2.1)? Recommended: **yes**.
2. Add `o.take()` on an optional place, as `replace(mut o, null)` (§2.2)? Recommended: **yes**.

## 7. Implementation (2026-12-17)

- `Async.blocking` accepts a `move` literal with no parameters (`src/check/async.cee`). It is checked as a run-once
  environment, as `Thread.spawn`'s literal is, and each capture must be `Send` (N0334, naming it).
- The C backend keeps the environment by value in the blocking call's record and calls its body through the
  environment's code pointer; the body drops what it did not move. The interpreter puts the environment in a local
  slot for the call, as the worker would hold it.
- `o.take()` is checked in `src/check/members.cee` as `replace(mut o, null)` and lowers to the same builtin; N0234's
  message for optionals lists it.
- Tests: `run-pass/adr0379-blocking-move.cee` and `check-fail/adr0379-blocking-move.cee`.

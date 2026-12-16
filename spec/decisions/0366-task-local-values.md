# ADR 0366 — Task-local values: `TaskLocal<T>`, `scope` and `with`

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/async`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for the
  owner are §7.
- Scope: lib/std/task_local.cee (new: `TaskLocal<T>`), runtime/hosted/ceesafe_rt_async.c and rt.h (a task's list of
  bindings, `ceesafe_task_locals`, `ceesafe_task_locals_set`), lib/core/async.cee (`TaskSetRecord`'s size),
  src/backend/c_async.cee (the task slot's size), src/interpreter/io.cee (the same lists in the interpreter),
  src/check/generics.cee (inference with an async closure argument), type-system.md §40.13, c-backend.md (the record
  sizes), spec/api/std.md, guide/async.md, the corpus.

## 1. Context

1. The port's blocker: "No task-local storage". Laravel reaches its ambient context without passing it through every
   call: the current request, the signed-in user, the open database transaction, the locale. A port that passes them
   by hand adds a parameter to every function between the router and the code that reads them, through code (views,
   policies, the logger) that has no business knowing them.
2. A global does not work: a server runs many requests at once, as tasks on one executor or on several workers
   (`Async.runWorkers`, ADR 0038), so "the current request" is a property of the task, not of the program or of the
   thread. A thread-local is wrong for the same reason: tasks interleave on a thread and move between workers.
3. What the language already has to build on: a task's frames never move (§40.6), a task is made by a task (its
   record already inherits the maker's allocation budget, ADR 0170, and isolation unit, ADR 0175), every child of a
   scope is joined before the scope returns, and a task set's children are joined before the set returns (ADR 0053).
   A `Share` bound says a value may be read from other threads (§38.1). Region rules keep a borrow from outliving the
   call that lent it (N0245, N0272).

## 2. Decision

```ceesafe
static REQUEST: TaskLocal<Request> = TaskLocal<Request>.create();

async fn handle(request: Request) -> Result<Response, AsyncError> =>
    await REQUEST.scope(request, async () => await route());

async fn audit(action: StringView) -> Result<void, AsyncError> {
    let line = REQUEST.with((r) => String.format($"{r.method} {r.path}: {action}")!) ?? String.from(action)!;
    return await AsyncFiles.appendText("storage/logs/audit.log", line.view());
}
```

1. **A key is a static** of type `TaskLocal<T>`, made by the constant `TaskLocal<T>.create()`. It holds no value: it
   is a name, and its address is the key. It is `@noncopy`, so it cannot be copied out of its static into another
   key (N0251).
2. **`KEY.scope(value, body) -> R`** moves `value` into the call, binds it to the key for the call of `body` (a
   closure with no parameters), and drops it after the body returns. It is `@effectsOf(body)` (ADR 0037): with an
   async closure, `await KEY.scope(v, async () => …)` binds it for that task and is awaited; with a plain closure it
   binds it around ordinary code (around `Async.run` in `main`, for one). The binding is ended on every way out of the
   body, a cancelled body's `Err(Cancelled)` included, since cancellation in CeeSafe returns through each frame
   (§40.7). An inner `scope` of the same key hides the outer one for its body.
3. **`KEY.with(f) -> R?`** calls `f` with `borrow T`, the innermost value bound to the key where it runs, and is
   `Some(f(v))`, or null where none is bound. `KEY.get() -> T?` is the copy, for a `Copy` `T`; `KEY.isSet()` asks.
   `f` may be an async closure. The borrow lasts for `f`'s call: returning it is N0245, storing it or a view of it in
   something that outlives the call is N0272 (the ordinary region rules for a `borrow mut fn(borrow T) -> R`, nothing
   new). The value is changed only through its own synchronisation (an atomic, a `Mutex`), as any shared borrow.
4. **Who sees a binding** (decided: inherited by children). The body and everything it calls and awaits; every task
   the body starts while the binding stands (`Async.scope`'s `spawn` and `spawnSend` on any worker, `race`, `all`,
   `timeout`, `deadline`, `shield`); an `Async.blocking` closure, on its worker thread, for its call; the root of an
   `Async.run` made inside it. Each of these is joined before the `scope` that made the binding can return, so no
   child outlives a binding it sees. Two exceptions: a **task set's child** sees the bindings of the task that began
   the set, recorded when the set began, not one made inside the set's body around `set.spawn`, because a set's child
   may run after that inner `scope` has returned; and a **thread** (`Thread.spawn`) starts with none, since a thread
   may outlive the scope that started it. Another task's bindings are never seen. A `scope` inside a scope body's
   plain closure cannot start children: the scope handle is not visible to it.
5. **`T: Share`** (N0334 otherwise). A `spawnSend` child on another worker and an `Async.blocking` closure read the
   value from another thread, while its owner may read it too; `Share` is what makes that sound. A `Cell` or `Rc` in
   a task-local is refused; an `Arc<Mutex<…>>` (a transaction handle) is fine.
6. **The runtime** keeps, for the running task, a list of bindings, innermost first: the hosted task record has a
   `locals` field (the record grows from 192 to 208 bytes, `ceesafe_task_slot` with it, and lib/core's
   `TaskSetRecord` from 12 to 13 words for the set's recorded list), and a thread outside tasks has a thread-local
   head. `ceesafe_task_locals()` and `ceesafe_task_locals_set(head)` read and set the current one; nothing else in
   the runtime looks at the records. A task is made with its maker's head (`cee_task_init`), a set's child with the
   set's, the root of `Async.run` with the caller's, and a blocking worker is given the waiting task's head for the
   call. Each binding is a struct `{ key, value, next }` in the frame of its `scope` call, beside the value: nothing
   is allocated, nothing copied, and frames do not move (§40.6). A lookup walks the list; lists are short (a request,
   a user, a transaction).
7. **The interpreter** keeps the same lists (per interpreted thread and task, inherited the same way), so a program
   runs the same under `--interp`.
8. **Inference** (src/check/generics.cee): an async closure passed to a generic `@effectsOf` parameter is inferred
   from its body, as a closure without parameter types already was; `REQUEST.scope(id, async () => …)` with no
   parameters had been N0342. A block body whose `return` is `Ok()` alone still cannot give the result type; the
   documentation shows `KEY.scope<Result<void, AsyncError>>(v, async () => { …; return Ok(); })`.

## 3. Consequences

- A port reads "the current request" or "the signed-in user" from anywhere below the handler that bound it, without
  passing it, and two requests running at once never see each other's.
- The binding's lifetime is a call's, so the borrow checker, not a runtime count, keeps every reader inside it: no
  reference counting, no allocation, no locking.
- Every hosted task is 16 bytes bigger, and every task set 8. Freestanding builds are unchanged (lib/std only).
- A change in `with`'s value after `scope` (a "set" on the current binding) is not offered: a new `scope` is the way
  to change it for the code below, and interior mutability is the way to change it in place.

## 4. Options not taken

- **`TaskLocal.set(v)` on the current task** (as a thread-local): the value would need an owner outside any frame (an
  allocation per task, freed when the task ends) and would leak into whatever the task does next, which is how a
  request's user leaks into the next request on a pooled thread.
- **Not inheriting into children.** Laravel's context is the request's, and a request's handler fans out (queries in
  parallel, `Async.all`); a child that lost the context would be a trap. Inheriting is safe because every such child is
  joined inside the binding.
- **Inheriting into task-set children from where `spawn` was called.** Unsound: a set's child may outlive a `scope`
  made inside the set's body.
- **`T: Send` only, or no bound.** A `spawnSend` child and a blocking worker read the value from other threads at the
  same time as its owner; without `Share` that is a data race.
- **A language feature (`task_local!` or an effect).** The library type needs no new syntax and keeps the rules the
  programmer already knows (closures, borrows, `@effectsOf`).

## 5. Tests

- run-pass `adr0366-task-local.cee`, natively and with `--interp`: nested scopes and restoring, `with` with an async
  closure, a non-`Copy` value; `spawnSend` children on four workers and on one; a `spawn` child's own inner scope; a
  task set's child sees the set's value, not an inner scope's; a binding cancelled by `Async.timeout` is dropped and the
  outer one is back; `race` and `Async.blocking` see the value; a scope around `Async.run` in `main`; a thread sees
  none.
- check-fail `adr0366-task-local-escape.cee`: returning the borrow (N0245), storing a view of it (N0272), copying a
  key (N0251). `adr0366-task-local-share.cee`: `TaskLocal<Cell<u64>>` (N0334).

## 6. Not in this ADR

- Task-locals in freestanding builds (no lib/std there).
- Laravel's own facades (`Auth::user()`, `DB::transaction`): the port builds them on this.

## 7. Questions for the owner

1. Children inherit their maker's bindings (§2.4)? Yes or no.
2. A task set's child sees the set's bindings, not those at the `spawn` call (§2.4)? Yes or no.
3. `T: Share` required (§2.5)? Yes or no.
4. `with` returns `R?` (null when unbound) rather than panicking? Keep or panic.

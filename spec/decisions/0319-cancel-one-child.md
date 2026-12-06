# ADR 0319 — A task set cancels one isolated child by its number: `TaskSet.cancel`

- Status: **Accepted** by the owner, 2026-12-06 ("I accept ADR 0319 as written and answers as you recommended"): §5's
  three questions as recommended. Proposed the same day. Asked for by CeeSafe.Web's Web ADR 0031 §3.2 (accepted by the owner the same
  day: "I accept the Web ADR 0031 as written and go ahead with your recommendations"), which found where an HTTP/2
  stream's time goes in httpserver against Hyper. The number was checked with the sessions working on CeeSafe in
  parallel: 0317 is held and 0318 is released (0.95.57); 0319 was free.
- Scope: `lib/core`'s `TaskSet` (one method), the hosted runtime (`ceesafe_rt_async.c`, `rt.h`, one function), the
  freestanding runtime (a stub), the interpreter's model of a set (`src/interpreter/io.cee`), the generated sources
  (`src/library/`), `spec/type-system.md` §40.5 and `spec/api/core.md`. No change to the language or to the checker.

## 1. Context

### 1.1 What CeeSafe.Web measured

On `hanan` (AMD Ryzen 5 PRO 3600, Debian 12, Linux 6.1), httpserver's benchmark with CeeSafe.Web `0fc930a` and
ceesafec 0.95.54: one worker on CPU 0 against Hyper on one Tokio thread, `h2load -c 4 -m 1` on CPUs 3 and 4, h2c
`GET /small`. httpserver answers 54 979 a second at 21 µs of CPU a request, Hyper 68 873 at 16 µs. The kernel's share
is near Hyper's; user time is 9.1 µs against 5.3, and `perf` puts about 3.8 µs of it in starting, scheduling and
ending each stream's task (Web ADR 0031 §1.1).

### 1.2 Why a stream races its reset

Each HTTP/2 stream's handler runs in an isolated child of its connection's set (`set.trySpawnIsolated`, ADR 0175;
Web ADR 0016 §2.3). When the client resets the stream (`RST_STREAM`), the handler must stop wherever it waits: on its
body, on send credit, or on something of its own, a database or a timer. A set can cancel all of its children
(`ceesafe_async_set_cancel`, the body's error) but not one, so the stream's task runs
`Async.race(handler, reset.recvAsync())`, and the connection sends on a `reset` channel.

That race costs each request two more child tasks and a join (`AsyncRaceJoin`, the race's closures,
`cee_cancel_scope` when the handler wins and its sibling is cancelled, `cee_cancelled` checks on the way), and a
channel: about 1.5 µs of the 3.8 by `perf`'s split. Web ADR 0031 §3.1 removed what CeeSafe.Web could alone (a body
channel for a request without a body, a duplicate channel, a copied context): +1.6 %. The race is the larger part.

Hyper drops the stream's future; Tokio's `JoinHandle::abort` cancels one task. CeeSafe has no such call.

### 1.3 What the runtime already has

- `trySpawnIsolated` and `spawnIsolated` return the child's number: its isolation unit's id (`cee_unit.id`), unique in
  the process, which `Isolation.given` (ADR 0290) and `TaskCrash.task` already take.
- `cee_units_find(id)` finds a live unit on this thread; the unit knows its root task (`cee_unit.root`), which is the
  set's child.
- A task can be cancelled alone: `cee_task.cancelled`, which `cee_cancelled` reads before its scope's flag, is what the
  cancellation sweep sets on its root (testing.md §1). `cee_unpark_cancelled` wakes a parked task that a cancellation
  reaches, and `cee_cancel_visit` walks a scope's children and the scopes they own (ADR 0062).

So cancelling one isolated child is the sweep's per-task cancellation, reached through a unit's id, followed by the
visit of that task's own scopes.

## 2. Decision

### 2.1 The API

```ceesafe
impl<E: Copy> TaskSet<E> {
    /// Cancels the set's isolated child `task` (what `spawnIsolated` or `trySpawnIsolated` returned) and the tasks it
    /// started, as the set's own cancellation would cancel them: each sees `Cancelled` at its current or next wait
    /// (type-system.md §40.7). True if the child was running; false if it had ended or trapped, if `task` is 0 (a
    /// child that could not be isolated), or if it is not this set's.
    public fn cancel(borrow this, task: u64) -> bool;
}
```

- It is a plain function, not `async`: it marks and wakes, and returns. The child ends when it next runs, and the set
  waits for it as for any child.
- The cancelled child's result is its own, usually `Err(Cancelled)` mapped to the set's error, and it is what the set
  is given, as a child's error always is: it cancels no sibling (ADR 0053 §3.1). A program that cancels a child and
  does not want its error to be the set's maps it in the child, as CeeSafe.Web's stream task does (`return Ok()`).
- `Async.shield` (type-system.md §40.7) holds as for any cancellation: a shielded section finishes first.
- Only isolated children have a number. A plain child (`spawn`, `trySpawn`) is not cancellable alone; giving every
  child a number would cost every spawn, and isolation is what makes a child a unit of its own. §5 asks.

### 2.2 The runtime

`bool ceesafe_async_set_cancel_one(void *set, uint64_t task)`, hosted:

1. `u = cee_units_find(task)`; false if there is none or it is dead.
2. `t = u->root`; false unless `t->scope == &set->scope` (the unit is this set's child, not a grandchild or another
   set's: a unit's id is unique, so a stale number can only miss).
3. `ceesafe_atomic_store_u32(&t->cancelled, 1u)`, `cee_unpark_cancelled(t)`, then the visit of `t`'s owned scopes
   (`cee_cancel_visit` from `t->owned`, the part of the walk below one task, factored out of today's).
4. If any scope met was shared (a `spawnSend` child on another worker), `cee_wake_waiters()`, as `cee_cancel_scope`
   does.

`cee_units_find` looks in this thread's table. A set's isolated children start on its owner's thread and their tasks stay on
it (ADR 0175 left isolated children on `Async.runWorkers`' other workers to a later ADR, its question 7), so the set's
owner finds them. A call from another thread finds nothing and
is false; the doc comment says the call belongs to the set's owner, which is the only code that holds the set.

Freestanding: `false` (no isolated tasks there, as for `ceesafe_async_set_crashes`).

### 2.3 The interpreter

The interpreter models a set and its cancellation itself (`ceesafe_async_set_cancel` in `src/interpreter/io.cee`),
and isolated children's crashes (ADR 0175). `ceesafe_async_set_cancel_one` there finds the child whose isolation number is `task` among the set's and
marks it, with the same three false cases.

## 3. Consequences

- CeeSafe.Web's stream task drops its race and its `reset` channel (Web ADR 0031 §2.2 (a)): one task and two channels
  for a request without a body, against four tasks and three channels before Web ADR 0031. Its effect is to be
  measured as §1.1; `perf`'s split suggests up to 1.5 µs of the 21 a request.
- Any server that runs one isolated task per request or per session and must stop one of them (a WebSocket session
  whose peer goes, a job a client gives up on) can do so without a race and a channel per task.
- No cost to programs that do not call it: nothing is added to a spawn.

## 4. Tests

- `tests/run-pass`: a set of three isolated children waiting on a timer, a channel and a socket; cancelling the middle
  one ends it with `Cancelled`, the other two finish; `cancel` returns true, then false for the same number.
- `cancel(0)`, a number from another set, and a number of a child that trapped: false, nothing cancelled.
- A cancelled child that had started its own `Async.race` and a nested set: every task under it ends (the visit).
- A child in `Async.shield`: the shielded section finishes, then it sees `Cancelled`.
- The same tests in the interpreter (`--interp`); the alloc and cancel sweeps over them.

## 5. Questions for the owner

1. `TaskSet.cancel(number)` for isolated children (§2.1)? I recommend yes.
2. Should plain children get numbers too, so any child can be cancelled? I recommend no for now: every spawn would pay
   for it, and the one caller that needs it isolates its children already.
3. The release: the next free version after the ones in flight, with CeeSafe.Web's minimum moved to it when Web ADR
   0031 §3.2 lands? I recommend yes.

# ADR 0401 — A connection pool, generic over the driver: CeeSafeLibs' `pool`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `pool` (new): `src/`, `tests/`. Depends on lib/std only (`Mutex`, `Arc`, `Channel`,
  `Async.timeout`, `Clock.monotonicNanos`). The port adapts its drivers to it; PostgresClient and sqlite are not
  changed. No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md, "Database connection pool": each `DatabaseManager.connection` opens a connection of its own
   (`src/db.cee:651`), so `DB_MAX_CONNECTIONS`, `acquire_timeout`, `idle_timeout`, `max_lifetime`, the read hosts
   (`DB_READ_HOSTS`, `DB_WRITE_URL`) and sticky writes are read and kept but unused (`database.md`, "Configuration"
   and "Read and write connections"). Laravel for Rust keeps a pool of up to 10 connections per named connection,
   opened lazily, and waits up to 30 seconds for one.
2. The sqlite row of the gap list: `sqlite::memory:` is a private database per connection, so without a pool that
   keeps one connection open a `:memory:` database lasts one `connection()` call, and the port's tests use a file.
3. Phase 5 makes it urgent: a queue worker, the database cache store and its locks, and each request hold a
   connection across awaits. Opening one each time is a TCP and TLS handshake on PostgreSQL.
4. PostgresClient and sqlite each have a pool of their own (the porting plan, "What CeeSafe has today"). They pool
   different types, with different options, and neither knows about the other; the port's `Connection` wraps a
   `Link` of either (`src/db.cee:195`) and needs one pool for both. ADR 0403's Redis connections need the same.

## 2. Decision

```ceesafe
public interface PoolManager {
    type Connection: Send;
    type Error: Send;
    /// Opens a new connection.
    async fn connect(borrow this) -> Result<Self.Connection, Self.Error>;
    /// Before an idle connection is lent again: a ping (`SELECT 1`, `PING`). False drops it and tries the next.
    async fn check(borrow this, connection: borrow mut Self.Connection) -> bool;
    /// When a connection comes back: false drops it (broken, or left inside a transaction).
    @effects() fn reusable(borrow this, connection: borrow Self.Connection) -> bool;
}

let pool = Pool.create(manager, PoolOptions.defaults().maxSize(20).acquireTimeoutMs(5000))?;   // opens nothing
var lease = await pool.get()?;                // Result<Lease<M>, PoolError<M.Error>>
await lease.connection().execute(...)?;       // borrow mut M.Connection
lease.discard();                              // closes it instead of returning it
let owned = lease.detach();                   // takes it out of the pool for good
// a Lease that goes out of scope returns its connection (its `drop` block)
```

1. **`Pool<M: PoolManager + Share>`** holds an `Arc` of its state: `clone` is cheap and a pool goes to other tasks
   and threads. Its state is a `Mutex` around the idle connections (each with its open and last-used times), the
   count of open and opening connections, and a FIFO of waiters, each a one-slot `Channel`.
2. **`get`** takes the most recently used idle connection; if it has been idle longer than `checkAfterMs` (default
   5 seconds, as Laravel for Rust's Redis does) it runs `check` first. With none idle and fewer than `maxSize` open
   or opening, it opens one (`connect`, outside the lock). Otherwise it waits in line, up to `acquireTimeoutMs`
   (default 30 s), and fails with `PoolError.Timeout`. A failed `connect` is `PoolError.Connect(e)`, with the
   driver's error kept whole (the PostgresClient row of the gap list is why).
3. **`Lease<M>`'s `drop` block** gives the connection back, synchronously: under the lock it hands it to the first
   waiter, or pushes it idle; if `reusable` says no, or `maxLifetimeMs` has passed, it is dropped and its slot freed
   for a waiter to open a new one. A drop cannot await, so a connection that needs an async close is closed by the
   driver's own `drop` (closing the socket; a goodbye message such as PostgreSQL's `Terminate` is optional to the
   server) or kept until the pool is closed.
4. **No background task.** Idle connections past `idleTimeoutMs` and past `maxLifetimeMs` are dropped when `get`
   or a return next looks at them; `minIdle` is topped up on `get`. CeeSafe's tasks are structured, and a pool that
   owned a task would need a scope that outlives every caller. `await pool.close()` drops the idle ones and makes
   later `get`s fail with `PoolError.Closed`; leases out at the time close their connections when returned.
5. **What stays in the port**: the managers for SQLite and PostgreSQL (and MySQL, 0402), each running the
   connection's `initialize` SQL in `connect`; one pool for the write endpoint and one per read host, chosen in
   turn; sticky writes, kept in the request's `TaskLocal` (ADR 0366): after a write, reads of that request go to the
   write pool; a transaction holds its lease in the same task-local value until commit or rollback.
   `sqlite::memory:` is a pool of `maxSize(1).minIdle(1)` with no idle timeout or lifetime, so its one connection,
   and so the database, lives as long as the pool.
6. **`pool.status()`** gives `open`, `idle` and `waiting`, for Laravel's `db:monitor` and tests.

Out of the first version: fairness by priority, per-key pools (a `KeyedPool` for per-tenant databases, which
Laravel builds from `add_connection`), and metrics hooks.

## 3. Alternatives

- **Use each driver's own pool**: no new package, but the port would carry two pool APIs with different options and
  errors, and Redis (0403) and MySQL (0402) would each grow a third and fourth.
- **A pool inside the port only**: works for Laravel, but every other server written in CeeSafe would write it again;
  it has nothing Laravel-specific.
- **A reaper task** (as sqlx and deadpool have): idle connections close on time even when the pool is quiet, but it
  needs a task outliving its callers (§2.4). A quiet pool's extra connections are bounded by `maxSize` anyway.
- **An async return** (`await lease.release()`): lets a driver close cleanly, but a forgotten call leaks the slot;
  the `drop` block cannot be forgotten.

## 4. Consequences

- Safety: no `unsafe`; lib/std's `Mutex`, `Arc` and `Channel` only. `M.Connection: Send` is what a lease crossing to
  an `Async.blocking` thread needs (SQLite's calls already do).
- The port's `Connection` becomes a lease plus its per-request state; `DB_MAX_CONNECTIONS` and the timeouts work.
- A connection whose driver drop is synchronous but blocking (a TLS close) blocks the task that drops the lease for
  that call; drivers should make their `drop` cheap.

## 5. Testing

- A model manager in the tests that counts opens, checks and closes, with failures and delays on demand: the waiting
  order (FIFO), `maxSize` never exceeded under 1000 tasks racing on 4 threads, timeouts, `check` failures, lifetime
  and idle expiry with a clock the tests move, a failed `connect` freeing its slot, `close` with leases out.
- Against the port's real drivers: the port's database tests with the pool on SQLite (`:memory:` shared between
  queries, as Laravel for Rust's test of that name) and PostgreSQL.
- The oracle for behaviour is Laravel for Rust's own database tests on pool size and acquire timeout, ported.
- `--sweep alloc` with every allocation failing in turn; `--check-leaks`.

## 6. Size estimate

About 600 to 900 lines, with 800 of tests. One person-week.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **A generic pool in CeeSafeLibs**, beside the drivers' own pools rather than replacing them? Recommended:
   **yes**; whether PostgresClient and sqlite later drop theirs is their owners' choice.
2. **No background task** (§2.4)? Recommended: **yes**.
3. **Check an idle connection only after `checkAfterMs` (5 s)**, not on every `get`? Recommended: **yes**: a ping
   each query doubles round trips; 5 s matches Laravel for Rust's Redis rule, and `0` gives sqlx's always-check.
4. **Read/write splitting and sticky writes in the port**, not the pool? Recommended: **yes**: they depend on
   Laravel's request and transaction model.

## 8. Implementation notes (2026-12-17)

- Built as CeeSafeLibs `pool` (branch claude/laravel-new-libs, a839ed1). The type is `ConnectionPool`: `Pool` is a
  built-in name. The manager is `PoolManager<C, E>`, generic rather than with associated types, because an associated
  type cannot be bounded by `Send`.
- No `Mutex`: `Mutex.lock` may sleep, which an async function must not (N0295). Idle connections are held in a
  `Channel` of capacity `maxSize`, and the counts (open, idle, free places, waiting, closed) are atomics. A freed
  place is an empty item in the channel, which wakes one waiter. The clock is an `@effects() fn() -> u64`.
- Waiters are served in the channel's order, not strictly first come first served: a `get` that finds an idle
  connection does not queue behind earlier waiters. `close()` is synchronous: it closes the channel and drops the
  idle connections; leases still out drop theirs when they end.
- 12 tests pass natively and with `--interp`; `--sweep alloc` (179 runs) and `--sweep cancel` (199 runs) find no
  failure.

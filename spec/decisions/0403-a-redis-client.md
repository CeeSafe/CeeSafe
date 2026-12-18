# ADR 0403 — A Redis and Valkey client: CeeSafe/RedisClient

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: a new repository, `CeeSafe/RedisClient`, package `redis`. Depends on lib/std (`AsyncTcpStream`,
  `AsyncUnixStream`), CeeSafeLibs' `tls` and `pool` (ADR 0401). No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md: "Redis client — cache, queues, sessions, broadcasting on Redis". Laravel for Rust's
   `laravel::redis` (`redis.md`) is built on the `redis` crate and gives:
   - named connections from URLs: `redis://`, `rediss://` (TLS), `redis+unix:///run/redis.sock`, credentials and a
     database in the URL, a 1 s connect and 5 s response timeout;
   - typed helpers for strings and keys (`get`, `set`, `set_ex`, `set_nx`, `del`, `exists`, `expire`, `ttl`,
     `incr`, `decr`), hashes, lists, sets and sorted sets, and any other command by name with arguments;
   - pipelines, `MULTI`/`EXEC` transactions, Lua scripts (`eval` with keys and arguments);
   - Pub/Sub, with `psubscribe`, on a dedicated connection that reconnects for up to 30 s;
   - blocking commands (`BLPOP`, used by the queue's `block_for`) and `WATCH` on dedicated connections;
   - lost connections: a fresh one on the next command, read commands retried once, a `PING` after 5 s idle;
   - clusters (seed nodes, hash tags), with no Pub/Sub or blocking there.
2. Its users in the framework: the cache store (values on one connection, locks with `SET NX PX` and a Lua release
   on another), the queue (lists and sorted sets moved by Lua scripts for reserved and delayed jobs), sessions,
   broadcasting (Pub/Sub between processes), rate limiting.
3. Nothing in CeeSafe speaks RESP.

## 2. Decision

```ceesafe
let options = RedisOptions.parse("rediss://app:secret@redis.internal:6380/2")?;
var r = await RedisConnection.connect(borrow options)?;                 // Result<RedisConnection, RedisError>
let views = await r.incr("post:42:views", 1)?;                          // i64
let name = await r.get("name")?;                                        // Vector<u8>?
await r.setEx("session:abc", payload, 7200)?;
let added = await r.setNx("lock:report", owner, 10000)?;                // SET key value NX PX ms -> bool
let reply = await r.call(RedisCommand.named("CLIENT")?.arg("INFO")?)?;  // RedisValue
var p = RedisPipeline.create();
p.add(RedisCommand.named("SET")?.arg("a")?.int(0)?)?;
let replies = await r.pipeline(borrow p)?;                              // Vector<RedisValue>
let applied = await r.transaction(borrow p)?;                           // MULTI/EXEC: Vector<RedisValue>?, null if a WATCH failed
let script = RedisScript.create(lua)?;                                  // its SHA-1 computed once
let counter = await r.evalScript(borrow script, keys, args)?;           // EVALSHA, then EVAL on NOSCRIPT
var sub = await RedisSubscriber.connect(borrow options)?;
await sub.subscribe(["orders", "refunds"])?;  await sub.psubscribe(["users.*"])?;
let message = await sub.next()?;                                        // RedisMessage? { channel, pattern?, payload }
let item = await r.blpop(["uploads"], 5000)?;                           // (key, value)?, on a dedicated connection
```

1. **RESP2**, which every Redis and Valkey version speaks, with `AUTH` (password, or user and password from Redis 6),
   `SELECT` and `CLIENT SETNAME` on connect. Replies are `RedisValue`: `Simple`, `Error`, `Integer`, `Bulk(Vector<u8>)`,
   `Nil`, `Array(Vector<RedisValue>)`. The reader is incremental, without recursion (a nesting limit of 128, as
   `json`), and checks every length before allocating (512 MiB bulk at most, the server's own limit).
2. **One connection, one caller.** `RedisConnection` methods take `borrow mut this`; sharing is ADR 0401's pool
   (`RedisManager` implements `PoolManager`, with `PING` as `check`). A connection whose command failed mid-reply is
   marked broken and not returned to the pool. Laravel's single multiplexed connection is left out (§3).
3. **Typed helpers** for the commands §1.1 lists, plus `mget`, `mset`, `getDel`, `incrBy`, `hincrBy`, `zrangeByScore`,
   `zremRangeByScore`, `zcard`, `lrem`, `scan` (an iterator over `SCAN` cursors), `flushDb`, `publish`, `info`.
   Keys and values are `Slice<u8>` or `StringView`; helpers that return text have a `…Text` form that checks UTF-8.
   Anything else is `call` with a `RedisCommand`.
4. **Errors**: `RedisError` with a `kind` (`Io`, `Tls`, `Timeout`, `Server` with the error's prefix such as `WRONGTYPE`
   or `NOSCRIPT`, `Protocol`, `Auth`, `Alloc`) and `isLostConnection()`. Which commands are safe to retry is
   `RedisCommand.isReadOnly()`, from a table of read-only commands; the retry itself is the caller's (the port's).
5. **Pub/Sub** on `RedisSubscriber`, which owns its connection; `next` waits for a message, answers the server's
   pings, and returns `RedisError.ConnectionLost` when the connection ends. Reconnecting and resubscribing (for up to
   30 s, as Laravel) is a method, `await sub.reconnect()`, so the policy stays the caller's.
6. **Out of the first version**: RESP3 and client-side caching, Cluster (`MOVED`, `ASK`, slot maps) and Sentinel,
   the multiplexed connection, streams' typed helpers (they go through `call`).

## 3. Alternatives

- **A multiplexed connection** (many tasks pipelining on one socket, as the `redis` crate's `MultiplexedConnection`):
  fewer sockets, but it needs a reader task that outlives its callers and a channel per command; with a pool of plain
  connections a server holds a few more sockets and nothing else changes for Laravel's API.
- **RESP3**: typed maps, sets and push messages on the same connection; useful for client-side caching, which
  Laravel does not use. It can be added with `HELLO 3` behind an option.
- **hiredis through C**: small and proven, but C and `unsafe`, and it does not run in the interpreter.
- **Cluster in the first version**: Laravel supports it, but few applications use it, and it doubles the routing code.

## 4. Consequences

- Safety: no `unsafe` or C; TLS through `tls`'s documented contract.
- The port can add the `redis` cache store, queue driver, session driver, broadcaster and rate limiter in Phase 5
  or right after. Its queue's Lua scripts are Laravel's (MIT) and stay in the port.
- Licence: the package is the organisation's; RESP's specification is used, no code from `redis-rs` or hiredis.

## 5. Testing

- The oracle is the real server: Redis 7.4 and Valkey 8 in CI, with TLS and a Unix socket, `requirepass` and ACL
  users. Every helper against it; scripts and `NOSCRIPT` after `SCRIPT FLUSH`; `WATCH` aborting a transaction;
  Pub/Sub with patterns; `BLPOP` timing out and receiving; a server killed mid-pipeline (`DEBUG RESTART` or a proxy
  that cuts the socket), giving `ConnectionLost` and a broken lease.
- URL parsing against the `redis` crate's (`redis::parse_redis_url`) for a table of URLs, from `tools/oracle`.
- The reader under a fuzzer and with every split of a reply across reads; `--sweep alloc`.
- The port's cache, queue and session tests on the Redis drivers, as Laravel for Rust runs them.

## 6. Size estimate

About 2,500 to 3,500 lines, with 2,000 of tests. Two person-weeks.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **Its own repository, `CeeSafe/RedisClient`**? Recommended: **yes**, as the other network clients.
2. **RESP2 only, at first**? Recommended: **yes** (§3).
3. **A pool of plain connections instead of one multiplexed connection**? Recommended: **yes**: it uses ADR 0401
   and keeps every task structured.
4. **Cluster later**? Recommended: **yes, later**, when an application asks for it.

# ADR 0289 — An owner closes the socket of an isolated task that crashed, not only shuts it

- Status: **Accepted** by the owner, 2026-12-01 ("Yes, I accept the ADRs as written. Go ahead"): every question of §7 as
  recommended. Proposed the same day; released in ceesafec 0.95.41 (the owner: "Take 0.95.41 now"; clay-ea's
  release moves to 0.95.42). First numbered 0288 to 0290, renumbered as clay-ea's ADR 0288 had the number. Raised by httpserver's benchmark against Elixir on the Xeon (its
  `docs/elixir-benchmark.md`, "With ceesafec 0.95.38", and the probes behind it): under CeeSafe.Web's isolated
  connections every crash leaks a descriptor, and the descriptor limit, not memory, is what forces a worker to be
  replaced. Amends ADR 0175 §2.4 (descriptors are never closed) and §2.7 (what an owner does).
- Scope: lib/std `async.cee` (`StreamCloser.closeCrashed`), the hosted runtime (`ceesafe_rt_io.c`: the holds of ADR
  0173 and the close epochs; `ceesafe_rt_async.c`: the dead unit's waits on the number), type-system.md §40.10, the
  corpus. Then CeeSafe.Web's `web_transport` (`acceptIsolated`), one call, in a Web ADR of its own. No change to the
  language or to the backends.

## 1. Context

- **What ADR 0175 decided.** A crashed unit's descriptors are leaked (§2.4), because the runtime cannot know that a
  number the unit held was not moved out and closed elsewhere, and closing a number another socket now has is worse
  than leaking one. The owner is given `stream.closer()`, a second hold on the socket (a duplicate, ADR 0173), and
  `closer.shutdown()` ends the connection for the peer (§2.7).
- **What that leaves.** `shutdown` ends the TCP connection; the original descriptor stays open in the dead unit for
  the life of the process. When the closer is dropped its duplicate is closed, and the number in the unit is left with
  no state any tool shows (`ss` lists it neither established nor closing).
- **Measured** (httpserver's bench with CeeSafe.Web `bbf01c4`, ceesafec 0.95.38, Linux 6.8, one worker, isolated
  connections): 200 requests to `/crash` take the worker from 10 open descriptors to 210, and from 4 MiB to 14 MiB;
  200 healthy requests after them free none of it. With the system's default `RLIMIT_NOFILE` of 1024, a worker stops
  accepting after about 1 000 crashes: four workers at 1 000 crashes a second, with httpserver's recycling turned off,
  took 4 035 of the 11 000 crashing requests and then refused the rest.
- **What it costs a server that recycles.** httpserver replaces a worker every 100 crashes (its default, chosen to
  stay under that limit). Each replacement closes the healthy clients' keep-alive connections on the old worker: at
  1 000 crashes a second, 84 replacements and about 1 500 reconnections in 11 s, and the healthy p99 at 5.7 to 6.8 ms
  against Bandit's 1.8. With the limit raised and recycling every 400 crashes, p99 falls to 2.2 to 3.9 ms; with
  recycling off it is 1.7 ms. The descriptor is what the recycling has to stay ahead of: memory alone (41 KB a crash,
  counted) would allow 64 MiB / 41 KB, about 1 600 crashes, a worker.

The owner of a connection knows something the runtime does not: whether the stream it gave its child could have
left that child. CeeSafe.Web's connection task never gives its transport away. That knowledge is what makes closing
sound, and this ADR lets the owner state it.

## 2. Decision

### 2.1 `StreamCloser.closeCrashed`

```ceesafe
/// Closes the socket's own descriptor, the one the stream held, after the isolated task the stream was given to has
/// crashed. Ok(true) if it was closed, Ok(false) if it could not be shown to be the same socket still (it is then
/// left open, as before).
/// Safety: the caller guarantees that the stream was given to the task whose crash is `crash`, and that the stream
/// never left that task: it was not sent, returned or moved into another task, so no live code can hold it.
public unsafe fn closeCrashed(borrow this, crash: borrow TaskCrash) -> Result<bool, IoError>;
```

- **Only after a crash.** `crash` is the `TaskCrash` the owner received for that child (`Isolation.watch`); the
  runtime checks that the unit it names (`crash.task`, the unit's id) has crashed. A dead unit's record stays (ADR
  0175 §2.4), but the executor keeps no index of records by id today: §8 step 1 adds one, or the check is a scan of
  the set's dead children, whichever the implementation finds cheaper.
- **The number is recorded when the closer is made.** `stream.closer()` keeps, beside its hold, the stream's
  descriptor number and that number's close epoch (`ceesafe_fd_epoch`, the counter every runtime close bumps).
- **It closes only the same socket.** The runtime closes the number if its close epoch is unchanged since the closer
  was made: no close through the runtime has touched the number (or its bucket) since, so the number still names the
  socket the closer duplicated. On Linux it also compares the number's `fstat` with the hold's (sockets have their
  own inode there; the probe in §5 shows a duplicate sharing it and another socket not). On macOS and the BSDs
  sockets report inode 0, so the epoch is the check. A changed epoch (a close of another number in its bucket of 4096
  counts) gives `Ok(false)`: a leak, as today, never a wrong close.
- **The dead unit's waits on the number are detached.** A task of the unit parked on the number (ADR 0175 §2.2: a
  trapped task that had registered a wait is parked so that a wake finds it) is taken off the descriptor's slot
  before the close, so the number's next owner does not share a slot with a dead task.
- **The close goes through `ceesafe_fd_close`**, which bumps the epoch first, so an executor that registered the
  number edge-triggered registers it again for its next owner.
- **The hold is untouched.** `shutdown` still works on it, and its drop still closes the duplicate; the socket is
  gone from the kernel when both are closed.
- **Windows:** the stream's socket is a runtime number over a `SOCKET` (`ceesafe_socket_handle`); the same epoch
  check applies, and the close is `closesocket` through the runtime's table. **The interpreter** answers
  `Ok(false)`.

### 2.2 What an owner does now (ADR 0175 §2.7, amended)

Keep the closer of a stream given to an isolated child; when the child crashes, `shutdown()` it (the peer sees the
end at once, as today), then `closeCrashed(crash)` it if the stream could not have left the child, then drop it.

### 2.3 CeeSafe.Web

`web_transport`'s `acceptIsolated` keeps each connection's closer and shuts it on the connection's crash (Web ADR
0016). It adds the `closeCrashed` call there, under a `Safety:` saying that a connection task never gives its
transport away. A Web ADR records it, with the check that no driver moves the transport out of its task (HTTP/1.1,
HTTP/2, the WebSocket upgrade).

## 3. Options weighed

- **A. A ledger of each unit's descriptors, closed by the runtime on a crash** (ADR 0175 §4 rejected it). Unsound for
  the reason §2.4 gives: a descriptor moved out of the unit and still in use elsewhere would be closed under its user.
  This ADR closes only on the owner's word, and only a number whose epoch shows it was not closed and reused.
- **B. The epoch alone, with no owner's word.** The epoch shows the number was not closed and reused; it cannot show
  the stream did not move to a live task, which would then lose its socket. The owner's guarantee is the missing half.
- **C. Raise `RLIMIT_NOFILE` and keep leaking** (httpserver can do it today, and will as a backstop). It moves the
  limit, from about 1 000 crashes a worker to the hard limit, but a leaked socket still holds kernel memory and a
  number for the life of the process.
- **D. Give the child a revocable handle instead of the stream.** The owner keeps the socket and the child gets a
  handle the runtime can revoke. Larger: every read and write goes through a table, and lib/std's `AsyncTcpStream`
  would grow a second kind.

## 4. Why it is sound

A wrong close needs a live holder of the number. The number is closed only if (1) its unit is dead, so no task of the
unit runs; (2) the owner guarantees the stream never left the unit, so no live task holds it; and (3) no close
through the runtime has touched the number since the closer was made, so it was not closed and given to another
socket. A descriptor closed by C code with `close` directly, bypassing the runtime, does not bump the epoch, so (3)
cannot see it; on Linux the inode comparison still does. That is the one gap, and it needs C code that closes a
number it does not own.

## 5. Consequences and tests

- A crashed connection costs memory only. CeeSafe.Web's servers, and httpserver's workers with them, are replaced on
  what crashes leak in bytes, not on a count kept under the descriptor limit.
- Tests (corpus, POSIX and Windows): a child given a stream traps; the owner shuts and closes it; the descriptor count
  is back to before; the number, reused by a new connection, serves it. A closer made, then an unrelated close in the
  same epoch bucket: `Ok(false)` and the number still open. `closeCrashed` on a crash of another unit, or before any
  crash: `InvalidInput`. The interpreter: `Ok(false)`.
- The probe behind §2.1's Linux check (Python on the Xeon): a socket and its `dup` report the same `(st_dev,
  st_ino)`, another socket a different inode; on macOS every socket reports `(0, 0)`.

## 6. What it costs to get wrong

An owner that calls `closeCrashed` on a stream that did leave the unit closes a live task's socket, and that task's
later close may then close a number another socket has. That is why the call is `unsafe` and its `Safety:` names the
guarantee, as `Ptr.toBorrow` names its own.

## 7. Questions for the owner

1. An `unsafe` method on `StreamCloser` stating the owner's guarantee, rather than a runtime ledger (§3 A)?
   Recommended: yes.
2. On a changed epoch, `Ok(false)` and the descriptor left open, rather than an error? Recommended: yes; the caller
   has nothing better to do than to leak it.
3. The Linux `fstat` comparison in addition to the epoch? Recommended: yes, at one system call a crash.
4. As a new ADR rather than ADR 0175's amendment 4? Recommended: a new ADR, since it changes what §2.4 decided, as
   ADR 0285 superseded ADR 0216.

## 8. Implementation plan (once accepted)

1. Runtime: the closer's hold records the number and its epoch (`ceesafe_host_handover_hold` with kind 1);
   `ceesafe_host_closer_close_crashed(held, unit)` checks the unit dead, the epoch, on Linux the inode, detaches the
   dead unit's waits on the number, and closes it through `ceesafe_fd_close`.
2. lib/std: `StreamCloser.closeCrashed`; `TaskCrash` gives the runtime its unit (`crash.task` is the unit's id).
3. The corpus tests of §5; the spec's §40.10; the guide's isolation page.
4. CeeSafe.Web: the Web ADR and the call in `acceptIsolated`; httpserver's bench run again (descriptors flat after
   1 000 crashes; recycling on bytes).

## 9. Implementation notes (2026-12-01)

Implemented as §2 decided, on POSIX, with these differences.

- **No index of units by id.** `TaskCrash` has a private field (lib/core `isolation.cee`), so no code outside lib/core
  can make one: holding one proves that some unit crashed. Which unit is the caller's `Safety:` (§2.1), so the check
  needs no lookup; §8 step 1's index was not needed here (ADR 0290 adds one, for its own use).
- **A live waiter refuses the close.** `ceesafe_async_fd_forget_dead` (`ceesafe_rt_async.c`) answers false, and
  nothing changes, if a task of a unit that is not dead waits on the number: stricter than §2.1, at no cost.
- **What the executor forgets.** The dead unit's tasks parked on the number are readied (and dropped when taken to
  run, as any task of a dead unit is); epoll's registration is deleted before the close, since the closer's
  duplicate would keep it alive under the old number; kqueue's changes for the number not yet sent are taken out of
  the queue; the slot's state is cleared. Then `ceesafe_fd_close`, which moves the epoch.
- **The epoch is read by the runtime** (`ceesafe_host_closer_epoch`), not by lib/std: `ceesafe_fd_epoch` exists only
  in POSIX builds, and lib/std is linked on Windows too.
- **Windows** (done 2026-12-01, after the release): the socket table (`ceesafe_rt_io.c`) keeps, for each id, how many
  times it was closed (`ceesafe_socket_closes`), the Windows form of the close epoch, exact to the id where POSIX's
  epoch shares a bucket among numbers 4 096 apart; `closeCrashed` closes the id only if that count has not moved,
  checked again under the table's lock (`ceesafe_socket_close_unmoved`). The executor keeps no slot there: a task of a
  live unit parked on the id refuses the close, and the dead unit's tasks parked on it are readied by the executor's
  own poll once the id is closed ("closed while it waited", `cee_poll_sockets`). Built with MSVC 19.5 for ARM64
  (Windows 11 on ARM, in a VM): `tools/isolated_check.py` 13 cases, 0 problems; the case `closed` (two hundred
  crashed connections closed, `Ok(false)` the second time, every peer seeing the end) runs there without a descriptor
  limit, which Windows does not have.
- **Tests:** `tools/isolated_check.py`, case `closed`: two hundred connections, each given to an isolated child that
  traps with a reader parked on the socket; the owner shuts and closes each; a second `closeCrashed` answers
  `Ok(false)`; every peer sees the end. It runs under a limit of 128 descriptors (64 cannot be used: a closer's hold
  is a duplicate at 64 or above, ADR 0173). With the `closeCrashed` calls taken out, the same program runs out of
  descriptors and fails, so the case tells the two apart.
- **Run** (2026-12-01): `isolated_check.py`, 18 cases, 0 problems, on macOS arm64 (kqueue) and on Linux 6.8 x86-64
  (epoll, the inode check), each also with the address and undefined-behaviour sanitizers; the corpus, 1 250 cases,
  0 failures (macOS).
- **Measured with CeeSafe.Web's call** (Web ADR 0025) in httpserver's bench on the Xeon, at the default limit of 1 024
  descriptors: one worker, 1 000 crashing connections, its descriptors 10 before and 10 after (1 010 before this
  ADR). Four workers at 1 000 crashes a second with httpserver's count-based recycling turned off: all 11 000
  crashing connections accepted (4 035 before, then the workers refused them), workers replaced only on leaked bytes
  (7 to 8 in 11 s), the healthy p99 1.58 to 1.68 ms and p99.9 2.3 to 5.3 ms (Bandit: 1.76 and 5.2; httpserver's
  default of a replacement every 100 crashes: 5.8 and 12.7).
- **The contract suite** (`tools/contract_tests.py`, macOS arm64, 2026-12-01, ADRs 0289 and 0290 together): 69 steps
  ok, the fixed point among them, and "release chain" failed because this machine's cached stage 0
  (`~/.cache/ceesafe/stage0/ceesafec`) is 0.78.1, not 0.95.10; that step builds the committed `HEAD`, not these
  changes. The working tree was then built with v0.95.10's `ceesafec-osx-arm64` (sha256 as `bootstrap/reference.md`
  gives it): no error, so the compiler's sources use only what the stage 0 accepts.

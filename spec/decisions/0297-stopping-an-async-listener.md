# ADR 0297 — Stopping an async listener: `AsyncTcpListener.stopAccepting()`

- Status: **Accepted**, 2026-12-02 (the owner: "I accept CeeSafe ADR 0297 and Web ADR 0028. Go ahead"); released in
  0.95.46. Asked for by
  CosmoStore (its ADR-0155 slice 1, gap G45; the owner: "Go ahead with the defaults"), for CeeSafe.Web's drain (Web
  ADR 0028). Amends ADR 0126 §2 ("Async listeners have no `shutdown`: cancellation is theirs").
- Scope: lib/std `async.cee` (`AsyncTcpListener.stopAccepting`, a flag in the listener), `host.cee`
  (`Handover.listener` refuses a stopped listener); the hosted runtime (`ceesafe_rt_io.c`: the placeholder and the
  close under the number; `ceesafe_rt_async.c`: the executor forgets the number, the run's other workers are told);
  `rt.h`; the interpreter (`Unsupported`); type-system.md §40.4, guide/builtins.md, `spec/api/std.md`; the corpus. No
  language change.

## 1. Context

- **A server that drains keeps its socket listening.** CeeSafe.Web's `ConnectionServer.run` shares its listener with
  its workers for the whole run. When a drain starts the workers stop calling `accept`, but the socket stays open
  until `run` returns, up to the grace (20 s in CosmoStore). The kernel goes on completing new clients' handshakes into
  the backlog, and nobody answers them: a client or a load balancer waits out its own timeout instead of being refused
  and trying another server at once (CosmoStore's G45; its `tools/stop_smoke.sh` passed only through `curl
  --max-time 2`).
- **lib/std has no way to close an async listener early.** `AsyncTcpListener` closes its socket in its drop, which
  needs the owner; the workers hold shared borrows until the last connection is served. Cancelling the accepting
  tasks (ADR 0126 §2's answer for async code) stops the accepts but not the listening.
- **The two platforms differ.** Linux's `shutdown(SHUT_RD)` on a listening socket ends the listen (new SYNs are reset,
  a waiting `accept` fails with `EINVAL`); macOS and the BSDs answer `ENOTCONN` and change nothing (ADR 0126 §1).
  Only a close refuses new connections on both.
- **A close under a shared borrow is the hard part.** Other tasks hold the listener and may be parked on its number in
  the executor's reactor (kqueue, epoll, io_uring, poll). Closing the number frees it: the next socket the process
  opens takes it, a parked task would then wait on, or accept from, that socket, and the listener's drop would close
  it a second time. ADR 0289's close epochs exist for the same hazard on streams.

## 2. Decision

### 2.1 The API

```ceesafe
listener.stopAccepting()   // AsyncTcpListener, borrow this: Result<void, IoError>
```

- The listening socket is closed now, through a shared borrow, so any of the tasks sharing the listener may call it.
  The kernel refuses new connections at once (`ConnectionRefused` for a client) and resets those it had completed but
  not handed over.
- A task waiting in `accept` wakes with `Err(AsyncError.Closed)`; every later `accept` is `Err(Closed)` at once. An
  `accept` that had already taken a connection returns it.
- A second `stopAccepting` is `Ok` and does nothing; the drop closes what is left, once.
- Only this process's hold on the socket closes: a copy another process holds (`Handover`, ADR 0173; a child's
  inherited descriptor) keeps listening, as a close always leaves it. `Handover.listener` of a stopped listener is
  `InvalidInput`. `localAddress` and `port` fail after the stop.
- `Unsupported` on Windows, CosmoOS and freestanding, and in the interpreter (§2.4); the listener is then unchanged.

### 2.2 The runtime: the number stays the listener's until its drop

`ceesafe_async_listener_stop(fd)`, POSIX:

1. **A placeholder.** The process keeps one descriptor for stopped listeners: the read end of a pipe whose write end is
   closed. kqueue, epoll and `poll` report it ready (its end), and `accept` on it fails (`ENOTSOCK`). It is made by
   the first listener the process binds or inherits (`Inherited.listener`) (`ceesafe_listener_placeholder`, best effort, again at the first stop if that
   failed), so a stop under a full descriptor table needs no new descriptor. One descriptor per process that listens.
2. **This executor forgets the number** while it still names the socket: io_uring's operations on it are cancelled
   (`IORING_ASYNC_CANCEL_FD | IORING_ASYNC_CANCEL_ALL`, Linux 5.19; an accept in flight holds the socket open
   otherwise), epoll's registration is deleted, kqueue's unsent changes for it are dropped, the slot's state is
   cleared, and the tasks parked on it are readied.
3. **The socket closes under the number:** `dup2(placeholder, fd)` (`dup3` with `O_CLOEXEC` on Linux), which replaces
   the socket atomically; the close epoch moves first (c-backend.md §6), so an edge-triggered reactor registers the
   number again if anything waits on it.
4. **The run's other workers are told** (`Async.runWorkers`, ADR 0038): `stop_epoch` moves and each worker is poked.
   Their reactors forgot the socket silently when it closed, so at their next wait they ready every task waiting to
   read; a task that waited on the stopped number sees the stop, any other tries again and waits again. Stops are
   rare (a drain), so the walk is not narrowed to the number.

lib/std sets the listener's `stopped` flag before the call (taken back if it fails), so a task the stop wakes on
another thread sees it. `accept` checks the flag before it begins; once it has begun an operation it steps it to its
end, since io_uring's may still be in flight, and turns its failure into `Closed` when the flag is set.

The drop closes the number, which is the placeholder's copy by then: one close, of the listener's own number. No
change to the streams' closers or to ADR 0289's epochs, which the stop uses as any close does.

### 2.3 Not covered

- **A stop from outside the waiter's run** is not seen by the waiter: from a plain thread, from an `Async.blocking`
  call (its pool thread has no executor of the run: `cee_exec.run` is NULL there), or from another thread's
  `Async.run` sharing the listener through an `Arc`. The waiter's reactor forgot the socket, and nothing tells it, so
  its `accept` may wait for ever. Within one run, every worker is told. A process-wide epoch was weighed and not
  taken: an executor of a run with one worker does not watch its wake pipe (it opens none), so it could not be poked
  without giving every `Async.run` a pipe and a registry of executors. The documentation says to stop from a task of
  the run, as CeeSafe.Web's drain does.
- **io_uring on another worker** (`CEESAFE_REACTOR_URING=1` with `Async.runWorkers`), and io_uring before Linux 5.19
  or with headers without `IORING_ASYNC_CANCEL_FD`: an accept in flight in a ring the stopping thread cannot cancel
  holds the socket, which keeps listening, and its task waits until a connection completes it; that `accept` then
  returns the connection, after the stop. The same when the caller's own submission queue is full. Only the caller's own
  ring is cancelled; another worker's would need the old socket kept (a `dup`) until every worker had cancelled by it.
  Measured: four accepts on four workers, one stop, hang under io_uring (§5). io_uring is opt-in.
- **Windows**: the socket ids of its table are reused like numbers, and an `AcceptEx` in flight holds the socket; the
  same design there (a placeholder `SOCKET` in the table, `closesocket` of the old one) is left until it can be run.
- `AsyncVsockListener` has no stop yet; the same call would serve it.

### 2.4 The interpreter

Answers `Unsupported`: the compiler is built by a released stage 0, whose runtime has no such call (as ADR 0287 §2).
A stage 0 that has it can implement the call through `AsyncSockets` later.

## 3. Options weighed

- **`shutdown(SHUT_RD)` on Linux, a close elsewhere:** Linux's shutdown wakes every reactor through the kernel, but it
  ends the socket for every process that holds it, so a successor handed the listener (ADR 0173) would stop listening
  too; and macOS still needs the close. One behaviour, the close's, on both.
- **Close the number and keep it in an atomic field:** a task on another thread may have read the number before the
  close and use it after; the number may by then be another socket's. The placeholder keeps the number unreusable
  without a lock on every accept.
- **A `closer()` returning a `ListenerCloser`,** as streams have (ADR 0175 §2.7): a second hold is for an owner that
  gives the listener away; here every user shares one listener through borrows, so a method on it is enough, and a
  second hold (a `dup`) would keep the socket listening after the stop.
- **Cancel the accepting tasks only** (ADR 0126 §2): what Web did; the socket stays listening.

## 4. Consequences

- A drain refuses new clients at once; a load balancer retries elsewhere instead of timing out.
- Every process that binds an async listener holds one more descriptor (the placeholder).
- Each executor wait of a multi-worker run reads one more atomic (`stop_epoch`).
- Tests: corpus `run-pass/async-tcp-listener-stop.cee`: a stop; `accept` after it `Closed` at once; a second stop
  `Ok`; a connect after it refused within a second; a connection accepted before it still served; a waiting `accept`
  woken with `Closed`; the listener's drop closing only its own number (a listener bound after the stop, which would
  have reused a freed number, still serves after the first one's drop). The interpreter takes its `Unsupported`
  branch and reports the same lines.
- Corpus `run-pass/async-tcp-listener-stop-workers.cee`: under `Async.runWorkers(4, …)`, ten rounds of eight
  `spawnSend` accepts and a `spawnSend` stop; all 80 end `Closed`. Mutation-checked (macOS, five runs each): with the
  `stop_epoch` bump removed, or `cee_listener_readers_ready` readying nobody, every run hung (one round alone passed
  two runs of three with the second mutant, as all its accepts can land on the stopping worker: hence ten rounds).
  Under `CEESAFE_REACTOR_URING=1` it reports its lines without running (§2.3).

## 5. Runs (2026-12-02)

- **macOS 27 arm64** (kqueue), `out/ceesafec` built from this tree by 0.95.43, fixed point at the second build: the
  new test natively, `CEESAFE_REACTOR_POLL=1`, and `--interp`; the corpus, every family, 1,257 files, 0 failures (the
  5 freestanding partial, as always); `run-pass` filtered `async` with `--check-leaks` (63) and `--interp` (63), `tcp`
  with `--check-leaks` (11). A probe: a waiting accept woke in 0 ms after the stop; 100 connects after it, all
  refused, the slowest 1 ms.
- **Linux 6.8 x86-64** (Xeon D, gcc 13), a stage 1 built by the 0.95.43 release from this tree: the new test with
  epoll edge-triggered (the default), `CEESAFE_REACTOR_ONESHOT=1`, `CEESAFE_REACTOR_POLL=1` and
  `CEESAFE_REACTOR_URING=1`; the probe: woke in 0 ms, 100 connects refused, the slowest 3 ms (epoll) and 1 ms
  (io_uring).
- CeeSafe.Web's `web_transport` tests with this compiler (Web ADR 0028), natively and interpreted.
- **Across workers** (a probe, not in the corpus, since a body runs on the calling thread when no worker can be had
  and in the interpreter): `Async.runWorkers(4, …)`, four `spawnSend` accepts and a `spawnSend` stop; all four woke
  `Closed`, five runs on macOS, three each on Linux with epoll edge-triggered, one-shot and poll. Under io_uring all
  three hung (§2.3).
- **After the review** (same day): the caveats of §2.3 in the API's documentation; the placeholder made by an
  inherited listener too, and with `pipe2(O_CLOEXEC)` on Linux; the workers' test above. Rerun: the corpus, every
  family, 1,258 files, 0 failures (macOS); both listener tests natively with `--check-leaks` and `--interp`; on Linux
  both under epoll edge, one-shot, poll and io_uring; the fixed point; spec, MCP and guide checks.
- Not run: Windows, FreeBSD, the contract suite.

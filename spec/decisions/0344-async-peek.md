# ADR 0344 — A peek that waits: `AsyncTcpStream.peek`

- Status: **Accepted**, 2026-12-12: the owner asked for it through nats-ceesafe's session ("You write the ADR, fix
  it, and cut a release"). Raised by nats-ceesafe step 31 (commit 695fb40, `nats_core/src/server.cee`,
  `firstBytesWithin`).
- Scope: lib/std `async.cee` (`AsyncTcpStream.peek`), the hosted runtime (`ceesafe_rt_async.c`'s
  `ceesafe_async_op_peek`, `rt.h`), the interpreter, type-system.md §26, guide/builtins.md, the corpus. Builds on
  ADR 0287 (`peekNow`) and ADR 0035 (an operation's record).

## 1. Context

- **`peekNow` cannot wait.** ADR 0287's `AsyncTcpStream.peekNow` copies what has arrived without taking it, and
  answers `null` when nothing has; nothing awaitable waits for the first byte without consuming it. A program that must
  wait polls: `peekNow`, `Timer.sleep(2)`, again, until its deadline.
- **What it costs nats-ceesafe:** nats-server's `tls { handshake_first: "auto" }` (or a duration) waits up to a
  fallback delay, 50 ms by default, for the client's first bytes. Bytes: the client is starting TLS, so the server
  shakes hands first. Nothing: the server sends its plain INFO and shakes hands afterwards. The bytes must stay in the
  socket, because ceetls's `TlsStream.acceptWithinReporting(stream, …)` takes the `AsyncTcpStream` by value and reads
  the ClientHello itself (Go reads them and replays them through a wrapping conn). Today that is up to about 25
  wakeups per connection, and a reply up to 2 ms late.
- **What systems offer:** a readiness wait followed by `recv(MSG_PEEK)` (epoll, kqueue, poll); on Windows' completion
  ports, a zero-byte overlapped `WSARecv`, which completes when data or the peer's end arrives and takes nothing (libuv
  and .NET wait for a socket's readability so).

## 2. Decision

- **lib/std `async fn AsyncTcpStream.peek(borrow this, into: SliceMut<u8>) -> Result<usize, AsyncError>`**:
  - `Ok(n)`, `n > 0`: `n` bytes copied into `into`, still there for the next `read` (or `peek`, or `peekNow`);
  - `Ok(0)`: the peer has ended its writing (a close or a half-close), as `read`'s 0;
  - the task parks until one of those: `peekNow` that waits;
  - an empty `into` is `Err(Io(InvalidInput))` (as `peekNow`'s: 0 would be the end); any other failure is the
    system's, as `Io(e)`; where `peekNow` is `Unsupported` (CosmoOS, the interpreter), so is `peek`.
- **Cancellation takes nothing.** Within `Async.timeout`, `Async.race` or a cancelled scope, the peek leaves as `read`
  does (`AsyncOp.check`, type-system.md §40.7), and as it never takes a byte, a wait cut short leaves the stream as it
  was: the bytes that come later are there for the next `peek` or `read`, and the borrow ends with the call, so the
  stream can then be moved, to a TLS accept for one. `borrow this`, as `read` and `peekNow`.
- **The runtime's step, `ceesafe_async_op_peek(op, fd, buffer, length)`** (an `AsyncOp` record, ADR 0035):
  - POSIX (kqueue, epoll edge-triggered, poll, and Linux with io_uring, whose reactor waits for descriptors too): each
    step is `ceesafe_async_peek` (ADR 0287's `recv(MSG_PEEK | MSG_DONTWAIT)`); when it would block, the task waits for
    `POLLIN` and parks. The wait follows an attempt that would have blocked, so an edge-triggered reactor reports the
    next arrival (c-backend.md §6); a peek never takes data, so it never marks the descriptor blocked
    (`cee_read_taken`), and a later `read` still tries the socket.
  - Windows, the socket on the thread's completion port: the peek first; when it would block, a zero-byte overlapped
    `WSARecv` (the record in flight, as a read's), then the peek again on its completion. A cancelled task waits,
    uncancellable, for the completion, as a read does; a completion that finds nothing after the cancellation is
    `ECANCELED`, and lib/std gives the task's own reason. A socket on another thread's port waits by readiness
    (`WSAPoll`), as `read` there does.
  - CosmoOS: `ceesafe_async_peek`'s `EOPNOTSUPP`, so `Io(Unsupported)`.
- **The interpreter answers `Unsupported`,** as for `peekNow`: its build (stage 0) has no such socket function.
- **TLS is out of scope,** as in ADR 0287.

## 3. Options weighed

- **`AsyncFd.readable(fd)` on the stream's descriptor:** POSIX only (Windows' executor answers `Unsupported`), it
  exposes the descriptor, and it says "readable" for data and the end alike; the caller still needs a peek.
- **A `readable()` wait on `AsyncTcpStream`, without the bytes:** the same wait, but every caller follows it with
  `peekNow`, and on a spurious wake loops itself. `peek` is that loop, done once, with the bytes and the end told apart.
- **`peek` in place of `peekNow`'s polling with a shorter sleep:** fewer wakeups, never none, and a deadline that
  overshoots by the sleep.
- **Read the first bytes and replay them:** what Go does; it needs a wrapping stream type for every consumer of an
  `AsyncTcpStream` (ceetls takes the stream itself).

## 4. Consequences

- nats-ceesafe's `handshake_first` wait becomes `Async.timeout(delay, …, async () => await tcp.peek(mut b[..]))`:
  one wait, no polling, and the stream handed whole to the TLS accept afterwards.
- Tests: corpus `run-pass/async-tcp-peek-wait.cee`: nothing within a deadline (`TimedOut`); bytes written 30 ms after
  the wait began end it, and are then read; a wait cut short, then bytes: the next peek sees them; bytes already there
  under `Async.timeout(0, …)`: at once; the stream peeked and then moved to a function that reads it; the peer's
  half-close without bytes as 0; an empty buffer refused. In the interpreter through its `Unsupported` branch. The
  same work as an `@test` under `ceesafec test --sweep alloc` and `--sweep cancel`; a 1 s wait with nothing arriving
  uses no CPU.

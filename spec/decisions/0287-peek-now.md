# ADR 0287 — A non-blocking peek on a TCP stream

- Status: **Accepted** by the owner, 2026-12-01 (in cee-proxy's session: "Add it to CeeSafe"), released in ceesafec
  0.95.39 (the number agreed with the sessions that release CeeSafe). Raised by cee-proxy's CEESAFE_FINDINGS F32.
- Scope: lib/std `async.cee` (`AsyncTcpStream.peekNow`, `AsyncSockets.peek`), the hosted runtime (`ceesafe_rt_io.c`,
  `rt.h`), the interpreter, type-system.md §26 (the typed-address paragraph's stream calls), guide/builtins.md, the
  corpus.

## 1. Context

- **A program can ask a socket nothing without waiting.** `AsyncTcpStream.read` parks the task until data or the end
  of the stream arrives; nothing answers "has anything arrived, or has the peer closed?" at once.
- **What it cost cee-proxy:** a reverse proxy keeps idle upstream connections in a pool. An upstream may close one at
  its own keep-alive timeout while it sits there (hanan's mail server closes after 30 s, the pool keeps 60 s), and a
  request with a body cannot be retried once its body is read, so it must find such a connection before using it.
  cee-proxy 0.1.5 races a 1-byte `read` against a zero-length `Async.timeout`: a timer made and a read cancelled on
  every reused request with a body, for what the system answers in one call.
- **What servers do:** `recv(fd, buf, n, MSG_PEEK | MSG_DONTWAIT)` (Linux, macOS, the BSDs): the bytes copied, not
  taken; 0 at the peer's end; `EAGAIN` when nothing is there. .NET's SocketsHttpHandler checks a pooled connection
  so; Go's net/http does the equivalent through its background read.

## 2. Decision

- **lib/std `AsyncTcpStream.peekNow(into: SliceMut<u8>) -> Result<usize?, IoError>`**, not async:
  - `Some(n)`: `n` bytes copied into `into`, still there for the next `read`;
  - `Some(0)`: the peer has ended its writing (a close or a half-close);
  - `null`: nothing has arrived;
  - an empty `into` is `InvalidInput` (a peek of 0 bytes could not tell the end from nothing); any other failure is
    the system's.
- **`AsyncSockets.peek(fd, buffer) -> i64`** beside `AsyncSockets.read`: the count, `wouldBlock()`, or a negated errno.
- **The runtime's `ceesafe_async_peek`:** POSIX `recv` with `MSG_PEEK | MSG_DONTWAIT`, so it never waits whatever the
  descriptor's mode, retried on `EINTR`; Windows `recv` with `MSG_PEEK` on the stream's socket, which is non-blocking
  (`FIONBIO`), `WSAEWOULDBLOCK` being "nothing yet".
- **The interpreter answers `Unsupported`:** the compiler is built by a released stage 0, whose library has no such
  socket function, so the interpreter cannot call it.
- **TLS is out of scope:** a peek through a TLS session needs OpenSSL's `SSL_peek` and its buffered records, a
  different contract.

## 3. Options weighed

- **`tryRead` that takes the bytes:** a pool's check must not consume a reply that arrived early; a peek serves both.
- **A readiness query (`poll` with a zero timeout):** says "readable" for data and for the end alike; the caller
  still needs a read to tell them apart.
- **Leave it to `Async.timeout(0, read)`:** what cee-proxy does now; a timer, a cancellation and an extra wake each
  time, and a cancelled read on edge-triggered epoll marks the descriptor ready (F28's family of costs).

## 4. Consequences

- A pool checks a connection in one system call, with no timer and no wait.
- Tests: corpus `run-pass/async-tcp-peek.cee` (nothing yet; bytes seen and still read; nothing after the read; the
  peer's half-close as 0; an empty buffer refused). Run natively on macOS arm64, on Linux (gcc 14, Docker, kernel 7.0)
  and on Windows 11 (MSVC 19.5), each through the real peek; in the interpreter through its `Unsupported` branch.

# ADR 0347 — Unix datagram sockets and the host name

- Status: **Accepted** by the owner, 2026-12-13 ("Yes, I accept ADR 0347 as written"). Raised by nats-ceesafe (the "Continue to still missing" session), for syslog:
  `nats_core/src/logging.cee` refuses `syslog: true` / `-s` and `remote_syslog` / `-r` ("'syslog' is not supported
  yet"), as nats-server logs through Go's log/syslog, which needs both of these, and the project's rules forbid working
  around a gap with `unsafe` or C.
- Scope: lib/std (`lib/std/async.cee`: `AsyncUnixDatagram`, `UnixReceived`; `lib/std/host.cee`:
  `Environment.hostName`), the hosted runtime (`ceesafe_rt_io.c`, `ceesafe_rt_async.c`, `rt.h`), the interpreter's
  answers (`src/interpreter/io.cee`), type-system.md §26.9 and the Unix domain sockets of §40.4, the corpus. Follows ADR
  0298 (Unix stream sockets) and ADR 0169 (`Process.executable`).

## 1. Context

1. **Local syslog is a datagram socket.** Go's unixSyslog dials `unixgram`, then `unix`, at `/dev/log`,
   `/var/run/syslog` and `/var/run/log` in turn, and sends `<PRI>Jan _2 15:04:05 tag[pid]: msg\n` per message. Those
   sockets are `SOCK_DGRAM` on Linux (systemd-journald, rsyslog) and on macOS (syslogd). lib/std has
   `AsyncUnixStream` (ADR 0298), which cannot reach them: connecting a stream socket there is `EPROTOTYPE` (measured
   2026-12-13: 91 on Linux, rq's `/dev/log`; 41 on macOS, `/var/run/syslog`; a datagram connect succeeds on both).
2. **Remote syslog names the host.** Over UDP or TCP a line is `<PRI>2026-12-13T12:00:00+03:00 <hostname>
   tag[pid]: msg\n`, the name from Go's `os.Hostname` (uname(2)'s nodename). lib/std has no host name.
3. Measured too (2026-12-13), what connecting to a regular file gives: `ECONNREFUSED` on Linux, `ENOTSOCK` on macOS,
   for stream and datagram sockets alike. A socket file with nothing bound to it (left by a program that crashed) is
   `ECONNREFUSED` on both.

## 2. Decision

1. **`AsyncUnixDatagram`** (lib/std, beside `AsyncUnixStream` and `AsyncUdpSocket`), `@noncopy`, owning its
   descriptor:
   - `AsyncUnixDatagram.unbound()`, `bind(path)` and `connect(path)`: `Result<AsyncUnixDatagram, IoError>`, not
     async, as `AsyncUdpSocket.bind` (a datagram connect does not wait). `connect` makes an unbound socket connected
     to the path. `path()` is the bound path, or `null`.
   - `await s.send(bytes)` to the connected socket and `await s.sendTo(bytes, path)`: one datagram, whole or not at
     all (`EMSGSIZE` is `InvalidInput`, as for UDP); the task parks while the receiver's queue is full. An empty slice
     sends an empty datagram. `send` is the runtime's existing send step (every backend: readiness, io_uring, and the
     rest); `sendTo` and `recv` are new readiness steps, as ADR 0344's peek.
   - `await s.recv(buffer)`: a `UnixReceived { length, truncated }`, one datagram, the rest of a longer one gone
     (`recvmsg`'s `MSG_TRUNC`). No sender's path: syslog has no use for it, and an unbound sender has none. It can be
     added as `recvFrom` later.
   - Errors as `AsyncUnixStream`'s: `NotFound` with no file, `ConnectionRefused` with nothing bound to a socket file,
     `InvalidInput` for a path the system cannot take, and a stream socket's file the platform's wrong-type error,
     `IoError.Other(EPROTOTYPE)`, which keeps the number, so a caller falls back as Go does. No new `IoError`
     variant: one would break every exhaustive `match` on it, and `Other` already carries the number.
   - The drop closes the socket and removes the file of a socket made by `bind`, as `AsyncUnixListener`'s does.
   - macOS, Linux and the BSDs; on Windows (no `AF_UNIX` datagrams), CosmoOS and in the interpreter every call is
     `IoError.Unsupported`, as for ADR 0298's sockets.
2. **`Environment.hostName()`**: `Result<String, IoError>`, the machine's host name when called: uname(2)'s nodename
   on macOS, Linux and the BSDs (always terminated, unlike `gethostname`'s buffer when a name is cut), the DNS host
   name on Windows (`GetComputerNameExW(ComputerNameDnsHostname)`), as Go's `os.Hostname`. A name that is not UTF-8 is
   `InvalidInput`; CosmoOS and the interpreter `Unsupported`. On `Environment`, beside the variables, as .NET's
   `Environment.MachineName`: it is about the machine, not this process (`Process.id`, `Process.executable`).

## 3. Consequences and tests

- type-system.md §26.9 (`hostName`) and the Unix domain sockets of §40.4 (datagram sockets); the API page.
- Corpus `run-pass/adr0347-unix-datagram.cee`: a bound socket and its file, a second bind refused (`AddressInUse`),
  a connected socket's datagram and an unbound one's `sendTo`, an empty datagram, a long one truncated and the next
  whole, `NotFound`, `ConnectionRefused` for a stale socket file (made by renaming a bound socket's file), a stream
  socket's file `Other`, and the file removed by the drop. `run-pass/adr0347-host-name.cee`: the name not empty, the
  same twice, and what `uname -n` prints. Both report a native run's lines where the calls are `Unsupported`.
- Run 2026-12-13: macOS arm64 natively with `--check-leaks` and interpreted; Linux x86-64 (rq) under epoll, one-shot,
  poll and io_uring with `--check-leaks`, and interpreted. Both fail with 0.95.86. On rq a datagram sent to `/dev/log`
  through `AsyncUnixDatagram.connect` reached the journal (`journalctl -t`), with `Environment.hostName()` the same as
  `uname -n`; on macOS a send to `/var/run/syslog` succeeded.
- nats-ceesafe can build syslog on these: `AsyncUnixDatagram.connect` at each of Go's paths, `AsyncUnixStream` where
  that is `Other(EPROTOTYPE)`, and `Environment.hostName()` for the remote form.

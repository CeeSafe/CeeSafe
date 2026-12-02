# ADR 0298 — Unix domain sockets for tasks

- Status: **Accepted** by the owner, 2026-12-02 ("I accept ADR 0298 as written"), its three questions as proposed;
  implemented for macOS, Linux and the BSDs, with Windows a later step (§7). Raised by CeeVM
  (`~/dev/CeeSafeApps/CeeVM`), a virtual machine manager written in CeeSafe: each VM runs in its own engine process,
  and the manager app and its command line tool (`ceevm ctl`) control a running engine (status, stop, pause, a
  screenshot for the VM list's thumbnail, keys) through a socket in the VM's own folder. A Unix domain socket is the
  system's channel for that: local only, named by a path, guarded by the file system's permissions, and it tells the
  server who connected.
- Scope: lib/std `async.cee` (`AsyncUnixListener`, `AsyncUnixStream`); the hosted runtime (`ceesafe_rt_io.c`: open,
  bind, connect, the peer's credentials); `rt.h`; the interpreter (`Unsupported`); type-system.md §40.4,
  `spec/api/std.md`; the corpus. No language change.
- Released: ceesafec 0.95.47, 2026-12-02.

## 1. Context

- **What the systems offer.** `AF_UNIX` stream sockets: a listener bound to a path in the file system (at most 103
  bytes on macOS and the BSDs, 107 on Linux and Windows, plus the terminating zero), and clients that connect to that
  path. Connecting needs write permission on the socket file, so a socket in a folder only its owner can enter is
  private to that user. The server can ask the system who the client is: `getpeereid` (macOS, the BSDs),
  `SO_PEERCRED` (Linux). Windows has had `AF_UNIX` stream sockets since Windows 10 1803 (`afunix.h`), with no peer
  credentials.
- **The path outlives the socket.** Closing a listener leaves its file; a second `bind` to the path fails with
  `EADDRINUSE` until it is removed. Servers remove a stale file before binding, after checking that nothing answers
  on it.
- **What CeeSafe has.** Stream sockets for tasks are TCP (`AsyncTcpListener`, `AsyncTcpStream`) and, since ADR 0292,
  vsock (`AsyncVsockListener`, `AsyncVsockStream`). The runtime's accept, read, write, shutdown, close and connection
  check take a descriptor and never look at its family (ADR 0292 §1); only opening a socket and naming its ends know the
  family. ADR 0291 makes `AF_UNIX` socket pairs internally (passing a socket to a running process) but names no path.
- **What a program does today.** TCP on the loopback with a secret token in a file: any local user can connect to
  the port, the token is one more secret to keep, and a stale port is not tied to the VM's folder. Or `unsafe` C,
  which AGENTS.md rules out where a safe design exists.

## 2. Decision

### 2.1 The library (lib/std/async.cee, beside the vsock types)

```ceesafe
let listener = AsyncUnixListener.bind("/Users/me/vm/control.sock")?;
let peer = listener.accept().await?;                        // an AsyncUnixStream
let user = peer.peerUserId()?;                              // who connected (not on Windows)
let stream = AsyncUnixStream.connect("/Users/me/vm/control.sock").await?;
stream.write(b"status\n").await?;
```

- **`AsyncUnixListener`** (`@noncopy`): `bind(path: StringView)` binds and listens (the system's maximum backlog);
  `bindWith(path, backlog)`; `path()` is the path it was bound to; `accept()` parks the task until a client connects
  and gives an `AsyncUnixStream`. **The drop closes the socket and removes its file**, so a listener that ends
  normally leaves no stale path; one that crashed does, and `bind` then fails with `AddressInUse` (the program decides
  whether the old file is stale: a `connect` that fails with `ConnectionRefused` says nothing listens).
- **`AsyncUnixStream`** (`@noncopy`; the drop closes it): `connect(path)` parks the task until connected; `read`,
  `write`, `shutdownRead`, `shutdownWrite`, as TCP's and vsock's; `peerUserId() -> Result<u32, IoError>`, the
  effective user id of the process at the other end when it connected (`getpeereid`, `SO_PEERCRED`), `Unsupported` on
  Windows.
- **Paths** are UTF-8 file system paths, relative ones taken from the current directory as `File` takes them. A path
  longer than the system's limit, or holding a zero byte, is `IoError.InvalidInput`; an empty one too. Linux's
  abstract names (a leading zero byte) are not offered: they have no permissions, and other systems lack them.
- **Permissions** are the file system's: the socket file gets the process's umask. The ADR adds no mode argument; a
  program that wants the socket private puts it in a folder only its user can enter (CeeVM's VM folders are 0700).
- **Errors** are `IoError`s, as for TCP. Where the system has no `AF_UNIX` (CosmoOS, the interpreter, a Windows
  older than 1803) every operation is `IoError.Unsupported`.
- **Stopping** a listener early (ADR 0297's `stopAccepting`, if accepted) applies unchanged: the close is the same
  call on the descriptor; the Unix listener's version also removes the file.

### 2.2 The runtime (a small C adapter, AGENTS.md)

- `ceesafe_async_unix_listen(path, length, backlog)`: a non-blocking, close-on-exec `AF_UNIX` stream socket, bound and
  listening; the descriptor or a negated code.
- `ceesafe_async_unix_connect(path, length)` and `ceesafe_async_op_unix_connect(op, path, length)`: as vsock's
  (ADR 0292 §2.2), the readiness path with its own first step. The path is copied into the `sockaddr_un` during the
  call.
- `ceesafe_async_unix_peer_user(fd, user)`: `getpeereid` or `SO_PEERCRED`; `EAFNOSUPPORT` on Windows.
- `ceesafe_async_unix_unlink(path, length)`: removes the file, for the listener's drop; a missing file is not an error.
- Accept, read, write, shutdown and close are TCP's own calls on the descriptor. On Windows the socket is a `SOCKET`
  like TCP's, on the same IOCP and poll paths.

### 2.3 The interpreter

`ceesafec run --interp` models no Unix sockets: every call answers `Unsupported` (§40.8).

## 3. Options weighed

- **A `Unix(String)` variant of `SocketAddress`**: rejected for vsock's reasons (ADR 0292 §3): every exhaustive match
  breaks, and TCP's options would fail at run time.
- **A family-generic `AsyncSocketStream`** for TCP, vsock and Unix: ADR 0292 left it for a third family. It would
  change the types programs already use; three small types sharing the runtime's family-free calls cost less now, and
  a generic stream can still come later over the same calls.
- **Leaving the file on drop**: the system's default, but then every program writes the same cleanup, and a normal
  exit leaves a path that blocks the next `bind`. Removing it in the drop is what servers do; a crash still leaves it,
  which `AddressInUse` reports.
- **Datagram and seqpacket sockets, and passing descriptors (`SCM_RIGHTS`)**: no program needs them yet (ADR 0291 has
  its own handover); not added.
- **Blocking (non-async) types**: CeeSafe's sockets are task sockets; a program without an executor uses
  `Async.run` for one call, as for TCP.

## 4. Why it is sound

The types own their descriptors as TCP's and vsock's do (`@noncopy`, closed by the drop); the runtime reads the path
and the buffers only during a call; the C adapter writes one `u32` through a pointer the library gives it (the peer's
user id), to a local of its own. Removing the file in the drop touches only the path the listener bound. No new
`unsafe` contract reaches programs.

## 5. Consequences and tests

- **New API:** `AsyncUnixListener`, `AsyncUnixStream`; type-system.md §40.4 lists them; `spec/api/std.md`
  regenerated.
- **Corpus `run-pass/adr0298-unix-sockets.cee`**: binds a listener in a fresh temporary folder, connects, sends bytes
  both ways, checks the peer's user id against the process's own (or `Unsupported` on Windows), drops the listener and
  checks the file is gone, checks `AddressInUse` for a second bind while the first is open, `ConnectionRefused` for a
  path with no listener, and `InvalidInput` for a path over the limit. In the interpreter, every call is
  `Unsupported`, and the test prints the same lines either way.
- **CeeVM** is the first user: each engine listens on `control.sock` in its VM's folder, and the manager and
  `ceevm ctl` connect to it.

## 6. Questions for the owner (answered as proposed)

1. Remove the socket file in the listener's drop (proposed), or leave it as the system does?
2. Offer `peerUserId` (proposed: yes, `Unsupported` on Windows)?
3. Windows too (proposed: yes, Windows 10 1803 and later), or POSIX only for now?

## 7. Implementation and evidence

Built with `ceesafec build` twice (the compiler, then the compiler it built), after `tools/gen_runtime.py`,
`tools/gen_library.py`, `ceesafec doc lib/std` and `tools/gen_docs.py`.

- **POSIX** (`ceesafe_rt_io.c`): `socket(AF_UNIX, SOCK_STREAM)`, then `O_NONBLOCK` and `FD_CLOEXEC` through `fcntl`
  (macOS has no `SOCK_NONBLOCK`), and `SO_NOSIGPIPE` where the system has it; `sun_len` set on macOS and the BSDs.
  A `listen` that fails after `bind` removes the file `bind` made. The peer's user is `SO_PEERCRED` on Linux and
  `getpeereid` elsewhere. The connect step (`ceesafe_rt_async.c`) is vsock's: readiness only, a cancel closing the
  half-made socket.
- **Windows is not yet done**, although §6.3 accepted it: the runtime's IOCP accept (`AcceptEx`) makes the new socket
  with the listener's family, read through a `sockaddr_in6`-sized `getsockname`, and an `AF_UNIX` listener fits
  neither; Windows' `AF_UNIX` also has no `AcceptEx` or `ConnectEx`. It needs a readiness-only path for those
  sockets and a run on Windows, which this change could not have; until then every call is `Unsupported` there, as on
  CosmoOS. A later change does it under this ADR.
- `tests/reference/tests/corpus/run-pass/adr0298-unix-sockets.cee` passes natively on macOS (M1, macOS 27), in the
  interpreter (every call `Unsupported`, the same lines), and on Linux: its C, built with `zig cc -target
  aarch64-linux-musl -static`, run in an Alpine guest of CeeVM (kernel 6.18) prints the eight expected lines. The
  window runtime and the I/O and async runtimes compile for x86_64 and aarch64 Linux and x86_64 Windows with `zig cc
  -Wall -Wextra` and no new warnings.

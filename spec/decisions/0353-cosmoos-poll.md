# ADR 0353 — Async sockets on CosmoOS: the executor waits on readiness through `SYS_poll`

- Status: **Accepted** by the owner, 2026-12-14 ("Yes, I accept ADR 0353"), both questions of §5 as proposed.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), CosmoOS roadmap 2.0 VM5. A Windows 11 guest of `cosmoengine` (CeeVM's
  x86 VMM, a hosted CeeSafe program on CosmoOS) has no network. CeeVM gives its macOS guests one through a user-mode
  NAT: one `Async.run` executor that holds an `AsyncTcpStream` or `AsyncUdpSocket` for each of the guest's
  connections. On CosmoOS that NAT cannot run, because opening an async socket there fails with `ENOSYS` (§1).
- Depends on CosmoOS `SYS_poll` (number 120, `struct cosmo_pollfd`). CosmoOS PR #583 added it, merged as `e6501599`
  on 2026-12-14. It is `io_poll` as a system call, and the boot test checks it from user space.
- Scope:
  - `runtime/hosted/ceesafe_rt_async.c`, the CosmoOS branches:
    - the executor's wait (`cee_wait_cosmoos`);
    - its wake (`cee_poke`);
    - `CEE_NO_REACTOR`;
    - `ceesafe_async_fd_waits`;
  - `runtime/hosted/ceesafe_rt_io.c`: the CosmoOS branch of `cee_nonblocking`. Regenerate `src/library/runtime.cee`
    with `tools/gen_runtime.py`.
  - `spec/profiles.md` §2.2, the CosmoOS user profile's async paragraph, and ADR 0040's note that it is superseded in
    part.
  - `integrations/cosmoos/`: the async-socket programs that `c1.py --corpus` skips today run in the guest.
  - `src/library/documents.cee`, which embeds this ADR. Regenerate it with `tools/gen_docs.py`.
  - No change to the language, checker, emitter or library API. Programs on other hosts are unchanged.
- Release: 0.95.92.

## 1. Context

ADR 0040 made `Async.run` work in CosmoOS userland, which then had no `poll` and no way to make a descriptor
non-blocking. Two rules followed from that:

- **No reactor.** A task parked on a descriptor counts as ready at once. With no task ready, the executor waits on its
  own `cosmo_cond_t` until the earliest deadline or another thread's wake.
- **No async sockets.** `cee_nonblocking` answers `ENOSYS` on CosmoOS. So `AsyncTcpListener.bind`, `accept`,
  `AsyncTcpStream.connect` and `AsyncUdpSocket.bind` fail, and the library reports `AsyncError.Io`.

With the second rule lifted alone, the first would block: a ready-at-once read of a quiet socket blocks the
executor's only thread, so every other connection stops.

CosmoOS has since gained what ADR 0040 lacked:

- **`SYS_setnonblock`** (59, `(int h, int on)`). Sockets honour it: `accept` and `recv` return `-EAGAIN` and
  `connect` returns `-EINPROGRESS` (`kernel-services/network/socket.cee`). Pipes honour it too.
- **`SYS_poll`** (120). It takes `struct cosmo_pollfd { int32_t handle; uint16_t events, revents; }`, at most 1024
  entries, and a timeout in nanoseconds (`~0` means none).
  - A negative handle is skipped.
  - An unknown handle reads `COSMO_IO_ERROR` (8), and the call then does not sleep.
  - Readable is 1 and writable is 2, as `COSMO_IO_READABLE` and `COSMO_IO_WRITABLE`.
  - Sockets and pipes report readiness and wake a sleeping poll (their `kobject_io_type` has `ready` and `poll_wq`).
- **`getsockopt(SO_ERROR)`**, which the runtime reads when a non-blocking connect finishes.

A CosmoOS libc descriptor is the kernel handle itself: `socket()` and `pipe()` return the system call's value. So
the runtime can pass its descriptors to `SYS_poll` unchanged.

## 2. Decision

### 2.1 The executor waits on readiness

On CosmoOS the executor works as `cee_wait_poll` does on a POSIX host without kqueue or epoll:

- **The wait.** It builds one `cosmo_pollfd` for each descriptor a task waits on, with `events` set to `READABLE`
  when a task waits to read and to `WRITABLE` when one waits to write. While a task waits to be woken, it adds the
  wake pipe's read end. It then calls `cosmo_syscall3(SYS_poll, fds, n, timeout_ns)`, where `timeout_ns` is the
  earliest deadline in nanoseconds, or `~0` for none.
- **What it readies.** `READABLE` or `ERROR` readies a descriptor's readers. `WRITABLE` or `ERROR` readies its
  writers. A readied task calls again: it gets its data, `EAGAIN` again, or the error.
- **The wake.** Another thread's wake writes a byte to a pipe whose two ends are non-blocking (`SYS_setnonblock`),
  as `cee_poke` does on POSIX. The condition variable goes. A full pipe already holds a pending wake.
- `CEE_NO_REACTOR` is no longer defined for CosmoOS, and `ceesafe_async_fd_waits` answers 1 there. The places that
  test it either use the poll wait's bookkeeping (`active_fds`, the slots) or are kqueue- or epoll-only and stay off.
- At most 1024 descriptors are waited on at once, CosmoOS's limit. One more is `EMFILE` for the task that parks it,
  reported as `AsyncError.Io`. CeeVM's NAT keeps far fewer.

### 2.2 Async sockets open

`cee_nonblocking` calls `SYS_setnonblock(fd, 1)` on CosmoOS. Its `-errno` becomes `errno`, as on other hosts. With
that, the existing POSIX paths of listen, accept, connect, read, write and the UDP calls work unchanged: `EAGAIN` and
`EINPROGRESS` park the task, and readiness wakes it.

`AsyncPingSocket` stays `EOPNOTSUPP` on CosmoOS. ADR 0301 already says so, because CosmoOS has no ICMP sockets. CeeVM's
NAT copes without them.

### 2.3 An older CosmoOS

A CosmoOS without `SYS_poll` answers `-ENOSYS`. The executor asks once, at its first wait, with no entries and a zero
timeout. If the answer is `ENOSYS`, it keeps ADR 0040's behaviour for the rest of the run: descriptors count as ready,
it waits on the condition variable, and `cee_nonblocking` answers `ENOSYS`. A program built with this runtime
therefore runs on either CosmoOS. It gains async sockets only on the new one.

### 2.4 What changes for programs

- On a CosmoOS with `SYS_poll`, async TCP and UDP sockets work as on Linux.
- An `AsyncConsole` read, or a file read, still counts as ready at once. CosmoOS's console and files have no readiness
  that matters here, as on Windows. Their behaviour is unchanged.

## 3. Alternatives considered

- **CosmoOS's completion ring (`SYS_aio_*`, `COSMO_AIO_POLL`).** It has the readiness too, but the runtime's async
  sockets are built around "call, `EAGAIN`, wait for readiness, call again". A ring would be a third executor design
  next to the POSIX reactor and Windows' IOCP. Poll fits the existing code with a few `#if` branches.
- **A thread per socket in CeeVM's NAT.** Each would use blocking sockets. That is the workaround the project rules
  forbid: the gap is in the runtime, and every async CosmoOS program has it.
- **Requiring the new CosmoOS (no §2.3).** It is simpler, but a program built today would stop working on every older
  image.

## 4. Testing

- `integrations/cosmoos/c1.py --corpus` runs the three async-socket run-pass programs it skips today, in a CosmoOS
  guest with `SYS_poll`.
- A new run-pass program in that corpus has two tasks on one executor:
  - one waits on a listener that nobody connects to before a timeout;
  - the other connects to a second listener, then sends and receives.

  It checks that the quiet listener does not stop the other task, which ADR 0040's executor would. It also checks the
  wake from another thread (`Channel` between a thread and the executor).
- The same corpus on an image from before `SYS_poll` (§2.3) still passes the programs it passes today.
- The hosted tests on macOS, Linux and Windows are unchanged, because the change is `#if defined(CEE_COSMOOS)` only.
- CeeVM, outside this repository: `cosmoengine --usb-net` on CosmoOS (Hyper-V, then the laptop). A Linux guest gets
  DHCP, resolves a name and downloads a file through the NAT.

## 5. Questions for the owner

1. **The older CosmoOS (§2.3).** Is keeping ADR 0040's behaviour on a CosmoOS without `SYS_poll` right? The
   alternative is to require the new one.
2. **The limit of 1024 waited descriptors.** It is CosmoOS's. The runtime could split a larger set over several
   calls, but a poll over more than 1024 has no use in sight.

## 6. Implementation (2026-12-14)

Two details differ from §2.1 as written. Both are open to the owner's review:

- **`CEE_NO_REACTOR` stays defined for CosmoOS.** Removing it would turn on the whole POSIX reactor section, which needs
  `poll.h` and `fcntl`. Instead, `cee_wait_cosmoos` builds its `SYS_poll` entries from the parked tasks themselves,
  one per task with a descriptor, plus the wake pipe. `ceesafe_async_fd_waits` answers 1 where `SYS_poll` exists, so
  `AsyncFd` works there too.
- **Past 1024 entries, a task counts as ready** and calls again (ADR 0040's rule), rather than failing with `EMFILE`.
  The executor's park has no error path to report through, and the cost is spinning only beyond the limit.

Three things are added:

- `ceesafe_async_tcp_connected` on CosmoOS, which has no `getpeername`. A pending `SO_ERROR` ends the connect;
  otherwise it is done once a zero-timeout `SYS_poll` says the socket is writable. A connecting TCP socket is not
  writable until it is established, and its first send or recv settles it as connected (`settleConnecting` in
  CosmoOS's `socket.cee`).
- The wake (`cee_poke`) still sets `wake_pending` and signals the condition variable under `wake_lock`. It also
  writes a byte to the wake pipe, if one is open; the pipe is opened under the same lock by the first wait that has
  descriptors.
- `integrations/cosmoos/c1.py --sockets` adds the async-socket programs to `--corpus`.

`tests/reference/tests/corpus/run-pass/adr0353-quiet-socket.cee` is §4's program. It passes on macOS, both compiled
and interpreted.

The first link failed: programs without async call the probe from `ceesafe_rt_io.c`, and the probe lived in the async
runtime, which they do not link. It is now `static inline` in `rt.h`.

**In a CosmoOS guest** (the Mac mini, QEMU, CosmoOS with `SYS_poll`), `c1.py --corpus --sockets`, limited to the async-socket
programs, gave 15 of 29 passing, among them `adr0353-quiet-socket` and `async-tcp`. The other 14 fail on CosmoOS
gaps outside this ADR, each of which made them fail before too, when every async socket was `ENOSYS`:

- **64 handles per process** (CosmoOS's `HANDLE_TABLE_SIZE`): `async-drained-wake`, `async-wake-waiters`,
  `async-early-send-ready` and `async-tcp-backlog` hold more sockets than that.
- **`EOPNOTSUPP`:** no `sendmsg` or iovecs in CosmoOS's libc (ADR 0330), no `sendfile` and no IPv6. This affects
  `async-tcp-vectored`, `async-cancel-sendv`, `async-cancel-sendlist`, `async-tcp-list`, `async-send-file` and
  `async-tcp-ipv6`.
- **No `ECONNRESET` from a peer's `SO_LINGER` 0:** `async-tcp-reset`, `async-tcp-vectored-reset` and
  `async-send-file-reset`.

So `--sockets` stays opt-in. The whole `--corpus` also stops earlier, at `float-libm-f32`: CosmoOS's libc has no
`math.h`, which already breaks the corpus on main.

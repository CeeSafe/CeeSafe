# ADR 0292 — Virtio sockets (AF_VSOCK) for tasks

- Status: **Accepted** by the owner, 2026-12-01 ("Go ahead add AF_VSOCK in CeeSafe's standard library"). Raised by
  PVM Inspector (`~/dev/CeeSafeApps/parallels`), which runs Linux guests on Apple's Virtualization.framework: its guest
  tools (clipboard and file transfer, written in CeeSafe) need a channel between the guest and the app that runs it,
  private to that pair. Coordinated with the other sessions working on CeeSafe (ADR number, base, files).

## 1. Context

- **What a virtual machine offers.** A hypervisor gives its guest a virtio socket device (`virtio-vsock`): stream
  sockets of the address family `AF_VSOCK` between the guest and the host, addressed by a context id (CID) and a port,
  with no network, no address to configure and nothing another machine can reach. Linux has had it since 4.8; QEMU,
  Firecracker, Cloud Hypervisor, Hyper-V (as `AF_HYPERV`), and Apple's Virtualization.framework
  (`VZVirtioSocketDevice`) provide the device. Guest agents use it (QEMU's guest agent, Firecracker's, Kata's).
- **The well-known CIDs** (`<linux/vm_sockets.h>`): 2 is the host (`VMADDR_CID_HOST`), 1 this machine's loopback
  (`VMADDR_CID_LOCAL`, Linux 5.6, the `vsock_loopback` module), `0xFFFFFFFF` any (`VMADDR_CID_ANY`, to listen); a guest
  has its own CID, which the host gives it. Ports are 32-bit; `0xFFFFFFFF` (`VMADDR_PORT_ANY`) lets the kernel choose.
  Binding a port below 1024 needs `CAP_NET_BIND_SERVICE`.
- **What CeeSafe has.** Stream sockets for tasks are TCP only: `AsyncTcpListener` and `AsyncTcpStream`
  (type-system.md §40.4), addressed by `SocketAddress`, an exhaustive enum of `V4` and `V6` (ADR 0044). The runtime's
  accept, read, write, shutdown, close and connection check (`ceesafe_async_op_accept`, `ceesafe_async_op_read`,
  `ceesafe_async_op_send`, `ceesafe_async_shutdown_*`, `ceesafe_async_close`, `ceesafe_async_tcp_connected`) take a
  descriptor and never look at its family; only opening a socket (`socket`, `bind`, `listen`, `connect`) and naming its
  ends know IPv4 and IPv6.
- **No program can do it today without C.** A guest agent in CeeSafe would need `unsafe` C for the socket, which
  AGENTS.md rules out where a safe design exists.

## 2. Decision

### 2.1 The library (lib/std/async.cee, beside the TCP types)

```ceesafe
let listener = AsyncVsockListener.bind(5000)?;                          // any CID, port 5000
let peer = listener.accept().await?;                                    // an AsyncVsockStream
let stream = AsyncVsockStream.connect(VsockAddress.host(5000)).await?;  // the guest's side
stream.write(b"hello").await?;
```

- **`VsockAddress`**: a CID and a port (`cid`, `port`, both `u32`; `@derive(Equal)`), with `of(cid, port)`,
  `host(port)` (CID 2), `local(port)` (CID 1), `any(port)` (CID any, for a listener), and `anyPort()`
  (`0xFFFFFFFF`). It is its own type, not a third `SocketAddress` variant (§3).
- **`AsyncVsockListener`** (`@noncopy`; the drop closes it): `bind(port)` listens on any CID; `bindTo(address,
  backlog)` on a given one (backlog 0: the system's maximum); `localAddress()`; `accept()` parks the task until a
  connection arrives and gives an `AsyncVsockStream`.
- **`AsyncVsockStream`** (`@noncopy`; the drop closes it): `connect(address)` parks the task until the connection is
  made; `read(buffer)` (0: the peer ended its writing), `write(bytes)` (all of them), `shutdownRead()`,
  `shutdownWrite()`, `localAddress()`, `peerAddress()`. TCP's options (no-delay, keep-alive, linger, buffers) and
  `sendFile` are left out: vsock has none of the first, and `sendfile` to a vsock socket is not supported everywhere.
- **Errors** are `IoError`s, as TCP's. Where the system has no `AF_VSOCK` (macOS, Windows, the BSDs, CosmoOS, the
  interpreter), or has it but no transport (no virtio socket device: Linux's `ENODEV`), every operation is
  `IoError.Unsupported`; a CID with nothing listening is `ConnectionRefused` or `ConnectionReset`, as the kernel says.

### 2.2 The runtime (a small C adapter, AGENTS.md)

- `ceesafe_async_vsock_listen(cid, port, backlog)`: a non-blocking, close-on-exec `AF_VSOCK` stream socket, bound and
  listening; the descriptor or a negated code.
- `ceesafe_async_vsock_connect(cid, port)`: a non-blocking, close-on-exec socket with the connection started (`connect`'s
  `EINPROGRESS` is success); the descriptor, connected once writable and `ceesafe_async_tcp_connected` (family-free) is 0.
- `ceesafe_async_op_vsock_connect(op, cid, port)`: a connect step of a task's operation (ADR 0035), the readiness path
  of `cee_op_connect` with its own first step; the shared tail (`cee_ready_connected`) is factored out of
  `cee_ready_connect`, unchanged. No io_uring or IOCP path: a vsock connection is made once per agent, so the
  readiness step is enough, and cancellation closes the half-made socket as for TCP (`backend == 1`).
- `ceesafe_async_vsock_name(fd, peer, cid, port)`: a socket's own (peer 0) or its peer's (peer 1) CID and port.
- Accept, read, write, shutdown and close are TCP's own calls on the descriptor (§1).
- On every system without `AF_VSOCK`, the four calls fail with `EAFNOSUPPORT` (code 18, `IoError.Unsupported`); on
  Linux, `ENODEV` from `socket`, `bind` or `connect` is reported as `EAFNOSUPPORT` too, so "no virtio socket device"
  reads as unsupported rather than as an unknown error.

### 2.3 The interpreter

`ceesafec run --interp` models no vsock: every call answers unsupported (§40.8: the interpreter's I/O is deterministic
or absent).

## 3. Options weighed

- **A `Vsock(u32, u32)` variant of `SocketAddress`**: one listener and stream type for both families. Every exhaustive
  `match` on `SocketAddress`, in std and in programs, would stop compiling; its text forms, DNS, `isLoopback` and
  `isUnspecified` do not apply; and half of `AsyncTcpStream`'s methods (TCP options) would fail at run time for vsock.
  Rejected.
- **A family-generic stream (`AsyncSocketStream`) for both**: the right shape if a third family (Unix domain sockets)
  comes; a larger change to settle with that family. The runtime's family-free calls (§2.2) leave the door open.
- **Datagram and sequenced-packet vsock** (`SOCK_DGRAM`, `SOCK_SEQPACKET`): no program needs them; not added.
- **No library support, C in the program**: what AGENTS.md forbids where a safe design exists.

## 4. Why it is sound

The types own their descriptors as `AsyncTcpListener` and `AsyncTcpStream` do (one owner, `@noncopy`, closed by the
drop); the runtime reads the buffers only during a call, as for TCP; the C adapter takes integers and writes two
`u32`s through pointers the library gives it (`ceesafe_async_vsock_name`), each to a local of its own. No new
`unsafe` contract reaches programs.

## 5. Consequences and tests

- **New API:** `VsockAddress`, `AsyncVsockListener`, `AsyncVsockStream`; type-system.md §40.4 lists them;
  `spec/api/std.md` regenerated.
- **Corpus `run-pass/adr0292-vsock.cee`**: binds a listener on the loopback CID and, where that works (Linux with
  `vsock_loopback`), connects to it, sends bytes both ways and checks them, and checks the addresses; where it is
  unsupported, checks that `bind` and `connect` say so. It prints the same line either way, so it runs everywhere
  (macOS, Windows, Linux with or without the module, the interpreter).
- **A real guest** (recorded in §6): a Linux guest of Virtualization.framework connects to the host's
  `VZVirtioSocketDevice` listener and exchanges bytes; PVM Inspector's guest tools are its first user.

## 6. Implementation and evidence

Built with `ceesafec build` twice (stage 1, then the compiler it built), after `tools/gen_runtime.py`,
`tools/gen_library.py`, `ceesafec doc lib/std` and `tools/gen_docs.py`.

- `tests/reference/tests/corpus/run-pass/adr0292-vsock.cee` passes natively on macOS (no AF_VSOCK: Unsupported,
  and the connection fails too) and with `--interp` (the interpreter reports Unsupported); the async-tcp corpus
  (7) and socket-address (1) still pass.
- On Linux (Ubuntu 26.04 arm64, kernel 7.0, in a Virtualization.framework VM), the test's C seed
  (`ceesafec build --emit c`, cross-compiled with `zig cc -target aarch64-linux-gnu`) gives the expected output in
  both cases. With `vsock_loopback` loaded, it makes a real exchange, and strace shows `socket(AF_VSOCK,
  SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK)`, `bind` on CID 1 with port -1, `connect` returning EINPROGRESS, and
  `accept4`. Without the module, `bind` fails with EADDRNOTAVAIL (AddressNotAvailable), and `connect` fails with
  ENODEV, which is mapped to Unsupported.
- `tools/contract_tests.py`: 75 steps pass. The only failure is "release chain", which builds the committed HEAD
  from a stage 0. The stage 0 on this machine is 0.78.1, not 0.95.10, so the failure is in the environment and
  this change is not involved.

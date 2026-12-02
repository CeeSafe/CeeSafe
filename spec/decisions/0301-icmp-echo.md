# ADR 0301 — ICMP echo (ping) for tasks

- Status: **Accepted** by the owner, 2026-12-02 ("go ahead with your proposals"), its three questions as proposed;
  implemented for macOS and Linux, with Windows a later step (§2.2). Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), a virtual machine manager written in
  CeeSafe. Its user-mode NAT carries a guest's TCP and UDP through host sockets, but a guest's `ping 1.1.1.1` gets no
  answer: the NAT has no way to send an ICMP echo request from the host. Parallels and QEMU's user networking both
  forward a guest's pings; CeeVM's owner noticed the gap on Ubuntu.
- Scope: lib/std `async.cee` (`AsyncPingSocket`, beside `AsyncUdpSocket`), `net.cee` (`PingReply`); the hosted
  runtime (`ceesafe_rt_io.c`: open, send, receive); `rt.h`; the interpreter (`Unsupported`); type-system.md §40.4,
  `spec/api/std.md`; the corpus. No language change.

## 1. Context

- **What the systems offer without privileges.** macOS (since 10.x) and Linux open an ICMP *datagram* socket for a
  normal user: `socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP)` and `socket(AF_INET6, SOCK_DGRAM, IPPROTO_ICMPV6)`. Only
  echo requests may be sent on it, and the kernel hands back only the echo replies that answer this socket.
  - **macOS** keeps the identifier the program wrote, fills in nothing, and gives each received IPv4 message with its IP
    header in front (IPv6 messages come without one).
  - **Linux** allows it to the groups in `net.ipv4.ping_group_range` (Ubuntu, Fedora, Debian and Arch set it to all
    groups through systemd; a system that keeps the kernel's default `1 0` refuses with `EACCES`). The kernel replaces
    the identifier with the socket's own (its "port", which `bind` may choose) and computes the checksum; received
    messages have no IP header.
  - **FreeBSD, OpenBSD, NetBSD** have no such socket: ICMP needs a raw socket and root.
  - **Windows** has no ICMP socket for users either; it offers `IcmpSendEcho2` and `Icmp6SendEcho2` (iphlpapi), which
    send one request and complete through an event or an APC.
- **What CeeSafe has.** `AsyncUdpSocket` (ADR 0044 and later): a datagram socket for tasks whose send and receive park
  the task on the reactor. An ICMP datagram socket is read and written the same way (`sendto`, `recvfrom`, readiness),
  so the runtime's UDP paths serve it with a different `socket()` call and a different message shape.
- **What a program does today.** Nothing in CeeSafe: a ping needs a C shim (which CeeSafeApps do not use) or running
  `/sbin/ping` as a child process and parsing its text, which cannot answer a guest's request with the guest's own
  identifier, sequence and payload.

## 2. Decision

### 2.1 The library (lib/std/async.cee, beside `AsyncUdpSocket`)

```ceesafe
let socket = AsyncPingSocket.openV4()?;                    // openV6() for ICMPv6
let to = SocketAddress.V4([1, 1, 1, 1], 0);                 // the port is ignored
socket.send(to, 7, 1, b"ceesafe ping").await?;             // identifier 7, sequence 1, the payload
var buffer = [0u8; 1500];
let reply = socket.recv(mut buffer[..]).await?;            // a PingReply: from, identifier, sequence, length
```

- **`AsyncPingSocket`** (`@noncopy`; the drop closes it): `openV4()` and `openV6()` open the system's ICMP echo
  socket for IPv4 or IPv6; a `to` of the other family is `IoError.InvalidInput`. `send(to: SocketAddress, identifier: u16, sequence: u16, payload: Slice<u8>)` builds the
  echo request (type 8, or 128 for IPv6, code 0, the checksum computed by the library where the system does not) and
  parks the task until it is sent. `recv(buffer: SliceMut<u8>) -> Result<PingReply, AsyncError>` parks the task until
  an echo reply arrives and copies its payload into `buffer`.
- **`PingReply`** (net.cee): `from: SocketAddress` (port 0), `identifier: u16`, `sequence: u16`, `length: usize` (the
  payload's bytes in `buffer`, cut at its end; `truncated: bool` says so), `hopLimit: u8?` (the reply's TTL or hop
  limit, where the system gives it: macOS IPv4 from the header; null elsewhere).
- **The identifier.** On Linux the kernel decides it: `identifier()` on the socket answers the one replies will carry
  (Linux: the socket's bound port), or null where the system keeps the program's own (macOS). A program that must answer someone else's identifier (a
  NAT) keeps its own table from (address, sequence) to the original identifier.
- **Only echo** is offered: no other ICMP types, no raw sockets, no options beyond the family. The IP header of
  macOS's IPv4 messages is removed by the runtime, so every system gives the same `PingReply`.
- **Errors** are `IoError`s through `AsyncError`, as for UDP: `PermissionDenied` where the system refuses the socket
  (Linux outside `ping_group_range`), `Unsupported` where it has none (the BSDs, CosmoOS, the interpreter, and Windows
  until §2.2's step).

### 2.2 Windows, a later step

`IcmpSendEcho2` with an event, completed on the reactor's wait, gives the same `send` and `recv` (one outstanding
request per call to `send`, its reply queued for `recv`). It needs a run on Windows; until then every call there is
`Unsupported`, as ADR 0298 did for its own Windows step.

## 3. Options weighed

- **Raw ICMP sockets**: need root on every system; a program would have to run privileged to ping. Rejected.
- **Running `/sbin/ping`**: a process per request, text parsing, no control of identifier or payload. Rejected.
- **A general `AsyncIcmpSocket`** taking whole ICMP messages: the kernels accept only echo on these sockets, so the
  generality would be false; a typed echo call says what works.
- **A blocking `Ping.once(address, timeout)`**: convenient for tools, but a NAT needs many requests in flight; a
  blocking call can be written over the task socket with `Async.run` and `Async.timeout`, and can come later if
  programs want it.

## 4. Why it is sound

The type owns its descriptor as `AsyncUdpSocket` does (`@noncopy`, closed by the drop). The runtime reads the payload
and writes into the program's buffer only during a call and within their lengths; the reply's fields are written to a
small out-structure of the library's. No new `unsafe` contract reaches programs.

## 5. Consequences and tests

- **New API:** `AsyncPingSocket`, `PingReply`; type-system.md §40.4 lists them; `spec/api/std.md` regenerated.
- **Corpus `run-pass/adr0301-icmp-echo.cee`**: pings 127.0.0.1 (and ::1 where the system has IPv6 on the loopback),
  checks the reply's address, sequence and payload, and a payload longer than the buffer comes back `truncated`.
  Where the socket is `Unsupported` or `PermissionDenied` (the BSDs, a Linux without `ping_group_range`, Windows for
  now, the interpreter) the test prints the lines a native run gives, as other host-only services' tests do.
- **CeeVM** is the first user: the NAT answers the router and DNS addresses itself, as now, and sends every other
  echo request from the guest through one `AsyncPingSocket`, giving the reply back with the guest's identifier.

## 6. Questions for the owner (answered as proposed)

1. The typed echo-only API (proposed), or a general ICMP datagram type?
2. Windows through `IcmpSendEcho2` as a later step (proposed), or now?
3. IPv6 too (proposed: yes, the same type opened with `openV6()`), or IPv4 only for now?

## 7. Implementation and evidence

Built with `ceesafec build` twice (the compiler, then the compiler it built), after `tools/gen_runtime.py`,
`tools/gen_library.py`, `ceesafec doc lib/std` and `tools/gen_docs.py`.

- **Runtime** (`ceesafe_rt_io.c`): `ceesafe_async_ping_open(family)` opens `socket(AF_INET, SOCK_DGRAM,
  IPPROTO_ICMP)` or its ICMPv6 twin, close-on-exec and nonblocking; `EPROTONOSUPPORT` and its kin become
  `EOPNOTSUPP`. Windows, the BSDs and CosmoOS answer `EOPNOTSUPP`. Sending and receiving are UDP's operations on the
  descriptor (`ceesafe_async_msg_send_to`, `ceesafe_async_op_sendmsg`, `ceesafe_async_op_recvmsg`): the library's
  `AsyncPingSocket` holds an `AsyncUdpSocket` over it and builds and reads the echo messages itself.
- `tests/reference/tests/corpus/run-pass/adr0301-icmp-echo.cee` passes natively on macOS (M1, macOS 27): 127.0.0.1 and
  ::1 answered, the identifier kept, a 64-byte payload truncated to 16; and in the interpreter (every call
  `Unsupported`, the same lines). A program pinging 1.1.1.1 from a normal user got its reply (TTL 54). The I/O runtime
  compiles for aarch64 and x86_64 Linux and x86_64 Windows with `zig cc -Wall -Wextra` and no new warnings.
- **Windows is not yet done** (§2.2): every call is `Unsupported` there until a run on Windows.

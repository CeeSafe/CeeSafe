# ADR 0371 — UDP sockets on CosmoOS

- Status: **Accepted** by the owner, 2026-12-17 ("Yes, I accept ADR 0371"). Released in
  0.95.103.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`): a Windows guest on a CosmoOS laptop got its address from CeeVM's NAT and
  had no internet, because the NAT's DNS flows open an `AsyncUdpSocket`, which fails on CosmoOS.
- Scope: the CosmoOS branches of `runtime/hosted/ceesafe_rt_io.c` (`ceesafe_async_udp_bind`, `_send`, `_recv`) and
  `runtime/hosted/ceesafe_rt_async.c` (`cee_ready_sendmsg`, `cee_ready_recvmsg`); `spec/profiles.md` §2.2. No change to
  the language, the checker, the emitter or the library's API, nor on any other host.

## 1. Context

ADR 0353 gave CosmoOS async sockets over `SYS_poll` and says "async TCP and UDP sockets work as on Linux" (§2.4). TCP
does. UDP's functions stayed the stubs of ADR 0050 §3.2, written when CosmoOS's userland had no UDP: every one answers
`EOPNOTSUPP`. CosmoOS has had datagram sockets since (`SOCK_DGRAM`, `SYS_sendto`, `SYS_recvfrom`).

## 2. Decision

1. `AsyncUdpSocket.bind` opens a CosmoOS datagram socket, makes it non-blocking and binds it. `EAGAIN` from a send or a
   receive parks the task, as for TCP.
2. CosmoOS refuses every option on a datagram socket. So a buffer's size, `reusePort`, the local address and ECN are
   `EOPNOTSUPP` at the bind; `reuseAddress` sets nothing, and an IPv6 socket never carries IPv4. A message's own source
   address (`UdpMessage.from`) and ECN bits are `EOPNOTSUPP` at its send, and nothing is sent (corrected 2026-12-17: in
   0.95.103 and 0.95.104 they were left out silently).
3. `SYS_sendto` takes one buffer. A datagram of several parts is joined in a buffer of its own first.
4. The kernel does not say that a datagram was longer than the buffer: the rest is lost, and the receive does not report
   it as truncated. A program that must know gives a buffer of 65,536 bytes.

`AsyncPingSocket` stays `EOPNOTSUPP` (ADR 0301).

## 3. Testing

- A program on a CosmoOS laptop: a DNS question to the router answered over `AsyncUdpSocket`, and the same question as a
  guest's frame through CeeVM's NAT answered three times of three (2026-12-17).
- Windows 11 in CeeVM on the same laptop went online with it: names looked up, TCP connections made (2026-12-17).
- In a CosmoOS guest under QEMU (x86-64, `integrations/cosmoos/c1.py --corpus --sockets --only '^async-(udp|tcp)'`):
  `async-udp-cancelled-receive` and the new `async-udp-plain` pass. `async-udp` is not run there: it asks for the local
  address and the mark of a truncated datagram (§2). `integrations/cosmoos/c1/ceesafe-udp.cee` checks what is refused.
- The functions of ADR 0367 that check and lock a change of the environment are compiled only where they are called:
  CosmoOS has none of those calls, and its `-Werror` refused 0.95.102's runtime for them.

# ADR 0291 — Passing a socket to a process that is already running

- Status: **Accepted** by the owner, 2026-12-01 ("Yes, I accept the ADRs as written. Go ahead"): every question of §7 as
  recommended. Per §7 question 4, implemented only after ADRs 0289 and 0290 are measured. Proposed the same day. Raised by httpserver's measurements on the Xeon (its `docs/elixir-benchmark.md`,
  "With ceesafec 0.95.38"): replacing a worker costs its healthy keep-alive clients a reconnection each, and that is
  most of what a high crash rate costs them. ADR 0173 §2 weighed this mechanism (its option B, `SCM_RIGHTS`) and
  left it, as "what it adds (a descriptor sent later, or to a stranger) no program here needs". This is that program.

- Scope: lib/std `host.cee` (`Handover.channel`, `Inherited.channel`, `SocketChannel`), the hosted runtime
  (`ceesafe_rt_io.c`: a Unix socket pair and `SCM_RIGHTS` on POSIX; `WSADuplicateSocketW` over a pipe on Windows),
  type-system.md §26.18, the corpus. Then CeeSafe.Web (an idle HTTP/1.1 connection handed over at a drain, in place
  of Web ADR 0019's linger) and httpserver's supervisor (relaying between a worker and its replacement). No change to
  the language or to the backends.

## 1. Context

- **What replacing a worker does today.** httpserver's supervisor starts a replacement and tells the old worker to
  drain (CeeSafe.Web's `Drain`). A connection that is idle between requests waits up to a second for its next request
  and answers it with `connection: close` (Web ADR 0019), keeping a request that came in the drain's turn (Web ADR
  0021). The client then opens a new connection, which the replacement accepts.
- **Measured** (four workers, 10 000 healthy requests a second over 64 keep-alive connections, 1 000 crashing
  requests a second beside them, isolated connections; three runs each, Linux):

  | workers replaced in 11 s | healthy connections opened | healthy p99 |
  |---|---|---|
  | 83 to 85 (every 100 crashes) | 1 443 to 1 540 | 5.7 to 6.8 ms |
  | 24 (every 400 crashes) | 412 to 581 | 2.2 to 3.9 ms |
  | 4 to 5 (only on leaked bytes, the descriptor limit raised) | 144 to 151 | 1.7 ms |

  The p99 follows the reconnections. ADRs 0289 and 0290 make replacements rarer; they cannot make them free, since
  a crash's memory is still leaked by design (ADR 0175 §2.4).
- **What the system offers.** POSIX passes an open descriptor to another process over a Unix socket (`sendmsg` with
  `SCM_RIGHTS`); the receiver gets a new number for the same socket, connection and buffered bytes included. Windows
  passes a socket with `WSADuplicateSocketW` for the receiver's process id and the protocol information it fills,
  which the receiver turns into a socket with `WSASocketW`. ADR 0173 uses both, once, at a child's start.

## 2. Decision

### 2.1 A socket channel between a parent and a child

```ceesafe
/// One end of a channel for sockets between this process and a child, made in pairs: one end kept, the other
/// handed to the child (`Handover.channel`), which takes it back (`Inherited.channel`).
@noncopy
public struct SocketChannel {
    /// A pair: (this process's end, the end to hand).
    public fn pair() -> Result<(SocketChannel, SocketChannel), IoError>;

    /// Sends `stream`, with up to 64 KiB of `bytes` that belong to it (what was read from it and not used), to the
    /// other end. The stream is consumed: this process no longer holds it.
    public async fn send(borrow this, stream: AsyncTcpStream, bytes: Slice<u8>) -> Result<void, IoError>;

    /// The next stream the other end sent, and its bytes (appended to `bytes`); null when the other end is closed.
    public async fn receive(borrow this, bytes: borrow mut Vector<u8>) -> Result<AsyncTcpStream?, IoError>;
}
```

- `Handover.channel(end: SocketChannel) -> Result<u32, IoError>` lists the end (a fourth kind beside a listener, a
  UDP socket and memory, ADR 0173), and `Inherited.channel(place) -> Result<SocketChannel, IoError>` takes it in the
  child, in the same order as the other places.
- **POSIX:** `socketpair(AF_UNIX, SOCK_SEQPACKET)` (`SOCK_STREAM` with framing on macOS, which has no seqpacket
  pairs): a message is the bytes and one descriptor in `SCM_RIGHTS`; non-blocking, parked on the executor like any
  socket. The sender closes its number once the message is sent (the stream's drop, which consumes it).
- **Windows:** a named pipe pair; the sender duplicates the socket for the receiver's process id
  (`WSADuplicateSocketW`), which it learns when the channel is made, and sends the protocol information with the
  bytes; the receiver makes the socket with `WSASocketW` and the runtime's number for it.
- **What can be passed:** a plain `AsyncTcpStream`. A TLS stream cannot (its session is OpenSSL state in this
  process), nor a listener or memory, which the handover already passes at the start.
- **The interpreter** answers `Unsupported`.

### 2.2 How a server uses it (not decided here; for the ADRs that follow)

- **httpserver's supervisor** makes a pair for each worker it starts and hands one end over. A draining worker sends
  its idle connections up; the parent sends each to the place's new worker. One channel a worker, relayed through
  the parent, needs no channel between siblings.
- **CeeSafe.Web**, at a drain: an HTTP/1.1 connection that is idle between requests, with nothing of a request read
  but bytes not yet parsed (which go with it), is given to a callback the application sets (`ConnectionServer`'s
  drain option), in place of Web ADR 0019's linger. A replacement takes connections from its channel as it takes
  them from its listener. HTTP/2 connections (HPACK tables, streams) and TLS connections drain as today.

## 3. Options weighed

- **A. Nothing new; replace workers less often** (ADRs 0289 and 0290). Necessary, and enough at a low crash rate.
  Each replacement still costs its clients a reconnection.
- **B. A channel between siblings,** each new worker given the old one's end. Saves the parent's relay, but the
  parent would have to make a pair for each pair of generations and hand an end to a process already running, which
  is this mechanism anyway.
- **C. `SO_REUSEPORT` with the kernel's migration** (`net.ipv4.tcp_migrate_req`). Moves connections still in a
  listener's queue, not established ones.
- **D. Pass the listener only** (ADR 0173 does). The established connections are what the clients lose.

## 4. Why it is sound

A passed socket is a new number in the receiver for the same kernel object; the sender's stream is consumed by
`send`, so no code in the sender can use it after. Nothing the runtime registered for the sender's number survives
its close (the close epoch of ADR 0289 §2.1 bumps as for any close). A message is the bytes and the descriptor
together, so a receiver never gets one without the other.

## 5. Consequences and tests

- A worker can be replaced without its idle keep-alive clients noticing; httpserver's crash-rate p99 should approach
  the "recycling off" row of §1. To be measured with the Web and httpserver changes, not assumed.
- Tests (corpus, Linux, macOS, Windows): a parent hands a child a channel; the child sends a connected stream and
  some bytes; the parent receives it and serves it; the peer sees one connection throughout. A stream sent to a
  closed end: an error, and the stream closed. 1 000 streams in a loop: no descriptor left in either process.

## 6. What it costs to get wrong

A connection passed while a request was half read would lose the bytes not sent with it; §2.1's bytes exist for
exactly that, and CeeSafe.Web passes only connections between requests. A receiver that fails to take a connection
closes it, which the client sees as today's drain does.

## 7. Questions for the owner

1. A channel for sockets as a fourth kind of handover place, between a parent and its child only? Recommended: yes.
2. Up to 64 KiB of bytes with each stream? Recommended: yes; a server's unparsed buffer is smaller.
3. TLS streams out of scope? Recommended: yes; passing a TLS session is its own ADR, if ever.
4. Implement now, or after ADRs 0289 and 0290 are measured? Recommended: after, since they may make replacements
   rare enough that this is not worth its code.

## 8. Implementation plan (once accepted)

1. Runtime: the pair, `SCM_RIGHTS` send and receive parked on the executor (POSIX), the pipe and duplication
   (Windows), the handover kind.
2. lib/std: `SocketChannel`, `Handover.channel`, `Inherited.channel`; the spec, the guide's processes page.
3. The corpus tests of §5 on the three systems.
4. CeeSafe.Web's Web ADR (the drain's handing over), httpserver's supervisor relay, and the benchmark of §1 again.

## 9. Measured, and not scheduled (2026-12-01)

§7 question 4 put this after ADRs 0289 and 0290 were measured. They were, in httpserver's bench on the Xeon (four
workers, 10 000 healthy requests a second over 64 keep-alive connections, 1 000 crashing requests a second beside
them, workers replaced only on leaked bytes since httpserver moved to 0.95.41; three runs each):

| | before 0289 and 0290 (a replacement every 100 crashes) | after |
|---|---|---|
| workers replaced in 11 s | 83 to 85 | 7 to 8 (per connection), 4 (per request) |
| healthy connections opened | 1 443 to 1 540 | 131 to 181 (per connection), 144 to 162 (per request) |
| healthy p99 / p99.9 | 5.7 to 6.8 / 13 to 16 ms | 1.58 to 1.68 / 2.3 to 5.3 ms, 1.51 to 1.59 / 4.1 to 4.8 ms |

Bandit, on the same load: 1.76 / 5.2 ms. What this ADR would remove is what is left of the second row's reconnections,
about 70 to 120 in 11 s, at the cost of §8's three-system mechanism and changes in CeeSafe.Web and httpserver's
supervisor. That is not worth it now. The ADR stays accepted and unimplemented; what would bring it back is a program
whose replacements cost its clients again: a higher crash rate, a smaller `recycleLeakedBytes`, or connections that
are expensive to open (TLS, which §2.1 leaves out, would need its own design).

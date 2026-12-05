# ADR 0314 — A vectored send of more than eight parts: `IoList`

- Status: **Accepted** by the owner, 2026-12-05 ("I accept the ADR 0314 as written"): §7's three questions as
  recommended. Proposed the same day, asked for by the owner ("You can create ADR in ~/dev/CeeSafe to fix its
  constraint in IoParts") while working on httpserver's HTTP/1.1 `/stream` gap against Hyper. Coordinated with the
  session that released 0.95.53 (the number, and no clash with work in flight); its two points, a cancelled send's
  parts and Windows' limit, are in §3.2 and §3.3. Its consumer is a CeeSafe.Web ADR to come, which gathers a streamed response's writes
  without copying them (§1.3).
- Scope: `lib/std` (`net.cee`, `async.cee`), the hosted runtime's message operations (`rt.h`, `ceesafe_rt_async.c`)
  on every reactor, the interpreter's model of them (`src/interpreter/io.cee`), and the generated sources. `IoParts`,
  its eight slots and every call that takes it are unchanged. No change to the language.

## 1. Context

### 1.1 What was measured

On `hanan` (AMD Ryzen 5 PRO 3600, Debian 12, Linux 6.1, glibc 2.36): httpserver's benchmark server with CeeSafe.Web
`87c0b58` and ceesafec 0.95.52, and Hyper 1.12 from the same harness. HTTP/1.1 `GET /stream`: 1 MiB, written by the
handler as 64 writes of the same 16 KiB piece, chunked. 16 connections, one request at a time on each (`h2load --h1 -m
1`), 8 s after a 1 s warm-up. "1 CPU" is one worker on CPU 0 (Hyper on one Tokio thread), the load on CPUs 3 and 4;
"4 CPUs" is four workers on CPUs 0, 1, 6, 7, the load on 3, 4, 9, 10.

| How the 1 MiB goes out | 1 CPU, a second | CPU a response | 4 CPUs, a second |
|---|---:|---:|---:|
| Today: each 16 KiB piece copied into a 256 KiB vector, sent with the piece that fills it (Web ADR 0026) | 2 430 | 461 µs | 5 330 |
| Each 16 KiB write sent at once (`gatherBytes` 0) | 1 071 | 1 047 µs | |
| No copy, 96 KiB a send (what eight parts allow: §1.2) | 2 348 | 478 µs | 6 570 |
| No copy, 256 KiB a send | 2 594 | 432 µs | 6 890 |
| No copy, the whole 1 MiB in one send | 3 073 | 365 µs | 7 440 |
| Hyper (`Bytes` queued, sent with `writev`) | 2 990 | 375 µs | 8 270 |

The rows without a copy are a probe: the handler wrote one 1 MiB buffer in slices of the size shown, with gathering
off, so each slice went out as one chunk with no copy. It shows the ceiling, not the API.

**Where the time goes**, `perf` on 1 CPU: kernel time is level (381 µs a response for httpserver, 364 for Hyper);
httpserver's user time is 78 µs against Hyper's 10, of which 63 are glibc's `memcpy`, copying 960 KiB of each 1 MiB
into the gather vector. `strace -c`: both make about five sends a response, so the count of system calls is not the
gap; the copy is, and on four CPUs (two cores and their SMT siblings, sharing L2) it costs more than on one.

### 1.2 Why eight parts are not enough

ADR 0045 §3.1 made `IoParts` eight slots: room for an HTTP response's head and body, or a chunk's size line, data and
CRLF. To send gathered pieces without copying them, one send must name every piece: a chunk of 256 KiB in 16 KiB
pieces is 16 parts and its two framing parts. Eight parts hold six 16 KiB pieces (96 KiB) between a chunk's size
line and its CRLF, and the 96 KiB row above is slower than today's copy on one CPU: the cost a send carries (its
deadline, a wait for writability when the socket's buffer is full, the resume after it) is paid ten or eleven times a
response instead of four. Hyper hands up to 64 buffers to one `writev`.

### 1.3 Who needs it

CeeSafe.Web's `Exchange.write` takes a `Slice<u8>`, which is the handler's until the call returns, so a write that is
gathered must be copied (Web ADR 0026). A write of a buffer the exchange may keep (a shared piece, `Arc<Vector<u8>>`,
as Hyper's `Bytes`, or an owned `Vector<u8>`) needs no copy: the exchange keeps the buffers and sends them together.
That is a CeeSafe.Web ADR of its own; what it needs from CeeSafe is a send of a list whose length is not fixed in a
type. Any other server that streams, a proxy relaying buffers, or a protocol that frames many small records has the
same need.

### 1.4 What constrains the design

- **No slices of slices** (N0246, type-system.md §25.4): `[Slice<r, u8>; N]` and `Vector<Slice<r, u8>>` cannot be
  written. ADR 0045 chose fixed slots for that reason.
- **`IoParts` is a `Copy` value**, copied by its users (`var parts = this` in `upTo`, `head.then(body)` in CeeSafe.Web).
  More slots in it would make every value, and every frame that holds one, larger: an HTTP/1.1 connection's task holds
  several while it sends. Making it grow (a vector inside) would end `Copy` and break its users.
- **The kernel reads the parts after the first step on a completion backend** (io_uring, IOCP): they must stay where
  they are until the operation completes (ADR 0045 §1). The message record holds eight `iovec`/`WSABUF` for that.
- **A struct with a region parameter may grow in place**: checked with 0.95.53, a `var` of a struct holding a
  `Slice<r, u8>` and a `Vector<u64>`, extended through `borrow mut this`, is accepted and runs (it was not when ADR 0045
  was written: §2 there, "a scoped type cannot be a `var` local").

## 2. Options

| | A. `IoList<region r>`, beside `IoParts` (proposed) | B. More slots in `IoParts` | C. `IoParts` grows a vector |
|---|---|---|---|
| What | a list of parts that grows in place, its parts past eight in an array it owns | 32 or 64 private slots | eight slots and a vector for the rest |
| Cost | a second type and three calls that take it | 0.5 to 1 KiB a value, in every frame that holds one; `then` copies it | not `Copy`: every user that copies a value changes |
| Its users | new code only | none change | CeeSafe.Web, lib/std's datagrams, others |

**A is proposed.** The eight-part type stays what it is for the cases it was made for, and a server that sends many
buffers says so with a type that can.

## 3. Proposal

### 3.1 `IoList<region r>` (lib/std, `net.cee`)

```ceesafe
public struct IoList<region r> {
    // private: the first eight parts in slots (no allocation for a short list), the rest as address and length pairs
    public fn create() -> IoList<r>;
    public fn push(borrow mut this, part: Slice<r, u8>) -> Result<void, AllocError>;
    public fn pushParts(borrow mut this, parts: IoParts<r>) -> Result<void, AllocError>;
    public fn count(borrow this) -> u32;
    public fn part(borrow this, i: u32) -> Slice<r, u8>;   // empty past the last part
    public fn totalLength(borrow this) -> usize;
    public fn clear(borrow mut this);                     // keeps its capacity
}
```

- Every part has the list's region, so the borrow checker keeps every buffer alive and unchanged while the list
  lives, as it does for `IoParts`. The pairs past eight are a private `Vector<u64>`; `part(i)` makes the slice again
  inside lib/std, which is trusted for it (as `AsyncMsgOp.fill` passes `part.ptr`).
- Empty parts are kept and send nothing, as in `IoParts`.
- No cap in the type: `push` fails only when memory does. A send takes at most the system's limit (§3.3) a step.

### 3.2 The sends (lib/std, `async.cee`)

```ceesafe
// AsyncTcpStream
public async fn writeList(borrow this, parts: borrow IoList, skip: usize) -> Result<usize, AsyncError>;    // one step
public async fn writeAllList(borrow this, parts: borrow IoList) -> Result<void, AsyncError>;               // every byte
// AsyncSockets (raw descriptors)
public async fn sendList(fd: i32, parts: borrow IoList, skip: usize) -> Result<usize, AsyncError>;
```

- `skip` is the bytes already sent: the step sends from byte `skip` of the list on. It is what `IoParts.after(n)`
  gives a write loop, without making a second list.
- Results, errors, cancellation and the partial count are `writeVectored`'s (ADR 0045 §3.2).
- **The parts outlive every send, a cancelled or partial one too.** `sendList` borrows the list for its whole call, so
  no part can be freed or changed until it returns, and it returns only once the kernel is done with the operation:
  after a partial step (the count is the kernel's, the bytes no longer read), and after a cancellation, which on a
  completion backend asks the kernel to stop and waits for the completion before the call returns (ADR 0035 §3.4). The
  array of the parts past eight is `AsyncMsgOp`'s, a local of the same call, so it too is freed only after that. A
  task whose isolated unit traps with a send in flight (ADR 0175) leaves its frame, and so the parts and the array,
  where they are: nothing is freed under the kernel. The cancel sweep of the contract suite runs a `writeAllList` of
  many parts cancelled in flight on each backend (§5).

### 3.3 The runtime

- `ceesafe_async_msg_list(void *op, void *array, uint32_t capacity)`, before the first step: the parts past the
  record's eight are written into `array`, `capacity` buffers of `ceesafe_async_msg_buffer_size()` bytes each (16 on
  every 64-bit host: an `iovec` or a `WSABUF`). lib/std's `AsyncMsgOp` owns the array (a `Vector<u64>`), so it lives
  in the task's frame's ownership until the operation is complete and is freed by its drop; nothing is allocated by
  the runtime.
- `ceesafe_async_msg_part` takes any `index` below 8 + `capacity`: the first eight go in the record as today, the rest
  in the array, and `ceesafe_async_op_sendv` sends from the array when one was given (the record's eight are then
  copied to its start: one array for the kernel).
- The array's address is kept in the record's control area, which a stream's send does not use (datagrams do,
  ADR 0050), so `cee_msg_op` and `ceesafe_async_msg_op` keep their size.
- One step gives the kernel at most the system's limit: `IOV_MAX`, read once at run time with
  `sysconf(_SC_IOV_MAX)` where it can be (1 024 on Linux, macOS and FreeBSD), the compile-time `IOV_MAX` where
  `sysconf` gives none, and `_XOPEN_IOV_MAX` (16) if neither does. Windows' `WSASend` takes a `DWORD` count with no
  documented limit; the clamp there is 1 024 as well, so a step's work is bounded alike everywhere and a very long list
  goes in more steps. Past the clamp the step is a partial send, which every caller already handles. CosmoOS sends one
  buffer a call, as today.

### 3.4 The interpreter

`src/interpreter/io.cee` models `ceesafe_async_msg_list` and the larger indexes, so `ceesafec run --interp` runs the
same code.

## 4. Consequences

- A server can send any number of buffers it keeps in one system call, with no copy. httpserver's `/stream` should
  reach the "no copy" rows of §1.1 once CeeSafe.Web uses it.
- `IoParts` and its callers are untouched; ADR 0045's eight-part record keeps its size.
- One more type in `lib/std`'s networking, and three calls.

## 5. Checks

- lib/std tests: a list of 1, 8, 9, 64 and 2 000 parts sent over a socket pair, received whole and in order; empty
  parts among them; `skip` inside a part and at its end; a partial step (a small socket buffer) continued by
  `writeAllList`.
- The same tests under `--interp`, and on Linux with io_uring and with epoll, macOS, FreeBSD and Windows in CI.
- A cancelled `writeAllList` of many parts with a send in flight, on io_uring, epoll, kqueue and IOCP (the contract
  suite's cancel sweep): the parts and the array stay until the completion (ADR 0035 §3.4), and no byte of a freed
  buffer is sent.
- The clamp: a list of 2 000 parts takes two steps or more where `IOV_MAX` is 1 024, on every host and on Windows.
- The contract suite and the stage-0 bootstrap, as for every release (docs/release.md).
- httpserver's `/stream` measured again, once the CeeSafe.Web ADR is in, against §1.1.

## 6. Plan

1. `lib/std/net.cee`: `IoList`. `lib/std/async.cee`: `AsyncMsgOp` with an array, `writeList`, `writeAllList`,
   `sendList`.
2. `rt.h` and `ceesafe_rt_async.c`: `ceesafe_async_msg_list`, `ceesafe_async_msg_buffer_size`, the larger indexes,
   the `IOV_MAX` clamp, on each backend.
3. The interpreter's model.
4. Regenerate the runtime, library and documents sources; the std documentation's networking page.
5. Tests (§5).

## 7. Questions for the owner

1. **A second type, or `IoParts` changed** (§2: A against C)? Recommended: a second type, `IoList`; `IoParts` keeps
   `Copy` and its users.
2. **The name**: `IoList`? Recommended: yes (Rust calls the same thing an `IoSlice` array; `IoParts` is taken by the
   eight-part value).
3. **A cap in the type**, or only the per-step clamp to `IOV_MAX` (§3.3)? Recommended: only the clamp; a list longer
   than the system's limit is sent in more steps, correctly.

## 8. Implementation notes (2026-12-05)

- **`IoList` keeps every part as an address and a length** in one `Vector<u64>`, not eight slots and the rest: one
  representation, and `IoList.create()` allocates nothing until its first `push` anyway. A private `Slice<r, u8>`
  field (empty) carries the region.
- **The array holds every part when one is given**, not only those past eight (§3.3): one array for the kernel, so
  nothing is copied from the record into it. `AsyncMsgOp.fillList` sizes it from the non-empty parts after `skip`
  (`ceesafe_async_msg_buffer_size()` bytes each), and if it cannot grow it gives the record's eight, a partial send.
  The array is a local of `AsyncSockets.sendList`, declared before the record, so it is freed after the operation is
  complete, a cancelled one too.
- **The record keeps its size:** the array's address is in `control[0]` and its capacity in a new `list_capacity`
  field, which sits in the padding after the datagram fields (both `_Static_assert`s hold). Datagram code never sets
  it, so it cannot read its control data as a list.
- **The clamp** is `cee_iov_max()`: `sysconf(_SC_IOV_MAX)` once (at most 65 536), else `IOV_MAX`, else 16; 1 024 on
  Windows; 1 on CosmoOS, which sends one buffer a call as before.
- **The interpreter** keeps the array's address and capacity in its own record layout's bytes 480 and 488;
  `ceesafe_async_msg_buffer_size()` is 16 there, as its parts are laid out.
- **Tests:** `async-tcp-list` (generated by `tools/oracles/gen_list_cases.py`, the bytes' totals and FNV-1a computed
  in Python): lists of 1, 8, 9, 64 and 2 000 parts with empty parts among them through `writeAllList` to a slow reader
  with a 4 096-byte send buffer, one `writeList` step after `skip` bytes (inside a part, at a part's end, at the end),
  `count`, `totalLength`, `pushParts` and `clear`; `interp-timeout: 180`, about a minute in the interpreter.
  `async-cancel-sendlist`, `async-cancel-sendv`'s twin: 100 parts of 10 000 bytes cancelled in flight, the peer
  reading an exact prefix.
- **Run (2026-12-05):** macOS (kqueue), the compiler built by 0.95.53 from this tree: the corpus's 94 `async-` files
  with `--check-leaks`, natively and with `--interp`: all pass; `async-cancel-sendlist` under ASan. Debian 12 (hanan,
  Linux 6.1), the compiler built by the released 0.95.53: the same 94 files with `--check-leaks` on epoll,
  `CEESAFE_REACTOR_URING=1` and `CEESAFE_REACTOR_POLL=1`: all pass; `async-tcp-list` and `async-cancel-sendlist`
  under ASan and UBSan on epoll and io_uring (1 180 `io_uring_enter` calls in the list test): clean. Windows and
  FreeBSD: CI.


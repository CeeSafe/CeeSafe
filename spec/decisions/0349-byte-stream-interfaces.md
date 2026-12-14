# ADR 0349 — Byte streams: `Reader`, `Writer`, `AsyncReader` and `AsyncWriter`

- Status: **Accepted** by the owner, 2026-12-13 ("Yes, I accept ADRs 0349 and 0350 as recommended"): §5's questions as
  recommended. Raised by the owner ("What we really miss in CeeSafe?"; "Go ahead with ADRs for
  both"), from the gap analysis of the same day: lib/ has no interface for a source or a sink of bytes, so code that
  reads or writes one kind of stream cannot take another. ADR 0087 §4 left "a general writer interface (`io::Write`)"
  for later; this is that, and its reading half.
- Scope: lib/core (the two synchronous interfaces, `SliceReader`, `Streams`), lib/std (their implementations for
  files, the console, pipes and TCP, the two asynchronous interfaces and theirs, the buffered adapters),
  type-system.md §21 (two checker changes, §2.1), §26.3 and §40.4, the guide, the corpus. The rest is library code
  on features the compiler has (§1.3).

## 1. Context

### 1.1 What each type offers today

Every stream has the same two operations under the same names, and nothing joins them:

| Type | Read | Write | Error |
|---|---|---|---|
| `File` (built-in, §26.3) | `f.read(mut buffer) -> Result<usize, …>`, 0 at the end; `borrow mut this` | `f.write(bytes) -> Result<void, …>`, every byte or fails | `IoError` |
| `Console` (built-in) | `Console.read(mut buffer)` | `Console.writeBytes(bytes)` | `IoError` |
| `TcpStream` (built-in, §26.4) | as `File` | as `File` | `IoError` |
| `ChildOutput`, `ChildInput` (lib/std, ADR 0169) | `read(borrow mut this, into)` | `write(borrow mut this, bytes)` | `IoError` |
| `AsyncTcpStream`, `AsyncUnixStream`, `AsyncVsockStream` (lib/std) | `async read(borrow this, buffer)` | `async write(borrow this, bytes)`, every byte | `AsyncError` |
| `AsyncConsole` (lib/std) | — | `async write(text)` | `AsyncError` |
| `Vector<u8>` | — | `extend(bytes)` | `AllocError` |

`write` already means "every byte or an error" on every type, unlike C's `write` and Rust's `Write::write`: a
partial write is never the caller's to finish. This ADR keeps that meaning.

### 1.2 What applications write instead (census, 2026-12-13)

Over `~/dev/CeeSafeApps` (3,464 `.cee` files, worktrees, upstream copies and build output left out):

- Only five application interfaces abstract a stream (`httpserver`'s `BusSink`, `sqlite`'s `PageSink` and
  `PageSource`, two probes of ADR 0086); everything else is written for one concrete type.
- 65 helper functions do what every stream needs: `readExact` 10, `readAll` 10, `pump` 9 (some are unrelated names),
  `readLine` 6, `writeAll` 5, `readU64`/`readU32`/`writeU64` 10, `copyAll` 3, `readFully` 2. The same `readExact`
  over `AsyncTcpStream` is written in `mdns` (`resolver.cee:303`), `msmtp` (`wire.cee:362`) and cosmostack's TDS
  server (`tds/server.cee:57`), each copied again into the three mailserver trees. A stream-to-stream `pump` is
  written separately for the relay (`TlsSplit`), QUIC's HTTP/3 (`hq.cee`), cee-proxy (`streams.cee`) and the ceetls
  benchmark, each over its own pair of types.
- A TLS or compression layer cannot wrap "any transport": ceetls's streams, `Inflater` and `Deflater` take concrete
  types or whole buffers.

### 1.3 What the compiler does today (probes, ceesafec 0.95.88, 2026-12-13)

What works, by `check` and `run --interp`:

- A reader over a borrowed slice, `struct SliceReader<region r>` with `impl<region r> ByteReader for SliceReader<r>`,
  read through the interface.
- An async interface method implemented for `AsyncTcpStream` by a program and awaited through a type parameter; an
  **async default method** (`readExact`, written over the interface's `read`) awaited through `borrow dyn
  AsyncReader` (§40.1, ADR 0036: an async method keeps an interface dyn-compatible).
- An interface implemented for `String` by a program, its methods called directly and through a bound.

What does not, and blocks this design:

1. **A type's own method cannot be an interface's.** `impl Reader for Mine {}` for a struct that has `read` with the
   interface's exact signature is N0267 ("missing method 'read'"); writing `read` in the impl too is N0228 ("'Mine'
   already has a member named 'read'"). So lib/std cannot give `AsyncTcpStream` an `AsyncReader` impl at all without
   renaming its own `read`, which would break every caller. (A program's impl for a lib/std type is not
   refused with N0228, an inconsistency the same change settles.) `impl Reader for File {}` is N0267 too.
2. **A method of an impl for `File` is not found.** With `impl Put for File { fn put(…) }`, `f.put(…)` is N0200
   ("'File' has no method 'put'"), and a generic function calling `t.put` is N0222 for `T = File`; the same impl for
   `String` works. type-system.md §21 says an impl's methods are ordinary methods of its type, so this is a defect
   of the built-in handle types (`File`, and by the same path `TcpStream`, `TcpListener`). It is why a default
   `readExact` cannot be called on a `File` through `R: Reader` (N0222: "'File' has no method 'readExact'"), and why
   an earlier probe seemed to work: `R.read` reached `File`'s built-in `read`, not the impl.

## 2. Decision

### 2.1 Two checker changes first

1. **An impl may adopt the type's own method** (type-system.md §21.2, amended): an interface method that the impl
   leaves out is the type's own method of that name **when its signature is the interface's exactly** (receiver,
   parameters, result, effects, `async`). `impl Reader for File {}` and `impl AsyncReader for AsyncTcpStream {}`
   are then whole. A method of that name with another signature is still N0267, naming both signatures; writing the
   method in the impl as well is still N0228. A call `f.read(…)` names the one method there is; a call through the
   bound or `dyn` reaches the same function. This applies to built-in types (their built-in method is adopted) and
   to structs and enums alike.
2. **Impl methods on the built-in types are found** (a fix, no new rule): a method from an impl for `File`,
   `TcpStream` or another built-in type is a method of that type for every call, direct, through a bound and through
   `dyn`, as §21 already says.

**Amendment, 2026-12-13, while implementing (a reviewed edit).** A built-in type's built-in method has no function
behind it to adopt, so point 1's "their built-in method is adopted" does not hold: an impl for `File` or another
built-in type writes the method, forwarding to the built-in one (`fn read(borrow mut this, into: SliceMut<u8>) ->
Result<usize, IoError> => this.read(mut into);`), which point 2 makes work, and N0228 does not apply to it, a
built-in method being no member of a declaration. Structs and enums adopt as written. §2.3's impls for the built-in
types are written so; nothing a program writes changes. And point 1 replaces ADR 0086's rule that a default whose
name the type already has is N0228: the own method is adopted when its signature is the interface's, and is N0267
otherwise, which `check-fail/interface-defaults-errors.cee` now expects (its `A.same` returns `i32`).

Both are small changes to `src/check/` (method lookup and impl completeness), each with its corpus tests (run-pass:
adopted methods through a bound and `dyn`, on a struct and on `File`; check-fail: an adopted method with another
signature, N0267). The library below rests on them.

### 2.2 The synchronous interfaces, in lib/core

In lib/core, so that freestanding code (CosmoOS's kernel, its drivers) implements and uses them too. `IoError` is a
built-in enum and is available there.

```ceesafe
/// A source of bytes: a file, standard input, a pipe, a socket, a slice.
public interface Reader {
    /// Reads at most `into.length` bytes into the front of `into`: how many, 0 only at the end of the stream (or
    /// for an empty `into`). It waits until at least one byte is there.
    fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>;

    /// Fills `into` whole: true; false when the stream ended first (what was read is then in `into` but not counted;
    /// a caller that needs it reads with `read`).
    fn readExact(borrow mut this, into: SliceMut<u8>) -> Result<bool, IoError> { … }

    /// Appends everything up to the end of the stream to `out`: how many bytes. A failed allocation is
    /// `IoError.OutOfMemory`; what was appended before stays.
    fn readToEnd(borrow mut this, out: borrow mut Vector<u8>) -> Result<usize, IoError> { … }
}

/// A sink of bytes: a file, standard output or error, a pipe, a socket, a vector.
public interface Writer {
    /// Writes every byte of `bytes`, or fails: as `File.write`. What a failure leaves written is not defined.
    fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>;

    /// Hands on what the writer holds buffered. Nothing for an unbuffered one (the default).
    fn flush(borrow mut this) -> Result<void, IoError> => Ok();
}
```

- **The meaning of `write` is the existing one**, every byte or an error, so no caller loops over a short write.
- **`readExact` answers a `bool`**, as the ten application copies do (`mdns`'s returns `Ok(false)` at the end), not a
  new `IoError` variant: adding one would break every exhaustive `match` on `IoError`, and the end of a stream is not
  an error of the platform's.
- **The receivers are `borrow mut this`**, as `File`'s and `ChildOutput`'s are: reading moves a position.

lib/core also gets:

- `SliceReader<region r>`: a `Reader` over a borrowed `Slice<u8>`, with `remaining()`.
- `impl Writer for Vector<u8>`: `extend`, a failed allocation `IoError.OutOfMemory`.
- `Streams.copy<R: Reader, W: Writer>(from: borrow mut R, to: borrow mut W) -> Result<u64, IoError>`: until the end,
  through an 8 KiB buffer on the stack; the bytes copied.

### 2.3 Implementations in lib/std

| Type | `Reader` | `Writer` | How |
|---|---|---|---|
| `File` | yes | yes (`flush` is `Ok()`) | adopts the built-ins (§2.1) |
| `TcpStream` | yes | yes | adopts the built-ins |
| `ChildOutput` / `ChildInput` | yes / — | — / yes | adopts their own `read` / `write` |
| `StandardInput`, `StandardOutput`, `StandardError` (new, empty structs: `Console.input()`, `Console.output()`, `Console.error()`) | input | output, error (`flush` is `Console.flush()`) | forwards to `Console.read`, `writeBytes`, `writeError` |

`StandardOutput` and the others exist because `Console` is a namespace with no value to implement an interface for.
They hold nothing, so any number may exist; output through them keeps its order with `Console.write`, as
`writeBytes` does today.

**Implementation note, 2026-12-14.** `Console.writeError` takes a `StringView`, and the bytes `StandardError.write`
is given need not be UTF-8, so it does not forward to it: it calls lib/std's `HostServices.writeErrorBytes`, a host
call (`ceesafe_host_write_error_bytes`) that writes the bytes as they are where `Console.writeError` writes them,
standard output flushed first. `Console.input()`, `output()` and `error()` are `HostServices` functions, as
`Console.flush()` is (hosted only). The impls are in `lib/std/streams.cee`, the interfaces in `lib/core/io.cee`.

### 2.4 The asynchronous interfaces, in lib/std

```ceesafe
public interface AsyncReader {
    async fn read(borrow this, into: SliceMut<u8>) -> Result<usize, AsyncError>;
    async fn readExact(borrow this, into: SliceMut<u8>) -> Result<bool, AsyncError> { … }
    async fn readToEnd(borrow this, out: borrow mut Vector<u8>) -> Result<usize, AsyncError> { … }
}

public interface AsyncWriter {
    async fn write(borrow this, bytes: Slice<u8>) -> Result<void, AsyncError>;
    async fn finish(borrow this) -> Result<void, AsyncError> => Ok(); // the amendment below
}
```

- **The receivers are `borrow this`**, as the socket types' `read`, `write` and `peek` take today
  (`lib/std/async.cee`, type-system.md §40.4): one task can read while another writes the same stream. A type whose
  state needs `mut` keeps it in a cell.
- **Implemented for** `AsyncTcpStream`, `AsyncUnixStream` and `AsyncVsockStream` (both, adopting their own `read`
  and `write`, §2.1), and `AsyncConsole`'s
  standard output (`AsyncWriter`, through a new empty `AsyncStandardOutput`). A file is read asynchronously through
  `AsyncFiles` functions today, which take a `borrow mut File`; an `AsyncFile` value is left to a later ADR (§4).
- `AsyncStreams.copy(from, to) -> Result<u64, AsyncError>`, as `Streams.copy`, and `AsyncStreams.pump(a, b)`, both
  directions at once until both ends close, the four application `pump`s' job.

**Implementation note, 2026-12-14.** The interfaces, the impls and `AsyncStreams.copy` are in
`lib/std/async_streams.cee`, and `AsyncConsole.output()` gives `AsyncStandardOutput`.

**Amendment, 2026-12-14, while implementing (the owner chose it: "Add finish()").** The applications' pumps pass a
half-close on (`to.shutdownWrite()` when `from` ends), which the `AsyncWriter` above had no method for, and a pump
that does not pass it on leaves a peer that waits for the end waiting for ever. `AsyncWriter` gains
`async fn finish(borrow this) -> Result<void, AsyncError>`, by default `Ok()` (standard output has no such end); the
three socket types implement it as their `shutdownWrite`. `AsyncStreams.pump<A, B>(a: borrow A, b: borrow B) ->
Result<void, AsyncError>`, each of `A` and `B` both an `AsyncReader` and an `AsyncWriter`, copies each direction until
its reader ends and then finishes the other side's writing; it returns when both have ended, and the first error
cancels the other direction and is the result.

### 2.5 Buffered adapters, in lib/std

- `BufferedReader<R: Reader>` (`BufferedReader.over(reader, capacity)`): implements `Reader`, and adds
  `readLine(line: borrow mut String) -> Result<bool, IoError>` (as `Console.readLine`: false at the end, `\r\n` or
  `\n` taken off, not UTF-8 `InvalidInput`) and `readUntil(byte, out: borrow mut Vector<u8>)`.
- `BufferedWriter<W: Writer>`: implements `Writer`; `flush` writes what it holds and flushes `W`. **Its drop
  writes what is left and ignores an error**, as `File`'s drop ignores the error from closing (§26.3); a program that
  must know calls `flush` first. `into(borrow …)` gives the inner writer back after a flush.
- The asynchronous ones, `AsyncBufferedReader<R: AsyncReader>` (with `readLine`) and `AsyncBufferedWriter`, the
  same way; the latter's drop cannot await, so it **panics in debug builds when dropped holding bytes**, and loses
  them otherwise. (Question 3.)

**Amendment, 2026-12-14, while implementing (the owner chose it: "borrow mut, no impls").** `AsyncReader` and
`AsyncWriter` take `borrow this`, so an adapter implementing them would keep its buffer in a cell and hold it across
an `await`, and two tasks using one adapter at once would panic. `AsyncBufferedReader` (`read`, `readUntil`,
`readLine`) and `AsyncBufferedWriter` (`write`, `flush`, and `finish`, which flushes and then finishes `W`) take
`borrow mut this` instead, which the compiler checks, and implement neither interface. Both adapters, synchronous and
asynchronous, hold their stream by value, so it is an unscoped type: a socket, a file, a pipe, not a `SliceReader`
(N0274), whose bytes are in memory already. `into` is `inner()`, which lends the stream; the field cannot be taken out
of a value with a drop. The debug-build panic of §2.5 is a `debugAssert` in the drop. The adapters are in
`lib/std/buffered.cee`.

### 2.6 Names that stay

Every existing method keeps its name and meaning: a type's own `read` and `write` are what the impl adopts (§2.1),
so a direct call `f.read(…)` and a call through `R: Reader` reach the same function. Code that names a type is unchanged; code that wants any
stream names the interface.

## 3. Consequences

- One `readExact`, `readToEnd`, `copy` and line reader for every stream; TLS, compression and framing layers can
  take `R: AsyncReader` and stack.
- Static dispatch through type parameters (each instance calls the concrete method), `dyn` where a program mixes
  types at run time (a `Vector<Box<dyn Writer>>` of log sinks).
- `ByteAppender` (ADR 0217) is not replaced: it builds text in memory. ADR 0350's formatting writes to a `Writer`.
- type-system.md §26.3 (the interfaces, the standard streams), §40.4 (the async ones), the guide's I/O chapter, the
  API pages.

### Tests (proposed)

- run-pass, native with `--check-leaks` and interpreted: each implementation read and written through the interface
  and through `dyn`; `readExact` filled, short and at the end; `readToEnd` across several reads; `Streams.copy` from
  a `SliceReader` to a `Vector<u8>` and from a file to a file, compared with the source; `BufferedReader.readLine`
  over `\n`, `\r\n`, a last line without one and invalid UTF-8; `BufferedWriter`'s drop writing the rest.
- Async: `copy` and `pump` over a pair of `AsyncTcpStream`s and of `AsyncUnixStream`s on the loopback, against the
  bytes sent; the reactors as ADR 0347's tests ran them (epoll, one-shot, poll, io_uring) on Linux.
- A fault sweep of `readToEnd` and the buffered adapters (`tools/fault_sweep.py`): every failed allocation an
  `OutOfMemory`, no leak.

## 4. Not in this ADR

- Seeking (`Seek`), positional reads (`readAt`) and memory-mapped readers: `File` keeps its own; an interface later
  if a second implementation needs one.
- An `AsyncFile` value with its own position, and async `File` reading through the interfaces.
- Compression and TLS as readers and writers (`Inflater` as a `Reader` over a `Reader`): each library's own ADR,
  once these exist.
- Typed reads (`readU32Be`, varints): wanted by 10 helpers, but they are framing, not streams; a `ByteReader`
  extension later, if the owner wants it (question 4).

## 5. Questions for the owner

1. **Names**: `Reader`/`Writer` and `AsyncReader`/`AsyncWriter` (recommended: short, and lib/ has none of the
   four), or `ByteReader`/`ByteWriter`?
2. **lib/core for the synchronous pair** (recommended, so the kernel uses them), or lib/std only?
3. **An async buffered writer dropped with bytes**: a debug-build panic and loss otherwise (recommended), or no
   `AsyncBufferedWriter` until the language can await in a drop?
4. **Typed reads** (`readU16Be` … `readU64Le` on `Reader`, as default methods): in this ADR, or later (recommended)?
5. **Order**: §2.1's two checker changes first, released alone (recommended: the second is a defect fix
   regardless), then the synchronous half, then the asynchronous half; or one release?
6. **§2.1's rule** (an impl adopts a method of the same exact signature) as recommended, or instead rename the
   types' own methods so an impl can declare `read` (breaks every caller), or allow an impl method to repeat a
   type's own method name (two methods of one name on one type)?

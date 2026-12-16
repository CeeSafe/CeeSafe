# ADR 0365 — Whole-file work in a task: `AsyncFiles.readText`, `writeText`, `list` and the rest

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/async`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for the
  owner are §6.
- Scope: lib/std/async.cee (`AsyncFiles`' whole-file and path operations, `AsyncConsole.writeErrorLine`),
  src/nir/effect_check.cee (N0295's message names what a task uses instead), type-system.md §40.4, spec/api/std.md,
  guide/async.md, guide/for-agents.md, the corpus. No change to the language, the runtime or the C backend.

## 1. Context

1. The port's gap: "an `async fn` can't read or write a file, nor write to the console, even on a path that never
   runs (N0295)". A web handler reads files all the time (the Inertia root view, the Vite manifest, `.env`,
   `storage/`), and an async `@test fn` reads fixtures. The port copies what it needs out of the request and calls
   `Async.blocking(closure)` around synchronous `File` code (src/inertia.cee's `prepare`).
2. Most of it was already there. `AsyncConsole` (type-system.md §40.4) writes to standard output and standard error
   from a task: `write`, `writeLine`, `writeError`, and `output()` as an `AsyncWriter`. `AsyncFiles` has had the open
   file's operations since ADR 0078 and later: `open`, `openRegular`, `create`, `openReadWrite`, `openOrCreate`,
   `createNew`, `read`, `write`, `readAt`, `writeAt`, `length`, `setLength`, `syncData`, `syncAll`, `rename`,
   `syncDirectory`, `modified`, `kind`, each on a worker thread through `Async.blocking` (ADR 0094's pool), which is the
   right place: a regular file is always "ready" to the reactor, so readiness cannot be waited for.
3. What was missing is the shape a handler wants: the whole file at a path, as text or bytes, in one call, and the
   path operations (does it exist, what is it, list a directory, remove, make a directory). With only `open` and
   `read`, reading a file is a loop over a buffer the program sizes itself, so the port reached for `File` in a
   closure. lib/std has no whole-file read on the synchronous side either: `HostServices.readAll` is private.
4. N0295's message said what is wrong ("it does console I/O", "it does file or socket I/O") and not what to write,
   so the reader of the error did not learn that `AsyncConsole` and `AsyncFiles` exist.
5. The port's other half, "`borrow web_http.Request` isn't `Share`, so `Async.blocking` can't read it on a worker
   thread (N0334)", is web_http's: a request that holds a `Cell` or an `Rc` cannot be read from two threads at once,
   and N0334 is right to refuse it. With the operations below, a handler no longer needs `Async.blocking` to read a
   file, so it no longer needs to lend the request to another thread.

## 2. Decision

```ceesafe
async fn rootView(config: borrow Config) -> Result<String, AsyncError> {
    let manifest = await AsyncFiles.readText(config.manifestPath.view())?;
    if (!(await AsyncFiles.exists("storage/framework/down")?)) {
        await AsyncFiles.appendText("storage/logs/app.log", "served the root view\n")?;
    }
    return Ok(manifest);
}
```

1. **Reads.** `await AsyncFiles.readBytes(path)` is the whole regular file, `Result<Vector<u8>, AsyncError>`, and
   `readText(path)` the same as a `String`, `Io(InvalidInput)` if it is not UTF-8 (the string takes the bytes'
   buffer). The file is opened with `openRegular`: a directory is `Io(IsDirectory)`, a FIFO, device or socket
   `Io(InvalidInput)`, since a read that may never end would hold a worker thread for ever. It is read a mebibyte a
   step, each step one `Async.blocking` call, and the task's cancellation is looked at between steps: a cancelled
   read of a large file stops at the next step boundary, the file closed and the bytes dropped. A failed allocation is
   `Io(OutOfMemory)`.
2. **Writes.** `writeBytes(path, bytes)` and `writeText(path, text)` create or truncate the file and write all of it;
   `appendBytes` and `appendText` open it with `File.openAppend` (created if missing, each write at the end). Each is
   one `Async.blocking` call: a cancelled task does not start it, and once started it finishes, so cancellation never
   leaves a half-written file behind this call. Neither is atomic for a reader; the documentation says to write
   another name and `rename`.
3. **Paths.** `exists(path)`, `pathKind(path)` (`PathKind?`), `pathModified(path)`, `status(path)` (`FileStatus`,
   ADR 0299; `Io(Unsupported)` where `File.status` is), `list(path)` (sorted names), `remove(path)`,
   `createDirectory(path)` and `removeDirectory(path)`: the synchronous calls of the same meaning, each one
   `Async.blocking` call that starts only if the task is not cancelled. `pathKind` and `pathModified` are named so
   beside the existing `kind` and `modified`, which they call; the old names stay.
4. **The console.** `AsyncConsole` already covers console output; this adds `writeErrorLine(text)`, the missing
   fourth of `write`, `writeLine`, `writeError`. Interpolation stays as ADR 0352 §4 left it: `String.format($"…")`,
   then `writeLine(text.view())`.
5. **N0295 says what to use.** When an async fn or async closure does console I/O, the message ends "; a task writes
   to the console with 'AsyncConsole' (type-system.md §40.4)"; for file or socket I/O, "; a task uses 'AsyncFiles' for
   files, 'AsyncTcpStream' for sockets, or 'Async.blocking' (type-system.md §40.4)". The code and the position are
   unchanged.

## 3. Consequences

- A handler or an async `@test fn` reads, writes and lists files in a few awaits, without a closure, without
  `Async.blocking`, and without lending anything to another thread.
- Every operation uses ADR 0094's blocking pool, as `AsyncFiles` already did: a worker thread per concurrent file
  call, up to the pool's size, then the calls queue. A server that reads many large files at once is bounded by the
  pool, not by the reactor.
- No new diagnostic code; N0295's message is longer.
- The interpreter runs all of it (its `Async.blocking` runs the closure at once); `status` is `Io(Unsupported)` there,
  as `File.status` is.

## 4. Options not taken

- **io_uring (Linux) or overlapped I/O (Windows) on the reactor.** True asynchronous file I/O, without a thread per
  call. It is a runtime of its own per system, and macOS and the BSDs have no equivalent for regular files; the pool
  works everywhere. The operations' signatures do not depend on how they run, so a later ADR can move them.
- **Letting an async fn call `File` (dropping N0295 for files).** A read from a network file system or a slow disk
  blocks the executor's thread and every task on it; §40.1's rule is the language's promise.
- **Cancelling a write in the middle.** A write cut between chunks leaves a truncated file that looks complete to the
  next reader; finishing it is the smaller surprise.
- **A synchronous `File.readText` at the same time.** The gap is the async one; a synchronous whole-file read is a
  separate, smaller question (§6.3).

## 5. Tests

- run-pass `adr0365-async-files-whole.cee`, natively and with `--interp`: `writeText`, `appendText`, `readText`,
  `readBytes`, `exists`, `pathKind`, `status`, `list`, `remove`, `createDirectory`, `removeDirectory`; `InvalidInput`
  for bytes that are not UTF-8, `IsDirectory` for a directory, `NotFound` after removal; a task cancelled by a
  sibling's error starts no write.
- check-fail `adr0365-blocking-in-task.cee`: `File.create` and `Console.writeLine` in an async fn are N0295.

## 6. Questions for the owner

1. Are writes, once started, finished rather than cut by cancellation (§2.2)? Yes or no.
2. Are the new path calls named `pathKind`/`pathModified` beside the existing `kind`/`modified` acceptable, or should
   one pair go? Keep or rename.
3. Should lib/std also get synchronous `File.readText`/`writeText` (§4)? Yes or no.

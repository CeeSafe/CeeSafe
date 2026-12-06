# ADR 0323 — An ordered sync: `File.syncDataOrdered`

- Status: **Accepted** by the owner, 2026-12-06 ("I accept ADR 0323 as written"), §4's questions as proposed. Extends
  ADR 0075 §2.1 (durable files: `syncData`, `syncAll`). No language
  change.
- Raised by CosmoStack (`~/dev/CeeSafeApps/cosmostack`, docs/DURABILITY.md): its redo log syncs at every group of
  commits, and a client's commit is acknowledged only after the sync. On Apple systems `syncData` is `F_FULLFSYNC`,
  which flushes the drive's cache: 7.7 ms a commit on an Apple-silicon Mac's internal SSD (one session, single-row
  INSERTs), against 0.10 ms without the log. lib/std has no cheaper sync that still keeps the log consistent after a
  power loss.
- Scope: the `File` builtin's method (the checker, the C backend, the interpreter); the hosted runtime
  (`ceesafe_rt_io.c`, `ceesafe_fd_sync`); `rt.h`; type-system.md §26.3 (ADR 0075's list); lib/std's `AsyncFiles`;
  the corpus.

## 1. Context

- What each system's sync promises:
  - macOS, iOS: `fsync` hands the data to the drive but does not flush the drive's cache, nor order the writes: after
    a power loss, a later write may be on the medium and an earlier one not. `fcntl(F_FULLFSYNC)` flushes the cache
    (all of it: milliseconds on internal SSDs). `fcntl(F_BARRIERFSYNC)` (macOS 10.15, iOS 13) is `fsync` plus an I/O
    barrier: the writes before it reach the medium before any write after it. Apple's guidance for databases is
    `F_BARRIERFSYNC` for ordering, `F_FULLFSYNC` only where each write must be on the medium before going on. SQLite
    uses `fsync` unless `PRAGMA fullfsync` (so it is not ordered against a power loss by default).
  - Measured on an Apple-silicon Mac's internal SSD (APFS), 500 appends of 100 bytes, each synced: `fsync` 27 µs,
    `F_BARRIERFSYNC` 378 µs, `F_FULLFSYNC` 4,576 µs.
  - Linux: `fdatasync` / `fsync` flush the drive's cache (a FLUSH / FUA request) on file systems with barriers
    (ext4, XFS, btrfs by default).
  - Windows: `FlushFileBuffers` flushes the drive's cache.
- A log with a checksum per record (CosmoStack's: length, CRC-32C, LSN) is consistent after any crash as long as no
  later write reaches the medium before an earlier one: recovery stops at the first record that is not whole, and
  every record before it is what was written. A power loss with only ordering then loses the last commits, never
  corrupts the log. A process crash or a kernel panic loses nothing that `fsync` handed to the drive.
- So a server can offer what SQL Server, PostgreSQL and SQLite offer: full durability (`syncData`), and a middle
  level that survives process and system crashes completely and a power loss up to the last few writes, at a
  fraction of the cost on Apple systems (and the same cost elsewhere).

## 2. Decision

```ceesafe
var log = File.openAppend(path)?;
log.write(records.view())?;
log.syncDataOrdered()?;   // durable against a crash of the process or the system; ordered against a power loss
```

- **`f.syncDataOrdered() -> Result<void, IoError>`** (`borrow mut this`, as ADR 0075's syncs): when it returns, the
  file's data written before it (and the metadata needed to read it back) survives a crash of the process or of the
  operating system; after a power loss, data written before it may be lost only if all data written after it to the
  same file system is lost too (no later write reaches the medium before it). Where the system has no cheaper call
  that promises this, it is `syncData`: never weaker than that order.
- **The runtime**: `ceesafe_fd_sync(fd, 2)`:
  - Apple systems: `fcntl(F_BARRIERFSYNC)`; where the file system refuses it (`ENOTSUP`, `EINVAL`), `F_FULLFSYNC`, then
    `fsync`, as `syncData` falls back now.
  - Linux: `fdatasync`; other POSIX systems: `fsync`; Windows: `FlushFileBuffers` (the same as `syncData`).
  - After a failure the file's durable contents are unknown (§26.3), as for the other syncs.
- **The interpreter** calls the runtime's function, as for `syncData`.
- **lib/std**: `AsyncFiles.syncDataOrdered(mut file)`, beside `AsyncFiles.syncData`.

## 3. Consequences

- CosmoStack offers `COSMOKVD_LOG_SYNC=normal` (its default on Apple systems, as SQLite's): each group of commits
  `syncDataOrdered`, `full` keeping `syncData` for those that need every acknowledged commit to survive a power loss.
- Nothing changes for code that calls `syncData` or `syncAll`.

## 4. Questions for the owner

1. `f.syncDataOrdered()` as §2: `F_BARRIERFSYNC` on Apple systems, the same as `syncData` elsewhere; the name says
   what it promises (ordered against a power loss) rather than how. (Proposed: yes.)
2. Or, instead of a method, a parameter: `f.syncData(SyncLevel.Ordered)` with `SyncLevel.Full` the default. (Proposed:
   no: ADR 0075's `syncData()` stays as it is, and a second method is found beside it in the reference.)

## 5. Testing

- The corpus: a run-pass that writes, `syncDataOrdered`s and reads back a file; compiled and interpreted.
- On this Mac (APFS, internal SSD): 500 appends of 100 bytes, each synced: `syncData` against `syncDataOrdered`
  (§1's measurement through C: 4.6 ms against 0.38 ms per sync).
- CosmoStack: its commit benchmark with `normal` against `full`; its crash test (W3: SIGKILL during a write load)
  under `normal`.

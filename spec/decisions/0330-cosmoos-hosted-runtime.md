# ADR 0330 — The hosted runtime on CosmoOS again: what its libc lacks is `Unsupported`, and a check keeps it so

- Status: **Accepted** by the owner, 2026-12-08 ("I accept ADR 0330 as written"). Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`): its `cosmoengine`, CosmoOS roadmap
  2.0 VM3 (the owner's choice, 2026-12-07), is a hosted CeeSafe program on CosmoOS, and with ceesafec 0.95.65 to
  0.95.68 the runtime's C does not compile against CosmoOS's libc.
- Scope:
  - `runtime/hosted/ceesafe_rt_io.c` and `runtime/hosted/ceesafe_rt_async.c` (CosmoOS branches;
    `src/library/runtime.cee` regenerated);
  - `spec/profiles.md` §2.2 (what the CosmoOS user profile supports, updated to this);
  - `integrations/cosmoos/` (a compile check of the runtime against a CosmoOS checkout).
  - No language, checker, emitter or library API change. `lib/std` already says `Unsupported` on CosmoOS where this
    ADR makes the runtime say it (ADR 0299 §2.6, `lib/std/fs.cee`).

## 1. Context

- **The profile exists.** `spec/profiles.md` §2 designs the CosmoOS user profile, and C1 to C3 implemented it in the
  hosted runtime behind `CEE_COSMOOS` (set by `integrations/cosmoos`): CosmoOS's `USER_CFLAGS`, its `crt0.o`,
  `libc.a` and `userland/user.ld`; threads and mutexes on `cosmo_thread_*` and `cosmo_mutex_*`; files, TCP, spawn.
  Its policy L1: the runtime calls only public libc functions.
- **It no longer compiles.** Compiling `runtime/hosted/` at `9a9f46a3` (0.95.68) with CosmoOS's `USER_CFLAGS` and
  `-DCEE_COSMOOS`, against CosmoOS `42ef2559`'s libc, run 2026-12-07:
  - `ceesafe_rt_core.c`, `ceesafe_rt_hosted.c`, `ceesafe_rt_thread.c`: clean.
  - `ceesafe_rt_io.c`: two missing headers (`sys/statvfs.h`, `sys/uio.h`), then 91 errors in 36 functions.
  - `ceesafe_rt_async.c`: `setjmp.h` missing (ADR 0175's isolation), then 10 errors.
- **Why.** Features since C3 were written for POSIX and Windows and never built for CosmoOS: the `*at` walks
  (ADR 0299), file locks, `statvfs`, positional I/O (ADR 0075), `utimensat`, `MSG_PEEK`, the clock's `settime`
  (ADR 0311), isolation's `setjmp` (ADR 0175). Nothing builds the runtime for CosmoOS in CI, so nothing failed.
- **What CosmoOS's libc is** (its `libc/include`, CosmoOS `42ef2559`): `open` without `O_CLOEXEC`; no `fcntl`,
  `pread`, `pwrite`, `ftruncate`, `openat`, `fstatat`, `statvfs`, `readv`, `setjmp`; `struct stat` carries the type
  as `st_type` (a `DT_*` value, `S_ISREG(st_type)`) and times as `st_mtime_ns` and `st_ctime_ns`; `chown`, `chmod`,
  `symlink`, `readlink`, `link`, `rename`, `fsync` exist. Its kernel has no system call for the missing ones either
  (`kernel/include/uapi/cosmo/syscall.h`), so no libc function could be added for them without kernel work.
- **Descriptors are not inherited implicitly** on CosmoOS: `spawn` passes the handles it is given, 0, 1 and 2 by
  default (`libc/include/spawn.h`; CosmoOS `docs/kernel/process/architecture.md`, "nothing is inherited
  implicitly"). Every CosmoOS descriptor already has `O_CLOEXEC`'s meaning.

## 2. Proposal

### 2.1 The rule

On CosmoOS (`CEE_COSMOOS`), each runtime function the libc cannot serve does one of three things, chosen by
whether CosmoOS can give the same meaning:

1. **The same meaning, by CosmoOS's own means.** It is implemented with what the libc has.
2. **The same meaning, emulated**, where CeeSafe's own guarantees make the emulation exact.
3. **`Unsupported`** (`EOPNOTSUPP`, which `ceesafe_io_kind` maps to `IoError.Unsupported`; CosmoOS defines it),
   never a weaker behaviour silently: a lock that does not lock, a walk that follows links, a status with invented
   fields.

### 2.2 Per feature

| Feature (runtime functions) | On CosmoOS | Why |
|---|---|---|
| `O_CLOEXEC` on opens (`ceesafe_file_open`, `_with`) | omitted | every descriptor already has its meaning (§1) |
| `File.openRegular`'s `O_NONBLOCK` (ADR 0078) | kept, not cleared | it is there so that opening a FIFO never waits; a regular file's read never waits, and there is no `fcntl` to clear it with |
| File type (`ceesafe_io_kind`, `cee_fs_kind`) | from `st_type` (`S_ISREG` and the rest take it) | the same information, another field |
| Times (`ceesafe_host_modified`, `_file_modified`, `cee_fs_fill`) | `st_mtime_ns`, `st_ctime_ns` | nanoseconds, as POSIX's `st_mtim` |
| Block count, block size, device number (`cee_fs_fill`) | 0, the length, 0 | `FileMetadata`'s documented "not known" values (`lib/std/fs.cee`) |
| Positional read and write (`ceesafe_fd_read_at`, `_write_at`) | `lseek` to the offset, `read`/`write`, `lseek` back | exact: `readAt` and `writeAt` take `borrow mut this` (ADR 0075 §2.1), so nothing else uses the descriptor meanwhile; a descriptor shared with another process is the documented exception |
| Length (`ceesafe_fd_set_length`), punching holes | `Unsupported` | CosmoOS has no truncate |
| File locks (`cee_host_lock`, `ceesafe_host_file_test_lock`) | `Unsupported` | no `fcntl`; a lock that does not exclude is worse than none |
| Free space (`ceesafe_host_space`, `ceesafe_host_fs_volume`) | `Unsupported` | no `statvfs` |
| Link-safe walks (`cee_fs_walk_open`, `cee_fs_walk_dir`, `cee_fs_at`, and the `ceesafe_host_fs_*` operations built on them: status, entries, unlink, mkdir, rename, link, symlink, readlink, chown, chmod, utimes) | `Unsupported` | they promise not to follow a link anywhere in the path (ADR 0299), which needs `openat` with `O_NOFOLLOW`; following it silently is exactly what §2.1 forbids. The path-based `File` and directory calls that do not make that promise keep working |
| A file's times by descriptor (`ceesafe_host_file_utimes`), copies with clone (`ceesafe_host_fs_copy`) | `Unsupported` | no `futimens`; no clone |
| Directory sync (`ceesafe_host_dir_sync`) | `fsync` of the directory's descriptor | CosmoOS's `fsync` takes any handle |
| Setting the clock (`ceesafe_clock_set`) | `Unsupported` | no `clock_settime` |
| Peeking at a socket (`ceesafe_async_peek`) | `Unsupported` | no `MSG_PEEK`; async sockets are already `ENOSYS` on CosmoOS (profiles.md §2.2) |
| Missing errno values (`ENOTSUP`, `ELOOP`, `ENFILE`, ...) | defined to CosmoOS's value where it has one, else left out of the mapping | an errno CosmoOS never returns needs no case |

Six places tested `S_ISREG`, `S_ISDIR` or `S_ISLNK` on `st_mode`. CosmoOS's macros take the record's type,
`st_type` (its `sys/stat.h`), so those compiled there and asked the wrong question: a latent bug, not a compile
error. They test `CEE_ST_FMT(st)` now, which is `st_type` on CosmoOS and `st_mode` elsewhere, as the two older
CosmoOS branches in the file already did.

### 2.3 Isolation without `setjmp` (`ceesafe_rt_async.c`)

ADR 0175 lets a trap in an isolated task leave through the executor with `longjmp`, so the rest of the program goes
on. CosmoOS's libc has no `setjmp`. On CosmoOS a trap in an isolated task **ends the process**, as a trap anywhere
else does, with the trap's message. Isolation's other guarantees (the task's own budget and its cancellation) are
unchanged. `spec/profiles.md` §2.2 says so.

### 2.4 Keeping it compiling

`integrations/cosmoos/rt_check.py --cosmoos PATH` compiles every `runtime/hosted/` file a CosmoOS program can use
(core, hosted, io, thread, async) with that checkout's `USER_CFLAGS` and `-DCEE_COSMOOS`, for x86-64 and AArch64,
and fails on any error. It needs a CosmoOS checkout, as C1 to C9 do. The contract suite runs it when `COSMOOS` names
one; CI runs it with a checkout of CosmoOS at a recorded commit, if the owner agrees (§6).

## 3. Alternatives considered

- **Add the POSIX functions to CosmoOS's libc.** New C in CosmoOS, which its CeeSafe rule forbids, and most need
  kernel calls CosmoOS does not have.
- **Target CosmoOS's musl (its Linux personality).** Richer POSIX, but not native CosmoOS: `spec/profiles.md` §2.3
  keeps it as a later option (OD-16).
- **Stubs that succeed.** A lock that does nothing or a walk that follows links would let programs run and be wrong.

## 4. Not in this ADR

- A `--target cosmoos` for `ceesafec build`. The build still goes through `integrations/cosmoos` (its flags, crt0,
  libc and link), as profiles.md says.
- Asynchronous sockets on CosmoOS: they need a non-blocking descriptor CosmoOS does not have (ADR 0040).

## 5. Testing

Run 2026-12-07/08 (the worktree at `9a9f46a3` plus this change, its `out/ceesafec`):

- The five runtime files (`ceesafe_rt_core`, `_hosted`, `_io`, `_thread`, `_async`) against CosmoOS `42ef2559`'s
  libc with its debug `USER_CFLAGS` (`-Werror`) and `-DCEE_COSMOOS`: 0 errors on x86-64 and on AArch64 (before: 91
  and 10, and two and one missing headers).
- CeeVM's `tools/test-cosmoos.py`: `cosmoengine` (CeeVM's x86 VMM for CosmoOS, a hosted CeeSafe program with
  `cosmovmm`) built with this compiler, linked against CosmoOS's `crt0.o` and `libc.a` with no undefined symbol, and
  booted: `COSMOENGINE: PASS` in QEMU (x86-64, nested SVM under TCG) and under Hyper-V with nested VT-x (an Intel
  i7-8700B), its guest's line exact after 49 exits.

To run:

- `integrations/cosmoos/rt_check.py` against CosmoOS `42ef2559`, both architectures: no error.
- `integrations/cosmoos/c1.py --arch x86_64 --corpus` and `--arch aarch64 --corpus`: the corpus programs pass in
  the guest, but those already listed as skipped (async sockets).
- `integrations/cosmoos/c3.py` (files, sockets, processes).
- CeeVM's `tools/test-cosmoos.py`: `cosmoengine --selftest` in a CosmoOS guest prints `COSMOENGINE: PASS`.
- The contract suite, unchanged for every other target.

## 6. Questions for the owner

1. Accept §2.2's table, in particular the link-safe walks as `Unsupported` on CosmoOS rather than emulated with
   plain paths? **Answered by the acceptance: yes, as written.**
2. May CeeSafe's CI check out CosmoOS (at a commit recorded in the repository) to run §2.4's check? Open: until it
   is answered, the check runs in the contract suite when `COSMOOS` names a checkout.

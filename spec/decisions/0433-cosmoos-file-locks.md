# ADR 0433 — File locks on CosmoOS

- Status: **Accepted**, 2026-12-22.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`, `research/FLEET-PLAN.md`, F4): its host agent, its catalogue of virtual
  machines, every running machine and the fleet's center hold a lock on a file, so that two programs never work on
  one machine and a program that died holds nothing. On CosmoOS `f.lock`, `f.tryLock`, `f.testLock` and `f.unlock`
  answered `Unsupported`.
- Scope: the CosmoOS branches of `cee_host_lock` and `ceesafe_host_file_test_lock` in
  `runtime/hosted/ceesafe_rt_io.c`; `spec/profiles.md` §2.2; a word in type-system.md §26.3 and in `FileLocks`'s
  description (`lib/std/host.cee`); `integrations/cosmoos/c1.py --locks`. No change to the language, the checker,
  the emitter or the library's API, nor on any other host.

## 1. Context

ADR 0330 made file locks `Unsupported` on CosmoOS: it has no `fcntl` locks, and a lock that does not exclude is worse
than none. CosmoOS gains a call of its own, `SYS_file_lock` (123; its backlog VFS-13, merged with this decision:
CosmoOS #612): advisory locks on ranges of a regular file's bytes, shared or exclusive, owned by the open file. That
is what `FileLocks` asks of a POSIX system that has open-file-description locks (ADR 0220), so nothing has to be
emulated.

## 2. Decision

### 2.1 The calls

`cee_host_lock(fd, kind, wait, start, length)` is `SYS_file_lock(fd, kind | (wait ? 4 : 0), start, length)`: `kind`
is the kernel's own number (0 unlock, 1 shared, 2 exclusive). The kernel's 0 is done; `EAGAIN` without `wait` is the
conflict (1); any other error is the kernel's.

`ceesafe_host_file_test_lock(file, kind, start, length)` is the same call with 8 added: the kernel answers 0, or the
kind of another open file's lock in the way, 2 if any of them is exclusive, else 1. That is this function's answer
as it stands.

The call is made by its number, as `SYS_setsockopt` is (ADR 0358), so the runtime builds against CosmoOS headers
from before the call. A kernel from before it answers `ENOSYS`, which is `Unsupported`, as before: a program never
believes it holds a lock that the system does not have.

### 2.2 What a program sees

As on Linux with open-file-description locks, since the kernel's rules are those:

- The lock is the `File`'s. Another `File` of the same file, in the same program too, is another holder. Dropping the
  `File` gives its locks up, and a program that ends or is killed holds nothing.
- A lock over bytes the `File` holds replaces its lock on them, and an unlock inside a lock cuts it in two. A
  conversion that meets another holder's lock changes nothing (ADR 0234 §2.3).
- A shared lock on a `File` not open for reading, or an exclusive one on a `File` not open for writing, is
  `BadDescriptor`.
- `testLock` does not count the `File`'s own locks.
- `CEESAFE_LOCK_RULES` (ADR 0256) checks a call before the system sees it, as on every host.

### 2.3 Where CosmoOS differs

- Only a regular file can be locked: a directory, a device or a pipe is `InvalidInput`.
- The kernel detects no deadlock (nor does Linux for these locks), and does not queue waiters in order.
- The Linux personality's programs do not see these locks: its `fcntl` locks are still refused (CosmoOS's USR-10).
  A CeeSafe program on CosmoOS is a native one, so two CeeSafe programs always agree.

## 3. Alternatives

- **A lock file made with `createNew`, or a held socket name.** Both stay when their holder dies, so the next holder
  must remove what it only believes is dead, and two that do so at once both hold it. CeeVM's plan tried the socket
  name and gave it up for that.
- **Wait for CosmoOS's `fcntl`.** The Linux personality's locks are another unit there, and classic `F_SETLK` is
  owned by the process, which is the weaker rule ADR 0220 takes only where it must.
- **Name the call through CosmoOS's header (`SYS_file_lock`) and compile the branch only where it is defined**, as
  `File.setLength` does (ADR 0432 §2.6). That needs a libc function to call; here there is none, and the number with
  `ENOSYS` serves old headers and old kernels alike.

## 4. Testing

In a CosmoOS guest under QEMU (x86-64, CosmoOS's `file-locks` branch, its #612, since merged), 2026-12-22:

- `integrations/cosmoos/c1.py --arch x86_64 --cosmoos <that checkout> --corpus --only '^file-lock' --locks`:
  - `c1/ceesafe-locks.cee`: two `File`s of one program conflict; `testLock` names `Exclusive` and `Shared` and does
    not count the `File`'s own lock; an unlock inside a lock cuts it; a conversion that meets another `File`'s lock
    changes nothing, and one that meets nothing is made; a `File` open for reading shares and is `BadDescriptor` for
    an exclusive lock; a dropped `File` holds nothing. The same program built for macOS prints the same 19 lines.
  - The corpus's `file-locks`: the portable contract, its errors, and a lock waited for that another thread's `File`
    holds. The corpus's other lock programs need an environment variable or the test runner and are not run there.
- The same `ceesafe-locks` in a guest of CosmoOS's main (`f5be42a0`), which has no such call: the first lock is
  `Unsupported` ("Operation not supported"), as before this decision.
- On macOS, where nothing changed: `tools/file_lock_check.py`, 0 problems.
- `integrations/cosmoos/rt_check.py`: the runtime compiles with CosmoOS's flags for x86-64 and AArch64.

Not tested: locks between two CeeSafe processes in the guest (CosmoOS's own `locktest` does that with the kernel's
call), AArch64 in a guest, and a kernel that reuses number 123 for something else, which cannot be told apart.

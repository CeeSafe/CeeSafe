# ADR 0436 — A thread's stack is at least 512 KiB

- Status: **Accepted**, 2026-12-23 (proposed 2026-12-22); **implemented** and released in ceesafec 0.95.121.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`, `research/FLEET-PLAN.md`, F4): its host agent on CosmoOS ended with a
  fault (a write to an address with nothing mapped) whenever one of its threads made a virtual machine, and again at
  each restart, when a thread took the work up. The same program runs on macOS.
- Scope: `ceesafe_thread_start` and `ceesafe_thread_service` in `runtime/hosted/ceesafe_rt_thread.c`, through
  which every thread that runs a program's code is started;
  `spec/c-backend.md` §4.3 and a line in type-system.md §38.5; the corpus's `run-pass/thread-stack.cee`. No change to
  the language, the checker, the emitter or the library's API, and none to what a thread gets on macOS, Windows,
  glibc, FreeBSD or Android.

## 1. Context

The runtime started every thread with the system's default stack. That default is 8 MiB with glibc, 2 MiB on
FreeBSD, 1 MiB on Windows and Android, 512 KiB on macOS and iOS, 128 KiB with musl, and **64 KiB on CosmoOS**
(`cosmo_thread_start` with a size of 0), with one guard page below it.

Nothing in CeeSafe is written for 64 KiB. lib/std's own `HostServices.readAll`, which reads a child's captured
output, has a buffer of 64 KiB in its frame: called on a CosmoOS thread it writes below the stack, and past the
guard, which is one page where the buffer is sixteen. CeeVM has a function of the same shape, and its agent's work
goes through TLS, JSON and an ISO 9660 writer on one thread; which frame went over was not traced. The compiler's
own warning about frames (N0406, §4.1) starts at 256 KiB, a size it takes every stack to hold. Programs are written
and tested on hosts that give a thread 512 KiB or more, and a program that works there should not need another
shape for a smaller host.

## 2. Decision

1. **A thread the runtime starts has a stack of at least 512 KiB**: the threads of `Thread.spawn`, `Thread.both`
   and `Thread.service` (ADR 0182), and the runtime's own that run a program's code (`Async.blocking`'s,
   `Async.runWorkers`'). 512 KiB is the least any host gave before this decision where CeeSafe programs were tested
   with threads (macOS), so no program gets less than it had there.
2. **Where the system's default is that or more, nothing changes**: the thread is started as before, with the
   system's own attributes. The runtime asks for 512 KiB only where the default is less:
   - on CosmoOS, `cosmo_thread_start`'s size argument;
   - with POSIX threads, `pthread_attr_setstacksize` when a new attribute object's stack size reads less (musl). If
     the attributes cannot be made, read or changed, the thread starts with the system's default, as it did.
3. **The main thread is not this decision's**: its stack is the system's and the linker's (c-backend.md §1.1 for
   Windows). Nor are the runtime's threads that run none of a program's code (its DNS thread, its watchdogs).
4. The size is not a program's to choose. An option for it (`Thread.spawnWith`) can come when a program needs one.

On hosts that give memory when it is first touched, the larger stack is address space until then. Whether CosmoOS
fills an anonymous mapping at once was not looked at: if it does, a thread there holds 448 KiB more than it did.

## 3. Alternatives

- **Smaller frames**: lib/std's buffer from the heap, and CeeVM's. It mends two functions. The next frame of some
  tens of kilobytes, in a library or a program, fails the same way, and only on the hosts where it is hardest to
  see.
- **Raise CosmoOS's default.** It is CosmoOS's to choose for C programs written for it, and musl's 128 KiB would
  stay.
- **1 MiB or 8 MiB everywhere.** More than any tested program needed, and on macOS and Windows a change for
  programs that work.
- **A warning for frames over 64 KiB.** The compiler cannot know a call's depth, and the hosts' own stacks are not
  that small.

## 4. Testing

2026-12-22, with CosmoOS at its `a6a1da5f`:

- The corpus's `run-pass/thread-stack.cee`: threads from `Thread.spawn`, from `Thread.both` and from another thread
  each keep 200 KiB by value in one frame, three times a CosmoOS thread's default stack. On macOS it passes with and
  without this decision (512 KiB there); the whole corpus passes on macOS (`tools/run_corpus.py`).
- In a CosmoOS guest under QEMU (x86-64), `integrations/cosmoos/c1.py --arch x86_64 --corpus --only '^thread'`: the
  corpus's eight thread programs, `thread-stack` among them, give their expected output.
- CeeVM's host agent in a CosmoOS guest: built with ceesafec 0.95.120 it ends with a fault when a thread of it makes
  a virtual machine; built with this runtime it does not (`tools/test-fleet-4.py` in its repository).
- `integrations/cosmoos/rt_check.py`: the runtime compiles with CosmoOS's flags for x86-64 and AArch64.

Not tested: `thread-stack` itself in a guest without this decision (the agent's fault is the evidence there); musl
(no host with it here; the branch differs from glibc's and macOS's only in that the stack size is set); the stacks of
`Thread.service`'s and `Async.blocking`'s threads by tests of their own; AArch64 in a guest.

# ADR 0284 — Opting a process out of transparent huge pages

- Status: **Accepted** by the owner, 2026-11-30 (in cee-proxy's session, choosing "CeeSafe + release" for its finding
  F31), and released in ceesafec 0.95.35. Raised by cee-proxy's CEESAFE_FINDINGS F31
  (`~/dev/CeeSafeApps/cee-proxy/CEESAFE_FINDINGS.md`).
- Scope: lib/std `host.cee` (a new `ProcessMemory`), the hosted runtime (`ceesafe_rt_io.c`, `rt.h`), the
  interpreter, type-system.md §26.25, `spec/api/std.md`, guide/builtins.md, the corpus.

## 1. Context

- **CeeSafe.Web's `ConnectionServer` pre-spawns a task per worker,** and each task's frame is allocated whole at spawn.
  Its pages become resident only when they are first written (since F11 frames are not zeroed whole), so idle workers
  cost address space, not memory. cee-proxy runs 12 executors × 2 listeners × 1,024 workers of 78,896 bytes: about
  1.9 GB of address space, about 190 MB resident.
- **Linux's transparent huge pages break that** when the system's mode is `always`, as on Debian 12. khugepaged
  collapses any 2 MiB range of anonymous memory with at least `512 − max_ptes_none` pages in use, by default **one**,
  into a huge page. Every frame has its first page in use, and glibc's arena heaps hold the frames back to back, so
  one full khugepaged pass backs them all.
- **Measured** (cee-proxy 0.1.3, ceesafec 0.95.31, Debian 12, kernel 6.1, THP `always`, 2026-11-30): RSS 1.92 GB
  after 13 hours, 1.85 GB of it in the frames (`arena_walk.py`: 23,442 chunks of 78,896 bytes, about 77 KB of each
  resident). Restarted at 191 MB, it stayed near 205 MB with 4 MB of `AnonHugePages`, without regard to traffic,
  until khugepaged reached it. Then RSS and `AnonHugePages` rose together, the huge pages inside the frames' heap
  (215 → 306 MB in a minute). The same build's libraries on Ubuntu 24.04 (THP `madvise`) stay at 184 MB over 2 days.
- **The host's mode is not the program's to change,** and other services on the same host may want huge pages. The
  kernel offers a per-process opt-out: `prctl(PR_SET_THP_DISABLE, 1)` (Linux 3.15). CeeSafe cannot make that call:
  lib/std has no `prctl`, and a program may not reach C itself.

## 2. Decision

- **lib/std `ProcessMemory.disableTransparentHugePages() -> Result<bool, IoError>`**: `prctl(PR_SET_THP_DISABLE, 1)`
  on Linux (Android included), `Ok(true)`. Elsewhere `Ok(false)` and nothing changes: macOS, iOS and Windows have no
  transparent huge pages a process can opt out of, and FreeBSD's superpages have no per-process switch. A failure is
  the system's errno (`Other`).
- **The interpreter answers `Unsupported`**: its memory is its own process's, as with ADR 0104's limits.
- **The runtime never calls it by itself.** Huge pages are a gain for programs that use their memory densely. The
  program that keeps sparse, long-lived allocations knows it, and calls this once at start.

## 3. Options weighed

- **Frames from their own `mmap` with `madvise(MADV_NOHUGEPAGE)`** above a size. That would fix every program
  without a call, but it changes the allocator of every large frame on every target and costs a system call per
  spawn. It stays open if a second program needs it.
- **Spawning workers as connections need them** (CeeSafe.Web): fewer frames to back, but a different admission
  design. It is CeeSafe.Web's to decide, and it does not stop khugepaged from backing what is spawned.
- **A smaller worker limit** (cee-proxy's `--max-connections`) lowers the bound and does not remove the waste.

## 4. Consequences

- A server's resident memory no longer depends on the host's THP mode.
- A program that calls it loses huge pages for its dense memory too (larger TLB footprint). For a proxy that waits
  on sockets this is not measurable.
- Tests: corpus `run-pass/process-memory.cee` (the call answers, twice, and the second call answers the same).

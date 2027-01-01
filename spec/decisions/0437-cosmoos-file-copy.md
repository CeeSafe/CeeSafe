# ADR 0437 — `File.copy` on CosmoOS

- Status: **Accepted**, 2026-12-23 (proposed 2026-12-22); **implemented** and released in ceesafec 0.95.121.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`, `research/FLEET-PLAN.md`, F4): a virtual machine made from a template
  gets a copy of the template's disk (`File.clone`, and `File.copy` where that is `Unsupported`). On a CosmoOS host
  both were `Unsupported`, so no machine could be made from a template there.
- Scope: the CosmoOS branch of `ceesafe_host_fs_copy` in `runtime/hosted/ceesafe_rt_io.c`; `spec/profiles.md` §2.2;
  a word in `File.copy`'s description (`lib/std/host.cee`, type-system.md §26.3); `integrations/cosmoos/c1.py --copy`.
  No change to the language, the checker, the emitter or the library's API, nor on any other host.

## 1. Context

ADR 0303 gave `File.copy` three ways: a clone where the file system can, the kernel's own copy (`fcopyfile`,
`copy_file_range`), and reading and writing in blocks of 1 MiB. The runtime has them for macOS and Linux; on every
other POSIX host the function creates `to`, copies nothing, removes it and answers `Unsupported`. ADR 0303 says so
for Windows and FreeBSD ("a later step"). CosmoOS was not thought of: it compiles as a POSIX host and got that answer.

CosmoOS has no call that clones a file, none that copies one in its kernel, and none that finds a file's holes (its
`syscall.h` and its libc's headers, at its `a6a1da5f`).

## 2. Decision

1. **On CosmoOS `File.copy` reads and writes**, 1 MiB at a time, with ADR 0303's contract unchanged: `from` a
   regular file, a link not followed (`InvalidInput` otherwise); `to` must not exist (`AlreadyExists`) and is
   created as `File.create` creates a file; the bytes copied are the result; on any failure what was written at
   `to` is removed.
2. **Holes are not kept.** A sparse `from` becomes a `to` with its zeros written. On cosmofs a disk image of 10 GiB that holds 2 GiB takes 10 GiB as a copy, and the time to write
   them. A copy that skips blocks of zeros (a seek, and `File.setLength` at the end) is a later step, and needs
   CosmoOS's `SYS_ftruncate` (ADR 0432 §2.6).
3. **`File.clone` stays `Unsupported` on CosmoOS**, with nothing left at `to`, as on any file system that cannot
   clone.
4. FreeBSD and Windows stay ADR 0303's later step.

## 3. Alternatives

- **The copy in CeeVM**, by `read` and `write` from CeeSafe. It is what `File.copy` is for, and every program that
  copies a file on CosmoOS would write it again.
- **The read-and-write loop for every host that is not macOS or Linux.** It would give FreeBSD a copy that nobody
  here has run; ADR 0303 names `copy_file_range` for it.

## 4. Testing

In a CosmoOS guest under QEMU (x86-64, CosmoOS at its `a6a1da5f`), 2026-12-22:

- `integrations/cosmoos/c1.py --arch x86_64 --corpus --only '^thread-stack|^adr0303|^thread-both' --copy`: `c1/ceesafe-copy.cee` copies a file of 3 MiB and 123 bytes on
  `/tmp` and compares every byte; a second copy onto it is `AlreadyExists` and leaves it; a directory is
  `InvalidInput` and a missing file `NotFound`, with nothing left at `to`; `File.clone` is `Unsupported`; a thread
  copies as well.
- The corpus's `adr0303-file-clone-and-copy` passes there whether or not a copy is made (it accepts `Unsupported`),
  so it is not the evidence.
- The same `ceesafe-copy` on macOS prints the same lines but one: `File.clone` clones there (APFS).
- CeeVM's host agent in a CosmoOS guest makes a virtual machine from a template with it (a disk of 64 MiB), which
  it could not (`tools/test-fleet-4.py` in its repository).
- `integrations/cosmoos/rt_check.py`: the runtime compiles with CosmoOS's flags for x86-64 and AArch64.

Not tested: a copy that fails partway (a full disk), a file larger than the guest's memory file system holds
(64 MiB there), and AArch64 in a guest.

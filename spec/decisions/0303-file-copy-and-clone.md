# ADR 0303 — Copying a file, and cloning it where the file system can

- Status: **Accepted** by the owner, 2026-12-03 ("Accept as proposed"), its two questions as proposed; implemented
  for macOS and Linux, with Windows (and FreeBSD's copy) a later step: `Unsupported` there until then. Raised by
  CeeVM (`~/dev/CeeSafeApps/CeeVM`), a virtual machine manager written in CeeSafe: its snapshots and clones of a
  stopped VM copy the VM's disk images (tens of gigabytes), which on APFS (every Mac's system volume) a clone does at
  once and in no space until the copies differ. std had neither a copy nor a clone; CeeVM's Parallels import copies a
  disk by reading and writing it.
- Scope: the built-in `File`'s services (type-system.md, "Durable files"; the checker's file system services, which
  lib/std's `HostServices.clone` and `copy` carry out), the hosted runtime (`ceesafe_rt_io.c`: `ceesafe_host_fs_clone`,
  `ceesafe_host_fs_copy`), `rt.h`, the interpreter (`Unsupported` for both, as for ADR 0299's), `spec/api/std.md`, the
  corpus (run-pass/adr0303-file-clone-and-copy). No language change.

## 1. Context

What the systems offer:

- **macOS**: `clonefile(src, dst, CLONE_NOFOLLOW)` makes a copy-on-write clone on APFS (`ENOTSUP` elsewhere: HFS+,
  FAT, network volumes); `fcopyfile(..., COPYFILE_CLONE)` clones where it can and copies where it cannot (also the
  extended attributes and ACL with `COPYFILE_ALL`; data only with `COPYFILE_DATA`).
- **Linux**: `ioctl(dst, FICLONE, src)` clones on btrfs, XFS (reflink), bcachefs, OCFS2 (`EOPNOTSUPP` or `EXDEV`
  elsewhere); `copy_file_range` copies in the kernel (and clones on some file systems by itself).
- **Windows**: `FSCTL_DUPLICATE_EXTENTS_TO_FILE` clones on ReFS (and Dev Drive); `CopyFileExW` copies.
- **FreeBSD**: `copy_file_range` (14+); no clone on UFS or ZFS's default (ZFS block cloning, 2.2+, behind it).

A clone is not a copy a program can always have: a snapshot that would silently become a 60 GB copy is a different
operation from one that takes no time and no space, and the program should choose.

## 2. Decision

```ceesafe
File.clone("disk.img", "snapshots/1/disk.img")?;  // copy-on-write, at once; Unsupported where the file system cannot
File.copy("disk.img", "backup/disk.img")?;        // the bytes, cloned where the file system can, copied where not
```

- **`File.clone(from: StringView, to: StringView) -> Result<void, IoError>`**: `to` (which must not exist:
  `AlreadyExists`) becomes a copy-on-write clone of the regular file `from` (a directory or other is `InvalidInput`;
  a symbolic link is not followed, `from` naming one is `InvalidInput`). `Unsupported` where the file system cannot
  clone (or `from` and `to` are on different volumes): nothing is left at `to`. Its permissions are `from`'s.
  macOS: `clonefile(CLONE_NOFOLLOW | CLONE_NOOWNERCOPY)`; Linux: create `to`, `ioctl(FICLONE)`, remove it again
  on failure; Windows: `FSCTL_DUPLICATE_EXTENTS_TO_FILE` over the file's extents after setting its size and sparse
  flag as ReFS requires; FreeBSD: `Unsupported`.
- **`File.copy(from: StringView, to: StringView) -> Result<u64, IoError>`**: the bytes copied (the file's length).
  `to` must not exist. A clone where the file system can, else the data copied in the kernel where it can
  (`fcopyfile(COPYFILE_DATA | COPYFILE_CLONE)`, `copy_file_range`, `CopyFileExW`), else read and write in 1 MiB
  blocks. A sparse `from`'s holes stay holes where the system keeps them (`fcopyfile` and `copy_file_range` do).
  On failure what was written at `to` is removed. The data only: permissions as `File.create`'s.
- Neither waits on a task's thread for long: both are blocking calls, for `Async.blocking` in a task.

## 3. Alternatives

- **`File.copy` alone, cloning when it can.** The caller cannot tell an instant clone from an hour's copy before it
  starts, nor refuse the copy (a snapshot on a full disk must not fill it).
- **Cloning directories** (macOS `clonefile` does). Linux and Windows clone files only; a program walks the folder.
- **A copy with progress reports.** A later addition if a program shows one; `copy` returns when done.

## 4. Questions

1. Should `copy` keep `from`'s permissions (as `cp -p`)? Proposed: no, the data only, as `File.create` makes it.
2. Should `clone` across volumes fall back to `Unsupported` or `CrossDevice` (a new `IoError`)? Proposed:
   `Unsupported`, which callers already handle.

## 5. Testing

Done 2026-12-03:

- macOS 27 (APFS): run-pass/adr0303-file-clone-and-copy (a 3 MiB copy byte for byte, `AlreadyExists`, a clone left
  apart from its original by a write, directories `InvalidInput`), native and interpreted. A 1 GiB file of data
  cloned in 1.7 ms; the volume's free space fell by 1 GiB for the two files.
- Ubuntu 26.04 (arm64, the test on tmpfs, which cannot clone): the same test's C built with gcc: the copy (by
  `copy_file_range`), `clone` `Unsupported` with nothing left. `ceesafe_rt_io.c` compiles with gcc 15
  `-Wall -Wextra -Werror` and clang `-Wall -Wextra -Wcast-qual -Werror` (macOS).

Planned:

- macOS (APFS): `clone` of a 1 GiB file is done in under 50 ms and the volume's free space barely moves; writing to
  the clone leaves the original unchanged. `copy` of the same into a FAT disk image (no clone) copies it whole.
  `clone` onto the FAT image is `Unsupported` and leaves nothing.
- Linux: `clone` on btrfs succeeds; on ext4 `Unsupported`; `copy` everywhere.
- `to` existing is `AlreadyExists` for both; `from` a directory is `InvalidInput`.
- CeeVM: a snapshot of the Windows VM's 64 GiB disk in under a second.

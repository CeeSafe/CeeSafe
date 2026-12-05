# ADR 0309 — Giving a file's blocks back: `File.punchHole`

- Status: **Accepted** by the owner, 2026-12-05 ("Accept as proposed"), its question as proposed. Extends ADR 0075
  (durable files: `readAt`, `writeAt`, `setLength`). No language
  change.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`): a virtual machine's disk is a sparse file, which grows as the guest
  writes and never shrinks, even after the guest deletes its files. Guests say which blocks they no longer use (TRIM:
  virtio-blk's DISCARD, NVMe's Dataset Management "deallocate"); the engine should give those blocks back to the
  Mac's file system. lib/std has no call that does.
- Scope: the `File` builtin's method (the checker, the C backend, the interpreter); the hosted runtime
  (`ceesafe_rt_io.c`); `rt.h`; type-system.md (ADR 0075's list); the corpus.

## 1. Context

- Each system frees a range of a file's blocks, the range then reading as zeros and the length unchanged:
  - macOS: `fcntl(F_PUNCHHOLE, fpunchhole_t { fp_offset, fp_length })`, on APFS, the range a multiple of the file
    system's block size (`f_bsize`, 4096 on APFS); a file system without it, `ENOTSUP`.
  - Linux: `fallocate(FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, offset, length)` (ext4, XFS, btrfs, tmpfs); partial
    blocks are zeroed by the kernel; elsewhere `EOPNOTSUPP`.
  - FreeBSD 14: `fspacectl(SPACECTL_DEALLOC)` (UFS, ZFS, tmpfs).
  - Windows: `FSCTL_SET_ZERO_DATA` on a sparse file (`FSCTL_SET_SPARSE` first), NTFS and ReFS.
- Where no call exists, writing zeros has the same reading but frees nothing.

## 2. Decision

```ceesafe
var disk = File.openReadWrite("vm/disk.img")?;
disk.punchHole(1048576, 65536)?;   // bytes 1 MiB to 1 MiB + 64 KiB now read as zeros; their blocks are freed
```

- **`f.punchHole(offset: u64, length: u64) -> Result<void, IoError>`** (`borrow this`, as ADR 0075's): afterwards the
  range reads as zeros; the file's length is unchanged (a range past the end is cut at the end); the whole blocks of
  the file system within the range are given back where the system can. Parts of blocks at either edge are written
  as zeros (macOS asks for whole blocks). Where the system or the file system cannot free blocks, the range is
  written as zeros: the call never answers `Unsupported` for a file it can write. The file must be open for writing
  (else `PermissionDenied`, as `writeAt`); a length of 0 does nothing.
- **The runtime**: `ceesafe_fd_punch_hole(fd, offset, length)`, by the calls in §1, falling back to writing zeros in
  pieces of at most 1 MiB. The interpreter writes the zeros.

## 3. Consequences

- CeeVM's engine takes the guests' discards: virtio-blk offers DISCARD and WRITE_ZEROES, NVMe's Dataset Management
  deallocates, and each range becomes a hole; a guest's `fstrim` (Linux), "Optimize Drives" (Windows) or `trim`
  (FreeBSD) gives the Mac its space back.

## 4. Questions for the owner

1. `File.punchHole(offset, length)` as §2: zeros afterwards always, blocks freed where the system can, zeros written
   where it cannot. (Proposed: yes.)

## 5. Testing

- The corpus: a run-pass that writes a file, punches a range across block edges, reads back zeros there and the bytes
  around it unchanged, the length the same; compiled and interpreted.
- On this Mac (APFS): a 64 MiB file of data, 48 MiB punched, its allocated size (`stat`'s blocks) down by about that.
- CeeVM: a Linux guest's `fstrim` shrinks the disk image's allocated size.

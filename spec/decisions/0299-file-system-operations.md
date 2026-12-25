# ADR 0299 — File status, symbolic links, owners, times and open options

- Status: **Accepted** by the owner, 2026-12-02 ("I accept ADR 0299 and 0300 as written"), its three questions as
  proposed; implemented for POSIX (Windows a later step, §2.6), `Unsupported` in the interpreter (whose
  `File.openFlags` models the plain flags). As built: `File.openWith` opens through a built-in, `File.openFlags(path,
  flags, mode)`, since lib/std cannot make a `File`; §2.3's `sync`, `syncData` and `setLength` are an open file's
  existing `syncAll()`, `syncData()` and `setLength(n)` (ADR 0075); §2.4's `…With` forms are `File.statusWith`,
  `linkStatusWith`, `createSymbolicLinkWith`, `readSymbolicLinkWith`, `setOwnerWith`, `setTimesWith`,
  `setLinkPermissionsWith`, `removeWith`, `renameWith`, `linkWith` and `Directory.createWithOptions` (`createWith`
  takes the mode), `removeWith`, `entriesWith`; `File.statusWith` with `noSymbolicLinks` refuses a link as the last
  name too. type-system.md §26.27. Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), a virtual machine manager written
  in CeeSafe, for its shared folders: a folder of the Mac shown in a Linux guest through virtio-fs, a FUSE file server
  in the engine. Such a server answers the guest's `stat`, `readlink`, `symlink`, `chown`, `utimensat`, `open` with
  flags, `fsync` and `statfs` with the host's own, and must never follow a symbolic link out of the shared folder.
  Any program that copies, syncs, archives or serves files needs the same (a backup tool, an rsync, a tar, a web
  server's file handler).
- Scope: lib/std `host.cee` (`File`, `Directory`, `FileMetadata`, `VolumeSpace`); the hosted runtime (`ceesafe_rt_io.c`
  or a new `ceesafe_rt_fs.c`); `rt.h`; the interpreter (`Unsupported`); type-system.md, `spec/api/std.md`; the corpus.
  No language change.
- Released: ceesafec 0.95.47, 2026-12-02.

## 1. Context

- **What CeeSafe has.** `File.open`, `openReadWrite`, `create`; `readAt`, `writeAt`, `length`; `File.kind(path)`
  (file, directory, other: it follows links), `File.modified`, `FileMetadata.modified` and `kind` of an open file;
  `File.setPermissions(path, mode)`, `rename`, `remove`, `link` (ADR 0255, hard links); `Directory.create`, `remove`,
  `list` (names only), `space` (total, free, available bytes); file locks (ADR 0220).
- **What is missing.**
  - A file's full status: its kind with symbolic links told apart, permission bits, owner and group, link count,
    inode and device, allocated size, and its access, modification and change times (`stat`, `lstat`, `fstat`).
  - Symbolic links: making one, reading where one points (`symlink`, `readlink`).
  - Setting a file's owner and group, and its access and modification times (`lchown`, `utimensat`).
  - Opening with flags: create only if it does not exist, truncate, append, a mode for a new file, and refusing a
    symbolic link (`O_CREAT|O_EXCL`, `O_TRUNC`, `O_APPEND`, `O_NOFOLLOW`).
  - Syncing one file (`fsync`, `fdatasync`; ADR 0077 syncs a path), setting an open file's length (the async
    `setLength` exists; a blocking one does not).
  - A directory's entries with their kinds and inodes (`readdir`'s `d_type`, `d_ino`), and a new directory's mode.
  - The volume's block and file counts (`statvfs`: `Directory.space` gives bytes only).
- **The symbolic link hazard.** A server that builds a host path from names the guest chose (`share/a/b`) and calls
  `open` follows any link on the way: a link `a -> /` inside the share would let the guest read the whole Mac. macOS
  11 refuses a link anywhere in a path with `O_NOFOLLOW_ANY` and the `*at` calls' `AT_SYMLINK_NOFOLLOW_ANY`; Linux
  5.6's `openat2` with `RESOLVE_NO_SYMLINKS` does it for opening, and its other calls take `AT_SYMLINK_NOFOLLOW` for the
  last component only. Without these a program has to `lstat` every component and race the file system.
- **What a program does today.** `unsafe` C through cbind (ADR 0095), which AGENTS.md rules out where a safe design
  exists, and which every such program would write again.

## 2. Decision

### 2.1 A file's status

```ceesafe
let s = File.linkStatus("share/notes.txt")?;                // lstat: a link is described, not followed
if (s.kind == FileKind.SymbolicLink) { let to = File.readSymbolicLink("share/notes.txt")?; }
let t = File.status("share/notes.txt")?;                     // stat: follows links
let u = FileMetadata.status(borrow f)?;                      // fstat
```

- **`FileStatus`** (a plain struct): `kind: FileKind` (`File`, `Directory`, `SymbolicLink`, `Fifo`, `Socket`,
  `CharacterDevice`, `BlockDevice`, `Other`), `permissions: u32` (the low twelve mode bits: setuid, setgid, sticky,
  rwx), `size: u64`, `allocated: u64` (bytes the volume gives it: `st_blocks × 512`), `links: u64`, `user: u32`,
  `group: u32`, `inode: u64`, `device: u64`, `specialDevice: u64` (`st_rdev`), `blockSize: u32` (`st_blksize`),
  `accessed`, `modified`, `changed: UnixTime` (`changed` is the status change time, `st_ctime`), `created: UnixTime?`
  (macOS's birth time; null where the system keeps none).
- **`File.status(path)`**, **`File.linkStatus(path)`**, **`FileMetadata.status(file)`**.

### 2.2 Symbolic links, owners, times

- **`File.createSymbolicLink(target: StringView, path: StringView)`**: `path` becomes a link to `target`, which is
  stored as given (not resolved, may not exist). `File.readSymbolicLink(path) -> OsString`: the link's target, its
  bytes as stored (a target need not be UTF-8).
- **`File.setOwner(path, user: u32?, group: u32?, follow: bool)`**: null leaves that one as it is (`-1`). `follow`
  false changes a link itself (`lchown`). Changing the owner needs privileges the system decides: the error says so
  (`PermissionDenied`).
- **`File.setTimes(path, accessed: FileTime, modified: FileTime, follow: bool)`**, with
  `enum FileTime { Keep, Now, At(UnixTime) }` (`UTIME_OMIT`, `UTIME_NOW`, a time). `FileMetadata.setTimes(file, …)`
  for an open file (`futimens`).
- **`File.setPermissions(path, mode)`** keeps its meaning (it follows a link); **`File.setLinkPermissions`** does not
  follow one (`fchmodat(AT_SYMLINK_NOFOLLOW)`; Linux refuses it for a link itself: `Unsupported`).

### 2.3 Opening with options

```ceesafe
let f = File.openWith("share/new.txt", OpenOptions.of().write().create(0o644).exclusive().noSymbolicLinks())?;
```

- **`OpenOptions`**, a builder: `read()`, `write()`, `append()`, `truncate()`, `create(mode: u32)` (with the
  process's umask), `exclusive()` (with `create`: fail with `AlreadyExists` when it exists), `noFollow()` (refuse a
  link as the last component: `O_NOFOLLOW`), **`noSymbolicLinks()`** (refuse a link anywhere in the path:
  `O_NOFOLLOW_ANY`, `openat2(RESOLVE_NO_SYMLINKS)`; `Unsupported` where the system cannot, never a silent follow),
  `directory()` (fail unless it is one: `O_DIRECTORY`). A refused link is **`IoError.SymbolicLink`**, a new
  variant (`ELOOP`).
- **`File.openWith(path, options)`**. The existing `open`, `openReadWrite` and `create` are `openWith` with fixed
  options, unchanged.
- **`f.sync()`** (`fsync`; macOS: `F_FULLFSYNC`, as ADR 0077's flush), **`f.syncData()`** (`fdatasync`, `fsync` on
  macOS), **`f.setLength(length)`** (`ftruncate`).

### 2.4 Operations that refuse links on the way

The path operations that a file server runs on names it was given take the same guarantee: **`PathOptions`** with
`noSymbolicLinks()`, accepted by `File.linkStatus`, `File.status`, `setOwner`, `setTimes`, `setLinkPermissions`,
`File.remove`, `Directory.remove`, `Directory.createWith`, `File.rename`, `File.createSymbolicLink`,
`File.readSymbolicLink`, `File.link` (as `…With(…, options)` forms). macOS: the `*at` calls with
`AT_SYMLINK_NOFOLLOW_ANY`; Linux: opening each parent with `openat2(RESOLVE_NO_SYMLINKS | O_PATH)` and acting on the
last name relative to it (`fstatat`, `unlinkat`, `renameat`, … with `AT_SYMLINK_NOFOLLOW` where the call follows by
default); elsewhere `Unsupported` when asked.

*2026-12-25:* FreeBSD, the other POSIX systems and a Linux built without `linux/openat2.h` walk the path one name at a
time with `openat(O_NOFOLLOW)`. So does, from this date, a Linux whose kernel has no `openat2` (before 5.6), where every
such call failed; and `entriesWith` can read the folder that a walk reached, which it had opened only to pass through.

### 2.5 Directories and volumes

- **`Directory.entries(path) -> Vector<DirectoryEntry>`**: `name: OsString`, `kind: FileKind` (the entry's own kind,
  a link as `SymbolicLink`; `Other` where the system does not say, so the caller asks `linkStatus`), `inode: u64`.
  `.` and `..` are left out, as `list` leaves them.
- **`Directory.createWith(path, mode)`**: `mkdir` with a mode (the umask applies).
- **`Directory.volume(path) -> VolumeStatus`**: `VolumeSpace`'s three, and `blockSize`, `fragmentSize`, `blocks`,
  `freeBlocks`, `availableBlocks`, `files`, `freeFiles`, `nameMax` (`statvfs`).

### 2.6 Elsewhere

- **Windows**: `status` and `linkStatus` from `GetFileInformationByHandleEx` (no user, group or inode beyond the file
  index: `user`/`group` 0, `inode` the file index); symbolic links through `CreateSymbolicLinkW` (it needs developer
  mode or a privilege: `PermissionDenied`); `setOwner` `Unsupported`; `noSymbolicLinks` refuses reparse points on the
  way (`FILE_FLAG_OPEN_REPARSE_POINT` per component). This can be a later step, as ADR 0298's Windows part.
- **CosmoOS, the interpreter**: `Unsupported`.

## 3. Consequences

- CeeVM's virtio-fs server is written in safe CeeSafe: every host call it makes on a guest's name refuses links on the
  way, so a link in the share is the guest's to follow inside the guest, never the host's.
- `IoError` gains `SymbolicLink`: a `match` over `IoError` without a wildcard needs an arm (the corpus has few).
- A program that wants `stat` today no longer reaches for C.

## 4. Questions for the owner

1. Add these to lib/std as above, rather than CeeVM binding libc through cbind for itself? (Proposed: lib/std.)
2. The names: `FileStatus`, `File.status` / `linkStatus`, `OpenOptions`, `noSymbolicLinks`, `FileTime`. (Proposed: as
   written.)
3. Windows in this ADR's first step, or later as with ADR 0298? (Proposed: POSIX first, Windows later.)

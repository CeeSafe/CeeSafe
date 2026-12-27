# CeeSafe Compilation Profiles

Status: §4, the `freestanding` profile, is normative (from M8c): `ceesafec` has two profiles, `--profile hosted` (the
default) and `--profile freestanding`, and `--kernel cosmoos` adds lib/kernel to the second (ADR 0025). §1 to §3 are
the C0 design (deliverables 3 and 7) of two further profiles for CosmoOS, `cosmoos-user` and `cosmoos-kernel`:
`ceesafec` accepts no `--profile` of those names and no `--target`, and they are kept as the record of what a CosmoOS
build needs (its flags, runtime and limits). Facts about CosmoOS are cited from
`docs/research/cosmoos-platform-audit.md` **[PA §n]** and
`docs/research/cosmoos-kernel-audit.md` **[KA §n]**.

A *profile* fixes three things: (1) the language features permitted, (2) the
runtime library linked, (3) the C flags and link recipe. A profile is selected
with `ceesafec build --profile <p>`. A profile is **not** "userland
with the standard library switched off". Each feature is either
allowed or not, and the list below is normative.

## 1. Profile matrix

| Feature | `hosted` (Linux/macOS dev) | **A: `cosmoos-user`** | **B: `cosmoos-kernel`** | `freestanding` (generic; M8c, §4) |
|---|---|---|---|---|
| Libraries | core + std | core + std(cosmoos) | core + kernel | core |
| Default allocator type param | `SystemHeap` (malloc) | `SystemHeap` (CosmoOS libc malloc) | **none**: must be explicit | none |
| Panicking allocation helpers (`!` on `AllocError`, `create().orPanic`) | allowed | allowed | **lint error** | lint error |
| `f32`/`f64` | yes | yes (no `<math.h>` in libc: the math methods are portable C in `rt.h`, type-system §35.8) | **forbidden** (`-mgeneral-regs-only`) [KA §7–8]; enforced by `ceesafec --no-float` (N0297, §35.9) | target-defined |
| Threads, `Send`/`Sync` | later | via `cosmo_thread_*` only [PA impl 4] | kernel threads via KThread wrapper (C7) | no |
| Async (`async fn`, `Async`; type-system.md §40) | yes (L1 A1–A2; `Async.runWorkers`, ADR 0038) | planned (L1 A4) | the freestanding executor over the kernel's hooks (ADR 0039) | the executor over the environment's hooks, §4.2 (ADR 0039) |
| Native stack value limit | 64 KiB | 64 KiB | **512 B** per value; **2 KiB per frame** (CosmoOS `-Wframe-larger-than=2048`, error) [KA impl 21] | configurable |
| Whole-call-chain stack budget | report (`ceesafec stack`, tooling.md §15) | report | report + error against **16 KiB** (shared with IRQs) [KA §8]: `ceesafec stack`'s default `--limit` (ADR 0455) | report, `--limit` |
| Scratch regions | reserved VM | reserved VM via `mmap` | fixed per-thread buffer, explicit checks | fixed buffer |
| Panic | stderr + `abort()` | stderr + `abort()` via libc | CosmoOS `panic()` | user-provided `ceesafe_panic` |
| Context effects (`@context`, `@effects`, `sleep`/`alloc`) | checked | checked | checked | checked (C7a, type-system §32: obligations arise only where declared) |
| `extern "C"` imports | any | libc public headers only (L1, OD-15) | bindings file (exports only for modules) | any |
| `static var`, raw pointers, MMIO | unsafe | unsafe | unsafe (+ MMIO types) | unsafe |
| TLS (`@threadLocal`) | yes | yes (`__thread` works) [PA §4] | **no** (no TLS in the kernel) | no |
| Recursion | yes | yes | allowed, but makes the stack bound unprovable → the function must be `@unboundedStack` and is excluded from IRQ/atomic contexts | yes |

## 2. Profile A — `cosmoos-user`

### 2.1 Target and code generation [PA §3, impl 1]
- Triples: `x86_64-unknown-none-elf`, `aarch64-unknown-none-elf`. LP64, max
  alignment 16, `long double` = 16 bytes (unused by CeeSafe), `char` signedness
  differs (irrelevant: CeeSafe never uses `char`).
- C flags: CosmoOS `USER_CFLAGS` exactly (`build/toolchain.mk:27-61`,
  `libc/libc.mk:12-18`): `-std=c11 -ffreestanding -nostdinc -fno-pic -fno-pie
  -fno-stack-protector`, no unwind tables, CosmoOS warning set with `-Werror`.
  CeeSafe does **not** maintain its own copy of these flags. It reads them from the CosmoOS
  build (`make print-USER_CFLAGS`-style query or `compile_commands.json`; see
  `build-integration.md`).
- Link: static ET_EXEC at 0x400000 with `userland/user.ld`, `crt0.o`, `libc.a`.
  No `.init_array` support exists, so **CeeSafe must never emit constructors**. The
  `.note.cosmo` note from `crt0` must be present; without it the binary silently
  runs as a Linux binary [PA impl 6]. The CeeSafe build checks the note with `llvm-readelf -n`.

### 2.2 Runtime: `runtime/cosmoos/user/`
- `main(int argc, char** argv, char** envp)` is generated. It wraps argv into
  `Slice<StringView>` without copying, calls CeeSafe `main`, runs no `atexit`, and returns the
  exit code. Deterministic cleanup has completed when CeeSafe `main` returns.
- `SystemHeap` = `malloc`/`free`/`realloc`. Over-aligned (`> 16`) layouts are
  served by over-allocating and storing the original pointer in a header (no
  `aligned_alloc` in libc) [PA impl 3].
- Arenas and scratch regions take chunks from `mmap(MAP_ANONYMOUS)` (a public libc
  function, consistent with L1).
- Console/IO: `write`/`read` on fds. Files: `open/read/write/close/stat/dirent`.
  Processes: `spawn*` + `waitpid` (no fork/exec). **Implemented in C3** (type-system.md §26,
  `runtime/hosted/ceesafe_rt_io.c`): files (`open/read/write/close/unlink`), TCP over IPv4, `spawnvp` +
  `waitpid`, and argv; `stat`/`dirent` and time are not yet. Time: `clock_gettime`
  (monotonic + realtime). Sockets: CosmoOS-shaped socket API. Absent in libc:
  math, poll/select, DNS, `setjmp`, sigaltstack [PA impl 2]. CeeSafe's std
  omits them in v0.
- **Async** (type-system.md §40; ADRs 0040 and 0353): the hosted executor. Where the kernel has `SYS_poll` (CosmoOS
  PR #583), it waits on its parked tasks' descriptors and a wake pipe through it, at most 1024 at once, and async
  sockets are made non-blocking with `SYS_setnonblock`, so they work, within CosmoOS's 1024 handles a process and a
  listen backlog of 128, and without vectored sends or `sendfile` (ADR 0353 §6); an IPv6 listener is IPv6-only, also
  with `v6Only: false`. Where the kernel has `SYS_setsockopt` (ADR 0358), the stream options and a listener's
  `reuseAddress` and `v6Only: true` go to it directly (its libc has no `setsockopt`): `setLinger` takes only null and
  0, `reusePort` is `Unsupported`, and on an older CosmoOS every option is `Unsupported`; an async connect is done once its
  socket is writable with no pending `SO_ERROR` (CosmoOS has no `getpeername`). UDP
  sockets work too (ADR 0371), without a buffer's size, `reusePort`, the local address or ECN, which are `Unsupported` at
  the bind, and as a message's `from` or `ecn` at its send,
  and without the mark of a truncated datagram. `AsyncPingSocket` stays `EOPNOTSUPP` (no ICMP sockets; ADR 0301). On an older CosmoOS (`SYS_poll` is `ENOSYS`, asked once), ADR 0040's
  executor: a descriptor counts as ready, as consoles and files do on Windows; with no task ready the executor waits
  on its own `cosmo_cond_t`, timed to the earliest deadline, and another thread's wake signals it; and opening an
  async socket (listen, accept, connect) fails with `ENOSYS`, which the library reports as `AsyncError.Io`. Channels
  use `cosmo_mutex_t` and `cosmo_cond_t` on both. A console write or an `AsyncConsole` read may block its worker for
  as long as it takes. `integrations/cosmoos/c1.py --corpus` runs every run-pass and run-fail program in the guest but
  those that use async sockets, which `--sockets` adds.
- **Since C3** (ADR 0330): what the runtime gained later and CosmoOS's libc cannot serve is, on CosmoOS, the same
  meaning by its own means (file types from `st_type`, times from `st_mtime_ns`, `O_CLOEXEC` omitted because no
  descriptor is inherited implicitly), an exact emulation (positional reads and writes by `lseek`, exact because
  `readAt` and `writeAt` borrow the `File` exclusively), or `IoError.Unsupported`: a file's length (but on a CosmoOS with `SYS_ftruncate`: ADR 0432 §2.6), file locks (but on a CosmoOS with `SYS_file_lock`: ADR 0433), a file's clone (`File.copy` reads and writes there, holes not kept: ADR 0437), free
  space, the link-safe file-system operations of ADR 0299, setting the clock, peeking at a socket.
- **Children, signals and Unix sockets** (ADR 0432): `Process.spawn` and what it gives (`poll`, `wait`, `terminate`,
  `kill`, piped streams) over `spawnvp`, `pipe`, `waitpid` and `kill`; `Process.id`; `Process.executable`, from the
  first argument and `PATH`; `ProcessSignals` over `sigaction`; `AsyncUnixListener` and `AsyncUnixStream`, with
  `peerUserId` from `SO_PEERCRED`. Still `Unsupported`: a child's own environment, what a child is handed
  (ADR 0173), Unix datagram sockets and the host's name. `integrations/cosmoos/c1.py --children` runs
  `tools/child_check.py`'s program and `c1/ceesafe-unix.cee` in the guest. A trap in an
  isolated task (ADR 0175) ends the process, as one anywhere else does: there is no `setjmp`.
  `integrations/cosmoos/rt_check.py` compiles the runtime against a CosmoOS checkout so that it stays so.
- **L1 policy** (OD-15): the CeeSafe runtime calls **only public libc functions**, never
  raw syscalls. The `static inline` wrappers CosmoOS's libc declares in its public headers (`cosmo/syscall.h`'s
  `cosmo_getrandom`) count as libc functions (the CosmoOS owner's ruling, ADR 0343); the runtime never names a system
  call number or calls `cosmo_syscall*` itself.
- **Random bytes** (ADR 0343): `Random.fill` and HashMap's per-process key from `cosmo_getrandom`, at most 256 bytes
  a call; it waits until the kernel's pool is seeded, as Linux's `getrandom` with no flags does.

### 2.3 Alternative A-musl (not recommended for C1)
CosmoOS already builds musl 1.2.5 + compiler-rt and ships musl programs under
the Linux personality [PA impl 7]. CeeSafe could target it for richer POSIX
coverage, but it is not "native CosmoOS" (Invariant 7) and is kept as a
later option (OD-16). The C backend needs no changes for it, only a different
profile runtime.

## 3. Profile B — `cosmoos-kernel`

### 3.1 Permitted language features (normative)
- All of core: structs, enums, generics, slices, `Option`/`Result`, borrowing,
  `Box<T, A>` with an **explicit** kernel allocator type, `using`, `defer`.
- No floats, no TLS, no implicit allocation (no default `A`; no allocating
  operators; string formatting writes into caller-provided buffers or explicit
  `KernelHeap` strings).
- No panicking allocation. Panics in general are **discouraged**: the kernel
  profile lint `kernel-panic-sites` reports every panic site (bounds, overflow,
  unwrap). `@neverPanics` on a function makes any remaining panic site a compile
  error (type-system.md §32.6). That is the kernel analogue of Goose's `checkfree` (goose.md §9.9).
- Context effects enforced (`kernel-memory-and-lifetimes.md` §6).
- Two sub-modes: `--kernel-link=builtin` (internal APIs allowed, KQ-5) and
  `--kernel-link=module` (exported symbols only; generates `COSMO_MODULE`
  metadata, `init/shutdown`) [KA impl 23].

### 3.2 Code generation [KA §7, impl 20–22]
- clang only. `-std=c11 -ffreestanding -nostdinc`, `-Werror` with the kernel
  warning set, `-Wframe-larger-than=2048`, `-fno-strict-aliasing`, non-PIC.
  - x86-64: `-mcmodel=kernel -mno-red-zone -mgeneral-regs-only`.
  - AArch64: `-mcmodel=small -mgeneral-regs-only -mno-outline-atomics -ffixed-x18`.
- Flags are taken from CosmoOS's build per **configuration and arch**.
  `CONFIG_*` macros change inline header behaviour, so CeeSafe objects are never shared between debug
  and release builds [KA impl 22].
- **Kernel struct layouts come from the kernel's own headers** (ADR 0008; [KA impl 26]). CeeSafe never
  writes down the layout of `spinlock_t`, `struct kobject`, `struct cosmoboot_info` or any other C
  type. It imports them: an `extern "C"` block with `@header("kernel/bootinfo.h")` declares
  `struct cosmoboot_info { fb_phys: u64; … }` with only the fields CeeSafe uses, by their C names
  (type-system §31; implemented in C6b, whose `c6/fbvalid.cee` does exactly this).
  Generated C `#include`s the headers of the exact module ABI (currently 11) and accesses the real
  members, compiled with the build's own flags, so the layout is always the one of this
  configuration and architecture. Each declared field is checked at C compile time (it exists, and
  has exactly the declared type), so a configuration that changes a field fails to build, naming it,
  instead of miscompiling. Imported types are used behind pointers and references only, since their
  size is the C compiler's, not CeeSafe's. `@repr(C)` mirrors remain for types CeeSafe itself defines and
  exports (type-system §28.5).
- The mechanism is not CosmoOS-specific (ADR 0008): the same declarations import Linux kernel or C
  library structs from those platforms' headers (§5).

### 3.3 Freestanding runtime: `runtime/core/` + `runtime/cosmoos/kernel/`

| Runtime need | Freestanding core (no libc) | CosmoOS kernel binding |
|---|---|---|
| `ceesafe_panic(kind, src)` | plain `extern` (no weak symbols), which the profile must define | calls CosmoOS `panic("ceesafe: %s at %s:%u")` |
| `ceesafe_mem_copy/move/set/cmp` | `__builtin_mem*` (may lower to calls) | kernel exports `memcpy/memmove/memset/memcmp` (string functions exported [KA impl 20]) |
| Checked arithmetic | `static inline` in `rt.h`, no libcalls | same |
| Allocation | none (allocators are library types over externs) | `kmalloc/kfree`, `kmem_cache_*`, … via bindings |
| Source locations | static `const` tables | same (in `.rodata`; no relocations beyond the allowed set) |
| Stack metadata | `-fstack-usage` output parsed by `ceesafec stack` (tooling.md §15, ADR 0455) | call-graph depth check against 16 KiB (`stack --kernel cosmoos`) |

The core runtime is ~300 lines of header plus a few C functions. It has **no global
mutable state** (so no TLS or per-CPU questions) and **no constructors**.

Acceptance (C4): `llvm-nm -u` on a kernel-profile object lists only symbols
from the profile's allowlist (`memcpy`, `memset`, `memmove`, `memcmp`,
`panic`, plus bound kernel APIs); `llvm-readelf -r` shows only relocation types
accepted by the module loader [KA §6.4]; there are no `.init_array`, `.tdata`/`.tbss`,
`.eh_frame` or COMMON symbols.

## 4. The `freestanding` profile (M8c; normative)

`ceesafec build --profile freestanding` compiles a package for an environment with no C library and
no operating system: a kernel, firmware, or a module that another runtime links. `--profile hosted`
is the default and is what every earlier milestone built. (`cosmoos-user` is hosted with CosmoOS's
flags, C1–C3; `cosmoos-kernel` is C4–C8 and builds on this profile.)

### 4.1 What freestanding code may use
Everything in the language that needs no runtime service: integers, `bool`, structs, enums,
arrays, slices, `StringView`, optionals, `Result` and `AllocError`, references, generics and
interfaces, `unsafe` and raw pointers (type-system §27), the C FFI (§28), `FixedBufferAllocator`
over caller-provided storage, `Ptr`, `Slice.fromRaw`, `truncate`, and `Secret.wipe` (type-system §42.1; its
`ceesafe_wipe` is in the runtime core's freestanding part, ADR 0197 §2.1).

These need a hosted runtime and are rejected in freestanding code (N0293), wherever they are
named (a type, a call, a struct literal):

| Name | Why |
|---|---|
| `Console`, `Process` | standard streams, exit, arguments and processes are operating-system services |
| `File`, `TcpListener`, `TcpStream`, `IoError` | files and sockets |
| `SystemHeap`, `FailingAllocator`, `SecretHeap` | there is no system heap; `FailingAllocator` and `SecretHeap` wrap it |
| `Box`, `PoolBox`, `Pool`, `Arena`, `Scratch`, `Vector`, `String`, `SlotMap`, `StableVector` | each allocates from one of the two allocators above (`Scratch` from the runtime's heap-backed stack) |
| `Async.scope`, `Async.blocking`, `Async.runWorkers`, `s.spawnSend`; lib/std's async I/O | a scope's children come from the system heap (use `Async.scopeIn`), and there are no threads or descriptors (ADR 0039) |

Async tasks run (ADR 0039): `Async.run`, `await`, `Async.scopeIn` with a user allocator, `spawn`, `race`, `all`,
`shield`, cancellation, `Async.boxed` with a user allocator, lib/core's `Timer` and `AsyncSignal`. The `IoError` type
may be named, since `AsyncError` carries it, but no value of it can be made.

A library function that takes or returns one of these (lib/core's `VectorBytes.pushU8BE`, which takes a `Vector`) is
N0293 at its call too: its signature names a hosted type, and the library's own diagnostics are not reported.

Exempt, since they need no runtime: `Box.createIn` with a user allocator (C5, type-system §30) and `Box.intoRaw` / `Box.fromRaw`
(C7d, type-system §34.2).

A `main` function is N0293 too: there is no C `main` to call it. A freestanding package is entered
through its `@export` functions (§28.4; custom entry points are M8d). Allocators that a freestanding
environment provides (CosmoOS's `KernelHeap`, C5) will come with user-defined allocators.

### 4.2 Runtime and the panic hook
- The program is the generated `main.c`, `ceesafe/rt.h`, and the core runtime `ceesafe_rt_core.c` compiled
  with `CEE_FREESTANDING` defined, which leaves out everything that needs a platform service (output,
  exit, heap accounting, arenas, scratch frames, pools and collections). What remains has no
  mutable global state and no constructors: the fixed-buffer allocator, UTF-8 validation, and the
  checked arithmetic in `rt.h`.
- **`ceesafe_panic` is the environment's.** Generated code calls
  `void ceesafe_panic(cee_panic_kind kind, cee_loc loc)` (declared in `ceesafe/rt.h`) for every panic:
  overflow, bounds, unwrap, and the rest. The freestanding runtime does not define it; the code that
  links the object must, and it must not return (panic = abort, OD-5). `kind` is an
  `cee_panic_kind`; `loc.file` is the CeeSafe source path (a zero-terminated string), `loc.line` and
  `loc.column` 1-based. The core's `ceesafe_panic_reason(kind)` gives the same text the hosted runtime
  prints ("integer overflow", …). CosmoOS's kernel binding is `integrations/cosmoos/c4/ceesafe_rt_kernel.c` (C4).
- The C compiler may itself emit calls to `memcpy`, `memmove`, `memset` and `memcmp` (struct copies,
  zeroing), as it may in any freestanding C (C11 §4 and the compilers' documentation); the
  environment provides them. (On a Darwin host, LLVM makes a zeroing `memset` a call of `bzero`; the CosmoOS
  triples do not.)
- **The async executor's hooks** (ADR 0039). A program that uses async also gets `ceesafe_rt_async.c`, compiled with
  `CEE_FREESTANDING`: the hosted executor's portable part, which has no global state. The environment defines four
  functions, declared in `ceesafe/rt.h`:
  - `uint64_t ceesafe_env_now_ms(void)`: a monotonic clock in milliseconds;
  - `void ceesafe_env_idle(void *executor, uint64_t deadline_ms)`: block until the deadline (`UINT64_MAX`: none) or a
    wake;
  - `void ceesafe_env_wake(void *executor)`: end that idling, from any thread or an interrupt handler, keeping a wake
    that comes before the idle;
  - `void **ceesafe_env_slot(void)`: the calling thread's slot for its executor, since the profile has no
    thread-local storage. `Async.run` keeps its executor in its own frame and names it there.
  A child's frame comes from `Async.scopeIn`'s allocator. With no task able to run and nothing to wait for,
  the executor panics with `CEE_PANIC_ASYNC`. It finds deadlines by walking its parked tasks, since it has no heap of
  its own. `tools/freestanding_check.py`'s `freestanding/async` runs it over a host harness of the four hooks, and
  CosmoOS's self-test `cee-async` runs it in the kernel.

### 4.3 `--emit obj`
`ceesafec build --emit obj -o out.o` compiles each C file with `-c` (and the flags given with
`--cflag`) and joins the objects into one relocatable object: with `<linker> -r` when `--ld <linker>`
is given (`ld.lld` for the ELF cross builds, as CosmoOS links), otherwise with the C compiler's `-r`
(passing it the `--target=…` flag). It works in
both profiles; with `--profile freestanding` it is the normal output.

A Windows (COFF) target has no relocatable link: `lld-link` has no `-r`. Where the objects would be joined by the C
compiler for such a target (on Windows without a `--target=…`, or with one that names `windows`, `mingw` or
`cygwin`), `ceesafec` refuses before the link and says so: give an ELF target (`--cflag
--target=aarch64-unknown-none-elf`) or build an archive (`--emit lib`). The runtime's freestanding form includes no
system header whatever the target, `<windows.h>` neither.

On macOS, Apple's clang joins the objects with Apple's `ld`, which links for Apple's targets only, so a cross build
(`--cflag --target=aarch64-unknown-none-elf`) without `--ld` fails in the linker (`ld: unknown options: -Bstatic
-EL`). When the C compiler's link fails there for a `--target=` that is not Apple's (no `apple`, `darwin` or `macos`
in it), `ceesafec` adds, after the linker's words, that the target needs a linker of its own: `--ld ld.lld`, or an
archive (`--emit lib`). A clang whose linker for the target is `lld` links as before.

**The headers beside the object** (ADR 0121). `--emit obj` writes, beside the object, the headers its user's C
includes: `ceesafe/embed.h` and, when the program has exports, the exports header, as `--emit lib` does (tooling.md
§8.3); and in a freestanding build also `ceesafe/rt.h` and `ceesafe/foreign.h`, which declare what the environment
defines (`ceesafe_panic`, `cee_panic_kind`, `cee_loc`, §4.2). `-o build/driver.o` gives `build/ceesafe/rt.h`, so the
environment's C compiles with `-I build` and no second `--emit c` build. Each starts with `/* Generated by ceesafec`;
a file already at a header's path that does not start so is left as it is, with one line on standard error naming
it, and the build succeeds.

Freestanding builds always add `-ffreestanding -fno-stack-protector -fno-asynchronous-unwind-tables
-fno-unwind-tables` (c-backend §1), and with `--target uefi` also `-mno-stack-arg-probe`: a frame larger than a page
otherwise calls `__chkstk` on a Windows triple, which no UEFI environment has (ADR 0327). A UEFI build's C triple is
`--cflag`'s (`--target=x86_64-unknown-windows`); as for any Windows target it has no relocatable link, so its outputs
are `--emit c` and `--emit lib`.

### 4.4 The symbol allowlist (acceptance, M8 criterion 1)
The undefined symbols of a freestanding object (`llvm-nm -u`) are only:
`ceesafe_panic`, `memcpy`, `memmove`, `memset`, `memcmp`, the functions the package declares in
`extern "C"` blocks, and, for a program that uses async, the four `ceesafe_env_*` hooks (§4.2). Checked by `tools/freestanding_check.py` for the host, for both CosmoOS triples
(`x86_64-unknown-none-elf`, `aarch64-unknown-none-elf`), and for both UEFI triples with `--target uefi`
(`x86_64-unknown-windows`, `aarch64-unknown-windows`; ADR 0327), whose objects also reference no `__chkstk`.

On the CosmoOS triples the objects also have (M8e): no constructor or destructor
sections (`.init_array`, `.fini_array`, `.ctors`, `.dtors`), which CosmoOS never runs; no TLS
(`.tdata`, `.tbss`), which the kernel lacks; no unwind tables (`.eh_frame`); no COMMON symbols; and no
mutable global state (`.data` and `.bss` empty) except the program's static items (type-system §39, ADR 0024),
whose thread-safety the checker requires (`Share`, or `unsafe` for a `static mut`). Until M14 CeeSafe had no statics,
so this said "no mutable global state" without the exception.

## 5. Other C codebases (Linux and others)

CeeSafe is multi-platform: nothing in the language, the C backend or the profiles above is specific to
CosmoOS. The freestanding profile (§4), the C FFI (type-system §28) and imported C types (ADR 0008)
work against any C codebase, the Linux kernel included:
- **Flags** come from the codebase's own build, as they come from CosmoOS's Make here (for Linux,
  from Kbuild for the configured kernel), never copied by hand.
- **Types** come from its headers, imported as in §3.2, so a field CeeSafe uses is checked against the
  configured kernel's real layout.
- **Symbols** are its exports (for Linux, `EXPORT_SYMBOL`/`EXPORT_SYMBOL_GPL` for modules), checked like
  CosmoOS's in C4.
- **Panics** go to the codebase's own reporting (`ceesafe_panic`, §4.2; for Linux, a `BUG()`-style report
  or a recoverable error path, decided with that integration).

A Linux kernel-module profile is a future integration (not scheduled); it needs only a binding of
`ceesafe_panic`, the build's flags, and the headers, as C4 and C5 did for CosmoOS.

`integrations/linux/mq` demonstrates this without a profile (2026-11-10): a misc-device module whose C is generated
by `ceesafec build --emit c` in the freestanding profile and compiled by Kbuild, on Linux 6.1: AArch64 with gcc 12.2,
AArch64 with clang 14 on a kernel with lockdep, KASAN and kmemleak, and x86-64 with gcc 12.2.
What it had to supply is what a profile would hold:
- the freestanding standard headers in the kernel's own types (`<stdint.h>`, `<stdbool.h>`, `<stddef.h>` with
  `max_align_t`, an empty `<float.h>`), since Linux builds with `-nostdinc` and defines `int64_t` as `long long`
  where a compiler's `<stdint.h>` may say `long`;
- `ceesafe_panic` bound to `BUG()`;
- a C function for each kernel macro CeeSafe calls (`mutex_init`, `spin_lock_init`, `GFP_KERNEL`, `pr_info`);
- on x86-64, `ceesafe_panic`'s definition in the same translation unit as its callers, since objtool learns that a
  function does not return from its body or from its own list of names, and reports every caller otherwise.
Its README records the runs and what was not run.


# ADR 0432 — Child processes, signals and Unix sockets on CosmoOS

- Status: **Accepted**, 2026-12-22.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`, `research/FLEET-PLAN.md`, F4): its host agent starts a launcher for each
  virtual machine, the launcher starts and watches the engine, both stop when they are asked to, and they talk over
  Unix sockets. On CosmoOS every one of those calls answered `Unsupported`.
- Scope: the CosmoOS branches of `runtime/hosted/ceesafe_rt_io.c` (the `ceesafe_host_child_*` and
  `ceesafe_host_pipe_*` functions, `ceesafe_host_pid`, `ceesafe_host_executable`, `ceesafe_async_unix_listen`,
  `_connect`, `_peer_user`, `_unlink`) and of `runtime/hosted/ceesafe_rt_async.c` (`ceesafe_signal_subscribe`,
  `_unsubscribe`) and `cee_cosmo_ftruncate`; `spec/profiles.md` §2.2; `integrations/cosmoos/c1.py --children`. No change to the language, the
  checker, the emitter or the library's API, nor on any other host.

## 1. Context

ADR 0330 made everything the runtime had gained since C3 either work on CosmoOS or answer `IoError.Unsupported`.
Children that run beside their parent (ADR 0169), their pipes (ADR 0280), process signals (ADR 0125) and Unix sockets
(ADR 0298) were left `Unsupported`, and their comments said that CosmoOS has none of them. It has: its libc declares
`spawnvp` with the handles a child is given, `pipe`, `waitpid` with `WNOHANG`, `kill`, `sigaction`, `getpid`, and
`AF_UNIX` stream sockets with `SO_PEERCRED`. Only `Process.run`, which waits for its child, used any of it.

## 2. Decision

### 2.1 Children

`Process.spawn` starts the program with `spawnvp`. A CosmoOS child has exactly the handles it is told of, so each of
its three streams is named: the parent's own, `/dev/null`, or a pipe's end. Nothing else of the parent's reaches it,
and a pipe's other end is the parent's alone, without any close-on-exec.

- `poll` and `wait` are `waitpid`. CosmoOS's status is the exit status below 128 and 128 plus the signal from there:
  a child that exits with 128 or more is reported as ended by a signal. That is the system's own answer, and a shell's.
- `terminate` is `SIGTERM` and `kill` is `SIGKILL`, as on POSIX.
- A child dropped while it runs is kept on the list POSIX keeps, and reaped at a later start or poll.
- A write to a pipe whose reader is gone is `BrokenPipe`. The kernel raises no signal for it, so there is nothing to
  block.

### 2.2 What stays `Unsupported`

- **A child's own environment** (`ChildOptions.setEnvironment`, `removeEnvironment`, `clearEnvironment`): `spawnvp`
  takes none, and `spawnve`, which does, does not look on `PATH`. As `Process.runWith` there (ADR 0258 §2.5).
- **What a child is handed** (ADR 0173: listeners, sockets, shared memory): CosmoOS could hand a handle over, but a
  child has no word of what it was given. Left until a program needs it.
- **Unix datagram sockets** (ADR 0347): their receive is `recvmsg`, which CosmoOS's libc does not have.
- **The host's name.**

### 2.3 Signals

`ProcessSignals` is POSIX's design: a handler that sets a bit and writes a byte to a pipe, and a thread of the runtime
that reads the pipe and sends into the subscription's channel. Two things differ, because of what CosmoOS lacks:

- A pipe's end cannot be made non-blocking. So the thread reads a byte at a time, and a handler writes only when it set
  the first bit since the thread last took them. The pipe then never holds more than a few bytes, and a handler never
  blocks on a full one.
- No process is made by `fork`, so nothing is done for a forked child.

### 2.4 A program's own path

CosmoOS names no process's program (there is no `/proc/self/exe`). `Process.executable` works it out as the system
did when it started the program, from the first argument: a path with a `/` is taken as it is, under the process's
directory when it is relative, and a bare name is looked for on `PATH` (`/bin:/usr/bin` when there is none). Two
differences from other hosts follow, and both are accepted:

- links in the path are not followed (CosmoOS's libc has no `realpath`);
- a program started by a relative path that changes its directory and then asks gets a path that is wrong. No program
  of CosmoOS's is started so: its shell and its service supervisor give full paths or bare names.

`Process.id` is `getpid`.

### 2.5 Unix stream sockets

`AsyncUnixListener` and `AsyncUnixStream` are POSIX's code, with the socket made non-blocking by CosmoOS's own call
(`cee_nonblocking`, ADR 0353). `peerUserId` is `SO_PEERCRED`, which CosmoOS has in Linux's shape. Accept, read, write,
shutdown and close are TCP's calls, which ADR 0353 made work.

### 2.6 A file's length

`File.setLength` was `Unsupported` because CosmoOS had no call for it (ADR 0330). CosmoOS gains `SYS_ftruncate`
(122) and its libc `ftruncate` (its backlog VFS-12, merged with this decision: CosmoOS #610). Where the headers a program is built
against have the call, `setLength` is that `ftruncate`: what a file grows by reads as zeros and takes no room. Built
against older headers, or run on an older kernel (`ENOSYS`), it is `Unsupported`, as before.

## 3. Alternatives

- **`spawnve` with an environment and a `PATH` search of the runtime's own.** It would give a child its own
  environment. Not now: no program asks for it on CosmoOS, and the search would be a second copy of the libc's.
- **CosmoOS gains `/proc/self/exe` first.** The right end. It is a kernel change in another repository; the answer
  from the first argument is right for every way a CosmoOS program is started today, and the runtime can ask the
  system once it can answer.
- **Leave the handler's write as on POSIX.** A full pipe would block the handler, in whichever thread it interrupted,
  until the watching thread ran: a deadlock when that thread is the one interrupted.

## 4. Testing

In a CosmoOS guest under QEMU (x86-64, CosmoOS `6a3db9a5`), 2026-12-22:

- `integrations/cosmoos/c1.py --arch x86_64 --children` runs `tools/child_check.py`'s program, which starts itself as
  its children: a child's status, a child told to terminate that hears it (`ProcessSignals` in the child), a child
  killed, a program that is not there, piped input, output and errors, a write to a child that has ended
  (`BrokenPipe`), `Process.runWith` with pipes, and a child dropped while it runs, which ends by itself after its
  parent. The kernel's own report of each status is checked too.
- The same run has `c1/ceesafe-unix.cee`: a listener, a second bind refused, bytes both ways, the end of a stream, the
  peer's user from both ends, the file gone at the drop, and a subscription to signals made, refused a second time and
  made again. The corpus's `adr0298-unix-sockets` passes without Unix sockets too, so it shows nothing here.
- The corpus programs for tasks, processes, sockets, files, threads and channels (`--corpus --sockets --only
  '^(async|process|adr0298|adr0347|adr0319|thread|channel|file|io-|net|tcp|udp|socket|mutex)'`, 105 programs): the
  13 that fail are the 13 that fail with 0.95.118, for what CosmoOS lacks (file maps and locks, `sendFile`, name
  lookup, the host's addresses), and `process-signals`, which failed there, passes.
- `c1.py --arch x86_64 --cosmoos <a checkout with SYS_ftruncate> --children --length`: `c1/ceesafe-length.cee` grows
  a file to 100,000 bytes of zeros, cuts it to 5 and grows it again without the cut bytes coming back. Against
  CosmoOS's main, which has no such call, the same program is not run.
- `integrations/cosmoos/rt_check.py`: the runtime compiles with CosmoOS's flags for x86-64 and AArch64.

`c1.py --corpus` without `--only` no longer builds on main: the corpus has programs that need libm or a window, which
CosmoOS's libc cannot compile. It now leaves out the programs whose directives it does not serve (`// option`,
`// stdin`, `// env`) and `tcp-listener-shutdown`, which waits for ever there; the rest is not this decision's.

On the hosts: `tools/contract_tests.py` on macOS, 86 entries passed and 2 are Linux's.

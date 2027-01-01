# ADR 0470 — a child process in a terminal of its own

- Status: **Accepted**, 2027-01-01 ("Build it", to "Should it build ADR 0470 as drafted?", with §5's six questions
  as recommended), and built: §7 says what the build adds to the draft and where it differs. The owner asked for the
  recorded gaps to be fixed ("We need to fix bugs/gaps found in CeeSafe") and picked this one ("Pseudo-terminals").
- The entry is number 4 of CeeSafe/RexCee's `CEESAFE_FINDINGS.md`, read at RexCee's commit `7982f80` ("Findings
  looked at again with ceesafec 0.95.140 and CeeUI 0.13.0"), where it is still listed as open: "`Process.spawn`
  gives pipes only. A program that shows terminals needs `posix_openpt`, `fork`, `setsid` and `TIOCSCTTY`, and so its
  own `unsafe`; ceessh, ceesafe-editor and now RexCee each have a copy, two of them with C files. Nor is there a wait
  on several descriptors outside async code." It asks for "a `Pty` in lib/std, or one shared package".
- §1's findings were made with CeeSafe's main `5f41a8da` (0.95.140 with ADR 0469), Linux x64. The build was tried
  on Linux x64 (§7). Nothing was run on a Mac, on FreeBSD or on Windows.
- **Decision, two parts:**
  1. lib/std gets `ChildTerminal`: a program started in a new terminal, with the terminal's other end. The owner
     writes what is typed, reads what the program prints, gives the terminal a size, and learns how the program
     ended. No `unsafe` in the program that uses it.
  2. One wait for many terminals without async code: a `ChildTerminal` can send a number into a `Channel` whenever
     it has something to read. The channel is the wait on several.
- Scope (as drafted; §7 says what the build took):
  - `lib/std/host.cee`: `ChildTerminal`, about 150 lines, beside `RawTerminal`;
  - `runtime/hosted/ceesafe_rt_terminal.c`: the Unix half (about 250 lines) and the Windows half with the pseudo
    console (about 250 lines);
  - `spec/type-system.md`: a new §26.36; `spec/api/std.md`, which `ceesafec doc` writes; the guide: a short page;
  - tests: a corpus program and a step of the contract suite, as `raw terminal` is one;
  - no change to the language, to the compiler's checks or to `Process.spawn`.

## 1. Context

### 1.1 What the library has

- `Process.spawn(program, arguments, options)` starts a child whose three streams are the parent's, the null device
  or pipes (`ChildStream`, ADR 0169 and ADR 0280). A pipe is no terminal: the child's `isatty` says no, so a shell
  prints no prompt, `ls` prints one name to a line, an editor refuses to start, and Ctrl+C is a byte nobody acts on.
- `RawTerminal` (ADR 0468) is the other side: the terminal this program runs in. It opens no new one.
- Nothing in `lib` or `runtime` calls `posix_openpt` or `CreatePseudoConsole`. Only the suite's own checks open
  pseudo-terminals, from Python (`tools/raw_terminal_check.py` and two more).

### 1.2 What the three packages wrote instead

RexCee's `wire/src/system.cee` (Unix, 1,012 lines for this and its other system calls) and `wire/src/windows.cee`
(1,402 lines) are the newest copy. Its `UnixPty.start` is the whole recipe: `posix_openpt`, `grantpt`, `unlockpt`,
`ptsname`, the size by `TIOCSWINSZ`, `fork`, then in the child `setsid`, `TIOCSCTTY`, `dup2` onto 0, 1 and 2, the
signals back to their defaults, `chdir` and `execve`. Around it: `resize`, `ended` (`waitpid` without waiting),
`stop` (`kill` of the process group with SIGHUP or SIGKILL), and a `poll` over all its descriptors. Every one of
these is `unsafe`. RexCee's is the copy read here; the finding says that ceessh and ceesafe-editor each have
their own.

### 1.3 The Unix calls, tried

A C program of 100 lines was run on this machine (Linux 6, glibc). It opens the pair, starts `sh` on it in two ways,
and plays the owner:

- by `fork`, `setsid`, `TIOCSCTTY` and `execvp`, and by `posix_spawn` with `POSIX_SPAWN_SETSID` and the terminal
  opened as descriptor 0: both give the child a session of its own with the terminal as its controlling terminal
  (`ps` shows the child as session leader and foreground group; `tty` prints `/dev/pts/0`);
- the size given before the start is what `stty size` prints (`30 100`);
- a new size by `TIOCSWINSZ` reaches the child as SIGWINCH (`41 132`);
- what is written to the owner's end is typed: the child reads `hello`, and the terminal echoes it;
- after the child's end a read gives `EIO` with `POLLHUP` on Linux, where other systems give 0 bytes; what was
  still unread is delivered first.

Not tried: macOS and FreeBSD, and Windows. The Unix calls are the same there, with one difference that decides
§2.2: Linux makes a terminal the controlling one when a session's leader opens it, and FreeBSD wants `TIOCSCTTY`
said. `fork` with `TIOCSCTTY` is the way that serves all three, and it is the one RexCee runs on Linux and macOS
today.

## 2. Decision

### 2.1 `ChildTerminal`

```ceesafe
@noncopy
public struct ChildTerminal {
    /// Starts `program`, found on `PATH`, in a new terminal of `size`. Its three streams are the terminal, it leads
    /// a session of its own, and the terminal is that session's. The environment is `options`'; its streams are not
    /// used.
    public fn spawn(
        program: OsStringView,
        arguments: borrow Vector<StringView>,
        options: borrow ChildOptions,
        size: TerminalSize,
    ) -> Result<ChildTerminal, IoError>;
    public fn spawnOs(program: OsStringView, arguments: borrow Vector<OsStringView>, options: borrow ChildOptions,
        size: TerminalSize) -> Result<ChildTerminal, IoError>;

    public fn id(borrow this) -> u64;

    /// What is typed: the bytes reach the program as keys do, through the terminal (which echoes them, makes
    /// lines, and turns Ctrl+C into a signal, until the program sets it otherwise).
    public fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>;

    /// What the program printed, as much as fits: how many bytes, and 0 once the terminal has ended and everything
    /// was read. `read` waits, `readTimeout` for a time at most (null: nothing came), `poll` not at all, and
    /// `readAsync` parks a task.
    public fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>;
    public fn readTimeout(borrow mut this, into: SliceMut<u8>, ms: u64) -> Result<usize?, IoError>;
    public fn poll(borrow mut this, into: SliceMut<u8>) -> Result<usize?, IoError>;
    public async fn readAsync(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>;

    /// The terminal has this size from now on; the program in front is told (SIGWINCH on Unix).
    public fn resize(borrow mut this, size: TerminalSize) -> Result<void, IoError>;
    public fn size(borrow this) -> TerminalSize;

    /// How the program ended, as `ChildProcess.poll` and `wait` say it.
    public fn exited(borrow mut this) -> Result<ChildExit?, IoError>;
    public fn wait(borrow mut this) -> Result<ChildExit, IoError>;

    /// The terminal is closed on the program and on those it started there, as when a window is closed (SIGHUP to
    /// the terminal's session on Unix); `kill` ends them without asking.
    public fn hangUp(borrow this) -> Result<void, IoError>;
    public fn kill(borrow this) -> Result<void, IoError>;

    /// Hangs up, closes the terminal, and leaves no zombie. Does not wait for the program to end.
    drop;
}
```

The names follow what is there: `spawn` and `spawnOs` as `Process.spawn`, `ChildOptions` and `ChildExit` as
`ChildProcess`, `TerminalSize` and the four waits as `RawTerminal`.

The program's end and the terminal's end are two things, and both are told. A shell can end while a program it left
behind still holds the terminal: `exited` then gives the shell's status, and `read` keeps giving that program's
output until it closes the terminal too.

### 2.2 How it is made

- **Unix** (Linux, macOS, FreeBSD): `posix_openpt` with `O_NOCTTY` and close-on-exec, `grantpt`, `unlockpt`, the
  terminal's name, the size, then `fork`. The child calls only what is allowed
  there: `setsid`, `open` of the terminal, `TIOCSCTTY`, `dup2`, signals to their defaults and an empty mask,
  `execve`. The environment and the program's path are made before `fork`, as `Process.spawn` makes them. A pipe
  that closes on `execve` carries `errno` back when the start fails, so `spawn` gives `Err(IoError.NotFound)` and not
  a child that ends with 127.
- **Windows**: `CreatePseudoConsole` with two pipes, the child started with the attribute list that names it,
  `ResizePseudoConsole`, `ClosePseudoConsole` for `hangUp`, and the process handle for `exited` and `kill`. Windows
  10 from version 1809 has these; before it `spawn` is `Err(IoError.Unsupported)`.
- **Elsewhere** (Android, iOS, CosmoOS, freestanding): `Err(IoError.Unsupported)`.
- One thread of the runtime reads each terminal into a buffer, as `RawTerminal`'s input is read, so that `poll`,
  `readTimeout` and `readAsync` need no second mechanism and Windows, whose pipes cannot be waited on together,
  behaves as Unix does.
- Linux' `EIO` at the end is the end, not an error.

### 2.3 One wait for many terminals

```ceesafe
    /// From now on `tag` is sent to `notices` whenever there is something to read where there was nothing, and once
    /// when the terminal has ended. A full channel loses nothing: the tag is sent when there is room.
    public fn notify(borrow mut this, notices: borrow Channel<u64>, tag: u64);
```

A program with forty terminals gives them one channel and forty tags, and waits with `notices.recv()`,
`recvTimeout` or `recvAsync`. Its other sources can send into the same channel: a thread that accepts connections,
a timer. That is the "wait on several" the finding misses, made of what the library has: a `Channel` already is
a queue that many may write and one waits on, in a thread or in a task.

### 2.4 What this ADR leaves

- **A general wait on several descriptors** (sockets, pipes, files). `notify` covers terminals; sockets and pipes
  have their async reads. A `poll` for everything is a design of its own.
- **A folder for the child.** `Process.spawn` gives a child the parent's, and so does this. RexCee starts a pane in
  a folder; until `ChildOptions` can name one, `sh -c 'cd "$1" && exec "$2"'` does it.
- **Which program is in front** (RexCee's `front`, `frontName`, `frontFolder`): `tcgetpgrp` and then the system's
  process tables, different on every system.
- **The terminal's settings** (echo, raw) from the owner's side. The program in the terminal sets them.
- **The interpreter.** `ceesafec run --interp` gives `Err(IoError.Unsupported)` until the seed compiler has the
  calls, as `RawTerminal.open` does there (ADR 0468 §2.6).

## 3. Alternatives

1. **A package under CeeSafeLibs** and not lib/std, which the finding also names. Against: it would still be
   `unsafe` and C declarations, only in one place; the runtime already has the child processes, the environment
   and the terminal code this needs; and lib/std is where `Process.spawn` and `RawTerminal` are.
2. **`ChildStream.Terminal`**, a fourth kind of stream for `Process.spawn`. Against: a terminal is one thing for
   all three streams, it has a size, and its end is not a pipe's: `ChildProcess` would grow `resize`, `hangUp` and a
   fourth reader that exist only in that case.
3. **`posix_spawn`**, as `Process.spawn` uses. It works on Linux (§1.3). Against: it leans on the flag for a new
   session and on Linux' rule that opening a terminal makes it the controlling one, and neither is on every Unix.
4. **No thread: the descriptor itself**, with `poll`. Against: it is Unix only, and the second half of the finding
   would stay as it is.
5. **A general `poll` first**, and terminals on top of it. Against: much larger, and nobody has asked for more than
   terminals.

## 4. Consequences

- RexCee can drop its own code for the start, the size, the end and the waiting, and keeps what it has for the
  program in front and for Linux' control groups. ceessh and ceesafe-editor were not read for this draft.
- One more thread for each terminal a program opens.
- Windows before 1809 has none.
- No program that compiles today changes: everything is new.

## 5. Questions, answered as recommended

1. **In lib/std** and not a package (recommended; alternative 1).
2. **Part 2, `notify`, with part 1** (recommended): without it a program with several terminals has to ask each
   in turn, or be async. The other answer is part 1 alone.
3. **Windows in the same change** (recommended), built with the cross-compiler here and run by the Windows job of
   the pull request's checks. If it cannot be made to pass there, it is left as `Unsupported` and said so.
4. **`fork` on Unix** (recommended; alternative 3).
5. **No folder, no program in front** in this change (recommended; §2.4).
6. **The drop hangs up** (recommended): a terminal nobody holds is a closed window. A program that is to live on
   is started with `Process.spawn`.

## 6. Tests (as planned)

- A corpus program: start `sh` with a size, read `stty size`, write a line and read its echo, `resize` and read
  the new size, a child that ends with a status, one that is hung up, one that is killed, `spawn` of a program that
  is not there, two terminals on one `notify` channel, and `readAsync`. Unix only at first; its Windows twin with
  `cmd`.
- A step of the contract suite beside `raw terminal`, for what needs a program of the suite on the other end.
- The full suite once, on the finished change (AGENTS.md).

## 7. As built

What the build added:

- `lib/std/host.cee`: `ChildTerminal` (about 300 lines with its documentation) and the declarations of the runtime's
  eight functions; the library's sources and `spec/api/std.md` regenerated.
- `runtime/hosted/ceesafe_rt_io.c`: `ceesafe_host_terminal_start`, beside the other children, whose environment,
  argument and `PATH` code it uses: POSIX (about 180 lines), Windows (about 110) and CosmoOS (`EOPNOTSUPP`).
  `runtime/hosted/ceesafe_rt_terminal.c`: the terminal's other end, `ceesafe_terminal_child_open`, `_write`,
  `_resize`, `_signal`, `_notify`, `_idle` and `_close` (about 420 lines for POSIX and Windows). `rt.h`;
  `src/library/runtime.cee` regenerated; a comment in `src/backend/c_backend.cee`, whose rule for linking the file
  (the generated C calls `ceesafe_terminal_`) already covers the new names.
- `src/interpreter/io.cee`: the eight functions' shapes and answers (`Unsupported`).
- `spec/type-system.md` §26.36; `spec/c-backend.md`; `spec/testing.md`; `spec/threat-model.md`'s counts;
  `guide/builtins.md`; `src/library/documents.cee` regenerated.
- `tools/child_terminal_check.py`, its step `child terminal` in `tools/contract_tests.py` and in the tools job of
  `.github/workflows/tests.yml`; `run-pass/adr0470-child-terminal.cee`, and a step for it in
  `.github/workflows/windows.yml`; an exemption in `tools/runtime_panics_check.py` (14 below); one `ROADMAP.md`
  row.

Where the build differs from the draft:

1. **No Windows job runs on a pull request.** Question 3 said the Windows part would be "run by the Windows job of
   the pull request's checks". There is none: `.github/workflows/tests.yml` runs on Linux, and
   `.github/workflows/windows.yml` runs when a release is tagged or when it is started by hand. So the Windows part
   compiles (MinGW-w64's gcc, `-Wall -Wextra -Werror`) and **was not run**; it is the pseudo console's usual shape,
   written from Microsoft's documentation. `windows.yml` now has a step that runs the corpus program there, built
   with `cl`: started by hand on the change's branch it is the run the draft promised, and until it has passed the
   Windows part stands as the raw terminal's did after ADR 0468 (§8 there).
2. **The reads give a count, not a `Result`**: `read` is `usize`, `readTimeout` and `poll` are `usize?`, and
   `readAsync` is `Result<usize, AsyncError>`, as `RawTerminal`'s waits have no `IoError` either. Nothing a read
   does can fail: the runtime's thread reads the terminal, and what it meets there is the terminal's end.
3. **The words of a channel, not a buffer.** The thread sends what it read into a `Channel<u64>` lib/std made, one
   to seven bytes to a word, and waits for room, as the raw terminal's thread does with a `Channel<u32>`. So the
   four reads are the channel's four receives, Windows needs no second mechanism, and a program that is not read is
   held back as by a full pipe.
4. **`notify` sends the tag once at once**, then whenever the program has printed something after a read found
   nothing, and at the end. The first notice is for what the terminal held before anybody was to be told. Between a
   notice and the read that finds nothing no second notice is sent, so a terminal that prints much sends few. The
   library tells the runtime that a read found nothing (`_idle`) and then looks once more, so that nothing printed
   in between goes unnoticed.
5. **On Windows the terminal ends with the program.** A pseudo console's output ends only when the console is
   closed, so a wait on the child closes it when the child has ended, and `hangUp` closes it too, which ends the
   terminal. On Unix the terminal ends when every process that had it has closed it, as §2.1 says.
6. **The size is given from the child's end**, after it has opened the terminal (`TIOCSWINSZ`, before `execve`), and
   not from the owner's end before `fork`: every system takes a size from that end.
7. **`ptsname` under a lock**, not `ptsname_r` or `TIOCPTYGNAME`: one call that every one of the three systems has.
8. **The runtime finds the program on `PATH` itself** (the child's when the options set it, ADR 0259, else this
   process's), since `execve` searches none; `Process.spawn` leaves that to `posix_spawnp`.
9. **The child has no other descriptor of the program's**: `close_range` on Linux, `closefrom` on FreeBSD, and
   otherwise each number up to the limit on open files, as `Process.spawn`'s file actions do where they can. The
   runtime's own descriptors close on `execve` anyway; this is for what a program opened through C.
10. **`hangUp` and `kill` also reach the group in front of the terminal** when that is not the program's own, as a
    terminal that goes away does. A group that is gone is no error, and once the program's exit was seen its
    process is not signalled.
11. **A typed byte after the terminal's end is not always an `Err`.** Linux takes it and drops it; §26.36 says so.
12. **The start is in `ceesafe_rt_io.c`**, not in `ceesafe_rt_terminal.c`, where the draft put both halves: it is
    made of the child processes' own functions, which are that file's.
13. **A fault of ADR 0468's runtime, found while this one was written, is fixed with it.** `cee_terminal_enter`, the
    lock around a raw terminal's `open` and `close`, tested the compare-exchange as if it answered whether the lock
    was taken; it answers the value before. One thread alone was served rightly; two threads that opened or closed
    a `RawTerminal` at the same moment were not kept apart. The loop now waits while the value before is not 0. No
    test is added for it: the two threads would have to meet within a few instructions.
14. **`tools/runtime_panics_check.py` does not look into `cee_terminal_child`.** `ceesafe_host_terminal_start` is
    `@neverPanics`, as `ceesafe_host_child_start` is, and the check (ADR 0439 §2.4) found a stop of the process on
    its way: the `_exit(127)` of the forked child whose `execve` failed. That ends the child, which is not the
    program yet, and never the process that called; the check reads text and cannot tell the two apart. So the
    function that runs in the child only is the check's second exemption, with that reason beside it. What it calls
    besides is the system's (`setsid`, `open`, `ioctl`, `dup2`, `fcntl`, `sigaction`, `sigprocmask`, `close`,
    `closefrom` or `close_range`, `execve`, `write`).

After the automatic review of the pull request (156), two things changed, both of them the review's findings and
both in the Windows part, which is compiled and was not run:

1. **`hangUp` and `kill` do not close the pseudo console from the caller's thread.** Before Windows 11 24H2
   `ClosePseudoConsole` returns only when what the console still had to show was read. The runtime's thread reads
   it, but it may be waiting for room in the terminal's channel, and only the terminal's owner makes room there: an
   owner that called `hangUp` on a terminal it had not read out would have waited for ever. The two now set an
   event, and the system's pool closes the console, as it already did when the child ended. The drop still closes
   it itself, after it closed the channel, when the thread drops what it reads.
2. **A notice `notify` could not send at once is sent by the system's pool.** The runtime's thread was to send it,
   but on Windows that thread is in `ReadFile` and heard of it only with the console's next output: a shell that had
   printed its prompt and waited would never have been announced. POSIX was not affected: its thread waits on the
   terminal and on a pipe together.

What was tried (Linux x64, glibc): `tools/child_terminal_check.py`'s sixteen cases and the corpus program, built
with leak checks and interpreted; the suite's other steps are the change's `ROADMAP.md` row's.

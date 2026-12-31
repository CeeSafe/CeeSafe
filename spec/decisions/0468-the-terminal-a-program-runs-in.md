# ADR 0468 — The terminal a program runs in: its size, its changes, and keys as they are typed

- Status: **Accepted**, 2026-12-31 ("Build it", to "Should it build ADR 0468 as drafted?", with §6's six questions
  as recommended), and built: §8 says what the build adds to the draft and where it differs. The owner asked for the
  recorded gaps to be fixed ("We need to fix bugs/gaps found in CeeSafe") and picked this one ("Terminal size").
- The entry is number 39 of CeeSafe/RexCee's `CEESAFE_FINDINGS.md` (read at RexCee `d8442c5`): "`ProcessSignals` leaves
  out SIGWINCH, and `Console` neither gives keys one by one nor the terminal's size. … Wanted: a raw mode, the size, and
  its changes, in lib/std."
- §1 was read in CeeSafe's main at `8ff0404d` (0.95.138 with pull requests 142 to 147) and in RexCee's sources. §3 was
  tried on Linux x64 with a small C program on a pseudo-terminal, before the build. The build was tried on Linux
  x64 (§8). Nothing was run on a Mac or on Windows.
- **Decision, two parts:**
  1. `Console.terminalSize(stream)` gives the columns and rows of a standard stream's terminal, with nothing changed.
  2. `RawTerminal` (lib/std) is the program's own terminal while keys come as they are typed. One wait gives what was
     typed, a new size, or the terminal's end, for a thread, with a time limit, or for a task. Its drop puts the terminal
     back as it was.
- Scope: `lib/std/host.cee` (three types, one `Console` function); the hosted runtime (a new
  `runtime/hosted/ceesafe_rt_terminal.c`, about 390 lines of C for POSIX and Windows, and `rt.h`, with a hook the
  runtime calls on its way out of the process); the interpreter (the new runtime functions' answers);
  `spec/type-system.md`, a new §26.35; `guide/builtins.md`; a new `tools/raw_terminal_check.py` in the contract suite
  and in the pull request's tools job; one corpus test. Three lines in the checker (`Console.terminalSize`, as
  `Console.isTerminal` has), no new diagnostic, no new variant of `IoError`, and **no new variant of
  `ProcessSignal`**.

## 1. Context

### 1.1 What a program that fills its terminal needs

A file manager, a viewer, an editor in a terminal needs four things from the system:

1. **Keys as they are typed**, unprinted, without waiting for Enter, Ctrl+C included.
2. **The terminal's size**, in columns and rows.
3. **Word of a new size**, at the moment it waits for keys: a wait that ends with a key or with a resize.
4. **The terminal as it was**, when the program ends, however it ends.

### 1.2 What CeeSafe has (read on main)

- `Console.isTerminal(stream)` (ADR 0221 §2.3) says whether a standard stream is a terminal. That is all.
- `Console.read` and `Console.readLine` read standard input in the terminal's line mode: nothing arrives before Enter.
- `ProcessSignals` (ADRs 0125, 0140, 0326) takes `SIGINT`, `SIGTERM`, `SIGHUP`, `SIGUSR1` and `SIGUSR2`. `SIGWINCH`, the
  POSIX word of a new size, is not among them.
- lib/std has no time-limited read of standard input.

### 1.3 What RexCee wrote instead (read at `d8442c5`)

`wire/src/screen.cee` (109 lines) over about a hundred lines of `unsafe` in `wire/src/system.cee` and
`wire/src/windows.cee`:

- POSIX: `tcgetattr`, `cfmakeraw`, `tcsetattr`; `ioctl(TIOCGWINSZ)`, whose request number differs between Linux and
  macOS; `signal(28, …)` for SIGWINCH, with a handler that sets a flag; `poll` and `read` on descriptor 0. `struct
  termios` is passed as 256 bytes of room, since its size differs between the systems.
- Windows: `GetConsoleMode` and `SetConsoleMode` on both handles (keys as a Unix terminal sends them, output that heeds
  escape sequences), `GetConsoleScreenBufferInfo` for the size, and a thread in `ReadConsoleW` that sends into a
  channel, because the wait has no time limit. It hears of a new size only by asking again.

ceessh and ceesafe-editor also call `tcsetattr`, but for the pseudo-terminals they open for others, which is finding 4
and not this ADR.

### 1.4 Two facts that shape the answer

- **Windows sends a new size with the keys.** The console puts a record of the new size into the same queue as the key
  records (`ReadConsoleInputW`, with `ENABLE_WINDOW_INPUT`). There is no signal for it.
- **SIGWINCH ends no process.** Its default is to be ignored. `ProcessSignals` is, in its own words, the subscription
  "to the requests to end" the process, and each variant added to `ProcessSignal` is a source change for every
  exhaustive `match` on it (ADR 0326 §4 records the last one).

## 2. Decision

```ceesafe
/// A terminal's size in character cells.
public struct TerminalSize {
    public columns: u32;
    public rows: u32;
}

/// What a wait on a `RawTerminal` gives.
public enum TerminalInput {
    /// So many bytes were written to the start of the buffer: what was typed, as the terminal sends it.
    Bytes(usize),
    /// The terminal was given a size: the size it has now.
    Resized(TerminalSize),
    /// The terminal is gone, or its input has ended. Every later wait gives this again.
    Closed,
}

@noncopy
public struct RawTerminal {
    public fn open() -> Result<RawTerminal, IoError>;
    public fn size(borrow this) -> TerminalSize;
    public fn poll(borrow mut this, into: SliceMut<u8>) -> TerminalInput?;                    // never waits
    public fn read(borrow mut this, into: SliceMut<u8>) -> TerminalInput;                     // blocks the thread
    public fn readTimeout(borrow mut this, into: SliceMut<u8>, ms: u64) -> TerminalInput?;    // null: nothing in time
    public async fn readAsync(borrow mut this, into: SliceMut<u8>) -> Result<TerminalInput, AsyncError>;
}   // its drop puts the terminal back

// in Console:
public fn terminalSize(stream: ConsoleStream) -> TerminalSize?;
```

### 2.1 `Console.terminalSize(stream)`

- The columns and rows of the terminal that the standard stream is, or `null` when the stream is no terminal or the
  terminal tells no size (a size of 0 by 0, as some pseudo-terminals give).
- It changes nothing and needs no `RawTerminal`: a program that only wraps its lines or draws a progress bar asks
  `Console.terminalSize(ConsoleStream.Output)` and is done.
- POSIX: `ioctl(TIOCGWINSZ)`. Windows: the window's rectangle of `GetConsoleScreenBufferInfo` (for `Input`, of the
  console's active screen buffer).

### 2.2 `RawTerminal.open()`

- Needs standard input to be a terminal: `Err(IoError.Unsupported)` otherwise, and on a system without terminals
  (CosmoOS today, the interpreter). `Err(IoError.AlreadyExists)` while another `RawTerminal` lives: there is one for
  the process at a time, as with `ProcessSignals`.
- **POSIX:** the settings of descriptor 0 are kept and then changed as `cfmakeraw` changes them: no echo, no line
  editing, no signals from keys (Ctrl+C is the byte 3, Ctrl+Z the byte 26, Ctrl+\ the byte 28), no flow control, eight
  bits, and **no change of what is written** (a line feed is a line feed: a program writes `\r\n`).
- **Windows:** the modes of both console handles are kept. Input becomes `ENABLE_VIRTUAL_TERMINAL_INPUT` with
  `ENABLE_WINDOW_INPUT`: keys arrive as the escape sequences a Unix terminal sends, and Ctrl+C is the byte 3. Output
  gains `ENABLE_VIRTUAL_TERMINAL_PROCESSING` and `DISABLE_NEWLINE_AUTO_RETURN`, so that what a program writes means the
  same on every system. These are the modes RexCee sets today.
- Nothing is written to the terminal. Another screen, a hidden cursor, the mouse, marks around what is pasted: those
  are escape sequences that the program writes with `Console.write`, and takes back before the drop.
- While it lives, the program reads its keys from it. `Console.read` and `Console.readLine` are not for the same
  bytes: which of the two a byte reaches is not defined.

### 2.3 The waits

- `read` waits for the first of: bytes, a new size, the end. `poll` gives what is there or `null` at once.
  `readTimeout` gives `null` when nothing came within `ms` milliseconds. `readAsync` parks the task, and gives
  `Err(AsyncError.Cancelled)` if the task is cancelled first, losing nothing. `read` and `readTimeout` block a thread,
  so in async code they are N0295, as any blocking wait.
- **Bytes** are what the terminal sent, in order, UTF-8 for characters and escape sequences for the other keys, the
  mouse and pasted text. A wait takes all that is there, up to the buffer's length. An escape sequence or a character
  may be divided between two waits, as with any read. Turning bytes into keys is not lib/std's: the sequences differ
  by terminal and by what the program asked of it.
  On Windows the console's UTF-16 is turned into UTF-8, and the first half of a pair waits for its second.
- **Resized** carries the size the terminal has when the wait returns. Several changes that nobody took are one. It
  also comes when the terminal is given the size it already had, which is how a terminal asks to be drawn anew.
  `size()` asks at any time.
- **Closed** comes at the end of the input or when the terminal goes away, and then again on every wait.
- Before `read` and `readTimeout` standard output is flushed, as `Console.readLine` does, so that what was drawn is
  seen first. `poll` and `readAsync` do not flush (§8).

### 2.4 Putting the terminal back

- **The drop** puts the kept settings back (both handles' modes on Windows) and ends the wait's thread (§2.5). What
  was typed and not read may be lost with it: what the thread had taken from the terminal is dropped, and what the
  terminal still held stays for whoever reads next (§8).
- **`Process.exit` and a panic** put them back too: the runtime does it on its way out of the process, a panic
  before its line is printed, so a program that ends by either leaves a usable shell.
- **A signal that ends the process does not**, as in C: `SIGTERM` or `SIGHUP` with no `ProcessSignals` subscription
  ends the process at once with the terminal still raw. A program that fills its terminal subscribes, and drops its
  `RawTerminal` when it is asked to end. (Ctrl+C is no such signal here: it is a byte, §2.2.)
- A child made by `Process.spawn` inherits the terminal as it is at that moment, raw or not.

### 2.5 The runtime

One mechanism for all four waits on every system, as ADR 0125 §2.1 chose for signals: **a thread of the runtime that
sends into a channel the library made.** It exists only while a `RawTerminal` lives.

- POSIX: the thread waits in `poll` on descriptor 0 and on a pipe. A `SIGWINCH` handler, installed by `open` and taken
  away by the drop with the old action restored, writes one byte to the pipe, which is all it does (async-signal-safe,
  as ADR 0125's). The drop wakes the thread through the same pipe and joins it.
- Windows: the thread waits on the console's input handle and on an event of its own, reads records with
  `ReadConsoleInputW`, sends the characters of key records and the word of a size record, and ends when the drop sets
  the event.
- Unlike a signal, a key is never dropped: when the channel is full the thread waits for room.
- The four functions the library calls (`ceesafe_host_terminal_size`, `ceesafe_terminal_open`,
  `ceesafe_terminal_close`, `ceesafe_terminal_resize_taken`) are hosted only (§8).

### 2.6 The interpreter

Under `run --interp`, `Console.terminalSize` is `null` and `RawTerminal.open` is `Err(IoError.Unsupported)`. The
draft had `Console.terminalSize` ask for the interpreter's own streams. That cannot be built yet, for the reason ADR
0125 §2.2 gives: the interpreter is part of `ceesafec`, which the release's seed compiler builds with its own, older
runtime, and that runtime has no function that asks a terminal for its size. It can follow once the seed has one.

## 3. Checks before the build

Tried here, Linux x64, with a C program of 49 lines that does what §2.2 to §2.5 say for POSIX (a `poll` on descriptor 0
and a pipe in place of the thread), run on a pseudo-terminal by a Python script that types, resizes and reads the
terminal's settings before, during and after:

- 80 by 24 is read at the start. After `cfmakeraw`, `a` arrives as the byte 97 at once, Ctrl+C as the byte 3 (the
  program lives), the Up key as 27 91 65, `é` as 195 169.
- Setting the pseudo-terminal to 132 by 40 ends the wait, and 132 by 40 is read.
- Echo and signals are on before, off during and on after. The settings after equal the settings before, both when
  the program puts them back itself and when it calls `exit` elsewhere and `atexit` does it.

Not tried: macOS and FreeBSD (the same POSIX calls; RexCee runs them on macOS today), Windows (the calls are those
RexCee makes today, but for `ReadConsoleInputW` with `ENABLE_WINDOW_INPUT`, which RexCee does not use), the thread and
the channel, and a panic's way out.

## 4. Alternatives

- **`SIGWINCH` as a sixth `ProcessSignal`.** It would serve POSIX only. On Windows the library would need a thread
  that reads the console's records to make one up, and that thread would take the keys from whoever reads them. It
  breaks every exhaustive `match` on `ProcessSignal` again. And a program would wait on two things, keys and
  signals, where it wants one wait. Refused.
- **No thread on POSIX: `poll` in the calling thread, and the reactor for tasks.** Less machinery there, but Windows
  needs the thread anyway (a console's handle is, as far as I know, not one a completion port takes; RexCee uses a
  thread for the same reason), and then there are two designs to test. ADR 0125 weighed the same and chose the thread.
- **Keys decoded by lib/std** (an enum of keys with modifiers). It would be a terminal library inside lib/std: the
  sequences depend on the terminal and on the protocols the program switched on. Left to packages.
- **Raw input only, with output left as it was** (a line feed still returns the carriage). Friendlier to a program
  that prints lines while raw, but not what "raw" means anywhere else, and Windows would need the opposite setting
  to match. See question 3.
- **A shared package under CeeSafeLibs instead of lib/std.** It would still need its own `unsafe` and C types of two
  systems, which is the finding. The size alone (§2.1) is wanted by any program that prints columns.

## 5. Consequences

- RexCee can drop `unixRaw`, `unixUsual`, `unixScreen`, `unixTyped`, `watchSize`, `windowsRaw`, `windowsUsual`,
  `windowsScreen` and `windowsTyped`, its key thread, and the `termios`, `ioctl` and `signal` declarations, and it
  hears of a new size on Windows at once.
- Three public names join lib/std: `TerminalSize`, `TerminalInput`, `RawTerminal`. A package's own type of the same
  name hides the library's (type-system.md §2), so no program stops compiling. None of the fourteen repositories
  cloned here declares one of the three names (ceessh has a `struct Terminal`, RexCee an `OwnScreen`).
- A program that is ended by `SIGTERM` while raw, and has no subscription, leaves its terminal raw (§2.4). That is
  said in the documentation of `open`.
- The Windows half is written from Microsoft's documentation and RexCee's working code, compiled here with a
  Windows cross-compiler and by the release's Windows build, and run by nobody yet: whether GitHub's Windows machines
  give a program a console was not checked. The first run on a real console is the owner's or RexCee's.
- The pull request's tools job gains one step, `raw terminal`. **That changes the checks other sessions' pull requests
  run**, so the owner's other sessions should know of it.

## 6. Questions, answered as recommended

1. **The names.** `RawTerminal`, `TerminalSize`, `TerminalInput`, and `Console.terminalSize`. Recommended as written:
   `RawTerminal.open()` reads as `ProcessSignals.subscribe()` does, a value made by its own type and ended by its
   drop.
2. **Where a new size is told: in the terminal's own wait, or as a `ProcessSignal`?** In the wait (§1.4, §4).
3. **Does raw mode also stop the terminal from changing what is written?** Yes, as `cfmakeraw` and as RexCee does
   today: then the bytes a program writes are the bytes the terminal gets, on every system. The cost: a program writes
   `\r\n`, and a panic's message printed while raw starts where the cursor is. (The runtime puts the terminal back
   before it prints a panic, §2.4, so the message itself is whole.)
4. **Should the terminal be put back when a signal ends the process?** No (§2.4). Doing it would need the library to
   take `SIGTERM` and `SIGHUP` itself, which is `ProcessSignals`' place.
5. **The interpreter.** `terminalSize` now, `RawTerminal` later, in an ADR of its own if it is wanted (§2.6).
   As built, `terminalSize` waits too: §2.6 says why.
6. **A terminal other than the standard streams'** (`/dev/tty`, `CONIN$`, for a program whose input is a pipe, as a
   pager's is). Left out. `open` could later take the place of the terminal without changing what is here.

## 7. Tests

- `tools/raw_terminal_check.py`, POSIX only (it needs a pseudo-terminal, which Python's `pty` gives): a CeeSafe program
  under it prints what it reads. Checks: the size at the start; a key, Ctrl+C, an arrow key and a two-byte character
  as bytes; a resize as `Resized` with the new size, and two resizes nobody took as one; `readTimeout` giving `null`;
  `poll` giving `null`; `Closed` when the pseudo-terminal is closed, and again; `readAsync` raced against a timer; a
  second `open` as `AlreadyExists`; the settings equal before and after for a drop, for `Process.exit` and for a
  panic; `Console.terminalSize` for each stream.
- A corpus test, run where there is no terminal (as the corpus runs): `Console.terminalSize` is `null` for all three
  streams and `RawTerminal.open()` is `Err(IoError.Unsupported)`, built and interpreted.
- The release's Windows and FreeBSD builds compile the runtime's new file.

## 8. As built

What the build added:

- `lib/std/host.cee`: `TerminalSize`, `TerminalInput`, `RawTerminal`, `HostServices.terminalSize`, and the
  declarations of the runtime's four functions; `spec/api/std.md` and the library's sources regenerated.
- `runtime/hosted/ceesafe_rt_terminal.c` (new; linked into a program whose C calls `ceesafe_terminal_`),
  `ceesafe_host_terminal_size` in `ceesafe_rt_io.c`, `ceesafe_exit_hook` in `ceesafe_rt_hosted.c` and its call in
  `ceesafe_rt_core.c`'s panic path, `rt.h`; `tools/gen_runtime.py`'s list, `src/backend/c_backend.cee`'s choice of
  the file, `src/library/runtime.cee` regenerated; `spec/threat-model.md`'s counts.
- `src/check/expr.cee`: `Console.terminalSize`, beside `Console.isTerminal`. `src/interpreter/io.cee`: the four
  functions' answers (§2.6).
- `spec/type-system.md` §26.35 and a line in §26.15; `spec/c-backend.md`; `spec/testing.md`; `guide/builtins.md`;
  the book's Appendix C row for `Console.terminalSize`; `src/library/documents.cee` regenerated.
- `tools/raw_terminal_check.py`, its step `raw terminal` in `tools/contract_tests.py` and in the tools job of
  `.github/workflows/tests.yml`; `run-pass/terminal-none.cee`; one `ROADMAP.md` row.

Where the build differs from the draft:

1. **The interpreter gives no size** (§2.6): `Console.terminalSize` is `null` there, where question 5 said it would
   answer.
2. **`poll` and `readAsync` do not flush standard output.** `Console.flush` is console I/O, which a task may not do
   (N0295), and `poll` never waits, so a task may call it. A task writes with `AsyncConsole`, which holds nothing
   back; a thread that draws and then only polls calls `Console.flush()` itself.
3. **No `atexit`.** The draft's trial put the terminal back from an `atexit` handler. The runtime registers none
   (ADR 0088), so it has a hook of its own, `ceesafe_exit_hook`, which `ceesafe_platform_exit` and
   `ceesafe_platform_abort` call and a panic's path calls before it prints. A C host that embeds CeeSafe and calls
   C's `exit` itself is not covered: its `RawTerminal` values' drops are.
4. **A fourth runtime function**, `ceesafe_terminal_resize_taken()`: the thread sends one word of a new size for all
   that nobody took, and the library says with this call that it took it, so the next change is told again.
5. **The size's function is `ceesafe_host_terminal_size`, in `ceesafe_rt_io.c`**, beside `ceesafe_host_is_terminal`:
   a program that only asks for the size then links no terminal thread.
6. **`size()` gives 80 by 24 for a terminal that tells no size**, so that `Resized` always carries one. It asks
   standard output's terminal first and standard input's when output is redirected.
7. **The check is `tools/raw_terminal_check.py`**: `tools/terminal_check.py` is ADR 0221's.
8. **The checker has three new lines**, since `Console`'s members are resolved there one by one.
9. **The drop does not empty the terminal's own queue.** The draft said that what was typed and not read is dropped.
   The bytes the thread had taken are; those the terminal still held are left, so that what a person types ahead
   while a program ends reaches the shell, as it does after any other program.

After the automatic review of the pull request (149), four things changed, all of them the review's findings:

1. **A cancelled task's `readAsync` takes nothing.** It returned what was held or queued without looking at the
   task's flag, which type-system.md §40.7 forbids: a cancelled task's next waiting operation is `Cancelled` at once.
   It now asks first, as `Channel.recvAsync` does. The check has the case, and fails on the code before the fix.
2. **The exit hook is an address read and written atomically** (`ceesafe_exit_hook`, a `uint64_t`;
   `ceesafe_run_exit_hook` loads it once and calls what it loaded): a thread may panic while another opens or drops
   the terminal, and the plain pointer was a data race in C.
3. **Windows: the character NUL.** A key record without a character was skipped, and so were Ctrl+Space and Ctrl+2,
   which a terminal sends as the byte 0. Those two are now sent. Compiled, not run, as the rest of the Windows half.
4. **The check does not depend on how bytes are divided between waits.** The runtime's thread sends bytes one at a
   time, so three bytes typed together may come as one wait or as two. The check now joins `bytes` lines that follow
   each other, and asks only that no wait gives more than the buffer holds.

What was tried, Linux x64, with the compiler built from this tree:

- `tools/raw_terminal_check.py`, ten cases on a pseudo-terminal: the size for a terminal and for a pipe; a second
  `open`; `poll` and `readTimeout` with nothing typed; a key, Ctrl+C, an arrow key and a two-byte character; thirteen
  bytes into a buffer of eight; a new size, the same size told again, and two sizes nobody took as one; the terminal's
  end, twice; `Process.exit` and a panic while raw, with the settings afterwards equal to those from before;
  `readAsync` against a timer, and of a task cancelled while a key waits, with each reactor; a second `open` after the
  drop; and `Unsupported` with a pipe and under `run --interp`.
- The runtime's four changed files and the new one compile without a warning under gcc and clang with strict
  warnings, and under a Windows cross-compiler (mingw-w64, gcc 13).

Not tried: any run on Windows, macOS or FreeBSD. On Windows nothing of §2.2's modes, of `ReadConsoleInputW` or of
the UTF-16 conversion has run; the code compiles.

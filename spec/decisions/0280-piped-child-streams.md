# ADR 0280 — Piped child streams: a child's standard input, output and error as pipes to its parent

- Status: **Accepted** 2026-11-29. The owner chose it over keeping a C pipe binding in Cee Support's helper ("CeeSafe
  ADR for pipes"), whose port from Go to CeeSafe needed to talk to its capture process through its standard input
  and output.
- Scope: `lib/std/host.cee` (`ChildStream.Piped`, `ChildProcess.takeInput`/`takeOutput`/`takeErrors`, `ChildInput`,
  `ChildOutput`), `runtime/hosted/ceesafe_rt_io.c` (`ceesafe_host_child_start_with`'s pipes,
  `ceesafe_host_pipe_read`/`_write`/`_close`; POSIX, Windows, CosmoOS), `runtime/include/ceesafe/rt.h`, the
  interpreter's host services, type-system.md §26.16, `spec/api/std.md`, `tools/child_check.py`.

## 1. Context

- `Process.spawn` (ADR 0169) gives a child the parent's streams or none. A program that drives another through its
  standard input and output (a helper process, a tool with a line protocol) cannot be written in CeeSafe: Cee
  Support's session helper talks to its screen-capture process that way, and its port from Go reached for C
  (`posix_spawn` and `CreateProcess` with pipes) because lib/std had no such stream.
- `Process.capture` collects a finished child's output through files (ADR 0028): it is for a program that runs to its
  end, not one that is spoken to while it runs.

## 2. Decision

```ceesafe
var child = Process.spawn(path, arguments, ChildOptions.streams(ChildStream.Piped, ChildStream.Piped, ChildStream.Null))?;
var input = child.takeInput()!;      // ChildInput: the child's standard input
var output = child.takeOutput()!;    // ChildOutput: its standard output
input.write("frame\n".bytes())?;     // waits while the pipe is full; BrokenPipe once the child is gone
let n = output.read(mut buffer[..])?; // waits for the child; 0 at the end
```

- **`ChildStream.Piped`**: a pipe between the stream and this process. The runtime makes it when the child starts,
  moves the child's end onto its stream (POSIX: `dup2` in the spawn's file actions, before the handover's moves of
  ADR 0173; Windows: an inheritable end in `STARTUPINFO`), closes that end in the parent, and keeps the parent's end
  close-on-exec (POSIX) or not inheritable (Windows), so no other child gets it.
- **`ChildProcess.takeInput()`, `takeOutput()`, `takeErrors()`**: the parent's end, once (null after, and for a stream
  not piped). Dropping the `ChildProcess` closes the ends not taken.
- **`ChildInput.write(bytes)`** writes all of them, waiting while the pipe is full. When the child no longer reads,
  `IoError.BrokenPipe`: POSIX's SIGPIPE, which would end the program, is never raised (macOS: `F_SETNOSIGPIPE` on the
  end; elsewhere it is blocked for the write and taken back if the write raised it, whatever the write returned);
  Windows reports a broken pipe.
  **`ChildOutput.read(into)`** waits until the child has written and gives how much, 0 once the child closed the
  stream (or ended) and all was read. Dropping either closes its pipe: the child then reads the end of its input.
- **Blocking**: both wait (`@effects(sleep)`), so async code calls them through `Async.blocking`, as for a file.
- **`Process.run`/`runWith`** wait for the child: a piped stream there is closed at once, so the child cannot wait
  on a pipe no one reads.
- **Elsewhere**: CosmoOS and the interpreter start no children (`Unsupported`), as before.
- **Compatibility**: a new variant of a public enum. A `match` on `ChildStream` that names each variant without a `_`
  arm is N0256 until it has a `Piped` arm. The corpus had one (`run-pass/adr0257-os-strings.cee`); lib/std, the
  guide and the book have none.

## 3. Alternatives

- **Async pipe reads and writes** (on the reactor): a later step if a program needs many children at once; a helper
  that talks to one child reads it on a blocking worker.
- **A C binding in the program** (what Cee Support's helper had): it works, on two systems, with its own handling of
  SIGPIPE and inheritance; the owner chose to have it in lib/std.

## 4. Questions

- None open.

## 5. Testing

- `tools/child_check.py` (2026-11-29): a child that echoes its piped input in capitals to its piped output, and writes
  to its piped error, until its input ends; each end taken once; writing to a child that has ended is `BrokenPipe`
  and the parent goes on; `Process.run` with piped streams ends. 6 cases, 0 problems on macOS (arm64), Linux (Debian
  13, mqadar) and Windows 11 (x64, built from the seed with gcc).
- 2027-01-02, after 0.95.141 (the editor's CEESAFE_GAPS.md, row 76): on Linux a write of a million bytes to a child
  that read a part and ended closed the parent with SIGPIPE. A write that waits on a full pipe and has moved a part
  when the reader goes returns that part, and the system raises the signal beside it; the runtime took the signal
  back only after a write that failed with EPIPE. It now takes back one that the write raised whatever the write
  returned, as `sendfile`'s guard does (ADR 0078 §2), and the write after it is `BrokenPipe`. `tools/child_check.py`
  has the case: a child that reads one line of a megabyte and ends.

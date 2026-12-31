#!/usr/bin/env python3
"""Checks of `RawTerminal` and `Console.terminalSize` (ADR 0468, type-system.md §26.35) that the corpus cannot make,
since the corpus gives every program pipes: a program runs on a pseudo-terminal (Python's `pty`, POSIX only), which
is its controlling terminal, and tells on standard error, a pipe, what each of its waits gave. The check types,
resizes the terminal and closes it, and reads the terminal's settings before, while and after the program runs.

1. sizes: `Console.terminalSize` is the terminal's size for a stream that is the terminal and `null` for a pipe.
2. keys: a second `open` is `AlreadyExists`; `poll` and `readTimeout` give `null` while nothing is typed; a key, Ctrl+C
   (the byte 3: the program lives), an arrow key and a two-byte character come as bytes, in one wait or divided
   between several; thirteen bytes come in waits of eight at most to a buffer of eight; a new size comes as `Resized` with it, also when it is the size the terminal had;
   two new sizes that nobody took are one, with the newer. While the program runs the terminal neither echoes nor
   takes signals from keys nor changes what is written; after it, its settings are those from before.
3. closed: the terminal goes away: `Closed`, and `Closed` again.
4. exit, panic: `Process.exit` and a panic while the terminal is raw leave its settings as they were before.
5. async: `readAsync` raced against a timer loses to it while nothing is typed, and the next `readAsync` gives the key
   typed after that; the `readAsync` of a task that is cancelled while a key waits leaves the key (type-system.md
   §40.7), and the next gives it.
6. reopen: after the drop the terminal is as before, and can be opened again.
7. none: with standard input a pipe, `open` is `Unsupported`.
8. interpreted (`ceesafec run --interp`): `Console.terminalSize` is `null` and `open` is `Unsupported` (ADR 0468 §2.6).

POSIX only: elsewhere it reports that it was skipped. On Windows the program is tried by hand in a console
(tools/raw_terminal_check.py --write DIR writes it).

usage: python3 tools/raw_terminal_check.py --compiler out/ceesafec
"""

import argparse
import os
import select
import struct
import subprocess
import sys
import tempfile
import time

PROGRAM = r"""
fn told(got: TerminalInput, bytes: Slice<u8>) -> u32 {
    match (got) {
        TerminalInput.Bytes(n) => {
            Console.writeError("bytes");
            for (i in 0..n) {
                Console.writeError(" ");
                Console.writeError(bytes[i] as u32);
            }
            Console.writeErrorLine("");
            return if (n > 0) bytes[n - 1] as u32 else 0;
        }
        TerminalInput.Resized(size) => {
            Console.writeErrorLine($"resized {size.columns} {size.rows}");
            return 0x100;
        }
        TerminalInput.Closed => {
            Console.writeErrorLine("closed");
            return 0x101;
        }
    }
}

fn say(name: StringView, size: TerminalSize?) {
    match (size) {
        Some(s) => { Console.writeErrorLine($"{name} {s.columns} {s.rows}"); }
        null => { Console.writeErrorLine($"{name} none"); }
    }
}

fn opened() -> RawTerminal? {
    match (RawTerminal.open()) {
        Ok(t) => { return Some(t); }
        Err(e) => {
            Console.writeErrorLine(if (e is IoError.Unsupported) "unsupported" else "another error");
            return null;
        }
    }
}

fn keys(terminal: borrow mut RawTerminal) {
    let second = RawTerminal.open();
    Console.writeErrorLine(if (second is Err(e) && e is IoError.AlreadyExists) "second: exists" else "second: wrong");
    say("raw", Some(terminal.size()));
    var room = [0u8; 8];
    Console.writeErrorLine(if (terminal.poll(mut room[..]).isNull()) "poll: nothing" else "poll: something");
    Console.writeErrorLine(
        if (terminal.readTimeout(mut room[..], 50).isNull()) "timeout: nothing" else "timeout: something",
    );
    Console.writeErrorLine("ready");
    loop {
        let last = told(terminal.read(mut room[..]), room[..]);
        if (last == 'q' as u32) { return; }
        if (last == 'w' as u32) {
            // Nothing is read for a while: the sizes given meanwhile are one.
            Console.writeErrorLine("waiting");
            Thread.sleep(600);
            Console.writeErrorLine("waited");
        }
        if (last == 'x' as u32) { Process.exit(7); }
        if (last == 'p' as u32) {
            let few = [1u8, 2];
            Console.writeErrorLine(few[Process.argumentCount() + 5] as u32);
        }
        if (last == 0x101) {
            let _ = told(terminal.read(mut room[..]), room[..]);
            return;
        }
    }
}

async fn typed(terminal: borrow mut RawTerminal) -> Result<u32, AsyncError> {
    var room = [0u8; 8];
    return Ok(match (await terminal.readAsync(mut room[..])?) {
        TerminalInput.Bytes(n) => if (n > 0) room[n - 1] as u32 else 0,
        TerminalInput.Resized(_) => 0x100,
        TerminalInput.Closed => 0x101,
    });
}

async fn soon() -> Result<u32, AsyncError> {
    await Timer.sleep(100)?;
    return Ok(2000);
}

// Sleeps past the race's other task, so it is cancelled before it reads: its `readAsync` must not take the key that
// waits by then.
async fn late(terminal: borrow mut RawTerminal) -> Result<u32, AsyncError> {
    let slept = await Timer.sleep(60000);
    if (slept is Ok(_)) {
        return Ok(3000);
    }
    return await typed(terminal);
}

async fn raced(terminal: borrow mut RawTerminal) -> Result<u32, AsyncError> {
    let first = await Async.race(async () => await typed(terminal), async () => await soon())?;
    await AsyncConsole.writeErrorLine(if (first.winner == 1) "the timer first" else "a key first")?;
    await AsyncConsole.writeErrorLine("ready")?;
    let key = await typed(terminal)?;
    await AsyncConsole.writeErrorLine(if (key == 'k' as u32) "the key" else "not the key")?;
    // The checker types `z` now; the timer ends 300 ms later, when `z` has long arrived.
    let second = await Async.race(async () => await late(terminal), async () => {
        await Timer.sleep(300)?;
        return Ok(2000);
    })?;
    await AsyncConsole.writeErrorLine(if (second.winner == 1) "the timer again" else "the cancelled task read")?;
    return await typed(terminal);
}

fn main() {
    let mode = Process.argument(1) ?? "";
    if (mode == "sizes") {
        say("input", Console.terminalSize(ConsoleStream.Input));
        say("output", Console.terminalSize(ConsoleStream.Output));
        say("error", Console.terminalSize(ConsoleStream.Error));
        if (opened() is Some(terminal)) { Console.writeErrorLine("opened"); }
        return;
    }
    // A terminal that goes away sends SIGHUP: taken here, so that the program lives to hear of the end.
    let signals = ProcessSignals.subscribe();
    if (mode == "reopen") {
        if (opened() is Some(first)) { Console.writeErrorLine("opened"); }
        Console.writeErrorLine("dropped");
        Thread.sleep(300);
    }
    var terminal = opened() ?? { return; };
    if (mode == "async") {
        Console.writeErrorLine("ready");
        match (Async.run(raced(borrow mut terminal))) {
            Ok(last) => { Console.writeErrorLine(if (last == 'z' as u32) "kept" else "not kept"); }
            Err(_) => { Console.writeErrorLine("an async error"); }
        }
        return;
    }
    keys(borrow mut terminal);
}
"""


class Run:
    """A program on a pseudo-terminal of its own, 80 by 24, with standard error a pipe (or standard input one)."""

    def __init__(self, argv, piped_input=False):
        import fcntl
        import pty
        import termios
        self.termios = termios
        self.fcntl = fcntl
        self.master, slave = pty.openpty()
        fcntl.ioctl(self.master, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
        self.before = termios.tcgetattr(slave)

        def own_terminal():
            os.setsid()
            fcntl.ioctl(1, termios.TIOCSCTTY, 0)

        self.process = subprocess.Popen(argv, stdin=subprocess.PIPE if piped_input else slave, stdout=slave,
                                        stderr=subprocess.PIPE, preexec_fn=own_terminal)
        self.slave = slave
        self.seen = b""
        self.longest = 0  # the most bytes one wait gave (as far as a line arrived whole in one read of the pipe)

    def expect(self, text, seconds=20.0):
        """Reads standard error until `text` has come; false if it does not come in time or the program ends. Bytes
        that were typed together may come in one wait or divided between several, as the program's thread and the
        runtime's take turns, so `bytes` lines that follow each other count as one line, here and in `text`."""
        wanted = joined(text.encode())
        deadline = time.time() + seconds
        while wanted not in joined(self.seen):
            left = deadline - time.time()
            if left <= 0:
                return False
            ready, _, _ = select.select([self.process.stderr], [], [], left)
            if not ready:
                return False
            more = os.read(self.process.stderr.fileno(), 4096)
            if not more:
                return False
            self.seen += more
            for line in more.split(b"\n"):
                if line.startswith(b"bytes "):
                    self.longest = max(self.longest, len(line.split()) - 1)
        whole = joined(self.seen)
        self.seen = whole[whole.index(wanted) + len(wanted):]
        return True

    def type(self, data):
        os.write(self.master, data)

    def resize(self, columns, rows):
        self.fcntl.ioctl(self.master, self.termios.TIOCSWINSZ, struct.pack("HHHH", rows, columns, 0, 0))

    def settings(self):
        return self.termios.tcgetattr(self.slave)

    def is_raw(self):
        now = self.settings()
        t = self.termios
        return not (now[3] & (t.ECHO | t.ISIG | t.ICANON)) and not (now[1] & t.OPOST)

    def end(self, seconds=20.0):
        """The exit status (negative for a signal), with the rest of standard error read; None if it did not end."""
        try:
            rest = self.process.communicate(timeout=seconds)[1]
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
            return None
        self.seen += rest or b""
        return self.process.returncode

    def close(self):
        for fd in (self.master, self.slave):
            if fd is not None:
                try:
                    os.close(fd)
                except OSError:
                    pass
        self.master = None
        self.slave = None
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()
        if self.process.stderr is not None:
            self.process.stderr.close()


def joined(text):
    """`text` with each run of `bytes` lines as one line: b"bytes 27\\nbytes 91 65\\n" is b"bytes 27 91 65\\n"."""
    lines = text.split(b"\n")
    out = []
    for line in lines[:-1]:
        if line.startswith(b"bytes ") and out and out[-1].startswith(b"bytes "):
            out[-1] += line[5:]
        else:
            out.append(line)
    return b"".join(one + b"\n" for one in out) + lines[-1]


def check(problems, name, condition, what):
    if not condition:
        problems.append(f"{name}: {what}")
    return condition


def steps(problems, name, run, script):
    """Does each step of `script`: ("expect", text), ("type", bytes), ("resize", columns, rows) or ("signal", number).
    False at the first text that does not come."""
    for step in script:
        if step[0] == "expect":
            if not run.expect(step[1]):
                problems.append(f"{name}: no {step[1]!r} (seen {run.seen[-300:]!r})")
                return False
        elif step[0] == "type":
            run.type(step[1])
        elif step[0] == "resize":
            run.resize(step[1], step[2])
        elif step[0] == "signal":
            os.kill(run.process.pid, step[1])
    return True


def case_sizes(problems, argv, name, interpreted):
    run = Run(argv + ["sizes"])
    try:
        if interpreted:
            wanted = "input none\noutput none\nerror none\nunsupported\n"
        else:
            wanted = "input 80 24\noutput 80 24\nerror none\nopened\n"
        check(problems, name, run.expect(wanted), f"expected {wanted!r} (seen {run.seen!r})")
        check(problems, name, run.end() == 0, "did not end with 0")
        check(problems, name, run.settings() == run.before, "the terminal's settings are not those from before")
    finally:
        run.close()


def case_keys(problems, argv, name):
    import signal
    run = Run(argv + ["keys"])
    try:
        if not steps(problems, name, run, [
                ("expect", "second: exists\nraw 80 24\npoll: nothing\ntimeout: nothing\nready\n")]):
            return
        check(problems, name, run.is_raw(), "the terminal echoes, takes signals from keys or changes what is written")
        ok = steps(problems, name, run, [
            ("type", b"a"), ("expect", "bytes 97\n"),
            ("type", b"\x03"), ("expect", "bytes 3\n"),
            ("resize", 132, 40), ("expect", "resized 132 40\n"),
            ("signal", signal.SIGWINCH), ("expect", "resized 132 40\n"),
            ("type", b"\x1b[A"), ("expect", "bytes 27 91 65\n"),
            ("type", "\u00e9".encode()), ("expect", "bytes 195 169\n"),
            ("type", b"0123456789abc"), ("expect", "bytes 48 49 50 51 52 53 54 55\nbytes 56 57 97 98 99\n"),
            ("type", b"w"), ("expect", "waiting\n"), ("resize", 100, 30), ("resize", 90, 20),
            ("expect", "waited\nresized 90 20\n"),
            ("type", b"q"), ("expect", "bytes 113\n"),
        ])
        if ok:
            check(problems, name, run.end() == 0, f"did not end with 0 (seen {run.seen!r})")
            check(problems, name, b"resized" not in run.seen, f"two sizes nobody took were not one (seen {run.seen!r})")
            check(problems, name, 0 < run.longest <= 8, f"a wait gave {run.longest} bytes to a buffer of eight")
            check(problems, name, run.settings() == run.before, "the terminal's settings are not those from before")
    finally:
        run.close()


def case_closed(problems, argv, name):
    run = Run(argv + ["keys"])
    try:
        if not steps(problems, name, run, [("expect", "ready\n")]):
            return
        # The terminal goes away: the master's end and the check's copy of the program's end are closed.
        os.close(run.slave)
        run.slave = None
        os.close(run.master)
        run.master = None
        check(problems, name, run.expect("closed\nclosed\n"), f"no 'closed' twice (seen {run.seen!r})")
        check(problems, name, run.end() == 0, f"did not end with 0 (seen {run.seen!r})")
    finally:
        run.close()


def case_leaves(problems, argv, name, key, status, said):
    """The program ends itself while the terminal is raw: its settings are put back."""
    run = Run(argv + ["keys"])
    try:
        if not steps(problems, name, run, [("expect", "ready\n")]):
            return
        check(problems, name, run.is_raw(), "the terminal was not raw")
        run.type(key)
        ended = run.end()
        check(problems, name, ended == status, f"expected status {status}, got {ended} (seen {run.seen!r})")
        check(problems, name, said in run.seen, f"no {said!r} on standard error (seen {run.seen!r})")
        check(problems, name, run.settings() == run.before, "the terminal's settings are not those from before")
    finally:
        run.close()


def case_async(problems, argv, name):
    run = Run(argv + ["async"])
    try:
        if steps(problems, name, run, [
                ("expect", "ready\n"), ("expect", "the timer first\nready\n"), ("type", b"k"),
                ("expect", "the key\n"), ("type", b"z"), ("expect", "the timer again\nkept\n")]):
            check(problems, name, run.end() == 0, f"did not end with 0 (seen {run.seen!r})")
            check(problems, name, run.settings() == run.before, "the terminal's settings are not those from before")
    finally:
        run.close()


def case_reopen(problems, argv, name):
    run = Run(argv + ["reopen"])
    try:
        if not steps(problems, name, run, [("expect", "opened\ndropped\n")]):
            return
        check(problems, name, run.settings() == run.before, "after the drop the terminal's settings are not those from before")
        if steps(problems, name, run, [("expect", "ready\n"), ("type", b"q"), ("expect", "bytes 113\n")]):
            check(problems, name, run.end() == 0, f"did not end with 0 (seen {run.seen!r})")
            check(problems, name, run.settings() == run.before, "the terminal's settings are not those from before")
    finally:
        run.close()


def case_none(problems, argv, name):
    run = Run(argv + ["keys"], piped_input=True)
    try:
        check(problems, name, run.expect("unsupported\n"), f"no 'unsupported' (seen {run.seen!r})")
        check(problems, name, run.end() == 0, "did not end with 0")
    finally:
        run.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--write", metavar="DIR", help="only write the program to DIR (to try it by hand)")
    args = parser.parse_args()
    if args.write:
        os.makedirs(args.write, exist_ok=True)
        with open(os.path.join(args.write, "raw_terminal.cee"), "w", encoding="utf-8") as f:
            f.write(PROGRAM)
        print(f"raw_terminal_check: wrote raw_terminal.cee to {args.write}")
        return 0
    if os.name != "posix":
        print("raw_terminal_check: skipped (no pseudo-terminals here)")
        return 0
    import signal
    compiler = os.path.abspath(args.compiler)
    problems = []
    cases = 0
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "raw_terminal.cee")
        exe = os.path.join(tmp, "raw_terminal")
        with open(path, "w", encoding="utf-8") as f:
            f.write(PROGRAM)
        built = subprocess.run([compiler, "build", path, "-o", exe], capture_output=True, text=True)
        if built.returncode != 0:
            print(f"raw_terminal_check: build failed: {built.stderr.strip()[:1200]}")
            return 1
        native = [exe]
        interpreted = [compiler, "run", "--interp", path, "--"]
        for case in (
            lambda: case_sizes(problems, native, "sizes", False),
            lambda: case_keys(problems, native, "keys"),
            lambda: case_closed(problems, native, "closed"),
            lambda: case_leaves(problems, native, "exit", b"x", 7, b""),
            lambda: case_leaves(problems, native, "panic", b"p", -signal.SIGABRT, b"panic"),
            lambda: case_async(problems, native, "async"),
            lambda: case_reopen(problems, native, "reopen"),
            lambda: case_none(problems, native, "none"),
            lambda: case_sizes(problems, interpreted, "sizes (interpreted)", True),
            lambda: case_none(problems, interpreted, "none (interpreted)"),
        ):
            cases += 1
            try:
                case()
            except OSError as e:
                problems.append(f"case {cases}: {e}")
    for problem in problems:
        print(f"raw_terminal_check: {problem}")
    print(f"raw_terminal_check: {cases} cases: {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

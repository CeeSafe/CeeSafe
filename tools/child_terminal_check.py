#!/usr/bin/env python3
"""Checks of `ChildTerminal` (ADR 0470, type-system.md §26.36) on a Unix: a program is built that starts other
programs, each in a terminal of its own, and tells on standard output what it typed, read and learnt. What it tells
is compared with what is expected, byte for byte; `\\r` and `\\n` in it are the program's writing of a carriage
return and a line feed the terminal gave.

 1. shell: a shell sees a terminal of the size given; what is typed is echoed and read as a line; the reads end when
    the shell has ended; its status; reads after the end give 0.
 2. raw: the child is the program itself with a `RawTerminal` (ADR 0468): a key and Ctrl+C come to it as bytes, and a
    `resize` as `Resized` with the new size.
 3. interrupt: in a terminal that is not raw, a typed Ctrl+C ends `sleep` with SIGINT.
 4. hangup, 5. kill: `hangUp` ends `sleep` with SIGHUP and `kill` with SIGKILL; after the exit was seen both do
    nothing, and succeed.
 6. behind: a shell ends and leaves a program behind that still prints: the shell's status comes at once, what is
    printed later is read, and the reads end when that program has ended.
 7. dropped: after the drop, and the program's own end, the child is gone.
 8. descriptors (Linux): a descriptor the program inherited, and did not mark to close, is not the child's: the
    child has its three streams and nothing else.
 9. notices: eight terminals tell one channel; each shell is typed to only when all have printed, the last first; all
    eight print and end, and each terminal's notices lead to exactly its output. A second `notify`, on a terminal
    that has ended, sends its tag once.
10. async: a `readAsync` that loses a race to a timer takes nothing, and later ones read to the end.
11. bulk: 84,000 bytes through a buffer of five bytes, and through `readTimeout`: none lost, none twice.
12. missing: no such program on PATH (`NotFound`), a directory (`PermissionDenied`), no such file (`NotFound`).
13. environment: a variable set in the options is the child's.
14. sizes: a size of 0 by 0 is 1 by 1; a width of 70,000 is 32,767; the shell's `stty size` agrees.
15. quiet: `poll` and `readTimeout` give `null` while nothing is printed; a read into no room gives 0.
16. interpreted (`ceesafec run --interp`): `spawn` is `Unsupported` (ADR 0470 §2.4).

POSIX only: elsewhere it reports that it was skipped (`--write DIR` writes the program, to try by hand).

usage: python3 tools/child_terminal_check.py --compiler out/ceesafec
"""

import argparse
import os
import subprocess
import sys
import tempfile
import time

PROGRAM = r"""
/// What the terminal gave, as text one can compare: `\r` and `\n` written out, anything else that is no printable
/// ASCII as `?`.
fn add(seen: borrow mut String, bytes: Slice<u8>) {
    for (b in bytes) {
        if (b == 13) {
            seen.append("\\r")!;
        } else if (b == 10) {
            seen.append("\\n")!;
        } else if (b < 32 || b > 126) {
            seen.append("?")!;
        } else {
            let _ = seen.appendChar(b as u32)!;
        }
    }
}

fn start(program: StringView, words: Slice<StringView>, columns: u32, rows: u32) -> ChildTerminal? {
    var arguments = Vector<StringView>.create();
    for (word in words) {
        arguments.push(word)!;
    }
    match (ChildTerminal.spawn(
        program,
        arguments,
        ChildOptions.inherit(),
        TerminalSize { columns: columns, rows: rows },
    )) {
        Ok(terminal) => { return Some(terminal); }
        Err(e) => {
            Console.writeLine(
                if (e is IoError.Unsupported) "unsupported"
                    else if (e is IoError.NotFound) "not found"
                    else if (e is IoError.PermissionDenied) "denied"
                    else "another error",
            );
            return null;
        }
    }
}

/// Reads until `seen` holds `wanted`: false if the terminal ends first or nothing comes for ten seconds.
fn until(terminal: borrow mut ChildTerminal, seen: borrow mut String, wanted: StringView) -> bool {
    var room = [0u8; 64];
    while (!seen.contains(wanted)) {
        match (terminal.readTimeout(mut room[..], 10000)) {
            Some(n) => {
                if (n == 0) { return false; }
                add(mut seen, room[..n]);
            }
            null => { return false; }
        }
    }
    return true;
}

/// Reads to the terminal's end.
fn rest(terminal: borrow mut ChildTerminal, seen: borrow mut String) {
    var room = [0u8; 64];
    loop {
        let n = terminal.read(mut room[..]);
        if (n == 0) { return; }
        add(mut seen, room[..n]);
    }
}

fn ended(terminal: borrow mut ChildTerminal) {
    match (terminal.wait()) {
        Ok(ChildExit.Status(status)) => { Console.writeLine($"status {status}"); }
        Ok(ChildExit.Signal(signal)) => { Console.writeLine($"signal {signal}"); }
        Err(_) => { Console.writeLine("wait failed"); }
    }
}

fn shell() {
    var terminal = start(
        "sh",
        ["-c", "tty >/dev/null && echo is-a-terminal; stty size; read line; echo got:$line; exit 7"][..],
        100,
        30,
    ) ?? { return; };
    var seen = String.create();
    Console.writeLine(until(mut terminal, mut seen, "30 100\\r\\n"));
    Console.writeLine(terminal.exited() is Ok(null));
    terminal.write("hello\r".bytes())!;
    rest(mut terminal, mut seen);
    Console.writeLine(seen);
    ended(mut terminal);
    let size = terminal.size();
    Console.writeLine($"{size.columns} {size.rows}");
    var room = [0u8; 8];
    Console.writeLine(terminal.read(mut room[..]));
    Console.writeLine(terminal.poll(mut room[..]) ?? 99);
}

/// The child of `raw`: a program that makes its terminal raw and tells what each wait gave.
fn rawChild() {
    var terminal = match (RawTerminal.open()) {
        Ok(t) => t,
        Err(_) => {
            Console.write("no terminal\r\n");
            return;
        }
    };
    Console.write("ready\r\n");
    var room = [0u8; 8];
    loop {
        match (terminal.read(mut room[..])) {
            TerminalInput.Bytes(n) => {
                for (i in 0..n) {
                    let b = room[i] as u32;
                    Console.write($"byte {b}\r\n");
                    if (b == 'q' as u32) { return; }
                }
            }
            TerminalInput.Resized(size) => { Console.write($"resized {size.columns} {size.rows}\r\n"); }
            TerminalInput.Closed => { return; }
        }
    }
}

fn raw() {
    let me = Process.executable()!;
    var terminal = start(me.view(), ["raw-child"][..], 80, 24) ?? { return; };
    var seen = String.create();
    Console.writeLine(until(mut terminal, mut seen, "ready\\r\\n"));
    terminal.write("a".bytes())!;
    Console.writeLine(until(mut terminal, mut seen, "byte 97\\r\\n"));
    // Raw: Ctrl+C is a byte, and the program lives.
    terminal.write([3u8][..])!;
    Console.writeLine(until(mut terminal, mut seen, "byte 3\\r\\n"));
    terminal.resize(TerminalSize { columns: 120, rows: 40 })!;
    Console.writeLine(until(mut terminal, mut seen, "resized 120 40\\r\\n"));
    terminal.write("q".bytes())!;
    rest(mut terminal, mut seen);
    Console.writeLine(seen);
    ended(mut terminal);
}

fn signalled(how: StringView) {
    var terminal = start("sleep", ["30"][..], 80, 24) ?? { return; };
    if (how == "interrupt") {
        // Not raw: the terminal makes Ctrl+C a signal to the program in front.
        terminal.write([3u8][..])!;
    } else if (how == "hangup") {
        Console.writeLine(terminal.hangUp().isOk());
    } else {
        Console.writeLine(terminal.kill().isOk());
    }
    ended(mut terminal);
    // Its exit was seen: nothing is signalled, and nothing fails.
    Console.writeLine(terminal.hangUp().isOk());
    Console.writeLine(terminal.kill().isOk());
    var seen = String.create();
    rest(mut terminal, mut seen);
    Console.writeLine("ended");
}

fn behind() {
    var terminal = start(
        "sh",
        ["-c", "(trap '' HUP; echo ready; sleep 1; echo late) & read x; echo first; exit 3"][..],
        80,
        24,
    ) ?? { return; };
    var seen = String.create();
    // What the shell leaves behind ignores the hang-up that the shell's end sends it; then the shell may end.
    Console.writeLine(until(mut terminal, mut seen, "ready\\r\\n"));
    terminal.write("\r".bytes())!;
    Console.writeLine(until(mut terminal, mut seen, "first\\r\\n"));
    ended(mut terminal);
    // The shell has ended; what it left behind still has the terminal, and prints later.
    Console.writeLine(seen.contains("late"));
    rest(mut terminal, mut seen);
    Console.writeLine(seen);
}

fn dropped() {
    {
        let terminal = start("sleep", ["30"][..], 80, 24) ?? { return; };
        let pid = terminal.id();
        Console.writeLine($"pid {pid}");
    }
    Console.writeLine("dropped");
    Console.flush();
    Thread.sleep(300);
}

fn descriptors() {
    var terminal = start("sh", ["-c", "ls /proc/self/fd | tr '\\n' ' '"][..], 80, 24) ?? { return; };
    var seen = String.create();
    rest(mut terminal, mut seen);
    Console.writeLine(seen);
    ended(mut terminal);
}

fn notices() {
    let told = Channel<u64>.create(32)!;
    var terminals = Vector<ChildTerminal>.create();
    var texts = Vector<String>.create();
    var over = Vector<bool>.create();
    let names = ["0", "1", "2", "3", "4", "5", "6", "7"];
    for (name in names) {
        var terminal = start("sh", ["-c", "stty -echo; echo up; read x; echo n$0", name][..], 80, 24) ?? { return; };
        terminal.notify(told, terminals.length as u64);
        terminals.push(terminal)!;
        texts.push(String.create())!;
        over.push(false)!;
    }
    var room = [0u8; 16];
    var up: usize = 0;
    var done: usize = 0;
    var typed = false;
    while (done < terminals.length) {
        let tag = match (told.recvTimeout(10000)) {
            Ok(value) => value ?? { break; },
            Err(_) => { break; }
        };
        let at = tag as usize;
        if (over[at]) { continue; }
        let before = texts[at].contains("up");
        loop {
            match (terminals[at].poll(mut room[..])) {
                Some(n) => {
                    if (n == 0) {
                        over[at] = true;
                        done += 1;
                        break;
                    }
                    add(mut texts[at], room[..n]);
                }
                null => { break; }
            }
        }
        if (!before && texts[at].contains("up")) { up += 1; }
        if (up == terminals.length && !typed) {
            // Every shell waits for its line: the last one gets it first.
            typed = true;
            var i = terminals.length;
            while (i > 0) {
                i -= 1;
                terminals[i].write("\r".bytes())!;
            }
        }
    }
    var right: usize = 0;
    for (i in 0..terminals.length) {
        var wanted = String.create();
        wanted.append("up\\r\\nn")!;
        wanted.appendNumber(i)!;
        wanted.append("\\r\\n")!;
        if (texts[i].view() == wanted.view()) { right += 1; }
    }
    Console.writeLine($"ended {done}");
    Console.writeLine($"right {right}");
    // A second name for the notices, on a terminal that has ended: the tag comes once, at once.
    let other = Channel<u64>.create(4)!;
    terminals[0].notify(other, 77);
    Console.writeLine(other.tryRecv() ?? 0);
    Console.writeLine(other.tryRecv().isNull());
}

async fn soon() -> Result<usize, AsyncError> {
    await Timer.sleep(50)?;
    return Ok(9999);
}

async fn some(terminal: borrow mut ChildTerminal, seen: borrow mut String) -> Result<usize, AsyncError> {
    var room = [0u8; 64];
    let n = await terminal.readAsync(mut room[..])?;
    add(mut seen, room[..n]);
    return Ok(n);
}

async fn tasks(terminal: borrow mut ChildTerminal, seen: borrow mut String) -> Result<void, AsyncError> {
    // Nothing is printed yet: the timer wins, and the read that lost took nothing.
    let first = await Async.race(async () => await some(mut terminal, mut seen), async () => await soon())?;
    await AsyncConsole.writeLine(if (first.winner == 1) "the timer first" else "a read first")?;
    loop {
        if (await some(mut terminal, mut seen)? == 0) { break; }
    }
    return Ok();
}

fn asynchronous() {
    var terminal = start("sh", ["-c", "sleep 1; echo async-done"][..], 80, 24) ?? { return; };
    var seen = String.create();
    match (Async.run(tasks(mut terminal, mut seen))) {
        Ok(_) => { Console.writeLine(seen); }
        Err(_) => { Console.writeLine("an async error"); }
    }
    ended(mut terminal);
}

fn bulk() {
    let script = "i=0; while [ $i -lt 2000 ]; do echo 0123456789012345678901234567890123456789; i=$((i+1)); done";
    var terminal = start("sh", ["-c", script][..], 80, 24) ?? { return; };
    // A buffer that no word of the runtime's fits evenly.
    var small = [0u8; 5];
    var count: usize = 0;
    var sum: u64 = 0;
    loop {
        let n = terminal.read(mut small[..]);
        if (n == 0) { break; }
        count += n;
        for (i in 0..n) { sum += small[i] as u64; }
    }
    Console.writeLine($"bytes {count}");
    Console.writeLine($"sum {sum}");
    ended(mut terminal);
    var again = start("sh", ["-c", script][..], 80, 24) ?? { return; };
    var large = [0u8; 4096];
    count = 0;
    loop {
        match (again.readTimeout(mut large[..], 10000)) {
            Some(n) => {
                if (n == 0) { break; }
                count += n;
            }
            null => { break; }
        }
    }
    Console.writeLine($"bytes {count}");
    ended(mut again);
}

fn missing() {
    if (start("no-such-program-anywhere", [][..], 80, 24) is Some(terminal)) { Console.writeLine("started?"); }
    if (start("/", [][..], 80, 24) is Some(terminal)) { Console.writeLine("started?"); }
    if (start("./no-such-program-here", [][..], 80, 24) is Some(terminal)) { Console.writeLine("started?"); }
}

fn environment() {
    var options = ChildOptions.inherit();
    options.setEnvironment("CEE_CHILD_TERMINAL", "set for the child")!;
    var arguments = Vector<StringView>.create();
    arguments.push("-c")!;
    arguments.push("echo $CEE_CHILD_TERMINAL")!;
    var terminal = ChildTerminal.spawn("sh", arguments, options, TerminalSize { columns: 80, rows: 24 })!;
    var seen = String.create();
    rest(mut terminal, mut seen);
    Console.writeLine(seen);
    ended(mut terminal);
}

fn sizes() {
    var terminal = start("sh", ["-c", "stty size; read x; stty size"][..], 0, 0) ?? { return; };
    var size = terminal.size();
    Console.writeLine($"{size.columns} {size.rows}");
    var seen = String.create();
    Console.writeLine(until(mut terminal, mut seen, "1 1\\r\\n"));
    terminal.resize(TerminalSize { columns: 70000, rows: 12 })!;
    size = terminal.size();
    Console.writeLine($"{size.columns} {size.rows}");
    terminal.write("\r".bytes())!;
    rest(mut terminal, mut seen);
    Console.writeLine(seen);
    ended(mut terminal);
}

fn quiet() {
    var terminal = start("sleep", ["30"][..], 80, 24) ?? { return; };
    var room = [0u8; 8];
    Console.writeLine(if (terminal.poll(mut room[..]).isNull()) "poll: nothing" else "poll: something");
    Console.writeLine(
        if (terminal.readTimeout(mut room[..], 50).isNull()) "timeout: nothing" else "timeout: something",
    );
    var none = [0u8; 8];
    Console.writeLine(terminal.read(mut none[0..0]));
    Console.writeLine(terminal.kill().isOk());
    Console.writeLine(terminal.read(mut room[..]));
    ended(mut terminal);
}

fn main() {
    let mode = Process.argument(1) ?? "";
    if (mode == "shell") { shell(); }
    if (mode == "raw") { raw(); }
    if (mode == "raw-child") { rawChild(); }
    if (mode == "interrupt" || mode == "hangup" || mode == "kill") { signalled(mode); }
    if (mode == "behind") { behind(); }
    if (mode == "dropped") { dropped(); }
    if (mode == "descriptors") { descriptors(); }
    if (mode == "notices") { notices(); }
    if (mode == "async") { asynchronous(); }
    if (mode == "bulk") { bulk(); }
    if (mode == "missing") { missing(); }
    if (mode == "environment") { environment(); }
    if (mode == "sizes") { sizes(); }
    if (mode == "quiet") { quiet(); }
}
"""

# What each case tells, exactly.
EXPECTED = {
    "shell": "true\ntrue\nis-a-terminal\\r\\n30 100\\r\\nhello\\r\\ngot:hello\\r\\n\nstatus 7\n100 30\n0\n0\n",
    "raw": "true\ntrue\ntrue\ntrue\nready\\r\\nbyte 97\\r\\nbyte 3\\r\\nresized 120 40\\r\\nbyte 113\\r\\n\nstatus 0\n",
    "interrupt": "signal 2\ntrue\ntrue\nended\n",
    "hangup": "true\nsignal 1\ntrue\ntrue\nended\n",
    "kill": "true\nsignal 9\ntrue\ntrue\nended\n",
    "behind": "true\ntrue\nstatus 3\nfalse\nready\\r\\n\\r\\nfirst\\r\\nlate\\r\\n\n",
    "notices": "ended 8\nright 8\n77\ntrue\n",
    "async": "the timer first\nasync-done\\r\\n\nstatus 0\n",
    "bulk": "bytes 84000\nsum 4246000\nstatus 0\nbytes 84000\nstatus 0\n",
    "missing": "not found\ndenied\nnot found\n",
    "environment": "set for the child\\r\\n\nstatus 0\n",
    "sizes": "1 1\ntrue\n32767 12\n1 1\\r\\n\\r\\n12 32767\\r\\n\nstatus 0\n",
    "quiet": "poll: nothing\ntimeout: nothing\n0\ntrue\n0\nsignal 9\n",
}


def told(argv, mode, seconds=60.0, pass_fds=()):
    """What the program tells in `mode`: (its output, its exit status), or (what came, None) after `seconds`."""
    try:
        run = subprocess.run(argv + [mode], capture_output=True, text=True, timeout=seconds, pass_fds=pass_fds,
                             stdin=subprocess.DEVNULL)
    except subprocess.TimeoutExpired as e:
        out = e.stdout if isinstance(e.stdout, str) else (e.stdout or b"").decode("utf-8", "replace")
        return out, None
    return run.stdout, run.returncode


def case_exact(problems, argv, mode):
    out, status = told(argv, mode)
    if status is None:
        problems.append(f"{mode}: did not end in time (told {out!r})")
    elif status != 0 or out != EXPECTED[mode]:
        problems.append(f"{mode}: told {out!r} and ended with {status}, expected {EXPECTED[mode]!r} and 0")


def gone(pid, seconds=5.0):
    """Whether no process has the id `pid`, within `seconds`."""
    deadline = time.time() + seconds
    while time.time() < deadline:
        try:
            os.kill(pid, 0)
        except ProcessLookupError:
            return True
        except PermissionError:
            return False
        time.sleep(0.05)
    return False


def case_dropped(problems, argv):
    out, status = told(argv, "dropped")
    lines = out.splitlines()
    if status != 0 or len(lines) != 2 or not lines[0].startswith("pid ") or lines[1] != "dropped":
        problems.append(f"dropped: told {out!r} and ended with {status}")
        return
    if not gone(int(lines[0][4:])):
        problems.append("dropped: the child still runs after its terminal was dropped and the program has ended")


def case_descriptors(problems, argv):
    # A pipe's end that the program inherits at a number of its own, open and not marked to close on exec.
    readable, writable = os.pipe()
    try:
        out, status = told(argv, "descriptors", pass_fds=(readable,))
    finally:
        os.close(readable)
        os.close(writable)
    # `ls` has its three streams (its output a pipe to `tr`) and the directory it reads.
    if status != 0 or out != "0 1 2 3 \nstatus 0\n":
        problems.append(f"descriptors: told {out!r} and ended with {status}, expected '0 1 2 3 ' and status 0")


def case_interpreted(problems, argv):
    out, status = told(argv, "shell")
    if status != 0 or out != "unsupported\n":
        problems.append(f"interpreted: told {out!r} and ended with {status}, expected 'unsupported'")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--write", metavar="DIR", help="only write the program to DIR (to try it by hand)")
    args = parser.parse_args()
    if args.write:
        os.makedirs(args.write, exist_ok=True)
        with open(os.path.join(args.write, "child_terminal.cee"), "w", encoding="utf-8") as f:
            f.write(PROGRAM)
        print(f"child_terminal_check: wrote child_terminal.cee to {args.write}")
        return 0
    if os.name != "posix":
        print("child_terminal_check: skipped (the cases are a Unix shell's)")
        return 0
    compiler = os.path.abspath(args.compiler)
    problems = []
    cases = 0
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "child_terminal.cee")
        exe = os.path.join(tmp, "child_terminal")
        with open(path, "w", encoding="utf-8") as f:
            f.write(PROGRAM)
        built = subprocess.run([compiler, "build", path, "-o", exe], capture_output=True, text=True)
        if built.returncode != 0:
            print(f"child_terminal_check: build failed: {built.stderr.strip()[:1200]}")
            return 1
        native = [exe]
        interpreted = [compiler, "run", "--interp", path, "--"]
        todo = [(lambda mode=mode: case_exact(problems, native, mode)) for mode in (
            "shell", "raw", "interrupt", "hangup", "kill", "behind", "notices", "async", "bulk", "missing",
            "environment", "sizes", "quiet")]
        todo.append(lambda: case_dropped(problems, native))
        if sys.platform.startswith("linux"):
            todo.append(lambda: case_descriptors(problems, native))
        todo.append(lambda: case_interpreted(problems, interpreted))
        for case in todo:
            cases += 1
            try:
                case()
            except OSError as e:
                problems.append(f"case {cases}: {e}")
    for problem in problems:
        print(f"child_terminal_check: {problem}")
    print(f"child_terminal_check: {cases} cases: {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Child processes that run beside their parent (ADR 0169): checks the corpus cannot make, since its runner starts no
helper programs.

A program is built that starts itself again as its children (`Process.executable`, `Process.spawn`):

1. a child that exits with a status: `wait` gives it, and gives it again; `terminate` and `kill` then do nothing;
2. a child that subscribes to `ProcessSignals` and is asked to end (`terminate`): it is told, and exits 0;
3. a child that is ended at once (`kill`): `ChildExit.Signal(9)`;
4. a program that does not exist: an error, and no child;
5. a child that is dropped while it runs, with nothing for its streams: the parent ends first, and the child ends
   by itself three seconds later, not a zombie;
6. piped streams (ADR 0280): a child that echoes its piped input in capitals to its piped output, and writes to its
   piped error, until its input ends: what the parent wrote comes back, the error stream is read, each end is taken
   once; writing to a child that has ended is `BrokenPipe`, not a signal that ends the parent, and so is writing to
   one that reads a part and then ends, where the pipe had taken a part of what was written; `Process.run` with
   piped streams does not wait on them.

The interpreter starts no children: there `Process.spawn` is `IoError.Unsupported`, `Process.id()` is 0 and
`Process.executable()` is an error, which is checked too.

On Windows the third child ends with status 1, not a signal, and the children are found by the program's name
(tools/child_check.py --write DIR writes the programs, to try them by hand).

usage: python3 tools/child_check.py --compiler out/ceesafec
"""

import argparse
import os
import subprocess
import sys
import tempfile
import time

PARENT = r'''// The parent starts itself again as children: `kids child <how>`.
fn child(how: StringView) -> i32 {
    if (how == "exits") {
        return 7;
    }
    if (how == "listens") {
        let signals = ProcessSignals.subscribe()!;
        Console.writeLine("child listening");
        Console.flush();
        let asked = signals.wait();
        Console.writeLine(if (asked is ProcessSignal.Terminate) "child told to terminate" else "child told something else");
        Console.flush();
        return 0;
    }
    if (how == "echoes") {
        // ADR 0280: each line of the piped input back in capitals, a word on the error stream, until the input ends.
        var line = String.create();
        var lines: u64 = 0;
        while (Console.readLine(mut line)!) {
            var upper = Vector<u8>.create();
            for (b in line.view().bytes()) {
                upper.push(if (b >= 'a' && b <= 'z') b - 32 else b)!;
            }
            Console.writeLine(StringView.fromUtf8(upper.view()) ?? "?");
            Console.flush();
            lines += 1;
        }
        Console.writeErrorLine("echoed");
        return truncate<i32>(lines);
    }
    if (how == "reads a line") {
        // Reads the first line of its piped input and ends, while the parent still writes what follows it.
        var first = String.create();
        let _ = Console.readLine(mut first)!;
        return 5;
    }
    // "sleeps": for three seconds, unless it is ended first.
    Console.writeLine("child sleeping");
    Console.flush();
    pause(3000);
    return 3;
}

async fn nap(ms: u64) -> Result<void, AsyncError> => await Timer.sleep(ms);

fn pause(ms: u64) {
    let _ = Async.run(nap(ms));
}

fn describe(exit: ChildExit) {
    match (exit) {
        ChildExit.Status(code) => {
            Console.write("status ");
            Console.writeLine(code as i64);
        }
        ChildExit.Signal(number) => {
            Console.write("signal ");
            Console.writeLine(number as i64);
        }
    }
}

fn start(me: StringView, how: StringView, options: ChildOptions) -> ChildProcess {
    var arguments = Vector<StringView>.create();
    arguments.push("child")!;
    arguments.push(how)!;
    return Process.spawn(me, arguments, options)!;
}

fn main() {
    match (Process.argument(1)) {
        Some(word) => {
            if (word == "child") {
                Process.exit(child(Process.argument(2) ?? ""));
            }
        }
        null => {}
    }
    let me = Process.executable()!;
    Console.writeLine(if (Process.id() > 1) "has an id" else "no id");
    // One that exits by itself.
    var first = start(me.view(), "exits", ChildOptions.inherit());
    Console.writeLine(if (first.id() != Process.id() && first.id() > 1) "the child has another id" else "ids are wrong");
    describe(first.wait()!);
    describe(first.wait()!); // the exit is kept
    Console.writeLine(if (first.terminate().isOk() && first.kill().isOk()) "ended: nothing to signal" else "signalled the dead");
    // One that is asked to end, and hears it.
    var second = start(me.view(), "listens", ChildOptions.inherit());
    Console.writeLine(if (second.poll()!.isNull()) "still running" else "ended early");
    pause(300);
    second.terminate()!;
    describe(second.wait()!);
    // One that is ended at once.
    var third = start(me.view(), "sleeps", ChildOptions.streams(ChildStream.Inherit, ChildStream.Null, ChildStream.Null));
    pause(200);
    third.kill()!;
    describe(third.wait()!);
    // A program that is not there.
    var none = Vector<StringView>.create();
    Console.writeLine(if (Process.spawn("no-such-program-anywhere", none, ChildOptions.quiet()).isErr()) "not found" else "found?");
    // Piped streams (ADR 0280).
    var echo = start(me.view(), "echoes", ChildOptions.streams(ChildStream.Piped, ChildStream.Piped, ChildStream.Piped));
    var input = echo.takeInput()!;
    var output = echo.takeOutput()!;
    var errors = echo.takeErrors()!;
    Console.writeLine(if (echo.takeInput().isNull() && echo.takeOutput().isNull()) "each end once" else "ends twice");
    input.write("first line\nsecond\n".bytes())!;
    {
        let closing = input; // dropped: the child reads the end of its input
    }
    var got = Vector<u8>.create();
    var buffer = [0u8; 64];
    loop {
        let n = output.read(mut buffer[..])!;
        if (n == 0) {
            break;
        }
        got.extend(buffer[..n])!;
    }
    // The two lines, joined with " | " to fit one line of the check's output.
    var joined = Vector<u8>.create();
    for (b in (StringView.fromUtf8(got.view()) ?? "?").trim().bytes()) {
        if (b == '\n') {
            joined.extend(" | ".bytes())!;
        } else if (b != '\r') {
            joined.push(b)!;
        }
    }
    Console.write("echoed: ");
    Console.writeLine(StringView.fromUtf8(joined.view()) ?? "?");
    var said = [0u8; 64];
    let m = errors.read(mut said[..])!;
    Console.writeLine(if ((StringView.fromUtf8(said[..m]) ?? "").trim() == "echoed") "error stream read" else "no error stream");
    describe(echo.wait()!);
    // Writing to a child that has ended: an error, and this program goes on.
    var gone = start(me.view(), "exits", ChildOptions.streams(ChildStream.Piped, ChildStream.Null, ChildStream.Null));
    var late = gone.takeInput()!;
    let _ = gone.wait()!;
    var big = Vector<u8>.create();
    big.resize(1 << 20, 'x')!;
    match (late.write(big.view())) {
        Ok() => { Console.writeLine("wrote to the dead"); }
        Err(e) => { Console.writeLine(if (e is IoError.BrokenPipe) "broken pipe" else "another error"); }
    }
    // Writing to a child that reads a part and then ends: the pipe is full and has taken a part when its reader
    // goes, which is an error too, and this program goes on (on Linux the system raises SIGPIPE beside the count).
    var leaves = start(me.view(), "reads a line", ChildOptions.streams(ChildStream.Piped, ChildStream.Null, ChildStream.Null));
    var pipe = leaves.takeInput()!;
    var much = Vector<u8>.create();
    much.extend("a line\n".bytes())!;
    much.resize(1 << 20, 'x')!;
    match (pipe.write(much.view())) {
        Ok() => { Console.writeLine("wrote all to one that left"); }
        Err(e) => { Console.writeLine(if (e is IoError.BrokenPipe) "broken pipe after a part" else "another error"); }
    }
    describe(leaves.wait()!);
    // A run waits: its pipes are closed, so it ends.
    var runArguments = Vector<StringView>.create();
    runArguments.push("child")!;
    runArguments.push("echoes")!;
    let ran = Process.runWith(me.view(), runArguments,
        ChildOptions.streams(ChildStream.Piped, ChildStream.Piped, ChildStream.Null))!;
    Console.write("run status ");
    Console.writeLine(ran as i64);
    // One that is dropped while it runs: the parent ends, and the child goes on to its own end.
    let fourth = start(me.view(), "sleeps", ChildOptions.quiet());
    Console.writeLine("done");
}
'''

INTERPRETED = r'''fn main() {
    Console.writeLine(Process.id());
    Console.writeLine(if (Process.executable().isErr()) "no executable" else "an executable");
    var none = Vector<StringView>.create();
    match (Process.spawn("true", none, ChildOptions.quiet())) {
        Ok(_) => { Console.writeLine("started"); }
        Err(e) => { Console.writeLine(if (e is IoError.Unsupported) "unsupported" else "another error"); }
    }
}
'''

EXPECTED_PARENT = [
    "has an id",
    "the child has another id",
    "status 7",
    "status 7",
    "ended: nothing to signal",
    "still running",
    "status 0",
    "signal 9",
    "not found",
    "each end once",
    "echoed: FIRST LINE | SECOND",
    "error stream read",
    "status 2",
    "broken pipe",
    "broken pipe after a part",
    "status 5",
    "run status 0",
    "done",
]
EXPECTED_CHILDREN = ["child listening", "child told to terminate"]
DEADLINE = 60.0


WINDOWS = os.name == "nt"


def children_of(exe):
    """The ids of the running copies of `exe` that are children (`exe child ...`). On Windows, of every running
    copy: the parent has ended when this is asked."""
    if WINDOWS:
        listed = subprocess.run(["tasklist", "/FO", "CSV", "/NH", "/FI", f"IMAGENAME eq {os.path.basename(exe)}"],
                                capture_output=True, text=True).stdout
        return [line.split(",")[1].strip('"') for line in listed.splitlines() if line.startswith('"')]
    listed = subprocess.run(["ps", "-eo", "pid=,args="], capture_output=True, text=True).stdout
    return [line.split()[0] for line in listed.splitlines() if f"{exe} child" in line]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--write", metavar="DIR", help="only write the programs to DIR (to try them by hand)")
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    if args.write:
        os.makedirs(args.write, exist_ok=True)
        for stem, source in (("kids", PARENT), ("interpreted", INTERPRETED)):
            with open(os.path.join(args.write, stem + ".cee"), "w", encoding="utf-8") as f:
                f.write(source)
        print(f"child_check: wrote 2 programs to {args.write}")
        return 0
    # Windows has no signal to end a process with: a child that is killed has status 1 (type-system.md §26.16).
    expected_parent = [("status 1" if WINDOWS and line == "signal 9" else line) for line in EXPECTED_PARENT]
    problems = []
    with tempfile.TemporaryDirectory(prefix="ceesafe-child-") as work:
        path = os.path.join(work, "kids.cee")
        with open(path, "w", encoding="utf-8") as f:
            f.write(PARENT)
        # A name of this run's own: on Windows the children are found by it.
        exe = os.path.join(work, f"kids{os.getpid()}.exe" if WINDOWS else "kids")
        b = subprocess.run([compiler, "build", path, "-o", exe], capture_output=True, text=True)
        if b.returncode != 0:
            problems.append(f"kids: build failed: {b.stderr.strip()[:600]}")
        else:
            p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            try:
                out, err = p.communicate(timeout=DEADLINE)
            except subprocess.TimeoutExpired:
                p.kill()
                out, err = p.communicate()
                problems.append("kids: did not end in time")
            lines = out.splitlines()
            parent = [l for l in lines if not l.startswith("child ")]
            children = [l for l in lines if l.startswith("child ") and l != "child sleeping"]
            if parent != expected_parent:
                problems.append(f"kids: the parent wrote {parent!r}, expected {expected_parent!r} ({err.strip()[:300]!r})")
            if children != EXPECTED_CHILDREN:
                problems.append(f"kids: the children wrote {children!r}, expected {EXPECTED_CHILDREN!r}")
            if p.returncode != 0:
                problems.append(f"kids: the parent's status was {p.returncode}")
            # The dropped child goes on after its parent, to the end of its three seconds.
            end = time.monotonic() + 10.0
            while children_of(exe) and time.monotonic() < end:
                time.sleep(0.1)
            left = children_of(exe)
            if left:
                problems.append(f"kids: children still there after the parent ended: {left}")
                for pid in left:
                    subprocess.run(["taskkill", "/F", "/PID", pid] if WINDOWS else ["kill", "-9", pid], capture_output=True)
        path = os.path.join(work, "interpreted.cee")
        with open(path, "w", encoding="utf-8") as f:
            f.write(INTERPRETED)
        r = subprocess.run([compiler, "run", "--interp", path], capture_output=True, text=True, timeout=DEADLINE)
        if r.stdout.splitlines() != ["0", "no executable", "unsupported"]:
            problems.append(f"interpreted: wrote {r.stdout!r} ({r.stderr.strip()[:300]!r})")
    for problem in problems:
        print(f"FAIL {problem}")
    print(f"child_check: 6 cases: {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

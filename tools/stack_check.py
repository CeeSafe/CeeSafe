#!/usr/bin/env python3
"""`ceesafec stack` (ADR 0455; spec/tooling.md §15).

1. Frames: a program whose functions hold arrays of known sizes. The frames `stack --format json` gives for them are
   the ones the C compiler gives when this script compiles `build --emit c`'s C itself with `-c -O2 -fstack-usage`
   and reads the `.su` files: two readings made apart.
2. Paths: main's deepest path goes through outer, middle and inner in that order, takes at least their three frames,
   and is the sum of its steps' frames. A call through `dyn Shape` reaches the larger of two impls; a call of a
   function value reaches the larger of the two functions taken as one; with closure specialisation off, a call of a
   closure reaches it. A recursion is reported as one, and a path through it says so.
3. The text form names the functions by their CeeSafe names and lines.
4. Statuses: --limit below the path (1, with the error), above it (0), past a recursion (1); --entry of a name that is
   not there (2); --emit c (2); --emit obj, which links nothing, with --entry outer (0, outer's path).
5. `build` checks its stack (ADR 0455 §8): with --kernel cosmoos, a library whose @export function's path is past
   16 KiB fails (1) and is not left built; --limit 0 builds it; a recursion under the kernel's default limit builds,
   and `stack` warns of it; --emit c is not measured, and a --limit given with it is a usage error (2); a hosted build
   checks only with --limit.
6. The MCP tool ceesafe_stack answers the command's document for a package, status 1 past its limit, and refuses
   `files` (InvalidParams).

usage: python3 tools/stack_check.py --compiler out/ceesafec [--cc clang]
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mcp_package_check import content, serve  # noqa: E402

# A kernel module's library (§5): module_entry's path holds leaf's 24 KiB, past the kernel's 16 KiB stack.
KERNEL = """\
@outOfLine
fn leaf(n: u64) -> u64 {
    var cells = [0u64; 3000];
    cells[truncate<usize>(n % 3000)] = n;
    return cells[truncate<usize>((n * 3) % 3000)];
}

@outOfLine
fn small(n: u64) -> u64 {
    var cells = [0u64; 100];
    cells[truncate<usize>(n % 100)] = n;
    return cells[truncate<usize>((n * 3) % 100)];
}

/// A recursion its data bounds, as a page table's levels.
@outOfLine
fn level(n: u64, depth: u32) -> u64 => if (depth == 0) small(n) else level(n / 2, depth - 1) + 1;

@export("module_entry")
fn moduleEntry(n: u64) -> u64 => leaf(n) + small(n);

@export("module_walk")
fn moduleWalk(n: u64) -> u64 => level(n, truncate<u32>(n % 4));
"""

# Stated recursion depths (ADR 0458): one function's, a two-function recursion's stated on one, a three-function
# recursion with a cycle that avoids its stated function, and a stated function in no recursion.
DEPTHS = """\
/// Recursion depth: at most 4, the n % 7 steps down to a multiple of 7.
@outOfLine
@recursionDepth(4)
fn single(n: u64) -> u64 {
    var cells = [0u64; 100];
    cells[truncate<usize>(n % 100)] = n;
    let below = if (n % 7 == 0) 0 else single(n - 1);
    return cells[truncate<usize>((n * 3) % 100)] + below;
}

/// Recursion depth: at most 3 frames of ping.
@outOfLine
@recursionDepth(3)
fn ping(n: u64) -> u64 {
    var cells = [0u64; 60];
    cells[truncate<usize>(n % 60)] = n;
    return cells[truncate<usize>((n * 3) % 60)] + (if (n == 0) 0 else pong(n - 1));
}

@outOfLine
fn pong(n: u64) -> u64 {
    var cells = [0u64; 40];
    cells[truncate<usize>(n % 40)] = n;
    return cells[truncate<usize>((n * 5) % 40)] + (if (n == 0) 0 else ping(n - 1));
}

/// Recursion depth: 2 frames of tick, but tock calls itself too.
@outOfLine
@recursionDepth(2)
fn tick(n: u64) -> u64 {
    var cells = [0u64; 30];
    cells[truncate<usize>(n % 30)] = n;
    return cells[truncate<usize>((n * 3) % 30)] + (if (n == 0) 0 else tock(n - 1));
}

@outOfLine
fn tock(n: u64) -> u64 {
    var cells = [0u64; 20];
    cells[truncate<usize>(n % 20)] = n;
    let again = if (n % 2 == 0) tock(n / 2) else tick(n - 1);
    return cells[truncate<usize>((n * 5) % 20)] + (if (n == 0) 0 else again);
}

/// Recursion depth: 3, though nothing calls it again.
@outOfLine
@recursionDepth(3)
fn plain(n: u64) -> u64 {
    var cells = [0u64; 10];
    cells[truncate<usize>(n % 10)] = n;
    return cells[truncate<usize>((n * 3) % 10)];
}

fn main() {
    let n = Process.argumentCount() as u64;
    let total = single(n + 3) + ping(n) + tick(n) + plain(n);
    Console.writeLine(total);
}
"""

PROGRAM = """\
interface Shape {
    fn area(borrow this, n: u64) -> u64;
}

struct Small {
    side: u64;
}

struct Large {
    side: u64;
}

impl Shape for Small {
    fn area(borrow this, n: u64) -> u64 {
        var cells = [0u64; 100];
        cells[truncate<usize>(n % 100)] = this.side;
        return cells[truncate<usize>((n * 7) % 100)];
    }
}

impl Shape for Large {
    fn area(borrow this, n: u64) -> u64 {
        var cells = [0u64; 3000];
        cells[truncate<usize>(n % 3000)] = this.side;
        return cells[truncate<usize>((n * 7) % 3000)];
    }
}

@outOfLine
fn inner(n: u64) -> u64 {
    var cells = [0u64; 1500];
    cells[truncate<usize>(n % 1500)] = n;
    return cells[truncate<usize>((n * 3) % 1500)];
}

@outOfLine
fn middle(n: u64) -> u64 {
    var cells = [0u64; 1000];
    cells[truncate<usize>(n % 1000)] = inner(n + 1);
    return cells[truncate<usize>((n * 5) % 1000)];
}

@outOfLine
fn outer(n: u64) -> u64 {
    var cells = [0u64; 2000];
    cells[truncate<usize>(n % 2000)] = middle(n + 1);
    return cells[truncate<usize>((n * 11) % 2000)];
}

@outOfLine
fn light(n: u64) -> u64 {
    var cells = [0u64; 50];
    cells[truncate<usize>(n % 50)] = n;
    return cells[truncate<usize>((n * 3) % 50)];
}

@outOfLine
fn heavy(n: u64) -> u64 {
    var cells = [0u64; 2500];
    cells[truncate<usize>(n % 2500)] = n;
    return cells[truncate<usize>((n * 3) % 2500)];
}

@outOfLine
fn apply(f: fn(u64) -> u64, n: u64) -> u64 => f(n);

@outOfLine
fn total(shapes: borrow Vector<Box<dyn Shape>>, n: u64) -> u64 {
    var sum: u64 = 0;
    for (s in shapes.view()) {
        sum += s.area(n);
    }
    return sum;
}

@outOfLine
fn countIf(values: Slice<u64>, keep: borrow fn(u64) -> bool) -> u64 {
    var count: u64 = 0;
    for (v in values) {
        if (keep(v)) {
            count += 1;
        }
    }
    return count;
}

@outOfLine
fn down(n: u64) -> u64 => if (n == 0) 0 else up(n - 1) + 1;

@outOfLine
fn up(n: u64) -> u64 => if (n == 0) 0 else down(n - 1) + 2;

fn main() {
    let n = Process.argumentCount() as u64;
    var shapes = Vector<Box<dyn Shape>>.create();
    let a: Box<dyn Shape> = Box.create(Small { side: n })!;
    let b: Box<dyn Shape> = Box.create(Large { side: n + 1 })!;
    shapes.push(a)!;
    shapes.push(b)!;
    var f: fn(u64) -> u64 = light;
    if (n > 5) {
        f = heavy;
    }
    let limit = n + 2;
    let values = [1u64, 2, 3, 4, 5];
    let kept = countIf(values[..], (v) => {
        var cells = [0u64; 1200];
        cells[truncate<usize>(v % 1200)] = v;
        return cells[truncate<usize>((v * 3) % 1200)] > limit;
    });
    let o = outer(n);
    let t = total(shapes, n);
    let p = apply(f, n);
    let r = down(n * 3);
    Console.writeLine($"{o} {t} {p} {kept} {r}");
}
"""


def line_of(text):
    """The line of PROGRAM, from 1, that holds `text`: where a path's step says it calls the next (ADR 0455 §2.3)."""
    lines = [k + 1 for k, line in enumerate(PROGRAM.splitlines()) if text in line]
    assert len(lines) == 1, text
    return lines[0]


def run(argv, cwd):
    return subprocess.run(argv, cwd=cwd, capture_output=True, text=True)


def su_frames(directory):
    """Every `.su` line under `directory`: function name → the largest frame."""
    frames = {}
    for root, _, files in os.walk(directory):
        for name in files:
            if not name.endswith(".su"):
                continue
            with open(os.path.join(root, name)) as f:
                for line in f:
                    parts = line.rstrip("\n").split("\t")
                    if len(parts) < 2:
                        continue
                    function = parts[0].rsplit(":", 1)[-1].split(".")[0]
                    frames[function] = max(frames.get(function, 0), int(parts[1]))
    return frames


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    problems = []
    work = tempfile.mkdtemp(prefix="stack-check-")
    try:
        source = os.path.join(work, "frames.cee")
        with open(source, "w") as f:
            f.write(PROGRAM)

        def stack(*extra):
            return run([compiler, "stack", source, "--cc", args.cc, "--no-closure-specialisation", *extra], work)

        p = stack("--format", "json")
        if p.returncode != 0:
            print(f"stack_check: stack failed ({p.returncode}): {p.stderr[-2000:]}")
            return 1
        report = json.loads(p.stdout)
        frames = {f["c"]: f for f in report["frames"]}
        names = {f["name"]: f for f in report["frames"]}

        # 1. The frames, against the C compiler's own reading of build --emit c's C.
        c_dir = os.path.join(work, "c")
        e = run([compiler, "build", source, "--emit", "c", "-o", c_dir, "--no-closure-specialisation"], work)
        if e.returncode != 0:
            problems.append(f"build --emit c failed: {e.stderr[-500:]}")
        else:
            flags = ["-std=c11", "-O2", "-ffp-contract=off", "-fno-math-errno", "-I", c_dir, "-fstack-usage", "-c"]
            for name in sorted(os.listdir(c_dir)):
                if name.endswith(".c"):
                    path = os.path.join(c_dir, name)
                    c = run([args.cc, *flags, path, "-o", path + ".o"], c_dir)
                    if c.returncode != 0:
                        problems.append(f"{args.cc} -c {name}: {c.stderr[-300:]}")
            oracle = su_frames(c_dir)
            for function in ["inner", "middle", "outer", "light", "heavy", "apply", "total", "countIf"]:
                c_name = f"ceeF_{function}"
                if c_name not in frames:
                    problems.append(f"frames: {c_name} is not among the frames main reaches")
                elif frames[c_name]["bytes"] != oracle.get(c_name):
                    problems.append(f"frames: {c_name} is {frames[c_name]['bytes']} bytes; "
                                    f"the C compiler's own .su says {oracle.get(c_name)}")
            for size, function in [(1500 * 8, "inner"), (1000 * 8, "middle"), (2000 * 8, "outer"),
                                   (2500 * 8, "heavy")]:
                got = frames.get(f"ceeF_{function}", {}).get("bytes", 0)
                if got < size:
                    problems.append(f"frames: {function} holds {size} bytes of array, its frame is {got}")

        # 2. Paths.
        main_root = next((r for r in report["roots"] if r["kind"] == "main"), None)
        if main_root is None:
            problems.append("roots: no main")
        else:
            path = [step["c"] for step in main_root["path"]]
            order = [c for c in path if c in ("ceeF_outer", "ceeF_middle", "ceeF_inner")]
            if path[:2] != ["main", "ceeF_main"]:
                problems.append(f"main's path starts {path[:3]}, not with C's main and then main")
            total = sum(step["bytes"] for step in main_root["path"])
            if not main_root["recursive"]:
                problems.append("main calls down, which calls up: its path should be said to reach recursion")
            if total != main_root["bytes"]:
                problems.append(f"main's path is {main_root['bytes']} bytes, its steps' frames add to {total}")
            if main_root["stack"] != 8 * 1024 * 1024:
                problems.append(f"main's stack is {main_root['stack']}, not 8 MiB")

        def entry_path(function):
            q = stack("--format", "json", "--entry", function)
            if q.returncode != 0:
                problems.append(f"--entry {function}: status {q.returncode}: {q.stderr[-300:]}")
                return [], {}
            doc = json.loads(q.stdout)
            root = next((r for r in doc["roots"] if r["kind"] == "entry"), None)
            if root is None:
                problems.append(f"--entry {function}: no entry root")
                return [], {}
            return [step["name"] for step in root["path"]], root

        def calls_at(root, step, text):
            # The place of the call from the path's step `step` to the next: a direct call, through a dyn table and
            # through a function value.
            want = f"frames.cee:{line_of(text)}"
            path = root.get("path", []) if root else []
            got = path[step].get("callsAt") if step < len(path) else None
            if got != want:
                problems.append(f"{path[step]['name'] if step < len(path) else '?'} calls the next step at {got}, "
                                f"not {want}")

        steps, root = entry_path("outer")
        if steps[:3] != ["outer", "middle", "inner"]:
            problems.append(f"outer's deepest path is {steps[:4]}, not outer, middle, inner")
        calls_at(root, 0, "= middle(n + 1);")
        calls_at(root, 1, "= inner(n + 1);")
        steps, root = entry_path("total")
        if "Large.area" not in steps or "Small.area" in steps:
            problems.append(f"total's deepest path through dyn Shape is {steps[:5]}: it should reach Large.area")
        calls_at(root, 0, "sum += s.area(n);")
        steps, root = entry_path("apply")
        if steps[:2] != ["apply", "heavy"]:
            problems.append(f"apply's deepest path through fn(u64) -> u64 is {steps[:3]}: it should reach heavy")
        calls_at(root, 0, "=> f(n);")
        steps, _ = entry_path("countIf")
        if len(steps) < 2 or steps[1] != "a closure in main":
            problems.append(f"countIf's deepest path through its closure is {steps[:3]}: it should reach the closure")
        steps, root = entry_path("down")
        if not root or not root.get("recursive"):
            problems.append("down and up call each other: the path from down should reach recursion")
        if not any(sorted(cycle["functions"]) == ["ceeF_down", "ceeF_up"] and cycle["depth"] is None
                   for cycle in report["cycles"]):
            problems.append(f"cycles: {report['cycles']} has no [ceeF_down, ceeF_up]")

        # 3. The text form.
        t = stack("--top", "5")
        if t.returncode != 0:
            problems.append(f"stack (text): status {t.returncode}")
        else:
            if not re.search(r"^\s+[\d,]+  outer\s+frames\.cee:\d+$", t.stdout, re.M):
                problems.append("the text form does not show outer with its place among the largest frames:\n"
                                + t.stdout[:1500])
            if not re.search(rf"^\s+[\d,]+  main\s+frames\.cee:\d+\s+calls at frames\.cee:\d+$", t.stdout, re.M):
                problems.append("the text form's path does not say where main makes its call:\n" + t.stdout[:1500])
            if "deepest path from main: " not in t.stdout or "open ends: " not in t.stdout:
                problems.append("the text form has no deepest path from main, or no open ends")

        # 4. Statuses, on the program without its recursive call: a recursion is past any limit.
        flat = os.path.join(work, "flat.cee")
        with open(flat, "w") as f:
            f.write(PROGRAM.replace("    let r = down(n * 3);\n", "    let r: u64 = 0;\n"))

        def flat_stack(*extra):
            return run([compiler, "stack", flat, "--cc", args.cc, "--no-closure-specialisation", *extra], work)

        d = flat_stack("--format", "json")
        flat_main = next((r for r in json.loads(d.stdout)["roots"] if r["kind"] == "main"), None) \
            if d.returncode == 0 else None
        if flat_main is None or flat_main["recursive"]:
            problems.append(f"the program without down: no main, or main still reaches recursion ({d.returncode})")
        else:
            depth = flat_main["bytes"]
            low = flat_stack("--limit", str(depth - 1))
            if low.returncode != 1 or "past --limit" not in low.stdout:
                problems.append(f"--limit {depth - 1}: status {low.returncode}, {low.stdout[-300:]!r}")
            high = flat_stack("--limit", str(depth + 1))
            if high.returncode != 0:
                problems.append(f"--limit {depth + 1}: status {high.returncode}, {high.stdout[-300:]!r}")
        recursive = stack("--entry", "down", "--limit", "1000000000")
        if recursive.returncode != 1 or "reaches recursion" not in recursive.stdout:
            problems.append(f"--entry down --limit: status {recursive.returncode}: a recursion is past any limit")
        missing = stack("--entry", "nothingCalledThis")
        if missing.returncode != 2:
            problems.append(f"--entry of no function: status {missing.returncode}, not 2")
        c_out = stack("--emit", "c")
        if c_out.returncode != 2:
            problems.append(f"--emit c: status {c_out.returncode}, not 2")
        obj = stack("--emit", "obj", "--entry", "outer", "--format", "json")
        if obj.returncode != 0:
            problems.append(f"--emit obj --entry outer: status {obj.returncode}: {obj.stderr[-300:]}")
        else:
            entry = next((r for r in json.loads(obj.stdout)["roots"] if r["kind"] == "entry"), None)
            steps = [s["name"] for s in entry["path"]] if entry else []
            if steps[:3] != ["outer", "middle", "inner"]:
                problems.append(f"--emit obj --entry outer: the path is {steps[:4]}")

        # 5. The build's own check.
        kernel = os.path.join(work, "module.cee")
        with open(kernel, "w") as f:
            f.write(KERNEL)
        walk_only = os.path.join(work, "walk.cee")
        with open(walk_only, "w") as f:
            f.write(KERNEL.replace("leaf(n) + small(n)", "small(n)"))
        built = os.path.join(work, "built", "module.a")

        def build(source, *extra):
            shutil.rmtree(os.path.dirname(built), ignore_errors=True)
            return run([compiler, "build", source, "--cc", args.cc, "--kernel", "cosmoos", "-o", built, *extra], work)

        deep = build(kernel, "--emit", "lib")
        if (deep.returncode != 1 or "module_entry" not in deep.stderr or "kernel's stack of 16,384" not in deep.stderr
                or os.path.exists(built)):
            problems.append(f"build --kernel cosmoos past 16 KiB: status {deep.returncode}, built "
                            f"{os.path.exists(built)}: {deep.stderr[-400:]!r}")
        off = build(kernel, "--emit", "lib", "--limit", "0")
        if off.returncode != 0 or not os.path.exists(built):
            problems.append(f"build --kernel cosmoos --limit 0: status {off.returncode}: {off.stderr[-400:]!r}")
        bounded = build(walk_only, "--emit", "lib")
        if bounded.returncode != 0 or not os.path.exists(built) or bounded.stderr.strip():
            problems.append(f"build --kernel cosmoos with a bounded recursion: status {bounded.returncode}: "
                            f"{bounded.stderr[-400:]!r}")
        warned = run([compiler, "stack", walk_only, "--cc", args.cc, "--kernel", "cosmoos", "--emit", "lib"], work)
        if warned.returncode != 0 or "warning: the deepest path from module_walk reaches recursion" not in warned.stdout:
            problems.append(f"stack --kernel cosmoos with a bounded recursion: status {warned.returncode}: "
                            f"{warned.stdout[-400:]!r}")
        emitted = build(kernel, "--emit", "c")
        if emitted.returncode != 0:
            problems.append(f"build --kernel cosmoos --emit c: status {emitted.returncode}: {emitted.stderr[-300:]!r}")
        limited_c = build(kernel, "--emit", "c", "--limit", "5")
        if limited_c.returncode != 2 or "--emit c compiles none" not in limited_c.stderr:
            problems.append(f"build --emit c --limit 5: status {limited_c.returncode}, not 2")
        program = os.path.join(work, "frames-program")
        hosted = run([compiler, "build", source, "--cc", args.cc, "-o", program], work)
        hosted_limited = run([compiler, "build", source, "--cc", args.cc, "-o", program, "--limit", "1000"], work)
        if hosted.returncode != 0 or hosted.stderr.strip():
            problems.append(f"a hosted build without --limit: status {hosted.returncode}: {hosted.stderr[-300:]!r}")
        if hosted_limited.returncode != 1 or "past --limit 1,000" not in hosted_limited.stderr:
            problems.append(f"a hosted build with --limit 1000: status {hosted_limited.returncode}: "
                            f"{hosted_limited.stderr[-300:]!r}")

        # 5b. Stated recursion depths (ADR 0458 §2.2 and §2.3).
        depths = os.path.join(work, "depths.cee")
        with open(depths, "w") as f:
            f.write(DEPTHS)

        def depth_stack(*extra):
            return run([compiler, "stack", depths, "--cc", args.cc, *extra], work)

        def depth_root(function):
            q = depth_stack("--format", "json", "--entry", function)
            if q.returncode != 0:
                problems.append(f"depths: --entry {function}: status {q.returncode}: {q.stderr[-300:]}")
                return None, {}
            doc = json.loads(q.stdout)
            return next((r for r in doc["roots"] if r["kind"] == "entry"), None), doc

        def stated_size(root, rounds, members):
            # A bounded recursion counts `rounds` rounds of its members' frames, the rest of the path once.
            steps = root["path"]
            inside = sum(s["bytes"] for s in steps if s["c"] in members)
            outside = sum(s["bytes"] for s in steps if s["c"] not in members)
            return outside + rounds * inside

        root, doc = depth_root("single")
        if doc.get("version") != 2:
            problems.append(f"depths: the JSON's version is {doc.get('version')}, not 2")
        if root is None or not root["recursive"] or not root["bounded"] \
                or root["bytes"] != stated_size(root, 4, {"ceeF_single"}):
            problems.append(f"depths: single (depth 4) is not 4 rounds of its frame: {root and root['bytes']}")
        if {"functions": ["ceeF_single"], "depth": 4} not in doc.get("cycles", []):
            problems.append(f"depths: cycles {doc.get('cycles')} has no single of depth 4")
        root, doc = depth_root("ping")
        if root is None or not root["bounded"] or root["bytes"] != stated_size(root, 4, {"ceeF_ping", "ceeF_pong"}):
            problems.append(f"depths: ping and pong (3 on ping) are not (3 + 1) rounds: {root and root['bytes']}")
        root, doc = depth_root("tick")
        cycle = next((c for c in doc.get("cycles", []) if "ceeF_tick" in c["functions"]), None)
        if root is None or root["bounded"] or cycle is None or cycle["depth"] is not None:
            problems.append(f"depths: tick and tock, whose cycle tock -> tock avoids tick, should be unbounded: {cycle}")
        avoided = depth_stack("--entry", "tick", "--limit", "1000000000")
        if avoided.returncode != 1 or "the cycle tock -> tock goes through no function with @recursionDepth" \
                not in avoided.stdout:
            problems.append(f"depths: --entry tick --limit: status {avoided.returncode}, {avoided.stdout[-400:]!r}")
        limited = depth_stack("--entry", "single", "--limit", "1000000000")
        if "error: the deepest path from single" in limited.stdout:
            problems.append("depths: a stated recursion is an error with --limit, past which it is not")
        text = depth_stack("--entry", "single")
        if "with each recursion at its stated depth" not in text.stdout or "(recursion, at most 4)" not in text.stdout:
            problems.append(f"depths: the text form does not show single's stated depth:\n{text.stdout[:1500]}")
        if "warning: 'plain' states @recursionDepth, but it is in no recursion" not in text.stdout:
            problems.append("depths: no warning for plain, which states a depth and is in no recursion")
        stated_walk = os.path.join(work, "stated.cee")
        with open(stated_walk, "w") as f:
            f.write(KERNEL.replace("leaf(n) + small(n)", "small(n)").replace(
                "/// A recursion its data bounds, as a page table's levels.\n@outOfLine\n",
                "/// A recursion its data bounds, as a page table's levels.\n"
                "/// Recursion depth: the depth argument, n % 4, so 4 frames at most.\n@outOfLine\n@recursionDepth(4)\n"))
        quiet = run([compiler, "stack", stated_walk, "--cc", args.cc, "--kernel", "cosmoos", "--emit", "lib"], work)
        if quiet.returncode != 0 or "reaches recursion" in quiet.stdout:
            problems.append(f"stack --kernel cosmoos with a stated depth still warns: status {quiet.returncode}: "
                            f"{quiet.stdout[-400:]!r}")

        # 6. The MCP tool, on a package.
        package = os.path.join(work, "package")
        os.makedirs(os.path.join(package, "src"))
        with open(os.path.join(package, "ceesafe.toml"), "w") as f:
            f.write('[package]\nname = "frames"\n')
        with open(os.path.join(package, "src", "main.cee"), "w") as f:
            f.write(PROGRAM)
        command = run([compiler, "stack", "--format", "json"], package)
        answers = serve(compiler, package, [
            ("ceesafe_stack", {"package": "."}),
            ("ceesafe_stack", {"package": ".", "limit": 1000, "entry": ["outer"]}),
            ("ceesafe_stack", {"package": ".", "files": [{"path": "src/main.cee", "text": PROGRAM}]}),
        ])
        if command.returncode != 0:
            problems.append(f"stack in the package: status {command.returncode}: {command.stderr[-300:]!r}")
        else:
            expected = {r["function"]["c"]: r["bytes"] for r in json.loads(command.stdout)["roots"]}
            answer, failed = content(answers[0])
            got = {r["function"]["c"]: r["bytes"] for r in (answer.get("report") or {}).get("roots", [])}
            if failed or answer.get("status") != 0 or got != expected:
                problems.append(f"ceesafe_stack: status {answer.get('status')}, roots {got} not {expected}")
            limited, failed = content(answers[1])
            kinds = [r["kind"] for r in (limited.get("report") or {}).get("roots", [])]
            if failed or limited.get("status") != 1 or "entry" not in kinds or "past --limit" not in limited.get(
                    "messages", ""):
                problems.append(f"ceesafe_stack with limit and entry: {limited}"[:400])
        if answers[2].get("error", {}).get("code") != -32602:
            problems.append(f"ceesafe_stack with files is not InvalidParams: {answers[2]}"[:300])
    finally:
        shutil.rmtree(work, ignore_errors=True)
    for problem in problems:
        print(f"stack_check: {problem}")
    if problems:
        return 1
    print("stack_check: frames, paths, the text form, the statuses, the build's check and the MCP tool agree")
    return 0


if __name__ == "__main__":
    sys.exit(main())

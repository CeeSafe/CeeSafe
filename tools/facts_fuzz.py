#!/usr/bin/env python3
"""Random programs against the check elimination (optimisations.md §2, §3; ADR 0441 §5): no removed check may fail.

usage: python3 tools/facts_fuzz.py --compiler out/ceesafec [--programs N | --seconds S] [--seed N] [--jobs N] [--keep DIR]

Each program has functions that test an index against a length, or a small number against a bound, then change things in
between or not, and then index or calculate. The indexes, lengths and numbers are locals, fields of a struct behind a
reference, fields of a field, and results of methods; what changes them is an assignment, a method, a closure, a loan of
the field, a new value of the whole struct, a loop. Some tests go through a function that computes from what it is given,
called twice (`f() <= v.length`, `i < f()`), with a change of something it reads between the calls.

An index stands behind a guard that the compiler can make nothing of, `if (below(i, n)) { … v[i] … } else { note(m, K); }`,
so the program goes on where the index would have failed, and says at its end which guards refused. A check that
`--explain-bounds-checks` calls removed, and whose guard refused in any run, is a wrong removal: the program is kept and
its seed printed. `--no-bce` is no oracle here: the guard is. The report also says how many checks were removed, since a
run that removes none tests nothing."""

import argparse
import concurrent.futures
import os
import random
import re
import subprocess
import sys
import tempfile
import time

PRELUDE = '''
struct Inner {
    v: Vector<u32>;
    k: usize;
    small: u8;
    open: bool;

    fn size(borrow this) -> usize => this.v.length;
    fn few(borrow this) -> usize => fewOf(this.v.view(), 4);
}

struct Ring {
    a: Vector<u32>;
    b: Vector<u32>;
    i: usize;
    j: usize;
    small: u8;
    open: bool;
    cell: Cell<usize>;
    log: StableVector<u32>;
    inner: Inner;

    fn length(borrow this) -> usize => this.a.length;
    fn innerLength(borrow this) -> usize => this.inner.size();
    fn head(borrow this) -> usize => this.i;
    fn counted(borrow this) -> usize {
        var n: usize = 0;
        for (x in this.a) { n += 1; }
        return n;
    }
    fn first(borrow this) -> usize => if (this.b.length > 0) this.b[0] as usize else 0;
    fn hidden(borrow this) -> usize => this.cell.get();
    fn few(borrow this) -> usize {
        var n: usize = 0;
        for (x in this.a) { if (x < 4) { n += 1; } }
        return n;
    }
    fn fewBelow(borrow this, limit: usize) -> usize => fewOf(this.a.view(), limit);
    fn fewInside(borrow this) -> usize => this.inner.few();
    fn logged(borrow this) -> usize => this.log.length;
    fn tallied(borrow this) -> usize { this.cell.set(this.cell.get() + 1); return this.cell.get(); }
    fn has(borrow this, at: usize) -> bool => at < this.a.length;
    fn grow(borrow mut this) { this.a.push(1)!; }
    fn shrink(borrow mut this) { let gone = this.a.pop(); }
    fn step(borrow mut this) { this.i += 3; }
    fn reset(borrow mut this) { this.inner = inner(1); this.small = 250; }
}

static mut SHARED: usize = 0;

/// Safety: one thread.
fn fromStatic() -> usize => unsafe { SHARED };
/// Safety: one thread.
fn toStatic(n: usize) { unsafe { SHARED = n; } }

fn fewOf(s: Slice<u32>, limit: usize) -> usize {
    var n: usize = 0;
    for (x in s) { if ((x as usize) < limit) { n += 1; } }
    return n;
}
fn zero(s: SliceMut<u32>) { for (k in 0..s.length) { s[k] = 0; } }

fn below(i: usize, n: usize) -> bool { var x = i; x += 0; return x < n; }
fn canAdd(a: u8, b: u8) -> bool => (a as u32) + (b as u32) <= 255;
fn canSubtract(a: u8, b: u8) -> bool => b <= a;
fn note(m: SliceMut<u8>, k: usize) { m[k] = 1; }
fn cut(v: borrow mut Vector<u32>) { let gone = v.pop(); }
fn swapped(q: borrow mut Inner, n: usize) { *q = inner(n); }
fn replaced(q: borrow mut Ring, s: u64) { *q = ring(s); }
fn set(n: borrow mut usize, to: usize) { n = to; }
fn set32(n: borrow mut u32, to: u32) { n = to; }

fn numbers(n: usize) -> Vector<u32> {
    var v = Vector<u32>.create();
    for (k in 0..n) { v.push(truncate<u32>(k % 7))!; }
    return v;
}
fn inner(n: usize) -> Inner => Inner { v: numbers(n), k: n / 2, small: 9, open: n % 2 == 0 };
fn ring(s: u64) -> Ring => Ring {
    a: numbers((s % 6) as usize),
    b: numbers((s / 6 % 6) as usize),
    i: (s / 36 % 7) as usize,
    j: (s / 252 % 7) as usize,
    small: truncate<u8>(s / 1764),
    open: s / 400 % 2 == 0,
    cell: Cell<usize>.create((s / 99 % 6) as usize),
    log: StableVector<u32>.create(),
    inner: inner((s / 5000 % 6) as usize),
};
'''


class Program:
    """The text of one program. A scope is what may be read (paths by kind) and whether they may be changed."""

    def __init__(self, seed):
        self.r = random.Random(seed)
        self.guards = 0
        self.names = 0
        self.lines = []

    def name(self, stem):
        self.names += 1
        return f"{stem}{self.names}"

    def put(self, depth, text):
        self.lines.append("    " * depth + text)

    # What an expression may be: `s` has 'root' ("r" or a loan of r.inner), 'locals' (usize variables), 'fixed' (lets),
    # 'write' (whether the root may be changed).
    def vectors(self, s):
        if s["root"] == "r":
            return ["r.a", "r.a", "r.b", "r.inner.v", "w", "s"]
        return [s["root"] + ".v", s["root"] + ".v", "w", "s"]

    def fields(self, s):
        return ["r.i", "r.j", "r.inner.k"] if s["root"] == "r" else [s["root"] + ".k"]

    def smalls(self, s):
        return ["r.small", "r.inner.small", "t8"] if s["root"] == "r" else [s["root"] + ".small", "t8"]

    def bools(self, s):
        return ["r.open", "r.inner.open"] if s["root"] == "r" else [s["root"] + ".open"]

    def index(self, s):
        choices = s["locals"] + s["locals"] + s["fixed"] + self.fields(s) * 2
        if s["root"] == "r":
            choices += ["r.head()", "r.counted()", "r.first()", "r.hidden()", "fromStatic()"]
        return self.r.choice(choices)

    def length(self, s, v):
        same = {"r.a": ["r.length()", "r.counted()"], "r.inner.v": ["r.innerLength()", "r.inner.size()"]}
        if v.startswith("q") and v.endswith(".v"):
            return self.r.choice([v + ".length", v[:-2] + ".size()"])
        return self.r.choice([v + ".length", v + ".length"] + same.get(v, []))

    def use(self, s, depth, v=None, i=None):
        v = v or self.r.choice(self.vectors(s))
        i = i or self.index(s)
        k = self.guards
        self.guards += 1
        self.put(depth, f"if (below({i}, {v}.length)) {{")
        self.put(depth + 1, f"t = t.wrappingAdd({v}[{i}]); // guard {k}")
        self.put(depth, f"}} else {{ note(m, {k}); }}")

    def calculate(self, s, depth, x=None):
        x = x or self.r.choice(self.smalls(s))
        c = self.r.choice([1, 5, 50, 200])
        k = self.guards
        self.guards += 1
        add = self.r.random() < 0.5
        self.put(depth, f"if ({'canAdd' if add else 'canSubtract'}({x}, {c})) {{")
        self.put(depth + 1, f"t8 = {x} {'+' if add else '-'} {c}; // guard {k}")
        self.put(depth, f"}} else {{ note(m, {k}); }}")

    def change(self, s, depth):
        w = s["write"]
        choices = []
        for x in s["locals"]:
            choices += [f"{x} = {self.index(s)};", f"{x} = {self.r.randrange(6)};", f"{x} += {self.r.randrange(1, 3)};",
                        f"set(mut {x}, {self.index(s)});", f"if ({x} > 0) {{ {x} -= 1; }}"]
        choices += ["w.push(3)!;", "let _ = w.pop();", "cut(mut w);"]
        if w:
            root = s["root"]
            for f in self.fields(s):
                choices += [f"{f} = {self.index(s)};", f"{f} += 1;", f"set(mut {f}, {self.r.randrange(9)});",
                            f"{f} = {self.r.randrange(4)};"]
            for f in self.smalls(s):
                choices.append(f"{f} = {self.r.randrange(256)};")
            for f in self.bools(s):
                choices.append(f"{f} = !{f};")
            for v in self.vectors(s)[:-2]:
                choices += [f"cut(mut {v});", f"{v}.push(2)!;", f"let _ = {v}.pop();", f"{v}.clear();",
                            f"{v} = numbers({self.r.randrange(5)});"]
                choices.append(f"if ({v}.length > 0) {{ {v}[0] = {self.r.randrange(9)}; }}")
            if root == "r":
                choices += ["r.grow();", "r.shrink();", "r.shrink();", "r.step();", "r.step();", "r.reset();",
                            f"r.inner = inner({self.r.randrange(5)});", f"*r = ring({self.r.randrange(9000)});",
                            f"r.cell.set({self.r.randrange(9)});", f"toStatic({self.r.randrange(9)});"]
                g = self.name("g")
                choices += [f"{{ let {g} = () => {{ r.i = {self.r.randrange(9)}; }}; {g}(); }}",
                            f"{{ let {g} = () => {{ let _ = r.a.pop(); }}; {g}(); }}"]
        self.put(depth, self.r.choice(choices))

    def spoil(self, s, depth, v, i):
        """One change of what a test of `i` against `v`'s length was about: of the vector, of the index, or of a struct
        that holds one of them, in each of the ways that a program has."""
        small = self.r.randrange(4)
        choices = []
        if i in s["locals"]:
            choices += [f"{i} += {small + 1};", f"set(mut {i}, {small + 2});", f"{i} = {self.index(s)};"]
        if v == "w":
            choices += ["cut(mut w);", "w.clear();", f"w = numbers({small});"]
        if s["write"]:
            root = s["root"]
            if i in self.fields(s):
                choices += [f"{i} += {small + 1};", f"{i} = {small + 2};", f"set(mut {i}, {small + 2});"]
            if v.startswith(root + "."):
                choices += [f"cut(mut {v});", f"{v}.clear();", f"let _ = {v}.pop();", f"{v} = numbers({small});"]
            if root == "r" and (i.startswith("r.") or v.startswith("r.")):
                g = self.name("g")
                choices += [f"*r = ring({self.r.randrange(9000)});", f"replaced(r, {self.r.randrange(9000)});"]
                if ".inner" in i + v:
                    choices += ["r.reset();", f"r.inner = inner({small});", f"r.inner = inner({small});",
                                f"swapped(mut r.inner, {small});"]
                if v == "r.a":
                    choices += ["r.shrink();", "r.shrink();", f"{{ let {g} = () => {{ let _ = r.a.pop(); }}; {g}(); }}"]
                if i in ("r.i", "r.head()"):
                    choices += ["r.step();", "r.step();", f"{{ let {g} = () => {{ r.i = {small + 2}; }}; {g}(); }}"]
                if i == "r.hidden()":
                    choices += [f"r.cell.set({small + 2});"] * 3
                if v == "r.b" or i == "r.first()":
                    choices.append(f"if (r.b.length > 0) {{ r.b[0] = {small + 2}; }}")
            elif root != "r":
                choices.append(f"swapped({root}, {small});")
        if i == "fromStatic()":
            choices += [f"toStatic({small + 2});"] * 3
        self.put(depth, self.r.choice(choices or ["w.push(3)!;"]))

    def call(self, s):
        """A call that computes from what it is given, and the changes that may give it another value."""
        low = self.r.randrange(3)
        g = self.name("g")
        choices = [("fewOf(w.view(), 4)", ["w.push(1)!;", "zero(mut w[..]);", f"if (w.length > 0) {{ w[0] = {low}; }}",
                                           "w = numbers(5);"])]
        x = self.r.choice(s["locals"])
        choices.append((f"fewOf(s, {x})", [f"{x} += 3;", f"set(mut {x}, 7);", f"{x} = 9;"]))
        if s["root"] == "r":
            of_a = ["r.a.push(1)!;", "r.grow();", "zero(mut r.a[..]);", f"if (r.a.length > 0) {{ r.a[0] = {low}; }}",
                    f"if (r.a.length > 0) {{ set32(mut r.a[r.a.length - 1], {low}); }}", "r.a = numbers(5);",
                    f"*r = ring({self.r.randrange(9000)});", f"replaced(r, {self.r.randrange(9000)});",
                    f"{{ let {g} = () => {{ zero(mut r.a[..]); }}; {g}(); }}"] if s["write"] else []
            of_v = [c.replace("r.a", "r.inner.v") for c in of_a if "grow" not in c] + [
                "r.inner = inner(5);", "swapped(mut r.inner, 5);"] if s["write"] else []
            choices += [("r.few()", of_a), ("r.few()", of_a), (f"r.fewBelow({x})", of_a + [f"{x} += 3;", f"{x} = 9;"]),
                        ("r.fewInside()", of_v), ("r.inner.few()", of_v), ("r.logged()", ["let _ = r.log.push(1);"]),
                        ("r.hidden()", [f"r.cell.set({low + 3});"]), ("r.tallied()", []),
                        ("fromStatic()", [f"toStatic({low + 3});"])]
        else:
            q = s["root"]
            choices += [(f"{q}.few()", [f"zero(mut {q}.v[..]);", f"{q}.v.push(1)!;", f"swapped({q}, 5);"]
                         if s["write"] else [])] * 3
        return self.r.choice(choices)

    def called(self, s, depth, budget):
        """`f() <= v.length`, then `i < f()`, then `v[i]`: right if both calls give the same."""
        f, changes = self.call(s)
        v = self.r.choice(self.vectors(s))
        i = self.r.choice(s["locals"] + s["fixed"])
        self.put(depth, f"if ({f} <= {v}.length) {{")
        q = self.r.random()
        if q < 0.5 and changes:
            self.put(depth + 1, self.r.choice(changes))
        elif q < 0.7:
            self.block(s, depth + 1, budget - 2)
        self.put(depth + 1, f"if ({i} < {f}) {{")
        self.use(s, depth + 2, v, i)
        self.put(depth + 1, "}")
        self.put(depth, "}")

    def block(self, s, depth, budget):
        s = dict(s)  # what it declares ends with it
        for _ in range(self.r.randrange(1, 4)):
            self.statement(s, depth, budget)

    def statement(self, s, depth, budget):
        p = self.r.random()
        if budget <= 0 or p < 0.22:
            return self.use(s, depth) if self.r.random() < 0.7 else self.calculate(s, depth)
        if p < 0.42:
            return self.change(s, depth)
        if p < 0.52:
            return self.called(s, depth, budget)
        v = self.r.choice(self.vectors(s))
        i = self.index(s)
        n = self.length(s, v)
        if p < 0.64:  # a test, something in between or not, and the index it was about
            op = self.r.choice(["<", "<", "<", "<=", "!="])
            other = f" && {self.r.choice(self.bools(s))}" if self.r.random() < 0.2 else ""
            self.put(depth, f"if ({i} {op} {n}{other}) {{")
            q = self.r.random()
            if q < 0.4:
                self.spoil(s, depth + 1, v, i)
            elif q < 0.7:
                self.block(s, depth + 1, budget - 1)
            self.use(s, depth + 1, v, i)
            self.put(depth, "}")
        elif p < 0.70:  # the test kept in a bool
            ok = self.name("ok")
            self.put(depth, f"let {ok} = {i} < {n};")
            q = self.r.random()
            if q < 0.4:
                self.spoil(s, depth, v, i)
            elif q < 0.7:
                self.block(s, depth, budget - 1)
            self.put(depth, f"if ({ok}) {{")
            self.use(s, depth + 1, v, i)
            self.put(depth, "}")
        elif p < 0.77:
            fuel = self.name("fuel")
            self.put(depth, f"var {fuel}: u32 = 0;")
            self.put(depth, f"while ({i} < {n} && {fuel} < 6) {{")
            self.put(depth + 1, f"{fuel} += 1;")
            self.use(s, depth + 1, v, i)
            self.block(s, depth + 1, budget - 2)
            self.put(depth, "}")
        elif p < 0.83:
            x = self.name("x")
            self.put(depth, f"for ({x} in 0..{n}) {{")
            self.put(depth + 1, f"if ({x} > 5) {{ break; }}")
            inside = dict(s, fixed=s["fixed"] + [x])
            self.block(inside, depth + 1, budget - 2)
            self.use(inside, depth + 1, v, x)
            self.put(depth, "}")
        elif p < 0.88:
            x = self.name("n")
            self.put(depth, f"let {x} = {self.r.choice([i, n])};")
            s["fixed"] = s["fixed"] + [x]
        elif p < 0.94:  # a small number, tested and used
            x = self.r.choice(self.smalls(s))
            op, c = self.r.choice([("<", 200), ("<", 50), (">", 5), (">=", 50), ("==", 9)])
            self.put(depth, f"if ({x} {op} {c}) {{")
            if self.r.random() < 0.5:
                self.block(s, depth + 1, budget - 1)
            self.calculate(s, depth + 1, x)
            self.put(depth, "}")
        elif s["root"] == "r":
            q = self.name("q")
            mutable = s["write"] and self.r.random() < 0.6
            self.put(depth, "{")
            self.put(depth + 1, f"let {q} = borrow {'mut ' if mutable else ''}r.inner;")
            inside = dict(s, root=q, write=mutable)
            self.block(inside, depth + 1, budget - 1)
            self.use(inside, depth + 1)
            self.put(depth, "}")
        else:
            self.use(s, depth)

    def function(self, k):
        start = self.guards
        self.put(0, f"fn f{k}(r: borrow mut Ring, s: Slice<u32>, p: usize, m: SliceMut<u8>) -> u32 {{")
        self.put(1, "var t: u32 = 0;")
        self.put(1, "var t8: u8 = 7;")
        self.put(1, "var x = p;")
        self.put(1, "var y: usize = 1;")
        self.put(1, "var w = numbers(p);")
        scope = {"root": "r", "locals": ["x", "y"], "fixed": ["p"], "write": True}
        for _ in range(self.r.randrange(2, 6)):
            self.statement(scope, 1, 3)
        self.put(1, "return t.wrappingAdd(t8 as u32).wrappingAdd(truncate<u32>(w.length));")
        self.put(0, "}")
        return start

    def text(self, functions, runs):
        self.lines = PRELUDE.strip("\n").split("\n")
        for k in range(functions):
            self.function(k)
        count = self.guards
        self.put(0, "fn main() {")
        self.put(1, f"var marks = Vector<u8>.create();")
        self.put(1, f"marks.resize({count}, 0)!;")
        self.put(1, "var state: u64 = 88172645463325252;")
        self.put(1, "var t: u32 = 0;")
        self.put(1, "let some = [4u32, 5, 6];")
        self.put(1, f"for (run in 0..{runs}) {{")
        for k in range(functions):
            self.put(2, "state ^= state << 13; state ^= state >> 7; state ^= state << 17;")
            self.put(2, f"{{ var r = ring(state >> 8); t = t.wrappingAdd(f{k}(mut r, some[..], (state % 5) as usize, mut marks[..])); }}")
        self.put(1, "}")
        self.put(1, "for (k in 0..marks.length) { if (marks[k] != 0) { Console.writeLine(k); } }")
        self.put(1, 'Console.writeLine("end");')
        self.put(0, "}")
        return "\n".join(self.lines) + "\n"


def run(compiler, seed, functions, runs, work):
    """(removed, checks, problems) of one program; a problem is a text."""
    text = Program(seed).text(functions, runs)
    source = os.path.join(work, f"p{seed}.cee")
    program = os.path.join(work, f"p{seed}")
    with open(source, "w", encoding="utf-8") as f:
        f.write(text)
    guard_of = {n: int(m.group(1)) for n, line in enumerate(text.split("\n"), 1) if (m := re.search(r"// guard (\d+)$", line))}
    removed, checks = {}, 0
    built = subprocess.run([compiler, "build", "--explain-bounds-checks", "--cflag", "-O0", "-o", program, source],
                           capture_output=True, text=True, timeout=300)
    if built.returncode != 0:
        return 0, 0, [f"seed {seed}: does not build: {(built.stderr or built.stdout)[:1500]}"]
    # The same program again for the overflow verdicts: the two reports are two options.
    overflow = subprocess.run([compiler, "build", "--explain-overflow-checks", "--emit", "c", "-o", program + ".c", source],
                              capture_output=True, text=True, timeout=300)
    for report, wanted in ((built.stdout, "["), (overflow.stdout, "t8 =")):
        for line in report.split("\n"):
            m = re.match(r".*:(\d+):(\d+): (kept|removed)$", line)
            at = int(m.group(1)) if m else 0
            if at in guard_of and wanted in text.split("\n")[at - 1]:
                checks += 1
                if m.group(3) == "removed":
                    removed[guard_of[at]] = at
    ran = subprocess.run([program], capture_output=True, text=True, timeout=300)
    if ran.returncode != 0 or not ran.stdout.endswith("end\n"):
        return len(removed), checks, [f"seed {seed}: exit {ran.returncode}: {ran.stderr[:600]}"]
    refused = {int(x) for x in ran.stdout.split()[:-1]}
    problems = [f"seed {seed}: line {removed[k]}: the check is removed, and would have failed: "
                f"{text.split(chr(10))[removed[k] - 1].strip()}" for k in sorted(refused & set(removed))]
    if not problems:
        os.remove(source)
    os.remove(program)
    return len(removed), checks, problems


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--programs", type=int, default=24)
    parser.add_argument("--seconds", type=int, default=0, help="go on with new seeds for this long")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--functions", type=int, default=40)
    parser.add_argument("--runs", type=int, default=400, help="how often each function runs, with other values")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    parser.add_argument("--keep", help="a directory for the programs that find something")
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    until = time.monotonic() + args.seconds
    removed = checks = done = 0
    problems = []
    with tempfile.TemporaryDirectory(prefix="ceesafe-facts-") as temporary:
        work = os.path.abspath(args.keep) if args.keep else temporary
        os.makedirs(work, exist_ok=True)
        seed = args.seed
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            while (done < args.programs or time.monotonic() < until) and len(problems) < 20:
                batch = range(seed, seed + args.jobs)
                seed += args.jobs
                for r, n, found in pool.map(lambda k: run(compiler, k, args.functions, args.runs, work), batch):
                    removed, checks, done = removed + r, checks + n, done + 1
                    problems += found
    for problem in problems:
        print(f"FAIL {problem}")
    if removed == 0:
        problems.append("nothing removed")
    print(f"facts_fuzz: {done} programs from seed {args.seed}, {checks} guarded checks, {removed} removed and none that "
          f"would have failed; {len(problems)} problems" if not problems else
          f"facts_fuzz: {done} programs from seed {args.seed}, {checks} guarded checks, {removed} removed; {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

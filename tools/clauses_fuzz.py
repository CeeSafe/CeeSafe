#!/usr/bin/env python3
"""Random programs against what `@neverPanics` accepts (type-system.md §44.4; ADR 0440 §2.5): no accepted call may break
its callee's `requires`.

usage: python3 tools/clauses_fuzz.py --compiler out/ceesafec [--programs N | --seconds S] [--seed N] [--jobs N] [--keep DIR]

Each program has functions with a random `requires` over numbers, bools, fields, lengths and methods, and callers of
them. A caller tests the condition for what it will pass, as written, negated, in parts, or nearly, may then change
something it is about, and calls. Some callers have a `requires` of their own, which is all that they know.

`ceesafec check` with every caller `@neverPanics` says which callers it accepts: those that no N0374 names. The same
program, with those callers alone run many times on random values and every `requires` checked (`--debug-assertions`),
must then not panic. A caller's own clause is tested before it is called. The oracle is the check that the build makes,
not the compiler's proof. A caller that N0376 names passes constants that break the clause whatever the other arguments
are: the clause is computed for those constants and random others, and must never hold. A run that accepts nothing tests nothing, so the report says how many calls were accepted."""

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
struct Ring {
    items: Vector<u32>;
    k: usize;
    small: u8;
    open: bool;

    fn size(borrow this) -> usize => this.items.length;
    fn isEmpty(borrow this) -> bool => this.items.length == 0;
    fn hasItems(borrow this) -> bool => !this.isEmpty();
    fn fits(borrow this, at: usize) -> bool => at < this.size();
    fn past(borrow this, at: usize) -> bool => !(at < this.items.length);
    fn over(borrow this, at: usize) -> bool => !(at <= this.k);
    fn head(borrow this) -> usize => this.k;
    fn half(borrow this) -> usize {
        var n = this.items.length;
        n /= 2;
        return n;
    }
    fn isLong(borrow this) -> bool {
        if (this.items.length > 3) {
            return true;
        }
        return this.open;
    }
    fn cut(borrow mut this) {
        let _ = this.items.pop();
    }
    fn shut(borrow mut this) {
        this.open = false;
    }
    fn turn(borrow mut this) {
        this.k = this.k.wrappingAdd(1);
        this.open = !this.open;
    }
}

fn touch(r: borrow Ring) -> usize => r.items.length;

fn set(x: borrow mut usize, to: usize) -> usize {
    x = to;
    return to;
}

fn ring(r: borrow mut Random) -> Ring {
    var items = Vector<u32>.create();
    for (_ in 0..r.below(6)) {
        items.push(1)!;
    }
    return Ring { items: items, k: r.below(7), small: r.byte(), open: r.below(2) == 0 };
}

struct Random {
    state: u64;

    fn next(borrow mut this) -> u64 {
        this.state = this.state.wrappingMul(6364136223846793005).wrappingAdd(1442695040888963407);
        return this.state >> 33;
    }
    fn below(borrow mut this, n: usize) -> usize => truncate<usize>(this.next()) % n;
    fn number(borrow mut this) -> usize {
        let n = this.below(24);
        return if (n == 23) 0xFFFFFFFFFFFFFFFF else if (n == 22) 0xFFFFFFFFFFFFFFFE else n % 7;
    }
    fn byte(borrow mut this) -> u8 {
        let n = this.below(9);
        return if (n > 6) truncate<u8>(249 + n) else if (n == 6) 199 else truncate<u8>(n);
    }
    fn signed(borrow mut this) -> i32 {
        let n = this.below(16);
        return if (n == 15) 2147483647 else if (n == 14) -2147483647 else truncate<i32>(n) - 7;
    }
}
'''

PARAMETERS = "a: usize, b: usize, c: u8, d: i32, f: bool"


class Program:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.lines = []
        self.callees = []
        self.given_to = []  # by caller: its callee's condition, and what the caller passes

    def put(self, depth, text):
        self.lines.append("    " * depth + text)

    # A condition is a function from what the names stand for to its text, so that a caller can write its callee's.
    def atom(self):
        r = self.r
        x, y = r.choice("ab"), r.choice("ab")
        q = r.choice("rrrq")
        n = r.randrange(6)
        length = r.choice([f"{{{q}}}.items.length", f"{{{q}}}.items.length", f"{{{q}}}.size()"])
        return r.choice([
            f"{{{x}}} < {length}", f"{{{x}}} < {length}", f"{{{x}}} <= {length}", f"{length} > {n}", f"{length} != 0",
            f"{length} == {n}", f"{{{q}}}.fits({{{x}}})", f"!{{{q}}}.isEmpty()", f"{{{q}}}.hasItems()",
            f"{{{q}}}.past({{{x}}})", f"!{{{q}}}.past({{{x}}})", f"{{{q}}}.over({{{x}}})", f"{{{x}}} > {{{q}}}.k", f"{{{q}}}.open",
            f"!{{{q}}}.open", f"{{{q}}}.isLong()", f"!{{{q}}}.isLong()", f"{{{q}}}.half() > {n % 3}",
            f"{{{x}}} < {{{q}}}.half()", "{f}", "!{f}", f"{{{x}}} != {n}", f"{{{x}}} < {n + 1}", f"{{{x}}} >= {n}",
            f"{{{x}}} < {{{y}}}", f"{{{x}}} <= {{{q}}}.k", f"{{{q}}}.k < {length}", f"{{{q}}}.head() != {{{x}}}",
            f"{{a}} + {{b}} <= {length}", f"{{a}} + {n} < {length}", f"{{{x}}} * 2 < {n + 6}", f"{{{x}}} % 4 < {n % 4 + 1}",
            f"{{{x}}} / 2 < {n}", f"({{{x}}} & 3) < {n % 4 + 1}", f"{length} - {{{x}}} >= {n}",
            f"{{c}} + 1 < {n * 40 + 5}", f"({{c}} as usize) < {length}", f"({{c}} as u64) + 1 < 300", "{c} + 1 > 0", "({c} as u64) + 1 > 0",
            f"{{{q}}}.small < {n * 50 + 1}", f"{{c}} != {{{q}}}.small", f"{{d}} > {-n}", f"{{d}} <= {n}",
            f"{{d}} - {n} < 5", f"{{d}} * 2 < {n + 2}", "-{d} < 3", "{r}.items.length == {q}.items.length",
        ])

    def condition(self, depth=0):
        """A tree: ('atom', text), ('and' | 'or', left, right), ('not', of), ('if', test, then, else), or ('room', way, what,
        length, count), that there is room for `count` after `what`, in one of three ways."""
        x = self.r.random()
        if self.r.random() < 0.12:
            r = self.r
            q = r.choice("rrq")
            return ("room", r.randrange(3), r.choice(["{a}", "{b}", f"{{{q}}}.k"]),
                    r.choice([f"{{{q}}}.items.length", f"{{{q}}}.size()"]), r.randrange(5))
        if depth >= 2 or x < 0.45:
            return ("atom", self.atom())
        if x < 0.70:
            return ("and", self.condition(depth + 1), self.condition(depth + 1))
        if x < 0.85:
            return ("or", self.condition(depth + 1), self.condition(depth + 1))
        if x < 0.94:
            return ("not", self.condition(depth + 1))
        return ("if",) + tuple(self.condition(depth + 1) for _ in range(3))

    @staticmethod
    def spelled(room):
        _, way, what, length, count = room
        if way == 0:
            return ("atom", f"{what} + {count} <= {length}")
        if way == 1:
            return ("and", ("atom", f"{length} >= {count}"), ("atom", f"{length} - {count} >= {what}"))
        return ("and", ("atom", f"{what} <= {length}"), ("atom", f"{length} - {what} >= {count}"))

    def respelled(self, tree):
        """The same condition with each `room` said in any way."""
        if tree[0] == "atom":
            return tree
        if tree[0] == "room":
            return ("room", self.r.randrange(3)) + tree[2:]
        return (tree[0],) + tuple(self.respelled(t) for t in tree[1:])

    def text(self, tree, names):
        kind = tree[0]
        if kind == "room":
            return self.text(self.spelled(tree), names)
        if kind == "atom":
            return tree[1].format(**names)
        if kind == "not":
            return f"!({self.text(tree[1], names)})"
        if kind == "if":
            return f"(if ({self.text(tree[1], names)}) {self.text(tree[2], names)} else {self.text(tree[3], names)})"
        return f"({self.text(tree[1], names)} {'&&' if kind == 'and' else '||'} {self.text(tree[2], names)})"

    def nearly(self, tree):
        """The condition with one mistake in it."""
        kind = tree[0]
        r = self.r
        if kind == "room":
            return tree[:4] + (tree[4] - 1,) if tree[4] > 0 and r.random() < 0.5 else self.nearly(self.spelled(tree))
        if kind == "atom":
            t = tree[1]
            for old, new in r.sample([(" < ", " <= "), (" <= ", " < "), ("{a}", "{b}"), ("{r}", "{q}"), (" != ", " == "),
                                      (" >= ", " > "), ("{q}", "{r}"), (" > ", " >= "), ("{b}", "{a}")], 9):
                if old in t:
                    return ("atom", t.replace(old, new, 1))
            return ("not", tree)
        k = r.randrange(1, len(tree))
        if kind in ("and", "or") and r.random() < 0.4:
            return tree[k]
        return tree[:k] + (self.nearly(tree[k]),) + tree[k + 1:]

    def number(self):
        return self.r.choice(["i", "i", "j", "j", "a", "b", "r.k", "q.k", "r.size()", "r.half()", f"{self.r.randrange(6)}usize",
                              "i.wrappingAdd(1)", "r.items.length", "(s as usize)", "i + 1", "w"])

    def given(self):
        r = self.r
        first, second = r.choice([("r", "q"), ("r", "q"), ("r", "q"), ("q", "r"), ("r", "r")])
        return {"r": first, "q": second, "a": self.number(), "b": self.number(),
                "c": r.choice(["s", "s", "c", "r.small", f"{r.randrange(200)}u8"]),
                "d": r.choice(["z", "z", "d", f"{r.randrange(6)}i32", f"(-{r.randrange(1, 6)}i32)"]),
                "f": r.choice(["g", "g", "f", "r.open", "true", "false", "r.isLong()", "r.isEmpty()"])}

    def change(self):
        r = self.r
        return r.choice([
            f"i = {r.randrange(7)};", f"j = {self.number()};", "i = i.wrappingAdd(1);", "i = i.wrappingSub(1);", "i = j;",
            f"s = {r.randrange(256)};", "s = c;", f"z = {r.randrange(-9, 9)};", "z = d;", "g = !g;", "g = f;",
            "r.k = r.k.wrappingAdd(1);", f"r.k = {r.randrange(6)};", f"q.k = {r.randrange(6)};", "r.small = s;",
            f"q.small = {r.randrange(256)};", "r.open = g;", "q.open = false;", "r.open = !r.open;", "r.items.clear();",
            "q.items.clear();", "let _ = r.items.pop();", "let _ = q.items.pop();", "let _ = r.items.push(1);",
            "r.cut();", "q.cut();", "r.shut();", "r.turn();", "q.turn();", "let _ = set(mut i, 5);", "let _ = touch(r);",
            "let _ = set(mut r.k, i);", "r.items.truncate(1);",
            "{ let h = () => { i = 0; }; h(); }", "{ let h = () => { r.items.clear(); }; h(); }",
            "{ let m = borrow mut r.k; m = 6; }", "{ let m = borrow mut q.items; m.clear(); }",
            "while (i < 9 && g) { i += 1; g = i < 7; }", "for (_ in 0..j % 3) { r.cut(); }",
        ])

    def call(self, k, names):
        args = dict(names)
        if self.r.random() < 0.2:
            # An argument that changes what an earlier or a later one was read from, and what it is afterwards is known.
            r, x, n = self.r, self.r.choice("iiij"), self.r.randrange(5)
            args[r.choice("ab")] = r.choice([
                f"set(mut {x}, {n})", f"(if (g) {{ {x} = {n}; {n}usize }} else {{ {x} = {n}; {x} }})",
                f"(if (g) {{ {x} = {n}; {r.randrange(5)}usize }} else {{ {x} = {n}; {r.randrange(5)}usize }})"])
        first = ("mut " if self.callees[k][1] else "") + args["r"]
        call = f"callee{k}({first}, {args['q']}, {args['a']}, {args['b']}, {args['c']}, {args['d']}, {args['f']})"
        return f"t = t.wrappingAdd({call});" if self.callees[k][2] else f"{call}; t = t.wrappingAdd(1);"

    def caller(self, k):
        r = self.r
        own = None
        names = {x: x for x in "rqabcdf"}
        c = r.randrange(len(self.callees))
        given = self.given()
        while self.callees[c][1] and given["r"] == given["q"]:
            given = self.given()
        tree = self.callees[c][0]
        if r.random() < 0.3:
            # Its own clause is what it knows, about the parameters: the callee's, or nearly.
            own = self.respelled(tree) if r.random() < 0.7 else self.nearly(tree)
            given = dict(names)
        self.given_to.append((tree, given))
        self.put(0, "@neverPanics")
        self.put(0, f"fn caller{k}(r: borrow mut Ring, q: borrow mut Ring, {PARAMETERS}) -> usize")
        if own:
            self.put(1, f"requires ({self.text(own, names)})")
        start = len(self.lines)
        self.put(0, "{")
        self.put(1, "var i = a; var j = b; var s = c; var z = d; var g = f; let w = i;")
        self.put(1, "var t: usize = 0;")
        for _ in range(r.choice([0, 0, 1])):
            self.put(1, self.change())
        if own:
            if r.random() < 0.3:
                self.put(1, self.change())
            self.put(1, self.call(c, given))
        else:
            test = self.respelled(tree) if r.random() < 0.75 else self.nearly(tree)
            shape = r.randrange(5)
            depth = 2
            if shape == 0:
                self.put(1, f"if (!({self.text(test, given)})) {{ return 0; }}")
                depth = 1
            elif shape == 1 and test[0] == "and":
                self.put(1, f"if ({self.text(test[1], given)}) {{ if ({self.text(test[2], given)}) {{")
            elif shape == 2:
                self.put(1, f"let ok = {self.text(test, given)};")
                if r.random() < 0.3:
                    self.put(1, self.change())
                self.put(1, "if (ok) {")
            elif shape == 3:
                self.put(1, f"while ({self.text(test, given)}) {{")
            else:
                self.put(1, f"if ({self.text(test, given)}) {{")
            if r.random() < 0.35:
                self.put(depth, self.change())
            self.put(depth, self.call(c, given))
            if shape == 3:
                self.put(depth, self.change())
                self.put(depth, "if (t > 40) { break; } t = t.wrappingAdd(1);")
            if depth == 2:
                self.put(1, "} }" if shape == 1 and test[0] == "and" else "}")
        self.put(1, "return t;")
        self.put(0, "}")
        return own, start

    def make(self, callees, callers):
        self.lines = PRELUDE.strip("\n").split("\n")
        for k in range(callees):
            tree, mutable, gives = self.condition(), self.r.random() < 0.3, self.r.random() < 0.7
            self.callees.append((tree, mutable, gives))
            self.put(0, f"fn callee{k}(r: borrow{' mut' if mutable else ''} Ring, q: borrow Ring, {PARAMETERS}){' -> usize' if gives else ''}")
            if tree[0] == "and" and self.r.random() < 0.4:
                self.put(1, f"requires ({self.text(tree[1], {x: x for x in 'rqabcdf'})})")
                self.put(1, f"requires ({self.text(tree[2], {x: x for x in 'rqabcdf'})})")
            else:
                self.put(1, f"requires ({self.text(tree, {x: x for x in 'rqabcdf'})})")
            self.put(1, "=> 1;" if gives else "{ let n = a.wrappingAdd(b); }")
        own, spans = [], []
        for k in range(callers):
            first = len(self.lines) + 1
            own.append(self.caller(k)[0])
            spans.append((first, len(self.lines)))
        return own, spans

    def main(self, own, accepted, constant, runs):
        out = ["fn main() {", "    var x = Random { state: 7 };", "    var t: usize = 0;", f"    for (_ in 0..{runs}u32) {{"]
        for k in accepted:
            out.append("        {")
            out.append("            var r = ring(mut x); var q = ring(mut x);")
            out.append("            let a = x.number(); let b = x.number(); let c = x.byte(); let d = x.signed(); let f = x.below(2) == 0;")
            call = f"t = t.wrappingAdd(caller{k}(mut r, mut q, a, b, c, d, f));"
            if own[k]:
                # Its test may itself panic where the clause would: then the caller is not called either.
                out.append(f"            if (ownHolds{k}(r, q, a, b, c, d, f)) {{ {call} }}")
            else:
                out.append(f"            {call}")
            out.append("        }")
        for k in constant:
            given = self.given_to[k][1]
            values = ", ".join(given[x] if re.match(r"^\(?-?\d|^true$|^false$", given[x]) else random_of
                               for x, random_of in (("a", "x.number()"), ("b", "x.number()"), ("c", "x.byte()"),
                                                    ("d", "x.signed()"), ("f", "x.below(2) == 0")))
            out.append("        {")
            out.append("            let r = ring(mut x); let q = ring(mut x);")
            out.append(f"            if (constantHolds{k}(r, q, {values})) {{ panic(\"caller{k} is N0376, and its clause can hold\"); }}")
            out.append("        }")
        out += ["    }", '    Console.writeLine($"{t}");', "}"]
        return out

    def safe(self, tree):
        """The condition as a test that is false, and does not panic, where computing the condition would."""
        kind = tree[0]
        names = {x: x for x in "rqabcdf"}
        if kind == "room":
            return self.safe(self.spelled(tree))
        if kind == "atom":
            t = tree[1].format(**names)
            m = re.match(r"^(.*?) ([-+*]) (\S+) (<=|<|>=|>|==|!=) (.*)$", t)
            if m and not t.startswith("("):
                method = {"+": "checkedAdd", "-": "checkedSub", "*": "checkedMul"}[m[2]]
                return f"match ({m[1]}.{method}({m[3]})) {{ Some(v) => if (v {m[4]} {m[5]}) 1 else 0, null => 2 }}"
            return f"if ({t}) 1 else 0"
        parts = [f"({self.safe(p)})" for p in tree[1:]]
        name = {"and": "both", "or": "either", "not": "opposite", "if": "chosen"}[kind]
        return f"{name}({', '.join(parts)})"


# 0 false, 1 true, 2 it panics. Each takes values, computed though the condition would not reach them.
TESTS = '''
fn both(a: u32, b: u32) -> u32 => if (a != 1) a else b;
fn either(a: u32, b: u32) -> u32 => if (a != 0) a else b;
fn opposite(a: u32) -> u32 => if (a == 2) 2 else 1 - a;
fn chosen(a: u32, b: u32, c: u32) -> u32 => if (a == 2) 2 else if (a == 1) b else c;
'''.strip("\n").split("\n")


def run(compiler, seed, callees, callers, runs, work):
    p = Program(seed)
    own, spans = p.make(callees, callers)
    source = os.path.join(work, f"clauses{seed}.cee")
    with open(source, "w", encoding="utf-8") as f:
        f.write("\n".join(p.lines + ["fn main() {}"]) + "\n")
    checked = subprocess.run([compiler, "check", source], capture_output=True, text=True)
    text = checked.stdout + checked.stderr
    if "ceesafe panic" in text or checked.returncode < 0:
        return 0, 0, [f"seed {seed}: the compiler stopped: {text[-300:]}"]
    found = re.findall(r"\.cee:(\d+):\d+: error\[(N\d+)\]", text)
    refused, constant = set(), set()
    for line, code in found:
        k = next((k for k, (a, b) in enumerate(spans) if a <= int(line) <= b), None)
        if code not in ("N0374", "N0376") or k is None:
            return 0, 0, [f"seed {seed}: line {line}: {code}, which the program should not have: {text[:600]}"]
        (refused if code == "N0374" else constant).add(k)
    refused |= constant  # an error of its own, in a branch that is not taken too
    accepted = [k for k in range(callers) if k not in refused]
    # The accepted callers alone, as ordinary functions, with every clause checked.
    drop = set()
    for k, (a, b) in enumerate(spans):
        drop.update(range(a, b + 1) if k in refused else [a])
    lines = [x for i, x in enumerate(p.lines, 1) if i not in drop] + TESTS
    for k in accepted:
        if own[k]:
            lines.append(f"fn ownHolds{k}(r: borrow Ring, q: borrow Ring, {PARAMETERS}) -> bool => ({p.safe(own[k])}) == 1;")
    for k in sorted(constant):
        lines.append(f"fn constantHolds{k}(r: borrow Ring, q: borrow Ring, {PARAMETERS}) -> bool => "
                     f"({p.safe(p.given_to[k][0])}) == 1;")
    lines += p.main(own, accepted, sorted(constant), runs)
    ran_source = os.path.join(work, f"clauses{seed}run.cee")
    with open(ran_source, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    program = os.path.join(work, f"clauses{seed}")
    built = subprocess.run([compiler, "build", "--debug-assertions", "--cflag", "-O0", "-o", program, ran_source],
                           capture_output=True, text=True)
    if built.returncode != 0:
        return 0, 0, [f"seed {seed}: does not build: {(built.stdout + built.stderr)[:600]}"]
    ran = subprocess.run([program], capture_output=True, text=True, timeout=300)
    os.remove(program)
    if ran.returncode != 0:
        return len(accepted), callers, [f"seed {seed}: the program panicked: {ran.stderr.strip()[-300:]}"]
    os.remove(source)
    os.remove(ran_source)
    return len(accepted), callers, []


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--programs", type=int, default=24)
    parser.add_argument("--seconds", type=int, default=0, help="go on with new seeds for this long")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--callees", type=int, default=30)
    parser.add_argument("--callers", type=int, default=120)
    parser.add_argument("--runs", type=int, default=3000, help="how often each accepted caller runs")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    parser.add_argument("--keep", help="a directory for the programs that find something")
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    until = time.monotonic() + args.seconds
    accepted = calls = done = 0
    problems = []
    with tempfile.TemporaryDirectory(prefix="ceesafe-clauses-") as temporary:
        work = os.path.abspath(args.keep) if args.keep else temporary
        os.makedirs(work, exist_ok=True)
        seed = args.seed
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            while (done < args.programs or time.monotonic() < until) and len(problems) < 20:
                batch = range(seed, seed + args.jobs)
                seed += args.jobs
                for a, n, found in pool.map(
                        lambda k: run(compiler, k, args.callees, args.callers, args.runs, work), batch):
                    accepted, calls, done = accepted + a, calls + n, done + 1
                    problems += found
    if accepted == 0:
        problems.append("nothing accepted")
    for problem in problems:
        print(f"FAIL {problem}")
    print(f"clauses_fuzz: {done} programs from seed {args.seed}, {calls} callers, {accepted} accepted"
          f"{'' if problems else ' and none that broke a clause'}; {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

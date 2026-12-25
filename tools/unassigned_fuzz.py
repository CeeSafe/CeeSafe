#!/usr/bin/env python3
"""N0212 and its note against every way through random functions (lifetimes.md §9; ADR 0446 §2.5).

usage: python3 tools/unassigned_fuzz.py --compiler out/ceesafec [--programs N] [--seed N] [--keep DIR]

Each function has a variable without a value, `if`, `while`, `break`, `continue`, `return` and assignments, and reads the
variable at its end. The oracle goes every way through it in Python, a loop for at most two turns and a way for at most 11
decisions. A read is N0212 exactly where some way reaches it without a value. A note at a branch must be true of the
ways: from its other side every one assigns the variable, from the side it names some one does not, and none does where
it says "is not assigned". A note that is missing where one branch decides is a problem too."""

import argparse
import collections
import json
import os
import random
import subprocess
import sys
import tempfile

TURNS, DECISIONS, CONDITIONS = 2, 11, 4


class Function:
    """The source lines of one function, and its body as a tree: (kind, line, first block, second block)."""

    def __init__(self, rnd, number):
        self.rnd, self.conditions, self.lines = rnd, 0, [""]
        self.body = self.block(1, False)
        self.read = self.emit(1, "Console.writeLine(x);")
        self.emit(0, "}")
        parameters = ", ".join(f"c{k}: bool" for k in range(self.conditions))
        self.lines[0] = f"fn f{number}({parameters}) {{ var x: i32;"

    def emit(self, depth, text):
        self.lines.append("    " * depth + text)
        return len(self.lines)

    def condition(self):
        self.conditions += 1
        return f"c{self.conditions - 1}"

    def block(self, depth, in_loop):
        rnd, out = self.rnd, []
        for _ in range(rnd.choice([1, 1, 2, 3])):
            r = rnd.random()
            if r < 0.42 and self.conditions < CONDITIONS:
                line = self.emit(depth, f"if ({self.condition()}) {{")
                first, second = self.block(depth + 1, in_loop), []
                if rnd.random() < 0.6:
                    self.emit(depth, "} else {")
                    second = self.block(depth + 1, in_loop)
                self.emit(depth, "}")
                out.append(("if", line, first, second))
            elif r < 0.52 and self.conditions < CONDITIONS:
                line = self.emit(depth, f"while ({self.condition()}) {{")
                out.append(("while", line, self.block(depth + 1, True), []))
                self.emit(depth, "}")
            elif r < 0.8:
                self.emit(depth, "x = 1;")
                out.append(("set", 0, [], []))
            elif r < 0.92 and (in_loop or r < 0.86):
                kind = "return" if r < 0.86 else rnd.choice(["break", "continue"])
                self.emit(depth, kind + ";")
                out.append((kind, 0, [], []))
                return out
            else:
                self.emit(depth, 'Console.writeLine("n");')
        return out


class Cut(Exception):
    """The way needs one more decision than it was given, or a loop one more turn."""


class Way:
    def __init__(self, decisions):
        self.decisions, self.taken, self.assigned, self.sides = decisions, 0, False, {}
        self.more = False

    def decide(self):
        if self.taken == len(self.decisions):
            self.more = True
            raise Cut
        self.taken += 1
        return self.decisions[self.taken - 1]

    def run(self, block):
        """Runs `block`; what it left by, or None. `sides` keeps the last side taken at each branch, by line."""
        for kind, line, first, second in block:
            if kind == "set":
                self.assigned = True
            elif kind == "if":
                side = self.sides[line] = self.decide()
                left = self.run(first if side else second)
                if left:
                    return left
            elif kind == "while":
                turns = 0
                while self.decide():
                    turns += 1
                    if turns > TURNS:
                        raise Cut
                    left = self.run(first)
                    if left == "return":
                        return left
                    if left == "break":
                        break
                self.sides[line] = turns > 0
            else:
                return kind
        return None


def ways_of(body):
    """(assigned, sides) of every way that reaches the read."""
    ways, work = [], [[]]
    while work:
        way = Way(work.pop())
        try:
            if way.run(body) != "return":
                ways.append((way.assigned, way.sides))
        except Cut:
            if way.more and len(way.decisions) < DECISIONS:
                work += [way.decisions + [False], way.decisions + [True]]
    return ways


def deciding(ways, line):
    """The side of the branch at `line` that leaves the variable without a value where the other never does, or None;
    and whether some way from that side assigns it."""
    sides = {v: [assigned for assigned, taken in ways if taken.get(line) == v] for v in (True, False)}
    for v in (True, False):
        if sides[not v] and all(sides[not v]) and not all(sides[v]):
            return v, any(sides[v])
    return None, False


def judge(function, errors, base):
    """The kind of outcome, and what is wrong with it or ''."""
    ways = ways_of(function.body)
    if all(assigned for assigned, _ in ways):
        return "assigned", "N0212 where every way assigns" if errors else ""
    if len(errors) != 1:
        return "unassigned", f"{len(errors)} N0212 where a way does not assign"
    notes = errors[0]["notes"]
    if not notes:
        lines = [k for k in range(1, len(function.lines) + 1) if deciding(ways, k)[0] is not None]
        return "no note", f"no note, and the branch at line {base + lines[0]} decides" if lines else ""
    line, text = notes[0]["start"]["line"] - base, notes[0]["message"]
    named = not ("is false" in text or "never runs" in text)
    side, assigns = deciding(ways, line)
    if side != named or (assigns and "may not be" not in text):
        return "note", f"line {base + line}: not so: {text}"
    return "note", ""


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--compiler", required=True)
    p.add_argument("--programs", type=int, default=1500)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--keep")
    a = p.parse_args()
    rnd = random.Random(a.seed)
    functions, bases, lines = [], [], []
    for number in range(a.programs):
        functions.append(Function(rnd, number))
        bases.append(len(lines))
        lines += functions[-1].lines
    with tempfile.TemporaryDirectory(prefix="unassigned-fuzz-") as work:
        path = os.path.join(a.keep or work, f"unassigned-{a.seed}.cee")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write("\n".join(lines) + "\n\nfn main() {}\n")
        said = subprocess.run([os.path.abspath(a.compiler), "check", "--diagnostics-format=json", path],
                              capture_output=True, text=True)
    found, problems = collections.defaultdict(list), []
    for d in json.loads(said.stdout)["diagnostics"]:
        if d["code"] == "N0212":
            found[d["start"]["line"]].append(d)
        elif d["severity"] == "error":
            problems.append(f"line {d['start']['line']}: {d['code']}: {d['message']}")
    counts = collections.Counter()
    for function, base in zip(functions, bases):
        kind, wrong = judge(function, found[base + function.read], base)
        counts[kind] += 1
        if wrong:
            problems.append(f"f at line {base + 1}: {wrong}")
    for problem in problems[:20]:
        print(problem)
    print(f"unassigned_fuzz: {a.programs} functions: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())) +
          f": {len(problems)} problems")
    sys.exit(1 if problems or not counts["note"] or not counts["assigned"] else 0)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Which method a call names where types implement several instances of one interface (type-system.md §21.4; ADR 0448).

usage: python3 tools/instances_fuzz.py --compiler out/ceesafec [--programs N] [--seed N] [--native N] [--keep DIR]

Each program has generic interfaces, some with supertraits, that all declare a method `m` whose signature says nothing of
the interface or its argument, so a wrong choice is no type error. Every impl's `m` returns a number of its own. Types
implement random instances, one by one or for every argument (`impl<E> I<E> for T`), and generic functions call through
bounds and call each other. The oracle, in Python, works out from the declarations alone which method each call names:
its number, or the diagnostic (N0265, N0267, N0268) where the rules give none. `check` must report exactly those lines;
without them the program must print the numbers, in the interpreter and, for the first N programs, built through C."""

import argparse
import json
import os
import random
import subprocess
import sys
import tempfile

ARGUMENTS = {"i32": 1, "u8": 2, "bool": 3, "Mark": 4}  # a type argument and its `code()`


class Program:
    def __init__(self, rnd):
        self.rnd = rnd
        self.supers = {}     # interface -> [(interface, "E" or a type)]
        self.numbers = {}    # (type, interface, argument) -> the number its m returns
        self.open = set()    # (type, interface) implemented for every argument
        self.functions = []  # (name, parameters, [(receiver bounds)], body)
        self.head, self.main, self.expected = [], [], []
        self.interfaces()
        self.types()
        self.generics()
        self.calls()

    # ---- declarations ----

    def interfaces(self):
        rnd = self.rnd
        for k in range(rnd.randint(2, 4)):
            earlier = list(self.supers)
            supers = []
            for _ in range(rnd.choice([0, 0, 1, 1, 2]) if earlier else 0):
                s = (rnd.choice(earlier), rnd.choice(["E", "E", *ARGUMENTS]))
                if s not in supers:
                    supers.append(s)
            self.supers[f"I{k}"] = supers
        for name, supers in self.supers.items():
            clause = ": " + " + ".join(f"{i}<{a}>" for i, a in supers) if supers else ""
            # The default calls this instance's own m, by the plain form where only one is in scope.
            alone = len({b for b in self.closure([(name, "E")])}) == 1
            own = "this.m()" if alone and rnd.random() < 0.7 else f"{name}<E>.m(this)"
            self.head += [f"interface {name}<E>{clause} {{", "    fn m(borrow this) -> i32;",
                          f"    fn d{name}(borrow this) -> i32 => {own} + 1000000;", "}"]
        self.head += ["interface Code { fn code() -> i32; }", "struct Mark { v: i32; }"]
        self.head += [f"impl Code for {t} {{ fn code() -> i32 => {n}; }}" for t, n in ARGUMENTS.items()]

    def closure(self, bounds):
        """The bounds and what they imply through supertraits, each once, in the order of the declarations."""
        out = []

        def add(bound):
            if bound in out:
                return
            out.append(bound)
            for i, a in self.supers[bound[0]]:
                add((i, bound[1] if a == "E" else a))
        for b in bounds:
            add(b)
        return out

    def types(self):
        rnd, number = self.rnd, 10
        for k in range(rnd.randint(2, 4)):
            t = f"T{k}"
            self.head.append(f"struct {t} {{}}")
            opened = []
            for i, supers in self.supers.items():
                if all(j in opened for j, _ in supers) and rnd.random() < 0.3:
                    opened.append(i)
                    self.open.add((t, i))
            wanted = [(i, rnd.choice(list(ARGUMENTS))) for i in self.supers for _ in range(rnd.choice([0, 1, 2, 3]))
                      if i not in opened]
            for i in opened:
                number += 10
                for a, n in ARGUMENTS.items():
                    self.numbers[t, i, a] = number + n
                self.head.append(f"impl<E: Code> {i}<E> for {t} {{ fn m(borrow this) -> i32 => {number} + E.code(); }}")
            impls = [b for b in self.closure(wanted) if b[0] not in opened]
            rnd.shuffle(impls)
            for i, a in impls:
                number += 10
                self.numbers[t, i, a] = number
                self.head.append(f"impl {i}<{a}> for {t} {{ fn m(borrow this) -> i32 => {number}; }}")
        self.names = [f"T{k}" for k in range(k + 1)]

    # ---- generic functions ----

    def generics(self):
        rnd = self.rnd
        for k in range(rnd.randint(2, 5)):
            letters = ["E", "F"][:rnd.randint(1, 2)]
            receivers = {}
            for x in ["X", "Y"][:rnd.randint(1, 2)]:
                receivers[x] = sorted({(rnd.choice(list(self.supers)), rnd.choice([*letters, *letters, "u8"]))
                                       for _ in range(rnd.randint(1, 2))})
            body = []
            for x, bounds in receivers.items():
                scope = self.closure(bounds)
                for i, a in scope:
                    r = rnd.random()
                    if len(scope) == 1 and r < 0.6:
                        body.append(("m", f"{x.lower()}.m()", x, i, a))
                    elif sum(1 for j, _ in scope if j == i) == 1 and r < 0.8:
                        body.append(("m", f"{i}.m({x.lower()})", x, i, a))
                    else:
                        body.append(("m", f"{i}<{a}>.m({x.lower()})", x, i, a))
                    if sum(1 for j, _ in scope if j == i) == 1 and rnd.random() < 0.4:
                        body.append(("d", f"{x.lower()}.d{i}()", x, i, a))
                for g in self.functions:
                    call = self.inner(g, x, scope, letters)
                    if call and rnd.random() < 0.7:
                        body.append(call)
            rnd.shuffle(body)
            self.functions.append((f"g{k}", letters, receivers, body))
        written = list(self.functions)
        rnd.shuffle(written)  # an instance may be asked for before its generic version is checked
        for name, letters, receivers, body in written:
            p = [f"{x}: Code" for x in letters] + [f"{x}: " + " + ".join(f"{i}<{a}>" for i, a in b)
                                                   for x, b in receivers.items()]
            arguments = ", ".join(f"{x.lower()}: borrow {x}" for x in receivers)
            self.head.append(f"fn {name}<{', '.join(p)}>({arguments}) {{")
            self.head += ["    " + (s[1] + ";" if s[0] == "call" else f"Console.writeLine({s[1]});") for s in body]
            self.head.append("}")

    def inner(self, g, x, scope, letters):
        """A call of generic function `g` that passes `x` for all its receivers, if x's bounds give what it needs."""
        name, theirs, receivers, _ = g
        for _ in range(6):
            given = {e: self.rnd.choice([*letters, *ARGUMENTS]) for e in theirs}
            if all((i, given.get(a, a)) in scope for bounds in receivers.values() for i, a in bounds):
                text = f"{name}<{', '.join([*(given[e] for e in theirs), *[x] * len(receivers)])}>" \
                       f"({', '.join([x.lower()] * len(receivers))})"
                return "call", text, g, given, x
        return None

    def run(self, g, given, receivers):
        """What a call of `g` prints, with its letters and receivers replaced by types."""
        out = []
        for s in g[3]:
            if s[0] == "call":
                _, _, inner, theirs, x = s
                out += self.run(inner, {e: given.get(a, a) for e, a in theirs.items()}, dict.fromkeys(inner[2], receivers[x]))
            else:
                _, _, x, i, a = s
                out.append(self.numbers[receivers[x], i, given.get(a, a)] + (1000000 if s[0] == "d" else 0))
        return out

    # ---- main ----

    def line(self, text, result):
        """A line of main: the numbers it prints, or the code of its diagnostic."""
        self.main.append(text)
        self.expected.append(result)

    def calls(self):
        rnd = self.rnd
        for t in self.names:
            self.line(f"let {t.lower()} = {t} {{}};", [])
        for _ in range(12):
            g = rnd.choice(self.functions)
            given = {e: rnd.choice(list(ARGUMENTS)) for e in g[1]}
            receivers = {x: rnd.choice(self.names) for x in g[2]}
            met = all((receivers[x], i, given.get(a, a)) in self.numbers for x, b in g[2].items() for i, a in b)
            self.line(f"{g[0]}<{', '.join([*given.values(), *receivers.values()])}>"
                      f"({', '.join(r.lower() for r in receivers.values())});",
                      self.run(g, given, receivers) if met else "N0268")
        for t in self.names:
            for i in self.supers:
                a = rnd.choice(list(ARGUMENTS))
                n = self.numbers.get((t, i, a))
                self.line(f"Console.writeLine({i}<{a}>.m({t.lower()}));", "N0268" if n is None else [n])
                if n is not None:
                    v = f"v{len(self.main)}"
                    self.line(f"let {v}: borrow dyn {i}<{a}> = borrow {t.lower()};", [])
                    for j, b in self.closure([(i, a)]):
                        self.line(f"Console.writeLine({j}<{b}>.m({v}));", [self.numbers[t, j, b]])
                    if len(self.closure([(i, a)])) == 1:
                        self.line(f"Console.writeLine({v}.m());", [n])
                    else:
                        self.line(f"Console.writeLine({v}.m());", "N0267")
                self.line(f"Console.writeLine({i}.m({t.lower()}));", self.without(t, [i]))
            self.line(f"Console.writeLine({t.lower()}.m());", self.without(t, list(self.supers)))

    def without(self, t, interfaces):
        """What a call on the concrete type `t` that names no instance gives: `t.m()`, or `I.m(t)`."""
        found = [(i, a) for i in interfaces for a in ARGUMENTS if (t, i, a) in self.numbers]
        if not found:
            return "N0268" if len(interfaces) == 1 else "N0200"
        if len({i for i, _ in found}) == 1 and (t, found[0][0]) in self.open:
            return "N0265"  # m does not mention the argument
        return [self.numbers[(t, *found[0])]] if len(found) == 1 else "N0267"

    def source(self, errors):
        """The program, and its line's number for each of main's lines that is in it."""
        lines, places = [*self.head, "fn main() {"], {}
        for k, text in enumerate(self.main):
            if errors or not isinstance(self.expected[k], str):
                lines.append("    " + text)
                places[len(lines)] = k
        return "\n".join([*lines, "}", ""]), places


def judge(compiler, program, work, name, native):
    path = os.path.join(work, name + ".cee")
    text, places = program.source(True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    p = subprocess.run([compiler, "check", "--diagnostics-format=json", path], capture_output=True, text=True, timeout=120)
    try:
        found = {(d["start"]["line"], d["code"]) for d in json.loads(p.stdout)["diagnostics"] if d["severity"] == "error"}
    except (ValueError, KeyError) as e:
        return [f"{name}: no document from check ({e}): {p.stderr[:300]}"]
    want = {(line, program.expected[k]) for line, k in places.items() if isinstance(program.expected[k], str)}
    problems = [f"{name}: line {n}: {c} {what}: {text.splitlines()[n - 1].strip()}"
                for what, some in (("missing", want - found), ("not expected", found - want)) for n, c in sorted(some)]
    if problems:
        return problems
    path = os.path.join(work, name + "-run.cee")
    with open(path, "w", encoding="utf-8") as f:
        f.write(program.source(False)[0])
    numbers = [str(n) for e in program.expected if not isinstance(e, str) for n in e]
    runs = [("interpreter", [compiler, "run", "--interp", path])]
    if native:
        binary = os.path.join(work, name + ".bin")
        b = subprocess.run([compiler, "build", "-o", binary, path], capture_output=True, text=True, timeout=300)
        if b.returncode != 0:
            return [f"{name}: the build failed: {b.stderr[:500]}"]
        runs.append(("native", [binary]))
    for how, command in runs:
        p = subprocess.run(command, capture_output=True, text=True, timeout=120)
        printed = p.stdout.split()
        if printed != numbers or p.returncode != 0:
            at = next((k for k, (a, b) in enumerate(zip(printed, numbers)) if a != b), min(len(printed), len(numbers)))
            problems.append(f"{name}: {how}: value {at} is {printed[at:at + 1]}, not {numbers[at:at + 1]} "
                            f"({p.returncode}) {p.stderr[:200]}")
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--programs", type=int, default=50)
    parser.add_argument("--seed", type=int, default=448)
    parser.add_argument("--native", type=int, default=5)
    parser.add_argument("--keep")
    o = parser.parse_args()
    problems, calls, refused = [], 0, 0
    with tempfile.TemporaryDirectory() as temporary:
        work = o.keep or temporary
        os.makedirs(work, exist_ok=True)
        for k in range(o.programs):
            program = Program(random.Random(f"{o.seed}:{k}"))
            calls += sum(len(e) for e in program.expected if not isinstance(e, str))
            refused += sum(1 for e in program.expected if isinstance(e, str))
            problems += judge(os.path.abspath(o.compiler), program, work, f"p{k}", k < o.native)
    for p in problems[:20]:
        print("  FAIL " + p)
    print(f"instances_fuzz: {o.programs} programs, {calls} calls and {refused} refusals, seed {o.seed}: "
          f"{len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

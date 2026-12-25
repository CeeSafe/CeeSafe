#!/usr/bin/env python3
"""Impls for the built-in types: which types have one, and which method a call runs (type-system.md §21.1; ADR 0449).

usage: python3 tools/built_in_impls_fuzz.py --compiler out/ceesafec [--programs N] [--seed N] [--native N] [--keep DIR]

Each program has a few interfaces that all declare `m`, with impls for vectors, optionals, results, arrays, stable
vectors and slot maps: generic ones, whose parameters are bounded by any of the interfaces or not at all, or one for a
single instance. Values of random types, nested up to three deep, are then called through the interface, a bound, a
generic function over the elements' type, `dyn` and directly; and a static function is called by the type alone, boxes
included. The oracle, in Python, has the impls and the values, and works out each number, or the diagnostic where a type
has no impl. The rest is as in tools/instances_fuzz.py: `check` must report those lines and no other, and without them
the program must print the numbers."""

import argparse
import os
import random
import sys
import tempfile

from instances_fuzz import judge

PLAIN = ["i32", "bool", "Mark"]
ONE = ["Vector", "Optional", "Array", "StableVector", "SlotMap"]


def text(t):
    """A type as CeeSafe writes it; a type is a name or a tuple of its constructor and arguments."""
    if isinstance(t, str):
        return t
    a = [text(x) for x in t[1:]]
    return {"Optional": f"{a[0]}?", "Array": f"[{a[0]}; 2]"}.get(t[0], f"{t[0]}<{', '.join(a)}>")


class Program:
    def __init__(self, rnd):
        self.rnd, self.number, self.names = rnd, 0, 0
        self.interfaces = [f"I{k}" for k in range(rnd.randint(1, 3))]
        self.plain, self.generic, self.single = {}, {}, {}
        self.head, self.main, self.expected = ["struct Mark { v: i32; }"], [], []
        impls = self.declare()
        functions = self.functions()
        rnd.shuffle(impls)
        rest = impls + functions
        if rnd.random() < 0.5:
            rnd.shuffle(rest)  # an impl may be written after what asks for it
        self.head += rest
        for _ in range(8):
            self.value(self.type(rnd.randint(1, 3)))

    def next(self):
        self.number += 1000
        return self.number

    def type(self, depth):
        rnd = self.rnd
        if depth == 0 or rnd.random() < 0.15:
            return rnd.choice(PLAIN)
        if rnd.random() < 0.15:
            return "Result", self.type(depth - 1), self.type(rnd.randint(0, depth - 1))
        return rnd.choice(ONE), self.type(depth - 1)

    # ---- impls ----

    def declare(self):
        rnd, out = self.rnd, []
        for i in self.interfaces:
            self.head.append(f"interface {i} {{ fn m(borrow this) -> i32; }}")
            for t in PLAIN:
                if rnd.random() < 0.6:
                    self.plain[t, i] = n = self.next()
                    out.append(f"impl {i} for {t} {{ fn m(borrow this) -> i32 => {n}; }}")
            for c in [*ONE, "Result"]:
                r = rnd.random()
                if r < 0.65:
                    out.append(self.generic_impl(c, i))
                elif r < 0.85:
                    t = (c, rnd.choice(PLAIN), "bool")[:3 if c == "Result" else 2]
                    self.single[t, i] = n = self.next()
                    out.append(f"impl {i} for {text(t)} {{ fn m(borrow this) -> i32 => {n}; }}")
        self.head.append("interface Made { fn made() -> i32; }")
        self.made = {}
        for t in PLAIN[:2]:
            self.made[t] = n = self.next()
            out.append(f"impl Made for {t} {{ fn made() -> i32 => {n}; }}")
        for c in [*ONE, "Result", "Box"]:
            if rnd.random() < 0.8:
                self.made[c] = n = self.next()
                p, target = self.target(c, ["Made", "Made"])
                calls = " + ".join([str(n), "T.made()", *(["E.made()"] if c == "Result" else [])])
                out.append(f"impl<{p}> Made for {target} {{ fn made() -> i32 => {calls}; }}")
        return out

    @staticmethod
    def target(c, bounds):
        p = [x + (f": {b}" if b else "") for x, b in zip("TE", bounds[:2 if c == "Result" else 1])]
        if c == "Array":
            p.append("const N: usize")
        return ", ".join(p), {"Optional": "T?", "Array": "[T; N]", "Result": "Result<T, E>"}.get(c, f"{c}<T>")

    def generic_impl(self, c, i):
        """A number, and the elements' own where the parameter has a bound."""
        n = self.next()
        bounds = [self.rnd.choice([None, i, i, *self.interfaces]) for _ in range(2)]
        self.generic[c, i] = n, bounds
        p, target = self.target(c, bounds)
        b = bounds[0]
        if c in ("Vector", "Array") and b:
            items = "this.view()" if c == "Vector" else "this[..]"
            body = f"{{ var n = {n}; for (x in {items}) {{ n += {b}.m(x); }} return n; }}"
        elif c == "Optional" and b:
            body = f"=> match (this) {{ Some(x) => {n} + {b}.m(x), null => {n} }};"
        elif c == "Result":
            arms = [f"{v}(x) => {n} + {b}.m(x)" if b else f"{v}(_) => {n}" for v, b in zip(("Ok", "Err"), bounds)]
            body = f"=> match (this) {{ {', '.join(arms)} }};"
        else:
            body = f"=> {n};"
        return f"impl<{p}> {i} for {target} {{ fn m(borrow this) -> i32 {body} }}"

    def has(self, t, i):
        if isinstance(t, str):
            return (t, i) in self.plain
        if (t[0], i) in self.generic:
            return all(b is None or self.has(a, b) for a, b in zip(t[1:], self.generic[t[0], i][1]))
        return (t, i) in self.single

    def result(self, t, items, i):
        """What `i`'s m returns for a value: `items` is a list of (type, items), an Ok's or Err's place first."""
        if isinstance(t, str):
            return self.plain[t, i]
        if (t[0], i) not in self.generic:
            return self.single[t, i]
        n, bounds = self.generic[t[0], i]
        if t[0] in ("StableVector", "SlotMap"):
            return n
        which = items[0] if t[0] == "Result" else 0
        inner = items[1:] if t[0] == "Result" else items
        return n + sum(self.result(*x, bounds[which]) for x in inner) if bounds[which] else n

    def static(self, t):
        """`Made`'s number for a type, or None."""
        name, inner = (t, ()) if isinstance(t, str) else (t[0], t[1:])
        parts = [self.made.get(name), *map(self.static, inner)]
        return None if None in parts else sum(parts)

    # ---- functions and calls ----

    def functions(self):
        out = ["fn made<T: Made>() -> i32 => T.made();"]
        self.over = set()
        for i in self.interfaces:
            out.append(f"fn g{i}<T: {i}>(t: borrow T) -> i32 => t.m();")
            n = self.generic.get(("Vector", i))
            if n and n[1][0] in (None, i):  # what `T: i` says is enough for a vector of T
                self.over.add(i)
                out.append(f"fn v{i}<T: {i}>(t: borrow Vector<T>) -> i32 => g{i}(t) + {i}.m(t);")
        return out

    def line(self, code, result):
        self.main.append(code)
        self.expected.append(result)

    def build(self, t):
        """Statements that make a value of `t`; its name and its items."""
        rnd = self.rnd
        self.names += 1
        x = f"x{self.names}"
        if isinstance(t, str):
            self.line(f"let {x}: {t} = {dict(i32='5', bool='true', Mark='Mark { v: 1 }')[t]};", [])
            return x, []
        c = t[0]
        if c == "Result":
            which = rnd.randint(0, 1)
            inner, items = self.build(t[1 + which])
            self.line(f"let {x}: {text(t)} = {('Ok', 'Err')[which]}({inner});", [])
            return x, [which, (t[1 + which], items)]
        count = {"Optional": rnd.randint(0, 1), "Array": 2}.get(c, rnd.randint(0, 2))
        parts = [self.build(t[1]) for _ in range(count)]
        if c == "Optional":
            self.line(f"let {x}: {text(t)} = {f'Some({parts[0][0]})' if parts else 'null'};", [])
        elif c == "Array":
            self.line(f"let {x}: {text(t)} = [{', '.join(p[0] for p in parts)}];", [])
        else:
            self.line(f"var {x} = {text(t)}.create();", [])
            for p in parts:
                self.line(f"let _ = {x}.{'insert' if c == 'SlotMap' else 'push'}({p[0]})!;", [])
        return x, [(t[1], p[1]) for p in parts]

    def value(self, t):
        rnd = self.rnd
        x, items = self.build(t)
        some = [i for i in self.interfaces if self.has(t, i)]
        order = list(self.interfaces)
        rnd.shuffle(order)

        def direct():
            code = "N0267" if some else "N0234" if t in ("i32", "bool") or t[0] in ("Optional", "Result") else "N0200"
            self.line(f"Console.writeLine({x}.m());", [self.result(t, items, some[0])] if len(some) == 1 else code)

        first = rnd.random() < 0.5  # the first to ask for the impl
        if first:
            direct()
        for i in order:
            n = self.result(t, items, i) if i in some else None
            ways = [f"{i}.m({x})", f"g{i}({x})"]
            rnd.shuffle(ways)
            for w in ways:
                self.line(f"Console.writeLine({w});", "N0268" if n is None else [n])
            if n is not None:
                self.line(f"let d{i}{x}: borrow dyn {i} = borrow {x};", [])
                self.line(f"Console.writeLine(d{i}{x}.m());", [n])
            if i in self.over and t[0] == "Vector" and self.has(t[1], i):
                self.line(f"Console.writeLine(v{i}({x}));", [2 * n])
        if not first:
            direct()
        boxed = ("Box", t) if rnd.random() < 0.4 else t
        n = self.static(boxed)
        self.line(f"Console.writeLine(made<{text(boxed)}>());", "N0268" if n is None else [n])

    def source(self, errors):
        lines, places = [*self.head, "fn main() {"], {}
        for k, code in enumerate(self.main):
            if errors or not isinstance(self.expected[k], str):
                lines.append("    " + code)
                places[len(lines)] = k
        return "\n".join([*lines, "}", ""]), places


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--programs", type=int, default=50)
    parser.add_argument("--seed", type=int, default=449)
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
    print(f"built_in_impls_fuzz: {o.programs} programs, {calls} calls and {refused} refusals, seed {o.seed}: "
          f"{len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

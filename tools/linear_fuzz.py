#!/usr/bin/env python3
"""Random programs against `@linear` (type-system.md §14.8; ADR 0443 §6): in an accepted program no linear value is dropped.

usage: python3 tools/linear_fuzz.py --compiler out/ceesafec [--programs N | --seconds S] [--seed N] [--jobs N] [--keep DIR]

Each program has functions that make, move, store, test and end values of a `@linear` struct, by themselves and in
optionals, results, enums, boxes and other `@linear` structs, through branches, loops, `defer` and early ways out. Mostly
they end what they own; now and then they forget to.

The compiler is asked about the program as written. The oracle is the same program with a `drop` block, which counts,
in the place of `@linear`: it runs once for every choice its branches can make (up to 64 of them, or 4096 when none of those drops a value in a program that was refused). A drop counted in a
program that was accepted is a hole in the check. A program refused with N0377 alone in which no choice counts one is a
strict refusal: the specification names what is not followed (a test kept in a `bool`), and `--strict` prints the others
so that they can be read. The program and its seed are kept."""

import argparse
import concurrent.futures
import os
import random
import re
import subprocess
import sys
import tempfile
import time

PRELUDE = '''static BITS: AtomicU64 = AtomicU64.constant(0);
static DROPS: AtomicU64 = AtomicU64.constant(0);
static ENDS: AtomicU64 = AtomicU64.constant(0);

fn chance() -> bool {
    let b = BITS.load();
    BITS.store(b / 2);
    return b % 2 == 1;
}

enum Bad {
    Now,
}

ATTRIBUTE
struct Tx {
    n: i32;
    v: Vector<i32>;

    fn commit(this) -> i32 {
        ENDS.store(ENDS.load() + 1);
        let Tx { n, v } = this;
        return n + truncate<i32>(v.length);
    }

    fn step(borrow mut this) -> Result<void, Bad> {
        this.n += 1;
        return if (chance()) Err(Bad.Now) else Ok();
    }
DROP
}

ATTRIBUTE
struct Two {
    a: Tx;
    b: Tx?;

    fn end(this) -> i32 {
        let Two { a, b } = this;
        if (b is Some(t)) {
            let _ = t.commit();
        }
        return a.commit();
    }
}

enum Either {
    One(Tx),
    Both(Tx, Tx),
    Neither,
}

fn make() -> Tx => Tx { n: 1, v: Vector<i32>.create() };
fn open() -> Result<Tx, Bad> => if (chance()) Err(Bad.Now) else Ok(make());
fn maybe() -> Tx? => if (chance()) null else Some(make());
fn fail() -> Result<void, Bad> => if (chance()) Err(Bad.Now) else Ok();
fn take(t: Tx) { let _ = t.commit(); }
fn pass(t: Tx) -> Tx => t;
fn takeMaybe(o: Tx?) { if (o is Some(t)) { take(t); } }
fn takeEither(e: Either) {
    match (e) {
        Either.One(t) => { take(t); }
        Either.Both(a, b) => { take(a); take(b); }
        Either.Neither => {}
    }
}
fn either() -> Either => if (chance()) Either.One(make()) else if (chance()) Either.Neither else Either.Both(make(), make());
'''

MAIN = '''
fn main() {
    for (choice in 0u64..64) {
        CALLS
    }
    Console.writeLine(DROPS.load());
}
'''


class Gen:
    def __init__(self, rng):
        self.rng = rng
        self.next = 0
        self.forget = rng.choice([0.0, 0.0, 0.02, 0.1])

    def name(self, k):
        self.next += 1
        return f"{k}{self.next}"

    def ends(self, name, kind, out, pad):
        """Statements that end the live value `name`."""
        r = self.rng
        x = self.name("x")
        if kind == "tx":
            out.append(pad + r.choice([f"take({name});", f"let _ = {name}.commit();", f"take(pass({name}));"]))
        elif kind == "box":
            out.append(pad + f"take({name});")
        elif kind == "two":
            if r.random() < 0.5:
                out.append(pad + f"let _ = {name}.end();")
            else:
                y = self.name("y")
                out.append(pad + f"let Two {{ a: var {x}, b: {y} }} = {name};")
                self.ends(x, "tx", out, pad)
                self.ends(y, "opt", out, pad)
        elif kind == "either":
            form = r.randrange(3)
            if form == 0:
                out.append(pad + f"takeEither({name});")
            elif form == 1:
                y = self.name("y")
                out.append(pad + f"match ({name}) {{ Either.One({x}) => {{ take({x}); }} "
                                 f"Either.Both({x}, {y}) => {{ take({y}); take({x}); }} Either.Neither => {{}} }}")
            else:
                out.append(pad + f"if (!({name} is Either.Neither)) {{ takeEither({name}); }}")
        elif kind == "opt":
            form = r.randrange(7)
            if form == 0:
                out.append(pad + f"if ({name} is Some({x})) {{ take({x}); }}")
            elif form == 1:
                out.append(pad + f"match ({name}) {{ Some({x}) => {{ take({x}); }} null => {{}} }}")
            elif form == 2:
                out.append(pad + f"take({name} ?? make());")
            elif form == 3:
                out.append(pad + f"if ({name} is Some(_)) {{ take({name}!); }}")
            elif form == 4:
                out.append(pad + f"if ({name}.isSome()) {{ take({name}!); }}")
            elif form == 5:
                out.append(pad + f"if ({name} is null) {{ }} else {{ takeMaybe({name}); }}")
            else:
                out.append(pad + f"takeMaybe({name});")
        elif kind == "res":
            form = r.randrange(5)
            if form == 0:
                out.append(pad + f"match ({name}) {{ Ok({x}) => {{ take({x}); }} Err(_) => {{}} }}")
            elif form == 1:
                out.append(pad + f"if ({name} is Ok({x})) {{ take({x}); }}")
            elif form == 2:
                out.append(pad + f"if (!({name} is Err(_))) {{ take({name}!); }}")
            elif form == 3:
                out.append(pad + f"takeMaybe({name}.ok());")
            else:
                out.append(pad + f"if ({name}.isOk()) {{ take({name}!); }}")

    def leave(self, live, out, pad, way):
        """A way out: end what is live there, mostly, and go."""
        for name, kind in reversed(list(live.items())):
            if self.rng.random() >= self.forget:
                self.ends(name, kind, out, pad)
        out.append(pad + way)

    def make(self, live, out, pad):
        r = self.rng
        kind = r.choice(["tx", "tx", "tx", "opt", "opt", "res", "two", "either", "box"])
        name = self.name("v")
        txs = [n for n, k in live.items() if k == "tx"]
        one = "make()"
        if txs and r.random() < 0.4:
            one = r.choice(txs)
            del live[one]
        value = {"tx": f"pass({one})", "opt": r.choice(["maybe()", f"Some({one})", "null"]), "res": r.choice(["open()", f"Ok({one})"]),
                 "two": f"Two {{ a: {one}, b: maybe() }}", "either": r.choice(["either()", f"Either.One({one})"]),
                 "box": f"Box.create({one})!"}[kind]
        if one != "make()" and one not in value:
            live[one] = "tx"
        of = {"tx": "Tx", "opt": "Tx?", "res": "Result<Tx, Bad>", "two": "Two", "either": "Either", "box": "Box<Tx>"}[kind]
        out.append(pad + f"var {name}: {of} = {value};")
        live[name] = kind

    def again(self, live, dead, out, pad):
        """A new value in a variable that was moved out of; or over one that was not, which is wrong."""
        r = self.rng
        pool = [(n, k) for n, k in dead.items() if k in ("tx", "opt", "res")]
        if live and r.random() < self.forget:
            pool = [(n, k) for n, k in live.items() if k in ("tx", "opt", "res")]
        if not pool:
            return
        name, kind = r.choice(pool)
        out.append(pad + f"{name} = " + {"tx": "make()", "opt": r.choice(["maybe()", "null", "Some(make())"]), "res": "open()"}[kind] + ";")
        dead.pop(name, None)
        live[name] = kind

    def block(self, live, dead, depth, loop, pad):
        """Statements; whether they fall through. `live` and `dead` are the outer variables' states, changed here. `loop` is
        what a `break` and a `continue` must have ended: the values made inside the loop, or None outside one."""
        r = self.rng
        out = []
        outer = set(live) | set(dead)
        for _ in range(r.randint(1, 5)):
            pick = r.random()
            if pick < 0.28:
                self.make(live, out, pad)
            elif pick < 0.36:
                self.again(live, dead, out, pad)
            elif pick < 0.52 and live:
                name = r.choice(list(live))
                kind = live.pop(name)
                self.ends(name, kind, out, pad)
                dead[name] = kind
            elif pick < 0.57 and any(k == "tx" for k in live.values()):
                name = r.choice([n for n, k in live.items() if k == "tx"])
                x = self.name("w")
                out.append(pad + f"let {x} = {name}.step();")
                if r.random() < 0.6:
                    inner = []
                    self.leave(live, inner, pad + "    ", "return Err(Bad.Now);")
                    out += [pad + f"if ({x} is Err(_)) {{"] + inner + [pad + "}"]
            elif pick < 0.61 and any(k == "tx" for k in live.values()):
                name = r.choice([n for n, k in live.items() if k == "tx"])
                if name not in outer:
                    out.append(pad + f"defer take({name});")
                    del live[name]
            elif pick < 0.66 and any(k in ("res", "opt") for k in live.values()):
                name = r.choice([n for n, k in live.items() if k in ("res", "opt")])
                kind = live.pop(name)
                x = self.name("t")
                inner = []
                self.leave(live, inner, pad + "    ", "return Err(Bad.Now);")
                pattern = f"Ok(var {x})" if kind == "res" else f"Some(var {x})"
                out += [pad + f"let {pattern} = {name} else {{"] + inner + [pad + "};"]
                dead[name] = kind
                live[x] = "tx"
            elif pick < 0.69:
                if not live or r.random() < self.forget:
                    out.append(pad + "fail()?;")
            elif pick < 0.71:
                if live and r.random() < 0.7:
                    out.append(pad + "if (ENDS.load() > 100000) { panic(\"no\"); }")
            elif depth > 0 and pick < 0.90:
                self.branch(live, dead, depth, loop, pad, out)
            elif depth > 0:
                self.loop(live, dead, depth, pad, out)
        if r.random() < 0.12:
            if loop is not None and r.random() < 0.6:
                self.leave({n: k for n, k in live.items() if n not in loop[0]}, out, pad, r.choice(["break;", "continue;"]))
                # what the loop's outside had must still be so at its head and its end
                for n in list(loop[0]):
                    if n not in live:
                        out.insert(len(out) - 1, pad + f"{n} = " + REMAKE[loop[0][n]] + ";")
            else:
                self.leave(live, out, pad, r.choice(["return Ok();", "return Err(Bad.Now);"]))
            return out, False
        for name in [n for n in live if n not in outer]:
            if r.random() >= self.forget:
                self.ends(name, live[name], out, pad)
            del live[name]
        for name in [n for n in dead if n not in outer]:
            del dead[name]
        return out, True

    def settle(self, states, blocks, pad):
        """After branches: a variable is live after them when it is so after each; else the branch that has it ends it."""
        falls = [i for i, s in enumerate(states) if s is not None]
        if not falls:
            return None
        live = dict(states[falls[0]][0])
        for i in falls[1:]:
            live = {n: k for n, k in live.items() if n in states[i][0]}
        dead = {}
        for i in falls:
            for n, k in states[i][0].items():
                if n not in live:
                    if self.rng.random() >= self.forget:
                        self.ends(n, k, blocks[i], pad + "    ")
                    dead[n] = k
            dead.update(states[i][1])
        return live, {n: k for n, k in dead.items() if n not in live}

    def branch(self, live, dead, depth, loop, pad, out):
        arms = 1 if self.rng.random() < 0.4 else 2
        states, blocks = [], []
        for _ in range(arms):
            l, d = dict(live), dict(dead)
            body, falls = self.block(l, d, depth - 1, loop, pad + "    ")
            blocks.append(body)
            states.append((l, d) if falls else None)
        if arms == 1:
            blocks.append([])
            states.append((dict(live), dict(dead)))
        after = self.settle(states, blocks, pad)
        out += [pad + "if (chance()) {"] + blocks[0] + ([pad + "} else {"] + blocks[1] if blocks[1] else []) + [pad + "}"]
        if after is None:
            live.clear()
            dead.clear()
            out.append(pad + "// not reached")
        else:
            live.clear()
            live.update(after[0])
            dead.clear()
            dead.update(after[1])

    def loop(self, live, dead, depth, pad, out):
        before = dict(live)
        l, d = dict(live), dict(dead)
        body, falls = self.block(l, d, depth - 1, (before,), pad + "    ")
        if falls:
            for n, k in before.items():  # as it was at the head
                if n not in l:
                    body.append(pad + "    " + f"{n} = " + REMAKE[k] + ";")
            for n, k in list(l.items()):
                if n not in before and self.rng.random() >= self.forget:
                    self.ends(n, k, body, pad + "    ")
        head = self.rng.choice([f"for (i{self.name('')} in 0..3) {{", "while (chance()) {"])
        out += [pad + head] + body + [pad + "}"]

    def function(self, k):
        live, dead = {}, {}
        parameters = []
        if self.rng.random() < 0.4:
            parameters = [(self.name("p"), kind) for kind in self.rng.sample(["tx", "opt", "either"], self.rng.randint(1, 2))]
        live.update(dict(parameters))
        body, falls = self.block(live, dead, 3, None, "    ")
        if falls:
            self.leave(live, body, "    ", "return Ok();")
        types = {"tx": "Tx", "opt": "Tx?", "either": "Either"}
        text = f"\nfn f{k}({', '.join(f'{n}: {types[t]}' for n, t in parameters)}) -> Result<void, Bad> {{\n"
        # a parameter is no `var`: one of the same name holds it
        for n, _ in parameters:
            text = text.replace(f"{n}:", f"{n}a:", 1)
            body.insert(0, f"    var {n} = {n}a;")
        call = ", ".join({"tx": "make()", "opt": "maybe()", "either": "either()"}[t] for _, t in parameters)
        return text + "\n".join(body) + "\n}\n", f"BITS.store(choice); let _ = f{k}({call});"


REMAKE = {"tx": "make()", "opt": "maybe()", "res": "open()", "two": "Two { a: make(), b: null }", "either": "either()",
          "box": "Box.create(make())!"}


def program(seed):
    rng = random.Random(seed)
    g = Gen(rng)
    parts = [g.function(k) for k in range(rng.randint(1, 2))]
    text = PRELUDE + "".join(p[0] for p in parts) + MAIN.replace("CALLS", "\n        ".join(p[1] for p in parts))
    linear = text.replace("ATTRIBUTE", "@linear").replace("DROP\n", "")
    counted = text.replace("ATTRIBUTE\nstruct Tx", "struct Tx").replace("ATTRIBUTE\n", "").replace(
        "DROP\n", "\n    drop { DROPS.store(DROPS.load() + 1); }\n")
    return linear, counted


def run(compiler, seed, keep):
    linear, counted = program(seed)
    with tempfile.TemporaryDirectory() as d:
        a, b = os.path.join(d, "linear.cee"), os.path.join(d, "counted.cee")
        open(a, "w").write(linear)
        open(b, "w").write(counted)
        said = subprocess.run([compiler, "check", a], capture_output=True, text=True, timeout=120)
        codes = set(re.findall(r"error\[(N\d+)\]", said.stdout + said.stderr))
        if said.returncode not in (0, 1) or (said.returncode == 1 and not codes):
            return seed, "crash", (said.stdout + said.stderr)[-300:], linear
        if codes - {"N0377"}:
            return seed, "other", ",".join(sorted(codes)), linear
        out = subprocess.run([compiler, "run", "--interp", b], capture_output=True, text=True, timeout=300)
        if out.returncode != 0:
            return seed, "norun", (out.stdout + out.stderr)[:300], counted
        drops = int(out.stdout.split()[-1])
        if codes and not drops:  # a mistake may be on a way that takes more choices
            open(b, "w").write(counted.replace("0u64..64", "0u64..4096"))
            out = subprocess.run([compiler, "run", "--interp", b], capture_output=True, text=True, timeout=600)
            drops = int(out.stdout.split()[-1]) if out.returncode == 0 else 0
        if codes:
            return seed, "refused" if drops else "strict", said.stdout + said.stderr, linear
        return seed, "hole" if drops else "accepted", str(drops), linear


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--compiler", required=True)
    p.add_argument("--programs", type=int, default=200)
    p.add_argument("--seconds", type=int)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    p.add_argument("--keep")
    p.add_argument("--strict", action="store_true")
    a = p.parse_args()
    if a.keep:
        os.makedirs(a.keep, exist_ok=True)
    counts, others, start, seed = {}, {}, time.time(), a.seed
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        while (time.time() - start < a.seconds) if a.seconds else (seed < a.seed + a.programs):
            batch = range(seed, seed + a.jobs * 4 if a.seconds else min(seed + a.jobs * 4, a.seed + a.programs))
            seed = batch.stop
            for s, kind, note, text in pool.map(lambda s: run(a.compiler, s, a.keep), batch):
                counts[kind] = counts.get(kind, 0) + 1
                if kind == "other":
                    others[note] = others.get(note, 0) + 1
                if a.keep and kind in ("hole", "crash", "norun", "strict"):
                    open(os.path.join(a.keep, f"{kind}-{s}.cee"), "w").write(text)
                if kind in ("hole", "crash", "norun") or (kind == "strict" and a.strict):
                    bad += kind in ("hole", "crash", "norun")
                    print(f"seed {s}: {kind}: {note.splitlines()[0] if note else ''}")
    print(f"linear_fuzz: {sum(counts.values())} programs: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())) +
          (f"; not used: {others}" if others else "") + f": {bad} problems")
    sys.exit(1 if bad or not counts.get("accepted") or not counts.get("refused") else 0)


if __name__ == "__main__":
    main()

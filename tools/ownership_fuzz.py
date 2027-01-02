#!/usr/bin/env python3
"""Random programs against the borrow checker (ownership.md §0, lifetimes.md): no accepted program may use freed memory,
and nothing may change behind a shared loan.

usage: python3 tools/ownership_fuzz.py --compiler out/ceesafec [--files N | --seconds S] [--seed N] [--jobs N]
                                       [--keep DIR] [--known] [--expect-holes]

Each program has owners (`String`, `Vector`, a struct of both), values that borrow from them (views, slices, structs
with a region, optionals, vectors of views, `borrow mut` fields, and those beside a view or a `String` that they may store), and random functions, methods, impls, generic functions
and closures that lend, keep, return, change, move and drop them. No program has `unsafe`.

A file has PARTS programs, since the interpreter takes a second to start; a seed is a file's. Most random programs are
wrong, and a wrong one tests little. So the checker says which lines it refuses, those lines are taken out, and it is
asked again, until it accepts what is left: a program at the edge of what it accepts. That program runs in the
interpreter, which knows what is live (intermediate-representation.md §5.2). Two things are a hole:
- an interpreter fault (exit status 70): freed, ended or uninitialised memory was used;
- "CHANGED": what an immutable variable borrows was hashed where the variable was made, and has another hash later. The
  interpreter does not track loans, and this finds a write behind a shared loan that stays inside live memory.

KNOWN has the holes that are known and not closed, one small program each. The generator leaves their forms out, since
every run would find them again; --known puts them in. Each is also checked by itself: when one is no longer a hole the
run fails, so that its entry, and the form that is left out, are taken away with the fix.

--expect-holes is the test of the fuzzer itself: it fails when no hole is found. Run it on a release that has one, such
as 0.95.120 (issue 76), 0.95.135 (ADR 0462 §2.1), 0.95.138 (ADR 0464), 0.95.141 (ADR 0471) or 0.95.142 (a borrow kept in a loop), or with --known.

Guards of a `RefCell` and a `Mutex`, and a lent `dyn` that stores, are generated only in the forms of `guarded`. A closure
and a `borrow mut dyn` that are called again after they stored are generated in the forms of `again` (ADR 0471). A
`borrow mut` taken in a loop and kept is generated in the forms of `kept`.

Not generated: async code but for one form of `again`, threads, `Rc`, `Arc`, `Cell`, boxes, enums of the program's own,
`defer`, C."""

import argparse
import collections
import concurrent.futures
import json
import os
import random
import subprocess
import sys
import tempfile
import time

PARTS = 16  # programs in one file: the interpreter takes a second to start
ROUNDS = 120

PRELUDE = '''
struct Owner {
    text: String;
    list: Vector<u64>;
}
struct Closing<region r> {
    body: borrow mut(r) String;
    drop { this.body.append(" and more, so that it moves to a larger room")!; }
}
struct Open1<region r> {
    body: borrow mut(r) String;
}
struct Within<region r> {
    inner: Closing<r>;
    count: u32;
}
struct View<region r> {
    text: StringView<r>;
}
struct Lent<region r> {
    owner: borrow(r) Owner;
}
struct Holder<region r> {
    list: borrow mut(r) Vector<u64>;
}
struct Editor<region r> {
    owner: borrow mut(r) Owner;
}
struct Sink<region r> {
    out: borrow mut(r) Vector<StringView<r>>;
}
struct Both<region r> {
    out: borrow mut(r) Vector<StringView<r>>;
    text: StringView<r>;
}
struct Reader<region r> { body: borrow mut(r) String; fn text(borrow this) -> StringView => this.body.view(); }
struct Closer<region r> {
    body: borrow mut(r) String;
    fn text(borrow this) -> StringView => this.body.view();
    drop { this.body.append(" and what its end adds, so that it moves to a larger room")!; }
}
struct Into<region r> {
    list: borrow mut(r) Vector<StringView<r>>;
}
interface PutAny<T> {
    fn put(borrow mut this, t: T);
}
impl<region r> PutAny<StringView<r>> for Into<r> {
    fn put(borrow mut this, t: StringView<r>) { this.list.push(t)!; }
}
struct Sent<region r> {
    to: borrow mut(r) dyn PutAny<StringView<r>>;
    body: borrow mut(r) String;
}
fn sendIt(s: Sent) { s.to.put(s.body.view()); }
fn sendOwn(s: Sent) {
    s.to.put("a literal");
    s.body.append("more")!;
}
struct Watch<region r> {
    out: borrow mut(r) Vector<StringView<r>>;
    read: borrow(r) CellRef<r, String>;
}
fn watchIt(w: Watch) { w.out.push(w.read.data().view())!; }
struct Watched<region r> {
    out: borrow mut(r) Vector<StringView<r>>;
    write: borrow mut(r) CellRefMut<r, String>;
}
fn writeIt(w: Watched) { w.out.push(w.write.data().view())!; }
struct Locked<region r> {
    out: borrow mut(r) Vector<StringView<r>>;
    lock: borrow mut(r) MutexGuard<r, String>;
}
fn lockIt(w: Locked) { w.out.push(w.lock.data().view())!; }
fn watchBy<region r>(a: Into<r>, g: borrow(r) CellRef<r, String>) { a.list.push(g.data().view())!; }
fn flushIt(b: Both) { b.out.push(b.text)!; }
struct Open<region r> {
    out: borrow mut(r) Vector<StringView<r>>;
    body: (borrow mut(r) String)?;
    more: Vector<borrow mut(r) String>;
}
struct Full<region r> {
    out: borrow mut(r) Vector<StringView<r>>;
    body: borrow mut(r) String;
}
struct Stable<region r> {
    keep: borrow(r) StableVector<StringView<r>>;
    text: StringView<r>;
}
interface Flush {
    fn flush(borrow mut this);
}
impl<region r> Flush for Both<r> {
    fn flush(borrow mut this) {
        let v = this.text;
        this.out.push(v)!;
    }
}
impl<region r> Flush for Stable<r> {
    fn flush(borrow mut this) {
        let v = this.text;
        let _ = this.keep.push(v)!;
    }
}
interface Source<T> {
    fn get(borrow this) -> T;
}
interface Keep<T> {
    fn keep(borrow mut this, v: T);
}
impl<region r> Keep<StringView<r>> for Both<r> {
    fn keep(borrow mut this, v: StringView<r>) {
        this.text = v;
    }
}
interface Named {
    fn name(borrow this) -> StringView;
}
impl Named for Owner {
    fn name(borrow this) -> StringView => this.text.view();
}
struct KeptIn<region r> {
    out: borrow mut(r) Vector<borrow mut(r) String>;
}
struct Again2<region r> {
    a: borrow mut(r) Vector<StringView<r>>;
    b: StringView<r>;
}
fn againJoin(t: Again2) { t.a.push(t.b)!; }
fn againNothing() {}
fn againRun(f: borrow mut fn()) { f(); }
fn againRun2(f: borrow mut fn()) { f(); f(); }
struct AgainJob<region r> {
    step: borrow mut(r) fn();
}
struct AgainW<region r> {
    keep: borrow mut(r) Vector<StringView<r>>;
    s: borrow mut(r) String;
}
interface AgainStep {
    fn go(borrow mut this);
    fn more(borrow mut this);
}
impl<region r> AgainStep for AgainW<r> {
    fn go(borrow mut this) { againJoin(Again2 { a: this.keep, b: this.s.view() }); }
    fn more(borrow mut this) { this.s.append(" and more, so that it moves to a larger room")!; }
}
fn againOne(d: borrow mut dyn AgainStep) { d.go(); }
fn againBoth(d: borrow mut dyn AgainStep) { d.go(); d.more(); d.go(); }
fn text(s: StringView) -> String {
    var t = String.create();
    t.append(s)!;
    return t;
}
fn makeList(n: u64) -> Vector<u64> {
    var v = Vector<u64>.create();
    v.push(n)!;
    v.push(n + 1)!;
    return v;
}
fn makeOwner(n: u64) -> Owner => Owner { text: text("an owner's text, long enough"), list: makeList(n) };
fn hashText(v: StringView) -> u64 {
    var h = 7u64;
    for (b in v.bytes()) {
        h = (h * 31 + (b as u64)) % 1000003;
    }
    return h;
}
fn hashItems(v: Slice<u64>) -> u64 {
    var h = 7u64;
    for (b in v) {
        h = (h * 31 + b % 1000) % 1000003;
    }
    return h;
}
fn hashOwner(o: borrow Owner) -> u64 => hashText(o.text.view()) + hashItems(o.list[..]);
fn hashAll(v: borrow Vector<StringView>) -> u64 {
    var h = 1u64;
    for (k in 0..v.length) {
        h += hashText(v[k]);
    }
    return h;
}
fn hashStable(v: borrow StableVector<StringView>) -> u64 {
    var h = 1u64;
    for (k in 0..v.length) {
        h += hashText(v[k]);
    }
    return h;
}
fn firstOf<region a>(v: borrow Vector<StringView<a>>) -> StringView<a> => if (v.length > 0) v[0] else "none";
fn setFirst(v: borrow mut Vector<u64>, n: u64) {
    if (v.length > 0) {
        v[0] = n;
    }
}
fn one() -> u64 => makeList(1)[0];
fn show(h: u64) {
    Console.writeLine(h);
}
fn eatText(s: String) {}
fn eatList(v: Vector<u64>) {}
fn eatOwner(o: Owner) {}
fn same<T>(v: T) -> T => v;
fn either<region a>(c: bool, x: StringView<a>, y: StringView<a>) -> StringView<a> => if (c) x else y;
'''

# What is known to be a hole and is not closed: a name, where it is written, and the program.
KNOWN = [
    ("a type parameter with two bounds", "ADR 0462 §1.3", '''interface Acc<T> { fn add(borrow mut this, v: T); }
interface Do { fn run(borrow mut this); }
struct D<region r> { out: SliceMut<r, StringView<r>>; have: StringView<r>; }
impl<region r> Acc<StringView<r>> for D<r> { fn add(borrow mut this, v: StringView<r>) { this.have = v; } }
impl<region r> Do for D<r> { fn run(borrow mut this) { this.out[0] = this.have; } }
fn go<X: Acc<StringView> + Do>(d: X) {
    let t = String.from("a local's text, long enough")!;
    var m = d;
    m.add(t.view());
    m.run();
}
fn main() {
    var keep = Vector<StringView>.create();
    keep.push("init")!;
    go<D>(D { out: keep.viewMut(), have: "x" });
    Console.writeLine(keep[0]);
}
'''),
    ("a value whose drop changes what its borrow mut refers to, overwritten while a view is live",
     "lifetimes.md §5, found by the third review of the loop rule; type-system.md §25.7 rule 6",
     '''struct Closing<region r> {
    s: borrow mut(r) String;
    drop { this.s.append(" closed, closed, closed, closed, closed, closed, closed")!; }
}

fn main() {
    var s = String.from("a local text, long enough to be on the heap")!;
    var t = String.create();
    var last = Closing { s: borrow mut s };
    let v = s.view();
    last = Closing { s: borrow mut t };
    Console.writeLine(v);
}
'''),
    ("a view got through a shared reference that a function made of its own handle, then the function called again",
     "ADR 0471 §8, its second review; ADR 0464 §10, the rules for plain types",
     '''struct Two<region r> { a: borrow mut(r) Vector<StringView<r>>; b: StringView<r>; }
fn join(t: Two) { t.a.push(t.b)!; }
fn local() -> String => String.from("a local text, long enough to be on the heap")!;
fn grow(s: borrow mut String) { s.append(" and more, and more, and more, and more, and more, and more, and more")!; }
struct W<region r> { keep: borrow mut(r) Vector<StringView<r>>; s: borrow mut(r) String; }
fn step(w: borrow mut W) {
    grow(w.s);
    join(Two { a: w.keep, b: w.s.view()[1..] });
}
fn main() {
    var s = local();
    var keep = Vector<StringView>.create();
    var w = W { keep: borrow mut keep, s: borrow mut s };
    step(mut w);
    step(mut w);
    Console.writeLine(keep[0]);
}
'''),
    ("a borrow mut dyn made of a type parameter's value, called again", "ADR 0471 §8, its review; ADR 0464 §2.5",
     '''struct Two<region r> { a: borrow mut(r) Vector<StringView<r>>; b: StringView<r>; }
fn join(t: Two) { t.a.push(t.b)!; }
fn local() -> String => String.from("a local text, long enough to be on the heap")!;
fn grow(s: borrow mut String) { s.append(" and more, and more, and more, and more, and more, and more, and more")!; }
interface Step { fn go(borrow mut this); }
struct W<region r> { keep: borrow mut(r) Vector<StringView<r>>; s: borrow mut(r) String; }
impl<region r> Step for W<r> { fn go(borrow mut this) { grow(this.s); join(Two { a: this.keep, b: this.s.view() }); } }
fn up<T: Step>(d: borrow mut T) -> borrow mut dyn Step => d;
fn main() {
    var s = local();
    var keep = Vector<StringView>.create();
    var w = W { keep: borrow mut keep, s: borrow mut s };
    let d = up(mut w);
    d.go();
    d.go();
    Console.writeLine(keep[0]);
}
'''),
    ("a bound's method called again in generic code, after it stored a loan of what it changes", "ADR 0471 §1.2, ADR 0464 §2.5",
     '''struct Two<region r> { a: borrow mut(r) Vector<StringView<r>>; b: StringView<r>; }
fn join(t: Two) { t.a.push(t.b)!; }
fn local() -> String => String.from("a local text, long enough to be on the heap")!;
struct W<region r> { keep: borrow mut(r) Vector<StringView<r>>; s: borrow mut(r) String; }
interface Step { fn go(borrow mut this); }
impl<region r> Step for W<r> {
    fn go(borrow mut this) {
        this.s.append(" and more, and more, and more, and more, and more, and more, and more")!;
        join(Two { a: this.keep, b: this.s.view() });
    }
}
fn both<T: Step>(d: borrow mut T) { d.go(); d.go(); }
fn main() {
    var s = local();
    var keep = Vector<StringView>.create();
    var w = W { keep: borrow mut keep, s: borrow mut s };
    both(mut w);
    Console.writeLine(keep[0]);
}
'''),
]

# Kinds: S String, L Vector<u64>, O Owner; s StringView, l a lent list, i Slice<u64>, o a lent owner, v View, e Lent,
# d a lent dyn Named, q StringView?; m a list lent to change, M an owner so, H Holder, E Editor, N a vector of views
# lent to change, W a View so, K Sink; A Vector<StringView>. What stores through itself (ADR 0464): P Both, Q Full,
# J Stable, D a lent dyn Flush; B StableVector<StringView>, b one that is lent.
TYPES = {
    "S": "String", "L": "Vector<u64>", "O": "Owner", "s": "StringView{r}", "i": "Slice<{c}u64>", "l": "borrow{p} Vector<u64>",
    "o": "borrow{p} Owner", "v": "View{r}", "e": "Lent{r}", "d": "borrow{p} dyn Named", "q": "StringView{r}?",
    "m": "borrow mut{p} Vector<u64>", "M": "borrow mut{p} Owner", "H": "Holder{r}", "E": "Editor{r}",
    "N": "borrow mut Vector<StringView{r}>", "W": "borrow mut View{r}", "K": "Sink{r}", "A": "Vector<StringView{r}>",
    "P": "Both{r}", "Q": "Full{r}", "J": "Stable{r}", "D": "borrow mut{p} dyn Flush", "B": "StableVector<StringView{r}>",
    "b": "borrow{p} StableVector<StringView{r}>",
}
HASH = {"s": "hashText({x})", "i": "hashItems({x})", "l": "hashItems({x}[..])", "o": "hashOwner({x})", "v": "hashText({x}.text)",
        "e": "hashOwner({x}.owner)", "d": "hashText({x}.name())", "q": 'hashText({x} ?? "none")'}
READ = dict(HASH, S="hashText({x}.view())", L="hashItems({x}[..])", O="hashOwner({x})", m="hashItems({x}[..])",
            M="hashOwner({x})", H="hashItems({x}.list[..])", E="hashOwner({x}.owner)", A="hashAll({x})", N="hashAll({x})",
            W="hashText({x}.text)", K="hashAll({x}.out)", P="hashAll({x}.out) + hashText({x}.text)",
            Q="hashAll({x}.out) + hashText({x}.body.view())", J="hashStable({x}.keep) + hashText({x}.text)", B="hashStable({x})",
            b="hashStable({x})")
FIELDS = {"View": [("s", "this.text")], "Lent": [("o", "this.owner")], "Holder": [("m", "this.list")], "Owner": [("O", "this")],
          "Editor": [("M", "this.owner")], "Sink": [("N", "this.out")], "Both": [("N", "this.out"), ("s", "this.text")],
          "Full": [("N", "this.out"), ("S", "this.body")], "Stable": [("b", "this.keep"), ("s", "this.text")]}


def type_of(kind, region=""):
    return TYPES[kind].format(r=f"<{region}>" if region else "", c=f"{region}, " if region else "", p=f"({region})" if region else "")


class Line:
    """One line; `others` are tried in its place, in order, before it is taken out."""

    def __init__(self, text, others=()):
        self.text, self.others = text, list(others)


class Block:
    """A line that ends in `{`, a body, and the line that closes it: taken out as a whole."""

    def __init__(self, head, body, tail="}"):
        self.head, self.body, self.tail = head, body, tail


def render(nodes, pad, out, where, parent):
    for n in list(nodes):
        where[len(out) + 1] = (n, parent)
        if isinstance(n, Line):
            out.append(pad + n.text)
        else:
            out.append(pad + n.head)
            render(n.body, pad + "    ", out, where, n.body)
            where[len(out) + 1] = (n, parent)
            out.append(pad + n.tail)


class Scope:
    def __init__(self, names, result=None):
        self.names, self.result = names, result  # names: [(kind, expression, whether it is a var)]

    def of(self, kinds):
        return [n for n in self.names if n[0] in kinds]


class Gen:
    def __init__(self, rng, known):
        self.r, self.known, self.next = rng, known, 0
        self.functions = []  # (call text, parameter kinds, result kind); `{0}` is the receiver of a method
        self.closures = rng.random() < 0.6
        self.stores = []  # the functions of `storing`: (name, (kind, how it is passed), call)

    def name(self, k):
        self.next += 1
        return f"{k}{self.next}"

    # Places and values

    def places(self, sc, kind, change=False):
        """Places that are a String, a list, an owner or a vector of views, as (place, is a reference). `change`: ones that
        might be changed."""
        found = [(x, x.startswith("this")) for k, x, var in sc.of(kind) if var or not change or x.startswith("this")]
        if kind == "O":
            found += [(x, True) for _, x, _ in sc.of("M")] + [(x + ".owner", True) for _, x, _ in sc.of("E")]
            if not change:
                found += [(x, True) for _, x, _ in sc.of("o")] + [(x + ".owner", True) for _, x, _ in sc.of("e")]
        elif kind == "L":
            found += [(x, True) for _, x, _ in sc.of("m")] + [(x + ".list", True) for _, x, _ in sc.of("H")]
            if not change:
                found += [(x, True) for _, x, _ in sc.of("l")]
        elif kind == "A":
            found += [(x, True) for _, x, _ in sc.of("N")] + [(x + ".out", True) for _, x, _ in sc.of("KPQ")]
        elif kind == "B":
            found += [(x, True) for _, x, _ in sc.of("b")] + [(x + ".keep", True) for _, x, _ in sc.of("J")]
        if kind == "S":
            found += [(x + ".body", True) for _, x, _ in sc.of("Q")]
        if kind in "SL":
            owners = self.places(sc, "O", change)
            self.r.shuffle(owners)
            found += [(o + (".text" if kind == "S" else ".list"), False) for o, _ in owners[:max(1, len(found) // 2)]]
        return found

    def place(self, sc, kind, change=False):
        found = self.places(sc, kind, change)
        return self.r.choice(found)[0] if found else None

    def lend(self, sc, kind, mutable=False):
        found = self.places(sc, kind, mutable)
        if not found:
            return None
        x, reference = self.r.choice(found)
        return x if reference else ("borrow mut " if mutable else "borrow ") + x

    def call(self, sc, kind, depth):
        """A call of a random function whose result is `kind` (None: any), or None."""
        some = [f for f in self.functions if kind is None or f[2] == kind]
        if not some or depth <= 0:
            return None
        text, parameters, _ = self.r.choice(some)
        values = [self.argument(sc, p, depth - 1) for p in parameters]
        return None if None in values else text.format(*values)

    def argument(self, sc, kind, depth):
        if kind in "mM" and self.r.random() < 0.7:
            p = self.place(sc, "L" if kind == "m" else "O", True)
            return p and "mut " + p
        if kind == "N":
            p = self.place(sc, "A")
            return p and "mut " + p
        if kind == "W":
            p = [x for k, x, _ in sc.of("vW")]
            return "mut " + self.r.choice(p) if p else None
        if kind.startswith("%"):  # one lent to change
            p = [x for k, x, var in sc.of(kind[1:]) if var]
            return "mut " + self.r.choice(p) if p else None
        if kind.startswith("&"):  # a receiver
            p = [x for k, x, _ in sc.of(kind[1:])]
            return self.r.choice(p) if p else None
        return self.value(sc, kind, depth)

    def value(self, sc, kind, depth=2):
        """An expression of the kind, or None where the scope has nothing to make one of."""
        r = self.r
        forms = [x for _, x, _ in sc.of(kind)] * 2

        def add(form, *parts):
            if None not in parts:
                forms.append(form.format(*parts))

        if kind == "S":
            return r.choice(forms + ['text("another text, also long enough")'])
        if kind == "L":
            return r.choice(forms + [f"makeList({r.randint(10, 99)})"])
        if kind == "O":
            return r.choice(forms + [f"makeOwner({r.randint(10, 99)})"])
        if kind in "AB":
            return "Vector<StringView>.create()" if kind == "A" else "StableVector<StringView>.create()"
        if depth > 0:
            for _ in range(2):
                c = self.call(sc, kind, depth)
                if c is not None:
                    forms.append(c)
        if kind == "s":
            add("{0}.view()", self.place(sc, "S"))
            add("{0}.view()", self.place(sc, "S"))
            add("{0}.name()", self.place(sc, "O"))
            for k, x, _ in sc.of("vWqdANK"):
                forms.append({"v": "{0}.text", "W": "{0}.text", "q": '({0} ?? "none")', "d": "{0}.name()", "A": "firstOf({0})",
                              "N": "firstOf({0})", "K": "firstOf({0}.out)"}[k].format(x))
            for k, x, _ in sc.of("g"):
                forms += [x + "()"] * 2
            if depth > 0:
                a, b = self.value(sc, "s", depth - 1), self.value(sc, "s", depth - 1)
                add("either({0}, {1}, {2})", r.choice(["true", "false"]), a, b)
                add("same<StringView>({0})", a)
                for k, x, _ in sc.of("v"):
                    forms.append(f"{x}.get()")
                for k, x, _ in sc.of("O" if self.lends else ""):
                    forms.append(f"{x}.get()")
            if not forms or r.random() < 0.05:
                forms.append('"constant"')
        elif kind == "i":
            add("{0}[..]", self.place(sc, "L"))
            add("{0}[..]", self.place(sc, "L"))
        elif kind == "l":
            add("{0}", self.lend(sc, "L"))
        elif kind in "od":
            add("{0}", self.lend(sc, "O"))
        elif kind == "v" and depth > 0:
            add("View {{ text: {0} }}", self.value(sc, "s", depth - 1))
        elif kind == "e" and depth > 0:
            add("Lent {{ owner: {0} }}", self.value(sc, "o", depth - 1))
        elif kind == "q" and depth > 0:
            add("Some({0})", self.value(sc, "s", depth - 1))
        elif kind == "m":
            add("{0}", self.lend(sc, "L", True))
        elif kind == "M":
            add("{0}", self.lend(sc, "O", True))
        elif kind == "H" and depth > 0:
            add("Holder {{ list: {0} }}", self.value(sc, "m", depth - 1))
        elif kind == "E" and depth > 0:
            add("Editor {{ owner: {0} }}", self.value(sc, "M", depth - 1))
        elif kind == "K":
            add("Sink {{ out: {0} }}", self.lend(sc, "A", True))
        elif kind == "P" and depth > 0:
            add("Both {{ out: {0}, text: {1} }}", self.lend(sc, "A", True), self.value(sc, "s", depth - 1))
        elif kind == "Q":
            add("Full {{ out: {0}, body: {1} }}", self.lend(sc, "A", True), self.lend(sc, "S", True))
        elif kind == "J" and depth > 0:
            add("Stable {{ keep: {0}, text: {1} }}", self.lend(sc, "B"), self.value(sc, "s", depth - 1))
        elif kind == "b":
            add("{0}", self.lend(sc, "B"))
        elif kind == "D":
            for _, x, var in sc.of("PJ"):
                if var:
                    forms.append("borrow mut " + x)
        if kind in "PQJvK" and depth > 1 and r.random() < 0.3:
            add("if ({0}) {1} else {2}", r.choice(["one() == 1", "one() == 2"]), self.value(sc, kind, 1), self.value(sc, kind, 1))
        return r.choice(forms) if forms else None

    # Statements

    def check(self, x, kind):
        return Line(f'if ({HASH[kind].format(x=x)} != {x}h) {{ Console.writeLine("CHANGED {x}"); }}')

    def bind(self, sc, kind, out, value=None):
        """A new variable. One that cannot change and borrows is hashed, and compared with its hash later."""
        value = value or self.value(sc, kind)
        if value is None:
            return
        variable = kind in "SLOAB" or (kind in "svqPQJ" and self.r.random() < 0.5)
        x = self.name("x")
        others = []
        for _ in range(2):
            other = self.value(sc, kind)
            if other is not None:
                others.append(f"{'var' if variable else 'let'} {x}: {type_of(kind)} = {other};")
        out.append(Line(f"{'var' if variable else 'let'} {x}: {type_of(kind)} = {value};", others))
        if kind in HASH and not variable:
            out.append(Line(f"let {x}h = {HASH[kind].format(x=x)};"))
        sc.names.append((kind, x, variable))

    def change(self, sc):
        """A statement that changes, stores, moves or drops, or None."""
        r = self.r
        pick = r.randrange(16)
        if pick <= 1:
            p = self.place(sc, "L", True)
            return p and r.choice([f"{p}.push({r.randint(100, 999)})!;", f"{p}.clear();", f"setFirst(mut {p}, {r.randint(100, 999)});",
                                   f"{p}.resize(50, 3)!;", f"{p} = makeList({r.randint(100, 999)});"])
        if pick == 2:
            p = self.place(sc, "S", True)
            return p and r.choice([f'{p}.append(" and more of it, so that it moves to a larger room")!;', f"{p}.clear();",
                                   f'{p} = text("a new text, long enough");'])
        if pick == 3:
            p = self.place(sc, "O", True)
            return p and f"{p} = makeOwner({r.randint(100, 999)});"
        if pick == 4:
            owned = sc.of("SLO")
            if not owned:
                return None
            k, x, _ = r.choice(owned)
            return {"S": "eatText", "L": "eatList", "O": "eatOwner"}[k] + f"({x});"
        if pick in (5, 6):
            p, v = self.place(sc, "A"), self.value(sc, "s")
            if p is None or v is None:
                return None
            forms = [f"{p}.push({v})!;", f"pushAny<StringView>(mut {p}, {v});", f"{p}.insert(0, {v})!;"]
            forms += [f"{p}.resize(3, {v})!;", f"{p}.viewMut().fill({v});"]
            other = self.place(sc, "A")
            if other != p:
                forms += [f"{p}.extend({other}[..])!;", f"swap(mut {p}, mut {other});",
                          f"if ({p}.length > 0 && {other}.length > 0) {{ {p}.viewMut()[0..1].copyFrom({other}[0..1]); }}"]
            return r.choice(forms)
        if pick in (7, 8):
            some = [n for n in sc.of("svqW") if n[2] or n[0] == "W"]
            if not some:
                return None
            k, x, _ = r.choice(some)
            if k in "vW" and r.random() < 0.7:
                v = self.value(sc, "s")
                forms = [f"{x}.text = {v};", f"{x}.keep({v});", f"keepAny<StringView, View>(mut {x}, {v});"]
                if v and r.random() < 0.3:
                    old = self.name("x")
                    sc.names.append(("v", old, False))
                    return f"let {old} = replace(mut {x}, View {{ text: {v} }});"
                return v and r.choice(forms)
            v = self.value(sc, "v" if k == "W" else k)
            return v and f"{x} = {v};"
        if pick == 9:
            some = [n for n in sc.of("H" "E" "K")]
            if not some:
                return None
            k, x, _ = r.choice(some)
            y = self.name("x")
            sc.names.append((k, y, False))
            return f"let {y}: {type_of(k)} = {x};"
        if pick == 12:
            p, v = self.place(sc, "B"), self.value(sc, "s")
            return p and v and f"let _ = {p}.push({v})!;"
        if pick == 13:
            some = [(k, x) for k, x, var in sc.of("PJD") if var or k == "D"]
            return some and r.choice(some)[1] + ".flush();"
        if pick == 14:
            some = [(k, x) for k, x, var in sc.of("PQJ") if var]
            if not some:
                return None
            k, x = r.choice(some)
            v = self.value(sc, "s" if k != "Q" and r.random() < 0.6 else k)
            return v and (f"{x}.text = {v};" if k != "Q" and "{" not in v else f"{x} = {v};")
        c = self.call(sc, None, 2)
        return c and (f"let _ = {c};" if r.random() < 0.6 else f"{c};")

    def disturb(self, sc, out, function=None):
        """A loan that a call returns, then changes of what the call was given, while the loan is still used."""
        r = self.r
        some = [f for f in self.functions if f[2] and f[2] in HASH and f[2] != "e"]
        if not some:
            return
        text, parameters, result = function or r.choice(some)
        values = [self.argument(sc, k, 1) for k in parameters]
        if None in values:
            return
        self.bind(sc, result, out, text.format(*values))
        x = sc.names[-1][1]
        given = {v.removeprefix("mut ").removeprefix("borrow ").removeprefix("mut ").split(".")[0].split("[")[0] for v in values}
        near = Scope([n for n in sc.names if n[1] in given])
        for _ in range(r.randint(1, 3)):
            c = self.change(near)
            if c and not c.startswith("let"):
                out.append(Line(c))
        out.append(self.check(x, result) if not sc.names[-1][2] else Line(f"show({READ[result].format(x=x)});"))

    def outlive(self, sc, out):
        """A call, or a store, that is given a loan of a local; what is left after the local is gone is read."""
        r = self.r
        inner = Scope(list(sc.names))
        body = []
        self.bind(inner, r.choice("SSLO"), body)
        x = inner.names[-1]
        near = Scope([x] + [n for n in sc.names if n[0] in "AvqsWNKPQJBbD" and (n[2] or n[0] in "WNKbD")] +
                     [n for n in sc.names if n[0] in "HEc"])
        for _ in range(r.randint(1, 3)):
            c = self.change(near)
            if c:
                body.append(Line(c))
        out.append(Block("if (true) {", body))
        for k, y, _ in near.names[1:]:
            if k in READ and r.random() < 0.6:
                out.append(Line(f"show({READ[k].format(x=y)});"))

    def storing(self):
        """A function that may store what its argument holds through what it holds (ADR 0464), in one of many ways."""
        r = self.r
        k = r.choice("PPQQJTTT")
        if k == "T":
            return self.taking()
        f, x, v = self.name("f"), self.name("x"), self.name("x")
        by = r.choice(["", "", "borrow mut "] if k != "J" else ["", "borrow ", "borrow mut "])
        ways = {"P": [[f"{x}.out.push({x}.text)!;"], [f"let {v} = {x}.text;", f"{x}.out.push({v})!;"],
                      [f"pushAny<StringView>(mut {x}.out, {x}.text);"], [f'{x}.out.push("a literal")!;']],
                "Q": [[f"{x}.out.push({x}.body.view())!;"], [f"let {v} = {x}.body.view();", f"{x}.out.push({v})!;"],
                      [f"pushAny<StringView>(mut {x}.out, {x}.body.view());"], [f'{x}.body.append("more")!;'],
                      [f"var {v} = Both {{ out: {x}.out, text: {x}.body.view() }};", f"{v}.flush();"]],
                "J": [[f"let {v} = {x}.text;", f"let _ = {x}.keep.push({v})!;"], [f"let _ = {x}.keep.push({x}.text)!;"]]}[k]
        if by == "" and k != "Q":
            ways.append([f"var {v} = {x};", f"{v}.flush();"])
            ways.append([f"var {v} = {x};", f"let {v}d: borrow mut dyn Flush = borrow mut {v};", f"{v}d.flush();"])
        if by == "borrow mut " and k != "Q":
            ways.append([f"{x}.flush();"])
        for text, parameters, mine in self.stores:
            if parameters == (k, by):
                ways.append([mine.format(("mut " if by == "borrow mut " else "") + x)])
        body = [Line(w) for w in r.choice(ways)]
        if r.random() < 0.25:
            body += [Line(w) for w in r.choice(ways)]
        if r.random() < 0.3:
            body = [Block("if (one() == 1) {", body)]
        self.stores.append((f, (k, by), f + "({0});"))
        self.functions.append((f + "({0})", ["&" + k if by == "borrow " else k] if by != "borrow mut " else ["%" + k], None))
        return Block(f"fn {f}({x}: {by}{type_of(k)}) {{", body)

    def taking(self):
        """A function that takes a handle out of its argument, stores a view of what that refers to, and may change it after."""
        r = self.r
        f, x, h = self.name("f"), self.name("x"), self.name("h")
        by = r.choice(["", "borrow mut "])
        first, x = ([], x) if by else ([f"var {x}v = {x};"], x + "v")
        got = r.choice([[f"let {h} = {x}.body.take()!;"], [f"let {h} = replace(mut {x}.body, null)!;"],
                        [f"{x}.more.push({x}.body.take()!)!;", f"let {h} = {x}.more.pop() ?? {{ return; }};"], [f"let {h}o = {x}.body.take();", f"let {h} = {h}o!;"],
                        [f"let {h}e = Reader {{ body: {x}.body.take()! }};", f"let {h} = {h}e.body;"]])
        kept = r.choice([[f"var {h}b = Both {{ out: {x}.out, text: {h}.view() }};", f"{h}b.flush();"],
                         [f"pushAny<StringView>(mut {x}.out, {h}.view());"], [f"{x}.out.push({h}.view())!;"],
                         [f"var {h}b = Both {{ out: {x}.out, text: {h}.view() }};", f"let {h}g = () => {{ {h}b.flush(); }};", f"{h}g();"],
                         [f'{h}.append("more")!;'], [f'{x}.out.push("a literal")!;']])
        then = r.choice([[], [], [f'{h}.append(" and more, so that it moves to a larger room")!;'], [f"{x}.body = Some({h});"],
                         [f"{x}.more.push({h})!;"], [f"{h}.clear();", f'{h}.append("other")!;']])
        self.stores.append((f, ("T", by), f + "({0});"))
        return Block(f"fn {f}({x if by else x[:-1]}: {by}Open) {{", [Line(w) for w in first] +
                     [Block(f"if ({x}.body.isNull()) {{", [Line("return;")])] + [Line(w) for w in got + kept + then])

    def guarded(self, sc, out):
        """A view that is got through a guard of a cell or a lock, or goes into a `borrow mut dyn`, stored by a call; then
        the guard ends, or the text changes, and what it was stored in is read (ADR 0464 §10, round 7)."""
        r = self.r
        form, whole_out, inside = r.choice("RWLS"), out, []
        given = form != "S" and r.random() < 0.5  # the cell or lock is a parameter: all of it in a function of its own
        if given:
            sc, out = Scope([]), inside
            self.bind(sc, "A", out)
        into = [x for q, x, var in sc.of("A")]
        if not into:
            return
        keep, t, g, h = r.choice(into), self.name("x"), self.name("g"), self.name("h")
        start = 'text("a local\'s text, long enough to be on the heap")'
        more = 'append(" and more, so that it moves to a larger room")!;'
        lent = f"out: borrow mut {keep}"
        if form == "S":
            made = Line(f"var {t} = {start};")
            body = [Line(f"var {h} = Into {{ list: borrow mut {keep} }};"),
                    Line(f"{r.choice(['sendIt', 'sendIt', 'sendOwn'])}(Sent {{ to: borrow mut {h}, body: borrow mut {t} }});")]
            after = [Line(f"{t}.{more}")]
        else:
            made = Line(f"let {t} = " + (f"Mutex<String>.create({start})!;" if form == "L" else f"RefCell<String>.create({start});"))
            take = {"R": "read", "W": "write", "L": "lock"}[form]
            whole = {"R": f"watchIt(Watch {{ {lent}, read: borrow {g} }});", "W": f"writeIt(Watched {{ {lent}, write: borrow mut {g} }});",
                     "L": f"lockIt(Locked {{ {lent}, lock: borrow mut {g} }});"}[form]
            ways = [[whole], [f"flushIt(Both {{ {lent}, text: {g}.data().view() }});"],
                    [f"let {g}d = {g}.data();", f"flushIt(Both {{ {lent}, text: {g}d.view() }});"],
                    [f"var {h} = Both {{ {lent}, text: {g}.data().view() }};", f"{h}.flush();"],
                    [f"watchBy(Into {{ list: borrow mut {keep} }}, {g});" if form == "R" else whole]]
            body = [Line(f"{'let' if form == 'R' else 'var'} {g} = {t}.{take}();")] + [Line(w) for w in r.choice(ways)]
            if r.random() < 0.3:  # the same in a closure, which holds the guard or a list of guards
                if form == "R" and r.random() < 0.5:
                    body = [Line(f"var {g}l = Vector<CellRef<String>>.create();"), Line(f"{g}l.push({t}.read())!;"),
                            Line(f"let {g}c = () => {{ flushIt(Both {{ {lent}, text: {g}l[0].data().view() }}); }};"), Line(f"{g}c();")]
                else:
                    body = body[:1] + [Block(f"let {g}c = () => {{", body[1:], "};"), Line(f"{g}c();")]
            if form != "R" and r.random() < 0.3:
                body.append(Line(f"{g}.data().{more}"))
            after = [Block("if (true) {", [Line(f"var {g}w = {t}.{'lock' if form == 'L' else 'write'}();"), Line(f"{g}w.data().{more}")])]
        ends = not given and r.random() < 0.4  # the text itself ends too
        if given:
            f = self.name("f")
            whole_out += [made, Line(f"{f}(borrow {t});")]
            self.apart.append(Block(f"fn {f}({t}: borrow {'Mutex' if form == 'L' else 'RefCell'}<String>) {{", inside))
        else:
            out += [] if ends else [made]
        out.append(Block("if (true) {", ([made] if ends else []) + body))
        out += [] if ends else after
        out.append(Line('let _ = text("fresh text that takes the room of the first one");'))
        out.append(Line(f"show({READ['A'].format(x=keep)});"))

    def through(self, sc, out):
        """A value that holds a handle and a view, made of a local, stored through itself; then the local ends or
        changes, and what it was stored in is read."""
        r = self.r
        if r.random() < 0.3:
            return self.guarded(sc, out)
        k = r.choice("PPQQJTT")
        if k == "T" and not any(q == "T" for _, (q, by), call in self.stores):
            k = "Q"
        into = [x for q, x, var in sc.of("B" if k == "J" else "A")]
        if not into:
            return
        keep = r.choice(into)
        t, x = self.name("x"), self.name("x")
        scoped = r.random() < 0.7
        seen = {"P": "text: {0}.view()", "Q": "body: borrow mut {0}", "J": "text: {0}.view()",
                "T": "body: Some(borrow mut {0}), more: Vector<borrow mut String>.create()"}[k]
        typ = "Open" if k == "T" else type_of(k)

        def make(of, view=None):
            handle = f"keep: borrow {keep}" if k == "J" else f"out: borrow mut {keep}"
            return {"P": "Both", "Q": "Full", "J": "Stable", "T": "Open"}[k] + " { " + handle + ", " + (view or seen.format(of)) + " }"

        local = Line(f'var {t} = text("a local\'s text, long enough to be on the heap");')
        body = [local] if scoped else []
        if not scoped:
            out.append(local)
        # The local is lent through a reference to it, which is then what changes it.
        by_reference = r.random() < 0.3
        owner = t
        if by_reference:
            t = self.name("r")
            body.append(Line(f"let {t} = borrow mut {owner};"))
        in_arena = k not in "QT" and r.random() < 0.2
        holder = None
        if k not in "QT" and not by_reference and r.random() < 0.3:  # the view is got through a value that holds a handle
            holder = self.name("h")
            body.append(Line(f"let {holder} = {r.choice(['Reader', 'Closer'])} {{ body: borrow mut {t} }};"))
            seen = f"text: {holder}.text()"
            if scoped and r.random() < 0.7:  # the holder ends, and the text it views does not
                out.append(body.pop(0))
        later = k not in "QT" and not holder and not in_arena and r.random() < 0.3
        value = make(t, 'text: "early"' if later else None)
        if r.random() < 0.25:
            other = make(t, 'text: "other"' if k not in "QT" else None)
            value = f"if (one() == {r.randint(1, 2)}) {value} else {other}" if r.random() < 0.5 else f"same<{typ}>({value})"
        if in_arena:
            body += [Line(f"let {x}a = Arena.create(SystemHeap {{}}, 256u64);"), Line(f"let {x} = {x}a.alloc({value})!;")]
        else:
            body.append(Line(f"var {x}: {typ} = {value};"))
        if later:
            body.append(Line(f"{x}.text = {t}.view();"))
        ways = []
        for _, (q, by), call in self.stores:
            if q == k:
                ways += [[call.format({"": x, "borrow ": x, "borrow mut ": "mut " + x}[by])]] * 2
        if in_arena:
            handle = "keep" if k == "J" else "out"
            again = make(t, f"text: {x}.text").replace(f"{handle}: borrow {keep}", f"{handle}: {x}.{handle}").replace(
                f"{handle}: borrow mut {keep}", f"{handle}: {x}.{handle}")
            ways = [[f"{x}.flush();"], [f"var {x}c = {again};", f"{x}c.flush();"]]
        elif k not in "QT":
            ways += [[f"{x}.flush();"], [f"let {x}d: borrow mut dyn Flush = borrow mut {x};", f"{x}d.flush();"],
                     [f"let {x}g = () => {{ {x}.flush(); }};", f"{x}g();"]]
        if not ways:
            return
        body += [Line(w) for w in r.choice(ways)]
        if holder and r.random() < 0.6:
            body.append(Line(f'{holder}.body.append(" and more, so that it moves to a larger room")!;'))
        elif not scoped or r.random() < 0.3:
            body.append(Line(r.choice([f'{t} = text("another text, as long as the first was");',
                                       f'{t}.append(" and more, so that it moves to a larger room")!;', f"eatText({owner});"])))
        out += [Block("if (true) {", body)] if scoped else body
        out.append(Line('let _ = text("fresh text that takes the room of the first one");'))
        out.append(Line(f"show({READ['B' if k == 'J' else 'A'].format(x=keep)});"))

    def read(self, sc):
        some = [n for n in sc.names if n[0] in READ]
        if not some:
            return None
        k, x, _ = self.r.choice(some[-8:])
        return Line(f"show({READ[k].format(x=x)});")

    def closure(self, sc, out):
        r = self.r
        g = self.name("g")
        pick = r.randrange(3)
        if pick == 0:
            v = self.value(sc, "s")
            if v is not None:
                out.append(Line(f"let {g} = () => {v};"))
                sc.names.append(("g", g, False))
        elif pick == 1:
            c = self.change(sc)
            if c and not c.startswith("let"):
                out.append(Block(f"let {g} = () => {{", [Line(c)], "};"))
                sc.names.append(("c", g, False))
        else:
            p = self.place(sc, "A")
            if p is not None:
                out.append(Block(f"let {g} = (y: StringView) => {{", [Line(f"{p}.push(y)!;")], "};"))
                sc.names.append(("p", g, False))

    def closing(self, out):
        """A view got through a value whose `drop` changes the text (lifetimes.md §5): the value ends, or is overwritten, and the
        view is read."""
        r = self.r
        t, v, w = self.name("t"), self.name("v"), self.name("w")
        kind = r.choice(["Closing", "Closing", "Within", "List", "Some", "Open1"])
        out += [Line(f'var {t} = text("a local\'s text, long enough to be on the heap");'), Line(f'var {v}: StringView = "early";')]
        closing = f"Closing {{ body: borrow mut {t} }}"
        if kind == "Some":
            body = [Line(f"let {w}: Closing? = Some({closing});"), Block(f"if ({w} is Some({w}i)) {{", [Line(f"{v} = {w}i.body.view();")])]
        else:
            made, seen = {"Closing": (closing, "body"), "Open1": (closing.replace("Closing", "Open1"), "body"),
                          "Within": (f"Within {{ inner: {closing}, count: 1 }}", "inner.body"),
                          "List": (None, None)}[kind]
            if kind == "List":
                body = [Line(f"var {w} = Vector<Closing>.create();"), Line(f"{w}.push({closing})!;"), Line(f"{v} = {w}[0].body.view();")]
            else:
                body = [Line(f"let {w} = {made};"), Line(f"{v} = {w}.{seen}.view();")]
        if r.random() < 0.3:
            body.append(Line(f"show(hashText({v}));"))
        out.append(Block("if (true) {", body))
        out.append(Line('let _ = text("fresh text that takes the room of the first one");'))
        out.append(Line(f"show(hashText({v}));"))

    def again(self, out):
        """A closure, or a method behind a `dyn`, that keeps a view of a text it changes, and is called once or again:
        by its name, in a loop, by a function it is given to, from a field, by another closure, by a library method
        (ADR 0471). With a struct and a known function too, where the second call was an error before. And an `async
        move` closure that keeps a view of a text it owns."""
        r = self.r
        s, keep, f, g, k = (self.name(x) for x in "tafgk")
        more = r.random() < 0.65
        grow = f'{s}.append(" and more, so that it moves to a larger room")!;'
        store = f"againJoin(Again2 {{ a: borrow mut {keep}, b: {s}.view() }});"
        literal = Line(f"let {f} = () => {{ {grow} {store} }};")
        body = [Line(f'var {s} = text("a local\'s text, long enough to be on the heap");'),
                Line(f"var {keep} = Vector<StringView>.create();")]
        way = r.choice(["name", "name", "loop", "run", "run", "direct", "field", "outer", "each", "mixed", "copy",
                        "either", "either", "dynlocal", "dynhelper", "dynhelper", "known", "owned", "views"])
        if way == "name":
            body += [literal, Line(f"{f}();")] + ([Line(f"{f}();")] if more else [])
        elif way == "loop":
            body += [literal, Block(f"for ({k} in 0..{2 if more else 1}) {{", [Line(f"{f}();")])]
        elif way == "run":
            body += [literal, Line(f"againRun{'2' if more else ''}({f});")]
        elif way == "direct":
            body.append(Line(f"againRun{'2' if more else ''}(() => {{ {grow} {store} }});"))
        elif way == "field":
            body += [literal, Line(f"let {g} = AgainJob {{ step: {f} }};"), Line(f"{g}.step();")] + ([Line(f"{g}.step();")] if more else [])
        elif way == "outer":
            body += [literal, Line(f"let {g} = () => {{ {f}(); {f'{f}(); ' if more else ''}}};"), Line(f"{g}();")]
        elif way == "each":
            body += [Line(f"var {g} = makeList({3 if more else 1});"), Line(f"{g}.forEach(({k}) => {{ {grow} {store} }});")]
        elif way == "mixed":
            body += [literal] + r.sample([Line(f"{f}();"), Line(f"againRun({f});")], 2)
        elif way == "either":  # the reference may be this closure or another thing: one that stores nothing, a function
            other = r.choice([f"let {k} = () => {{ }};", f"var {k}n = 0; let {k} = () => {{ {k}n += 1; }};", f"let {k} = againNothing;"])
            body += [literal, Line(other), Line(f"let {g}: borrow mut fn() = if (one() < 99) {f} else {k};"), Line(f"{g}();")]
            body += [Line(f"{g}();")] if more else []
        elif way == "copy":
            body += [literal, Line(f"{f}();"), Line(f"let {g} = {f};"), Line(f"{g}();")]
        elif way == "views":  # a view that the closure only holds: it may be called again
            body += [Line(f"let {g} = {s}.view();"), Line(f"againRun2(() => {{ againJoin(Again2 {{ a: borrow mut {keep}, b: {g} }}); }});")]
        elif way == "owned":
            h = self.name("f")
            self.apart.append(Block(f"async fn {h}() -> u64 {{", [
                Line("var keep = Vector<StringView>.create();"), Line("let k = borrow mut keep;"),
                Line('let t = text("a local\'s text, long enough to be on the heap");'),
                Line("let r: Result<void, AsyncError> = await Async.timeout(500, AsyncError.TimedOut, async move () => { againJoin(Again2 { a: k, b: t.view() }); return Ok(); });"),
                Line('let _ = text("fresh text that takes the room of the first one");'),
                Line("return if (keep.length > 0) hashText(keep[0]) else 0;")]))
            out.append(Line(f"show(Async.run({h}()));"))
            return
        else:
            w = self.name("w")
            body.append(Line(f"var {w} = AgainW {{ keep: borrow mut {keep}, s: borrow mut {s} }};"))
            if way == "dynlocal":
                body += [Line(f"let {g}: borrow mut dyn AgainStep = borrow mut {w};"), Line(f"{g}.go();")]
                body += [Line(f"{g}.more();"), Line(f"{g}.go();")] if more else []
            elif way == "dynhelper":
                body.append(Line(f"againBoth(mut {w});" if more else f"againOne(mut {w});"))
            else:
                body += [Line(f"{w}.go();")] + ([Line(f"{w}.more();"), Line(f"{w}.go();")] if more else [])
        body.append(Line(f"if ({keep}.length > 0) {{ show(hashText({keep}[0])); }}"))
        out.append(Block("if (true) {", body))

    def kept(self, out):
        """A `borrow mut` taken in a loop and kept in what outlives the round (lifetimes.md §5): by itself, in a struct, through
        a holder that is made in each round; and in a list of the round, which is no error."""
        r = self.r
        t, keep, k, v = (self.name(x) for x in "tavk")
        loop = r.choice([f"for ({k} in 0..2) {{", f"for ({k} in 0..2) {{", f"var {k} = 0; while ({k} < 2) {{"])
        step = [] if loop.startswith("for") else [Line(f"{k} += 1;")]
        way = r.choice(["plain", "plain", "struct", "through", "round", "handed", "handed"])
        body = [Line(f'var {t} = text("a local\'s text, long enough to be on the heap");')]
        grow = f'.append(" and more, so that it moves to a larger room")!;'
        if way == "struct":
            body += [Line(f"var {keep} = Vector<Open1>.create();"), Block(loop, [Line(f"{keep}.push(Open1 {{ body: borrow mut {t} }})!;")] + step),
                     Block(f"if ({keep}.length > 1) {{", [Line(f"let {v} = {keep}[0].body.view();"), Line(f"{keep}[1].body{grow}"), Line(f"show(hashText({v}));")])]
        elif way == "handed":  # the list goes into a local of the round and back
            take = r.choice([f"var {v}h = {keep};", f"var {v}h = replace(mut {keep}, Vector<borrow mut String>.create());"])
            body += [Line(f"var {keep} = Vector<borrow mut String>.create();"),
                     Block(loop, [Line(take), Line(f"{v}h.push(borrow mut {t})!;"), Line(f"{keep} = {v}h;")] + step),
                     Block(f"if ({keep}.length > 1) {{", [Line(f"let {v} = {keep}[0].view();"), Line(f"{keep}[1]{grow}"), Line(f"show(hashText({v}));")])]
        elif way == "round":
            body.append(Block(loop, [Line(f"var {keep} = Vector<borrow mut String>.create();"), Line(f"{keep}.push(borrow mut {t})!;"),
                                     Line(f"{keep}[0]{grow}"), Line(f"show(hashText({keep}[0].view()));")] + step))
        else:
            push = (f"{keep}.push(borrow mut {t})!;" if way == "plain" else f"let {v}h = KeptIn {{ out: borrow mut {keep} }}; {v}h.out.push(borrow mut {t})!;")
            body += [Line(f"var {keep} = Vector<borrow mut String>.create();"), Block(loop, [Line(push)] + step),
                     Block(f"if ({keep}.length > 1) {{", [Line(f"let {v} = {keep}[0].view();"), Line(f"{keep}[1]{grow}"), Line(f"show(hashText({v}));")])]
        out.append(Block("if (true) {", body))

    def statements(self, sc, count, depth):
        r, out = self.r, []
        first = len(sc.names)
        for _ in range(count):
            if r.random() < 0.03:
                self.closing(out)
            if r.random() < 0.04:
                self.kept(out)
            if r.random() < 0.05:
                self.again(out)
            pick = r.random()
            if pick < 0.08:
                self.disturb(sc, out)
            elif pick < 0.14:
                self.through(sc, out)
            elif pick < 0.22 and depth > 0:
                self.outlive(sc, out)
            elif pick < 0.48:
                self.bind(sc, r.choice("SLOAsssiillooveqqdmMHEKvsPQJBPQJD"), out)
            elif pick < 0.74:
                c = self.change(sc)
                if c:
                    out.append(Line(c))
            elif pick < 0.82:
                x = self.read(sc)
                if x:
                    out.append(x)
            elif pick < 0.88 and self.closures:
                self.closure(sc, out)
            elif pick < 0.92 and sc.of("cp"):
                k, x, _ = r.choice(sc.of("cp"))
                v = self.value(sc, "s")
                out.append(Line(f"{x}();" if k == "c" else f"{x}({v or chr(34) * 2});"))
            elif depth > 0:
                inner = Scope(list(sc.names), sc.result)
                body = self.statements(inner, r.randint(2, 5), depth - 1)
                out.append(Block(r.choice(["if (true) {", "if (true) {", f"for ({self.name('k')} in 0..2) {{"]), body))
        # What was made here is read again, in some order: what dangles is used, and what was changed is seen.
        mine = [n for n in (sc.names if depth == 2 else sc.names[first:]) if n[0] in READ]
        r.shuffle(mine)
        for k, x, variable in mine[:10]:
            if k in HASH and not variable and x.startswith("x"):
                out.append(self.check(x, k))
            else:
                out.append(Line(f"show({READ[k].format(x=x)});"))
        return out

    # Functions

    def body(self, names, result, count):
        sc = Scope(list(names), result)
        out = []
        for k, x, _ in names:
            if k in HASH and x.startswith("x"):
                out.append(Line(f"let {x}h = {HASH[k].format(x=x)};"))
        out += self.statements(sc, count, 1)
        if result:
            values = [v for v in (self.value(sc, result, 3) for _ in range(6)) if v is not None]
            if not values:
                return None
            out.append(Line(f"return {values[0]};", [f"return {v};" for v in values[1:]]))
        return out

    def signature(self, regions, count):
        kinds = "ssiilloovedqmmMNNWSLOHEKPPQQJbD"
        parameters = []
        for _ in range(count):
            k = self.r.choice(kinds)
            region = self.r.choice(regions + [""]) if k not in "SLO" else ""
            parameters.append((k, self.name("x"), region))
        return parameters

    def function(self):
        r = self.r
        regions = ["a", "b"][:r.randint(0, 2)]
        parameters = self.signature(regions, r.randint(1, 4))
        if not regions and sum(k not in "SLO" for k, _, _ in parameters) > 1:  # a result has to say which one it borrows from
            regions = ["a"]
            parameters = [(k, x, r.choice(["", "a"]) if k not in "SLO" else "") for k, x, _ in parameters]
        result = r.choice([None, None, "s", "s", "s", "i", "l", "o", "v", "e", "m", "M", "H", "q"])
        body = self.body([(k, x, False) for k, x, _ in parameters], result, r.randint(1, 5))
        if body is None:
            return None
        f = self.name("f")
        region = r.choice(regions) if regions else ""
        head = (f"fn {f}" + (f"<{', '.join('region ' + x for x in regions)}>" if regions else "") +
                f"({', '.join(f'{x}: {type_of(k, g)}' for k, x, g in parameters)})" +
                (f" -> {type_of(result, region)}" if result else "") + " {")
        self.functions.append((f"{f}({', '.join('{%d}' % n for n in range(len(parameters)))})", [k for k, _, _ in parameters], result))
        return Block(head, body)

    def method(self):
        r = self.r
        of = r.choice(["View", "Lent", "Holder", "Holder", "Editor", "Sink", "Owner", "Both", "Both", "Full", "Full", "Stable"])
        regions = [] if of == "Owner" else ["r"]
        parameters = self.signature(regions, r.randint(0, 2))
        result = r.choice([None, "s", "s", "i", "l", "l", "o", "v", "e", "m", "M", "q"])
        names = [(k, x, False) for k, x, _ in parameters] + FIELDS[of] * 2
        names = [n if len(n) == 3 else (*n, False) for n in names]
        body = self.body(names, result, r.randint(0, 3))
        if body is None:
            return None
        f = self.name("m")
        this = r.choice(["borrow this", "borrow mut this"])
        region = r.choice(regions * 3 + [""])
        head = (f"fn {f}({', '.join([this] + [f'{x}: {type_of(k, g)}' for k, x, g in parameters])})" +
                (f" -> {type_of(result, region)}" if result else "") + " {")
        kind = {"View": "v", "Lent": "e", "Holder": "H", "Editor": "E", "Sink": "K", "Owner": "O", "Both": "P", "Full": "Q",
                "Stable": "J"}[of]
        self.functions.append((f"{{0}}.{f}({', '.join('{%d}' % (n + 1) for n in range(len(parameters)))})",
                               ["&" + kind] + [k for k, _, _ in parameters], result))
        return Block(f"impl<region r> {of}<r> {{" if regions else f"impl {of} {{", [Block(head, body)])

    def generic(self):
        """Functions over any `T`: what a value of `T` may borrow, its type does not say (ADR 0131)."""
        r = self.r
        f = self.name("f")
        form = r.randrange(6 if self.known else 5)
        local = 'let t = text("a local\'s text, long enough");'
        if form == 0:  # an impl's result, through a bound
            by = r.choice(["", "borrow "])
            self.functions += [(f"{f}<StringView, View>({{0}})", ["v"], "s"), *([(f"{f}<StringView, Owner>({{0}})", ["O" if not by else "o"], "s")] if self.lends else [])]
            return Block(f"fn {f}<T, S: Source<T>>(s: {by}S) -> T {{", [Line("return s.get();")])
        if form == 1:  # a function value's result, of a local
            self.functions.append((f"{f}<StringView>((y: StringView) => y)", [], "s"))
            return Block(f"fn {f}<T>(g: fn(StringView) -> T) -> T {{", [Line(local), Line("return g(t.view());")])
        if form == 2:  # a store of a function value's result
            self.functions.append((f"{f}<StringView>({{0}}, (y: StringView) => y)", ["N"], None))
            return Block(f"fn {f}<T>(out: borrow mut Vector<T>, g: fn(StringView) -> T) {{", [Line(local), Line("out.push(g(t.view()))!;")])
        if form == 3:  # a function value that stores one argument through another
            self.functions.append((f"{f}(pushAny<StringView>, {{0}})", ["N"], None))
            return Block(f"fn {f}(g: fn(borrow mut Vector<StringView>, StringView), out: borrow mut Vector<StringView>) {{",
                         [Line(local), Line("g(mut out, t.view());")])
        if form == 5:  # two bounds of one type parameter (KNOWN)
            self.functions.append((f"{f}<Both>({{0}})", ["P"], None))
            return Block(f"fn {f}<K: Keep<StringView> + Flush>(k: K) {{", [Line(local), Line("var m = k;"), Line("m.keep(t.view());"), Line("m.flush();")])
        self.functions.append((f"{f}<StringView, View>({{0}}, {{1}})", ["W", "s"], None))
        return Block(f"fn {f}<T, K: Keep<T>>(k: borrow mut K, v: T) {{", [Line("k.keep(v);")])

    def program(self):
        """The nodes of one file: what the parts share, and each part's functions and its `part`."""
        r = self.r
        self.lends = r.random() < 0.15  # an impl that lends its own storage, which is an error since 0.42.1
        top = [Block("fn pushAny<T>(out: borrow mut Vector<T>, v: T) {", [Line("out.push(v)!;")]),
               Block("fn keepAny<T, K: Keep<T>>(k: borrow mut K, v: T) {", [Line("k.keep(v);")]),
               Block("impl<region r> Source<StringView<r>> for View<r> {",
                     [Block("fn get(borrow this) -> StringView<r> {", [Line("return this.text;")])]),
               Block("impl<region r> Keep<StringView<r>> for View<r> {",
                     [Block("fn keep(borrow mut this, v: StringView<r>) {", [Line("this.text = v;")])])]
        if self.lends:
            top.append(Block("impl Source<StringView> for Owner {",
                             [Block("fn get(borrow this) -> StringView {", [Line("return this.text.view();")])]))
        calls = []
        for part in range(PARTS):
            self.functions, self.stores, self.closures = [], [], r.random() < 0.6
            self.apart = []  # functions that `guarded` made
            for _ in range(r.randint(2, 5)):
                n = r.choice([self.function, self.function, self.method, self.method, self.generic, self.storing, self.storing])()
                if n is not None:
                    top.append(n)
            sc, body = Scope([]), []
            for k in r.sample("OSLA", 3):
                self.bind(sc, k, body)
            self.bind(sc, "s", body, '"init"')
            if r.random() < 0.7:
                self.bind(sc, r.choice("HEKvqPQJB"), body)
            # what the methods are called on, and each function's result while what it was given is changed
            for k in sorted({p[1:] for _, parameters, _ in self.functions for p in parameters if p.startswith("&")}):
                if not sc.of(k):
                    for owner in {"H": "L", "K": "A", "P": "A", "Q": "AS", "J": "B"}.get(k, "O"):
                        if not sc.of(owner) and k != owner:
                            self.bind(sc, owner, body)
                    self.bind(sc, k, body)
            for f in self.functions:
                if f[2] in HASH and r.random() < 0.7:
                    self.disturb(sc, body, f)
            if r.random() < 0.6:
                self.through(sc, body)
            body += self.statements(sc, r.randint(4, 9), 2)
            top += self.apart
            top.append(Block(f"fn part{part}() {{", body))
            calls.append(Line(f"part{part}();"))
        top.append(Block("fn main() {", calls))
        return top


def source(top):
    out, where = PRELUDE.strip("\n").split("\n"), {}
    render(top, "", out, where, top)
    return "\n".join(out) + "\n", where


def repair(lines, where, rng, hurry):
    """Takes out what the errors name. A type error is certain; of the ownership errors one may be there for another, so
    some are left for the next round. `hurry`: no other line is tried in the place of one that is wrong."""
    certain = [n for code, n in lines if code < "N0240"]
    chosen = certain or [n for _, n in lines if rng.random() < 0.6] or [lines[0][1]]
    changed = False
    for number in sorted(set(chosen), reverse=True):
        if number not in where:
            continue
        node, parent = where[number]
        if not any(n is node for n in parent):
            continue  # inside something that was taken out
        if isinstance(node, Line) and node.others and not hurry:
            node.text = node.others.pop(0)
        else:
            parent[:] = [n for n in parent if n is not node]
        changed = True
    return changed


def execute(compiler, path):
    """("hole" | "ran" | "panic" | "norun", what it said)."""
    out = subprocess.run([compiler, "run", "--interp", path], capture_output=True, text=True, errors="replace", timeout=120)
    if out.returncode == 70:
        return "hole", next((x for x in out.stderr.splitlines() if "fault" in x), out.stderr[-300:])
    if "CHANGED" in out.stdout:
        return "hole", next(x for x in out.stdout.splitlines() if "CHANGED" in x) + ": changed while it was lent"
    if out.returncode == 0:
        return "ran", ""
    return ("panic" if out.returncode == 134 else "norun"), out.stderr[-300:]


def errors_of(compiler, path):
    """The errors as (code, line), or None when the compiler itself failed, with what it said."""
    said = subprocess.run([compiler, "check", "--diagnostics-format=json", path], capture_output=True, text=True, errors="replace", timeout=120)
    try:
        found = json.loads(said.stdout)["diagnostics"]
    except (ValueError, KeyError):
        return None, f"exit {said.returncode}: " + (said.stderr or said.stdout)[-300:]
    if said.returncode not in (0, 1):
        return None, f"exit {said.returncode}: " + said.stderr[-300:]
    return [(d["code"], d["start"]["line"]) for d in found if d["severity"] == "error"], ""


def run(compiler, seed, known, reducing=False):
    """(seed, kind, note, program, refused codes, lines left)"""
    rng = random.Random(seed)
    top = Gen(rng, known).program()
    refused = collections.Counter()
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "p.cee")
        for turn in range(ROUNDS):
            text, where = source(top)
            with open(path, "w") as f:
                f.write(text)
            try:
                errors, said = errors_of(compiler, path)
                if errors is None:
                    return seed, "crash", said, text, refused
                if not errors:
                    kind, note = execute(compiler, path)
                    if kind == "hole" and reducing:
                        text = reduce(compiler, top, path)
                    return seed, kind, note, text, refused
            except subprocess.TimeoutExpired:
                return seed, "timeout", "120 seconds", text, refused
            refused.update({code for code, _ in errors})
            if not repair(errors, where, rng, turn > ROUNDS // 3):
                return seed, "stuck", str(errors[:3]), text, refused
        return seed, "unsettled", str(errors[:3]), text, refused


def reduce(compiler, top, path, seconds=180):
    """The program with everything taken out that the hole does not need."""
    start = time.time()

    def still():
        with open(path, "w") as f:
            f.write(source(top)[0])
        errors, _ = errors_of(compiler, path)
        return errors == [] and execute(compiler, path)[0] == "hole"

    def thin(nodes):
        """From the end, since what uses a name comes after it; and a block's body before its neighbours."""
        size = max(1, len(nodes) // 2)
        while size and time.time() - start < seconds:
            end = len(nodes)
            while end > 0 and time.time() - start < seconds:
                first = max(0, end - size)
                kept = nodes[first:end]
                del nodes[first:end]
                if not still():
                    nodes[first:first] = kept
                end = first
            size //= 2
        for n in reversed(nodes):
            if isinstance(n, Block):
                thin(n.body)

    try:
        thin(top[-1].body)  # `main`: which part it is
        for _ in range(2):
            thin(top)
    except subprocess.TimeoutExpired:
        pass
    return source(top)[0]


def known_holes(compiler):
    """The entries of KNOWN that are no longer holes."""
    closed = []
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "known.cee")
        for name, where, text in KNOWN:
            with open(path, "w") as f:
                f.write(text)
            errors, _ = errors_of(compiler, path)
            if errors or execute(compiler, path)[0] != "hole":
                closed.append(f"{name} ({where})")
    return closed


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--compiler", required=True)
    p.add_argument("--files", type=int, default=24)
    p.add_argument("--seconds", type=int)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    p.add_argument("--keep", help="write each file that is not right here; a hole's is reduced first")
    p.add_argument("--known", action="store_true", help="generate the forms of the known holes too")
    p.add_argument("--expect-holes", action="store_true", help="fail when no hole is found")
    a = p.parse_args()
    a.compiler = os.path.abspath(a.compiler)
    if a.keep:
        os.makedirs(a.keep, exist_ok=True)
    counts, refused, start, seed = collections.Counter(), collections.Counter(), time.time(), a.seed
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        while (time.time() - start < a.seconds) if a.seconds else (seed < a.seed + a.files):
            batch = range(seed, seed + a.jobs * 4 if a.seconds else min(seed + a.jobs * 4, a.seed + a.files))
            seed = batch.stop
            for s, kind, note, text, codes in pool.map(lambda s: run(a.compiler, s, a.known, bool(a.keep)), batch):
                counts[kind] += 1
                refused.update(codes)
                if kind != "ran":
                    print(f"seed {s}: {kind}: {' '.join(note.split())[:200]}")
                    if a.keep:
                        with open(os.path.join(a.keep, f"{kind}-{s}.cee"), "w") as f:
                            f.write(text)
    closed = [] if a.expect_holes else known_holes(a.compiler)
    for c in closed:
        print(f"no longer a hole: {c}: take it out of KNOWN, and generate its form without --known")
    ownership = sorted(c for c in refused if "N0240" <= c < "N0280")
    print(f"ownership_fuzz: {sum(counts.values())} files of {PARTS} programs: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())) +
          f"; ownership errors met on the way: {len(ownership)} codes" +
          ("" if a.expect_holes else f"; known holes still open: {len(KNOWN) - len(closed)}"))
    if a.expect_holes:
        sys.exit(0 if counts["hole"] else 1)
    bad = sum(v for k, v in counts.items() if k != "ran") + len(closed)
    sys.exit(1 if bad or not counts["ran"] or not ownership else 0)


if __name__ == "__main__":
    main()

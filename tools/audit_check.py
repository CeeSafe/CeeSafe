#!/usr/bin/env python3
"""`ceesafec audit` and the MCP server's ceesafe_audit (ADR 0434; spec/tooling.md §14).

1. Libraries: `audit --format json` on the files of lib/core, lib/kernel and lib/std gives the numbers
   tools/trust_count.py finds in the text by patterns: two counts made in different ways.
2. A package with a path dependency and a git dependency, each with some of what §14.1 lists: the counts, sources,
   places and `Safety:` texts written here by hand; test directories and test dependencies left out; every system's
   table listed; an unset $NAME printed as written, where `check` on the system it is for reports N0321.
3. No path of the machine: a copy of the package in another directory gives the same report and the same file.
4. --write and --check: nothing to report after --write, after a comment is added, with CRLF line ends, and after the
   git dependency's commit changes and its trusted code does not; status 1 and the line named after an `unsafe` block,
   a `@neverPanics(trusted)` claim, a C file, a link and `trusted = true` are added, and after a C file is replaced by
   another.
5. Statuses: a file that does not parse (1, with no summary), a lock that does not match (1), a C file that is not
   there, usage errors and a file that cannot be read (2).
6. ceesafe_audit answers the command's document, and takes a `files` entry in place of a source's text.

usage: python3 tools/audit_check.py --compiler out/ceesafec
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trust_count  # noqa: E402
from mcp_package_check import content, serve  # noqa: E402

ROOT = os.path.dirname(HERE)
GIT = ["git", "-c", "user.name=test", "-c", "user.email=test@localhost", "-c", "core.autocrlf=false"]

APP = """// unsafe { } in a comment, and "unsafe { }" in a string, are no code.
@header("one.h", "two.h")
extern "C" {
    @effects()
    fn quick(x: i32) -> i32;
    fn slow(x: i32) -> i32;
    static counter: i32;
}

/// Reads.
///
/// Safety: `p` points at an i32
/// that nobody writes.
unsafe fn readIt(p: *i32) -> i32 => p.read();

struct Holder {
    value: i32;

    /// Safety: C's function takes any number.
    drop {
        unsafe { slow(this.value); }
    }
}

/// Safety: C's function takes any number.
fn callIt() -> i32 {
    let text = "unsafe { }";
    let twice = unsafe { quick(1) };
    unsafe {
        let nested = unsafe { quick(2) };
        return nested + twice;
    }
}

fn main() {
    Console.writeLine(callIt());
}
"""
APP_MANIFEST = """[package]
name = "app"
version = "1.2.0"
c = ["c/one.c"]
tests = ["tests"]
lib-dirs = ["$CEESAFE_AUDIT_UNSET/lib"]

[target.macos]
frameworks = ["IOKit"]

[target.windows]
links = ["winusb"]
include-dirs = ["${CEESAFE_AUDIT_UNSET}/include"]

[dependencies]
near = { path = "../near" }
far = { git = "%s", branch = "main", dir = "pkg" }

[test-dependencies]
checker = { path = "../checker" }
"""
NEAR = """/// Its pointer is C's.
@threadSafe
public struct Handle {
    value: usize;

    /// Never panics: 100 is not 0.
    @neverPanics(trusted)
    drop {}
}

public fn plain() -> i32 => 1;

/// The first byte.
/// Never panics: `create`
/// is given one.
///
/// No more of it.
@neverPanics(trusted)
public fn first(s: Slice<u8>) -> u8 => s[0];

/// Checked, so not listed.
@neverPanics
public fn checked() -> i32 => 1;

extern "C" {
    @effects()
    @neverPanics
    fn abs(n: i32) -> i32;
}
"""
CLAIM = "/// Never panics: 1 is not 0.\n@neverPanics(trusted)\npublic fn claimed(n: i32) -> i32 => n / 1;\n"
FAR = "public fn far() -> i32 => 2;\n"
UNSAFE_FUNCTION = "/// Safety: a cast alone.\npublic fn more() -> i32 => unsafe { 3 };\n"


def write(path, text, newline="\n"):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline=newline) as f:
        f.write(text)


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


class Check:
    def __init__(self, compiler, work):
        self.compiler = compiler
        self.problems = []
        self.checks = 0
        self.environment = dict(os.environ, CEESAFE_HOME=os.path.join(work, "home"))
        self.environment.pop("CEESAFE_AUDIT_UNSET", None)

    def run(self, directory, *arguments):
        return subprocess.run([self.compiler, *arguments], cwd=directory, env=self.environment, capture_output=True,
                              text=True, encoding="utf-8", timeout=120)

    def that(self, what, holds, seen=""):
        self.checks += 1
        if not holds:
            self.problems.append(f"{what}: {str(seen)[:900]}")

    def same(self, what, got, want):
        self.that(what, got == want, f"{got!r}, not {want!r}")


def libraries(c):
    for name in ("core", "kernel", "std"):
        directory = os.path.join(ROOT, "lib", name)
        p = c.run(ROOT, "audit", "--format", "json", *trust_count.sources(directory, (".cee",)))
        if p.returncode != 0:
            c.that(f"lib/{name}", False, p.stderr)
            continue
        got = json.loads(p.stdout)["packages"][0]
        want = trust_count.count_library(directory)
        for ours, theirs in (("files", "files"), ("unsafeBlocks", "unsafe blocks"), ("unsafeFunctions", "unsafe fn"),
                             ("externBlocks", "extern blocks"), ("cFunctions", "extern functions"),
                             ("cFunctionsWithEffects", "with @effects"), ("threadSafeTypes", "@threadSafe"),
                             ("cFunctionsWithNeverPanics", "with @neverPanics"), ("neverPanicsClaims", "claims")):
            c.same(f"lib/{name}: {ours}", got[ours], want[theirs])
        # N0283 requires a `Safety:` line of each.
        bare = [s["name"] for s in got["sites"] if s["kind"].startswith("unsafe") and not s["safety"]]
        c.same(f"lib/{name}: unsafe code without a Safety: text", bare, [])
        bare = [s["name"] for s in got["sites"] if s["kind"] == "neverPanics" and not s["reason"]]
        c.same(f"lib/{name}: claims without a Never panics: text", bare, [])


def make(base, url):
    write(os.path.join(base, "app", "ceesafe.toml"), APP_MANIFEST % url)
    write(os.path.join(base, "app", "src", "main.cee"), APP)
    write(os.path.join(base, "app", "c", "one.c"), "int one;\n")
    write(os.path.join(base, "app", "tests", "t.cee"), UNSAFE_FUNCTION)
    write(os.path.join(base, "near", "ceesafe.toml"),
          '[package]\nname = "near"\nkind = "library"\ntrusted = true\nlinks = ["z"]\n')
    write(os.path.join(base, "near", "src", "lib.cee"), NEAR)
    write(os.path.join(base, "checker", "ceesafe.toml"), '[package]\nname = "checker"\nkind = "library"\n')
    write(os.path.join(base, "checker", "src", "lib.cee"), UNSAFE_FUNCTION)


def packages(c, work):
    base = os.path.join(work, "a")
    repository, remote = os.path.join(work, "repository"), os.path.join(work, "remote.git")
    url = remote.replace("\\", "/")

    def git(*arguments, cwd=repository):
        subprocess.run(GIT + list(arguments), cwd=cwd, check=True, capture_output=True)

    def push():
        git("add", "-A")
        git("commit", "-qm", "x")
        git("push", "-q", "origin", "HEAD:main")

    os.makedirs(remote)
    git("init", "-q", "--bare", cwd=remote)
    write(os.path.join(repository, "pkg", "ceesafe.toml"),
          '[package]\nname = "far"\nversion = "0.3.0"\nkind = "library"\n')
    write(os.path.join(repository, "pkg", "src", "lib.cee"), FAR)
    git("init", "-q")
    git("remote", "add", "origin", remote)
    push()
    make(base, url)
    app = os.path.join(base, "app")

    # `fetch` reads this system's tables, so the variable is set for it alone.
    def fetch(directory):
        c.environment["CEESAFE_AUDIT_UNSET"] = "/nowhere"
        p = c.run(directory, "fetch")
        del c.environment["CEESAFE_AUDIT_UNSET"]
        c.same("fetch", (p.returncode, p.stderr if p.returncode else ""), (0, ""))

    fetch(app)
    p = c.run(app, "check")
    c.that("`check` needs the variable (N0321)", p.returncode == 1 and "N0321" in p.stderr, p.stderr)
    p = c.run(app, "audit", "--format", "json")
    c.same("audit --format json", (p.returncode, p.stderr), (0, ""))
    if p.returncode != 0:
        return
    document = json.loads(p.stdout)
    c.same("the packages, the root and then the lock's order", [q["name"] for q in document["packages"]],
           ["app", "far", "near"])
    root, far, near = document["packages"]
    c.same("the root's counts",
           {k: root[k] for k in ("version", "source", "files", "trusted", "threadSafeTypes", "unsafeBlocks",
                                 "unsafeFunctions", "externBlocks", "cFunctions", "cFunctionsWithEffects", "cStatics",
                                 "headers", "cFiles")},
           {"version": "1.2.0", "source": None, "files": 1, "trusted": False, "threadSafeTypes": 0, "unsafeBlocks": 4,
            "unsafeFunctions": 1, "externBlocks": 1, "cFunctions": 2, "cFunctionsWithEffects": 1, "cStatics": 1,
            "headers": ["one.h", "two.h"], "cFiles": ["c/one.c"]})
    c.same("the root's tables, every system's, as written",
           [(m["table"], m["field"], m["values"]) for m in root["manifest"]],
           [(None, "lib-dirs", ["$CEESAFE_AUDIT_UNSET/lib"]), ("target.macos", "frameworks", ["IOKit"]),
            ("target.windows", "links", ["winusb"]),
            ("target.windows", "include-dirs", ["${CEESAFE_AUDIT_UNSET}/include"])])
    lines = APP.split("\n")

    def line(text, nth=0):
        return [k + 1 for k, t in enumerate(lines) if text in t][nth]

    number = "C's function takes any number."
    c.same("the root's places",
           [(s["kind"], s["file"], s["line"], s["name"], s.get("safety")) for s in root["sites"]],
           [("cFunction", "src/main.cee", line("fn quick"), "quick", None),
            ("cFunction", "src/main.cee", line("fn slow"), "slow", None),
            ("cStatic", "src/main.cee", line("static counter"), "counter", None),
            ("unsafeFunction", "src/main.cee", line("unsafe fn readIt"), "readIt",
             "`p` points at an i32\nthat nobody writes."),
            ("unsafeBlock", "src/main.cee", line("slow(this.value)"), "drop", number),
            ("unsafeBlock", "src/main.cee", line("let twice"), "callIt", number),
            ("unsafeBlock", "src/main.cee", line("    unsafe {", 1), "callIt", number),
            ("unsafeBlock", "src/main.cee", line("let nested"), "callIt", number)])
    c.same("which C functions state @effects",
           [s["effects"] for s in root["sites"] if s["kind"] == "cFunction"], [True, False])
    commit = subprocess.run(["git", "rev-parse", "HEAD"], cwd=repository, capture_output=True, text=True).stdout.strip()
    c.same("the git package's source",
           {k: far["source"][k] for k in ("kind", "location", "directory", "commit")},
           {"kind": "git", "location": url, "directory": "pkg", "commit": commit})
    c.that("the git package's hash", (far["source"]["hash"] or "").startswith("sha256:"), far["source"])
    c.same("the path package",
           (near["source"], near["trusted"], near["threadSafeTypes"], near["manifest"],
            [(s["kind"], s["file"], s["name"]) for s in near["sites"]]),
           ({"kind": "path", "location": "../near", "directory": None, "commit": None, "hash": None}, True, 1,
            [{"table": None, "field": "links", "values": ["z"]}],
            [("threadSafe", "near/src/lib.cee", "Handle"), ("neverPanics", "near/src/lib.cee", "drop"),
             ("neverPanics", "near/src/lib.cee", "first"), ("cFunction", "near/src/lib.cee", "abs")]))
    c.same("the path package's claims, and what it says of C",
           ([(s["line"], s["reason"]) for s in near["sites"] if s["kind"] == "neverPanics"], near["neverPanicsClaims"],
            near["cFunctionsWithNeverPanics"], [s["neverPanics"] for s in near["sites"] if s["kind"] == "cFunction"]),
           ([(8, "100 is not 0."), (19, "`create`\nis given one.")], 2, 1, [True]))

    # The text. The layout is ADR 0434 §2.1's.
    p = c.run(app, "audit")
    c.same("audit", p.stdout.split("ceesafec ")[0], f"""app 1.2.0 (this package)
  unsafe: 4 blocks, 1 unsafe fn
  C declarations: 2 functions in 1 block, 1 state @effects, 1 static
  C headers: one.h, two.h
  C files: 1
  lib-dirs: $CEESAFE_AUDIT_UNSET/lib
  [target.macos] frameworks: IOKit
  [target.windows] links: winusb
  [target.windows] include-dirs: ${{CEESAFE_AUDIT_UNSET}}/include

far 0.3.0 (git {url}, in pkg, commit {commit})
  no trusted code of its own

near (path ../near, no hash)
  trusted = true: 1 @threadSafe type
  @neverPanics(trusted): 2 claims
  C declarations: 1 function in 1 block, 1 state @effects, 1 state @neverPanics
  links: z

""")
    p = c.run(app, "audit", "--list")
    c.that("audit --list names a place, with its Safety: line's first line",
           f"    src/main.cee:{line('unsafe fn readIt')}: unsafe fn readIt; Safety: `p` points at an i32\n" in p.stdout
           and "\n    c/one.c\n" in p.stdout, p.stdout)
    c.that("audit --list names a claim, with its Never panics: line's first line",
           "    near/src/lib.cee:19: @neverPanics(trusted) first; Never panics: `create`\n" in p.stdout, p.stdout)
    c.that("no path of the machine", base not in p.stdout and base.replace("\\", "/") not in p.stdout, p.stdout)

    # The committed file.
    p = c.run(app, "audit", "--write", "ceesafe.audit")
    c.same("audit --write", (p.returncode, p.stdout, p.stderr), (0, "", ""))
    committed = read(os.path.join(app, "ceesafe.audit"))
    c.that("the file has no version and no commit",
           "1.2.0" not in committed and "0.3.0" not in committed and commit not in committed and "0.95" not in committed,
           committed)
    c.that("the file has the C files' paths", "\n    c/one.c\n" in committed, committed)

    other = os.path.join(work, "elsewhere", "b")
    shutil.copytree(base, other)
    there = os.path.join(other, "app")
    c.same("a copy in another directory: the report", c.run(there, "audit", "--list").stdout,
           c.run(app, "audit", "--list").stdout)

    def checked(what, status, *named):
        q = c.run(app, "audit", "--check", "ceesafe.audit")
        c.that(f"--check {what}: status {status}", q.returncode == status, q.stdout + q.stderr)
        for text in named:
            c.that(f"--check {what} names {text!r}", text in q.stderr, q.stderr)
        if status == 0:
            c.same(f"--check {what} prints nothing", q.stdout + q.stderr, "")

    def changed(path, before, after, what, status, *named):
        full = os.path.join(base, path)
        kept = read(full)
        assert before in kept, (path, before)
        write(full, kept.replace(before, after, 1))
        checked(what, status, *named)
        write(full, kept)

    checked("after --write", 0)
    write(os.path.join(app, "ceesafe.audit"), committed, newline="\r\n")
    checked("with CRLF line ends", 0)
    write(os.path.join(app, "ceesafe.audit"), committed)
    changed("near/src/lib.cee", "public fn", "// unsafe { }\npublic fn", "after a comment", 0)
    changed("near/src/lib.cee", "public fn plain", UNSAFE_FUNCTION + "public fn plain", "after an unsafe block", 1,
            "  near (path ../near, no hash)\n", "+   unsafe: 1 block, 0 unsafe fn\n")
    changed("near/src/lib.cee", "public fn plain", CLAIM + "public fn plain", "after a claim", 1,
            "-   @neverPanics(trusted): 2 claims\n", "+   @neverPanics(trusted): 3 claims\n")
    changed("near/ceesafe.toml", 'links = ["z"]', 'links = ["z", "ssl"]', "after a link", 1, "-   links: z\n",
            "+   links: z, ssl\n")
    changed("app/ceesafe.toml", 'version = "1.2.0"', "trusted = true", "after trusted = true", 1,
            "+   trusted = true: 0 @threadSafe types\n")
    write(os.path.join(app, "c", "two.c"), "int two;\n")
    changed("app/ceesafe.toml", '"c/one.c"', '"c/one.c", "c/two.c"', "after a C file", 1, "+     c/two.c\n")
    changed("app/ceesafe.toml", '"c/one.c"', '"c/two.c"', "after a C file replaced", 1, "-     c/one.c\n",
            "+     c/two.c\n")
    write(os.path.join(repository, "pkg", "src", "lib.cee"), FAR + "\npublic fn further() -> i32 => 3;\n")
    push()
    lock = read(os.path.join(app, "ceesafe.lock"))
    fetch(app)
    c.that("the git dependency's commit changed", read(os.path.join(app, "ceesafe.lock")) != lock, lock)
    checked("after a commit that brings no trusted code", 0)
    write(os.path.join(repository, "pkg", "src", "lib.cee"), FAR + UNSAFE_FUNCTION)
    push()
    fetch(app)
    checked("after a commit that brings an unsafe block", 1, f"  far (git {url}, in pkg)\n",
            "-   no trusted code of its own\n", "+   unsafe: 1 block, 0 unsafe fn\n")

    statuses(c, base, app, changed)
    mcp(c, app)


def statuses(c, base, app, changed):
    def gives(what, status, text, *arguments, cwd=app):
        p = c.run(cwd, "audit", *arguments)
        c.that(f"{what}: status {status} and {text!r}", p.returncode == status and text in p.stderr and p.stdout == "",
               (p.returncode, p.stdout, p.stderr))

    def broken(path, before, after, what, status, text):
        full = os.path.join(base, path)
        kept = read(full)
        write(full, kept.replace(before, after, 1))
        gives(what, status, text)
        write(full, kept)

    broken("near/src/lib.cee", "public fn plain()", "public fn plain(", "a dependency's file that does not parse", 1,
           "error[")
    broken("app/ceesafe.toml", '"../near"', '"../nearer"', "a lock that does not match", 1, "error[N032")
    broken("app/ceesafe.toml", "c/one.c", "c/none.c", "a C file that is not there", 2, "none.c")
    gives("an unknown option", 2, "unknown audit option '--deep'", "--deep")
    gives("--write without a file", 2, "--write needs a value", "--write")
    gives("another format", 2, "'xml'", "--format", "xml")
    gives("--write and --check", 2, "one of --write and --check", "--write", "a", "--check", "b")
    gives("--check with --list", 2, "not with --list", "--check", "ceesafe.audit", "--list")
    gives("--list with --format json", 2, "not with --list", "--list", "--format", "json")
    gives("a file to check that is not there", 2, "cannot read 'none.audit'", "--check", "none.audit")
    empty = os.path.join(base, "empty")
    os.makedirs(empty)
    gives("no package", 2, "no ceesafe.toml here or above", cwd=empty)
    p = c.run(app, "audit", "src/main.cee")
    c.that("files given alone", p.returncode == 0 and p.stdout.startswith("the files given\n  unsafe: 4 blocks"),
           p.stdout + p.stderr)
    p = c.run(app, "audit", "--help")
    c.that("--help says what audit is not", p.returncode == 0 and "Not a search for known vulnerabilities" in p.stdout,
           p.stdout[:200])


def mcp(c, app):
    command = json.loads(c.run(app, "audit", "--format", "json").stdout)
    kept = os.environ.get("CEESAFE_HOME")
    os.environ["CEESAFE_HOME"] = c.environment["CEESAFE_HOME"]  # serve() starts the server with this environment
    try:
        answers = serve(c.compiler, app, [
            ("ceesafe_audit", {"package": "."}),
            ("ceesafe_audit", {"package": ".", "files": [{"path": "src/main.cee", "text": UNSAFE_FUNCTION}]}),
            ("ceesafe_audit", {"files": [{"path": "x.cee", "text": UNSAFE_FUNCTION}]}),
            ("ceesafe_audit", {"package": ".", "files": [{"path": "src/none.cee", "text": ""}]}),
            ("ceesafe_audit", {"package": ".", "paths": ["src/main.cee"]}),
            ("ceesafe_audit", {"files": [{"path": "x.cee", "text": "fn ("}]}),
        ])
    finally:
        if kept is None:
            del os.environ["CEESAFE_HOME"]
        else:
            os.environ["CEESAFE_HOME"] = kept
    c.same("ceesafe_audit answers the command's document", content(answers[0]), (command, False))
    overlaid, _ = content(answers[1])
    c.same("ceesafe_audit with a source replaced", overlaid["packages"][0]["unsafeBlocks"], 1)
    alone, _ = content(answers[2])
    c.same("ceesafe_audit on files", (alone["packages"][0]["name"], alone["packages"][0]["unsafeBlocks"]), (None, 1))
    c.that("a file that is no source is a tool error", content(answers[3])[1] is True, answers[3])
    c.that("package with paths is InvalidParams", answers[4].get("error", {}).get("code") == -32602, answers[4])
    c.that("a file that does not parse is a tool error", content(answers[5])[1] is True, answers[5])


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--compiler", required=True)
    compiler = os.path.abspath(parser.parse_args().compiler)
    with tempfile.TemporaryDirectory(prefix="ceesafe-audit-") as work:
        c = Check(compiler, os.path.realpath(work))
        libraries(c)
        packages(c, os.path.realpath(work))
    for problem in c.problems:
        print("FAIL " + problem)
    print(f"audit_check: {c.checks} checks, {len(c.problems)} problems")
    return 1 if c.problems else 0


if __name__ == "__main__":
    sys.exit(main())

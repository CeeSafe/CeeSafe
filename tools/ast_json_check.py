#!/usr/bin/env python3
"""The syntax tree as JSON (ADR 0393, tooling.md §13): `parse --dump-ast=json` checked against the specification.

1. Every parse-pass and run-pass program of the corpus, and the files of tests/astjson/: the output is one line of
   valid JSON, version 1, one file object per file with `file`, `role` and `tree`; every node's `kind` is in one of
   tooling.md §13's tables, with exactly that row's members, in its order, after `kind` and `span`.
2. Positions, worked out here from the file's bytes and not from the compiler: each span's line, UTF-16 column and
   byte offset (tests/astjson/positions.cee has tabs, CRLF line ends and characters outside the BMP); the unit spans
   the whole file.
3. Doc comments, worked out here from the text: for each node with a `doc` member that starts its line, the `///`
   lines above it (blank lines between them kept in the run, any other comment or code ending it).
   tests/astjson/docs.cee has one on every kind of declaration that takes one; tests/astjson/forms.cee has the kinds
   the corpus lacks.
4. A file with a syntax error: `"tree": null`, its diagnostic in `diagnostics`, exit status 1; `--dump-ast json` is
   the same option, and `--dump-ast` alone is still the S-expressions.
5. In a package: `package` and `role` (a file of tests/ is `"test"`).

usage: python3 tools/ast_json_check.py --compiler out/ceesafec
"""

import argparse
import glob
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))


def tables():
    """{kind: [members]} from tooling.md §13."""
    text = open(os.path.join(ROOT, "spec", "tooling.md"), encoding="utf-8").read()
    section = text[text.index("## 13. The syntax tree as JSON"):]
    section = section[:section.find("\n## ")]  # the sections after it have tables of their own; -1 drops a last newline
    kinds = {}
    for line in section.splitlines():
        if not line.startswith("| `"):
            continue
        cells = line.split("|")
        names = re.findall(r"`(\w+)`", cells[1])
        members = re.sub(r"\([^()]*\)", "", cells[2])
        found = [m for m in re.findall(r"`(\w+)`", members)]
        for name in names:
            kinds[name] = found
    return kinds


def positions(data):
    """A function from byte offset to (line, UTF-16 column), as tooling.md §13 counts them."""
    starts = [0]
    i = 0
    while i < len(data):
        if data[i] == 0x0D:
            if i + 1 < len(data) and data[i + 1] == 0x0A:
                i += 1
            starts.append(i + 1)
        elif data[i] == 0x0A:
            starts.append(i + 1)
        i += 1

    def at(offset):
        line = max(k for k in range(len(starts)) if starts[k] <= offset)
        text = data[starts[line]:offset].decode("utf-8", errors="replace")
        units = sum(2 if ord(c) > 0xFFFF else 1 for c in text)
        return line + 1, units + 1
    return at


def expected_doc(data, offset):
    """The doc comment above a declaration that starts its line at byte `offset`, or None; False if it does not
    start its line (not checked)."""
    line_start = max(data.rfind(b"\n", 0, offset), data.rfind(b"\r", 0, offset)) + 1
    if data[line_start:offset].strip(b" \t") != b"":
        return False
    lines = re.split(rb"\r\n|\r|\n", data[:line_start])
    if lines and lines[-1] == b"":
        lines.pop()
    run = []
    for line in reversed(lines):
        stripped = line.strip(b" \t\x0c")
        if stripped == b"":
            continue
        if stripped.startswith(b"///") and not stripped.startswith(b"////"):
            run.append(stripped[3:].lstrip(b" \t").decode("utf-8"))
            continue
        break
    if not run:
        return None
    return "\n".join(reversed(run))


def walk(node, visit):
    if isinstance(node, dict):
        if "kind" in node:
            visit(node)
        for value in node.values():
            walk(value, visit)
    elif isinstance(node, list):
        for value in node:
            walk(value, visit)


def check_document(stdout, paths, kinds, problems, label):
    lines = stdout.strip().split("\n")
    if len(lines) != 1:
        problems.append(f"{label}: {len(lines)} lines of output, not one")
        return None
    try:
        document = json.loads(lines[0])
    except ValueError as e:
        problems.append(f"{label}: not JSON: {e}")
        return None
    if list(document) != ["version", "files", "diagnostics"] or document["version"] != 1:
        problems.append(f"{label}: document members {list(document)} version {document.get('version')}")
        return None
    if len(document["files"]) != len(paths):
        problems.append(f"{label}: {len(document['files'])} files for {len(paths)}")
        return None
    for entry, path in zip(document["files"], paths):
        check_file(entry, path, kinds, problems)
    return document


def check_file(entry, path, kinds, problems):
    name = os.path.relpath(path, ROOT)
    if [k for k in entry if k != "package"] != ["file", "role", "tree"]:
        problems.append(f"{name}: file members {list(entry)}")
        return
    tree = entry["tree"]
    if tree is None:
        problems.append(f"{name}: no tree")
        return
    data = open(path, "rb").read()
    if data.startswith(b"\xef\xbb\xbf"):
        data = data[3:]
    at = positions(data)
    count = [0, 0]

    def check_position(p, where):
        if list(p) != ["line", "column", "offset"]:
            problems.append(f"{name}: {where}: position members {list(p)}")
            return
        if not 0 <= p["offset"] <= len(data) or (p["line"], p["column"]) != at(p["offset"]):
            problems.append(f"{name}: {where}: {p} is not {at(p['offset']) if 0 <= p['offset'] <= len(data) else '?'}")

    def visit(node):
        count[0] += 1
        kind = node["kind"]
        if kind not in kinds:
            problems.append(f"{name}: kind {kind!r} is not in tooling.md §13")
            return
        members = list(node)
        if members != ["kind", "span"] + kinds[kind]:
            problems.append(f"{name}: {kind}: members {members[2:]}, not {kinds[kind]}")
        span = node.get("span")
        if span is None:
            if kind != "wildcardPattern":
                problems.append(f"{name}: {kind} without a span")
        else:
            check_position(span["start"], kind)
            check_position(span["end"], kind)
            if span["start"]["offset"] > span["end"]["offset"]:
                problems.append(f"{name}: {kind}: span ends before it starts")
        for member in ("nameSpan", "variableSpan"):
            if isinstance(node.get(member), dict):
                check_position(node[member]["start"], kind + "." + member)
                check_position(node[member]["end"], kind + "." + member)
        if "doc" in node and span is not None:
            starts = [span["start"]["offset"]] + [a["span"]["start"]["offset"] for a in node.get("attributes", [])]
            want = expected_doc(data, min(starts))
            if want is not False:
                count[1] += 1
                if node["doc"] != want:
                    problems.append(f"{name}: {kind} {node.get('name')!r}: doc {node['doc']!r}, not {want!r}")

    walk(tree, visit)
    if tree["kind"] != "unit" or tree["span"]["start"]["offset"] != 0 or tree["span"]["end"]["offset"] != len(data):
        problems.append(f"{name}: the unit does not span the file")
    return count


def run(argv, cwd=None):
    return subprocess.run(argv, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    args = parser.parse_args()
    compiler = os.path.abspath(args.compiler)
    kinds = tables()
    problems = []
    corpus = os.path.join(ROOT, "tests", "reference", "tests", "corpus")
    here = os.path.join(ROOT, "tests", "astjson")
    files = sorted(glob.glob(os.path.join(corpus, "parse-pass", "*.cee")) +
                   glob.glob(os.path.join(corpus, "run-pass", "*.cee")))
    files += [os.path.join(here, n) for n in ("docs.cee", "positions.cee", "forms.cee")]
    seen = set()

    # 1-3. The corpus's programs, a hundred files a run.
    for k in range(0, len(files), 100):
        chunk = files[k:k + 100]
        p = run([compiler, "parse", "--dump-ast=json"] + chunk)
        if p.returncode != 0:
            problems.append(f"files {k}..: exit {p.returncode} {p.stderr[-300:]!r}")
            continue
        document = check_document(p.stdout, chunk, kinds, problems, f"files {k}..")
        if document:
            walk([f["tree"] for f in document["files"]], lambda n: seen.add(n["kind"]))
    unseen = sorted(set(kinds) - seen - {"missingType", "error"})
    if unseen:
        problems.append(f"kinds of tooling.md §13 no file produced: {unseen}")

    # 3. The doc comments of tests/astjson/docs.cee, by name, as written there.
    p = run([compiler, "parse", "--dump-ast=json", os.path.join(here, "docs.cee")])
    docs = {}
    try:
        walk(json.loads(p.stdout)["files"][0]["tree"],
             lambda n: docs.setdefault(f"{n['kind']} {n.get('name')}", n.get("doc", "-")))
    except (ValueError, KeyError, IndexError, TypeError):
        problems.append(f"docs.cee: {p.stdout[:300]!r}")
    for key, want in (("struct Point", "A point.\n\nIts two coordinates."), ("field x", "Across."),
                      ("field y", None), ("function length", "Its length."), ("enum Shape", "A shape."),
                      ("variant Circle", "Round."), ("interface Area", "Has an area."),
                      ("function area", "The area."), ("const LIMIT", "The most."),
                      ("static counter", "Counts."), ("function main", None), ("impl None", "Area of a point."),
                      ("associatedType Unit", "Its unit."), ("drop None", "Says goodbye.")):
        if docs.get(key, "missing") != want:
            problems.append(f"docs.cee: {key}: doc {docs.get(key, 'missing')!r}, not {want!r}")

    # 4. A syntax error.
    with tempfile.TemporaryDirectory(prefix="ceesafe-astjson-") as work:
        broken = os.path.join(work, "broken.cee")
        with open(broken, "w", encoding="utf-8") as f:
            f.write("fn main() {\n    let x = ;\n}\n")
        good = os.path.join(work, "good.cee")
        with open(good, "w", encoding="utf-8") as f:
            f.write("fn main() {}\n")
        for option in (["--dump-ast=json"], ["--dump-ast", "json"]):
            p = run([compiler, "parse"] + option + [good, broken])
            try:
                document = json.loads(p.stdout)
                trees = [f["tree"] is None for f in document["files"]]
                codes = [d["code"] for d in document["diagnostics"]]
            except (ValueError, KeyError, TypeError):
                trees, codes = None, None
            if p.returncode != 1 or trees != [False, True] or not codes or p.stderr.strip():
                problems.append(f"syntax error {option}: exit {p.returncode}, trees null {trees}, codes {codes}, "
                                f"stderr {p.stderr[:200]!r}")
        p = run([compiler, "parse", "--dump-ast", good])
        if p.returncode != 0 or not p.stdout.startswith("(unit"):
            problems.append(f"--dump-ast alone: {p.returncode} {p.stdout[:100]!r}")

        # 5. A package: its name, and the role of a file of tests/.
        package = os.path.join(work, "app")
        os.makedirs(os.path.join(package, "src"))
        os.makedirs(os.path.join(package, "tests"))
        with open(os.path.join(package, "ceesafe.toml"), "w", encoding="utf-8") as f:
            f.write('[package]\nname = "app"\n')
        with open(os.path.join(package, "src", "main.cee"), "w", encoding="utf-8") as f:
            f.write("fn main() {}\n")
        with open(os.path.join(package, "tests", "main_test.cee"), "w", encoding="utf-8") as f:
            f.write("@test\nfn works() {}\n")
        p = run([compiler, "fetch"], package)
        p = run([compiler, "parse", "--dump-ast=json"], package)
        try:
            found = [(f["file"].replace("\\", "/"), f.get("package"), f["role"]) for f in json.loads(p.stdout)["files"]]
        except (ValueError, KeyError, TypeError):
            found = p.stdout[:300] + p.stderr[:300]
        if not isinstance(found, list) or ("src/main.cee", "app", "source") not in [
                (f[0][f[0].find("src/"):], f[1], f[2]) for f in found]:
            problems.append(f"package: {found!r}")
        elif any(f[0].endswith("main_test.cee") and f[2] != "test" for f in found):
            problems.append(f"package: a test file's role: {found!r}")

    print(f"ast_json_check: {len(files)} files, {len(kinds)} kinds; {len(problems)} problems")
    for problem in problems[:50]:
        print("  FAIL " + problem)
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()

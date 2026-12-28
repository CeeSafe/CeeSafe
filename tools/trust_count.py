#!/usr/bin/env python3
"""The trusted code of the libraries and the runtime, counted (spec/threat-model.md §3.1).

A safe program rests on code the checker does not check: the libraries' `unsafe` blocks and `extern "C"` declarations,
their `@threadSafe` and `@neverPanics(trusted)` claims, and the C and Java of the runtime. This counts them from the working tree, so that the
threat model's table is the tree's and not a memory of it.

- For each library under lib/: its `.cee` files, `unsafe { }` blocks, `unsafe fn` declarations, `extern "C" { }`
  blocks, the functions those blocks declare, how many of them state `@effects` and how many `@neverPanics`,
  `@threadSafe` types, `@neverPanics(trusted)` claims, and `@recursionDepth` claims.
- For runtime/: the files of C, of C headers and of Java, and their lines to the nearest thousand: a line added to the
  runtime is not a change to the table, a new file or a new thousand is.

Comments and string literals are not counted. A file whose name starts with `._` is not a source.

usage: python3 tools/trust_count.py            print the table
       python3 tools/trust_count.py --check    exit 1 unless spec/threat-model.md holds this table
       python3 tools/trust_count.py --write    put the table into spec/threat-model.md
       --page FILE                             another page than spec/threat-model.md
"""
import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGE = os.path.join(ROOT, "spec", "threat-model.md")
BEGIN = "<!-- trust-count:begin (tools/trust_count.py --write) -->"
END = "<!-- trust-count:end -->"

FUNCTION = re.compile(r"\bfn\s+[A-Za-z_][A-Za-z0-9_]*\s*\(")
UNSAFE_BLOCK = re.compile(r"\bunsafe\s*\{")
UNSAFE_FUNCTION = re.compile(r"\bunsafe\s+fn\b")
EXTERN_BLOCK = re.compile(r'\bextern\s+"C"\s*\{')
THREAD_SAFE = re.compile(r"@threadSafe\b")
# A declaration that states its effects: `@effects(…)`, then any other attributes, then `fn name(` (type-system.md §32.2).
EFFECTS = re.compile(r"@effects\s*\([^)]*\)\s*(?:@\w+(?:\([^)]*\))?\s*)*fn\s+[A-Za-z_][A-Za-z0-9_]*\s*\(")
# The same with `@neverPanics`, and a claim of a function with a body (type-system.md §32.6).
NEVER_PANICS = re.compile(r"@neverPanics\s*(?:@\w+(?:\([^)]*\))?\s*)*fn\s+[A-Za-z_][A-Za-z0-9_]*\s*\(")
CLAIM = re.compile(r"@neverPanics\s*\(\s*trusted\s*\)")
# A stated recursion depth, a claim too (ADR 0458 §2.4).
DEPTH = re.compile(r"@recursionDepth\s*\(")
MARK = "\x00"  # stands for `extern "C"` once string literals are blanked


def sources(directory, extensions):
    """The files under a directory with one of the extensions, in a fixed order."""
    found = []
    for path, directories, names in os.walk(directory):
        directories.sort()
        for name in sorted(names):
            if name.endswith(extensions) and not name.startswith("._"):
                found.append(os.path.join(path, name))
    return found


def code_only(text):
    """CeeSafe text with comments removed and string literals emptied; `extern "C"` keeps its meaning as MARK."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        if text.startswith("//", i):
            while i < n and text[i] != "\n":
                i += 1
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            i = n if end < 0 else end + 2
        elif text.startswith('"""', i):
            end = text.find('"""', i + 3)
            out.append("\n" * text.count("\n", i, n if end < 0 else end))
            i = n if end < 0 else end + 3
        elif text[i] == '"':
            j = i + 1
            while j < n and text[j] != '"' and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            literal = text[i + 1:j]
            out.append(MARK if literal == "C" and re.search(r"\bextern\s*$", "".join(out[-8:])) else '""')
            i = j + 1
        elif text[i] == "'":
            j = i + 1
            while j < n and text[j] != "'" and text[j] != "\n" and j - i < 12:
                j += 2 if text[j] == "\\" else 1
            if j < n and text[j] == "'":
                out.append("' '")
                i = j + 1
            else:
                out.append("'")
                i += 1
        else:
            out.append(text[i])
            i += 1
    return "".join(out).replace("extern " + MARK, 'extern "C"').replace(MARK, '""')


def block_end(text, open_brace):
    """The index after the brace that closes the one at open_brace."""
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return i + 1
    return len(text)


def count_library(directory):
    counts = {"files": 0, "unsafe blocks": 0, "unsafe fn": 0, "extern blocks": 0, "extern functions": 0,
              "with @effects": 0, "with @neverPanics": 0, "@threadSafe": 0, "claims": 0, "depths": 0}
    for path in sources(directory, (".cee",)):
        with open(path, encoding="utf-8") as f:
            text = code_only(f.read())
        counts["files"] += 1
        counts["unsafe blocks"] += len(UNSAFE_BLOCK.findall(text))
        counts["unsafe fn"] += len(UNSAFE_FUNCTION.findall(text))
        counts["@threadSafe"] += len(THREAD_SAFE.findall(text))
        counts["claims"] += len(CLAIM.findall(text))
        counts["depths"] += len(DEPTH.findall(text))
        for match in EXTERN_BLOCK.finditer(text):
            body = text[match.end() - 1:block_end(text, match.end() - 1)]
            counts["extern blocks"] += 1
            counts["extern functions"] += len(FUNCTION.findall(body))
            counts["with @effects"] += len(EFFECTS.findall(body))
            counts["with @neverPanics"] += len(NEVER_PANICS.findall(body))
    return counts


def count_lines(directory, extensions):
    files = sources(directory, extensions)
    lines = 0
    for path in files:
        with open(path, "rb") as f:
            lines += f.read().count(b"\n")
    return len(files), lines


def table():
    out = ["| Library | Files | `unsafe { }` | `unsafe fn` | `extern \"C\" { }` | Functions declared | With `@effects` "
           "| With `@neverPanics` | `@threadSafe` | `@neverPanics(trusted)` | `@recursionDepth` |",
           "|---|---|---|---|---|---|---|---|---|---|---|"]
    library = os.path.join(ROOT, "lib")
    for name in sorted(os.listdir(library)):
        if not os.path.isdir(os.path.join(library, name)):
            continue
        c = count_library(os.path.join(library, name))
        out.append(f"| `lib/{name}` | {c['files']} | {c['unsafe blocks']} | {c['unsafe fn']} | {c['extern blocks']} "
                   f"| {c['extern functions']} | {c['with @effects']} | {c['with @neverPanics']} | {c['@threadSafe']} "
                   f"| {c['claims']} | {c['depths']} |")
    out += ["", "| Runtime | Files | Lines, to the nearest thousand |", "|---|---|---|"]
    runtime = os.path.join(ROOT, "runtime")
    for label, extensions in (("C (`runtime/**/*.c`)", (".c",)), ("C headers (`runtime/**/*.h`)", (".h",)),
                              ("Java, Android only (`runtime/android`)", (".java",))):
        files, lines = count_lines(runtime, extensions)
        out.append(f"| {label} | {files} | {(lines + 500) // 1000 * 1000} |")
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--check", action="store_true", help="fail unless the page holds this table")
    parser.add_argument("--write", action="store_true", help="put the table into the page")
    parser.add_argument("--page", default=PAGE, help="the page that holds the table (default: spec/threat-model.md)")
    arguments = parser.parse_args()
    page_path = arguments.page
    current = table()
    if not (arguments.check or arguments.write):
        print(current)
        return 0
    with open(page_path, encoding="utf-8") as f:
        page = f.read()
    start = page.find(BEGIN)
    end = page.find(END)
    if start < 0 or end < start:
        print(f"trust_count: {page_path} has no {BEGIN} … {END}", file=sys.stderr)
        return 1
    held = page[start + len(BEGIN):end].strip("\n")
    if arguments.write:
        with open(page_path, "w", encoding="utf-8") as f:
            f.write(page[:start + len(BEGIN)] + "\n" + current + "\n" + page[end:])
        print("trust_count: written" if held != current else "trust_count: unchanged")
        return 0
    if held != current:
        print(f"trust_count: the table in {os.path.relpath(page_path, ROOT)} is not the tree's count; run "
              "tools/trust_count.py --write and review the difference:", file=sys.stderr)
        have = held.split("\n")
        want = current.split("\n")
        for i in range(max(len(have), len(want))):
            a = have[i] if i < len(have) else ""
            b = want[i] if i < len(want) else ""
            if a != b:
                print(f"  page: {a}\n  tree: {b}", file=sys.stderr)
        return 1
    print("trust_count: the page's table is the tree's")
    return 0


if __name__ == "__main__":
    sys.exit(main())

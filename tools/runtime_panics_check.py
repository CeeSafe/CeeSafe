#!/usr/bin/env python3
"""The libraries' `@neverPanics` C functions, held to what the runtime's C does (type-system.md §32.6, ADR 0439 §2.4).

`@neverPanics` on a C function is trusted: ceesafec does not read C. For the functions lib/ declares, this reads it. It
follows the calls each one makes in runtime/, in every `#if` branch and through macros, and fails when one reaches

- a panic (`ceesafe_panic…`) or a stop of the process (`abort`, `exit`, `_exit`, `__builtin_trap`), or
- a call through a pointer, which may lead back into CeeSafe code that panics.

It reads text and not a program: a function is known by its name, and one that no file defines is the system's, which
this takes not to panic. EXEMPT names the functions it does not look into, each with its reason.

usage: python3 tools/runtime_panics_check.py              check lib/ against runtime/
       python3 tools/runtime_panics_check.py --explain F  what the C function F reaches
"""
import argparse
import collections
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import trust_count  # noqa: E402  (its reading of CeeSafe text)

ROOT = pathlib.Path(__file__).resolve().parent.parent
EXEMPT = {
    "ceesafe_hook_block": "stops for a host's allocator that breaks its contract, which §32.6 leaves out (ADR 0088)",
    "cee_terminal_child": "runs in the forked child only, before execve: its _exit ends that child, which is not "
                          "the program yet, and never the process that called (ADR 0470 §7)",
}
# A host's allocator, set before the program starts: called through a pointer, and by its contract it does not call back.
HOST_ALLOCATOR = {"ceesafe_platform_alloc", "ceesafe_platform_alloc_zeroed", "ceesafe_platform_realloc",
                  "ceesafe_platform_free"}
STOPS = {"abort", "exit", "_exit", "__builtin_trap"}
KEYWORDS = {"if", "while", "for", "switch", "return", "sizeof", "defined", "do", "else", "_Alignof", "__typeof__",
            "void", "char", "short", "int", "long", "unsigned", "signed", "float", "double", "bool"}
NOT_NAMES = {"__attribute__", "_Alignas", "__declspec", "defined"}
DECLARED = re.compile(r"((?:@\w+(?:\s*\([^)]*\))?\s*)*)(?:public\s+)?fn\s+([A-Za-z_]\w*)\s*\(")


def without_comments_and_strings(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return re.sub(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', '""', text)


def matching(text: str, at: int) -> int:
    """The index of the parenthesis that closes the one at `at`, or the end."""
    depth = 0
    for i in range(at, len(text)):
        depth += (text[i] == "(") - (text[i] == ")")
        if depth == 0:
            return i
    return len(text)


class Runtime:
    """The runtime's functions and macros by name: every definition, whichever `#if` it is in."""

    def __init__(self, files: list[pathlib.Path]):
        self.functions: dict[str, list[str]] = collections.defaultdict(list)
        self.macros: dict[str, str] = collections.defaultdict(str)
        self.found: dict[str, tuple[set[str], set[str]]] = {}
        for path in files:
            self.read(without_comments_and_strings(path.read_text(encoding="utf-8", errors="replace")))

    def read(self, text: str) -> None:
        define = r"^[ \t]*#[ \t]*define[ \t]+(\w+)(\([^)]*\))?((?:[^\n\\]|\\\n|\\.)*)"
        for m in re.finditer(define, text, re.M):
            self.macros[m[1]] += " " + m[3]
        lines = re.sub(r"^[ \t]*#(?:[^\n\\]|\\\n|\\.)*", lambda m: "\n" * m[0].count("\n"), text, flags=re.M).split("\n")
        at = 0
        while at < len(lines):
            if not re.match(r"[A-Za-z_]", lines[at]):
                at += 1
                continue
            head, last = lines[at], at
            while "{" not in head and ";" not in head and last + 1 < len(lines) and last - at < 25:
                last += 1
                head += "\n" + lines[last]
            before = head.split("{")[0]
            name = next((m for m in re.finditer(r"\b(\w+)\s*\(", before) if m[1] not in NOT_NAMES | KEYWORDS), None)
            if "{" not in head or name is None or "=" in before.split("(")[0]:
                at += 1
                continue
            end = last
            while head.count("{") != head.count("}") and end + 1 < len(lines) and not lines[end].startswith("}"):
                end += 1
            parameters = before[name.end():matching(before, name.end() - 1)]
            self.functions[name[1]].append(parameters + "\n" + "\n".join(lines[at:end + 1])[len(before):])
            at = end + 1

    def calls(self, name: str) -> tuple[set[str], set[str]]:
        """What `name` calls: the functions and macros, and the pointers."""
        if name in self.found:
            return self.found[name]
        named: set[str] = set()
        pointers: set[str] = set()
        for body in self.functions.get(name, []):
            taken = set(re.findall(r"\(\s*\*\s*(\w+)\s*\)\s*\(", body))
            for m in re.finditer(r"(->|\.)?\s*\b(\w+)\s*\(", body):
                if m[2] in KEYWORDS:
                    continue
                if m[1] or (m[2] in taken and m[2] not in self.functions):
                    pointers.add(m[2])
                else:
                    named.add(m[2])
            pointers |= {"*" + p for p in re.findall(r"\(\s*\*\s*([\w>.\-\[\]]+)\s*\)\s*\(", body)}
            named |= {w for w in re.findall(r"\b\w+\b", body) if w in self.macros and w not in self.functions}
        if name not in self.functions:
            named = set(re.findall(r"\b(\w+)\s*\(", self.macros.get(name, ""))) - KEYWORDS - {name}
        self.found[name] = named, pointers
        return self.found[name]

    def reaches(self, name: str) -> list[str]:
        """The ways from `name` to a stop or to a call through a pointer, each as a chain of names."""
        came = {name: ""}
        queue = [name]
        ways = []

        def chain(at: str, last: str) -> str:
            names = [last]
            while at:
                names.append(at)
                at = came[at]
            return " -> ".join(reversed(names))

        while queue:
            at = queue.pop(0)
            if at in EXEMPT:
                continue
            named, pointers = self.calls(at)
            if at not in HOST_ALLOCATOR:
                ways += [chain(at, f"the pointer {p}") for p in sorted(pointers)]
            for next_ in sorted(named - came.keys()):
                came[next_] = at
                if next_.startswith("ceesafe_panic") or next_ in STOPS:
                    ways.append(chain(at, next_))
                else:
                    queue.append(next_)
        return ways


def declared() -> dict[str, tuple[str, bool]]:
    """The C functions lib/ declares: the file, and whether some declaration of the name is `@neverPanics`."""
    out: dict[str, tuple[str, bool]] = {}
    for path in trust_count.sources(str(ROOT / "lib"), (".cee",)):
        whole = pathlib.Path(path).read_text(encoding="utf-8")
        named = {m[2]: m[1] for m in re.finditer(r'@cname\("(\w+)"\)[^;{}]*?\bfn\s+(\w+)', whole)}  # C's own name for it
        text = trust_count.code_only(whole)
        for block in trust_count.EXTERN_BLOCK.finditer(text):
            body = text[block.end() - 1:trust_count.block_end(text, block.end() - 1)]
            for m in DECLARED.finditer(body):
                holds = re.search(r"@neverPanics\b", m[1]) is not None
                name = named.get(m[2], m[2])
                out[name] = str(pathlib.Path(path).relative_to(ROOT)), holds or out.get(name, ("", False))[1]
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--explain", metavar="F", help="print what the C function F reaches")
    arguments = parser.parse_args()
    runtime = Runtime([p for p in sorted((ROOT / "runtime").rglob("*"))
                       if p.suffix in (".c", ".h", ".m") and not p.name.startswith("._")])
    if arguments.explain:
        ways = runtime.reaches(arguments.explain)
        where = "defined in runtime/" if arguments.explain in runtime.functions else "not defined in runtime/"
        print(f"{arguments.explain} ({where}):", *(ways or ["no panic, no stop and no call through a pointer"]), sep="\n  ")
        return 0
    problems = []
    # Two that are known to panic, so that a reading that finds nothing does not pass.
    for known in ("ceesafe_panic_poisoned", "ceesafe_async_run"):
        if known not in runtime.functions or not runtime.reaches(known):
            problems.append(f"{known} is known to panic or to call back, and nothing was found: the reading is broken")
    functions = declared()
    held = {name: file for name, (file, holds) in functions.items() if holds}
    for name, file in sorted(held.items()):
        if name not in runtime.functions and name.startswith("ceesafe_"):
            problems.append(f"{file}: '{name}' is @neverPanics and runtime/ does not define it")
        for way in runtime.reaches(name)[:3]:
            problems.append(f"{file}: '{name}' is @neverPanics, but it reaches {way}")
    for problem in problems:
        print(f"runtime_panics_check: {problem}", file=sys.stderr)
    print(f"runtime_panics_check: {len(held)} of the libraries' {len(functions)} C functions are @neverPanics; "
          f"{len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

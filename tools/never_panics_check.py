#!/usr/bin/env python3
"""The `@neverPanics` check against an oracle of its own (type-system.md §32.6, ADR 0439 §6).

Every program of the corpus's run-fail family panics, at the line its `expect-panic` names: that is what the family is,
and the corpus runner proves it by running them. So with `@neverPanics` written on the function that holds that line,
N0374 must name that line; and with it on `main`, the program must be refused. The script writes the attribute and
asks. It has no list of what panics, so a way to panic that the check forgets shows here.

EXEMPT names the programs that stop in a way §32.6 says the attribute does not cover, each with its reason; ELSEWHERE
those whose panic names another line than the operation that is refused, and CALLER those where the caller is to blame.

    python3 tools/never_panics_check.py --compiler out/ceesafec
"""
import argparse
import concurrent.futures
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
FAMILY = ROOT / "tests/reference/tests/corpus/run-fail"
FUNCTION = re.compile(r"^ *(?:(?:public|private) )?(?:unsafe )?(?:async )?fn \w+")
MAIN = re.compile(r"^(?:public )?(?:async )?fn main\(")
PANIC = re.compile(r"// expect-panic")
EXEMPT: dict[str, str] = {
    "debug-assert-failed.cee": "a debugAssert, which a release build leaves out",
    "adr0440-invariant-result.cee": "an invariant, which a release build leaves out (§44.6); nothing else in it panics",
}
# Programs that must be refused as any other, but not at the line the panic names, each with its reason.
ELSEWHERE: dict[str, str] = {
    "adr0440-ensures.cee": "the line is an `ensures`, which does not count (§44.4); the function's sums are refused",
    "adr0440-interface-adopted.cee": "the line is an interface's `ensures`; the impl that adopts the sum is refused",
    "adr0440-invariant-dyn.cee": "the line is the method that breaks an invariant (§44.6); its sum is refused",
    "adr0440-invariant-method.cee": "the line is the method that breaks an invariant (§44.6); its sum is refused",
    "adr0440-requires-value.cee": "the line is where the value was made (§44.3); the calls are refused",
}
# Programs whose function that panics keeps its promise, which is made for calls that meet its `requires` (§44.4): it must
# be accepted, and `main`, which breaks the clause, refused.
CALLER: dict[str, str] = {
    "adr0440-off-index.cee": "the clause shows the index, and this build does not check the clause",
}


def lines_refused(compiler: str, name: str, lines: list[str], at: int, folder: str) -> tuple[set[int], set[str]]:
    """The lines (from 0, as in `lines`) N0374 covers with the attribute before line `at`, and every error's code."""
    text = "\n".join([*lines[:at], "@neverPanics", *lines[at:]])
    copy = pathlib.Path(folder) / f"{at}-{name}"
    copy.write_text(text, encoding="utf-8")
    options = [f"--{o.group(1)}={o.group(2)}" for line in lines if (o := re.match(r"// option: (\S+) (\S+)", line))]
    out = subprocess.run([compiler, "check", *options, "--diagnostics-format=json", str(copy)],
                         capture_output=True, text=True, timeout=120)
    try:
        errors = [d for d in json.loads(out.stdout)["diagnostics"] if d["severity"] == "error"]
    except (ValueError, KeyError) as problem:
        raise RuntimeError(f"no diagnostics to read ({problem}): {(out.stdout + out.stderr)[:300]}") from problem
    covered: set[int] = set()
    for d in errors:
        if d["code"] == "N0374":
            covered.update(range(d["start"]["line"] - 2, d["end"]["line"] - 1))  # the attribute's own line, and from 0
    return covered, {d["code"] for d in errors}


def ask(compiler: str, path: pathlib.Path, folder: str) -> tuple[str, bool, str]:
    """The program's name, whether its line was asked about too, and what is wrong, or nothing."""
    lines = path.read_text(encoding="utf-8").split("\n")
    mains = [i for i, line in enumerate(lines) if MAIN.match(line)]
    panics = [i for i, line in enumerate(lines) if PANIC.search(line)]
    exempt = path.name in EXEMPT
    if len(mains) != 1:
        return path.name, False, f"{len(mains)} functions named main at the start of a line, not 1"
    try:
        _, codes = lines_refused(compiler, path.name, lines, mains[0], folder)
        if (codes != {"N0374"}) != exempt:
            return path.name, False, f"it panics; with @neverPanics on main: {sorted(codes) or 'no error'}"
        for panic in panics:
            holder = max((i for i in range(panic + 1) if FUNCTION.match(lines[i])), default=-1)
            if holder < 0:
                return path.name, False, f"no function holds line {panic + 1}"
            covered, codes = lines_refused(compiler, path.name, lines, holder, folder)
            if path.name in ELSEWHERE:
                if codes != {"N0374"} or panic in covered:
                    return path.name, False, f"not refused elsewhere than line {panic + 1}: {sorted(codes)}"
                continue
            if path.name in CALLER:
                if codes:
                    return path.name, False, f"refused where its `requires` shows line {panic + 1}: {sorted(codes)}"
                continue
            if (panic not in covered) != exempt:
                return path.name, True, (f"line {panic + 1} panics; with @neverPanics on the function at line "
                                         f"{holder + 1}, N0374 is at {sorted(i + 1 for i in covered)} ({sorted(codes)})")
    except RuntimeError as problem:
        return path.name, False, str(problem)
    return path.name, bool(panics), ""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--compiler", required=True)
    compiler = os.path.abspath(parser.parse_args().compiler)
    programs = sorted(FAMILY.glob("*.cee"))
    lines = 0
    problems = [f"EXEMPT names {name}, which is not there" for name in EXEMPT if not (FAMILY / name).is_file()]
    with tempfile.TemporaryDirectory(prefix="ceesafe-never-panics-") as folder:
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for name, located, problem in pool.map(lambda p: ask(compiler, p, folder), programs):
                lines += located and name not in EXEMPT
                if problem:
                    problems.append(f"{name}: {problem}")
    for problem in problems:
        print(f"FAIL {problem}")
    print(f"never_panics_check: {len(programs)} programs that panic, {lines} at a line it names, {len(EXEMPT)} exempt, {len(problems)} problems")
    return 1 if problems or not programs else 0


if __name__ == "__main__":
    sys.exit(main())

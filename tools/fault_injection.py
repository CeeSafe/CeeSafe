#!/usr/bin/env python3
"""The M3 fault-injection sweep (spec/testing.md §1).

Each run-pass program that allocates (its C calls ceesafe_alloc, ceesafe_region_alloc, ceesafe_scratch_enter_root,
ceesafe_pool_take, ceesafe_vec_grow, ceesafe_svec_slot or ceesafe_async_spawn) is built with ASan+UBSan and run once
with CEESAFE_ALLOC_REPORT=1 to count its allocation attempts n; then once per failure point k
(CEESAFE_FAIL_ALLOC_AT=k): every k <= n, or for n > 200
the first 50, the last 50 and 100 evenly spaced. Every run must end with a normal return and no live allocations, or
with the panic of `!` on the failed allocation (exit 134), the panic of a task's frame stack that cannot grow (ADR
0056 §3.3: "async frame stack: out of memory"), or the panic of a constant Mutex whose lock cannot be made at its first
use (ADR 0211 §2.4: "out of memory making a constant Mutex's lock"); a leak, any other panic or a sanitizer report
fails.

A run that has not ended after 30 s fails too. It is stopped with SIGSEGV, for which the sanitizer writes the stack of
the thread that got it, and the report names the program, the failure point and what it wrote; the sweep goes on.

With --reference, another ceesafec's build of each program (an earlier one, say) must give the same stdout, stderr
and status at every point. Both compilers build in the default form (P7), or in P5's with --flat.

usage: python3 tools/fault_injection.py --compiler out/ceesafec [--reference OTHER_CEESAFEC]
           [--corpus DIR] [--filter TEXT] [--jobs N] [--time-limit SECONDS]
"""
import argparse
import concurrent.futures
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

ALLOCATION_CALLS = ("ceesafe_alloc(", "ceesafe_alloc_zeroed(", "ceesafe_region_alloc(", "ceesafe_region_alloc_fast(",
                    "ceesafe_scratch_enter_root(", "ceesafe_pool_take(", "ceesafe_vec_grow(", "ceesafe_svec_slot(",
                    "ceesafe_async_spawn(",  # a scope's child (type-system.md §40.5): its task and frame
                    "ceesafe_async_stack_push(")  # a stacked await's frame (ADR 0056)
P5_SWITCHES = ["--flat-c", "--no-closure-specialisation", "--no-temporary-forwarding", "--no-fill-elision",
               "--no-shared-temporaries", "--no-constant-tables", "--no-placement", "--no-bce", "--no-oce"]
SWITCHES = []  # the default form; --flat sets P5_SWITCHES
# The sanitizers are clang's, or GCC's where there is no clang (the Linux box: ROADMAP L1 A2's gate).
SANITIZER_CC = "clang" if shutil.which("clang") else "gcc"
SANITIZERS = ["-O1", "-Werror", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
REPORT = re.compile(r"ceesafe alloc: attempts=(\d+) live=(\d+)")
MAX_ATTEMPTS = 200
TIME_LIMIT = 30  # seconds for one run; --time-limit


def failure_points(attempts):
    if attempts <= MAX_ATTEMPTS:
        return list(range(1, attempts + 1))
    points = list(range(1, 51)) + [attempts - k for k in range(50)] + [k * attempts // 101 for k in range(1, 101)]
    seen, result = set(), []
    for k in points:
        if k not in seen:
            seen.add(k)
            result.append(k)
    return result


def run(exe, fail_at):
    """The program's status (None if it did not end in time), stdout and stderr."""
    env = dict(os.environ, CEESAFE_ALLOC_REPORT="1", CEESAFE_FAIL_ALLOC_AT=str(fail_at))
    p = subprocess.Popen([exe], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
    try:
        stdout, stderr = p.communicate(timeout=TIME_LIMIT)
        status = 128 - p.returncode if p.returncode < 0 else p.returncode  # a signal, as .NET reports it (SIGABRT: 134)
    except subprocess.TimeoutExpired:
        status = None
        p.send_signal(signal.SIGSEGV)  # AddressSanitizer writes where the program is
        try:
            stdout, stderr = p.communicate(timeout=10)
        except subprocess.TimeoutExpired:
            p.kill()
            stdout, stderr = p.communicate()
    return status, stdout, stderr.decode("utf-8", "replace")


def problem(outcome):
    status, _, stderr = outcome
    if status is None:
        return f"did not end in {TIME_LIMIT} s"
    if "Sanitizer" in stderr or "runtime error" in stderr:
        return "sanitizer report"
    if "ceesafe panic: " in stderr:
        expected = ("ceesafe panic: unwrapped an Err value" in stderr or
                    "ceesafe panic: out of memory at " in stderr or  # ADR 0261 §2.3
                    "ceesafe panic: async frame stack: out of memory" in stderr or  # ADR 0056 §3.3
                    "ceesafe panic: out of memory making a constant Mutex's lock" in stderr)  # ADR 0211 §2.4
        return None if expected and status == 134 else "unexpected panic"
    m = REPORT.search(stderr)
    if not m:
        return f"no allocation report (exit code {status})"
    return None if m.group(2) == "0" else f"{m.group(2)} allocation(s) leaked"


def excerpt(outcome):
    """What a failed run wrote: its start, and more of it for a run that was stopped, whose stack comes last."""
    return outcome[2][:500] if outcome[0] is not None else outcome[2][-4000:]


def build(compiler, corpus, path, out, reference):
    switches = SWITCHES
    with open(os.path.join(corpus, path), encoding="utf-8") as f:
        if "// option: out-of-memory panic" in f.read().splitlines():
            switches = switches + ["--out-of-memory=panic"]  # the corpus's option (ADR 0261; run_corpus.py)
    c_dir = out + "-c"
    emitted = subprocess.run([compiler, "build", "--emit", "c", "-o", c_dir] + switches + [path], cwd=corpus,
                             capture_output=True)
    if emitted.returncode != 0:
        return None, "C emission failed: " + emitted.stderr.decode("utf-8", "replace")[:500]
    source = ""
    for name in os.listdir(c_dir):
        if name.endswith(".c") and not name.startswith("ceesafe_rt_"):
            with open(os.path.join(c_dir, name), encoding="utf-8") as f:
                source += f.read()
    if not any(call in source for call in ALLOCATION_CALLS):
        return False, None  # the program never allocates
    flags = [x for f in SANITIZERS for x in ("--cflag", f)]
    built = subprocess.run([compiler, "build", "--cc", SANITIZER_CC] + flags + switches + [path, "-o", out], cwd=corpus,
                           capture_output=True)
    if built.returncode != 0:
        return None, "build failed: " + built.stderr.decode("utf-8", "replace")[:500]
    return True, None


def sweep(arguments):
    compiler, reference, corpus, path = arguments
    with tempfile.TemporaryDirectory() as work:
        exe = os.path.join(work, "program")
        allocates, error = build(compiler, corpus, path, exe, False)
        if allocates is None:
            return path, 0, [error]
        if not allocates:
            return path, None, []
        reference_exe = None
        if reference:
            reference_exe = os.path.join(work, "reference")
            ok, error = build(reference, corpus, path, reference_exe, True)
            if not ok:
                return path, 0, [f"reference: {error}"]
        baseline = run(exe, 0)
        if baseline[0] is None:
            return path, 0, [f"no allocation failing: {problem(baseline)}\nstderr:\n{excerpt(baseline)}"]
        m = REPORT.search(baseline[2])
        if not m:
            return path, 0, [f"baseline: no allocation report; exit code {baseline[0]}\n{baseline[2][:500]}"]
        attempts, live = int(m.group(1)), int(m.group(2))
        failures = []
        if live != 0:
            failures.append(f"{live} allocation(s) leaked without fault injection")
        if reference_exe and run(reference_exe, 0) != baseline:
            failures.append("baseline: the reference's run differs")
        for k in failure_points(attempts) if attempts > 0 else []:
            outcome = run(exe, k)
            p = problem(outcome)
            if p:
                failures.append(f"allocation {k} of {attempts} failing: {p}\nstderr:\n{excerpt(outcome)}")
            if reference_exe and run(reference_exe, k) != outcome:
                failures.append(f"allocation {k} of {attempts} failing: the reference's run differs")
        return path, attempts, failures


def main():
    global TIME_LIMIT
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--reference")
    parser.add_argument("--corpus", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tests",
                                                               "reference", "tests", "corpus"))
    parser.add_argument("--filter")
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    parser.add_argument("--flat", action="store_true", help="build in P5's form (everything off)")
    parser.add_argument("--time-limit", type=float, default=TIME_LIMIT, help="seconds for one run (default 30)")
    args = parser.parse_args()
    TIME_LIMIT = args.time_limit
    if args.flat:
        SWITCHES[:] = P5_SWITCHES
    compiler = os.path.abspath(os.path.expanduser(args.compiler))
    reference = os.path.abspath(os.path.expanduser(args.reference)) if args.reference else None
    directory = os.path.join(args.corpus, "run-pass")
    paths = ["run-pass/" + f for f in sorted(os.listdir(directory)) if f.endswith(".cee")]
    if args.filter:
        paths = [p for p in paths if args.filter in p]
    work = [(compiler, reference, args.corpus, p) for p in paths]
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(sweep, work))
    swept = [(p, n, f) for p, n, f in results if n is not None]
    failed = [(p, f) for p, _, f in swept if f]
    points = sum(len(failure_points(n)) for _, n, _ in swept if n)
    for p, f in failed:
        print(f"FAIL {p}:\n  " + "\n  ".join(f[:5]))
    print(f"fault_injection: {len(results)} run-pass programs, {len(swept)} allocate, {points} failure points"
          f"{' (each also run as built by the reference)' if reference else ''}; {len(failed)} fail")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Every contract test of ceesafec, against CeeSafe's own expectations only (Decision 0007):
- the fixed point at HEAD, with ceesafec as stage 0 (tools/fixed_point.py);
- CeeSafe's corpus (tests/reference/tests/corpus) in every family (and, on POSIX, ffi/imported-enums with its enums
  unsigned, `u32`, as before 0.28.0): annotations, AST/HIR/C snapshots, expected output,
  the optimisation reports; run-pass and run-fail again in the interpreter; run-pass, run-fail and ffi again under
  -Werror, with `--split --jobs 4` at -O2, and under ASan+UBSan with leak checks; the virtio sockets' program with the
  runtime's own declaration of their address (`-DCEE_NO_VM_SOCKETS_HEADER`); lib/'s own diagnostics (Decision 0008); the async programs again
  on the executor's poll() fallback (CEESAFE_REACTOR_POLL=1);
- the support library's tests with leak checks, and its allocation-failure sweep;
- the mutation suite, the fault sweep over the corpus, the cancellation sweep over its async programs, the package
  tests (tools/package_tests.py), the native DNS checks (tools/dns_check.py), a file over 4 GiB sent
  (tools/sendfile_check.py), UDP's ECN, segments and cancellation (tools/udp_check.py), the wall clock (tools/clock_check.py), random bytes
  (tools/random_check.py), a dialogue on standard input (tools/console_input_check.py, ADR 0106), file locks against
  other processes and SQLite (tools/file_lock_check.py, ADR 0220), shared mappings of a file against Python's mmap
  and SQLite's -shm (tools/file_map_check.py, ADR 0232), terminals (tools/terminal_check.py, ADR 0221; tools/raw_terminal_check.py, ADR 0468; tools/child_terminal_check.py, ADR 0470), a server
  stopped by SIGINT and SIGTERM (tools/signal_check.py, ADR 0125 and 0126), child processes (tools/child_check.py,
  ADR 0169), what a child receives from Process.run, capture and spawn (tools/process_check.py), allocation budgets (tools/budget_check.py, ADR 0170), named shared memory
  (tools/shared_check.py, ADR 0172), what a child is handed (tools/handover_check.py, ADR 0173), isolated tasks
  (tools/isolated_check.py, ADR 0175), the bound on running without waiting (tools/bound_check.py, ADR 0186),
  slices, natively and under the sanitizers (tools/slice_check.py, ADR 0189),
  Bluetooth printers (tools/bluetooth_check.py, ADR 0177), the secret store (tools/secrets_check.py, ADR 0242), device keys (tools/device_key_check.py, ADR 0275),
  local notifications (tools/notify_check.py, ADR 0243), push tokens (tools/push_check.py, ADR 0244),
  making a photo smaller (tools/image_check.py, ADR 0266), a PDF's pages (tools/pdf_pages_check.py, ADR 0418),
  printing a PDF
  (tools/print_check.py, ADR 0178), C's allocations (tools/foreign_alloc_check.py), task frame
  stacks (tools/frame_stack_check.py), shallow frame types (tools/frame_rooms_check.py, ADR 0395), allocation counting (tools/alloc_counting_check.py), embedding in a C host
  (tools/embed_check.py, ADR 0088), the
  cancellation wake count (tools/wake_check.py), `ceesafec test` on its fixture (tools/test_command_check.py),
  the collection
  properties, the freestanding checks;
- CeeSafe's specification and guide (tools/spec_check.py, tools/guide_check.py), the book (tools/book_check.py,
  Decision 0011), the debugger scripts, the MCP server's name lookup (tools/mcp_api_check.py) and its
  package source (tools/mcp_package_check.py), `ceesafec audit` (tools/audit_check.py, ADR 0434), `ceesafec stack` (tools/stack_check.py, ADR 0455), its tests and documentation tools (tools/mcp_test_check.py), and each
  kind of fix of tooling.md §5.2 (tools/fix_kinds_check.py), and `@neverPanics` against the programs that panic
  (tools/never_panics_check.py, ADR 0439), random programs whose removed checks must not be able to fail
  (tools/facts_fuzz.py, ADR 0441), calls accepted by random `requires` run with the clauses checked
  (tools/clauses_fuzz.py, ADR 0440), values of `@linear` types in accepted random programs, none of them dropped
  (tools/linear_fuzz.py, ADR 0443), random programs of loans that the borrow checker accepts, none of which may use freed
  memory (tools/ownership_fuzz.py, ASSURANCE_ROADMAP.md Phase 6), N0212 and its note against every way through random functions
  (tools/unassigned_fuzz.py, ADR 0446), which of a type's methods a call names in random programs of interface instances
  (tools/instances_fuzz.py, ADR 0448), the libraries' `@neverPanics` C functions against the runtime's C
  (tools/runtime_panics_check.py), and the time of a check at two sizes (tools/check_scaling.py, ADR 0444).
- `extern "C"` blocks generated from C headers, by `ceesafec cbind` and by its oracle tools/cbind.py
  (tools/cbind_check.py; ADR 0095, ADR 0127), and a binding of the system's zlib written afresh, built and run against
  Python's zlib (tools/cbind_zlib_check.py; skipped without clang or zlib.h).
- Signing a macOS executable with the root package's `[target.macos]` entitlements and `--sign`'s identity, against
  `codesign` and Hypervisor.framework (tools/signing_check.py, ADR 0295; skipped off macOS).
- Plain statics of scalar data emitted `const` (tools/const_statics_check.py; ADR 0098).
- The Android window's embedded dex made from its Java source as it is now (tools/gen_android_dex.py --check;
  ADR 0157).
- The hosted runtime compiling for CosmoOS, x86-64 and AArch64, against the checkout $COSMOOS names
  (integrations/cosmoos/rt_check.py; ADR 0330 §2.4; skipped without one).
- The release's chain (tools/bootstrap_release.sh; docs/release.md): HEAD's committed sources built from the
  release's stage 0, ceesafec 0.95.117, which builds the tree directly, so a construct newer than it in the compiler's own sources
  fails here and not at a release. Skipped without a stage 0 (--release-stage0, $CEESAFE_RELEASE_STAGE0 or
  ~/.cache/ceesafe/stage0/ceesafec).
- The command line (tools/cli_check.py; tooling.md §4.4 and §12): usage errors' status, the help texts, which command
  accepts which option, and the allocation variables under `run --interp`.
- The syntax tree as JSON (tools/ast_json_check.py; tooling.md §13, ADR 0393): `parse --dump-ast=json` for the
  corpus's programs against §13's tables, with positions and doc comments worked out independently.
- Dates and times against GNU `date` (tools/calendar_differential.py; type-system.md §26.32, ADR 0390): 10,000
  instants from a fixed seed, in UTC, fixed offsets and three zones that change their clocks; skipped without GNU `date`.
- `fix` and `fmt` write each file where they read it (tools/fix_paths_check.py; tooling.md §4.4 and §5.3): absolute
  and relative paths, symbolic links and packages, run from another directory.
Each step's last line is printed, and for a step that fails, the programs that failed and why.

usage: python3 tools/contract_tests.py --ceesafec PATH [--steps "NAME,NAME..."] [--shard K/N]

--steps runs only the steps named, as they are printed; --shard gives the step `corpus` one of N parts of the corpus.
The pull requests' workflow (.github/workflows/tests.yml) divides its steps among machines with them.
"""

import argparse
import glob
import platform
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from fault_injection import SANITIZER_CC  # noqa: E402  clang, or GCC where there is none
ROOT = os.path.normpath(os.path.join(HERE, ".."))

# GCC 12 -O2 -Werror rejects this program's C (-Wuninitialized in an enum constructor; ROADMAP §P5).
KNOWN_GCC_RUN_FAILURES = {"run-pass/nested-patterns.cee"}


# Seconds one build or run of a corpus program may take in the suite: run_corpus.py's 60 are too few on a loaded
# machine (on a four-core Xeon D with two runners of eight jobs, programs that take 20 s alone went past them), and a
# program stopped there looks like one that is wrong. A program that hangs is still found, later.
CORPUS_TIMEOUT = 600



# Every generic impl of lib/ for a built-in type (ADR 0449), each used once, so `--library-diagnostics` checks its
# body for an instance (ADR 0456 §6). A new such impl in lib/ is added here.
LIBRARY_INSTANCES = """fn main() {
    let a: [[u8; 2]; 2] = [[1, 2], [3, 4]];
    let o: [u8?; 2] = [Some(1), null];
    let v = Vector<Vector<u8>>.create();
    let s = [[String.create()]];
    Console.writeLine(a == a && o == o && v == v && s == s);
    var hashed = HashMap<[u8; 2], u8>.create();
    hashed.put(a[0], 1)!;
    var ordered = OrderedMap<[u8; 2], u8>.create();
    ordered.put(a[1], 2)!;
}
"""

def failure_lines(lines, programs=20, reasons=6):
    """The FAIL lines of a step's output, each with the first of the indented lines after it, which say why."""
    found, left, count = [], 0, 0
    for line in lines:
        if line.startswith("FAIL "):
            count += 1
            if count > programs:
                break
            found.append(f"    {line[:300]}")
            left = reasons
        elif line.startswith("    ") and left:
            found.append(f"    {line[:300]}")
            left -= 1
        else:
            left = 0
    return found


def is_gcc():
    """Whether the default C compiler ($CC, else cc) is GCC."""
    cc = os.environ.get("CC") or "cc"
    version = subprocess.run([cc, "--version"], capture_output=True, text=True).stdout
    return "Free Software Foundation" in version or version.startswith("gcc")


def unsigned_enum_corpus(work):
    """A corpus of one program, ffi/imported-enums in the form it had before 0.28.0: its header's enums have no
    negative enumerator, so GCC and Clang on Linux and macOS give them `unsigned int`, and the program declares them
    `u32` (type-system.md §31.6). The corpus's own form is `int` on every target, so without this no run covers an
    unsigned imported enum. POSIX only: MSVC gives every enum `int`."""
    source = os.path.join(ROOT, "tests", "reference", "tests", "corpus", "ffi")
    target = os.path.join(work, "unsigned-enum", "ffi")
    os.makedirs(target)
    edits = {
        "imported-enums.types.h": [("NO_COLOR = -1, ", ""), ("NO_SIZE = -1, ", "")],
        "imported-enums.cee": [
            ("enum color: i32;", "enum color: u32;"),
            ("enum size_kind: i32;", "enum size_kind: u32;"),
            ("=> a as i32 * 10 + s as i32;", "=> truncate<i32>(a as u32 * 10 + s as u32);"),
            ("x.amount + was as i32;", "x.amount + truncate<i32>(was as u32);"),
            ("tally.sum + c as i32;", "tally.sum + truncate<i32>(c as u32);"),
        ],
    }
    for name in ("imported-enums.cee", "imported-enums.c", "imported-enums.h", "imported-enums.types.h"):
        with open(os.path.join(source, name), encoding="utf-8") as f:
            text = f.read()
        for old, new in edits.get(name, []):
            if old not in text:
                raise SystemExit(f"contract_tests: {name} no longer has {old!r}: update unsigned_enum_corpus")
            text = text.replace(old, new)
        with open(os.path.join(target, name), "w", encoding="utf-8") as f:
            f.write(text)
    return os.path.dirname(target)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--ceesafec", required=True)
    parser.add_argument("--release-stage0", default=os.environ.get("CEESAFE_RELEASE_STAGE0"),
                        help="the release's stage 0, ceesafec 0.95.117 (bootstrap/reference.md), for the release chain "
                             "step; default: $CEESAFE_RELEASE_STAGE0, else ~/.cache/ceesafe/stage0/ceesafec")
    parser.add_argument("--steps", help="only these steps, by the names the suite prints, separated by commas")
    parser.add_argument("--shard", metavar="K/N", help="the step `corpus` runs the K-th of N parts of the corpus")
    args = parser.parse_args()
    stage0 = os.path.abspath(os.path.expanduser(args.release_stage0 or "~/.cache/ceesafe/stage0/ceesafec"))
    cee = os.path.abspath(os.path.expanduser(args.ceesafec))
    corpus = os.path.join(ROOT, "tests", "reference", "tests", "corpus")
    support = sorted(glob.glob(os.path.join(ROOT, "src", "support", "*.cee")))
    py = [sys.executable, "-B"]
    run_corpus = py + [f"{HERE}/run_corpus.py", "--compiler", cee, "--timeout", str(CORPUS_TIMEOUT)]
    run_families = ["--family", "run-pass", "--family", "run-fail", "--family", "ffi"]
    failed = 0
    with tempfile.TemporaryDirectory(prefix="ceesafe-contract-") as work:
        # lib/ is CeeSafe's (Decision 0008): an empty program checked with the library's own diagnostics on.
        empty = os.path.join(work, "empty.cee")
        with open(empty, "w") as f:
            f.write("fn main() {}\n")
        # A generic impl for a built-in type is made only where something uses it (ADR 0449 §8), so the empty program
        # never checks its body: this one uses each of lib/'s once (ADR 0456 §6).
        instances = os.path.join(work, "instances.cee")
        with open(instances, "w") as f:
            f.write(LIBRARY_INSTANCES)
        steps = [
            ("fixed point", py + [f"{HERE}/fixed_point.py", "--stage0", cee, "--work", os.path.join(work, "fp"),
                                  "--manifest", os.path.join(work, "fixed-point.json")]),
            ("corpus", run_corpus + ["--corpus", corpus, "--check-leaks"]
             + (["--shard", args.shard] if args.shard else [])),
            # An imported C enum whose integer is unsigned (`enum color: u32`), built and run (POSIX).
            ("unsigned enum", run_corpus + ["--corpus", unsigned_enum_corpus(work), "--family", "ffi",
                                            "--cflag=-Werror"]),
            # The runtime's own `struct sockaddr_vm`, which it declares where the C library has no
            # <linux/vm_sockets.h> (musl without the kernel's headers), taken here where the header is there (Linux).
            ("vsock header", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--filter", "adr0292-vsock",
                                           "--cflag=-DCEE_NO_VM_SOCKETS_HEADER", "--cflag=-Werror", "--check-leaks"]),
            ("run -Werror", run_corpus + ["--corpus", corpus] + run_families + ["--cflag=-Werror"]),
            # Ubuntu's gcc defines _FORTIFY_SOURCE at -O2, so glibc's warn_unused_result and gcc's flow warnings apply
            # to every build there: the generated C and the runtime pass -O2 -Wall -Werror with it (Linux only).
            ("run fortify", run_corpus + ["--corpus", corpus] + run_families +
             ["--cc", "gcc", "--cflag=-O2", "--cflag=-D_FORTIFY_SOURCE=2", "--cflag=-Wall", "--cflag=-Werror"]),
            # Split units (ADR 0082): each program's C files compiled to their own objects, four at once, at -O2.
            ("run split", run_corpus + ["--corpus", corpus] + run_families +
             ["--cflag=-O2", "--build-option=--split", "--build-option=--jobs", "--build-option=4"]),
            # Each `requires`, `ensures`, `invariant` and `debugAssert`, lib's own among them, checked in what C runs
            # (ADR 0440 §12); `run interp` checks them in the interpreter.
            ("run contracts", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--family", "run-fail",
                                            "--build-option=--debug-assertions"]),
            ("run interp", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--family", "run-fail",
                                         "--interp", "--check-leaks"]),
            ("library", [cee, "check", "--library-diagnostics", empty]),
            ("library instances", [cee, "check", "--library-diagnostics", instances]),
            # The executor's poll() fallback (L1 A4b): the async programs with CEESAFE_REACTOR_POLL=1.
            ("reactor poll", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--filter", "async",
                                           "--check-leaks"]),
            # io_uring (ADR 0035, opt-in on Linux): the async programs on it, under the sanitizers.
            ("reactor uring", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--filter", "async",
                                            "--cc", SANITIZER_CC, "--cflag=-O1", "--cflag=-fsanitize=address,undefined",
                                            "--cflag=-fno-sanitize-recover=all", "--check-leaks"]),
            # Work stealing (ADR 0038): the async programs under ThreadSanitizer, which fails a run that races.
            ("run tsan", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--filter", "async",
                                       "--cc", SANITIZER_CC, "--cflag=-O1", "--cflag=-g", "--cflag=-fsanitize=thread"]),
            # Cells and shared dyn boxes (ADR 0084): the Thread.both programs over Mutex, atomics and `dyn … + Share`.
            ("run tsan share", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--filter", "share",
                                             "--cc", SANITIZER_CC, "--cflag=-O1", "--cflag=-g",
                                             "--cflag=-fsanitize=thread"]),
            # Per-thread scratch stacks and FailingAllocator's atomic countdown: threads that each enter frames.
            ("run tsan scratch", run_corpus + ["--corpus", corpus, "--family", "run-pass", "--filter", "thread-scratch",
                                               "--cc", SANITIZER_CC, "--cflag=-O1", "--cflag=-g",
                                               "--cflag=-fsanitize=thread"]),
            ("run asan", run_corpus + ["--corpus", corpus] + run_families +

             ["--cc", SANITIZER_CC, "--cflag=-O1", "--cflag=-Werror", "--cflag=-fsanitize=address,undefined",
              "--cflag=-fno-sanitize-recover=all", "--check-leaks"]),
            ("support", run_corpus + ["--corpus", os.path.join(ROOT, "tests", "support"), "--family", "run-pass",
                                      "--check-leaks"] + [x for f in support for x in ("--with", f)]),
            ("support sweep", py + [f"{HERE}/fault_sweep.py", "--compiler", cee,
                                    os.path.join(ROOT, "tests", "support", "fault", "alloc-sweep.cee")] + support),
            ("hashmap sweep", py + [f"{HERE}/fault_sweep.py", "--compiler", cee,
                                    os.path.join(ROOT, "tests", "support", "fault", "hash-map-sweep.cee")]),
            # Arrays whose elements need drop (ADR 0198 phase 2): no leak whichever allocation fails.
            ("arrays sweep", py + [f"{HERE}/fault_sweep.py", "--compiler", cee,
                                   os.path.join(ROOT, "tests", "support", "fault", "arrays-that-drop-sweep.cee")]),
            ("mutations", py + [f"{HERE}/mutation_suite.py", "--compiler", cee]),
            ("fault sweep", py + [f"{HERE}/fault_injection.py", "--compiler", cee, "--corpus", corpus]),
            ("cancel sweep", py + [f"{HERE}/cancel_sweep.py", "--compiler", cee, "--corpus", corpus]),
            ("packages", py + [f"{HERE}/package_tests.py", "--compiler", cee]),
            ("fmt snapshots", py + [f"{HERE}/fmt_snapshots.py", "--compiler", cee]),
            ("dns", py + [f"{HERE}/dns_check.py", "--compiler", cee]),
            ("sendfile", py + [f"{HERE}/sendfile_check.py", "--compiler", cee]),
            ("udp", py + [f"{HERE}/udp_check.py", "--compiler", cee]),
            ("clock", py + [f"{HERE}/clock_check.py", "--compiler", cee]),
            ("heap", py + [f"{HERE}/heap_check.py", "--compiler", cee]),  # ADR 0307 (glibc; passes elsewhere)
            ("random", py + [f"{HERE}/random_check.py", "--compiler", cee]),
            # Aes256Gcm (ADR 0135) on the long list of cases, compiled only (the corpus has the short one).
            ("cipher", py + [f"{HERE}/aes_gcm_check.py", "--compiler", cee]),
            # Sha256 and HmacSha256 on the CPU's instructions (ADR 0337) against a copy on lib/std's own code and
            # Python's hashlib, on messages up to 1 MiB, compiled only.
            ("sha256", py + [f"{HERE}/sha256_check.py", "--compiler", cee]),
            # lib/std's ChaCha20Poly1305 on AVX2 against its own code and OpenSSL (ADR 0339)
            ("chacha", py + [f"{HERE}/chacha_check.py", "--compiler", cee]),
            ("montgomery", py + [f"{HERE}/montgomery_check.py", "--compiler", cee]),
            # Deflate, zlib and gzip (ADR 0196) on the long lists against Python's zlib, snappy against libsnappy
            # (where installed) and tools/oracles/snappy_model.py, zstd against libzstd (where installed) and
            # tools/oracles/zstd_model.py, the leak check, the allocation sweep and a minute of each fuzzer under
            # ASan and UBSan, compiled only.
            ("codecs", py + [f"{HERE}/codec_check.py", "--compiler", cee, "--fuzz-seconds", "60"]),
            ("console input", py + [f"{HERE}/console_input_check.py", "--compiler", cee]),
            ("file locks", py + [f"{HERE}/file_lock_check.py", "--compiler", cee]),  # ADR 0220
            ("file maps", py + [f"{HERE}/file_map_check.py", "--compiler", cee]),  # ADR 0232
            ("terminals", py + [f"{HERE}/terminal_check.py", "--compiler", cee]),  # ADR 0221
            ("raw terminal", py + [f"{HERE}/raw_terminal_check.py", "--compiler", cee]),  # ADR 0468
            ("child terminal", py + [f"{HERE}/child_terminal_check.py", "--compiler", cee]),  # ADR 0470
            ("signals", py + [f"{HERE}/signal_check.py", "--compiler", cee]),
            ("children", py + [f"{HERE}/child_check.py", "--compiler", cee]),  # ADR 0169
            ("processes", py + [f"{HERE}/process_check.py", "--compiler", cee]),  # type-system.md §26.5
            ("budgets", py + [f"{HERE}/budget_check.py", "--compiler", cee]),  # ADR 0170
            ("shared", py + [f"{HERE}/shared_check.py", "--compiler", cee]),  # ADR 0172
            ("handover", py + [f"{HERE}/handover_check.py", "--compiler", cee]),  # ADR 0173
            ("isolated", py + [f"{HERE}/isolated_check.py", "--compiler", cee]),  # ADR 0175
            ("bound", py + [f"{HERE}/bound_check.py", "--compiler", cee]),  # ADR 0186
            ("slices", py + [f"{HERE}/slice_check.py", "--compiler", cee]),  # ADR 0189
            # The stack switch, told to the sanitizers (ADR 0189 §2.6).
            ("slices asan", py + [f"{HERE}/slice_check.py", "--compiler", cee, "--cc", SANITIZER_CC, "--cflag=-O1",
                                  "--cflag=-Werror", "--cflag=-fsanitize=address,undefined",
                                  "--cflag=-fno-sanitize-recover=all"]),
            ("slices tsan", py + [f"{HERE}/slice_check.py", "--compiler", cee, "--cc", SANITIZER_CC, "--cflag=-O1",
                                  "--cflag=-g", "--cflag=-fsanitize=thread"]),
            ("bluetooth", py + [f"{HERE}/bluetooth_check.py", "--compiler", cee]),  # ADR 0177
            ("secrets", py + [f"{HERE}/secrets_check.py", "--compiler", cee]),  # ADR 0242
            ("device keys", py + [f"{HERE}/device_key_check.py", "--compiler", cee]),  # ADR 0275
            ("notifications", py + [f"{HERE}/notify_check.py", "--compiler", cee]),  # ADR 0243
            ("push", py + [f"{HERE}/push_check.py", "--compiler", cee]),  # ADR 0244
            ("image", py + [f"{HERE}/image_check.py", "--compiler", cee]),  # ADR 0266
            ("print", py + [f"{HERE}/print_check.py", "--compiler", cee]),  # ADR 0178
            ("pdf pages", py + [f"{HERE}/pdf_pages_check.py", "--ceesafec", cee]),  # ADR 0418
            ("window", py + [f"{HERE}/window_check.py", "--compiler", cee]),
            ("foreign alloc", py + [f"{HERE}/foreign_alloc_check.py", "--compiler", cee]),
            ("frame stacks", py + [f"{HERE}/frame_stack_check.py", "--compiler", cee]),
            ("frame rooms", py + [f"{HERE}/frame_rooms_check.py", "--compiler", cee]),  # ADR 0395
            ("alloc counting", py + [f"{HERE}/alloc_counting_check.py", "--compiler", cee]),
            ("embedding", py + [f"{HERE}/embed_check.py", "--compiler", cee]),
            ("wakes", py + [f"{HERE}/wake_check.py", "--compiler", cee]),
            ("tests", py + [f"{HERE}/test_command_check.py", "--compiler", cee]),
            ("cli", py + [f"{HERE}/cli_check.py", "--compiler", cee]),
            ("astjson", py + [f"{HERE}/ast_json_check.py", "--compiler", cee]),  # ADR 0393
            ("calendar", py + [f"{HERE}/calendar_differential.py", "--compiler", cee]),  # ADR 0390
            ("unused code", py + [f"{HERE}/unused_code_check.py", "--ceesafec", cee]),
            ("trust count", py + [f"{HERE}/trust_count.py", "--check"]),  # spec/threat-model.md §3.1
            ("runtime panics", py + [f"{HERE}/runtime_panics_check.py"]),  # ADR 0439 §2.4
            ("audit", py + [f"{HERE}/audit_check.py", "--compiler", cee]),  # ADR 0434
            ("stack", py + [f"{HERE}/stack_check.py", "--compiler", cee]),  # ADR 0455
            ("fix paths", py + [f"{HERE}/fix_paths_check.py", "--compiler", cee]),
            ("collections", py + [f"{HERE}/collection_properties.py", "--compiler", cee, "--sweep"]),
            ("freestanding", py + [f"{HERE}/freestanding_check.py", "--compiler", cee, "--corpus", corpus]),
            ("spec", py + [f"{HERE}/spec_check.py", "--ceesafec", cee]),
            ("guide", py + [f"{HERE}/guide_check.py", "--ceesafec", cee]),
            ("book", py + [f"{HERE}/book_check.py", "--ceesafec", cee]),
            ("debugger", py + [f"{HERE}/debugger_check.py", "--ceesafec", cee]),
            ("mcp api", py + [f"{HERE}/mcp_api_check.py", "--compiler", cee]),
            # The language server keeps open documents in step with the package's files (tooling.md §2.2).
            ("lsp sync", py + [f"{HERE}/lsp_sync_check.py", "--compiler", cee]),
            # The parser's messages for forms other languages write (spec/diagnostics.md): one error each.
            ("habit messages", py + [f"{HERE}/habit_messages_check.py", "--compiler", cee]),
            ("mcp package", py + [f"{HERE}/mcp_package_check.py", "--compiler", cee]),
            ("mcp test", py + [f"{HERE}/mcp_test_check.py", "--compiler", cee]),
            ("fix kinds", py + [f"{HERE}/fix_kinds_check.py", "--compiler", cee]),
            ("never panics", py + [f"{HERE}/never_panics_check.py", "--compiler", cee]),
            ("facts", py + [f"{HERE}/facts_fuzz.py", "--compiler", cee]),  # ADR 0441 §5
            ("clauses", py + [f"{HERE}/clauses_fuzz.py", "--compiler", cee]),  # ADR 0440 §2.5
            ("scaling", py + [f"{HERE}/check_scaling.py", "--compiler", cee]),  # ADR 0444 §2.1
            ("linear", py + [f"{HERE}/linear_fuzz.py", "--compiler", cee]),  # ADR 0443 §6
            ("ownership", py + [f"{HERE}/ownership_fuzz.py", "--compiler", cee]),  # ASSURANCE_ROADMAP.md, 6a
            ("unassigned", py + [f"{HERE}/unassigned_fuzz.py", "--compiler", cee]),  # ADR 0446 §5
            ("instances", py + [f"{HERE}/instances_fuzz.py", "--compiler", cee]),  # ADR 0448 §6
            ("no links", py + [f"{HERE}/no_links_check.py", "--ceesafec", cee]),  # ADR 0299 §2.4, on Linux
            ("built-in impls", py + [f"{HERE}/built_in_impls_fuzz.py", "--compiler", cee]),  # ADR 0449 §6
            ("cbind", py + [f"{HERE}/cbind_check.py", "--ceesafec", cee]),
            ("cbind zlib", py + [f"{HERE}/cbind_zlib_check.py", "--ceesafec", cee]),
            ("signing", py + [f"{HERE}/signing_check.py", "--ceesafec", cee]),
            ("const statics", py + [f"{HERE}/const_statics_check.py", "--ceesafec", cee]),
            ("android dex", py + [f"{HERE}/gen_android_dex.py", "--check"]),
            # ADR 0330 §2.4: the hosted runtime still compiles for CosmoOS, against the checkout $COSMOOS names.
            ("cosmoos rt", py + [os.path.join(ROOT, "integrations", "cosmoos", "rt_check.py"),
                                 "--cosmoos", os.environ.get("COSMOOS", "")]),
            # The release's seed job builds HEAD from the stage 0 (0.95.117): the compiler's own sources may use only
            # what it accepts (docs/release.md, step 2). Committed sources only.
            ("release chain", ["sh", f"{HERE}/bootstrap_release.sh", stage0, "HEAD",
                               os.path.join(work, "chain", "ceesafec")]),
        ]
        if args.steps is not None:
            wanted = [name.strip() for name in args.steps.split(",")]
            unknown = [name for name in wanted if name not in {step for step, _ in steps}]
            if unknown:
                parser.error(f"no step named {', '.join(map(repr, unknown))}")
            steps = [step for step in steps if step[0] in wanted]
        for name, argv in steps:
            if name == "reactor uring" and platform.system() != "Linux":
                print(f"{name:14} skip io_uring is Linux's (ADR 0035)")
                sys.stdout.flush()
                continue
            if name == "release chain" and (platform.system() == "Windows" or not os.path.isfile(stage0)):
                why = ("the chain is a shell script" if platform.system() == "Windows" else
                       f"no stage 0 at {stage0}: give --release-stage0 <ceesafec 0.95.117> (bootstrap/reference.md)")
                print(f"{name:14} skip {why}")
                sys.stdout.flush()
                continue
            if name == "cosmoos rt" and not os.path.isdir(os.environ.get("COSMOOS", "")):
                print(f"{name:14} skip no CosmoOS checkout: set COSMOOS (ADR 0330 §2.4)")
                sys.stdout.flush()
                continue
            if name == "unsigned enum" and platform.system() == "Windows":
                print(f"{name:14} skip MSVC gives every enum `int` (type-system.md §31.6)")
                sys.stdout.flush()
                continue
            if name == "run fortify" and platform.system() != "Linux":
                print(f"{name:14} skip _FORTIFY_SOURCE and gcc are checked on Linux (glibc)")
                sys.stdout.flush()
                continue
            if name in ("run tsan", "run tsan share", "run tsan scratch") and platform.system() == "Windows":
                print(f"{name:14} skip ThreadSanitizer is not on Windows' compilers here")
                sys.stdout.flush()
                continue
            env = dict(os.environ, CEESAFE_REACTOR_POLL="1") if name == "reactor poll" else None
            if name == "reactor uring":
                env = dict(os.environ, CEESAFE_REACTOR_URING="1")
            p = subprocess.run(argv, cwd=ROOT, capture_output=True, text=True, env=env)
            lines = [line for line in (p.stdout + p.stderr).splitlines() if line.strip()]
            summary = " | ".join(lines[-3:]) if name in ("corpus", "run -Werror", "run asan", "support",
                                                         "reactor poll", "reactor uring", "run tsan",
                                                         "run tsan share", "run tsan scratch") else (
                lines[-1] if lines else "(no output)")
            ok = p.returncode == 0
            if name in ("freestanding", "cbind zlib", "signing", "unused code") and p.returncode == 2:
                print(f"{name:14} skip {summary}")  # no clang (or no zlib.h) on this host: not a pass
                sys.stdout.flush()
                continue
            failures = {line.split()[1] for line in lines if line.startswith("FAIL ")}
            if name == "run -Werror" and not ok and failures and failures <= KNOWN_GCC_RUN_FAILURES and is_gcc():
                ok = True
                summary += f" (GCC: {', '.join(sorted(failures))}, recorded)"
            print(f"{name:14} {'ok  ' if ok else 'FAIL'} {summary}")
            if not ok:
                for line in failure_lines(lines):
                    print(line)
            sys.stdout.flush()
            failed += not ok
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

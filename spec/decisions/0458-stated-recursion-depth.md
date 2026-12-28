# ADR 0458 — A stated recursion depth: `@recursionDepth(N)`

- Status: **Accepted**, 2026-12-28 ("Yes, I accept ADR 0458 with those answers."), with §6's recommended answers;
  built 2026-12-28 (§8). Proposed 2026-12-28: the owner asked for it ("Yes"), when told that Phase 5's last open
  item, a bound for a recursion, would need an ADR of its own.
- Before it was built: What §1 says of CosmoOS was read from its `origin/main` with `git show` on 2026-12-28. The
  counts are from ADR 0455 §8.1.
- **Recommended:** a claim the compiler does not check, as `@neverPanics(trusted)` is (ADR 0439 §2.5), with its line
  required, `ceesafec audit` listing it, and `ceesafec stack` counting it (§6).
- Scope:
  - type-system.md §32, a new §32.7;
  - tooling.md §14.1 (`audit`) and §15.1, §15.3, §15.4 and §15.5 (`stack`);
  - diagnostics.md, one code;
  - the checker's attribute rules (`src/check/`);
  - the report (`src/tooling/stack_report.cee`);
  - `tools/trust_count.py`, `tools/stack_check.py`, and ASSURANCE_ROADMAP.md's Phase 5.

## 1. Context

`ceesafec stack` (ADR 0455) adds frame sizes along each root's deepest call path. A recursion is a cycle in the call
graph, and its depth is not known. So the report counts one round of it, says the path "reaches recursion", and the
path's size is then no bound.

What happens then depends on how the check was asked for:
- **With `--limit` given:** a recursion is an error.
- **Under the kernel's default 16 KiB** (`--kernel cosmoos`, ADR 0455 §8 item 8): it is only a warning. Of CosmoOS's
  241 kernel ports, 7 reach a recursion. Every one is bounded by its data, and an error would fail their builds with
  no way to say so.

The recursions:

| Function | Port | What bounds it |
|---|---|---|
| `freeLevel(table, fmt, level)` | `kernel/iommu/pt.cee` | It calls itself only while `level < LEVELS - 1`, with `level + 1`, so at most `LEVELS` (4) frames |
| `bytesOf(usage, mods, caps, num)` | `kernel/tty/contty.cee` | A keypad key calls it once more, with a key from `KEYPAD_OFF`, which is no keypad key: 2 frames |
| `walkExtentIndex(…)` | cosmofs, `cosmofs_check.cee` | An index's level, which it checks against `CFS_MAP_LEVELS` (6) before it goes down |
| `csumLevel` and its callers | cosmofs, `cosmofs_csum.cee` | The checksum tree's depth |
| TCP's send path | `kernel-services/network/` | Its segments |

None of these bounds is a fact the compiler has:
- `freeLevel`'s comes from a parameter and a guard;
- `bytesOf`'s comes from the values in a table;
- the file system's comes from data on disk, which the function checks as it reads it.

The person who wrote each one knows the bound. Today there is no place to write it down, so it is not counted, and
the kernel check cannot be an error.

So the gap has two parts:
1. **A path through a recursion has no size.** The report cannot say whether 16 KiB is enough.
2. **The kernel's check stays a warning** for every recursion, bounded or not. A recursion that has no bound passes
   the build the same way as one that does.

## 2. Decision (proposed)

### 2.1 The attribute

```ceesafe
/// Frees `table` and, below the leaf level, every table it points to.
/// Recursion depth: one frame for each level, from the root's 0 to the leaves' LEVELS - 1.
/// Safety: `table` is a table of a tree in `fmt`'s encoding, at `level`.
@recursionDepth(LEVELS)
unsafe fn freeLevel(table: u64, fmt: *iommu_pt_fmt, level: u32) { … }
```

- **What it claims.** `@recursionDepth(N)` on a function or a method says that at
  most N frames of it are active at once on any thread. N is an integer constant expression from 1 to 2^32 − 1, of
  any integer type (a `const`, as `LEVELS`, or a literal).
- **Its doc line.** The doc comment must have a `Recursion depth:` line that says why, as a trusted
  `@neverPanics` must have its `Never panics:` line (N0283).
- **Nothing checks it.** It is a claim, as `@neverPanics(trusted)` is.
  - It costs no memory safety. If it is wrong, the stack can overflow, as it could without it.
  - On a hosted system a guard page still stops the program.
- **N0416.** The rules are refused with one code:
  - a `@recursionDepth` without its line;
  - an N that is not such a constant, or is 0;
  - two of them on one function;
  - one on an `extern "C"` declaration or an interface method.
- **Generics and instances.** It is not part of a function's type or signature, and it says nothing to callers. A
  generic function's claim holds for each of its instances.

### 2.2 What `ceesafec stack` does with it

A recursion is a strongly connected component of the C call graph, as now. The report takes the stated functions
among its members: every C function made from a CeeSafe function with the attribute, each instance on its own.

- **Bounded.** If removing the stated functions leaves the component with no cycle, so that every cycle goes through
  one of them, the recursion is bounded.
  - Let S be the sum of the stated functions' N, and W the component's weight, the sum of its members' frames (what a
    path counts for one round today).
  - Then its depth is at most (S + 1) × W.
  - Between two active frames of stated functions, and before the first, the path is a simple path through the
    rest, at most W.
  - When the component is one function, the path enters at it, so S × W.
- **Not bounded.** A cycle that avoids every stated function leaves the recursion unbounded, as today. The report
  names that cycle's functions, so the person sees which call the claim does not cover.
- **The text form.**
  - The path's line reads `… bytes (an upper bound, with each recursion at its stated depth)` when every recursion
    on it is bounded.
  - A bounded recursion's rows say `(recursion, at most N)`.
  - The JSON's root gets `"bounded"`, and each entry of `cycles` becomes `{"functions", "depth"}`. `depth` is S, or
    null. Since `cycles` changes shape, `version` becomes 2.
- **A stated function in no recursion.** `stack` warns: `warning: '<f>' states @recursionDepth, but no call of the
  C reaches it again`. The C compiler may have turned the recursion into a loop, which is no error.

### 2.3 The checks that use the size

- A path whose recursions are all bounded has a size, compared to its stack and to `--limit` as any path is.
  - With `--limit` given, a bounded recursion is no longer an error by itself.
  - Under the kernel's default, a bounded recursion is no longer a warning.
- **An unbounded recursion keeps today's rules:** an error with `--limit` given, a warning under the kernel's default
  (§6, question 1).
  - The warning now ends: `… reaches recursion with no stated depth: state one with @recursionDepth (type-system.md
    §32.7)`.

### 2.4 `ceesafec audit`

A new row in tooling.md §14.1: `@recursionDepth`, the functions that state a depth. `--list` shows each one with its
place and the first line of its `Recursion depth:` text. `tools/trust_count.py` counts lib/'s claims, which is 0
today: lib/ has none, and the 7 ports' recursions are their own code. threat-model.md §3.1 keeps that count.

## 3. Checks

- **check-fail** for N0416: no `Recursion depth:` line; `@recursionDepth(0)`; `@recursionDepth(n)` with `n` a
  parameter; two of them; one on an `extern "C"` function.
- **check-pass:** a literal, a `u32` const and a `usize` const; a generic function; a method.
- **`tools/stack_check.py`** (clang and gcc), on its program:
  - one function's recursion with a depth: a size of N × its frame, no warning under the kernel's limit, and no error
    with `--limit` past it;
  - a two-function recursion with the depth on one: a size of (N + 1) × W;
  - a three-function recursion where a cycle avoids the stated function: still unbounded, the cycle named, still an
    error with `--limit`;
  - a stated function the compiler turned into a loop: the warning;
  - the JSON's `bounded`, `cycles[].depth` and `version` 2.
- **`audit`:** the row and `--list` on a package with one claim.

## 4. Alternatives

- **A depth the compiler checks.** Have the compiler prove the bound, for example by naming a parameter that rises
  under a guard at every recursive call: `@recursionDepth(LEVELS, by: level)`.
  - It would cover `freeLevel`, but none of the others, whose bounds come from tables and from disk.
  - It needs the facts of ADR 0440 §2c across calls, which they do not carry today.
  - It could come later as a checked form of the same attribute, as `@neverPanics` has both forms.
- **A depth counted at run time.** A debug build could count each stated function's active frames and trap past N.
  - It needs a counter per thread, and the kernel has no thread-local storage that the compiler can use.
  - In a hosted program, the guard page already traps.
  - Left out.
- **A bound on the whole path,** `@stackBytes(4096)` on a root.
  - It would say what to check, not why it holds, and the report could not count anything from it.
  - `--limit` already says it per build.
- **Making the kernel's recursion an error now.** It would fail the 7 ports until each one states its depth, and they
  are another repository's code. §6's question 1 offers it as the next step instead.
- **A comment the report reads** (`// stack: depth 4`). Comments carry no meaning in CeeSafe elsewhere, and `audit`
  could not list it as a claim.

## 5. Consequences

- A kernel port can say how deep its recursion goes, and the 16 KiB check then counts it. With all 7 stated, a
  CosmoOS build's stack check has no warning.
- A wrong claim makes a stack overflow possible where the report said there was room. That is the same trade as
  `@neverPanics(trusted)`, and `audit` lists each claim for review.
- The report's JSON changes `cycles`, so its `version` is 2. The MCP tool `ceesafe_stack` passes the document on, so
  its users see the change.

## 6. Recommendation and questions

**Build §2 as written.** Questions for the owner:

1. **An unbounded recursion under the kernel's default: does it stay a warning?** *Recommended:* yes, in this ADR.
   Once CosmoOS's 7 ports state their depths (CosmoOS's change), a later release makes it an error, as with
   `--limit`.
2. **The checked form (`by: parameter`) now, or later?** *Recommended:* later. It covers one of the 7, and needs
   facts across calls.
3. **The spelling.** *Recommended:* `@recursionDepth(N)`. It names what N counts. `@maxDepth` and `@recursion(N)` were
   weighed, and are shorter but less clear.

## 7. Tests

§3's checks, with expected values written by hand from the sizes `.su` files give. Each new case in
`tools/stack_check.py` checks the 0.95.133 behaviour fails it, where there is a behaviour to fail.

## 8. As built

Built 2026-12-28 on `main` at 526c05bf (0.95.133 and pull request 122), with §6's answers:
- an unbounded recursion stays a warning under the kernel's default;
- the checked form is left for later;
- the spelling is `@recursionDepth(N)`.

- **The checker.** `readRecursionDepth` in `src/check/effects.cee`. The attribute is allowed on a function, on a
  method of a struct or enum, and on an impl's method. N is read with `synth`, and must come out as an integer
  constant. A parameter's name is refused before that, so it does not look like an unknown name. The depths are
  kept in `Checker.recursionDepths`, by syntax, so a generic function's instances share them.
- **The report** (`src/tooling/stack_report.cee`).
  - `stackStated` reads each C function's depth from `stackNames`.
  - `stackBounds` decides each recursion, with a depth-first walk for a cycle that avoids the stated functions.
  - `stackDepths` counts S × W or (S + 1) × W, and carries `unbounded` beside `recursive`, so the checks of §2.3 use
    it.
  - `recursionNote` writes the rows' notes.
- **`audit`** (`src/tooling/audit.cee`): the `@recursionDepth` row, the `--list` line with its reason, and
  `recursionDepthClaims` and the sites' `reason` in the JSON. `tools/trust_count.py` adds a column, 0 for each
  library, and threat-model.md §3 has a row for the claim.
- **Four changes from §2, made while building:**
  1. **The code is N0379, not N0416.** N04xx are warnings (diagnostics.md), and N0379 is free in the 03xx errors,
     next to `@neverPanics`'s N0374.
  2. **Placement is N0290.** A repeated `@recursionDepth`, and one on a C function or an interface method, get the
     message and code that every attribute gets there. N0379 is for the attribute's own rules.
  3. **A loop is still a recursion.** §2.2's warning said the C compiler may have made a loop of the recursion.
     The graph is read from the C before it is optimised, so a self-call that becomes a loop is still a cycle, and is
     bounded by its depth. The warning is for a function that is in no recursion at all, and says so: `'<f>' states
     @recursionDepth, but it is in no recursion: no call in the C reaches it again`.
  4. **The warning's ending.** It reads `…: state its depth with @recursionDepth (type-system.md §32.7)`.
  5. **N is a literal or a constant's name, not any constant expression** (found 2026-12-28, when CosmoOS stated
     `walkDir`'s depth). An attribute's argument is parsed as a literal or a name, so `@recursionDepth(CFS_CHECK_NEST
     + 1)` is N0100; CosmoOS gives the sum a `const`. A C constant's `@cvalue` (`IOMMU_PT_LEVELS`) works.
- **Tests**, with expected values written by hand:
  - run-pass `adr0458-recursion-depth`: the accepted forms, which change nothing the program does (15);
  - check-fail `adr0458-recursion-depth`: four N0379 and two N0290;
  - `tools/stack_check.py`, with a program of its own (`DEPTHS`). It checks:
    - 4 rounds of `single`;
    - (3 + 1) rounds of `ping` and `pong`;
    - `tick` and `tock` unbounded, with the note naming `tock -> tock` and an error with `--limit`;
    - no error with `--limit` for a bounded one;
    - the text form;
    - the warning for `plain`;
    - JSON version 2 and `cycles[].depth`;
    - the kernel check silent for the module's `level` once it states 4.
  - 0.95.133 fails all of the new checks.


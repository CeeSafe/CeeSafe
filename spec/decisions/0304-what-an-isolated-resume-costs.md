# ADR 0304 — What an isolated resume costs: a slice's stack taken only for a pause, and polls that leave small loops inlined

- Status: **Accepted** by the owner, 2026-12-04 ("I accept the proposed ADR 0304 Go ahead": §7's five questions as
  recommended). Proposed the same day, written at the owner's request ("Draft the isolation and polls ADR first"), from
  httpserver's h2c profile against Hyper (CeeSafe.Web's Web ADR 0027 §7; httpserver's `CEESAFE_FINDINGS.md`, "What
  the h2c profile against Hyper asks of CeeSafe").
- It revisits ADR 0189's question 2, which chose a pooled stack for every resume over the handoff "and revisit if
  httpserver's numbers with a slice show the switch in its profile". They now do, though the switch itself is the
  smaller part (§1.3).
- Scope: the hosted runtime's executor (`runtime/hosted/ceesafe_rt_async.c`: the slice's stacks, the bound's
  bookkeeping at each resume), the C backend's polls in counted loops (`c_polls.cee`, `rt.h`'s `CEE_CHUNK_END`), and,
  as a question only, the budgets' counting (`runtime/core/ceesafe_rt_core.c`). No change to the language, to what a
  program means, to where a task may pause or be ended, or to a build without polls or without a slice.

## 1. Context

### 1.1 What was measured

On the Xeon that runs httpserver's Elixir and Rust benchmarks (`rq`), with ceesafec 0.95.48 and CeeSafe.Web
`38e7c02`: httpserver's benchmark server as one worker on one CPU (`CW_PROCS=1`, `taskset -c 0`), `h2load` on two
other CPUs, h2c `GET /small`, 16 connections, one request at a time on each, 10 s after 1 s of warm-up. Three
rounds, the five builds interleaved in each; the rounds agree within 1.5 %.

| Build | What it leaves out | Requests a second (3 rounds) | Mean | µs a request |
|---|---|---|---:|---:|
| default | nothing: isolated connections (ADR 0175), polls (ADR 0186), a 2 ms slice (ADR 0189) | 44 626 / 44 778 / 44 899 | 44 768 | 22.34 |
| `CW_RUN_SLICE_MS=0` | the slice | 48 480 / 49 004 / 48 830 | 48 771 | 20.50 |
| `CW_ISOLATED=0` | isolation, and so the slice (`App.runShared`) | 50 439 / 50 222 / 50 703 | 50 455 | 19.82 |
| `--no-polls` | polls, and so the bound and the slice | 50 822 / 51 521 / 50 756 | 51 033 | 19.60 |
| `--no-polls`, `CW_ISOLATED=0` | all three | 52 524 / 52 407 / 52 980 | 52 637 | 19.00 |

So, a request at a time:

- **The slice costs 1.84 µs** (22.34 − 20.50), 8.2 % of the request.
- **Polls, with no slice, cost 0.90 µs** (20.50 − 19.60).
- **Isolation, with no slice, costs 0.68 µs** (20.50 − 19.82).
- Polls and isolation together cost 1.50 µs (20.50 − 19.00), about the sum of the two (1.58): they are separate
  costs.
- **All three cost 3.34 µs, 15 % of the request**; without them the server answers 17.6 % more requests a second.
  Hyper answers 67 000 on the same CPU. The rest of the gap is elsewhere (Web ADR 0027 §7: system calls, the clock,
  allocations, and copies).

Counted with uprobes over 5 s at the same load (Web ADR 0027 §7), a request is 16 resumes of isolated tasks, 29
calls of `cee_slice_switch`, 24 clock reads and 8.6 `ceesafe_budget_retain`.

### 1.2 Where it goes

`perf record` on the worker for each build (2 999 Hz, 7 s), as a share of the samples times the µs of a request.
The differences between builds are what each mechanism costs. Each is within about 0.1 µs: the samples are a few
thousand a symbol.

**The slice (1.84 µs)**:

| What | default | no slice | Difference |
|---|---:|---:|---:|
| The clock (`[vdso]`, `clock_gettime`, `ceesafe_async_now`): `cee_slice_resume`'s `since` (ADR 0193) at each resume | 0.90 | 0.35 | 0.55 |
| `cee_slice_switch` and `cee_slice_main`: two switches a resume | 0.24 | — | 0.24 |
| `cee_exec_loop`: `cee_slice_stack_for` and `cee_slice_give` inlined in it, the paused queue's checks | 0.73 | 0.53 | 0.20 |
| `cee_resume_isolated` and `setjmp`, on the slice's stack | 0.31 | 0.16 | 0.15 |
| Spread over the rest: mispredicted returns after each switch (ADR 0189 §5.1 saw the same), a second stack's lines in the cache | | | about 0.7 |

**Polls, with no slice (0.90 µs)**:

| What | polls | no polls | Difference |
|---|---:|---:|---:|
| The executor's loop (`cee_exec_loop`, against `cee_exec_tasks` without polls): `cee_bound_resume` and `cee_bound_waited` at each resume (an epoch, three or four atomic stores, `cee_bound_of`'s walk up the units, `ceesafe_poll_clear` called, not inlined) | 0.53 | 0.30 | 0.23 |
| Small functions no longer inlined: `same`, `isText`, `named`, `goodName`, `goodValue` (HPACK and the header checks), `Ascii.equalsIgnoringCase`, `HeaderBlock.value`, and the callers' share in `startStream` and `writeOutput` | 0.55 | 0.15 | about 0.40 |
| Polls in the loops that remain, and the rest | | | about 0.25 |

**Isolation, with no slice (0.68 µs)**:

| What | isolated | shared | Difference |
|---|---:|---:|---:|
| The unit's budget (ADR 0170, ADR 0290): `ceesafe_budget_retain` at each task made and `budget_unname` at its end (an atomic add on `refs`), `budget_take` at each allocation (a compare-and-swap on `held` at each level of nested budgets: the unit's, then the worker's) | 0.55 | 0.14 | 0.41 |
| The jump point (`cee_resume_isolated`, `__sigsetjmp`) at each resume | 0.15 | 0.03 | 0.12 |
| The rest: the unit's records (`cee_units_at`, `cee_units_remove`, `ceesafe_async_isolate_next`) and spread | | | about 0.15 |

### 1.3 Why the small functions are no longer inlined

GCC 13 at `-O2`, asked why (`-fopt-info-inline-optimized-missed`, on the C ceesafec emits, with and without its
first line, `#define CEE_POLLS 1`):

- **Without polls**, `same` (`hpack.cee:496`, a length test and a loop comparing bytes) is refused by the early
  inliner ("growth 7 exceeds `--param early-inlining-insns`"), and inlined later by the IPA inliner.
- **With polls**, the same calls are refused for good: "call is cold and code would grow at least by 24", then
  "`--param max-inline-insns-auto` limit reached". `isText`, `named` and `goodName` are refused the same way.

The poll is not what is slow: `ceesafe_poll_slow` is already `CEE_COLD`, and the test is a relaxed load and a
branch. The shape is. ADR 0186 §2.2 runs an innermost counted loop in chunks of 1 024 iterations: an outer loop
that polls and computes the chunk's end (`CEE_CHUNK_END`) around the loop, which tests against that end. That shape
makes a four-line function more than three times as large in GCC's estimate (growth 7 against 24 or more), which
puts it over the limit for inlining without a hint. Clang was not asked.

### 1.4 Why the slice's switch is not the whole of it

ADR 0189 §5.1 measured the switch on an M1 at 27 to 40 ns a resume, and set the handoff aside for its complexity
against that number. On the Xeon the two switches cost about 15 ns a resume, close to that probe. They are 0.24 µs
of the slice's 1.84. The rest comes from running each resume on a stack of its own: the clock read that ADR 0193
added to each resume (0.55), the pool's take and give with the paused list's walk (0.20), a jump point set on that
stack (0.15), and about 0.7 spread over code that runs after the switch. A server's resume is short (16 a request,
about 1.4 µs each), so this per-resume overhead is a large part of it. The probe's 100-iteration body showed the
same effect: 90 ns against 51.

## 2. Proposal

### 2.1 With a slice, the executor's loop itself runs on a pooled stack, and only a pause takes a new one

This is ADR 0189 §4's handoff, in a form that avoids two of the complications listed there.

1. **One switch for the run, not two a resume.** When the outermost executor loop (`cee_bound.depth == 1`) starts on
   a thread with a slice in force, it switches once to a stack from the thread's pool and runs the loop there. A
   resume, of a unit's task or of any other, is then a plain call on that stack, under a jump point (point 3). The
   thread's own stack, with `main`'s frames, waits under the run and is never under a task. That avoids ADR 0189
   §4's "first pause leaving the thread's own stack (and `main`'s frames) under a task".
2. **A pause leaves the stack with its task.** A poll that may pause (ADR 0189 §2.3's conditions, unchanged)
   switches to a fresh stack from the pool, on which a new instance of the loop starts. The paused task keeps the
   stack it ran on, with the old loop's frames under it, as `cee_unit.paused` keeps it today.
3. **One jump point a loop instance, not one a resume.** The jump point a trap returns to is set in the loop's frame
   on its own stack, once, and again after each trap. Every resume on that stack is above it, so a `longjmp` never
   crosses stacks (ADR 0189 §2.2 point 2 holds). The loop's state is in `cee_exec`, not in its locals, so a jump
   loses nothing. `cee_exec.jump` names the jump point of the stack running.
4. **Going on with a paused task.** When the live loop takes a paused task, it switches to that task's stack. The
   poll returns and the task runs on. When the resume ends, it returns into the old loop's frames. The old loop
   sees that it is not the live one (a generation number in `cee_exec`), hands over the resume's result, and
   switches back to the live loop. The live loop treats that result as it treats a resume's today. The old stack
   is then free. Its frames are left as they are, and a later switch to it starts its loop again from the
   beginning, as for any free stack. This is the "stale loop that must hand its result over" of ADR 0189 §4. It
   is one function, `cee_slice_hand_back`, at one point in the loop.
5. **The run ends** when the live loop sees the root returned. It switches back to the thread's own stack and
   returns through `cee_exec_loop` as today. The pool is emptied there (`cee_slice_end`).
6. **Without a slice, and inside a nested `Async.run`, nothing changes.** Resumes run on the executor's stack under a
   jump point each, as today.

Expected effect: the slice's per-resume cost goes, except the clock read (§2.2). That is about 1.84 − 0.55 = 1.3 µs
of h2c's 22.3, at most about 6 %. A task that is paused pays two switches at the pause and two when it goes on, as
it does today.

### 2.2 The clock read stays here; the clock ADR may remove it

ADR 0193 times each sliced resume from `since`, one clock read at each, so that the bound counts the time a task
ran. This ADR keeps that read: changing what the bound measures belongs with the other 23 clock reads of a request,
in the next ADR (the clock: one read a turn of the executor, used by the resumes it runs). If that ADR takes the
turn's reading for `since`, the 0.55 µs goes as well. The bound would then be late by at most one turn, which is
shorter than a slice.

### 2.3 Polls: the resume's bookkeeping made smaller

- `cee_bound_of`'s walk up the units (`u->bound_ms`, then each `outer`) is done once, when a unit is made, and kept
  on the unit (`u->bound_in_force`). A unit's own bound is set when it is made (`spawnIsolatedBound`). Only the
  fallback, `Async.runBound`'s run-wide bound, can change during the run, and it stays one relaxed load at each
  resume.
- `ceesafe_poll_clear` is inlined (it is an atomic store to the thread's word and a test of `ceesafe_poll_any`).
- `cee_bound_begin`'s three stores to `running_bound` and `epoch` become two: the epoch, then the bound. The store
  of 0 between them exists so that the monitor never pairs an old bound with a new epoch. One 64-bit store of the
  pair (`epoch` and the bound in ms, 32 bits each, the bound saturated at about 49 days) does the same in one write
  on 64-bit targets. 32-bit targets keep the three stores.

Expected effect: most of the 0.23 µs.

### 2.4 Polls: a counted loop that keeps small functions inlined

The aim is a shape that GCC and Clang estimate at about its size without polls. Three candidates, to be measured
(§6 step 2) before one is chosen:

- **(a) A poll before a short loop, chunks only for a long one.** If the trip count is at most a chunk
  (`end - start <= 1024`), one `CEE_POLL` before the plain loop; otherwise the chunked loop. This duplicates the loop
  body, so it helps only if the compiler prices the long branch as cold (`__builtin_expect`). It might not.
- **(b) The chunk's end folded into the loop's test.** One loop, `i < end`, with `end` lowered to the chunk's end
  and a poll on the rare iteration where `i` reaches it: `if (i == chunk_end) { CEE_POLL; chunk_end = min(end, i +
  1024); }` at the top. There is no nested loop, and the poll is a cold block. This is closest to what the C
  compiler sees without polls.
- **(c) An inlining hint for small functions with polls.** The backend marks `static inline` a function whose
  body is below a size. This works around the shape rather than changing it.

The recommendation (§7, question 3) is (b) if it brings back the inlining. It keeps ADR 0186 §2.2's guarantee: a poll
at least every 1 024 iterations of a counted loop, and at every other loop's header.

Expected effect: most of the 0.40 µs on h2c. ADR 0186 §5.1's benchmarks (`parsing` +24 %, `const-flags` +27 % with
polls) are measured again, since their loops have the same shape.

### 2.5 Not proposed here: the budget's atomics (a question only)

A budget is counted with atomic operations because it may be charged from more than one thread, and `budget_take`
charges every enclosing budget too. That
costs 0.41 µs a request on h2c. One way out keeps a thread's charges to the current budget in a thread-local
amount, settled at each `ceesafe_budget_swap` (once a resume). The limit would then be checked against the counted
amount plus the thread's own. A budget could go over its limit by what other threads charged during one resume
each. Today a charge that would pass the limit fails at that allocation, whichever thread makes it (ADR 0170: "fails
at whichever limit is reached first"). With the change, a budget could be passed by at most one resume's
allocations on each other thread. That changes a guarantee, so it is a question (§7, question 4), not a
proposal. If the answer is yes, it gets its own ADR.

## 3. What does not change

- Where a task may pause or be ended, what a trap ends, and what `Async.pauses()` and `Async.overruns()` count. So
  does everything a program can observe except time.
- A build without polls, a program without a slice, a nested `Async.run`, the interpreter, freestanding builds, and
  32-bit targets (no slices there, ADR 0189 §2.6).
- The 8 MiB of address space a stack, its guard page, and at most 16 free stacks kept by each executor (ADR 0189
  §2.5). A run with a slice now holds one stack while nothing is paused, as today.

## 4. Options weighed

- **Keep it as it is.** Isolation with a slice costs a server's short requests about 8 % on h2c and polls about 4 %.
  Bounding that cost was ADR 0189's condition for revisiting. httpserver can only choose between a 17 % slower
  server and giving up a guarantee.
- **httpserver turns the slice off by default** (`App.slice` 0). It is 9 % faster today with no change here. A
  request that computes would then be ended at its bound instead of paused, which is the guarantee ADR 0189 exists
  for. That is httpserver's choice to make, not a substitute for this ADR.
- **A cheaper resume on a pooled stack**: keep a stack for each resume but remove the clock read (§2.2) and the
  pool's work. This saves about 0.75 of the 1.84 µs, against about 1.3 for §2.1 (1.84 with §2.2). It is simpler,
  and is the fallback if §2.1's prototype shows a problem under the sanitizers or Windows fibers.
- **ADR 0189 §4's handoff as written**, with the loop on the thread's own stack until the first pause. It saves
  as much as §2.1 but leaves `main`'s frames under a paused task, and a run that ends on a pooled stack has to switch
  back to return. §2.1 avoids both for one switch a run.
- **A safepoint page** (the JVM's poll: a load from a page that the monitor protects, and the fault handled). The
  load has no branch, but the handler needs signals, which ADR 0186 §4 rejected, and Windows would need a vectored
  exception handler. It would not change the chunked loop's shape, which is what blocks the inlining.

## 5. What it costs to get wrong

- **§2.1** touches the trap path. Bugs here would end the wrong unit, or leave an old loop instance where a jump
  lands on it. The contract suite's slice checks (`tools/slice_check.py`, natively, under ASan with UBSan, under
  TSan, and in the Windows workflow with `cl`) and httpserver's `supervisor_check.py` (spin, trap, pause) cover
  these. A new check pauses a task, traps another of the same unit on the live loop, then resumes the first: the
  first must be dropped and its stack freed.
- **§2.3** changes what the monitor reads. A torn read of the pair on a 32-bit target is impossible, since those
  keep the three stores.
- **§2.4** changes the C of every counted loop. The emit-c snapshots change, and `tools/bound_check.py`'s
  spinning loops show whether a poll still comes at least every 1 024 iterations.

## 6. Implementation plan (once accepted)

1. **§2.3** first: small, separate, and measured on its own with the five builds of §1.1.
2. **§2.4**: candidates (a), (b) and (c) emitted for `hpack.cee`'s `same` and the benchmarks' loops. GCC's
   `-fopt-info-inline` and Clang's `-Rpass-missed=inline` show which brings the inlining back. Then ADR 0186 §5.1's
   benchmarks and h2c, and the chosen shape in the backend with its snapshots.
3. **§2.1**: the loop on a pooled stack, the handover, and the jump point a loop instance has. It is prototyped
   first on Linux x86-64 and measured; then arm64 (macOS, Linux), Windows fibers, ASan and TSan annotations, then
   FreeBSD, Android and iOS as ADR 0189 §2.6 lists. A slice check is added (§5).
4. httpserver's §1.1 matrix again, with one worker and with four, and Web ADR 0027's comparison with Hyper.
5. type-system.md §40.12, the runtime's comments and ADR 0189's question 2 annotated.

## 7. Questions for the owner

1. Run the outermost executor loop on a pooled stack while a slice is in force, and take a new stack only when a
   task is paused (§2.1), in place of a stack for every resume (ADR 0189 question 2)? Recommended: yes, after the
   prototype of §6 step 3 has been measured, with §4's cheaper resume as the fallback.
2. Leave `since`'s clock read to the clock ADR (§2.2)? Recommended: yes.
3. Change the counted loop's shape so that small functions are inlined again, choosing between §2.4's (a), (b)
   and (c) by measurement? Recommended: yes, expecting (b).
4. Should a unit's budget be counted per thread, settled at each resume, so that it may pass its limit by what
   other threads charge during one resume (§2.5)? Recommended: no for now. Ask again after §2.1 to §2.4 are
   measured, if the budget is still the largest part of isolation's cost.
5. Make the bound's per-resume bookkeeping smaller (§2.3)? Recommended: yes.

## 8. Implementation notes (2026-12-04)

Implemented on `adr/0304-isolated-resume-cost` from `main` at `dfa81450` (0.95.48), §6's steps 1 to 3. Measured on
`rq` as in §1.1: httpserver's benchmark server with CeeSafe.Web `38e7c02`, one worker on one CPU, h2c `GET /small`,
16 connections, three rounds interleaved with the 0.95.48 build of the same sources.

- **§2.3, as proposed, with one deviation**: the epoch and the bound are one 64-bit `stamp` on every target, 32-bit
  ones included. They already used 64-bit atomics for `running_bound`, so the stamp is never read torn, and §5's
  "those keep the three stores" was not needed. A unit keeps `bound_in_force`, and the executor tests its poll word
  before it calls `ceesafe_poll_clear`. **It gained nothing measurable** (44 833 against 44 809 requests a second).
  §1.2's 0.23 µs was not these stores. Annotated, the executor loop's hot spots are the atomic swap of `t->woken`
  after a task parks (a fifth of the loop's samples) and the walk up a task's units in `cee_unit_dead`. Polls
  change neither of them, so the difference between the builds came from how the loop was compiled, not from the
  bookkeeping.
- **§2.4: (b) and (c) together.** (b) alone, the chunk's poll folded into the loop's test as a cold block
  (`CEE_CHUNK_DUE`, then `CEE_CHUNK_END`), lowered GCC's estimate for `same` only from 24 to 21. The early inliner
  still refused it, and the later one hit `max-inline-insns-auto`. Within noise (48 864 against 48 607 without a
  slice). (c) was added: a function with a chunked loop and at most 64 NIR statements is `CEE_POLLED_INLINE`, which
  is `inline` with polls and nothing without. CeeSafe.Web's `same`, `isText`, `named`, `goodName` and `goodValue` are
  inlined again, with 73 functions marked in the benchmark server. Its binary is 1.6 % larger. Result: +1.1 % without
  a slice (49 354 against 48 831) and +1.3 % with the default slice (45 186 against 44 601). The emit-c snapshots
  `adr0186-polls`, `arrays` and `placed-boxes` were updated for the new shape after review.
- **§2.1, with one addition: the loop moves onto a stack when a slice comes into force.** httpserver sets its slice
  from its own async code (`App.run`'s `applyLimits` calls `Async.runSlice`), after the executor's loop has started
  on the thread's own stack. The first build therefore never ran the loop on a stack: still 42 switches a request,
  and no gain. Now, at the top of each turn, an outermost loop on the thread's own stack that finds a slice in force
  starts a loop instance on a pooled stack (`cee_slice_loop_run`) and waits there for the run's end. Only a turn's
  boundary is checked, where no task is running. Counted with uprobes, a request now makes no stack switches
  (42 before) and 30.6 clock reads (33.8). Result: **46 841 against 44 574 requests a second, +5.1 %** over 0.95.48,
  and +3.5 % over §2.3 and §2.4 alone. The slice now costs about 1.0 µs a request (49 161 without it), against
  1.84. Most of what is left is ADR 0193's clock read at each resume, which §2.2 leaves to the clock ADR.
- **How it is built** (`ceesafe_rt_async.c`):
  - A stack has a `mode` (`CEE_STACK_RESUME`: ADR 0189's stack, which runs one task's resumes; `CEE_STACK_LOOP`: the
    executor's loop). It is `dirty` once its frames have been left behind. `cee_slice_take` starts a pooled stack
    again for the mode asked for (`cee_slice_reset`: a fresh frame; on Windows, a fiber made again; ASan's redzones
    cleared; a new TSan fiber), and `cee_slice_hop` switches between any two stacks or the thread's own.
  - `cee_slice_run_here` resumes a unit's task on the loop's stack and remembers the loop's state around it.
    `cee_slice_pause` on the loop's own stack keeps that stack with the task and starts a loop on another, which
    requeues the task first (`cee_slice_loop_main`, `cee_exec_requeue_paused`).
  - `cee_slice_continue` switches to a paused task's stack. When its resume ends in the old loop's frames,
    `cee_slice_run_here` sees that the loop has moved, hands the result over, and leaves the stack to be started
    again.
  - The old path, ADR 0189's stack for each resume, remains for a nested `Async.run` and for when no stack can be had
    (`no_loop`).
- **The check §5 asked for** was already there: `slice_check.py`'s `dies` (a paused task of a unit that another task
  trapped never runs again, and its neighbour finishes), with `trap`, `cancel` and `workers`. All 15 cases pass on
  macOS arm64 and Linux x86-64, and `bound_check.py` passes (33 cases on macOS, 16 on Linux).
- **Four workers** (servers on CPUs 0, 1, 4 and 5, h2load on 2, 3, 6 and 7, three rounds): with 16 connections,
  101 953, 97 147 and 103 913 against 91 654, 87 647 and 97 454, about +9 %. With 128 connections, 99 772,
  112 251 and 110 512 against 107 995, 107 377 and 106 870: within the noise of the rounds, no gain claimed.
- **The benchmark suite with polls** (`benchmarks/run.py --cee-flag=--polls`, 0.95.48 against this branch): all
  within about ±1 % except `vector-growth` (−2.5 %) and `nbody`, rerun three times each: 933.7, 966.0 and 940.7
  against 972.4, 955.0 and 958.3, perhaps 1 to 2 % slower. Neither is a regression this ADR accepts silently: both
  are recorded here for §2.4's chunk test, which moved the counted loop's chunk test into its condition.
- **The contract suite** (`tools/contract_tests.py`) passes on macOS arm64, the release chain from stage 0 0.95.10
  included.

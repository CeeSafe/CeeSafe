# ADR 0306 — A sliced resume's start from the executor's clock, read again once the monitor's tick moves

- Status: **Accepted** by the owner, 2026-12-04 ("I accept the ADR 0306 as written": §7's three questions as
  recommended). Proposed the same day, written at the owner's request ("Start on the clock ADR next"). It is the clock
  ADR that ADR 0304 §2.2 left the per-resume clock read to.
- It amends ADR 0193 §2 (the clock read "when its stack is switched to") and §3's first consequence (the bound's
  accuracy); ADR 0193's other guarantee, that a resume's counted time is never less than the wall time it ran, is
  kept.
- Scope: the hosted runtime's executor (`runtime/hosted/ceesafe_rt_async.c`: `cee_slice_run_here`,
  `cee_slice_resume`, the monitor's loop `cee_bound_watch`, and `ceesafe_async_now` on Windows). No change to the
  language, to `Async.now()`, to timers, to where a task may pause or be ended, or to a build without a slice.

## 1. Context

### 1.1 What was measured

On `rq` as in ADR 0304 §1.1: httpserver's benchmark server, CeeSafe.Web `38e7c02`, one worker on one CPU, h2load on
two others, h2c `GET /small`, 16 connections, one request at a time on each. The server is 0.95.49's runtime
(ADR 0304 implemented). Each call of libc's `clock_gettime` was counted with a uprobe over 5 s and keyed by its
return address, resolved with `addr2line` in a build with `-g`; `ceesafe_async_now`'s own callers were counted the
same way.

| Reads a request | Where | What for |
|---:|---|---|
| 22.36 | `cee_slice_run_here` (inlined in `cee_exec_tasks`) | ADR 0193's `since`: one read at each sliced resume |
| 12.65 | `ceesafe_async_now` called by CeeSafe.Web's code: `http2.run` (7.7), `writeOutput` (1.9), a closure (1.9), `Transports.writeWithin` (1.0) | the library's deadlines: `Deadline.after`, `Async.timeout`, `writeWithin` |
| 0.97 | `ceesafe_clock_realtime` | the `Date` header |
| 0.37 | `cee_exec_tasks` | ADR 0191 §2.1's check whether a millisecond has passed since the last collection |
| 0.53 | `cee_collect`, the monitor (`cee_bound_watch`), `cee_bound_wait_io` | the executor's and the monitor's bookkeeping |
| **36.9** | | |

A request is about 22 sliced resumes, and each reads the clock once on its way in. The read is used only on the
poll's slow path (`cee_slice_poll`), which runs only after the monitor has flagged that resume as past its slice: a
request's tasks almost never get there. The read is paid 22 times a request so that a rare slow path knows when its
resume began.

### 1.2 What the read is for

ADR 0193 measures a sliced resume: `since` is read as the resume begins, and at each poll past its slice the time
since `since` is added to `ran`, which is compared with the bound. Before it, ADR 0189 counted slices times the slice,
which undercounted by the monitor's lateness once a slice. ADR 0193's two guarantees are: what a resume is counted
is never less than the wall time it ran, and it is ended "late by up to one slice and the monitor's lateness, once".

The monitor thread (`cee_bound_watch`) already wakes every quarter of the smallest bound or slice in force (never more often
than once a millisecond), reads the clock, and looks at every executor's stamp. It is the thread that sets a resume's poll
word in the first place.

### 1.3 A prototype

On a local branch from 0.95.49 (`main` at `cfacc43b`), not pushed: the monitor adds one to a global tick each time it
wakes; an executor keeps the clock as it last read it, with the tick it read it at, and reads it again for a resume's
`since` only when the tick has moved (`cee_slice_clock`). `cee_slice_continue`, the switch back to a paused task, still
reads the clock: pauses are rare.

Interleaved rounds on `rq`, 10 s each, 16 connections:

| | 0.95.49 | prototype |
|---|---|---|
| One worker on one CPU, requests a second | 46 206 / 46 968 / 46 508 (mean 46 560) | 48 689 / 48 575 / 48 204 (mean 48 489, **+4.1 %**) |
| Clock reads a request | 36.9 | 14.6 |
| Four workers (`CPUs 0,1,4,5`; h2load on `2,3,6,7`), requests a second | 91 600 / 104 160 / 104 135 | 105 945 / 104 076 / 103 375 (flat) |

With no slice at all (`CW_RUN_SLICE_MS=0`) the same server answered 49 161 (ADR 0304 §8): the slice now costs about
0.3 µs a request, from 1.0 in 0.95.49 and 1.84 in 0.95.48. The four-worker run is limited elsewhere, as in ADR 0304
§8. `slice_check` (15 cases) and `bound_check` (33 cases) pass with the prototype on macOS arm64.

The 0.86 µs saved is more than 22 reads of the vDSO's clock alone (about 25 ns each on this Xeon): the read also
divides the nanoseconds into milliseconds, and the call is in the executor's hottest path.

## 2. Proposal

### 2.1 A resume's `since` from the executor's clock, read again once the monitor's tick moves

- The monitor adds one to `cee_bound_tick` each time it wakes, before it looks at the stamps.
- Each executor keeps `clock_ms`, the clock as it last read it for a resume, and `clock_tick`, the tick then.
  `cee_slice_clock()` returns `clock_ms` while the tick is unchanged, and otherwise reads the clock and keeps the
  reading with the new tick. The tick is one relaxed atomic load, a line written once a monitor period.
- `cee_slice_run_here` (the loop on a stack, ADR 0304 §2.1) and `cee_slice_resume` (ADR 0189's stack for each resume,
  kept for a nested `Async.run` and `no_loop`) take `since` from `cee_slice_clock()`.
- `cee_slice_continue` and `cee_slice_poll` keep reading the clock: they run only after a pause or past a slice.

A reading kept this way was taken at or before the resume began (the clock does not go back), and no longer before it
than one monitor period plus the monitor's lateness: the tick moves each period, and the first resume after it reads
again. So `ran` can be **more** than the wall time a resume ran, by at most that much, once a resume (only the first
slice starts from a kept reading), and never less.

### 2.2 Windows: the counter's frequency read once

`ceesafe_async_now` on Windows calls `QueryPerformanceFrequency` at every read. The frequency is fixed at boot
(Microsoft's documentation of the function says so), so it is read once and kept. This is the only change to
`ceesafe_async_now`.

### 2.3 Left as they are

- **`Async.now()` and timers.** A timer's deadline taken from a kept reading would be early by up to the reading's age,
  and a timer must never fire before its time. `Async.now()` keeps reading the clock.
- **CeeSafe.Web's 12.65 reads** are its own deadlines, three or four a request on an HTTP/2 connection
  (`web_http2/src/serve.cee`: `Deadline.after(limits.writeTimeoutMs)` for each write, `Async.timeout` around each wait
  for a message). They are a library's choice; httpserver's `CEESAFE_FINDINGS.md` passes them to CeeSafe.Web (one
  deadline a batch of writes, a connection's idle deadline moved only when it fires).
- **The `Date` header's realtime read** (one a request) and the executor's 0.9 reads of bookkeeping.

## 3. Consequences

- About 4 % more requests a second for httpserver's h2c under its default slice on one CPU; 22 of 37 clock reads a
  request gone. Nothing changes without a slice, or for a program that does not isolate units.
- **The bound's accuracy** (amends ADR 0193 §3): a resume is never counted less than it ran, as before, and may now be
  counted up to one monitor period (a quarter of the smallest bound or slice in force, never less than 1 ms) plus the
  monitor's lateness more. A unit can be ended that much before it has run its bound, and its first slice can be that
  much shorter. With httpserver's 2 ms slice and 250 ms bound, the period is 1 ms: a request that computes 249 ms
  might be ended. ADR 0193's "late by up to one slice and the monitor's lateness" stays the upper limit.
- `Async.pauses()` may count a pause sooner in a resume's first slice; it is still a count of pauses, not of time.
- The monitor writes a shared line once a period. With many executors on many CPUs, each reads it at each resume;
  it changes at most every millisecond.

## 4. Alternatives

- **A cheaper clock**: `CLOCK_MONOTONIC_COARSE` on Linux (a few ns, but it moves once a scheduler tick, 1 to 4 ms) or
  the CPU's counter (`rdtsc`, `cntvct_el0`). Each is still a read at every resume, saves part of 25 ns, and needs a
  calibration on every system. Rejected: the read is not needed at all.
- **One read a turn of the executor, without the tick**: a turn can run many resumes; a resume late in a long turn
  would be counted the turn's earlier resumes too, without a limit. Rejected.
- **The monitor's `seen_at` as the start**: it is when the monitor first saw the resume, up to a period *after* it
  began, so the bound would undercount, which ADR 0193 removed. Rejected.
- **`Async.now()` from the kept reading**: timers early (§2.3). Rejected.
- **Measure `since` with the stamp's epoch** (count periods the epoch stays the same): the monitor's lateness counted
  once a slice again (ADR 0189's undercount). Rejected.

## 5. Checks

- `slice_check.py` and `bound_check.py` as they are: `measured` (ADR 0193's case: ended after 200 to 300 ms of wall
  time under a 200 ms bound and a 1 ms slice) holds, since a resume is never counted less than it ran.
- A new `slice_check` case, `early`: a unit that computes 90 % of its bound, with many short resumes of other tasks
  before it on the same executor and a slice in force, is never ended (three runs, on macOS arm64 and Linux x86-64).
  It checks the overcount stays under a period.
- The contract suite; the CI workflows (checks, windows, freebsd, linux32) on the branch, by hand.
- httpserver's checks (`supervisor_check --inherit` and `--inherit --shared`, `bus_check`, `ratelimit_check`) with the
  new compiler, and the h2c benchmark on `rq`, one CPU and four workers, as §1.3.

## 6. Plan

1. §2.1, with `early` (§5).
2. §2.2.
3. The contract suite, the CI workflows, httpserver's checks and the benchmark; the results in this ADR's
   implementation notes and ROADMAP §10; then a release by `docs/release.md`, if the owner approves.

## 7. Questions for the owner

1. Accept §3's change to the bound's accuracy: a resume may be counted up to one monitor period (a quarter of the
   smallest bound or slice, never less than 1 ms) more than it ran, so a unit may be ended that much before its bound?
   Recommended: yes. The alternative that keeps ADR 0193's accuracy exactly is the read at each resume, about 4 %.
2. Include §2.2 (Windows: the counter's frequency read once)? Recommended: yes; it is independent and small.
3. Leave CeeSafe.Web's deadlines (§2.3) to a Web ADR, passed on through httpserver's findings? Recommended: yes.

## 8. Implementation notes (2026-12-04)

Implemented on `adr/0306-a-clock-read-a-tick` from `main` at `cfacc43b` (0.95.49), as written; rebased on
`750f3c20` (0.95.50, ADR 0305), which another session released meanwhile.

- **§2.1**: `cee_bound_tick`, one more each time the monitor wakes, before it reads the stamps; each executor's
  `clock_ms` and `clock_tick`; `cee_slice_clock()`, which reads the clock again when the tick has moved, and also each
  time when no monitor runs (`cee_bound_started` is 0: its thread could not be made), so that a reading is never
  kept without a limit. `cee_slice_run_here` and `cee_slice_resume` take `since` from it; `cee_slice_continue` and
  `cee_slice_poll` read the clock as before. The tick and the started flag are relaxed loads.
- **§2.2**: `ceesafe_async_now` on Windows keeps the counter's frequency in a static, read once (relaxed; two threads
  that race write the same value).
- **§5's `early`** is `slice_check.py`'s sixteenth case: a 2 ms slice and a 100 ms bound; while two tasks pass a number
  to and fro for 300 ms, an isolated unit waits 150 ms, then computes 90 ms; three runs, each must finish with no
  overrun and at least 10 pauses. A build whose kept reading is never read again fails all three ("a task ran 153 ms
  without waiting, past its bound of 100 ms"); this one passes. `slice_check` (16 cases) and `bound_check` pass on
  macOS arm64 (33 cases) and Linux x86-64 (16 cases, on `rq`).
- **Measured on `rq`** as §1.3, the final code against 0.95.49, interleaved: one worker on one CPU, 48 241, 48 905 and
  48 295 requests a second (mean 48 480) against 46 729, 46 746 and 46 490 (mean 46 655), **+3.9 %**; 14.7 clock reads
  a request, from 36.9.
- **CI on the branch** (`25e0cb40` and the regenerated documents): checks, windows, freebsd and linux32 green (runs
  47384660817, 47384669809, 47384677848, 47384686860).
- httpserver's packages' tests pass with this compiler (auth 9, root 33, compress 3, vite 3, ws 3, otel 1, static 1).
- **The contract suite** on macOS arm64, before the rebase: 74 steps ok, the fixed point, the release chain from
  0.95.10 and `slice_check` under ASan and TSan among them. `run tsan` failed one async program once while
  httpserver's tests ran beside the suite; the step passed four times after, alone (65 of 65 each). `spec` and `book`
  failed on my own doing: this section edited during the run, and the tag v0.95.50 that the rebase brings in.

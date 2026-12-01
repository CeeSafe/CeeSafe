# ADR 0290 — An isolated child is charged for what it is given

- Status: **Accepted** by the owner, 2026-12-01 ("Yes, I accept the ADRs as written. Go ahead"): every question of §7 as
  recommended. Proposed the same day; released in ceesafec 0.95.41 (the owner: "Take 0.95.41 now"; clay-ea's
  release moves to 0.95.42). First numbered 0288 to 0290, renumbered as clay-ea's ADR 0288 had the number. Raised by httpserver's measurements on the Xeon (its `docs/elixir-benchmark.md`,
  "With ceesafec 0.95.38"): under CeeSafe.Web's per-request isolation a crash leaks about 33 KB and
  `Isolation.report().leakedBytes` counts none of it, so a server that recycles on leaked bytes never recycles.
  Amends ADR 0175 §2.4 ("It is counted") for the bytes; amendment 2's block count for `ceesafec test` is unchanged.

- Scope: the hosted runtime (`ceesafe_rt_async.c`: a unit's beginning and normal end; `ceesafe_rt_core.c`: a forced
  charge between two budgets), lib/std `isolation.cee` (`Isolation.given`), type-system.md §40.10, the corpus. Then
  CeeSafe.Web's isolated relays (`web_http1`, `web_http2`, `web_http3`, `web_transport`) in a Web ADR. No change to
  the language or to the backends.

## 1. Context

- **How a crash is counted.** A unit has a budget of its own (ADR 0175 §2.4, ADR 0170). A budget's `held` is what
  was allocated while it was current, less what was freed while it was current (`budget_take`, `budget_give_back`;
  a block records no budget). At a crash, `leakedBytes` grows by the unit's `held` (`cee_unit_crash`).
- **What that misses.** Two things the unit owns but did not allocate under its budget:
  1. **What it was given.** A child owns its captures (N0349), and its parent allocated them. CeeSafe.Web's HTTP/1.1
     relay gives each isolated request a kit of buffers (Web ADR 0022: the head, the exchange's buffers, the held
     response), made by the connection and reused from request to request. A request that traps keeps the kit, and
     the connection makes another.
  2. **Its root frame.** The child's task block is allocated by `spawnIsolated` under the parent's budget; the unit's
     own budget is made after it (`ceesafe_budget_make` in the unit's beginning).
- **Measured** (httpserver's bench with CeeSafe.Web `bbf01c4`, ceesafec 0.95.38, Linux, one worker, 1 000 requests to
  `/crash`, each on a connection of its own, with a print of `Isolation.report()` at the worker's end):

  | isolation | RSS grew | `leakedBytes` | counted |
  |---|---|---|---|
  | per connection (Web ADR 0016) | 48 928 KiB | 41 224 000 B (40 258 KiB) | 82 % |
  | per request (Web ADR 0017) | 32 568 KiB | 0 | 0 % |

  The `/crash` handler traps before it allocates anything, so the request's unit holds nothing of its own: all
  33 KB a crash is the kit and the frame. Per connection, the uncounted 8 KB a crash is most likely the connection
  task's frame and what `acceptIsolated` hands it (not measured apart).
- **What it costs.** httpserver replaces a worker past `recycleLeakedBytes` (64 MiB) or `recycleCrashes`. Under
  per-request isolation only the count can fire; with it off, four workers grew to 335 MiB in 11 s at 1 000 crashes a
  second, and would have gone on to the machine's limit.
- **What ADR 0175 amendment 2 rejected, and why that does not apply here.** It weighed count glue at the spawn (its
  option A) for `ceesafec test`'s block count, and rejected it: the glue cannot see through a type whose `drop` is a
  library's (`Vector`, `String`, `Arc`), an `Arc`'s leak depends on the counts at the crash, and a capture the child
  gives away before it traps would stay counted. Those are reasons against a compiler walk that must be exact. This
  ADR has no walk: the owner states a number it knows, and an error in it only moves when a program recycles.

## 2. Decision

### 2.1 The root frame is the unit's

When a unit begins, the size of its root task's block (`ceesafe_platform_block_size`) is charged to the unit's
budget and given back from its maker's, forced (a bound is never exceeded by it: the frame exists already). A crash
then counts the frame; a normal end frees it under the unit, as today.

### 2.2 `Isolation.given(task, bytes)`

```ceesafe
/// Charges the isolated child `task` (what `spawnIsolated` returned) with `bytes` it was given: buffers the caller
/// allocated and moved into its captures. They are counted in what it leaks if it crashes. A task that has ended,
/// or is not an isolated child of the calling task's sets, is left as it is.
public fn given(task: u64, bytes: u64);
```

- The runtime charges `bytes` to the child's budget, forced, and gives them back from the caller's current budget
  (never below zero). A budget with a bound is not refused by it, and does not refuse the child's next allocation
  because of it beyond what the bytes really are: the child holds them.
- The caller computes `bytes` from what it gives: the capacities of the buffers it moved in, the size of a `Box` it
  moved in. Too few: the crash under-counts, as today. Too many: a program recycles a little sooner. Neither is
  unsound; both are the caller's to get right, as the budget it gave the child is.
- It is a call after the spawn, not a parameter of it, so that `spawnIsolated`'s signature, and every program that
  does not need it, stays as it is.

### 2.3 A normal end gives back what the unit still holds

A unit that returns (not one that crashes) may still hold blocks it moved out: a kit sent back to its connection
(Web ADR 0022's `Done`), a value it returned. At its end, what its budget still holds is charged back to its
maker's, forced. With §2.2, a kit that goes to a request and comes back is counted by the request while it is there
and by the connection again after, as the blocks are where they are.

### 2.4 What a crash reports

`TaskCrash.leakedBytes` and `Isolation.report().leakedBytes` count, as before, the unit's `held` at the trap, which
now includes its root frame (§2.1) and what it was given (§2.2).

### 2.5 CeeSafe.Web

Each relay that gives an isolated child a kit tells the runtime its size after the spawn: `web_http1`'s request
kit, `web_http2`'s and `web_http3`'s stream kits, `web_transport`'s connection (its buffers and transport). A Web ADR
records the sizes and the checks.

## 3. Options weighed

- **A. Count glue at the spawn,** generated by the compiler (amendment 2's A). Exact where it can see, blind through
  library types with `drop`, which is where the buffers are (`Vector`, `OwnedBuffer`). Could come later as a derived
  `HeldBytes` interface the library types implement; it would then feed §2.2 instead of the caller's sum.
- **B. Reachability at the crash, in production.** Amendment 2's walk, run at each crash. It needs the table of live
  blocks that only counting runs keep: a cost on every allocation of every program.
- **C. Process memory instead of `leakedBytes`.** A server recycles on its resident size (httpserver will add it as a
  backstop). It sees everything, crashes or not, and cannot tell a leak from a cache or a busy moment.
- **D. Leave it** (today): per-request isolation's crashes are unbounded unless a program also recycles on a count.

## 4. Why it is sound

Nothing is freed or moved; only two counters change, by amounts the runtime takes as given. A budget's `held` is
already approximate in the same direction (a block freed under another budget than the one that took it). §2.3 only
moves what a finished unit's record still says it holds to its maker, whose blocks they now are.

## 5. Consequences and tests

- A server recycles on what crashes cost it in memory, under every kind of isolation.
- Tests (corpus): a child given a `Vector` of 64 KiB (`Isolation.given` with its capacity) traps; `leakedBytes` grows
  by at least that and the frame's size. The same child returning normally: the maker's `held` is back to what it
  was. `given` on an ended task, and on another set's task: nothing changes. A child under a bound of 32 KiB given
  64 KiB is not refused by the charge.
- httpserver's probe of §1 again: per-request `leakedBytes` within 10 % of RSS growth.

## 6. What it costs to get wrong

An owner that states too much recycles early; too little, as today. The worst case is the one this ADR fixes:
unbounded growth that the program cannot see.

## 7. Questions for the owner

1. The root frame charged to the unit (§2.1), not to its maker? Recommended: yes.
2. `Isolation.given(task, bytes)` after the spawn, rather than a parameter of `spawnIsolated`? Recommended: yes.
3. A normal end gives back what the unit still holds (§2.3)? Recommended: yes; without it a kit that comes back is
   counted twice in the maker's budget, once missing.
4. A derived `HeldBytes` (§3 A) as a later ADR? Recommended: only if a program finds the caller's sum hard to keep.

## 8. Implementation plan (once accepted)

1. Runtime: `ceesafe_budget_move(from, to, bytes)`, forced; the charge of §2.1 in the unit's beginning; §2.3 at a
   unit's normal end; `ceesafe_async_isolation_given(task, bytes)` with the index of units by id that ADR 0289 §8
   adds.
2. lib/std: `Isolation.given`; the spec and the guide.
3. The corpus tests of §5.
4. CeeSafe.Web's Web ADR and calls; httpserver's probe run again.

## 9. Implementation notes (2026-12-01)

Implemented as §2 decided, with one difference in how, and the same effect.

- **A charge is noted on the child's budget alone** (`ceesafe_budget_note`, `ceesafe_rt_core.c`), not moved from the
  maker's. A budget's `held` includes what the budgets inside it take (`budget_take` adds to every record up the
  chain), and the child's record is inside its maker's, so the maker already holds what it allocated and gave. Adding
  to the child's record alone counts it once in each; a free of those blocks under the child gives them back to both,
  as any free does. §2.3 then needs no code: nothing was taken from the maker, so nothing is given back at a normal
  end, and the child's record goes with its unit.
- **The root frame** (§2.1) is noted as the block's size asked for (`t->block_size`), not the platform's rounding of
  it.
- **The index of units by id** (§8 step 1) is per thread (`_Thread_local`), open addressing, at most half full: a
  unit's tasks stay on the thread that began it (ADR 0175 §10), where it ends or crashes. A unit is put in when it
  begins and taken out when it ends or crashes, so `given` to an ended or crashed child finds nothing. A unit for which
  the index finds no memory is not indexed, and `given` leaves it as it is.
- **The interpreter:** `given` does nothing (its `leakedBytes` is 0).
- **Tests:** `tools/isolated_check.py`, case `given`: a child that allocates nothing leaks more than 0 (its frame); one
  given 64 KiB by its maker and not told leaks less than 64 KiB; the same told with `Isolation.given` leaks at least
  64 KiB more than the first; `given` to a child that has ended leaves the process's count as it was.
- **Run** (2026-12-01): as ADR 0289 §9: 18 cases, 0 problems, on macOS and Linux, plain and sanitized.
- **Measured with CeeSafe.Web's calls** (Web ADR 0025: `Isolation.given` for the request and stream kits), httpserver's
  probe of §1 again, one worker, 1 000 crashes: per request, RSS grew 32 636 KiB and `leakedBytes` counted 33 696 000
  bytes (32 906 KiB, 101 %; 0 before); per connection, 48 936 KiB against 56 184 000 bytes (112 %; 82 % before: the
  root frame is now counted at its full size, of which RSS sees the touched pages). Four workers at 1 000 crashes a
  second under per-request isolation, recycling on leaked bytes only: 4 replacements in 11 s and a peak of 167 to
  199 MiB, where before none came and the workers grew to 335 MiB.

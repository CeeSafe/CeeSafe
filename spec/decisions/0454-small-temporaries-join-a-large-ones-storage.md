# ADR 0454 — Small temporaries join a large one's storage

- Status: **Accepted**, 2026-12-27, by the owner: "Yes, I accept ADR 0454 with those answers", to the proposal and
  the recommended answer to each question of §7. It was written at the owner's "Go ahead and write ADR 0454", before
  anything was built.
  **Amended**, 2026-12-27 (§9), at the owner's "Go ahead", after MurshiSoft's measurement of the build in §8 found
  `ErpApp_close` larger than before. The owner accepted it, as built and measured in §9.4: "Yes, I accept ADR 0454
  with the §9 amendment". It is not released.
  It comes from MurshiSoft's measurements of 0.95.126, relayed by the CeeUI session. It extends ADR 0450 and
  ADR 0452. ADR 0452 §7 kept the 1 KiB threshold on the owner's answer to its question 2; this ADR asks for a
  narrower change than lowering it (§7, question 1).
- §1's numbers come from two sources:
  - The CeeUI session's report: MurshiSoft main a8fbcd3 at CeeUI 6c82502, built with ceesafec 0.95.126, compiled by
    Apple clang `-O2 -fstack-usage` on arm64.
  - My count of the same function in MurshiSoft's C at 9fb033f, from the `u1` build that became 0.95.126 (the C ADR
    0452 §8 measured): the sizes are what clang gives for `sizeof`, arm64.
  - No Linux or Windows compiler was used.
- Scope:
  - `src/nir/shared_temporaries.cee`: which temporaries are candidates, and how groups are formed.
  - `spec/optimisations.md` §8.1, rule 2.
  - The corpus's `emit-c/shared-temporaries` snapshot and its run-pass twin.
  - No change to the C backend's declarations or names (a group is a union or one type, as in ADR 0452), to the
    language, to a library, to the runtime or to the interpreter's check.

## 1. Context

### 1.1 What 0.95.126 did for MurshiSoft's `close`

ADR 0452 made `ErpApp_close`'s 44 dropped temporaries over 1 KiB one C union of 56,032 bytes. MurshiSoft measured
0.95.126 without its `dropAt` workaround (CeeUI session, a8fbcd3):

| `ErpApp_close` | Frame |
|---|---|
| with `dropAt` (as shipped) | 48 bytes, plus at most 56,080 in `dropAt<WorkContractScreen>` |
| without `dropAt`, 0.95.126 | **86,784 bytes** on every call |

They keep `dropAt`, since a close costs 86 KB without it and a few KB with it.

### 1.2 What is left outside the union

The rest of the 86,784 bytes is temporaries of 1,024 bytes or less, each in its own slot. The CeeUI session counted
163 of them, 32,672 bytes in all: screens such as `StockReportScreen` (1,008 bytes), `AuditScreen` (976) and
`StockRankScreen` (968), and also `Vector<T>` values and strings. The largest left out is 1,008 bytes; the smallest
shared is 1,128.

Only temporaries whose address escapes (ADR 0452's rule 7) matter here. A C compiler places the others itself. In
the C of 9fb033f, `close` has 263 temporaries outside the union, and 59 of them have their address taken, by their
drop glue:

| Size of a dropped small temporary | Count | Bytes |
|---|---|---|
| 64 bytes or less | 1 | 48 |
| 65 to 256 | 5 | 920 |
| 257 to 1,024 | 53 | 28,808 |
| **all** | **59** | **29,776** (48 to 976 each) |

They are used as the large ones are, a call and then its drop:

```c
    t_187 = ceeM_S13VectorEditing1S11TrialScreen_remove(t_188, v_k_7);
    ceeD_11TrialScreen(&t_187);                          /* its own slot: 1,024 bytes or less */
    t_817.m159 = ceeM_S13VectorEditing1S13VoucherScreen_remove(t_160, v_k_9);
    ceeD_13VoucherScreen(&t_817.m159);                   /* a member of the union */
```

No two of these temporaries are live at once, so each of the 59 could live in the union.

### 1.3 Why the threshold leaves them out

The 1 KiB threshold has two jobs:
1. **It saves the C compiler's work.** A small temporary is what a C compiler places best: in registers, or forwarded
   into its use (ADR 0450 §8, ADR 0452 §4).
2. **It decides when sharing is worth a variable**: two 200-byte temporaries in one slot save 200 bytes, which is not
   worth a union.

For a temporary whose address escapes into a call the compiler cannot see into, job 1 doesn't apply: the temporary
already has its own slot in memory, and the compiler can't put it in a register or reuse its slot. Job 2 doesn't apply
when a union already exists: a union is as large as its largest member, so a small member costs nothing.

## 2. Decision

### 2.1 A group still needs a large member; its other members need not be large

ADR 0452's rule 2, "each is large", becomes:

> **2. The group has a large member.** Its first member, the largest, has a C size of more than 1,024 bytes
> (`OUT_OF_LINE_BYTES`). Each other member has a C size of more than 64 bytes.

Every other rule of `optimisations.md` §8.1 stays as it is, for every member:
- compiler temporaries;
- no initializer;
- storage never live together;
- no `unsafe`;
- not returned;
- an escaping address: a `Ref`, a `Slice`, or a drop that calls glue.

The way groups are formed does not change: candidates are taken by decreasing C size, then by index, and each joins
the first group it doesn't interfere with. A small candidate never starts a group; when no group takes it, it keeps
its own variable, as now. Since the large candidates come first, the groups are set before any small one is placed.

Two consequences follow from that order:
- A function with no temporary over 1 KiB has no group, and its C does not change. That is most functions.
- A single large temporary may now head a group of small ones. Under ADR 0452 a function needed two large candidates
  before anything was shared.

### 2.2 No frame can grow

- A union's size is its largest member's size, rounded up to the strictest alignment of any member. A member of size
  `s` and alignment `a` adds at most `a − 1` bytes of rounding to the union, and `a ≤ s`. Taking it out of its own
  slot removes at least `s` bytes. So the sum of the function's variables never grows.
- A member's address already escapes (rule 7), so the C compiler was keeping it in memory anyway. That's the one
  thing a variable of its own gives a compiler.

### 2.3 Why 64 bytes

The C compiler can often still see where an address goes. The callee or the drop glue may be inlined, and then the
temporary stops escaping, and clang may keep it in registers (SROA). A union stops that, because the union's large
member escapes too. That cost falls on small values, the size of a `Vector`, a `String` or an optional: 24 to 64 bytes
on a 64-bit target. A floor of 64 bytes leaves those values to the C compiler and gives up almost nothing: in §1.2, one
temporary of 48 bytes. §7, question 2 asks whether to have the floor at all.

### 2.4 Its switch and its check

- **Switch.** `--no-shared-temporaries` turns this off with the rest of §8. There is no new switch.
- **The interpreter's check** works on groups, whatever their members' sizes, so it needs no change.
- **What a program can observe.** Nothing, as in ADR 0450 and ADR 0452.

## 3. How it is checked

- **The interpreter's check**, on every run of the corpus and of the fault sweep (ADR 0450 §3).
- **The `emit-c/shared-temporaries` snapshot.** New cases:
  - a small dropped temporary that joins a large one's union;
  - one of 64 bytes or less that stays out;
  - a single large temporary heading a group of small ones;
  - a small one that interferes with every group and keeps its own variable.

  Every other function's C stays as it is. The change to the snapshot is a reviewed edit, recorded in its comment. The
  run-pass twin's expected output comes from the Python oracle, as before.
- **The compiler's own C.** It was the same with and without the pass under ADR 0452 (§8), and may not be now:
  - build it both ways, compile both with clang `-O2 -fstack-usage`, and compare every frame;
  - any frame that grows is a finding (§2.2 says none can);
  - time ceesafec building itself both ways, since a function's interference matrix now has a row for each small
    candidate as well.
- **The 663 programs** (run-pass and the benchmarks): which programs' C changes, every frame, and the benchmarks' times
  where the C changes.
- **MurshiSoft**, through the CeeUI session: `close` without `dropAt`, and every frame of the app.
- The fixed point, and the whole contract suite on Linux.

## 4. Alternatives considered

- **Lower the threshold** to 256 bytes or less, for every member. Small temporaries could then start groups of their
  own, which saves little and takes slots from the C compiler in functions that have no large temporary. That is the
  cost ADR 0452 §7 kept the threshold to avoid.
- **A threshold on the sum**: share when the small temporaries together pass 1 KiB. That needs a measure of when the
  sum counts (the whole function? one region of it?), and it can make a new union where none existed. §2.1's rule only
  uses a union that is already there.
- **No floor** (§7, question 2). In §1.2 it would save 48 bytes more. It would also put strings, vectors and
  optionals in unions wherever the function has a large temporary.
- **Keep `dropAt`.** It works for MurshiSoft, but every program that discards many screens would have to find the
  problem and write the helper itself (ADR 0452 §4).

## 5. Consequences

- **What it fixes.** A function whose large dropped temporaries share a union no longer pays for its small ones as
  well. On §1.2's count of 9fb033f's C, `close` would come to about 56,576 bytes, from 86,352 (its frame there under ADR
  0452, less the 29,776 bytes of §1.2): the union's 56,032 bytes and 544 more. That is an estimate, not a measurement.
  The CeeUI session gave about 56 KB as the point where MurshiSoft would drop `dropAt`.
- **The C.** More members per union, in the functions that already have one. A function without a large temporary is
  unchanged.
- **What it doesn't fix.** `open` and `main`, as in ADR 0452 §2.3: by-value arguments and named locals.

## 6. Tests

§3 lists them. Their expected values come from the Python oracle that ADR 0450's and ADR 0452's tests use, and the
snapshot is a reviewed edit, not a regeneration.

## 7. Recommendation and questions

**Recommended: build §2.1 with the 64-byte floor**, with the same measurements as ADR 0452. Keep it as built only if
none of these grows: a frame of the compiler, a frame of the 663 programs, or a benchmark's time beyond its noise.

1. **Which small temporaries may share.** Only those that join a group whose largest member is over 1 KiB
   (recommended). The alternatives are §4's: a lower threshold for all, or a threshold on the sum.
2. **The floor.** More than 64 bytes (recommended), so that the values a C compiler can keep in registers stay with it.
   Without a floor, §1.2 saves 48 bytes more.
3. **A single large temporary heading a group of small ones.** Allow it (recommended): it is the same rule, with one
   large member, and §2.2 holds as well. The alternative keeps ADR 0452's need for two large candidates first.
4. **Release.** When it is built and measured, in a release the owner names. MurshiSoft keeps `dropAt` until then.

## 8. As built (2026-12-27)

Built on branch `adr/0454-small-temporaries-join` as §2 says, with no rule added or changed: `SHARED_SMALL_BYTES`
(64) is the floor, and a candidate of 1,024 bytes or less that no shared temporary takes keeps its own variable. A
function whose candidates include none over 1 KiB is left as it is before any interference is computed.

- **The compiler's own C** now changes, in 4 of its 8,765 functions. In each one, `Result` temporaries of 1 KiB or
  less join a large one's union. With clang `-O2 -fstack-usage` on macOS arm64, every one of those frames shrinks and no
  frame grows:

  | Function | 0.95.126 | ADR 0454 |
  |---|---|---|
  | `compileInMemoryFrom` | 24,816 | 22,736 |
  | `documentSources` | 9,184 | 7,456 |
  | `checkProgramWith` | 27,808 | 26,896 |
  | `checkInPackage` | 21,024 | 20,960 |
  | all 26,898 frames | 1,785,376 | 1,780,592 |

  Emitting the compiler's C took 10.2 s with the pass on and 11.0 s with it off: the time is the same, within noise.
- **663 programs** (run-pass and the benchmarks' CeeSafe sources), with 0.95.126 against ADR 0454, both with the pass
  on:
  - 655 have the same C, and 3 build only with options that the sweep doesn't give.
  - 5 change. In each, with clang `-O2 -fstack-usage`, no frame grows:
    - `shared-temporaries`, the test itself;
    - `zstd-dictionary` (`ZstdWorkspace.compress` 20,832 → 20,672) and `zstd-encode` (`Zstd.compress`
      20,832 → 20,640);
    - the `codecs` benchmark (`main` 23,584 → 23,552);
    - `window-menu`, whose frames don't change.
- **The snapshot.** For the same source, the C differs from 0.95.126's only in `smallJoin`: `Mid` and `Note` join
  `Big`'s union. `tinyStays` and `smallClashes` are as 0.95.126 writes them.
- **The interpreter's check** was tested as before, with small members allowed to ignore interference. The run stopped
  at `smallClashes`, line 316, with "a shared temporary is in use by another local (_9 while _6)", exit status 70.
  The native build printed the right value, 203, since the large member's use ended just before the small one was
  written, so only the interpreter showed the mistake.

What was run is in ROADMAP §10's row of the same date.

## 9. Amendment: at most 64 mentions in one shared temporary (2026-12-27)

### 9.1 What MurshiSoft found

The session "CeeUI SwiftUI compatibility upgrade plan" measured §8's build (`ceesafec.w4`, 0.95.127 with ADR 0454)
on MurshiSoft main a8fbcd3 without `dropAt`, against 0.95.127. It used Apple clang 21, `-O2 -std=c11 -fstack-usage`,
on arm64.

| Function | 0.95.127 | §8's build |
|---|---|---|
| `ErpApp_close` | 86,784 | **113,248** |
| `ErpApp_open` | 150,928 | 150,928 |
| `main` | 207,920 | 207,920 |

Two frames shrank: ceetls' `ServerConfig_copy` (by 240 bytes) and sqlclient's `MsSqlConfig_parse` (by 96). The rest
of the 30,387 functions were the same. `close`'s union now has 102 members, every dropped screen, and its body is
the same as 0.95.127's apart from the temporaries' names. Clang's frame layout shows two 56,032-byte objects where
0.95.127 had one: the union, and one slot more.

### 9.2 Why

- **Each member is used twice in the C.** The call builds the temporary (`t_817.m140 = …_remove(…)`), and its drop
  takes its address (`ceeD_…(&t_817.m140)`). With 102 members, the union has 204 uses.
- **Clang stops looking after 100 uses.** To build a call's result straight into its destination, clang must know that
  the callee can't otherwise reach that destination. It finds that out by following every use of the variable's
  address, and gives up after 100 uses (CaptureTracking, `-capture-tracking-max-uses-to-explore`, default 100).
- **Past that, it builds and copies.** Once it gives up, clang treats the union as escaping. It builds each result in a
  slot of its own and copies it in, and those slots share one 56,032-byte slot of their own.
- **0.95.127's union had 44 members**, 88 uses, under the limit.

Checked on MurshiSoft's own C from §8's build:
- compiled as it was, `close` takes 113,248 bytes;
- compiled with `-mllvm -capture-tracking-max-uses-to-explore=5000` and nothing else changed, it takes 58,240.

### 9.3 The amendment

§2.1's placement gains one condition. Each member counts its **mentions**: the statements and terminators that
mention it, which the storage analysis already walks. A shared temporary takes a member only while its members'
mentions stay at 64 or fewer (`SHARED_MENTIONS_MAX`). A member that no shared temporary takes starts one in two
cases:
- it is larger than 1,024 bytes, as before;
- or it is smaller, and some shared temporary it doesn't interfere with turned it away only for want of room.

Any other small member keeps its own variable.

Why this works:
- **The cap.** A mention gives at least one use of the variable in the C, so 64 mentions leave room under clang's
  100 for the uses a mention adds through a member's fields.
- **The order.** Members are still taken largest first, so the first shared temporary holds the largest members and
  the ones after it hold smaller ones. A function's shared temporaries take the sum of their first members.
- **§2.2 still holds.** Each shared temporary is a union of its own members, so no frame of the function can grow.

From the sizes of `close`'s 102 members (clang's `sizeof`, arm64), taken largest first in turns of 32 members (64
mentions), the unions' first members add up to 58,432 bytes: 56,032 + 1,560 + 576 + 264. A cap of 16 members would
give 63,256. Without the cap, and with clang's limit raised, the frame was 58,240.

### 9.4 As built (2026-12-27)

- **The pass.** `src/nir/shared_temporaries.cee` counts each candidate's mentions in the walk that records
  interference, and the placement keeps a count by shared temporary.
- **The snapshot.** A new case, `manyDropped`: 32 dropped 2,048-byte temporaries fill one shared temporary with 64
  mentions, and two 152-byte ones, turned away, start a second. In its C, the first variable has 64 uses. The snapshot
  is a reviewed edit, recorded in its comment; no other function's C changes.
- **What else changes.** Nothing, against §8's build:
  - the compiler's own C is byte for byte the same;
  - of the 663 programs, only `shared-temporaries` has other C.

  So §8's measurements against 0.95.126 hold for the amended build.
- **MurshiSoft**, measured by the same session with the amended build (`ceesafec.x2`, commit 5ab91615), the same
  way as §9.1:

  | Function | 0.95.127 | §8's build | amended |
  |---|---|---|---|
  | `ErpApp_close` | 86,784 | 113,248 | **60,640** |
  | `ErpApp_open` | 150,928 | 150,928 | 150,928 |
  | `main` | 207,920 | 207,920 | 207,920 |

  - Of the 30,387 frames, none grows. Three shrink: `close`, and the same two as in §9.1.
  - `close` has four unions, of 32, 32, 32 and 6 members, headed by 56,032, 1,560, 576 and 264 bytes, as §9.3
    estimated.
  - Its frame layout also has two slots of 1,015 bytes that are not temporaries of the C. That is about 2 KB above
    §9.3's estimate, and 0.95.127's frame had the same two. What clang makes them for was not looked at.
  - The deepest close is still about as deep as with `dropAt`: `VectorEditing<T>.remove` for the largest screen
    takes 112,192 bytes, twice the screen, on either path. That is a library function, for a change of its own
    (ADR 0452 §7).

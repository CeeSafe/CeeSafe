# ADR 0395 — Shallow async frames: an awaited frame is held as an aligned room of bytes

- Status: **Accepted** by the owner, 2026-12-18 (as recommended, with the recommended answers). Asked for by the owner after the Laravel for Rust port's test build (CeeSafe/laravel,
  CEESAFE_GAPS.md: "Slow gcc builds only partly: gcc's stack protector still walks the async frames"). The owner chose
  to keep gcc's stack protector on everywhere and make the frames' C types shallow.
- Scope: c-backend.md §1 (strict aliasing, the devirtualization pragma) and §3a (the frame struct, the await, joins,
  frames through `dyn`); `src/backend/c_async.cee` and `src/backend/c_dyn.cee`; the `emit-c` snapshots. Not the
  language, the interpreter, `--explain-frames` or any frame's size.

## 1. Context

1. **The problem.** `ceesafec test` in the Laravel port writes one C file of 930,601 lines (0.95.102). On Ubuntu, gcc
   13.3 at `-O2` takes hours to compile it. Commit 33c72daf added `#pragma GCC optimize("no-devirtualize")` to rt.h
   (c-backend.md §1), which was half of the problem:

   | gcc 13.3, `-O2`, the Laravel test program | Time |
   |---|---|
   | Ubuntu's defaults | over 3,000 s (stopped) |
   | `-fno-devirtualize` | over 3,000 s (stopped) |
   | `-fno-devirtualize -fno-stack-protector` | 90 s |
   | the pragma, all of the build's warnings on, `-fno-stack-protector` | 186 s |

2. **Why.** A frame holds the frame of each call it awaits *by value* (c-backend.md §3a). The awaited frames sit in
   the waiting union `cee_u` as `struct ceeAF_<G> cee_a<k>`. A join holds its two children's frames as `f0` and `f1`,
   and a frame through `dyn` holds a union with one member for each impl (ADR 0036 §3.4). So a frame's C type is the
   whole tree of what it may await. The C compiler sees that tree in full, once along each path. Counted with a
   script over every struct and union in the program's C and the runtime headers, where a field's paths are 1 plus the
   paths of its type:

   | The Laravel test program, today | |
   |---|---|
   | frame structs (`ceeAF_`) / all struct and union types | 839 / 5,342 |
   | the largest frame, `ceeAF_ceeF_sessionContract` (a test) | 15,644,917,156 field paths, depth 116 |
   | the deepest type, an async closure of `ConnectionServer.run` | depth 130 |
   | frames with over 100,000 field paths | 298 |
   | frame subobjects in `sessionContract`'s frame | 86,173,352, nested 53 frames deep (60 at most in any frame) |

   The earlier count of "4.37 million field paths at depth 45" was made with another rule (frames only, an older tree).
   By either count the type is huge, although its *size* is reasonable: frames share their waiting storage, so the
   bytes stay small while the paths multiply.

3. **Which passes walk it.** Two gcc passes walk a type field by field, along every path, without remembering what
   they have seen:
   - devirtualization's IPA analysis, for each pointer argument (every `struct ceeAF_<F> *cee_frame`). The pragma
     turns this pass off; C has no virtual calls.
   - the stack protector, which classifies each local of a function to decide whether to protect it and how to place
     it. Under `-fstack-protector-strong` (Ubuntu's default) it looks through a struct local's fields for an array.
     The locals of frame type are the root frames, `struct ceeAF_<G> cee_root`, which `Async.run` declares in its
     caller (c-backend.md §3a). The Laravel program has 123, one for each test that runs an async body, and each is
     walked in full.
4. **The owner's choice.** The stack protector is hardening that a distribution turns on for a reason. So it stays on.
   Instead, no C type the backend writes should grow with the await tree.

## 2. Decision

### 2.1 A room for an awaited frame

Wherever a frame today holds another frame by value, it holds instead an **aligned room of bytes** with the frame's
size and alignment:

```c
_Alignas(struct ceeAF_<G>) unsigned char cee_a<k>[sizeof(struct ceeAF_<G>)];
```

- the awaited-call members of the waiting union `cee_u` (the members of a join, a worker or a boxed pointer are
  unchanged);
- a join's two children, `f0` and `f1`, in `struct ceeAJ_<site>`;
- a frame through `dyn`: its `cee_impl` union's member `i_<T.m>` for each impl (ADR 0036 §3.4).

Member names do not change. The union stays a union, so the C compiler still works out its size and alignment, and the
debugger still sees which member belongs to which suspension point. A stacked await (ADR 0056) already holds a
pointer, and a spawned child or a set's child already has a frame of its own from the runtime: neither changes.

The earlier `async-frame.c` example becomes:

```c
struct ceeAF_ceeF_twice {
    uint32_t cee_state;
    /* … locals, cee_result … */
    union {
        _Alignas(struct ceeAF_ceeF_add) unsigned char cee_a1[sizeof(struct ceeAF_ceeF_add)];
    } cee_u;
};
```

### 2.2 Reaching the child

The backend reaches a child through a pointer converted from its room, the only form of use:
`(struct ceeAF_<G> *)(void *)cee_frame->cee_u.cee_a<k>`. An awaited call (§3a) becomes:

```c
ceeAI_<G>((struct ceeAF_<G> *)(void *)cee_frame->cee_u.cee_a<k>, args…);
cee_frame->cee_state = k;
cee_resume_<k>:
if (!ceeAR_<G>((struct ceeAF_<G> *)(void *)cee_frame->cee_u.cee_a<k>)) return false;
dest = ((struct ceeAF_<G> *)(void *)cee_frame->cee_u.cee_a<k>)->cee_result;
```

The same holds for a join's `f0`/`f1` (its initialisers, `ceesafe_async_start` and its thunks) and for a `dyn` entry's
`d->cee_impl.i_<T.m>`. Everything the child's own functions do is unchanged: `ceeAI_<G>` and `ceeAR_<G>` already take a
`struct ceeAF_<G> *`.

### 2.3 What stays as it is

- **Every size, alignment and offset.** A room has its frame's exact size and alignment, so the union, and so every
  frame and join, is laid out byte for byte as today. The `_Static_assert`s after each frame (`frameReport`) stay and
  prove it. `--explain-frames` reads ceesafec's own arithmetic, so its output, and the `frames` family's `.frames`
  snapshots, do not change.
- **ADR 0036's room for the largest frame.** A frame through `dyn` still has room for the largest frame among the
  types coerced to the dyn type: its union of rooms is as large as its union of frames was. Its size in the table and
  `Async.boxed`'s `offsetof(…, cee_impl)` plus the frame's size are unchanged.
- **No allocation.** A child is still placed in its awaiter's frame, and a frame never moves (type-system.md §40.6).
- **What the initialiser zeroes** (§3a): the union is still not zeroed, and the child's initialiser still sets up its
  own frame before anything reads it.
- **Emission order.** A room needs `sizeof` and `_Alignof` of its child's struct, so a frame still follows the frames
  it embeds. Nothing else about the order changes.

### 2.4 The bound

A frame's C type now holds its own fields: the parameters and kept locals, its scopes' structs, its joins' and
workers' structs, and rooms. Its field paths are those of its own locals' types, whatever it awaits. Its depth is at
most that of its locals' types plus three (frame, union, join, room). A deeper await tree makes frames larger, as it
does today, but not their types.

### 2.5 The devirtualization pragma

It stays, with its comment updated. With rooms, compile time no longer needs it (§4). But it costs nothing in C, and it
also covers a data type nested deeply for another reason.

## 3. Costs

### 3.1 Strict aliasing (ADR 0250)

c-backend.md §1 requires the C to be correct with and without `-fno-strict-aliasing`: "every object is accessed
through its own type or a character type".

- **What the optimiser sees does not change.** Today a child's frame is reached mostly from its own functions,
  `ceeAI_<G>` and `ceeAR_<G>`, through a `struct ceeAF_<G> *`. After inlining, those accesses already carry `G`'s
  types, and a sibling's carry `H`'s, at the same bytes of the union. Only the awaiter's own read of `cee_result`,
  today an access through the union, becomes an access through `struct ceeAF_<G> *`. Within one room, accesses of one
  type follow that type's stores. The child's initialiser stores the frame (`*cee_frame = (struct …){0}`, or its
  zeroing and its arguments) before any read, and a later await at the same bytes stores again before it reads. gcc
  never uses type-based alias analysis to order a store against an earlier load or store (stores may change the
  dynamic type). A struct with a character-array member is, for gcc and clang, one that may hold any type.
- **Allocated storage is covered by C11 6.5p6.** A spawned child's frame, a set's child, a stacked frame (ADR 0056)
  and a boxed frame from the heap have no declared type. A store through `struct ceeAF_<G>` gives the room's bytes
  their effective type, and a later sibling's store gives them its own.
- **Declared storage is the letter's gap.** `Async.run`'s root frame is a declared local. A frame within it, or within
  a boxed frame from an allocator over a static array, is a declared `unsigned char` array read through another type.
  6.5p7 allows the opposite direction only. This is what every C arena over a static buffer does. CeeSafe already does
  it whenever `Async.boxed` is given an allocator over an array. gcc and clang support it, by the alias-set rule above.
  A fully conforming root would need an allocation for each `Async.run` (§1's constraint refuses it) or
  `__attribute__((may_alias))` on the frames (refused by ADR 0250 §4 for arrays, and gcc and clang only).
  Proposed: state this in c-backend.md §1's strict-aliasing paragraph, and test it (§6).

### 3.2 Debugging

- `p *cee_frame` in gdb or lldb shows a room as bytes. To see an awaited child, cast it:
  `p *(struct ceeAF_<G> *)cee_frame->cee_u.cee_a3`. A frame's own fields, which is what a debugger stopped in its
  resume function shows, are unchanged. So are `ceesafe-locals`, `ceesafe-bt` and `ceesafe-tasks`
  (`editors/debug/`, which read the runtime's frame records, not the C types) and `tools/debugger_check.py`.
- Typed nesting cannot be kept for `-g` builds: the stack protector runs at `-O0` too. At `-O0 -g` the Laravel C
  compiles in 113 s with rooms, against over 1,200 s today (§4).
- A later `ceesafe-frame` command could print an awaited child by its type, if the frame records named the room's
  type. It is not part of this ADR.

### 3.3 The rest

- **The interpreter** (`--interp`): none. Its activations are its own, and the task head it models does not change.
- **The self-build fixed point**: none expected. The compiler has no async fn: its own C has no frame struct, so its
  `main.c` stays byte-identical, and `tools/fixed_point.py` shows it. `bootstrap/reference.md` records nothing new.
- **Generated code**: the same addresses, offsets and loads. Only the C spelling changes.
- **Compilers**: `_Alignas(type-name)` is C11. clang, gcc and MSVC's C11 mode take it, and rt.h already uses
  `_Alignas`. The Windows workflow is the check.
- **`emit-c` snapshots**: `async-frame.c` and `temporary-forwarding.c` change.

## 4. Measurements

The change was prototyped as a rewrite of the generated C (not committed): `struct ceeAF_<G> m;` members of `cee_u`,
`cee_impl` and joins became rooms (1,547 await members, 58 join children, 112 dyn members), and every use became the
cast of §2.2. The test program was built with gcc 13.3 (Ubuntu 13.3.0-6ubuntu2~24.04.1), `main.c` alone (`-c`), with
the build's flags (`-std=c11 -O2 -ffp-contract=off -fno-math-errno` and the warning set of c-backend.md §1). Two or
three compiles ran at once on four shared cores, so the times compare with each other, not with §1's table.

| Field paths and depth | Today | Rooms |
|---|---|---|
| the largest type's field paths | 15,644,917,156 (`sessionContract`'s frame) | 4,099 (`DatabaseManager.open`'s frame) |
| the deepest type | 130 | 27 (SQLite's nested enums, not frames) |
| all frames' field paths, summed | 407,532,744,492 | 205,180 |
| frames over 10,000 / 100,000 paths | 377 / 298 | 0 / 0 |
| frame subobjects in one frame, at most / frame nesting | 86,173,352 / 60 | 2 (a join's children) / 1 |

| gcc 13.3, stack protector as Ubuntu sets it unless said | Time |
|---|---|
| today, `-O2` | over 1,500 s (stopped; §1: over 3,000 s) |
| today, `-O2 -fno-stack-protector` | 178 s |
| **rooms, `-O2`** | **174 s**, no warning |
| rooms, `-O2`, without the devirtualization pragma | 177 s |
| only the root frame as a room (§5 A), `-O2` | 176 s |
| today, `-O0 -g` | over 1,200 s (stopped) |
| rooms, `-O0 -g` | 113 s |

With the prototype as its C compiler (rewriting `main.c`, then gcc with Ubuntu's defaults), `ceesafec test` in the
Laravel port built and ran the whole suite in 254 s: **234 passed, 0 failed**. CeeSafe's 73 `run-pass` async corpus
programs, built the same way (`run_corpus.py --filter async --check-leaks`), gave 70 passes. The other 3
(`async-tcp-ipv6`, `async-udp`, `async-udp-plain`) fail the same way with today's C: the sandbox's network has no IPv6
or UDP. §6 repeats these checks on the real implementation.

## 5. Alternatives

- **A. Only the root frame as a room.** `Async.run` declares `_Alignas(struct ceeAF_<G>) unsigned char
  cee_root[sizeof …]` and casts it. Frames nest as today. It is a few lines, and the stack protector's walk goes
  (176 s, §4), because no local has a frame's type any more. It leaves the types at 15 billion paths. The
  devirtualization pragma becomes needed for good, and so does any other pass, in gcc or another compiler, that walks
  a type or a pointer's type. Not proposed: it treats the one pass that is known today, not the types' size. It could
  land first if the owner wants the port unblocked before §2 (question 5).
- **B. `__attribute__((no_stack_protector))` on each function that holds a root frame** (rejected by the owner). It
  takes the protection off exactly the functions that run async code, is gcc 11+ and clang only, and bounds nothing.
- **C. Document `-fno-stack-protector`** (`--cflag -fno-stack-protector`, rejected by the owner). Every Ubuntu user
  meets the hours before the documentation. It turns hardening off for the whole program, and `-O0 -g` stays slow
  for anyone who does not know.
- **D. Do nothing** (rejected by the owner). A large async program does not build in reasonable time on the most common
  Linux distribution's defaults.
- **E. One room for the whole waiting storage**, `_Alignas(A) unsigned char cee_u[N]` with ceesafec's own maximum.
  Simpler C, but the debugger loses the member for each suspension point, and the C compiler no longer checks the
  maximum by building a union. Not proposed.
- **F. Every await's frame from the task's frame stack** (ADR 0056's mechanism for all awaits). Also shallow, but a
  push and pop for each await, and memory no longer known at compile time. Refused by the constraint of no extra
  allocation.

## 6. Spec sections it changes, and testing

- c-backend.md §1: the strict-aliasing paragraph gains §3.1's rule for rooms; the devirtualization paragraph's reason
  (§2.5).
- c-backend.md §3a: the frame struct sketch (`cee_u`'s members are rooms), the awaited call (§2.2), joins (`f0`/`f1`
  are rooms), calls through `dyn` (`cee_impl`'s members are rooms); "frames are emitted child-first" says why
  (`sizeof` of the child).
- ADR 0036 §6 and ADR 0056 §7 are unchanged in substance. A note under this ADR's implementation says that the
  members are rooms.
- Tests:
  - `emit-c`: the two snapshots, regenerated; `frames`: unchanged (the sizes must not move);
  - the `run-pass` async corpus programs (awaits, joins, race/all/timeout, `dyn`, stacked recursion, `Async.boxed`
    with an allocator over an array) natively under gcc and clang at `-O2` and `-O3` without `-fno-strict-aliasing`,
    under UBSan (alignment) and ASan, and `--check-leaks`; the cancel sweep on them;
  - a contract check, `tools/frame_depth_check.py`: a generated program with an await tree 40 levels deep and three
    awaits at each level, built by gcc `-O2 -fstack-protector-strong` under a time bound, and no frame struct in its
    C holding a `struct ceeAF_` member by value;
  - the fixed point (`main.c` unchanged), and the Laravel port's `ceesafec test` on Ubuntu with gcc's defaults.

## 7. Questions for the owner

1. Hold every awaited frame (an await's union member, a join's children, a `dyn` frame's impls) as an aligned room of
   bytes, reached through a cast, so that no frame's C type contains another frame (§2)? Recommended: **yes**.
2. Keep the waiting storage a union of named rooms, not one room of ceesafec's maximum (§5 E)? Recommended: **yes,
   a union**: the debugger keeps the member names, and the C compiler keeps checking the size.
3. Accept that a frame in declared storage (inside `Async.run`'s root frame) is reached through a pointer to an
   `unsigned char` array, as frames from an allocator over an array already are, and state it in c-backend.md §1
   (§3.1)? Recommended: **yes**. The optimiser sees the same accesses as today, and a conforming root would cost an
   allocation for each `Async.run`.
4. Keep `#pragma GCC optimize("no-devirtualize")` in rt.h once frames are shallow (§2.5)? Recommended: **yes**: C has
   nothing for it to do, and it guards against deep data types.
5. Land §5 A (only the root frame as a room) first as a stopgap? Recommended: **no**: §2 is a small change to the
   emitter (the frame struct, the join struct, the dyn frame and their uses in `c_async.cee` and `c_dyn.cee`), and A
   would be undone by it.

## 8. Implementation (2026-12-18)

- **The backend.** `appendFrameRoom` and `appendRoomFrame` in `src/backend/c_async.cee` write a room and the cast to its
  frame. The frame struct's awaited-call members, the join struct's `f0` and `f1` and the dyn frame's members are
  rooms. The awaited call, the join's initialisers and `ceesafe_async_start`, and the dyn adapters
  (`src/backend/c_dyn.cee`) reach the child through the cast. A stacked await keeps its pointer.
- **Spec.** c-backend.md §1 has the rooms' strict-aliasing paragraph, the stack protector's, and the pragma's reason;
  §3a has the rooms. The `emit-c` snapshots `async-frame.c` and `temporary-forwarding.c` changed, and `frames` did not.
- **The regression check.** `tools/frame_rooms_check.py`, in the contract suite, generates an await tree 24 levels
  deep (two awaits per function), a race and a call through `dyn`. It fails if a frame or join holds a frame by value,
  if any type has more than 1,000 field paths, or if gcc `-O2 -fstack-protector-strong` does not build the program
  within 300 s and print the expected values. Against the old layout it reports 102 problems (369,098,858 field paths
  in the top frame). Against the new one it passes in about 10 s.
- **Verification** (gcc 13.3, Ubuntu 24.04, four shared cores):
  - the async `run-pass` corpus: 70 of 73 pass natively with `--check-leaks`, and 69 of 73 with `--interp`. The
    failures are `async-tcp-ipv6`, `async-udp` and `async-udp-plain`, which fail the same way with the old compiler
    (the sandbox has no IPv6 or UDP). Under `--interp` `async-udp-cancelled-receive` also timed out, under load, and
    passes alone. With gcc `-O1 -fsanitize=address,undefined`, 70 of 73 pass, with the same 3 failures and no
    sanitizer report;
  - `tools/cancel_sweep.py --filter async`: 72 programs, 2,375 cancellation points, 0 fail;
  - `tools/fault_injection.py --filter async` (gcc ASan+UBSan): 54 programs that allocate, 1,407 failure points,
    0 fail;
  - the full corpus: 1,374 of 1,384 pass. Of the 5 `run-pass` failures, 4 are the network's (`tcp-ipv6-options`
    too). The fifth, `adr0365-async-files-whole`, met a directory that the cancel sweep, running at the same time,
    left in the shared working directory, and passes alone. The freestanding family is partial, as before;
  - the fixed point at the implementation's commit: reached;
  - `spec_check`, `guide_check` and `fmt_snapshots`: 0 problems;
  - the Laravel port, `ceesafec test` with gcc's defaults (`-O2`, `-fstack-protector-strong`): built and ran in
    **250 s**, 234 passed and 0 failed. With today's layout the build did not finish in 25 minutes.

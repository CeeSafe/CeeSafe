# ADR 0450 — Large temporaries that are never live together share one C variable

- Status: **Accepted**, 2026-12-26, by the owner: "I accept ADR 0450 with those answers", to the proposal and the
  recommended answer to each question of §7. Built the same day, with two more rules that share less (§8). Asked for by MurshiSoft through the
  session "CeeUI SwiftUI compatibility upgrade plan" (their gap G7). It is the "coalescing by liveness" that ADR 0162
  §3 left for a later ADR, limited to temporaries.
- What §1 says of ceesafec was measured with the released 0.95.124 on macOS arm64 (Apple clang 21, Homebrew gcc 16.2),
  on a small program written for it (§1.2), by editing its generated C by hand. No Linux or Windows compiler was used.
- Scope (as proposed): a new analysis over NIR (`src/nir/`), run where temporary forwarding and fill elision run;
  the C backend's declarations (`c_body.cee`); the interpreter's check; `--explain-frames`' estimate;
  `optimisations.md` (a new §8), `c-backend.md` §4 and §4.1; the corpus's C snapshots, which change where it applies.
  No change to the language, to a library or to the runtime.

## 1. Context

### 1.1 What MurshiSoft measured

CeeUI's pull request 95 made `Stack.draw` take `borrow mut this` instead of the `Stack` by value, which cut the stack
one nesting level of views takes from 14.3 KiB to 2.3 KiB. A builder block's frame now grows with the number of views
in it instead. In MurshiSoft's users panel (ceesafec 0.95.124, clang `-O2 -fstack-usage`, arm64), the panel's
`@builder` block has nine child stacks. Its C function declares nine `ceeT_5ceeui_Stack` temporaries of 2,096 bytes,
each passed by address to one `draw` call. The frame is 19,408 bytes, where it was 2,480 when `draw` took the stack
by value. A form of 20 to 30 rows would take 40 to 60 KiB at any depth. MurshiSoft uses a CeeUI workaround for now
(`drawIn`: 2.3 KiB a block, 2.1 KiB more a level), and keeps G7's compiler part open until this is decided.

### 1.2 The same shape, reduced

```
@outOfLine
fn panel(seed: u64) -> u64 {
    var total: u64 = 0;
    total = total + Stack.make(seed).draw();        // Stack: 2,096 bytes; draw takes borrow mut this
    total = total + Stack.make(seed + 1).draw();
    …                                               // nine statements in all
    return total;
}
```

Each statement's NIR spills the call's result into a temporary, borrows it, and ends it at the statement's end
(intermediate-representation.md §3, "a call-site borrow of a value spills it into a temporary"):

```
    _3 = make(_0(seed));
    _4 = &mut _3;
    _5 = draw(_4);
    _1(total) = Add(_2, _5);
    StorageDead(_5);
    StorageDead(_4);
    StorageDead(_3);
    …
    _8 = make(_7);
    _9 = &mut _8;
```

`_3`, `_8`, … `_43` are never live at the same time. In C each is a variable of the function, declared at its start
(c-backend.md §4.1), and each has its address taken, so neither C compiler gives two of them one slot. Giving all
nine one variable, by hand in the emitted C:

| `ceeF_panel`'s frame (`-fstack-usage`) | As emitted | One variable for the nine |
|---|---|---|
| Apple clang 21, `-O2` | 18,544 | 2,096 |
| gcc 16.2, `-O2` | 18,544 | 2,096 |
| Apple clang 21, `-O0` | 37,504 | 20,992 |
| gcc 16.2, `-O0` | 20,896 | 4,448 |

The program printed the same result (54) built from the edited C. An earlier session's hand edit of MurshiSoft's own C
gave about 2.3 KB in clang and gcc.

### 1.3 Why nothing does it now

- **The C compilers cannot.** They share a slot between variables of disjoint C scopes, and between variables whose
  address is never taken and whose values they can see are dead. These have one scope, the function's, and their
  addresses escape into a call. The C has no way to say that a variable's lifetime has ended except a scope.
- **Scopes are not available.** The body is a control-flow graph lowered to `goto`s and reconstructed loops
  (c-backend.md §3); a temporary's uses are not a C block (ADR 0162 §3).
- **ADR 0162 removes copies, not slots.** It takes out a temporary a value only passes through. These temporaries are
  borrowed, so they stay.
- **NIR already knows.** `StorageDead` ends a local's allocation (intermediate-representation.md §5.2). The borrow
  checker treats it as an access that conflicts with every live loan of the local, shared or mutable
  (`src/nir/borrow.cee:391`, `:1773`), so no reference to a temporary is used after its `StorageDead`. The interpreter
  gives the next write of the local a new allocation and faults on any access to the old one. The C build is the only
  place where the old storage is kept.

## 2. Decision (proposed)

### 2.1 The rule

In a sync function, two locals `a` and `b` are given one C variable, a **shared temporary**, when all of these hold:

1. **Both are compiler temporaries**, as ADR 0162 §2.1 rule 1 defines them: no name (`NirLocal.name` is none), not a
   parameter, not a drop flag, not a `using` local, not one of a `debugAssert`'s own temporaries (ADR 0087 §2.5). Not
   one that temporary forwarding took out or that placement builds in a box (they are declared nowhere).
2. **Both have the same type**, so the C variable has that type, and no cast, union or question of effective type
   (C11 6.5p6) arises.
3. **The type is large**: its C size is more than 1,024 bytes, the backend's `OUT_OF_LINE_BYTES` (c-backend.md §4.2,
   ADR 0199). Smaller temporaries stay as they are, so the C snapshots barely change and the C compilers keep their
   freedom with small values (§7, question 1).
4. **Both are declared without an initializer**: assigned whole before each read (c-backend.md §5). A local that is
   partly written keeps a zero initializer, and the bytes its writes leave out are zero; a shared variable would hold
   the previous temporary's bytes there instead. Such locals are left out.
5. **Their storage is never live together** (§2.2).
6. **The function has no `unsafe` block and is not an `unsafe fn`** (§7, question 2).

Locals are taken in the order of their index, and each joins the first shared temporary of its type whose members it
does not interfere with, else starts one. The order is the NIR's, so the C is deterministic.

### 2.2 Storage liveness

- A local's storage is **maybe live** at a point of the function when some path from the entry to that point mentions
  the local (as an operand, a target, the base of a `Ref`, a `Slice` or a projection, a `Drop`, or in a terminator)
  and passes no `StorageDead` of it after that mention. It is a forward dataflow over NIR's blocks: a mention makes the
  local live, a `StorageDead` makes it dead, and blocks join by union. A local with no `StorageDead` is live from its
  first mention to the function's end.
- `a` and `b` **interfere** when one is mentioned at a point where the other is maybe live, or both are mentioned in
  one statement or terminator.
- A move does not end storage, and a `Drop` mentions its local, so a temporary's drop is always within its own live
  range.

Why it is sound: within a live range, the variable holds only that temporary, as before. Outside it, the temporary
has no storage in NIR's own model: its next write gets a new allocation in the interpreter, and no loan of it is live
(§1.3). So no program the checker accepts, and no run the interpreter completes, can tell whether the bytes were
shared. Rule 4 means no temporary depends on its variable's first contents, and rule 6 keeps raw pointers, which
the borrow checker does not follow, out of the first step.

### 2.3 What it does not touch

- **Named locals.** `let a = …` in one block and `let b = …` in the next stay apart, as ADR 0162 §2.2 keeps them, so a
  debugger shows each (§7, question 4).
- **Async functions.** Their kept locals are fields of the task's frame (c-backend.md §3a). Sharing there would be a
  union in the frame, which `--explain-frames` reports apart; left for later (§7, question 3).
- **Evaluation order, drops, panics, allocations.** Nothing moves; only names in the C change.

### 2.4 Where it runs, and its switch

- An analysis over the NIR that is compiled and the NIR that is interpreted, after fill elision (`optimisations.md`
  §7.3), in a new `src/nir/shared_temporaries.cee`. It records, for each local, the local whose C variable it uses
  (`NirFunction.shared`). The C backend declares one variable for each shared temporary, named after its first
  member, and writes every member's name as that one.
- **`--no-shared-temporaries`** (`build`, `run`) gives each temporary its own variable, as the other passes' switches
  do (`optimisations.md` §1).
- **`--dump-nir` prints the NIR as before**: the NIR is not changed, so no NIR snapshot changes. The C snapshots do
  where a large temporary shares.
- **`--explain-frames`** (c-backend.md §4.1) counts a shared temporary as one value, so its estimate follows the C.

### 2.5 What a program can observe

Nothing: output, exit status, panics, drop order and allocation counts are the same (`optimisations.md` §1). A
function's frame is smaller where it held several large temporaries one after another. With `--line-directives`, where
temporaries are in the debug information (c-backend.md §7), a debugger shows one `t_N` for the members.

## 3. How it is checked

- **The interpreter**, when the pass is on, checks on every run that a local's new allocation is made while no other
  member of its shared temporary has a live one, and stops with an internal fault otherwise (exit status 70). So a
  mistake in the analysis shows on any program that reaches it, in the corpus and the fuzzers alike.
- **A C snapshot**, `tests/corpus/emit-c/shared-temporaries.c`, reviewed: the shape of §1.2; a loop that makes one large
  temporary each iteration; an `if` whose arms each make one; and near misses that keep their own variable: two in one
  call's arguments, two of different types, one of 1,024 bytes, one live across another's range, one partly written,
  a named local, an async function, a function with `unsafe`. `run-pass/shared-temporaries.cee` runs the same cases
  natively and interpreted, with `--check-leaks`.
- **The fault sweep** takes `--no-shared-temporaries` among its switches; the run corpus runs with it on, as built.
- **The fixed point** holds: the compiler's own C changes where it has such temporaries, and three generations must
  still agree.
- **The measurement** of §1.2 is repeated on the built compiler with clang and gcc, on macOS and on rq, and on
  MurshiSoft's panel by that session, and `benchmarks/run.py` must show no workload slower beyond its noise.

## 4. Alternatives considered

- **CeeUI goes back to `draw` by value**, or keeps `drawIn`. It is the interim MurshiSoft uses. It fixes one library's
  one call; every library whose builders borrow a large temporary would have to find it again.
- **C scopes for statement temporaries.** Not expressible over the `goto` form (§1.3); in the structured form it would
  depend on where the reconstruction places blocks, which c-backend.md §3 says nothing must depend on.
- **A union or a byte array for temporaries of different types.** More sharing, at the cost of casts, effective-type
  rules and alignment. The case that was measured has one type. Left until a program needs it.
- **Named locals too.** Not without a decision about what a debug build shows (ADR 0162 §3).
- **Leaving it to the C compiler.** Measured in §1.2: neither clang nor gcc does it, at `-O2` or `-O0`.
- **A larger stack.** It hides the size, and a thread's stack is fixed (c-backend.md §4.3).

## 5. Consequences

- A function's frame holds one large temporary per type at a time instead of one per statement. CeeUI's builders get
  this without a change, and the `drawIn` workaround can be dropped.
- A fourth NIR-level optimisation with its own switch, interpreter check and snapshot. The analysis is one dataflow
  per function with large temporaries of a shared type, so a function without any costs one pass over its locals.
- The C of a few library and compiler functions changes; nothing in a library's source does.

## 6. Tests

Proposed only, none has been run: those of §3. What has been run is §1.2, on the released compiler and edited C.

## 7. Recommendation and questions

**Recommended: build it as written.** It needs no new fact: NIR's `StorageDead` and the borrow checker's rule already
say when a temporary's storage ends. The C build is the one place that keeps it longer, and a check in the interpreter
tests the analysis on every run.

1. **The threshold.** More than 1,024 bytes, the backend's existing "large" (recommended), or lower, say 256. Lower
   shares more, changes more C, and gives the C compilers fewer separate values to place.
2. **Functions with `unsafe`.** Left out in this step (recommended). A raw pointer to a temporary used after its
   `StorageDead` is already a fault in the interpreter, so they could be included; leaving them out costs little and
   keeps the first step's argument to what the borrow checker proves.
3. **Async frames.** Not in this step (recommended); a later ADR, with a measurement of a task frame that needs it.
4. **Named locals in disjoint scopes.** Not in this step (recommended); it is the debug-build question of ADR 0162 §3.

## 8. As built (2026-12-26)

Built on branch `adr/0450-shared-temporaries`, as §2 says, with two more rules (optimisations.md §8.1 rules 7 and 8; rules 6 and 7 since ADR 0452 took out rule 2, and rule 8 now also counts a drop).
Both make the pass share less, never more, so the argument of §2.2 holds unchanged. Both came from measuring the
compiler's own C, 26,865 functions, with Apple clang 21 at `-O2 -fstack-usage`:

- **Rule 7: a temporary that a `return` reads is not shared.** With §2 as written, `checkAlone`'s frame went from
  10,368 to 368 bytes, but `checkInPackage`'s grew from 21,024 to 31,136. Each early `return Err(…)` had its own
  temporary, which clang built straight in the caller's result. Once those temporaries were one variable, which another
  path also used inside the function, clang had to give it a slot.
- **Rule 8: both temporaries must be borrowed** (a `Ref` or `Slice` takes their address). With rule 7 alone, the
  pass shared 19 more of the compiler's temporaries. No frame got smaller, and `compileInMemoryFrom`'s grew by 848
  bytes: clang already forwards a temporary that is built, copied once and consumed, or reuses its slot, and one variable
  for several stopped that. §1.3's argument is about temporaries whose address escapes, which no C compiler can share.
  Rule 8 limits the pass to those.

With both rules, the compiler's own C and frames are the same as with `--no-shared-temporaries` (283,974 temporaries,
1,784,064 bytes of frames in all). `frames/large-values` is unchanged: its temporaries are not borrowed. The shape of
§1.2 is unchanged by both rules: 2,096 bytes with clang 21 and gcc 16 at `-O2`, from 18,544. Building the C of the
compiler took 14.27 s with the pass and 14.09 s without it, before rules 7 and 8, within the noise of one run each.

The interpreter's check (§3) was tested by building the pass with the interference test turned off:
`run-pass/shared-temporaries` stopped at `oneCall` with "a shared temporary is in use by another local (_3 while _1)",
exit status 70, where the native build printed 57 for 47.

What was run is in ROADMAP §10's row of the same date.


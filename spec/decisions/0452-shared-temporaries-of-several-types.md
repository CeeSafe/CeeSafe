# ADR 0452 — Shared temporaries of several types, and temporaries that are dropped

- Status: **Accepted**, 2026-12-26, by the owner: "Yes, I accept ADR 0452 with those answers", to the proposal and
  the recommended answer to each question of §7. It was written at the owner's "Go ahead", before anything was built,
  and built the same day as written (§8).
  It comes from MurshiSoft's measurements of 0.95.125, relayed by the session "CeeUI SwiftUI compatibility upgrade
  plan". It extends ADR 0450, and its number was agreed with the CeeUI session, which took 0451.
- §1's numbers come from MurshiSoft's own generated C:
  - MurshiSoft main 3f00c12 at CeeUI 6c82502, `ceesafec build --emit c` with 0.95.125.
  - Compiled on macOS arm64 with Apple clang 21, `-c -O2 -fstack-usage`; sizes are what clang reports for `sizeof`.
  - §1.3's edits were made by hand to a copy of that C. No Linux or Windows compiler was used. Nothing has been built
    in ceesafec.
- Scope (as proposed):
  - `src/nir/shared_temporaries.cee`: the grouping, and the rule for what counts as taking an address.
  - `src/backend/c_body.cee` and `c_names.cee`: a group of several types is declared and named as a union.
  - `spec/optimisations.md` §8.1 and `c-backend.md` §4.
  - The corpus's `emit-c/shared-temporaries` snapshot and its run-pass twin.
  - No change to the language, to a library, to the runtime or to the interpreter's check.

## 1. Context

### 1.1 What 0.95.125 changed for MurshiSoft: nothing

ADR 0450 shares a large temporary only with others of its own type, and only when a borrow takes its address (its
rules 2 and 8). MurshiSoft's C from 0.95.125 is byte for byte the C from 0.95.124, apart from the version line. There
are two reasons:
- CeeUI's `Stack.draw` takes the stack by value since CeeUI 95, so the views have no borrowed large temporaries left.
- Their views are no longer large: 2.3 to 4.3 KB per `@builder` block.

The frames that are still large, on the main thread:

| Function | Frame (clang `-O2`) | What fills it |
|---|---|---|
| `ErpApp_close` | 258,064 | the result of `let _ = this.<kind>.remove(k)` for 103 kinds of screen, each its own temporary |
| `main` | 207,920 | two named 54,976-byte `Pane` locals, and the `Result` they come from (§1.4) |
| `ErpApp_open` | 150,736 | 181 screens and rights built, then passed by value to `push` |

On the main thread, `main` plus `close` is about 466 KB before any view runs. Windows gives a program's main thread
1 MiB.

### 1.2 `close`: 103 temporaries of 103 types, each dropped

`app/src/app.cee:1622` discards the screen it removes, once per kind. The C for one kind:

```c
    CEE_TEMP ceeT_AccountCard t_117;            /* one of 103 declarations at the top */
    ...
        t_117 = ceeM_S13VectorEditing1S11AccountCard_remove(t_118, v_k_2);
        ceeD_11AccountCard(&t_117);
```

- **What the declarations add up to.** `close` declares 103 such temporaries, 257,896 bytes in all. Its frame is
  258,064 bytes, so clang shares none of them.
- **Why clang can't.** Each temporary's address is passed to its drop glue, so it escapes.
- **Why ADR 0450 can't.** Its rule 2 needs one type, and the 103 temporaries have 103 types. Its rule 8 needs a `Ref`
  or `Slice`, and a NIR `Drop` is neither, although the C passes the temporary's address all the same.
- **The candidates.** 44 of the 103 are over 1 KiB: 228,120 bytes in all, the largest (`WorkContractScreen`) 56,032.
- **The app's workaround** (MurshiSoft branch `perf/app-frames`, not merged):
  `@outOfLine fn dropAt<T>(v: borrow mut Vector<T>, at: usize) { let _ = v.remove(at); }`, called once per kind. It
  takes `close` to 48 bytes, at the cost of one generic function per program that does this.

### 1.3 The same C with one union, edited by hand

**`close`.** The 44 temporaries over 1 KiB were made members of one C union declared at the top of `close`. Each
member is written as `cee_share.mN` where the C had `t_N`. In the C's text, each of the 44 is used on two lines next
to each other, the call and the drop, and no two of those spans overlap. The file was then compiled whole, as
MurshiSoft compiles it:

| `ErpApp_close` | Frame |
|---|---|
| as 0.95.125 writes it | 258,064 bytes |
| the 44 large temporaries in one union | **86,352 bytes** |

The 86,352 bytes are the union (56,032) plus the 59 temporaries under 1 KiB (29,776 bytes), which stay separate.

**`open`.** The same edit makes `open`'s 43 temporaries over 1 KiB (221,112 bytes, the largest 56,032) members of one
union. Its frame goes from 150,736 to **121,392** bytes, not to the 86 KB that its declarations would give. Each of
these temporaries is passed by value to `push`. On arm64, clang passes a large struct as a pointer to a copy that the
caller makes:
- Before the edit, the frame was already well under what the declarations add up to (251,224 bytes). So clang
  already shared or forwarded some of these temporaries itself, which it can do for a value that is only passed on.
- With one union, it seems to need a copy for each call again. Which copies it makes was not looked at further.

So sharing helps a temporary that is passed by value much less than one whose address escapes. §2.3 leaves those out.

### 1.4 `main` is not about temporaries

The CeeUI session's first reading of `main`'s 207,920 bytes was ten `ErpApp`, ten `Ui` and nine `Window`
temporaries. In the C they are all pointers (`ceeT_ErpApp * t_63`). What fills `main` is the program's own code,
`let pane = match … { Ok(p) => p, … }`, which the C writes as follows:

```c
    v_p_20 = t_93.u.v_Ok.f__0;        /* p: the match arm's binding, a 54,976-byte Pane */
    v_pane_21 = v_p_20;                /* pane */
```

That is three copies of one 55 KB value: the `Result` `t_93`, then `p`, then `pane`. `p` and `pane` are named
locals, which ADR 0450 left for a later decision (its question 4). The fix is to put a binding that is moved whole into
a `let` straight into the `let`'s local: temporary forwarding (ADR 0162) applied to pattern bindings. That is not
this ADR (§7, question 4).

## 2. Decision (proposed)

### 2.1 A group may hold several types

ADR 0450's rule 2, "they have one type", is dropped. Every other rule of `optimisations.md` §8.1 stays:
- compiler temporaries;
- more than 1,024 bytes;
- no initializer;
- storage never live together;
- no `unsafe`;
- not returned;
- an escaping address, which §2.2 widens.

A group whose members all have one type is declared as now: one variable of that type, named after its first member.
A group whose members have several types is a C union, declared once at the top of the function:

```c
    CEE_TEMP union { ceeT_AccountCard m117; ceeT_WorkContractScreen m140; /* … */ } t_117;
```

- **Naming.** The union is named after the group's first member. A member is written `t_117.m140`: the group's name,
  then `m` and the member's own NIR index. Members of the group's first type are written the same way, so that one rule
  covers them all.
- **Sizes.** The union has the size of its largest member and the strictest alignment of any member. The layout of
  each member type stays what `TargetInfo` says.
- **Order.** Candidates are taken by decreasing C size, then by index, and each joins the first group it does not
  interfere with. With several types in one group, taking the largest first puts the small ones into a group whose size
  is already set. The C stays deterministic.

C allows this:
- A union member is an object of its own type. Writing one makes it the union's active member (C11 6.5.2.3, 6.5p6),
  and each member is written whole before it is read (ADR 0450's rule 4).
- `&t_117.m140` points at that member, an object of type `ceeT_WorkContractScreen`. A callee that reads or writes
  through that pointer uses the member's own type, which 6.5p7 allows.
- No member is ever read through another member's type: the storage rule makes sure that one member's lifetime ends
  before the next one's begins.

### 2.2 A dropped temporary escapes too

ADR 0450's rule 8 becomes: **its address escapes into a call**. That holds when either of these is in the function:
- a `Ref` or `Slice` takes its address (as now);
- a `Drop` of it calls drop glue, because its type has some. The C passes the temporary's address to the glue, as in
  §1.2.

As in ADR 0450 §8, a temporary that is only copied or moved is left to the C compiler.

### 2.3 What it does not touch

- **A temporary passed by value and never borrowed or dropped** (`open`'s shape, §1.3) is not a candidate. Sharing
  gave back about a fifth of `open`'s frame, and clang then seems to copy each argument again. The rest of that cost is the
  copy that C makes of a large argument, which only a change to how CeeSafe passes large values could remove (§4).
- **Named locals** (`main`'s shape, §1.4).
- Temporaries of 1,024 bytes or less (§7, question 2).
- Async frames and functions with `unsafe`, as in ADR 0450.

### 2.4 Its switch and its check

- **Switch.** `--no-shared-temporaries` turns off both ADR 0450 and this ADR. There is no new switch.
- **The interpreter's check** (ADR 0450 §3) works on groups, not types, so it needs no change. A member mentioned while
  another member is maybe live stops the run with "a shared temporary is in use by another local", status 70.
- **What a program can observe.** Nothing, as with ADR 0450: no CeeSafe program can name a temporary or see its
  address once its storage has ended.

## 3. How it is checked

- **The interpreter's check**, on every run of the corpus and of the fault sweep (ADR 0450 §3).
- **The `emit-c/shared-temporaries` snapshot.**
  - Its near miss "two types" becomes a shared case. That is a reviewed change to the expectation, recorded in the
    test's comment.
  - New cases: temporaries of several types in one union; a dropped temporary that is never borrowed; a group whose
    largest member comes after a smaller one.
  - The run-pass twin prints the same values; its expected output comes from the Python oracle, as before.
- **The compiler's own C.** Build it with and without the switch, compile both with clang `-O2 -fstack-usage`, and
  compare every frame, as ADR 0450 §8 did. Any frame that grows is a finding, to be explained or to change a rule
  before this is accepted as built.
- **The 660 programs** (the benchmarks and run-pass): which programs' C changes, and the benchmarks' times wherever it
  does.
- **MurshiSoft**, through the CeeUI session: `close` with the workaround taken out, and `open`.
- The fixed point and the whole contract suite on Linux, as for any change to the compiler.

## 4. Alternatives considered

- **A `char` array with casts instead of a union.** It saves nothing over a union, and reading a struct through a
  pointer cast from a `char` buffer breaks C's aliasing rule (6.5p7) unless every access is a `memcpy`. A union states
  what the storage holds.
- **A union for every temporary, not only large ones.** Small ones are what the C compiler places best (registers,
  forwarding), and ADR 0450 §8 measured that taking them away from it costs.
- **Drop a discarded result in place**, so that `let _ = v.remove(k)` never makes a temporary. The result still needs
  memory for `remove` to build it in and for the glue to drop it from, so it would still need a slot. The slot is the
  problem, and sharing is the fix that covers every shape of it.
- **The app's `@outOfLine` helper** (§1.2). It works, but every program would have to find the problem and write the
  helper itself.
- **Pass large values by pointer** (a change to CeeSafe's calling convention). That is what `open` needs (§1.3), and it
  would affect every call that passes a large value, the C ABI and `extern "C"` too. It needs its own ADR, with its own
  measurements. Not this one.
- **Ask the C compiler.** Clang has no option that makes it share slots whose address escapes, because it cannot know
  that the callee does not keep the address.

## 5. Consequences

- **What it fixes.** A function that discards or drops many large values of different types, in turn, needs stack for
  the largest one: `close` goes from 258 KB to 86 KB in §1.3's measurement, and MurshiSoft can drop `dropAt`.
- **The C.** A function's temporaries may now be a union, and its C is harder to read where they are. The interpreter's
  check, the snapshot and `--no-shared-temporaries` stay the ways to see and test it.
- **What it doesn't fix.** `main` (named locals) and most of `open` (copies of by-value arguments) stay as they are.
  §7 says what would fix them.

## 6. Tests

§3 lists them. The expected values come from the Python oracle that ADR 0450's tests use. The snapshot is a reviewed
edit, not a regeneration.

## 7. Recommendation and questions

**Recommended: build §2.1 and §2.2 as written,** with the same measurements as ADR 0450. Keep them as built only if no
frame of the compiler grows, or if every one that grows is explained. They fix `close`'s shape for every program, and
need no new fact: the storage rule and the interpreter's check are ADR 0450's.

1. **Several types in one group, as a C union.** Yes (recommended).
2. **The size threshold.** Keep more than 1,024 bytes (recommended). Lowering it to 256 would add part of `close`'s
   29,776 bytes of small temporaries, but it takes slots away from the C compiler, which ADR 0450 §8 found costs.
3. **Temporaries passed by value** (`open`). Leave them out (recommended). Sharing gave back 29 KB of 151 KB. A later
   ADR on passing large values by pointer is the fix that would matter, if MurshiSoft's stacks still need it.
4. **`main`'s bindings.** A later ADR (recommended): forwarding a pattern binding that is moved whole into a `let`. It
   would take one of `main`'s three 55 KB copies away, and that is a different analysis from this one.

Separately, and not for an ADR: MurshiSoft found that `VectorEditing<T>.remove` takes twice its element on the stack
(112,192 bytes for a 56,032-byte screen). That is a library function, and it should be looked at in its own change.

## 8. As built (2026-12-26)

Built on branch `adr/0452-temporaries-across-types` as §2 says, with no rule added or changed. ADR 0450's rule 2 is
gone, so the rules of `optimisations.md` §8.1 are numbered 1 to 7; rule 7 is the one §2.2 widens.

- **The compiler's own C** is byte for byte the same with the pass on and off. None of its frames can change, so the
  measurement ADR 0450 §8 made has nothing to compare.
- **663 programs** (run-pass and the benchmarks' CeeSafe sources):
  - 656 have the same C with the pass on and off. 3 build only with options that the sweep doesn't give.
  - 4 change: `shared-temporaries` itself, and one library function, `zencCompressOnto` in the zstd encoder, which
    reaches `zstd-dictionary`, `zstd-encode` and the `codecs` benchmark. Its two `Result` temporaries, of two types,
    each dropped, are now one union.
  - In `codecs`, with clang `-O2 -fstack-usage`, `main`'s frame (which inlines that function) goes from 28,336 to
    23,584 bytes, and no frame grows.
- **MurshiSoft** (9fb033f, without the `dropAt` workaround, measured by the CeeUI session with clang `-O2`):
  - `ErpApp_close` goes from 258,064 to 86,352 bytes, as §1.3's hand edit gave.
  - `ErpApp_open` is unchanged at 150,736, as §2.3 says: its temporaries are passed by value.
  - One more frame shrinks, ceetls' `ServerConfig_copy`, from 56,336 to 42,816.
  - None of the app's 30,280 functions has a larger frame.
- **The interpreter's check** was tested as in ADR 0450 §8, with the interference test turned off: the run stopped at
  `oneCall` with "a shared temporary is in use by another local (_3 while _1)", exit status 70, where the native build
  printed 57 for 47.

What was run is in ROADMAP §10's row of the same date.

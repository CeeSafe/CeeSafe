# ADR 0446 — Ownership errors that show the way: the loop, the variables between, the branch

- Status: **Accepted**, 2026-12-25, by the owner: "I accept ADR 0446 as recommended". Built the same day (§5). Phase 4,
  item 2 of `ASSURANCE_ROADMAP.md`. The figures marked "tried" come from a throwaway copy (§1.3).
- Scope: the notes of N0212, N0240–N0243, N0245 and N0250 (`src/nir/borrow.cee`, `move_check.cee`), `lifetimes.md` §9,
  `diagnostics.md`, `tools/run_corpus.py`. No program is accepted or refused that was not before; no code or position
  of an error changes.

## 1. Context

### 1.1 What the errors leave out

The borrow and move checks follow every path of a function, and report where a path goes wrong. The report names the
ends of the path, not the way. Each case below is what `ceesafec` 0.95.123 prints today.

**A loop.** The two places are one, and nothing says why that is wrong:

```text
again.cee:8:9: error[N0250]: 'n' is used here after it was moved (on at least one path)
8 |         eat(n);
  = note: the value was moved here (8:9)
```

A borrow made in one turn of a loop and in the way in the next is as puzzling: the note "is borrowed here" stands
*below* the error, or "is used later here" above it.

**The variables between.** The error is about `v` and `v[0]`; the use is of `shown`, which the reader never saw borrow
anything:

```text
match.cee:9:5: error[N0241]: cannot borrow 'v' as mutable while 'v[0]' is borrowed
9 |     v.clear();
  = note: 'v[0]' is borrowed here (2:5)
  = note: the borrow is used later here (10:12)
10|     return shown.length;
```

**A returned reference.** N0245 names the parameter and has no note at all. In a function that sets `best` in a branch
and returns it, the error is at `return best;` and says `b`.

**A part.** After `eat(p.a)`, a use of `p` says "'p' is used here after it was moved": it was not, its field was.

**A branch.** N0212 says a variable "may not have been assigned a value", and not on which way.

### 1.2 How often

The `check-fail` programs of the corpus, 2026-12-25. They are small programs, each made to show one error, so real ones
have longer ways and more loops than these figures say:

| | Errors | |
|---|---|---|
| N0240–N0243, a borrow in the way | 239 | 12 go round a loop; 18 have a variable between (tried) |
| N0245, a returned reference | 116 | 86 have no note |
| N0250, a moved value | 78 | 4 are at the place of the move itself; in 5 only a part was moved; 6 have no note |
| N0212, not assigned | 10 | none has a note |

No test looks at a note's text today: `run_corpus.py` compares codes and lines.

### 1.3 What was tried

About 180 lines in a copy of `src/nir/borrow.cee`, for borrows and returned references:

- **The variables between are known already.** The borrow check keeps how loans go from local to local
  (`Borrows.edges`). The shortest way from where the borrow is made to the local whose use keeps it is the answer. Over
  the 355 errors, 21 gain one note and none gains two.
- **The loop needs real loops.** Judging by the order of the blocks said "in the next iteration" in functions without a
  loop. With dominators, the 12 errors named are all in loops. `src/nir/control_flow.cee` has dominators already, for
  the C backend.
- Every error kept its code, place and message.

With it, three of the cases above say:

```text
  = note: 'v[0]' is borrowed here (2:5)
  = note: 'shown' holds the borrow from here (5:16)
  = note: the borrow is used later here (10:12)

  = note: 'lines[_]' is borrowed here, in an earlier iteration of the loop (7:13)
  = note: the borrow is used later here (6:31)

ret.cee:6:5: error[N0245]: the returned reference may be derived from parameter 'b', which the return type does not list
  = note: 'best' holds the borrow from here (4:9)
```

## 2. Proposal

### 2.1 The loop

A note says that the way goes round a loop when there is no other way: when the earlier place does not reach the later
one without an edge back to a loop's start (an edge to a block that dominates where it comes from).

- N0240–N0243: "… is borrowed here, **in an earlier iteration of the loop**", and "the borrow is used later here,
  **in the next iteration of the loop**".
- N0250: "the value was moved here, **in an earlier iteration of the loop**".

### 2.2 The variables between

"**'shown' holds the borrow from here**", for each named variable on the shortest way from the borrow to the use, or, for
N0245, from the parameter to the `return`. Left out: temporaries, a variable set in the statement that makes the borrow
or in the one that uses it, and all but the last three.

### 2.3 The part that was moved

Where the move took a part of what is used, the note names it: "**'p.a'** was moved here", and the message says
"'p' is used here after a part of it was moved".

### 2.4 "On at least one path"

N0250 always ends in "(on at least one path)". It says so only when there is also a path on which the value was not
moved; otherwise "'n' is used here after it was moved".

### 2.5 The branch without a value

N0212 gains a note at the last branch on the way that decides it: "**'x' is not assigned when this is false**" at the
condition, or "**'x' is not assigned in this arm**". Where no one branch decides it, there is no note. This part was not
tried; if a rule that is always right proves hard to state, it is left out and the ADR says so.

### 2.6 What holds for all

- Notes are found only once there is an error: a clean check costs nothing.
- The order of the notes is the order of the way: made, held, used.
- The JSON form, the language server's related information and the MCP server need no change: these are notes as before.

### 2.7 Tests

- `run_corpus.py` learns `// note: TEXT`: a note at that line with that text. In a file that has one, every note of an
  ownership error must be named, so a note too many fails as one too few does.
- A corpus program per rule and per exception, with the texts written by hand: a borrow before a loop used in it (no
  loop text), `continue`, nested loops, a `while` whose condition uses the borrow, a branch that merges.
- Over the whole of `check-fail`, the codes, places and, but for §2.3 and §2.4, the messages are those of before; and
  every error that speaks of a loop is in one.
- The guide and the book print these errors: their checks compare the text, and what changes is edited there.

## 3. Alternatives

- **Print the source line under each note**, as under the error. It would help a reader in a terminal; an editor
  shows the places already. It changes the output of every error with a note and the examples of the book that show one
  (about 25), so it is a decision of its own (§4, question 3).
- **Draw the whole path**, block by block. Long, and most of it is not the cause.
- **Accept more programs** (a flow-sensitive borrow check). A different question: these are the errors that remain.
- **The missing fact of an N0374** (`@neverPanics`, ADR 0439) is the other half of the roadmap's item. The way of a
  borrow and the fact a proof lacks share no code, so it is left for its own ADR.

## 4. Questions for the owner

1. **Build §2.1 to §2.5?** Recommended: yes.
2. **Change the message of N0250** as in §2.3 and §2.4? Recommended: yes. The code and place stay; a script that
   matches the text "(on at least one path)" would need the code instead.
3. **Print the source line under notes?** Recommended: not now.

Accepted as recommended: §2.1 to §2.5 are built, N0250's message changes, and no source line is printed under notes.

## 5. As built

- `src/nir/error_paths.cee` has what the notes ask of the flow: `reachesForward` (§2.1) and `noteUnassigned` (§2.5), over
  the dominators of `control_flow.cee`. The holders (§2.2) are found in `borrow.cee` (`noteHolders`), which now keeps the
  statement each loan edge comes from; the parts and the wording of N0250 are in `move_check.cee`.
- **§2.5 is built, with other words.** A rule could be stated: going back from the read along the ways that leave the
  variable without a value, the first branch met that has one side from which every way assigns it and another from which
  some way does not. The note stands at the `if`, `while`, `for` or `match` itself, not at its condition, so it says
  "when the condition of this 'if' is false", not "when this is false"; for a loop, "when the body of this loop never
  runs". For a `match` it says "not every arm of this 'match' assigns 'x'", at the `match`: an arm has no position
  in NIR. "May not be assigned" stands where another branch may still have given the variable a value. Other branches
  (`&&`, `?`, an arm's guard) get no note.
- `tools/unassigned_fuzz.py` ("unassigned" in the contract suite and `tests.yml`) goes every way through random
  functions and compares N0212 and what its note says. It found a defect in the first draft, "is not assigned" for "may
  not be assigned" at a `while` whose body always leaves; both shapes are in `check-fail/adr0446-unassigned.cee`.
- Where a `match` takes an enum apart it consumes the enum on every arm (type-system.md §18.4), so N0250 after it says
  "after it was moved", without "(on at least one path)", though only one arm binds a payload.
- Over `check-pass` and `check-fail` (3,182 diagnostics), codes, places and fixes are those of the compiler before.
  57 messages changed, all N0250: 51 lost "(on at least one path)" with nothing else changed, 6 name a part.

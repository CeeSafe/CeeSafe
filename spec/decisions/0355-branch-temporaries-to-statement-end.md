# ADR 0355 — A branch's temporaries live to the end of the statement

- Status: **Accepted** by the owner, 2026-12-14 ("Yes, I accept ADR 0355 as recommended"), §7's questions as
  recommended: extend a branch's temporaries, a block's final expression included, released as the next free patch.
  Proposed the same day. Raised by cee-whatsapp (its `CEESAFE_FINDINGS.md`, F4, found with ceesafec
  0.95.91; repro `repros/f4-if-temporary/main.cee`), passed on by the "Porting" session; the owner: "Go ahead with
  F4". Revisits type-system.md §15.3 ("Temporaries") and ADR 0073 §2 ("Ownership"), which this ADR would change.
- Scope:
  - `src/nir/nir_builder.cee` (the lowering of a branch's value, `HirStmt.Yield`);
  - `spec/type-system.md` §15.3, `spec/lifetimes.md` §2 and §6, ADR 0073's note;
  - tests; the guide's and book's texts that state the old rule, if any.
  - No grammar, checker or emitter change.

## 1. Context

- **The report.** `total(make(1)[..])` compiles, and `total(if (flag) make(2)[..] else make(3)[..])` is N0243, "a
  temporary value is dropped at the end of this statement while still borrowed". cee-whatsapp read lifetimes.md §2,
  "A temporary lives until the end of the source statement that created it", whose only exception is an `if`'s or
  `while`'s condition, and took this for a checker bug.
- **It is the specified rule.** type-system.md §15.3 says: "Temporaries made while evaluating a branch end when the
  branch ends, as at the end of a statement (`lifetimes.md` §6). A reference to one cannot be the branch's value
  (N0243)." ADR 0073 §2 extends it to a value block's value. The lowering does exactly that: each branch's value is a
  `HirStmt.Yield`, lowered as a statement of its own, whose temporaries end before the join.
- **The rule costs more than it gives.** A branch that gives a view of a value made in it is common in code that
  chooses where its bytes come from: a key or a table picked by a flag, a default buffer. The workaround is a local
  before the statement, which makes both values on every run, or an `if` statement around two calls.
  - `match` already keeps its scrutinee's temporaries to the end of the `match` (§18.4).
  - Only the condition of an `if` or `while` needs its temporaries to end early, so that a borrow taken there does
    not reach the body (M15 S2). A branch has no body after it: its value is used by the statement around it.
- **lifetimes.md does not say it.** Its §2 and §6 name no branch, so a reader of the borrow rules alone cannot find
  the rule; that is how the report came about.

## 2. Proposal

### 2.1 The rule

- **The temporaries made while evaluating a branch's value live until the end of the source statement that holds
  the `if` or `match` expression**, as the statement's own do. That covers an expression branch, a block branch's
  final expression, and a value block's final expression (ADR 0073).
- **Only the temporaries of the branch that ran exist,** and only those are destroyed at the end of the statement,
  in the reverse of the order they were made, after the statement's own later temporaries, as for any statement.
- **Unchanged:**
  - a block branch's or value block's **locals** end when the block ends: a reference to one cannot be the value
    (N0243, "'v' goes out of scope while still borrowed");
  - an `if`'s or `while`'s **condition** still ends its temporaries before the branch (M15 S2);
  - a `match` scrutinee's temporaries, until the end of the `match` (§18.4).
- **What a program sees.** Code that compiles today keeps its meaning except for one thing: a branch temporary whose
  type has a `drop` with an effect is destroyed later, at the end of the statement rather than the end of the branch.
  No test in the corpus observes the difference (§5).

### 2.2 The lowering

- `HirStmt.Yield` stops opening a statement of its own: the temporaries its value makes join the list of the
  statement that is open, which `endStatementTemps` ends after the join.
- A temporary made on one path only is maybe-initialised at the `StorageDead`. Drop elaboration already gives such a
  local a drop flag, as for a variable assigned in one branch (§14.4), so nothing else changes.
- An early exit (`return`, `break`, `?`) inside a branch already ends the open statements' temporaries
  (`emitStorageDead`), the branch's now among them.

### 2.3 The documents

- type-system.md §15.3, "Temporaries": the rule of §2.1, and N0243 only for a reference to a block's local.
- ADR 0073's ownership note: a reference to a value block's temporary can be the value; to a local, N0243.
- lifetimes.md §2: after the condition's exception, "A branch's value is part of the statement around it: its
  temporaries end with that statement." §6: the same, with the `if` example.

## 3. Alternatives considered

- **Keep the rule, and write it where the borrow rules are** (lifetimes.md §2 and §6, N0243's explanation naming a
  branch). Cheap and safe, but it keeps the workaround, and the cases it rejects are sound.
- **Extend only an expression branch, not a block's final expression.** Two rules for one idea; a block branch's
  final expression is where the same code goes once it needs a `let`.
- **Rust's 2024 edition** drops a block's tail-expression temporaries before the block's locals, because a temporary
  that borrows a local and outlives it was accepted before by mistake. Here the borrow checker already sees the
  temporary's drop read its loans (type-system.md §25.7, rule 6), so the program is rejected instead (§5).

## 4. Not in this ADR

- Extending temporaries made in a `let`'s initialiser beyond the `let` (Rust's temporary lifetime extension).
- The condition's rule (M15 S2).

## 5. Evidence (prototype, 2026-12-14, macOS arm64; not committed)

The prototype removes `HirStmt.Yield`'s own statement (§2.2), built on 0.95.93:
- cee-whatsapp's repro compiles and prints 4 and 12, compiled and interpreted.
- A type with a printing `drop`, made in either branch of an `if` and in a `match` arm and viewed by the call around
  it: only the branch that ran is destroyed, after the call, compiled and interpreted.
- A value block whose final temporary, with a `drop`, borrows the block's local `v`: still rejected, "'v' goes out of
  scope while still borrowed" (0.95.93 also reported the two branch temporaries).
- The whole corpus passes compiled: run-pass 556, check-fail 465, emit-c 45 (every snapshot the same C).

## 6. Testing

- `run-pass/adr0355-branch-temporaries.cee`: the repro; types with `drop` in `if` and `match` branches and in a value
  block's final expression, with the order of the drops printed (expected by hand from §2.1); a `?` and a `return`
  inside a branch after a temporary is made; with `--check-leaks`, compiled and interpreted.
- `check-fail/adr0355-branch-locals.cee`: a reference to a block branch's local (N0243), and a temporary that
  borrows one and has a `drop`.
- A fault sweep over the run-pass program's allocations.
- The emit-c snapshots unchanged; the contract suite and the fixed point at the release.

## 7. Questions for the owner

1. Extend a branch's temporaries to the end of the statement (recommended), or keep the rule and only write it into
   lifetimes.md and N0243's explanation?
2. Include a block's final expression with an expression branch (recommended), or expression branches only?
3. Release it as the next free patch after 0.95.93 (recommended)?

## 8. Implementation (2026-12-14)

- **The lowering** (`src/nir/nir_builder.cee`): an `if` or `match` expression (`HirExpr.StmtValue`) records the
  statement's temporaries that are open where it begins (`Lowering.resultTemps`, beside `results`). Its branches'
  `HirStmt.Yield` lowers the value into that list instead of a statement of its own. With no statement open it
  keeps its own, as before.
  - Found while implementing: §2.2's "the list of the statement that is open" would have been a `match`
    expression's own list, which ends with the `match` (§18.4), so a `match` arm's temporaries would still have
    ended early (the test's `match` case was N0243). They go to the list open where the expression began.
  - Drop elaboration needed no change: a temporary made on one path gets a drop flag at the `StorageDead`, as §2.2
    expected.
- **The documents:** type-system.md §15.3 ("Temporaries"), lifetimes.md §2 and §6, ADR 0073 (an amendment line,
  and a note on its ownership bullet). No guide or book text stated the old rule.
- **Tests:**
  - `run-pass/adr0355-branch-temporaries.cee`, with its expected lines derived by hand from §2.1:
    - the repro;
    - a type with a printing `drop`, in `if` branches, `match` arms and a block branch with a local of its own;
    - the order of a statement's own temporary and a branch's;
    - a `?` after the statement's temporary;
    - a `?` after a temporary made in the branch;
    - a `return` in a branch.
    It passes compiled and interpreted, both with `--check-leaks`.
  - `check-fail/adr0355-branch-locals.cee` covers two cases, each N0243 at the block's end:
    - a view of a block branch's local;
    - a temporary that borrows a block's local and reads it in its `drop`.
- **Deviation from §6:** there is no fault sweep. The test's allocations are `push(…)!`, and the change moves no
  allocation; `--check-leaks` covers the drops it does move.

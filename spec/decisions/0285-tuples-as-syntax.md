# ADR 0285 — Tuples as syntax: values taken apart where they are made, and results of several values

- Status: **Accepted** by the owner, 2026-11-30 ("Yes, I accept the ADR. Go ahead"), §8's questions as recommended.
  Proposed the same day at the owner's instruction ("investigate … the best possible way to add this feature which
  is most sought out"; "draft the ADR and start stage 1"). It supersedes ADR 0216 ("no tuples") and ADR 0123 §1's
  "is not getting them". Stage 1 (§3.1) changes no syntax; it is implemented on branch `adr/0285-tuples` (§7).
- Scope: grammar.md (expressions, patterns, types); type-system.md §12 (structs), §14.3 (moves), §15 (patterns);
  lifetimes.md §8; diagnostics.md N0100, N0251; `src/syntax/parser.cee`, `src/check/is_patterns.cee`,
  `src/check/patterns.cee`, `src/nir/nir_builder.cee`; lib/core (stage 3).

## 1. Context

ADR 0216 declined tuples for five reasons; the fourth is the one an implementation meets: "one more aggregate kind
is one more of everything: layout, Copy and drop rules, equality, generics over arity, patterns, the C mapping, the
interpreter, `ceesafec doc`." §4 of it says what would change the decision: a finding that the missing tuple costs
work. No port's findings file lists it yet. What there is: ADR 0085's count of 4,058 tuple pattern arms in one Rust
code base, ADR 0216's own counts (383 two-field structs without functions, 94 out-parameters), and the owner's
report, 2026-11-30, that it is the feature most asked for.

An earlier attempt is reported to have regressed and was stopped. No trace of it was found (no branch, stash,
worktree or commit, searched 2026-11-30), so what follows is derived from the compiler at 0.95.33 and from probes
run with ceesafec 0.95.32 and 0.95.33, not from that attempt.

### 1.1 Why a tuple as a new kind regresses

Counted at 0.95.33 (303b9827):

| What a new kind meets | Count |
|---|---|
| `match` sites over `ExprNode`, `TypeNode`, `PatternNode` | 168, 33, 23; all but 8 end in `_ =>` |
| references to `TypeKind.X` | 1,187 in 74 files, most of them `if` tests or `_ =>` arms |
| `match` blocks over NIR's enums in src/nir, src/backend, src/interpreter | about 300, 23 exhaustive |

A new node or type kind therefore compiles after about eight edits, and some 215 walkers in the checker and the
formatter then skip it without a diagnostic: closure captures, shadowing, loop copies, constant generics, the
formatter's glue. What is skipped is found only by a program that needs it.

The parentheses collide as well (src/syntax/parser.cee): `(a, b) =>` is a closure's parameter list (`isClosureStart`,
2077); `Slice<(A, B)>` is read as a constant argument (`parseGenericArgument`, 3564); `Vector<(A, B)>.create()` makes
`<` a comparison (`genericArgumentListAt`, 3488); `borrow (a, b) T` is a source list (`isSourceList`, 1543); and
`t.0.1` is an identifier, a dot and the float `0.1` (src/syntax/lexer.cee:255).

### 1.2 What a generic struct already does

`struct Pair<A, B> { first: A; second: B; }` is, today, everything a tuple's semantics need (probes, 2026-11-30):

- `Pair<StringView, usize>` needs no region parameter (a type parameter's field is exempt from N0270, and the instance
  is scoped by its arguments, type-system.md §25.3);
- `Pair { first: 1u8, second: "a" }` infers its arguments, and an expected type reaches the fields;
- `let Pair { first, second } = f();` needs no `else` (ADR 0123), moving non-Copy fields;
- `match (Pair { first: a, second: b }) { Pair { first: Some(x), second: null } => … }` is checked for exhaustiveness
  by the matrix algorithm (src/check/usefulness.cee) and N0256 names the missing case;
- Copy, drop and Send follow from the fields; an unused instance emits no C; both back ends see `Aggregate`.

So a tuple can be *written* without being a kind: its syntax can mean a struct the checker already knows how to
check, lower, lay out and run.

### 1.3 Three things a struct does not do yet

1. **Taking a struct apart after `!` or `?` moves nothing.** `let Pair { first, second } = make()?;` is N0251 when a
   field is not Copy ("cannot move a 'String' out of an element or enum payload of 'a temporary'"). A call's result
   directly, a local, `let Some(Pair { … }) = e else`, and `match (e) { Ok(Pair { … }) => … }` all
   move. ADR 0227 §2.2 fixed the same refusal for one field, `e?.f`.
2. **A struct made of two loans and taken apart gives each part both loans** (one loan set per value, lifetimes.md
   §8, ADR 0214):

   ```ceesafe
   let Pair { first: x, second: y } = Pair { first: a.view(), second: b.view() };
   let n = x.length;
   a.clear();                    // N0241: 'a' is borrowed (by y, which views b)
   return n + y.length;
   ```

   The same two views as two `let`s are accepted. The struct is also built and copied to be read once, which only the
   C compiler removes (there is no scalar replacement, optimisations.md §6), and not in the interpreter.
3. **`@derive(Equal)` on a generic struct refuses an instance with a field that has no `==`** where the instance is
   made, compared or not (N0222).

## 2. Decision

**Tuples are syntax, never a kind.** Every form below is rewritten, in the parser or where the checker makes HIR, to
nodes that exist; nothing after the checker learns the word. Three rules follow from it:

- **A tuple is made to be taken apart.** It has patterns, and no `.0`: its parts get names where they are bound.
  That answers ADR 0216 §2.1 ("`.0` and `.1` are not read without a comment") and avoids `t.0.1`.
- **A tuple written and taken apart in one place is never built.** `match (a, b)` and `let (x, y) = (e1, e2);` hold
  each part in a temporary of its own: no copy, and each part keeps its own loans.
- **A tuple that crosses a function's result is a struct of lib/core's**, `Tuple2<A, B>` to `Tuple6<…>`, that the
  checker finds itself (as it finds `CStr`, src/check/cstrings.cee:26); a program cannot shadow it.

## 3. The stages

Each is a release of its own, with the contract suite passed before the next begins.

### 3.1 Stage 1: structs taken apart, without syntax (this branch)

- **§1.3's first.** `let PATTERN = e?;` and `let PATTERN = e!;` (with or without `else`), where `e` is no place, are
  taken apart as ADR 0227 §2.2 reads `e?.f`: the unwrapped value is moved whole into a hidden local, as
  `let whole = e?;` moves it, and the pattern takes that local apart, by the rules for any struct local. The same
  holds for `e? is PATTERN`. N0251 stays for a place (`let P { a, b } = opt!;` consumes `opt`; ADR 0227's reason).
- **§1.3's second.** Where the value a `let` pattern or a `match` takes apart is *written as a struct literal* of a
  struct with no `drop` block, and the pattern at that position is a struct pattern (in every arm, or `_`), the
  literal is not built: each field's operand is evaluated, in the literal's order, into a temporary of its own, and
  the patterns' fields test and bind those temporaries. Each temporary is a local to the borrow checker, with its
  own loan set and its own liveness; nothing in src/nir/borrow.cee changes, and ADR 0214 §2.1 stays unbuilt. A field
  the patterns do not name is still evaluated, and dropped where the literal would have been.

Both are observable only as programs accepted that were refused, and as fewer copies.

### 3.2 Stage 2: several values matched or bound together

```ceesafe
match (a, b) {
    (Some(x), Some(y)) => { … }
    (Some(x), null) | (null, Some(x)) => { … }
    (null, null) => { … }
}
let (quotient, remainder) = (n / d, n % d);
```

- `match (e1, …, en) { … }`, n from 2 to 6: each arm's pattern is a tuple pattern of n patterns, an or-pattern of
  them, or `_`. `let (p1, …, pn) = (e1, …, en);`, with `else` when a pattern can fail.
- The parser recognises both where nothing else can stand: a `,` after a scrutinee's first expression (parser.cee
  2731; today "expected ')'"), and a `,` inside a pattern's parentheses (2277). An arm is parsed as a pattern, so the
  closure lookahead is not asked.
- They mean stage 1's second rule over a struct of n fields that is never built; exhaustiveness is the matrix
  algorithm with n columns, which it already is for a struct's fields.
- N0100's "CeeSafe has no tuples" stays for every other `(a, b)`.

### 3.3 Stage 3: results of several values

```ceesafe
fn divide(n: u32, d: u32) -> (u32, u32) => (n / d, n % d);
fn parse(text: StringView) -> Result<(Header, usize), ParseError> { … }
let (header, used) = parse(text)?;
```

- A tuple type `(A, B)` is written **only in a function's or closure's result**: bare, or as an argument of `Result`
  or the operand of `?` there. That is where §1.1's three collisions in types cannot occur. Data that is stored has a
  struct with names, as now.
- A tuple value `(e1, …, en)` is a struct literal of `TupleN`, checked against the result type; `let (a, b) = f();`
  and tuple patterns under `Some`, `Ok` and in `match` are struct patterns of it. Stage 1's first rule is what makes
  `let (a, b) = f()?;` move.
- A value of a tuple type can be held (`let t = f();`), returned, and given to a type parameter; it has no members.
- Diagnostics, `ceesafec doc` and the language server print `(A, B)`; the C name is the struct's.
- `==` on tuples needs §1.3's third fixed, by checking a derived `==` where it is used. Whether tuples compare at
  all is §8's fourth question.

## 4. What is left out, and why

- **`.0`, `.1`.** §2's first rule.
- **Tuple types in fields, parameters, locals' annotations and generic arguments** (`Vector<(A, B)>`). Each is a
  collision of §1.1 or a stored pair without names. It can be opened later; it could not be closed.
- **One-element tuples and `()`.** `(e)` stays a grouping, and `void` the empty value; the formatter's same-tree
  check (src/formatting/fmt_command.cee:61) needs no rule for a trailing comma.
- **Tuples in the compiler's own sources.** Stage 0 is 0.95.10 (bootstrap/reference.md); lib/ may use them.

## 5. Options not taken

- **A `TypeKind.Tuple` and tuple nodes through HIR and NIR.** §1.1.
- **Loan sets per field** (ADR 0214 §2.1) for §1.3's second. It would serve every struct local, at an estimated 400
  lines in src/nir/borrow.cee, "the file every soundness argument rests on". Not building a literal that is taken
  apart at once needs none of it and serves the forms tuples add; ADR 0214 stays as accepted.
- **Stage 2 as a struct built and matched.** It works today (§1.2) and is §1.3's second: two loans merged, and a copy.
- **Anonymous result structs** (`-> { before: StringView, after: StringView }`). ADR 0216 §2.5 stands.
- **Only stage 2.** It answers ADR 0085's count, and leaves the 94 out-parameters and the one-use result structs
  ADR 0216 §1 counted.

## 6. Risks, and the gates for each stage

- **Diagnostics pinned exactly**: 440 check-fail and 46 parse-fail corpus files, tools/habit_messages_check.py
  (N0100's tuple messages), book/src/ch03-02-data-types.md. Stage 1 changes none; stages 2 and 3 edit the tuple
  messages, each a reviewed edit.
- **Byte-identical C**: the fixed point (tools/fixed_point.py) and 39 emit-c snapshots. Stage 1's second rule must
  not fire in the compiler's own sources in a way that changes behaviour, and its C for unaffected programs must
  not change.
- **Sequential arm tests.** A `match` with struct patterns retests each arm from the root (`lowerNestedMatch`,
  src/nir/nir_builder.cee:936); n columns make that n tests an arm. The C compiler merges them at `-O2`; the stage 2
  release measures a 3-column state machine against nested `match`es.
- **Evaluation order and drops** when a literal is not built: fixed by run-pass tests whose `drop` blocks print.
- Gates: `python3 tools/contract_tests.py --ceesafec out/ceesafec --release-stage0 <0.95.10>` (the corpus, the fixed
  point, the sanitizer families, fmt snapshots, spec, guide and book checks), and
  `tools/tree_sitter_check.py` once a corpus file uses new syntax (stage 2).

## 7. Stage 1 as implemented (2026-11-30)

Both rules are in the lowering to NIR, which both back ends run; the checker, src/nir/borrow.cee and
src/nir/move_check.cee are unchanged.

- **Unwrapped temporaries.** `lowerIsTest` (src/nir/is_lowering.cee): where the test consumes and the value is `t!`
  or `t?` of a temporary (`unwrapsTemporary`), the value is lowered as an operand and moved into a temporary, which is
  the place the pattern tests and moves out of. A `match` already did this for every consuming scrutinee
  (`lowerMatch`).
- **Literals not built.** `splitsApart` (src/nir/nir_builder.cee) is §3.1's condition: the value is a struct literal
  that gives every field a value, and every pattern (each alternative of an or-pattern, each arm of a `match`) is a
  struct pattern that does not take a `drop` block's struct apart, or `_`, with one struct pattern at least.
  `lowerSplitLiteral` then evaluates the fields in the literal's order, each into a temporary, and records them in
  `Lowering.splits` under a local of the struct's type that is never written or read. `structFieldPlace`, the one
  function through which a struct pattern reaches a field (to test, bind, move and bind for a guard), gives that
  field's temporary for such a local. Nothing else in pattern lowering changed.
- Tests (tests/reference/tests/corpus): `run-pass/adr0285-unwrapped-apart.cee` and
  `run-pass/adr0285-literal-apart.cee`, whose `drop` blocks print (the order is what a call's result taken apart,
  and the built literal, gave with 0.95.33, and what §14.5 says); `check-fail/adr0285-unwrapped-place.cee` (N0251 for
  a place) and `check-fail/adr0285-literal-kept.cee` (N0241 for a pair that is built and kept: ADR 0214 unchanged).
- The runs are recorded in ROADMAP §10.

### 7.1 Stage 2 as implemented (2026-11-30)

- **Parser** (src/syntax/parser.cee). `parseScrutinee` reads `match`'s `( e )` or a tuple of values; `tupleLiteral`
  makes it a `StructLiteral` named `<tupleN>`, its fields `item0` to `item5`, every such name of no width and not
  missing, which no other name is (`isTupleName`). A `( Pattern )` with commas is `tuplePattern`, a `Struct` pattern
  of the same name. `checkTupleArm` holds a match on a tuple to tuple patterns of as many values, or-patterns of them
  and `_`; `parseLetElse` holds `let (…) =` to a tuple of as many values; `tupleArity` to two to six. Each is N0100.
- **Checker.** `packageItem` (src/check/packages.cee) gives `<tupleN>` lib/core's `TupleN` (lib/core/tuples.cee,
  not public), and hides lib/core's `TupleN` from a program's names, so a program's own `Tuple2` is its own and
  lib/core's cannot be named. A missing case prints as a tuple (`isTupleType`, src/check/usefulness.cee). Nothing
  else in the checker knows tuples: the literal and the patterns are a struct's, and stage 1 never builds it.
- **Formatter.** A tuple's parentheses are its list's container (`isTupleName`, src/formatting/formatter.cee), with
  the trailing comma a broken list gets, which the parser takes.
- **Messages.** N0100 for a tuple kept, `let p = (1, 2);`, says what to write (book Listing 3-21,
  tools/habit_messages_check.py, a reviewed edit); the guide, the book (chapters 3 and 19, the glossary, appendices G
  and I), the agents' template and diagnostics.md say what a tuple is now.
- Tests: run-pass `adr0285-tuple-match.cee` (every form, a guard, moves and drop order, two views, six values);
  check-fail `adr0285-tuple-match.cee` (N0256 with `(Some(_), false)`, N0205, N0204 for `Tuple2`) and
  `adr0285-own-tuple2.cee`; parse-fail `adr0285-tuple-forms.cee` (each N0100 above).

### 7.2 Stage 3 as implemented (2026-11-30)

- **Parser.** `parseResultType` sets `tupleTypes` for a function's result and a function type's; `parseTypeCore`
  then makes `(A, B)` a `Generic` type named `<tupleN>` (`tupleType`), and nowhere else (no tuple inside a tuple,
  N0100 with what to write). `resultTuple` gives the same to the first argument of that result's `Result`; a
  generic argument with a comma elsewhere is said to be a tuple type (`groupHasComma`). `parseTupleOrExpr` sets
  `tupleValue` for a value returned, a function's body and an argument; `parsePrimary` takes it for its first operand
  alone. `let (…) =` now takes any value.
- **Checker.** Nothing new reads a tuple: the type is lib/core's TupleN, which `packageItem` gives for `<tupleN>`.
  A member of a tuple is N0230 (src/check/expr.cee); `==` on one is N0207 with a tuple's reason; a tuple pattern on
  a value that is no tuple, or one of another number, says so (src/check/patterns.cee). `appendTypeText` writes
  `Tuple2<A, B>` as `(A, B)` at any depth, unless the program declares its own `Tuple2` to `Tuple6`
  (`Checker.ownTupleNames`).
- **Formatter.** A tuple type's parentheses hold its list (`fmtWalkType`), not stripped as a parenthesised type's.
- Tests: run-pass `adr0285-tuple-results.cee` (results bare, optional and in `Result`, `?`, owned fields, a held
  tuple, generics, a function type, async); check-fail `adr0285-tuple-results.cee` (N0205, N0230, N0207, the
  pattern messages); parse-fail `adr0285-tuple-types.cee` (a tuple type as a parameter's, a field's, a `Vector`'s
  argument and inside a tuple). `parse-fail/adr0285-tuple-forms.cee` loses `let (a, b) = two();`, now the checker's
  (a reviewed edit). Probed by hand: a library returning tuples used from another package, `--split`, `ceesafec doc`.

## 8. Questions for the owner (answered 2026-11-30: accepted as recommended)

1. Tuples as syntax over what exists, in the three stages of §3, superseding ADR 0216? Recommended: yes.
2. No `.0`/`.1`: a tuple is taken apart by a pattern (§2)? Recommended: yes.
3. Tuple types only in results for now (§3.3, §4)? Recommended: yes.
4. Do tuples have `==` (§3.3)? Recommended: no in the first release of stage 3; a `match` compares parts.
5. Are `Tuple2` to `Tuple6` names a program may write (`Vector<Tuple2<A, B>>`, `.item0`)? Recommended: no; it would
   be ADR 0216 §3's `Pair` under another name, and question 3's limit undone.

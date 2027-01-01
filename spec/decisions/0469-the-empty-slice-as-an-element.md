# ADR 0469 — `[]` or `null` first in an array literal takes the other elements' type

- Status: **Accepted**, 2026-12-31 ("Build it", to "Should I build ADR 0469 as drafted?", with §6's four questions
  as recommended), and built: §8 says what the build adds to the draft. The owner asked for the recorded gaps to be
  fixed ("We need to fix bugs/gaps found in CeeSafe") and picked this one ("Empty list in a list").
- The case was left open by ADR 0466 (§2.3 and §6, question 2): "`[[], all]`, an array literal whose first element
  is `[]`, is N0259 for the same kind of reason (the first element gives the element type). It is left
  (recommended): nobody has reported it, and it is a rule of its own." No package's findings list reports it.
- §1's findings were made with ceesafec 0.95.140 built from main `eb09011b`, Linux x64.
- **Decision:** where an array literal has no expected element type, the first element that is written neither `[]`
  nor `null` gives the elements' type, and every other element is checked against it. Today the first element
  gives it, whatever it is.
- Scope:
  - `synthArrayLiteral` (`src/check/arrays.cee`): about fifteen lines, with the two helpers ADR 0466's rule already
    uses (`isEmptyList`, `isNullExpr`);
  - `spec/type-system.md` §16.2's first bullet; a line in ADR 0466's record of §2.3 and §6;
  - the corpus: one run-pass and one check-fail program, and one line moved out of ADR 0466's check-fail program
    (§7);
  - no new syntax, no new diagnostic, no change to a type, to the borrow checker or to the back end.

## 1. Context

### 1.1 The fault

```ceesafe
fn lengths(all: Slice<i32>) -> usize {
    let a = [all, []];      // checks: [Slice<i32>; 2]
    let b = [[], all];      // N0259
    return a[1].length + b[0].length;
}
```

```
error[N0259]: '[]' is an empty slice, and needs a 'Slice<T>' or 'SliceMut<T>' expected here; an array has 1 element or more
  |
  |     let b = [[], all];
  |              ^^
```

The two lists hold the same two values. Which of them is written first decides whether the list checks.

`null` behaves the same way:

```ceesafe
fn both(x: i32?) -> i32 {
    let a = [x, null];      // checks: [i32?; 2]
    let b = [null, x];      // N0260: the optional type of 'null' is unknown here
    return (a[1] ?? 1) + (b[0] ?? 1);
}
```

A typed `let` (`let b: [Slice<i32>; 2] = [[], all];`) and a list sliced where a slice of slices is expected
(`takes([[], all][..])`) check today, since the type comes from outside.

### 1.2 Why

`synthArrayLiteral` checks the first element with no expected type, takes its type as the elements' type, and
checks the others against it (§16.2: "the expected element type, or the first element's"). `[]` and `null` have no
type of their own, so in first place there is nothing to take.

ADR 0466 met the same thing in an `if` and a `match`, where the first branch gives the type, and let a `[]` branch
wait as a `null` branch did. This is the list's side of it.

## 2. Decision

### 2.1 The first element that has a type gives it

Where an array literal `[e1, …, en]` has no expected element type, the elements' type is that of the first element
written neither `[]` nor `null` (in parentheses or not). Every other element is checked against that type, the
ones before it too. So:

- `[[], all]` and `[[], ([]), all, []]` are arrays of `Slice<i32>`, as `[all, []]` is;
- `[null, x, null]` with an `x: i32?` is a `[i32?; 3]`;
- `[null, all]` with an `all: Slice<i32>?` is an array of `Slice<i32>?`;
- it holds at every depth: `[[[], all], [all, []]]` is a `[[Slice<i32>; 2]; 2]`;
- `SliceMut<T>`, a slice of a type parameter's elements and a slice of `String`s behave as `Slice<i32>` does.

Where the literal has an expected element type, nothing changes: every element is checked against it, as today.

### 2.2 What stays refused

- `[[], []]`, `[null, null]` and `[[], null]`: no element has a type. N0259 and N0260 as today, at the same places.
- `[[], 1]` and `[[], data]` for an array `data`: the other element is no slice, so the `[]` is N0259.
- `[[], x, y]` for an `x: Slice<i32>` and a `y: Slice<i64>`: N0205 at `y`, as `[x, y]` is.
- `[null, x]` for an `x: i32` that is not optional: N0260 at the `null` ("'null' is an absent optional, but 'i32'
  is expected here"), as `if (c) null else x` is. The fix is the same as there: `[null, Some(x)]`, which checks
  under this rule.
- `[if (c) [] else [], all]`: the `if` has no branch with a type (ADR 0466 §2.3). Only an element written `[]` or
  `null` itself waits.

### 2.3 Numbers do not wait

`[1, big]` for a `big: i64` stays N0205. §16.2 says a list's integers are `i32` unless a type is expected, "as
`let x = 1;` is an `i32`", and N0205's text there already tells the writer what to do. A number has a type of its
own, the default one. `[]` and `null` have none, and that is the line this rule draws. (An `if` lets a number wait
too, so the two rules differ there. That difference exists today and this ADR leaves it.)

### 2.4 Why nothing that checks today changes

The rule only acts where the first element is `[]` or `null` and no type is expected. Each such list is an error
today (N0259 or N0260). A list that checks today has a first element with a type, and that element still gives it.

Elements are still evaluated left to right. Only the order of checking changes, and the elements checked late are
`[]` and `null`, which contain nothing.

## 3. Checks before the build (on a scratch copy, 2026-12-31)

These were made before the decision. The rule was written into `synthArrayLiteral` on a scratch copy of main
`eb09011b` and a compiler built from it.

- That compiler checks its own sources with no error.
- Twelve shapes of §2.1 give the right numbers, built and under the interpreter (`3 30 30 9 3 330 2 3 0 6 759
  73`). 0.95.140 reports 16 errors on the same file.
- Each shape of §2.2 and §2.3 is refused as written there.
- The 690 checker programs of the corpus: 689 give what they give today. The one that differs is ADR 0466's own
  check-fail program, whose line 58 expects N0259 at `let x = [[], all];`. That line is this ADR's subject.
- Not run on the scratch copy: the run-pass corpus, the tools job, the packages and the self-build comparison.
  They come with the build, once, on the finished change.

## 4. Alternatives

1. **Leave it.** A typed `let` or a different order works today. Against: two orders of the same values giving
   different answers is a trap, and ADR 0466 already took the other side of it for branches.
2. **`[]` only, not `null`.** The pick named the empty list. Against: `null` is refused for the same reason in the
   same place, the code is one condition more, and ADR 0466's rule names the two together.
3. **Join all the elements' types**, so that a list's type no longer depends on any one element. Against: a far
   larger change to a stated rule, with new questions (numbers, a value and its optional) that nobody has asked.
4. **Let numbers wait too**, as an `if` does. Against: §16.2 gives a list's integers a type on purpose, and a
   change there can change what a later use of the list is told (§2.3).

## 5. Consequences

- A list of slices or of optionals may be written in any order.
- `spec/type-system.md` §16.2 says "the first element's" in two places. Both get the new wording.
- No package has to change. A package that wrote a typed `let`, or the `[]` second, keeps checking.
- ADR 0466's check-fail program loses its `element` function. The case moves to this ADR's run-pass program.

## 6. Questions, answered as recommended

Each question's recommended answer is the one taken.

1. **`null` first waits as `[]` does** (recommended; alternative 2 is the other answer).
2. **Numbers stay `i32`** (recommended; §2.3).
3. **`[if (c) [] else [], all]` stays N0259** (recommended): ADR 0466 left an `if` of only empty lists refused, and
   this follows it.
4. **N0259's and N0260's wording is kept** (recommended): where no element gives a type, "needs a `Slice<T>`
   expected here" and "give the variable a type `T?`" still say what to do.

## 7. Tests

- `tests/reference/tests/corpus/run-pass/adr0469-empty-slice-element.cee`: §2.1's shapes, one function each, with
  `[all, []]` and a typed `let` beside them. Eighteen expected lines, worked out by hand; built and interpreted.
- `tests/reference/tests/corpus/check-fail/adr0469-empty-slice-element.cee`: §2.2's and §2.3's shapes, one function
  each, with each diagnostic.
- `tests/reference/tests/corpus/check-fail/adr0466-empty-slice-branch.cee`: its `element` function goes.
- The full suite once, on the finished change (AGENTS.md).

## 8. As built

The change to the compiler is §2.1's, as it was on the scratch copy: in `synthArrayLiteral`, where no element type
is expected, the first element that is neither `isEmptyList` nor `isNullExpr` is checked first and gives the type,
and the elements are then checked in order against it. Where every element is `[]` or `null` the first one is
checked as before, which gives §2.2's first line. What the build adds to the draft:

1. **More shapes in the run-pass test** than §3's twelve: `[null, Some(x)]` for an `x: i32` (§2.2's fix for
   `[null, x]`), `[null, x, null]` and `[null, all]` called with `null` too, the generic function called with
   `String` elements, the `SliceMut` element written through and the array read afterwards, and a typed `let` of
   `[[], all]`, which checked before.
2. **`[if (c) [] else [], all]` and `[1, big]`** in the check-fail test: §2.2's last line and §2.3. The first is
   N0259 at each `[]` of the `if`, as that `if` is alone.
3. **§16.2's wording.** §5 said that both places that say "the first element's" get the new wording. The bullet's
   opening does. The later sentence, on `let a = [1, 2];`, is kept as it is, and the rule follows it with its
   examples, what stays refused and the line on numbers.
4. **ADR 0466's record**: a sentence at its §2.3 and at its §6, question 2, pointing here, and the comment at the
   top of its check-fail program.
5. **An element type that an array cannot have** (`checkElement`'s cases, as the unsized elements of `["a", "b"]`)
   is reported at the element that gave the type, which is no longer always the first.

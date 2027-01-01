# ADR 0466 — `[]` as a branch of an `if` or a `match` takes the other branches' type

- Status: **Accepted**, 2026-12-30 ("Build it", to "Should it build ADR 0466 as drafted?", with §6's four questions
  as recommended), and built: §8 says what the build adds to the draft. The owner asked for the recorded gaps to be
  fixed ("We need to fix bugs/gaps found in CeeSafe") and picked this one ("[] first in an if").
- The entry was in that work's own list of 2026-12-28, as "`[]` as the first arm of an if (spec says N0259)", held
  for the owner because it changes the specification. Which package's list it came from was not found.
- §1's findings were made with ceesafec built from main `4a359b8b` (0.95.138 with pull requests 142, 143 and 144),
  Linux x64.
- **Decision, two parts:**
  1. Where an `if` or a `match` expression has no expected type, a branch written `[]` waits, as a number literal and
     `null` already do, and is checked against the type the other branches give.
  2. A fault found on the way, with no change to the specification: `[]` for a `Slice<T>` whose `T` is a type
     parameter stopped the compiler with a panic. It compiles.
- Scope:
  - `checkBranch` (`src/check/patterns.cee`): one more condition in two places, and a four-line helper;
  - `emptySlice` (`src/check/arrays.cee`): one condition;
  - `checkExpr` (`src/check/expr.cee`): `([])` where a slice is expected (§8, point 5);
  - `spec/type-system.md` §15.3's **Type** bullet and §16.2's `[]` bullet; a line in ADR 0075's record of §2.9;
  - the corpus: one run-pass and one check-fail program (§7);
  - no new syntax, no new diagnostic, no change to a type, to the borrow checker or to the back end.

## 1. Context

### 1.1 The fault

```ceesafe
fn pick(c: bool, all: Slice<i32>) -> usize {
    let s = if (c) all else [];      // checks
    let t = if (c) [] else all;      // N0259
    return s.length + t.length;
}
```

```
error[N0259]: '[]' is an empty slice, and needs a 'Slice<T>' or 'SliceMut<T>' expected here; an array has 1 element or more
```

The same two branches, in the other order, check. On main the shapes below are N0259 too; each has `[]` before the
branch that has a type, and nothing outside that gives one:

| Shape | On main |
|---|---|
| `let s = if (c) [] else all;` | N0259 |
| `let s = match (n) { 0 => [], _ => all };` | N0259 |
| `let s = if (c) [] else if (d) [] else all;` | N0259, twice |
| `let s = if (c) { [] } else { all };` | N0259 |
| `takes(if (c) [] else all)`, `takes(s: Slice<i32>)` | N0259 |
| `gen(if (c) [] else all)`, `gen<T>(s: Slice<T>)` | N0259 |
| `(if (c) [] else all).length` | N0259 |

These check on main, because a type comes from outside or the `[]` comes second:

- `let s: Slice<i32> = if (c) [] else all;`, `=> if (c) [] else all` as a `Slice<i32>` result, `return match …`;
- `Bag { items: if (c) [] else all }`, `s = if (c) [] else all;` for a `var s`;
- `let s = if (c) all else [];`, `takes(if (c) all else [])`, `all ?? []`.

### 1.2 Why

§15.3 says how an `if` or `match` expression gets its type:

> With an expected type (§5), every expression branch is checked against it, and the whole has that type. Without
> one, the first expression branch that is neither flexible (§5) nor `null` is checked first, and its type is the
> type of the whole; the other branches are checked against it.

A number literal and `null` have no type of their own, so they wait for a branch that has one. `[]` has none either
(ADR 0075 §2.9: it is "the empty `Slice<T>` or `SliceMut<T>` the context expects"), but it is not on that list. As
the first branch it is checked first, with nothing expected, and that is N0259. The checker does what the
specification says: `checkBranch` puts off a branch when `isFlexible(c, value) || isNull`, and no other.

An argument is the surprising row. §16.2 lists "an argument" as a place where a slice is expected, and
`takes([])` checks. But a slice parameter is a reference, and `checkArgument` gives its type to the argument only
when the argument is written as an array literal (ADR 0226 §2.1); an `if` is checked with nothing expected, so that
an array in a branch can still be lent. So `takes(if (c) [] else all)` meets the rule above like the `let` does.

### 1.3 A second fault: `[]` of a type parameter's elements

```ceesafe
fn none<T>(c: bool, all: Slice<T>) -> Slice<T> {
    if (c) {
        return [];
    }
    return all;
}
```

```
ceesafe panic: index out of bounds at src/types/types.cee:1878:21
```

`ceesafec check` stopped there on main `4a359b8b`, with or without a call of `none`. So did `let s: Slice<T> = [];` and
`=> if (c) [] else all` in a generic function. The empty slice's address is its element's alignment (§2.9: "never
null and never read"), and `emptySlice` asks for the element's layout to get it. A generic function is checked once
with its type parameters opaque, and an opaque parameter has no layout; `layoutOf` panics on purpose for a type
without one. Each instance is checked again with the real type, where the layout exists.

No library source writes `[]` in a generic function (none found in `lib/`), which is why it went unseen. Part 1
makes it easier to reach: `let s = if (c) [] else all;` in a generic function goes the same way.

## 2. Decision

### 2.1 A `[]` branch waits

§15.3's **Type** bullet, without an expected type, reads:

> the first expression branch that is neither flexible (§5), `null` nor `[]` is checked first, and its type is the
> type of the whole; the other branches are checked against it.

`[]` here is the empty array literal, in parentheses or as a value block's value too. Checked against the type the
other branches gave, it is the empty slice when that type is a `Slice<T>` or a `SliceMut<T>`, and N0259 otherwise,
as everywhere.

§16.2's `[]` bullet gains the place: "(an initialiser, an argument, a return, or a branch of an
`if` or `match` expression whose other branches have that type, §15.3)".

### 2.2 `[]` in a generic function's own check

Where the element type holds a type parameter, the generic version's empty slice is given the address 1. That
version is checked and never compiled or run; each instance computes its own element's alignment as today.

### 2.3 What stays N0259

- `if (c) [] else []`, and a `[]` beside branches that only leave (`return`, `break`): no branch gives a type.
- `if (c) [] else 1`: the literals' default is `i32`, not a slice.
- `if (c) [] else null`, `if (c) null else []`: nothing says which slice, or which optional.
- `if (c) [] else a` for an array `a`, and `if (c) [] else [1, 2]`: the other branch is an array, and an array has
  one element or more. Write `borrow a[..]`.
- `if (c) [] else "abc"`: a `StringView` is not written `[]`; write `""`.
- `takes(if (c) [] else [])`: an argument's `if` is still checked with nothing expected (§1.2).
- `[[], all]`: an array literal's first element gives its element type (§6, question 2). Since ADR 0469 a `[]`
  element waits for the first element that has a type, and `[[], all]` checks.

### 2.4 Why nothing that checks today changes

A `[]` branch reached with no type known was N0259 in every case until now, so only programs that did not check are
affected. Where a type is known, from outside or from an earlier branch, the branch is checked as before.

## 3. Checks before the build (on a scratch copy, 2026-12-30)

The scratch copy was main `4a359b8b` with the two changes, about ten lines, built at `-O2`.

- Every shape of §1.1's table checks. A program with them (an `if`, a `match` with `[]` first and last, an `else if`
  chain, value blocks, an argument, a member access, a `SliceMut<i32>` written through, a generic function called
  with `u8`) prints the same twenty numbers built and interpreted, and they are the right lengths.
- §1.3's three functions check. A program that calls a generic function with `return []` and one with a typed
  `let` of `[]` prints 0, 2 and 2, built and interpreted.
- Every line of §2.3 is still refused, N0259 at the `[]` (and N0260 at the `null` when it comes first).
- The checker's corpus families: check-pass 55 of 55, check-fail 632 of 632.
- The scratch compiler checks its own sources clean, and so does stage 0 (0.95.117): the change uses nothing newer.
- Not run on the scratch copy: the rest of the corpus, the tools job's steps, the specification, guide and book
  checks, the package checks and the self-build comparison. They were run once on the finished change, and
  ROADMAP.md §10's row has them.

## 4. Alternatives

1. **Leave it, and document the order.** The workaround is one of: put `[]` second, or give the `let` a type. It
   costs nothing, but the two orders of the same branches differ for no reason a reader can see, and `null` and
   number literals already wait.
2. **Give an argument's `if` the parameter's type.** That would also accept `takes(if (c) [] else [])`. But a branch
   that is an array would then be checked against a slice type, where today it is lent as a whole after the `if`.
   It changes what checks today, for a shape nobody has reported.
3. **A typed empty slice, `Slice<i32>.empty()`.** A new library function, and it would not make the two orders
   agree.

## 5. Consequences

- The two orders of an `if`'s or a `match`'s branches agree for `[]`, as they do for `null` and for numbers.
- `[]` works in generic code, which it never did.
- The message for what stays refused is unchanged.
- The build needs the two changes, the specification text, ADR 0075 §2.9's line, the two tests, the roadmap row and
  the regenerated documents, and then the full suite once on the finished change.
- No package has to change. A package that wrote `[]` second, or a typed `let`, to get past this keeps checking.

## 6. Questions, answered as recommended

The recommendation was to build both parts as one change, and each question's recommended answer is the one taken.

1. **Both parts together** (recommended): part 1 makes part 2's panic easy to reach, and part 2 alone is four lines.
2. **`[[], all]`**, an array literal whose first element is `[]`, is N0259 for the same kind of reason (the first
   element gives the element type). It is left (recommended): nobody has reported it, and it is a rule of its own.
   ADR 0469 is that rule: the owner picked the case on 2026-12-31 ("Empty list in a list").
3. **`takes(if (c) [] else [])`** stays N0259 (recommended; alternative 2).
4. **N0259's wording** is kept for a branch (recommended): "needs a `Slice<T>` or `SliceMut<T>` expected here" is
   still true where no branch gives one.

## 7. Tests

- `tests/reference/tests/corpus/run-pass/adr0466-empty-slice-branch.cee`: `[]` as an `if`'s first branch, as a
  `match`'s first and last arm, in an `else if` chain, as a value block's value, in parentheses, beside a branch
  that returns, in an argument, before a member access, for a `SliceMut<i32>` that is then written through, and in
  a generic function; §1.3's three shapes in generic functions, called with `i32`, `u8` and `String`; and a typed
  `let` of `([])`. Thirty-two expected lines, worked out by hand; built and interpreted.
- `tests/reference/tests/corpus/check-fail/adr0466-empty-slice-branch.cee`: §2.3's lines, one function each, and a
  `match` whose every arm is `[]`.

## 8. As built

The two changes are §2's: `isEmptyList` and the condition in `checkBranch`'s two places (a value branch, and a value
block's value), and `isGeneric(element)` in `emptySlice`. Point 5 is the one other change to the compiler. What the
build adds to the draft:

1. **Three more shapes in the run-pass test**: `([])` as a branch, a `[]` branch beside one that returns and one
   that has the type, and `=> if (c) [] else all` as a generic function's whole body. The draft named the first two
   under §2.1 without a test and the third under §1.3.
2. **`typed<String>([])`** in the run-pass test: the element of an instance can be a type that owns memory, and the
   empty slice's address is that element's alignment there.
3. **A `match` whose arms are all `[]`** in the check-fail test, beside the `if`: N0259 at each arm.
4. **The note in ADR 0075** is on its record of what was built (point 2, on §2.9), not in §2.9 itself, whose text is
   the proposal that point replaced. That point also says why there is no `Slice<T>.empty()`, which is §4's
   alternative 3.
5. **A parenthesized `[]`.** §2.1 says that a branch written `([])` waits too. On main `([])` was the empty slice
   only as an argument: `let s: Slice<i32> = ([]);` was N0259, because `checkExpr` gave the expected slice type to
   `[]` itself and not through parentheses, so the branch waited and was then refused. `checkExpr` now takes `([])`
   as `[]` where a slice is expected, as it takes a parenthesized `if` or `match` ("the parentheses change
   nothing"). That also accepts `let s: Slice<i32> = ([]);` and `return ([]);`, which the draft did not say. Where
   no slice is expected, `([])` is N0259 as before.

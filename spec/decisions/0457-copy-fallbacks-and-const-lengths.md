# ADR 0457 — A value fallback for an optional borrow, and a generic array's length as a term

- Status: **Accepted**, 2026-12-28 ("Yes, I accept ADR 0457 with those answers."), with §6's recommended answers;
  built 2026-12-28 (§8). Proposed 2026-12-28; asked for by the owner: "continue", then "Go ahead and write ADR 0457".
- What §1 says of ceesafec was tried on `main` at 234218cd (0.95.132), macOS arm64. Nothing is built yet.
- **Recommended: build both** (§6).
- Scope: type-system.md §22 (`a ?? b`) and §16 (indexing a `[T; N]`); optimisations.md §2.2 and §2.4 (terms, and where
  facts come from); the NIR builder (`src/nir/nir_builder.cee`, `lengthOf` and the lowering of a const parameter);
  the checker's `??` (`src/check/`); the guide's errors page; ASSURANCE_ROADMAP.md's Phase 1 state.

## 1. Context

ADR 0439 §12 listed three gaps that `@neverPanics` met in json's parser. ADR 0441 closed two of them (a field's length,
and `range` on text). ASSURANCE_ROADMAP.md still calls all three open. The third is still there, and a fourth came up
on 2026-12-27 and 2026-12-28 (pull requests 117 and 118).

### 1.1 `get` lends, so a value is no fallback

`get` on a slice, a vector and a map gives an optional borrow, `(borrow T)?`, so that nothing is copied or moved out
(type-system.md §16.5). Text's `get` gives the byte, a `u8?`. So `s.get(i) ?? 0` works on text, and the same line on a
slice does not:

| `let y = v[..].get(0) ?? …` (`v: [u32; 2]`, `x: u32`) | Today |
|---|---|
| `0` | N0205: expected 'borrow u32', found 'i32' |
| `x` | N0205: expected 'borrow u32', found 'u32'; write 'borrow' before the value |
| `fallback()` (a `u32`) | N0205 |
| `borrow x` | accepted: `y` is a `borrow u32` |

What a program means by `?? 0` on a `u32` is plain, and N0205's hint, `borrow`, is no help with a literal. Pull request
117's test met it on a map's `get`, `grid.get(corner) ?? 0`, and was written as a `match` instead. The `match` meets
the same rule: `Some(r) => r, null => 0` is N0205 too, since `r` is a `borrow u32`.

### 1.2 A generic array's length is no term

In a function generic over `const N`, the loop that indexes a `[T; N]` up to `N` keeps its index check:

```ceesafe
@neverPanics
fn total<const N: usize>(a: borrow [u32; N]) -> u32 {
    var t: u32 = 0;
    for (k in 0..N) {
        t = t.wrappingAdd(a[k]); // N0374: the index is not shown to be in range
    }
    return t;
}
```

`@neverPanics` judges a generic function once, in its generic version (`src/nir/panic_check.cee`). There:

- `a[k]`'s length is a new temporary assigned 0 (`lengthOf`, `src/nir/nir_builder.cee:2462`): "a length that is no
  constant", since the generic version is analysed and never compiled.
- `N`, and `a.length` too, is a call of the const parameter's value (the HIR dump shows `(call N.N)`), and each call
  is a new temporary.

So the bounds analysis has three values that it cannot relate. In each instance, where `N` is a number, the same check
is removed (`--explain-bounds-checks` says so for `[u32; 2]`). Only the generic version fails, but that is the one
`@neverPanics` reads.

lib's code shows the cost. lib/std's `HashKey` and `OrderKey` for `[T; N]` (pull request 117) take both arrays as
slices, compare their lengths and index up to `a.length`, only to be accepted. lib/core's `DerivedEqual` for `[T; N]`
(ADR 0456) calls `DerivedEqualElements<T>.equal(this[..], other[..])` for the same reason.

## 2. Decision (proposed)

### 2.1 A value fallback for an optional borrow

In `a ?? b`, where `a` is a `(borrow T)?` or `(borrow mut T)?` and `T` is Copy, and `b` is **not of a reference
type**, `b` is checked against `T`, and the whole is a `T`. When `a` holds a borrow, the result is the value it
borrows, copied (`*r`); otherwise it is `b`.

- So `v[..].get(i) ?? 0`, `v.get(i) ?? x` and `map.get(k) ?? fallback()` are each a `T`.
- A `b` of a reference type keeps today's rule: `?? borrow x` is a `borrow T`, as before.
- A `b` that cannot complete (`?? { return; }`, `?? fail("…")`, type *never*) also keeps today's rule. The whole stays a
  `borrow T`, as before, so `let r = o ?? { return; }` does not change type.
- A `b` that is a block is checked as today, against `T` instead of `borrow T`, when its value is not a reference.
- A `T` that is not Copy keeps today's rule: nothing may be copied out of the borrow, and `b` is checked against
  `borrow T` (N0205 as today).

A program that is accepted today means the same: its `b` is a borrow, or cannot complete. The rule only accepts what
was N0205.

### 2.2 A generic array's length is the const parameter's value

In a generic version, the NIR builder gives each const parameter `N` one local per function, assigned once at entry. A
use of `N`, the length of a `[T; N]` for that `N` (`a.length`, and an index check's length), and `0..N`'s bound all read
that local. The local is never assigned again, so it is a tracked integer local (optimisations.md §2.3), and every
fact about it holds in the whole function. `for (k in 0..N) a[k]` then has the fact `k < N` at the index check, and the
check is shown dead, as it is in an instance.

- Its value at entry is unknown to the analysis: no fact is made about it other than those the code makes (`N ≥ 1`
  after `if (N == 0) { return; }`).
- A generic version is analysed and never compiled, so the local appears in no C. Instances are unchanged: their `N`
  is a constant, as today.
- The same holds for a `[T; N]` reached through a field (`this.cells[k]`) as ADR 0441's facts about fields allow, since
  the length comes from the type, not the place.

### 2.3 What stays

- `match` and `if` that join a `borrow T` branch and a `T` branch stay N0205 (§1.1's `match`). That is a rule for
  every join, not only for `??`: question 2.
- Two const parameters `N` and `M` stay unrelated unless the code relates them.

## 3. Checks

- `v[..].get(0) ?? 0`, `vec.get(9) ?? x` and `map.get(k) ?? fallback()` are each a `u32` with the right value, compiled
  and in the interpreter. `?? borrow x` is still a `borrow u32`, and `?? { return; }` still lends.
- `strings.get(0) ?? text` with `strings: Vector<String>` stays N0205 (a `String` is not Copy).
- §1.2's `total` is accepted with `@neverPanics`, and so is `for (k in 0..a.length) a[k]`. `a[k + 1]` in the same loop
  stays N0374.
- The generated C of every corpus program is unchanged, since the generic version is not compiled (emit-c).

## 4. Alternatives

1. **`get` on slices and vectors returns `T?` for a Copy `T`**, as text's does. It changes the type of every
   existing call, a borrow in one program and a value in another. The rule of §2.1 changes nothing that compiles.
2. **`?? *b`-style writing**: the program dereferences the left side, `(v.get(i)?.copy) ?? 0`. CeeSafe has no such
   operator on optionals, and it would be a new one to learn for one case.
3. **Judge `@neverPanics` on the instances only.** Each instance has its numbers, so its checks go. But a generic
   function's promise is made once, for all its instances, including those of packages not yet written (ADR 0439 §2).
   Its generic version is the one that can make that promise.

## 5. Consequences

- type-system.md §22's `a ?? b` paragraph gains §2.1. N0205 on `?? b` with a borrow payload of a non-Copy `T` says why:
  "the optional lends a 'String', which is not Copy: give a borrow (`?? borrow s`) or match it".
- optimisations.md §2.2 names a const parameter's value among the terms, and §2.4 says where it comes from.
- lib/std's `HashKey` and `OrderKey` for `[T; N]`, and lib/core's `DerivedEqual` for `[T; N]`, can index up to `N`
  directly. Whether to rewrite them is a separate choice (they are correct as they are).
- ASSURANCE_ROADMAP.md's Phase 1 says that ADR 0441 closed two of §12's gaps, and this ADR the third.

## 6. Recommendation and questions

Build both, §2.1 and §2.2.

1. **The scope of §2.1:** `??` alone (recommended), or also the payload of `o!`? `o!` on a `(borrow T)?` gives the
   `borrow T`, which is not wrong in the same way. A value is asked for only beside a fallback.
2. **`match` and `if` (§2.3):** leave them as they are (recommended), or a later ADR on joining a `borrow T` with a `T`
   of a Copy type in every branch construct?
3. **lib's `[T; N]` impls:** leave them as written (recommended), or rewrite them to index up to `N` once §2.2 is in?

## 7. Tests

- `run-pass`, output written by hand: §3's fallbacks on a slice, a vector, a `HashMap` and an `OrderedMap`, a fallback
  that is a call (run only when the optional is `null`) and one that is a block; with `--check-leaks` and in the
  interpreter.
- `check-fail`: a non-Copy payload with a value fallback (N0205, the new message), `?? borrow x` used as a `u32`
  (N0205, unchanged), `a[k + 1]` in §1.2's loop (N0374).
- `check-pass` (or `run-pass`): §1.2's `total` with `@neverPanics`, and the same over a field `this.cells: [u8; N]` in
  a generic struct.
- `bounds-checks`: the generic version's `a[k]` in `0..N` reported as removed by `--explain-bounds-checks`, the
  instance's as today.

## 8. As built

Built 2026-12-28 on `main` at 234218cd, with §6's answers: `??` only; `match` and `if` unchanged; lib's `[T; N]`
impls left as written.

- **§2.1** is `copiesOut` and two branches of `coalesce` (`src/check/options.cee`): a fallback that is not written
  `borrow …` is checked against `T`, and when it is a value the present side is `*t!`. A block's final value is looked
  at the same way. A non-Copy payload with a value of its type gives the new N0205 message.
- **§2.2** is `constValueOf` and `assignConstValues` (`src/nir/nir_builder.cee`): `lengthOf` of a `[T; N]` and a call
  of `N`'s accessor in a generic version (`functionIsGeneric`) both read one local, which a prologue at the start of the
  entry block assigns from the accessor. An instance's body reads `N` through its environment, as the number it is, and
  is unchanged. The local is not one of a statement's temporaries, so it lives through the function.
- Two points of §3 and §7 changed in the building:
  - `let b: u32 = v.get(0) ?? borrow x;` was never N0205: a typed `let` already reads through the borrow, before this
    ADR too. It is no test.
  - `--explain-bounds-checks` reports compiled instances only, whose checks were already removed. The generic
    version's checks show only in what `@neverPanics` accepts, so the tests are run-pass and check-fail, with no
    bounds-checks snapshot.
- Tests (output written by hand): run-pass `adr0457-copy-fallbacks` and `adr0457-generic-lengths`, check-fail
  `adr0457-fallbacks` (N0205) and `adr0457-generic-length-past` (N0374). The two run-pass programs fail with 0.95.132.


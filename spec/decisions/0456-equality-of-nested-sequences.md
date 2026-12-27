# ADR 0456 — `==` on arrays, slices and vectors whose elements are themselves compared

- Status: **Accepted**, 2026-12-28 ("I accept ADR 0456."), with §7's recommended answers; built 2026-12-28 (§9).
  Proposed 2026-12-27. Asked for by the owner: "How can we resolve the gap you hit by fixing the compiler?", then "Go
  ahead" to writing this ADR.
- What §1 and §5 say of ceesafec was tried on `main` at fbf955e2 (0.95.131 and pull request 116), with a try-out on
  top of it. The try-out changed 3 lines of the checker and added the lib/core impls of §2.2, and is not for merging;
  §5 says what it covered.
- **Recommended: build it** (§7).
- Scope: type-system.md §16.2 and §28.7; ADR 0072 §2.3 and ADR 0087 §2.3 widened; the checker's equality
  (`src/check/equality.cee`) and derives (`src/check/derives.cee`); lib/core's `equality.cee`; the book's appendix D;
  the contract suite's library step.

## 1. Context

`a == b` on two arrays, two slices or two vectors compares their elements in order (ADR 0072 §2.3, type-system.md
§16.2). It does so for elements of two kinds:

- **Elements compared by their bytes**: integers, `bool` and fieldless enums. An array of them is one `cee_mem_eq`
  over its size; a slice or a vector, one `cee_slice_eq` over its length and its element's size.
- **Elements whose type derives `Equal`** (ADR 0087 §2.3): a struct or an enum with `@derive(Equal)`. The checker calls
  lib/core's `DerivedEqualElements<T>.equal(a, b)`, which compares the lengths, then calls each element's
  `derivedEqual`.

Every other element type is N0207, "'==' compares slices and arrays of integers, bools and fieldless enums, not of
…". That includes element types that have `==` of their own, so these are refused:

| Refused today | Its elements have `==` as |
|---|---|
| `[[i32; 2]; 2]`, `[[Mode; 2]; 4]` (`Mode` fieldless) | arrays of bytes compared |
| `Vector<Vector<u8>>`, `Vector<[u8; 16]>` | a vector, an array |
| `[String; 2]`, `Vector<String>` | the same text |
| `[u8?; 4]`, `Vector<u32?>` | two `null`s, or two equal values |

A struct with a field of one of these types cannot `@derive(Equal)` either: the derive compares each field with `==`,
and the error names the field (N0207). Without `Equal` it cannot derive `HashKey` or `OrderKey`, so the struct is no
map key. This came up while adding lib/std's `HashKey` and `OrderKey` for arrays (pull request 117): a struct with a
`[[i32; 2]; 2]` field gets both keys from lib/std, but cannot derive `Equal`, which they need.

The workaround is a hand-written loop, as `guide/for-agents.md`'s "Arrays of structs are not compared with `==`"
writes for a struct without a derive. A
hand-written `impl DerivedEqual` is refused, N0290: only `@derive(Equal)` writes one, so that `==` has one meaning
(language-spec.md §6, no operator overloading).

## 2. Decision (proposed)

### 2.1 Elements compared by their bytes, at any depth

**An array whose elements are compared by their bytes is itself compared by its bytes.** The rule of §16.2 becomes
recursive: an integer, a `bool`, a fieldless enum, or an array of such an element type. An array has no padding
between its elements, and each element's bytes are its value, so one `cee_mem_eq` over the outer array is the same
comparison as a loop.

That covers `[[i32; 2]; 2]`, `[[Mode; 2]; 4]`, `Vector<[u8; 16]>` and `Slice<[u32; 4]>`. The C is the same
`cee_mem_eq` or `cee_slice_eq` as for one level, with the inner array's size as the element's, so nothing slows.

### 2.2 Elements with an equality of their own, from lib/core

For other elements, the checker looks for an impl of `DerivedEqual<T>` for **any** element type, not only for a
struct or an enum. If there is one, it calls `DerivedEqualElements<T>.equal`, as it does for a derived struct today.
lib/core gives these types one, written with ADR 0449's generic impls for built-in types:

| Impl in lib/core | Its `derivedEqual` |
|---|---|
| each integer type and `bool` | `this == other` |
| `String` | `this.view() == other.view()`: the same bytes |
| `impl<T: DerivedEqual<T>, const N: usize> … for [T; N]` | the same elements in order |
| `impl<T: DerivedEqual<T>> … for Vector<T>` | `DerivedEqualElements<T>.equal(this.view(), other.view())` |
| `impl<T: DerivedEqual<T>> … for T?` | both `null`, or both a value and the values equal |

Each is `@neverPanics`, and each gives the meaning `==` already has for that type: integer `==`, a string's bytes, a
vector's elements, an optional's `null` or value. So `==` still has one meaning, and §2.4's rule stays true of every
program.

The checker builds the impl for a built-in type when the comparison first asks for it (`attachBuiltIn`, ADR 0449
§8), before it reads the impls. So `Vector<Vector<u8>>` finds `Vector<u8>`'s impl, which finds `u8`'s.

### 2.3 Fieldless enums

A fieldless enum without a derive is compared by its bytes (§2.1), so an array of it, at any depth, needs nothing
more. It has no `DerivedEqual` impl, though, so a vector of vectors of it (`Vector<Vector<Mode>>`) is still N0207.

**Proposed:** the compiler gives each fieldless enum without `@derive(Equal)` the impl that `@derive(Equal)` would
write: the same variant. It writes nothing new; `Mode.Read == Mode.Read` already means that. See question 1.

### 2.4 Who may implement `DerivedEqual`

`DerivedEqual` is implemented by `@derive(Equal)` and by lib/core's own files. Anywhere else, an `impl` of it stays
N0290, with the same message. lib/core is part of the compiler (Decision 0008), and its impls are reviewed with it:
they are the built-in types' `==` written once.

### 2.5 What stays refused

- **Floats**, and arrays, vectors and optionals of them: `NaN != NaN`, so equal elements in order are not "equal".
  No impl in lib/core, so N0207 as today.
- `StringView` and `Slice<T>` as elements (`[StringView; 2]`), `Box<T>`, `Cell<T>` and the maps as elements: no
  impl in this ADR. They can be added later in lib/core without a language change (§6).
- Two arrays of different lengths, as today (N0207).

### 2.6 The derive

`@derive(Equal)` compares each field with `==`. So a field of every type §2.1 and §2.2 admit derives, and with it
`HashKey` and `OrderKey`, where lib/std has them (pull request 117 for arrays). The derive's own check
(`hasPlainEquality`, `src/check/derives.cee`) follows §2.1 and §2.2 too, so that a field is refused only where `==`
is.

## 3. Checks

- `[[1, 2], [3, 4]] == [[1, 2], [3, 4]]` is `true`, and `!=` with one element changed is `true`. The C is one
  `cee_mem_eq`, as for `[i32; 4]`.
- `Vector<Vector<u8>>`, `[String; 2]` and `[u8?; 2]` with equal contents compare `true`, and with one element
  changed `false`, in the interpreter and compiled.
- A struct with a `[[i32; 2]; 2]` field derives `Equal`, `HashKey` and `OrderKey`, and is a `HashMap` key.
- `[[f64; 2]; 2] == …` is N0207, as `[f64; 2] == …` is. `impl DerivedEqual<P> for P` in a program is N0290.

## 4. Alternatives

1. **The compiler writes the loop.** For each element type, the checker could write the comparison as code of its
   own (a generated function, as a derive's), with no lib/core impls. It is more compiler code for the same result.
   And the generic impls of §2.2 already exist as a mechanism (ADR 0449): they are written once, in CeeSafe, and
   checked as ordinary code.
2. **A public `Equal` interface that a program implements.** That is operator overloading, which language-spec.md §6
   rules out: `==` could then mean anything.
3. **Leave it, and document the loop.** The derive is what makes this matter: a field of these types means no
   `Equal`, so no keys and no `==` on the struct, and the loop must be written for the whole struct, not only for
   the field.

## 5. What the try-out showed

Tried on 2026-12-27 on fbf955e2 with macOS arm64. The try-out:
- gave `expandDerives` the file paths and refused a hand-written `DerivedEqual` impl only outside `lib/core/`;
- removed the struct-or-enum condition before `derivedEqualMethod` in `checkEquality`;
- called `attachBuiltIn` at the start of `derivedEqualMethod`;
- added §2.2's impls to lib/core, except the fieldless enums' (§2.3);
- was built on top of pull request 117's lib/std.

With it:
- `[[1, 2], [3, 4]] == …`, `!=` with one element changed, `Vector<Vector<u8>>`, `[String; 2]` and `[u8?; 2]`, and a
  struct with a `[[i32; 2]; 2]` field derived and used as a `HashMap` key all gave the right answer, in the
  interpreter and compiled.
- A program's `impl DerivedEqual<P> for P` was still N0290, and `[[f64; 2]; 2] == …` still N0207.
- 70 corpus programs that compare or derive (run-pass and check-fail, filtered on `derive`, `equal`, `slice` and
  `array`) passed.
- `[[Mode; 2]; 2] == …` was N0207: §2.1 is not in the try-out, and §2.3 neither.
- Two things the try-out found:
  - The optional's impl must name its parameter `borrow (T?)`, not `borrow T?` (N0267).
  - The array impl's `k in 0..N` index is not shown in range under `@neverPanics` (N0374). It must take both arrays
    as slices, compare the lengths, and index with `k in 0..a.length`, as `DerivedEqualElements` does. Pull request
    117's array keys had the same fault, fixed there in ce5503d4.

  The contract suite missed the second one: its "library" step checks lib/ with `--library-diagnostics` on an empty
  program, and a generic impl for a built-in type is made only when something uses it (§6).

## 6. Consequences

- type-system.md §16.2's equality paragraph and §28.7's `Equal` rules gain §2.1 to §2.4. N0207's message for a
  sequence names what an element must be: "compared by its bytes, or an element with `==` (§16.2)".
  `guide/for-agents.md`'s "Arrays of structs" keeps its example, a struct without a derive, which stays refused; its
  first sentence names the new rule and adds that `@derive(Equal)` on the struct is the other way.
- The book's appendix D says yes for `Equal` on a field of each type in §2.1 and §2.2.
- lib/core gains about 15 small impls; the trust count does not change (no `unsafe`).
- **The contract suite's library step** also checks a program that uses every generic impl of lib/ once, with
  `--library-diagnostics`: lib/core's of §2.2, and lib/std's `HashKey` and `OrderKey` for arrays. A generic impl's
  body is then checked for its instances, which the empty program never makes.
- Generated C: unchanged for every program that compiles today. §2.1 keeps the byte comparison, and §2.2 adds a call
  only where N0207 refused the comparison before.
- Later, without a language change: impls in lib/core for `StringView`, `Slice<T>`, `Box<T>` or `Result<T, E>`
  elements, each one only as the meaning `==` already has.

## 7. Recommendation and questions

Build it, with §2.1, §2.2, §2.4 and §2.6, the derive's check and the library step of §6.

1. **Fieldless enums (§2.3):** give every fieldless enum without a derive the impl, so that it works at any depth
   (recommended), or leave `Vector<Vector<Mode>>` refused and say so?
2. **Which built-in element types (§2.2):** the integers, `bool`, `String`, arrays, vectors and optionals
   (recommended), or also `StringView` and `Result<T, E>` now?
3. **`DerivedEqual` in lib/core only (§2.4):** keep the interface's name, as here (recommended), or rename it now that
   it is no longer only derived (`Equality`), with every derive and the API page changed with it?

## 8. Tests

- `run-pass`, output written by hand: nested arrays of integers, of `bool`s and of a fieldless enum; `Vector<Vector<u8>>`;
  `[String; 2]`; `[u8?; 3]`, `null`s among them; a struct with a nested-array field that derives all three and is a
  `HashMap` key and an `OrderedMap` key; `!=` throughout; and each with `--check-leaks` and in the interpreter.
- `check-fail`: `[[f64; 2]; 2]`, `Vector<f64?>`, a `StringView` element (N0207); `impl DerivedEqual` in a program
  (N0290, unchanged); a derive with a float array field (N0207 naming the field).
- `emit-c`: one snapshot showing `[[u32; 2]; 2] == …` as one `cee_mem_eq`.
- The contract suite's library step of §6.

## 9. As built

Built 2026-12-28 on `main` at fc31459b (pull request 117), with §7's recommended answers: every fieldless enum
without a derive gets the impl; the integers, `bool`, `String`, arrays, vectors and optionals; `DerivedEqual` keeps
its name.

- **§2.1**: `isEqualityElement` (`src/check/equality.cee`) is recursive through arrays, so `hasPlainEquality` and the
  derive follow it.
- **§2.2**: `checkEquality` asks `derivedEqualMethod` for any element type it does not compare by bytes;
  `derivedEqualMethod` (`src/check/derives.cee`) first gives a built-in type its generic impls (`attachBuiltIn`). The
  impls are at the end of `lib/core/equality.cee`. The array impl calls `DerivedEqualElements<T>.equal(this[..],
  other[..])`, whose index is shown in range (§5).
- **§2.3**: `expandItem` writes `@derive(Equal)`'s impl for each enum without type or region parameters whose variants
  have no payloads and no repeated name (an enum with a repeated variant is already N0228, and its impl would be wrong
  again). `==` on the enum itself still compares the variant directly (`derivedEquality` returns early), so its C is
  as before. So that no program changes that does not compare sequences of an enum, a pass after the bodies,
  `dropUnusedEnumEqualities`, takes each such function that nothing calls, names or puts in a `dyn` table out of the
  program (`registered` false): it is not printed, lowered or compiled. Its new `HirFunction.implicitEquality` keeps
  it out of the HIR dump's closure numbers too. Every emit-c snapshot and HIR dump in the corpus is unchanged (emit-c
  47 of 47, check-pass 55 of 55 on 2026-12-28).
- The implicit impl never reports anything: its tokens are at an empty span after the enum's name
  (`Frontend.implicitEqualities`), and what checking it reported there is removed after the bodies. An enum the
  program got wrong has only its own errors: `enum AllocError { Other }` is N0201 alone, not also N0267 for its
  impl (`check-fail/results.cee`, found by CI).
- lib/core's bounded impl for `Vector<T>` gave a vector a second bounded generic impl in every program. ADR 0449's
  `attachBuiltIn` remembered no answer, so `Vector<Vector<…>>` nested 64 deep, with a bound that fails at each level,
  redid each level below for each bound: twice per level (`check-fail/adr0449-impls-for-built-in-types.cee` did not
  finish). It now remembers each built-in type whose impls are all made, once the impls are declared and when no step
  of it was cut short (a cycle, a depth past 64, a bound put off, members that wait), so that test takes 0.12 s.
- **§2.4**: `expandDerives` takes the file paths, and `refuseHandWrittenEquality` is not called for `lib/core/` files.
- N0207's message for a sequence is now "'==' compares slices, arrays and vectors of elements compared by their bytes
  or with '==' of their own, not of …".

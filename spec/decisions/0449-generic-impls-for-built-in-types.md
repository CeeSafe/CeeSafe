# ADR 0449 — Generic impls for the built-in types

- Status: **Accepted**, 2026-12-25, by the owner: "Go ahead", to the proposal and its question 2 as recommended. Built
  (§8).
- What §1 and §4 say of ceesafec was tried with the compiler of `fix/nolinks-walk` at ee16e7be (`main` with ADR 0448)
  and with a try-out on top of it (3 files, 45 lines added, 5 removed; not for merging). §4 says what it does not cover.
- **Recommended: build it** (§7).
- Scope: type-system.md §21.1; the checker's impl declarations and method lookup; the guide's page on generics. It
  lifts the limit that ADR 0054 set to a program's own structs and enums. After it, json can shorten its derive
  proposal.

## 1. Context

A generic impl is for a generic struct or enum (ADR 0054). A built-in type is refused:

```ceesafe
interface ToJson { fn toJson(borrow this, w: borrow mut JsonWriter) -> Result<void, JsonWriteError>; }

impl ToJson for Vector<i32> { … }               // allowed
impl<T: ToJson> ToJson for Vector<T> { … }      // N0267: a generic impl is for a generic struct or enum
impl<T: ToJson> ToJson for T? { … }             // N0267
```

`HashMap<K, V>` is a struct of lib/std and has generic impls today; `Vector<T>` beside it has not, and nothing in the
language explains the difference to a reader. Who meets it:

- **json.** `Decode.vectorField`, `optionalField`, `mapField` and their writing counterparts exist "because CeeSafe has
  no generic impl for `Vector<T>` or `T?`" (its DERIVE-PROPOSAL.md: "if that is lifted, every field becomes
  `field<T>`"). A `Vector<Vector<u32>>` or a `Vector<T?>` has no helper and is written by hand.
- **The Laravel port**: `impl Recipients for Vector<Address>` and `impl Recipients for Vector<String>` are one impl
  written twice, and `impl IntoCondition for Condition?` covers one optional.

### 1.1 Faults of today's impls for one instance

`impl Show for Vector<i32>`, `i32?`, `Result<i32, bool>` and a slice work, called directly, through a bound and through
`dyn`. These do not, without a word at the impl:

- `impl Show for [i32; 3]`: `a.show()` is N0200 ("'Slice<i32>' has no method 'show'"), and a generic function called
  with the array is N0222 for the same reason. A `dyn Show` of it works. A generic function called
  with a `StableVector<i32>` or a `SlotMap<i32>` that has an impl is N0222 too.
- `impl Show for Box<Q>`: where `Q` implements `Show` too, every call, `call(b)` with `T: Show`, `Show.show(b)` and
  `dyn`, runs **`Q`'s method**; where `Q` does not, `b.show()` is N0200. A box stands for its contents (§18.2), so the
  impl's method is never what is called.

## 2. Decision (proposed)

### 2.1 The targets

`impl<T: B> I for …` may name, besides a generic struct or enum: **`Vector<T>`, `T?`, `Result<T, E>`, `[T; N]`** (with
`const N: usize`), **`Slice<T>`** (shared, `this` by value, as ADR 0253 has it for one element type), `StableVector<T>`
and `SlotMap<T>`. Its rules are those of ADR 0054, with the built-in type's constructor in the place of the struct:

- **Every parameter is in the target** or in the interface's arguments (ADR 0165).
- **Bounds** choose the instances: with `T: Show`, `Vector<bool>` does not implement `Show` where `bool` does not
  (N0268 at the call).
- **Overlap** (N0267): beside `impl<T: Show> Show for Vector<T>`, no other impl of `Show` for a vector, so not for
  `Vector<u8>` either. `T?`, `Result`, `Vector` and each of the others are apart.
- **The orphan rule** is unchanged: the built-in types are the libraries', so a program writes these impls for its own
  interfaces only.
- **Static functions** too: `impl<T: FromJson> FromJson for Vector<T>` makes `Vector<Vector<u32>>.fromJson` one.

### 2.2 What stays refused

- **`impl<T> I for T`**, for every type: it would overlap each other impl of `I`.
- References, `SliceMut<T>`, function and closure types, `dyn`, as today.

### 2.3 Boxes

`Box<T>` is a target only of an interface **whose functions have no receiver**, `impl<T: FromJson> FromJson for Box<T>`:
that is called by its type, and works today for one instance. An impl for a box with a method is refused, N0267:
"'Box<Q>' stands for its contents in a call, so this method would never be called; implement 'Show' for 'Q'". A box of
a `T: Show` needs none: it is passed where a `Show` is asked for already.

This refuses `impl Show for Box<Q>`, which compiles today and does nothing. None of the packages searched has one.

### 2.4 Arrays, stable vectors and slot maps

An array's own impl methods are found in a direct call and in an instance of generic code, unless a direct call names
one of the slice's built-in methods, as for a vector (ADR 0052 §3.3).
A stable vector's and a slot map's
impl methods are looked for at all. That repairs
§1.1's first fault for one instance as well.

## 3. What was considered

- **B. Leave it.** The helpers in json stay, and each library with an interface of this kind writes its own.
- **C. Only `Vector<T>` and `T?`**, the two json names. The rule would be longer than §2.1's, not shorter, and the
  same code answers for the others.
- **D. With specialisation** (`Vector<u8>` as base64 beside the generic impl). A language change of its own, which ADR
  0165 left for generic impls as a whole. A program gives the exception to a struct that holds the vector.

## 4. What the try-out showed

A generic impl is looked up by its target's declaration; the try-out gives the built-in types a key of their own, and
makes the impl for an instance when it is first asked about, since a built-in type has no moment of declaration.

| Tried | Result |
|---|---|
| `Vector<T>` through a bound, nested, from a generic function, `dyn`; a struct whose field is a vector of itself | right |
| `T?`, `Result<T, E>`, `[T; N]` by `dyn`, `Slice<T>` through a bound | right |
| `Vector<T>`, `T?`, `Box<T>` with a static function, `Vector<Vector<i32>>` made by its type | right |
| Eight of these built through C | the same output |
| `Vector<bool>` where `bool` has no impl | N0268 at the call |
| `check` of the Laravel port and the editor | no error, the same instructions within 0.3 % |

**Not covered by the try-out, and part of the work:**

- a direct call, `v.show()`, is found only if something asked for the impl before: the member lookup must ask too;
- `impl Show for Vector<u8>` beside the generic impl is accepted: the overlap check still looks by declaration;
- `StableVector<T>` and `SlotMap<T>`, which it leaves out;
- the lookups of §2.4, the refusal for boxes (§2.3), and that the impls made, and so the C, are in the same order whatever is
  asked first.

## 5. Consequences

- json can give `ToJson` and `FromJson` to vectors, optionals and arrays, and its derive proposal loses a table. That is
  a change to json, asked for on its own.
- An interface's generic impl for `Vector<T>` closes it to a special `Vector<u8>`. A library chooses once, and going
  back breaks its users. The guide says so.

## 6. Tests

- Corpus: run-pass for each target, through every way of calling, with `--check-leaks`; check-fail for overlap, the
  orphan rule, a bound not met, a box with a method, `impl<T> I for T`.
- `tools/instances_fuzz.py` gains built-in targets, nested up to three deep, with its oracle in Python.
- `check` of the packages: the same errors as before. The fixed point.

## 7. Recommendation and questions

Build it: a limit with one real user and an obvious workaround cost, a small change, and it repairs impls that are
accepted today and cannot be called.

1. Is this ADR accepted as recommended?
2. An impl for a box with a method: refused (recommended), or left as it is, never called?

## 8. As built (2026-12-25)

§2 as written; §2.4 was made precise while building: a built-in method's name stays the built-in one in a direct call, as
ADR 0052 §3.3 has it for vectors. What building it added:

- **When the impl is made.** At the first bound, `dyn` or call that asks. An answer "no" is not kept, since an impl or the
  element's own may be read later, so an impl written after its first use is found.
- **`String` and `StringView`** are built as a vector and a slice of bytes in the compiler and are not targets of
  `Vector<T>` and `Slice<T>`: an interface may have an impl for `String` beside the generic one.
- **Nesting without end** (an impl for `Vector<T>` that calls itself on a `Vector<Vector<T>>`) is N0266 at the call, at
  the same depth of 64 as for generic functions.
- **A parameter that the interface chooses** (ADR 0165) works with these targets too: `impl<T, E> On<E> for Vector<T>`.
- `tools/built_in_impls_fuzz.py`, a contract step, writes impls for random built-in types and calls them on random values
  nested up to three deep. It is a program of its own beside `tools/instances_fuzz.py`, whose programs vary the
  interface's arguments instead.
  One longer run: 300 programs, 8211 calls and 7887 refusals, seed 1449, no
  difference from its oracle.
- Not done: `v.size()` on a vector whose elements do not qualify says that the vector has no such method (N0200), and does
  not name the bound, as for a generic struct's instance.

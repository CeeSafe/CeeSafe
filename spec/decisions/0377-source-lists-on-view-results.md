# ADR 0377 — A source list on a view result: `-> borrow(a, b) StringView`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "A function with two or more reference parameters can't return a
  `StringView` of one of them without a borrow list, and `borrow(x) StringView` is a reference to a reference").
- Scope: type-system.md §13.5 (returning references) and §25.6 (flows: a source list's names), grammar.md §2 (no
  change to the syntax: a form that parses today and is refused gets a meaning); the checker's signature reading
  (`src/check/references.cee`: N0245, N0246), N0245's message; the guide's references page; the corpus.

## 1. Context

1. **The gap.** Small text helpers take a structure and a key and return a view into the structure: "the `file` of
   this chunk of this manifest". With two scoped parameters the result's source must be written (§13.5, §25.6), and
   the message says how:

   ```text
   fn pick(a: StringView, b: StringView, first: bool) -> StringView
   error[N0245]: this function has several reference parameters: name the ones the result is borrowed from,
                 e.g. 'borrow(a, b) T'
   ```

   Doing what it says is refused, because a view is already a reference:

   ```text
   fn pick(a: StringView, b: StringView, first: bool) -> borrow(a, b) StringView
   error[N0246]: references to references are not supported
   ```

   (both with 0.95.102, 2026-12-17).
2. **What works today** is a region parameter: `fn pick<region r>(a: StringView<r>, b: StringView<r>, first: bool) ->
   StringView<r>`, and `fn file<region r>(manifest: borrow(r) Vector<String>, key: StringView) -> StringView<r>`. Both
   check. The port did not find them: nothing on the way there mentions regions, and the guide teaches source lists
   first. Its helpers take one reference and return an index or a copy.
3. **`borrow V` of a view type `V` is never valid**: as a parameter, a local or a result it is N0246. So a source list
   in front of a view type has no meaning to break.

## 2. Decision

### 2.1 The rule

A source list written before a **view type** names the view's sources: `borrow(p, …) V`, where `V` is `StringView`,
`Slice<T>`, `SliceMut<T>`, `ByteStringView`, `OsStringView` or `CStr` written without a region, is not a reference
to a view; it is a `V` borrowed from the parameters `p, …`. It means exactly the signature with one fresh region
parameter `r`, written on each named parameter's own region and on the result:

```ceesafe
fn pick(a: StringView, b: StringView, first: bool) -> borrow(a, b) StringView => if (first) a else b;
// is
fn pick<region r>(a: StringView<r>, b: StringView<r>, first: bool) -> StringView<r> => if (first) a else b;

fn file(manifest: borrow Manifest, key: StringView) -> borrow(manifest) StringView => …;
// is
fn file<region r>(manifest: borrow(r) Manifest, key: StringView) -> StringView<r> => …;
```

- A named parameter's **own region** is that of the reference or view it is: its elided region, as in §25.6. So the
  result is tied to the loan of `manifest`, not a deep result of it (§25.6's deep results still need a written
  region, as today).
- A `SliceMut<T>` result needs its sources to be `borrow mut` or `SliceMut` parameters (N0245 otherwise, as for a
  `borrow mut` result today).
- The receiver may be named, `borrow(this)`, as in §13.5.
- The list is the result's only: a view nested in another type (`Result<StringView, E>`, `StringView?`) still takes a
  region parameter, as N0245's message for it already says (ADR 0228 §2.2). `borrow(a) (StringView?)` keeps its
  meaning, a reference to an optional view.

### 2.2 Messages

- N0245 on a view result names this form, with the function's own parameters: "name the ones the result is borrowed
  from: '-> borrow(a, b) StringView'". Its sure fix writes the list when every scoped parameter may be the source.
- N0246 on `borrow(…)` before a view type no longer occurs. `borrow V` without a list, as a parameter or a local,
  stays N0246.
- Hover, `ceesafec doc` and messages print the signature as written: `-> borrow(a, b) StringView`.

## 3. Alternatives considered

- **Only a better message** pointing at region parameters. It fixes the dead end, and leaves the most common case of
  §13.5 needing a concept (regions) that one-reference functions never meet. The two can be done together: §2.2 is
  the message.
- **Parameter names as region arguments**: `-> StringView<a>`, `-> Result<StringView<a>, E>`. More general (it reaches
  views inside other types), but it gives region-argument position a second kind of name, beside declared regions,
  and the two would need a rule for a parameter and a region of one name. Left as §6 question 3.
- **Elision by element type**: the result borrows from the one scoped parameter whose type could hold it. Ambiguous
  as soon as two parameters are views, which is the case in question.

## 4. Consequences

- **Safety.** None changes: the form is sugar for a region parameter the borrow checker already handles; every rule
  of §25.6 and §25.7 applies to the signature it stands for.
- **Compatibility.** Only programs that are N0246 today change meaning; none that compiles does.
- **C backend, interpreter, determinism.** Unchanged: regions are erased (§25.5).
- **Function types.** A function with a source list is a value as one with a region parameter is: not one (§36.1,
  N0298), as before.

## 5. Testing

- run-pass: `pick` over two views; `file` over a `borrow Manifest` and a key; a method `borrow(this, key)`;
  `borrow(a) Slice<u8>` and `borrow(a) SliceMut<u8>`; each natively and with `--interp`.
- check-fail: returning `key` from a function that names `manifest` only (N0245); a `SliceMut` result from a shared
  parameter (N0245); using the result after the source's owner is dropped (N0243); `borrow StringView` as a parameter
  (N0246, unchanged).
- The corpus's N0245 message snapshots, edited for §2.2.

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Give `borrow(p, …) V`, before a view type, the meaning of §2.1? Recommended: **yes**.
2. Change N0245's message on a view result to name that form (§2.2)? Recommended: **yes**.
3. Also allow parameter names as region arguments (`StringView<a>`, inside other types)? Recommended: **no, not now**;
   region parameters serve the nested case, and the message names them.

## 7. Implementation (2026-12-17)

- `src/check/references.cee`: a source list before `StringView`, `Slice<T>` or `SliceMut<T>` in a return type is the
  view itself, and its names are read as any result's sources, so the body's returns and the callers' loans are
  checked as for `borrow(a, b) T`. `ByteStringView`, `OsStringView` and `CStr` (library structs, not reference
  types) are not covered: a source list before them is refused as before.
- N0245 on a view result names `-> borrow(a, b) StringView` with the function's reference parameters, and its fix
  writes the list (not offered for a `SliceMut` result when a reference parameter is shared); tooling.md §5.2 lists it.
- type-system.md §13.5; the guide's ownership page; the book's regions chapter (§10.3).
- Tests: `run-pass/adr0377-view-source-lists.cee`, `check-fail/adr0377-view-source-lists.cee` (N0245, N0246) and
  `check-fail/adr0377-view-source-lists-loans.cee` (N0245 for a parameter not named, N0243).

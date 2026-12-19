# ADR 0420 — A `mut` argument for an optional reference: messages that name real types, and no panic

- Status: **Accepted** by the owner, 2026-12-19 ("Yes, I accept ADRs 0420-0424"). Proposed the same day; **implemented**
  in PR #30 and released in ceesafec 0.95.113. Found by CeeUI (its CEESAFE-FINDINGS R7) while adding `.onMove(mut
  moved)`.
- Scope: the checker's argument check (`src/check/references.cee`, `optionalBorrowArgument`), one fix in
  tooling.md §fixes, one corpus test. No change to the language.

## 1. Context

A parameter `m: borrow mut T?` is an optional reference, `(borrow mut T)?` (type-system.md §22.1). An argument
written `mut x` for it lends `x` as `Some(borrow mut x)` when `x` is a `T`, or as by `asBorrowMut()` when it is a
`T?` (ADR 0074 §2.5, ADR 0195 §2.4.1). When `x` is neither, the checker reports N0205 "expected 'T' or 'T?'". It
built the second name from the parameter type's `pointee`. The parameter is an optional, not a reference, so its
`pointee` is no type at all, and naming it indexed past the type table:

```text
ceesafe panic: index out of bounds at src/types/types.cee:400:28
```

The case CeeUI met is common: `x` is itself already a `(borrow mut T)?`, the parameter's own type, as the binding of
`match (this.moved) { Some(m) => … }` is for a field `moved: (borrow mut(r) T?)?`. With the panic out of the way,
"expected 'T' or 'T?', found 'borrow mut T?'" would still not say what to do: the argument is right, the `mut` is not.

## 2. Decision

1. **An argument that already has the parameter's optional reference type** is N0249: "this argument is already a
   'borrow mut T?', the optional reference the parameter takes: pass it without 'mut'", with the fix "remove 'mut'"
   (tooling.md §fixes, beside the fix for `mut` before a shared parameter's argument).
2. **Any other mismatch** stays N0205, with both names made from `T`: "expected 'u32' or 'u32?', found 'bool'".
3. Nothing else changes: what `mut` lends, and when, is ADR 0074's and ADR 0195's.

## 3. Options not taken

- **Accept `mut m` and pass `m`.** `mut` says that the call lends a place mutably (§13.2); an optional reference is
  passed as a value. Accepting the marker where it lends nothing would give it two meanings.
- **Guard `appendQuotedType` against a missing type** and keep the message. That hides the wrong name instead of
  fixing it; a message must never name a type that is not there.

## 4. Consequences

- `tests/reference/tests/corpus/check-fail/adr0420-mut-for-an-optional-reference.cee` holds CeeUI's program (N0249,
  and the N0211 that says to write `borrow mut (T?)`), an optional reference passed with `mut` (N0249), and a `bool`
  passed for a `borrow mut u32?` (N0205).
- No program that checked before changes. A program that stopped the compiler now gets its errors.

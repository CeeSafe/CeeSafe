# ADR 0385 — A slice of an array literal of constants is static data

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "A function without reference parameters can't return a slice of a
  literal (N0245): the array must be a `static`"). It reopens ADR 0226 §3's option "Promoting constant literals to
  statics", which was "left for when a second use appears": the SQLite port's finding 17 was the first, this is the
  second.
- Scope: type-system.md §16.2 (array values), §39 (statics), §25.6 (`static` results); the checker
  (`src/check/arrays.cee`, `statics.cee`), the borrow checker's temporaries (`src/nir/borrow.cee`), the C backend's
  static data (`src/backend/c_skeleton.cee`), the interpreter's statics; N0244's and N0245's messages; the corpus.

## 1. Context

1. **The gap.** A model lists its hidden columns, Laravel's `$hidden = ["password", "remember_token"]`:

   ```text
   fn hidden() -> Slice<StringView> { return ["password", "remember_token"][..]; }
   error[N0245]: a function without reference parameters cannot return a reference: there is nothing it could borrow
                 from; to return a table of constants, put it in a 'static' and write the region 'static' in the
                 result: 'static NAMES: [StringView; 2] = ["a", "b"];' and 'fn names() -> Slice<static, StringView>
                 => NAMES[..];'

   fn hidden() -> Slice<static, StringView> { return ["password", "remember_token"][..]; }
   error[N0244]: cannot return a reference to a temporary value, which is local to 'hidden'; to return a table of
                 constants, put it in a 'static' and slice that: …
   ```

   (0.95.102, 2026-12-17.)
2. **The port's workaround.** `hidden()` returns the names in one text, separated by commas, which every caller
   splits. A `static` per model works, at the cost of a named item beside each model, which `laravel-gen` would have
   to write.
3. **ADR 0226 §3's objection** was the implementation: statics are named items declared before bodies are checked,
   and an anonymous one made from inside a body "needs a new kind of static entry with no item behind it, and rules
   for which literals qualify".

## 2. Decision

### 2.1 Which literals are static

An array literal is a **constant table** when every element is a constant expression (§10: a literal, a `const`, a
constant operation on them, a `@constant` call) and the element type is one a `static` may hold (§39.2, ADR 0066):
integers, floats, `bool`, `CChar`, `StringView`, a plain struct of those (ADR 0180), not an array of arrays (as
ADR 0226 §2.3).

### 2.2 What it means

- A **slice of a constant table**, `[…][range]`, is a slice of anonymous static data, of region `static`: it may be
  returned as `Slice<static, T>`, stored in a static, and outlives every local. The same literal where a
  `Slice<static, T>` is expected without `[..]` is not added (ADR 0226 §2.1 keeps slicing explicit).
- The table is one static per literal in the program (by its place), with no name: identical literals may share one
  (the C compiler may merge them; nothing observable depends on it, since the data is immutable).
- A literal that is not a constant table stays a temporary: N0244 when a slice of it is returned, as today, with
  N0244's message naming the element that is not constant.
- `let a = [1, 2, 3];` still makes a local array (a value, which may be changed if `var`); only a **slice** taken
  directly of the literal is promoted.

### 2.3 The result's region is still written

`fn hidden() -> Slice<StringView>`, without `static`, stays N0245: a result with no source is written `static`
(ADR 0068), and the message now shows the one-line form:

```ceesafe
fn hidden() -> Slice<static, StringView> => ["password", "remember_token"][..];
```

## 3. Alternatives considered

- **No change; write a `static`.** One line per table, and a name for data used once. Two ports have now asked.
- **Elide `static`** for a function with no scoped parameter (`-> Slice<StringView>` meaning `Slice<static, …>`). The
  only possible meaning, but it hides that the data is static in the signature, which ADR 0068 chose to show; §6
  question 2.
- **Promote every constant temporary** (`borrow 3u32` as static, Rust's rvalue promotion in full). Broader than the
  need, and a borrow of a scalar is better as a value.

## 4. Consequences

- **Safety.** Static data is immutable and `Share`; the element types of §2.1 hold no loans and need no drop.
- **Ownership.** Nothing is owned: the slice is a view of static data.
- **C backend.** One `static const` array per table, emitted as named statics are (ADR 0066, ADR 0226 §2.3's float
  constants), named after the function and the literal's place for deterministic C.
- **Compatibility.** Only programs that are N0244 today change.

## 5. Testing

- run-pass: `hidden()` above; a table of `u64` beyond `i32`; of `f64` (`-0.0`, a subnormal); of a plain struct; a
  slice of a table stored in a `static`; natively, with `--interp` and `--check-leaks`.
- check-fail: a table with a local's value in it (N0244, naming the element); a table of `String` (N0244); the result
  without `static` (N0245, the new message).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Make a slice of an array literal of constants static data (§2.1, §2.2)? Recommended: **yes**.
2. Also elide `static` in the result of a function with no scoped parameter (§3)? Recommended: **no**; keep it written.

*Implementation note (2026-12-17).* Type-system.md §39.7. The checker makes the static where it checks `[…][range]`
(`src/check/arrays.cee`, constantTable): a HIR static with no item, named `0table<k>` (C `ceeS_0table<k>`), read
through the hidden static-address local a static's name uses, so the borrow checker sees region `static` with no rule
of its own. N0245's message shows the one-line form; N0244's, for a literal with a non-constant element, says that
only a table of constants is static data (it does not name the element). ADR 0226's check-fail test now has a
non-constant element. Tests: run-pass and check-fail adr0385-constant-tables*; the guide's basics page.


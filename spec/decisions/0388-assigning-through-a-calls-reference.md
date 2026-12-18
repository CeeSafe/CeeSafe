# ADR 0388 — Assigning through the reference a call returns: `guard.data().bytes = x`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "a field can't be assigned through a call's result
  (`guard.data().bytes = x`, N0216)"). The same row's `TaskLocal<T>.with(f)` with a `void` `f` (N0226) is a library
  signature, not this ADR's.
- Scope: type-system.md §3 (assignment targets), §13.2–§13.3 (places, writes through references), ADR 0227 (temporaries
  to the end of their statement); the checker's place rule (`src/check/places.cee`), NIR lowering of an assignment's
  target, the borrow checker (the temporary reference's loan); N0216's message; the corpus.

## 1. Context

1. **The gap.** A mutex guard's `data()` returns `borrow mut T`. Writing one field of it:

   ```text
   g.data().bytes = 5;
   error[N0216]: only variables, their fields, and places reached through references can be assigned
   g.data().bytes += 1;
   error[N0216]: …
   ```

   while `let d = g.data(); d.bytes = 5;` checks (0.95.102, 2026-12-17).
2. **The rule** (§3): an assignment target is "a `var` local, or a field (§12), an element (§16.3) or the referent of
   a `borrow mut` (§13.3) reached from one". A call is not "one", so a path that starts at a call is no place, even
   when the call's result is a `borrow mut` and the path goes through it.
3. **What already holds for such a value.** A method call on it works (`g.data().clear()`, a `borrow mut this`
   method, since the receiver is the reference); a temporary as a receiver lives until the end of its statement
   (ADR 0073 §2.1, ADR 0227). The assignment is the one use refused.

## 2. Decision

- An assignment's target (`=`, and every `op=`) may be a path that starts at an expression whose type is
  `borrow mut T` or `SliceMut<T>` (a call, a method call, a `match` or `if` of such references), followed by field
  projections and indexes: `g.data().bytes = 5`, `counts.getMut(key)?.total += 1`, `rows.slot(i)[0] = x`. The write goes
  through that reference.
- The reference is a temporary that lives until the end of the statement (ADR 0227), so its loan, and the call's
  loans of its arguments, end there. `g.data().bytes = g.data().bytes + 1` is N0241 as today (two mutable loans of
  `g` in one statement); `+=` is one.
- Every other rule is the reference's: the path must not go through a shared reference (N0211), a field must be
  visible (N0296), a `drop` block's struct may not be moved out of.
- A path that starts at a call whose result is a **value** (not a reference) stays N0216: the write would go to a
  temporary no one could read. N0216's message then says so: "this call returns a value, not a reference: a write to
  it would be lost".

## 3. Alternatives considered

- **No change; a `let`.** One line, and the form people write first is refused with a message that does not say why
  (the result *is* reached through a reference).
- **Any expression as a target**, values included, written to a temporary. Silently loses the write; the language
  refuses `borrow mut e` of a value for the same reason (§13.2, N0247).

## 4. Consequences

- **Safety.** The write is the one `let d = g.data(); d.bytes = 5;` makes, with a shorter-lived reference. The borrow
  checker sees the same loans.
- **Evaluation order.** The target's call is evaluated before the right-hand side, as a place's path is today
  (language-spec.md §3: the right-hand side after the left-hand side place, as in C#;
  type-system.md §16.3 for indexes):
  `g.data().bytes = compute()` calls `data()` first. A right-hand side that needs `g` is N0241, which the message
  explains by that order.
- **C backend, interpreter.** The temporary reference is a local; nothing new.
- **Compatibility.** Only N0216 programs change.

## 5. Testing

- run-pass: a field through a method's `borrow mut` result, `+=` through it, an element through a `SliceMut` result,
  an optional reference unwrapped with `?` and assigned; natively and with `--interp`.
- check-fail: a call that returns a value (N0216, the new message); through a `borrow T` result (N0211); a
  right-hand side that borrows the same receiver (N0241).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Let an assignment's target start at an expression of type `borrow mut T` or `SliceMut<T>` (§2)? Recommended:
   **yes**.
2. Evaluate the target's call before the right-hand side (§4), by the order every place has today? Recommended:
   **yes**; it is the existing rule, stated for the new targets.

## 7. Implementation (2026-12-17)

- `src/check/body.cee`: when an assignment's target is a field, index or dereference path whose base is no place
  but has a reference type, the base is held in a hidden local and the assignment becomes
  `{ let held = base; held.path = value; }`, so the base is evaluated before the right-hand side and the borrow
  checker sees the loan the explicit `let` would make. A shared reference reaches the existing N0211; a call that
  returns a value gets N0216 with the message of §2.
- type-system.md §3 states the rule.
- Tests: `run-pass/adr0388-assign-through-call.cee` (a field, `+=`, an element of an array field, an element of a
  `SliceMut` result, `?` on an optional reference), `check-fail/adr0388-assign-through-call.cee` (N0216, N0211) and
  `check-fail/adr0388-assign-through-call-loans.cee` (N0241).

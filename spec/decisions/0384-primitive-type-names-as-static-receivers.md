# ADR 0384 — A primitive type's name before `.` in an expression: `i64.fromValue(v)`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "A static function of an interface can't be called on a built-in type
  by name: `i64.fromValue(v)` is N0200, though `T.fromValue(v)` with `T = i64` works").
- Scope: type-system.md §2 (lookup of a simple name in an expression), §20.2 (static functions), §21.1 (an
  interface's static functions); the checker's expression lookup (`src/check/expr.cee`, `members.cee`); N0200's
  message; the guide's built-in types page; the corpus.

## 1. Context

1. **The gap.** The port's `ColumnValue` interface has a static `fromValue(v: borrow DbValue) -> Result<Self, …>`,
   implemented for `i64` and for the other integer types, which build on `i64`'s. Inside those impls it calls
   `i64.fromValue(v)`:

   ```text
   interface Zero { fn zero() -> Self; }
   impl Zero for i64 { fn zero() -> i64 => 0; }
   …  i64.zero()
   error[N0200]: cannot find 'i64' in this scope
   ```

   (0.95.102, 2026-12-17). Through a type parameter the same call checks: `fn read<T: Zero>() -> T => T.zero();` at
   `T = i64`. For a struct, `P.zero()` checks.
2. **Why.** Primitive type names (`i32`, `u64`, `bool`, `f64`, `void`, …) are identifiers resolved as types (grammar.md
   §1.3), and a built-in in the type namespace only. In an expression, `i64` is looked up as a value, and there is
   none.
3. **The port's workaround.** A plain function beside the interface (`fromValueI64(v)`), which every integer impl
   calls.

## 2. Decision

- In an expression, a primitive type's name followed by `.` names the type, as a struct's name does (§20.2): `i64.f(…)`
  calls a static function `f` that an interface implemented for `i64` declares (§21.1), and `i64.NAME` an associated
  constant an impl for it gives. The lookup is the same as `T.f(…)` with `T = i64`, so an ambiguity between two
  interfaces is the same error (N0228, ADR 0229).
- **Order.** A local, parameter or package item of that name still comes first (§2's lookup order): a local named
  `i64` makes `i64.x` its member, as a local hides an item today. Only where the name finds no value does it name the
  primitive type.
- Methods with a receiver are unchanged (`x.wrappingAdd(y)`). The primitive types gain no static functions or
  constants of their own here (`i64.MAX` is not added; it needs its own decision, §6 question 2).
- N0200's message on a name that is a primitive type, followed by something other than `.`, says that a type is not a
  value.

## 3. Alternatives considered

- **Keep the generic detour** (`read<i64>()`), or a plain function, as the port does. Both work; neither is what a
  reader writes first, and the rule for a struct's name already covers this.
- **A qualified form** (`<i64 as ColumnValue>.fromValue(v)`). Needed only for ambiguity, which N0228 already reports
  with its fix for struct names.

## 4. Consequences

- **Compatibility.** Programs that check today are unchanged: the new reading applies only where lookup found nothing
  (N0200 today).
- Safety, ownership, determinism, C backend, interpreter: unaffected; the call is the one `T.f()` at `T = i64`
  already makes.

## 5. Testing

- run-pass: `i64.fromValue(v)`, `u8.zero()`, `bool.parse(…)` of a program's interface; an impl for `i32` calling the
  impl for `i64` by name; natively and with `--interp`.
- check-fail: `i64.unknown()` (N0234, naming `i64`); `let x = i64;` (N0200, the new message); a local named `u32`
  hiding the type in `u32.x`.

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Let a primitive type's name before `.` name the type in expressions (§2)? Recommended: **yes**.
2. Should integer and float types also get associated constants (`i64.MAX`, `u8.MIN`) by name? Recommended: **not in
   this ADR**; worth its own, since the language has no spelling for them today.

## 7. Implementation (2026-12-17)

- `primitiveTypeNamedInExpression` (src/check/self_types.cee) gives the type of a primitive name that no local or item
  has; `synthCall` (src/check/expr.cee) sends `i64.f(…)` to `checkTypeCall`, as for `T.f(…)`.
- type-system.md §20.2 and the guide's generics page say so.
- Corpus: run-pass/adr0384-primitive-static-calls.cee (an impl for `i32` calling the one for `i64` by name, `bool`,
  `u8`, lib/core's `Number.zero` as `u16.zero()`), check-fail/adr0384-primitive-static-calls.cee (N0200 twice).
- Not done: N0200's own message for a primitive name used as a value (§2's last point); the message is unchanged.

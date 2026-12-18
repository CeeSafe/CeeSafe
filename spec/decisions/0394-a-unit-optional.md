# ADR 0394 — `R?` at `R = void`: a unit optional, so `KEY.with(f)` takes an `f` that returns nothing

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md).
- Scope: type-system.md §2 (where `void` may stand), §15 (optionals), §20.4 (instances at `void`, ADR 0213), §40.13
  (`TaskLocal<T>.with`); diagnostics.md N0226; the checker (`voidMisplaced` and the optional's patterns), NIR
  lowering, the C backend's optional layout, the interpreter; the corpus and the guide.

## 1. Context

1. The gap: "`TaskLocal<T>.with(f)` can't take an `f` that returns `void` (N0226)". The port marks the current request
   from code below the handler, `REQUEST.with((r) => { r.markXsrf(); })`, and keeps its body the same way; it has to
   make each such closure return `true` and drop the result.
2. `with` is `public fn with<R>(borrow this, f: borrow mut fn(borrow T) -> R) -> R?` (lib/std/task_local.cee, ADR
   0366 §2.3): its result is `Some(f(v))`, or null where nothing is bound. With `R = void` its signature has `void?`,
   and §20.4 says "in an instance a type parameter that is `void` cannot be part of another type: an optional's value
   (`T?`) … N0226 at the call". So the refusal is what the specification says, not a fault of the compiler: accepting
   the call changes the language or the library.
3. ADR 0074 §2.1 and ADR 0213 already give `void` a meaning where generic code would otherwise refuse it: a
   `Result<void, E>`'s `Ok` and a generic enum's one-`void`-payload variant are **unit** variants, made as `Ok()` or
   `Outcome<void>.Done()` and matched with a binding that is a unit local. The rule they follow: generic code means the
   same at `T = void` as at any other `T`. An optional is the one sum type of the language left out: `T?` is `Some(T)`
   or `null`, a generic enum in all but its syntax.
4. The same refusal meets every generic API whose result is `R?` and whose argument is a closure: `with` here, and any
   user's `fn find<R>(…, f: fn(…) -> R) -> R?`.

## 2. Decision

### 2.1 A unit optional

In an instance at `void`, and written, `void?` is an optional with **no value slot**: `Some()` or `null`. It is made,
matched and tested as a unit variant of ADR 0213 §2.1:

- `Some()`, or `Some(e)` with any `void` `e` (a call of a `void` function, a unit local), evaluated for its effects;
  any other type is N0209. `null` is the other value.
- `Some(v) => …` binds a unit local (§20.4); `Some()`, `Some(_)` and `null` match as for any optional; `o.isSome()`,
  `o.isNull()`, `o == null` test it. `o ?? e` with a `void` `e` evaluates `e` when `o` is null, and is `void`.
- Its layout is a `bool`'s (one byte), it is `Copy`, has no drop, and is `Share` and `Send`.
- `void??` and other optionals of a unit optional follow §15's rules for nested optionals unchanged.

### 2.2 What stays N0226

A `void` value slot anywhere else: `Vector<void>`, `[void; N]`, `borrow void`, a struct field, a variant with a `void`
payload beside others (ADR 0213 §2.1), a `Result`'s error. §20.4's list loses only "an optional's value (`T?`)".

### 2.3 `TaskLocal<T>.with`

Unchanged in lib/std: with §2.1, `KEY.with((v) => { … })` is a `void?`, `Some()` where a value was bound and `f` ran,
null where none was. `let ran = KEY.with(f).isSome();` asks which; a statement `KEY.with(f);` discards it, as it
discards any other optional a call returns.

## 3. Alternatives

- **A second method in lib/std only**, `KEY.withSome(f: borrow mut fn(borrow T)) -> bool` (true when a value was bound
  and `f` ran), and §20.4 unchanged. Smaller: no checker, backend or interpreter change, one method and its test. It
  fixes this gap only: every other generic `R?` API needs its own second form, and generic code over `R` cannot call
  `with` at all for `R = void`.
- **Make `with` return `bool` for `void`** by overloading. CeeSafe has no overloading by result type.
- **Keep the refusal** (the port's workaround: `f` returns `true`). Costs each caller a value it does not want, and
  reads as a bug.

## 4. Spec sections it changes

- type-system.md §2: `void` may also be an optional's value, as a unit optional (§15).
- type-system.md §15: a paragraph for `void?` (§2.1 above): its values, patterns, layout and traits.
- type-system.md §20.4: the list of what a `void` type parameter cannot be part of loses `T?`; its N0226 example
  `r.ok()` on a `Result<void, E>` becomes valid (a `void?`, `Some()` for `Ok()`) and is taken out.
- type-system.md §40.13: `KEY.with(f)` with an `f` that returns nothing is a `void?`.
- diagnostics.md N0226: the description drops the optional.
- c-backend.md: the layout of a unit optional (a `bool`).

## 5. Testing

- run-pass `adr0394-unit-optional.cee`, natively and with `--interp`, with `--check-leaks`: `Some()`, `Some(f())`,
  `null`, matching with `Some(v)`, `Some(_)` and `null`, `??` with a `void` fallback, `isSome`, `==` with `null`;
  a generic `fn find<R>(…) -> R?` at `R = void` and at `R = String`; `TaskLocal<u64>.with` of a closure with a block
  body, bound and unbound, plain and async (`await KEY.with(async (v) => { … })`).
- check-fail `adr0394-unit-optional.cee`: `Some(3)` where a `void?` is expected (N0209), `Vector<void>` (N0226), a
  `Result<i32, void>` (N0226).
- The C of the run-pass test holds no `void` member (tools' emit-c snapshot).
- The contract suite, and the fixed point (the compiler uses no `void?`).

## 6. Questions for the owner

1. Allow `void?` as a unit optional, written and in instances (§2.1), so that `TaskLocal<T>.with` and every other
   generic `R?` API take an `f` that returns nothing? Recommended: **yes**, as ADR 0074 and ADR 0213 did for `Result`
   and generic enums.
2. Or, instead, add only `KEY.withSome(f) -> bool` to lib/std (§3) and keep §20.4's refusal? Recommended: **no**,
   unless the language change is not wanted now; the two do not exclude each other.

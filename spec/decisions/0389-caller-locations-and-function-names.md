# ADR 0389 — Where a call was written: `@tracksCaller` and `Location.caller()`; a function's name: `functionName(f)`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "A function can't name itself: no `type_name`, no caller location
  (`#[track_caller]`)"). `typeName<T>()` exists since ADR 0362 (type-system.md §43.2), so the type half is done; this
  ADR is about the function and the call.
- Scope: type-system.md §28.1 (a new closed attribute), a new §43.5 (`Location`, `functionName`); lib/core
  (`Location`); the checker (`src/check/attributes.cee`, `builtin_functions.cee`), NIR lowering (a hidden argument),
  the C backend and the interpreter; tooling.md (paths in locations, for reproducible builds); diagnostics.md; the
  corpus and the guide.

## 1. Context

1. **The need.** `schedule:list` shows each scheduled task by what it runs: a function by its path
   (`app::console::prune`), a closure by where it was written (`Closure at: src/console/mod.rs:12`). Laravel for Rust
   gets the first from `std::any::type_name::<F>()` (a closure's or function's type names it) and the second from
   `#[track_caller]` on `schedule.call(…)`, which gives the callee `Location::caller()`.
2. **CeeSafe today** (0.95.102, 2026-12-17): `typeName<T>()` names types, but a function value's type is its
   signature (`fn(borrow Application) -> …`), shared by every function of that shape, so it cannot name one; a closure
   has no type to name. Nothing gives a location: a panic's report has one (the runtime's), a program does not.
3. **The port's workaround.** A scheduled function shows as `Closure` until `.name("…")` names it.
4. **Constraints.** Attributes are a closed set (N0290; ADR 0087 rejected custom ones), so a caller-location feature
   is the language's own attribute or nothing. Builds are reproducible (the same sources give the same C), so a
   location must not hold an absolute path.

## 2. Decision

### 2.1 `Location` and `Location.here()`

lib/core gains `public struct Location { file: StringView<static>; line: u32; column: u32; }` (Copy, `Share`), with
`write(w: borrow mut TextWriter)` giving `src/console/kernel.cee:12:5`. `file` is the path relative to the package's
root, with `/` separators; a dependency's file is prefixed by its package's name (`httpserver/src/router.cee`).

`Location.here()` is the location of that call, folded to a constant.

### 2.2 `@tracksCaller` and `Location.caller()`

- `@tracksCaller` on a function or method (not `extern`, not `@export`, not a `drop` block, not `main`) gives it a
  hidden parameter: the location of the call that invoked it. In its body, `Location.caller()` reads it.
  `Location.caller()` in a function without the attribute is N0290 with a fix that adds it.
- A call from another `@tracksCaller` function passes its own caller's location on, as Rust does, so a helper layer
  can be added without changing what users see.
- **Through values.** A `@tracksCaller` function used as a function value, a `dyn` method or an interface method's
  impl: the attribute is not part of the type; such calls pass the location of the place where the value was made
  (the function's name, written). An interface method may carry it, and then every impl does (N0290 if one lacks
  it), as effect lists bound impls (§37.3).
- `async` functions may carry it; the location is an argument of the task like any other.

### 2.3 `functionName(f)`

`functionName(f)`, where `f` is a function's name written at the call (not a value: N0298 otherwise), is a
`StringView<static>` of its path as messages print it: `console.prune`, `Scheduler.run`, a dependency's
`httpserver.serve`. It is folded to a constant. There is no run-time name for a function value: a value is an
address (§36.1), and naming it would need a table in every program.

So a scheduler takes either, at the call:

```ceesafe
@tracksCaller
public fn call(borrow mut this, task: Box<dyn async fn(borrow Application) -> Result<void, TaskError>>)
    -> Result<borrow mut Task, AllocError> {
    let at = Location.caller();      // where the user wrote `schedule.call(…)`
    …
}
schedule.call(Box.create(async move (app) => …)?)?;                   // "Closure at: routes/console.cee:12:5"
schedule.callNamed(functionName(prune), prune)?;                       // "console.prune"
```

## 3. Alternatives considered

- **No feature; `.name("…")`.** What the port does; every task is named by hand, and a wrong name goes unnoticed.
- **`Location.here()` only**, written by the user at each call (`schedule.call(…, Location.here())`). Works with
  §2.1 alone; it moves the burden to every call, which `@tracksCaller` exists to avoid. §2.1 is still useful by itself
  (logs).
- **Absolute paths**, as C's `__FILE__` gives. They make the generated C depend on where the package was checked
  out.
- **A run-time name for every function value** (a table from addresses to names). Costs every program a table that
  few use; §2.3's compile-time name serves where the function is named.

## 4. Consequences

- **Safety, ownership.** None: a location and a name are static data.
- **Determinism.** Paths are package-relative and the C is the same wherever the package is; the interpreter gives the
  same values.
- **C backend.** One more parameter for `@tracksCaller` functions (a pointer to a static `Location`), and static
  `Location` records for the call sites that pass one. No cost to functions without the attribute.
- **Compatibility.** New names only; `Location` is a lib/core item, which a package's own `Location` shadows
  (ADR 0075 §5).
- **Panics.** A later change may let `panic` and `!` report a `@tracksCaller` function's caller instead of the
  function, as Rust does; not proposed here.

## 5. Testing

- run-pass: `Location.here()`; a `@tracksCaller` function called from two lines; one calling another (the outer call
  site reported); through an interface method; an async one; `functionName` of a local function, a method, a
  dependency's function; the C built in two directories compared byte for byte; natively and with `--interp`.
- check-fail: `Location.caller()` without the attribute (N0290, fix); `functionName(f)` of a local value (N0298); an
  impl lacking the interface's `@tracksCaller` (N0290).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Add `Location` and `Location.here()` (§2.1)? Recommended: **yes**.
2. Add `@tracksCaller` and `Location.caller()`, with the location passed on through tracked helpers (§2.2)?
   Recommended: **yes**.
3. Add a compile-time `functionName(f)` for a named function (§2.3), and no run-time names? Recommended: **yes**.
4. Package-relative paths with the dependency's name as prefix (§2.1)? Recommended: **yes**.

## 7. Implementation (2026-12-17)

- `Location` is in `lib/core/location.cee`; `Location.here()` and `Location.caller()` are lib/core functions whose
  calls the checker replaces (`src/check/caller_locations.cee`). `@tracksCaller` gives a function a hidden last
  parameter, a HIR local of type `Location`; each call to a tracked function gets one more argument after checking,
  either the caller's own hidden parameter (a tracked caller) or a constant `Location` struct literal. NIR, the C
  backend and the interpreter see an ordinary parameter and argument, so direct calls, bounds, `dyn` calls, generic
  instances and async functions need nothing of their own. `functionName(f)` is a builtin (`builtinNameOfFunction`).
- Paths: the package's sources relative to its directory, a dependency's prefixed with its name
  (`dep/src/lib.cee`); a loose file, and the library, use the path the source was given as (c-backend.md §7).
  `tools/package_tests.py` (caller-locations) builds the same package from two directories and compares the C.
- **Departures.**
  - `Location`'s fields are private, read by `file()`, `line()` and `column()`, so that only the compiler makes one;
    its `StringView` field has no region parameter, which the checker allows for this one lib/core struct (its text
    is always static). It derives `Equal`, is `@threadSafe` (`Send` and `Share`) and implements `Display` as well as
    `write`.
  - The hidden argument is the `Location` itself, by value, not a pointer to a static record.
  - A location is the start of the call expression: the receiver for a method call (`stack.pushAt(5)` gives the
    column of `stack`), the function's name for a plain call; line and column are 1-based, columns in UTF-16 units
    as diagnostics count them.
  - A tracked function as a value is a capture-less closure that calls it with the location where the name was
    written; it is treated as a named function where a function type with an effect list is expected (§36.3). An
    async tracked function as a value passes the location of its adapter.
  - `@tracksCaller` on an impl method whose interface method lacks it is N0290 too (the ADR only refused the other
    way), since a call through the interface could not pass a location. `Location.caller()` in a closure is N0290
    (no fix). The attribute is also refused with `@callback`, `@test` and `@constant`, and on a method named `drop`.
  - `functionName` also takes `T.m` for a struct's or enum's method and a generic function's name (an instance
    prints the base name). CeeSafe has no modules, so a package's own function prints unqualified (`prune`, not
    `console.prune`); a dependency's is prefixed with its package (`dep.serve`).
  - No library function uses `@tracksCaller`: §4 leaves panics reporting the caller to a later change.
- Tests: `run-pass/adr0389-location-here.cee`, `run-pass/adr0389-tracks-caller.cee`,
  `check-fail/adr0389-tracks-caller-errors.cee`, `tests/packages/caller-locations` (package_tests.py), and two
  N0290 fixes in `tools/fix_kinds_check.py`.

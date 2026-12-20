# ADR 0428 — Default values for parameters, and a trailing block after omitted ones

- Status: **Accepted** by the owner, 2026-12-20 ("Yes, I accept ADRs 0425–0430 as recommended"): every question for the
  owner answered as recommended. Proposed the same day; **implemented** in PR #33 and released in ceesafec 0.95.114,
  with §2.1's constants narrowed to what §10 folds (§6). Raised by CeeUI (its CEESAFE-FINDINGS R4): with no default
  arguments, SwiftUI's `.overlay(alignment: .top) { … }` and `.overlay { … }` cannot share a name, so CeeUI has
  `.overlayAt(a) { … }` beside `.overlay { … }`, and `.backgroundViewAt(a) { … }` beside `.backgroundView { … }`.
- Scope: grammar.md (a parameter's `= expression`), type-system.md §8 (calls), ADR 0356 (trailing blocks), the
  checker's call matching, tooling.md (`doc` shows the defaults). No overloading.

## 1. Context

A call gives every parameter an argument, in order (§8). A trailing block (ADR 0356) is the last argument. So a
function whose block is last cannot leave out an argument before it:

```ceesafe
public fn overlayAt(this, alignment: Alignment, content: borrow mut(r) @builder fn(borrow mut Ui<u>)) -> Stack<r, u>;
public fn overlay(this, content: borrow mut(r) @builder fn(borrow mut Ui<u>)) -> Stack<r, u>;   // center
```

SwiftUI writes one `overlay(alignment: Alignment = .center, content:)`. CeeUI has two such pairs today, and SwiftUI
views it does not have yet take more (`safeAreaInset(edge:spacing:)`).

CeeSafe has settled two neighbours of this question:

- **No overloading**: "the choice is never made by the arguments themselves" (type-system.md §21.4, ADR 0229).
  `.background(color)` and SwiftUI's `.background { view }` take different types at one position, so only
  overloading could give them one name. This ADR does not change that; CeeUI keeps `.backgroundView { … }`.
- **No named arguments** (ADR 0357 §3: `VStack(spacing: 8)` is `VStack { … }.spacing(8)`). Nor does this ADR add
  them.

What is left is the smaller tool: a parameter that may be left out, from the end, with a value the declaration
gives.

## 2. Decision

1. **A parameter may have a default**: `alignment: Alignment = Alignment.Center`. The default is a **constant
   expression** (§10: literals, constants, enum variants without payloads, and `@constant` calls). It may not name
   another parameter or `this`.
2. **Only from the end.** After a parameter with a default, every later parameter has one too (N-new), except that
   **the last parameter may be a trailing block's** (a function or closure type) and have none.
3. **A call leaves out a suffix.** A call with `k` arguments for `n` parameters gives the first `k`, and each of the
   others takes its default; a missing one with no default is N0209 as today. With a trailing block, the block is
   the last parameter's argument and the parenthesised arguments are the first ones: `.overlay { … }` and
   `.overlay(Alignment.Top) { … }` both call `overlay(this, alignment = Center, content)`.
4. **The default is evaluated at the call**, as if written there, and adds no hidden parameter or C symbol. A
   function's C signature and its function type are unchanged: a function value (`let f = Stack.overlay;`) and a
   function type take every argument.
5. **Interfaces.** An interface method's defaults belong to the interface; an impl's method writes none (N-new).
   A call through a bound or on the concrete type uses the interface's.
6. **Tooling.** `ceesafec doc` shows `alignment: Alignment = Alignment.Center`. The formatter keeps `=` with a space
   on each side.

## 3. Options not taken

- **Overloading by argument count.** It would solve the same cases, but the spec has refused choosing by arguments
  from the start, and two functions of one name are harder to find than one with a default.
- **Named arguments with defaults** (Swift's full form). ADR 0357 §3 chose modifiers instead, and that holds: this
  ADR covers only the leading arguments of a call with a trailing block, which modifiers cannot express.
- **Defaults anywhere, filled by position from the end** (Kotlin-style skipping). Without names, a call could not say
  which middle parameter it omits.

## 4. Consequences

- Tests (run, §6): `run-pass/adr0428-default-parameter-values.cee`, `run-pass/adr0428-defaults-through-an-interface.cee`
  and `check-fail/adr0428-defaults-written-wrongly.cee`, which holds the three proposed check-fail cases (not at the
  end, naming a parameter, an impl repeating a default) and a default that calls.
- CeeUI can fold `overlayAt` into `overlay` and the other pairs likewise.

## 5. Questions for the owner

1. Accept defaults at all (recommended), or keep the two names?
2. The trailing-block exception (§2.2): a block's parameter may follow defaulted ones (recommended); without it, the
   feature does not reach CeeUI's case.
3. The new diagnostics take the next free numbers when implemented.

## 6. As implemented (2026-12-20)

- **§2.1, narrowed.** A default is what a `const`'s value may be, as §10 folds it (literals, constants, operators,
  casts, struct literals, arrays), and also an enum variant without a payload, which CeeUI's `Alignment.Center`
  needs. §10 has no `@constant` calls: a call in a default is N0217, as in a `const`. A default that names a
  parameter is N0200 (the name is not in scope), not a diagnostic of its own. A parameter of a type parameter `T`
  takes no default: it is checked against `T` itself, and no constant has that type (N0205).
- **§2.2 and §2.5** are N0373: a parameter without a default after one with a default (the last may go without when
  its type is a closure or function), and a default on an impl's method of an interface.
- **§2.3.** `checkUserCallPrepared` (src/check/expr.cee), the call path of functions, methods, instances of generic
  functions and methods, calls through a bound and through `dyn`, fills the parameters a call leaves out
  (src/check/defaults.cee `fillDefaults`): the arguments in parentheses are the first ones, a trailing block the
  last parameter's.
- **§2.4.** The default is checked once for each function (each instance of a generic one), in the declaring file,
  with the caller's locals set aside, and folded to a literal as a constant is; each call uses that literal. The C
  signature and function types are unchanged.
- **§2.5.** An impl's method without defaults takes those of its interface's method of that name. An interface
  method's defaults are checked once, where the interface is declared, a signature's too; a type that inherits a
  default method with defaults is not refused for them (both found in PR #33's review). A struct's own method that
  an empty impl adopts (ADR 0349) is the struct's: it keeps its own defaults, may write them, and takes none of the
  interfaces'.
- **C variadic functions.** A call with fewer arguments than a variadic C function's parameters takes their
  defaults and passes no further arguments, `va_sum()` for `fn va_sum(count: i32 = 0, ...)`; one with more passes
  them as further arguments, as before.
- **Generic calls.** Type inference pairs the arguments as the call does, a trailing block with the last
  parameter, and an instance of a generic impl method takes its interface's defaults. A trailing block's result
  takes no part in inference, as before this ADR: `build { return 7u32; }` for `fn build<T>(padding: u32 = 0,
  body: borrow mut fn() -> T) -> T` is written `build<u32> { … }`, as `run<u32> { … }` is without a default.
- **§2.6.** `ceesafec doc` and the language server's hover show a signature as written, so the defaults with it; the
  formatter keeps `=` as written. The syntax tree has the default: `(default …)` in `--dump-ast`, and `default` on a
  `parameter` node in `--dump-ast=json` (tooling.md §13, a member added within version 1).
- Checked (2026-12-20): the three tests natively, interpreted and with `--check-leaks`; the whole corpus;
  `fmt --check` of the tree; `tools/ast_json_check.py`.

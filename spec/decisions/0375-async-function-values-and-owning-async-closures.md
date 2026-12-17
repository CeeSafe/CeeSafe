# ADR 0375 — Async function values and owning async closures: `async fn(…) -> R` and `Box<dyn async fn(…) -> R>`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "No stored async closures", "A scheduled function is a plain
  `fn(…)`", "Stored closures capture nothing").
- Scope: grammar.md §2 (function types: `async fn(…)`, `dyn async fn(…)`); type-system.md §36.1 (function values),
  §36.5 (owning closures), §37 (`dyn`), §40.1–§40.3 (tasks, async closures), §32.1 (effects of a call through a
  value); the parser, the checker (`src/check/closures.cee`, the function-value rules behind N0298, N0333, N0342), the
  coroutine pass (frames of calls through a value), the C backend and the interpreter; diagnostics.md (N0298, N0333,
  N0342's messages); the guide's closures and async pages; the corpus.

## 1. Context

1. **The gap.** Laravel declares most routes as closures, `route.get("/version", async || Json(json!({…})))`, and
   schedules async closures, `schedule.call(|records: Inject<Records>| async move { … })`. CeeSafe has neither form:
   - an async closure is accepted only as the argument of `spawn`, `race`, `all`, `shield` or an `@effectsOf`
     parameter (type-system.md §40.3; ADR 0037 §5 question 2: "there is no type of async closure values to store or
     pass");
   - a named async fn is never a function value (§36.1, N0298), and an owning closure, `Box<dyn fn(…)>`, is sync
     (§36.5).
2. **Today, with 0.95.102** (verified 2026-12-17):

   ```text
   let h = async () => 42;
   error[N0342]: an async closure is a task: pass it to 's.spawn(…)' in an 'Async.scope' body (type-system.md §40.3)

   let h: Box<dyn async fn() -> u64> = Box.create(async move () => n)!;
   error[N0100]: expected '>', found 'async'
   ```

3. **The port's workaround.** Each route is a struct with an `impl Handler<AppState>`
   (`skeleton/src/routes/api.cee`): Laravel's one line is fifteen. A scheduled task is a plain
   `fn(borrow Application, borrow mut Output) -> Result<void, TaskError>`: it cannot be async, and it captures
   nothing, so state reaches it through `app`. A factory's states (`.state(move |user, _| user.name(name))`) capture
   nothing either; a value from outside goes in through another method.
4. **What already exists to build on.**
   - Async interface methods through `dyn` (ADR 0036): the awaiter's frame has room for the largest frame of `I.m`
     among the types coerced to `dyn I` anywhere in the program, which is compiled whole. A `dyn` call that may reach
     itself is stacked on the task's frame stack (ADR 0056).
   - Owning sync closures: `Box.create(move (…) => …)` where a `Box<dyn fn…>` is expected (§36.5): the environment is
     the box's contents, a `dyn` pair with a one-entry table.
   - `async move` literals that own their captures (ADR 0074 §2.3), for children that run once.

   An owning async closure is exactly a `dyn` value of a one-method interface whose method is async: everything it
   needs (frame room through a table, recursion, `+ Send`, `+ Share`) is in ADRs 0036 and 0056. What is missing is the
   type, the literal's place, and function values for named async fns.

## 2. Decision

### 2.1 Async function types: `async fn(T…) -> R`

- **The type** `async fn(T1, …, Tn) -> R` is a plain async function value: like `fn(…) -> R` (§36.1), one code
  address, Copy, no drop, no loans, not FFI-safe. It may carry an effect list (`@effects(alloc) async fn(u32) -> R`);
  without one, a call's task has `suspend` and `alloc`, as an async `dyn` method without one has (§37.3).
- **Values.** A named async fn (a generic one with its type arguments) where such a type is expected or as a `let`'s
  initialiser; an `async (…) => …` literal that captures nothing, where such a type is expected. N0298's other cases
  stay (extern, unsafe, region parameters, flows between arguments, `main`).
- **Calls.** `f(args)`, with `f` a local, parameter or field of such a type (`this.handler(ctx, request)`), is a task
  (§40.1): it is awaited, run or spawned, N0342 anywhere else, exactly as a call of a named async fn.
- **Frames.** The awaiter's frame has room for the largest frame among the async functions converted to that type
  anywhere in the program, as for a `dyn` async method (ADR 0036 §3.6); the value carries the function's frame size
  in a descriptor with its code address. An await through a value that may reach itself is stacked (ADR 0056), and
  N0343 stays where ADR 0056 keeps it.

### 2.2 Owning async closures: `Box<dyn async fn(T…) -> R>`

```ceesafe
fn routes(route: borrow mut Router, greeting: String) -> Result<void, RouteError> {
    route.get("/hello", Box.create(async move (ctx, request, exchange) =>
        await Reply.json(exchange, Status.ok(), greeting.view()))?)?;
    return Ok();
}

async fn tick(jobs: borrow Vector<Box<dyn async fn(borrow Application) -> Result<void, TaskError> + Send + Share>>,
              app: borrow Application) -> Result<void, TaskError> {
    for (job in jobs) { await job(app)?; }
    return Ok();
}
```

- **Types.** `dyn async fn(T…) -> R` and `dyn async mut fn(T…) -> R`, with an optional effect list and `+ Send`,
  `+ Share` as for any `dyn` type (§37, §38.4). They are unsized: in a `Box<…, A>` (an owning async closure) or behind
  a reference.
- **Literals.** `async move (x, …) => body` is accepted as the value argument of `Box.create(…)` or
  `Box.createIn(a, …)` whose expected result is such a box, as a sync `move` literal is (§36.5); its parameter and
  result types come from that type. Elsewhere it is N0333, as today. It captures by move, may not capture a scoped
  value (N0332), and its body is an async body (it may await, and forbids `sleep`).
- **A closure that may run again.** Unlike an `async move` child, the body may be called any number of times, so it
  may not move a capture out (N0251, as in §36.5). A body that changes a capture makes it a `dyn async mut fn`.
- **Calls.** `f(args)` on a place of such a box is a task. While the task runs it borrows the box: shared for
  `dyn async fn` (so two tasks may run one closure at once, and with `+ Share` on two workers), mutably for
  `dyn async mut fn` (N0241 on a second call while the first is live). The arguments are lent to the task's frame as
  for any async call (§40.1).
- **Frames** as in §2.1, over the bodies coerced to that `dyn async fn` type in the program. Each body is one
  instance, like an impl's method.
- **Representation.** The box is a `dyn` pair whose table has one entry: the body's start function and its frame's
  size and alignment (ADR 0036 §3.6). The environment is the box's contents.

### 2.3 What does not change

- Borrowed async closures stored in a struct (`borrow(r) async fn(…)`) are not added: an `@effectsOf` parameter takes a
  borrowed async closure for the length of a call (ADR 0037), and an owned one is what a router or a scheduler keeps.
- Sync capturing closures stay as they are: `borrow(r) fn(…)` in a struct with a region parameter, or
  `Box<dyn fn(…)>` that owns its captures. The factory-state row of the gap list is served by either; it needs no
  new form (§3).
- There is still no first-class task value (ADR 0031 §6 question 1): calling an async closure gives a task that is
  awaited at once.

## 3. Alternatives considered

- **A type of tasks, `Task<T>`**, so that a closure returns a task to be awaited later. It reopens ADR 0031's v1
  decision (frames placed once, never moved) for a need that a callable value meets.
- **Keep handlers as structs and let a generator write them** (ADR 0087's "generation in the open"). It serves a fixed
  set of named handlers, not closures written inline with captured configuration, and it is the subject of ADR 0376,
  which this ADR makes simpler.
- **Allocate the callee's frame at every call through a value** (`Async.boxed`). It is the sure fix for recursion
  today; as the default it is an allocation per request per layer, which ADR 0056 removed for `dyn` calls.
- **Closure types as type arguments** (`fn get<F: async fn(…)>(f: F)`, each closure its own type). Rejected for sync
  closures by ADR 0267 §3; it would change every signature that takes a closure.
- **Implicit boxing** of an `async move` literal where a `Box<dyn async fn>` is expected. Allocation stays visible
  and fallible (`Box.create(…)?`), as everywhere else.

## 4. Consequences

- **Safety and ownership.** Nothing new: an owning async closure's environment is a box's contents, freed with the
  box; a call borrows the box for the task's duration, so it cannot be dropped or replaced while a task of it runs
  (B-rules). An `async fn` value holds no loans. A scoped capture stays N0332.
- **Threads.** `+ Send + Share` on the `dyn` type is required for a closure kept by a multi-worker server, as for
  `dyn Handler + Send + Share` today (§38.4): every capture `Send`, and a shared call only reads them.
- **Determinism.** Frame sizes come from the closed program, as for ADR 0036; `--explain-frames` names a call through
  a value and the bodies it took room for.
- **C backend.** One descriptor per async fn converted to a value; one table per owning closure body; an await
  through a value is an indirect start and resume, as through a `dyn` method.
- **Compatibility.** Programs that compile today are unchanged: every new form is an error today (N0298, N0342,
  N0100).
- **The port.** `route.get(path, Box.create(async move (ctx, request, exchange) => …)?)` and a scheduler of
  `Box<dyn async fn(borrow Application) -> …>` closures. The arguments are still the handler's fixed three; Laravel's
  `async || Json(…)`, with no parameters, also needs ADR 0376.

## 5. Testing

- run-pass: a named async fn as a value, called and awaited, in a field and a vector; an `async move` closure that
  captures a `String` and a `Vector`, called three times; a `dyn async mut fn` counter; a closure through `+ Send +
  Share` on `Async.runWorkers(4, …)`; a closure that awaits through a `dyn async fn` that may reach itself (stacked);
  each natively, with `--interp` and `--check-leaks`.
- check-fail: a closure that moves a capture out (N0251); a second call of a `dyn async mut fn` while one runs
  (N0241); a scoped capture (N0332); an `async move` outside `Box.create` (N0333); a call not awaited (N0342).
- The cancel sweep (`ceesafec test --sweep cancel`) over the run-pass programs: a cancelled call through a value
  drops its frame and not the closure.

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Add `async fn(…) -> R` values for named async fns and literals that capture nothing (§2.1)? Recommended: **yes**.
2. Add owning async closures, `Box<dyn async fn(…)>` from `Box.create(async move (…) => …)` (§2.2), as a `dyn` value
   with one async method? Recommended: **yes**.
3. Frames of calls through a value as for `dyn` async methods: room for the largest in the program, stacked when
   recursive (§2.1)? Recommended: **yes**; it reuses ADRs 0036 and 0056 as they are.
4. Leave borrowed async closures in fields (`borrow(r) async fn`) and sync capturing closures as they are (§2.3)?
   Recommended: **yes**, until a program needs them.

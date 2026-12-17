# ADR 0387 — Generic wrappers: bounds that name the struct's parameters; recursion through `@effectsOf` stacked

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "A generic method's bound can't name its struct's own type parameter:
  `R: RowOf<M>` in `ModelQuery<M>` is N0204" and "A generic handler wrapped around a boxed handler is instantiated
  without end (N0343)"). Two limits met by the port's wrappers; the first is a defect against the specification as
  written, the second lifts a rule ADR 0056 kept.
- Scope: type-system.md §20.1 (generic methods: their bounds), §40.1 and §32.5 (N0343), ADR 0056 §3.1; the checker's
  scope for a method's type parameters (`src/check/generics.cee`, `declare.cee`); the coroutine pass's cycle rule
  (the strongly connected components of the await graph, and which edges are stacked); `--explain-frames`;
  diagnostics.md (N0343's text); the corpus.

## 1. Context

### 1.1 A method's bound and its struct's parameter

1. `User.query().update(row)` should take only a `User`'s columns, checked at compile time:

   ```text
   struct ModelQuery<M: Model> {
       n: u32;
       fn update<R: RowOf<M>>(borrow this, row: R) -> u32 => 1;
   }
   error[N0204]: unknown type 'M'
   ```

   The same in an `impl<M: Model> ModelQuery<M> { … }` block (0.95.102, 2026-12-17).
2. type-system.md §20.1 says a generic method "sees the struct's parameters too", and a parameter's or result's type
   may name them (`map<U: Send>(r: Result<T, E>, …)`, ADR 0209). Only the method's own **bounds** are resolved
   without them. The port takes any `ModelRowValues`, and another model's row is an error when it runs.

### 1.2 N0343 through an `@effectsOf` instance

3. Each web route is wrapped in its session and cookies, and the wrapper runs the inner handler inside a task-local
   scope (ADR 0366). With the inner handler boxed, which another wrapper may be:

   ```text
   struct Wrap { inner: Box<dyn Handler>; }
   impl Handler for Wrap {
       async fn handle(borrow this) -> i32 => await MARK.scope(1, async () => await this.inner.handle());
   }
   error[N0343]: 'scope' is called with an async closure, so it runs as a task, but it calls itself with that closure:
                 its frame would contain itself (type-system.md §32.5, §40.1)
   ```

   (reduced from `src/web_request.cee`, 0.95.102). No generic code is needed: `TaskLocal.scope` is `@effectsOf` its
   closure, so with an async closure it runs as an async instance whose frame is laid out with the closure's
   (ADR 0037), and the closure awaits `dyn Handler.handle`, which may be `Wrap.handle` again.
4. ADR 0056 made every other await cycle legal in the hosted profile, by taking the frames of the edges inside a
   cycle from the task's frame stack, and kept N0343 "for an `@effectsOf` function's async instance calling itself
   with its closure, whose frame is laid out with the closure's".
5. The port holds the inner handler unboxed (`WebRoute<H>`), which works until a route's handler is itself boxed.

## 2. Decision

### 2.1 Bounds of a generic method see the struct's parameters

A generic method's or static function's own type parameters may be bounded by types that name the struct's (or
enum's, or the `impl` block's) type parameters: `fn update<R: RowOf<M>>(…)` in `ModelQuery<M>`. Checking (§20.3) is
as for any bound; an instance is checked at the struct's and the method's arguments together. This is §20.1's
existing sentence applied to bounds; the specification gains an example, the checker a scope.

### 2.2 Which edges of a cycle are stacked

In the coroutine pass's graph, an edge from an `@effectsOf` instance to its closure's body, and from the body back
into the instance's own frame, is **embedded** (the instance's layout contains the body's frame); every other edge
(a direct call, a call through `dyn` or, after ADR 0375, through a value) is **stackable**. In a strongly connected
component:

- every stackable edge is stacked (ADR 0056 §3.1), so its callee's frame comes from the task's stack;
- the component is accepted when every cycle in it has at least one stackable edge: a frame then never contains
  itself;
- **N0343 stays** only for a cycle made of embedded edges alone: an `@effectsOf` function that, through its own
  closure, calls itself with that same closure and nothing else in between. Its message names the cycle.

So §1.2's `Wrap` compiles: the edge from the closure's body to `dyn Handler.handle` is stacked. The freestanding
profile, which has no frame stack, keeps N0343 for every cycle, as today.

## 3. Alternatives considered

- **For §2.1: write the check in the method's body** (`R: ModelRowValues` and a run-time test). What the port does; it
  turns a type error into a failure when it runs.
- **For §2.2: `Async.boxed` at the inner call.** The sure fix today: an allocation per request per layer, which
  ADR 0056 removed for every other cycle.
- **For §2.2: stack the instance's own frame too.** It would also accept the pure embedded cycle, by laying out an
  `@effectsOf` instance's frame apart from its closure's. A larger change to ADR 0037's layout for a case no program
  has shown.

## 4. Consequences

- **Safety.** §2.1 checks more at compile time. §2.2 changes where frames live, not what runs: a stacked frame is
  placed once and never moves (§40.6), as ADR 0056 established.
- **Memory.** A request through two wrappers takes two stacked frames from the task's pooled chunks, which the
  executor reuses (ADR 0056 §3.2): no allocation in the steady state.
- **Determinism.** The components and the stacked edges are found from the program, in a fixed order;
  `--explain-frames` names each stacked edge.
- **Compatibility.** Both changes turn errors (N0204, N0343) into accepted programs.
- **Not known before a prototype.** ADR 0056 does not say why an instance's direct call of itself could not be
  stacked like any direct call; if the reason is only the closure's layout, the residual N0343 of §2.2 may shrink to
  nothing. The prototype of §2.2 is to find out and report it here, not to widen the decision silently.

## 5. Testing

- run-pass: `ModelQuery<User>.update(UserRow {})`; check-fail: `update(PostRow {})` (N0268, "does not implement
  `RowOf<User>`").
- run-pass: §1.2's `Wrap` around `Wrap` around a leaf, boxed, three deep, natively, with `--interp`, `--check-leaks`
  and `--sweep cancel`; `--explain-frames` showing the stacked edge.
- check-fail: an `@effectsOf` function that calls itself with its own closure and nothing between (N0343, unchanged);
  §1.2's program in the freestanding profile (N0343).

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Let a generic method's bounds name its struct's type parameters (§2.1)? Recommended: **yes** (a defect fix).
2. Stack the stackable edges of a cycle through an `@effectsOf` instance, keeping N0343 only for a cycle of embedded
   edges (§2.2)? Recommended: **yes**.

*Implementation note (2026-12-17).* §2.1: a struct's (or enum's) own generic methods declared their parameters'
bounds without the struct's parameters in scope; they now see them, as an `impl` block's and an interface's generic
methods already did (`src/check/structs.cee`). §2.2: the coroutine pass (`src/nir/coroutines.cee`) reports N0343 at
an async instance's await only when its callee reaches it again through embedded awaits alone (an instance's own
awaits, and a closure's call of the instance it is bound to); the other awaits of the cycle are stacked as before.
Type-system.md §20.1 and §40.1, diagnostics.md's N0343 row. Tests: run-pass adr0387-method-bounds-and-wrappers (two
nested `Wrap`s around a `Leaf`), check-fail adr0387-method-bounds (N0268); async-effects-of-instances keeps its
N0343.


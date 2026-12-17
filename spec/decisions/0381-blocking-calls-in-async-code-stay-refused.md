# ADR 0381 — Blocking calls in async code stay refused: the console, and `dyn` methods without an effect list

- Status: **Rejected** by the owner, 2026-12-17 (as recommended); asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md: "An async fn may not write to the console (N0295), and `Command.handle` is sync"
  and "An interface method called from an async fn counts as blocking unless the interface declares it `@effects()`
  (N0295), and each implementation repeats the annotation"). This ADR recommends **no change to the rule**, a sure fix
  for the `dyn` case, and a correction of the gap list.
- Scope, if accepted as recommended: diagnostics.md (N0295's fix at a `dyn` call); the checker's fix
  (`src/check/effects.cee`); the guide's async page (one paragraph on `AsyncConsole` and interface effect lists). No
  change to type-system.md §32 or §40.

## 1. Context

1. **The console.** `migrate` prints `Migrating x...` before each migration, as the migrator calls back. The command's
   `handle` is sync (the port's own `Command` interface, `src/console.cee`), so it runs the migrator with `Async.run`,
   and the migrator, being async, writes through `await Async.blocking(() => out.message(…))`. Written directly:

   ```text
   async fn migrate<M: Migration>(m: borrow M) { …; Console.writeLine(n); }
   error[N0295]: 'migrate' is an async fn, which must not block its thread (type-system.md §40.1), but this may
                 sleep: it does console I/O; a task writes to the console with 'AsyncConsole' (type-system.md §40.4)
   ```

2. **`dyn` methods.** The migrator holds `Box<dyn Migration>` and reads `name()` between awaits:

   ```text
   error[N0295]: … it calls 'dyn Migration.name', an interface method without @effects, which may do anything: if
                 no implementation may block or allocate, declare it '@effects() fn …' in the interface (§37.3)
   ```

   (both 0.95.102, 2026-12-17). Through a type parameter (`m: borrow M`, `M: Migration`) there is no error: the
   instance's own effects count (§37.3).
3. **"Each implementation repeats the annotation" is not so in 0.95.102.** An interface's list bounds every impl
   (§21.1, §37.3): with `@effects() fn name(borrow this) -> StringView;` in the interface and no annotation on the
   impl's method, the program checks, and an impl that writes to the console is N0295 at the impl ("'M1.name' is
   declared @effects(), but this may sleep"). The gap list can say so.
4. **Why the rule is there.** An async body forbids `sleep` (§32.3, ADR 0031 §3.2): one blocked task stalls every
   task of its thread. A console write blocks when the terminal, pipe or file behind it is slow or full; a `dyn` call
   without a list may do anything, and a library checked alone (ADR 0082's interface records) cannot know what a later
   program's impls do.

## 2. Decision (recommended)

1. **No change to N0295 for the console.** Async code writes with `AsyncConsole` (`writeLine`, `write`, and since
   ADR 0365 `writeErrorLine`), which waits without blocking the thread.
2. **No change for `dyn` calls.** A call through `dyn I` has `I`'s list, or `sleep` and `alloc` without one (§37.3).
3. **A sure fix at that N0295.** When the impls of `I.m` for the types coerced to `dyn I` in what is being checked
   (the set the `dyn` tables already list) have effects that an async body allows, `ceesafec fix` writes `@effects(…)`
   with those effects (often `@effects()`) on the interface's method. When one impl may sleep, the message names it, and
   there is no fix.
4. **The guide** says, on its async page, that an interface whose methods async code calls through `dyn` declares
   their effects once, in the interface, and that impls inherit the bound.

For the port (not the language): `Command.handle` can be an async interface method (§40.1 allows them, through `dyn`
since ADR 0036), and `Output` can write through `AsyncConsole`, so a command's progress lines need no
`Async.blocking`.

## 3. Alternatives considered

- **Let async code write to the console** (console output not counted as `sleep`). Rust's `println!` in async code
  does this, and a slow pipe then stalls every task on the thread with nothing to show why. CeeSafe states what code
  may block (§32.4); an exception for one kind of I/O weakens what the effect means everywhere.
- **Whole-program effects for `dyn` calls** (a `dyn I.m` call has the union of its impls' effects). The program is
  compiled whole for frames, but a library is checked alone from interface records (ADR 0082 §2.7): its async code
  would check or not depending on the program that uses it, and an impl added anywhere could break a library far
  away. The written list is the contract that makes the library's check stand on its own.
- **An inferred default list for interfaces** (the effects of the impls in the interface's own package). Correct only
  until another package implements it; then it is the same problem as the previous option.

## 4. Consequences

- Safety, ownership, determinism and the C backend: unchanged.
- One new sure fix (§2.3), whose result is checked like any written list: an impl added later that exceeds it is
  N0295 at that impl, where the author can see it.
- The gap list's row on repeated annotations can be closed as "not so"; the console row stays a library choice.

## 5. Testing

- check-fail with fixes: a `dyn` call from an async fn whose program has two effect-free impls (N0295, fix writes
  `@effects()`); one impl that writes to the console (N0295, no fix, the impl named); `ceesafec fix` then `check` on
  the first.
- run-pass: an interface method declared `@effects()` with unannotated impls, called through `dyn` from async code.

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Keep console I/O refused in async code (§2.1)? Recommended: **yes**.
2. Keep a `dyn` call's effects as its interface's list, not the program's impls (§2.2, §3)? Recommended: **yes**.
3. Add the sure fix of §2.3 at a `dyn` call's N0295? Recommended: **yes**; it is small.

The owner rejected the change to the rule and accepted §2.3's sure fix and §2.4's paragraph in the guide.

*Implementation note (2026-12-17).* §2.3's fix is on N0295 where an async fn or task calls the `dyn` method directly;
its edit is in the interface's file, which may be another file of the package than the call's (a diagnostic's fix
now names its file, `fixFile`; the language server offers a fix only in the file it is shown in). When an
implementation may sleep, the message ends "its implementation 'Loud.run' may sleep, so no list without sleep fits
it". tooling.md §5.2's table has the row; the guide's async page has §2.4's paragraph. Tests: check-fail and run-pass
adr0381-dyn-effects-*, a case in tools/fix_kinds_check.py.

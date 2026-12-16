# ADR 0367 — Setting, removing and listing environment variables

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/envtext`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for the
  owner are §6.
- Scope: lib/std/host.cee (`Environment.setVariable`, `removeVariable`, `variables`, `variablesOs`,
  `EnvironmentVariable`, `EnvironmentVariableOs`, `EnvironmentVariables`, `EnvironmentVariablesOs`; `variable`'s
  result type), runtime/hosted/ceesafe_rt_io.c (`ceesafe_host_env_set`, `_remove`, `_list`; the Windows table),
  runtime/hosted/ceesafe_rt_window.c (its own three changes of the environment go through them), rt.h, the
  interpreter (src/interpreter/io.cee), type-system.md §26.9, spec/api/std.md, guide/builtins.md and the corpus. No
  change to the language.

## 1. Context

1. The port's CEESAFE_GAPS.md: "`Environment` can read one variable but can't list them, and can't set one."
   Laravel's `Env` holds the whole process environment, and `Application::run` exports `.env` into it, so that
   libraries that read the environment themselves (a database driver's `PGPASSWORD`, `TZ`) see those variables. The
   port keeps `.env` inside its own `Env`; a library that calls `Environment.variable` does not see it.
2. And: "`Environment.variable(name)`'s result is tied to `name`'s region, though the text is static." Its signature,
   `fn variable(name: StringView) -> StringView?`, elides the result's region to `name`'s (§25.3), so a method that
   takes `this` and a name cannot return the value (N0245). The port reads `variableOs(…)`, whose result is
   `OsStringView<static>?`, then `toUtf8()`.
3. `variable` gives a view of getenv's text, which type-system.md §26.9 called static because "CeeSafe has no way to
   change the environment". A change must keep that true, or every view of a value a program holds is a use after
   free waiting for the next `setenv`.
4. In C, `setenv` is not thread-safe: glibc's takes a lock that `getenv` does not, and reallocates `environ` (freeing
   the old array) while another thread may walk it; musl and FreeBSD free a value they set before; and the C library
   itself calls `getenv` on any thread (the time zone's `TZ` in `localtime_r`, the resolver's `RES_OPTIONS`, locales).
   Rust 2024 made `std::env::set_var` `unsafe` for this reason. CeeSafe has no `unsafe` for a library call that is
   memory-safe when its implementation is careful, so the runtime must be that careful.

## 2. Decision

```ceesafe
Environment.setVariable("APP_ENV", "local")?;          // OsStringViews: literals and StringViews too
let mode = Environment.variable("APP_ENV") ?? "none";  // StringView<static>
Environment.removeVariable("APP_ENV")?;
for (v in Environment.variables()?) {                  // EnvironmentVariable<static>: name, value
    Console.writeLine($"{v.name}={v.value}");
}
```

### 2.1 `variable`'s result is static

`Environment.variable(name: StringView) -> StringView<static>?`, as `variableOs` already was. It is sound because no
text of the environment is ever freed or rewritten (§2.3). Every call that compiled compiles: a
`StringView<static>?` is a `StringView?` of any region.

### 2.2 The calls

- `Environment.setVariable(name: OsStringView, value: OsStringView) -> Result<void, IoError>` sets `name` to `value`
  for this process: `variable`, `variableOs` and the list give it from then on, C code's `getenv` sees it, and a child
  started afterwards (`Process.run`, `capture`, `spawn`, …) inherits it.
- `Environment.removeVariable(name: OsStringView) -> Result<void, IoError>` removes it; `Ok` if it was not set.
- A name is 1 to 4,095 bytes with no `=` and no zero byte, a value has no zero byte: `InvalidInput`, nothing
  changed. `OutOfMemory` when the runtime finds no memory, nothing changed.
- `Environment.variables() -> Result<EnvironmentVariables<static>, IoError>`: the variables as they are at the call,
  an iterator of `EnvironmentVariable<static> { name: StringView, value: StringView }`, each name once (the first of
  two entries with one name, as `getenv` finds it), in the system's order. A variable whose name or value is not UTF-8
  is left out. `Environment.variablesOs()` gives every variable, as `EnvironmentVariableOs<static>` of
  `OsStringView`s. `OutOfMemory` when the list cannot be made.
- On CosmoOS (no process environment) and in the interpreter (its environment is the compiler's, which stage 0
  builds without these calls) the four are `Unsupported`.

### 2.3 Nothing a reader holds is freed or rewritten

- **Texts.** Each `setVariable` makes a new `name=value` text (the C library's `malloc`, outside the program's
  allocator and its leak count), kept for the process's life. A view of a value set earlier, or of the environment
  the program started with, stays valid after the variable is set again or removed. On POSIX every text and every
  array the runtime makes is linked from a list of its own, so a leak checker (LeakSanitizer, Valgrind) finds them in
  use.
- **POSIX.** The first change copies `environ` into an array of the runtime's, with room to grow, and puts it in
  `environ` by one atomic (release) store. Setting a variable that is there stores the new entry's pointer in its slot,
  one atomic store; adding one stores it in the slot after the last, whose next slot is already the terminating
  `NULL`; when there is no room, or a variable is removed, a new array is made and stored the same way. An array the
  runtime replaces is never freed. So a thread that walks `environ` meanwhile, CeeSafe's or the C library's own
  `getenv`, sees the array before the change or after it, each complete, and every entry it reads is a text that is
  never freed. The runtime's own three changes of the environment (libdecor's plugin directory, `NO_AT_BRIDGE`, the
  consumed `XDG_ACTIVATION_TOKEN`, in ceesafe_rt_window.c) now go through the same functions instead of `setenv`
  and `unsetenv`.
- **Windows.** The runtime reads the environment once as UTF-16 (ADR 0257 §2.6) into its own table, which now keeps
  each variable's whole `name=value` in WTF-8 too (for the list). A change goes to the system
  (`SetEnvironmentVariableW`, which children inherit through `GetEnvironmentStringsW`) and to the table, under a lock
  that the table's readers take; texts are never freed. The C runtime's ANSI copy (`_environ`) is not changed, as it
  was not read before.
- **One change at a time.** Changes take a spin lock (`cee_env_lock`; the table's lock on Windows), held for a copy
  of the array at most.
- **The cost.** Every value set stays in memory, and every replaced array too (a geometric series: at most about
  twice the final array). A program that sets a variable in a loop keeps each value it set. Setting the environment
  is what a program does at start, a few dozen times.

### 2.4 Threads: what is covered and what is not

This was the question the gap asked to be answered honestly. The choice is the copy-on-write array of §2.3, not a lock
alone: a lock that CeeSafe's reads take would leave the C library's own `getenv` calls (on the resolver's thread, in
`localtime_r`) reading an array that glibc's `setenv` frees. With §2.3:

- CeeSafe's reads and the C library's reads on other threads are safe during a change: they never see freed memory
  or a torn entry.
- What is **not** covered: C code (a C library linked into the program, or a C library's own function) that itself
  calls `setenv`, `putenv`, `unsetenv` or `clearenv` on another thread while CeeSafe reads or changes the
  environment. No C library makes that safe; it is C code's hazard, as before, and the documentation says to set the
  environment at start, before the threads that read it.
- A program that reads a variable and then sets it from two threads is a race on its value, not on memory.

### 2.5 Where

Hosted, on Linux, macOS, FreeBSD, Android and Windows. CosmoOS's runtime has no process environment to list or change:
`Unsupported` (`EOPNOTSUPP` from the runtime).

## 3. Consequences

- Laravel's `Application::run` can export `.env` into the process (`Environment.setVariable` for each pair, at start),
  and a library that reads `Environment.variable` or C's `getenv` sees it; `Env` can list the environment.
- A method that takes `this` and a name returns `Environment.variable(name)`'s value directly.
- No program's C changes unless it calls the new functions; the runtime's environment functions are a little larger.
- On Windows, a variable set by C code with `SetEnvironmentVariableW` after the first read is still not seen by
  `variable` (as before): the table is read once.

## 4. Options not taken

- **A lock that only CeeSafe's reads take, with `setenv`.** Leaves the C library's reads on other threads to glibc's
  realloc, and musl's and FreeBSD's `setenv` free the value a `StringView<static>` points to: `variable`'s view would
  no longer be static.
- **Refusing changes once the program has started a thread** (`Unsupported` after `Thread.spawn` or the async
  executor's workers). Sound for the runtime's own threads, not for threads a C library starts, and it would refuse
  the change in every `async fn main`, whose executor has threads before user code runs.
- **`unsafe fn setVariable`, as Rust 2024.** CeeSafe's `unsafe` is for operations whose safety the caller must prove;
  here the runtime can make the change safe for every reader it can know of.
- **A `variable` that copies (`Result<String, …>`).** Every read would allocate, and `variable` would change type for
  every program.
- **An environment overlay inside CeeSafe** (set variables seen only by `Environment.variable`). C code and children
  would not see them, which is what the port needs.
- **Listing as a `Vector` or a `HashMap`.** An iterator of views copies nothing but the list of pointers, and a map
  is one line on top of it.

## 5. Tests

- Corpus `run-pass/adr0367-environment.cee`: a value returned from a method with `this` (N0245 before), set, set again
  (the first view still valid), listed as text and as OS strings, removed (and the first view still valid), invalid
  names and a zero byte refused with `InvalidInput`, 100 variables added (the array grows) and each found, and a child
  (`sh`) that sees a variable set before it started. Natively, with `--split` and `-Werror`, under ASan and UBSan with
  leak checks, and in the interpreter, which answers `Unsupported` and prints what a native run shows.
- `gcc` and `clang` with `-Wall -Wextra -Wcast-qual` on the runtime; the Windows branch is not built here (no
  MinGW): the release's Windows jobs build it.

## 6. Questions for the owner

1. Accept §2.3's cost, every value set kept for the process's life, for views that stay static? (Yes / no)
2. Leave the C library's own `setenv` on other threads as C code's hazard, documented (§2.4)? (Yes / no)
3. Should the interpreter keep its own changes, so that a program run with `--interp` sees what it set (not its
   children)? It answers `Unsupported` now. (Yes / no)

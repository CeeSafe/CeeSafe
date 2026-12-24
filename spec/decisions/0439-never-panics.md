# ADR 0439 — `@neverPanics`: a function the compiler shows cannot panic

- Status: **Accepted as recommended**, 2026-12-23 (the owner: "I accept ADR 0439 as recommended"): §8's five
  recommendations are the decisions. Phase 1 of `ASSURANCE_ROADMAP.md`. Built in §5's order; step 1 is §9, step 2 §10,
  step 3 §11, step 4 and the gate §12.
- Scope: type-system.md §32 (a new §32.6), §16 (`get` on slices), §28.1 (the attribute), §36.3 and §37.3 (function
  types and interface methods); optimisations.md §2 and §3, whose rules decide what counts; diagnostics.md (one new
  code); profiles.md §3.1, whose `@noPanic` this replaces; tooling.md §14 (`ceesafec audit`); threat-model.md §3; the
  effect checker, the interface records, lib/core and lib/std. A program that does not use the attribute does what it
  did, but for one case: §9, point 4.

## 1. Context

### 1.1 Why

A panic ends the process (type-system.md §14.5, OD-5). In a server one request's index out of bounds ends every
request's worker. Isolated tasks (ADR 0175) contain a panic at a cost. Where a function can be shown not to panic,
there is nothing to contain. Nothing says so today: a reader has to look at every call below it.

profiles.md §3.1 names a `@noPanic` attribute for the kernel profile, from before CeeSafe's own ADRs. It was never
built: ceesafec answers "unknown attribute" (N0290).

### 1.2 What exists

- **The effect checker** (`src/nir/effect_check.cee`) infers `sleep`, `alloc` and `suspend` over a package, follows
  calls, drops and closures, and explains a finding by its chain of calls (N0295). It already carries a fact no list
  names, `write` (ADR 0087 §2.5). "May panic" is one more fact on the same machinery.
- **The check analysis** (`src/backend/check_elimination.cee`) shows that some checks cannot fail, by rules the
  specification states (optimisations.md §2 and §3). Those rules are what a "cannot panic" needs.

### 1.3 What a trial showed

A throwaway checker, not kept, added the fact and applied §2.2's rules to what they can show today. It ran with
`check --whole-program` on 2026-12-23, macOS arm64, `main` at `4414cad7`. It counted C functions as not panicking,
as if §2.4's declarations were written, and did not follow closures handed to threads and tasks (§2.3). Functions are
instantiations, closures included; "the program" includes its dependencies, but not lib/.

| Program | Functions that cannot panic | If no index, slice or overflow could panic |
|---|---|---|
| ceesafec | 1,334 of 5,139 (26%) | 3,786 (74%) |
| httpserver at `13b69af` | 644 of 1,350 (48%) | 970 (72%) |
| RedisClient at `bd78e58` | 439 of 1,421 (31%) | 637 (45%) |
| json at `4cb2fed` | 73 of 393 (19%) | 113 (29%) |

1. **Indexes, slices and overflow are most of it.** Of ceesafec's own checks, 5,071 of 7,329 overflow checks are
   shown not to fail (69%), but only 1,386 of 11,130 index checks (12%). A program that wants the attribute needs an
   index that gives an optional; a slice has none.
2. **Much of the library already qualifies**: `Vector.push`, `pop`, `extend`, `clear`, `String.from`, `append`,
   `startsWith`, `StringView.fromUtf8`, `Box.create`, the `checked…` and `wrapping…` arithmetic, `for` over a slice,
   writing a number to the console, `File.open`.
3. **Common functions do not, though nothing known makes them panic**: `split`, `trim`, `contains`, `HashMap.get`
   and `put`, `sortBy`, and the formatting of a number. Their indexes are right for reasons the rules cannot follow,
   such as a hash masked to the table's size. Without an answer to this, `@neverPanics` is an attribute for
   arithmetic and little else (§2.5).
4. **Some panic by contract**: `RefCell.read` and `write` on a conflict, and `Mutex.lock` on a poisoned lock.
5. **The analysis is not free.** Emitting ceesafec's C takes 12.7 s of processor time, and 9.0 s with both
   eliminations off; `check`, which runs neither, takes 5.7 s. It must not run for a package that does not ask.

## 2. Proposal

### 2.1 The attribute

```ceesafe
@neverPanics
fn digit(b: u8) -> u32? {
    if (b < 48 || b > 57) {
        return null;
    }
    return (b - 48) as u32;    // cannot overflow: b is at least 48 here
}
```

`@neverPanics` on a function or method is a **bound**, as `@effects(…)` is: no operation its body performs, and nothing
it calls or drops, may panic. An operation that may is an error at that operation, with the chain of calls:

```text
parse.cee:14:12: error[N0374]: 'header' is @neverPanics, but this may panic: it calls 'digits', which indexes a slice
                 (parse.cee:31:9)
```

- It changes nothing at run time and removes no check. A function's behaviour is the same with it or without.
- It is separate from `@effects`. `@effects()` means "none of `sleep`, `alloc` and `suspend`" and keeps that meaning:
  naming `panic` there would break each such function that indexes a slice.
- It says nothing about callers, and a function without it is not checked.
- A **panic** here is CeeSafe's: what prints `ceesafe panic: …` or calls the panic hook. `Process.exit` is not one.

### 2.2 What may panic

| Operation | Does not count when |
|---|---|
| an index, `a[i]` | optimisations.md §2 shows `i < length` |
| a slice, `a[lo..hi]`, and `splitAt` | the same facts show `lo ≤ hi ≤ length`; for text, never but for §2.9's ASCII literals |
| copying a slice or an array of another length | the same facts show the lengths equal |
| integer `+`, `-`, `*` and negation | optimisations.md §3 shows that it cannot overflow |
| `/` and `%` | the divisor's lower bound (§3.2 there) is at least 1, or it is a constant that is neither 0 nor −1 |
| `<<` and `>>` | the amount's bounds lie from 0 to below the width |
| `truncate` of a float; `abs` of a signed integer | never: use `checkedTruncate`, `saturatingTruncate`, `unsignedAbs` |
| `e!`; the implicit `!` of `out-of-memory = "panic"` (ADR 0261) | never |
| `panic(…)`, `assert(…)` | never |
| a conversion to `usize` or `isize` | the target is 64-bit, or the value fits by its bounds (ADR 0192) |
| any other built-in operation type-system.md says panics | its section says when, or never |

- **The rule is the specification's, not the optimiser's.** What counts is what optimisations.md's rules show, applied
  to the function as it was checked, before closures are specialised or temporaries forwarded. `--no-bce`, `--no-oce`,
  `-g` and the C compiler change nothing. A check that only the C compiler removes counts.
- **So those rules become part of what a program relies on.** Adding one lets more functions pass. Weakening one, or
  its budget (§2.5 there), would reject programs, and is a source change to be treated as one.
- **Three questions are new** for those facts: a slice's range, a divisor, a shift's amount. The facts are the same.
  Whether the C then leaves out those checks too is a separate change.
- **`debugAssert` does not count**: release builds leave it out. So a debug build, the interpreter and
  `ceesafec test` may stop in one, which is its purpose.

### 2.3 Calls

- **In the same package**, a function is inferred, as effects are: it needs no attribute to be called.
- **Another package's function, lib/'s among them, may panic unless it is declared `@neverPanics`.** This differs from
  effects, whose inferred lists cross packages. A library that adds an index to an unmarked function would otherwise
  break its users, with nothing in the library to say it had promised anything. It also keeps the cost where it is
  asked for (§1.3, 5): an interface record holds the attribute and no new inferred fact.
- **Generic functions.** The bound is on the function's own operations. What it does through a type parameter (an
  interface's method, dropping a `T`) belongs to the instantiation: `HashMap<K, V>.get` keeps its promise for a `K`
  whose `hash` cannot panic. For another `K` the library is not in error; a `@neverPanics` caller is, and the chain
  names `K`'s method.
- **Closures.** A call through an `@effectsOf` parameter is the caller's (type-system.md §32.5), so `sortBy` can be
  `@neverPanics` and a call of it depends on the closure given. A call through any other closure, function value,
  function pointer or `dyn` method may panic unless its type says otherwise (§2.6).
- **Work handed to another thread or task counts**: the closure given to `Thread.spawn`, `Thread.both`, `Async.blocking`,
  a scope or a task set is taken as called there, since its panic ends the same process. An isolated task's does not
  (ADR 0175).
- **`await` and `Async.run`.** On an async function the bound covers its body and what it awaits. `Async.run` may panic:
  it stops a program whose every task is parked.
- **Drops count**, as for effects.

### 2.4 C functions

A C function may panic unless it is declared `@neverPanics`, since it may call back into CeeSafe code that does. The
declaration is trusted, as `@effects` is (R-2). It says nothing about C's own `abort`. lib/'s declarations get it where
it is true.

### 2.5 `get`, and a claim the compiler does not check

**`get`.** `s.get(i)` on a slice, an array, a `Vector<T>` and `v.get(i)` on a `StringView`'s bytes give `borrow T?`
(`u8?` for bytes), `null` past the end; `getMut(i)` a `(borrow mut T)?`; `s.range(lo, hi)` a `Slice<T>?`. The names are
`HashMap`'s and `SlotMap`'s. With them `match`, `??` and `?`-style code replaces `[]` where a wrong index is possible.

**A trusted claim.** For the code of §1.3's point 3:

```ceesafe
/// The slot of `hash`.
/// Never panics: `mask` is the table's length less one, set in `resize` and nowhere else.
@neverPanics(trusted)
fn slot(borrow this, hash: u64) -> borrow Slot<K, V> { … }
```

- The body is not checked against the bound; callers take the function as one that cannot panic.
- The doc comment must have a `Never panics:` line, as `unsafe` must have its `Safety:` line (N0283).
- **It costs no memory safety.** Every check stays. If the claim is wrong the program panics, as it would have.
- `ceesafec audit` counts such functions and `--list` shows each with its line; `tools/trust_count.py` counts lib/'s, and
  threat-model.md §3.1 has the number.

lib/ uses `get` and the rules first and a claim last: each claim is a line a reviewer reads.

### 2.6 Types and interfaces

`@neverPanics` may stand before `fn` in a function type, beside an effect list, and on an interface's method:

```ceesafe
interface Codec { @neverPanics fn decode(borrow this, bytes: Slice<u8>) -> Result<u32, DecodeError>; }
fn each(values: Slice<u32>, f: borrow @neverPanics fn(u32) -> void) { … }
```

A named function, a closure literal and an `impl`'s method are held to it as they are to an effect list (§36.3, §37.3).
A type with it converts to the same type without it, never the reverse.

### 2.7 What it does not promise

The guide and threat-model.md say this beside the attribute. A `@neverPanics` function can still be ended by:

- a stack overflow, or the system ending the process for memory;
- the runtime's own stops: an executor that cannot allocate its bookkeeping or a task's stacked frame (ADR 0056), a
  host's allocator that breaks its contract (ADR 0088);
- a bound its caller put on it: `Async.runBound` (ADR 0186);
- a panic on another thread that it did not start;
- a false claim: `@neverPanics(trusted)`, or `@neverPanics` on a C function.

It does not promise that the function ends, or that its result is right.

## 3. What it costs

- **A package without the attribute pays nothing.** The analysis runs for a `@neverPanics` function and for the
  functions of the package it reaches, and for nothing else.
- lib/ is checked when the compiler's own suite runs, not in each program.
- In the compiler: the fact and its operations beside the effect checker's, one question more for each of ranges,
  divisors and shifts, the attribute in the parser's existing attribute list, and the records. No change to the C.

## 4. Alternatives

- **`panic` as a fourth effect in `@effects`.** One mechanism, but every `@effects()` function that indexes a slice
  would become an error, in lib/, the kernel library and users' code.
- **No index counts as safe but one the reader can see**: a constant into an array, a `for` variable over
  `0..v.length`. A shorter rule. It would refuse much that §3's rules show, and the longer rule is already written.
- **Infer across packages, as effects do.** Less to write in libraries. An unmarked function's inner change would then
  break its users (§2.3).
- **No trusted claim.** Purer, and `HashMap`, `split` and number formatting would be out of reach, or rewritten to
  return a wrong answer where they now panic. A wrong answer is worse than a panic.
- **Catching panics** in place of excluding them. ADR 0175 is that, for a task.
- **A lint that lists panic sites** (profiles.md §3.1's `kernel-panic-sites`). It reports and promises nothing. The
  chain of N0374 gives the same list for the functions that matter.

## 5. Order of work

1. The fact, the attribute on functions, methods and C functions, N0374, `get`, `getMut` and `range`. The corpus's cases.
2. The trusted claim, with `audit` and `trust_count`; lib/core and lib/std marked, §1.3's point 3 first.
3. Function types and interface methods (§2.6).
4. The guide's page: `?` for `!`, `get` for `[]`, `checkedAdd` or a tested bound for `+`, and §2.7's list.

Each step can be released. After step 1 alone few functions that use the library can carry the attribute.

## 6. Tests

- **Corpus, `check-fail`**: one program for each row of §2.2, each kind of call in §2.3, a C function without the
  declaration, a claim without its line. **`check-pass`**: the exempt form of each row, a generic function with a
  type argument that qualifies.
- **Against another oracle**: `run-pass` and `run-fail` give one. Every `run-fail` program panics; with `@neverPanics`
  written on its `main`, each must be N0374, but for those that stop in a `debugAssert` or in a way §2.7 lists, which
  the script names one by one. A Python script writes the attribute and asks. It needs no list of what panics, so it
  finds a row §2.2 has forgotten.
- **The same answer everywhere**: with and without `--no-bce`, `--no-oce` and `-g`, and with a dependency read from its
  record or checked with the program.
- **One real use**: `CeeSafeLibs/json`'s parser or httpserver's static file handler carries the attribute.
- **The cost**: `check` of ceesafec takes the same time as before, to within the machine's noise.

## 7. Changes to the specification when accepted

type-system.md gains §32.6 with §2's rules, and `get`, `getMut` and `range` in §16; optimisations.md says its rules now
decide which programs are accepted; profiles.md §3.1 names `@neverPanics` in place of `@noPanic`; diagnostics.md gains
N0374, or the first free code then.

## 8. Questions for the owner

1. **A trusted claim (§2.5), for any package?** *Recommended:* yes, with its line required and `audit` listing it. The
   alternative is lib/ only, which leaves a package with a hash table of its own no way through.
2. **Another package's function counts as able to panic unless it is declared (§2.3)?** *Recommended:* yes. It is
   stricter than effects, and it makes the promise the library's to give.
3. **A C function too (§2.4)?** *Recommended:* yes. The other choice is shorter for bindings, and silently wrong for a
   C function that calls back.
4. **Function types and interface methods in the first release, or later?** *Recommended:* later, step 3: `@effectsOf`
   covers most closures, and nothing in steps 1 and 2 depends on them.
5. **The names `get`, `getMut` and `range`?** *Recommended:* yes, the first two as `HashMap` has them.

## 9. Step 1 as built

What building it settled, or changed in the text above:

1. **`@neverPanics` may stand before a `drop` block**, which had no attributes. Without it no type of another package
   that has a destructor could be dropped in a `@neverPanics` function, since §2.3 asks for a declaration and there was
   nowhere to write one. No other attribute is allowed there (N0290).
2. **`o ?? x` and `o == p` do not count**, although the compiler makes each with an unwrap: it comes after a null test of
   its own. The lowering marks those unwraps; no analysis decides it.
3. **A generic function of another package that declares the bound** is not looked into again, except for what its type
   arguments bring: the calls made through a type parameter, and the drops.
4. **The new names win.** A plain call `v.get(i)`, `v.getMut(i)` or `v.range(a, b)` on a slice, an array, a vector or a
   text now means the built-in one where a program's own interface gave that type a method of the same name, as for
   every built-in name. The qualified call still reaches the program's.
5. **The library's own bounds** are checked by `check --library-diagnostics`, which the contract suite runs, and not
   in each program that uses the library.
6. **The oracle of §6 is stronger**: 52 of the 71 `run-fail` programs it covers name the line that panics. With the attribute on
   the function that holds that line, N0374 must be on that line (`tools/never_panics_check.py`). The one program left out stops in a
   `debugAssert`.
7. **Interface methods** refused the attribute (N0290) until step 3 (§11). An `impl`'s method may have it.

## 10. Step 2 as built

`@neverPanics(trusted)`, its place in `ceesafec audit` and `tools/trust_count.py`, and the attribute on lib/core and
lib/std: 1,049 functions, methods and `drop` blocks that the compiler checks, 105 claims, and 275 C functions.

1. **Code first, a claim last (§2.5).** Reading what each claim would have to be true for found calls that did panic
   although nothing said so. They were changed, not claimed: a radix of 0 or 1 in a `FormatSpec`, which divided by zero,
   and one above 36; a float's width other than 32 or 64; counts of characters above 2^32 in padding; `parseF64` with
   more than 2^31 zeros before its digits. No hole or literal a program writes gave the first two. Elsewhere, a few
   functions were written so that the rules can follow them (`Hasher`, `OsString`, `VectorBytes.push…`), without a claim.
2. **A claim is on the smallest function whose reason is local.** The public function above it has the plain attribute,
   which the compiler checks. Its text is what a reviewer reads; `ceesafec audit --list lib/core/*.cee` prints all.
3. **A claim covers the functions of its package that it calls** (type-system.md §32.6). Only an interface's method can
   come through a type argument, so any other call in a claimed or declared generic function is its author's. Step 1
   took a library function's call of a helper without the attribute, seen from another package, for one of another's:
   dropping a `MutexGuard` was N0374.
4. **A check made at the call is one operation, not two.** `v.insert`, `v.remove`, `v.swapRemove` and a `RefCell`'s
   `read`, `write`, `replace` and `take` are checked where they are called (ADR 0075, ADR 0084); step 1 reported the
   call as well.
5. **C functions.** `tools/runtime_panics_check.py` reads the runtime's C and fails if a function lib/ declares
   `@neverPanics` reaches a panic, a stop of the process or a call through a pointer. It is part of the contract suite.
   Nine functions have such a way and no attribute: eight of `HostMapping`'s, which check their range, and the poisoned
   lock's panic. So have those of `Secrets`, which call the system through pointers, and `ceesafe_signal_subscribe`,
   which starts a thread.
6. **Without the attribute**, so that a `@neverPanics` function cannot call them:

   | What | Why |
   |---|---|
   | `ByteOrder`'s reads and writes at an offset, `splitAt`, `copyWithin`, `v.remove`, `RefCell.read`, `Mutex.lock`, `HashMap.keyAt` and their like | they panic by what they document |
   | `Date` and `DateTime` arithmetic, and what shows or parses them; `UnixTime` with an offset | a sum may pass the type's range |
   | `OrderedMap.put` and `remove` | a `compareKey` that contradicts itself can lead them past a leaf |
   | `BufferedReader`, `AsyncBufferedReader`, `Streams.copy` | a `Reader` may say it read more than it was asked to |
   | `IoParts.totalLength`, `writeAllVectored`, `sendMsg` | on a 32-bit target the sum of the parts can overflow |
   | compression, AES, ChaCha20-Poly1305, PBKDF2 | not read closely enough to claim |
   | the iterator chains (`filter`, `map`, `any`, `fold`), a `$"…"` given to a function of the program's own (one written to `Console` or `String.format` qualifies), `TextView`'s defaults | they call through a field, `dyn` or an interface's method, which a program may give (§11, 6) |
   | the files for devices and desktops (`usb`, `window`, `bluetooth`, `notifications` and the rest) | not looked at |

   Adding the attribute later breaks nobody; taking it away does.

## 11. Step 3 as built

`@neverPanics` before `fn` in a function type and on an interface's method (type-system.md §36.3, §37.3).

1. **It is part of the type, beside the effects and not among them.** A type without it is what it was: the same type,
   the same name in a message and in C. So nothing changes in a program that does not write it.
2. **What is held to it, and where.** A closure literal in its body; an impl's method and an interface's default in
   theirs; a named function where it is given, as a call of it there would be.
3. **An instance is looked at too.** Without a type, what a type argument brings is found by the caller, who knows which
   function it calls (§2.4). Through a type nobody does. So an instance that is held to the bound by a type is looked at by
   itself, for what its type arguments bring, and reported where the program made it. That place is never in the
   library, whose findings are not shown: then it is the declaration of the type argument.
4. **`@effectsOf`** leaves what a parameter does to the caller (§2.3), and a caller through a type does not know. A
   function with such a parameter can be given as a type that has the bound only if the parameter's type has it too.
5. **Faults of steps 1 and 2 found here and fixed**, with cases; no release has them. Two let a panic past the bound: a
   generic function called with `dyn I` as its type argument hid the call through `dyn`, and one whose type argument
   takes the method from its interface's default hid what that default does. One refused what is safe: `==` on a type
   with `@derive(Equal)` that has an optional field, or that another package declares. What `@derive` writes is now
   looked into in every package, and its own `!`, which is after a null test, does not count. An interface record
   (tooling.md §4.4.1) therefore leaves those bodies to the check of whoever depends on the package.
6. **The library.** `Any.typeId` has it, and with it `Downcast`: only lib/core implements `Any` (N0411). No other
   interface of the library has it, since a program's own `Reader`, `Display`, `Iterator` or `TextView` may panic today.
   The iterator chains keep a closure of a type without it, and stay without the attribute.
7. **`dyn fn` types do not convert**, with the bound to without it, as they do not between effect lists (§36.3). §2.6 says a
   type converts to the same one without it; that holds for `fn` and for `borrow fn`.

## 12. Step 4 and the gate

The guide's text is a section of guide/errors.md, not a page of its own: it is about what a function does with an error
it did not expect, and it names what to write instead, how to give a type the bound, how to claim, and §2.7's list.

Phase 1's gate asks for a real handler that carries the bound. `Json.parse` of the package json (CeeSafeLibs) does in a copy,
with the bound on `parse` and `parseWith`, 154 lines added and 107 taken away in three files, and one claim: cutting the
text between two positions the parser was at. Its 48 tests pass, the JSONTestSuite among them; on 120,339 inputs made by changing those, the old
and the new parser print the same, the place of every error too, and take the same time on a file of 2.7 MB. The copy is
not pushed: the package can only use the attribute once a release has it.

What it showed, for later decisions:

1. **A field's length is not tracked** (optimisations.md §2.3). `if (at < this.slots.length) this.slots[at]` is N0374 in a
   method, and so is `for (i in 0..this.v.length) this.v[i]`; with the vector's view in a local both are accepted. It is
   what a method meets first. A rule for the length of a field behind a shared borrow would also remove those checks
   from every program.
2. **Text has no `range`** (type-system.md §16.5 has it for slices and vectors): a checked `s[a..b]` of a `StringView`
   that gives null off a character boundary. Without it the parser needs its one claim.
3. **`get` on a slice lends the element**, so `s.get(i) ?? 0` does not type-check where text's `get` does.

### 12.1 Found later: adopted methods

A type's own method that an impl adopts (ADR 0349) was not held to the interface's `@neverPanics`, so a call through `dyn` or
a bound could panic in a function that may not; and one reached through a generic function's type argument was taken for
that function's own call. `never_panics_check` found the first when a program of ADR 0440 came to the corpus. The effect
list had the same gap since ADR 0349 (0.95.89): an `@effects()` method of an interface could sleep. `adopted_bounds.cee` checks
both at the impl (`check-fail/adr0349-adopted-bounds.cee`). A program that relied on it is now refused.

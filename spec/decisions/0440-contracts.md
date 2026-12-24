# ADR 0440 — Contracts: `requires`, `ensures` and invariants, checked while tests run

- Status: **Accepted as recommended**, 2026-12-24 (the owner: "I accept ADR 0440 as recommended"): §7's six
  recommendations are the decisions. Phase 2 of `ASSURANCE_ROADMAP.md`, its parts 2a, 2b and 2c. Built in §5's order.
- Scope: grammar.md (clauses on functions and structs), type-system.md (a new §44; §32.6, §37.3), optimisations.md §2
  and §3, tooling.md §3 and §4.1 (when checks run; a manifest key), diagnostics.md, the interface records, `ceesafec
  doc` and the MCP tools, the formatter and the tree-sitter grammar. A program without a clause does what it did.

## 1. Context

1. **Conditions are prose today.** At least 49 doc comments in lib/core and lib/std say "Panics if …", "Panics unless …"
   or the like: `readLE` past the end, `Date.plusDays` outside the years. No tool reads them. `ceesafec doc` prints
   them as text, a call that breaks one is found at run time, and the panic names a line in the library.
2. **What exists.** `debugAssert` (type-system.md §8) checks a condition in tests, `-g` builds and the interpreter,
   refuses one that changes anything (N0360), and is not compiled into a release build. `@tracksCaller` (§43.5) gives
   a function its caller's location. The facts of optimisations.md §2 and §3 show some conditions, and since ADR 0439
   they also decide what is accepted.
3. **What Rattle does.** Its contracts are propositions that a prover discharges. CeeSafe has no prover, and this ADR
   does not add one. It takes the part that needs none: the condition is written where callers read it, tests check
   it, and what the existing rules can show is shown.

## 2. Proposal

### 2.1 `requires` and `ensures`

```ceesafe
public struct Ring {
    items: Vector<u32>;
    head: usize;

    /// The element `at` places after the first.
    public fn at(borrow this, at: usize) -> u32
        requires (at < this.length())
        ensures (result == this.items[this.place(at)])
    {
        return this.items[this.place(at)];
    }
}
```

- Clauses stand after the result type and before the body or `;`, any number of each, `requires` first. Each takes a
  `bool` and may take a message: `requires (at < this.length(), "past the last element")`.
- `requires`, `ensures`, `invariant`, `result` and `old` are contextual, like `drop` and `where`: a program that has
  something called `result` keeps it. In an `ensures`, `result` is the returned value; where a parameter has that
  name, the clause is an error that says so.
- **`old(e)`** in an `ensures` is `e` as it was at entry. `e` is of a Copy type that holds no loans.
- **A condition is held to `debugAssert`'s rules** (N0360): it changes nothing, does no I/O, calls no C.
- It sees the parameters, `this` and what the function's own file sees. A `requires` of a `public` function may name
  only what its callers can: a public item, or a private one of the package if the function is not exported from it.
  Otherwise a caller could not know what it must keep.
- Not on `@export`, `@callback` and `extern` functions, and not on `main`: C does not check them, and nobody calls
  `main`.

### 2.2 When they run

| Build | `requires` | `ensures`, `invariant` |
|---|---|---|
| `ceesafec test`, `run --interp`, `build -g` | checked | checked |
| `build` | checked only with `contracts = "requires"` in the root's `[package]` | not compiled |

- The switch is `debugAssert`'s: `--debug-assertions` and `--no-debug-assertions` turn both columns on and off. There
  is one new key and no new flag. The key is the root package's, and it covers its dependencies.
- **A `requires` that fails is the caller's fault and is reported there**: `src/main.cee:12: ring.at requires at <
  this.length()`. It is checked in the function, whose caller's location comes as `@tracksCaller`'s does; so the
  location costs a hidden argument in the builds that check, and in no other.
- An `ensures` that fails names the function. It is checked at each `return`, before what the function owns is
  dropped.
- An `async fn`'s `requires` is checked when it is called and not when it is first awaited.

### 2.3 Interfaces

An interface's method may have clauses. They hold for every impl: a caller through `dyn` or a bound knows only the
interface's. An impl's method may add an `ensures`. It may not add a `requires`, which a caller through the interface
could not know (a new error, with the interface's method as its note).

### 2.4 Invariants

```ceesafe
struct Ring {
    items: Vector<u32>;
    head: usize;

    invariant (this.head <= this.items.length);
}
```

It is checked where a method that has `borrow mut this` returns, and where a function of the struct returns a value of
its type. A method called from inside another is checked like any other: so a method that breaks the invariant for a
while does it in one body, or through functions that take the fields. A field changed from outside the struct's
methods, by code in the same package, is not seen until the next such return. The guide says so: an invariant belongs
on private fields.

### 2.5 What is shown, not run

1. **A condition that is false for constants is an error.** Where a call's arguments are constants and the constant
   evaluator gives `false`, the call is refused; tests need not reach it.
2. **`@neverPanics`** (ADR 0439). In such a function a call of one with a `requires` is N0374 unless the facts of
   optimisations.md §2 and §3 show the condition. That holds in every build, checked or not, so the build does not
   decide what is accepted. In exchange the body of a `@neverPanics` function may use its own `requires` as a fact:
   `requires (at < items.length)` makes `items[at]` accepted there. The promise then reads: it does not panic if what
   it requires holds. `ensures` and `invariant` do not count, as `debugAssert` does not.
3. **A check is removed only where the condition was checked.** The roadmap's sketch lets a function assume its
   `requires` and drop its own bounds check. In a build that does not check the `requires`, a wrong call would then
   read out of bounds, in safe code. So the facts of a `requires` go to the check elimination only in builds that
   compile the check in. Everywhere else every bounds and overflow check stays.

Point 3 is the rule this ADR must not get wrong: **no clause is ever trusted for memory safety.**

### 2.6 Where they show

`ceesafec doc` prints them in the signature, and so do hover in the language server and the MCP tool `ceesafe_api`.
They are part of the interface record: a dependent's check reads them.

## 3. What it costs

- **To write:** nothing where it is not used.
- **At run time:** nothing in a release build without the key. With `contracts = "requires"` a comparison and a hidden
  argument for each such function; measured on lib's own functions before the key is recommended to anybody.
- **In the compiler:** the clauses are statements at the function's entry and returns, made before NIR, so the C
  backend and the interpreter need no new form. `old` needs a hidden local. The hidden location exists.
- **For the library:** lib/core's `Vector`, `Slice` and `String` say in clauses what they say in prose. Their built-in
  checks stay.

## 4. Alternatives

- **Attributes** (`@requires("at < length")`). An attribute holds names and literals, not expressions, and text in
  quotes is checked by nobody.
- **More `debugAssert`.** It says the same inside the body, where a caller, the documentation and `@neverPanics` do
  not see it.
- **A prover, or an SMT solver.** Not taken (`ASSURANCE_ROADMAP.md`): a version's timeout would decide what compiles.
- **Checking every `requires` in release builds by default.** A program's speed would change with a dependency's
  clauses. The key asks for it.
- **Letting a clause be `@neverPanics(trusted)`'s reason.** Attractive, and later: a claim is prose until its reason
  can be a condition.

## 5. Order of work

1. `requires` and `ensures` on functions and methods, `old`, the caller's location, `contracts` in the manifest;
   `doc`, the formatter, both grammars.
2. Interfaces (§2.3) and invariants (§2.4).
3. What is shown: constants, `@neverPanics`, and the facts in builds that check (§2.5).
4. lib/core's `Vector`, `Slice` and `String`; the guide; the contract suite runs lib's tests with contracts on.

Each step can be released. The spike of 2d, a model checker over the generated C, is not part of this ADR.

## 6. Tests

- **Corpus**: parse, `check-fail` for each rule of §2.1 and §2.3, `run-pass` and `run-fail` with the caller's place in
  the message, and the same programs with `--no-debug-assertions`, whose C has no trace of a clause.
- **Memory safety of §2.5, 3**: for each `requires` that removes a check in a checking build, the same program without
  contracts, called wrongly, must panic at the index. A mutation that feeds the fact to the other build must fail it.
- **Oracle**: programs with one wrong call each, whose expected place is written by hand.
- **Packages**: a dependency's clauses with and without its interface record, and with `--whole-program`.

## 7. Questions for the owner

1. **The form**: clauses after the signature (§2.1), or an attribute? *Recommended:* clauses.
2. **Release builds**: no checks unless `contracts = "requires"` (§2.2), or `requires` always checked? *Recommended:*
   none unless asked. No check that memory safety rests on is ever a clause's.
3. **`@neverPanics` and `requires`** (§2.5, 2): must a caller show the condition, or does it not count, like
   `debugAssert`? *Recommended:* it must be shown; the attribute would otherwise promise less than it says.
4. **Invariants**: now, as step 2, or after `requires` has been used for a while? *Recommended:* now. They are small
   once §2.1 exists.
5. **May an impl add a `requires`?** *Recommended:* no.
6. **First, two gaps of ADR 0439 §12?** The length of a field is not tracked, and text has no `range`. The first
   decides how much §2.5, 2 can show, since a method's condition is nearly always about `this`. *Recommended:* yes,
   both, as a small ADR of their own before step 3.

## 8. Step 1 as built

`requires` and `ensures` on functions and methods, `result` and `old`, the caller's place, and the manifest's key.
type-system.md §44 is the rule. What the proposal left open, or said otherwise:

1. **`old` is kept after the `requires` are checked**, so that `old(this.items[at])` may rely on them. It sees the
   parameters alone.
2. **An async function checks its `requires` when its task starts.** §2.2 says "when it is called and not when it is
   first awaited". A call runs nothing until it is awaited, run or spawned, and is no value that could be kept
   (type-system.md §40.1), so the two are one moment.
3. **The message is a string literal**, since it is part of the signature.
4. **`@neverPanics`**: of §2.5's second point, the refusal is built, and what the facts show is step 3's. Until then
   each call of a function with a `requires` is refused there. No library function has one yet, so nobody loses a call.
5. **§2.5's third point holds by construction**: a clause is checked in blocks of its own that a build leaves out, so
   nothing after them learns from it. The test for it is `run-fail/adr0440-off-index.cee`. (Since step 3 a build that
   checks each `requires` does learn: §11.)
6. **`@test` and `@constant` functions** take no clause either.
7. **Found on the way**: with `-g`, two `debugAssert`s in a row in an async function gave C that did not compile, since
   a label shared a line with `#if`. Fixed (`run-pass/debug-assert-async.cee`).
8. **A type's own method that an impl adopts** (ADR 0349) may not have a `requires` either: N0375 at the impl. The same
   gap was there for `@tracksCaller` (ADR 0389): through `dyn`, such a method gave C that did not compile, and line 0 in
   the interpreter. It is N0290 at the impl now (`check-fail/adr0389-adopted.cee`).

## 9. Step 2 as built: interfaces

type-system.md §44.5 is the rule.

1. **A shell checks them.** A failure's place is in the file of the function that fails, so the interface's clauses are not
   copied into the impl's method. Each type that implements the interface gets a function of its own for such a method,
   declared from the interface's signature as an inherited default is, whose body calls the impl's method. A call finds
   the shell. Only builds that check have shells: a release build's C is what it was without the clauses.
2. **`check` works as a build that checks**, and so do the editor and the MCP tools: a clause is looked at for each type.
   A release build does not look at a clause for a type, which it does not run either.
3. **An adopted method** (ADR 0349) called on a value checks only its own clauses. §2.3 does not say; its interface's
   would hold for one caller and not for another only by which file has the empty impl.

## 10. Step 2 as built: invariants

type-system.md §44.6 is the rule.

1. **A function of its own computes each.** It takes `borrow this` and is declared with the struct's drop block, so a
   method's parameters hide nothing in the condition, and what is wrong with it is reported once. Each function that is
   held to it calls it where its `ensures` are checked.
2. **The panic names the function that broke it**, at that function's name, and shows the condition. A place in the
   invariant would not say who is at fault.
3. **An optional or a `Result` of the struct is checked too.** §2.4 says "a value of its type"; most functions that make
   one here allocate and return a `Result`, so without that the rule would miss them.
4. **A method that returns a loan that can write is not checked.** The loan keeps `this` from being read, and the caller
   may change it after the return.
5. **An invariant cannot call what it is checked after**, a function that returns the struct: N0375, where the check
   would call itself until the stack ends. One reached through another function is not found.

## 11. Step 3 as built: what is shown

type-system.md §44.4 is the rule (`src/backend/clause_proofs.cee`), 2026-12-24.

1. **A clause is followed, not matched.** Its blocks in the callee's NIR are put into the caller's terms once, then walked
   with the facts before each call. A branch that the facts decide goes one way, another both. So `&&`, `||`, `!` and `if`
   needed no rules, and the caller's test may be in another form.
2. **A clause may itself panic**, `at + n <= length`, and then the call does: each step on a way must be shown too, unless the
   caller has computed the same. `(a as u64) + 1` and `a + 1` are two such steps, told apart by their type.
3. **The function's own clause is taken as held by the same walk**, in `@neverPanics` only. The C's check elimination does
   not use the walk: in a build that checks each `requires` the way past the check, which is not in that build's C, is no
   way for it, and everything else is as it was. `locatesRequires` answers both what the C has and what is assumed.
4. **More is shown than ADR 0441 had**, for `@neverPanics` alone, since conditions of methods are written so: a `bool` field,
   a `=> e` function that returns a comparison, and `length != 0` for index 0.
5. **N0376 has constants only**, as §2.5 says. The walk could refuse more: two arguments that are the same value, or a
   clause that is false for every value of its type. It was built so first; a call behind a test is then an error for
   what the callee, not the call, has wrong.
6. **Not shown**: clauses of an interface's method and of an `async` function. An interface's clauses stand in a shell that only
   a build that checks has, and what is accepted must not depend on that.
7. **What tested it.** Hand-marked programs (`check-fail/adr0440-shown*.cee`), the package fixture `call-terms` cold, with
   records and whole, and `tools/clauses_fuzz.py`. Eight mistakes were planted: the fuzzer found four of them within 16 programs,
   the marked files the other four, three of these only after a case was added for them.
8. **It found two mistakes of the compiler's own**, which are fixed apart from this: an `if` or a block as a later operand
   that changes what an earlier one read was not seen (`intermediate-representation.md`), so that `v[i] = if (c) { v = …; 7 }
   else 8;` could write outside the vector; and a dependency's generic `@neverPanics` function that calls a private one was
   refused when its record was used.
9. **An `ensures` does not count** (§2.5, 2), and that is felt: after a method that takes `borrow mut this` every fact about its
   fields has ended, so `this.put(a, y); this.put(b, x);` shows only the first. A test between them is needed.

## 12. Step 4 as built: the library

2026-12-24. `Vector`, `Slice` and `String` say in clauses what they said in prose, and `ceesafec doc`, the API pages and the
editor show it.

1. **Which functions.** Those of lib/core written in CeeSafe that a wrong argument makes panic: `splitAt`, `splitAtMut`,
   `copyWithin`, the 32 readers and writers of `ByteOrder` (methods of byte slices, so taken with them), a vector's `insert`,
   `remove` and `swapRemove`, and `String.truncate`. An index, a slice, `swap` and `copyFrom` are the compiler's own and keep
   their own words (type-system.md §16.3).
2. **All but `truncate` are `@neverPanics` now**: it does not panic if what it requires holds. The compiler shows that for 34 of
   the 44. The ten others (`copyWithin` and the nine that edit vectors) are claims with a reason: what they rest on is the
   length after a `push`, a `pop` or a `fromRaw`, which no rule follows.
3. **The check at the call stays.** `v.remove(at)` and `s.readBE<u32>(at)` have checked in the caller since ADR 0071 and
   0075, so that the panic names the program's line without a hidden argument. It says what the clause says, and is no
   second thing to show: the lowering notes which statements it is (`NirProgram.callGuards`).
4. **`String.truncate` is an interface's method** (`ShortenText`, for a string of each allocator), whose clause can name only
   the interface's methods. So there is a new one, `s.canTruncate(length)`. Being an interface's, the clause is not shown
   (§11, 6): `truncate` stays out of `@neverPanics` code.
5. **Three rules for `@neverPanics` alone**, without which the ways people write such a test were not enough, or the
   library's own bodies: `at + n <= length`, `at <= length - n` and `length - at >= n` each show the others; `s[..high]` needs
   no proof that 0 is at most `high`; and lending a part of a slice to be written leaves the slice's length alone, though
   not what a function read from its elements.
6. **Two mistakes of step 3 found**: a call that gives nothing back was never shown where the function had nothing else to
   check, and an interface's method could not have both `@neverPanics` and a `requires`.
7. **The contract suite** has a step `run contracts`: the corpus's run-pass and run-fail programs compiled with every clause
   checked, the library's too. `run interp` checks them in the interpreter.
8. **Five mistakes were planted** in the new rules. The fuzzer or the marked programs caught three; the other two, rooms of two
   different slices compared and `s[..high]` accepted unasked, only after `check-fail/adr0440-shown-slices.cee` had a case
   for each.

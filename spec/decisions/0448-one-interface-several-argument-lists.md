# ADR 0448 — One generic interface for several argument lists

- Status: **Accepted**, 2026-12-25, by the owner: "I accept ADR 0448 as recommended", so §7's questions 2 and 3 are
  answered as recommended too. Built (§8). It is option A of ADR 0165 §7, whose option B it replaces.
- What §1 and §4 say of ceesafec was tried with the compiler of `main` at 90047d72 and with a try-out of §2 on top of
  it (10 files, 132 lines added, 20 removed; not for merging). §4 says what the try-out covers and what it does not.
- **Recommended: build it** (§7).
- Scope: type-system.md §21.1, §21.4, §37.4; the checker's impl methods, calls through bounds, `dyn` tables and open
  impls; C names; the guide's page on generics; two corpus files and one package test that state the old limit.

## 1. Context

A type implements a generic interface for one argument list (type-system.md §21.1):

```ceesafe
interface Listener<E> { fn on(borrow this, e: borrow E); }

impl Listener<OrderPlaced> for Audit { … }
impl Listener<UserRegistered> for Audit { … }
//  N0228: 'Audit' already has a method named 'on'
//  N0267: 'impl Listener<UserRegistered> for Audit' is missing method 'on'
```

Nothing about the types makes this wrong. The checker keeps a type's impl methods by type, name and interface (ADR
0229), and leaves out the interface's arguments, so the two methods named `on` are one entry. Who met it:

- the Laravel port, whose subscribers listen for several events: "one listener type for each event" is its
  workaround, and six of its test files have such sets of types;
- httpserver, where `Cors`, `Trace`, `RateLimit` and three more are `Middleware<S>` for every `S`: a program, or one
  package's tests, with two state types is N0267 (ADR 0165 §7, option B);
- ADR 0447: one struct that orders two key types.

48 generic interfaces are declared in the owner's packages and the libraries. None has an associated type or constant.

## 2. Design

### 2.1 The rule

**A type implements each instance of a generic interface at most once.** `Listener<A>` and `Listener<B>` are two
instances, and their methods are apart as those of two interfaces are (ADR 0229). It is what §21.1 already says of
impls ("each interface instantiation at most once"); its exception for methods goes.

These stay as they are:

- **Overlap** (ADR 0054): `impl<S> Middleware<S> for Cors` beside `impl Middleware<u8> for Cors` is N0267; so is any pair
  whose arguments could be equal. There is no specialisation.
- **Regions** (ADR 0427): `Modified<a>` and `Modified<b>` are one argument, so two such impls are N0267.
- **The orphan rule**: an argument of the program's own does not make a dependency's interface the program's.
- **A type's own method** of the name beside an impl that writes one is N0228 (§21.1, ADR 0349).
- **Associated types and constants**: a second instance of an interface that has one stays N0228 (§3).

### 2.2 Which method a call names

| Call | The method |
|---|---|
| through a bound, `L: Listener<E>`, `l.on(e)` | that bound's instance, with this instance's `E` |
| in an interface's default, `this.on(e)` | the instance that the default was inherited for |
| through `dyn Listener<A>` | the table's, made for `Listener<A>`; a supertrait's slots likewise |
| `Listener<A>.on(x, e)` | that instance's |
| `Listener.on(x, e)`, on a type with two instances | N0267: write the arguments |
| `x.on(e)`, on a type with two instances | N0267, naming both qualified forms |
| `x.on(e)`, where one impl serves every argument (ADR 0165) | inferred from `e`, as today |

**The first row is where a mistake would be silent**: the wrong instance's method can have the same signature. A call
through a bound records the bound *with its arguments*, not the interface alone as now, and each instance of the
generic code substitutes its own types into it. Choosing again in the instance, among the bounds of the parameters
that became this type, is not enough: with `<E, F, L: Listener<E>, M: Listener<F>>` and one type for both `L` and
`M` there are two answers, and a supertrait's bound is not written at the parameter at all.

`x.on(e)` with two instances is refused, not chosen by the type of `e`, though ADR 0165 §7 supposed the latter. §21.4
says of a call on the concrete type: "The choice is never made by the arguments themselves: there is no overloading."
Two instances are no reason to start: an argument's own type can depend on what is expected of it (a literal, a
closure). The error has a fix where one candidate takes the arguments as they are written.

### 2.3 Impls for every argument

`impl<S> Middleware<S> for Cors` is made for each argument list that is asked for; N0267 for a second one goes. Then a
direct call must not depend on which were made before it:

- `cors.before(mut ctx)` always infers `S` from its arguments;
- **`cors.label()`, whose signature does not mention `S`, is N0265**, as ADR 0165 §2.3 decided. Today it compiles when
  one instance happens to have been made earlier in the program, and
  `run-pass/adr0165-direct-call-first.cee:51` relies on that;
- the way out that N0265 names must work: `Middleware<St>.label(cors)` makes the instance if nothing has. Today it is
  N0268, "'Cors' does not implement 'Middleware<St>'", unless something else asked for it first.

### 2.4 C names

The name of a method that two instances share has the interface's arguments after the interface
(`ceeMI_…`, ADR 0229 §2.4), and so do the instances of a generic method (`ceeMGI_…`). Other names do not change, so
the C of a program that compiles today is the same.

## 3. What it does not do

- **Associated types and constants.** `T.Item` for a `T` with two instances of its interface would need an instance
  too, in projections and in inference. No package has such an interface (§1), so N0228 stays, with a message that
  says why. A later ADR can lift it.
- **Static functions on the concrete type.** `V.from(4)` with two instances of `From<S>` is N0267, as with two
  interfaces; through a bound, `T.from(s)`, it works.
- **Generic impls for built-in types** (`impl<T: ToJson> ToJson for Vector<T>`): the next ADR.

## 4. What the try-out showed

Each program's expected output was worked out by hand; "both" is the interpreter and the native build, macOS arm64,
2026-12-25.

| Tried | Result |
|---|---|
| bounds, inferred type arguments, defaults, `dyn`, `Listener<A>.on(x, e)` | right, both |
| supertraits `Sub<E>: Base<E>`, through bounds and through `dyn Sub<u8>` | right, both; **refused** (N0222) until calls recorded the bound's arguments |
| `<E, F, L: Listener<E>, M: Listener<F>>` with one type for `L` and `M`; `L: Listener<A> + Listener<B>` | right, both |
| generic structs that hold a listener, a wrapper's impl over another's, async methods, owned arguments | right, both |
| generic, enum and integer targets | right, both |
| generic methods, `fn put<T>` | right in the interpreter; **the C did not compile** until their names had the arguments |
| one open impl for two state types, by bound, `dyn` and direct call | right, both |
| two packages, impls on both sides | right, both |
| the same instance twice, by region alone, open beside concrete, `T`'s own method beside an impl's | refused, as now |
| `Listener.on(x, e)` with two instances | **picks one without a word**; §2.2 makes it N0267 |

Existing tests, on the try-out: `check-fail` 548 of 550; 79 `run-pass` files on interfaces, impls and `dyn`, one failure
(§2.3); package tests, one failure of 35 checks. Three of the four state the limit that goes, and the fourth is §2.3's
direct call (§6). `check` of the Laravel port and of httpserver gives no error, in the same time as before (Laravel
9.5 s with either compiler).

Not tried: the whole corpus, Linux, Windows, sanitizers, interface records (ADR 0082) beyond the package tests,
`ceesafec doc`, the language server, `@requires` clauses on such methods (ADR 0440).

## 5. Costs

- **Adding an impl can break a caller**, as ADR 0229 accepted for two interfaces. With a second instance, `x.on(e)`
  becomes N0267, and a type argument that was inferred from the only impl (`take(x)` for
  `fn take<T, S: Source<T>>(s: borrow S) -> T`) becomes N0265. Both are errors, never another method. For a library this
  is a change to note in its release.
- One program shape that compiles today is refused (§2.3). Neither the Laravel port nor httpserver has it.
- A bound's call keeps its type environment, one entry a call in generic code.

## 6. Tests

- `run-pass`: §4's programs, native and interpreted, with leak checks for owned arguments.
- `check-fail`: each refusal of §2.1 and §2.2, with the fixes of N0267.
- Changed on purpose: `check-fail/adr0165-impl-for-every-argument.cee` lines 47 and 48 and
  `check-fail/adr0229-same-name-methods.cee` lines 66 and 67 lose their errors; `run-pass/adr0165-direct-call-first.cee`
  line 51 names its instance; `package_tests.py`'s two state types in one package's tests become no error.
- A generator of programs with random impls, bounds and supertraits, with an oracle in Python that says which method
  each call names: §2.2's first row is not to rest on hand-written cases.
- Before the merge: GitHub's checks. After it: Laravel's subscribers and httpserver's tests can use it, in their own
  repositories.

## 7. Recommendation and questions

Build it. It lifts a limit that two packages worked around, the rule becomes the shorter one, and no wrong method can
be called without an error if calls keep their bound's arguments.

1. Is this ADR accepted as recommended?
2. `x.on(e)` with two instances: refused with a fix (recommended), or chosen by the argument's type?
3. `cors.label()`, which today compiles or not by what was made before it: always N0265 (recommended)?

## 8. As built (2026-12-25)

§2 as written. What building it added:

- **Faults that `main` had, found on the way and fixed**, each with a test:
  - `dyn S` with `interface S: A + B`, where both declare `m`: the table had one slot for the name, so `B.m(d)` called
    `A`'s method without an error. Each has a slot now, and `d.m()` is N0267, as `t.m()` is for `T: S`;
  - a generic function that another generic function calls with its own type parameter lost its own bound, and a call
    in it was N0267 where the caller's parameter had more bounds;
  - `A<bool>.a(d)` on a `dyn` of a subinterface of `A<u32>` was accepted and called `A<u32>`'s method: the arguments were
    not looked at. It is N0268;
  - in an open impl, `this.m(…)` on its own method failed once an instance was made, and a call in generic code on a
    type with an open impl, or on `G<i32>` where the impl is for `G<T>`, was N0200.
- An open impl meets a supertrait that another impl requires (it was N0268), and `take(cors)`, whose type argument would
  come from the instances made so far, is N0265 always (§2.3).
- An interface with associated types or constants: one N0228 at the second impl, in place of one for each member.
- `tools/instances_fuzz.py` (§6) writes programs in which every method of every interface has the same name and
  signature, so that a wrong choice shows only in the number printed. Its first run found the second fault above,
  the open impl that met no supertrait, and two of this change's own: a supertrait's supertrait with arguments that a
  `dyn` did not have, and an open impl's inherited default that did not find its method. 400 programs, 12,632 calls and 9,408 refusals, 25 of them built through C too, seed 448:
  no difference from its oracle. The contract suite runs 50.
- Not done: `ceesafec doc` and the language server were not looked at beyond their existing tests.

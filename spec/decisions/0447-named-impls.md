# ADR 0447 — Named impls: a second way for a type to meet an interface

- Status: **Accepted**, 2026-12-25, by the owner: "I accept ADR 0447", with yes to §6's questions 2 and 3. Named impls are
  left out; §4.2's item 1 is built (§7). Phase 4, item 1 of `ASSURANCE_ROADMAP.md`. What is said of ceesafec was tried
  with the compiler of `main` at 90047d72; §3 is a design on paper and was not tried.
- **Recommended: do not add `impl … as Name`** (§4). Its use is met by a form that compiles today (§2); the gaps that
  packages did record need two other changes, each an ADR of its own (§1.3, §4.2).
- Scope, as recommended: the guide's generics page and one corpus program. If §3 is chosen: grammar.md, type-system.md
  §20.2, §20.4, §21, §37, the checker's impl lookup and instances, C names, interface records (ADR 0082), `ceesafec doc`,
  the language server.

## 1. Context

### 1.1 The two limits

```ceesafe
impl Ordered for Point { … }      // by x
impl Ordered for Point { … }      // by y: N0267, 'Point' already implements 'Ordered'
impl HashKey<dep.Id> for dep.Id { … }   // N0267, the orphan rule: neither is this package's
```

A type implements an interface once (type-system.md §21.1), in the package of one of the two (ADR 0054). Both rules buy
something: what `T: I` means does not depend on who asks, so two maps of one type agree on their keys' order, and adding
a dependency cannot make an impl ambiguous.

### 1.2 What Rattle does

`impl Ord for Point as ByX { .. }`, in any crate; `max::<ByX>(a, b)`, `Set<ByX>`, or `use orders::ByX;` to replace the
default in a module (its `tests/programs/orders/README.md`, read 2026-12-25; its compiler was not read). That page also
says what the feature costs there:

- a type whose contents depend on an impl must say so (`#[keyed_by(Ord)]`), so `Set<ByX>` and `Set<Point>` differ; a
  generic type that holds such a type must say it as well;
- a use that would mix a name with a default is refused, and so is a `dyn` whose impl rests on others than the module's;
- operators, `Clone`, `Drop`, iteration and other traits the compiler calls by itself take no names;
- a named impl can still reach the maps and sets of its Rust dialect, whose "keys may be out of order or repeated".

### 1.3 Who has met the limits

Searched on 2026-12-25: the CeeSafe sources on the owner's machine (5,366 different files, 1,578 hand-written impls of
interfaces) and their findings files.

- **Orders and keys.** Seven of the 1,578 impls are of `HashKey`, `OrderKey` or `Display`. Of 377 written `HashMap` types,
  357 have an integer, `String`, `Vector<u8>` or `ByteString` key; there are 4 `OrderedMap`s, of one key type. The 159
  calls of `sortBy` and `sortStableBy` take their order as a closure. No type was found that needed a second order, hash
  or text.
- **What the findings record:**

| Where | What was refused | Would a named impl help? |
|---|---|---|
| CosmoStore G8 | `HashKey` for `String` and `Vector<u8>`, by a program | no longer needed: lib/std has both |
| Laravel port | a second `impl EventListener<B> for T` (N0228) | no: these are two interfaces, `EventListener<A>` and `<B>`, that the type should simply have |
| httpserver S7 | `Cors` as `Middleware<A>` and `Middleware<B>` in one program | no, the same |
| json, Laravel port | `impl<T: ToJson> ToJson for Vector<T>` and for `T?` | no: json declares `ToJson`, so the orphan rule allows it. A generic impl's target must be a struct or an enum (N0267). `HashMap<K, V>` is one: json's README lists it as refused, and it is accepted today |
| CosmoStore's `UploadKey`, cee-proxy's keys | `[u8; 16]` as a map's key: a struct of one field, or two `u64`s | partly; `HashKey` for arrays in lib/std is the answer, and needs the row above |
| tsrs | `impl Source for SourceFile` had to live in the interface's package | it would allow another place |

So two gaps recur, and neither is this one: **one generic interface for several argument lists** (ADR 0165 §7, option A)
and **generic impls for built-in types** (`Vector<T>`, `T?`, `[T; N]`).

## 2. What works today

A named impl is an impl that a program chooses by name. A type is a name, and a type argument chooses it:

```ceesafe
interface Order<T> { fn compare(a: borrow T, b: borrow T) -> i32; }

struct ByX {}
struct ByY {}
impl Order<Point> for ByX { fn compare(a: borrow Point, b: borrow Point) -> i32 => a.x - b.x; }
impl Order<Point> for ByY { fn compare(a: borrow Point, b: borrow Point) -> i32 => a.y - b.y; }

struct Reversed<O> { marker: u8; }
impl<T, O: Order<T>> Order<T> for Reversed<O> {
    fn compare(a: borrow T, b: borrow T) -> i32 => O.compare(b, a);
}

struct Sorted<T, O: Order<T>> { items: Vector<T>; … }     // calls O.compare(…)
```

Tried, each checked and interpreted:

- `Sorted<Point, ByX>` beside `Sorted<Point, ByY>`; `Reversed<O>` over another order. The call is static;
- `Order` from one package and `Point` from another, `ByX` in a third: the orphan rule holds, since `ByX` is the third's;
- a set of `[u8; 4]`, and one of `String` whose keys differ by more than the case of their ASCII letters;
- `Sorted<i32, Up>` where `Sorted<i32, Down>` is expected is N0205: the order is part of the type, with no attribute;
- an order that is a value, `fn least<T: Copy, O: Order<T>>(s: Slice<T>, order: borrow O)`, is inferred from it:
  `least(p[..], Up {})`, and may hold state.

What it lacks:

1. **The generic code must take the order as a parameter.** `HashMap<K, V>` and `OrderedMap<K, V>` ask `K` itself. Theirs
   can be changed only by wrapping the key, or by another map type.
2. **The order is always written**: a static one is not inferred (`least(p[..])` is N0265, `least<Up>(p[..])` N0209), and a
   type parameter of a program's type has no default (grammar.md).
3. **An order serves one type.** `ByLength` for `String` and for `ByteString` is N0228, and the general order "the key's
   own", `impl<K: OrderKey<K>> Order<K> for Own`, is made for one `K` a program (N0267). This is ADR 0165's limit again.

## 3. Named impls, if they were built

The smallest design that keeps what §1.1's rules buy.

### 3.1 Declaring

`impl<…> I for T as Name { … }`, `public` or not, declares the item `Name` in its package. The orphan and overlap rules do
not apply to it. Its methods are not `T`'s: `x.m()` never finds them, `Name.m(x, …)` names them, and a bound, a `dyn` or a
derive finds it only where it is named. Supertraits are met by `T`'s own impls. Not for an interface that the language or a
macro calls by itself: `Iterator`, `Display`, `Allocator`, `DerivedEqual`.

### 3.2 Choosing

`T as Name` in the place of a type argument: `least<Point as ByX>(s)`, `OrderedMap<Point as ByX, u32>`. The parameter is
`Point`, and the bound `I` on it is met by the name; it is an error if no bound of the parameter is of `I`. It is never
found by itself, and an import does not change a default: the choice stands where it is used.

### 3.3 What a type holds

A type argument given with a name is part of the type: `OrderedMap<Point as ByX, u32>` is not `OrderedMap<Point, u32>`.
Every struct and enum whose parameter has the bound holds the choice; inside, `K` is `Point`, and a `Vector<K>` field is a
`Vector<Point>`. This needs no attribute as Rattle's does, because a CeeSafe type's methods use a bound that the type
declares; except in a bounded block (`impl<T: I> S<T>` for `struct S<T>`, ADR 0130), where a name is refused.

A function that takes `borrow OrderedMap<K, V>` and has `K: OrderKey<K>` itself gets the map's choice by inference. If one
argument brings a name and another the default, the call is refused.

### 3.4 `dyn`

A coercion to `dyn I` uses `T`'s own impl. A named one needs a form of its own (`x as ByX` in a coercion), and its table is
one per type, interface and name. A method of a `dyn` hides which impls its arguments' types were given.

### 3.5 What it touches

- **Identity.** An instance is found by its list of type arguments (`instantiateStruct`, `src/check/generics.cee`). A named
  choice must be in that list and not in the type of a value, so the type table gets an entry that equals its type in
  one place and not in another. Every comparison and substitution of types has to know which place it is in; this is the
  risk of the feature, since a miss gives a program that compiles and uses the wrong impl.
- **Lookup.** Methods found by type, name and interface (ADR 0229; about 90 places in 18 files of `src/check`) and
  `implements`' answers are for a choice, not for a type.
- C names, interface records and their format, diagnostics that print types, `doc`, the language server's completion, the
  grammars of the editors.
- No unsoundness of memory: a wrong impl gives a wrong order, not a wrong pointer.

## 4. Proposal

### 4.1 Do not add `impl … as Name`

- No package needed it (§1.3), and what it is for has a form that works, in which the choice is a type like any other:
  nothing new to learn in errors, `doc`, records or `dyn`.
- It would weaken a sentence that is true today, "`T: I` means one thing in a program", and Rattle's page shows how many
  rules it takes to keep the rest.
- It can be added later: nothing in §4.2 stands in its way, and no program would change meaning.

### 4.2 Do instead

1. **Now, with this ADR:** the guide's generics page gains "An order with a name", §2's pattern with `Reversed`, and a
   `run-pass` corpus program has its cases. The orphan rule's message (N0267) ends by naming that way out: "or give the
   impl to a type of this package, …".
2. **Next, an ADR of its own: a generic interface implemented for several argument lists** (ADR 0165 §7, option A). It
   closes the Laravel port's and httpserver's rows, and §2's third lack. ADR 0229 left most of the means: a method is
   already found by its interface; it would be found by the interface's instance.
3. **Then, an ADR of its own: generic impls for built-in types**, `impl<T: ToJson> ToJson for Vector<T>`. It closes json's
   row, and with `[T; N]` the keys'.
4. **Not now:** maps in lib/std that take an order or a hash as a parameter. No program asks for one; after item 2 it is a
   small library change.

### 4.3 Tests

The corpus program's output is written by hand: two orders of one type, a reversed one, an order for a type and an
interface of other packages (`package_tests.py`), an order given as a value, and one for `[u8; 4]`. `check-fail`: two
orders' types are not one (N0205), and the orphan rule's new text. The guide's example is run by `guide_check`.

## 5. Alternatives

- **Named impls as Rattle has them**, with imports that replace a default. A use then means what a line at the top of the
  file says; §3 leaves that out.
- **Drop the orphan rule for programs** (not libraries). Two impls could then meet only in a program, which would choose.
  But a library whose tests pass could be given another impl for its own types, and a type's `HashKey` would depend on
  the program.
- **A type that is another with a new name** (`struct ByX = Point;`, all its fields and methods, own impls). It wraps every
  value to change one impl, and `Vector<Point>` is not a `Vector<ByX>`.
- **Default type arguments** (`OrderedMap<K, V, O = Own>`), so that lib/std's maps could take an order without changing a
  program. Useful only after §4.2's item 2, and then to be weighed with item 4.

## 6. Questions for the owner

1. **Leave named impls out of the language**, as §4.1 says? Recommended: yes. If not, §3 is the design to build, after a
   try-out of §3.5's identity.
2. **Write the guide's section, the corpus program and the message** of §4.2's item 1? Recommended: yes.
3. **Write the ADR of item 2 next** (several argument lists), and item 3's after it? Recommended: yes.

## 7. As built

- The guide's generics page has "An order with a name"; type-system.md §21.1 says that an impl has no name and what to do
  instead.
- The orphan rule's message ends "; or give the impl to a struct of this package that holds the 'Vector<u8>'". It names
  the wrapper, which serves every interface; a type that only carries the impl serves those that take the type as an
  argument, as `Order<T>` does, and the guide shows it.
- Tests: `run-pass/adr0447-an-order-with-a-name.cee`, `check-fail/adr0447-named-orders.cee`, and two orders for a
  dependency's struct by the dependency's interface in `tests/packages/qualified-impls`.

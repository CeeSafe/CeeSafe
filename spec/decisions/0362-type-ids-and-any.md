# ADR 0362 — Types at run time: `typeId<T>()`, `typeName<T>()` and `Any`

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/typeid`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for
  the owner are §6.
- Scope: type-system.md §43 (new), lib/core (`any.cee`: `TypeId`, `Any`, `Downcast`), lib/std (`HashKey` for
  `TypeId`), the checker (two builtins, `src/check/type_ids.cee`; `Any`'s impl made per type), two pointer operations
  on `dyn` values (§2.4, amending type-system.md §27.2 and §34.2), the C backend and the interpreter for them, the
  type table (a `dyn` type only the library names has no table), diagnostics.md (N0411, N0412), the guide and the
  corpus.

## 1. Context

1. Laravel's service container is a map from a type to one value of that type: `app.part::<Config>()`,
   `app.make::<Mailer>()`. The Rust port writes it as `HashMap<TypeId, Box<dyn Any + Send + Sync>>` with
   `downcast_ref`. CEESAFE_GAPS.md lists it as a blocker: CeeSafe has no run-time identity of a type, and no `dyn`
   value can be turned back into its type (type-system.md §37.2 has no such conversion).
2. `route:list` prints each route's handler. The router registers it through a generic
   `get<H: Handler<AppState> + Send + Share>(path, handler)`, which knows `H` and has no way to name it.
3. What CeeSafe has: `layoutOf<T>()` (§30.1), a builtin folded per instance of generic code (§20.4); `dyn I` as a
   data address and a table (§37); generic impls made per instance (ADR 0054, ADR 0165); regions erased at run time
   (§25.5).
4. A safe answer has to keep three promises the language already makes: a loan's region cannot change by a cast
   (§25), a value is only ever read as its own type, and a build is reproducible (the same sources give the same C).

## 2. Decision

```ceesafe
struct Container {
    parts: HashMap<TypeId, Box<dyn Any + Send + Share>>;

    fn put<T: Any + Send + Share>(borrow mut this, value: T) -> Result<void, AllocError> {
        let part: Box<dyn Any + Send + Share> = Box.create(value)?;
        let _ = this.parts.put(typeId<T>(), part)?;
        return Ok();
    }

    fn part<T: Any>(borrow this) -> borrow T? {
        let part = this.parts.get(typeId<T>())?;
        return Downcast.to<T>(part);
    }
}
```

### 2.1 `typeId<T>()` and `TypeId`

1. **`typeId<T>()`** is a builtin, like `layoutOf<T>()`: one type argument, no arguments (N0209), folded to a
   constant. In a generic function each instance has its own type's id.
2. **`TypeId`** is a struct of lib/core with one private `u64`: Copy, `Send`, `Share`, `@derive(Equal)`, and lib/std
   gives it `HashKey`. `id.bits()` is the number. A program makes one only with `typeId<T>()`.
3. **The value** is FNV-1a 64 of the type's name (§2.2's text). If two types of one program have one name (a
   program's `Layout` beside lib/core's) or two names hash alike, the later type asked for is hashed again with `#1`,
   `#2`, … after its name until its id is new. The checker asks for ids in the order of the sources, so an id is the
   same in every build of a program, on every target, compiled and interpreted, and it is never an address.
4. **A type that holds loans has no id: N0412.** Regions are erased, so `Name<r>` and `Name<s>` would share one, and
   a downcast could then hand back a loan with another region. This covers references, views, slices, borrowing
   closures and every struct or enum with region parameters (`isScoped`).

### 2.2 `typeName<T>()`

`typeName<T>()` is `T`'s name as messages write it, a `StringView` of static text: `i32`, `Vector<Config>`,
`Box<dyn Any + Send>`, a dependency's item as `pkg.Name`, the root package's own items without a package. Any type,
one that holds loans too; folded to a constant. It is for people (a route list, a log line); it is not unique, so
programs compare `typeId`s.

### 2.3 `Any` and `Downcast`

1. **`public interface Any { fn typeId(borrow this) -> TypeId; }`** in lib/core, with **one impl**,
   `impl<T> Any for T { fn typeId(borrow this) -> TypeId => typeId<T>(); }`, also in lib/core.
2. It is not an ordinary blanket impl (CeeSafe has none): the checker records it as a template and makes it for a
   type when the type is asked for `Any` (a bound `T: Any`, a coercion to `dyn Any`, a call `x.typeId()`, a supertrait
   `interface Service: Any`), as it makes a generic impl's for an instance (ADR 0165). It makes it for every type
   that has a size and an id: not `void`, not `dyn` types, not a type that holds loans, not a bare type parameter
   (which has `Any` only by its bound). Asked for a type that does not get it, the answer is N0268, as for any bound.
3. **An `impl Any for X` in a program is N0411.** The downcasts trust a `dyn Any`'s `typeId()`; a program's own impl
   could lie, and then `Downcast.to` would read one type as another.
4. **`Downcast`** (lib/core) gets the value back, each comparing ids first:

   | Function | Result |
   |---|---|
   | `is<T: Any>(value: borrow dyn Any)` | `bool` |
   | `to<T: Any>(value: borrow dyn Any)` | `borrow T?`, lent as long as `value` |
   | `toMut<T: Any>(value: borrow mut dyn Any)` | `borrow mut T?` |
   | `box<T: Any>(value: Box<dyn Any>)` | `Result<Box<T>, Box<dyn Any>>`: `Err` gives the box back unchanged |
   | `boxSend`, `boxShared` | the same for `Box<dyn Any + Send>` and `Box<dyn Any + Send + Share>` |

   Their unsafe lines rest on §2.1.3 (no two types share an id) and §2.3.3 (the id is the value's own type's).
5. `dyn Any + Send` and `+ Share` are ordinary markers (§38.4), so the container above can be shared by threads.

### 2.4 A `dyn` value's data address

`Downcast` is written in CeeSafe, in lib/core, with two operations that any `dyn` value now has:

1. `r as *void` (and `r as *mut void` from a `borrow mut`) where `r` is a `borrow dyn I`: the address of the value,
   without its table. Safe to make, unsafe to use (§27.3).
2. `Box.intoRaw(b)` of a `Box<dyn I>` is a `*mut void`, the value's address; the table is forgotten with the box.
   `Box.fromRaw` may take the address back only as a box of the value's own type (§34.2's contract unchanged).

The C backend writes both as the fat pointer's `.data`; the interpreter takes its first word.

### 2.5 Diagnostics

| Code | When |
|---|---|
| N0411 | an `impl Any for X` outside lib/core |
| N0412 | `typeId<T>()` of a type that holds loans |

N0209 (wrong count of type arguments or arguments) and N0268 (a type that does not implement `Any`) are reused.
N0413 and N0414 were assigned and are not used.

## 3. Consequences

- The Laravel port can write its container as the Rust version does: two values of different types in one map, got
  back by type, checked (the corpus test `run-pass/adr0362-type-ids.cee`). `route:list` writes
  `typeName<H>()`.
- No address, no run-time type table and no reflection: a type's id is a constant in the code that names the type.
  Programs that do not use them pay nothing.
- `Any` is the first interface every type implements without an impl of its own. The checker special-cases one
  template, found by its place (lib/core) and shape (`impl<T> Any for T`); no program can write such an impl.
- `Downcast`'s signatures are the first `dyn` types in lib/core. So that a program which does not use them gets no
  `dyn Any` table and no `TypeId` in its C, a `dyn` type gets a table signature only when code outside the library
  asks for it, as a library struct is emitted only when used (src/types/types.cee `touch`, program_tables.cee). The
  emit-c snapshots are unchanged.
- A `dyn I` still does not become a `dyn Any` (§37.2), even with `interface I: Any`: a `dyn Service` can say its
  `typeId()`, and a program that wants to downcast keeps a `Box<dyn Any>`.
- A type id is the program's: another program, or the same one after its types change, may give one id to another
  type. It is not for files or the network; `typeName` is for people and is not unique.

## 4. Options not taken

- **An address as the id** (a static per type, as C++'s `type_info`): not the same across builds, and the C
  backend's output would no longer be the same for the same sources. A name hash is.
- **A hash with no collision step**: two types of one program could then share an id and a downcast would be unsound.
  The checker sees every type that gets an id, so it can make them distinct.
- **Ids for types with regions, regions ignored** (Rust's `'static` bound, inverted): `to<Name<'a>>` would give back a
  `Name<'b>`. Refusing them is the safe rule, and a container of services holds owned values.
- **Downcast as methods** (`value.downcastRef<T>()` on `dyn Any`): CeeSafe has no inherent methods on a `dyn` type;
  `Downcast` is lib/core code with nothing special in the checker. See §6.2.
- **A `typeName` with the full package path for the root package too**: messages write the root package's items
  without it, and a route list is read by the app's own author. See §6.3.
- **A user-implementable `Any`** with an `unsafe` marker: one wrong impl breaks every downcast in the program.

## 5. Tests

- `run-pass/adr0362-type-ids.cee`: the container with `Config` and `Mailer` in one `HashMap<TypeId, …>`, read and
  changed by type, a missing type, `Downcast.is`, `box` with the `Err` path giving the box back, `x.typeId()`, ids
  equal and unequal in generic instances, `typeName` of generic types and of a handler's type parameter. Native, in
  the interpreter, and with `--check-leaks`.
- `check-fail/adr0362-type-ids.cee`: N0411, N0412, N0268 by coercion and by a bound, N0209 three ways.

## 6. Questions for the owner

1. **Codes.** N0411 and N0412 are errors in the range diagnostics.md gives to warnings (N0400–N0499), because those
   were the codes assigned. Keep them there (a note says so), or renumber as errors (N0373, N0374)?
2. **Names.** `Downcast.to`, `toMut`, `box`: keep, or a method on `dyn Any` (`value.as<T>()`) once `dyn` types can
   have them?
3. **`typeName` of the root package's items** without a package (`HomeController`), as messages write them: keep, or
   always qualified (`app.HomeController`)?
4. **Upcast** from `dyn I` (with `I: Any`) to `dyn Any`: leave out (as now), or add when a program needs it?

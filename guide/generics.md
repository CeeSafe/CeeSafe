# Generics and interfaces

## Generic functions and types

Functions, structs and enums can take type parameters. Each use with different types compiles to its own copy
(monomorphisation), so generic code is as fast as hand-written code for each type.

```ceesafe
struct Pair<T> {
    first: T;
    second: T;
    fn swapped(this) -> Pair<T> => Pair { first: this.second, second: this.first };
}

enum Maybe<T> {
    Nothing,
    Just(T),
}

fn firstOf<T>(pair: Pair<T>) -> T => pair.first;

fn main() {
    let p = Pair { first: 1, second: 2 };           // Pair<i32>, inferred
    let q = p.swapped();
    Console.writeLine(firstOf(q));                  // T = i32, inferred
    let names = Pair<StringView> { first: "x", second: "y" };
    Console.writeLine(firstOf<StringView>(names));  // written out
    let m: Maybe<u8> = Maybe.Just(7);
    match (m) {
        Maybe.Just(v) => { Console.writeLine(v); }
        Maybe.Nothing => {}
    }
}
```

```text
2
x
7
```

Type arguments are inferred from the arguments where possible, and written otherwise: `Pair<u8> { … }`,
`Vector<i32>.create()`, `firstOf<StringView>(names)`.

**Generic code is checked once,** for every possible type argument. Inside it, a value of type `T` can be moved,
borrowed, stored and returned, but nothing else is known about it: no arithmetic, no fields, no `==`. What it can do
comes from its **bounds**.

## Interfaces

An interface lists methods. A type implements it with an `impl` block, and a generic function bound by it can call
those methods.

```ceesafe
interface Shape {
    fn area(borrow this) -> u64;
    fn name(borrow this) -> StringView;
}

struct Square {
    side: u64;
}

struct Rect {
    w: u64;
    h: u64;
}

impl Shape for Square {
    fn area(borrow this) -> u64 => this.side * this.side;
    fn name(borrow this) -> StringView => "square";
}

impl Shape for Rect {
    fn area(borrow this) -> u64 => this.w * this.h;
    fn name(borrow this) -> StringView => "rect";
}

fn total<S: Shape>(shapes: Slice<S>) -> u64 {
    var sum: u64 = 0;
    for (shape in shapes) {
        sum += shape.area();
    }
    return sum;
}

fn describe<S: Shape>(shape: borrow S) {
    Console.write(shape.name());
    Console.write(": ");
    Console.writeLine(shape.area());
}

fn main() {
    let squares = [Square { side: 2 }, Square { side: 3 }];
    var rects = Vector<Rect>.create();
    rects.push(Rect { w: 4, h: 5 })!;
    Console.writeLine(total(squares[..]) + total(rects.view()));
    describe(squares[1]);
}
```

```text
33
square: 9
```

- Calls through a bound are resolved at compile time: there is no virtual dispatch and no cost.
- `Copy` is a built-in bound: a `T: Copy` can be used twice and stored in arrays.
- Several bounds are joined with `+`: `<T: Shape + Copy>`.
- An interface can itself be generic: `interface Comparable<T> { fn compare(borrow this, other: borrow T) -> i32; }`.

## Default methods and `Self`

An interface method can have a body: its **default**. An impl that leaves the method out inherits the default; one
that writes it overrides it. Inside an interface, `Self` is the implementing type.

```ceesafe
interface Watcher {
    fn onError(borrow mut this, code: u32);

    fn onWatchError(borrow mut this, code: u32) {
        this.onError(code + 100);
    }

    fn label(borrow this) -> StringView => "watcher";

    fn copyOf(borrow this) -> Self;
}

struct Log {
    total: u32;
}

impl Watcher for Log {
    fn onError(borrow mut this, code: u32) {
        this.total += code;
    }

    fn label(borrow this) -> StringView => "log";

    fn copyOf(borrow this) -> Self => Self { total: this.total };
}

fn report<W: Watcher>(w: borrow mut W) {
    w.onWatchError(1);
    Console.writeLine(w.label());
}

fn main() {
    var log = Log { total: 0 };
    log.onWatchError(5);
    report(mut log);
    Console.writeLine(log.copyOf().total);
}
```

```text
log
206
```

- A default is checked once, where the interface is, with `Self` unknown: it can call the interface's methods but
  not use fields. An error in it is reported there, even if no impl inherits it.
- An impl that inherits a default gets its own copy, compiled for the target type: a call on the type, through a
  bound or through `dyn` calls it directly or through the table, as for a method the impl writes.
- Where the type already has its own method of a default's name, the impl adopts that method instead of inheriting
  the default, as described below. Another interface may give the type a method of the same name.
- In an `impl` block and in a struct's or enum's body, `Self` is the type itself, with its parameters:
  `Self { … }`, `Self.make()` and `Self.MAX` work as with the type's name.
- A method without a receiver is a static function: `fn create(options: borrow Options) -> Self;` is called as
  `T.create(o)` through a bound `T`, as `Self.create(o)` in a default and as `Rule.create(o)` on a type, a primitive
  one too (`i64.create(o)`). A method may also have type parameters of its own, `fn visit<T: Copy>(borrow mut this,
  value: T)`, instantiated per call.

## Two interfaces with a method of the same name

Interfaces written apart often share a name. A type may implement both, with the same signature or another, and
each interface's callers get its own method:

```ceesafe
interface PageSource {
    fn usableSize(borrow this) -> usize;
}

interface PageSink {
    fn usableSize(borrow this) -> usize;
    fn write(borrow mut this, page: u32);
}

struct Pager {
    size: usize;
    written: u32;
}

impl PageSource for Pager {
    fn usableSize(borrow this) -> usize => this.size - 8;
}

impl PageSink for Pager {
    fn usableSize(borrow this) -> usize => this.size - 32;

    fn write(borrow mut this, page: u32) {
        this.written += page;
    }
}

fn sinkSize<T: PageSink>(sink: borrow T) -> usize => sink.usableSize();

fn main() {
    var pager = Pager { size: 4096, written: 0 };
    Console.writeLine(sinkSize(pager));
    Console.writeLine(PageSource.usableSize(pager));
    PageSink.write(mut pager, 3);
    pager.write(4);
    Console.writeLine(pager.written);
}
```

```text
4064
4088
7
```

- Through a bound or a `dyn`, a call is that interface's, in every instance of the generic code: `sinkSize` calls
  the sink's `usableSize` although `Pager` has two.
- `PageSource.usableSize(pager)` names the interface. The value comes first, written as an argument to `this` is:
  `mut pager` for a `borrow mut this` method.
- On the type itself, a name it has once needs nothing (`pager.write(4)`). A name it has from two interfaces is an
  error, N0267, which names both qualified forms; where only one of them takes the call's arguments, `ceesafec fix`
  writes it.
- A static function the type has from two interfaces is called through a bound: `fn make<T: Labelled>() -> T =>
  T.make();`.
- An impl that leaves a method out adopts the type's own method of that name, when its signature is the interface's
  exactly (receiver, parameters, result, effects, `async` and the number of its own type parameters). The own method is
  then the impl's: a direct call, a call through a bound or `dyn` and a qualified call `I.m(x)` all reach it. An own
  method with another signature is N0267, which names the difference; writing the method in the impl as well is N0228.

## Constants and associated types

An interface can declare constants, with or without a default, and associated types, which each impl chooses:

```ceesafe
interface Encoding {
    const NAME: StringView;
    const WIDTH: usize = 1;
    type Unit: Copy;

    fn decode(borrow this, bytes: Slice<u8>) -> Self.Unit?;
}

struct Latin1 {
    unused: u8;
}

impl Encoding for Latin1 {
    const NAME: StringView = "latin-1";
    type Unit = u8;

    fn decode(borrow this, bytes: Slice<u8>) -> u8? => if (bytes.length > 0) bytes[0] else null;
}

struct Ucs2 {
    unused: u8;
}

impl Encoding for Ucs2 {
    const NAME: StringView = "ucs-2";
    const WIDTH: usize = 2;
    type Unit = u16;

    fn decode(borrow this, bytes: Slice<u8>) -> u16? {
        if (bytes.length < 2) {
            return null;
        }
        return (bytes[0] as u16) * 256 + (bytes[1] as u16);
    }
}

fn first<E: Encoding>(e: borrow E, bytes: Slice<u8>) -> E.Unit? {
    Console.write(E.NAME);
    Console.write(" reads ");
    Console.write(E.WIDTH);
    Console.writeLine(" byte(s)");
    return e.decode(bytes);
}

fn main() {
    let bytes = [1u8, 2u8];
    Console.writeLine(first(Latin1 { unused: 0 }, bytes[..]) ?? 0);
    Console.writeLine(first(Ucs2 { unused: 0 }, bytes[..]) ?? 0);
    Console.writeLine(Ucs2.WIDTH);
}
```

```text
latin-1 reads 1 byte(s)
1
ucs-2 reads 2 byte(s)
258
2
```

- `E.NAME` and `E.Unit` name the constant and the type of whatever `E` is; each instance reads its impl's, so a test
  of a constant such as `if (H.HAS_ON_DATA)` costs nothing at run time.
- An associated type's bounds (`Copy` here) are checked at each impl, and are all that generic code knows of it.
- When callers need to fix a type (an iterator's item, say), make it an interface parameter instead:
  `Iterator<u8>` rather than an associated type.
- An interface with constants, associated types or static functions has no `dyn` type.

An interface can build on others, its **supertraits**: `interface Shape: Named { … }`. Every `impl Shape` needs an
`impl Named` for the same type, and a bound `S: Shape` gives `Named`'s methods too: inside a generic function over
`S: Shape`, `s.name()` works, and `s` can be passed where a `Named` is wanted. `dyn Shape` holds both interfaces'
methods. `Copy` can be a supertrait as well, making every bound by the interface a Copy one.

## Generic impls

An impl can have type parameters of its own. A wrapper then implements an interface for every inner type that has it:

```ceesafe
interface Source {
    fn next(borrow mut this) -> u32;
}

struct Counter {
    value: u32;
}

impl Source for Counter {
    fn next(borrow mut this) -> u32 {
        this.value += 1;
        return this.value;
    }
}

/// Any source, with the calls of `next` counted.
struct Counted<T> {
    inner: T;
    calls: u32;
}

impl<T: Source> Source for Counted<T> {
    fn next(borrow mut this) -> u32 {
        this.calls += 1;
        return this.inner.next();
    }
}

fn take<S: Source>(s: borrow mut S) -> u32 => s.next() + s.next();

fn main() {
    var counted = Counted { inner: Counted { inner: Counter { value: 0 }, calls: 0 }, calls: 0 };
    Console.writeLine(take(mut counted));
    Console.writeLine(counted.calls + counted.inner.calls);
}
```

```text
3
4
```

- The impl is checked once, then compiled for each instance it applies to: `Counted<Counter>` and
  `Counted<Counted<Counter>>` here. An instance whose argument does not meet the bound (`Counted<u8>`) does not
  implement `Source`.
- Each of the impl's type parameters must appear in its target, and the target is a generic struct or enum, or a
  built-in type with a type argument (below).
- Beside a generic impl, no other impl of the same interface may be written for the same struct or enum: no
  `impl Source for Counted<Counter>` as well.
- An impl lives in the package that declares the interface or the type (the orphan rule), so two packages never
  both provide one. The [next section](#an-order-with-a-name) shows what to do instead.
- A struct with region parameters implements an interface with its regions named, `impl<region r> Body for
  RequestBody<r> { … }`, and is used through bounds; it does not convert to `dyn Body`, since a `dyn` value holds no
  loans.
- An interface may have regions of its own, and its methods too: `interface Modified<region r> { fn boxed<region
  u>(this) -> Stack<r, u>; fn padding<region u>(this, v: f32) -> Stack<r, u> => this.boxed().padding(v); }`. Each
  view implements the one required method, `impl<region r> Modified<r> for TextView<r> { … }`, and takes the default
  ones; a function takes any of them as `fn card<region r, V: Modified<r>>(v: V)`. Such an interface is used through
  bounds only, never as `dyn`.
- A block of a struct's or enum's own functions takes bounds in the same way: `impl<T: Copy> Pair<T> { fn
  first(borrow this) -> T => this.left; }` gives `first` to the pairs of a Copy type, where reading the field is a
  copy, and to no other. `Pair<String>` does not have it (N0268 where it is called), and the other functions of
  `Pair<T>` cannot call it.

### For vectors, optionals and arrays

The target may also be `Vector<T>`, `T?`, `Result<T, E>`, `[T; N]`, `Slice<T>`, `StableVector<T>` or `SlotMap<T>`. One impl
then covers every vector whose elements qualify, vectors of vectors included:

```ceesafe
interface Weight {
    fn weight(borrow this) -> u32;
}

impl Weight for u32 {
    fn weight(borrow this) -> u32 => *this;
}

impl<T: Weight> Weight for Vector<T> {
    fn weight(borrow this) -> u32 {
        var sum: u32 = 0;
        for (item in this.view()) {
            sum += item.weight();
        }
        return sum;
    }
}

impl<T: Weight> Weight for T? {
    fn weight(borrow this) -> u32 => match (this) {
        Some(item) => item.weight(),
        null => 0,
    };
}

fn main() {
    var parcel = Vector<u32?>.create();
    parcel.push(Some(3))!;
    parcel.push(null)!;
    parcel.push(Some(4))!;
    Console.writeLine(parcel.weight());
}
```

```text
7
```

- The interface must be your package's own: the built-in types belong to the libraries.
- The generic impl is the only one of its interface for that type. Once `Weight` has it for `Vector<T>`, there can be no
  other way to weigh a `Vector<u8>`, and taking the impl back breaks its users. Give an exception to a struct that holds
  the vector.
- A box needs no impl: a call on a `Box<T>` reaches the `T` in it. An impl of a method for `Box<T>` is N0267.

## One interface, several arguments

`Listener<Placed>` and `Listener<Joined>` are two instances of one interface, and a type may implement both:

```ceesafe
interface Listener<E> {
    fn on(borrow this, e: borrow E) -> i32;
}

struct Placed {
    total: i32;
}

struct Joined {
    age: i32;
}

struct Audit {}

impl Listener<Placed> for Audit {
    fn on(borrow this, e: borrow Placed) -> i32 => e.total;
}

impl Listener<Joined> for Audit {
    fn on(borrow this, e: borrow Joined) -> i32 => -e.age;
}

fn send<E, L: Listener<E>>(listener: borrow L, e: borrow E) -> i32 => listener.on(e);

fn main() {
    let audit = Audit {};
    let placed = Placed { total: 5 };
    Console.writeLine(send(audit, placed));
    Console.writeLine(send(audit, Joined { age: 30 }));
    Console.writeLine(Listener<Placed>.on(audit, placed));
}
```

```text
5
-30
5
```

- A bound or a `dyn Listener<Placed>` says which instance a call means. On the type itself, `audit.on(placed)` is N0267:
  there is no overloading, so write `Listener<Placed>.on(audit, placed)`, which the error's fix does.
- An impl can serve every argument, `impl<S> Middleware<S> for Cors`. It is made for each `S` that the program asks for, and
  leaves no room for an `impl Middleware<App> for Cors` beside it.
- An interface with associated types or constants is implemented once a type.
- In a library, a second instance is a change that callers can notice: a call on the type, or a type argument that was
  inferred from the only instance, then has to say which it means.

## An order with a name

A type implements an interface once for each argument list, and only in the interface's package or its own. Where a
program needs a second
order, another idea of "the same key", or an impl for two other packages' interface and type, it gives the impl to a
type of its own. The type is the name, and a type argument chooses it:

```ceesafe
interface Order<T> {
    fn compare(a: borrow T, b: borrow T) -> i32;
}

struct Player {
    score: i32;
    age: i32;
}

struct ByScore {}
struct ByAge {}

impl Order<Player> for ByScore {
    fn compare(a: borrow Player, b: borrow Player) -> i32 => a.score - b.score;
}

impl Order<Player> for ByAge {
    fn compare(a: borrow Player, b: borrow Player) -> i32 => a.age - b.age;
}

/// Any order, turned round.
struct Reversed<O> {
    marker: u8;
}

impl<T, O: Order<T>> Order<T> for Reversed<O> {
    fn compare(a: borrow T, b: borrow T) -> i32 => O.compare(b, a);
}

fn first<T: Copy, O: Order<T>>(values: Slice<T>) -> T {
    var best = values[0];
    for (v in values) {
        if (O.compare(v, best) < 0) {
            best = v;
        }
    }
    return best;
}

fn main() {
    let players = [Player { score: 7, age: 30 }, Player { score: 3, age: 41 }, Player { score: 9, age: 25 }];
    Console.writeLine(first<Player, ByScore>(players[..]).score);
    Console.writeLine(first<Player, ByAge>(players[..]).score);
    Console.writeLine(first<Player, Reversed<ByScore>>(players[..]).score);
}
```

```text
3
9
9
```

- The methods have no receiver, so the types are never made: `ByScore` has no fields, and the call is as direct as any
  other. The type arguments are written out, since no argument of the call says which order is meant.
- A struct that takes the order as a parameter, `struct Sorted<T, O: Order<T>>`, has it in its type:
  `Sorted<Player, ByScore>` is not a `Sorted<Player, ByAge>`, so two values in different orders are never mixed.
- An order that needs a value, "nearest to 7", has methods with `borrow this` and is passed as an argument, from which
  its type is inferred.
- One type can carry the impls for several `T`: `ByLength` may be an `Order<String>` and an `Order<ByteString>`.
- To sort once, no interface is needed: `values.sortBy((a, b) => a.score - b.score)`.

## Const parameters

A generic item may also take **values**: `const N: T`, with `T` a `bool`, an integer type or a fieldless enum. Each
distinct value compiles to its own copy, so a flag or a size known at compile time costs nothing at run time.

```ceesafe
enum Mode { Plain, Shout }

struct Buffer<const N: usize> {
    bytes: [u8; N];
    used: usize;
}

fn render<const UPPER: bool>(c: u8) -> u8 {
    if (UPPER && c >= 'a' && c <= 'z') {
        return c - 32;
    }
    return c;
}

fn greet<const M: Mode>() -> StringView => match (M) { Mode.Plain => "hello", Mode.Shout => "HELLO" };

fn sum<const N: usize>(values: [u32; N]) -> u32 {
    var total: u32 = 0;
    for (v in values) {
        total += v;
    }
    return total;
}

fn main() {
    let b = Buffer<16> { bytes: [0u8; 16], used: 0 };
    Console.writeLine(b.bytes.length);
    let shout = true;
    let c = if (shout) render<true>('q') else render<false>('q'); // the instance is chosen at run time
    Console.writeLine(c);
    Console.writeLine(greet<Mode.Shout>());
    Console.writeLine(sum([1u32, 2, 3]));                         // N = 3, inferred from the argument
}
```

```text
16
81
HELLO
6
```

- Inside the generic item, a const parameter is a value of its type: `if (UPPER)`, `match (M)`, `[u8; N]`. Both
  branches of `if (UPPER)` are checked, and each copy keeps only its own.
- An argument is `true`, `false`, an integer literal, a constant (`Buffer<SIZE>`), an enum variant
  (`greet<Mode.Shout>()`) or the caller's own const parameter. A run-time value is not one: choose the instance with
  an `if`, as above.
- An array length may also name a `usize` constant, or be arithmetic on constants: `const SIZE: usize = 64;` then
  `[u8; SIZE]` or `[u8; SIZE * 2]`.
- Expressions over a parameter (`[u8; N + 1]`, `render<!UPPER>`) are refused; name a constant, or add a parameter.

## Dynamic dispatch

A bound is resolved at compile time, so a `Slice<S>` holds shapes of one type. For a collection of different types
that implement the same interface, use `dyn Shape`: a value of some type implementing `Shape`, whose methods are
called through a table at run time. Its size is not known, so it lives behind a pointer: `borrow dyn Shape`,
`borrow mut dyn Shape`, or an owning `Box<dyn Shape>`.

```ceesafe
interface Shape {
    fn area(borrow this) -> u64;
    fn name(borrow this) -> StringView;
}

struct Square {
    side: u64;
}

struct Rect {
    w: u64;
    h: u64;
}

impl Shape for Square {
    fn area(borrow this) -> u64 => this.side * this.side;
    fn name(borrow this) -> StringView => "square";
}

impl Shape for Rect {
    fn area(borrow this) -> u64 => this.w * this.h;
    fn name(borrow this) -> StringView => "rect";
}

fn describe(shape: borrow dyn Shape) {
    Console.write(shape.name());
    Console.write(": ");
    Console.writeLine(shape.area());
}

fn main() {
    var shapes = Vector<Box<dyn Shape>>.create();
    shapes.push(Box.create(Square { side: 3 })!)!; // a Box<Square> becomes a Box<dyn Shape>
    shapes.push(Box.create(Rect { w: 2, h: 5 })!)!;
    for (shape in shapes) {
        describe(shape);
    }
    let sq = Square { side: 4 };
    describe(sq); // a Square, lent as a borrow dyn Shape
}
```

```text
square: 9
rect: 10
square: 16
```

- A `borrow T` or a `Box<T>` converts to the `dyn` type where one is expected, if `T` implements the interface.
  There is no way back to `T`, except from `dyn Any` (below).
- Every method of the interface must take `borrow this` or `borrow mut this`, have no type or const parameters of
  its own and not name `Self` except as its receiver: a static function or a generic method has no place in a table.
  Defaults are fine. Async methods are allowed:
  `await shape.load()` through `dyn` waits for the value's own method, in room the compiler makes for the largest
  of the types converted to that `dyn` type.
- A call through `dyn` cannot be inlined. Prefer a bound when one type is enough.
- An interface method may declare its effects, `@effects() fn visit(borrow mut this, x: u64);`, which every `impl`
  must keep: kernel code in an atomic context can then call it through `dyn`.

## Types at run time: `typeId` and `Any`

`typeId<T>()` is a value that stands for the type `T`: two are equal exactly when they are one type's, and a
`TypeId` can be a map's key. `Any` is an interface every type implements, unless it holds a borrow, so a
`Box<dyn Any>` holds a value of any type, and `Downcast` gives it back as its own type, checked. Together they make a
map from a type to one value of that type, as a service container is:

```ceesafe
struct Config {
    port: u16;
}

struct Mailer {
    sent: u32;
}

struct Container {
    parts: HashMap<TypeId, Box<dyn Any>>;

    fn put<T: Any>(borrow mut this, value: T) -> Result<void, AllocError> {
        let part: Box<dyn Any> = Box.create(value)?;
        let _ = this.parts.put(typeId<T>(), part)?;
        return Ok();
    }

    fn part<T: Any>(borrow this) -> borrow T? {
        let part = this.parts.get(typeId<T>())?;
        return Downcast.to<T>(part); // null if the value is not a T
    }
}

fn main() {
    var app = Container { parts: HashMap<TypeId, Box<dyn Any>>.create() };
    app.put(Config { port: 8000 })!;
    app.put(Mailer { sent: 0 })!;
    Console.writeLine(app.part<Config>()!.port);
    Console.writeLine(app.part<u32>().isNull());
    Console.writeLine(typeName<Vector<Config>>());
}
```

```text
8000
true
Vector<Config>
```

- `Downcast.to` and `Downcast.toMut` lend the value as a `T`, `Downcast.box` turns a `Box<dyn Any>` back into a
  `Box<T>` (or gives the box back in `Err`), and `Downcast.is` only asks. `Box<dyn Any + Send + Share>` holds values
  that threads may share.
- A type that holds a borrow (a `StringView`, a `borrow T`, a struct with a region) has no `typeId` and is not an
  `Any`: its region is not kept at run time, so a downcast could not check it.
- `typeName<T>()` is the type's name, for messages and logs: in a generic function it names the instance's type.
  Compare types with `typeId`, which is unique; names are not.
- A type id is the same in every build of a program, but it is not a type's name: don't store it or send it.

## Where a call was written: `Location` and `@tracksCaller`

`Location.here()` is the place in the source where it is written: a file, a line and a column. A function marked
`@tracksCaller` gets the place it was *called from*, as `Location.caller()`, without its callers passing anything. A
scheduler can so show where each task was registered, and a helper that calls a tracked function, if it is tracked
itself, passes its own caller's place on. `functionName(f)` is the name of a function you write there:

```ceesafe
struct Task {
    at: Location;
    every: u32;
}

@tracksCaller
fn schedule(every: u32) -> Task => Task { at: Location.caller(), every: every };

@tracksCaller
fn daily() -> Task => schedule(86400); // passes its caller's place on

fn prune() {}

fn main() {
    let first = schedule(60);
    let second = daily();
    Console.writeLine($"every {first.every}s, registered at {first.at}");
    Console.writeLine($"every {second.every}s, registered at {second.at}");
    Console.writeLine(Location.here().line());
    Console.writeLine(functionName(prune));
}
```

```text
every 60s, registered at main.cee:15:17
every 86400s, registered at main.cee:16:18
19
prune
```

- A location's file is relative to its package's root (`src/console/kernel.cee`), a dependency's after the
  package's name (`httpserver/src/router.cee`), so a build does not depend on where the sources are. `loc.file()`,
  `loc.line()` and `loc.column()` are its parts; a `Location` is Copy and any struct can keep one.
- `Location.caller()` is only in a `@tracksCaller` function: anywhere else the compiler offers to add the attribute.
  Read it into a local before a closure that needs it.
- The attribute is not part of the function's type: `let f = schedule;` makes a value that reports where `schedule`
  was named. An interface method can be `@tracksCaller`; then every impl is, and a call through `dyn` or a bound
  passes the caller's place too.
- `functionName` takes a name, not a value: a function value is only an address, and has no name at run time.

## Next

[Functions and closures](closures.md).

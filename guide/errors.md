# Errors

CeeSafe has two kinds of failure, and keeps them apart:

- **Recoverable errors** are values: a function that can fail returns `Result<T, E>`, and the caller decides what to
  do. Allocation failure and I/O errors are of this kind.
- **Bugs** stop the program: an index out of bounds, an integer overflow, dividing by zero, unwrapping an error or a
  `null`. This is a **panic**: the program prints the reason and where it happened, and exits at once. There is no
  unwinding and no catching.

## `Result`

```ceesafe
enum ParseError {
    Empty,
    BadDigit(u8),
    TooLarge,
}

fn parse(text: StringView) -> Result<u32, ParseError> {
    if (text.length == 0) {
        return Err(ParseError.Empty);
    }
    var value: u32 = 0;
    for (c in text.bytes()) {
        if (c < '0' || c > '9') {
            return Err(ParseError.BadDigit(c));
        }
        let next = value.checkedMul(10);
        if (next == null) {
            return Err(ParseError.TooLarge);
        }
        value = next! + (c - '0') as u32;
    }
    return Ok(value);
}

fn main() {
    match (parse("2026")) {
        Ok(n) => { Console.writeLine(n); }
        Err(ParseError.BadDigit(c)) => {
            Console.write("not a digit: ");
            Console.writeLine(c);
        }
        Err(_) => { Console.writeLine("no number"); }
    }
    match (parse("20x6")) {
        Ok(n) => { Console.writeLine(n); }
        Err(ParseError.BadDigit(c)) => {
            Console.write("not a digit: ");
            Console.writeLine(c);
        }
        Err(_) => { Console.writeLine("no number"); }
    }
}
```

```text
2026
not a digit: 120
```

`Result<T, E>` is an enum with two variants, `Ok(T)` and `Err(E)`, matched without a type prefix. `T` may be `void`
(`Result<void, E>`, with `Ok()`); `E` is usually an enum of the ways the function can fail.

## `?`: pass the error on

In a function that returns a `Result` with the same error type, `e?` is the value inside `Ok`, or returns the `Err`
to the caller at once. Every local is destroyed on the way out, as for any `return`.

```ceesafe
enum ParseError {
    Empty,
    BadDigit(u8),
}

fn digit(c: u8) -> Result<u32, ParseError> {
    if (c < '0' || c > '9') {
        return Err(ParseError.BadDigit(c));
    }
    return Ok((c - '0') as u32);
}

fn twoDigits(text: StringView) -> Result<u32, ParseError> {
    if (text.length != 2) {
        return Err(ParseError.Empty);
    }
    return Ok(digit(text[0])? * 10 + digit(text[1])?);
}

fn main() {
    Console.writeLine(twoDigits("42")!);
    match (twoDigits("4x")) {
        Ok(n) => { Console.writeLine(n); }
        Err(_) => { Console.writeLine("not two digits"); }
    }
}
```

```text
42
not two digits
```

The same works on optionals: `o?` returns `null` from a function that returns an optional.

Where the error types differ, `?` converts in one step, if a declaration says how. The function's error enum may hold
the other error in a variant marked `@from`; or the other error's type may have a method marked `@into`, of the form
`fn name(this) -> F`, that makes the function's error of it (one such method per type):

```ceesafe
enum LoadError {
    @from Parse(ParseError), // `?` on a Result<_, ParseError> returns Err(LoadError.Parse(e))
    Missing,
}

enum ParseError {
    Empty,
}

struct Refused {
    line: u32;
    text: String;

    @into
    fn error(this) -> LoadError => LoadError.Missing; // `?` on a Result<_, Refused> returns Err(e.error())
}

fn parse(text: StringView) -> Result<u32, ParseError> => if (text.length == 0) Err(ParseError.Empty) else Ok(1);

fn find(line: u32) -> Result<u32, Refused> => Err(Refused { line: line, text: String.from("no such line")! });

fn load(text: StringView) -> Result<u32, LoadError> => Ok(parse(text)? + find(7)?);

fn main() {
    match (load("x")) {
        Err(LoadError.Missing) => { Console.writeLine("missing"); }
        _ => { Console.writeLine("other"); }
    }
}
```

```text
missing
```

`@from` keeps the error; `@into` is for an error the function's type cannot hold, or should not: the method takes the
error by value, so what it does not keep (the `String` here) is destroyed. Only `?` converts: `return Err(e)` names
the variant or calls the method itself.

## Leaving on an error or a missing value

Where a function should stop on an error but has another result to give than the error, take the `Result` apart with
a pattern and an `else` block that leaves: `let Ok(n) = e else { … };`. For an optional whose value you do not need,
`o ?? { … };` is a statement whose block runs when `o` is `null`; the block must leave, by `return`, `break`,
`continue` or a call that does not return:

```ceesafe
fn size(text: StringView) -> Result<usize, StringView> => if (text.length == 0) Err("empty") else Ok(text.length);

fn report(text: StringView, slot: u32?) -> usize {
    let Ok(n) = size(text) else {
        Console.writeLine("nothing to measure");
        return 0;
    };
    slot ?? {
        Console.writeLine("no slot");
        return n;
    };
    return n + 100;
}

fn main() {
    Console.writeLine(report("abc", Some(1)));
    Console.writeLine(report("abc", null));
    Console.writeLine(report("", Some(1)));
}
```

```text
103
no slot
3
nothing to measure
0
```

`??` is for optionals only; on a `Result`, `let Ok(_) = e else { … };` leaves on an error and keeps nothing.

## `!`: this cannot fail

`e!` is the value inside `Ok` (or a present optional's value). If it is an `Err` (or `null`), the program panics. Use
it where failure would be a bug, or in small programs and tests where stopping is the right answer:

```ceesafe
fn main() {
    var names = Vector<StringView>.create();
    names.push("ada")!;                  // allocation failure stops this program
    names.push("grace")!;
    Console.writeLine(names.length);
}
```

```text
2
```

## Allocation failure is a value

Every operation that allocates returns a `Result<…, AllocError>`: `Box.create`, `Vector.push`, `String.append`,
`Arena.alloc` and the rest. A program that must survive running out of memory, such as a kernel, handles it; a
program that need not, writes `!` or passes it on with `?`:

```ceesafe
struct Node {
    value: i32;
    next: Box<Node>?;
}

fn push(head: Box<Node>?, value: i32) -> Result<Box<Node>, AllocError> =>
    Box.create(Node { value: value, next: head });

fn build(n: i32) -> Result<Box<Node>?, AllocError> {
    var head: Box<Node>? = null;
    for (i in 0..n) {
        head = push(move head, i)?;
    }
    return Ok(head);
}

fn main() {
    match (build(3)) {
        Ok(list) => { Console.writeLine(list!.value); }
        Err(AllocError.OutOfMemory) => { Console.writeLine("out of memory"); }
    }
}
```

```text
2
```

The test suite runs every allocating program again with each allocation failing in turn, to check that every
failure path cleans up after itself.

## Panics

A panic prints the reason and the source location, and exits with status 134:

<!-- ceesafe: panics -->
```ceesafe
fn main() {
    let values = [1, 2, 3];
    var i: usize = 0;
    while (true) {
        Console.writeLine(values[i]);
        i += 1;
    }
}
```

```text
1
2
3
```

Here the fourth read stops the program with `panic: index out of bounds` and the file and line of `values[i]`.
Panics never run `drop` blocks or deferred statements: the program is in a state its author did not expect, so
nothing more of it runs.

## I/O errors

Files, sockets and processes report `IoError`, a built-in enum (`NotFound`, `PermissionDenied`, `AlreadyExists`, …,
`Other(code)`), whose `message()` is the C library's text:

<!-- ceesafe: exits 1 -->
```ceesafe
fn main() -> i32 {
    match (File.open("/no/such/file")) {
        Ok(file) => {
            Console.writeLine("opened");
            return 0;
        }
        Err(e) => {
            Console.writeLine(e.message());
            return 1;
        }
    }
}
```

```text
No such file or directory
```

## Functions that cannot panic

A panic ends the whole program. Where that must not happen, say so, and the compiler checks it:

```ceesafe
@neverPanics
fn port(line: Slice<u8>, at: usize) -> u32 {
    if (line.get(at) is Some(b)) {
        return *b as u32;
    }
    return 0;
}
```

`@neverPanics` holds for everything the function does and calls. An operation that may panic is an error, N0374, with the
chain of calls that leads to it. What to write instead:

| May panic | Cannot |
|---|---|
| `values[i]` | `values.get(i)`, an optional; `values[i]` after `if (i < values.length)`; `for (v in values)` |
| `values[a..b]`, `text[a..b]` | `values.range(a, b)`, `text.range(a, b)`, an optional |
| `a + b` | `a.checkedAdd(b)`, an optional; `a.wrappingAdd(b)`; `a + b` where a test bounds both |
| `a / b` | `a / b` after `if (b > 0)` |
| `r!` | `r?`, `o ?? fallback`, `match` |

A test counts for a local and for a field, until something may change it: an assignment, or a call that takes `borrow mut`
of it or of the value that holds it. A slice's `get` lends the element, so read it through `*`:

```ceesafe
struct Table {
    slots: Vector<u64>;

    @neverPanics
    fn slot(borrow this, at: usize) -> u64 => if (at < this.slots.length) this.slots[at] else 0;

    @neverPanics
    fn first(borrow this) -> u64 => match (this.slots.get(0)) {
        Some(slot) => *slot,
        null => 0,
    };
}
```

A function of your own package needs no attribute to be called. One of another package, the library's too, needs it: only
its author can promise that it stays so. In the library, searching and splitting text, `HashMap`, sorting, and reading and
writing numbers have it; `RefCell.read` and `Mutex.lock`, which panic by what they document, have not.
The [API pages](../spec/api/core.md) show it on each function. `Console.writeLine($"…")` and `String.format` work too, if
what they show does. The iterator chains (`filter`, `map`) do not: they call a closure they keep, which may panic. Write a
`for` loop there.

A function you are given, or a method behind `dyn`, may do anything, so a call of it may panic too. Put the attribute on
its type, and every value of the type is checked where it is made:

```ceesafe
struct Route {
    handle: @neverPanics fn(u32) -> u32;
}

interface Codec {
    @neverPanics
    fn size(borrow this, bytes: Slice<u8>) -> usize;
}

@neverPanics
fn serve(route: borrow Route, codec: borrow dyn Codec, line: Slice<u8>) -> u32 {
    return if (codec.size(line) > 64) 0 else route.handle(1);
}
```

`Route { handle: (n) => n + 1 }` is then N0374 at the `+`, and so is an operation that may panic in an `impl` of `Codec`. A
`@neverPanics fn(u32) -> u32` can be given where an `fn(u32) -> u32` is wanted, not the other way round.

A function that needs something of its caller says so with `requires` ([Debugging](debugging.md)). It may then have the
attribute, and use what it requires; whoever calls it from a `@neverPanics` function must show the condition first:

```ceesafe
@neverPanics
fn length(frame: Slice<u8>, at: usize) -> u32
    requires (at + 4 <= frame.length)
    => frame.readBE<u32>(at);

@neverPanics
fn lengths(frame: Slice<u8>, count: borrow mut Vector<u32>) -> Result<void, AllocError> {
    var at: usize = 0;
    while (at <= frame.length && frame.length - at >= 4) {
        count.push(length(frame, at))?;
        at += 4;
    }
    return Ok();
}
```

Without the test in the `while`, the call is N0374. The library's `splitAt`, `copyWithin`, `readBE`, `writeBE` and their
like, and a vector's `insert`, `remove` and `swapRemove`, are called the same way: `if (at < v.length) { v.remove(at); }`.
After something that may change the vector the test must be made again.

Where you know that an operation cannot fail and the compiler cannot see it, `@neverPanics(trusted)` says so. The body is
then not checked, callers rely on it, and a `Never panics:` line must give the reason:

```ceesafe
/// The letter for `n`, from A to P.
/// Never panics: a number masked by 15 is below 16, the length of the text.
@neverPanics(trusted)
fn letter(n: usize) -> u8 => "ABCDEFGHIJKLMNOP"[n & 15];
```

Nothing becomes unsafe by it: if the reason is wrong, the program panics as it would have. `ceesafec audit` lists these
claims, your dependencies' too.

What the attribute does not cover ([type-system.md](../spec/type-system.md) §32.6):

- running out of stack, and the system ending the program for want of memory;
- a stop of the runtime's own, as when an executor has no memory for a task;
- a panic of a thread the function did not start: it ends the whole program;
- a claim, or an attribute on a C function, that is wrong;
- that the function returns at all, or returns the right value.

## Next

[Memory and allocation](memory.md).

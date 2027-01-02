# Functions and closures

## Functions are values

A function can be stored in a variable and passed as an argument. Its type is written `fn(parameter types) -> result`:

```ceesafe
fn double(x: i32) -> i32 => x * 2;
fn negate(x: i32) -> i32 => -x;

fn applyTwice(f: fn(i32) -> i32, value: i32) -> i32 => f(f(value));

fn main() {
    Console.writeLine(applyTwice(double, 3));
    var op: fn(i32) -> i32 = double;
    op = negate;
    Console.writeLine(op(5));
}
```

```text
12
-5
```

A function value is one pointer, and calling it is an indirect call.

## Closures

A closure is a function written inline, `(parameters) => body`, that can use the variables around it. It borrows
what it captures, so it is a kind of borrow: its type is `borrow fn(…) -> R` if it only reads what it captures,
and `borrow mut fn(…) -> R` if it changes something.

```ceesafe
fn countIf(values: Slice<i32>, keep: borrow fn(i32) -> bool) -> i32 {
    var n = 0;
    for (v in values) {
        if (keep(v)) {
            n += 1;
        }
    }
    return n;
}

fn forEach(values: Slice<i32>, visit: borrow mut fn(i32)) {
    for (v in values) {
        visit(v);
    }
}

fn main() {
    let values = [3, 8, 1, 9, 4];
    let limit = 4;
    Console.writeLine(countIf(values[..], (v) => v > limit));     // captures `limit`
    var total = 0;
    forEach(values[..], (v) => { total += v; });                   // changes `total`
    Console.writeLine(total);
    let twice = (x: i32) => x * 2;                                  // captures nothing: a plain fn
    Console.writeLine(twice(21));
}
```

```text
2
25
42
```

- Parameter types can be left out where the expected type gives them, as in the calls above.
- The body is an expression, or a block: `(v) => { total += v; }`. Without an expected type, a block's result type
  is its first `return`'s: `let f = () => { let a = 3; return a + 1; };` returns an `i32`. A first `return Ok(x)`
  takes its error type from a `?` before it, so `() => { let a = query(n)?; return Ok(a + 1); }` needs no annotation
  in `Async.blocking`.
- A closure that captures nothing is an ordinary function value, and can be stored anywhere a function can.

### Closures do not outlive their block

Because a closure borrows its captures, the borrow checker treats it like any borrow: it cannot be returned from
the function that made it, kept in a struct that outlives what it captured, or kept after a captured variable
changes. That makes closures free of allocation and safe to use in kernels.

A struct holds a borrowed closure as it holds any borrow: with a region parameter. The field is called by its
name.

```ceesafe
struct Rule<region r> {
    test: borrow(r) fn(i32) -> bool;
}

fn main() {
    let limit = 10;
    let rule = Rule { test: (v) => v < limit };
    Console.writeLine(rule.test(4));
    Console.writeLine(rule.test(40));
}
```

```text
true
false
```

A struct that owns its closure holds a boxed one (next section): `onPress: Box<dyn fn(i32) -> i32>`, called as
`b.onPress(4)`.

### A closure that keeps a borrow

A closure may keep, in one thing it captures, a view of another thing it captures. Calling it once is fine. Calling
it again is not, if it also changes what it viewed: the first call's view would be of text that has moved. So a call
of such a closure borrows the closure for as long as the view is kept, and a second call is an error, as a second
`step(mut w)` is for a struct.

<!-- ceesafe: fail N0241 -->
```ceesafe
struct Line<region r> {
    words: borrow mut(r) Vector<StringView<r>>;
    text: StringView<r>;
}

fn keepFirst(l: Line) {
    l.words.push(l.text)!;
}

fn main() {
    var text = String.from("one")!;
    var words = Vector<StringView>.create();
    let add = () => {
        text.append(" more")!;
        keepFirst(Line { words: borrow mut words, text: text.view() });
    };
    add();
    add();
    Console.writeLine(words[0]);
}
```

```text
main.cee:18:5: error[N0241]: cannot borrow 'add' as mutable while 'add' is borrowed
   |
18 |     add();
   |     ^^^
   = note: 'add' is borrowed here (17:5)
   = note: the borrow is used later here (18:5)
   = note: a call of a closure borrows it, and this call keeps that borrow: the closure stores, through a capture, what another capture holds or refers to, here (15:9)
```

With one `add();` the program prints `one more`.

Such a closure cannot be passed to a function, stored in a field or captured by another closure either (N0298):
whoever takes a `borrow mut fn()` may call it twice, and its type does not say what a call keeps. Call it in the
function that makes it, or keep a value that holds no borrow: a copy of the text, or an index. The same holds for a
value that becomes a `borrow mut dyn`, when one of its methods keeps such a view. A closure that stores a view it
only captured, and one that changes nothing, can be passed on and called as often as you like.

### Owning closures

A `move` literal moves what it captures into the closure, so the closure can outlive the function that made it. It
is boxed, with an allocation you can see and handle, as a `Box<dyn fn(…) -> R>`. A closure that changes what it
captured is a `Box<dyn mut fn(…) -> R>`, and calling it needs exclusive access to the box.

```ceesafe
fn adder(n: u64) -> Box<dyn fn(u64) -> u64> {
    return Box.create(move (x) => x + n)!;
}

fn counter() -> Box<dyn mut fn() -> u64> {
    var count: u64 = 0;
    return Box.create(move () => {
        count += 1;
        return count;
    })!;
}

fn main() {
    let add2 = adder(2);
    Console.writeLine(add2(3));
    var next = counter();
    next();
    Console.writeLine(next());
    var steps = Vector<Box<dyn fn(u64) -> u64>>.create();
    steps.push(adder(1))!;
    steps.push(adder(10))!;
    var x: u64 = 0;
    for (step in steps) {
        x = step(x);
    }
    Console.writeLine(x);
}
```

```text
5
2
11
```

- The literal goes straight into `Box.create(…)` where a `Box<dyn fn…>` is expected; its parameter types come from
  there. Where the call's own `Result<Box<dyn fn…>, AllocError>` is expected, the call has that type, so a function
  with an error type of its own handles running out of memory instead of stopping:
  `let made: Result<Box<dyn fn(u64) -> u64>, AllocError> = Box.create(move (x) => x + n);`, then
  `made.mapErr((e) => MyError.OutOfMemory)?`.
- A captured variable is moved in, and cannot be used afterwards (a Copy one is copied). It cannot hold a borrow.
- The body changes the closure's own copy of what it captured, and cannot move it out.
- An async fn is a value of an `async fn(…) -> R` type, and an `async move` literal an owning async closure,
  `Box<dyn async fn(…) -> R>`: [Async tasks](async.md#async-functions-as-values).

## Methods that take closures

Slices, arrays (through `a[..]`) and vectors have `sortBy`, `forEach`, `any`, `all` and `partitionPoint`, and
vectors `retain`:

```ceesafe
struct Reading {
    sensor: u32;
    celsius: f64;
}

fn main() {
    var readings = Vector<Reading>.create();
    for (i in 0..8u32) {
        readings.push(Reading { sensor: i % 3, celsius: 18.5 + (i as f64) * 0.75 })!;
    }
    let limit = 20.0;
    readings.retain((r) => r.celsius > limit);
    readings.sortBy((a, b) => if (a.celsius > b.celsius) -1 else if (a.celsius < b.celsius) 1 else 0);
    var sum = 0.0;
    readings.forEach((r) => { sum += r.celsius; });
    Console.writeLine(readings.length);
    Console.writeLine(readings[0].celsius);
    Console.writeLine(readings.any((r) => r.sensor == 0));
}
```

```text
5
23.75
true
```

`sortBy` is an introsort: it allocates nothing and runs in O(n log n), but it is not stable. Sorted, reversed and
duplicate-heavy input take about one pass. Its comparator returns a
negative number, zero or a positive number. These methods are written in CeeSafe, in `lib/core/slices.cee`.

`partitionPoint` is the binary search: on a slice whose elements pass a test and then fail it, it returns the index
of the first that fails, or the length. For a slice sorted by a key, `entries.partitionPoint((e) => e.key < k)` is
where `k` is, or where it would go. Prefer it to a search loop of your own: its number of steps depends on the
length alone, which made it nearly twice as fast as a loop that ends when two bounds meet.

In an async fn, they take async closures too: `await readings.forEach(async (r) => await upload(r))` calls the
closure on each element and waits for each call. Such a call is a task, so it needs its `await`. The same holds for
your own functions: a function marked `@effectsOf(f)` for its closure parameter `f` waits for an async `f`. It must
then only call `f`, or pass it on to another such function. It must not store it.

## Trailing blocks

When a closure with no parameters is a call's last argument, it can be written after the call as a block. Without
other arguments, the parentheses can go too:

```ceesafe
fn twice(f: borrow mut fn()) {
    f();
    f();
}

fn after(n: i32, f: borrow fn() -> i32) -> i32 => n + f();

fn main() {
    var count = 0;
    twice { count += 1; }
    twice() { count += 10; }
    let k = after(5) { return 2; };
    Console.writeLine(count);
    Console.writeLine(k);
}
```

```text
22
7
```

`twice { … }` is `twice(() => { … })`. A statement that ends with the block needs no `;`, as after an `if`. A closure
that takes parameters is written in the parentheses: `each((x) => { … })`.

## Builder blocks

A builder body draws each statement's value into its target when the statement ends. It is how CeeUI writes views,
as SwiftUI does, and nothing in it is particular to UI. The target is a struct marked `@builder(m)`, and each value is
drawn with its method `m`:

```ceesafe
@builder(write)
struct Html {
    text: String;
}

struct Words<region r> {
    text: StringView<r>;

    fn write(this, html: borrow mut Html) {
        html.text.append(this.text)!;
    }
}

struct Tag<region r> {
    name: StringView<r>;
    content: borrow mut(r) fn(borrow mut Html);

    fn write(this, html: borrow mut Html) {
        html.text.format($"<{this.name}>")!;
        (this.content)(mut html);
        html.text.format($"</{this.name}>")!;
    }
}

fn tag<region r>(name: StringView<r>, content: borrow mut(r) @builder fn(borrow mut Html)) -> Tag<r> =>
    Tag { name: name, content: content };

fn words<region r>(text: StringView<r>) -> Words<r> => Words { text: text };

@builder fn page(items: Slice<StringView>, html: borrow mut Html) {
    tag("ul") {
        for (item in items) {
            tag("li") { words(item); }
        }
    }
}

fn main() {
    var html = Html { text: String.create() };
    let items = ["one", "two"];
    page(items[..], mut html);
    Console.writeLine(html.text.view());
}
```

```text
<ul><li>one</li><li>two</li></ul>
```

In `page`, `words(item);` is `words(item).write(mut html);`. A block given for a `@builder fn(…)` parameter is a
builder body too, and its target takes the name of the one around it (`html` here). `if`, `match` and loops draw what
their blocks make. A `void` call, a `let`, and `let _ = value;` draw nothing. Outside a builder body, a value that
could have been drawn and was dropped is warning N0410.

## Effect lists

In kernel code, a callback may run where sleeping or allocating is forbidden. A function type can say what its
functions may do: `@effects() fn(i32)` may neither sleep nor allocate, and `@effects(alloc) fn(i32)` may allocate but
not sleep. The compiler checks every function and closure given for it. See [Kernel code](kernel.md).

```ceesafe
fn onEach(values: Slice<u32>, f: borrow mut @effects() fn(u32)) {
    for (v in values) {
        f(v);
    }
}

fn main() {
    var largest: u32 = 0;
    let values = [4u32, 11, 7];
    onEach(values[..], (v) => {
        if (v > largest) {
            largest = v;
        }
    });
    Console.writeLine(largest);
}
```

```text
11
```

## Floats

`f32` and `f64` follow IEEE 754: no operation on them panics, and NaN and the infinities behave as specified. They
print as the shortest text that reads back as the same value.

```ceesafe
fn mean(values: Slice<f64>) -> f64 {
    var sum = 0.0;
    for (v in values) {
        sum += v;
    }
    return sum / round<f64>(values.length);
}

fn main() {
    let samples = [1.5, 2.25, 4.0];
    let m = mean(samples[..]);
    Console.writeLine(m);
    Console.writeLine(m.sqrt());
    Console.writeLine(truncate<i64>(m * 1000.0));
    Console.writeLine(0.1 + 0.2);
}
```

```text
2.5833333333333335
1.6072751268321592
2583
0.30000000000000004
```

Integers become floats with `as` when exact (`i32 as f64`) or `round<f64>(n)`; floats become integers with
`truncate<T>(x)` (toward zero; out of range stops the program), `checkedTruncate` or `saturatingTruncate`. Kernel
code compiles with `--no-float`, which rejects float types altogether.

### Math methods

Every float has its math as methods, in its own type: an `f32`'s results are `f32`.

| Methods | What they compute |
|---|---|
| `sqrt`, `abs`, `floor`, `ceil`, `min(g)`, `max(g)` | correctly rounded or exact; `min` and `max` give NaN if either is NaN |
| `trunc`, `round`, `roundEven`, `copySign(g)` | toward zero, half away from zero, half to even; `x`'s magnitude with `g`'s sign |
| `exp`, `exp2`, `expM1`, `ln`, `log2`, `log10`, `ln1p`, `pow(y)` | `expM1` is e^x − 1 and `ln1p` is ln(1 + x), exact near 0 |
| `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(x)` | radians; `y.atan2(x)` is the angle of the point (x, y) |
| `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh`, `cbrt`, `hypot(g)` | `hypot` is √(x² + g²) without overflow on the way |
| `fma(y, z)`, `remainder(g)`, `truncatingRemainder(g)` | x × y + z rounded once; IEEE's remainder (to the nearest quotient) and C's `fmod` (to the quotient toward zero) |
| `scaleB(n)`, `logB()` | x × 2ⁿ (`n` an `i32`), and x's exponent: `x.scaleB(-truncate<i32>(x.logB()))` lies in [1, 2) |

```ceesafe
fn main() {
    let x = 2.0;
    Console.writeLine(x.pow(10.0));
    Console.writeLine(1.0.exp());
    Console.writeLine(1000.0.log10());
    Console.writeLine(0.0.atan2(-1.0));
    Console.writeLine(2.5.round());
    Console.writeLine(2.5.roundEven());
    Console.writeLine(0.1.fma(10.0, -1.0));
    Console.writeLine((-1.0).ln());
}
```

```text
1024
2.718281828459045
3
3.141592653589793
3
2
5.551115123125783e-17
NaN
```

The transcendental ones (from `exp` to `logB` in the table) are the C library's functions, so a result's last bit
is the platform's, and the interpreter gives the same as the build. The platform is the system the program runs on,
not the C compiler: on Windows they are the system's ucrtbase.dll's whether `cl`, clang or MinGW's gcc built the
program, so those builds agree bit for bit (the interpreter there may still differ in the last bit). They follow C: `(-1.0).ln()` is NaN, `0.0.ln()`
is `-Infinity`, `1000.0.exp()` is `Infinity`, and none panics. `--profile freestanding` has only the others: the
kernel has no C library.

## Next

[Threads](threads.md).

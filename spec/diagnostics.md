# Diagnostics

Status: M1 increment 1a. Lists every diagnostic code the compiler can emit. Codes are stable:
a retired code is never reused. Source of truth in code: `DiagnosticCodes`
(`src/diagnostics/catalog.cee`).

## Format

```text
<path>:<line>:<column>: error[N0100]: expected ';', found 'let'
  |
2 |     let x = 1
  |              ^
```

- `<path>` is the path as given on the command line (never made absolute), so output is reproducible. A package's
  files are named by their path from the package's directory, and a dependency's from the current directory
  (`../alpha/src/util.cee`; ADR 0082 §2.1); the JSON form also names the file's `package`.
- Line and column are 1-based. Columns count UTF-16 code units (grammar.md §1.1).
- Diagnostics are emitted in the order they are found. The lexer finishes before the parser starts,
  so all lexical errors of a file come before its syntax errors.
- `--diagnostics-format=json` gives the same diagnostics as one JSON document, with fixes, and `ceesafec explain
  <code>` prints a code's row (M12; `tooling.md` §5).

## Recovery policy

The parser reports **one** diagnostic per broken statement or item, then re-synchronises
(grammar.md §3). The parse-fail corpus enforces this: each test lists exactly the expected
diagnostics, so any cascade fails the test.

## Codes

### Lexer (N0001–N0099)

| Code | Meaning | Example |
|---|---|---|
| N0001 | Unexpected character (including non-ASCII outside literals and comments) | `let a = 1 # 2;` |
| N0002 | *(unassigned)* | |
| N0003 | Unterminated block comment | `/* ...` at EOF |
| N0004 | Integer literal does not fit in 64 bits | `18446744073709551616` |
| N0005 | Unterminated string literal (newline or EOF before `"`) | `"abc` |
| N0006 | Invalid escape sequence, or `\u{...}` that is not a Unicode scalar value; a NUL byte in a `c"…"`, or in the left operand of a constant `+` whose right operand is one (ADR 0087 §2.4, §2.7) | `"\q"`, `"\u{D800}"` |
| N0007 | Invalid char literal: empty, more than one character, or unterminated | `''`, `'ab'` |
| N0008 | Invalid digit for the radix, or no digits after a radix prefix | `0b102`, `0x` |
| N0009 | Unknown literal suffix | `12abc`, `1f32` (float suffix needs a float literal) |
| N0010 | Misplaced digit separator `_` (must sit between two digits) | `1__0`, `0x_FF`, `1_.5` |
| N0011 | A raw `"""` string literal laid out wrongly: text after the opening `"""` on its line, or a content line that is not blank and is indented less than the closing `"""` (`grammar.md` §1.6, ADR 0074 §2.6) | `""" x`, a line left of the closing `"""` |

### Parser (N0100–N0199)

| Code | Meaning | Example |
|---|---|---|
| N0100 | Expected a specific token; a `fn` in an enum's body, whose functions are written in an `impl` block (ADR 0107); `::`, which CeeSafe writes `.` (`grammar.md` §1.7); the forms other languages write, each with what CeeSafe writes instead (below) | missing `;`, `(` after `if`, `}` before `fn`, `Colour::Red`, `if x > 2 {`, `(1, 2)`, `let mut n` |
| N0101 | Expected an item (`fn` or `const`) at the top level; `class Name`, which says CeeSafe has no classes and to declare a `struct` (ADR 0195 §2.3); `type Name = …`, which says CeeSafe has no type aliases | `let x = 1;`, `class Foo {}`, `type Id = i32;` |
| N0102 | Expected an expression; at a `\|`, that a closure is written `(a) => a + 1` | `let a = ;`, `\|a\| a + 1` |
| N0103 | Comparison operators chained | `a < b < c` |
| N0104 | Invalid assignment target | `1 = 2;`, `f() = 3;` |
| N0105 | Expected a type, or `Self` where it names no type (outside an interface, an `impl` or a struct's or enum's body, ADR 0086 §2.2) | `fn f(x: ) {}` |
| N0106 | Namespace declaration not first in the file | `fn a() {}` then `namespace X;` |
| N0107 | Expected a field or `fn` inside a struct body; an imported union with no member, or a union inside an anonymous union member (ADR 0041 §3.2) | `struct A { 42; }` |
| N0108 | Expected a `match` pattern (`_`, a literal, string or range, a name, `name @ P`, `(P)`, `[…]`, or `E.V(…)`); a float literal, which is no pattern: bind the value and compare it with `==` (ADR 0228 §2.3) | `match (n) { + => { } }`; `v is V.Real(1.5)` |
| N0109 | An `import` declaration after an item | `fn a() {}` then `import geometry;` |
| N0110 | Nested more than 1,000 levels deep (grammar.md §2.2: blocks, statements, types, patterns, unary operands, and each link of an operator, call or member chain). The rest of the file is not parsed | 1,000 nested parentheses; a sum of 1,001 terms |

**Forms from other languages.** Where a program writes what Rust, C#, Swift or TypeScript would, the parser reports
one error that names CeeSafe's form, and goes on as if that form had been written, so nothing else follows from it:

| Written | Message ends | Code |
|---|---|---|
| `if x > 2 {`, `while n > 2 {` | a condition is written in parentheses, `if (x > 2) { … }` | N0100 |
| `if let Some(n) = found {` | CeeSafe has no `if let`: write `if (value is Some(n)) { … }` | N0100 |
| `match x {` | the value matched is written in parentheses, `match (x) { … }` | N0100 |
| `for x in xs {` | a `for` loop's variable and sequence are written in parentheses, `for (x in xs) { … }` | N0100 |
| `Some(v) if v > 3 => …` | an arm's guard is written in parentheses, `Some(v) if (v > 3) => …` | N0100 |
| `Some(v) => return v,` in a `match` statement | an arm's body is a block, `=> { return v; }` | N0100 |
| `let p = (1, 2);`, `p: (i32, i32)` | a tuple is taken apart where it is written, `let (a, b) = (1, 2);` or `match (a, b)`, and a tuple type is a function's result, `-> (A, B)` (ADR 0285); values kept together are a struct | N0100 |
| `let mut n = 1;` | a variable that changes is `var n = …;`; the statement is taken as that `var` | N0100 |
| `type Id = i32;` | CeeSafe has no type aliases: write the type where it is used, or declare a struct that holds it | N0101 |
| `\|a\| a + 1` | a closure is written `(a) => a + 1` | N0102 |
| `&T`, `&mut T` (a type) | a borrow's type is `borrow T` or `borrow mut T`, text is `StringView` and a slice is `Slice<T>` | N0105 |
| `&x`, `&mut x` | a borrow is written `borrow x` or `borrow mut x`; an argument is lent as `f(x)` or `f(mut x)` | N0102 |
| `self`, `&self`, `&mut self` (a receiver) | the receiver is written `this`, `borrow this` or `borrow mut this` | N0100 |
| `f().await` | `await` is written before the call, `await f()` | N0100 |
| `pub`, `trait` | `public`, `interface` | N0101 |
| `None`, `self` (a value; from the checker) | an optional without a value is `null`; a method's receiver is `this` | N0200 |
| `a.len()` (from the checker) | its length is the field `length` | N0200 |

### Names, types and flow (N0200–N0299)

**Suggestions** (ADR 0065). A member that does not exist (N0200, N0230, N0234 on a number) names
up to three it might be: the type's members within a few edits of it, then those whose doc comment mentions it
(`TextWriter.unsigned` gives `signed`, `decimal` or `hex`); for a built-in type (`Process`, `Console`, …) the members
the built-in types page lists for it, the longest shared start first (the type's own close members are looked for
before any other type's, so `Console.WriteLine` gives `writeLine`); and for a small type with no close member, all
its members. A reserved word where a name goes (N0100) says so, once: the word is taken as the name, so a parameter,
field (`macro: u32;`) or variant (`move(u32)`) is parsed on as one (ADR 0195 §2.3).

A method that does not exist on a value that is not a struct (N0234) is treated the same: a number is offered its
built-in methods, the very names the checker accepts (`n.rotateLef(1)` gives `rotateLeft`), and the methods of its
impls; an enum, declared or the library's (`IoError`, a generic enum's instance), and any other type with an impl,
its own methods (ADR 0107) and its impls': the close ones, else all of them when they are at most six
(`e.zzz()` on an `IoError`: "it has 'message'"). "has no methods" is said only of a type that has none. A type
parameter with bounds is told that none of its bounds declares the method.

A name that nothing declares, where a type is expected or with type arguments (`Vec<i32>`, `Vec<i32>.new()`), is
reported as that, N0204 "unknown type" in a type and N0200 in an expression, before anything about its type
arguments, with up to three types of a close name: the built-in generic types, and the structs and enums the file
can name (`Vec` gives `Vector`). So is a capitalised name that is not found in an expression (`Vec.new()`). `Option`
and `Optional` are told how an optional type is written (`T?`).

A struct literal and a struct pattern name a type, so a name that nothing declares is N0204 "unknown type" there
too, with the same suggestions, with or without type arguments (`Vec<i32> { x: 1 }`, `p is Pont { x, y }`). "is not
a struct type" (N0234 in a literal) and "this pattern names another type than the value's" (N0205 in a pattern) are
said only of a name that is something: an enum, an interface, a function, a constant, a local, a built-in type. A
struct pattern of an unknown name is then checked as a pattern of the value's own type, so its bindings are
declared and the name is the one thing reported. A nested pattern refused under a reference payload or field
(type-system.md §15.2) likewise declares its names with the error type, so their uses report nothing more (ADR 0195
§2.2).

A borrow of an optional where an optional borrow is expected (`let r: borrow String? = borrow given;`) is N0205
"expected '(borrow String)?', an optional borrow, found 'borrow (String?)', a borrow of an optional", with the fix
`given.asBorrow()` (ADR 0195 §2.4.2); at an argument the two are converted, not reported (type-system.md §22.1).

One fault is one diagnostic. A struct pattern that would move a field out of a value whose type has a `drop` block
(N0252) is reported once, at the innermost struct pattern that refuses the move: a pattern around it, of a struct
that has a `drop` block too, does not report the same binding again. It reports only a binding of its own (two
fields refused are two diagnostics).

Semantic checks run only when every file parsed without errors.

| Code | Meaning | Example |
|---|---|---|
| N0200 | Name not found (variable, function, or built-in member) | `missing`, `Console.print(1)` |
| N0201 | Item defined twice in one scope: the package's `public` and `internal` items, or one file's `private` items with the package's items of that file (two files may each have a private item of one name, ADR 0230; a library item's name is not a clash since ADR 0075 §5: the package's item shadows it), or a C name declared twice by C functions, exports or `@repr` types, even in different packages (`type-system.md` §28.2, §28.5, ADR 0081 §2.2); or an item given a reserved built-in name (`type-system.md` §2) | two `fn twice()`; `fn strlen` in two `extern "C"` blocks; `struct Pool` |
| N0202 | Parameter declared twice | `fn f(a: i32, a: i32)` |
| N0203 | Local redeclares a local or parameter in scope (no shadowing of locals). Not for a trailing builder block's parameter, which takes its target's name (ADR 0357 §2.3) | `let x = 1; let x = 2;` |
| N0204 | Unknown type name | `fn f(a: int)` |
| N0205 | Type mismatch against the expected type | `let a: bool = 1;`, `if (n) {}` |
| N0206 | Integer literal out of range for its type | `256u8`, `let c: i8 = 128;` |
| N0207 | Operator not applicable to the operand types (includes mixed types, signed bitwise ops, negating unsigned values; `==` on an enum with payloads, or on slices or arrays of floats or structs, ADR 0072; a field without `==` under `@derive(Equal)`, ADR 0087 §2.3; `+` on views outside a constant or static initialiser, ADR 0087 §2.7) | `a + b` with `u8`/`i32`, `s & s` with `i32` |
| N0208 | `as` conversion that can lose information | `a as u32` with `a: i32` |
| N0209 | Wrong number of arguments | `two(1)` |
| N0210 | Not callable, or a function or built-in used as a value | `local()`, `let f = two;` |
| N0211 | Assignment to an immutable binding (`let`, parameter, constant, function), or an assignment or `borrow mut` of a const parameter (ADR 0083 §2.3) | `param = 3;` |
| N0212 | Local read before it is definitely assigned; a note names the `if`, `match` or loop that decides it, where one does (`lifetimes.md` §9) | `var x: i32; return x;` |
| N0213 | End of a non-`void` function is reachable (for a `never` function too, type-system §15.3); the end of the `else` block of a `let … else` is reachable (§15.5, ADR 0117), or of the block of an `a ?? { … };` statement (§8, ADR 0363) | `fn f() -> i32 { }`, `let Some(n) = v else { log(); };` |
| N0214 | `break`/`continue` outside a loop | `break;` at function level |
| N0215 | `return` with or without a value contradicts the return type, or `return` in a `never` function | `return 1;` in a `void` function |
| N0216 | Construct not supported in M1 (string values, member access, qualified types, generic arguments other than `truncate<T>`; floats and `char` until M11); also ceesafec's internal check that an expression with no value, which no diagnostic explains, never reaches code generation (a defect of ceesafec, ADR 0087 §9), and that the bounds of a bounded `impl` block are asked for only once they can be decided (ADR 0130 §2.6), and that every instance of a function has its declaration's flows (ADR 0131 §2.9) | `truncate<i32, u8>(x)` |
| N0217 | Not a constant expression, or constant evaluation would panic, in a constant's value, in an array length's constant expression (ADR 0143) or in literal arithmetic anywhere (type-system.md §6, ADR 0110), or a constant `+` of views longer than 16 MiB (ADR 0087 §2.7) | `const C: u8 = 200 + 100;`, `let big: u8 = 200 + 100;` |
| N0218 | Constant depends on itself | `const A: i32 = A + 1;` |
| N0219 | Invalid `main` signature | `fn main(args: i32)` |
| N0220 | `let` without initializer | `let a: i32;` |
| N0221 | `var` without type annotation or initializer | `var c;` |
| N0222 | A generic's substituted copy does not check for its type arguments, and no other error explains why (type-system §20.4) | `fn copyOf<M: Metrics + Copy>(m: borrow M) -> M => m;` used with `dyn Metrics`, which no value holds (ADR 0064 §3.1) |
| N0223 | *(unassigned)* | |
| N0224 | Value of type `void` used as a value, or a `let` of a `never` expression | `let d = nothing();` |
| N0225 | Expression statement that is not a call, an `await`, `?` or `!`, or `a ?? { … };` whose block leaves (ADR 0138 §5, ADR 0363); the block of such a statement that ends with a value | `1 + 2;`, `slot ?? { 0 };` |
| N0226 | `void` used other than as a return type, a `Result`'s success type or an optional's value (ADR 0394), or `never` other than as a function's return type; since ADR 0213 an instance at `void` of a generic struct with a field of that type, or of a generic enum whose variant would have a `void` payload beside others (a variant's one `void` payload makes a unit variant, §20.4) | `var e: void;`, `fn f(x: never)`, `Pair<void>` |
| N0227 | Struct contains itself by value (infinite size); reported at the field that closes the cycle. Also an interface that is its own supertrait (ADR 0086 §2.6) | `struct Node { next: Node; }` |
| N0228 | Duplicate member (field or function) in a struct, an associated constant named like a field, method, variant or another constant of its type (ADR 0074 §2.7), or a function of an enum's `impl` named like a variant, another function or an interface's method of the enum (ADR 0107); an impl's method (an inherited default too) named like the type's own method, or like another impl's of the same instance of an interface (ADR 0229 §2.1, ADR 0448: two interfaces, or two instances of one, may each give a method of one name); a second instance of an interface that has associated types or constants (ADR 0448 §3) | `struct D { a: i32; a: i64; }` |
| N0229 | Struct literal does not initialise every field; a struct pattern without `..` does not name every field (ADR 0123) | `Point { x: 1 }` |
| N0230 | Unknown field (in a literal, an access or a struct pattern), or a function named where a field was expected | `p.z`, `p.sum` |
| N0231 | Field initialised twice in a literal, or named twice in a struct pattern (ADR 0123) | `Point { x: 1, x: 2, y: 3 }` |
| N0232 | `this` outside a method, or a `this` parameter outside a struct | `fn f() -> i32 => this;` |
| N0233 | Method called as a static function, or a static function called on a value or through `I.f(…)`, which has no value to name its type by (ADR 0229 §2.3) | `Point.sum()`, `p.origin()` |
| N0234 | Field access, method call or literal on something that is not a struct (an optional has only `isSome` and `isNull`, ADR 0072) | `n.x` with `n: i32` |
| N0235 | A block branch of an `if` or `match` expression can complete, so it has no value (type-system.md §15.3) | `let a = if (c) { f(); } else 2;` |
| N0236 | A closure whose type cannot be inferred: a parameter without a type where no function or closure type is expected (type-system.md §36.2; a block body takes its first `return`'s type, ADR 0380) | `let f = (x) => x + 1;` |

### References and borrows (N0240–N0249; `lifetimes.md`)

N0240–N0245 come from the NIR borrow checker. It runs only on programs that type-check, and its
errors carry notes ("borrowed here", "'shown' holds the borrow from here", "the borrow is used later here"; `lifetimes.md` §9).

| Code | Meaning | Example |
|---|---|---|
| N0240 | Assignment to a place while it is borrowed (shared or mutable) | `let r = borrow x; x = 2; use(r)` |
| N0241 | Borrow conflicting with a live borrow | two live `borrow mut x`, or `borrow mut x` while `borrow x` is live |
| N0242 | Read of a place while it is mutably borrowed | `let m = borrow mut x; print(x); m = 1;` |
| N0243 | A place or temporary goes out of scope while borrowed | `let r = same(five()); use(r)` |
| N0244 | Returning a reference to a local or temporary (E1) | `return borrow x;` with `x` local |
| N0245 | Return-source errors (E2): missing or invalid `borrow(...)` list, a result derived from an unlisted parameter, or a deep result (one naming only regions of a parameter's referent, ADR 0074 §2.4) that borrows the referent's own storage; in a method of an impl of an interface, a result with a flow the interface's method lacks (type-system.md §21.1, ADR 0131); a result of a type parameter's type is checked as a scoped one (§25.7 rule 5); in a closure's body, a result that may hold a loan and is made from a capture, since the closure's environment is no source of its result (§36.2). For a result that holds a reference without being one (`Result<Slice<u8>, E>`), the message names a region parameter, not a source list (ADR 0228 §2.2); for a slice result of a function with no scoped parameter, a `static` table and `Slice<static, T>` | `fn f(a: borrow T, b: borrow T) -> borrow T`; `fn f(borrow this) -> Slice<r, u8> => this.buf[0..2]` |
| N0246 | Reference in a disallowed position: struct field, constant, `var` local, reference to reference, source list outside a return type. Since M4a this covers every scoped type, scoped results included (`type-system.md` §19.1) | `struct S { r: borrow i64; }` |
| N0247 | `borrow mut` or `mut` of something that is not a place (a shared `borrow 5` lends a temporary for the statement, ADR 0227 §2.1) | `borrow mut five()`, `take(mut five())` |
| N0248 | `borrow mut` (or a `borrow mut this` call) on an immutable place | `borrow mut param`, `shared.grow()` |
| N0249 | `mut` argument marker missing or misplaced (the receiver of `I.m(x, …)` too, ADR 0229 §2.3) | `take(x)` for `borrow mut`, `look(mut x)` for `borrow` |

### Moves and destruction (N0250–N0259; `type-system.md` §14)

N0212 and N0250–N0253 come from the NIR move checker (since M2c), which also runs only on
programs that type-check. A move while borrowed is reported by the borrow checker as N0240.

| Code | Meaning | Example |
|---|---|---|
| N0250 | Use of a value that was moved, on every path or on at least one (the message says which), including reading a partially moved struct as a whole; a `name @ P` pattern that moves its value while a binding under `P` moves part of it (ADR 0085 §2.5), or `P` takes it apart (ADR 0123 §2.6). A note says where the value was moved (ADR 0114 §2.2) | `consume(r); consume(r);` |
| N0251 | Move out of a place reached through a reference; since ADR 0075 `*r` of a referent that is not Copy; out of an array element that is not Copy (ADR 0198 §2.1: an array is never left with a hole; the message names `replace(mut a[i], …)` and `a[..].swap(i, j)`) | `let a = r.a;` with `r: borrow Pair` and `Pair.a` a move type; `let x = a[0];` with `a: [AtomicU64; 4]` |
| N0252 | Move of a field out of a value whose type has a `drop` block, by an expression or by a struct pattern that does not take the value apart: one with `..`, one outside the file that declares the struct, or one that tests a field (the message then says to bind every field and test what was bound; ADR 0123 §2.6) | `consume(o.res)` with `struct Owner { res: Res; drop {} }` |
| N0253 | Move out of a `using` binding | `using u = make(); consume(u);` |
| N0254 | `return`, `break`, `continue` or `defer` inside a deferred statement | `defer return 1;` |
| N0256 | `match` that does not cover every value (add the missing variants or `_`); arms with a guard do not count (ADR 0085 §2.2). Also a `let` without `else` whose struct pattern can fail (ADR 0123 §2.4) | `match (s) { Shape.Empty => { } }` |
| N0257 | Unreachable `match` arm: a duplicate pattern, or any arm after `_`; a guarded arm too, when earlier unguarded arms match all it does | `1 => { } 1 => { }` |
| N0258 | *Retired in M3c:* a non-Copy payload bound from a value scrutinee now moves out, and the match consumes the scrutinee (`type-system.md` §18.4) | — |
| N0259 | Invalid array (`type-system.md` §16): a length that is not a constant expression of type `usize` (a literal, a `usize` constant, or operators over them; ADR 0143) or a `usize` const parameter (ADR 0083 §2.7), from 1 to 2^48 − 1 (also in an instance: `Grouped<0>`, §20.5), or an array larger than 2^31 − 1 bytes (an element type that needs drop was N0259 until ADR 0198's phase 2); since ADR 0198 a repeat `[e; N]` of a non-Copy `e` that is not a static initialiser (`[AtomicU64.create(0); 4]`: use `AtomicU64.constant(0)` or `arrayFrom`); since M9b also `copyFrom` or `fill` on a slice whose element type is not Copy (§16.5), and since ADR 0071 a vector's `extend` or `resize`; since ADR 0090 `Vector.intoForeign` or `Vector.fromForeign` on a vector whose element type is not Copy (§23.3); since ADR 0075 `[]` where no slice is expected | `[String.create(); 2]`, `[i32; 0]`, `let e = [];` |

Arrays and slices otherwise reuse codes: indexing or slicing a non-array, a non-`usize` index,
or a bad `for` sequence or range is N0205; writing an element of a `let` array or through a
`Slice` is N0211; a slice in a field, a `var` local or an array element is N0246;
`borrow mut a[..]` of an immutable array is N0248; slicing a non-place is N0247. Since M9b, `copyFrom` or
`fill` on a `Slice` is N0211, on a slice of an immutable array N0248, and a source that is not a slice of the
element type N0205. Slices are
references, so the borrow checker reports their conflicts as N0240–N0245.

A conflict with a borrow (N0240 to N0243) has a note for a call that was given the borrowed value and whose callee
may keep it by a region parameter's bound alone (type-system.md §25.8, ADR 0134): "'pick' declares 'region b: a'
('b' outlives 'a'), so its result may hold the borrow passed here", or "… so it may store the borrow passed here
through another argument".

### Region parameters (N0270–N0279; `type-system.md` §25, M6x)

| Code | Meaning | Example |
|---|---|---|
| N0270 | A scoped field or payload in a struct or enum without region parameters | `struct S { v: StringView; }` |
| N0272 | Storing a value through a `borrow mut` parameter whose loans the signature does not let flow into it, or storing a value with any loan into a `static mut` (ADR 0067); a closure that stores one capture's loan through another is such a store where the closure is made (type-system.md §36.2, ADR 0131) | `fn put(v: borrow mut Vector<StringView>, s: StringView) { v.push(s)!; }` |
| N0273 | An unknown region name, region arguments on a type without region parameters, the wrong number of them, or `static` in a parameter's type (ADR 0068); a region parameter's bound that is not another region parameter in scope: an unknown name, a type, `static`, the region itself, a bound written twice, or a cycle (type-system.md §25.8, ADR 0134) | `StringView<nowhere>`, `Plain<r>`, `fn f<region a: nosuch>(…)` |
| N0274 | A generic used with a scoped type argument where it needs an unscoped one (it boxes `T`, makes an array of `T`, …) | `boxed<StringView>(s)` with `fn boxed<T>(v: T) -> Box<T>` |

N0271 is unassigned: destroying a value that holds loans while their referents are gone reports N0243.

### Unsafe and raw pointers (N0280–N0289; `type-system.md` §27, `unsafe.md`, M8a)

| Code | Meaning | Example |
|---|---|---|
| N0280 | An unsafe operation outside an unsafe context: a read, write or arithmetic through a raw pointer, `Ptr.toBorrow`/`toBorrowMut`, `Slice.fromRaw`/`SliceMut.fromRaw`, `Box.fromRaw`, `Vector.fromRaw`, `Vector.intoForeign`, `Vector.fromForeign` or `v.setLength(n)` (§23.3), a call to an `unsafe fn`, or a use of a `static mut` (U1, type-system.md §39.3) | `let v = p.read();` in a safe function |
| N0281 | An invalid raw-pointer pointee: a reference, slice, `StringView` or other scoped type, or `never` (a type parameter is allowed since M8d; a scoped argument for it is N0274) | `*borrow i32`, `*Slice<u8>` |
| N0282 | A pointer operation that the pointer or its pointee does not allow: reading or writing a non-Copy type, writing through a `*T`, `toBorrowMut` or `SliceMut.fromRaw` from a `*T`, any access through `*void` | `p.write(1)` with `p: *i32`; `q.read()` with `q: *void` |
| N0283 | An `unsafe fn`, or a function containing `unsafe`, without a doc comment with a `Safety:` line (U2); a `@neverPanics(trusted)` function, method or `drop` block without one with a `Never panics:` line (ADR 0439, `type-system.md` §32.6) | `unsafe fn f() {}` with no `/// Safety: …` above it; `@neverPanics(trusted) fn f() {}` with no `/// Never panics: …` above it |

### C interoperability and profiles (N0290–N0299; `type-system.md` §28, M8b; `profiles.md` §4, M8c)

| Code | Meaning | Example |
|---|---|---|
| N0290 | An unknown attribute, an attribute in the wrong place or with wrong arguments, a repeated attribute, an ABI other than `"C"`, or an extern declaration with a body, receiver or type parameters; `@export` on `main`; a `@derive` of anything but `Equal`, `HashKey` and `OrderKey` on a struct or enum, `HashKey` without `Equal`, or an `impl DerivedEqual` written by hand (ADR 0087 §2.3); an `@into` method that is not `fn name(this) -> F`, or a second one in a type (ADR 0128); an effect name other than `sleep`, `alloc` and `suspend`; `async` on an extern, interface or `@constant` function (`type-system.md` §40.1); `@tracksCaller` with arguments or on `main`, an `@export`, `@callback`, `@test` or `@constant` function or a drop block, `Location.caller()` outside the body of a `@tracksCaller` function or in a closure, and an impl method and its interface method of which only one has `@tracksCaller` (`type-system.md` §43.5, ADR 0389) | `@inline fn f() {}`, `@repr(C) enum E { A }`, `extern "Rust" { … }` |
| N0291 | A type that cannot cross the C boundary in an extern declaration, an export, or a `@repr(C)` struct's field; a `drop` on a `@repr(C)` struct that holds C state (ADR 0029) | `fn f(s: Slice<u8>);` in `extern "C"`, `@export fn g() -> Box<i32>` |
| N0292 | A C name that is not a valid C identifier, is a C keyword (or `bool`, `true`, `false`, `NULL`, `main`), is reserved by C where the program defines it (an import may name a reserved symbol, ADR 0328, or type, ADR 0461), or starts with `ceesafe_`, `cee_`, `CEE_` or `cee` and an uppercase letter | `@export("int")`, `fn ceesafe_alloc();` in `extern "C"`, `@repr(C) struct S { default: i32; }` |
| N0293 | A hosted-only name (`Console`, `Process`, `File`, the heap allocators and every collection or box that needs them, …) a call of a library function whose signature names one, a float method that is a C library function (`x.exp()`, type-system.md §35.8, ADR 0218), or a `main` function in a package built with `--profile freestanding` (`profiles.md` §4.1) | `Console.writeLine(1);`, `let b = Box.create(5)!;` |
| N0294 | An imported C type (type-system.md §31), or a C-laid-out type (§33), used where CeeSafe would need its size or would move it: as a local, parameter, result, field, element, optional or type argument, in a struct literal, or with `read`, `write`, `add`, `sub`, `offset` or `fromRaw` through a pointer; or a borrow of a pointer, `usize` or `isize` field of one | `fn f(i: cosmoboot_info) {}`, `p.add(1)` with `p: *cosmoboot_info` |
| N0295 | An operation whose effect (`sleep`, `alloc`, `suspend`) the context forbids: in an `@context(atomic)` or `@context(irq)` function, in an async fn or async closure (`sleep`; type-system.md §40.1), while an `@context(atomic)` value (a spin-lock guard) is live (`sleep`, `suspend`), or beyond a CeeSafe function's `@effects` bound (type-system.md §32); a closure body beyond its type's effect list, or a named function with effects its expected function type's list lacks (§36.3) | `mutex_lock(m)` while a `SpinGuard` is live |
| N0296 | A `private` field named outside the source file that declares its struct: read, assigned, borrowed or given in a literal (type-system.md §12); or, in another file of its package, a `private` function, struct, enum, interface, constant or static that nothing else of that name visible in the file shadows (a file's own private item, the package's, an import's or lib/core's comes first, ADR 0230), or a `private` method, static function or associated constant (type-system.md §2, ADR 0109) | `lock.data` outside `sync.cee`; `helper()` with `private fn helper` in another file |
| N0297 | A float type, literal or `fromBits` in a build with `--no-float` (type-system.md §35.9) | `let x = 1.5;` under `ceesafec build --no-float` |
| N0298 | A function that cannot be a function value: an `extern` or `unsafe` function, one with region parameters or whose flows store one argument's loans through another (ADR 0131 §2.10), or that stores what one argument holds through what an argument holds (type-system.md §25.7 rule 7; ADR 0464), as may a method of a value that becomes a `dyn`; a closure with a mutable capture, or a `move` closure, whose call keeps a borrow of what it captures (a store that lends its holder) where it is given to a function, stored or captured, and a value with such a method where it becomes a `borrow mut dyn` (type-system.md §25.7 rule 7, §36.2, §37.2; ADR 0471); `main`, or an async fn where a `fn(…)` type or a sync closure is expected, not an `async fn(…)` type (type-system.md §36.1, §36.1a, §32.5; ADR 0375); `functionName(x)` of anything but a function's name, such as a local holding a function value (type-system.md §43.5, ADR 0389) | `let f = puts;` with `puts` declared in an `extern "C"` block |
| N0299 | A closure of the wrong kind: a `borrow mut fn` where a `borrow fn` is expected, or a capturing closure where a plain `fn` is expected (type-system.md §36.2); a function or closure value whose type's effects are not in the expected type's effect list, or whose type has no `@neverPanics` where the expected one has it (§36.3) | `let f: fn(i32) -> i32 = (x) => x + k;` |

Calling an extern function outside an unsafe context is N0280; two extern declarations or exports
with one C name are N0201, even in different packages. It is reported at each declaration but the one that owns the
name (type-system.md §28.2 says which: never a dependant's when its dependency declares it too), with a note at the
owner's, which names its package; for a direct dependency's extern, the message says to call it through the package (``use `sys.strlen`, which package 'sys'
declares; remove this declaration``) or to make it `public` there, and an identical declaration has a fix that
removes it (type-system.md §28.2; ADR 0081 §2.2). Two `@repr(C)` structs, or a `@repr` enum and another C declaration,
with one C name (their declared names, type-system.md §28.5) are N0201 by the same rule, with the same note and no
hint. C functions of one package whose `@cfg` conditions exclude each other may share a C name (ADR 0461 §2.3,
type-system.md §28.2); two whose conditions do not are N0201, and the message says so. (`CChar` as a value type was N0281 until ADR 0080 §3.5,
type-system.md §28.3.)

Raw pointers reuse codes: an invalid pointer cast is N0208, ordering comparisons on pointers are
N0207, a constant of
pointer type is N0216, and an `unsafe main` is N0219. (An `unsafe` interface method was N0216 until C5.)

### Results and the heap (N0260–N0269; `type-system.md` §17–§18)

| Code | Meaning | Example |
|---|---|---|
| N0260 | `Ok(...)` / `Err(...)` (or, since M4c, `Pool.create(...)`; since M6c, `null`) without an expected type that fixes its type arguments, or where another type is expected | `let a = Ok(1);`, `let p = Pool.create(SystemHeap {}, 4u32);`, `let n = null;` |
| N0261 | `?` in a function that does not return a `Result` with the same error type, or an enum with an `@from` variant for it (ADR 0075 §2.3; the message names the variant to add), where the error's type has no `@into` method that returns the function's error type either (ADR 0128); `?` on an optional in a function that does not return an optional (M6c) | `?` on `Result<i32, F>` in a function returning `Result<i32, E>` |
| N0262 | `?` or `!` on something that is not a `Result` or optional value (a reference to one included), or `??` with a left operand that is not optional; an `@from` variant without exactly one payload, or two `@from` variants of one payload type (ADR 0075 §2.3) | `n?` with `n: i32`, `@from A` |
| N0263 | An allocator argument that is not an allocator type (`SystemHeap`, `FailingAllocator`, `SecretHeap`, or for `Box` since C5 a struct without fields implementing `Allocator`); or `Vector.intoForeign`/`fromForeign` of a `SecretHeap` vector, whose block C would free unwiped (ADR 0197 §2.3) | `Box<i32, Point>`, `Box.createIn(point, 1)`, `Vector.intoForeign(secretBytes)` |
| N0265 | Type arguments that cannot be inferred: a generic call whose arguments and unique bound instantiations (ADR 0086 §2.7) do not determine every type parameter (a call's expected type is not used: `let m: Maybe<i32> = make();` needs `make<i32>()`), or a struct literal or enum value whose fields, payloads and expected type do not. Not reported when an argument has an error of its own (ADR 0075 §2.16) | `let d = Maybe.Nothing;`, `let e = make();` |
| N0266 | Generic instantiation nested more than 64 deep, or with type arguments made of more than 1048576 types and members (polymorphic recursion): a function's, or the functions of a struct or enum instance at their first use (type-system.md §20.4) | `fn deep<T>(x: Maybe<T>) { deep(Maybe.Just(x)); }`, `fn depth(borrow this) -> u32 => 1 + this.nest().depth();` in a `Pair<T>` with `fn nest(borrow this) -> Pair<Pair<T>>` |
| N0267 | An `impl` that does not match its interface (receiver, parameter or return type, a missing method without a default, or an extra method), a duplicate `impl`, an `impl` for a type parameter or a scoped type other than `S<r>` under `impl<region r>`, a generic impl whose target is not a generic struct or enum or does not name each of its type parameters, overlapping impls, an impl outside the package of its interface and of its type (the orphan rule, ADR 0054), an impl method whose receiver or number of type parameters differs from the interface's (ADR 0086 §2.3), a missing or undeclared constant or associated type, a constant of another type (ADR 0086 §2.4, §2.5), a method call, constant or associated type `T.Name` that two bounds both provide, a call on a type of a method or static function that two of its interfaces' impls give it where the call cannot choose (ADR 0229 §2.2; the fix writes `I.m(x, …)` when one of them alone takes the call's arguments), or an `impl` without `for` that names no struct or enum of its package, or names it without its own parameters in order (ADR 0064 §1, ADR 0107) or without restating its region parameters' bounds exactly (type-system.md §25.8, ADR 0134) | `impl Shape for Square { fn area(this) -> i64 … }` |
| N0268 | A type argument that does not satisfy a bound of its type parameter (an interface it does not implement, or `Copy`), an impl's associated type that does not meet its declared bounds (ADR 0086 §2.5), an impl's target that does not implement a supertrait of its interface (ADR 0086 §2.6), or a type with region parameters coerced to `dyn I` (ADR 0054), or a function of a bounded `impl` block used on an instance that does not meet the block's bounds (ADR 0130; N0334 for `Send` and `Share`), or `I.m(x, …)` where `x`'s type does not implement `I` (ADR 0229 §2.3) | `total(plain)` with `fn total<S: Shape>(…)` |
| N0264 | A type a region cannot hold (R2): one that needs drop, a scoped type, or a non-Copy fill value for `allocArray` | `arena.alloc(Res { id: 1 })`, `arena.alloc(someReference)` |

Generic code (M6a) reuses codes:
- an operator on a type parameter is N0207, a field or method on one is N0234, and a literal for
  one is N0205;
- a generic type without its arguments, or with the wrong number of them, is N0204;
- a duplicate or shadowing type parameter is N0201;
- an interface method's type parameters are compared with its impl's by number and position (N0267, ADR 0086
  §2.3);
- an impl's method that declares another number of region parameters of its own than its interface's method is
  N0267 (ADR 0427 §2.3; until then any region parameter of an interface's method, or of an impl's, was N0216);
- a bound on a region parameter of an `impl` of an interface is N0216 (type-system.md §25.8, ADR 0134); a bound
  on any other region parameter that is not a region parameter in scope is N0273, and a type parameter bounded by
  a region is N0204;
- a generic `main` is N0219;
- naming something that is not an interface as a bound or in an `impl` is N0204;
- a method on a type parameter that no bound declares is N0234;
- an `impl` method clashing with a type's own method is N0228, and so is an inherited interface default whose name
  the target already has as its own, reported at the impl (ADR 0086 §2.1); another interface's method of the same name
  is no clash (ADR 0229 §2.1), and a call on the type that cannot choose between them is N0267;
- an interface default is checked at the interface, with `Self` opaque: a field of `Self` is N0234, and an inherited
  instance that does not check for its target is N0222 at the impl (ADR 0086 §2.1);
- `Self` outside an interface, an `impl` block or a struct's or enum's body is N0105 in a type and N0200 in an
  expression (ADR 0086 §2.2);
- a projection `T.Name` whose bounds declare no associated type `Name` is N0200, and a generic impl's own constant
  N0216 (ADR 0086 §2.4, §2.5).

Region values reuse codes:
- assigning a `using` binding as a whole is N0211;
- nesting a frame that is not a `using` binding is N0248;
- a method call on a frame that is not a local is N0247;
- a storage that is not `[u8; N]` or `SliceMut<u8>` is N0205;
- returning a frame or fixed-buffer allocator without sources is N0245.

`?` inside a deferred statement is N0254, and `Ok`/`Err` with the wrong number of values is
N0209. The names `Result`, `Ok`, `Err`, `AllocError`, `Box`, `SystemHeap` and `FailingAllocator`
cannot be declared (N0201). Moving out of a box's contents is N0251 until M3c.

### Build (N0300–N0399)

| Code | Meaning | Example |
|---|---|---|
| N0300 | `ceesafec build --emit exe` without a `main` function | a library-only file |

Names across packages (N0310–N0319; `type-system.md` §2, ADR 0013):

| Code | Meaning | Example |
|---|---|---|
| N0310 | The package named in an import, or in a struct literal `p.T { … }`, is not a dependency of the package (elsewhere an unknown `p` in `p.x` is N0200) | `import geometri;` |
| N0311 | A dependency has no item of that name | `geometry.Pointt` |
| N0312 | The item exists but is not `public`, or a field or method of a public struct is not | `geometry.helper()` with `fn helper` internal |
| N0313 | A simple name is provided by two imports that reach different items, and no import of the name itself settles it (ADR 0364) | `import a; import b;` both with `Point`, then `Point` |
| N0314 | A public item's signature names a type that other packages cannot see | `public fn make() -> Hidden` with `struct Hidden` internal |
| N0315 | An item or a type parameter has the name of one of the package's dependencies (a local, parameter, loop variable or binding may, ADR 0074 §2.10) | `struct geometry { … }` |

Packages (N0320–N0329 and N0335; `tooling.md` §4, ADR 0013):

| Code | Meaning | Example |
|---|---|---|
| N0320 | `ceesafe.toml` or `ceesafe.lock` is not valid in the TOML subset | `name = app` (no quotes) |
| N0321 | A manifest field is missing, unknown or invalid, a dependency is an executable, or a `[patch]` has no source, is given twice or names no package of the build, or two taken patches (ADR 0392) give a name two sources | `kind = "binary"` |
| N0322 | A dependency's directory or manifest is missing, a git package's `dir` or path dependency leads out of its checkout, or its name differs from its key | `geometry = { path = "../geo" }` with no `../geo/ceesafe.toml` |
| N0323 | A git dependency cannot be fetched or resolved, or is absent with `--offline` | an unknown tag |
| N0324 | The lock file is missing or does not match the manifest | a dependency added without `ceesafec fetch` |
| N0325 | A git checkout's files do not match the lock's `hash` or `files` (`tooling.md` §4.3) | a file edited in the cache |
| N0326 | One package name reached through two different sources (the root's `[patch]` chooses one) | two paths to two `geometry` packages |
| N0327 | A dependency cycle | `a` depends on `b`, `b` on `a` |
| N0328 | An invalid version, version requirement, or index entry (`tooling.md` §4.6) | `shapes = "1.x"` |
| N0329 | No versions satisfy the requirements: the conflicting requirements and where each came from (§4.7) | `^2.1 (from geometry 1.4.0) and ^1.0 (from plot 0.3.0)` |
| N0335 | `ceesafec publish`: the package cannot be published as it is (§4.8) | a path dependency, or uncommitted changes |

Dynamic dispatch, owning closures and `Send` (N0330–N0334; `type-system.md` §37, §36.5, §38, ADR 0015):

| Code | Meaning | Example |
|---|---|---|
| N0330 | `dyn I` where it is not behind a reference or a `Box`: a local, parameter, field, element, optional or type argument | `fn f(s: dyn Shape)`, `Vector<dyn Shape>` |
| N0331 | `dyn I` for an interface that is not dyn-compatible (type-system.md §37.1, ADR 0086 §2.3): one of its methods takes `this` by value, has no receiver, has type or const parameters of its own or names `Self` outside its receiver, or it has an associated type or a constant, or requires `Copy`; or the same holds for a supertrait | `interface Sink { fn close(this); }` then `borrow dyn Sink` |
| N0332 | A `move` literal captures a scoped value: a reference, view, slice, closure, or a value with region parameters (`type-system.md` §36.5) | `let v = s.view(); Box.create(move () => v.length)` |
| N0333 | A `move` literal anywhere but as the value of `Box.create`/`createIn` with an expected `Box<dyn fn…>` or `Result` of one, or an `async move` literal that is no run-once child anywhere but there with an expected `Box<dyn async fn…>` or `Result` of one (type-system.md §36.5, §36.5a; ADR 0375) | `let f = move (x: u64) => x;` |
| N0334 | A value that is not `Send` where it must cross to another thread: a spawned closure's capture or result, a `dyn … + Send` coercion's source, a `Send` bound's argument, or, for `Thread.both`, a capture that may not be used from two threads at once or an argument that is not a closure literal or `fn()` value; for `set.spawnIsolated` and `set.trySpawnIsolated`, a capture that is not `Send` (ADR 0175 §2.1: what an isolated child shares, it may leave half way); for `s.spawnSend`, the same rule on its captures, an error type that is not `Send`, or a scope with a user allocator (`type-system.md` §38, §38.6, §40.5, ADR 0038) | `Thread.spawn(move () => view.length)` with `view: StringView` |

`@effectsOf`, statics, `offsetOf` and `callerAddress` (N0336–N0340; `type-system.md` §32.5, §39, §30.1, §28.4):

| Code | Meaning | Example |
|---|---|---|
| N0336 | `@effectsOf` that names no parameter, or a parameter that is not of a function or closure type, or has no names (`type-system.md` §32.5) | `@effectsOf(n)` with `n: i32`; `@effectsOf()` |
| N0337 | A static that cannot be one: a `static` whose type is not `Share`, or a generic or local one (`type-system.md` §39) | `static C: Cell = …` with `Cell` not `Share` |
| N0338 | Not a static initialiser: an initialiser or `@constant` body outside §39.4, or a C constant macro called elsewhere | `static N: u64 = compute();` |
| N0339 | `offsetOf<T>(field)` whose `T` is not a struct, or has no field of that name (`type-system.md` §30.1, ADR 0030) | `offsetOf<u32>(x)`; `offsetOf<Pair>(c)` |
| N0340 | `callerAddress()` outside the body of an `@export` function, including in a closure inside one (`type-system.md` §28.4, ADR 0030) | `fn f() -> usize => callerAddress();` |

Async functions and tasks (N0341–N0345 and N0349; `type-system.md` §40, ADR 0031):

| Code | Meaning | Example |
|---|---|---|
| N0341 | `await` outside the body of an async fn or async closure: in a sync function or closure, a `drop` block or a deferred statement (`type-system.md` §40.2, ADR 0031) | `fn f() { await g(); }` |
| N0342 | A task that is not awaited, run or spawned: a call of an async fn, an async closure, through an `async fn(…)` value or an owning async closure (ADR 0375), or a call with an async closure for an `@effectsOf` parameter, anywhere else; an `await` whose operand is not a task; an `Async.run` or `Async.runWorkers` operand that is not a call of an async fn (`Async.run(Async.scope(…))`); or an `@effectsOf` function that uses such a closure other than by calling it or passing it on to an `@effectsOf` parameter (`type-system.md` §40.1, §40.3, §32.5) | `let t = fetch(url);` |
| N0343 | Recursion through `await` where no frame stack takes it (ADR 0056): in the freestanding profile, an async fn whose frame would contain itself, directly or through a call through `dyn` that may reach it; in any profile, a cycle through a `race` or `all` child, or a cycle of embedded awaits alone, an `@effectsOf` function's async instance calling itself with its closure (`type-system.md` §40.1, §32.5, ADRs 0036, 0037, 0387) | `async fn walk(n: u32) { if (n > 0) { await walk(n - 1); } }` |
| N0344 | A scope's child that captures one of the scope body's own locals, which end before the child does, other than a `Copy` value it only reads, which it copies, or what an `async move` child moves (`type-system.md` §40.5, ADR 0033) | `Async.scope(E.Oom, (s) => { var n = 0; s.spawn(async () => { n += 1; return Ok(); }); })` |
| N0345 | `Async.park()` or `Async.waker()` outside the library (`type-system.md` §40.4) | `await Async.park();` in a program |
| N0349 | A task set's child that captures a value holding a loan (a reference, a slice, a `StringView`, a struct with region parameters, the set itself): it may outlive the code that started it (`type-system.md` §40.5, ADR 0053 §3.2) | `await set.spawn(async move () => { let k = n + 1; return Ok(); })` with `n: borrow u32` |

Imported unions, C variadic functions and configured items (N0346, N0347 and N0350; `type-system.md` §31.1, §28.2, §28.4):

| Code | Meaning | Example |
|---|---|---|
| N0346 | A member of an imported union whose type has bit patterns that are not values: anything but an integer, a raw pointer, an array of these, or an imported type whose fields are such (`type-system.md` §31.1, ADR 0041 §3.2) | `union u { on: bool; n: u32; }` in `extern "C"` |
| N0347 | A further argument of a C variadic function whose type C's default argument promotions would change or that cannot pass through `...`: an integer narrower than 32 bits, `bool`, `f32`, or anything but `i32`, `u32`, `i64`, `u64`, `isize`, `usize`, `f64` and raw pointers (`type-system.md` §28.2, ADR 0041 §3.3) | `printf(f, b)` with `b: u8` |
| N0350 | A configured item used where its condition may not hold: a C function, static or constant, an imported field or an export declared `@cfg("X")` used outside `if (cfg("X")) { … }` and outside an export configured so (type-system.md §28.4, ADR 0080 §3.3); an imported type declared so that is named outside such a block and outside a C declaration under the condition, or as a type argument (type-system.md §31.1, ADR 0461 §2.2). With several names, `@cfg("X", "Y")`, each must hold | `fields.debugOnly` outside `if (cfg("CONFIG_DEBUG"))`; `fn f(e: *mut epoll_event)` for a type under `@cfg("target.linux")` |

Tests (N0348; `tooling.md` §10, ADR 0049):

| Code | Meaning | Example |
|---|---|---|
| N0348 | A `@test` function of the wrong shape: a method, with parameters or arguments, generic, exported, or returning anything but `void` or `Result<void, E>`; or a call of a test from anything but the generated harness (`build` leaves tests out) (`tooling.md` §10, ADR 0049 §3.1) | `@test fn t(x: u32) {}` |

Cells and const parameters (N0351–N0354; `type-system.md` §41.1, §20.5, ADRs 0084 and 0083):

| Code | Meaning | Example |
|---|---|---|
| N0351 | A cell of a loan-holding type: `RawCell<T>`, `Cell<T>` or `RefCell<T>`, directly or inside a generic struct, with a `T` that holds loans (a reference, view, closure or other scoped type), whose contents could then outlive what they borrow (`type-system.md` §41.1, ADR 0084 §2.1) | `RefCell<StringView>`, `Cell<borrow u32>` |
| N0352 | A const parameter of a type that cannot be one: anything but `bool`, an integer type or a fieldless enum the program or a dependency declares (a float, `StringView`, a struct, an enum with payloads, an imported C enum, a type parameter) (`type-system.md` §20.5, ADR 0083 §2.2) | `fn f<const X: f64>()` |
| N0353 | A const argument that is not a constant: a run-time value (a local, a parameter, a call), an interface constant read through a type parameter (`H.NAME`), or an expression over a const parameter, as a generic argument or an array length (`type-system.md` §20.5, ADR 0083 §2.3, §2.4); a local in an array length's expression (ADR 0143) | `run<ts>()` with `ts: bool`; `[u8; N + 1]` |
| N0354 | A generic argument of the wrong kind: a type for a const parameter, or a value (a literal, a constant, an enum variant, a const parameter) for a type parameter or where a type is expected (`type-system.md` §20.5, ADR 0083 §2.4) | `Grouped<u32>` for `struct Grouped<const N: usize>`; `Vector<true>` |

Patterns (N0355–N0359; `type-system.md` §15.2, §15.4, ADR 0085):

| Code | Meaning | Example |
|---|---|---|
| N0355 | A `match` guard that moves, assigns or `mut`-lends the scrutinee, a place inside it or one of the arm's bindings, or that awaits: the guard only reads them (`type-system.md` §15.2, ADR 0085 §2.2) | `Slot.Full(r) if (consume(r)) =>` with `r` not Copy |
| N0356 | The alternatives of an or-pattern bind different names, or one name with different types or `var`-ness (`type-system.md` §15.2, ADR 0085 §2.3) | `Some(x) \| null =>` |
| N0357 | An empty range pattern: `lo..=hi` with `lo > hi`, or `lo..hi` with `lo >= hi` (`type-system.md` §15.2, ADR 0085 §2.4) | `'z'..='a' =>` |
| N0358 | A constant pattern of a type that cannot be a pattern (anything but an integer or `bool`), or `T.NAME` read through a type parameter, or `Self.NAME` in an interface's default method, or a bare name that names a const parameter (`type-system.md` §15.2, ADR 0085 §2.6, ADR 0083 §2.3); a range pattern's bound that is a name but not a constant's (ADR 0118) | `HALF =>` with `const HALF: f64`, `0..=top =>` with a local `top` |
| N0359 | An `e is P` whose pattern binds where the test is not known true: under a negation or a logical or, as a whole `let` initialiser or argument, or as the last operand of an `&&` chain outside an `if` or `while` condition; bindings are seen only by the chain's later operands and the then-branch or body (`type-system.md` §15.4, ADR 0085 §2.8) | `if (!(x is Some(n))) { … }` |

`debugAssert` and embedded files (N0360–N0362; `type-system.md` §8, §10.1, ADR 0087):

| Code | Meaning | Example |
|---|---|---|
| N0360 | A `debugAssert` whose condition or message may change what exists before the call, which release builds would not do: an assignment, `mut` loan, move or drop of a place declared outside the arguments, a write through a raw pointer or to a `static mut`, I/O or another `sleep` or `suspend` operation, a call of a C function (even one declared `@effects()`) or through a closure, function value or `dyn` method, an early exit (`?`), a `break` or `continue` out of the arguments, a process exit, or a call or drop that does one of these at any depth; the message names the chain of calls (`type-system.md` §8, ADR 0087 §2.5) | `debugAssert(events.next() != null)` with `events` declared before the call |
| N0361 | An `embedText` file whose bytes are not UTF-8 (`type-system.md` §10.1, ADR 0087 §2.8) | `embedText("logo.png")` |
| N0362 | An `embed` or `embedText` path that cannot be embedded: not a string literal or constant view; empty, absolute, or holding `\`, `:`, `$`, `%` or a leading `~`; no file there, or a real path (every symbolic link resolved, of the file opened) outside the package's directory and its `[embed] roots`, which one message names without telling the two apart; a directory or not a regular file; a file whose kind the system could not tell (a failed stat of the open file, whose reason the message gives); larger than 16 MiB; or a source with no file on disk (`type-system.md` §10.1, ADR 0087 §2.8) | `embed("../../.ssh/id_ed25519")` |

Split builds and a dependency that does not check (N0363 and N0364; `c-backend.md` §2.4, `tooling.md` §4.4, ADR 0082):

| Code | Meaning | Example |
|---|---|---|
| N0363 | Two CeeSafe files of a `build --split` whose C units' paths, `c/<package>/<path in the package>.c`, differ only in letter case: on macOS's and Windows's file systems they would be one file (`c-backend.md` §2.4, ADR 0082 §2.1). Reported at the later file | `src/Util.cee` and `src/util.cee` in one package |
| N0364 | A package of the closure that does not check, reported by `check` in a package at the line of its manifest that leads to it (the first such dependency), once for the whole package instead of its own diagnostics, with a note at its first error and `ceesafec check --package <name>` to see them all (`tooling.md` §4.4, ADR 0082 §2.7, §8.5). Whether the cache held its record or not, the report is the same, and the check stops where the whole program's would. `check --all` and `--whole-program` report the package's own diagnostics instead | `mid = { path = "../mid" }` when `mid`, or a package it depends on, has a type error |

Secrets (N0365; `type-system.md` §42, ADR 0197):

| Code | Meaning | Example |
|---|---|---|
| N0365 | `Secret.wipe` of a place, or of a slice's elements, whose type is not zeroable: not an integer, float, `bool`, raw pointer, array of a zeroable type, or struct without a `drop` whose fields are all zeroable, so zero bytes need not be one of its values. The message names the first field that is not (`type-system.md` §42.1, ADR 0197 §2.2) | `Secret.wipe(mut names)` with `names: Vector<u8>`; `Secret.wipe(mut key)` of a struct with a `drop` |
| N0366 | `Secret.barrier(x)` of a value that is not an unsigned integer (`u8`, `u16`, `u32`, `u64`, `usize`): a signed integer, a float or any other type; masks are unsigned (`type-system.md` §42.5, ADR 0324 §2.1) | `Secret.barrier(-1i32)` |
| N0367 | A `format` template that cannot be checked (`type-system.md` §26.31, ADR 0350 §2.6): it is not a string literal written in the call; a hole does not parse (a spec other than fill and alignment, `0`, width, `.` and precision, then `x`, `X`, `o`, `b` or `c`; a `{` that opens no hole or a `}` that closes none); the template has more `{}` holes than the call has values (reported at the hole), or the call has more values than holes (reported at the first one no hole takes); a hole of an interpolated string `$"…"` that does not name its value, `{}` or a computed `{a + b}` (ADR 0352 §2.2) | `Console.formatLine("{} and {}", 1)`; `String.format(template, x)`; `$"sum {a + b}"` |
| N0368 | A `format` value that cannot be shown (`type-system.md` §26.31, ADR 0350 §2.3): its type does not implement `Display`, or the hole's spec does not fit a built-in type: a radix or `c` on anything but an integer, a precision on anything but a float, zeros on a text or a `bool` | `Console.formatLine("{}", point)` without `impl Display for Point`; `Console.formatLine("{:x}", "text")` |
| N0369 | `format` on a receiver that is not a destination (`type-system.md` §26.31, ADR 0350 §2.4): its type implements none of `FormatTarget` (as `String` and `Vector<u8>` do), `TextSink` (as `TextWriter` does) and `Writer` | `ledger.format("{}", 1)` for a `struct Ledger` of the program's own |
| N0370 | A trailing block (ADR 0356 §2.1) given to a parameter whose function or closure type takes parameters (other than a `@builder` one, ADR 0357), to a parameter that is no function type, or to no parameter: a trailing block is a closure with no parameters; one with parameters is written in the parentheses (`type-system.md` §36.2) | `each { Console.writeLine(1); }` with `each(f: borrow fn(i32))` |
| N0371 | A builder declared wrongly (ADR 0357 §2.1; `type-system.md` §36.6): a `@builder` function or method with no parameter `borrow mut T` of a struct marked `@builder(m)`, or with several, or with a result; a `@builder` function type that does not take exactly one such parameter or returns a value; `@builder` on a function type that is not a parameter's (a field's, a local's, a result's), or with arguments; a struct's `@builder` without one method name | `@builder fn f(n: u32) {}`; `run: @builder fn(borrow mut Frame);` as a field |
| N0372 | A statement of a builder body whose value cannot be drawn into the body's target (ADR 0357 §2.2; `type-system.md` §36.6): its type has no method `m(this, …: borrow mut T…)` for the target's `@builder(m)`, or that method returns a value. Keep a value without drawing it with `let _ = …;` | `Plain { n: 1 };` in a `@builder fn`, where `Plain` has no `draw` |
| N0373 | A parameter's default written wrongly (ADR 0428; `type-system.md` §8): a parameter without one after a parameter that has one (only the last may go without, when it takes a trailing block), or a default on an impl's method of an interface, whose defaults are the interface's | `fn gap(a: u32 = 1, b: u32)`; `impl Padded for Card { fn padding(this, by: u32 = 4) … }` |
| N0374 | An operation that may panic in a `@neverPanics` function, method or `drop` block, in an impl's method whose interface's has it, or in a function or closure given where a type has it (ADR 0439; `type-system.md` §32.6, §36.3, §37.3): one of its own that the rules do not show to be safe, or a call or drop of something that may panic, with the chain of calls and a note at its end | `@neverPanics fn f(s: Slice<u8>, i: usize) -> u8 => s[i];` |
| N0375 | A `requires`, `ensures` or `invariant` written wrongly (ADR 0440; `type-system.md` §44.1, §44.2, §44.6): on a C function, an `@export`, `@callback`, `@test` or `@constant` function or `main`; a `requires` on an impl's method, or on a type's own that an impl adopts, or after an `ensures`; a `requires` that names what its function's callers may not, or that reads what may change between a caller's test and the call, a `static mut` or what is in a cell, an atomic or a lock (ADR 0441 §2.3); a message that is not a string literal; an `ensures` with a result on a function that has a parameter named `result`; an `old` in a closure, without exactly one argument, or of a value that is not Copy or holds loans; an `invariant` that calls a function of its struct that returns the struct | `public fn f(n: u32) requires (n < limit()) { … }` with a `limit` that is not public |
| N0376 | A call whose constant arguments make a `requires` of the function false, whatever the other arguments are (ADR 0440 §2.5; `type-system.md` §44.4), in a branch that is never taken too | `half(n, 0)`, where `half` has `requires (by != 0)` |
| N0377 | A value of a linear type that would be dropped (ADR 0443; `type-system.md` §14.8): it goes out of scope on some way out, is a temporary nothing takes, is assigned over, is left out by a pattern, or is a `using` local. End it on every way with a function that takes it by value, which the message names; a function that only borrows it may leave with `?` | `let t = open()?; t.run()?; t.commit();`, where `t` is `@linear`: the second `?` leaves it open |
| N0378 | `@linear` where it cannot be, or a linear type where a value may be dropped (ADR 0443; `type-system.md` §14.8): `@linear` on an enum or on a struct with a `drop` block; a struct with a linear field that is not `@linear` (with a fix); a static of a linear type; a linear type as a type argument, in a container, or given to `replace` or `swap`; a `move` closure that captures a linear value; a `Box` of one made a `Box<dyn I>`; an interface's default body that takes `this` by value, inherited by one | `struct Job { t: Transaction; }`; `Vector<Transaction>` |
| N0379 | `@recursionDepth` without a `/// Recursion depth:` line in its doc comment, with no argument or more than one, or with an N that is not an integer constant from 1 to 4294967295: a parameter, a value known only at run time, 0 (`type-system.md` §32.7, ADR 0458) | `@recursionDepth(level) fn freeLevel(table: u64, level: u32) { … }` |

### Warnings (N0400–N0499)

A warning is reported like an error, `warning[N0400]` in the text format and `"severity": "warning"` in the JSON
document (counted in `"warnings"`), but it never stops `check`, `build`, `run`, `test` or `fix`, and never changes
the exit status. `check` reports it with the errors; `build`, `run` and `test` write it to standard error before their
work, or as the JSON document after it. Warnings are reported for the root package's files only, never for a
dependency's, lib/core's or lib/std's. `--deny-warnings` (`check`, `build`, `test`) reports every warning as an
error, and the command fails (ADR 0073 §2.4).

| Code | Meaning | Example |
|---|---|---|
| N0400 | A string literal's text has `{name}`, `name` bound where the literal stands (a local, a parameter, `this`, a constant or a static): a plain literal is printed as written. An interpolated string, `$"x = {x}"`, shows the value (`grammar.md` §1.6, ADR 0352); `\{` means the brace and does not warn | `let x = 3; Console.writeLine("x = {x}");` |
| N0401 | `name.x` where `name` is a local, parameter, loop variable or binding with the name of a dependency that has a public item `x`: the local hides the dependency there, so this is the local's member and not `name.x`, the item (`type-system.md` §2, ADR 0074 §2.10) | `fn f(tls: Conn) { tls.connect(); }` with a dependency `tls` that has `public fn connect` |
| N0402 | A call used as a statement (an `await` of one too) whose value is a `Result<T, E>`: nothing reads it, so an error it reports is lost. `e?;`, `e!;` and `let _ = e;` do not warn, nor does a statement that has an error of its own, nor an allocating call in a package that says `out-of-memory = "panic"`, which has no `Result` there (`type-system.md` §17.5, §17.7; ADR 0105, ADR 0261) | `v.push(1);` |
| N0403 | A `move` closure literal (a boxed closure's, `Thread.spawn`'s, an `async move` child's) whose body changes a captured variable of a Copy type, where the function names the variable again after the literal: the closure took a copy and changes that, so the later read sees the old value (`type-system.md` §36.5, ADR 0113) | `var hits = 0; let t = Thread.spawn(move () => { hits += 1; })!; t.join(); Console.writeLine(hits);` |
| N0404 | A pattern that tests nothing, `_`, a binding (through `name @` too) or a struct pattern of such field patterns (ADR 0123 §2.4), after `is` or in a `let … else`: it matches every value, so the test is always true and the `else` block never runs (`type-system.md` §15.4, §15.5, ADR 0117 §2.3) | `if (n is m) { … }`, `let x = e else { return; };` |
| N0405 | A `RefCell` guard (`CellRef`, `CellRefMut`, or a value holding one) live at an `await` or another point where an async fn or async closure may suspend: another task resumed meanwhile panics on the same cell (`type-system.md` §41.3, ADR 0084 §2.6). Until ADR 0132 it was reported as N0402 | `let g = cell.read(); await pause();` |
| N0406 | A function that is not async whose values of 4 KiB or more add up to 256 KiB or more of its stack frame, by the compiler's estimate: a value is counted once however many locals it is moved through, and so is the value the function returns. A main thread's stack is 1 MiB on iOS and Windows. `ceesafec build --explain-frames` lists each such value, from 64 KiB (`c-backend.md` §4.1, ADR 0163 §2.1) | `fn f() -> u32 { let a = fill(1); let b = fill(2); let c = fill(3); … }` with `fill` returning a struct of 100,000 bytes |
| N0407 | `for (x in e)` over an iterator (`type-system.md` §16.4) where `e` is written as a place (a name, or fields of a name or of `this`), its type is Copy, so the loop walks a copy and the place does not advance, and the place is read later in the function, after the loop's end, other than as the `e` of another `for` and before any assignment to the whole place (ADR 0167). The loop is reported; `for (x in borrow mut e)` walks the place itself | `var parts = …; for (p in parts) { … } if (parts.failed()) { … }` |
| N0408 | A statement made of a chain of method calls that starts with `x.add()` (a `String`'s or a `Vector<u8>`'s appender) and does not end in `done()`: the appender is dropped at the statement's end, so a failed allocation in the chain is lost (ADR 0217 §7.2). End the chain with `.done()?`; an appender kept in a variable is not reported | `line.add().text("n = ").number(n);` |
| N0409 | A file outside the package's test directories imports one of its test dependencies (`[test-dependencies]`, ADR 0342 §2.3): only the tests may use them, and `build` and `run` do not have them. Move the test to a test directory (`tests = [...]`), or move the package to `[dependencies]` | `import pkey;` in `src/` with `pkey` under `[test-dependencies]` |
| N0410 | Outside a builder body, an expression statement whose value a builder target could draw (its type has a method `m(this, …: borrow mut T…)` with `T` marked `@builder(m)`): the value is made and dropped without being drawn. Mark the function `@builder`, or keep the value with `let _ = …;` (ADR 0357 §2.5) | `Text("x");` in a plain function |
| N0415 | An error, though in this range: a package's re-exports give one name two meanings, or hide its own (ADR 0364; `type-system.md` §2). Two `public import a.X;` of one name from different items; two `public import a;` that both provide a name that no own item or by-name re-export settles; or `public import a.X;` where the package declares `X` itself. Reported in the re-exporting package, at each import concerned | `public import http.Reply; public import server.Reply;` |

### Types at run time (N0411–N0414; `type-system.md` §43, ADR 0362)

These are errors, numbered from the warnings' range when they were added (ADR 0362 §6).

| Code | Meaning | Example |
|---|---|---|
| N0411 | An `impl Any for T` written in a program: lib/core's `Any` is implemented by the compiler, for every type that holds no loans, so that a `dyn Any`'s type id is always its value's type's and a downcast can trust it (`type-system.md` §43.3) | `impl Any for Config { fn typeId(borrow this) -> TypeId => typeId<Mailer>(); }` |
| N0412 | `typeId<T>()` of a type that holds loans (a reference, a view, a slice, a struct or enum with region parameters): regions are not kept at run time, so two such types could not be told apart. Such a type does not implement `Any` either (N0268 where one is asked for) (`type-system.md` §43.1) | `typeId<StringView>()`; `typeId<borrow Config>()` |

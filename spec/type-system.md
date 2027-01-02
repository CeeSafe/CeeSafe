# Type System and Static Semantics

Status: normative. It began as the rules of Milestone 1, and each later milestone and ADR extended them: a
section's heading or text names the milestone or ADR that added it. Error codes are listed in `diagnostics.md`.

## 1. Types

| Type | Values | Notes |
|---|---|---|
| `i8 i16 i32 i64` | two's complement, −2^(n−1) … 2^(n−1)−1 | |
| `u8 u16 u32 u64` | 0 … 2^n−1 | |
| `isize` / `usize` | pointer width of the **target**: 64, or 32 on a 32-bit target (`--arch armv7`, `--arch x86`; ADR 0192) | from `TargetInfo`, never the host |
| `f32 f64` | IEEE 754 binary32 and binary64 | since M11 (§35) |
| `bool` | `true`, `false` | |
| `void` | no value | a function's return type, and the `T` of `Result<void, E>` (§17.1) |
| `never` | no value; the expression does not complete | a function's return type only (§15.3, ADR 0074 §2.2) |

These are the scalar types; the later sections add the rest (structs §12, enums §15, references §13, boxes §18,
optionals and views §22, vectors and strings §23, raw pointers §27, function types §36). There is no `char` type
(N0204, as any unknown type name): a character literal is an integer (§4). A string literal is a `StringView` value
(§22.2).

`void` may appear only as a return type (writing `-> void` is the same as omitting the return type) and as the
success type of a `Result` (`Result<void, E>`, whose value is `Ok()`) and of an optional (`void?`, a unit optional
whose values are `Some()` and `null`, §15, ADR 0394); anywhere else it is N0226, and a `void` call
used as a value is N0224. A *never* expression is accepted wherever any type is expected.

`never` (ADR 0074 §2.2) names the bottom type, and only as the return type of a function or of a struct's method: a
call of one is a call of type *never* (§9), as `Process.exit` is. Anywhere else (a parameter, a field, a local, a type
argument, a function type, an `async` function, an interface method, an `extern` function) it is N0226: "'never' can
only be a function's return type". A `never` function does not return: the end of its body must be unreachable
(N0213), and `return` in it is N0215. A `let` whose initializer has type *never* has no value to bind (N0224). In C,
the function is `_Noreturn void` (`c-backend.md`); in NIR, a call of one ends its block with `Unreachable`. `never` is
a type name, not a keyword: a value named `never` is unaffected.

## 2. Names and scopes

A **package** is the unit of compilation and of naming (ADR 0013, `tooling.md` §4): its files, its dependencies, and
`lib/core`. A build checks the package being built together with every package it depends on, directly or not.

- **Package scope.** All files of a package share one item scope. Items are referenced by simple name. Two items of
  one package with the same name are an error (N0201), even in different files. `namespace` declarations are accepted
  and have no effect (retired by ADR 0013; they will become an error).
- **Dependencies** (M10 T5). A package names its dependencies in its manifest (`tooling.md` §4). A dependency's
  **public** items are reached by qualifying them with the dependency's name:
  - in a type, `geometry.Point`, `geometry.Pair<u8>`;
  - in an expression, `geometry.area(p)`, `geometry.LIMIT`, `geometry.Shape.Circle(2)`, a struct literal
    `geometry.Point { x: 1, y: 2 }` or `geometry.Pair<u8> { left: 1, right: 2 }`; in a pattern,
    `geometry.Shape.Circle(r)`. A qualified name is not a use of its simple name, so it is never N0313;
  - in an `impl`, as its interface or its target, where the orphan rule allows the impl (§21.1):
    `impl geometry.Shape for Tile`, `impl geometry.Scale<u8> for Tile`, `impl Named for geometry.Point`
    (ADR 0097). An impl declares no name, so N0315 does not apply to it.

  A static function of a generic type of a dependency is called through an import (`Pair<u8>.make()`), since
  `geometry.Pair<u8>.make()` does not parse (grammar.md §2.1: in an expression, generic arguments follow a simple
  name only).
- **Dependency names and items.** In a package, no item or type parameter may have the name of one of its
  dependencies (N0315): they share the namespace `geometry.X` is resolved in. A parameter, local, loop variable,
  closure parameter or pattern binding may (ADR 0074 §2.10):
  - in its scope, `geometry.x` in an expression is the local's member, and the dependency's values are unreachable;
  - types and patterns are unaffected (a local is never a type), so `geometry.Point` in a type, a struct literal
    `geometry.Point { … }` and a pattern `geometry.Shape.Circle(r)` keep naming the package's items;
  - where `x` is also a public item of the dependency, `geometry.x` is warning N0401, since the item is hidden.

  Elsewhere `geometry.x` means the dependency's item, and the compiler resolves it before type checking
  (`PackageNames`), with a syntactic scope walk to find the locals.
- **Imports.** `import geometry;` at the top of a file brings every public item of the dependency `geometry` into
  that file's scope; `import geometry.Point;` brings one (N0311 if it has none of that name, N0312 if it is not
  public). An import applies to its file only. The name before the `.` must be a dependency of the package (N0310).
- **Re-exports (ADR 0364).** `public import geometry;` and `public import geometry.Point;` import as above and also
  make what they import a public name of the importing package: a package that depends on it reaches the item as
  `frame.Point`, through `import frame;` or `import frame.Point;`, without naming `geometry` in its manifest. The
  re-exported name is the same item, not a copy: `frame.Point` and `geometry.Point` are one type, and a package that
  reaches it both ways has no N0313 for it. A package's public names are, in this order, its own public items, then
  its by-name re-exports, then what its whole re-exports export; a re-export of a re-export is followed to the item
  that declares the name, which always ends, since dependencies form no cycle. Only a public item is re-exported:
  `public import geometry.Hidden;` of a non-public item is N0312, as any import of it. In the re-exporting package,
  **N0415** (an error) reports a name re-exported twice with two meanings (two by-name re-exports of one name from
  different items, or two whole re-exports both providing one name that no own item or by-name re-export settles),
  and a by-name re-export of a name the package declares itself. `internal import` and `private import` are N0100.
  The package's generated documentation lists its own items, not what it re-exports.
- **Where a name is resolved.** A name in a declaration is resolved in the file that declares it. So the types in an
  interface's method signatures are those of the interface's file wherever it is implemented: an impl in a file that
  does not import `geometry.Drag` still implements `fn drag(borrow this) -> Drag?` of `geometry`'s interface by
  naming that type in its own file's terms (an import, or `geometry.Drag`), and a `Drag` of its own is another type
  (N0267). An unknown type in an interface's signature is N0204 once, at the interface, implemented or not.
- **Visibility between packages.** Only `public` items are visible to other packages, and of a public struct only its
  `public` fields and methods; `internal`, the default, keeps an item within its package, and `private` within its
  file (§12). Naming another package's non-public item is N0312. A public function, constant, field, method or struct whose
  signature names a type its dependents cannot see (a public function returning an internal struct) is N0314. An
  `impl I for T` applies wherever `I` and `T` are both visible.
- **Visibility within a package (ADR 0109).** A `private` item is usable only in the source file that declares it:
  a function (an `extern` block's included), struct, enum, interface, constant or static at the top level; a method,
  static function or associated constant in a struct's body or in an `impl T { … }` block, whose file is the
  block's (ADR 0064 §1); and a field (§12). Naming it in another file of the package is N0296, wherever the name is written:
  called, used as a value, in a type, a bound, an `impl` header, a struct literal or a pattern. The item is found
  and then refused, so the message says which file it is private to, and the check goes on with the item.
  - **Each file's private items have a scope of their own (ADR 0230).** The package's `public` and `internal` items
    share one scope; a file's `private` top-level items are a scope of that file, so two files may each declare a
    private item of one name, and each means its own. A name in a file means, in this order: a local, parameter or
    type parameter; the file's own private item; the package's item; `dep.X` and the file's imports; lib/core's item
    and a built-in function; else another file's private item of the package, which is found and refused (N0296).
    So a private item may have the name of a package item of another file, or of a lib/core item, and hides it in
    its own file only. In one file two items of one name are N0201, private or not. The entry function (`main`)
    keeps one scope in the package, private or not; C names that C defines (`extern "C"` functions, `@export`,
    `@repr` types) stay one namespace (§28.2). An `impl` names its interface and type, and `impl T { … }` its
    target, as its file means them.
  - **A package's tests have a scope of their own (ADR 0382).** The items of the files in the root's test
    directories (tooling.md §10.1), other than `private` ones, are the package's **test scope**, not the package's
    scope. A name in a test file means, in this order: a local, parameter or type parameter; the file's own private
    item; the test scope's item; the package's item; then as in any file. So a test helper may have the name of a
    package item, and hides it in the test files only, as a private item hides one in its file; no warning says
    so. Two items of one name in the test scope are N0201, `@test` functions included. The package's sources never
    see the test scope: a source file naming a test item is N0200. The test scope's C names have a mark of their
    own (`ceeF_0t_contains`, c-backend.md §2.1), so a test item and a package item of one name never meet in C.
  - Only naming is confined. A value whose type is a private struct or enum may reach another file through a
    function that is not private, and be held, passed on and inferred there; its fields and methods keep their own
    visibility. A generic function's body is checked as its own file's code in every instance, whichever file asks
    for the instance.
  - A file under `tests/` is a file like any other (`tooling.md` §10.1): it sees the package's `internal` items,
    not its `private` ones.
  - In another package a private item is N0312, as any item that is not public; a private field is N0296 there too.
  - A function of an `impl I for T` block takes no modifier but `public` (`grammar.md` §2), which has no effect: the
    method is as visible as the interface.
- **Built-in scope** (outside the package scope, so a user item hides a built-in): `Console.write`,
  `Console.writeLine`, `Process.exit`, `truncate`, `Secret.wipe` (§42.1), and the primitive type names.
- **Reserved names.** The types and values the compiler itself implements are found by name wherever a type or a
  constructor is written, in the libraries' code as in a package's, so no item may take their names (**N0201**,
  "is a built-in name"): `Result`, `Ok`, `Err`, `Box`, `Scratch`, `Pool`, `PoolBox`, `Vector`, `String`, `SlotMap`,
  `StableVector`, `Handle`, `File`, `TcpListener`, `TcpStream`, `Ptr`, `Slice`, `SliceMut`, `Cpu`, `Target`, and
  `AllocError`, `IoError`, `SystemHeap`, `FailingAllocator`, `SecretHeap` (§42.2). The reservation is not needed for safety; it keeps one
  meaning for each of these names in every file. A local may have such a name.
- **`lib/core`** (and, hosted, `lib/std`) is in scope in every package, unqualified. A package may declare an item with
  one of their names (ADR 0075 §5; before it, N0201): the package's item shadows the library's in that package, while
  the libraries' own code still finds its own. So a name a release adds to a library is not a source change. In C
  the library's item is then emitted as `ceeT_lib_…`, `ceeF_lib_…` and the like.
- **Function scope.** Parameters, then nested block scopes. A local is visible from the end of
  its declaration to the end of its block.
- **No shadowing of locals.** Declaring a local or parameter whose name is already a local or
  parameter in scope is an error (N0203), as in C#. Shadowing an *item* with a local is allowed.
- **Lookup order** for a simple name: locals (innermost first), the package's items, the file's imports, `lib/core`,
  built-ins. Two imports that both provide a name are an error where the name is used (N0313), not where it is
  imported. An import of the name itself (`import geometry.Point;`) settles it in its file against whole imports
  that also provide it, and two imports that reach one item, the same item re-exported, are not N0313 (ADR 0364). A use is a lookup of the simple name: a declaration's name (a variant, field, method, parameter or local),
  a member after `.` and a name a local or parameter in scope shadows are not uses. For `a.b`: if `a` is a local or an
  item of the package or of `lib/core`, `.b` is a member as before; otherwise, `a` being a dependency (and so not an
  item, N0315), `a.b` is that dependency's item `b`, unless a local `a` is in scope there (ADR 0074 §2.10). `T.NAME`,
  with `T` a struct or an enum, is its associated constant (§10).
- **Messages and C names** write an item of a dependency with its package's name, `geometry.Point`; the C backend
  gives it a prefixed name, `ceeT_8geometry_Point` (`c-backend.md` §2.1).

## 3. Bindings and mutability

- `let x = e;` declares an immutable local and **requires** an initialiser (N0220).
- `let _ = e;` (ADR 0072) binds nothing: `e`, any expression, is evaluated and its value destroyed at the end of the
  statement (a non-Copy value is consumed). `_` may be used any number of times; `var _` and `let _: T` are N0100.
- `var x = e;` / `var x: T = e;` / `var x: T;` declare a mutable local. Without an initialiser
  the type is required (N0221), and the variable must be definitely assigned before every read (§7).
- Without an annotation, a local's type is the type of its initialiser. An initialiser of type
  `void` is an error (N0224).
- Parameters and `const` items are immutable. Assigning to them, or to a `let`, is N0211.
- An assignment target is a mutable place: a `var` local, or a field (§12), an element (§16.3) or the referent of a
  `borrow mut` (§13.3) reached from one. (In M1 only locals were; a member target was N0216.)
- A target may also start at an expression whose type is a `borrow mut T` or a `SliceMut<T>`, a call's result most
  often, followed by fields and indexes (ADR 0388): `g.data().bytes = 5`, `m.getMut(k)?.total += 1`,
  `rows.slot(i)[0] = x`. The write goes through that reference, which is evaluated first, before the right-hand side,
  and held until the end of the statement, as `{ let held = g.data(); held.bytes = 5; }` holds it: a right-hand side
  that borrows its receiver again is N0241. Through a `borrow T` it is N0211. A path that starts at a call returning
  a value is N0216: the write would go to a temporary that no one could read.

## 4. Integer literals

- A suffixed literal (`7u8`) has the suffix's type.
- An unsuffixed literal takes the **expected type** from context (§5) if that type is an
  integer type. With no integer expectation it defaults to `i32`.
- The value must be representable in the literal's type (N0206). A literal directly under
  unary minus is checked as a negative value, so `-128i8` and `-9223372036854775808` (as `i64`) are valid.
- **Character literals** (M11, G4a). `'k'` is an integer literal whose value is the character's Unicode scalar value
  (`grammar.md` §1.6, escapes included: `'\n'` is 10). It takes its type from context like an unsuffixed literal,
  so `c == 'k'` with `c: u8` compares bytes, and `'0'..'9'` is a range. With no integer expectation it is a `u32`.
  In an 8-bit type it must be ASCII (at most `0x7F`), since a larger scalar value is more than one byte in UTF-8 and
  would not equal any byte of the text (N0206). It is a pattern too (§15.2). CeeSafe has no `char` type: text is UTF-8
  bytes (§22.2), and a character type is left for when text gains character iteration.

## 5. Expected types (bidirectional checking)

Each expression is checked against an optional expected type:

- local initialiser → the annotated type; assignment value → the target's type;
  argument → the parameter type; `return` value → the return type; `const` value → its
  declared type; `if`/`while` condition → `bool`; each value branch of an `if` or `match` expression → the
  expression's expected type (§15.3), also where the expression is in parentheses: `(if (b) 308 else 307)` gives
  its branches the type expected of the parentheses.
- An expression's *actual* type must equal the expected type, unless it is *never* (N0205).
- **Flexible operands.** An expression is *flexible* if it consists only of unsuffixed integer
  literals combined with unary `-` or `~`, parentheses and the arithmetic/bitwise binary operators, or (M11) if it is an
  `if` or `match` expression whose expression branches are all flexible (§15.3). Since M11 (G7), unsuffixed float
  literals combined the same way are flexible too; they take an expected `f32` or `f64` instead (§35.2).
  For a binary operator whose operands must have the same type:
  1. if the operator's result type is the operand type and an integer type is expected, both
     operands are checked against it;
  2. otherwise, if exactly one operand is flexible, the other operand is checked first
     (without expectation) and its type becomes the flexible operand's expected type;
  3. otherwise both are checked without expectation (flexible ones default to `i32`).

  So `x + 1` with `x: u8` types `1` as `u8`, and `let y: u64 = 2 * 3;` types both literals as `u64`. Once typed,
  an expression of integer literals alone is evaluated for operations that would panic (§6, literal arithmetic).

## 6. Operators

All binary operators require both operands to have the **same type**. There are no implicit
conversions.

| Operators | Operand types | Result | Runtime behaviour (implemented in 1c) |
|---|---|---|---|
| `+ - *` | integer | same | overflow → panic |
| `/ %` | integer | same | zero divisor → panic. `MIN / -1` → panic (overflow). `/` truncates toward zero, `%` has the sign of the dividend, and `MIN % -1` is `0` |
| `& \| ^` | **unsigned** integer | same | |
| `<< >>` | left: **unsigned** integer; right: any integer type | left type | amount `< 0` or `≥ bit width` → panic. `>>` is logical |
| `== !=` | integer or `bool`; also floats, views, pointers, fieldless enums, slices and arrays (§16.2), `String` (its text), and a type `@derive(Equal)` gave equality (§28.7) | `bool` | |
| `< <= > >=` | integer; also floats (§35.3), and text: `StringView` and `String`, mixed as for `==` (ADR 0383) | `bool` | text compares its bytes in order, as `a.compare(b)` |
| `&& \|\|` | `bool` | `bool` | short-circuit |
| unary `-` | **signed** integer | same | `-MIN` → panic |
| unary `!` | `bool` | `bool` | |
| unary `~` | **unsigned** integer | same | every bit flipped (ADR 0176) |

**Literal arithmetic** (ADR 0110). An expression made only of integer literals (suffixed or not, character literals
included), unary `-` and `~`, parentheses and the arithmetic, bitwise and shift operators is *literal arithmetic*. Wherever
it stands in a function's body (an initialiser, an operand of a larger expression, an argument, a branch), the
outermost such expression is evaluated when the program is compiled, once its type is known (§5), exactly as a
constant's value is (§10). If an operation in it would panic (overflow, division or remainder by zero, `MIN / -1`,
`-MIN`, a shift amount out of range), that is a compile error (N0217) with the constant's message, instead of a
panic every time the statement runs: `let big: u8 = 200 + 100;` is N0217, "the result 300 does not fit in 'u8'".
The rule finds errors and changes nothing else: the expression's type and value are what they were. It is about
what is written, not what is known: an expression with a name (a local, a parameter, a `const`), a call, a cast or
a float literal in it is not literal arithmetic, and panics when it runs, as the table says; so the methods below
take any literal (`200u8.wrappingAdd(100)`), though an argument that is itself literal arithmetic is under the
rule. The error is reported in code that is never run and in a generic function's body, once, as a type error is.

**Explicit overflow behaviour** (M11, G4b; OD-6). The operators panic on overflow. Where a program wants another
behaviour, every integer type has nine methods. Each takes one argument of the receiver's type, and a flexible
literal adapts:

| Method | Result | On overflow |
|---|---|---|
| `x.wrappingAdd(y)`, `x.wrappingSub(y)`, `x.wrappingMul(y)` | `T` | the result modulo 2^bits, in two's complement for signed types |
| `x.checkedAdd(y)`, `x.checkedSub(y)`, `x.checkedMul(y)` | `T?` | `null` (otherwise `Some` of the result) |
| `x.saturatingAdd(y)`, `x.saturatingSub(y)`, `x.saturatingMul(y)` | `T` | the nearest of `T`'s minimum and maximum |

Two more take one argument the same way and cannot overflow (ADR 0063): `x.min(y)` and `x.max(y)`, of result `T`,
the smaller and the larger operand (`x` when they are equal).

`x.mulHigh(y)` (ADR 0092) takes one argument the same way and cannot overflow either: the upper half of the full
product, of result `T`. For a `T` of `n` bits it is floor(`x` × `y` / 2^`n`), computed exactly; on a signed type the
product is signed and the result rounds towards negative infinity. `x.wrappingMul(y)` is the lower half, so the two
are the whole product. The generated C is one multiply instruction where the target has one: a 128-bit product on GCC
and clang, `__umulh` on MSVC, and four 32-bit products elsewhere and in the interpreter.

`x.carryingAdd(y, carry)` and `x.borrowingSub(y, borrow)` (ADR 0332), on unsigned types only, take two arguments of
the receiver's type (a literal adapts) and give a tuple `(T, T)`: `x + y + (carry & 1)`, or `x - y - (borrow & 1)`,
modulo 2^bits, and the carry or borrow out, 0 or 1. Only the carry's lowest bit counts, so neither panics; on a
signed type they are N0234. They are multi-word arithmetic's limb step, `let (sum, out) = a[i].carryingAdd(b[i],
carry);`, and the generated C is one add- or subtract-with-carry where the target has one: `_addcarry_u64` and
`_subborrow_u64` on x86-64, `__builtin_addcll` and `__builtin_subcll` elsewhere with clang and GCC 14, then a 128-bit
sum, then the bits of the operands. The compiler knows the carry is 0 or 1, so a mask made from it goes through
`Secret.barrier` (§42.5).

`x.wideningMul(y)` and `x.carryingMulAdd(y, a, c)` (ADR 0336), on unsigned types only, give the whole product as a
tuple `(T, T)`, low half first: `x·y`, and `x·y + a + c`. The arguments are of the receiver's type (a literal adapts).
The sum is at most 2^(2·bits) - 1, so it always fits, and neither panics; on a signed type they are N0234.
`carryingMulAdd` is multi-word multiplication's step, `let (low, high) = a[j].carryingMulAdd(b[i], t[i + j], carry);`.
The generated C is one multiplication where the target has a 128-bit type (GCC, clang), else `mulHigh`'s product and
the carries' bits. The high half of these four methods is written to a scalar of the call's own, not to the tuple's
field, so that it stays in a register in a loop (ADR 0336 §2.3).

**Vectors of lanes** (ADR 0333). `U32x4` is four `u32` lanes and `U64x2` two `u64` lanes: built-in value types of
16 bytes, aligned to 16, Copy, with the same meaning on every target. For `V` either type, `T` its lane type and `N`
its lane count, every operation works lane by lane, as the integer method or operator of the same name on `T`:

- `V.of(lanes: [T; N])` (lane 0 first), `V.splat(x: T)` (`x` in every lane), `V.zero()`; `v.lanes() -> [T; N]`.
- `a.wrappingAdd(b)` and `a.wrappingSub(b)`, modulo 2^bits in each lane; `a & b`, `a | b`, `a ^ b` and `~a`, and the
  compound assignments `&=`, `|=` and `^=`.
- `v.rotateLeft(n)`, `v.rotateRight(n)`, `v.wrappingShl(n)` and `v.wrappingShr(n)`: every lane by the same `n: u32`,
  taken modulo the lane's width; the shifts shift in zeros.
- `V.fromBits(c: CU8x16)` and `v.toBits() -> CU8x16` (§31, ADR 0308): the same 16 bytes, each lane little-endian, lane
  0 in the lowest bytes.

Nothing else applies: `+`, `-`, `*`, the shift operators, `==` and the comparisons are N0207, `as` to or from a vector
N0208. No operation depends on a lane's value to choose what it does, so the types are fit for secrets (§42). The
generated C is GCC's and clang's `vector_size(16)` types, whose operators compile to SSE2 or NEON, through
`static inline` functions in rt.h (`ceesafe_u32x4_add` and so on); other C compilers get a struct of lanes and loops,
and the interpreter computes lane by lane.

On signed types (ADR 0063 §2.5), `x.abs()` is the magnitude as a `T`. It panics at `T`'s minimum, whose magnitude
`T` cannot hold, exactly as `-x` does, reported at the call. `x.unsignedAbs()` is the magnitude in the unsigned type
of the same width and never panics. Neither exists on unsigned types (N0234).

**Bit methods** (ADR 0071 §2.3). On every unsigned type, `x.rotateLeft(n)`, `x.rotateRight(n)`, `x.wrappingShl(n)` and
`x.wrappingShr(n)` take a `u32` amount (a flexible literal adapts), taken modulo the bit width, and are of type `T`;
`x.leadingZeros()`, `x.trailingZeros()` and `x.countOnes()` are a `u32` (the width for a zero `x`). On a signed type
they are N0234, as the bit operators are restricted to unsigned types, except the masking shifts. `x.byteSwap()` is
on every integer type: the bytes in the other order, of type `T` (two's complement for signed types; a one-byte type
is unchanged).

**Shifts of signed integers** (ADR 0223). `x.wrappingShl(n)` and `x.wrappingShr(n)` are on every signed type too,
with the same `u32` amount taken modulo the width `w`, and of type `T`. `wrappingShl` is the unsigned shift of the
same bits: the result is `x` × 2^(n mod w) modulo 2^w, in two's complement. `wrappingShr` is **arithmetic**: the
bits shifted in are copies of the sign bit, so the result is ⌊`x` / 2^(n mod w)⌋, rounded towards negative
infinity (`(-7i32).wrappingShr(1)` is −4, `(-1i32).wrappingShr(31)` is −1). Neither panics; an amount of the width
or more wraps round (`x.wrappingShr(w)` is `x`), as on unsigned types. A shift that saturates instead of wrapping,
⌊`x` / 2^n⌋ for every `n`, is `x.wrappingShr(n.min(w - 1))`.

None of them panics except `abs`. Their names are reserved on integer types: an `impl` for an integer type cannot define a method
with one of these names (N0228). In C they are `static inline` helpers of `rt.h` with no undefined behaviour: a
wrapping operation computes in the unsigned type of the same width and converts back with `cee_as_iN`
(`c-backend.md` §6).

Bitwise operators and shifts are restricted to unsigned types in M1. This avoids the
implementation-defined and undefined parts of C's signed bit operations. Reinterpret
with `truncate<u32>(x)`, or shift a signed value with `x.wrappingShl(n)` and the arithmetic `x.wrappingShr(n)`, whose
behaviour is defined for every amount (ADR 0223). Relaxing this later is backward compatible. A shift amount that is a
flexible literal is typed as `u32`. Other mismatches are N0207.

## 7. Conversions

- `e as T` is allowed only when **every** value of the source type is representable in `T`
  (N0208 otherwise):
  - identity;
  - `uN → uM` and `iN → iM` for M ≥ N;
  - `uN → iM` for M > N;
  - `bool →` any integer type (`false`→0, `true`→1).
  `isize`/`usize` are taken as 64 bits wide for this check on every target (ADR 0192 §2.4), so that a program that
  checks on one target checks on all: `u64 as usize` and `i64 as isize` are accepted everywhere. On a 32-bit target
  such a conversion is emitted as a checked one: a value that does not fit
  panics ("conversion loses information on this 32-bit target", the runtime's `CEE_PANIC_NARROWING`), as an index
  out of range does. So `as` never loses information on any target: it is exact or it stops. Floats (M11, §35.4):
  `f32 → f64`, and the integers that a float type holds exactly.
- `truncate<T>(e)`: `e` of any integer type, `T` any integer type. The result is `e`
  modulo 2^bits(T), reinterpreted in `T` (two's complement). It is always defined. Use it for
  narrowing and for signed↔unsigned reinterpretation.
- `checkedTruncate<T>(e)` and `saturatingTruncate<T>(e)` (ADR 0074 §2.9): `e` of any integer type, `T` any integer
  type. `checkedTruncate` gives `T?`: `e`'s value when `T` holds it, else `null`. `saturatingTruncate` gives `T`:
  `e`'s value when `T` holds it, else `T`'s least value for an `e` below `T`'s range and its greatest for one above.
  Both are always defined. They also convert floats (§35.4).
- The three spellings say what may happen to the value: `as` never loses information; `truncate` wraps;
  `checkedTruncate` and `saturatingTruncate` check or clamp (`checkedTruncate<i64>(n)!` for a `usize` `n`).

## 8. Calls and statements

- A callee must be a package function, or one of the built-ins below (N0210 otherwise).
  Functions are not values in M1 (since M11 they are, §36.1). The argument count must match (N0209), and each argument is
  checked against its parameter type.
- **Default values** (ADR 0428). A parameter may have one, `alignment: Alignment = Alignment.Center`, and a call may
  then leave it out: a call with `k` arguments for `n` parameters gives the first `k`, and each later parameter takes
  its default; a parameter left out that has none is N0209. With a trailing block (§36.2), the block is the last
  parameter's argument and the arguments in parentheses are the first ones, so `s.overlay { … }` and
  `s.overlay(Alignment.Top) { … }` both call `fn overlay(this, alignment: Alignment = Alignment.Center, content:
  borrow mut fn())`.
  - A default is a constant (§10) of the parameter's declared type: what a `const`'s value may be (literals,
    constants, operators, casts, struct literals, arrays), or an enum variant without a payload. It is checked where
    the function is declared, with no local in scope, so it cannot name another parameter or `this` (N0200), nor make
    a call (N0217). A parameter whose type is a type parameter `T` takes no default: no constant has type `T`.
  - Only from the end: after a parameter with a default, every parameter has one, except that the last may go
    without when it takes a trailing block (a closure or function type); otherwise N0373.
  - The call is an ordinary call with every argument: a default adds no hidden parameter, and a function's C
    signature, its function type and a function value (§36.1) take every argument.
  - An interface method's defaults are the interface's (§21): a call on the concrete type, through a bound or
    through `dyn` uses them, and an impl's method writes none (N0373).
- Built-ins:
  - `Console.write(x)` and `Console.writeLine(x)`: `x` is an integer, a float (§35.7), a `bool`, a `StringView`
    (§22.2) or a `String` place (§23.2), or a reference to one of them; a `$"…"` or any other value that implements
    `Display`, but a `ByteString` (ADR 0231 §2.6), is shown as `Console.format("{}", x)` would (§26.31, ADR 0352), as
    it is for `Console.writeError(x)` and `writeErrorLine(x)`; anything else is N0207. `writeLine()` with no argument
    writes a newline; `write()` is N0209. Both return `void`.
  - `Process.exit(code: i32)`: has type *never*.
  - `truncate<T>(e)`: see §7. Exactly one type argument (N0216 for other generic arguments).
  - `panic(message: StringView)` (ADR 0075 §2.8): has type *never*. It panics with the program's message:
    `ceesafe panic: <message> at <file>:<line>:<column>`. In a freestanding program the environment's `ceesafe_panic`
    gets `CEE_PANIC_EXPLICIT` ("explicit panic") and the message is not shown.
  - `assert(condition)` and `assert(condition, message)`: `void`. When the condition is false, they panic with
    "assertion failed" or the message. The message is evaluated only then. Assertions are always checked; no build
    leaves them out (`debugAssert`, below, is the one that release builds leave out).
  - `debugAssert(condition)` and `debugAssert(condition, message)` (ADR 0087 §2.5): `void`. They are checked in every
    build, like any call, but evaluated only when debug assertions are on: under `build -g` (unless
    `--no-debug-assertions`) or `--debug-assertions` (`build`, `run`), under `ceesafec test`, and in the interpreter
    (unless `run --interp --no-debug-assertions`). When they are off, nothing of the call is compiled: the C is
    `#if CEE_DEBUG_ASSERTIONS`, which the program defines as 0 or 1. A failure panics as `assert` does. Since the call
    may vanish, its arguments may change nothing that exists before it (N0360):
    - no assignment, `mut` argument or `borrow mut this` call on a place not declared inside the arguments, no move of
      one (`debugAssert(consume(v))`), and no way out of the arguments but their end: no exit from the function
      (`?`), no `break` or `continue` to a loop outside them, and no process exit (`Process.exit`), directly or
      through a call. A move of a place used after the call is N0360 at the call as well as N0250 at the use;
    - no write through a raw pointer or to a `static mut` (reading one is allowed);
    - no `sleep` or `suspend` effect (§32.1): no I/O, no `await`. Allocating is allowed, and so is freeing what the
      arguments allocated;
    - no call of a C function, even one declared `@effects()`, and no call through a closure, a function value or a
      `dyn` method. lib/core's atomic loads (`AtomicU32.load`, …) and `Cell.get` only read and are allowed; atomic
      stores, swaps, fetches and compare-exchanges, lock acquisition and `RefCell.read`/`write` are not;
    - a call is allowed when its callee's body, and everything it calls or drops, keeps these rules, writes through
      its own `borrow mut` parameters aside (the caller's `mut` argument is what is checked). Drops count: a temporary
      the arguments make is dropped inside the call, so its `drop` block is checked as a call. The checker infers
      this per function with §32.1's machinery, as an internal fourth fact that no `@effects` list names.

    To assert through something the rules refuse, bind the value to a local before the call, or put an `assert` in
    `if (cfg("NAME")) { … }` (ADR 0080 §3.3).
  - `replace(mut place, value) -> T` (ADR 0075 §2.11): puts `value` in the place and returns the old value.
    `swap(mut a, mut b)` exchanges two places of one type (N0205 otherwise). Each argument is `mut` and a place
    (N0249, N0247). Neither leaves a place moved-from, so both work for any type, a field of a struct with a `drop`
    block included: `replace(mut this.buffer, Vector<u8>.create())` is how a method gives a field up. A bare binding of
    type `borrow mut T` (a parameter, a `let`) names its referent, as an assignment to it does: `replace(mut out, v)`
    with `out: borrow mut T` replaces what `out` refers to, through a reborrow, so `out` is usable after it; a field of
    reference type (`mut h.r`) is still the field.
  - `arrayFrom(f)` (ADR 0198 §2.2): an array of `N` elements, `f(0)` to `f(N − 1)` moved in, in order (§16.2).
  - A package's own function or item of one of these names shadows the built-in (§2).
- An expression statement must be a call, an `await`, or `?` or `!` on any operand (N0225; ADR 0138 §5): `x!;` checks
  that `x` holds a value, and `x?;` returns when it does not. `1 + 2;` is rejected; `let _ = 1 + 2;` discards any value (§3).
  A call statement whose value is a `Result` is warning N0402 (§17.5).
- `a ?? { … };` is a statement too (ADR 0363): `a` is an optional (§22.1), and when it is `null` the block runs, which
  must leave: its end reachable is N0213, a block that ends with a value N0225. When `a` holds a value, the value is
  not read and is dropped, and the statement does nothing more: `slot ?? { return Err(e); };`. A `Result` is taken
  apart by a pattern instead, `let Ok(_) = r else { … };` (§15.5); `??` on one is N0262, whose message says so.
- `break`/`continue` must be inside `while`, `loop` or `for` (N0214).
- `return;` only in a `void` function. `return e;` only in a non-`void` function (N0215), except that `return v;` of a
  unit local is `return;` (§20.4). Neither is allowed in a `never` function (§1), which does not return (N0215).

## 9. Control flow facts

- **Definite assignment.** A local may be read only if it is assigned on every path from its
  declaration to the read (N0212). Compound assignment (`x += 1`) reads `x`, before its
  right side is computed (ADR 0442). Code that is
  unreachable is not checked. M1 has no moves, so the analysis is a forward must-analysis
  over the structured statements; it moves to NIR in M2.
- **Termination.** A statement *may complete* unless it is a `return`, `break` or
  `continue`, or a call of type *never*. It also may not complete if it is a block containing
  such a statement, an `if` with an `else` whose two branches both cannot complete, or a `loop`
  with no `break` that targets it. A `while` loop may always complete, whatever its condition:
  write `loop` for infinite loops. An `if` or `match` expression (§15.3) cannot complete when none of its
  branches can: its condition or scrutinee does not complete, or every branch is a block that cannot complete.
- **Missing return.** If the end of a non-`void` function body may be reached, that is N0213. For a function
  returning `never` (§1), the end must be unreachable too: every path ends in a call of type *never* or a `loop`
  without `break`.

## 10. Constants

- `const N: T = e;` where `e` is a constant expression: literals, other constants, and unary,
  binary, `as` and `truncate` applied to constant expressions. Calls are not constant (N0217), except `embed` and
  `embedText` (§10.1), a constant view's `.bytes()` (below) and the vector operations (below). `==` and `!=` on constant views compare their bytes
  (`"a" + "b" == "ab"` is `true`).
- Constants are evaluated at compile time with the runtime semantics of §6. An operation in a constant's value that
  would panic at runtime (overflow, division by zero, bad shift) is a compile error (N0217). In a function's body
  the same holds for literal arithmetic only (§6, ADR 0110): a use of a constant there is a name, so `K + 100`
  with `const K: u8 = 200;` is checked when it runs.
- A constant that depends on itself is N0218.
- Uses of a constant are replaced by its value, typed as the constant's declared type.
- A constant's type may be a vector, `U32x4` or `U64x2` (§6, ADR 0333), whose value is made with their functions and
  operations except `fromBits` and `toBits` (a `CU8x16` has no constant); it is evaluated lane by lane, and its
  `lanes()` is a constant array.
- A constant's type may be a `StringView` (ADR 0064 §2) or a lib/core `CStr` (§22.3, ADR 0087 §2.4), whose value is
  a string literal or a `c"…"`, or a `Slice<u8>` of static bytes (below), or a plain struct (below); other struct
  types are N0216.
- **Constant structs** (ADR 0180). `T` may be a **plain struct**: one that needs no drop and has no region, whose
  every field is an integer, `bool`, a float, a `CChar`, an array of these, or a plain struct (a `GUID`, a `PROPERTYKEY`,
  a table row). `e` is its literal, `T { f: e1, … }`, every field's value a constant expression (a call is N0217), or
  another constant of the type. A use is the value, like the literal: its fields are read (`KEY.fmtid.data4[7]`),
  and it is copied, passed and bound as any value. A struct that owns memory or holds a loan is N0216 (N0246 for a
  region parameter), at the constant's type.
- **Constant arrays** (C9, ADR 0014): `T` may be `[E; N]` with `E` an integer type, a float type, `CChar` (ADR 0226
  §2.3), `bool`, `StringView`, `Slice<u8>` (static bytes, below) or a plain struct (ADR 0180), and
  `e` an array literal `[e1, …, eN]` or repeat `[v; N]` of constant expressions. A use is the whole array's value,
  like an array literal: it can be indexed and iterated, its `.length` read (ADR 0072), and bound to a local to be
  sliced or borrowed. The values are in the program once: a use that only reads the array, such as an index, a
  `for` or a shared slice for its statement, reads them there, and any other use copies them (optimisations.md §9,
  ADR 0459), so a table costs the same as a `const` and as a `static`. A table whose
  slice or borrow is kept past its statement is a `static` instead (§39.2, ADR 0066): a constant has no address. Arrays of other types, and of arrays, are
  N0216 (a plain struct may hold an array).
- **Constant views** (ADR 0064 §2): `T` may be `StringView` (or an array of them, above), with string literals as
  the constant expressions. The value is static data, so a constant view holds no loans. The other reference types a
  constant may have are `CStr`, `Slice<u8>` and an array of `Slice<u8>`, all holding static data; any other is N0246.
- **Constant bytes** (ADR 0087 §2.8, §9). A constant's `Slice<u8>` is static bytes: an `embed(path)` (§10.1), or the
  `.bytes()` of a constant view (a string literal, a `StringView` constant, an `embedText` or a constant `+`), which
  is CeeSafe's spelling of a byte-string literal (`const MAGIC: Slice<u8> = "\u{7f}ELF".bytes();`). Nothing else gives
  that type a constant value: another call, or `.bytes()` of a view that is not constant, is N0217 (N0338 in a
  static), and `as` cannot make one (N0208).
- **Constant concatenation** (ADR 0087 §2.7). In a constant's value or a static initialiser (§39.4), `a + b` whose
  operands are both constant views (a string literal, a constant's name, an `embedText`, §10.1, or another such `+`)
  is a constant view: `a`'s bytes, then `b`'s. `A + B + C` folds left to right, and a constant of another package
  (`dep.PREFIX`) is a constant view like any. With a `c"…"` (or a `CStr` constant) as the right operand, the result is
  a `CStr<static>` whose text is `a`'s then the literal's: a NUL byte in `a` is N0006 at the `+`, as inside a `c"…"`.
  A `CStr` on the left is N0207. An operand that is not constant is N0217 in a constant and N0338 in a static, and
  so is a `+` whose result is longer than 16 MiB (16,777,216 bytes), `embed`'s limit (§10.1).
  Anywhere else, `+` on views stays N0207: text is joined at run time by appending to a `String`.
- `@export` on a constant makes it C data (§28.4).
- **Associated constants** (ADR 0074 §2.7): `const NAME: T = e;`, with a visibility as a method's, may stand in a
  struct body or an inherent `impl` block (§21.1), so an enum has them too (`impl Mode { const DEFAULT: u32 = 25; }`).
  They follow the rules above and are reached as `Type.NAME`, and from a dependent package as `dep.Type.NAME` when
  public (N0312 otherwise). A bare `NAME` does not reach one, inside the type's methods either.
  - A constant whose name is a field, method or variant of its type, or another of its constants, is N0228.
  - A generic struct or `impl` has none yet (N0216).
  - An associated constant takes no attributes (N0290).
  - An interface's constants (§21.1, ADR 0086 §2.4) become associated constants of each impl's target.
  - An array length in a type or a repeat may name a `usize` constant, top-level or associated (§16.1, ADR 0083
    §2.7): `[u8; LENGTH]` and `[u8; Oid.LENGTH]` are accepted, and so is a constant expression of type `usize` over
    them (ADR 0143): `[u8; Oid.LENGTH * 2]`.

### 10.1 Embedded files (ADR 0087 §2.8)

`embed(path)` is a file's bytes as a `Slice<u8>`, and `embedText(path)` the same bytes as a `StringView`, read when
the package is checked: `static ROOT_CERTS: Slice<u8> = embed("certs/root.der");`,
`const RUNTIME_JS: StringView = embedText("../js/runtime.js");`. They are built-in functions, which a package's own
item of the same name shadows.

- **The value** is static data, like a string literal's: it holds no loan, may be a constant's or a static's value
  (a constant or a non-`mut` static may have the type `Slice<u8>` for it, or an array of them; §10, §39.2), is used
  anywhere a literal is, and
  `embedText(…)` is a constant view that constant `+` joins (§10). A use of the constant is the same bytes.
- **The path** is a string literal or a constant view (N0362 otherwise), relative to the directory of the source file
  that names it, with `/` separators on every system. Nothing in it is expanded. N0362 for: an empty path; an
  absolute one (`/…`, `\…`, `X:`); a `\`, a `:`, a `$` or a `%` anywhere; a `~` first.
- **Where it may lead.** The compiler resolves the path fully, every symbolic link and `..`, as the system does
  (`realpath`; on Windows the final path of the opened file), and compares the result byte for byte with the real
  paths of its package's directory (the one holding `ceesafe.toml`) and of each of its `[embed] roots` (`tooling.md`
  §4.1). It must be one of them or below one: a symbolic link is followed only when where it leads is inside. A file
  given on the command line or to a server outside a package embeds only below its own directory.
  - **Code the user does not work on is confined.** A git or registry dependency, every package reached through one
    (its path dependencies, at any depth), and every package whose directory lies in the package cache
    (`$CEESAFE_HOME`, `tooling.md` §4.3), even as the root package (the language server going to a definition in a
    checkout, or `check` run there, with the path dependencies it reaches), embeds only inside that checkout: its
    roots, its own directory included, count only where their real paths lie inside it.
  - **The file read is the file checked.** The compiler opens the path first, without waiting (a FIFO cannot hang a
    check) and without taking a terminal, then checks the open file: its own real path (`F_GETPATH` on macOS,
    `/proc/self/fd` on Linux, `GetFinalPathNameByHandleW` on Windows) against the directories above, and that it is a
    regular file; then it reads at most 16 MiB + 1 bytes from it. A symbolic link swapped in between the checks and
    the read changes nothing.
  - **N0362 at the path** for: a path that names no file or leads outside these directories, with one message for
    both that names the path only as written (neither whether a file exists outside nor where a link leads is
    told); a directory, or anything but a regular file; a file of more than 16 MiB (16,777,216 bytes). A source with
    no file on disk (the MCP server's `files`, a library's sources) embeds nothing (N0362).
  - **Hard links are not detected.** A hard link inside the package to a file outside it is a name of that file
    inside the package, and its real path is inside: it is read. Making one needs write access to the package's
    directory and to the file, on the same volume; a package fetched by git or from the registry holds none (git
    stores no hard links).
- **Letter case.** Real paths are compared byte for byte. On a file system that ignores case, a spelling that names
  the file but differs in case from the directory's real path is refused (it may be outside), never wrongly accepted;
  macOS and Windows give the real path in the stored case, so a package is unaffected unless it spells its own
  directories otherwise.
- **`embedText`** also requires the bytes to be UTF-8 (N0361 at the path). A leading byte-order mark is kept.
- **When files are read.** Every command that checks the package reads them: `check`, `build`, `run`, `test`, `doc`,
  the language server and the MCP server. Each compilation reads each file once (by real path), so all its uses agree,
  and keeps no copy afterwards: a file changed between `check` and `build` is read again by `build`, which compiles
  the new contents. `embed` is how a program depends on a file; what the file depends on is the build's business.

## 11. `main`

If a function named `main` exists, it must take no parameters and return `i32` or
`void` (N0219). Whether `main` is *required* is decided by `ceesafec build` (increment 1c).

`main` cannot be `async` (N0219): the program's entry is a call, and a call of an async fn is a task that runs only
when something awaits or runs it (§40.1). A program with async code writes `fn main()` and runs its first task with
`Async.run(…)` (§40.4), where it also says what an error of the task does to the exit code.

## 12. Structs (M2a)

```ceesafe
struct Point {
    x: i64;
    y: i64;

    fn sum(this) -> i64 => this.x + this.y;                    // method: `this` by value
    fn origin() -> Point => Point { x: 0, y: 0 };             // static function
}
```

- **Declaration.** Top level only. Field names and member names (fields and functions) are unique
  within the struct (N0228). A field's type is any type but `void` (N0226); a reference, view or other scoped type
  needs a region parameter on the struct (§25). A struct
  must not contain itself by value, directly or through other structs (N0227: infinite size).
  Recursive data needs indirection (`Box`, M3). Empty structs are allowed.
- **Names.** A struct name is a package item (unique with functions and constants, N0201) and a
  type name. In expressions, `S.f(...)` calls the static function `f` of `S`.
- **Copy.** A struct is a Copy type iff every field is Copy, it has no `drop` block and it is not `@noncopy`
  (OD-7, §14.1): assignment, argument passing and return then copy the value. Any other struct is a move type.
- **Literals.** `S { f1: e1, …, fn: en }` must initialise **every** field exactly once (missing:
  N0229, unknown: N0230, duplicate: N0231), in any order. Each `ei` is checked against the field's
  type. Initialisers are **evaluated in source order** (`intermediate-representation.md`), not in
  declaration order.
- **Field access.** `e.f` where `e` has struct type `S` and `f` is a field of `S` has `f`'s type
  (unknown field: N0230; `e` is not a struct: N0234). An access chain `a.b.c` is a *place* if `a`
  is a local or `this`.
- **Field assignment.** `a.f = e` and `a.f op= e` require the root local `a` to be a `var` (N0211).
  `this` is immutable in a by-value method. The root must be definitely assigned *as a whole*
  first (N0212): a struct is not initialised field by field.
- **Methods.** A function in a struct whose first parameter is `this` is a method. `this` has the
  struct's type and is an immutable binding (a copy for Copy structs). It is called as `e.m(args)`,
  where `e` is evaluated first and passed as `this`. A static function (no `this`) is called as
  `S.f(args)`. Calling a method as `S.m()`, or a static function as `e.f()`, is N0233. `this`
  anywhere other than a method's receiver position or body is N0232.
- **Private fields (C7c).** A field declared `private` (`private data: T;`) is accessible only in the
  source file that declares its struct (`language-spec.md` §5: "visible within the declaring type or
  file"), and in any instance of a generic one there: read, assigned, borrowed and given in a literal.
  Anywhere else, naming it is N0296. A struct with private fields can therefore only be made by code in
  its own file, so types that cooperate, like a lock and its guard, can share their fields. It lets a type keep an
  invariant that safe code cannot break,
  such as "the data is reached only through a guard" (`integrations/cosmoos/c7/sync.cee`).
  `public` and `internal` fields, and the default, stay visible throughout the package.
- **Private methods (ADR 0109).** A method, static function or associated constant declared `private` is usable
  only in the source file that declares it, which for one in an `impl T { … }` block is the block's file, not the
  struct's: `v.m()`, `S.f()` and `S.NAME` elsewhere in the package are N0296 (§2). Before ADR 0109 only fields were
  checked, and the modifier on anything else had no effect within a package.
- **Operators.** No operator applies to struct values (N0207), except `==` and `!=` on a struct with
  `@derive(Equal)` (§28.7). `Console.write` prints a struct only through lib/core's
  `Display` (§26.31), N0207 otherwise.
- **Layout.** Fields are laid out in declaration order with C's rules (`@repr(C)` by default,
  `memory-model.md` §2). The compiler computes size, alignment and field offsets from `TargetInfo`.
  The generated C checks them with `_Static_assert` (`c-backend.md` §2), so a disagreement with the
  real C compiler fails the build instead of miscompiling.

## 13. References (M2b)

The algorithm that enforces these rules is in `lifetimes.md`.

### 13.1 Types
- `borrow T` (shared) and `borrow mut T` (exclusive), where `T` is any non-reference, non-`void`
  type. `borrow borrow T` is rejected (N0246). At runtime a reference is a non-null pointer.
- **Where references may appear (v0):**
  - parameter types;
  - `let` locals with an initialiser;
  - return types (with a source list, §13.5).

  They may **not** appear in struct fields (E3), constants, or `var` locals (N0246); a shared view, `StringView` or
  `Slice<T>`, may be a `var` (§19.1, ADR 0138 §4). Struct fields of reference type need lifetime parameters (OD-3).
- `borrow T` is Copy. A `borrow mut T` value is never copied: every use reborrows it (§13.3).

### 13.2 Creating references
- `borrow p` / `borrow mut p`, where `p` is a **place**: a local, `this`, a field path, or a path
  through a reference such as `r.f` (`(*r).f`). Borrowing anything else mutably is N0247; bind the value
  to a local first.
- `borrow e` of a value that is no place (ADR 0227 §2.1): a literal, a call's result, or a field or element path
  from one (`borrow 1u32`, `borrow make()`, `borrow make().name`) is a shared borrow of a temporary that lives until
  the end of its statement, as a receiver's is (below). It may be passed or used within the statement
  (`map.contains(borrow 1u32)`); kept in a `let` used after the statement, it is N0243. `borrow mut e` of a value is
  still N0247: what a call would change is a temporary no one could read.
- `borrow mut p` requires `p` to be mutable: rooted at a `var` local, or reached through a
  `borrow mut` reference (N0248). A `let` binding, a parameter, a by-value `this`, and anything
  reached through a shared reference are immutable. That holds through a `borrow mut` or
  `SliceMut` stored where a shared reference leads: in `h.v` with `h: borrow Holder` and
  `v: borrow mut Vector<T>`, the vector cannot be changed, as with Rust's `& &mut T`.
- **Call sites.**
  - A `borrow T` parameter accepts a place or value of type `T`, borrowed implicitly. A value
    becomes a temporary that lives until the end of the statement.
  - A `borrow T` parameter also accepts `borrow T` or `borrow mut T`; the latter is coerced by a
    shared reborrow.
  - A `borrow mut T` parameter accepts `mut p`, where `p` is a mutable place of type `T`, or a
    `borrow mut T` value (reborrowed).

  - A `borrow T?` parameter accepts a place of type `T?` or `T`, and a `(borrow mut T)?` parameter `mut p` of one
    (§22.1, ADR 0074 §2.5).

  The `mut` marker is required for a plain place and is rejected where the parameter is not
  `borrow mut` (N0249). It makes mutation visible at the call site, as C#'s `ref` does.
- **Receivers.** `fn m(borrow this)` and `fn m(borrow mut this)` declare reference receivers;
  `this` then has type `borrow S` / `borrow mut S`. In `e.m(…)` the receiver is borrowed
  implicitly, with no marker. For `borrow mut this`, `e` must be a mutable place or a
  `borrow mut S` value (N0248).
- **A temporary as a receiver** (ADR 0073 §2.1). A receiver of a `borrow this` or `borrow mut this` method that is
  not a place, `make().view()` or `text.split(",").next()`, is evaluated into a temporary that lives until the end of
  its statement (§14.5), and the receiver borrows it; so is a field path on one (`holder().name.view()`). A result
  derived from it may be used within the statement; kept in a `let` used after it, it is N0243. A path through a
  reference is not copied: it is borrowed as a place. An explicit `borrow e` of a value is the same shared borrow of a
  temporary (above; ADR 0227 §2.1); `borrow mut e` or `mut e` of a value is still N0247.

### 13.3 Using references
- **Auto-deref.** Where a value of type `T` is needed (an operand, a by-value argument, an
  initialiser of type `T`, a return of type `T`, `Console.write`), a `borrow T` or
  `borrow mut T` operand is read through: `*r`. Field access `r.f` and method calls
  `r.m()` also look through references, every one of them: a binding a pattern makes through a borrowed optional
  (`borrow borrow T`) calls `T`'s methods as a `borrow T` does, mutably only if each reference is `borrow mut`
  (ADR 0260 §2.1).
- **Writes through references.** `r = v`, `r op= v` and `r.f = v` write to the referent. This
  requires `borrow mut` (N0211: "cannot assign through a shared reference"). A reference local
  itself can never be re-pointed.
  - `this` is such a reference in a `borrow mut this` method (ADR 0107): `this = v` replaces the receiver, dropping
    the value it held, which is how an enum's method changes its variant (§15.1). In a `borrow this` or a by-value
    method it is N0211, and like any assignment through a reference it waits for the loans of the receiver's parts
    (a `match` binding of a payload still in use is N0240). In a `drop` block (§14) it is N0211 too: the receiver
    is the value being destroyed, and replacing it would destroy it again.
- **Reborrow of `borrow mut`.** Using a `borrow mut T` value as a call argument, an initialiser
  or a return value creates a new mutable loan of `*r`. The original reference is unusable while
  the new one is live, and usable again afterwards (B4).
  This holds for a field of type `borrow mut T` or `SliceMut<T>` (`s.left`) as for a variable: it is
  reborrowed, not moved out of its struct, and inside a closure it is a mutable use of the struct.
  Its referent must be mutable from where it is used (§13.2): a field reached through a shared
  reference cannot be reborrowed mutably (N0248).
- References support no operators of their own: `==` compares the referents (via auto-deref).
- **`*r`** (ADR 0075 §2.14) reads the referent explicitly: `let id = *m.keyAt(0);` declares a `u64`. The referent must be
  a Copy type (N0251 otherwise: borrow it, or `replace` it); `*` on anything but a reference is N0205, and a raw
  pointer is read with `p.read()` (§27). `*r = v` and `*r op= v` are `r = v` and `r op= v`.

### 13.4 Borrow rules (summary of `lifetimes.md`)
While a loan is live (the reference, or something derived from it, is used later), the borrowed
place may not be:
- written, mutably borrowed, or go out of scope, if the loan is shared;
- accessed at all, if the loan is `borrow mut`.

Diagnostics: N0240 (write), N0241 (conflicting borrow), N0242 (read while mutably borrowed),
N0243 (out of scope or temporary dropped while borrowed).

### 13.5 Returning references
- A function returning `borrow T` / `borrow mut T` with exactly one reference parameter (counting
  a reference receiver) returns something derived from that parameter.
- A method with several, whose receiver is one of them, returns something derived from the receiver (ADR 0160 §2):
  `fn slot(borrow mut this, key: StringView) -> borrow mut u32`. So does a method's result of any scoped type with
  no source written (§25.6). A `borrow mut` result from a shared receiver is N0245.
- Otherwise the return type names the sources: `fn longer(a: borrow T, b: borrow T) ->
  borrow(a, b) T`. Missing, unknown or non-reference sources are N0245, and so is a
  `borrow mut` result naming a shared parameter. After `borrow`, a `(` begins a source list only when it holds
  names separated by commas and a type follows the `)`; otherwise it begins a parenthesised type (M11, §22.1), so
  `borrow (T?)` is a reference to an optional and `borrow(a) (T?)` names a source.
- Before a view type (`StringView`, `Slice<T>`, `SliceMut<T>`), a source list names the view's sources (ADR 0377):
  `fn pick(a: StringView, b: StringView, first: bool) -> borrow(a, b) StringView` returns a `StringView` borrowed
  from `a` or `b`, as `fn pick<region r>(a: StringView<r>, b: StringView<r>, first: bool) -> StringView<r>` does; it
  is not a reference to a view (which `borrow StringView` alone still is, N0246). A `SliceMut<T>` result names
  `borrow mut` or `SliceMut` parameters (N0245). The list is the result's only: a view inside another type
  (`Result<StringView, E>`) takes a region parameter (§25.6). N0245 on a view result names this form, and its fix
  writes the list with every reference parameter.
- The body may only return references derived from the named parameters (N0245). A reference to
  a local or temporary of the function is N0244.
- A value read through a local reference made from a parameter (`for (pair in this.pairs) { return pair.value; }`,
  `for (part in borrow mut this.parts) { return part; }`) is derived from what that parameter's referent holds, as
  the same read through the parameter is (`this.pairs[i].value`): it may be returned with a region of the
  referent (`lifetimes.md` §3, ADR 0114 §2.3).

## 14. Move types, destruction, `using` and `defer` (M2c)

Normative for 2c. It implements `ownership.md` O1–O5 and R3. The NIR analyses are described in
`intermediate-representation.md`.

### 14.1 Copy and move types (OD-7)
- **Copy:** integers, floats, `bool`, raw pointers (§27), function values `fn(…)` (§36.1), `borrow T`, and the
  views `Slice<T>` and `StringView`. A struct is Copy iff it has no `drop` block, is not `@noncopy` (§28.1) and
  every field is Copy, and is not `@linear` (§14.8). An enum is Copy iff every payload is (§15.1), an array iff its element is (§16.1), an
  optional iff its `T` is (§22.1).
- **Move types:** structs with a `drop` block or a move-type field, arrays of move-type elements (`[AtomicU64; 4]`,
  §16.1), and `borrow mut T` (whose uses are reborrows, §13.3, so in practice it is never moved out of a variable).
- **Needs drop:** a struct with a `drop` block, or one with a field that needs drop; an array iff its element does
  (§16.1, ADR 0198). Every type that needs drop is a move type. The converse does not hold.

### 14.2 `drop` blocks
```ceesafe
struct File {
    fd: i32;
    drop { Sys.close(this.fd); }      // `this` is `borrow mut File`
}
```
- At most one `drop` block per struct (N0228). Inside it, `this` has type `borrow mut S`. The block
  cannot be called explicitly. It runs exactly once when a value of `S` is destroyed (O4), and the
  fields that need drop are destroyed **after** it, in declaration order.
- Moving a field out of a value whose type has a `drop` block is N0252: the `drop` block needs the
  whole value. Moving out of `this` inside `drop` is impossible anyway (§14.3).
- **Taking the value apart** (ADR 0123 §2.6) is the one way to end such a value without its `drop` block: a struct
  pattern that names every field (no `..`) with a pattern that cannot fail (a binding, `_`, or such a struct
  pattern), in the file that declares the struct, matched against a value (not a reference). Where it is reached,
  every field moves out, into its binding or a hidden local of the scope, and the block does not run; the fields
  that are not bound are destroyed as their own types say. `let S { a, b: _ } = this;` in a consuming method is
  the usual form (§15.2, §15.5). A pattern that tests a field never takes the value apart.
- Only a struct has a `drop` block. An enum has none (`drop` in an enum's body is N0100): destroying an enum value
  destroys the payloads of the variant it holds, each as its own type says, so an enum is a move type, and needs
  drop, exactly when one of its payload types does. A variant that owns a resource holds a struct with a `drop`
  block: `enum Source { File(FileHandle), Memory(Vector<u8>) }`.
- A `@linear` struct has no `drop` block (N0378), and its value ends only so: taken apart, in its own file (§14.8).

### 14.3 Moves
- **Using a move-type place by value moves it**:
  - an initialiser or right-hand side;
  - a by-value argument or a by-value `this` receiver;
  - a struct-literal field;
  - a `return` value.

  The place is then uninitialised. Reading, borrowing or moving it again before it is reassigned is
  **N0250** ("use of moved value"); this is O2 and O3.
- **`move p`** explicitly moves out of the place `p`, even for a Copy type. Afterwards `p` is
  uninitialised, which ends a value's use early.
- **Partial moves** (O2): moving `p.f` out of a local is allowed if no struct on the path from
  `p` to `f` has a `drop` block. `p` is then partially initialised. `p.f` may be reassigned, after
  which `p` is whole again. Reading `p` as a whole, or borrowing it, needs all of it initialised
  (N0250).
- **A field of an unwrapped temporary** (ADR 0227 §2.2). `e?.f` and `e!.f`, where `e` is no place (a call's result:
  `make()?.name`, `replace(mut best, null)!.seek`) and `f` is not Copy, are `{ let unwrapped = e?; unwrapped.f }`:
  the unwrapped value is held in a hidden local of its own, `f` is moved out of it (a partial move, so a struct with a
  `drop` block on the path is N0252), and the rest of it is destroyed at the end of that block, the end of the
  expression. Of a place, `opt!.f` stays N0251: `opt!` would consume `opt` to read one field of it.
- **A pattern on an unwrapped temporary** (ADR 0285 §3.1). `let P { a, b } = e?;` and `e!` (with or without
  `else`), and `e? is P { a, b }`, where `e` is no place and the pattern moves out of the value: the unwrapped value
  is moved whole into a hidden local, as `let whole = e?;` moves it, and the pattern takes that local apart as it
  takes apart a call's result. What it does not bind, and the whole value where the pattern fails, is destroyed at
  the end of the statement. Of a place it stays N0251, for the reason above.
- **Not allowed:**
  - moving out of a place reached through a reference (N0251), because the referent must stay
    valid; this includes `this` in `borrow`/`borrow mut` methods;
  - moving out of a `using` binding (N0253).
- **Moves and borrows:** moving a place while it is borrowed is a conflict, treated like a write
  (N0240).

### 14.4 Initialisation (replaces §9's first bullet)
The analysis runs on NIR move paths (`intermediate-representation.md`):
- A place must be **definitely initialised** to be read, borrowed or moved. If it may never have
  been assigned, that is N0212. If it may have been moved, that is N0250, with a note of where it was moved,
  which names the part where only a part was moved (ADR 0446).
  - A place that reads through a reference, into an element or into a string's text (`p.name`'s text in
    `Console.writeLine(p.name)`, `bag.items[0]`, `*h.count`) needs the longest field path it starts with (`p.name`,
    `bag.items`, `h.count`), not the whole of `p`: the other fields may have been moved (ADR 0114 §2.1).
- Assigning a field `p.f` requires each other part of `p` to be initialised or moved out (no piecewise construction
  of an uninitialised struct: a part that may never have been assigned is N0212). Re-initialising a moved-out field is
  allowed, and so is writing a field beside one that was moved out (ADR 0422): `let n = v.name; v.look.id = 3;`.
  `p` as a whole can be read again once every part is assigned.
  - If some enclosing struct of `p.f` has a `drop` block, that whole struct must be initialised,
    `f` included: such a struct is never partially moved (N0252), so a missing field means the
    whole value was moved. This also covers a struct whose only field is `f` (found by the
    mutation suite, M2d).
  - If `p.f` is reached through a `Box` whose allocation was moved (`eat(b); b.s = …`), the contents went with
    it: N0250 (ADR 0422 §2.2). A field moved out of a box that stays is the rule above.

### 14.5 Destruction (O4)
- A value that needs drop is destroyed exactly once, at the first of these:
  - the end of its variable's scope: the block end, a `break`/`continue` leaving the block, or a
    `return`;
  - the end of its statement, for a temporary. An `if` or `while` condition is its own statement:
    its temporaries are destroyed once it is evaluated, before the body runs, on every evaluation
    (M15 S2; before M15 they were never destroyed, #1);
  - being **overwritten** by an assignment, in which case the old value is destroyed first.
- **Order:** locals in reverse declaration order; then a struct's `drop` block; then its fields in
  declaration order; an array's elements from index 0 upward, as a vector's (§23.1; ADR 0198 §2.1). By-value
  parameters are destroyed when the function returns, after the locals.
- **Moved values are not destroyed.** A value that has been moved on *some* paths gets a runtime
  **drop flag**. A partially moved struct destroys only the fields it still has.
- **`Process.exit` and panics do not run destructors or deferred statements** (panic = abort,
  OD-5). A panic in an isolated task (§40.10, ADR 0175) ends that task's unit and not the process; it runs no
  destructor either, and what the unit held stays. A task of such a unit that runs past its bound (§40.11, ADR 0186)
  panics so, with the kind `Overran`.

### 14.6 `using`
`using x = e;` declares a local that cannot be moved out of (N0253) and is destroyed at the end
of its block, like any local (R3). It documents that the value's lifetime *is* the scope: a lock
guard, an arena, a file.

*Since M4b:* a `using` binding is **pinned, not immutable**. Its contents may be changed and it may
be borrowed mutably (`arena.reset()`, `frame.enter()`). It cannot be assigned as a whole (N0211)
or moved (N0253). This also lets scoped values that must be mutably borrowed, such as scratch
frames, live in a `using` binding, since they cannot be `var`.

### 14.7 `defer`
`defer s;` schedules the statement `s` to run when the enclosing block exits on any path:
- the block end;
- `break`/`continue` out of it;
- `return` (after the return value is computed).

Deferred statements and local destructions run in reverse order of their position, so a `defer`
runs before the locals declared before it are destroyed, and after the locals declared after it.
`s` may not contain `return`, `break`, `continue` or another `defer` (N0254).

### 14.8 `@linear`: values that must be ended (ADR 0443)
```ceesafe
@linear
struct Change {
    name: String;

    fn apply(this) -> i32 { let Change { name } = this; return truncate<i32>(name.length); }
    fn forget(this) { let Change { name: _ } = this; }
}
```
A value of a `@linear` struct is never dropped: some function has to end it. The attribute takes no arguments.

- **Linear types.** A `@linear` struct; an enum with a payload of a linear type, `T?` and `Result<T, E>` among them;
  a tuple and a `Box<T>` of one. Every linear type is a move type.
- **The rule.** Where §14.5 would destroy a linear value, or a part of a `@linear` struct's value, the program is
  wrong instead: **N0377**. So on every way to these places the value has been moved out:
  - the end of its variable's scope, by whichever way out: the block's end, `return`, `break`, `continue`, `?`;
  - the end of its statement, for a temporary, and for the value of `let _ = …;`;
  - an assignment over it. Through a `borrow mut` the old value counts as there;
  - a pattern that leaves it out, with `_` or with `..`.
- **Moved out** means passed by value, returned, stored in another linear value, or taken apart (§14.2), which only the
  struct's own file can do. So that file decides how its values end. A field is not moved out of one by itself (N0252).
- **What a variant shows.** An optional that is `null`, a `Result` that is `Err` and any variant without a linear payload
  hold nothing to end. The compiler knows it from the value made there (`null`, `Err(e)`) and from the test that led
  there (`match`, `is`, `isOk()` and its like, `?`, `!`, `??`, `let … else`, `for`; also negated with `!`). A test kept
  in a `bool` counts for an `if` that stands right after it, and for none further on.
- **Ways out that are no error.** A panic and `Process.exit` run no destructor (§14.5). `defer t.rollback();` ends the
  value on every way out of its block (§14.7). A `using` local is destroyed at its end, so a linear one is N0377.
- **Declarations** (**N0378**). A `@linear` struct has no `drop` block. A struct with a field of a linear type is
  `@linear` itself: it is written, not inferred, so that a new private field cannot silently change what every user of
  the type must do. `@linear` on an enum is refused: its payloads say it. A static has no linear type: nothing ends it.
- **Generic code** (**N0378**). It may drop a value of its type parameter, and is checked once on that ground, so a
  linear type is no type argument: not of a function, a method of an optional or a `Result` that takes it by value
  (`mapErr`), a struct, an enum, a `Vector`, an array or another container, nor may it be given to `replace` or `swap`.
  `Option.take`, `ok` and the other forms above are the compiler's own. A linear type does not inherit an interface's
  default body that takes `this` by value, and a `Box<T>` of one does not become a `Box<dyn I>`.
- **Closures** (**N0378**). One may borrow a linear value. A `move` closure, an `async move` child among them, does not
  capture one: a closure can be dropped without having run.
- **Tasks.** A linear value may be held across an `await`: a cancelled task is not destroyed where it waits, its wait
  returns `Err(AsyncError.Cancelled)` (§40.7), and the code after it ends the value or is N0377. A function that ends a
  value with a wait of its own waits under `Async.shield`, or a cancelled task's end is refused at once; the compiler
  does not check that. An isolated task that panics loses what it holds (§40.10).
- The rule says that a value is ended, not that it ended well or soon, and `unsafe` code can lose one. At run time a
  linear value costs what the struct costs.

## 15. Enums and `match` (M2d)

```ceesafe
enum Shape {
    Empty,
    Circle(i64),
    Rect(i64, i64),
}

fn area(s: Shape) -> i64 {
    match (s) {
        Shape.Empty => { return 0; }
        Shape.Circle(r) => { return 3 * r * r; }
        Shape.Rect(w, h) => { return w * h; }
    }
}
```

### 15.1 Declarations and values
- `enum E { V1, V2(T1, …), … }` at the top level. Variants are unique (N0228) and have zero or
  more positional payload types: any non-reference, non-`void` type (E3 applies to payloads too).
  An enum must not contain itself by value (N0227).
- **Values.** `E.V` for a variant without payload; `E.V(e1, …)` with exactly the payload arity
  (N0209). Each `ei` is checked against its payload type.
- **Equality** (ADR 0072). For an enum none of whose variants has a payload (a *fieldless* enum), `a == b` and
  `a != b` compare the variants; both operands have that enum type and are only read. An enum with payloads is
  N0207 (compare with `match`), and so are `<`, `>` and the other orderings on any enum.
- **Methods** (ADR 0107). An enum's body holds its variants only (a `fn` there is N0100); its methods and static
  functions are written in `impl E { … }` blocks (§21.1), with the receivers and rules of a struct's (§12): `e.m()`,
  `E.f()`, and `E<A>.f()` for a generic enum. A function may not have the name of a variant (N0228). A
  `borrow mut this` method changes a payload through a `match` binding, or replaces the receiver with `this = v`
  (§13.3).
- **Copy and drop.** An enum is Copy iff every payload type is Copy. It needs drop iff some payload
  needs drop; destroying it destroys the payloads of the active variant. Enums have no `drop`
  block (v0).
- **Layout.**
  - A tag (`u8` for ≤ 256 variants, else `u16`/`u32`), then a union of the variants' payloads, each
    laid out like a struct.
  - Size and alignment follow C's rules for `struct { tag; union { … }; }`. The generated C
    asserts them.
  - CeeSafe does not reorder or niche-optimise (v0).

### 15.2 `match`
```text
MatchStmt = 'match' Scrutinee '{' Arm* '}'
Scrutinee = '(' Expr ')' | Tuple                                   -- values matched together: ADR 0285
Tuple     = '(' Expr (',' Expr)+ ','? ')'                          -- 2 to 6 values (N0100)
Arm       = Pattern Guard? '=>' Block ','?
Guard     = 'if' '(' Expr ')'                                      -- ADR 0085 §2.2
Pattern   = '|'? AltPattern ('|' AltPattern)*                     -- or-patterns: ADR 0085 §2.3
AltPattern = (Identifier '@')? PrimPattern                         -- `name @ P`: ADR 0085 §2.5
PrimPattern = '_' | Literal | 'true' | 'false' | 'null'
          | '(' Pattern ')'
          | '(' Pattern (',' Pattern)+ ','? ')'                    -- a tuple pattern, 2 to 6: ADR 0285
          | 'var'? Identifier                                      -- a constant in scope, else a binding: ADR 0085 §2.6
          | Bound '..=' Bound | Bound '..' Bound                  -- ranges: ADR 0085 §2.4
          | QualifiedName ('(' Payload (',' Payload)* ')')?        -- E.V, E.V(x, _), Ok(E.A(x)) (M11)
          | StringLiteral                                          -- on a StringView or Slice<u8>: ADR 0085 §2.7
          | '[' (SliceItem (',' SliceItem)* ','?)? ']'             -- slices and arrays: ADR 0085 §2.7
          | StructPattern                                          -- structs: ADR 0123
Bound     = Literal | Identifier                                   -- a constant's name: ADR 0118
SliceItem = Pattern | '..' | Identifier '@' '..'                   -- at most one '..' (N0100)
StructPattern = QualifiedName '{' (FieldPattern ',')* (FieldPattern | '..' ','?)? '}'   -- '..': the fields not named
FieldPattern  = Identifier ':' Pattern | 'var'? Identifier         -- `x` is `x: x`, `var x` is `x: var x`
Literal   = IntLiteral | '-' IntLiteral | CharLiteral
Payload   = Binding | Pattern                                      -- a nested pattern: M11 (G1)
Binding   = Identifier | 'var' Identifier | '_'        -- 'var': M3c (§18.4)
```
A payload that is a single identifier is a binding, unless it names a constant (below); `Some(…)`, `Ok(…)`, `Err(…)`
and `E.V…` there are patterns.
- **No float patterns** (ADR 0228 §2.3). A float literal where a pattern is expected (`V.Real(1000.0)`, `-0.5 =>`) is
  parsed, and refused with N0108, which says to bind the value and compare it (`V.Real(r) if r == 1000.0`, or
  `v is V.Real(r) && r == 1000.0`); a `match` on a float is N0207, which says to write an `if` chain. Floats are
  compared by `==` (§35): exactly, with `NaN` equal to nothing and `-0.0 == 0.0`, which a pattern would hide.
- **Struct patterns** (ADR 0123). `P { x, var y, z: 0, .. }` matches a value of the struct `P`, or a reference to
  one, when each field pattern matches its field. `match`, `is` and `let` take a struct scrutinee.
  - `P` names the value's struct as a literal does, without type arguments (`Point`, `Pair`, `geometry.Point`,
    `Self`); another type's name, or a value that is not a CeeSafe struct, is N0205. Field types are the
    instance's.
  - Each field is named at most once (N0231) and must exist (N0230). A field the code could not read as `v.f`
    cannot be named: N0296 for a `private` field from another file, N0312 across packages (§2, §12).
  - Every field is named, or the pattern ends with `..`, which stands for the others (N0229 otherwise).
  - `x` alone is `x: x`: a binding of the field's name, or the constant of that name if one is in scope (below);
    `var x` is `x: var x`. A field of a reference type takes a binding or `_` (another pattern is N0205, as for a
    payload).
  - **Bindings.** Through a reference, a binding refers to its field (`var` is N0246). On a value, a Copy field
    is copied, and a field that is not Copy moves out: after `is` and in `let`, out of the scrutinee where it is,
    which is then partially moved (§14.4: its other fields stay usable, the whole is N0250); in a `match`, out of
    the consumed scrutinee (§18.4). A nested variant pattern that binds a non-Copy payload moves its field to a
    hidden local of the scope and unpacks that.
  - **A struct with a `drop` block** (§14.2). A struct pattern *takes the value apart* when it is on a value, has
    no `..`, is in the file that declares the struct, and cannot fail: every field's pattern is irrefutable
    (below: a binding, `_`, `name @ P` with such a `P`, or a struct pattern of irrefutable field patterns). The
    value is then consumed whatever its fields' types, each field moves into its binding or, for `_` or a nested
    pattern, into a hidden local of the scope (bound from in turn, destroyed at the scope's end), and the `drop`
    block does not run. Any other struct pattern on such a value only reads, the value being destroyed later
    with its block running: one with `..`, one in another file, and one with a field pattern that can fail
    (`Part { id: 8 }`, a range, a constant, a variant, a string or slice pattern, an or-pattern); one that would
    move a field out is N0252. So a `drop` block is never skipped because a field had a certain value: to take
    apart and test, bind every field and test what was bound, afterwards or in an arm's guard.
    - The rule is about the struct pattern alone. Under a pattern that can fail, `Some(Builder { name, parts })`
      or `Outer { kind: 1, part: Part { id } }`, the payload or field is taken apart where the whole pattern
      matches, and nothing moves where it does not. At the top of an `is` or a `let … else` such a pattern always
      matches (N0404); `let P { … } = e;` is its usual place.
    - A nested pattern follows the same rule on its field: `Outer { part: Part { id }, .. }` takes `part` apart,
      out of the `Outer` (N0252 if `Outer` has a `drop` block and is not taken apart itself); `Part { id, .. }` and
      `Part { id: 8 }` only read it.
    - An arm with a guard may take the value apart: the guard runs before anything moves (§18.4), so where it is
      false the value is whole and the next arm is tried. Each alternative of an or-pattern is decided on its own.
      `name @ P { … }` with a pattern that takes the value apart is N0250.
  - **Coverage.** A struct has one constructor, whose arguments are its fields in declared order (`_` for a field
    not named); the usefulness algorithm below is otherwise unchanged. `match (p) { Point { x: 0, y } => …,
    Point { x, y: 0 } => … }` is N0256 (`Point { x: -2147483648, y: -2147483648 }` is not covered); a witness names
    the fields it constrains and writes `..` for the rest.
  - **Irrefutable patterns**: `_`, a binding, `name @ P` with `P` irrefutable, and a struct pattern whose field
    patterns are all irrefutable. A variant pattern never is (§15.4, §15.5 use this).
- This section's `match` is a **statement**; §15.3 has the expression form. Arms are tried in order; the first
  that matches, and whose guard holds, runs its block.
- **Values matched together** (ADR 0285 §3.2). `match (e1, …, en) { … }`, n from 2 to 6, matches the values of
  the expressions together; each arm's pattern is a tuple pattern of n patterns, `(p1, …, pn)`, an or-pattern of
  them, or `_` (N0100 otherwise, also for a tuple pattern of another number). It is a match on a literal of lib/core's
  `Tuple2` to `Tuple6` (fields `item0` to `item5`) taken apart where it is written (§15.5's last rule): the
  expressions are evaluated in order, each into a temporary of its own that keeps its own loans, nothing is built,
  and exhaustiveness is checked over the n columns, a missing case written as a tuple, `(Some(_), false)`.
  `let (p1, …, pn) = (e1, …, en);` binds or tests the same way (§15.5). `let p = (1, 2);` and a tuple written
  anywhere else below is N0100, and a program cannot name `Tuple2` (its own struct of that name is its own).
- **Results of several values** (ADR 0285 §3.3). A tuple type `(A, B)`, two to six types, is written only as a
  function's or a function type's result: bare, as `(A, B)?`, or as the first argument of that result's `Result`
  (N0100 anywhere else, a tuple inside a tuple included). It is lib/core's `Tuple2<A, B>` (Copy, drop and Send as
  its fields make them). A tuple value `(e1, …, en)` is written where it is returned, as a function's body, or as an
  argument (`Ok((a, b))`, `Some((a, b))`); it is that struct's literal, checked against the expected type. A value
  of a tuple type is held (`let t = f();`), returned, passed and given to a type parameter, and taken apart only by
  a tuple pattern: `let (a, b) = f()?;` (§14.3's unwrapped temporary moves its fields), `Some((a, b))`, `Ok((k, v))`.
  It has no fields (N0230) and no `==` (N0207). Messages write its type `(A, B)`.
- **Guards** (ADR 0085 §2.2). `P if (g) => …`: the guard `g` is a `bool` (N0205 otherwise), parenthesised like every
  condition (§9). For one arm: the pattern is tested; if it matches, its bindings are made, then the guard is
  evaluated; if it is `false`, the next arm is tried.
  - The guard sees the arm's bindings. A binding that copies (a Copy payload) or refers (a reference scrutinee) holds
    its value in the guard. A binding that will move (a non-Copy payload of a consuming match, §18.4) is read in place:
    the move happens only once the guard is `true`, so an arm whose guard fails has moved nothing.
  - From the start of the pattern test to the end of the guard, the scrutinee carries a shared loan. The guard may
    read the scrutinee and the bindings, call functions, and read and write other places. It may not move, assign or
    `mut`-lend the scrutinee, a place inside it or a binding, and it may not `await` (the loan would cross a
    suspension): N0355. This holds anywhere in the guard: in its blocks, loops (over ranges or iterators) and `defer`
    blocks, and in a closure it makes, which `mut`-lends what it captures mutably (§36.2).
  - A guarded arm never counts toward exhaustiveness: its pattern is not added to the usefulness matrix below. It is
    still checked for reachability: if earlier unguarded arms match every value it does, it is N0257. When the values
    a match misses are matched only by guarded arms, N0256 says so ("arms with a guard do not count").
- **Scrutinee types:**
  - an enum: variant patterns;
  - an integer: literal and range patterns of that type;
  - `bool`: `true`/`false`;
  - or a reference to one of these;
  - a `StringView`: string literal patterns; a `Slice<T>` (or `SliceMut<T>`), an array `[T; N]` or a reference to
    one: slice patterns, and on a `Slice<u8>` string literal patterns too (ADR 0085 §2.7).
- **Exhaustiveness** (N0256): enum matches must cover every variant or end with `_`. Integer
  matches must cover every value of the type with their literals and ranges, or end with `_` (ADR 0085 §2.4).
  `bool` matches need both values or `_`. An arm that can never match (a repeated variant or literal, a value an
  earlier range holds, or anything after `_`) is N0257.
- **Ranges** (ADR 0085 §2.4). `lo..=hi` matches `lo` to `hi`, both included; `lo..hi` excludes `hi`, as range
  expressions do. Both bounds are integer or character literals, typed by the scrutinee (or payload) as §4 types a
  literal, so `'a'..='z'` matches bytes of a `u8`. A range that matches no value (`'z'..='a'`, `5..5`) is N0357.
  Ranges are for integers only: `bool`, floats and other types take none (N0205; a `bool` bound is N0108).
  A bound may also be the bare name of a constant (ADR 0118): `LOW..=HIGH`, `0..LOW`. The constant's type must be
  the scrutinee's (N0205), its value is the bound, and the range then follows the rules above (N0357, N0256, N0257
  by its values). A name that is not a constant in scope (a local, a parameter, a const parameter, a misspelling)
  is N0358: a value that is not constant is tested in a guard.
- **String literal patterns** (ADR 0085 §2.7). On a `StringView`, `"get"` matches equal bytes, as `==` does (§22.2).
  On a `Slice<u8>`, the same literal matches its UTF-8 bytes: the literal is typed by the value, as `'k'` is, so a
  byte string is written `"cjs"`. On a `ByteStringView` it matches the view's bytes as on a `Slice<u8>`, wherever
  the view is: the scrutinee itself (§22.5), or a payload or a field inside another pattern (`Some("abc")` on a
  `ByteStringView?`, `Token.Name("from")`, `Word { text: "hi", .. }`; ADR 0253 §2.7), where `name @ "abc"` binds
  the view. A string pattern on any other type is N0205. String patterns never cover their
  type (a match on a `StringView` needs `_` or a binding); a repeated one is N0257.
- **Slice patterns** (ADR 0085 §2.7). `[]`, `[a, b]`, `[first, ..]`, `[.., last]`, `[x, rest @ ..]`,
  `['"', inner @ .., '"']` match a `Slice<T>`, an array or a reference to one, and a payload that is a slice or a
  `StringView` (`Some([a, ..])`, `Some("yes")`; also an or-pattern of these, `Some("x" | "y")`, or `name @` one,
  `Some(s @ "zz")`, which binds the view itself). Each item is a pattern on one element; `..` matches any number of
  elements, at most once per pattern (N0100). Without `..`, the pattern matches exactly as many elements as it has
  items; with it, at least that many. `rest @ ..` binds the elements `..` matched as a `Slice<T>` of the same region.
  - **Bindings.** A slice is a view, so a slice pattern never moves: an element binding of a Copy type is a copy, and
    of any other type a `borrow T` (which cannot be `var`). On an array held by value, the elements bind only by copy.
  - **Arrays.** An array's length is part of its type: a pattern of more items than it has, or without `..` of a
    different count, is N0205. A `[T; N]` whose N is a const parameter is matched as a slice in generic code, and in
    an instance an arm of a count N cannot have is never taken, not an error (§20.5).
- **Bindings.** A variant pattern binds each named payload to a new immutable local in the arm:
  - **Scrutinee of type `E` (a value):** the binding is a *copy* of the payload. Since M3c a
    non-Copy payload is moved out, and the match consumes its scrutinee (§18.4).
  - **Scrutinee of type `borrow E` / `borrow mut E`:** the binding is a `borrow T` /
    `borrow mut T` to the payload, and the borrow checker treats it like any reborrow of the
    scrutinee.
  - `_` binds nothing.
- The scrutinee is evaluated once. When it is a place it is not moved (only Copy payloads are
  read). A temporary scrutinee lives until the end of the `match` statement.
- **Nested patterns** (M11, G1). In a payload's position, a pattern instead of a binding matches the payload itself:
  a variant pattern on an enum payload (`Ok(E.A(x))`, `Some(Some(_))`), a literal on an integer or `bool` payload
  (`Some(3)`), or `null` on an optional payload (`Ok(null)`). Each is checked against the payload's type exactly as
  a whole `match` is checked against the scrutinee's, at any depth.
  - **Order.** Arms are tried in order. Within an arm, the outer variant is tested first, then each nested pattern,
    left to right and depth first. Testing only reads tags and values: an arm that does not match moves nothing.
  - **Bindings** inside nested patterns follow the rules above. On a value scrutinee they copy, or move (§18.4).
    On a reference scrutinee they are references to the nested payload.
  - **Or-patterns** (ADR 0085 §2.3). `A | B` matches when either alternative matches; alternatives are tested left
    to right. A leading `|` is allowed. An or-pattern may stand anywhere a pattern may, `Some('a' | 'b')` included.
    Every alternative binds the same names, each with the same type and the same `var`-ness (N0356 otherwise); the
    arm's body sees one binding per name, made by whichever alternative matched. For usefulness each alternative is a
    row of its own; an alternative that earlier arms or earlier alternatives already match is N0257, at that
    alternative. With a guard, each alternative that matches, left to right, binds and runs the guard; the first
    `true` wins.
  - **Constants and bare names** (ADR 0085 §2.6). A bare identifier (no `.`, no parentheses), at the top of an arm
    or at any depth, is a *constant pattern* when it names a `const` in scope that no local hides: it matches that
    value and counts as that literal for coverage. The constant must be an integer or `bool` (N0358 otherwise) of
    the value's type (N0205). Otherwise it is a *binding* of the value at that position, at the top level too:
    `n => …` binds the scrutinee (a copy, a move that consumes it, or a reference, as a payload binding is), and
    `var n` a mutable one. `Some` on an optional, and `Ok` or `Err` on a `Result`, written alone at the top, still
    name their variant with its payload unlisted. A qualified name without parentheses (`Type.NAME`) is a variant
    pattern when it names a variant, and a constant pattern when it names an associated constant (ADR 0074 §2.7) or
    a constant an `impl` of an interface gives the type, its own or the interface's default (ADR 0086 §2.4):
    `A.CODE =>`. `Self` may start the name (`Self.Idle`, `Self.Busy(n)`, `Self.TAB`) where it names a struct or enum
    (ADR 0086 §2.2). Read through a type parameter (`T.NAME`, or `Self.NAME` in an interface's default method) it is
    known only per instance, and is N0358: test it in a guard. So is a bare name that names a const parameter in
    scope (§20.5, ADR 0083 §2.3), which is not a binding either. A misspelt constant becomes a binding that matches
    everything, so the arms after it are N0257.
  - **`name @ P`** (ADR 0085 §2.5) binds the value that `P` matched, as a payload binding would (a copy, a move or
    a reference, by the rules above), and tests `P`; it does not change coverage. `@` binds tighter than `|`:
    `d @ ('0' | '1')` needs the parentheses. A value moves at most once: when `name` binds by move (a non-Copy value
    of a consuming match, §18.4), no binding under `P` may also move, so `e @ Err(inner)` with a non-Copy payload is
    N0250 with its own message ("moves the value that `inner` also moves"); bindings under it that copy are made
    first, from the value, and on a reference scrutinee every binding is a reference.
  - **A payload that is itself a reference** (`borrow E`) takes a binding, `_`, or a nested pattern that **matches
    what it refers to** (ADR 0212): a variant, struct, literal or range pattern, or alternatives of them, as a
    `match` on that reference would. `Some(Node.Items(v))` on a `borrow Node?` binds `v` as a `borrow Vector<u32>`.
    Every name under it is a reference into the referent, mutable only where the payload is a `borrow mut` and the
    match is not itself through a shared reference; nothing moves, and coverage is decided over the referent's
    constructors. A constant's name there is compared with the referent, as a literal is (`Some(LIMIT)` on a
    `borrow u32?`). A field of a struct pattern (ADR 0123) likewise. `name @ P` there is still N0205, "this payload
    is a reference ('borrow E'): bind it ('Some(n)') and match on 'n' separately": the name would be the reference
    and `P` its referent. The names a refused pattern binds are declared in the arm with the error type, so their
    uses report nothing more (ADR 0195 §2.2). A slice or `StringView` payload takes string and slice patterns, which
    test its elements (ADR 0085 §2.7).
  - **Exhaustiveness and unreachable arms** are decided over the whole patterns. A match is exhaustive when every
    value of the scrutinee's type matches some arm: N0256, whose message names one value that matches none, such
    as `Ok(E.B)`. An arm is unreachable when every value it matches is matched by an earlier arm: N0257. The decision
    is the usefulness algorithm of pattern-matching compilers (Maranget, *Warnings for pattern matching*, 2007), with
    each enum's variants, `true`/`false`, `null`/`Some` and `Ok`/`Err` as the constructors. For an integer position the
    constructors are intervals of its values (ADR 0085 §2.4, amending M11's rule that integer literals never cover
    their type): a literal is a one-value interval, a range its own, and the type is split into the intervals the
    arms' bounds define, so literals and ranges that together hold every value cover the type (`0x00..=0x7F` and
    `0x80..=0xFF` cover a `u8`). N0256's witness is then a value no arm holds: the lowest, written as a character
    literal for a printable byte of a `u8` (`'{'`) and in decimal otherwise (`128`); a position no arm constrains is
    `_`. Strings are constructors of which there are infinitely many, so they never cover a `StringView` (ADR 0085
    §2.7). The constructors of a slice are its lengths: `[p1, …, pk]` covers length k, and a pattern with `..` and k
    items every length from k on. The check splits the lengths into 0, 1, …, L - 1 and "L or more", L being past the
    longest pattern without `..` and at least the longest prefix plus the longest suffix of those with it (Rust's
    algorithm); an array has the one length N. A string on a `Slice<u8>` is the slice of its bytes. N0256's witness
    names a length and its elements: `[]`, `[_, _, ..]`.

### 15.3 `if` and `match` expressions (M11, G5)
```ceesafe
let sign = if (x < 0) -1 else if (x == 0) 0 else 1;
let name = match (shape) {
    Shape.Circle(_) => "circle",
    Shape.Square(side) => if (side > 10) "big square" else "square",
    Shape.None => { return; },
};
```
```text
IfExpr    = 'if' '(' Expr ')' Branch 'else' (IfExpr | Branch)
MatchExpr = 'match' '(' Expr ')' '{' (ValueArm (',' ValueArm)* ','?)? '}'
ValueArm  = Pattern Guard? '=>' Branch      (* Guard: §15.2, ADR 0085 §2.2 *)
Branch    = Expr | Block | ValueBlock
ValueBlock = '{' Statement* Expr '}'        (* the last Expr without ';', ADR 0073 §2.3 *)
```
- **Where.** In expression position (an initialiser, an operand, an argument, a `return` value, …). An `if` or
  `match` that begins a statement is the statement form (§9, §15.2), as before. An `if` expression needs its
  `else` (N0100 otherwise).
- **Branches.** A branch is an expression, the value of the whole when that branch is taken, or a block that
  cannot complete (§9): one that ends in `return`, `break`, `continue` or a call of type *never*, such as
  `{ return; }`, `{ Process.exit(1); }` or `{ die("bad number"); }` with `fn die(m: StringView) -> never` (§1). A
  block that can complete has no value: N0235.
- **Value blocks** (ADR 0073 §2.3). A block branch may end with an expression written without `;`: the branch's
  value, typed as an expression branch is. An `if` (with its `else`) or `match` that ends a value block, directly
  before its `}`, is read as an expression. Only branches of `if` and `match` expressions have value blocks: in a
  function body, a statement-form `if` or `match` or a plain block, a final expression without `;` is N0100. The value
  is moved out before the block's locals and temporaries are destroyed; a reference to one of them as the value is
  N0243.
- **Extent.** An expression branch extends as far right as an expression can: `if (c) 1 else 2 + 3` is
  `if (c) 1 else (2 + 3)`. Write parentheses to use an `if` expression inside a larger one: `(if (c) 1 else 2) + 3`.
  Value arms are separated by commas; a block arm needs none.
- **Type.**
  - With an expected type (§5), every expression branch is checked against it, and the whole has that type.
  - Without one, the first expression branch that is neither flexible (§5), `null` nor `[]` is checked first, and
    its type is the type of the whole; the other branches are checked against it. A `[]` branch (§16.2, ADR 0466)
    has no type of its own: it is the empty slice when that type is a `Slice<T>` or a `SliceMut<T>`, and N0259
    when it is another type or no branch gives one. If every branch is flexible, the
    type is its literals' default: `f64` if any is a float literal (§35.2), else `i32`. A branch of type *never* (and every block branch) fits any type. If no branch is an
    expression, the whole has type *never*.
- **Evaluation.** The condition (or scrutinee) is evaluated once, then exactly one branch. `match` expressions
  follow §15.2 in everything else: the patterns, exhaustiveness (N0256) and unreachable arms (N0257), bindings by
  copy, move or reference, and consuming a value scrutinee (§18.4).
- **Ownership.** A branch's value is moved (or copied) into the result. A move in one branch leaves the place
  maybe-moved after the whole, as after an `if` statement (§14.4). A reference produced by a branch carries that
  branch's loans, so the result carries the loans of every branch that can produce it (`lifetimes.md`).
- **Temporaries** made while evaluating a branch's value, an expression branch's or a block branch's final
  expression's, live until the end of the statement that holds the `if` or `match` expression, as that statement's
  own do (`lifetimes.md` §6; ADR 0355): `total(if (c) make(2)[..] else make(3)[..])` is valid. Only the branch that
  ran made any, and only those are destroyed then, in the reverse of the order they were made. A block branch's
  locals end with the block, so a reference to one cannot be the branch's value (N0243). A branch written
  without braces (`if (c) a else b`, a `match` arm `P => a`) is no block: a closure literal there, and a function's
  name lent there as a `borrow fn`, is written in the block around the `if` or `match` and lives to its end (§36.2), so
  `run(if (c) one else two)` and `let f: borrow fn(i32) -> i32 = if (c) (v) => v + k else two;` are valid. One
  written in a block branch ends with that block, and cannot be the branch's value (N0243).

### 15.4 `e is P`: patterns as conditions (ADR 0085 §2.8)
```text
IsTest = Operand 'is' Pattern          -- at the precedence of '==', non-associative; 'is' is contextual (grammar.md §1.3)
```
One `bool` operator stands for what other languages write as `matches!`, `if let`, `while let` and let chains:
```ceesafe
let isDigit = c is '0'..='9';
if (cache.find(key) is Some(entry) && entry.fresh) { use(entry); }
while (parts.next() is Some(part)) { handle(part); }
```
- **Meaning.** `e is P` is the test of `match (e) { P => true, _ => false }` (§15.2): `e` is evaluated once, any
  pattern of §15.2 may follow, and testing only reads. After `is` the pattern grammar reads as far as it can, so `|`
  there is an or-pattern. The scrutinee's type is one a `match` takes (N0207 otherwise).
- **Bindings** are in scope only where the test is known true: in the later operands of the same top-level `&&`
  chain, and in the then-branch of the `if` (statement or expression) or the body of the `while` whose condition is
  that chain. A pattern with bindings anywhere else (under `||` or `!`, as a whole `let` initialiser or an argument,
  as the last operand of a chain outside a condition) is N0359. Parentheses around an operand of the chain do not
  change this. Bindings copy, move or refer as a `match`'s do (§15.2).
- **Moves happen only on success.** `is` moves nothing when the test fails. When it succeeds and its pattern binds a
  non-Copy payload of a value scrutinee, the scrutinee is consumed at that point, as a consuming `match` consumes it
  (§18.4: unbound payloads go to hidden locals). The move checker sees a place scrutinee moved on the true path only:
  `if (e is Some(v)) { A } else { B }` leaves `e` whole in `B`. A later `&&` operand that is false does not undo the
  move.
- **Drop points.** The bindings (and hidden locals) live to the end of the then-branch, or of the `while` body for
  that pass; `break` and `continue` end them. When a later operand of the chain is `false`, those made so far are
  destroyed at once, in reverse order, before the `else` branch runs or the loop exits: in `x is Some(v) && g`, a
  false `g` destroys `v` there.
- **Temporaries.** The condition's temporaries end with the condition, before the then-branch, the `else` branch or
  the loop body runs (§14.5), unless a binding borrows from them: a test of a reference or view that is not a place
  (`c.read().data().view() is [first, ..]`), or `rest @ ..` on an array that is not a place (a field of a
  temporary, `make().arr`, is the temporary's, not a place). Then they live to the
  end of the then-branch or of this pass of the body, and still never into the `else` branch or the next test (Rust
  2024's `if let` scope, applied to `while` too). So a `RefCell` guard (§41.3) used to copy a value out is gone before
  the body, and a `.write()` in the body or in `else` does not panic. A `while` evaluates the scrutinee again on each
  pass.
- Outside a condition, a chain's bindings are in scope in its later operands only: `let big = x is Some(v) && v > 3;`.
  They end at the end of that statement, with its temporaries: in `let ok = c.tryRead() is Some(g) && g.data() == 5;`
  the guard `g` is released before the next statement, so a `tryWrite()` there succeeds.
- **A pattern that tests nothing**, an irrefutable one (§15.2: `_`, a binding, through `name @` too, or a struct
  pattern of such field patterns, ADR 0123 §2.4), makes the test always true: warning N0404 (`if (n is _)`,
  `if (n is m)`, `if (p is Point { x, y })`: write `let Point { x, y } = p;`, §15.5). A slice pattern that covers
  its type (`arr is [first, rest @ ..]` on an array) is not warned about (ADR 0117 §2.3).

### 15.5 `let P = e else { … };`: bind or leave (ADR 0117)
```text
LetElse = 'let' Pattern '=' Expr 'else' Block ';'
```
```ceesafe
fn area(s: Shape) -> u32 {
    let Shape.Rect(w, h) = s else {
        return 0;
    };
    return w * h;
}
```
- **Meaning.** `e` is evaluated once and tested against `P`, as `e is P` tests it (§15.4). Where it matches, the
  pattern's names are bound, in scope from the end of the statement to the end of the enclosing block, as a `let`'s
  name is. Where it does not, the block runs.
- **The block leaves.** Its end must not be reachable (N0213): every path through it ends in `return`, `break`,
  `continue` or a call that does not return (§15.3's rule for a function that returns a value). It does not see the
  pattern's names (N0200).
- **Moves happen only on a match**, as for `is`: a pattern that binds a non-Copy payload of a value consumes the
  value (§18.4), and in the block the value is whole.
- **Temporaries** of `e` end with the statement where the pattern matches, as a `let`'s do (§14.5), and before the
  block runs where it does not. A binding that refers into one (`let [first, rest @ ..] = make() else { … };`) is
  N0243: bind the value to a local first. (§15.4 keeps such temporaries for a then-branch; this statement has none.)
- **Drop points.** The bindings, and the hidden locals of a consuming test, are locals of the enclosing block:
  destroyed at its end, in reverse order of declaration.
- A pattern that tests nothing (`let x = e else { … };`) is warning N0404, as for `is`. `var` before the pattern
  and a type annotation are N0100: `var x` inside the pattern makes a binding mutable.
- **`let P { … } = e;`** (ADR 0123 §2.4): a struct pattern may stand without `else`. It must be irrefutable (§15.2;
  N0256 otherwise: add `else`, or test with `is`). Everything else is as above with a block that is never
  reached: the names' scope, the moves (a field that is not Copy moves out of `e`; a struct with a `drop` block
  is taken apart, §14.2), the temporaries and the drop points.
  ```ceesafe
  let Point { x, y } = p;
  let Line { from: Point { x: x0, .. }, to: _ } = line;
  ```
- **A literal taken apart where it is written** (ADR 0285 §3.1). Where the value of a `let` pattern, an `is` test
  or a `match` is written as a struct literal that gives every field a value, and each pattern (every alternative,
  every arm) is a struct pattern of a struct without a `drop` block, or `_`, with one struct pattern at least, the
  literal is not built. Each field's value is evaluated, in the literal's order, into a temporary of its own, and
  the patterns test and bind those temporaries: the order of evaluation, the moves and the drop points are the built
  literal's, and each part keeps its own loans (§25.5; lifetimes.md §8), as two `let`s would.
  ```ceesafe
  let Both { first: x, second: y } = Both { first: a.view(), second: b.view() };
  let n = x.length;
  a.clear();                    // accepted: y views `b` only
  ```

## 16. Arrays, slices and `for` (M2d)

### 16.1 Types
- `[T; N]` is a fixed array of `N` elements. `N` is an integer literal (no suffix or `usize`), a `usize` constant
  (`LENGTH`, or an associated one, `Oid.LENGTH`; §10), a constant expression of type `usize` (§10: operators and `as`
  over literals and constants, `[u32; CHARS * 8]`, `[u8; (CHARS + 1) / 2]`; ADR 0143), or a `usize` const parameter
  in scope (§20.5; ADR 0083 §2.7), with 1 ≤ N ≤ 2^48 − 1 (N0259), and the array is at most 2^31 − 1 bytes. A constant
  expression is checked against `usize` and evaluated as a constant's value is: an overflow, a negative result or a
  division by zero is N0217, an operand of another type N0205, and `[u8; 256 * 8]` is the type `[u8; 2048]`. An
  expression over a const parameter (`[u8; N + 1]`) or a local (`[u8; n * 2]`) is N0353, and any other form N0259.
  It is laid out as `N` consecutive `T`s: size `N × size(T)`, the alignment of `T`. The same holds for the `N` of a
  repeat `[v; N]` (§16.2).
  - **Arrays own their elements** (ADR 0198 §2.1). An array is Copy iff its element is (§14.1), needs drop iff its
    element does, and moves as a whole: as a local, field, parameter, result, payload or capture, it is one value,
    left moved-from as a whole (N0250 after), under one drop flag when it is moved on some paths only. Its `N`
    elements are always all initialised: `a[i]` may be borrowed (`a[i].load()`, `borrow mut a[i]`), assigned when
    `a` is mutable, and read by value only when `T` is Copy. Moving one element out (`let x = a[i];`, `move a[i]`
    for a non-Copy `T`) is N0251; `replace(mut a[i], v)` and `a[..].swap(i, j)` (§16.5) take one out without
    leaving a hole, so no array needs per-element drop flags. Array patterns bind only Copy elements by value
    (ADR 0085 §2.7).
  - `T` may need drop (ADR 0198 §2.4, phase 2): `[String; 2]`, `[Vector<u8>; 4]`, an array of structs with a
    `drop` block. The array then needs drop, and destroying it destroys its elements from index 0 upward (§14.5);
    `a[i] = v` evaluates `v`, destroys the old element, then writes. With a type parameter, `[T; N]` takes any `T`;
    each instance decides its own copy-ness and drop glue. A repeat `[e; N]` still needs a Copy `e` or a static
    initialiser (N0259); `arrayFrom(f)` builds any other. Slices may have move-type elements since M6b (§21.3).
  - Otherwise arrays may appear anywhere a value may: locals, parameters, results, struct fields,
    enum payloads and other arrays. Constants of array type are not supported yet (N0216).
- `Slice<T>` / `SliceMut<T>` are **borrowed views** `(pointer, length)` of a run of `T`s in an array
  or another slice. They follow every rule for references (§13), with the same scoping:
  - only in parameters, `let` locals with an initialiser, and return types with a source list;
  - never in fields, payloads, array elements or constants (N0246), and a `SliceMut<T>` never in a `var` local; a
    `Slice<T>` may be one, which assignment re-binds (§19.1, ADR 0138 §4);
  - `Slice<T>` is Copy, and each use of a `SliceMut<T>` reborrows it; `SliceMut<T>` coerces to
    `Slice<T>`;
  - a slice holds a loan of the whole array (or slice) it was taken from (`lifetimes.md`);
  - a function returning a slice has no `borrow(...)` source list: it must have exactly one
    reference (or slice) parameter, which the result is derived from (§13.5's default rule);
  - the element type is never a reference; it may be any other element type (§21.3).
- Internally, `Slice<T>` is `borrow [T]` and `SliceMut<T>` is `borrow mut [T]`, with `[T]` an
  unsized array type that only exists behind a slice. That is why every reference rule applies.

### 16.2 Values
- `[e1, …, en]`: all elements have the same type (the expected element type, or that of the first element written
  neither `[]` nor `null`; ADR 0469), n ≥ 1. The expected element type is that of an expected array type `[T; N]`,
  or (ADR 0226 §2.1) of an expected slice type `Slice<T>`: a literal sliced where a slice is expected (`[1, 2][..]`
  returned as a `Slice<u64>`) or passed for a `Slice<T>` parameter (`sum([1, 2][..])`); and a literal indexed where a
  number type `T` is expected has `T` elements (`let g: u64 = [7, 8][i];`). An array passed for a slice parameter
  without `[..]` is N0205, whose sure fix writes `[..]`. A literal with no expected type takes the first element's:
  `let a = [1, 2];` is `[i32; 2]`, as `let x = 1;` is an `i32` (§4), however `a` is used later; an N0205 on one of its
  elements says to give the type where it is declared (`let a: [u64; 2] = [1, 2];`) or a suffix to the first element
  (`[1u64, 2]`). An element written `[]` or `null`, in parentheses or not, has no type of its own and does not give
  it (ADR 0469): the first element that is neither does, and every other element is checked against its type, those
  before it too. So `[[], all]` is an array of `Slice<i32>` for an `all: Slice<i32>`, as `[all, []]` is, and
  `[null, x]` is a `[i32?; 2]` for an `x: i32?`. Where no element gives a type (`[[], []]`, `[null, null]`,
  `[[], null]`), the `[]` is N0259 and the `null` N0260, as each is alone. A number literal has its default type and
  gives it: `[1, big]` for a `big: i64` is N0205.
- `[v; N]`: N copies of `v`. For a Copy `v`, `v` is evaluated once and copied. For a non-Copy `v` (ADR 0198
  §2.2), `v` must be a static initialiser (§39.4: a `@constant` call such as `AtomicU64.constant(0)`, or a struct
  literal of them), which has no effects and no drop, so its value is laid down `N` times and once or `N`
  evaluations cannot be told apart; any other non-Copy `v` is N0259.
- `arrayFrom(f)` (ADR 0198 §2.2), a built-in function (§2, beside `replace` and `swap`; a package's own `arrayFrom`
  shadows it): `arrayFrom<T, N>(f: borrow mut fn(usize) -> T) -> [T; N]` calls `f(0)` to `f(N − 1)` in order and
  moves each result into its element. `T` and `N` come from the explicit list (`arrayFrom<AtomicU64, 4>(f)`) or the
  expected type (`let words: [AtomicU64; 4] = arrayFrom((i) => AtomicU64.create(key.word(i)));`); with neither it
  is N0265. A panic in `f` aborts (OD-5), so no half-built array is ever observed or destroyed. Effects: `f`'s.
- `[]` (ADR 0075 §2.9) is the empty slice, where a `Slice<T>` or `SliceMut<T>` is expected (an initialiser, an
  argument, a return, or a branch of an `if` or `match` expression whose other branches have that type, §15.3 and
  ADR 0466): no array is behind it, and its address is `T`'s alignment, never null and never read. Elsewhere it
  is N0259. There is no zero-length array type: C has no zero-sized object, so `[T; 0]` would be laid
  out differently in C and in CeeSafe (N0259).
- **An array's methods are its slice's** (ADR 0075 §2.10): `a.m(…)`, for a method an array does not have, is
  `a[..].m(…)`, mutably for the methods that write or move elements (`writeLE`, `copyFrom`, `fill`, `swap`, `sortBy`,
  `splitAtMut`, …), which need a mutable place as `borrow mut a[..]` does.
- `a.length` is a `usize`: the constant `N` for arrays, the stored length for slices. For an
  array, `a` must be a place (a variable, field or element), because the constant would skip
  evaluating it (N0216), unless there is nothing to evaluate: a `const` array (§10) or a literal of constants
  (ADR 0072).
- **Equality** (ADR 0072). `a == b` and `a != b` compare two arrays of the same type `[T; N]`, or two slices of the
  same `T` (a `SliceMut<T>`, and a vector's elements, lent as `Slice<T>`): equal lengths and equal elements in order.
  `T` is compared by its bytes when it is an integer type, `bool`, a fieldless enum (§15.1), or an array of such an
  element type at any depth (`[[i32; 2]; 2]`), which has no padding (ADR 0456 §2.1). Another `T` compares through
  lib/core's `DerivedEqual<T>` when it has one (§28.7): a type `@derive(Equal)` gave it, a fieldless enum (which has
  one without a derive), and lib/core's for `String` and for arrays, vectors and optionals of such a `T`, at any depth
  (`Vector<Vector<u8>>`, `[String; 2]`, `[u8?; 4]`; ADR 0456 §2.2). Other element types, floats included
  (`NaN != NaN`), `StringView` and slices, are N0207, and so are arrays of different lengths.
  `Slice<u8> == StringView` is N0205: compare `s == t.bytes()`.
  The operands are only read. The comparison is not constant-time.

### 16.3 Indexing and slicing
- `a[i]`:
  - `a` is an array or slice place, or a reference to an array;
  - `i` is a `usize` (a flexible literal becomes `usize`);
  - `i ≥ a.length` **panics** ("index out of bounds", reported at the index expression);
  - `a[i]` is a place: it can be read (a copy, of a Copy element; N0251 otherwise), assigned (if mutable: an array
    rooted at a `var` or reached through `borrow mut`, or a `SliceMut`), and borrowed.
- `a[lo..hi]`, `a[lo..]`, `a[..hi]`, `a[..]` give a `Slice<T>` of elements `lo` up to but not
  including `hi` (default `0` and `a.length`). `lo ≤ hi ≤ a.length` is checked; otherwise the
  program **panics**.
- `borrow mut a[lo..hi]` gives a `SliceMut<T>` and needs `a` to be mutable. As a call argument
  for a `SliceMut<T>` parameter, `mut a[lo..hi]` means the same.
- Slicing a value that is not a place (ADR 0073 §2.1): an array value, or a view or slice value, is held in a
  temporary until the end of the statement and sliced there (`digest()[0..4]`, `s.view()[1..3]`); a slice of an array
  temporary cannot be kept after the statement (N0243), a slice of a view keeps the view's loans. A place reached
  through a reference is sliced as a place. `.length` of an array value is its constant length, the value still
  evaluated. Anything else that is not a place is N0247.
- Evaluation order: the array place (with its own indexes), then `lo`, then `hi`. In an assignment
  `a[i] = v`, the target's indexes are evaluated and checked before `v`.
- The borrow checker treats all elements of an array as **overlapping** (no index reasoning in v0).
  Borrowing `a[0]` and then writing `a[1]` while the borrow is live is rejected.

### 16.4 `for`
The header is parenthesised, like `while` and `match`, so a name before the body is never read as a
struct literal.
- `for (i in lo..hi) { … }`: `i` takes each value from `lo` up to but not including `hi`. Both bounds
  are evaluated once, have the same integer type (flexible literals adapt), and `i` is immutable
  in the body.
  - **Index ranges** (ADR 0063). When both bounds are flexible literals, the range is `usize` if the body indexes
    with `i`, and the literals' default (`i32`, §5) otherwise. The body indexes with `i` where `i` is an index
    (`a[i]`) or a slice bound (`a[lo..i]`), or an operand of `+ - * / %` that is one (`a[i * w + x]`), in the body's
    statements, nested blocks and closures. Inside a call, cast, comparison or condition in an index it does not
    count (`a[truncate<usize>(i)]` keeps `i32`). The body also indexes with `i` where it passes `i` itself as an
    argument for a `usize` parameter (ADR 0072), of a callee known before the body is checked: a function named
    directly, a struct's static function (`Table.at(i)`), or a method on `this`, a parameter or an earlier local
    (`list.host(i)`). The decision is syntactic and made before the body is checked;
    locals cannot be shadowed (N0203), so the name means `i` throughout.
- `for (x in seq) { … }`: `seq` is an array place, a slice, a reference to an array, or an iterator (below). `x` is a copy
  of each element from index 0 upward. The element is read when the loop reaches it, and the
  length is read once at the start.
- **Non-Copy elements** (M11, G2): when the element type `T` is not Copy, `x` is a `borrow T` to the element, in
  place, instead of a copy (which could not be made: N0251). This is the rule of a `match` on a reference (§15.2). The
  borrow checker treats it as a shared borrow of that element for as long as `x` is used. While it lives, the
  sequence cannot be changed (§13.4, §23.1). A Copy element is still copied, as before.
- **No variable** (ADR 0421). `for (_ in 0..n) { … }` runs its body once for each value or element, as with a name,
  and binds none: `_` cannot be read, and two `_` loops may nest. An iterator's `next` is still called, and each
  element is still read (and copied or borrowed) and destroyed as a named one would be.
- `break` and `continue` behave as in `while`. `continue` proceeds to the next element.
- **Iterators** (ADR 0074 §2.8). `for (x in e) { … }`, where `e`'s type is a struct, or a `borrow mut` of one, with a
  method `next(borrow mut this) -> T?` (its own or an impl's, with no other parameter and no type parameter), calls
  `next` until it returns `null`:
  - `e` is evaluated once, before the first pass, into a hidden local of the loop's header. That local and `e`'s
    temporaries live until the loop exits (ADR 0073 §2.1), and are destroyed then, the iterator first. A value `e`
    moves into the loop; a `borrow mut` `e` is reborrowed, and the iterator keeps its state after the loop. A
    value `e` whose type is Copy is copied, so a place written there does not advance: where the place is read
    after the loop, the loop is warned about (N0407, ADR 0167), and `for (x in borrow mut e)` is what walks it.
  - Each pass borrows the iterator mutably only for the call to `next`, whose temporaries end before the body. The
    body may use what the iterator borrows as a shared borrow (`text` in `for (part in text.split(",")) { … }`), but
    not change it while the iterator lives (N0241).
  - On `Some(v)`, `x` takes `v` (moved: `x` owns a non-Copy `T`), with type `T` and the region of `next`'s result.
  - `continue` proceeds to the next call of `next`; `break` leaves the loop.
  - No interface is needed: the method's shape is the rule. A struct without such a `next`, or whose `next` has
    another shape, is N0205, naming the expected signature. A shared reference to an iterator is N0248.
- **`Iterator<T>`** (ADR 0086 §2.7). lib/core declares `public interface Iterator<T> { fn next(borrow mut this) -> T?; }`,
  and lib/core's iterators (`TextSplit`, `ByteSplit`) implement it. Beyond the structural rule, which stays, `for (x in
  e)` accepts an `e` of type `I` (or `borrow mut I`), where `I` is a type parameter whose bound declares such a `next`
  (`I: Iterator<T>`), a `borrow mut dyn Iterator<T>`, and a mutable place of `Box<dyn Iterator<T>>`, iterated in
  place through `borrow mut` of its contents (N0248 if the place is not mutable). `x` has type `T`; the header,
  borrowing and destruction rules are the ones above. The item is a parameter, not an associated type: callers fix it
  directly (`I: Iterator<u8>`), and `dyn Iterator<T>` is dyn-compatible. There is no `IntoIterator` and no adapter
  library.

- The loop variable is immutable. It has the bounds' type for a range, and the element type
  for a sequence (or `borrow T`, above), and `next`'s payload type for an iterator. Like every local, it cannot shadow another (N0203).

### 16.5 Bulk operations (M9b)
Two methods write a whole slice in one operation. A program computes the same thing with them as with
the element loop they replace; they exist so that the copy costs one check instead of one per element.

```ceesafe
fn copy(out: SliceMut<u8>, to: usize, src: Slice<u8>, from: usize, n: usize) {
    out[to..to + n].copyFrom(src[from..from + n]); // two range checks, one length check, one copy
}
```

- `d.copyFrom(s)`, with `d: SliceMut<T>` and `s: Slice<T>` (a `SliceMut<T>` coerces): if
  `s.length != d.length` the program **panics** ("slice lengths differ", reported at the call) and
  writes nothing. Otherwise each `d[i]` becomes `s[i]`, as if `s` were first copied to a temporary.
  In safe code the two cannot overlap, because `s`'s loan would conflict with `d`'s (N0241, N0242);
  if `unsafe` code makes them overlap (§27.3, `Slice.fromRaw`), the result is still defined.
- `d.fill(v)`, with `v: T`: every element of `d` becomes `v`. Nothing is checked.
- `d.copyWithin(from, to, count)` (ADR 0138 §6; lib/core's `SliceCopying<T: Copy>`): the `count` elements from index
  `from` are copied to index `to`, as C's `memmove`: the two ranges may overlap, and end as the source was. Either
  range past the end **panics** ("slice range out of bounds") and copies nothing.
- `T` must be Copy (N0259), because both methods copy elements.
- The receiver is a `SliceMut<T>` (a parameter, a local or a call result; reborrowed, like any use of a
  `SliceMut`), or a slicing expression `a[lo..hi]` in any of its forms, which is then taken as
  `borrow mut a[lo..hi]`. That needs `a` to be mutable (N0248), as `mut a[lo..hi]` does for a
  `SliceMut` argument. A `Slice<T>` receiver is N0211. Arrays and vectors are written through a slice:
  `a[..].fill(0)`, `v.viewMut().fill(0)`.
- Evaluation is left to right: the receiver (its place, bounds and range check), then the argument, then
  the length check, then the writes. The receiver's loan starts after the argument is evaluated: these calls are
  two-phase like a `borrow mut this` method of a place (B5, ADR 0252), and so is a receiver `a[lo..hi]`. So the
  argument may read the destination, `s.fill(s[0])` and `into.copyFrom(v[at..at + into.length])`, but a source
  that still borrows it at the call is N0241 (`d.copyFrom(d[0..2])`), and a later argument that would change a
  sliced receiver's place is N0241 too (lifetimes.md §5).
- The result is `void`.
- Not provided in M9b: a copy within one slice whose ranges may overlap, comparisons, searches.
- **`d.swap(i, j)`** (M11 G8c), with `i, j: usize`: exchanges elements `i` and `j` of a `SliceMut<T>` (or of a
  vector, which lends its elements mutably). `T` may be any element type, Copy or not: the elements are moved, not
  copied. Both indices are checked first (panic "index out of bounds", reported at the call), and nothing changes
  if either is out of range. `i == j` changes nothing. Effects: none.

Diagnostics: N0259 (an element type that needs drop, a non-Copy repeat that is not a static initialiser, an invalid
length, or a too-large array; a copying method on a non-Copy element type).
The other errors reuse N0205, N0211, N0216, N0230, N0246, N0247 and N0248 (`diagnostics.md`).

### 16.6 Bytes and text (ADR 0071)
Methods of byte slices (`Slice<u8>`, `SliceMut<u8>`, a `Vector<u8>`'s elements), of `StringView` and of a `String`'s
text, written in lib/core (`bytes.cee`, `text.cee`, `numbers.cee`) and reached like `sortBy` (§36.4).

**Byte order** (§2.2), on byte slices and byte vectors only (a `StringView` reads through `s.bytes()`; N0200 otherwise):
- `b.readBE<T>(at)` and `b.readLE<T>(at)` (`at: usize`) are the `T` in the `size(T)` bytes at `at`, big- or
  little-endian, in two's complement for signed `T`. `T` is a fixed-width integer type, `u8` to `u64` or `i8` to `i64`
  (N0207 otherwise, `usize` and `isize` included); a missing type argument is N0265.
- `d.writeBE(at, x)` and `d.writeLE(at, x)` write `x` there. The receiver is a `SliceMut<u8>`, a mutable vector's
  elements, or a slicing expression taken mutably (N0211 for a `Slice<u8>`). `x`'s type gives the width: a type
  argument (`writeBE<u32>(at, 5)`) or the value's own type; a literal without a suffix and without a type argument
  is N0265. So is a character literal without one: it is a `u32` code point, so `'P'` alone would write four bytes
  (`pushBE<u8>('P')` writes one; 0.15.2). Their receiver is two-phase (B5), a slicing expression too (ADR 0252), like
  `copyFrom`'s (§16.5): `buf[0..4].writeLE(0, buf[5])` reads `buf` before the loan.
- `v.pushBE(x)` and `v.pushLE(x)` on a `Vector<u8, A>` append `x`'s bytes with one growth: `Result<void, AllocError>`,
  the vector unchanged on failure. The width is chosen as for `writeBE`. They are two-phase (B5), like `push`.
- A read or write checks `at < length` and `at + size(T) - 1 < length` at the call, before anything is read or
  written, and **panics** "index out of bounds" there otherwise.

**Searching and trimming** (§2.4). On a `StringView` (or a `String`), with `StringView` arguments (or any other
`TextView`, which finds whole characters only, §22.5, ADR 0253 §2.8); on byte slices with
`Slice<u8>` arguments and results. Results that are views borrow the receiver, like slicing it. On bytes, an argument
that is a string literal is its UTF-8 bytes (`path.startsWith("/api")`; ADR 0237 §2.3); another `StringView` is N0205.
- `s.indexOf(t)` and `s.lastIndexOf(t)`: `usize?`, where `t` first or last starts; an empty `t` is at `0`, and at
  `s.length` for `lastIndexOf`. `s.indexOfByte(b)` (`b: u8`): `usize?`.
- `s.contains(t)`, `s.startsWith(t)`, `s.endsWith(t)` and `s.equalsIgnoreAsciiCase(t)`: `bool`; only `A`–`Z` and
  `a`–`z` fold.
- `s.trim()`, `s.trimStart()`, `s.trimEnd()`: the view without leading and trailing ASCII whitespace (space, `\t`,
  `\n`, `\v`, `\f`, `\r`).
- `s.splitOnce(sep)`: `TextHalves<r>?` (`ByteHalves<r>?` on bytes) with the parts before and after the first `sep`, or
  `null`; an empty `sep` is found at the start.
- `s.split(sep)`: a `TextSplit<r>` (`ByteSplit<r>`) whose `next()` is each piece between separators in order, then
  `null`: `"a,,b"` gives `"a"`, `""`, `"b"`, an empty text one empty piece, and an empty `sep` the text whole.
- **UTF-8.** A match of valid UTF-8 inside valid UTF-8 starts and ends on character boundaries, and ASCII whitespace
  is never part of a longer character, so every `StringView` these return is valid UTF-8 without a further check.
- On other element types they are N0200. None of them panics.
- A method that a slice, a vector, a `String` or a `StringView` does not have is N0200, whose message lists the
  methods it has, these included on bytes and text, or names up to three close ones (`trimmed` finds `trim`; ADR
  0144).

**Numbers from text** (§2.5), on `StringView`, `String` and byte slices:
- `s.parseInt<T>()` and `s.parseIntRadix<T>(radix)` (`radix: u32`, 2 to 36): `T?` for any integer type `T`. The text
  is an optional `+` (or `-` for a signed `T`), then one or more digits `0`–`9`, `a`–`z`, `A`–`Z` below the radix,
  and nothing else. A value outside `T`, any other text, and a radix outside 2–36 are `null`.
- `s.parseFloat<T>()`, `T` `f32` or `f64`: `T?`. The text is `[+-]digits[.digits][(e|E)[+-]digits]` with a digit on
  at least one side of the point, or `inf`, `infinity` or `nan` in any case after an optional sign; anything else is
  `null`. The result is the nearest `T` to the decimal value, ties to even, rounded once (an `f32` is not rounded
  through an `f64`); past the largest finite value it is ±infinity, and below the smallest subnormal ±0. For every
  finite `x`, parsing the text `Console.writeLine(x)` prints gives `x` back (§35.7). It does not use the C library,
  so the locale does not matter, and the interpreter runs the same code.
- A missing type argument is N0265, and a type that is not an integer (or float) type N0207. Under `--no-float`,
  `parseFloat<f64>` names a float type, which is N0297 (§35.9).

The method names are reserved on these types, as the integer methods are (§6). The lib/core structs that hold them
(`ByteOrder`, `VectorBytes`, `TextSearch`, `ByteSearch`, `TextHalves`, `ByteHalves`, `TextSplit`, `ByteSplit`,
`NumberParsing`) are lib/core items, which a program may shadow (§2) without changing these methods.

## 17. Results and error propagation (M3a)

```ceesafe
enum ParseError { Empty, BadDigit(u8), Overflow }

fn digit(c: u8) -> Result<u32, ParseError> {
    if (c < 48u8 || c > 57u8) { return Err(ParseError.BadDigit(c)); }
    return Ok((c - 48u8) as u32);
}

fn twoDigits(a: u8, b: u8) -> Result<u32, ParseError> {
    return Ok(digit(a)? * 10 + digit(b)?);
}
```

`Result`, `Ok`, `Err` and `AllocError` are built in (ADR 0003). User generics come in M6; the
names below then become library items with the same meaning.

- **Splitting** (M13 G5): `s.splitAt(mid)` gives a `SliceHalves<T>` whose `left` is `s[..mid]` and `right` is
  `s[mid..]`. `s.splitAtMut(mid)`, on a `SliceMut<T>` or a vector, gives a `SliceHalvesMut<T>` of two `SliceMut<T>`
  that do not overlap, so both may be written at once, at a split known only at run time. Both panic ("slice range
  out of bounds") if `mid` is past the end; the panic names lib/core's line, not the caller's. The halves borrow `s`
  for as long as either lives. They are lib/core code (`SliceSplitting<T>`, `lib/core/slices.cee`).
- **Elements that may not be there** (ADR 0439 §2.5): `s.get(i)` is a `(borrow T)?`, the element at `i` or `null` past
  the end; `d.getMut(i)`, on a `SliceMut<T>`, an array that is a mutable place or a vector, a `(borrow mut T)?`; and
  `s.range(low, high)` a `Slice<T>?`, `s[low..high]` or `null` unless `low ≤ high ≤ s.length`. None panics. They are
  lib/core code (`SliceAccess<T>`). A vector has them as its elements' slice does. On a `StringView` or `String`,
  `v.get(i)` is a `u8?`, the byte at `i`, and `v.range(low, high)` a `StringView?` (ADR 0441 §2.4): `v[low..high]`, or
  `null` unless `low ≤ high ≤ v.length` and neither end is inside a character. As with every built-in method, a plain call means these where a program's own
  interface gives a vector or slice a method of the same name (§37); a qualified call names that one.

### 17.1 Types
- `Result<T, E>` is a built-in enum with two variants, in this order: `Ok` with payload `T`, and
  `Err` with payload `E`. Everything in §15.1 applies: layout, Copy iff `T` and `E` are Copy,
  needs drop iff either does, and only the active variant's payload is destroyed.
- `T` may be `void`, in which case `Ok` has no payload. `E` must not be `void`. Neither may be a
  reference or slice (N0246, E3); arrays, structs, enums and results are fine.
- A type contains `T` and `E` by value: `struct S { r: Result<S, i32>; }` is recursive (N0227).
- `AllocError` is a built-in enum `{ OutOfMemory }` (Copy). The names `Result`, `Ok`, `Err` and
  `AllocError` cannot be redeclared as items (N0201).
- Two `Result` types are equal iff their `T` and their `E` are equal.

### 17.2 Values
- `Ok(e)`, `Ok()` (for `T = void`) and `Err(e)` need an **expected `Result` type** that fixes
  `T` and `E`. That type comes from a declared variable type, a parameter type, a return
  type (`return Ok(x);`), or a field or payload type. Without one, it is N0260 ("write the
  type").
- The payload is checked against `T` or `E` like a call argument against its parameter (§5).

### 17.3 Matching
- Patterns `Ok(x)`, `Ok(_)`, `Ok` (for `T = void`), `Err(x)` and `Err(_)` are written without a
  type prefix. The bindings and exhaustiveness rules of §15.2 apply unchanged: a non-Copy payload
  is bound by matching on `borrow r` (N0258 otherwise).

### 17.4 `e?` and `e!`
```text
Postfix = Primary ( … | '?' | '!' )*      -- '!' is postfix only when it follows an operand
```
- **`e?` (propagate).**
  - `e` must have a `Result<T, E>` type (N0262). The enclosing function must return
    `Result<U, E>` with the same `E`, or `Result<U, F>` where `F` is an enum with an `@from` variant whose payload
    is `E`, or where `E` has an `@into` method whose result type is `F` (N0261 otherwise, naming the `@from` variant
    that would fix it). They are tried in this order: a function's own `@from` variant comes before the error's
    `@into` method.
  - **`@from`** (ADR 0075 §2.3): `enum F { @from Io(IoError), … }` marks a variant with exactly one payload (N0262
    otherwise), and an enum has at most one `@from` variant per payload type (N0262). `e?` then returns
    `Err(F.Io(x))` for `Err(x)`. The conversion is one step, and only `?` makes it: `return Err(x)` still names the
    variant.
  - **`@into`** (ADR 0128): the conversion declared on the error's side, for an error that the function's error
    type cannot hold. A method of a struct, or of an enum's `impl E { … }` block, may be marked `@into`; it has the
    form `fn name(this) -> F`: the value as its receiver and no other parameter, a result type, no type parameters
    of its own (its type's are fine), neither `async` nor `unsafe`; and a type has at most one (N0290 otherwise).
    `e?` then returns `Err(x.name())` for `Err(x)`: the error moves into the call, which destroys what it does not
    keep. The call is checked as one written at the `?`: the method must be visible there, and its effects are
    effects of the enclosing function (§32). It is one step too: an `@into` result is not converted again through an
    `@from` variant, and N0261 then says what the error converts into. lib/std's `SendError<T>.reason()` is `@into`
    (§40.4): `await ch.sendAsync(v)?` in a function that returns `Result<_, AsyncError>`.
  - If `e` is `Ok(v)`, the value of `e?` is `v` (of type `T`; `void` if `T` is `void`).
  - If `e` is `Err(x)`, the function returns `Err(x)` at once, exactly like a `return`
    statement. The statement's temporaries end, then every scope is left (drops and deferred
    statements), innermost first. Like `return`, `?` is not allowed in a deferred statement
    (N0254).
- **`e!` (unwrap).** `e` must have a `Result<T, E>` type (N0262). The value is `v` for `Ok(v)`;
  `Err(_)` **panics** with "unwrapped an Err value". Panic is abort, so nothing is destroyed.
- In both cases `e` is evaluated once and consumed. The payload moves out of it (or is copied);
  nothing else of `e` remains to be destroyed.
- **The expected type** (ADR 0115 §2.1). Where `e!` or `e?` has an expected `Box`, `Vector` or `String` type `T`
  and `e` is a call of a type's function or of a method, `e` is checked with the expected type
  `Result<T, AllocError>`: `let d: Box<i64> = Box.create(5)!;` holds an i64, and
  `let s: String<A> = String.from("a")!;` allocates from `A`, as under `let r: Result<T, AllocError> = …`. It is a
  hint for the call, not a conversion: the value of `e!` must still have type `T` (N0205).
- As an expression statement: `f()?;`, `f()!;`, and `x?;` or `x!;` on any operand (ADR 0138 §5; a value the
  statement does not keep is destroyed, as a call's is).
- Precedence: postfix, like a call or member access: `parse(a)?.value` and `-x?` work as
  expected (`-` applies to `x?`). `!` directly followed by `=` lexes as `!=`. Write `r! == 1`
  with a space.

### 17.5 Discarded values (correction to §14.5)
- An expression statement whose value needs drop (for example a call `make();` returning a
  `Res`) destroys the value at the end of the statement, like any other temporary. Before M3a
  the value was never destroyed: an O4 violation, found while specifying 3a.
- A call statement whose value is a `Result<T, E>` is warning N0402 (ADR 0105): `v.push(1);` loses the error `push`
  may report. `v.push(1)?;` and `v.push(1)!;` handle it, and `let _ = v.push(1);` discards it in writing (§3); none
  of them warns. An optional used as a statement does not warn. The warning is reported once for a statement,
  whatever the number of instances of a generic function, and not for a statement that has an error of its own.

Diagnostics: N0260 (no expected `Result` type for `Ok`/`Err`), N0261 (`?` in a function whose
return type is not a `Result` with the same error type, an `@from` variant for it, or the result type of the
error's `@into` method), N0262 (`?` or `!` on a non-`Result`, or a misused `@from`), N0290 (a misused `@into`).

### 17.6 Methods of `Result<T, E>` (ADR 0075 §2.3)
- `r.isOk()` and `r.isErr()` (`borrow this`): `bool`.
- `r.ok()`: `T?`, and `r.err()`: `E?`. Both consume `r`; the other side is destroyed.
- `o.okOr(e)` on a `T?`: `Result<T, E>`, consuming `o`; `e` is destroyed when there is a value.
- `r.map(f)`: `Result<U, E>`, `Ok(f(v))` for `Ok(v)` and the `Err` as it is; `r.mapErr(f)`: `Result<T, F>`,
  `Err(f(e))` for `Err(e)` and the `Ok` as it is (ADR 0209). Both consume `r`. `f` is a function's name, a function
  value or a closure, `borrow mut fn(T) -> U` (`fn(E) -> F`), and the call has `f`'s effects. `U` (`F`) is inferred
  from `f` (§20.2), or written: `r.map<i64>(f)`. It is `Send`, as the result of any call of a function value is
  (§25.6): a result cannot be mapped to a type that borrows, a `StringView` included (N0334); use `match` there.
  `map` on a `Result<void, E>` is N0226 (there is no value to give `f`); `mapErr` on one is allowed, and `f` may
  return nothing (`Result<void, E>`).
- They are lib/core's ResultMethods<T, E>, ResultMapping<T, E>, ResultErrorMapping<T, E> and OptionalResults<T, E>.

### 17.7 A package that stops when memory runs out (ADR 0261)
- In a package whose manifest says `out-of-memory = "panic"` (tooling.md §4.1), or in files given alone with
  `--out-of-memory=panic`, a call whose type is `Result<T, AllocError>` (any function, method or type's function, of
  any package; the error type exactly `AllocError`) **has type `T`**, unless one of these keeps it a `Result`:
  1. it is the operand of `?` or `!` (§17.4), which mean what they mean in any package;
  2. its expected type is a `Result` (a declared type, a `return` in a function that returns one, a `Result`
     parameter);
  3. it is the operand of `let _ =`, which discards the `Result` (§17.5);
  4. it is the scrutinee of a `match` or the operand of `is` (§17.3, §15.6): `match (Ui.create(n)) { Ok(u) => …,
     Err(_) => … }`;
  5. it is the receiver of a method of `Result` (§17.6): `out.push(0).isErr()`, `String.from(t).ok()`.
- A `format` (§26.31) is such a call as it is written: `String.format("{}", n)` has type `String`, and
  `out.format("{}", n)?` passes the failure on. The calls it is rewritten into are not the program's, and keep theirs.
- A `let` without a type whose initializer was unwrapped so holds the value. Using that local as a `Result` (a `match`
  with an `Ok` or `Err` arm, `is Ok`/`is Err`, a `Result` method) is N0205, whose sure fix declares the local's
  `Result` type (rule 2); so is a `let` of a `Result<void, AllocError>` unwrapped to nothing.
- The call is then unwrapped as `e!` would unwrap it, with the call's expected type as the hint `e!` would give it
  (§17.4: `let b: Box<i64> = Box.create(5);` holds an `i64`). A failure panics with "out of memory" at the call, not
  "unwrapped an Err value"; a panic is abort, exit status 134.
- It applies to the package's own files only, its tests included: each dependency follows its own manifest, and
  lib/core, lib/std and lib/kernel are never in such a package. A generic function is checked in its own package's
  setting. A signature is unchanged: a function declared to return `Result<T, AllocError>` returns one, which its
  callers see as their own setting says.
- A call whose error type is not `AllocError` is not affected. N0402 does not arise for an unwrapped call, which has no
  `Result`. In a package where a failure is a value, a `Result<T, AllocError>` where its `T` is expected is N0205,
  whose message names the setting; in an executable, or files given alone, its sure fix adds `!` (tooling.md §5.2).

## 18. Boxes and allocators (M3b)

```ceesafe
struct Account {
    id: u64;
    balance: i64;
    fn deposit(borrow mut this, amount: i64) { this.balance += amount; }
}

fn open(id: u64) -> Result<Box<Account>, AllocError> {
    return Box.create(Account { id: id, balance: 0 });
}

fn main() -> i32 {
    var acct = open(7)!;
    acct.deposit(100);       // through the box
    return 0;
}                            // the box is dropped: Account destroyed, memory freed
```

`Box`, `SystemHeap`, `FailingAllocator` and `SecretHeap` are built in (ADR 0003, ADR 0197).

### 18.1 Allocator types
- `SystemHeap`, `FailingAllocator` and `SecretHeap` (§42.2, ADR 0197) are built-in, field-less, Copy structs. They
  are the only
  **allocator types** in M3; user allocators come with interfaces in M6 (`memory-model.md` §3.2).
  Their values are written as struct literals: `SystemHeap {}`.
- `SystemHeap` is the platform heap (`malloc`/`free` in hosted and CosmoOS userland builds).
- `FailingAllocator` allocates from the platform heap, but can be told to fail, for testing
  error paths in the language itself:
  - `FailingAllocator.failAfter(n: u64)`: the next `n` allocations through `FailingAllocator`
    succeed, and every later one fails;
  - `FailingAllocator.reset()`: allocations never fail (the initial state).
  The countdown is process-wide; frees are never affected. It is atomic: when several threads allocate through
  `FailingAllocator`, exactly `n` of the allocations that follow `failAfter(n)` succeed, but which ones depends on the
  order in which the threads reach the countdown. A test that needs the same allocation to fail on every run arms
  the countdown on one thread and allocates through `FailingAllocator` from that thread only, or orders the threads'
  allocations itself (a join, a mutex).
- `SecretHeap` allocates from the platform heap too, and wipes: every block is all zeros before it goes back, its
  growth never uses `realloc`, and the slots its containers give up are wiped (§42.2). It is for keys, not bulk data.
- Their names, and `Box`, cannot be declared as items (N0201).

### 18.2 `Box<T, A>`
- `Box<T, A>` owns exactly one value of type `T` in memory obtained from allocator type `A`
  (H1). `Box<T>` means `Box<T, SystemHeap>`. `A` must be an allocator type (N0263). `T` is any
  value type except `void` and references or slices (N0246).
- A box is a **move type** that needs drop, and is one pointer wide (8 bytes on a 64-bit target, 4 on a 32-bit one).
  Destroying it destroys `T` (its drop glue), then returns the memory to `A`.
- A type does **not** contain the target of a `Box` by value, so recursive types are built with
  boxes: `enum List { Nil, Cons(i32, Box<List>) }` is allowed (no N0227).
- **Creation** (built-in functions):
  - `Box.create(v)`: `Result<Box<T>, AllocError>`;
  - `Box.createIn(a, v)` with `a` a value of allocator type `A`: `Result<Box<T, A>, AllocError>`.
  `T` is the type of `v`. An expected type `Result<Box<X, _>, _>` provides the type hint for `v`
  (so `Box.create(5)` can make a `Box<u8>`); for a `dyn fn` or `dyn async fn` `X` and a `move` literal `v`, the call
  has the expected type (§36.5). `v` is moved into the call. If the allocation
  fails, `v` is destroyed and the result is `Err(AllocError.OutOfMemory)`.
- **Access through a box** works like access through a reference (§13.3), with the box's own
  mutability:
  - fields `b.f`, elements `b[i]` and method calls `b.m()` reach `T` (auto-deref);
  - the contents are mutable iff the box is: the box variable is `var`, or the box itself is
    reached through `borrow mut` or another mutable place. `b.f = 1` needs a `var b`;
  - a `Box<T>` argument for a `borrow T` parameter borrows the contents, and `mut b` lends them
    for a `borrow mut T` parameter;
  - where a `T` is expected, a `Box<T>` is read through (auto-deref): a Copy `T` is copied, a move `T` is moved
    out of the box (§18.3);
  - an operand of an operator is read through too: `a == b` and `a < b` on boxes compare the contents with `T`'s
    operator, and are rejected where `T` has none (N0207);
  - a `borrow Box<T>` converts to `borrow T`, and a `borrow mut Box<T>` to `borrow mut T` or
    `borrow T`: a reborrow of the contents (for example, a payload bound by reference in a match);
  - `borrow b` borrows the box itself (`borrow Box<T>`).
- **Borrowing rules:** a place inside a box is part of the box. Moving, overwriting or dropping
  the box while a loan of its contents is live is rejected (N0240, N0243), as for any place and
  its fields. (Unlike a reference going out of scope, a box going out of scope destroys what it
  points to.)
- **Moving out of a box's contents**: see §18.3 (M3c).
- No null boxes exist. A `Box` is never Copy and has no `==` of its own: two boxes are never compared by address.

Diagnostics: N0263 (an allocator argument that is not an allocator type).

### 18.3 Moving out of a box (M3c)
- A box held in an **owned place** owns its contents as a part of that place: a local, or a
  field path of one, not reached through a reference. Its fields may be moved out
  (`let l = n.left;`, `move n.left`), exactly like fields of a struct local (§14.3–14.4):
  - the box cannot be used as a whole again (moved, passed, matched, borrowed) until every
    moved-out field is re-initialised by assignment (N0250);
  - a field of a `T` with a `drop` block cannot be moved out (N0252);
  - through a reference, a box's contents are as immovable as anything else (N0251).
- Destroying a partially moved box destroys the fields still initialised (in declaration order),
  then returns the memory to the allocator. `T`'s drop glue does not run, and `T` has no `drop`
  block by the rule above.
- **The whole contents** move out where a `T` is expected and the box is in an owned place (§18.2): `let t: T = b;`,
  `list = rest;` with `rest: Box<List>`, an argument for a `T` parameter. The box is consumed like any moved value
  and its memory is returned to the allocator; `T` is not destroyed (it has a new owner), so a `T` with a `drop`
  block may be moved out whole. Through a reference it is rejected (N0251), as above.
- `*b` of a box is N0205 (`*` reads through a reference, §13.3); the message says that a box is read through without
  `*` and that its contents move out where a `T` is expected, `let inner: T = b;` (ADR 0228 §2.1).

### 18.4 Moving payloads out in `match` (M3c; replaces N0258)
```text
Binding = Identifier | 'var' Identifier | '_'
```
- `var x` makes a mutable binding; `x` an immutable one. Both may bind any payload type.
- **Consuming match.** If the scrutinee is a value (not a reference) and some arm binds a
  non-Copy payload, the match **consumes** its scrutinee:
  - the scrutinee is moved when the match starts. A place scrutinee is left uninitialised, as by
    `move`; a `using` binding cannot be consumed (N0253);
  - in an arm whose pattern lists payloads (`E.V(…)`), every payload of the variant moves out:
    named ones into their bindings, and `_` ones into hidden locals of the arm. Payloads not bound
    by name are therefore destroyed when the arm ends, before the bindings' own scope ends.
    A payload matched by a nested pattern (M11) moves into a hidden local too, and the same rule applies to it:
    if its pattern lists payloads, they move out of it in turn;
  - in any other arm (`_`, `E.V` without a list, a variant without payload), the value is
    destroyed when the match statement ends.
- Otherwise (Copy payloads only, or a reference scrutinee) the rules of §15.2 apply unchanged.
- **Struct patterns** (ADR 0123 §2.5, §2.6). A match also consumes its scrutinee when an arm's struct pattern binds
  a field that is not Copy, or takes a struct with a `drop` block apart (§15.2). In such an arm the bound fields
  move out of the consumed value, and the rest of it is destroyed when the match ends; a value taken apart has
  every field moved out, the unbound ones into hidden locals of the arm. A payload matched by a struct pattern
  moves into a hidden local, out of which the pattern binds. What is unpacked or taken apart is always a whole
  local: after `is` or in `let`, a field or payload of a larger value moves into a hidden local first, and the
  rest of that value stays where it is.
- N0258 is no longer reported (since M3c).

### 18.5 Destroying deep structures (R-9)
- A box's drop glue is recursive in general: destroying a `T` destroys its fields, which may own
  further boxes. For a recursive type that would use stack in proportion to the structure's depth.
- **Tail iteration.** The compiler finds the *tail* of `T`: the last field (in destruction order) that
  needs drop, followed through structs, and through enum variants' last payloads, until it
  reaches a `Box<T>` again. If there is one, `Box<T>`'s glue becomes a loop:
  - destroy everything of the current `T` except the tail, in the normal order;
  - take the tail box's pointer (null for variants that end elsewhere);
  - free the current memory, then continue with the tail's contents.
- Only the moment the memory is freed changes: the current node is freed before the tail is
  destroyed instead of after. No program can observe that difference; every `drop` block runs in
  the order §14.5 defines.
- Consequence: lists (`Cons(x, Box<List>)`) are destroyed in constant stack depth. Trees use
  stack in proportion to the number of non-tail steps on a path (the left children in
  `{ left, right }`). Balanced trees therefore use logarithmic depth, and a left-degenerate tree
  still recurses (R-9 records this).

## 19. Regions (M4)

`Arena`, and in later increments `FixedBufferAllocator`, `ScratchFrame`, `Pool<T>` and
`PoolBox<T>`, are built in (ADR 0004). The safety rules are R1–R4 (`ownership.md`): an
allocation borrows its region.

### 19.1 Scoped types (M4a)
A type is **scoped** if a value of it may hold loans:
- references and slices (§13, §16);
- `Result<T, E>` whose `T` or `E` is scoped (a *scoped result*);
- the scoped region values: `FixedBufferAllocator` (§19.4), `ScratchFrame` (§19.5) and
  `PoolBox<T>` (§19.6).

Every rule for references applies to scoped types (N0246):
- they may appear only in parameters, locals with an initialiser, and return types;
- never in fields, payloads of user enums, array elements, box contents or constants.

References and slices must be `let` locals, because assigning to a reference writes through it.
*Since M4c,* other scoped values (scoped results and region values) may be `var`: assigning one
replaces it, like any value. For the borrow checker, the local then holds the loans of every value
it is assigned (a sound over-approximation).

*Since ADR 0138 §4,* a shared view, `StringView` or `Slice<T>`, may be a `var` too: nothing can be written through
one, so assigning to the variable re-binds it to another view (`server = server[4..].trim();`), with the same
over-approximation of its loans. A `borrow T`, a `borrow mut T` and a `SliceMut<T>` stay `let` (N0246), since
assigning to them writes through them.

A function returning a scoped type needs return sources: the default rule (one reference
parameter) or a `borrow(...)` list (§13.5). In this rule, "reference parameter" now means
"parameter of a scoped type", and the receiver `this` counts when it is borrowed.

The borrow checker treats every local of a scoped type as holding loans (`lifetimes.md` §3).
Moving or copying a scoped value moves or copies its loans, as for references. A scoped
result's loans reach the `Ok` payload through `?`, `!` and `match`.

### 19.2 `Arena` (M4a)
```ceesafe
fn process(input: Slice<u8>) -> Result<u64, AllocError> {
    using arena = Arena.create(SystemHeap {}, 65536u64);
    let counts = arena.allocArray(256usize, 0u32)?;   // SliceMut<u32>, a loan of `arena`
    for (b in input) { counts[b as usize] += 1u32; }
    var distinct: u64 = 0;
    for (c in counts) { if (c != 0u32) { distinct += 1; } }
    return Ok(distinct);                              // a u64, not arena memory
}                                                     // the arena frees all its memory here
```
- `Arena` is a built-in move type that needs drop. It is not scoped: it owns its memory, which
  it obtains from a free-standing allocator.
- `Arena.create(a, chunkSize)`, with `a` an allocator value (`SystemHeap {}`, `FailingAllocator {}`, `SecretHeap {}`)
  and `chunkSize: u64`, makes an empty arena. It cannot fail: memory is obtained in chunks of
  `chunkSize` bytes when needed. An allocation larger than a chunk gets a chunk of its own.
- **Allocation** (R1). Both methods take `borrow this` and return a scoped result that carries a
  **shared loan of the arena**:
  - `arena.alloc(v)`: `Result<borrow mut T, AllocError>`, with `v` moved into fresh arena memory;
  - `arena.allocArray(n, fill)` with `n: usize`: `Result<SliceMut<T>, AllocError>`, `n` copies
    of `fill`. `T` must be Copy. `n` may be 0 (an empty slice); `n × size(T)` beyond the address
    space is `Err(OutOfMemory)`.

  The returned references are mutable: each allocation is fresh memory that nothing else refers to.
- **R2:** `T` must not need drop, and must not be scoped (no references or slices in arena memory,
  E3). Both are N0264.
- `arena.reset()` takes `borrow mut this` and releases all memory. Because it is a mutable borrow,
  it is rejected while any allocation is live (B1/B2). Dropping or moving the arena is likewise
  rejected while allocations are live.
- Destroying an arena releases all its memory at once (bulk release). Since no allocation
  needs drop (R2), this equals destroying each allocation.
- Failure: if a chunk cannot be obtained from the allocator, the allocation returns
  `Err(AllocError.OutOfMemory)`; the arena stays usable.

### 19.3 What cannot escape (M4a, the R1 consequences)
- An allocation cannot be returned from the function that owns the arena: N0244, like any
  reference to a local.
- It cannot be stored in a box, a struct, an enum payload or an array: those cannot hold scoped
  values (N0246).
- It cannot outlive the arena: a `reset`, drop, move or scope end of the arena while the
  allocation is live is N0240–N0243.

Diagnostics: N0264 (a type that a region cannot hold).

### 19.4 `FixedBufferAllocator` (M4b)
```ceesafe
fn countWords(text: Slice<u8>) -> Result<u32, AllocError> {
    var storage = [0u8; 4096];
    let fba = FixedBufferAllocator.over(mut storage);   // a mutable loan of `storage`
    let spans = fba.allocArray(64usize, Span { start: 0u32, len: 0u32 })?;
    ...
}
```
- `FixedBufferAllocator.over(mut s)` makes an allocator over caller-provided bytes. `s` is a
  mutable place of type `[u8; N]`, or a `SliceMut<u8>`. The allocator holds a **mutable loan**
  of the storage, so the storage cannot be read or written while the allocator or any of its
  allocations is live.
- `FixedBufferAllocator` is **scoped** (§19.1): a `let` local, a parameter or a return type with
  sources, never stored. It is a move type without drop; nothing is freed.
- `alloc(v)` and `allocArray(n, fill)` work as for `Arena` (§19.2), including R2 (N0264). Each
  allocation is aligned within the storage. When the remaining bytes are not enough, the result
  is `Err(AllocError.OutOfMemory)`; the storage is never grown. There is no `reset`: to reuse the
  storage, let the allocator end and make a new one.
- An allocation's loans include the allocator's loan of the storage, so the storage stays
  borrowed while any allocation is live, even after the allocator's last use.

### 19.5 Scratch frames (M4b; ADR 0004)
```ceesafe
fn render(n: usize) -> Result<u64, AllocError> {
    using frame = Scratch.enter();               // a root frame
    let buf = frame.allocArray(n, 0u8)?;         // scoped to `frame`
    {
        using inner = frame.enter();             // a nested frame borrows `frame` mutably
        let tmp = inner.alloc(1u64)?;
        ...
    }                                            // `inner`'s memory is released here
    return Ok(buf.length as u64);
}                                                // `frame`'s memory is released here
```
- Scratch memory is a runtime-owned stack of heap chunks (`SystemHeap`); it is not the native stack.
- **Each thread has its own scratch stack.** A frame belongs to the thread that entered it, and its memory comes
  from that thread's stack.
  - `Scratch.enter()` makes a **root frame**. Only one root frame may be live at a time on a thread: entering a
    second one on the same thread **panics** ("a scratch frame is already active"). Two threads may each have a root
    frame live at once.
  - Code that needs scratch memory below a frame receives the frame and allocates from it (`borrow ScratchFrame`)
    or nests in it (`borrow mut ScratchFrame`, passed as `mut frame`: `enter()` needs the mutable loan below; N0248
    through a shared reference).
  - A frame never reaches another thread. `ScratchFrame` is scoped, so neither `Send` nor `Share` (§38.1), and
    `Thread.both` refuses a capture of a frame or of a borrow of one (N0334, §38.6). So only the thread that entered a
    frame allocates from it, nests in it or drops it.
  - An allocation is a reference into the frame's memory, so it is not `Send` either. It reaches another thread only
    as a `Thread.both` capture: a `borrow mut T` or `borrow T` whose `T` is `Send` or `Share` (§38.6). The borrow
    checker keeps the frame live until `both` returns, and the other thread is done with the reference by then.
  - A thread's body that runs on the calling thread because no thread could be started (`Thread.both`'s first
    closure, `Async.blocking`'s body; §38.6, §40.8) runs with an empty scratch stack, as on a thread of its own; the
    caller's stack is restored when it returns. So whether that body may enter a root frame does not depend on
    whether the thread started.
  - *Up to 0.27.0 the stack was one for the process and not synchronised:* two threads that each entered a frame raced
    on it, and one could be handed memory the other was using.
- `frame.enter()` makes a **nested frame**. For the borrow checker a frame has two parts: its
  *memory*, which allocations borrow, and its *allocation right*, which every allocation call
  uses briefly. The rules:
  - an allocation result carries a shared loan of the frame's memory;
  - each `alloc`/`allocArray` call needs a shared borrow of the allocation right for the call
    only;
  - `enter()` takes a **mutable** loan of the parent's allocation right, which the nested frame
    carries.

  While a nested frame is live, the parent therefore cannot allocate or nest again (B1), but
  allocations already made from the parent stay usable: they lie below the nested frame's
  memory. Destroying or moving a frame conflicts with both parts. This makes frames strictly LIFO.
- Calling a frame method needs a frame that is a place (`using frame = …`): N0247 otherwise.
- `ScratchFrame` is scoped (§19.1) and needs drop. Destroying a frame releases everything
  allocated from it (and from frames nested in it), and returns chunks to the heap.
- `alloc(v)` and `allocArray(n, fill)` work as for `Arena`, including R2. A failure to obtain a
  chunk is `Err(AllocError.OutOfMemory)`.
- Frames are bound with `using` (R3; §14.6): nesting borrows the frame mutably, and a scoped
  value cannot be a `var`. Since frames are scoped, they cannot be returned from the function
  that entered them.

### 19.6 `Pool<T>` and `PoolBox<T>` (M4c)
```ceesafe
struct Particle { x: i32; v: i32; }

fn simulate() -> Result<i32, AllocError> {
    using pool: Pool<Particle> = Pool.create(SystemHeap {}, 64u32);
    var a = pool.take(Particle { x: 0, v: 2 })?;     // PoolBox<Particle>: a loan of `pool`
    let b = pool.take(Particle { x: 10, v: -1 })?;
    a.x += a.v;                                      // through the box
    return Ok(a.x + b.x);
}                                                    // b, a, then the pool are destroyed
```
- `Pool<T>` is a built-in allocator for up to `capacity` values of one type `T`.
  - `Pool.create(a, capacity)`, with `a` an allocator value and `capacity: u32`, makes an empty
    pool. `T` comes from the expected type (`let pool: Pool<T> = …`); without one it is N0260.
  - It cannot fail: the slots are allocated from `a` at the first `take`.
  - `Pool<T>` is a move type that needs drop; destroying it returns the slots to `a`. It is not
    scoped.
- `pool.take(v)` takes `borrow this` and returns `Result<PoolBox<T>, AllocError>`: `v` moves into
  a free slot. The result is `Err(AllocError.OutOfMemory)` when all slots are taken, or when the
  slots cannot be allocated; `v` is then destroyed.
- `PoolBox<T>` owns one slot and its value, like a `Box` (§18.2):
  - auto-deref, the box's own mutability, borrowing its contents, and moving fields out of it
    (§18.3) all work as for `Box`;
  - it is a move type that needs drop: destroying it destroys the `T` (its drop glue), then
    returns the slot to the pool. Values are destroyed one by one, so **`T` may need drop**: R2
    does not apply to pools;
  - it is **scoped**: it carries the shared loan of the pool from `take`. It cannot be returned
    past the pool, stored in a field or box, or outlive the pool (§19.3);
  - `T` must not be scoped (E3; N0264).
- Destroying the pool while a `PoolBox` from it is live is rejected (B2), so every slot is free
  when the pool is destroyed.

## 20. Generics (M6a)

```ceesafe
struct Pair<T> {
    first: T;
    second: T;
    fn swap(this) -> Pair<T> => Pair { first: this.second, second: this.first };
}

enum Maybe<T> { Nothing, Just(T) }

fn largest<T>(p: borrow Pair<T>, pick: bool) -> borrow T {
    if (pick) { return borrow p.first; }
    return borrow p.second;
}

fn main() {
    let p = Pair { first: 1, second: 2 };        // Pair<i32>, inferred from the fields
    let q = p.swap();
    let m: Maybe<u8> = Maybe.Just(7u8);
    let r = largest(p, true);                    // T = i32, inferred from the argument
    let s = largest<i32>(q, false);              // explicit type argument
}
```

### 20.1 Declarations
```text
TypeParams = '<' TypeParam (',' TypeParam)* ','? '>'
TypeParam  = 'region' Identifier | 'const' Identifier ':' Type | Identifier (':' Type ('+' Type)*)?
FunctionDecl = 'fn' Identifier TypeParams? '(' … ')' …
StructDecl   = 'struct' Identifier TypeParams? '{' … '}'
EnumDecl     = 'enum' Identifier TypeParams? '{' … '}'
```
- A top-level function, struct or enum may declare **type parameters**. Inside the declaration,
  each parameter is a type. Methods of a generic struct see the struct's parameters.
- **Generic methods** (ADR 0064 §1). A struct's method or static function may declare type parameters of its own:
  `fn add<S: Shape>(borrow mut this, s: borrow S)`. It sees the struct's parameters too, in its bounds as well
  (ADR 0387 §2.1): `fn update<R: RowOf<M>>(borrow this, row: R)` in `struct ModelQuery<M: Model>` takes only rows
  of `M`, checked at the struct's and the method's arguments together (N0268). It is checked once with its
  parameters opaque (§20.3) and instantiated per call (§20.4), as a top-level generic function is. Its type
  arguments are inferred from the arguments after the receiver, or written after the name: `canvas.add<Square>(s)`,
  `Pair<i32>.make<u8>(…)`. Type arguments on a call of a function without type parameters of its own are N0209.
  An interface's methods may have type parameters too (ADR 0086 §2.3, §21.1), but then the interface has no `dyn`
  type (N0331): a `dyn` table holds one function per method.
- A **const parameter** `const N: T` (ADR 0083) stands for a value rather than a type: §20.5.
- Names must be distinct, and must not shadow items or built-in types (N0201).

### 20.2 Using generic items
- **Types:** `Pair<i32>`, `Maybe<Pair<u8>>`. A generic struct or enum must always be given all its
  type arguments in a type (N0204).
- **Calls:** `largest<i32>(p, true)` gives the arguments explicitly. `largest(p, true)` infers
  them from the argument types: each parameter type is matched against its argument's type. A
  function type is matched part by part, its parameters and its result, whether the argument is a function's name, a
  value of function type or a closure whose parameters are typed: `apply(21, twice)`, for
  `apply<T, U: Send>(x: T, f: fn(T) -> U)` and `twice(x: i32) -> i64`, has `U` = `i64`. An
  integer literal argument is `i32` unless the parameter type fixes it. A parameter that the
  arguments do not determine is N0265 ("write the type arguments"): the call's expected type is not used, so
  `let m: Maybe<i32> = make();` needs `make<i32>()`. A closure whose parameters have no types takes them from the
  call (§36.2), so it is matched last (ADR 0209): once the other arguments (and, for a method, the receiver's type)
  say what each of its parameters is, the closure is checked with those types and its result type is matched: the
  type of an expression body, or of a block's first `return` (every other `return` must have it, N0205; a block
  that returns no value is `void`). So `apply(21, (x) => x + 1)` has `U` = `i32`. While a parameter of the closure
  is still open, the closure determines nothing, and neither does a `move` literal: `id((x) => x)`, for
  `id<T>(f: fn(T) -> T)`, is N0265, which also offers `(x: i32) => x`.
- **Values:** `Pair { first: 1, second: 2 }` infers `T` from the field values, or takes it from the
  expected type. `Pair<u8> { … }` gives it. Likewise `Maybe.Just(7)` infers from the payload, and
  `Maybe.Nothing` needs an expected type or explicit arguments: `Maybe<u8>.Nothing`.
- **Static functions:** `Pair<i32>.make(…)` gives the type's arguments explicitly. `Pair.make(1u8, 2u8)`, without
  them, infers them from the call's arguments as a generic function's are (ADR 0166): each parameter type of `make`
  is matched against its argument's type, with the type's parameters as the unknowns. So `Arc.create(v)` is
  `Arc<T>.create(v)` for `v`'s type. A parameter the arguments do not determine is N0265, and the expected type is
  not used: `Vector<u8>.create()`, `Cache<K, V>.empty()`. All of the arguments are written or none (N0204). It holds
  for a generic struct's static functions and a generic enum's own (ADR 0107).
- **A primitive type's name** (ADR 0384) before `.` in an expression names the type, as a struct's name does, where
  no local or item has that name: `i64.fromValue(v)` calls the static function `fromValue` that an interface
  implemented for `i64` declares, and finds it as `T.fromValue(v)` does at `T = i64` (two interfaces giving one name
  are N0267, §21.4). The primitive types have no static functions of their own.

- **Inference from a bound** (ADR 0086 §2.7). A type parameter that the arguments do not determine is inferred from a
  bound `I: J<…T…>` when `I`'s argument implements exactly one instantiation of `J` (its impls; for a `dyn` type, its
  interface and supertraits; for a type parameter, its bounds). Otherwise it is N0265, as before. So
  `fn count<T, I: Iterator<T>>(it: I) -> usize` is called as `count(text.split(","))`.

### 20.3 Checking generic code once
- A generic declaration is checked **once, for all type arguments**. Each type parameter is an
  opaque type, about which only what holds for every type is known:
  - it is a **move type** that **may need drop**. A value of it can be moved, borrowed,
    passed, returned, stored in fields of the declaring type, and matched as a payload;
  - nothing else is allowed: no operators, no fields, no methods, no literals, no
    `==` (N0207, N0234, N0205). Interfaces (§21) add operations through bounds.
- Move checking, borrow checking and reachability run on the generic code too. A body that
  would be wrong for some type argument is rejected at the definition, **whether or not it is ever
  instantiated** (for example, using a `T` twice is N0250).
- Generic declarations that are never used produce no C code.
- **One fault is one diagnostic.** Generic code is met again wherever a type names it with type parameters still
  open: `Twice<U>` in a generic function, a field of type `Twice<T>` in another generic struct, the type a generic
  impl is written for, the struct's own type that gets that impl too (ADR 0054), the instance a bounded block is
  checked in (ADR 0130). Such a copy is checked as an instantiation is (§20.4), and what the declaration reported is
  not reported again: neither a member's error (N0228, a field's type) nor a body's. Only what the copy finds that
  the declaration did not (a diagnostic of another code or at another place) is reported, where it is; the
  ownership checks, which depend on the code alone, are not run on it again. Two diagnostics equal in code, place
  and message are one finding and are reported once, whatever found them.

### 20.4 Instantiation (monomorphisation)
- Every distinct use (`largest<i32>`, `Pair<Res>`) is an **instantiation**: a copy of the
  declaration with the type arguments substituted. It is checked again and compiled to C.
- An instantiated struct or enum is an ordinary type for every other rule. It is Copy iff its
  substituted fields or payloads are, and needs drop iff one of them does. `Pair<i32>` is Copy;
  `Pair<Res>` is a move type.
- The layout is that of the substituted declaration. Recursion is checked per instantiation
  (N0227).
- Instantiation is depth-limited: a chain of more than 64 nested instantiations (polymorphic
  recursion such as `f<T>` calling `f<Box<T>>`) is N0266. A closure is as deep as the function it is written in.
- **Functions of a nested instance.** A function of a generic struct or enum (in its body, an `impl` block of its
  own, a bounded block, or an interface's generic impl) may name a larger or a fresh instance of its own type in its
  signature: `fn nest(borrow this) -> Pair<Pair<T>>`, `fn with<U>(…) -> Pair<U>` in `Pair<T>`. Naming an instance
  does not need that instance's functions, so:
  - An instance gets its fields or variants, and its drop block, when it is first named. It gets its functions, the
    generic impls that match it and its bounded blocks' functions then too, unless it is named in the signature of a
    function of an instance of the same declaration (directly, or through instances of other declarations): then
    it gets them at its **first use**. A use is a method or function called or named on it, a constant or associated
    type asked of it, a bound asked of it (as a type argument, or by a coercion to `dyn I`), `==` on it, or `?`
    looking for its `@into` method. An instance's functions are declared together, and all their bodies are checked.
    What their signatures cannot take for the instance's arguments (N0274, N0351) is reported at that first use, as
    an instance that gets its functions at once reports it where it is written: not in the signature that named it.
  - The functions of an instance first named or first used in a body are one instantiation deeper than that body;
    those of an instance named in a declaration (a field's type, a non-generic function's signature) are at depth 0.
    So a program that names finitely many instances (`p.nest().nest()`) is checked and compiled, and one whose calls
    need instances without end (`fn depth(borrow this) -> u32 => 1 + this.nest().depth()`, a drop block that makes
    a larger instance, two structs whose methods do so through each other) is N0266 where the 65th would be used.
  - A field or payload whose type names a larger instance of its own declaration, even behind a box or an optional
    (`next: Box<Chain<Chain<T>>>?`), needs every one of them, since each must be dropped: N0266 at the 65th nested.
  - An instantiation is size-limited too. Polymorphic recursion may double its type at each step (`f<T>` calling
    `f<Two<T>>` where `Two<T>` holds two `T`s), and the 64th such type would have 2^64 members. A type's size here is
    the number of types and members it is made of: 1 for itself, plus that of each type it names (a pointee, an
    element, type arguments, a function type's parameters and result) and of each field's or payload's type, counted
    where it occurs, except that a type argument's first use as a field's or payload's whole type is the argument
    itself. A `RawCell<T>` (§41.1) that is a field or a payload is counted as its `T`. A new instantiation of a function, struct or enum whose type arguments together are more than 1048576,
    or the first use of a waiting instance that is itself more than that, is N0266.
  - After N0266 the declaration's own type stands in for an instance that was not made, and the other diagnostics
    of that body are not reported: they follow from it.
- **Unit payloads** (ADR 0074 §2.1). `Result<void, E>.Ok` has no payload (§17.1), but a pattern may bind one name
  to it, and `Ok(e)` may pass one argument of type `void`, so `Ok(v) => Ok(v)` means the same at `T = void` as at
  any other `T`, in a generic body and written out by hand:
  - A name bound so is a **unit local**: it has type `void` and holds nothing. `let v = r?;` (or `r!`) with
    `r: Result<void, E>` declares one too, as does `let w = v;` of one. A `let` of a call of a `void` function is
    still N0224, and a `var` cannot hold a unit.
  - Reading a unit local is a unit value. It may be passed where `void` is expected: as `Ok`'s payload, and as
    `return v;` in a `void` function, which is `return;`. Elsewhere it is a `void` value of the usual rules: N0205
    where another type is expected, N0211 when assigned.
  - `Ok(e)` with any `void` `e` evaluates `e` for its effects, then builds the payload-less `Ok`. Any other type is
    N0209.
  - The checker erases units: a unit local is no HIR local, a unit read no operand, and nothing is captured, moved,
    borrowed or destroyed for one. NIR, the C backend and the interpreter never see them.
  - **A generic enum instantiated at `void`** (ADR 0213), written (`Outcome<void>`) or inferred in generic code:
    a variant whose **one** payload has the type `void` there is a unit variant, with no payload slot, made and
    matched as `Ok` above: `Outcome<void>.Done()`, `Outcome<T>.Done(v)` with a unit `v`, `Outcome.Done(v) => …`.
    Its other variants are unchanged. A variant that would have a `void` payload beside others, and a generic struct
    with a field of the type `void`, have no meaning: N0226 where the instance is used.
  - There is no value of `void`, so in an instance a type parameter that is `void` cannot be part of another type:
    an element (`Vector<T>`, `[T; N]`, `Slice<T>`), a referent (`borrow T`) or any other type argument but a
    `Result`'s success type, an optional's value (`T?` is a unit optional, §15, ADR 0394), a generic enum's and a
    thread's result (`Thread<void>`, §38.2, whose argument is what the body returns). In the instance's signature
    that is N0226 at the call; in its body, N0222 there, as any error of an instance's body.
  - A call of an instance whose signature, with `void` for a type parameter, has `void` where §2 allows none (a
    parameter, a `Result`'s error) is N0226 at the call (ADR 0138 §7). The instance is never compiled. (`r.ok()` on a
    `Result<void, E>` is a `void?`, `Some()` for `Ok()`, ADR 0394.)
- **An instantiation that does not check is an error at its use** (M15 S1). §20.3's checking
  covers every type argument; a `void` one's payloads are unit payloads (above). A scoped type argument
  the body cannot take is N0274 (§25.4). Otherwise the copy's errors are usually explained by an
  error at the use (an unmet bound, N0268; a move of C state, N0294). If, after the ownership
  checks, no error explains them, the copy is N0222 at the use, naming the type arguments and its
  first error. Its body is never compiled. Before M15, such a copy reached code generation with its
  errors unreported, and ceesafec crashed (#2).

Diagnostics: N0265 (type arguments that cannot be inferred), N0266 (instantiation too deep), N0222
(the instantiation's body does not check for its type arguments).

### 20.5 Const parameters (ADR 0083)

```ceesafe
enum Method { Filter, All }

struct Grouped<const ENDS: usize> {
    starts: [u32; ENDS];
}

struct Parser<const TS: bool, const SCAN: bool> {
    pos: usize;
    fn step(borrow mut this) {
        if (TS) { this.pos += 2; } else { this.pos += 1; }
    }
}

fn hoist<const M: Method>(n: u32) -> u32 => match (M) { Method.Filter => n, Method.All => n + 1 };

fn run<const TS: bool>() -> usize {
    var p = Parser<TS, false> { pos: 0 };
    p.step();
    return p.pos;
}

fn parse(ts: bool) -> usize => if (ts) run<true>() else run<false>();
```

- **Declarations.** A function, struct, enum, interface, interface method or impl may declare const parameters,
  `const N: T`, beside its type parameters: after its region parameters (§25.1), in any order with the type
  parameters (`fn toJson<W: Writer, const STYLE: Style>`). `const` stays a reserved word; this is its one place in a
  parameter list. `T` is `bool`, an integer type (`i8`–`i64`, `u8`–`u64`, `isize`, `usize`) or a fieldless enum
  (§15.1) of the program or a dependency; anything else (a float, `StringView`, a struct, an enum with payloads, an
  imported C enum, a type parameter) is N0352. These are the types whose values `==` compares exactly, so two
  arguments name the same instance iff they are equal.
- **Inside the generic item** (checked once, §20.3), `N` is a value of type `T`, the same in every use: it may be read
  wherever a run-time value of that type may (`if (TS)`, `match (M)`, operands, arguments). It is not a place:
  assigning it or lending it `borrow mut` is N0211. Both branches of `if (TS)` are checked, and code after
  `if (TS) { return 1; }` stays reachable. A closure reads `N` without capturing it. A bare `N` in a pattern is
  N0358: test it in a guard, `x if (x == N) =>` (§15.2).
- **Array lengths.** A `usize` const parameter may be an array length, `[T; N]` and `[v; N]` (§16.1). In the generic
  item `[T; N]` is equal only to `[T; N]` with the same parameter (`[T; M]` is N0205), and `a.length` is `N`. Its
  length is unknown there, so slice and array patterns on it (§15.2) are checked as on a slice: covering it needs a
  `_` or `..` arm (N0256). The body is checked once, so an instance adds no pattern error: an arm whose count its N
  cannot have (`[x, y, ..]` when N is 1, `[]` when N is 3) is never taken, and an arm it cannot reach (`_` after
  `[x, ..]`) is not N0257.
- **Arguments** are written where type arguments are, and evaluated at compile time (§10) to a value of the
  parameter's type; out of its range is N0217. An argument is `true`, `false`, an integer literal (typed by the
  parameter: `Grouped<3>` is a `usize`), the name of a constant (an associated one, `Tags.COUNT`, included), an
  enum variant (`hoist<Method.Filter>(n)`), or inside a generic item one of its own const parameters, bare
  (`Parser<TS, false>`). In a type, a parenthesised constant expression that names no const parameter is one too:
  `let g: Grouped<(Tags.COUNT + 1)>`. In an expression, `(` cannot start an argument (grammar.md, "Generic arguments
  in expressions"): name a constant instead, `const ENDS: usize = Tags.COUNT + 1;` then `counted<ENDS>()`.
- A name in argument position is resolved by the parameter's kind: a value for a const parameter, a type for a type
  parameter. A type where a value is expected, or a value where a type is, is N0354.
- A run-time value (a local, a parameter, a call) as an argument or an array length is N0353; its message names the
  dispatch: `if (ts) run<true>() else run<false>()`. So is an expression over a const parameter (`run<!TS>()`,
  `[u8; N + 1]`): type equality stays by name. An interface constant read through a type parameter (`H.NAME`,
  ADR 0086 §2.4) is a value of each instance, not a constant, so it is N0353 there too; on a concrete type,
  `Ts.NAME` is an associated constant and may be an argument.
- **Inference** is as for type parameters (§20.2): from the argument types a const parameter appears in
  (`fn sum<const N: usize>(a: [u8; N])` called with a `[u8; 8]`; `l: borrow Lexer<E>` with a
  `Lexer<Encoding.Ascii>`), and from an expected type (`let g: Grouped<4> = Grouped { … }`), never from a run-time
  value; otherwise N0265.
- **Interfaces and impls.** An interface may have const parameters (`interface Pools<const SSL: bool>`), and so may
  an interface method, under the rule for generic methods (§20.1): it is instantiated per call through a bound or on
  a concrete type, and the interface then has no `dyn` type (N0331). A generic impl names its parameters in its
  target (ADR 0054): `impl<const E: Encoding> CharIter for ShellCharIter<E>`; an inherent impl names the struct's,
  in order: `impl<const TS: bool, const SCAN: bool> Parser<TS, SCAN>`. A generic impl still has no constants
  (N0216), so no interface constant is defined from a const parameter; and an impl for one value beside a generic
  one (`impl I for S<true>` with `impl<const B: bool> I for S<B>`) overlaps (§21.1).
- **Instantiation** (§20.4). Each distinct argument list is an instance, checked again and compiled to C:
  `Parser<true, false>` and `Parser<false, false>` are different types. An instance that does not check is an error
  at its use; an array length that is 0 or too large there is N0259 (inside a function's body, N0222 naming the
  values). The 64-deep limit (N0266) applies. In the instance, `N` is its literal, so `if (TS)` compiles to `if (1)`
  or `if (0)`, which the C compiler removes at `-O2`. The C names are in c-backend.md, "Generic code".
- Not included: default values (`<const X: bool = false>`), parameters of other types, expressions over a parameter
  in arguments or array lengths, a const parameter as a constant pattern, and `const fn` (functions are not
  constants, §10).

Diagnostics: N0352 (a const parameter's type), N0353 (an argument or array length that is not a constant), N0354
(a type where a value is expected, or a value where a type is).

## 21. Interfaces (M6b)

```ceesafe
interface Shape {
    fn area(borrow this) -> i64;
}

struct Square { side: i64; }
impl Shape for Square {
    fn area(borrow this) -> i64 => this.side * this.side;
}

fn total<S: Shape>(shapes: Slice<S>) -> i64 {
    var t = 0i64;
    for (i in 0..shapes.length) { t += shapes[i].area(); }
    return t;
}
```

### 21.1 Declarations
```text
InterfaceDecl = 'interface' Identifier TypeParams? (':' Type ('+' Type)*)? '{' (MethodSig | InterfaceConst | AssocTypeDecl)* '}'
MethodSig     = Attribute* 'fn' Identifier TypeParams? '(' ParamList? ')' ('->' Type)? (';' | FunctionBody)
InterfaceConst = 'const' Identifier ':' Type ('=' Expr)? ';'
AssocTypeDecl = 'type' Identifier (':' Type ('+' Type)*)? ';'
ImplDecl      = 'impl' TypeParams? Type 'for' Type '{' (FunctionDecl | ConstDecl | 'type' Identifier '=' Type ';')* '}'
InherentImpl  = 'impl' TypeParams? Type '{' (FunctionDecl | ConstDecl)* '}'
```
- **Region parameters** (ADR 0427). An interface may declare regions before its type parameters, as a struct does
  (§25.1): `interface Modified<region r> { fn boxed<region u>(this) -> Stack<r, u>; … }`. Its methods' signatures
  and default bodies name them; an impl gives them, `impl<region r> Modified<r> for TextView<r>`, and a bound names
  them, `V: Modified<r>`, or leaves out all of them (§25.2). Regions are erased (§25.5), so a type implements
  `Modified<a>` and `Modified<b>` with one impl, not two (N0267). An interface's method may declare regions of its
  own, and an impl's method declares as many, matched by position (N0267 otherwise). Such an interface is used
  through bounds: `dyn` of it is N0331 (§37.1).
- **`impl S { … }`** (an inherent impl, ADR 0064 §1) adds methods and static functions to a struct `S`, as if they
  were written in its body: the same visibility, the same "no member named twice" rule (N0228), and generic methods
  (§20.1). It is written in the package that declares `S`. Its target names `S` with `S`'s own parameters, in order:
  `impl<T: B> S<T> { … }` for `struct S<T: B>`, `impl<region r> V<r> { … }` for `struct V<region r>`. Anything else is
  N0267. It may also hold constants (§10, ADR 0074 §2.7).
- **Bounds on the block's parameters** (ADR 0130). The block may bound its type parameters, by interfaces and by
  `Copy`, `Send` and `Share` (§21.2, §38.1): `impl<T: Copy> Pair<T> { … }`. Where `S`'s own parameters have those
  bounds (`impl<T: B> S<T>` for `struct S<T: B>`), the block restates them and its functions are every instance's.
  Otherwise the block is **bounded**:
  - in its functions `T` has `S`'s bounds and the block's: a field of type `T` read through a reference is a copy
    under `T: Copy` (§14), the methods of `B` are called on a `T` under `T: B`, and a `T: Send` holds no loan
    (§25.7);
  - its functions, methods and static functions alike, belong to the instances of `S` whose type arguments meet the
    block's bounds, and to no other. Using one on another instance is N0268, or N0334 for `Send` and `Share`, and
    the message gives the bound that fails. `S`'s own generic type is such an instance where its parameter lacks the
    bound: in `S`'s body, in a block without the bound, and in generic code `fn f<U>(p: borrow S<U>)`;
  - `S` still has one member of each name: a name that two blocks give is N0228 whatever their bounds;
  - a bound that names no interface is N0204, as on any type parameter.

  An enum's blocks take bounds in the same way.
- **`impl E { … }`** for an enum `E` (ADR 0107) is the same block with the same rules, and the only place an enum's
  functions are written (§15.1):
  - methods with `this`, `borrow this` or `borrow mut this`, static functions, generic methods, constants, and
    `Self`; each function `public` or not as a struct's (N0312 from another package; N0314 for a public function of
    a public enum whose signature names a type that is not public);
  - `impl<T: B> E<T> { … }` for `enum E<T: B>` and `impl<region r> E<r> { … }` for `enum E<region r>`, whose functions
    every instance has. A static function of a generic enum is called with the type arguments, `E<i32>.f()`, or as
    `Self.f()` inside the block (`E.f()` is N0265): unlike a variant's, they are not inferred;
  - a function named as a variant, a constant, another function of the enum, or a method an `impl I for E` writes, is
    N0228: an enum has one member of each name. A method the impl leaves out is the enum's function of that name, if
    it has one, adopted (ADR 0349 §2.1) and not inherited;
  - the block is written in the enum's package, so the built-in enums (`Result`, optionals, `AllocError`,
    `IoError`) and a dependency's enums take none (N0267), as the libraries' structs take none.
- An **interface** lists method signatures. An interface may be generic (`interface Comparable<T>`).
- **An impl's method has the interface's flows** (ADR 0131). Its types are the interface's, with the interface's
  arguments in place of its parameters (N0267 otherwise). Its flows (§25.6) are its own narrowed to the interface's
  method's, taken as generic code sees it, with the interface's parameters and `Self` opaque: generic code is checked
  once against the interface (§20.3) and a `dyn` call knows nothing else, so a flow the interface lacks is one no
  such caller knows of. The method's body is checked against the narrowed flows, and so is a direct call of it. So,
  in the body, where it happens and only if it happens:
  - a result that borrows from a parameter that the interface's result does not flow from is N0245
    (`fn make(text: StringView<r>) -> Holder<r> => Holder { text: text }` for `fn make(text: StringView) -> Self`);
  - a result that borrows from a reference parameter itself, where the interface's result is a deep result of it
    (§25.6), is N0245: `fn get(borrow this) -> StringView => this.text.view()` for `fn get(borrow this) -> T` in
    `impl Source<StringView> for Owner`. The result of `get` is declared `T`, so it holds what the receiver holds,
    not a borrow of the receiver: a type that holds a view gives it (`impl<region r> Source<StringView<r>> for
    Holder<r>` with `-> StringView<r> => this.text`), static data is written `-> StringView<static>`, and a type
    that lends its own storage implements an interface whose method returns the borrowing type itself
    (`fn get(borrow this) -> StringView;`);
  - a parameter's loan stored through a `borrow mut` parameter, where the interface's method has no such flow, is
    N0272 (`this.text = v` in `fn put(borrow mut this, v: StringView<r>)` for `fn put(borrow mut this, v:
    StringView)`; the interface is written `interface Sink<T> { fn put(borrow mut this, v: T); }`).

  A signature that only could do so by the regions it names (`fn find(borrow this, k: StringView<r>) ->
  StringView<r>` for `fn find(borrow this, k: K) -> V`, whose body returns what the receiver holds) is no error. An
  inherited default and an instance of a generic impl repeat a generic version whose body was checked so.
- **Static functions and generic methods** (ADR 0086 §2.3). A method has a receiver (`this`, `borrow this`,
  `borrow mut this`), or none: a **static function** (`fn create(options: borrow Options) -> Self;`), with or without
  a default. Through a bound it is called as `T.create(o)`, in a default as `Self.create(o)`, and on a concrete type
  as `Rule.create(o)`. A method may have **type parameters of its own** (§20.1): an impl's method has as many, in the
  same order, and they are compared by position (N0267). Through a bound and on a concrete type, it is instantiated
  per call, as a struct's generic method is (ADR 0064 §1).
- **Default methods** (ADR 0086 §2.1). A signature ends with `;`, or has a body (a block or `=> e;`): the method's
  **default**. An impl may define the method (an **override**, with the same signature: N0267 otherwise) or leave it
  out and **inherit** the default; a method without a default that an impl leaves out is N0267.
- **Adopted methods** (ADR 0349 §2.1). A method the impl leaves out is the implementing struct's or enum's own method
  of that name, if it has one (in its body or an `impl S { … }` block), **when its signature is the interface's
  exactly**: receiver, parameters, result, effects, `async` and the number of its own type parameters. The own
  method is then the impl's: a direct call, a call through a bound, through `dyn` and a qualified call `I.m(x)` reach
  the same function, and it keeps the interface's flows as an impl's method does (§25.6). An own method of the name
  with another signature, or a static function of the name, is N0267, which names the difference; the own method is
  adopted before the interface's default is inherited. Writing the method in the impl as well is still N0228. A
  built-in type's built-in methods (`File.read`, `TcpStream.write`) are no functions to adopt: an impl for a built-in
  type writes the method, `fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError> =>
  this.read(mut into);`, and in it, as in every call that does not go through the interface, `this.read` is the
  built-in one.
- **Impls on the built-in types** (ADR 0349 §2.1). A method from an impl for `File`, `TcpStream` or `TcpListener` is a
  method of that type: `f.m(…)` finds it, directly and through a bound or `dyn`, unless `m` is one of the type's
  built-in methods, which a direct call names.
  - A default is checked **once, at the interface**, as generic code (§20.3) whose one type parameter is `Self`, the
    implementing type, bounded by the interface. `this` is `Self`, `borrow Self` or `borrow mut Self`, as the receiver
    says. The body may call the interface's methods, required or default, but not use fields or other methods of
    `Self` (N0234). An error in a default is reported there, whether or not an impl inherits it.
  - An impl that inherits a default gets an **instance** of it with `Self` = the target (once per instance for a
    generic impl). The instance is an ordinary method of the target: it is called on the concrete type, through a
    bound and through a `dyn` table (whose slot holds the instance), and dispatch stays static. An instance that does
    not check for its target is N0222 at the impl. If the target already has a method of the name of its own (its
    body's, an inherent block's), the default is not inherited: the own method is adopted when its signature is the
    interface's, and is N0267 at the impl otherwise (ADR 0349 §2.1; ADR 0086 made both N0228). Another interface's impl may give it a method of
    the same name (ADR 0229; §21.4).
  - The interface's `@effects` list bounds a default as it bounds every impl (§37.3). There is no call from an
    override to the default it replaces.
- **`Self`** (ADR 0086 §2.2). In an interface, `Self` is the implementing type: opaque in its signatures and defaults,
  and the target in each impl, which writes either the target or `Self` where the interface has `Self`. In an `impl`
  block (inherent or for an interface) and in a struct's or enum's body, `Self` is the target type with its
  parameters (`Pair<T>`, `View<r>`), valid wherever that type's name is: a type, a struct literal
  (`Self { first: a, second: b }`), a static call (`Self.make()`) and a constant (`Self.MAX`). Elsewhere it is N0105
  in a type and N0200 in an expression. Declaring an item, a type parameter or a local named `Self` is N0100.
- **Constants** (ADR 0086 §2.4). An interface may declare `const NAME: T;` or `const NAME: T = v;` (a default). An
  impl gives `const NAME: T = v;` with the declared type (N0267 otherwise); a missing constant without a default, or
  one the interface does not declare, is N0267. The value is a constant expression (§10); a default may not use
  `Self`. Each becomes an associated constant of the target, read as `Type.NAME`; a name the target already has as a
  constant is N0228. In generic code and defaults it is read as `T.NAME` or `Self.NAME`: there it is a value, not a
  constant expression (not an array length or a pattern), since it is known only per instance; each instance reads
  the constant, so `if (H.HAS_ON_DATA) { … }` costs nothing at run time. A generic impl cannot define one (N0216),
  but its instances get the interface's defaults.
- **Associated types** (ADR 0086 §2.5). An interface may declare `type Name;` or `type Name: B1 + B2;` (bounds as in
  §21.2). Each impl defines `type Name = T;` (N0267 if it is missing, or the interface has no such type); the impl's
  type and region parameters may appear in `T` (`impl<region r> Source for Words<r> { type Item = StringView<r>; }`),
  and `T` must meet the bounds (N0268, at the impl).
  - **Projection.** In a type, `P.Name` names the associated type, where `P` is `Self` inside the interface or a type
    parameter whose bounds declare exactly one associated type `Name`: none is N0200, two or more N0267 (ambiguous,
    as for bound methods). In generic code `P.Name` is an opaque type with the declared bounds (§20.3); an instance
    substitutes the impl's type. Where `P` is a concrete type (`Self` in an impl), `P.Name` is the impl's type.
  - There are no defaults for associated types, no bounds that fix one (`E: Encoding<Unit = u16>`) and no associated
    types with parameters of their own: an interface whose callers fix a type takes it as a parameter, as
    `Iterator<T>` does (§16.4).
- **Supertraits** (ADR 0086 §2.6). `interface B: A + Copy { … }`: every supertrait is an interface instantiation,
  which may use `B`'s parameters but not `Self`, or `Copy`. `impl B for T` requires `T` to implement each supertrait
  (N0268, at the impl). A bound `T: B` implies `T: A` (and `T: Copy`): the methods, defaults, constants and
  associated types of `A` are reachable through it, it meets a bound `A`, and the ambiguity rule of §21.2 applies to
  the union. A cycle of supertraits is N0227. `dyn B`'s table holds `A`'s methods after `B`'s, in declaration order
  (each instance of an interface once, two that declare one name with a slot each), so they can be called through it, and `dyn B` implements `A` for bounds as well as `B`
  (§37.2); there is no conversion from `dyn B` to `dyn A`. `B` is dyn-compatible only if its supertraits are, and
  not if it requires `Copy` (N0331). `Sized`, `Send` and `Sync` are not supertraits.
- **`impl I for T { … }`** implements interface `I` (with its type arguments, `I<X>`) for a
  type `T`: a struct, an enum, or a built-in type such as `i32`. A **generic impl** (ADR 0054),
  `impl<T: B, U> I<…> for C<…T…, …U…> { … }`, implements `I` for every instance of the generic struct or enum `C` that
  its target matches and whose arguments meet the bounds; each of its type parameters appears in the target or in
  the interface's arguments (N0267), and the target is a struct, an enum or a built-in type with a type argument
  (N0267; below). Its methods are checked once, with the parameters opaque, and
  instantiated per instance like a generic struct's: a call on the concrete type, a call through a bound and a `dyn`
  table all use the instance. A type with region parameters is implemented with them named, `impl<region r> I for
  S<r>` (§25.3). **A view** (ADR 0253 §2.2), `StringView` or a shared `Slice<T>` whose element type is not scoped,
  is implemented with no region written, `impl I for StringView`, `impl I for Slice<u8>`: regions are erased
  (§25.5), and a method that returns a view of `this` has its region by elision (§25.6). Its methods take `this` by
  value, since a `borrow this` of a view would be a reference to a reference (generic code calling one is N0274 at
  the view, §25.4). On the concrete view, a name that is one of its built-in methods (§16.6, §22.2) is the built-in;
  another is the interface's; through a bound, `I.m(v, …)`, and in an instance of generic code whose call went
  through a bound (§21.4), the interface's, whatever the name. The same holds for `String`'s and a vector's
  built-in names (ADR 0052 §3.3). No other scoped type implements an interface (N0267).
  - The block must define the interface's methods that have no default, and may define those that have one, each
    with the same receiver kind, parameter types and return type, after the interface's type arguments (and `Self`)
    are substituted (N0267). It may not define other functions.
  - **Each type may implement each instance of an interface at most once** (N0267; ADR 0448). `impl Listener<Placed> for
    Audit` and `impl Listener<Joined> for Audit` are two instances, whose methods are apart as those of two interfaces
    are; §21.4 says which a call names. Arguments that differ in their regions alone are the same (§25.5). An interface
    with associated types or constants is implemented once a type, for one argument list (N0228): `T.Name` is the
    type's, not an instance's.
  - **A parameter the interface chooses** (ADR 0165). `impl<S: Send + Share> Middleware<S> for Cors` names `S` in
    the interface's arguments alone: `Cors` is a `Middleware<S>` for whatever `S` is asked of it. The impl is made
    for the arguments where they are first asked for: a bound (`M: Middleware<St>` with `M = Cors`), a coercion to
    `dyn Middleware<St>`, or a call on the type itself, which infers them from its arguments as a generic
    function's are (N0265 if they do not determine them, whatever other code has asked for: a method that does not
    mention the parameter is called as `Middleware<St>.label(cors)`, or through a bound or `dyn`). In generic code that names the impl with its own type parameter
    (`Box<dyn Middleware<S>>` from a `Cors`, inside `impl<S> App<S>`) nothing is made: each instance of that code
    asks with its own arguments. A second argument list makes a second instance (ADR 0448). Such a type
    says nothing of an argument to infer: `take(cors)` for `fn take<S, M: Middleware<S>>(m: borrow M)` is N0265.
  - **Generic impls for built-in types** (ADR 0449). `impl<T: B> I for …` may name `Vector<T>`, `T?`, `Result<T, E>`,
    `[T; N]` (with `const N: usize`), `StableVector<T>`, `SlotMap<T>`, and `Slice<T>` as a view (above). `String` and
    `StringView` have no type argument and are none of these. The impl applies to each instance whose arguments meet the
    bounds, nested ones too, and is made where the instance is first asked for it. A call on the value finds the impl's
    method unless the name is one of the type's built-in methods, as for a vector (ADR 0052 §3.3). `impl<T> I for T`, for
    every type, is refused (N0267).
  - **A box** stands for its contents in a call (§18.2), so an impl for `Box<T>` of an interface that has a method, a
    function with a receiver, is N0267: the method would never be called. An interface of static functions alone may be
    implemented for a box, `impl<T: FromJson> FromJson for Box<T>` (ADR 0449 §2.3).
  - **Overlap.** Beside a generic impl, no other impl of the same interface may have a target of the same struct,
    enum or built-in type, generic or not (N0267): `impl I for Wrap<u8>` and `impl<T> I for Wrap<T>` are refused together. There is no
    specialisation.
  - **The orphan rule.** An impl is written in the package that declares the interface or the target's struct or
    enum (N0267). The built-in types, and everything lib/core and lib/std declare, are the libraries': a program
    implements its own interfaces for them, and lib/std's interfaces for its own types. An impl has no name of its own
    (ADR 0447): a second one, or one for two other packages' interface and type, is given to a type of the program,
    `impl Order<Point> for ByX`, which a type argument chooses.
  - An `impl` block's methods are ordinary methods of `T`. `x.area()` works on any `Square`, and
    their names must not clash with `T`'s own methods (its body's, an inherent block's, an enum's block's) or its
    fields and variants (N0228). They may share a name with another interface's impl's methods, with the same
    signature or another (ADR 0229), and with another instance's of the same interface (ADR 0448): §21.4 says which a
    call names.
- Interfaces are not types: an interface is a bound (§21.2), and since M13 also the `I` of a `dyn I` type behind a
  pointer, which dispatches at run time (§37; ADR 0015).
- A method signature may carry an effect list, `@effects() fn visit(borrow mut this);`, which bounds every `impl` of
  it (§37.3).

### 21.2 Bounds
- A type parameter may have bounds: `<T: Shape>`, `<T: Comparable<T> + Copy>`.
- **Inside generic code**, a value whose type is `T` (or a reference to one) may call the methods
  of `T`'s bounds, with the signatures the interfaces give (after substitution). A call that no
  bound provides is N0234. If two bounds provide the same method name, the call is ambiguous
  (N0267); `I.m(x, …)` names one (§21.4).
- **`Copy`** is a built-in bound: a `T: Copy` is a Copy type in the generic code (it can be used
  twice and stored in arrays) and never needs drop. Only Copy types satisfy it.
- **At every instantiation** (a call, type or value that gives `T`), each bound must hold: the
  argument implements the interface (for a type parameter argument, its own bounds include it),
  or is Copy for `Copy`. Otherwise it is N0268, reported where the instantiation is written.
- **An interface's own parameters' bounds** (`interface Source<T: Send>`) are checked wherever the interface is
  given arguments: in an impl's header, a bound, a `dyn` type and a supertrait (N0268; N0334 for `Send` and `Share`).
  A default's body takes them as facts.
- `Send` and `Share` are decided by a type's fields (§38.1), so for a type that a declaration names they are checked
  once every struct and enum has its fields (ADR 0131): `struct Wrap<T: Share>` refuses a field or a parameter of
  type `Wrap<Cell<i32>>`. Whether an instance has a generic impl whose parameter is bounded so (`impl<T: Send>
  Get<T> for V<T>`) is decided then too, and not before (ADR 0131 §2.11).
- Dispatch is static: an instantiation calls `T`'s `impl` method directly (monomorphisation).

### 21.3 Slices of move types (correction to §16.1)
- `Slice<T>` and `SliceMut<T>` may have any non-scoped element type, not just Copy ones. A slice
  only views elements: reading one by value still needs a Copy type (N0251 otherwise), but
  borrowing one (`borrow s[i]`, `s[i].method()`) does not. Arrays may have the same element types, except, until
  arrays have drop glue, ones that need drop (§16.1, ADR 0198): `a[..]`, `k.cells[..]` and `v.view()` all give a
  `Slice<AtomicU64>`. The methods that copy (`fill`, `copyFrom`, `copyWithin`, `extend`) keep `T: Copy` (N0259);
  `swap`, `sortBy`, `forEach`, `any`, `all` and `partitionPoint` take any `T`.

### 21.4 Methods of one name from several interfaces (ADR 0229, ADR 0448)
```ceesafe
interface PageSource { fn usableSize(borrow this) -> usize; }
interface PageSink { fn usableSize(borrow this) -> usize; fn write(borrow mut this, page: u32); }

struct Pager { size: usize; }

impl PageSource for Pager { fn usableSize(borrow this) -> usize => this.size - 8; }
impl PageSink for Pager {
    fn usableSize(borrow this) -> usize => this.size - 32;
    fn write(borrow mut this, page: u32) {}
}

fn sinkSize<T: PageSink>(p: borrow T) -> usize => p.usableSize();  // the sink's, for every T

fn main() {
    var pager = Pager { size: 4096 };
    Console.writeLine(sinkSize(pager));                  // 4064
    Console.writeLine(PageSource.usableSize(pager));     // 4088
    PageSink.write(mut pager, 1);
    pager.write(2);                                      // one 'write': no interface named
}
```
A type may implement several interfaces that declare methods of the same name, and several instances of one generic
interface, `Listener<A>` and `Listener<B>` (§21.1). In this section two instances are two interfaces. Which one a call
names:
- **Through a bound** `T: I`, the bound's (two bounds that declare it: N0267, §21.2), and so in **every instance** of
  the generic code: an instance calls the method of the bound its generic version's call went through (§20.3), with the
  bound's arguments replaced by the instance's (for `L: Listener<E>` and `E = A`, `Listener<A>`'s), whatever other interfaces the type argument has a method of that name from. The same holds for an interface's
  default (`Self` bounded by the interface), a generic impl's methods and a generic struct's or enum's, and for
  static functions called `T.create(…)`.
- **Through `dyn I`**: the table's slot holds the type's method for `I` (§37.4). Where `I` and its supertraits declare the
  name more than once, `x.m(…)` is N0267, as through a bound, and `A.m(x)` names one.
- **Qualified**, `I.m(x, a, …)`, or `I<A, …>.m(x, …)` with the interface's arguments: interface `I`'s method `m`
  (`I`'s own or a supertrait's), with `x` as `this`. Without arguments, `I.m(x)` is for a type with one instance of `I`;
  for one with two it is N0267 (in generic code, one instance among the type parameter's bounds). `x` is written as an argument to the receiver is: `x` for `this`
  (moved or copied) and `borrow this` (a value is borrowed, a reference passed), `mut x` for `borrow mut this` (a
  `borrow mut` reference may be passed as it is); a missing or misplaced `mut` is N0249, with the fix. A value and a
  box are read through as in a method call. The type of `x` implements `I` (with those arguments): a concrete type,
  a type parameter bounded by `I`, or a `dyn` of `I` or of a subinterface; otherwise N0268. With no argument it is
  N0209; a name that `I` does not declare N0200; a static function N0233, since there is no value to name the type
  by. A generic method takes its own type arguments as a method call does, `I.m<U>(x)`. The form is valid in generic
  code as elsewhere: it is how `T: PageSource + PageSink` calls each `usableSize`.
- **On the concrete type**, `x.m(…)`: the method, if the type has one of the name. If several interfaces give it
  one, those the call cannot see do not count (an interface file-private to another file, ADR 0109, or not public
  in another package; a method `private` in another file). One left is the call's; two or more are N0267, whose
  message names each qualified form. When exactly one of them is a method that takes the call's arguments, by
  their number and by the types of those whose type depends on nothing else (a name, a field), the fix rewrites the call into its form (`pager.label()` → `Labelled.label(pager)`, `mut pager` for a
  `borrow mut this` method; tooling.md §5.2). The choice is never made by the arguments themselves: there is no
  overloading.
- **A static function on the concrete type**, `Pager.make()` where two interfaces give one: N0267, saying to call it
  through a bound (`fn make<T: Labelled>() -> T => T.make();`).
- An inherent method and an interface's method of one name on one type stay N0228 (§21.1), so no call chooses
  between them.

Diagnostics: N0267 (an `impl` that does not match its interface, a duplicate `impl`, an
ambiguous bound method, or a call on a type that cannot choose between its interfaces' methods of one name), N0268 (a
type argument that does not satisfy a bound, or `I.m(x)` where `x` does not implement `I`).

## 22. Optionals and string views (M6c)

### 22.1 Optionals `T?`
```ceesafe
fn find(xs: Slice<i32>, wanted: i32) -> usize? {
    for (i in 0..xs.length) { if (xs[i] == wanted) { return i; } }   // i converts to usize?
    return null;
}

fn firstTwo(xs: Slice<i32>) -> usize? {
    let a = find(xs, 1)?;                  // null propagates
    return a + 1;
}

fn main() {
    let numbers = [3, 1, 2];
    match (find(numbers[..], 2)) {
        Some(i) => { Console.writeLine(i); }
        null => { Console.writeLine("absent"); }
    }
    let i = find(numbers[..], 3)!;         // panics on null
}
```
- `T?` (postfix `?` in a type) is an optional `T`, for any `T`. It is a built-in enum with
  two variants, in this order: `null` (no payload) and `Some(T)`. Everything in §15.1 applies:
  it is Copy iff `T` is, needs drop iff `T` does, and is scoped iff `T` is (`borrow T?`).
- **A unit optional** (ADR 0394). `void?`, written or in an instance at `void` (`R?` with `R = void`), has no value
  slot: its `Some` is a unit variant (§20.4, ADR 0213 §2.1), and its values are `Some()` and `null`. `Some(e)` with
  any `void` `e` (a call of a `void` function, a unit local) evaluates `e` for its effects; any other type is N0209.
  `Some(v) => …` binds a unit local; `Some()`, `Some(_)` and `null` match as for any optional, and `o.isSome()`,
  `o.isNull()` and `o == null` test it. `o ?? e` with a `void` `e` evaluates `e` when `o` is null and is `void`, so it
  may be a statement (`found ?? report();`); a fallback of another type is N0205. A unit optional is laid out as a
  `bool` (one byte, `c-backend.md`), is Copy, needs no drop, and is `Share` and `Send`. `void??` follows the rules
  for nested optionals unchanged.
- **Optional references and references to optionals** (M11, G6). `?` applies to the whole type before it, so
  `borrow T?` is an *optional reference*, `(borrow T)?`. A *reference to an optional* is written with parentheses:
  `borrow (T?)`, `borrow mut (Box<Node>?)`. A type may be parenthesised anywhere a type is written (grammar.md
  §2). Diagnostics print the two as written: `borrow i32?` and `borrow (i32?)`. A reference to an optional is a
  reference like any other (§13): a match on it binds references to the payload, `r == null` reads the referent,
  and `r = v` through a `borrow mut (T?)` replaces the optional, as in
  ```ceesafe
  fn append(slot: borrow mut (Box<Node>?), value: i32) {
      match (slot) {
          Some(node) => { append(mut node.next, value); }
          null => { slot = Some(Box.create(Node { value: value, next: null })!); }
      }
  }
  ```
- **Values.**
  - `null` needs an expected optional type (N0260).
  - `Some(e)` makes a present value; with an expected `T?`, `e` is checked against `T`, otherwise
    `T` is `e`'s type.
  - Where a `T?` is expected (an initialiser, an argument, a return value, a field), a value of
    type `T` converts to `Some(value)` implicitly.
- **Matching.** Patterns `null`, `Some(x)` and `Some(_)` are written without a type prefix; the
  rules of §15.2 and §18.4 apply.
- **Comparisons.** `o == null` and `o != null` test for absence, for any `T` (the value is only
  read, not consumed). So do `o.isNull()` and `o.isSome()` (ADR 0072), `bool`s.
  - `a == b` and `a != b` on two optionals of one type `T` whose values compare with `==` (ADR 0138 §3, ADR 0251
    §2.5): equal when both are `null`, or both hold equal values (`T`'s own `==`, an optional's again for `T??`). The
    right operand is checked against the left's type, so `o == Some(5)` needs no annotation. Neither is consumed: a
    Copy optional is copied, and one of a `T` that is not Copy (`String?`) is lent as by `asBorrow()`, a temporary
    held by the comparison; `a == Some(name)` then lends `name` too, and `a == Some(Place.Quick)`, of a variant
    without a payload, holds that value as it holds any other. A `String` value and a `StringView` one compare
    (§22.2): `names == Some("a")`. So does a `ByteStringView` value with a `StringView`, `String` or
    `ByteStringView` one (§22.5, ADR 0251 §2.6): against a `ByteStringView?`, `Some(t)` of a `StringView` (a literal
    included) is a `StringView?`, `o == Some("abc")` and `Some("abc") != o`; `Some(s)` of a `String` there is N0205.
  - **Optional borrows** (ADR 0251). `a == b` and `a != b` where one operand is an optional borrow of `T`,
    `(borrow T)?` or `(borrow mut T)?`, compare through its references: equal when both are `null`, or both hold
    referents equal by `T`'s `==` (§13.3: references compare their referents). `T` need not be Copy, and neither
    operand is consumed. The other operand may be `null`; `Some(p)` with `p` a place of `T`, which is lent as an
    argument for a `borrow T` parameter is (`m.get(k) == Some(name)` leaves `name` usable); `Some(e)` of a value (the
    comparison's own optional: `m.get(k) == Some(10)`); another optional borrow of `T` (`m.get(a) == m.get(b)`); a
    `T?`, copied if `T` is Copy and lent as by `asBorrow()` if it is a place of a `T` that is not; or a `borrow (T?)`,
    lent as by `asBorrow()`. A `(borrow mut T)?` place is lent shared, not moved. A `borrow (T?)` of a `T` that is
    not Copy is lent as by `asBorrow()` and compared so (`r == Some(x)`).
  - Other comparisons of optionals are not defined: values of different types (`i64? == i32?`, N0205), or of a type
    without `==` (N0207).
- **Optional borrows** (ADR 0074 §2.5). `o.asBorrow()`, on a place of type `T?` or on a `borrow (T?)`, is a
  `borrow T?`: `Some` borrows the payload, and `null` is `null`. `o.asBorrowMut()`, on a mutable place of type `T?`
  or on a `borrow mut (T?)`, is a `(borrow mut T)?` (N0248 otherwise). Either is a shared or mutable loan of the place
  for as long as the result is used, and is lowered as `match` would be: a tag test, then the payload's address or
  `null`. `o.take()` (ADR 0379), on a mutable place of type `T?` or through a `borrow mut (T?)`, is
  `replace(mut o, null)`: the `T?` the place held, which is left `null` (N0248 on a place that is not mutable, N0247
  on a value that is no place). Any other method on an optional is N0234.
- **Optional borrow arguments.** At an argument whose parameter is `borrow T?`, a place of type `T?` is borrowed as
  by `asBorrow()`, and a place of type `T` as `Some(borrow t)`, as a place of `T` is borrowed for a `borrow T`
  parameter (§13.2). At a `(borrow mut T)?` parameter the same holds with `mut p` and `asBorrowMut()` (N0249 without
  `mut`). So `f(relay.tlsConfig)` is accepted for `fn f(c: borrow TlsConfig?)`. An argument of type `borrow (T?)`
  (`borrow mut (T?)`) is lent as by `asBorrow()` (`asBorrowMut()`) (ADR 0195 §2.4.1): so `f(borrow given)` is accepted
  as `f(given)` is, and so is passing on a borrowed optional, `fn pass(r: borrow (T?)) => f(r)`; the conversion is
  total and moves nothing, the one `??` makes. Elsewhere (a `let` with a type, a return, a field) a `borrow (T?)`
  stays a different type: it converts with `asBorrow()`. Where the two meet, N0205 says which is which, "expected
  '(borrow String)?', an optional borrow, found 'borrow (String?)', a borrow of an optional", with the fix
  `given.asBorrow()` for a variable or a borrow of one (ADR 0195 §2.4.2); the reverse mismatch has no fix, as no
  total conversion exists.
- **`a ?? b`** (ADR 0072) is `a`'s value, or `b` when `a` is `null`. `a` is a `T?` (N0262 otherwise) and `b` is
  checked against `T`; the whole is a `T`. If `b` is itself a `T?` of `a`'s type, the whole is that `T?`, so a
  chain may end in an optional (`find(a) ?? find(b)`). `b` is evaluated only when `a` is `null`, so `?? fail("…")`,
  a call of type *never*, stops with a message. `a` is consumed, as by `match (a)`: a non-Copy payload moves out.
  `b` may be a block (ADR 0138 §2), checked as a branch of an `if` expression is (§15.3, ADR 0073): it ends in its
  value, written without `;`, or cannot complete (`?? { return Err(e); }`, `?? { continue; }`; N0235 otherwise).
  With such a block, `a ?? { … };` stands as a statement, whose block must leave (§8, ADR 0363).
  `a` may also be a borrowed optional, a `borrow (T?)` or `borrow mut (T?)` (ADR 0139 §2): it is lent as `a.asBorrow()`
  (or `asBorrowMut()`) lends it, so the value is a `borrow T` (`borrow mut T`) and nothing moves out of the referent.
  **A value fallback for a lent Copy value** (ADR 0457): when `a`'s payload is a `borrow T` or `borrow mut T` of a sized
  Copy `T` (as `get` on a slice, a vector or a map gives), and `b` is not written `borrow …`, `b` is checked against `T`;
  if it is then a value (not a reference, not a `T?` of `a`'s type, not *never*), the whole is a `T`, `a`'s borrowed
  value copied: `v.get(i) ?? 0`. A block's final value decides the same way. A `b` written `borrow …`, or one that
  cannot complete (`?? { return; }`, `?? fail("…")`), leaves the whole a `borrow T`, as before. For a `T` that is not
  Copy, a value `b` of type `T` is N0205, which says to lend it (`?? borrow x`) or to `match`.
  `??` binds less tightly than every other binary operator, `||` included, and is right-associative
  (grammar.md §2.1); beside an unparenthesised `||` or `&&` it is N0100.
- **`o!`** is the value, or **panics** with "unwrapped null".
- **`o?`** is the value, or returns `null` from the enclosing function, which must return an
  optional (N0261). `?` on an optional in a function returning a `Result` is N0261 in v0
  (`language-spec.md` Ex11).
- **Layout.** In general, like any enum: `{ tag; T }`. Since M9e′, an optional whose payload is a pointer
  that is never null is that pointer alone (the *niche* layout; `language-spec.md` §2): null is `null`, and any
  other value is `Some`. That covers `Box<T, A>?`, except a pool box (two pointers), and `borrow T?` and
  `borrow mut T?`, except slices and string views (a pointer and a length). Such a pointer is never null:
  - allocation returns a non-null pointer or fails (`ceesafe_alloc` gives a zero-sized object one byte);
  - a stack-placed box points to its slot;
  - a reference points to an object, and one made from a raw pointer must be non-null (`unsafe.md` §2, U2).

  An optional of such an optional (`Box<T>??`) has the general layout around the niche one. The layout changes no
  semantics, and optionals do not cross the C boundary (§28.3), so no C code sees it. `Box<Node>?` is 8 bytes
  rather than 16 on a 64-bit target.

### 22.2 `StringView`
```ceesafe
fn greeting(loud: bool) -> StringView {
    if (loud) { return "HELLO"; }
    return "hello";
}

fn main() {
    let s: StringView = "CeeSafe language";
    Console.writeLine(s);
    Console.writeLine(s.length);                 // 13 (bytes)
    let first = s[0..4];                         // "CeeSafe": a view of s
    Console.writeLine(first == "CeeSafe");
    for (b in s.bytes()) { … }                   // Slice<u8>
}
```
- `StringView` is a **shared, read-only view of UTF-8 text** `(pointer, length in bytes)`. It is
  scoped like `Slice<T>` (§16.1), and Copy.
- **String literals** have type `StringView` (their bytes are static data). A literal's view holds
  no loans. A function may therefore return a `StringView` without scoped parameters (like
  `greeting` above). The return check still rejects any view that borrows a local (N0244).
- **Operations.**
  - `s.length` is the length in bytes (`usize`);
  - `s[i]` is the byte at `i` (`u8`, bounds-checked);
  - `s.bytes()` is the same bytes as a `Slice<u8>`;
  - `s[lo..hi]` (any bound may be omitted) is a `StringView` of bytes `lo` up to `hi`. Besides the
    range check of §16.3, both bounds must fall on character boundaries (not inside a UTF-8
    multi-byte sequence). Otherwise it **panics** with "string slice not on a character
    boundary". `s.range(lo, hi)` is the same as an optional, `null` where this panics (§16.5);
  - `==` and `!=` compare the bytes; so do they between a `String` and a `StringView`, in either order and with a
    string literal (`name == "abc"`, `"abc" == name`), reading the string's text as `name.view()` does (ADR 0251
    §2.6);
  - `<`, `<=`, `>` and `>=` order the bytes (ADR 0383), between the same operands as `==`: the first byte that
    differs decides, and a prefix comes before the text it begins. `a < b` is `a.compare(b) < 0`. It is the order of
    code points, the same on every target, with no locale and no normalisation (`"é" > "z"`, `"Z" < "a"`). Other
    views (`Slice<u8>`, `ByteStringView`) have no ordering operators (N0207): call `compare`;
  - `Console.write(s)` and `Console.writeLine(s)` print it;
  - searching, trimming, splitting and parsing numbers: §16.6.
- `for (b in s)` is not defined: iterate over `s.bytes()` (characters come with `String`
  methods later).
- **From bytes** (M15 S6): `StringView.fromUtf8(bytes)` (`bytes: Slice<u8>`, or a `Vector<u8>` lent
  as one) is a `StringView?`.
  - If the bytes are well-formed UTF-8 (the Unicode Standard's Table 3-7), it is a view of those same
    bytes; nothing is copied.
  - Otherwise it is `null`. That covers overlong forms, surrogates, values above U+10FFFF and
    truncated sequences.
  - The view borrows the bytes: it holds the argument's loans, so the bytes cannot change while it
    is used.
  - It is how text read with `File.read` or `Console.read` becomes a `StringView`, and through
    `append` a `String`, so the UTF-8 invariant above still holds.
  - It is available in every profile, through the core runtime's `ceesafe_utf8_valid`.

Diagnostics: none new. `null` without an expected type is N0260; `?` and `!` on non-optional,
non-result values are N0262.

### 22.3 `CStr<region r>` and `c"…"` (ADR 0087 §2.4)

lib/core's `CStr<region r>` is a Copy view of UTF-8 text with a NUL byte after its end, valid for region `r` as a
`StringView<r>` is (§25): what a C function taking a `const char *` needs.
- `c"…"` (`grammar.md` §1.6) is a `CStr<static>`. The compiler appends the NUL; a `\0` inside is N0006.
- `s.ptr() -> *CChar`, the first byte's address; `s.view() -> StringView<r>` and `s.length() -> usize`, the text
  without the NUL; `s.bytesWithNul() -> Slice<r, u8>`, the text and its NUL.
- `CStr.fromBytesWithNul<region r>(b: Slice<r, u8>) -> CStr<r>?` takes bytes whose last byte is their only NUL and
  whose text before it is UTF-8 (as `view()` returns a `StringView`); otherwise it is `null`. The `CStr` is a view of
  `b`: returning one made from a local `Vector`'s bytes is N0244, as for any view.
- `CStr.fromPtr<region r>(p: *CChar) -> CStr<r>?` (unsafe, §27.3; ADR 0122) is the C string at `p`, for a pointer
  C gave: the bytes up to the first NUL, counted in CeeSafe (no `strlen`), as a view of them. It is `null` for a null
  `p` and for bytes that are not UTF-8. The caller's contract: `p` is null, or points to bytes that end in a NUL and
  that are neither changed nor freed while the result is used; like `Slice.fromRaw`'s, the result holds no loan.
- Its fields are private to lib/core (N0296): only `c"…"`, `fromBytesWithNul` and the unsafe `fromPtr` make one, so
  outside `unsafe` code its NUL is always there. lib/core's `TextWriter`, whose `cText()` relies on the zero after what it wrote, keeps its fields private
  for the same reason.
- A struct field of type `CStr` needs a region parameter, as a `StringView`'s does (N0270).
- Like a `StringView`, a `CStr` may be a constant's type (§10) and a static's (§39.2), initialised by a `c"…"`.
- `"…\0".ptr as *CChar` stays valid, but nothing checks that its `\0` is there, and its view's length counts it.

Diagnostics: none new.

### 22.4 `ByteString` and `ByteStringView<region r>`: text of any bytes (ADR 0231)

lib/core's `ByteString` (owned, a move type over a `Vector<u8>`) and `ByteStringView<region r>` (a Copy view over a
`Slice<r, u8>`, valid for `r` as a `StringView<r>` is) hold text whose bytes need not be UTF-8: C's `char *`, a
file name, SQLite's TEXT. Nothing is checked or replaced until UTF-8 is asked for. Their fields are private (N0296).
- **Making one.** `ByteStringView.fromText(text)` (`text: StringView`, so a literal or a lent `String`) and
  `ByteStringView.fromBytes(bytes)` view the bytes in place; `ByteString.fromBytes(v)` takes a `Vector<u8>` and
  `b.intoBytes()` gives it back, neither copying; `ByteString.fromString(s)` takes a `String`'s bytes and
  `b.intoString()` (`Result<String, ByteString>`) gives a `String` when the bytes are UTF-8 and the byte string back
  when they are not, neither copying (`s.intoBytes()` and `String.fromUtf8`, §23.2; ADR 0236);
  `ByteString.create()`, `withCapacity(n)`, `fromText(text)`,
  `copyOf(bytes)`, `b.clone()` and `v.toByteString()` make a new one (the last four copy). `b.view()` and `b.bytes()`
  are loans of `b`. A string literal is not a `ByteStringView` (N0205): `fromText` makes one.
- **UTF-8.** `toUtf8()` is the text as a `StringView`, with no copy, when the bytes are UTF-8 (Table 3-7, as
  `StringView.fromUtf8` checks), else `null`; `isUtf8()`. `toUtf8Lossy()` (`Result<String, AllocError>`) and
  `v.appendLossyTo(mut s)` replace each maximal subpart of an ill-formed sequence by one U+FFFD (the Unicode
  Standard's §3.9 practice, the WHATWG decoder's and Python's `decode('utf-8', 'replace')`): the longest prefix of a
  well-formed sequence where none is, or the one byte that begins none. `v.chunks()` is an iterator (§16.4) of
  `Utf8Chunk<r>`s, each a `valid: StringView<r>` run then an `invalid: Slice<r, u8>` maximal subpart, empty only in
  the last chunk; empty bytes give none.
- **Bytes.** A `ByteStringView` is a `TextView` (§22.5, ADR 0253): `length()`, `isEmpty()`, `byteAt(i)`,
  `slice(start, end)`, `sliceFrom(start)`, `sliceTo(end)` (panics out of range, as slicing does; a slice may cut a
  sequence), `chars()`, and the searches, with any text as the needle (a literal, either view, bytes): `indexOf`,
  `lastIndexOf`, `indexOfByte`, `contains`, `startsWith`, `endsWith`, `equalsIgnoreAsciiCase` and the other
  `…IgnoreAsciiCase` ones, `trim`, `trimStart`, `trimEnd`, `splitOnce` (`TextPair<ByteStringView<r>>?`) and `split`
  (`TextPieces`, an iterator of views). A `ByteString` has `length()` and `isEmpty()`, and the rest through `view()`.
- **Comparing.** Both are `@derive(Equal)` (§28.7): `==` and `!=` compare the bytes, and a view compares so with a
  `StringView` or a string literal too, either side (`v == "select"`, §22.5). `v[i]` is a view's byte `i`, and a
  `match` on a view takes string patterns (§22.5). `v.equals(t)` compares with any
  text, `v.compare(t)` orders bytewise (negative, zero, positive; a prefix first). `ByteString` implements
  lib/std's `HashKey` and `OrderKey`; a view, a scoped type, keys no map (N0274).
- **Appending** to a `ByteString`, each `Result<…, AllocError>`, growing at most once and unchanged on failure:
  `append(text)` of any text (`TextBuffer`, §22.5), `appendBytes(bytes)`, `appendByte(b)`, `appendNumber(n: i64)`,
  `appendUnsigned(n: u64)`, and lib/core's `AppendFormatted` (`appendHex`, `appendOctal`, `appendFixed`,
  `appendPadded`) and `AppendText` (`appendChar`, `appendUtf8`, which append only a scalar value or UTF-8);
  `clear()`, `truncate(n)`, `capacity()`.
- **Output.** `Console.writeBytes(b.bytes())` writes the bytes as they are, and `v.writeTo(mut w)` into a
  `TextWriter`. `Console.write` prints text only: a byte string there is N0207, whose message names `writeBytes`.

Diagnostics: none new (N0205, N0207, N0270, N0274, N0296).

### 22.5 `TextView` and `TextBuffer`: text of either kind (ADR 0253)

```ceesafe
fn keyword<T: TextView>(word: T) -> bool => word.equalsIgnoreAsciiCase("select");

fn quoted<B: TextBuffer, T: TextView>(out: borrow mut B, name: T) -> Result<void, AllocError> {
    out.append("\"")?;
    let whole = out.append(name)?; // false: a String does not take what is not UTF-8
    if (!whole) {
        out.appendLossy(name)?;
    }
    out.append("\"")?;
    return Ok();
}
```
lib/core's interface `TextView: Copy` is implemented by `StringView` (UTF-8), `ByteStringView<r>` (any bytes) and
`Slice<u8>` (bytes as text); `TextBuffer` by `String` and `ByteString`. A function bounded by one takes text of
either kind, and is compiled once per type (§20.4); its calls are direct (§21.2). `TextView` has generic methods,
so it has no `dyn` type (N0331).
- **`TextView`'s methods** take the view by value. An implementation gives `bytes()` (a `Slice<u8>` borrowed as the
  view is), `slice(start, end) -> Self`, and, if not every position up to the length is one, `isCharBoundary(at)`
  (a `StringView`'s: not inside a UTF-8 sequence). The rest are defaults over them: `length`, `isEmpty`, `byteAt`,
  `sliceFrom`, `sliceTo`, `toUtf8` (`StringView?`, no copy), `isUtf8`, `equals`, `compare` (bytewise),
  `equalsIgnoreAsciiCase`, `compareIgnoreAsciiCase`, `indexOf`, `lastIndexOf`, `indexOfByte`,
  `indexOfIgnoreAsciiCase`, `contains`, `startsWith`, `endsWith`, `startsWithIgnoreAsciiCase`,
  `endsWithIgnoreAsciiCase`, `trim`, `trimStart`, `trimEnd` (`-> Self`), `splitOnce` (`TextPair<Self>?`, fields
  `left` and `right`), `split` (`TextPieces<Self, N>`, an iterator of `Self` with `TextSplit`'s rules, §16.6) and
  `chars` (`TextChars<Self>`).
- **Needles** (`<N: TextView>`) are any text: a string literal, either view, or bytes; an owned text is passed as its
  `view()`. On a view whose positions are not all character boundaries, a match must start and end on boundaries:
  a needle found inside a character (`A9` in `é`) is not found there, and the search goes on. So every `Self` a
  method returns is a valid `slice`.
- **ASCII case**: the `…IgnoreAsciiCase` methods fold `A`–`Z` to `a`–`z`, byte by byte, and nothing else.
- **Characters**: `chars()` gives `TextChar { value: u32, offset: usize, length: usize, valid: bool }` in order: a
  scalar value and its bytes, or, where the bytes are not UTF-8, one maximal subpart of an ill-formed sequence (as
  `toUtf8Lossy` replaces, §22.4) with `value` U+FFFD and `valid` false. `slice(c.offset, c.offset + c.length)` is
  a character's bytes, so nothing is lost.
- **On the concrete view** the built-in methods of §16.6 and §22.2 keep their names and code; `TextView`'s are
  reached there by the names the view does not have (`s.slice(0, 2)`, `s.chars()`, `s.length()`), by
  `TextView.indexOf(s, v)`, and through a bound (§21.1).
- **Any needle on a concrete `StringView` or `String`** (ADR 0253 §2.8): the searches with one text argument
  (`indexOf`, `lastIndexOf`, `contains`, `startsWith`, `endsWith`, `equalsIgnoreAsciiCase`, `splitOnce`, `split`)
  take a `StringView` or a string literal as the built-in, unchanged, and any other `TextView` (a `ByteStringView`,
  a `Slice<u8>`) as `TextView`'s method of the name, so a match is whole characters: `"café".indexOf(b)` with the
  byte `A9` is null. With such a needle `splitOnce` gives a `TextPair<StringView>?` and `split` a `TextPieces`; with
  a `StringView`, `TextHalves` and `TextSplit` as before. Another type is N0205, as before.
- **`ByteStringView` operators** (ADR 0253 §2.6, §2.7):
  - `v == t` and `v != t`, either side, where the other is a `StringView` (a literal included), a `String` (its
    text, lent: not consumed) or a `ByteStringView`: the bytes compared, as `v.equals(t)`. Other operands, and `<`
    and the rest, stay N0207. Optionals of these compare so too (§22.1): `o == Some("abc")` with
    `o: ByteStringView?`.
  - `v[i]` (`i: usize`) is the byte at `i`, a `u8`: `v.byteAt(i)`, panicking past the end as `s[i]` does. It is
    read only. `v[lo..hi]`, `v[lo..]`, `v[..hi]` and `v[..]` are `v.slice(lo, hi)`, `v.sliceFrom(lo)`,
    `v.sliceTo(hi)` and `v`, a `ByteStringView` of the same bytes (ADR 0260 §2.4); a mutable range of one is N0205.
  - `v.length` is `v.length()`, on a `ByteStringView` and on a `ByteString` (lent), as `s.length` is on a
    `StringView` and a `String`; it is not a place (ADR 0260 §2.5).
  - A string literal where a `ByteStringView` or a `ByteStringView?` is expected is `ByteStringView.fromText` of it,
    nothing copied (ADR 0260 §2.3); a `StringView` value is not converted (N0205).
  - `v.parseInt<T>()`, `v.parseIntRadix<T>(radix)` and `v.parseFloat<F>()` parse `v.bytes()`, as on a `Slice<u8>`
    (ADR 0260 §2.6); generic code writes `t.bytes().parseInt<T>()`.
  - `match (v)` with a string pattern in an arm matches `v`'s bytes as a `Slice<u8>` is matched (ADR 0085 §2.7):
    the patterns are byte strings, and a binding arm binds the bytes, a `Slice<u8>`. Inside another pattern, a
    string pattern on a `ByteStringView` payload or field matches its bytes too (`Some("abc")`, §15.2's string
    literal patterns), and `name @ "abc"` there binds the view. A match on a type parameter
    bounded by `TextView` takes no string pattern (N0207): match `t.bytes()`.
- **`TextBuffer`**: `append<N: TextView>(text) -> Result<bool, AllocError>`, `appendLossy<N: TextView>(text) ->
  Result<void, AllocError>`, `bytes()` and `clear()`. A `ByteString`'s `append` takes every byte and answers
  `true`. A `String` holds UTF-8 only: its `append` of text that is not UTF-8 appends nothing and answers `false`,
  as `appendUtf8` does (§23.2). On a concrete `String`, `s.append(t)` with a `StringView`, a literal or a lent
  `String` is the built-in (`Result<void, AllocError>`); with any other `TextView` it is this `append`, answering
  `Result<bool, AllocError>` (ADR 0260 §2.2). `appendLossy` appends the text with U+FFFD for each maximal subpart of an
  ill-formed sequence (as `toUtf8Lossy`), into either buffer.

Diagnostics: none new (N0274 for a `borrow this` method called through a bound at a view, N0267, N0331, N0205,
N0207, N0216, N0248). lib/std's `Check.equalTextOf<E: TextView, A: TextView>` compares two texts of any kinds by
their bytes (ADR 0260 §2.7).

### 22.6 `OsString` and `OsStringView<region r>`: names for the system (ADR 0257)

lib/core's `OsString` (owned, a move type over a `Vector<u8>`) and `OsStringView<region r>` (a Copy view over a
`Slice<r, u8>`) hold **the system's encoding of a name**: a file name, a program's argument, an environment variable.
On POSIX that is the bytes the system calls take and give; on Windows it is WTF-8, the UTF-8 of the UTF-16 units in
which an unpaired surrogate is the three bytes UTF-8 would give its code point (`ED A0 80` to `ED BF BF`), and a pair
is always the four bytes of its code point. UTF-8 text is the same bytes in both. Their fields are private (N0296);
both are `@derive(Equal)`.
- **Not checked when made.** An OS string may hold any bytes on every system. A Windows call refuses bytes that are
  not well-formed WTF-8 with `IoError.InvalidInput` (§26.3), as every system refuses a zero byte.
- **Making one, without a copy:** `OsStringView.fromText(text)`, `fromBytes(bytes)`, `fromByteString(v)`;
  `OsString.fromString(s)`, `fromBytes(v: Vector<u8>)`, `fromByteString(b)` take the buffer. **With one:**
  `OsString.create()`, `fromText(text)`, `copyOf(bytes)`, `o.clone()`, `v.toOsString()`, and
  `OsString.fromWide(units: Slice<u16>)`, the WTF-8 of any UTF-16 units. `o.view()`, `o.bytes()`, `v.bytes()`,
  `v.toByteStringView()` are loans; `o.intoBytes()`, `o.intoByteString()` give the buffer back.
- **To text.** `toUtf8()`: `StringView?` with no copy when the bytes are UTF-8, else `null`; `isUtf8()`.
  `o.intoString()`: `Result<String, OsString>`, no copy either way. `toUtf8Lossy()`: `Result<String, AllocError>`,
  each encoded surrogate one U+FFFD and every other ill-formed sequence as `ByteString.toUtf8Lossy` replaces it (§22.4),
  the same on every system. Nothing converts an OS string to text implicitly.
- **To UTF-16.** `toWide()`: `Result<Vector<u16>?, AllocError>`, the units of well-formed WTF-8, `null` for other
  bytes; `isWtf8()`. With `fromWide`, Windows' conversion, on every system.
- **Bytes.** `length()`, `isEmpty()`; on an `OsString`, each `Result<void, AllocError>` and unchanged on failure,
  `append(name: OsStringView)`, `appendBytes(bytes)`, `appendByte(b)`, and `clear()`.
- **An argument of a text type for an `OsStringView` parameter.** A call argument whose type is `StringView` (a
  literal, a view) or `String` (lent, as for a `StringView` parameter) is accepted for a parameter of type
  `OsStringView`: the checker passes `OsStringView.fromText(argument)`, which copies nothing. So every function that
  takes a name (`Directory.create("out")`, a program's own `fn load(path: OsStringView)`, `o.append("/")`) takes text
  too. Only call arguments convert: `let p: OsStringView = "a";` is N0205, and a `Vector<StringView>` is not a
  `Vector<OsStringView>`.

Diagnostics: none new (N0205, N0270, N0274, N0296).

### 22.7 Unicode's character classes (ADR 0368)
- lib/core's `Unicode` holds static functions of a code point, a `u32` as a character literal and `TextChar.value`
  are, following the Unicode Character Database **17.0.0** (`Unicode.version()` is `"17.0.0"`):
  - `isAlphabetic(c)`: Alphabetic (DerivedCoreProperties.txt);
  - `isNumeric(c)`: the general category Nd, Nl or No (UnicodeData.txt);
  - `isAlphanumeric(c)`: either of the two;
  - `isWhitespace(c)`: White_Space (PropList.txt);
  - `isLowercase(c)`, `isUppercase(c)`: Lowercase and Uppercase (DerivedCoreProperties.txt);
  - `toUppercase(c)`, `toLowercase(c)`: the simple case mapping (UnicodeData.txt's fields 12 and 13), one code point
    for one, or `c` itself where there is none. Mappings to several code points (SpecialCasing.txt, `ß` to `SS`) and
    titlecase are not made.
- These are the definitions of Rust's `char::is_alphabetic`, `is_numeric`, `is_alphanumeric`, `is_whitespace`,
  `is_lowercase` and `is_uppercase`. A value that is not a scalar value (a surrogate, or above U+10FFFF) is in no
  class and maps to itself; nothing panics.
- The tables are lib/core/unicode_tables.cee, which `tools/gen_unicode.py` writes from the UCD's files: a set is one
  `u32` per range of consecutive code points, searched by halves; a mapping is a run of four `u32`s, [first, last,
  delta, stride]. ASCII is answered without them. A program that calls none of these has none of the tables in its
  C. A new version of Unicode is a run of the generator and a new ADR.

Diagnostics: none new.

## 23. `Vector<T, A>` and `String<A>` (M6d)

### 23.1 `Vector<T, A>`
```ceesafe
fn sum(xs: Slice<i32>) -> i32 {
    var total = 0;
    for (x in xs) { total += x; }
    return total;
}

fn main() -> i32 {
    var v = Vector<i32>.create();          // no allocation until the first push
    v.push(1)!;                             // Result<void, AllocError>
    v.push(v.length as i32)!;               // two-phase borrow (B5)
    let r = borrow v[0];
    // v.push(3)!;                          // error[N0240]: `v` is borrowed by `r`
    Console.writeLine(r);
    v.push(3)!;                             // fine: `r` is dead
    Console.writeLine(sum(v));              // a vector argument for a slice parameter
    return 0;
}
```
- `Vector<T, A>` owns a growable, contiguous buffer of `T` values obtained from allocator type `A`
  (H2). `Vector<T>` means `Vector<T, SystemHeap>`. `A` must be an allocator type (N0263). `T` is
  any value type except `void` and scoped types (N0246; references in aggregates are OD-3).
- A vector is a **move type** that needs drop and is never Copy. It is not scoped. Destroying it
  destroys the elements from index 0 upward, then returns the buffer to `A`.
- **Creation** (built-in functions on the type; the type arguments come from the explicit list or,
  without one, from an expected `Vector<T, A>` or `Result<Vector<T, A>, _>`; N0260 otherwise):
  - `Vector<T>.create()`: an empty vector. It allocates nothing;
  - `Vector<T>.withCapacity(n)` (`n: usize`): `Result<Vector<T, A>, AllocError>`, an empty vector
    with room for `n` elements (`n == 0` allocates nothing).
- **Members:**
  - `v.length` and `v.capacity` (`usize`);
  - `v[i]` is element `i`, bounds-checked (panic "index out of bounds"). It is a place, like an
    element of a slice: it can be read (Copy `T`), borrowed (`borrow v[i]`, `borrow mut v[i]`) and
    assigned (`v[i] = x` destroys the old element). Writing needs a mutable vector: a `var`, or
    one reached through `borrow mut`. Moving an element out is rejected (N0251), as for a slice;
  - `v.push(x)`: `Result<void, AllocError>`. It appends `x`, growing the buffer when it is full
    (new capacity: twice the old, at least 4). If the allocation fails, `x` is destroyed, the
    vector is unchanged, and the result is `Err(AllocError.OutOfMemory)`;
  - `v.pop()`: `T?`, the last element moved out, or `null` if the vector is empty;
  - `v.clear()`: destroys every element; the capacity stays;
  - `v.truncate(n)` (M11 G8c, `n: usize`): if `n < v.length`, destroys the elements from index `n` up, lowest
    first, and the length becomes `n`; otherwise nothing changes. The capacity stays;
  - `v.extend(s)` (`s: Slice<T>`), `v.resize(n, fill)` (`n: usize`, `fill: T`) and `v.reserve(extra)` (`extra: usize`),
    ADR 0071 §2.1: `Result<void, AllocError>`. Each grows the buffer at most once (as `push` grows it, to at least
    the length needed) and leaves the vector unchanged if that fails. `extend` appends a copy of `s`; `resize` appends
    copies of `fill` up to length `n`, or truncates to `n`; `reserve` makes room for `extra` more elements and
    changes nothing else. `extend` and `resize` need a Copy `T` (N0259). They take `borrow mut this` and are
    two-phase (B5), so `v.resize(v.length + 1, 0)` is allowed; `v.extend(v.view())` is not (N0241);
  - `v.clone()` (ADR 0108): `Result<Vector<T, A>, AllocError>`, a new vector of the same type, allocator included,
    holding a copy of the elements. `T` must be Copy (N0259, as for `extend`). It takes `borrow this` and leaves `v`
    as it was; the copy is a separate vector with its own buffer. It is `Vector<T, A>.withCapacity(v.length)` and an
    `extend`: one allocation, with the capacity `withCapacity` gives for that length, and none for an empty vector.
    If the allocation fails the result is `Err(AllocError.OutOfMemory)` and nothing was made. It is lib/core's
    VectorCopying<T>;
  - `v.insert(at, x)`: `Result<void, AllocError>`, puts `x` at index `at` and moves the later elements up (`at ==
    length` appends); `v.remove(at)`: `T`, takes the element at `at` out and moves the later ones down;
    `v.swapRemove(at)`: `T`, takes it out and puts the last element in its place (O(1), the order is not kept)
    (ADR 0075 §2.12). The index is checked at the call, `at <= length` for `insert` and `at < length` for the others,
    and panics there ("index out of bounds"). They are lib/core's VectorEditing<T>: the elements move by `swap`, so
    they may be of any type. If `insert` cannot grow the vector, it is unchanged and `x` is destroyed;
  - for a `Vector<u8, A>`, byte order, searching and parsing (§16.6), on its elements;
  - `v.drain()` (ADR 0224): an iterator (§16.4) that moves the elements out first to last, `for (x in v.drain())`.
    It borrows `v` exclusively (`borrow mut this`) until it is dropped, so the vector cannot be used meanwhile
    (N0241). Its `next()` is `T?`, `null` once every element was taken. When the iterator is dropped, the vector
    is empty and keeps its capacity: elements not taken (a loop left with `break` or `return`) are destroyed first
    to last, as `clear` destroys them. It allocates nothing and is O(n) for n elements: the elements are reversed
    once, by swaps, and each `next` pops the last. It is lib/core's VectorDrain<r, T> (VectorDrainFailing,
    VectorDrainSecret for the other allocators; a `SecretHeap` slot is wiped as its element leaves);
  - `v.swap(i, j)`, and the methods taking closures (`sortBy`, `sortStableBy`, `forEach`, `any`, `all`,
    `partitionPoint`, `retain`): §16.5 and §36.4;
  - `v.view()`: the elements as a `Slice<T>`, and `v.viewMut()` as a `SliceMut<T>`;
  - a `Vector<T>` argument for a `Slice<T>` parameter is borrowed as `v.view()`, and `mut v` for a
    `SliceMut<T>` parameter as `v.viewMut()` (like a box's contents, §18.2);
  - `for (x in v)` is `for (x in v.view())` (§16.4).
- **Calls take `this` like methods:** `push`, `pop`, `clear` and `truncate` take `borrow mut this`, and their
  arguments are evaluated before the mutable loan starts (two-phase, B5, `lifetimes.md` §5).
  `length`, `capacity`, `view` and element reads take `borrow this`.
- **Invalidation (H2, acceptance criterion 1 of M6):** an element borrow, a view, or anything
  derived from them is a loan of the vector. While one is live, `push`, `pop`, `clear`, element
  writes, `viewMut`, moving the vector and destroying it are rejected (N0240, N0241, N0243),
  exactly as for a place and its fields. The vector makes **no address-stability promise**:
  growth moves the elements.
- No `==`, no `Copy`.
- **Layout (v0):** `{ T *ptr; usize length; usize capacity }` (24 bytes on a 64-bit target, 12 on a 32-bit one;
  ADR 0192 §2.3). An empty vector's
  pointer is a valid, aligned, never-dereferenced address (not null), so views of it are valid.
  `v.viewMut().ptr` is the buffer's address, also for an empty vector that has capacity (§23.3).

### 23.2 `String<A>`
```ceesafe
fn greet(name: StringView) -> Result<String, AllocError> {
    var s = String.withCapacity(name.length + 7)?;
    s.append("Hello, ")?;
    s.append(name)?;
    return Ok(s);
}

fn main() -> i32 {
    let msg = greet("CeeSafe")!;
    Console.writeLine(msg.view());          // a StringView borrowed from msg
    return 0;
}
```
- `String<A>` owns UTF-8 text in a growable buffer (`String` means `String<SystemHeap>`). It is a
  move type that needs drop, like `Vector<u8, A>`, but a distinct type.
- **UTF-8 invariant:** text only enters a string through `append` of a `StringView` (`String.from` and `clone` are
  an `append`), which is always valid UTF-8 (§22.2), or through `String.fromUtf8`, which checks the bytes first, so a
  string's bytes are always valid UTF-8. Its bytes cannot be
  written: `s[i] = b` is rejected (N0211), and `borrow mut s[i]` and mutable slices of a string
  (N0248).
- **Creation:** `String.create()` (no allocation) and `String.withCapacity(n)`:
  `Result<String<A>, AllocError>`; `String<A>.create()` for another allocator.
  - `String.from(text)` (`text: StringView`, which a string literal, a `String` argument and a slice of either are;
    ADR 0108): `Result<String<A>, AllocError>`, a new string holding a copy of `text`. It is
    `String<A>.withCapacity(text.length)` and an `append`: one allocation, with the capacity `withCapacity` gives for
    that length, and none for an empty text. `A` comes from the written type (`String<A>.from(text)`) or from an
    expected `Result<String<A>, _>`, as for `withCapacity`, and is `SystemHeap` otherwise. Any other number of arguments is N0209.
    It is lib/core's StringCopying.
  - `String.fromUtf8(v)` (`v: Vector<u8, A>`; ADR 0236): `Result<String<A>, Vector<u8, A>>`. It moves `v` and, when its
    bytes are UTF-8 (Table 3-7, as `StringView.fromUtf8` checks), the string takes its buffer, length and capacity: no
    copy, no allocation. Otherwise the result is `Err(v)`, the vector unchanged. A written `String<A>.fromUtf8(v)`
    must be of the vector's allocator (N0205), and an argument that is not a `Vector<u8, A>` is N0205.
- **Members:**
  - `s.clone()` (ADR 0108): `Result<String<A>, AllocError>`, `String<A>.from(s.view())` with the allocator of `s`.
    It takes `borrow this` and leaves `s` as it was;
  - `s.intoBytes()` (ADR 0236): `Vector<u8, A>`. It moves `s` (`this`), and the vector takes its buffer, length and
    capacity: no copy, no allocation, nothing freed. Both calls are lib/core's StringBytes, over the libraries'
    `releaseBuffer` and `adoptBuffer` (§23.3), which a program cannot call on a string (N0200);
  - `s.append(text)` (`text: StringView`): `Result<void, AllocError>`, two-phase like `push`.
    Growth is as for vectors. On failure the string is unchanged;
  - `s.appendNumber(n)` (M11, G4c; `n` of any integer type, or a reference to one): appends `n` in decimal, with a
    `-` before a negative value and no leading zeros or `+`: `0`, `-128`, `18446744073709551615`. A float `n`
    is appended as `Console.write` prints it (§35.7). It is
    `Result<void, AllocError>`, two-phase and unchanged on failure, as for `append`. An integer literal argument has
    its usual default type (§4). Any other argument type is N0207;
  - formatting helpers (lib/core, ADR 0087 §2.9), each `Result<void, AllocError>`: `s.appendHex(n, minWidth, upper)`
    (`n: u64`; at least `minWidth` hexadecimal digits, zeros before them, uppercase when `upper`; no `0x`),
    `s.appendOctal(n)`, `s.appendFixed(f, digits)` (`f: f64`; exactly `digits` digits after the point, none and no
    point for 0, rounded half to even on the exact binary value as Rust's `{:.N}` and C's `%.Nf`; `NaN`, `inf`,
    `-inf`; a negative zero keeps its `-`), and `s.appendPadded(text, width, align, fill)` (`text` in a field of
    `width` Unicode scalar values, `align` a `TextAlign` (`Left`, `Right`, `Center`, whose extra fill goes after),
    `fill` a Unicode scalar value, else a panic). They are lib/core's `AppendFormatted` interface, implemented for
    `Vector<u8>` in lib/core and for `String` in lib/std (hosted), over lib/core's `Formatted`, which allocates nothing
    of its own; `VectorBytes.appendHex(mut v, …)` and the others
    are the same for a byte vector;
  - `s.appendChar(c)` (`c: u32`) and `s.appendUtf8(bytes)` (`bytes: Slice<u8>`) (ADR 0138 §6), each
    `Result<bool, AllocError>`: the character in UTF-8, or the bytes when they are UTF-8 (checked once, with no copy
    first); `false`, appending nothing, for a value that is not a Unicode scalar value or bytes that are not UTF-8.
    They are lib/core's `AppendText` interface, for `Vector<u8>` in lib/core and `String` in lib/std;
  - a `Vector<u8>`'s `v.appendNumber(n)` (`n: i64`) and `v.appendUnsigned(n)` (`n: u64`) (ADR 0237 §2.2), each
    `Result<void, AllocError>`: `n` in decimal, as a `ByteString`'s. They are lib/core's `AppendDecimal` interface;
  - `s.add()` (ADR 0217), on a `String` and on a `Vector<u8>` of the system heap: an appender that holds `s` borrowed
    mutably, lib/std's `TextAppender<r>` or `ByteAppender<r>` (the call `TextAppend.add(mut s)` or
    `ByteAppend.add(mut s)`). Its steps `text(view)`, `char(c)`, `number(n: u64)` (also named `decimal(n)`, as lib/core's
    `TextWriter` names it; ADR 0348), `signed(n: i64)`,
    `hex(n, minWidth, upper)`, `padded(text, width, align, fill)` and `fixed(f, digits)` append as the methods above,
    each returning the appender (`borrow mut`) so the next follows; after a step whose allocation failed the later ones
    append nothing, and `done()` is `Err(AllocError.OutOfMemory)`, else `Ok()`:
    `line.add().text("status ").number(code).done()?`. A statement that starts such a chain and does not reach
    `done()` is warning N0408;
  - `s.clear()`, `s.length` (bytes), `s.capacity`;
  - `s.truncate(length)` and `s.popChar()` (ADR 0426; lib/core's `ShortenText`, for a string of each allocator):
    `truncate` keeps the first `length` bytes (all of them if there are no more) and panics with "string truncated
    not on a character boundary" when `length` falls inside a character's encoding, which `s.canTruncate(length)` tells (ADR 0440 §12); `popChar` removes
    the last character and returns it (`u32?`, null for an empty string). Neither allocates, and the capacity stays;
  - `s.view()`: the text as a `StringView`, a loan of `s`; a `String` argument for a `StringView`
    parameter is borrowed the same way;
  - read-only access as for a view: `s[i]` (`u8`), `s[lo..hi]` (a `StringView`, boundary-checked),
    `s.bytes()`, and the searches, trims, splits and parsers of §16.6;
  - `==` and `!=` between two strings compare their bytes; so do they between a `String` and a `StringView` (ADR
    0251 §2.6, §22.2) or a `ByteStringView` (ADR 0253 §2.6, §22.5), the string's text lent;
  - `<`, `<=`, `>` and `>=` order two strings, or a string and a `StringView`, by their bytes, as on views (§22.2,
    ADR 0383);
  - printing: `Console.writeLine(s)` prints the text of a string, a place or a value. A `String` value that
    is not a place (`make().name`, `a ?? b`, `String.from(t)!`), printed or given for a `StringView` parameter, is
    held to the end of the statement, where it is destroyed, and its text is lent from it (ADR 0115 §2.2).
- Appending a view of the string itself (`s.append(s.view())`) is rejected (N0240): the view is a
  live shared loan of `s` when the call's mutable loan starts.
- **Layout (v0):** as `Vector<u8, A>`.

Diagnostics: none new. The errors reuse N0205, N0207, N0209, N0211, N0240–N0251, N0260 and N0263.

### 23.3 A vector's raw parts and spare capacity (ADR 0090)
```ceesafe
/// Safety: the 3 bytes written are inside the 8 reserved, and `setLength` covers exactly them; the parts given to
/// `fromRaw` are those `intoRaw` returned, once.
fn main() {
    var v = Vector<u8>.create();
    v.reserve(8)!;
    let p = v.viewMut().ptr; // the buffer, also while the vector is empty
    unsafe {
        p.write(1);
        p.add(1).write(2);
        p.add(2).write(3);
        v.setLength(3); // the three bytes are now elements
    }
    let parts = Vector.intoRaw(v); // nothing is freed: the caller owns the buffer
    Console.writeLine(parts.capacity >= 8);
    let back: Vector<u8> = unsafe { Vector.fromRaw(parts.pointer, parts.length, parts.capacity) };
    Console.writeLine(back[2]);
}
```
- **`VectorParts<T>`** (lib/core) is what a vector is made of: `pointer: *mut T`, `length: usize`,
  `capacity: usize`. `pointer` is null when `capacity` is 0. It is an ordinary struct, not `@repr(C)` (a generic
  struct cannot be, N0290): an export passes the three values separately.
- **`Vector.intoRaw(v)`** consumes `v: Vector<T, A>` and returns `VectorParts<T>`. Nothing is dropped or freed: the
  caller owns the buffer and its first `length` elements, and leaks them unless it gives them back. It is safe, as
  `Box.intoRaw` is (§34.2). A vector that never allocated gives a null `pointer` and capacity 0.
- **`Vector.fromRaw(pointer, length, capacity)`** (unsafe, §27.3) makes a vector again. The vector type, allocator
  included, is the written one (`Vector<u8>.fromRaw(…)`) or the expected one; without either it is N0205. Contract:
  the three values came from `Vector.intoRaw` of a vector of exactly that type, with `length` changed only to a value
  at most `capacity` below which every element is initialised, and are given back once. A `capacity` of 0 gives the
  empty vector, whatever `pointer` and `length` are.
- **`v.setLength(n)`** (unsafe, `borrow mut this`, two-phase like `resize`) sets the length without touching the
  elements. Contract: every element below `n` is initialised, and the vector has not grown since they were written.
  Elements at `n` and above are forgotten, not dropped. `n > v.capacity` panics ("index out of bounds") in every
  build.
  - **Spare capacity does not survive a growth.** What is written above the length is lost when `push`, `reserve` or
    another growth moves the buffer (the interpreter's growth copies only the elements). The order is `reserve`,
    write, `setLength`, with no growth between the last two.
  - In generic code, where the element type is a type parameter, a pointer taken from a view keeps the vector
    borrowed while it is used (N0241 at `setLength`): use it before `setLength`, or convert it (`as usize`) first.
    With a concrete element type the pointer holds no loan.
- **`Vector.intoForeign(v)`** and **`Vector.fromForeign(pointer, length, capacity)`** (both unsafe) are `intoRaw`
  and `fromRaw` for a buffer that changes sides for good in a host program (§28.6): `intoForeign` for one the host
  adopts and frees with its own allocator, `fromForeign` for a block the host allocated and gives up, which CeeSafe
  then grows and frees.
  - `T` must be Copy (N0259): the pair is for buffers of plain values. A value with drop glue comes back through an
    export instead.
  - `intoForeign` is unsafe although it frees nothing: it takes the block out of the allocation report
    (`memory-model.md` §3.2), so in safe code it would hide a leak. Its `Safety:` line names the host that frees the
    block.
  - The pairs do not mix: parts from `intoForeign` are not valid for `fromRaw`, and parts from `intoRaw` are not the
    host's to free.
  - The contract with the host is §28.6's.
- None of these has an effect or allocates. All work for both of a vector's allocators, and in the interpreter as in
  C. `intoRaw` and the `from` functions expose an address (`memory-model.md` §5.1 rule 1c).
- A type written on an `into` call (`Vector<u8>.intoRaw(v)`) must be the argument's type (N0205).
- **Lowering:** the functions are lib/core's `VectorRaw<T>` and `VectorForeign<T: Copy>`, over two built-ins that
  only the libraries may call: `releaseBuffer(foreign)` makes a vector the empty one without freeing its buffer or
  dropping its elements, and `adoptBuffer(pointer, length, capacity, foreign)` gives an empty vector a buffer. A
  program that names the two structs itself is held to the same rules: their `from` functions and `intoForeign` are
  `unsafe fn`, and `VectorForeign`'s bound rejects an element type that is not Copy (N0268).

Diagnostics: none new. N0280 (outside an unsafe context), N0205 (the vector type of a `from` call is unknown;
`intoRaw` or `intoForeign` of something that is not a vector, or of a vector that is not of the written type), N0209,
N0259 (a Foreign call with an element type that is not Copy).

## 24. `SlotMap<T, A>`, `Handle<T>` and `StableVector<T, A>` (M6e)

### 24.1 `SlotMap<T, A>` and `Handle<T>`
```ceesafe
struct Node { value: i32; next: Handle<Node>?; }

fn main() {
    var nodes = SlotMap<Node>.create();
    let a = nodes.insert(Node { value: 1, next: null })!;
    let b = nodes.insert(Node { value: 2, next: a })!;   // a handle is a plain value, not a loan
    match (nodes.get(b)) {
        Some(node) => { Console.writeLine(node.value); }
        null => { }
    }
    let removed = nodes.remove(a);                       // `a` is now stale
    Console.writeLine(nodes.get(a) == null);              // true: generation mismatch
}
```
- `SlotMap<T, A>` owns values of `T` in reusable slots from allocator type `A` (`SlotMap<T>` means
  `SlotMap<T, SystemHeap>`; N0263). `T` is any value type except `void` and scoped types (N0246).
  A slot map is a move type that needs drop, and is not scoped. Destroying it destroys the values
  it holds, then frees its storage.
- `Handle<T>` names one inserted value: a slot index and the slot's generation. It is a **Copy
  value, not a loan**: it can be stored in structs, vectors and other slot maps (unlike a
  reference, E3), and it outlives inserts, removals and moves of the map. `==` and `!=` compare
  handles. Handles are only made by `insert`.
- **Operations:**
  - `SlotMap<T>.create()`: an empty map; it allocates nothing (type arguments as for vectors,
    §23.1);
  - `m.insert(v)`: `Result<Handle<T>, AllocError>`, taking `borrow mut this` (two-phase, B5). If the
    storage cannot grow, `v` is destroyed and the result is `Err(AllocError.OutOfMemory)`;
  - `m.get(h)`: `borrow T?` (a loan of `m`), `null` if `h` does not name a live value;
  - `m.getMut(h)`: `borrow mut T?` (a mutable loan of `m`; needs a mutable map);
  - `m.remove(h)`: `T?`, the value moved out (or `null`), taking `borrow mut this`;
  - `m.contains(h)`: `bool`; `m.length`: the number of live values (`usize`).
- **Validation:** every access compares the handle's generation with the slot's. A removed value's
  handles never match again: a slot's generation changes on every insert and removal, and a slot
  whose generation would wrap around is retired instead of reused. A handle used with another map
  of the same `T` is memory-safe: it yields that map's value in that slot, or `null` (a logic
  error, as with any index).
- **Invalidation:** references from `get`/`getMut` are loans of the map, so `insert` and `remove`
  are rejected while one is live (N0241). The map may reallocate its slots: it promises stable
  **identity** (handles), not stable addresses.
- **Layout (v0):** `{ slot *ptr; u64 length; u64 capacity; u64 count; u32 free }` (40 bytes), each
  slot `{ u32 generation; u32 nextFree; T value }`; `Handle<T>` is `{ u32 index; u32 generation }`.

### 24.2 `StableVector<T, A>`
```ceesafe
fn main() {
    let names = StableVector<i32>.create();   // `let`: push needs only `borrow this`
    names.push(10)!;
    let first = borrow names[0];
    names.push(20)!;                           // fine: elements never move
    Console.writeLine(first);
}
```
- `StableVector<T, A>` is a **grow-only** sequence whose elements never move (`memory-model.md` §4):
  it allocates chunks of 8, 16, 32, … elements and never reallocates them. Ownership, element
  types, `create()` and destruction are as for `Vector` (§23.1).
- `sv.push(x)`: `Result<usize, AllocError>` (the new element's index). It takes **`borrow this`**:
  appending changes only the length and the chunk table, never an existing element, so element
  borrows stay valid across it (interior mutability; like region allocation, §19.2). On failure
  `x` is destroyed and the vector is unchanged.
- `sv.length` (`usize`) and `sv[i]` (a bounds-checked place, as for vectors: read, `borrow`,
  `borrow mut` and assignment, the last two needing a mutable vector).
- No `pop`, `clear`, views or `for` (the elements are not contiguous): iterate with
  `for (i in 0..sv.length)`. A `borrow mut sv[i]` is a mutable loan of `sv`, so `push` is rejected
  while one is live (N0241).
- `Send` with a `Send` element, but never `Share` (§38.1): one shared `StableVector` cannot be pushed to from two
  threads. Share it behind a `Mutex`. **Layout (v0):** `{ void *chunks[32]; u64 length }` (264
  bytes); element `i` is in chunk `⌊log2(i + 8)⌋ − 3`. At most `8 · (2³² − 1)` elements; beyond that
  `push` fails with `OutOfMemory`.

Diagnostics: none new. The errors reuse N0205, N0209, N0240–N0251, N0260 and N0263.

### 24.3 `HashMap<K, V>` (lib/std, ADR 0052)

- **Keys.** `K: HashKey<K>`, a lib/std interface: `hash(borrow this, h: borrow mut Hasher)` feeds what identifies the
  key, and `sameAs(borrow this, other: borrow K)` compares two keys. lib/std implements it for the integer types,
  `bool`, `String` and `Vector<u8>`; a program implements it for its own types, or derives it (`@derive(Equal,
  HashKey)`, §28.7, through `deriveHash<K: HashKey<K>>(key: borrow K, h: borrow mut Hasher)`). A key type without it
  is N0268.
- **The hash.** `Hasher` is SipHash-1-3 keyed by 128 bits. `HashMap.create()` uses a key read once per process from the
  system's random source (`getrandom`, `arc4random_buf`, `rand_s`; fixed in the interpreter and CosmoOS userland), so
  colliding keys cannot be chosen against a map. `HashMap.withSeed(k0, k1)` fixes the key.
- **Operations:**
  - `put(key, value)`: `Result<V?, AllocError>`, the old value if the key was there;
  - `get(borrow key)`, `getMut`: an optional reference;
  - `contains`, `remove(borrow key)` (`V?`), `clear`, `length()`;
  - `keyAt(i)` and `valueAt(i)` for `i` in `0..length()`.
- **Order.** Iteration is in insertion order, except that a removal moves the last entry into the removed one's place.
  So the order never depends on the hash or its key, and a program's output is the same everywhere.
- **Failure.** Only `put` allocates. A failed `put` leaves the map as it was (docs/limits.md §2): a new entry's table
  grows first, and a replaced value goes in at the end before it is swapped into place.
- **Methods of `String` and `Vector`.** A call naming no built-in method reaches an impl's method (ADR 0052 §3.3), so
  `impl I for String` is usable.
- **The allocator.** The system heap.

## 25. Region parameters (M6x; OD-3, ADR 0006)

```ceesafe
enum Kind { Word, Number }
struct Token<region src> { kind: Kind; text: StringView<src>; }

struct Lexer<region src> { input: StringView<src>; position: usize; }

fn next<region src>(lexer: borrow mut Lexer<src>) -> Token<src>? { … }   // the token views the input

fn split<region r>(line: StringView<r>) -> Result<Vector<StringView<r>>, AllocError> { … }
```

### 25.1 Declaring regions
- Structs, enums and functions may declare **region parameters** before their type parameters:
  `struct Lexer<region src, T>`, `fn f<region a, region b, T>(…)`. In a parameter list, `region`
  followed by a name declares a region; `region` alone is still an ordinary name.
- A method may use its struct's regions. `static` is the built-in region of static data (string
  literals); it outlives everything.
- A method of a struct or of an inherent impl may also declare regions of its own (ADR 0074 §2.4), as a free function
  does: `fn first<region a>(borrow this, other: borrow(a) Vector<u8>) -> Slice<a, u8>`. Its region names may not
  repeat the struct's or the impl's (N0202). An interface's methods may too, and an impl's method then declares as
  many, matched by position (§21.1, ADR 0427; N0216 until then).
- An interface may declare region parameters (§21.1, ADR 0427).
- A region parameter may have **bounds**, other region parameters in scope: `fn pick<region a, region b: a>(…)`
  says that `b` outlives `a` (§25.8, ADR 0134).

### 25.2 Region arguments
- A type with region parameters takes region arguments first, then its type arguments:
  `Token<src>`, `Pair<r, i32>`. The built-in scoped types take one region optionally:
  `StringView<r>`, `Slice<r, T>`, `SliceMut<r, T>`, and references `borrow(r) T`,
  `borrow mut(r) T`.
- Region arguments may be **omitted** (all of them, never some): in function bodies they are
  inferred, in signatures elided (§25.6), and in fields they are simply not checked (regions are
  erased, §25.5).
- A written region must be in scope: a region parameter of the enclosing item or function, or
  `static`. In a function's result, `borrow(p)` may also name a parameter, as in v0 (§13.5).
  Otherwise, or with the wrong number of arguments: N0273. `static` in a parameter's type is N0273 too (§25.6, ADR
  0068).

### 25.3 Scoped types
A type is **scoped** (§19.1) iff it is a reference, slice or `StringView`, a scoped region value,
a `PoolBox`, an optional or result with a scoped part, a struct or enum that declares region
parameters, an instance of a generic struct or enum with a scoped type argument, or a `Vector`,
`StableVector` or `SlotMap` with a scoped element. `Handle<T>` is not scoped (it holds no loan).

A struct or enum with region parameters implements an interface as `impl<region r> I for S<r> { … }` (ADR 0054): the
impl's region names are in scope in its target and in its methods' signatures and bodies, as a struct's are in its own
methods. Such an impl's methods declare regions of their own as the interface's methods do (§21.1, ADR 0427). Such a
type satisfies bounds (`fn f<B: Body>(b: borrow mut B)`) and is used statically; it does not coerce to `dyn I`
(§37.2).

### 25.4 Where scoped values may be stored
- **Fields and payloads:** a struct field or enum payload may have a scoped type only if the
  struct or enum declares at least one region parameter, or the type is a type parameter (its
  instances are scoped then, §25.3). Otherwise: N0270.
- **Generic instances:** a user generic type or function may be instantiated with scoped type
  arguments. If the generic needs an unscoped type there (it boxes `T`, makes an array of `T`, takes a
  `borrow T`, which for a view would be a reference to a reference, N0246, …), the instantiation is rejected where
  it is written: N0274. Its message names the instance's first error, since that may be another fault of the body (a
  lossy `as`), and a library's generic reports none of its own. A generic that takes its `T: Copy` by value accepts
  a view.
- **Collections:** `Vector`, `StableVector` and `SlotMap` elements may be scoped; so may the value
  passed to a region's `alloc`, except a bare reference (N0264: region memory holds values).
- **Assignment:** assigning to a reference *local* still writes through it (§13.3). Assigning to a
  field or element of reference type replaces the reference stored there (`token.text = view`).
- **Arrays and slices** (ADR 0064 §2): their elements may be scoped values that are Copy: views (`StringView`,
  `Slice<T>`) and structs or enums holding them, but not bare `borrow T` references. All elements share the element
  type's regions, so `[StringView<r>; N]` and `Slice<a, StringView<r>>` hold loans of `r`. An array of scoped
  elements is itself scoped, like a `Vector` of them (§19.1): its loans are checked as a whole, as its places are
  (§16.3). A slice's elements live at least as long as the slice, as a Vector's view's do.
- **Still rejected (N0246):** `Box`, `Pool`, statics, constants other than views (§10), `borrow T` array and slice
  elements, and written references to references. **Region values and pool boxes** (`FixedBufferAllocator`,
  `ScratchFrame`, `PoolBox<T>`) stay out of every place this section opens up (fields, payloads,
  collection elements, type arguments of user types): they must stay pinned or LIFO in locals.

### 25.5 Regions are erased
Regions do not change types: `Token<a>` and `Token<b>` are the same type, and a value's loans are
one set (ADR 0006). Region arguments matter only for the checks of §25.2–§25.4 and for signatures.

### 25.6 Signatures: flows
Each parameter and the result of a function have **flow names**:
- the regions written in their types; `borrow(p)` in the result contributes `p`'s flow names;
- the type parameters their types mention, a projection `P.Item` (§21.1) counting as `P`, **but not one whose
  bounds include `Send` or `Share`** (ADR 0168): a value of such a type holds no loan (§25.7 rule 5, by the same
  test), so nothing travels under its name. `interface Handler<S: Send + Share>` so lets a function that is handed
  a `borrow mut Context<S>` pass it to a handler: the receiver and the context share no name. The bound is the
  declaration's: for an interface's method, the interface's; and, for each of those,
  the type parameters that its bounds' arguments mention (ADR 0131): under `S: Source<T>` a parameter of type `S`
  has the name `T` too, since an `S` gives a `T` that holds what it holds. So `fn drain<T, S: Source<T>>(s: S) -> T`
  has the flow result ← `s`;
- for a method of an interface, whatever it is declared for (a bound's type parameter, `Self`, a `dyn` type, the
  type that inherits a default): the receiver has the interface's type parameters, its regions (ADR 0427) and
  `Self`, as a struct's method's receiver has the struct's (and under a bound `V: Modified<r>`, a parameter of type
  `V` has the region `r`), and `Self` in a parameter or the result has the interface's parameters
  (ADR 0131). So `fn get(borrow this) -> T` in `interface Source<T>` has a deep result of `this` (below), and
  `fn put(borrow mut this, v: T)` the flow `this` ← `v`;
- for a function type (`fn(StringView) -> U`, a `borrow fn`, a closure's type): the names of its result's type. A
  function value gives its result, so a parameter `f: fn(StringView) -> U` flows to a result `U` (ADR 0131); a
  `borrow fn` then is a deep source: its result holds what the closure's captures hold. Through a `borrow mut fn`
  nothing is stored: it is no target of flows;
- **lent regions** (ADR 0357 §2.6): a region parameter of a struct that some field's type names, and that every
  field's type that names it names only in the parameter types of function or closure types
  (`content: borrow mut(r) fn(borrow mut Frame<f>)` lends `f`), or as a region another struct lends, is **lent**. A
  value of the struct holds no loan under it: a closure's loans are its environment's, under the closure reference's
  own region, and a call through a function type stores nothing between its arguments (§36.1). So a lent region is no
  flow name of a parameter, receiver or result of the struct's type, nor of `Self` in the struct's functions. A region
  named in a function type's result, or by a field anywhere else, is not lent. An enum lends a region in the same
  way, when some variant's payload names it and every payload that does names it only there (ADR 0424):
  `enum Content<region r, region u> { Block(borrow mut(r) fn(borrow mut Ui<u>)), Empty }` lends `u`, and a struct
  field of type `Content<r, u>` names `u` as a region that another type lends. **A region that no field names is not
  lent** (ADR 0465): it is a region of the type as any other, and so a flow name. A field may omit its region and is
  then not checked (§25.2), so `struct Mark<region u> { id: i32; label: StringView; }` may hold a view that only `u`
  can name: `fn label<region u>(m: Mark<u>) -> StringView<u> => m.label;` has the flow it is written with. So has a
  type that holds nothing and names the region of the family it belongs to (`struct Shape<region r> { kind: i32; }`
  as a payload of `enum One<region r>`): `fn boxed(this) -> One<r> => One.Shape(this);` checks.
  **A type that lends every region it declares, and holds nothing else that may hold a loan, holds no loan**
  (ADR 0467): a struct or an enum that declares at least one region, lends each of them, and whose every field's or
  payload's type is one that is not scoped or one that holds no loan by this rule; and `T?`, `Result<T, E>`, an
  array, a `Vector` and a `StableVector` of what holds none. A plain function
  value is a code address (§36.1), so `struct Cb<region r> { run: fn(borrow mut Frame<r>); }` has no reference in it
  at any depth, and `r` says only what `run` may be called with. A value of such a type is to the borrow checker
  what a `usize` is: a parameter of the type has no elided name and is no source of a result, a result of the type
  has no sources, and storing one is no flow, so `fn put<region r>(c: Cb<r>, out: borrow mut Vector<One<r>>)` may
  push `One.Action(c)`. The type is still scoped (§25.3). A field that omits its region is a scoped type, a closure
  reference is a loan, and a region that no field names is not lent: a type with any of these may hold a loan as
  before, and so may, in generic code, one that mentions a type parameter (§25.7 rule 5). A type of this kind does
  not keep what a function made it from borrowed: a token that must do that declares a region that no field names;
- `Self` in a struct's or an enum's own function has the type's parameters and regions (less those it lends);
- for what a `borrow dyn I<T>` or `borrow mut dyn I<T>` refers to: the names of `I`'s arguments, since it may be a
  scoped implementation (§37.2). An owned `dyn` value (`Box<dyn I<T>>`) and a `dyn I + Send` have none;
- for a parameter of scoped type without written regions: a fresh name of its own (elision);
- for a result of scoped type without written regions: the flow names of the single scoped
  parameter (v0 elision). With several scoped parameters and none written: in a method whose receiver is one of
  them, the receiver's (ADR 0160 §2: `fn find(borrow this, name: StringView) -> Slice<u8>?` borrows from `this`, and
  is tied to it as by `borrow(this)`, not a deep result), unless the result's written type names a type parameter;
  otherwise N0245 (as in v0). Where the result is no reference itself but holds one (`Result<Slice<u8>, E>`, an
  optional of a view), a source list `borrow(a) T` would make the whole result a reference, so N0245's message names
  a region parameter instead: `fn f<region r>(a: Slice<r, u8>, b: Slice<u8>) -> Result<Slice<r, u8>, E>`; so does
  the N0245 of a method whose result borrows from a parameter other than the receiver (ADR 0228 §2.2). **With no
  scoped parameter** (ADR 0253 §2.3), the single parameter whose type is a type parameter that may hold loans (one
  not bounded by `Send` or `Share`) is the source, so `fn bytes(this) -> Slice<u8>` in an interface and `fn raw<T:
  TextView>(t: T) -> Slice<u8>` borrow what `this` or `t` holds, as for a view; an instance at an unscoped type has
  a result that borrows from nothing it is given. **In an instance**, a parameter scoped only by its type argument
  (`n: N` at `N = StringView`) is no candidate for this elision when the result's written type names a type
  parameter: the declaration's flows already give the result's sources (`fn mk<T, N>(t: T, n: N) -> Pair<T, N>` at
  two views). Otherwise a function with no scoped parameter that returns a slice is told to return a `static`
  table as `Slice<static, T>`.
- for a result `borrow T` or `borrow mut T` (or an optional of one) with no sources or regions written on the
  reference itself, whose pointee names regions (`-> borrow HeaderList<r>`): the reference's own region is elided
  as above, when there is a single scoped parameter. So the result is tied to that parameter, and is not a deep
  result of it (B18). With several scoped parameters it is not elided: write `borrow(p)`.
- for a result whose written regions are all `static` (`StringView<static>`, `Slice<static, T>`, `S<static>`,
  `borrow(static) T`, or an optional or array of one): none, and no elision (ADR 0068). It borrows from no
  parameter, so the body may return only static data (N0245 for a parameter's loan, N0244 for a local's), and a
  caller treats the result as static data: it outlives the arguments and may be stored in a static (§39.3).

`static` is never a flow name. It is written only in results and bodies: in a parameter's type (a function's, a
method's or an interface method's) it is N0273 (ADR 0068), since a call does not check that an argument is static
data, and through a function value, a `dyn` method or a bound it could not. A string literal still passes to a
parameter without `static`. A function's **flows** are then:
- **result ← parameter `i`** iff they share a flow name: the result may carry `i`'s loans (this
  generalises v0's return sources, §13.5);
- **deep results** (ADR 0074 §2.4). A reference parameter `i` that is not a view (`borrow T`, `borrow mut T`, the
  receiver included) has an **outer** name of its own: its elided name, or the regions written on the reference
  (`borrow(a) T`). A result that shares a flow name with `i` but names none of `i`'s outer names, and is not tied to
  `i` by elision or `borrow(i)`, is a **deep** result of `i`: it names only regions that `i`'s referent holds
  (`fn token(borrow mut this) -> Slice<r, u8>` in `struct Lexer<region r>`). A result whose type is a type parameter
  (`fn take<T>(v: borrow mut Vector<T>) -> T`) is a deep result of each reference parameter it would be tied to by
  elision, since `T` cannot name a reference's elided region (ADR 0075 §8). It carries the referent's loans, not the
  loan of `i` itself:
  - **callee:** a deep result may carry what the referent holds (a copy of a view field, a slice of one, a borrow
    through a reference stored in it), but not a loan of the referent's own storage, a place reached through `i`
    without passing a shared reference on the way (`this.buf[0..2]` for a `buf: [u8; 4]`), nor `i` itself: N0245. A
    `borrow mut` or `SliceMut` stored in the referent is no such reference: what it refers to may be reborrowed only
    for as long as the place that holds it is lent, so `fn peek(borrow this) -> borrow(r) T => this.list` for a
    `list: borrow mut(r) T` is N0245 (else `list` could be changed through `i` while the result reads it). Such a
    function names `i`'s own region instead (`-> Slice<u8>`, `-> borrow T`, elided);
  - **caller:** for a deep result, an argument `borrow p` contributes `p`'s loans (what `p` holds), not the new loan
    of `p`; a reference parameter passed on contributes what it refers to. So `let t = lexer.token();
    lexer.skipSpace();` is accepted, and `t` is tied to the text the lexer views. An argument that holds the
    result of a call `f(a)` whose result passes through `a` contributes what `a` would as that argument (B18): a
    `borrow T` result tied to one reference parameter alone, whose pointee names only regions that parameter's
    referent holds (none of its own). So `o.inner().first()` with `inner(borrow this) -> borrow Inner<r>` is tied to
    `r`, not to `o`. A pointee that names no region but may hold loans (`-> borrow Inner`) is not followed.
- **what a function value may be given** (ADR 0131). A function that takes a function value whose result may hold
  a loan (`f: fn(StringView) -> U`, with `U` not Send or Share; not a `dyn fn`, whose result borrows from nothing
  it is given, §36.5) can hand it anything it was given and return what comes back. Its result therefore may
  borrow from **every scoped parameter**, as a scoped result of a function with one scoped parameter does by
  elision, and not as a deep result: `fn apply<U>(o: borrow Owner, f: fn(StringView) -> U) -> U =>
  f(o.text.view())` checks, and `apply(owner, same)` is a borrow of `owner` for a generic caller as for a concrete
  one. Without such a parameter a result flows only from the parameters it shares a name with:
  `fn make<S: Build<StringView>>(hint: StringView) -> S => S.build(hint)` is N0245 in its body, and is written
  `fn make<T, S: Build<T>>(hint: T) -> S`, where the bound gives `hint` the result's name;
- **through a stored value** (ADR 0131): where the result flows from parameter `i` and parameter `j` flows into `i`
  (next), the result flows from `j` too. The checker keeps one loan set for what a reference refers to, so the old
  value that `fn put(borrow mut this, key: K, value: V) -> V?` takes out of a map holds what `key` put in;
- **parameter `i` ← parameter `j`**, for `i` of type `borrow mut T` whose `T` shares a flow name
  with `j`: the callee may store `j`'s loans into what `i` refers to. A `SliceMut<T>` is such a parameter too, for what
  the built-ins `fill`, `copyFrom`, `swap`, `replace`, `extend` and `resize` store in it, and a call of a function with
  such a parameter (ADR 0462 §2.1): `fn fillAll<T: Copy>(d: SliceMut<T>, v: T) { d.fill(v); }`. An assignment to an
  element (`d[0] = v`) and a `push` into one are N0272 there whatever the signature says. A `borrow mut dyn I` is such a parameter
  whatever `I` is: its referent may be a scoped implementation (§37.2).
  A flow that only a bound gives (`it: borrow mut I` into `out: borrow mut Vector<T>` under `I: Stream<T>`: the two
  share `T` through the bound alone) is a **deep flow** when `j` is a reference that is not a view (ADR 0131): the
  callee may store what `j`'s referent holds, never a loan of `j` itself nor of its referent's own storage (N0272),
  and at a call the argument contributes what it refers to holds, as for a deep result. So after
  `collect(mut words, mut all)` the vector holds what the iterator's text is borrowed from, and neither argument
  stays borrowed.
  So is a flow whose shared names are all written inside `j`'s referent (ADR 0252 §8): `key: borrow K` into a
  receiver that holds `K` stores a `K` read through `key`, so `m.getMut(1i64)` holds no loan of the temporary key.
  Only `j`'s own region, elided or written on the reference (`borrow(r) T`), makes a flow carry the loan of `j`.

A region's **bound** adds flows (§25.8, ADR 0134): where `region b: a` is in scope, a result or a store target
that names `a` is read, in every rule above, as naming `b` too. A store target is a `borrow mut` parameter, as
above: a bound makes nothing else one (ADR 0134 §10).

A v0 signature (no regions) has exactly its v0 return sources and no parameter flows.

**The flows are the declaration's** (ADR 0131 §2.9). A function's flows are computed once, for its declaration,
with every type parameter in scope opaque. Every instance of it has at least those: an instance of a generic
function or method, a generic struct's or enum's method for an instance of the type, an interface's method for a
bound, for a `dyn` type and for the type that inherits a default, an instance of a generic impl's method. An
instance's own signature may add flows (a parameter that its type argument makes scoped; elision where its result
is scoped) and never removes one: a generic body is checked once with the declaration's flows (§20.3), and its
callers use the instance's. Two things cannot lose a loan and are per instance: a result whose instance type can
hold no loan has no sources, and a `borrow mut` parameter whose instance referent can hold none is no target. An
impl's method's declaration flows are those narrowed to its interface's (§21.1). ceesafec checks this of itself
after the declarations: a function that lacks a flow of its declaration is N0216.

### 25.7 Borrow checking (`lifetimes.md` §3)
With one loan set per value:
1. Writing a scoped value into a place of a local (a field, an element, a payload) adds its
   loans to that local.
2. Writing it through a reference adds its loans to the reference and to what the reference was
   borrowed from, followed back through reborrows, calls (by their result flows) and region
   allocation. If that reaches a `borrow mut` parameter `p` of the current function, the value's
   loans must all come from parameters that flow into `p` (§25.6): otherwise N0272. What `p`'s own referent held (its
   deep loans, not the loan of `p` itself) may always go back into it (ADR 0075 §8): `let x = take(mut this.a);
   this.b.push(x)!;`.
   Only mutable borrows are followed back (and shared ones for a write a shared reference allows, a `StableVector`'s
   `push`): a value reached through a shared reference, a view or a slice (`p.text.view()`) only reads what `p`
   refers to, so a local it is stored into is not what `p` refers to. So a closure's body may keep a view of a
   capture in a vector of its own (`views.push(text.view())`, its environment being the `borrow mut` parameter);
   storing that view into the environment, into another capture, or into either through a local, is N0272.
3. **A built-in that writes stores what it is given through its receiver** (rule 2, ADR 0462 §2.1): `push`, `insert`,
   `append`, `resize` and `fill` their argument; `extend` and `copyFrom` what the slice they are given holds, not the
   loan of the slice itself; `swap` what each place holds, into the other; and `replace`, with `o.take()` and the other
   ways to take a value out of its place, the new value into the place, its result carrying what the place held.
   It writes the place its receiver names and nothing beyond, so `old.push(v)` for an `old` taken out of `p.list` is no
   store into `p`. (For `push`, `insert` and `append` that holds where the local of the collection holds nothing but
   views; where it also holds a `borrow mut`, a `SliceMut`, a `StableVector` or a value of a type parameter's type, the
   store counts for all that these refer to.) A value that is made of nothing but text views and scalars wider than a byte,
   in structs without a `drop`, enums, arrays or lists, brings no loan of storage made of the same, which owns no text that it
   could be a view of. So `keep.extend(s)` does not
   borrow the list that `s` is a slice of, whichever that is. `push`, `insert` and `append` do not use this. Which local holds what is not told apart by time: a list that gets a
   view after a `swap` with it counts as having it at the `swap`.
4. At a call, an argument that flows into a `borrow mut` parameter, or into a `SliceMut` one, adds its loans to what
   that argument refers to.
   A value carries loans only if its type can hold one (a scoped type, or rule 5's, and not a type that holds no
   loan, §25.6, ADR 0467): a `bool` or a `usize` read
   through a reference, `entry.flag`, is a copy that lends nothing wherever it is written, so
   `return Lease { owner: owner, flag: entry.flag };` borrows from `owner` alone, as it does when the field is read
   into a local first.
5. In generic code, values whose type mentions a type parameter carry loans like scoped values, unless it mentions
   it only inside a `dyn` type (an interface's arguments, a `dyn fn`'s signature): a `dyn` value carries no loans of
   its own (§37.2), so `Box<dyn Handler<S>>` is stored where `S` is a type parameter as it is for a concrete `S`.
   Nor does a type parameter bounded by `Send` or `Share` bring a loan: no scoped type is Send (§38.1), so a value of
   type `T` under `T: Send` holds none, and a closure may return one it captured (§36.2), as in
   `fn through<T: Send>(value: T) -> T => Thread.spawn(move () => value)!.join()`. A `T` with other bounds only,
   `Copy` included, may be a reference.
   **Such a value is followed exactly as a scoped value is** (ADR 0131), through every copy, move, aggregate,
   payload and call: nothing about its loans is taken from its type. A call may make one from anything it is given
   (`S.build(text.view())` under `S: Build<StringView>`; `f(o.text.view())` for an `f: fn(StringView) -> U`), so:
   - a call's result carries the loans its callee's flows give it (§25.6), whatever the result's type; a call
     through a function value gives its result the loans of every argument; a call of a closure, those and what
     the closure's captures hold (§36.2);
   - a built-in that gives a value of such a type (an element, a payload, what `pop`, an index or a pointer reads)
     gives what its operand holds, not a borrow of the operand's own storage, since such a value is not a reference,
     slice or view into it;
   - returning the value is checked as a scoped result is (N0244 for a loan of a local, N0245 for a parameter that
     the result does not flow from), and storing it through a parameter as a scoped value is (N0272).

   Where one of these refuses a value of a type parameter's type, the message says how the program tells that the
   parameter is no reference: "if 'T' never holds one, bound it: 'T: Send'". A raw pointer is no loan (§27.1):
   `*mut T` carries none, and what is read through it is `unsafe` code's to answer for.
6. Destroying a value that is scoped and needs drop is a use of its loans: its `drop` may read
   them, so they must still be live (N0243 otherwise). So it is for a value with such a part: a field, an
   array's or a vector's element. In generic code a value of a type parameter's type counts as one, unless the
   parameter's bound says that it holds no loan (`T: Send`). The end of the storage of a local that is certainly not
   initialised there (never assigned on any path to it, moved out of, or ended already: the move analysis's init
   states, `ownership.md` §4) destroys nothing and is no use (ADR 0160 §3): `let held = lease(owner)?;` in a loop
   does not keep the last turn's loan of `owner` live through the path where `?` returns.
7. **What a function stores through what its parameters hold** (ADR 0464). A value may hold a **handle**, through which
   something can be stored: a `borrow mut`, a `SliceMut`, a lent `StableVector`, or a lent `dyn`. A signature says nothing of
   a store through a handle inside a parameter, nor of one through a parameter that is a lent `StableVector`, so the compiler
   works it out from the body: does it store views that a parameter holds, handles that it holds, or views of what those
   refer to, and through which parameter's handles? What a function calls counts as its own.
   - **At a call** those loans of the arguments are added to what the handles refer to, as in rule 4:
     `struct Two<region r> { out: borrow mut(r) Vector<StringView<r>>; text: StringView<r>; }` and
     `fn join(t: Two) { t.out.push(t.text)!; }` make `join(Two { out: borrow mut keep, text: s.view() })` a loan of `s` in
     `keep`. Which handle was stored through which is not told apart. A view got through a handle that a value holds is a loan of that
     value too: it may end, but not change or move, while the view is held.
   - **An arena** (`Arena.alloc`) holds what is put in it, and what it gives holds that too.
   - **A closure** does so where it is made, for its captures; **a `dyn`** where a value becomes one, for all methods of the
     interface; a **`drop`** where the value ends. A closure's captures are one parameter here, its environment: a store of one
     capture through another goes through every capture that can hold it (ADR 0464 §10). A store of a function whose body
     has an error already is not applied at its callers.
   - **A call through a closure that the function made** is a call of its body too (ADR 0471 §2.2): the loans of the closure
     reference say which environments it may be, and the stores of each closure among them that this function made are
     applied at the call, with its environment as the argument that the call's reborrow of the closure lends (§36.2). What
     else the reference may be (a closure that is a parameter, one that stores nothing) is left out. So a
     closure that keeps a view of what one capture refers to, through another, is borrowed after a call for as long as the view
     is held, as `w` is after `step(mut w)`: a second call of a `borrow mut fn` is N0241, and one call is not an error.
   - **A store that lends its holder** is a store, into what parameter 0 (an environment, or `this`) refers to, of the
     reference itself, of a view of its referent, of a handle it holds or of a view got through one. A value whose body has
     one gets no type that hides the body and lets the value change (ADR 0471 §2.3), since who calls it then cannot know what
     the last call keeps: **N0298** for such a closure with a mutable capture where it is given to anything but a call of it
     (an argument, a field, an element, a capture of another closure), for such a `move` closure where it is made, and for a
     `borrow mut T` that becomes a `borrow mut dyn I` where a method of `T` for `I` has one. A closure whose captures are
     all shared, and a `borrow dyn I`, are called shared, which changes nothing: they are not refused. A store of a view
     that the value only holds is not such a store.
   - **In the body** such a store is no error. What is stored of what a parameter's handles refer to is live to the end of the
     body, since the caller may read it afterwards.
   - Through a deep flow (§25.6) goes what the source's referent holds, and no view of its own storage: that is N0272.
   - A store of a local's loan, or between two parameters where neither the signature nor the summary tells the caller, is
     N0272. A function, closure or `dyn` method that stores what one argument holds through another, unsaid by its
     signature, cannot be taken as a value: N0298.
   - The package's interface record (`tooling.md` §4.4.1) tells dependents.
   - **Not followed yet:** in generic code, what a bound's method stores through a value of a type parameter's type
     (`threat-model.md` §4.4).

Diagnostics: N0270, N0272, N0273, N0274 (`diagnostics.md`).

### 25.8 Bounds on region parameters (ADR 0134)

```ceesafe
// `b` outlives `a`: what is borrowed for `b` may be used where `a` is required.
fn prefer<region a, region b: a>(x: StringView<a>, y: StringView<b>) -> StringView<a> => if (x.length > 0) x else y;

fn keep<region a, region b: a>(out: borrow mut Vector<StringView<a>>, word: StringView<b>) {
    out.push(word)!;
}

struct Parser<region scratch, region input: scratch> {
    text: StringView<input>;
    note: StringView<scratch>;

    fn orNote(word: StringView<input>, note: StringView<scratch>) -> StringView<scratch> =>
        if (word.length > 0) word else note;
}
```

A region parameter may be followed by `:` and one or more region parameters in scope, joined by `+`. `region b: a`
says that **`b` outlives `a`**: a value that holds what is borrowed for `b` may be used where one borrowed for `a`
is required, and not the reverse. Without the bound each function above is refused: `prefer` and `orNote` with
N0245, `keep` with N0272.

**Meaning.** Regions are erased and a value has one loan set (§25.5); a region in a signature is a flow name
(§25.6). So "outlives" is a statement about flows, not a comparison of lifetimes:

- **In the signature.** Before a result's sources and a store target's flows are computed (§25.6), the target's flow
  names are closed: every region parameter in scope that has one of the names as a bound is added, again and again
  until none is. The parameters' own names are not changed. The relation is therefore transitive (`region c: b`,
  `region b: a`: `c` flows where `a` is required) and one-way: a target that names `b` gains nothing from
  `region b: a`. The region written on a reference counts as any other: with `region b: a`, a parameter
  `source: borrow(b) String` is a source of a result `StringView<a>`, and not a deep one, so the result may be
  `source.view()`.
- **In the body.** The body is held to those flows, as to any others: what the bound adds is no longer N0245 or
  N0272.
- **At a call.** The caller applies the callee's flows (§25.7 rule 4): the result takes the loans of the `b`
  arguments, and what a store target refers to takes them. The caller is not asked to show that the `b` arguments'
  referents outlive the `a` arguments': it is held to what the callee may have done. A value typed with `a` that
  the call gave is not used after a `b` argument's referent is destroyed (N0243) or while it is written (N0240 to
  N0242). The diagnostic has a note that names the callee and the bound: "'prefer' declares 'region b: a' ('b'
  outlives 'a'), so its result may hold the borrow passed here".
- **For every instance.** The flows a bound gives are the declaration's (§25.6): a generic function's instances, a
  generic struct's functions for an instance, and a dependency's callers have them.

A function that passes its own regions to a function with a bound restates the bound, or its body is N0245 or
N0272: `fn forward<region a, region b: a>(x: StringView<a>, y: StringView<b>) -> StringView<a> => prefer(x, y)`.

**Where a bound is written.**

- On a function's or a method's own region parameters. A method's may be bounded by its struct's, enum's or
  inherent impl's regions (`fn label<region l: scratch>(…)` in `Parser`).
- On a struct's or an enum's region parameters. The bound is in scope in the type's functions, in its body and in
  its inherent impls, with the meaning above. **An instance is not checked against it**: a value has one loan set,
  so an instance is not used after any borrow it holds is gone, whichever region a field is written with.
- An inherent impl (`impl<region scratch, region input: scratch> Parser<scratch, input>`) restates its type's region
  bounds exactly, as it names its parameters in order: N0267 otherwise, for a block with no functions too. The
  block's own bounds are held to the rule below (N0273), so none is written twice. A block is not conditional on
  a region bound, as it may be on a type bound (§21.1).
- An impl of an interface (`impl<region r> I for S<r>`) writes no bound on its region parameters (N0216), and its
  methods see none: their flows are their interface's (§21.1), and an interface's regions have no bounds.
- A function type and a closure have no region parameters. A function with region parameters is no function value
  (N0298, §36.1), with a bound or without.

**What a bound may name** (N0273 otherwise): a region parameter in scope, other than the bounded one, once. Not a
type, an interface or a type parameter; not `static` (no call checks that an argument is static data, §25.6, and
static data may be used for any region as it is); and no cycle (`region a: b, region b: a`): regions that outlive
each other are one region, which is written as one. A type parameter is not bounded by a region (N0204).

Diagnostics: N0273, N0267, N0216; N0245, N0272 and N0240 to N0243 for what the bound does not give
(`diagnostics.md`).

## 26. Program arguments, files and sockets (C3)

```ceesafe
fn main() -> i32 {
    let argument = Process.argument(1);
    if (argument == null) { Console.writeLine("usage: size FILE"); return 2; }
    let path = argument!;
    match (File.open(path)) {
        Ok(file) => {
            var buffer = [0u8; 4096];
            var total: u64 = 0;
            loop {
                match (file.read(mut buffer[..])) {
                    Ok(n) => { if (n == 0) { break; } total += n as u64; }
                    Err(e) => { Console.writeLine(e.message()); return 1; }
                }
            }
            Console.writeLine(total);
            return 0;
        }
        Err(e) => { Console.write(path); Console.write(": "); Console.writeLine(e.message()); return 1; }
    }
}
```

### 26.1 Program arguments
- `Process.argumentCount()`: `usize`, the number of command-line arguments including the program
  name (argument 0).
- `Process.argument(i)`: `StringView?`, argument `i` as a view of static text (no loans), or `null`
  if `i` is out of range or the argument's bytes are not valid UTF-8 (the `StringView` invariant,
  §22.2). Arguments are never copied.
- `Process.argumentOs(i)` (ADR 0257, lib/std, hosted): `OsStringView<static>?`, argument `i` in the system's
  encoding (§22.6), `null` only if `i` is out of range: an argument that is not UTF-8 arrives too.
- On Windows the arguments are read from the program's command line (`GetCommandLineW`), split by
  `CommandLineToArgvW`'s rules (ADR 0259 §2.1), as UTF-16 made WTF-8, not from the C runtime's `argv`, which is in the
  ANSI code page. Before ADR 0259 a non-ASCII argument was lost there. The rules: argument 0 is read without escapes
  (to the closing `"`, or to the first space or tab); after it, `2n` backslashes before a `"` are `n` and the `"`
  opens or closes a quoted part, `2n + 1` are `n` and a literal `"`, other backslashes are themselves; of a run of
  quotes, every third is a literal `"` and one that ends on the second leaves the quoted part; a space or tab outside
  one ends an argument. An empty command line is one argument, the program's path.

### 26.2 `IoError`
A built-in enum, like `AllocError`, with the variants `NotFound`, `PermissionDenied`,
`AlreadyExists`, `IsDirectory`, `NotDirectory`, `InvalidInput`, `BrokenPipe`,
`ConnectionRefused`, `AddressInUse`, `OutOfMemory`, `Other(i32)` (the platform's error number), and
after it (ADR 0044, so the earlier variants keep their tags) the network kinds `ConnectionReset`,
`ConnectionAborted`, `NotConnected`, `TimedOut`, `HostUnreachable`, `NetworkUnreachable`,
`AddressNotAvailable` and `Unsupported`, and after them (ADR 0060) `HostNotFound`, the resolver's "no such host",
and (ADR 0077) `StorageFull`: `ENOSPC` or `EDQUOT`, Windows' `ERROR_DISK_FULL`, and (ADR 0104)
`TooManyOpenFiles`: `EMFILE` or `ENFILE`, Windows' `ERROR_TOO_MANY_OPEN_FILES`. `InvalidInput` is also `EILSEQ`
(ADR 0257), a name the file system refuses as macOS's does one that is not UTF-8. And (ADR 0221 §2.2)
`BadDescriptor`: `EBADF`, Windows' `ERROR_INVALID_HANDLE`. It is what reading a `File` opened only for writing
(`File.create`, `File.openAppend`) or writing one opened only for reading (`File.open`) gives, and a lock of the wrong
kind (§26.3). And (ADR 0299 §2.3) `SymbolicLink`: `ELOOP`, a symbolic link refused where a path was to have none
(`OpenOptions.noFollow`, `noSymbolicLinks`, `PathOptions.noSymbolicLinks`, §26.27), or too many links on the way.
`e.message()` is a `StringView` of static text describing it, glibc's `strerror` wording on every
platform: "No such file or directory", "Permission denied", …, "Connection reset by peer",
"Software caused connection abort", "Transport endpoint is not connected", "Connection timed out",
"No route to host", "Network is unreachable", "Cannot assign requested address", "Operation not
supported", "Host not found", which no errno has, "No space left on device", "Too many open files", "Bad file
descriptor" and "Too many levels of symbolic links"; `Other`'s is "Input/output error".

| Variant | POSIX | Winsock |
|---|---|---|
| `ConnectionReset` | `ECONNRESET` | `WSAECONNRESET` |
| `ConnectionAborted` | `ECONNABORTED` | `WSAECONNABORTED` |
| `NotConnected` | `ENOTCONN` | `WSAENOTCONN` |
| `TimedOut` | `ETIMEDOUT` | `WSAETIMEDOUT` |
| `HostUnreachable` | `EHOSTUNREACH` | `WSAEHOSTUNREACH` |
| `NetworkUnreachable` | `ENETUNREACH` | `WSAENETUNREACH` |
| `AddressNotAvailable` | `EADDRNOTAVAIL` | `WSAEADDRNOTAVAIL` |
| `Unsupported` | `EOPNOTSUPP`, `ENOTSUP`, `ENOPROTOOPT`, `EAFNOSUPPORT`, `EPROTONOSUPPORT` | their `WSAE` forms |
| `HostNotFound` | `getaddrinfo`'s `EAI_NONAME`, `EAI_NODATA`, `EAI_ADDRFAMILY` | `WSAHOST_NOT_FOUND`, `WSANO_DATA` |

`IoError.TimedOut` is the kernel's (a connect or keep-alive gave up); `AsyncError.TimedOut` is a
deadline of the program's. A `match` that names the first eleven variants and has no `_` arm does
not cover the network kinds (N0256): a source change of 0.7.0; one that names the first nineteen does not cover
`HostNotFound` (N0256): a source change of ADR 0060's release; one that names the first twenty does not cover
`StorageFull`: a source change of ADR 0077's; one that names the first twenty-one does not cover `TooManyOpenFiles`: a
source change of ADR 0104's; one that names the first twenty-two does not cover `BadDescriptor`: a source change of
ADR 0221's; one that names the first twenty-three does not cover `SymbolicLink`: a source change of ADR 0299's.

### 26.3 Files and the console
- `File` owns an open file. It is a **move type that needs drop**: destroying it closes the file
  (an error from closing is ignored). It is not scoped and not Copy.
- `File.open(path)`: `Result<File, IoError>` for reading; `File.create(path)`: for writing, created
  or truncated; `File.remove(path)`: `Result<void, IoError>`. `path` is a `StringView` or an `OsStringView`
  (§22.6, ADR 0257), as for every `File` built-in that takes a path; a path that contains a zero byte or is longer than
  4095 bytes is `InvalidInput`, and on Windows one that is not well-formed WTF-8. The interpreter refuses a path that
  is not UTF-8 (`InvalidInput`): its file calls are the compiler's own (ADR 0257 §2.7).
- A file may be removed or renamed while a `File` holds it open, natively on every system: the name goes, and the
  open `File` keeps reading and writing the file until it is dropped. Windows opens every file sharing delete
  (`FILE_SHARE_DELETE`), which its C runtime's `_open` does not.
- **Durable files** (ADR 0075 §2.1), each `Result<…, IoError>`:
  - `File.openReadWrite(path)` opens an existing file for reading and writing (`NotFound` if missing);
    `File.openOrCreate(path)` creates a missing one; `File.createNew(path)` creates one and is `AlreadyExists` if
    something is there. None truncates. A created file gets mode 0666 & ~umask.
  - `f.readAt(mut buffer, offset: u64)`: `usize`, one positional read; 0 at or past the end. It does not move the
    position `read` and `write` use.
  - `f.writeAt(bytes, offset: u64)`: writes every byte at `offset`, or fails; it does not move the position.
  - `f.syncData()`: the data, and the metadata needed to read it back, reach stable storage (`fdatasync` on Linux;
    `fcntl(F_FULLFSYNC)` on Apple systems, whose `fsync` does not flush the drive's cache, falling back to `fsync`
    only where the file system refuses it; `FlushFileBuffers` on Windows). `f.syncAll()` includes all metadata.
  - `f.syncDataOrdered()` (ADR 0323): the data written before it survives a crash of the process or of the system,
    and after a power loss it may be lost only if everything written after it to the file system is lost too (no
    later write reaches the medium first): `fcntl(F_BARRIERFSYNC)` on Apple systems (falling back to `F_FULLFSYNC`,
    then `fsync`, where the file system refuses it), `syncData`'s call elsewhere. A log with a checksum per record
    then loses at most its last records to a power loss, at a fraction of `syncData`'s cost on Apple systems.
    **After a failed sync the file's durable contents are unknown**: Linux may already have marked the dirty pages
    clean, so a later successful sync proves nothing about the earlier writes. A program that needs durability treats
    the file as failed.
  - `f.length()`: `u64`; `f.setLength(n: u64)` shrinks the file or extends it with zeros.
  - `f.punchHole(offset: u64, length: u64)` (ADR 0313): afterwards the range reads as zeros and the length is
    unchanged (a range past the end is cut there); the whole blocks within it are given back to the file system
    where the system can (macOS `fcntl(F_PUNCHHOLE)` on APFS, Linux `fallocate(FALLOC_FL_PUNCH_HOLE)`, FreeBSD
    `fspacectl(SPACECTL_DEALLOC)`, Windows `FSCTL_SET_ZERO_DATA` on a sparse file), the edges written as zeros, and the
    whole range written as zeros where nothing frees it; never `Unsupported` for a file it can write. The interpreter
    writes the zeros.
  - Each takes `borrow this` (since ADR 0075 §8; 0.19.0 took `borrow mut this`): none moves the position `read` and
    `write` use, so a file shared by reference can be read and synced. Interrupted calls are retried. On Windows, an
    `OVERLAPPED` offset would move the handle's own position, so `readAt` and `writeAt` transfer through a second
    handle on the same file (`ReOpenFile`), which has its own position: the descriptor's position never moves, even for
    a `read` or `write` on another thread during the call. The descriptor must still be open for reading (`readAt`) or
    writing (`writeAt`), as with `pread` and `pwrite`, and each call opens and closes that second handle.
- **Copies and clones** (ADR 0303, lib/std's `HostServices`): `File.clone(from, to)` is `Result<void, IoError>`:
  `to` becomes a copy-on-write clone of the regular file `from`, at once, sharing its blocks until either changes
  (macOS `clonefile` on APFS; Linux `ioctl(FICLONE)` on btrfs, XFS, bcachefs), with `from`'s permissions;
  `Unsupported` where the file system cannot clone or `to` is on another volume, nothing left at `to`.
  `File.copy(from, to)` is `Result<u64, IoError>`, the bytes copied: a clone where it can, else the data copied in
  the kernel (`fcopyfile`, `copy_file_range`), else read and written (on CosmoOS always, a sparse file's holes
  written as zeros: ADR 0437); its permissions a created file's; on failure nothing left at `to`. For both, `to` must not exist (`AlreadyExists`) and `from` must be a regular file, a symbolic
  link not followed (`InvalidInput`). Windows, FreeBSD and the interpreter: `Unsupported`.
- `File.openAppend(path)` (ADR 0077): write-only, created if missing, every write at the end (`O_APPEND`).
- `File.modified(path)` (ADR 0077, lib/std): `Result<UnixTime, IoError>`, the last modification time.
- `File.openRegular(path)` (ADR 0078 §3): opens `path` for reading if it is a regular file, never waiting on a FIFO
  (POSIX `O_NONBLOCK | O_NOCTTY`, then `fstat`, then `O_NONBLOCK` cleared); a directory is `IsDirectory`, anything
  else that is not a regular file `InvalidInput`.
- `f.modified()` and `f.kind()` (ADR 0078 §3, lib/std's `FileMetadata`; `borrow this`): the open file's
  `Result<UnixTime, IoError>` and `Result<PathKind, IoError>`, from `fstat` (`_fstat64` on Windows), not its path, so
  they describe the file that is read even if another was renamed into its place. `kind` is `File`, `Directory`, or
  `Other` for a device, FIFO or socket. The interpreter answers `Unsupported` for `modified`, and takes `kind` and
  `openRegular`'s check from the path.
- `File.setPermissions(path, mode)` (ADR 0077, lib/std): `chmod` of the low 12 bits (`0o640`); on Windows only the
  read-only attribute, set when the owner may not write. Called on a new, empty file before it is written, it keeps
  the data private under any umask. The interpreter answers `Unsupported` for this and `File.modified`.
- `File.rename(from, to)` (lib/std): `rename(2)`, which atomically replaces `to`; Windows `MoveFileExW` with
  `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`. The new name is durable once its directory is synced.
- `File.link(existing, new)` (ADR 0255, lib/std): `Result<void, IoError>`, `new` made a second name (a hard link) of
  the file `existing` names: POSIX `link`, Windows `CreateHardLinkW`. `new` is never replaced (`AlreadyExists`);
  `NotFound` for a missing file or directory on either path (and an empty path), `IsDirectory` when `existing` is a
  directory, `Unsupported` where the file system has no hard links, `Other` across volumes or past the link limit.
  The interpreter links through the system's call too; a failure it cannot foresee from the paths is
  `PermissionDenied` there on POSIX hosts (ADR 0255 §2.3).
- `File.createReadWrite(path)` (ADR 0221 §2.1): `Result<File, IoError>`, created if missing and emptied if present,
  for reading and writing (`O_RDWR | O_CREAT | O_TRUNC`, mode 0666 & ~umask). With `openReadWrite`, `openOrCreate` and
  `createNew` it names every open with read and write access.
- **Advisory locks** (ADR 0220; lib/std's `FileLocks`, hosted; `borrow this`): `f.lock(kind: FileLock, start: u64,
  length: u64)` waits for a lock on bytes `start` to `start + length - 1`, `Result<void, IoError>`;
  `f.tryLock(kind, start, length)` never waits: `Result<bool, IoError>`, `false` when another holder's lock
  conflicts; `f.unlock(start, length)` releases the `File`'s locks on the range (bytes it does not hold are no
  error). `FileLock` is `Shared` or `Exclusive`: shared locks of different holders coexist, an exclusive one
  conflicts with any other holder's lock on any of its bytes.
  - A range may lie past the end of the file. `length` 0, or a range that ends past 2^63 - 1, is `InvalidInput`.
    POSIX needs a file open for reading for a shared lock and for writing for an exclusive one (`BadDescriptor`).
  - They are the system's record locks, so other programs see them: POSIX `fcntl` locks, which SQLite takes, and
    `LockFileEx` on Windows. Where the system has open-file-description locks (Linux, macOS), or locks of its own with
    their rules (CosmoOS: ADR 0433), a lock belongs to the `File`: two `File`s of one program conflict as two processes do, and a `File`'s own lock over a range is replaced
    (converted, or split by an unlock). Elsewhere (FreeBSD and the other BSDs) it belongs to the process: a program's
    `File`s do not conflict, and closing any of them releases the process's locks on the file. On Windows a lock
    never converts or splits, and is mandatory for other handles' reads and writes of its bytes. Portable use: lock a
    range the `File` does not hold, unlock exactly the ranges it locked, and lock bytes the program does not read.
  - On POSIX hosts a conversion is atomic: a `tryLock` that meets a conflict is `false` and leaves the `File`'s held
    lock as it was, and a `lock` waits with it kept (os_unix.c's SHARED to EXCLUSIVE). A program that also runs on
    Windows unlocks and locks again, as os_win.c does (ADR 0234 §2.3).
  - `f.testLock(kind, start, length)` (ADR 0234): `Result<FileLock?, IoError>`, null when a `kind` lock on the range
    could be taken now, else the kind of another holder's lock that conflicts (which one, when several do, is
    unspecified). On POSIX hosts it takes nothing (`F_OFD_GETLK`, else `F_GETLK`), and the `File`'s own locks are
    not counted; on Windows it tries the lock without waiting and releases it at once (os_win.c's way), so another
    holder may see it for that instant, and the `File`'s own locks on the range count as a conflict. Any open `File`
    may test. The answer is a snapshot.
  - Dropping the `File` releases its locks. `lock` has the `sleep` effect; `tryLock`, `testLock` and `unlock` none.
  - The interpreter keeps the locks among the program's own `File`s, with the open-file-description rules, and a
    `lock` that conflicts waits as for a mutex; other processes do not see them (ADR 0220 §2.4), and its `testLock`
    reports only the program's other `File`s' locks. It does not check the `File`'s access mode.
  - **Portable rules** (ADR 0256): with `CEESAFE_LOCK_RULES` set to `portable` or `strict` in the environment, read
    at the first lock call, natively and in the interpreter, every host keeps the portable contract: a `lock` or
    `tryLock` of a range that overlaps one the `File` holds panics (under `portable`, a lock of exactly a held range
    of the other kind converts it, as on POSIX); an `unlock` of a range that is not exactly one the `File` locked
    panics; a `testLock` over the `File`'s own lock panics; a shared lock on a `File` not open for reading, or an
    exclusive one on a `File` not open for writing, is `BadDescriptor`. Any other value makes every lock call panic.
    Other holders' conflicts are unchanged.
- **Shared mappings** (ADR 0232; lib/std's `SharedMapping`, hosted; `borrow this`): `f.mapShared(offset: u64,
  length: usize)` maps a region of the file shared, `Result<SharedMapping, IoError>` (§26.20);
  `f.mapSharedReadOnly(offset, length)` maps it for reading only, `Result<ReadOnlyMapping, IoError>` (ADR 0235).
- The interpreter runs these on the host's files, reopening the file for each positional operation (as ADR 0051's
  read at an offset does); its sync does nothing, and its rename is a copy and a removal. Its sandbox refuses them.
- `f.read(mut buffer)` (`buffer: SliceMut<u8>`, `f` taken as `borrow mut this`): `Result<usize,
  IoError>`, the number of bytes read, `0` at the end of the file. Interrupted reads are retried.
- `f.write(bytes)` (`Slice<u8>`): `Result<void, IoError>`; it writes all the bytes or fails.
- `Console.read(mut buffer)`: reads standard input like `f.read`. `Console.writeBytes(bytes)`
  writes raw bytes to standard output, in order with `Console.write`.
  - Standard input is bytes, as standard output is: on Windows a pipe or a file is read in binary mode, so `\r\n`
    stays two bytes and `0x1A` does not end the input (ADR 0245 §2.5; before 0.95.8 the C runtime's text mode
    dropped each `\r` before `\n` and stopped at `0x1A`). A console keeps the text mode, in which Ctrl+Z ends the
    input; `Console.readLine` takes `\r\n` as a line's end either way.
- `Console.writeError(text)` and `Console.writeErrorLine(text)` (`text: StringView`, or since ADR 0352 a value that
  implements `Display`, §26.31) write to standard error; standard output is flushed first, so the two keep their
  relative order.
- `Console.flush()` (ADR 0077) writes what standard output holds buffered, so it survives the process being killed.
  It is hosted only (lib/std's `HostServices.flush`). Standard error is not buffered.
- `Console.input()`, `Console.output()` and `Console.error()` (ADR 0349 §2.3; lib/std's `HostServices`, hosted):
  the standard streams as a `Reader` and as `Writer`s (§26.30).
- `Console.isTerminal(stream: ConsoleStream) -> bool` (ADR 0221 §2.3; lib/std's `HostServices.isTerminal`, hosted),
  `ConsoleStream` being `Input`, `Output` or `Error`: whether the standard stream is a terminal (`isatty`; on Windows a
  console, by `GetConsoleMode`, so `NUL` is not one). A pipe, a file or a closed stream is `false`; it has no effect.
  The interpreter answers for its own streams, and `false` for each when its output is captured (`ceesafe_run`).
- `Console.readLine(mut line)` (ADR 0106; `line: borrow mut String`; lib/std's `HostServices.readLine`, hosted only
  like the rest of `Console`) is `Result<bool, IoError>`: it reads the next line of standard input into `line`,
  replacing what `line` held.
  - `Ok(true)`: `line` is the line without its ending, `\n` or `\r\n` (a `\r` elsewhere stays); it may be empty.
    The last line of the input needs no ending. `Ok(false)`: the end of the input, with `line` empty; a later call
    reads again, as `Console.read` does after it answered 0.
  - Errors, each with `line` empty: `InvalidInput` if the line is not UTF-8 (the line is consumed: the next call
    reads the line after it); `OutOfMemory` if `line` or the line's bytes could not be allocated (what was read of
    the line is consumed); otherwise the read's error. `line` keeps its capacity from call to call.
  - **One buffer.** The runtime reads standard input a block at a time (4,096 bytes; `ceesafe_host_console_read_line`
    hands lib/std the bytes up to a line feed), not a byte per system call. `Console.read` takes what that block
    still holds before it reads the descriptor, so a program that mixes the two reads every byte once, in order.
    One thread uses the buffer at a time; a thread that reads while another does reads the descriptor itself
    (`readLine` a byte at a time), so no byte is lost, and which thread gets which bytes is not defined.
  - **Standard output is flushed before standard input is read** from the system, by `readLine` and by
    `Console.read`: a prompt written with `Console.write` is seen before the program waits for its answer.
  - On Windows standard input is in the C runtime's text mode, as it was for `Console.read`: `\r\n` arrives as `\n`.
  - The interpreter does the same over its own input, or over the input it was given (`ceesafe_run`).
- **A windowed program's standard streams on Windows** (ADR 0151; `windowed = true`, tooling.md §4.1). Windows gives
  a GUI program no console, so before `main` the runtime gives each standard stream that has no handle one:
  - A stream whose handle is valid (a redirected file, a parent's pipe, a console handle the parent passed) is kept,
    and attaching below never replaces it.
  - When one has none, the program attaches to its parent's console if it has one (`AttachConsole`), and each stream
    without a handle is opened there (`CONOUT$`, `CONIN$`): from a terminal, the program writes to it and reads it,
    though the terminal does not wait for a GUI program. Without a console (started from Explorer, a shortcut or a
    scheduled task) each is opened on `NUL`.
  - So **writing never fails for want of a console**: on `NUL`, `Console.write`, `writeLine`, `writeBytes`,
    `writeError` and `AsyncConsole`'s writes succeed and go nowhere, as does `Console.flush`, `Console.read` is 0 and
    `readLine` `Ok(false)`; a panic's message is lost, and its exit status kept.
  - **Its children:** a console program that a program without a console starts (`Process.run`, `capture`, `spawn` and
    their kin) gets a console without a window, so none comes up while it runs. A child of a program with a console
    shares that one.
  - On macOS, Linux and FreeBSD, and in a console program, nothing of this happens.

### 26.4 TCP sockets
- `TcpListener.bind(address, port)` (`address: StringView`, IPv4 or IPv6 text without a zone such as
  `"127.0.0.1"`, `"0.0.0.0"`, `"::1"` or `"::"`, ADR 0044; `port: u16`, `0` for any free port):
  `Result<TcpListener, IoError>`, listening, with the platform's largest backlog (`SOMAXCONN`),
  `SO_REUSEADDR` on POSIX, and an IPv6 socket dual stack (`IPV6_V6ONLY` off).
  `listener.port()`: `Result<u16, IoError>`, the port it is bound to. `listener.accept()`:
  `Result<TcpStream, IoError>`.
- `listener.shutdown()` (ADR 0126; `borrow this`): `Result<void, IoError>`. Every `accept` on the listener, one that
  another thread waits in now and every later one, returns `Err(IoError.ConnectionAborted)`; it cannot be undone,
  and a second call changes nothing. It does not wait and has no effect (§32.1), so a task or a `drop` block may call
  it. It does not close the socket: the port stays bound until the listener is destroyed. `accept` and `shutdown`
  both borrow the listener shared, and a `TcpListener` is `Send` and `Share` (§38.1), so threads share it through an
  `Arc<TcpListener>` or by reference; nothing is closed while a reference exists. `accept` returns
  `ConnectionAborted` for no other reason: a connection that its client reset before it was accepted is passed over.
  `Unsupported` where a listener cannot wait for two things (CosmoOS). The interpreter runs one thread at a time
  (§38): a thread that waits in `accept` there keeps the others from running, so none can shut the listener down
  meanwhile; `accept` on a listener that is already shut down returns at once, as when compiled.
- `TcpStream.connect(address, port)`: `Result<TcpStream, IoError>`. `s.read(mut buffer)` and
  `s.write(bytes)` as for files; `s.shutdownWrite()`: `Result<void, IoError>`, so the peer reads
  the end of the stream; `s.shutdownRead()` likewise ends this side's reading.
- The stream's options (ADR 0044 §3.3), each `Result<void, IoError>` and not blocking:
  `s.setNoDelay(on: bool)` (`TCP_NODELAY`), `s.setKeepAlive(idleSeconds: u32?)` (`SO_KEEPALIVE`
  and the idle time, `0` the system's; null turns it off), `s.setSendBuffer(bytes: u32)` and
  `s.setRecvBuffer(bytes: u32)` (`SO_SNDBUF`, `SO_RCVBUF`; the kernel may round, and Linux doubles),
  `s.setLinger(seconds: u32?)` (`SO_LINGER`: `0` makes the close reset the connection; null
  restores the default). Where the platform has no such option: `Unsupported`. On CosmoOS (ADR 0358) that is
  `setLinger` with more than 0 seconds (it has no close that waits), and every option on a CosmoOS without
  `SYS_setsockopt`; its buffers stay 64 KiB whatever is asked.
- The typed addresses (`SocketAddress`, `bindWith`, `connectTo`, `peerAddress`, `localAddress`)
  are the async types' (§40.4): a built-in cannot name a library type.
- Both are move types that need drop; destroying one closes the socket.

### 26.5 Processes
- `Process.run(program, arguments)` (`program: StringView`, found on `PATH`; `arguments: borrow
  Vector<StringView>`, passed after the program name): `Result<i32, IoError>`. It starts the
  program with the caller's standard input, output and error, waits for it, and returns its exit
  status, or 128 plus the signal number if a signal ended it. Standard output is flushed first, so
  output keeps its order. A program that cannot be started is an error (`NotFound`, …); an argument
  with a zero byte is `InvalidInput`; if copying the arguments for the C library fails, `OutOfMemory`.
- **Windows command lines.** A Windows program is given one command line, which it splits into its arguments itself,
  by the C runtime's rules (`CommandLineToArgvW`). `Process.run`, `Process.capture` (§26.7), `Process.spawn` and
  `Process.spawnWith` (§26.16, §26.18) join the program and the arguments into one line that those rules split back
  into the same texts, and start it with `CreateProcessW`:
  - the program is the line's first word, which is read without escapes: it is quoted when it is empty or has a
    space or tab. A program with a `"`, which no Windows file name has, is `InvalidInput`;
  - an argument is written as it is when it is not empty and has no space, tab or `"`. Otherwise it is quoted:
    in the quotes a `"` is written `\"`, the backslashes before a `"` or before the closing quote are doubled, and
    other backslashes are written as they are. So an empty argument is `""`, `a b` is one argument, and
    `C:\dir\` stays `C:\dir\`;
  - the line is UTF-16, from the UTF-8 texts; one longer than Windows takes (32,767 units) is an error
    (`IoError.Other`, the C runtime's `E2BIG`).
  - **Finding the program** (ADR 0259 §2.2; before it, `CreateProcessW`'s own search, which looked in the program's
    own directory and the working directory first). The runtime finds it and gives `CreateProcessW` its full path. A
    name with a `\`, `/` or `:` is used as it is (relative to the working directory). A bare name is looked for in the
    system directory (`GetSystemDirectoryW`), then the Windows directory (`GetWindowsDirectoryW`), then each entry of
    `PATH` in order (empty entries skipped, `"`s removed), the child's `PATH` when the options set it, else this
    process's (ADR 0259 §2.4); the first that holds a file, not a
    directory, of that name is the program. The working directory and the program's own directory are never searched:
    `.\tool` names a tool there. A name whose last component has no extension has `.exe` added; `PATHEXT` is not
    read. Nothing found is `NotFound`. The line's first word stays the name as given.
  - The line is made from WTF-8 (§22.6), so an argument may hold an unpaired surrogate.
  - **Batch files are refused.** `CreateProcessW` runs a `.bat` or `.cmd` file through cmd.exe, which splits the line
    by rules of its own and expands `%name%` in it, so no quoting by the rules above keeps an argument from being
    read as commands (BatBadBut, CVE-2024-24576). A program whose name's last component ends in `.bat` or `.cmd`, in
    any case, also before a `:` (a drive or an alternate stream) and with the dots and spaces Windows drops from the
    end of a name, is therefore `InvalidInput`, before anything is started. A program that means to run a batch file
    runs `cmd.exe` itself, and quotes the line for cmd.exe itself.
  - Before 0.95.8 (ADR 0245), `Process.run` passed its arguments to `_wspawnvp`, which joins them without
    quoting: an argument with a space reached the child as two.
- **POSIX lookup.** A bare name is searched on this process's `PATH` (`posix_spawnp`), or on the child's when the
  options set it (ADR 0259 §2.4: each entry in order, the first executable regular file); a name with a `/` is used as
  it is. A bare name is looked for in the working directory only where `PATH` has an empty entry or `.`, which POSIX
  defines so.
- **The child's `PATH`** (ADR 0259 §2.4). When the last change of a `ChildOptions` (§26.16) that names `PATH` (without
  case on Windows) sets it, a bare program name is looked up on that value, on every host, as Rust does; with no such
  change, or when the last one removes it or the environment is cleared without one, on this process's `PATH`. Windows
  keeps its order: the system directory, the Windows directory, then that `PATH`, never the working directory or the
  program's own. `Process.run` and `Process.capture` take no options: this process's `PATH`. The interpreter starts no
  child with changes (`Unsupported`), so the rule does not arise there.
- **`Process.runWith(program, arguments, options)`** (ADR 0258, lib/std, hosted): `Process.run` with
  `options: borrow ChildOptions` (§26.16): its streams (`Inherit` or `Null`) and its environment. `program` is an
  `OsStringView` and `arguments` a `borrow Vector<StringView>` or `borrow Vector<OsStringView>` (§26.16). It waits and
  returns the exit status, or 128 plus the signal that ended it; standard output is flushed first. The interpreter
  answers `Unsupported`, as for `spawn`.

### 26.6 Runtime (Profile A and hosted)
Implemented in `runtime/hosted/ceesafe_rt_io.c` over the C library's `open`, `read`, `write`,
`close`, `unlink`, `socket`, `bind`, `listen`, `accept`, `connect`, `getsockname`, `shutdown`,
`waitpid`, and `posix_spawnp` (hosted) or `spawnvp` (CosmoOS) (L1, OD-15: public libc functions
only). CosmoOS's `struct sockaddr` (host-order port, 16 address bytes), its spawn API and its wait
status encoding differ from POSIX; the runtime selects them at compile time.
Generated code only calls functions declared in `ceesafe/rt.h`, so it still compiles freestanding.

Diagnostics: none new.

### 26.7 Running a program with its output captured (M15 S7, ADR 0028)
- `Process.capture(program, arguments, input)`: `Result<ProcessOutput, IoError>`.
  - `program: OsStringView` (a literal or a `StringView` too, §22.6) is found on `PATH`, as for `Process.run`;
    `arguments: borrow Vector<StringView>` or `borrow Vector<OsStringView>` (ADR 0258 §2.4).
  - `input: Slice<u8>?` is the child's standard input (empty if `null`).
  - It waits for the child.
- `ProcessOutput` (lib/std) is a struct with three fields:
  - `status: i32`: the exit status, or 128 plus the signal that ended it, as `Process.run` reports it;
  - `stdout: Vector<u8>` and `stderr: Vector<u8>`: everything the child wrote to each stream.
- **How.** The three streams go through files in a private temporary directory (§26.10), which is removed before
  `capture` returns. A child that writes much to both streams therefore cannot block, without `poll` or threads,
  which CosmoOS's libc does not offer.
  - POSIX: `posix_spawn` file actions.
  - CosmoOS: `spawnvp`'s handle mapping (its `spawn.h`).
  - Windows: `CreateProcessW`, with the command line of §26.5 (a batch file is refused). The input file is written
    and closed before the child is started, and is opened for the child to read, shared with readers and writers;
    the output files are created for the child, shared with readers. Before 0.95.8 (ADR 0245) lib/std kept the
    input file open for writing while the runtime opened it to read without sharing with writers, which Windows
    refuses: every `capture` failed there.
- **Errors.** As for `Process.run`: a program that cannot be started is `NotFound` and the like, and a failed
  allocation is `OutOfMemory`. A mistake in the call's arguments is reported against `HostServices.capture`, lib/std's
  function behind it.
- **`Process.captureWith(program, arguments, input, options)`** (ADR 0258): `capture` with the environment of
  `options: borrow ChildOptions` (§26.16). The streams are capture's own: the options' `input`, `output` and `error`
  are not used. The interpreter runs it as `capture` when the options change nothing, and answers `Unsupported`
  otherwise.

### 26.8 What is at a path
- `File.kind(path)`: `Result<PathKind?, IoError>`, following symbolic links: `PathKind.File`, `PathKind.Directory`
  or `PathKind.Other` (lib/std's enum), or `null` if nothing is there.
- ADR 0028 called this `Path.kind`. It is `File.kind` because `Path` is a common name in programs (the corpus has
  one), and before ADR 0075 lib/std's names could not be redeclared in a hosted package (§2 now lets a package shadow
  them).

### 26.9 The environment
- `Environment.variable(name)`: `StringView<static>?`, the variable's value, or `null` if it is not set or not valid
  UTF-8. The result is static whatever `name`'s region (ADR 0367 §2.1; before it, the elided region tied it to
  `name`).
- `Environment.variableOs(name: OsStringView)` (ADR 0257): `OsStringView<static>?`, the value in the system's
  encoding (§22.6), `null` only if it is not set.
- Like `Process.argument` (§26.1), the value is a view of static text with no loans. It stays valid when the variable
  is set again or removed: the runtime frees and rewrites no text of the environment (§2.3 of ADR 0367). C code that
  calls `setenv` or `putenv` itself may break that, as it would in C.
- **Changing it** (ADR 0367): `Environment.setVariable(name, value)` and `Environment.removeVariable(name)`, both
  `OsStringView`s (a literal or a `StringView` too) and `Result<void, IoError>`, change the process's environment: what
  `variable` and the list give from then on, what C code that calls `getenv` sees, and what a child started afterwards
  inherits. A name is 1 to 4,095 bytes with no `=` and no zero byte, a value has no zero byte, else `InvalidInput`
  and nothing changes; removing a variable that is not set is `Ok`.
  - Each `name=value` set is kept for the process's life, and on POSIX the array `environ` is the runtime's from the
    first change, replaced by one atomic store, never freed, when it grows or loses a variable, and changed in place
    by one atomic store of an entry's pointer when a variable is set again. On Windows the change goes to the system
    (`SetEnvironmentVariableW`) and to the runtime's table, under a lock that its readers take.
  - So a thread that reads the environment while another changes it, through CeeSafe or through the C library's own
    `getenv` (its time zone, its resolver), sees it before or after the change, never a freed or torn entry. Changes
    are made one at a time. What is not covered is C code that changes the environment itself on another thread.
    Programs set the environment at start, before the threads that read it, as in every language.
- **Listing it** (ADR 0367): `Environment.variables()` is `Result<EnvironmentVariables<static>, IoError>`, an
  iterator of `EnvironmentVariable<static> { name, value }` (`StringView`s), a list of the variables as they are at
  the call, each name once (the first, as `getenv` finds it), in the system's order. A variable whose name or value
  is not UTF-8 is left out. `Environment.variablesOs()` gives every variable, as `EnvironmentVariableOs<static>` of
  `OsStringView`s. `OutOfMemory` if the list cannot be made.
- On CosmoOS and in the interpreter (whose environment is the compiler's), `setVariable`, `removeVariable`,
  `variables` and `variablesOs` are `Unsupported`.
- On Windows the environment is read as UTF-16 (`GetEnvironmentStringsW`) once, at the first call, and kept: names
  are compared without case, as Windows compares them. Before ADR 0257 it was the C runtime's copy in the ANSI code
  page, which lost non-ASCII values.
- A child's environment is set by `ChildOptions` (§26.16, ADR 0258).
- `Environment.hostName()` (ADR 0347): `Result<String, IoError>`, the machine's host name as the system has it at
  the call: uname(2)'s `nodename` on macOS, Linux and the BSDs, the DNS host name (`GetComputerNameExW`,
  `ComputerNameDnsHostname`) on Windows, as Go's `os.Hostname`. A name that is not UTF-8 is `InvalidInput`; on CosmoOS
  and in the interpreter it is `Unsupported`.

### 26.10 Directories
- `Directory.create(path)` makes one directory: `AlreadyExists` if something is there, `NotFound` if its parent is
  missing.
- `Directory.remove(path)` removes an empty directory.
- `Directory.list(path)`: `Result<Vector<String>, IoError>`.
  - It gives the entries' names, without `.` and `..`, **sorted by byte value**, so a program's output never depends
    on the order a file system returns them in.
  - A name that is not valid UTF-8 is `InvalidInput`, not skipped, so a program cannot miss a file without a word.
    (On Windows the runtime passed over a name that was not valid UTF-16 until ADR 0257.)
- `Directory.listOs(path)` (ADR 0257): `Result<Vector<OsString>, IoError>`, every name in the system's encoding
  (§22.6), sorted by byte value, none refused.
- `Directory.temporary()`: `Result<String, IoError>`, the path of a new, empty directory that only this user can
  enter.
  - It is created under the platform's temporary directory (`TMPDIR` or `/tmp` on POSIX, `GetTempPath` on
    Windows; on Android, where an app has neither, the app's cache folder, `/data/data/<package>/cache`, and
    `/data/local/tmp` for a program that is not an app's) by trying names until `mkdir` makes one, which is atomic.
  - The caller removes it.
- `Directory.appData(name: StringView)` (ADR 0159): `Result<String, IoError>`, the folder for this app's own data,
  kept from one run to the next, made if it is missing (with the folders above it), for this user alone.
  - `name` is the app's folder name: `InvalidInput` when it is empty, longer than 255 bytes, holds `/`, `\` or a
    zero byte, or is `.` or `..`.
  - macOS and iOS: `Library/Application Support/<name>` under `HOME` (on iOS the app's container); Windows:
    `%APPDATA%\<name>`; Android: `<name>` in the app's files folder, `/data/data/<package>/files`; elsewhere
    `$XDG_DATA_HOME/<name>` when that is an absolute path, else `$HOME/.local/share/<name>`. `NotFound` when the
    system names no such place (no `HOME`; on Android, a process that is not an app's).
  - A phone's system may empty `Directory.temporary()`'s folder; this one it keeps.
- `Directory.current()`: `Result<String, IoError>`, the working directory (`InvalidInput` when it is not UTF-8);
  `Directory.currentOs()` (ADR 0257): `Result<OsString, IoError>`, in the system's encoding.
- `Process.executableOs()` (ADR 0257) is `Process.executable()` (§26.16) as an `OsString`.
- `Directory.space(path)` (ADR 0077): `Result<VolumeSpace, IoError>`, the bytes of the volume that holds `path`:
  `total`, `free`, and `available` to this process, which is at most `free` where the system keeps a reserve
  (`statvfs`; Windows `GetDiskFreeSpaceExA`). The interpreter answers `Unsupported`, so a run stays reproducible.
- `Directory.sync(path)` (ADR 0075 §2.1): makes the directory's entries (files created, renamed or removed in it)
  durable: `open(O_DIRECTORY)` and `fsync` on POSIX. Windows journals directory entries and cannot flush a directory,
  so there it only checks that `path` is a directory.
- **Common rules for §26.7–§26.10.**
  - Paths are `OsStringView`s (§22.6, ADR 0257; a literal, a `StringView` or a lent `String` is accepted), under
    `File.open`'s rules: a zero byte or more than 4,095 bytes is `InvalidInput`, and on Windows bytes that are not
    well-formed WTF-8. Before ADR 0257 they were `StringView`s, so a name that is not UTF-8 could not be given.
  - All of these are hosted-only. In freestanding code, `Process` and `File` are N0293, and `Environment` and
    `Directory`, being lib/std's, are not defined.
  - They are lib/std code (`lib/std/host.cee`) over the runtime's `ceesafe_host_*` functions
    (`runtime/hosted/ceesafe_rt_io.c`).
  - The interpreter models them, and its sandbox (`ceesafec mcp`, `ceesafe_run`) refuses them all.

### 26.11 The wall clock (ADRs 0055, 0153, 0311)
- `Clock.now()` (lib/std) is a `UnixTime`: `seconds: i64` since 1970-01-01T00:00:00Z, leap seconds not counted (POSIX
  time), negative before it, and `nanoseconds: u32`, 0 to 999,999,999. `t.millis()` is `seconds * 1000 + nanoseconds /
  1,000,000`, rounded toward minus infinity; `Clock.unixMillis()` is `Clock.now().millis()`.
- It is the system's real time (`clock_gettime(CLOCK_REALTIME)`; Windows `GetSystemTimePreciseAsFileTime`), which may
  jump backward or forward: waits and measurements use `Timer`'s monotonic clock (§40.4). Where the system has no
  real-time clock (CosmoOS userland without one) it is 1970.
- `Clock.set(at: UnixTime) -> Result<void, IoError>` (ADR 0311) sets the system's real time in one step:
  `clock_settime(CLOCK_REALTIME)` on Linux, Android and FreeBSD, `settimeofday` on macOS, `SetSystemTime` on Windows
  (the runtime enables `SeSystemtimePrivilege` for the call when the process holds it). The monotonic clock is not
  moved and the hardware clock is not written. `PermissionDenied` without the privilege, `InvalidInput` for a time
  the system refuses or nanoseconds over 999,999,999, `Unsupported` on iOS, CosmoOS userland and in the interpreter.
- Hosted only: in freestanding code `Clock` and `UnixTime`, being lib/std's, are not defined (N0200).
- The interpreter answers 2000-01-01T00:00:00Z (946,684,800 seconds) plus its virtual clock (§40.8), so a run stays
  reproducible. Calendar dates, RFC 3339 and date formatting are §26.32's (ADR 0390); of time zones the library has
  the local offset and abbreviation (below), fixed offsets and the `TimeZone` interface (§26.32).
- `Clock.localOffset(at: UnixTime)` (ADR 0153) is an `i32`: the seconds to add to UTC to get the local time at `at`, as
  the system's time zone gives it, daylight saving included (10800 for UTC+3; -18000 for New York in winter, -14400 in
  summer). It is the offset at `at`, so a stored time is shown with the offset it had. POSIX systems: `localtime_r`'s
  `tm_gmtoff` (`TZ`, else `/etc/localtime`); Windows: the current zone with its dynamic daylight-saving rules
  (`SystemTimeToTzSpecificLocalTimeEx`). It is 0 in the interpreter, so a run stays reproducible, where the system
  has no time zone (CosmoOS userland), and when the system cannot convert `at`. It has no effect.
- `Clock.localZoneName(at: UnixTime)` (ADR 0351) is a `ZoneName`: the abbreviation of the local zone in effect at
  `at`, as Go's `time` prints it (`EST`, `EDT`, `CET`, `+03`, `UTC`), read with `view()` as a `StringView`. A
  `ZoneName` holds at most 15 bytes of printable ASCII in itself, so the call cannot fail. POSIX systems: `localtime_r`'s
  `tm_zone` (`+03` is tzdata's own name for Riyadh). In the interpreter and CosmoOS userland, whose offset is 0, it is
  `UTC`. Where the system gives none, and on Windows, it is `ZoneName.ofOffset(Clock.localOffset(at))`, the form Go
  prints for a zone without a name: the sign, two digits of hours and two of minutes (`+0300`, `-0500`, `+0530`,
  `+0000`), seconds dropped. It has no effect.
- `Clock.monotonicNanos()` (ADR 0075 §2.6): `u64` nanoseconds on the monotonic clock from an arbitrary start, for
  durations and latencies. It never decreases within a process (`CLOCK_MONOTONIC`; `CLOCK_UPTIME_RAW` on Apple
  systems; `QueryPerformanceCounter` on Windows). The interpreter answers its virtual clock in nanoseconds.

### 26.12 Random bytes (ADR 0060)
- `Random.fill(into)` (lib/std; `into: SliceMut<u8>`) is `Result<void, IoError>`: it fills `into` from the system's
  cryptographic random source, read on every call: `getrandom(…, 0)` on Linux (retried on `EINTR` and for short reads;
  `/dev/urandom` where `getrandom` is missing or `ENOSYS`), `arc4random_buf` on macOS and the BSDs,
  `BCryptGenRandom(NULL, …, BCRYPT_USE_SYSTEM_PREFERRED_RNG)` on Windows. An empty slice is `Ok`.
- Errors: `Unsupported` where there is no source (CosmoOS userland); the source's error otherwise (`IoError` of its
  errno; `Other(EIO)`'s kind on Windows), with `into` partly written. It never answers predictable bytes.
- It has no effect (`@effects()`): it does not allocate, and waits only for the kernel's first seeding at boot.
- Hosted only: in freestanding code `Random` is not defined (N0200).
- The interpreter answers a fixed sequence (SplitMix64 from the seed `0x2b7e151628aed2a6`, each call taking whole
  64-bit words, low byte first, and dropping what it does not use), so a run stays reproducible (§40.8). Its bytes are
  not secret.
- `Random.below(n)` (ADR 0106; lib/std; `n: u64`) is `Result<u64, IoError>`: an integer `r` with `0 <= r < n`, each
  of the `n` values equally likely. `Random.below(100)! + 1` is a number from 1 to 100.
  - `n == 0` is `Err(InvalidInput)`: no integer is below 0. Otherwise the error is `fill`'s.
  - It draws 8 bytes with `Random.fill`, read as a `u64` low byte first, and draws again while the value is below
    `2^64 mod n`; the result is the value modulo `n`. The values kept are a whole number of ranges of `n`, so there
    is no modulo bias; a draw is refused with probability below 1/2, whatever `n`, and never when `n` is a power of
    two. It is written in CeeSafe; it allocates nothing.
  - In the interpreter it follows `fill`'s fixed sequence, one 64-bit word a draw: the same numbers every run.

### 26.13 Native windows (ADR 0069, ADR 0137, ADR 0141, ADR 0142, ADR 0145, ADR 0146, ADR 0150, ADR 0154, ADR 0155, ADR 0156, ADR 0157, ADR 0158, ADR 0159, ADR 0178, ADR 0315, ADR 0320, ADR 0321, ADR 0431)
- **`Window.open(title, width, height)`** (lib/std; `width`, `height: u32` in points) is `Result<Window,
  WindowError>`. It is `Window.openWith(title, width, height, WindowSurface.Frames)`.
  - **The window.** It is titled, resizable and visible, and on top of the program's other windows. macOS keeps at
    most 16 of a program's windows open at once: a 17th `open` is `Resources`.
  - **`WindowError`:**
    - `Unsupported`: no backend for this system, the interpreter, `width`/`height` 0 or over 16384, a `present`
      or `presentChanged` to an external window, or a menu or file dialog that this system or the call cannot have
      (below);
    - `NoDisplay`: no window server, such as no `DISPLAY` or no X11 library;
    - `NotMainThread`: called on any thread but the window thread. On macOS and iOS that is the program's first
      thread, which the system requires; on Android the thread the runtime starts `main` on; on Linux, FreeBSD and
      Windows the first thread that opened a window, recorded by that open (ADR 0201), so a host whose own runtime
      keeps the first thread (a JVM) opens windows from its own. A program with a `main` opens them on its first
      thread everywhere and stays portable;
    - `Resources`: the system refused.
  - **Ownership.** `Window` is a move type, neither `Send` nor `Share`. Its drop closes the window. A `WindowWaker`
    (below) is the one part of a window that other threads may hold.
- **Surfaces** (ADR 0137). `Window.openWith(title, width, height, surface: WindowSurface)` says who draws the
  content:
  - `WindowSurface.Frames`: the window shows the frames given to `present` and `presentChanged`;
  - `WindowSurface.External`: the program draws the content itself, through the system's GPU API on
    `nativeHandle()`. The runtime never paints it, and `present` and `presentChanged` are `Unsupported`.
- **Title bars** (ADR 0206). `Window.openStyled(title, width, height, surface, style: WindowStyle)` also says who
  draws the title bar: `WindowStyle.System` (what `open` and `openWith` give) or `WindowStyle.ProgramTitleBar`, a
  window with no title bar of the system's, whose program draws one at the top of its content. Where the system does
  not allow it the window is `System`'s, and `w.programTitleBar()` says which it got: true on Wayland (where the
  compositor, asked, draws none), on Windows (the caption taken away, the frame's borders, shadow and snapping kept),
  on macOS (a full-size content view under a transparent title bar, the traffic lights kept) and on X11 with a window
  manager that moves windows by EWMH (`_NET_WM_MOVERESIZE` in `_NET_SUPPORTED`; the frame taken away by
  `_MOTIF_WM_HINTS`); false in script runs.
  - `w.systemButtons()` is the area, a `WindowArea` with the buttons' margins, that the system's own buttons take
    in the program's bar: on macOS the traffic lights, centered in the bar's height. A program leaves it clear and
    draws no minimize, maximize or close of its own then. It is 0 by 0 where the program draws them (Wayland,
    Windows, X11), in full screen, and for a window with the system's title bar; a change of it is a `Resized`.
  - `w.setTitleBar(WindowTitleBar)` gives the bar's layout whenever it changes: its `height` from the content's top
    and its `minimize`, `maximize`, `close` and `menu` buttons as `WindowArea`s (x, y, width, height in points; one
    of 0 by 0 is none). For a window with the program's title bar, a primary press in the bar but in none of the
    buttons moves the window, a second within 0.4 s maximizes or restores it, and a secondary press shows the
    system's window menu; a primary press within 6 points of an edge or a corner resizes it, and the pointer takes
    the resize shape there, but while the window is maximized, fullscreen or tiled. Those presses are the window's,
    not the program's: no `PointerButton` comes of them. The program draws the buttons and acts on their presses.
    On macOS a double press does what the user chose in System Settings (zoom, minimize or nothing), the edges are
    AppKit's (a press in the top 4 points resizes), there is no window menu, and a press on a traffic light is the
    system's alone.
  - `w.minimize()` and `w.toggleMaximized()` ask the system; `w.maximized()` is whether the window is maximized, and
    a change of it is a `Resized`. On Windows the maximize box is Windows' maximize button to the system (so Windows
    11's snap layouts open over it), and the pointer's moves and presses over it are given to the program as any
    other's. On macOS they are `miniaturize:` and `zoom:`, and `maximized()` is `isZoomed`; on X11 they are EWMH's
    `WM_CHANGE_STATE` and `_NET_WM_STATE`, and `maximized()` is both of `_NET_WM_STATE`'s maximized states. In script
    runs they do nothing and `maximized()` is false.
- **Panels, showing and placing** (ADR 0293). `WindowStyle.Panel` opens a panel: a window without a frame or a title
  bar that the person neither moves nor resizes, kept above other programs' windows, left out of the taskbar, the
  Dock and the window switcher, and not taking the keyboard when it is shown or clicked (its first click acts). It
  opens 16 points in from the work area's bottom right. On macOS it is a non-activating `NSPanel` at the floating
  level, on every Space, with round corners and a shadow; on Windows a `WS_POPUP` with `WS_EX_TOPMOST`,
  `WS_EX_TOOLWINDOW` and `WS_EX_NOACTIVATE`, its corners round on Windows 11; on X11 a utility window without
  decorations, `_NET_WM_STATE_ABOVE`, out of the taskbar and pager, its `WM_HINTS` taking no input; on Wayland the same X11
  window through Xwayland when `DISPLAY` is set (the process's other windows staying Wayland's), else an
  `xdg_toplevel` without decorations whose least and greatest sizes are its own, which the compositor places and
  stacks as it chooses.
  - `w.setVisible(visible)` hides the window or shows it again. Hidden, it stays open but is not on the screen, in the
    taskbar or the Dock's window list, and has no events. Shown, it comes to the front (a panel without the keyboard,
    any other window activated) and has a `Resized` at its size, so the program draws it; on Wayland the hidden
    surface has no buffer, and the frame after the compositor's configure maps it again. Script runs keep the flag
    only.
  - `w.workArea()` is the work area of the screen the window is on, a `WindowArea` in points from the desktop's top
    left without the menu bar, the Dock or the taskbar: AppKit's `visibleFrame` (y from the top of the screen with
    the menu bar), the monitor's `rcWork` on Windows, `_NET_WORKAREA` for the current desktop on X11. It is all 0 on
    Wayland, which tells a program no positions, in script runs, and on iOS and Android.
  - `w.setFrame(area: WindowArea) -> bool` places the window's content at `area`, in `workArea`'s points, and makes it
    that size; the size comes back as a `Resized`. True when it was placed. On Wayland only the size is taken (a
    window with libdecor's frame takes neither) and it is false, as in script runs (which take the size); on iOS and
    Android, and for a side under 1 point or over the greatest, nothing is taken. A program animates a window by
    calling it once a frame.
- **Frameless windows** (ADR 0320). `WindowStyle.Frameless` opens an ordinary window without a title bar, a frame or
  the system's buttons, the program drawing all of it: it becomes the active window and takes the keyboard when
  clicked or shown, is in the Dock's window list, the taskbar and the window switcher, and other windows go above it.
  The person cannot move or resize it; the program places and sizes it with `setFrame`. It opens centred on the
  screen. On macOS a borderless `NSWindow` of the runtime's class `CeeSafeFramelessWindow`, whose
  `canBecomeKeyWindow` and `canBecomeMainWindow` answer YES, with a shadow; on Windows a `WS_POPUP` with
  `WS_EX_APPWINDOW`; on X11 a window whose `_MOTIF_WM_HINTS` ask for no decorations; on Wayland no libdecor frame and,
  where the compositor decorates, client-side decoration asked. Script runs take it as `System`.
- **Native handles** (ADR 0137). `w.nativeHandle()` is a `WindowHandle`:
  - `AppKit(window, view)`: macOS's `NSWindow` and its content `NSView`, which is layer-backed;
  - `Win32(window, instance)`: the `HWND` and the `HINSTANCE` that registered its class;
  - `Xlib(display, window)`: X11's `Display *` and the `Window` XID;
  - `UIKit(window, view)` (ADR 0154): iOS's `UIWindow` and its view, whose layer is the content;
  - `Android(window, activity)` (ADR 0154): the activity's `ANativeWindow` (0 while it has none, in the background)
    and the `ANativeActivity`;
  - `Scripted`: a scripted window, which has no system window.

  Each handle is a `u64`, which only `unsafe` code can turn back into a pointer. It is valid until the `Window` is
  dropped, on the program's first thread. A program may draw through it and add layers or child surfaces. It must
  not close, release or re-parent the window, or replace its delegate (macOS) or window procedure (Windows).
- **Events.** `w.nextEvent()` is `WindowEvent?`: the next pending event, or null. It never blocks, and the events of
  one window come in order. `WindowEvent`:
  - `Closed`: the user asked to close the window, which stays open until it is dropped;
  - `Resized(WindowSize)`, in points. It is also reported when only the scale changes, with the same size, since the
    content's size in pixels changed (ADR 0137), and when only the safe area (ADR 0156) or the soft keyboard's inset
    (ADR 0157) changes;
  - `Focus(bool)`;
  - `PointerMoved(x, y)` and `PointerButton(WindowButton, down, x, y)`. `WindowButton` is `Primary`, `Secondary`
    or `Middle`. Positions are `f32` points from the content's top left; a pointer outside the window during a
    drag gives coordinates outside the size;
  - `Wheel(dx, dy)`, in lines, positive `dy` away from the user (scrolling up) and positive `dx` to the left, on
    every system;
  - `Key(WindowKey, down, repeat, WindowModifiers)`. `WindowModifiers` has `shift`, `control`, `alt` and `command`:
    `command` is ⌘ on macOS and the Windows key elsewhere. `repeat` is for a press of a key that was held already: a
    key let go in another window is not held any more, and one pressed there and still held is;
  - `Text(u32)`: a Unicode scalar the user typed, after the key's own `Key` event, or that the input method committed;
    control characters are not reported as `Text`;
  - `Composition`: the input method's composition or its caret changed, or the composition ended (ADR 0141, below).
  - `RawKey(u32, down)`: a physical key, while raw keys are on (ADR 0296, below).
- **Modifiers at a click** (ADR 0429). `w.modifiers()` is the `WindowModifiers` held at the last event `nextEvent`
  handed out that carries them: a `PointerButton`, a `Wheel` or a `Key`; none before any. A modifier key pressed alone
  is no event, so a program tells a Shift-click or a Command-click from a click by reading it while it handles the
  `PointerButton`. macOS gives the event's `modifierFlags`, Windows the keys' state with the message, X11 the button
  event's state, and Wayland the keyboard's last modifiers. A touch carries none.
- **Keys.** `WindowKey` is one of:
  - `Tab`, `Enter`, `Escape`, `Backspace`, `Delete`, `Left`, `Right`, `Up`, `Down`, `Home`, `End`, `PageUp`,
    `PageDown` and `Space`;
  - `Character(u32)`: a letter, as lowercase, a digit, or the unshifted character of a punctuation key, on the
    layout in use;
  - `Function(u8)`: F1 to F12;
  - `Other(u32)`: the system's code for any other key;
  - `Back` (ADR 0233): the system's Back, Android's button or gesture, only while the program wants it
    (`setBackWanted`, below).
- **Size and drawing.** `w.size()` is `WindowSize { width, height }` in points, and `w.scale()` is pixels per point
  as an `f32`, such as 2.0 on a Retina display.
  - **`w.present(pixels: Slice<u32>, width, height)`** is `Result<void, WindowError>`. It shows a `width × height`
    image, rows top to bottom, scaled to fill the window's content.
  - **Pixels.** Each `u32` is one premultiplied RGBA8 pixel with bytes R, G, B, A in memory order:
    `r | g << 8 | b << 16 | a << 24`. The window is opaque, so alpha does not show through.
  - **Errors.** `pixels.length < width × height`, or a zero dimension, is `Resources`.
  - **Copying.** The pixels are copied during the call. A program draws at `size() × scale()` for one image pixel
    per screen pixel.
  - **`w.presentChanged(pixels, width, height, changed: Slice<WindowBox>)`** (ADR 0070) is `present` with a promise:
    only the pixels inside the `changed` boxes differ from the last frame presented. `WindowBox` is `{ x, y, width,
    height }` in the image's pixels. The window may then show just those pixels.
    - It is a plain `present` when there is no last frame of this size, when a box is not inside the image, or
      when there are more than 64 boxes.
    - An empty `changed` shows nothing new, and a box of zero size is skipped.
    - Pixels outside the boxes may be shown from `pixels` or from the window's copy of the last frame, so a program
      that breaks the promise sees either. A scripted window shows the copy.
- **Text input** (ADR 0141). The system's input method composes text over several keys (Japanese, Chinese, Korean,
  dead keys) and commits it:
  - `w.setTextInput(on: bool)` turns it on for the window, while a text field has focus, or off. Off ends a
    composition, with a `Composition` event. Until the first call, the window takes text as it did before ADR 0141:
    keys and their characters, and on Windows the system's own composition window.
  - With it on, the input method may take a key. Such a key gives no `Key` event, and its release none either. The
    text it commits arrives as `Text` events, one per scalar, after any `Key` of the key that committed it.
  - `w.setTextInputArea(area: WindowBox)`: where the caret or the composed text is, in points from the content's top
    left. The input method shows its candidates beside it, not over it.
  - `w.composition()` is a `StringView` of the text being composed, as UTF-8, and empty when there is none.
    `w.compositionCaret()` is the caret's byte offset in it, at a character's start.
    - **Ownership.** The window owns the text. It changes only when `nextEvent` returns `Composition`, which then makes
      it the latest composition. The view borrows the window, so no `borrow mut` call (`nextEvent` among them) is
      allowed while it is used (N0241).
    - **Events.** A change gives one `Composition` only when the text or the caret differs.
  - **Backends.** macOS: the content view is an `NSTextInputClient`, and keys go through `interpretKeyEvents:`, except
    those with ⌘ or Control outside a composition. Windows: the IMM32 messages, with `GCS_COMPSTR` and
    `GCS_CURSORPOS` as the composition and `GCS_RESULTSTR` as `Text`; off removes the window's input context. X11: an
    XIM input context, over the spot where the input method offers it: the input method draws the composition, and
    **X11 gives no `Composition` events**.
- **Raw keys** (ADR 0296), for a window that passes the keyboard on (a virtual machine, a remote desktop):
  - **`w.setRawKeys(on: bool) -> bool`** (`borrow mut`) turns them on or off; off until asked for. It is true when the
    window can give them (macOS, Windows, X11, Wayland, a scripted window) and false on iOS and Android, where nothing
    changes; in the interpreter no window opens.
  - While on, every key of the keyboard is `RawKey(usage, down)` and nothing else: `usage` is the key's USB HID usage
    on the Keyboard/Keypad page (0x07), a position the same on every system and layout (`0x04` is the key a US layout
    labels A, `0xE0`–`0xE7` left and right Control, Shift, Alt/Option and ⌘/Windows). Modifiers are keys, each with
    its down and up; Caps Lock gives a down and an up at each press. A key with no usage is not reported. The
    system's auto-repeat gives nothing: a down comes once until its up.
  - The keyboard gives no `Key`, `Text` or `Composition`, and the input method is off (it returns as the program
    left it when raw keys go off). A menu's key equivalents, ⌘Q and ⌘W, and Windows' Alt menu and Alt+F4 are the
    program's keys; the close button still gives `Closed`. Keys the system keeps (⌘Tab, Ctrl+Alt+Del, a compositor's
    shortcuts) are not seen.
  - Losing focus, or turning raw keys off, gives `RawKey(usage, false)` for every key reported down and not up, so
    nothing stays held. Pointer events are unchanged.
  - **Backends.** macOS: `keyDown:`/`keyUp:`'s `keyCode`, and `flagsChanged:` with the device-dependent bits for left
    and right modifiers. Windows: the scan code and extended bit of `WM_KEYDOWN`/`WM_SYSKEYDOWN`. X11: the key code
    less 8, unfiltered by the input method. Wayland: `wl_keyboard.key`'s evdev code. A scripted window reads
    `mackey:CODE,DOWN`, `winkey:SCAN,DOWN` (`0xE000` for the extended bit) and `evdevkey:CODE,DOWN` items through the
    same tables.
- **The clipboard** (ADR 0141), as UTF-8 text:
  - `w.setClipboardText(text: StringView)` is `Result<void, WindowError>`: `Resources` when the system refuses, or,
    on X11, when the text is larger than one request carries;
  - `w.clipboardText(out: borrow mut String)` is `bool`. It appends the clipboard's text to `out`, and is false, with
    `out` unchanged, when the clipboard holds no text, its text is not valid UTF-8, or memory ran out.
  - **Backends.** macOS: the general pasteboard's `NSPasteboardTypeString`. Windows: `CF_UNICODETEXT`. X11: the
    `CLIPBOARD` selection as `UTF8_STRING`. The window owns it after a set and answers other programs while the program
    polls. A read waits up to one second for the owner.
- **Menus** (ADR 0146). A `Menu` is a plain owned value: top-level menus in order, each a list of items and
  separators. There are no submenus.
  - **Building.** `Menu.create()` is empty. `m.addMenu(title)` starts a top-level menu, `m.addItem(id: u32, title,
    shortcut: MenuShortcut?)` adds an enabled, unchecked item to the last one, and `m.addSeparator()` a line; each is
    `Result<void, AllocError>`, copies its title, and on an error leaves `m` as it was. `m.setEnabled(id, bool)` and
    `m.setChecked(id, bool)` change every item with that id, and allocate nothing. Ids are the program's choice.
  - **`MenuShortcut { key: WindowKey, modifiers: WindowModifiers }`.** An `Other` key, `Back`, a `Function` outside 1
    to 12, and a `Character` that is not a printable scalar show no shortcut.
  - **`w.setMenu(menu: borrow Menu)`** is `Result<void, WindowError>`. It shows the menus as the window's, replacing
    those it showed, and an empty `Menu` removes them. The window keeps a copy, so a change to `menu` shows when it is
    set again. It is `Unsupported` on X11, and for a menu with an item or separator before its first `addMenu` or with
    more than 4096 entries; `Resources` when the system refuses. On an error the window's menus stay as they were.
  - **`w.nextMenuChoice()`** is `u32?`: the id of the next item the user chose in the window's menus, in order, or
    null. It never blocks. A queued choice ends `waitFrame`, `waitEvent` and `Window.waitAny` as an event does. A
    window keeps at most 64 choices that the program has not taken: past that, the newest are lost.
  - **macOS:** the application's main menu. Its first menu is the application's: About, Hide (⌘H), Hide Others
    (⌥⌘H), Show All and Quit (⌘Q), with the process's name. The program's menus follow it.
    - **One menu bar.** The last `setMenu`, of any window, wins, and that window receives the choices. When it is
      dropped, its menus leave the bar, and the application's menu stays.
    - **Quit** queues `Closed` in every window of the program.
    - **Shortcuts.** A key down that is the shortcut of an enabled item is that item's choice, and gives no `Key`
      event, nor does its release. A disabled item's shortcut is a `Key`. The menu sees a key before the input method,
      except while it composes. Without an item that takes them, ⌘Q and ⌘W queue `Closed` in their window, with
      Command alone: with Option, Control or Shift held too (⌥⌘W), the key is a `Key` event, the program's own.
  - **Windows:** the window's own menu bar, destroyed with it.
    - **Shortcuts** are shown only, as text after the title such as "Ctrl+Shift+S" (`command` is "Win"). The key is
      a `Key` event, which the program acts on.
    - A title's `&` is shown as itself. Alt alone, or F10, opens the menu bar.
    - The content keeps its size: the window grows by the menu bar, unless it is maximized.
  - **X11** has no menu bar: the program draws its menus.
- **Status items** (ADR 0334). A `StatusItem` is an icon in the menu bar (macOS's `NSStatusItem`) or the notification
  area (Windows' tray), with a menu; a move type, removed when dropped, used on the program's first thread only.
  - **`StatusItem.create()`** is `Result<StatusItem, WindowError>`: an item with no icon and no title (Windows shows
    the application's icon until one is set). `Unsupported` on iOS, Android, Linux, FreeBSD and in the interpreter;
    `NotMainThread` off the window thread, which a status item claims as an open does (ADR 0201); `Resources` when
    the system refuses.
  - **`s.setSymbol(name)`** (an SF Symbol, drawn as a template; `Unsupported` on Windows and for a name macOS does not
    know) and **`s.setImage(png: Slice<u8>, template: bool)`** (a PNG's bytes, 18 points high on macOS, the small
    icon's size on Windows; a template image's alpha is drawn in the bar's ink, macOS only; `Unsupported` for bytes
    that are no PNG the system reads) are `Result<void, WindowError>`; on an error the icon stays as it was.
  - **`s.setTitle(text)`**: the text beside the icon on macOS, the tooltip on Windows (127 UTF-16 units at most).
  - **`s.setMenu(menu: borrow Menu)`** is `Result<void, WindowError>`: the entries of the `Menu`'s one top-level menu,
    whose title is not shown, shown when the item is clicked; shortcuts are not shown, and a disabled item is a line
    that cannot be chosen. An empty `Menu` removes it, and a click is then a choice of id 0. `Unsupported` for a
    `Menu` with more than one top-level menu, or an entry before it. The item keeps a copy.
  - **`s.nextChoice()`** is `u32?`, as `nextMenuChoice`; at most 64 are kept. **`s.waker()`** is a `WindowWaker`.
  - **Waiting.** `Window.waitAny` counts status items as windows: a queued choice or a status item's wake ends it,
    and with no window open it takes the system's events while it sleeps. The system runs an open menu until it
    closes, inside the wait: a choice, or a wake made meanwhile, ends the wait when it closes.
  - **macOS:** while a program has a status item and no window open it is an accessory application (no Dock icon);
    opening a window makes it regular and brings it in front, and closing its last window makes it an accessory again.
    A panel (`WindowStyle.Panel`) does not count. Closing the last window never ends the program. No bundle is needed.
  - **Windows:** `Shell_NotifyIconW` on a hidden window of the runtime's, which adds the icons again when Explorer
    restarts (`TaskbarCreated`); a left or right click shows the menu with `TrackPopupMenuEx`.
  - **Scripted:** with `CEESAFE_WINDOW_SCRIPT` set a status item is scripted: it chooses the ids of
    `CEESAFE_STATUS_SCRIPT` ("3,5"; one the user could not choose is passed over), one whenever none is queued, and
    writes each change to `CEESAFE_STATUS_DUMP` as a line (`open`, `symbol NAME`, `image N bytes`, `title TEXT`,
    `menu N items` then `item ID [disabled] [checked] TITLE` and `separator`, `close`).
- **Video views** (ADR 0335). A `VideoView` is a video file played inside a window, in a layer under its pixels, as
  call video's (ADR 0279): the program places it in a rectangle it leaves transparent and draws its own controls over
  it. A move type; at most four at once; dropped, it stops and goes, and with nothing else under them the window's
  pixels are opaque again.
  - **`VideoView.open(window, path)`** is `Result<VideoView, WindowError>`: loaded and paused at the start, shown
    nowhere yet. `Resources` when there is no file at `path`, or four are open; `NotMainThread` off the window
    thread; `Unsupported` on Windows, Linux and FreeBSD (`VideoPlayer.show` and `Launcher.openFile` remain). A file
    the system cannot play opens, and its `duration` stays null.
  - **`v.place(box: WindowBox?)`**: the rectangle in points from the window's top left; the video fitted inside at
    its own shape, centred (black around it on iOS and macOS); null hides it.
  - **`v.play()`** (from the start again after the end), **`v.pause()`**, **`v.seek(milliseconds)`** (clamped to the
    length; exact on iOS and macOS, the closest frame on Android), playing or paused as it was.
  - **`v.position()`** is `u64` and **`v.duration()`** `u64?` (null until known), in milliseconds; **`v.playing()`**
    and **`v.ended()`** (from the end until the next `play` or `seek`) are `bool`. None blocks; there are no events, so
    a program that shows the time played redraws while it plays.
  - **iOS and macOS:** `AVPlayer` and `AVPlayerLayer` (`AVLayerVideoGravityResizeAspect`) in the window's host layer,
    under a call's layers. iOS's audio session is Playback while a view plays, outside a call, and its category before
    comes back when nothing plays.
  - **Android:** `MediaPlayer` on a `SurfaceView` in the parent behind the window that call video uses (`Under`),
    fitted inside the box from the video's size; media audio.
  - **Scripted:** a scripted window's views take any file that is there; the length is `CEESAFE_VIDEO_LENGTH` ms
    (default 10000), the position moves with the clock while playing, and each call is a line of
    `CEESAFE_VIDEO_DUMP` (`open PATH`, `place X Y W H`, `hide`, `play`, `pause`, `seek MS`, `close`).
- **File dialogs** (ADR 0146). `FileDialog`'s static functions run the system's dialog, modal, and return when the
  user answers:
  - `FileDialog.openFile(window: borrow mut Window, title: StringView, extensions: StringView)` is
    `Result<String?, WindowError>`: an existing file, or null when the user cancelled;
  - `FileDialog.openFiles(window, title, extensions)` is `Result<Vector<String>, WindowError>`: one or more files,
    or none when the user cancelled;
  - `FileDialog.saveFile(window, title, suggestedName: StringView, extensions)` is `Result<String?, WindowError>`:
    where to save, the name field starting as `suggestedName`. The system asks before an existing file is chosen, and
    the program writes the file;
  - `FileDialog.chooseFolder(window, title)` is `Result<String?, WindowError>`: an existing folder.
  - `FileDialog.exportFile(window, title, file: StringView, suggestedName)` (ADR 0158) is `Result<bool,
    WindowError>`: the existing file at `file` is given to the user to save where they choose, under
    `suggestedName` unless they change it; true when it was saved, false at a cancel. The file is left as it is. On
    the desktop systems and for a scripted window it is `saveFile`'s dialog, then a copy to the chosen path; on iOS
    and Android the system's picker saves it. `Resources` when the file cannot be read or the copy written.
  - **On iOS and Android** (ADR 0158) a program has no paths outside its own folders. `openFile` and `openFiles`
    show the system's document picker and return the paths of copies of the picked documents in the app's own
    temporary folder (iOS: the picker asked for copies; Android: copied by the runtime into the cache folder), named
    as the documents are: reading them is reading the documents, writing them does not change the documents.
    `saveFile` and `chooseFolder` are `Unsupported`: a program saves with `exportFile`. The dialogs have no title
    there. iOS: `UIDocumentPickerViewController`, presented by the window's view controller, the run loop running
    inside the call until this dialog's picker has answered and left the screen; `extensions` become uniform types.
    Android: the Storage Access Framework (`ACTION_OPEN_DOCUMENT`, `ACTION_CREATE_DOCUMENT`), started and answered
    through `org.ceesafe.window.Picker`, a fragment without a view in the runtime's embedded dex (ADR 0157), the
    program's thread waiting inside the call; `extensions` become MIME types; the activity's end is a cancel.
  - **The photo library and the camera** (ADR 0265): `MediaPicker.pick(window, photos: bool, videos: bool, limit:
    u32)` is `Result<Vector<PickedMedia>, WindowError>`, up to `limit` items (0 is 1), empty at a cancel, `Unsupported`
    for neither kind; `MediaPicker.capture(window, kind: MediaKind)` is `Result<PickedMedia?, WindowError>`, null at a
    cancel; `MediaPicker.captureVideo(window, seconds: u32)` (ADR 0374) is `capture`'s video at most
    `seconds` long (iOS's `videoMaximumDuration`; Android's `EXTRA_DURATION_LIMIT`, which a camera's app may ignore);
    `MediaPicker.canCapture(kind)` is `bool`. A `PickedMedia` is a `path` (a copy in the app's temporary
    folder, as the open dialogs' are) and a `kind`, `MediaKind.Photo` or `Video`, by the file's extension. A photo
    is JPEG (HEIC and HEIF made JPEG at 0.9), or a PNG, GIF or WebP as it was; a video is as the system gives it. A
    capture is also kept in the system's gallery. iOS: `PHPickerViewController` (no permission; the compatible
    representation) and `UIImagePickerController` (the app's `NSCameraUsageDescription`, and
    `NSMicrophoneUsageDescription` for a video, or `capture` is `Resources`; added to Photos when it has
    `NSPhotoLibraryAddUsageDescription`). Android: the system's photo picker, or `ACTION_GET_CONTENT` before it, and
    the camera's app writing to a new `MediaStore` item, through `Picker` (`CAMERA`, when declared, and before Android
    10 `WRITE_EXTERNAL_STORAGE`, asked first; refused is `Resources`). Desktops and scripted windows: `pick` is the
    open dialog for the photos' and videos' extensions, `capture` is `Unsupported` and `canCapture` false (a scripted
    window's `dialog` item answers `capture` too).
  - **Sharing and opening** (ADR 0268): `ShareSheet.share(window, paths: Slice<StringView>, text: StringView)`,
    `Launcher.openFile(window, path: StringView)` and `Launcher.openLink(window, url: StringView)` are each
    `Result<void, WindowError>`. `share` offers the files and the text (either may be empty, not both) to other apps,
    returning when the sheet closes on iOS and at once elsewhere; whether the user shared is not answered. `openFile`
    opens the file with the system's app for its type; `openLink` opens an `http:`, `https:`, `mailto:` or `tel:` link
    (any other scheme is `Unsupported`, checked by lib/std, as are an empty path, a path holding a line break, and a
    share of nothing). `Unsupported` also when no app opens it, and for `share` on Windows, Linux and FreeBSD;
    `Resources` when a file is not there or the system refused. iOS: `UIActivityViewController`,
    `UIDocumentInteractionController` (a preview, or the apps that open the file) and `UIApplication`'s `openURL:`.
    Android: `ACTION_SEND` (`ACTION_SEND_MULTIPLE`) through the chooser and `ACTION_VIEW`, through `Sharing`, each file
    as `content://<package>.ceesafe.files/<path>` with a read grant for that URI; the provider, `org.ceesafe.Files`, is
    the APK's (its packer declares it), and an app without it is `Unsupported`. macOS: `NSSharingServicePicker` beside
    the window and `NSWorkspace`'s `openURL:`. Windows: `ShellExecuteW`. Linux and FreeBSD: `xdg-open`, started in the
    background (`Unsupported` when it is not on `PATH`). A scripted window's `dialog` item answers each, as `Ok`.
  - **Haptics** (ADR 0270): `Haptics.play(window, kind: HapticKind)` plays `Light`, `Medium`, `Heavy`, `Selection`,
    `Success`, `Warning` or `Error`, and returns nothing; `Haptics.available(window)` is `bool`. iOS: the feedback
    generators (an iPhone; an iPad has none); Android: the window's view's `performHapticFeedback`, on the activity's
    thread (the user's touch-feedback setting applies, no permission; `CONFIRM` and `REJECT` from API 30), `available`
    when there is a vibrator; macOS: `NSHapticFeedbackManager` (a Force Touch trackpad). Windows, Linux, FreeBSD and a
    scripted window: nothing, and `available` false.
  - **A dark or a light content** (ADR 0445): `window.setDarkMode(dark: bool)` says which the program draws, for what
    Android draws over it: the icons of the status and navigation bars, light over a dark content and dark over a light
    one (the navigation bar's from Android 8). Until the first call the activity's theme decides. Elsewhere, and in a
    scripted window, nothing.
  - **Contacts** (ADR 0271): `Contacts.read(window)` is `Result<Vector<Contact>, WindowError>`, every contact of the
    address book after the system's permission (`Resources` when refused, or when the app does not declare why:
    `READ_CONTACTS` on Android, `NSContactsUsageDescription` on iOS and macOS); `Contacts.pick(window)` is
    `Result<Contact?, WindowError>`, the system's picker, with no permission, null at a cancel. A `Contact` is a `name`
    (given and family, else the organization) and its `phones`. iOS and macOS: `CNContactStore` (and iOS's
    `CNContactPickerViewController`); Android: `ContactsContract`'s phone numbers, and `ACTION_PICK` on them (one
    number). Windows, Linux, FreeBSD and the Mac's `pick`: `Unsupported`. A scripted window's `dialog` answer is
    `name:number:number|name:number`.
  - **Google accounts** (ADR 0372): `GoogleAccount.authorize(window, scope, account, stale)` is
    `Result<GoogleAccount?, WindowError>`, the `name` (e-mail address) of a Google account on an Android phone and an
    access `token` for `scope`; null when the person cancelled. An empty `account` shows the system's chooser; `stale`
    is a token to forget first. `Resources` without a connection or when Google does not know the app (its package and
    signing certificate), `Unsupported` with an empty scope and on every other system. A scripted window's `dialog`
    answer is `name|token`.
  - **Permission states** (ADR 0331): `Permission` is `Microphone`, `Camera`, `Notifications`, `Photos`, `Contacts`
    or `Location`;
    `PermissionState` is `Allowed`, `Limited`, `NotAsked`, `Blocked`, `Restricted` or `Off`.
    `Permissions.state(window, permission)` is `Result<PermissionState, WindowError>` and shows nothing;
    `Permissions.request(window, permission)` is the same type and shows the system's prompt only from `NotAsked`
    (`Resources` when an iOS app does not say why it asks); `Permissions.openSettings(window)` is
    `Result<void, WindowError>`, the app's page in the system's settings (iOS `app-settings:`, Android
    `ACTION_APPLICATION_DETAILS_SETTINGS`; macOS and Windows the privacy settings; `Unsupported` on Linux and FreeBSD).
    iOS and macOS: `AVCaptureDevice`'s, `PHPhotoLibrary`'s (read-write), `CNContactStore`'s and `CLLocationManager`'s
    statuses (location switched off for the device is `Off`, there and on Android); Android: the
    permissions, with the runtime's record of those it has requested (a requested one denied with no rationale is
    `Blocked`); Windows: the consent store's microphone and camera switches (`Off`), the rest `Allowed`; Linux and
    FreeBSD: `Allowed`. The notifications' state is `ceesafe_rt_notify.c`'s (`Unsupported` where `Notifications`
    is). Dialog kinds 16 and 17. A scripted window answers `state` from its `permission:NAME:STATE` items
    (`NotAsked` without one), a request from `NotAsked` from its next `dialog` item (`granted`, `limited`, else
    `Blocked`), and `openSettings` takes its next `dialog` item.
  - **Where the device is** (ADR 0463): `Locator.start(window, LocateFor.App)` is `Result<Locator, WindowError>`: the
    permission (once), then a position a second at the most while the app is in front; `Resources` when it is refused or
    not declared, location is switched off, or another locator runs. `next()` is `Result<Position?, WindowError>` and
    never waits: the newest position since the last call, never one measured more than ten seconds before the start (ten
    minutes on Android with the approximate permission alone, for which the system measures no more often), null for
    none, and `Resources` when there will be no more. A `Position` is `latitude` and `longitude` (degrees, WGS 84),
    `accuracy` (metres, -1 when not known) and `at` (milliseconds since 1970). A locator may be read on another thread than the window's, and stops at
    its drop. iOS and macOS: `CLLocationManager` (the app's `NSLocationWhenInUseUsageDescription`); Android:
    `LocationManager`, its fused provider from Android 12, else the satellites' and the network's. Windows, Linux and
    FreeBSD: `Unsupported`. A scripted window gives its `position:LAT,LON,METRES` items, one a call, `at` a second apart
    from 1000. `LocateFor.Sharing(title, text, stop)` goes on in the background, the screen locked or not, once started
    while the app is in front: a position once in five seconds at the most, when the device has moved by ten metres or
    its place is known more exactly by as much, and the newest one that was held back when its turn comes. The app is
    packed for it (iOS: the background mode `location`; Android: the service `org.ceesafe.LocationService`, of the type
    `location`), else `Unsupported`; macOS needs nothing. Android shows a notification with the three texts meanwhile:
    its title, its text and its button, which ends the sharing: `next()` is then `Resources` and `stopped()` true.
  - **Voice notes** (ADR 0272): `AudioRecorder.start(window, path)` is `Result<AudioRecorder, WindowError>`: the
    microphone's permission (once; `Resources` when refused), then AAC at 44.1 kHz, mono, in an MPEG-4 file at `path`;
    `level()` is `f32` (0 to 1), `stop()` `Result<u64, WindowError>` (milliseconds), `cancel()` deletes the file, and a
    recorder dropped without `stop` is cancelled. `AudioPlayer.open(path)` is `Result<AudioPlayer, WindowError>`, with
    `play`, `pause`, `seek(ms)`, `position()`, `duration()` (milliseconds) and `playing()`, closed at its drop. iOS and
    macOS: `AVAudioRecorder` and `AVAudioPlayer` (the app's `NSMicrophoneUsageDescription`); Android: `MediaRecorder`
    and `MediaPlayer` (`RECORD_AUDIO`). Windows, Linux and FreeBSD: `Unsupported`. A scripted window answers the
    permission with its next `dialog` item (none: refused).
  - **Call audio** (ADR 0277): `CallAudio.start(window, speaker)` is `Result<CallAudio, WindowError>`: the microphone's
    permission (as a voice note's), then the microphone and the speaker at once, 48 kHz mono `i16` samples, through
    the system's voice processing (echo cancellation, noise suppression, gain control); one at a time. `read(mut into)`
    gives the samples captured since (as many as fit), `write(samples)` queues samples to play and gives how many it
    took (a second's worth waits at most), `queued()` how many wait; none of them waits, and async code may call them
    (with `setMuted` and `setSpeaker`), as it may not `start` or the drop. `CallAudio.startGranted(speaker)` starts without asking the permission, for code without a window (a call
    answered on the system's call screen in the background, ADR 0278). `setMuted(on)` makes `read`
    give zeros; `setSpeaker(on)` routes to the loudspeaker or the earpiece (phones). Stopped at its drop. iOS and macOS:
    a VoiceProcessingIO audio unit (iOS's session PlayAndRecord in VoiceChat mode); Android: `CallAudio.java`'s
    AudioRecord from `VOICE_COMMUNICATION` with the AcousticEchoCanceler, NoiseSuppressor and AutomaticGainControl it
    has, an AudioTrack for voice communication, the AudioManager in communication mode. Windows (ADR 0281): the
    Voice Capture DSP in system mode (the default microphone, the default output's echo cancelled, noise suppression
    and gain control) at 16 kHz, interpolated to 48 kHz, and a WASAPI shared stream on the default output; there is
    no permission to ask (the system's privacy settings allow the microphone or not, and a refused or missing device
    is `Resources` at the start), and `setSpeaker` does nothing. Linux (ADR 0288): PipeWire's echo canceller
    (`libpipewire-module-echo-cancel` with WebRTC's processing) loaded into the call's own context, whose source (the
    default microphone, the echo taken out) the call captures and whose sink (the default output, the echo's
    reference) it plays to, its nodes at session priority 0 so they never become the desktop's defaults; without the
    canceller, the default microphone and output; no permission is asked, as on Windows. FreeBSD: `Unsupported`. A
    scripted window answers the permission with its next `dialog` item (none: refused).
  - **Desktop sound** (ADR 0282): `DesktopSound.start()` is `Result<DesktopSound, WindowError>`: what the computer
    plays, without this process's own sound, 48 kHz mono `i16`; one at a time. `read(mut into)` gives the samples
    played since (as many as fit) and never waits; stopped at its drop. Windows 10 2004 or later: WASAPI's process
    loopback excluding this process's tree (so a call's audio it plays, and its children's, are left out); macOS 13 or
    later: ScreenCaptureKit's audio of the main display with `excludesCurrentProcessAudio`, which needs the process's
    Screen Recording permission (`Resources` without it: a program without a window cannot ask). Linux (ADR 0288):
    a PipeWire capture that the session manager links to nothing; the runtime links every playback stream whose
    process is neither this one nor a descendant of it to it, port by port, as they come and go, and makes the mix
    mono. iOS, Android and FreeBSD: `Unsupported`.
  - **Sound output** (ADR 0302): `SoundOutput.start(rate, channels)` is `Result<SoundOutput, WindowError>`: a
    program's own sound to the default output, interleaved `i16` at `rate` (8000 to 192000) with one or two
    `channels` (`Unsupported` otherwise); no microphone, no permission, no voice processing; several at once, the
    system mixing them; no window needed. `write(samples)` puts whole frames into a second's ring and never waits,
    giving how many samples it took (fewer when the ring is full); `queued()` is the frames not yet played;
    `underruns()` counts the times the system found the ring dry after something was written (it plays silence then);
    `setVolume(v)` (0.0 to 1.0) and `setMuted(on)` are the stream's own; stopped at its drop. macOS: a DefaultOutput
    audio unit, which follows the user's choice of output and converts the format; Linux: a PipeWire playback stream on
    a thread loop of its own. Windows, iOS, Android and FreeBSD: `Unsupported`.
  - **Desktop control** (ADR 0283): what a remote-support tool needs of the desktop it shares, with no window.
    `DesktopAccess.screen()` and `input()` are `bool`s: macOS's Screen Recording and Accessibility permissions;
    Windows, a signed-in, visible desktop for both; `DesktopAccess.ask()` shows macOS's prompts (nothing elsewhere).
    `DesktopPicture.capture(longest, mut into)` is `Result<DesktopSize, WindowError>`: the main display scaled so its
    longer side is at most `longest` (its shape kept, never enlarged), with the pointer, as 3-byte blue-green-red
    pixels in rows `width * 3` bytes apart, top first, `into` resized to fit (macOS 14 or later: ScreenCaptureKit's
    screenshots; Windows: GDI). `DesktopInput.start()` gives synthetic input (macOS: CGEvent; Windows: SendInput):
    `pointer(x, y, buttons)` with `x` and `y` 0 to 65535 across the main display and buttons left 1, right 2, middle
    4 (a changed button is pressed or let go there; with none changed and one held, a drag), `scroll(lines,
    columns)` at most 120 each way, `text(codepoint)` typed whatever the layout, `key(key, modifiers)` with a
    `WindowKey` (a `Character` as a US layout's key) and modifiers shift 1, control 2, alt 4, command or the Windows
    key 8, and `release()`; its drop lets go of the buttons it holds. `SystemClipboard.open()` is the system's
    clipboard without a window (macOS: NSPasteboard; Windows: through a hidden window of the runtime's, which owns
    what is put on it): `changes()` a counter that moves with its contents, `text()` its text when it holds text and
    no files, `files()` the paths of its copied files, `setText(text)`, `setFile(path)` (one file, as a file
    manager copies one), `clear()`. Without the permission, `Resources`. Linux (ADR 0286): one remote desktop session
    of xdg-desktop-portal's for the process, started at the first picture or input, with one monitor's screen cast
    (the cursor drawn in): the desktop asks the user once (GNOME's "Share screen" dialog, two minutes to answer;
    `Resources` past that or on a refusal), and the restore token it gives is kept in
    `$XDG_STATE_HOME/ceesafe/desktop-<program>.token` (`~/.local/state` without the variable), so later processes of
    the program start without asking while the user's choice stands. Pictures come over PipeWire (the latest frame
    kept, averaged down to the size asked); input is the portal's absolute pointer, buttons, discrete scroll steps and
    keysyms (text by its keysym, keys by their names'); `DesktopAccess`'s answers are true where there are a session
    bus and PipeWire. `SystemClipboard` (ADR 0288) is the portal's Clipboard on that session, asked for before it
    starts (`open()` starts it, and is `Unsupported` when the desktop does not give the clipboard): a new owner moves
    `changes()`, `text()` reads the offered text once per change (none while files are offered), `files()` the local
    paths of an offered URI list (`text/uri-list`, or GNOME Files' `x-special/gnome-copied-files`), `setText` and
    `setFile` offer this program's text or file (its `file:` URI in both list types) and answer each paste with it;
    `clear()` offers nothing. iOS, Android and FreeBSD: `Unsupported` (the two `DesktopAccess` answers false).
  - **Incoming calls** (ADR 0278): `IncomingCalls` for calls that ring while the app is not running. iOS: an app
    with the `voip` background mode (CeeUI's packer's `--calls`) starts a PushKit registry and a CallKit provider as it
    launches; a VoIP push is reported to CallKit at once from its payload's `callId`, `fromName` (or `fromPhone`) and
    `video`. Android: a call push (data `kind` "call") while the program is not running shows a full-screen call
    notification (the packer's PushService), and its choice reaches the program through CeeUI's CallChoice activity
    (a system property) or the launch intent. `IncomingCalls.voipToken()` is `String?` (iOS's VoIP token, hex);
    `next()` is `IncomingCallEvent?` (`kind`: `Ringing`, `Answered`, `Declined`, `Ended`, `Muted`, `Unmuted`; `callId`;
    `name`); `ring(callId, name)` shows a call the program learnt of itself as the system's (CallKit's incoming call,
    Android's call notification); `answer(callId)` answers one the system shows from the program's own Accept (iOS:
    CallKit's answer, so CallKit activates the audio session, which `CallAudio.start` then waits for, up to 5 s;
    Android: the notification goes); `end(callId)` takes the system's call away, and its call to join.
    `offer(callId, title, text)` (ADR 0316) shows a call to join, quietly: Android's heads-up notification on a
    channel of its own ("Calls to join", no sound, one vibration) with Join, gone after 40 s; iOS's local notification
    (`Notifications.show`, the id `call:<callId>`). Joining it gives `Answered`; a swipe gives nothing. Windows, Linux,
    FreeBSD and macOS: none.
  - **Call video** (ADR 0279): `CallVideo.start(window, settings)` is `Result<CallVideo, WindowError>`: the camera's
    permission (dialog kind 15), then the camera (`VideoSettings.call()`: the front one, 720 by 1280 portrait, 30 a
    second, 1.5 Mbit/s; the phones take their camera's whole 4:3 view, 960 by 1280) encoded as H.264 Constrained
    Baseline by the system. `take()` is `EncodedFrame?` (`data`, Annex B with the SPS and PPS before an IDR; `timestamp`
    at 90 kHz from the capture clock; `keyframe`), at most eight waiting. `show(accessUnit)` is `bool`: the other side's
    access unit decoded and shown by the system in a layer under the window's pixels, false while the decoder waits
    for a keyframe. `place(remote, preview)` puts the remote video and the camera's preview at `WindowBox`es (points;
    null hides one); from the first, the window's pixels are shown with their alpha over them, and the program leaves
    those rectangles transparent. The remote video fills its rectangle but keeps 60% of the picture across. Up to four
    remote streams (ADR 0317), each with its own decoder and view, for a call of several: `showFrom(stream,
    accessUnit)` is `show` for stream 0 to 3 (`show` is stream 0; false above 3), `placeStream(stream, box)` places
    one (stream 0 is `place`'s remote; every stream under the preview), and `endStream(stream)` stops its decoder and
    takes its view away until it is used again.
    `requestKeyframe`, `setBitrate` and `setCamera` steer the encoder. `take`, `setBitrate`, `requestKeyframe`,
    `setCamera` and `show` have no effects. iOS and macOS: AVCaptureSession, VTCompressionSession,
    AVSampleBufferDisplayLayer, AVCaptureVideoPreviewLayer; Android: `CallVideo.java` (Camera2, MediaCodec,
    SurfaceViews behind the window); Windows, Linux and FreeBSD: `Unsupported`.
  - **Video** (ADR 0273): `VideoPlayer.show(window, path)` is `Result<void, WindowError>`: the video in the system's own
    player over the app (iOS AVPlayerViewController, macOS an AVPlayerView window run modally, Android a full-screen
    VideoView with a MediaController), returning when the user closes it; `Resources` when there is no file or it
    cannot be played; Windows, Linux and FreeBSD `Unsupported`. A scripted window takes its next `dialog` item.
  - **A code scanner** (ADRs 0274 and 0361): `CodeScanner.openFor(window, codes, title)` is
    `Result<CodeScanner, WindowError>`: the camera's permission (once; `Resources` when refused), then the back camera's
    picture full screen over the app with Cancel and `title`, until the scanner is dropped or the user closes it.
    `codes` is `ScanCodes.Qr`, `Barcodes` (EAN-13, of which UPC-A is the part that starts with 0, EAN-8, UPC-E,
    Code 128, Code 39 and ITF-14) or `All`; `open(window)` is for QR codes, with the title "Scan the QR code". `poll()`
    is `Result<ScanState, WindowError>` and never waits: `Code` (iOS reads the codes: `code()`), `Frame` (Android gives
    frames: `luminance()`, `width()` by `height()`, for the program's decoder), `Closed`, or `Waiting`. Windows, Linux, FreeBSD and macOS `Unsupported`; a scripted window
    has no scanner.

  The rules:
  - **Paths** are absolute and UTF-8. One that is not valid UTF-8 is `Unsupported`.
  - **`extensions`** is a comma-separated list of file name extensions, such as `"png,jpg"`. Spaces and a leading
    dot are ignored. The dialog offers only those files, and empty offers every file.
  - **`window`** owns the dialog. A `Window` is on the program's first thread only, so the dialogs are too.
  - **While a dialog runs** the program does not run, so it repaints none of its windows: the system shows their
    last frames, and on X11 the runtime repaints them from the last frame presented. macOS's panel takes all of the
    program's input meanwhile. On Windows, the owner gets none, and other windows queue theirs. On Linux every window
    queues its input, since the dialog is another program.
  - **Backends.** macOS: NSOpenPanel and NSSavePanel, run application-modal, the extensions as UTTypes from
    macOS 11. Windows: `IFileOpenDialog` and `IFileSaveDialog` through COM, from `ole32.dll` loaded at the first
    dialog. Linux: `zenity --file-selection`, or `kdialog` (first under KDE), found on `PATH`; with neither, every
    dialog is `Unsupported`. That program's exit status 1 is a cancel, and any status but 0 or 1 is `Resources`.
- **File drops** (ADR 0150). A person may drag files from another program (Finder, Explorer, a file manager) onto a
  window and drop them there:
  - **`w.nextDrop()`** is `WindowDrop?`: the next drop on the window, in order, or null. It never blocks. `WindowDrop`
    is `{ x: f32, y: f32, paths: Vector<String> }`: where the files were dropped, in points from the content's top
    left as pointer events are, and their paths, absolute and UTF-8, in the order the system gives them. A path that
    is not valid UTF-8 (possible on Linux), or that memory ran out for, is left out, and a drop with no path left is
    skipped. Drops are queued beside the events, so no `WindowEvent` variant is added. A queued drop ends `waitFrame`,
    `waitEvent` and `Window.waitAny` as an event does. A window keeps at most 64 drops that the program has not taken:
    past that, the newest are lost.
  - **`w.dragOver()`** is `WindowDragOver?`: while a drag of files is over the window, `{ x: f32, y: f32, count: u32 }`,
    where the pointer is and how many files the drag holds (paths that are not UTF-8 included), and null otherwise.
    It gives no paths before the drop. It is the window's state as of the last system event the window took. A change
    of it (the drag entering, moving or leaving) ends `waitFrame`, `waitEvent` and `Window.waitAny` as a wake does:
    the current wait, or the next one at once. A drop ends the drag, so after it `dragOver` is null.
  - **Only files.** A drag that holds no file, such as text or an image's data, is refused: the window gives the
    system no drop operation, so it shows no drop, and the window gives neither a drag nor a drop. The window takes
    the files as a copy: it answers with the system's copy operation, or, where the source allows no copy, a link
    (macOS: generic, then link); a source that allows only a move is refused, since the program does not move them.
  - **Backends.** macOS: the content view registers for `NSPasteboardTypeFileURL` and is an `NSDraggingDestination`;
    the files are the pasteboard's file URLs (`NSPasteboardURLReadingFileURLsOnlyKey`), counted when the drag enters,
    read again at the drop. File promises (a mail's attachment, a photo library's picture) are not files and are
    refused. Windows: an `IDropTarget` registered with OLE, from `ole32.dll` loaded at the first open, which initializes
    OLE on the program's first thread from each window's open to its close; the files are `CF_HDROP`. OLE's target is
    the whole window, but over its frame (the title bar, the border) the window takes no drop, so that on every system
    only the content does. On a thread
    whose COM is multithreaded, OLE cannot be initialized, and the window takes no drops. X11: the XDND protocol,
    version 5 (`XdndAware`). The files are the source's `text/uri-list`, whose `file:` URIs of this host are
    percent-decoded; the window converts it while the drag hovers, so a drag shows in `dragOver` only once the source
    answered, and again at the drop. A list larger than one X11 request (an `INCR` transfer) gives no files.
- **Drags out of a window** (ADR 0315). A program may start the system's drag from its window, of files that exist or
  of promises, items it writes once the drop has landed and the target has said where:
  - **`w.startDrag(items: borrow WindowDragItems) -> Result<u64, WindowError>`** (`borrow mut`): `WindowDragItems` is
    `Files(Vector<String>)` (absolute paths) or `Promises(Vector<WindowPromised>)`, `WindowPromised { name: String,
    folder: bool }` (a name with no `/`). It gives the drag's number (1 and up). Only while a pointer button is held
    that was pressed in the window and whose release has not come; otherwise, with no item or more than 4096, a name
    or path that is not one, or on a backend without drags (all but macOS), `Unsupported`. The operation offered is
    copy, and the image is the system's icon for each item.
  - **`w.nextPromise()`** is `WindowPromise?`, `{ id: u64, drag: u64, index: u32, path: String, folder: bool }`: a drop
    asks for item `index` of drag `drag` at `path`, chosen by the target (a directory if `folder`). The program writes
    it, on any thread, then calls **`w.keepPromise(id, written: bool)`**; the target waits until then, and shows a
    failure. A promise not kept within 10 minutes fails by itself, as do those of a window that closes. Promises are
    queued beside the events (64 at most) and a queued one ends a wait; they may come after the drag's end.
  - **`w.nextDragEnd()`** is `WindowDragEnd?`, `{ drag: u64, dropped: bool }`: dropped where the drop was taken, or
    not (released over nothing, Escape).
  - **macOS**: `beginDraggingSessionWithItems:event:source:` from the latest mouse-down or mouse-dragged event, the
    content view the `NSDraggingSource`; a file is an `NSURL`, a promise an `NSFilePromiseProvider` (`public.data` or
    `public.folder`) whose delegate queues the promise and keeps the target's completion handler until `keepPromise`.
- **Back** (ADR 0233). **`w.setBackWanted(on: bool) -> bool`** (`borrow mut`) says whether the program wants the
  system's Back, and returns whether the window has one: true on Android and for a scripted window, false elsewhere,
  where it changes nothing. Wanted, Back is a `Key(WindowKey.Back, down, repeat, …)` event, its press and its
  release, and the system does nothing with it; not wanted, the default, it is the system's, which ends the window
  (`Closed`; on Android the activity finishes). A program wants Back while it has somewhere to go back to (a page it
  opened, a dialog) and lets it go at its first page, as Android's apps do, so Back leaves the app there. While the
  soft keyboard shows, the input method takes Back first and hides it.
- **Touches** (ADR 0155). On a touch screen each finger can be followed, for gestures that the program recognizes
  itself:
  - **`w.setTouches(on: bool) -> bool`** (`borrow mut`) turns touches on or off and returns whether the system gives
    this window touches: true on iOS and Android and for a scripted window, false on the desktop systems, where it
    changes nothing. While touches are off, the default, the first finger down is the primary pointer
    (`PointerMoved`, `PointerButton`) until it lifts, and other fingers are ignored. While they are on, no finger is
    the pointer: turning them on lifts the pointer (`PointerButton` up) of a finger that was it, and that finger gives
    no touch; turning them off cancels every finger down. A mouse on Android is the pointer either way.
  - **`w.nextTouch()`** is `WindowTouch?`: the next touch, in order, or null. It never blocks. `WindowTouch` is
    `{ id: u32, phase: WindowTouchPhase, x: f32, y: f32, time: u64 }`, `WindowTouchPhase` being `Began`, `Moved`,
    `Ended` or `Cancelled`. `id` is the runtime's number for the finger, from 1, never reused in the window's life;
    `x`, `y` are points from the content's top left; `time` is nanoseconds on the system's clock of input events, of
    which only differences between one window's touches mean anything.
  - **`w.eventOrder()`** and **`w.touchOrder()`** (`borrow`, ADR 0431) are `u64`: the place of the event `nextEvent`
    last returned, and of the touch `nextTouch` last returned, among all the window's events and touches, counted
    from 1 in the order they came; 0 before the first. A program that reads both queues, a frame at a time, puts
    them back in one order by these numbers, so that a tap between two typed letters stays between them. On Android,
    what the input method typed takes its place among the touches by the time it came.
  - **Promises.** Each finger gives one `Began`, then a `Moved` for each change of its place (a move reported with the
    lift comes first, as a `Moved` at the lift's place), then exactly one `Ended` or `Cancelled`. Fingers that are
    down are `Cancelled` at their last place when the system cancels them, the window loses focus, `Closed` is
    queued, or touches are turned off. A window follows at most 32 fingers at once. Touches are queued beside the
    events, so no `WindowEvent` variant is added; a queued touch ends `waitFrame`, `waitEvent` and `Window.waitAny`
    as an event does. A window keeps at most 256 touches not taken: when full, a finger's new `Moved` replaces its
    last queued one if that is a `Moved`, or else the oldest queued `Moved` is dropped, or else the oldest finger whose
    `Began` and end are both queued is dropped whole, so a program never sees half a finger.
  - **Backends.** iOS: the view's `touchesBegan`, `touchesMoved`, `touchesEnded` and `touchesCancelled`, with
    `multipleTouchEnabled`; a finger is its `UITouch`, its time `UITouch.timestamp`. Android: the input queue's
    motion events from a touch screen, each pointer a finger, a batched move's historical samples first; the time is
    the event's (`CLOCK_MONOTONIC`).
- **The safe area** (ADR 0156). **`w.safeArea()`** is `WindowInsets { left, top, right, bottom: f32 }`: how far the
  system covers the content from each of its edges, in points. On a phone that is the status bar, a sensor housing
  or display cutout, the home indicator or the navigation bar, and a screen's rounded corners; the soft keyboard is
  not part of it. The content is still the whole window: a program draws its background to the edges and keeps what
  must be seen or touched inside the insets.
  - **Values.** No inset is negative. All four are zero where the system covers nothing: on the desktop systems,
    and for a scripted window until its script gives a safe area.
  - **Changes.** A new safe area gives `Resized` with the content's size, even when the size is the same (a phone
    turned from one landscape to the other), as a new scale does. A program that lays out again at `Resized`, reading
    `size()`, `scale()` and `safeArea()`, needs nothing else. A rotation is a `Resized` with the new size.
  - **Backends.** iOS: the view's `safeAreaInsets`, read with the size at each poll and wait. Android: the
    activity's root window insets, through JNI on the activity's thread: from Android 11
    `getInsets(systemBars() | displayCutout())`, before it the system window insets and the display cutout's safe
    insets, the larger on each side; they are read again when the window is created, resized, redrawn or focused,
    when its content rectangle changes and when the configuration does, which also reads the density's scale again.
    On Android an activity is destroyed at a rotation, which gives `Closed`, unless its manifest declares
    `android:configChanges` with at least `orientation|screenSize|screenLayout|density`; an app that rotates
    declares it.
- **The soft keyboard** (ADR 0157). On iOS and Android, `setTextInput(true)` also shows the soft keyboard and
  `setTextInput(false)` hides it; the calls and events are ADR 0141's. The window's editor holds only the text being
  composed, so the input method sees no text around the caret: it commits text (`Text`), composes it
  (`Composition`), and its Backspace and Enter are `Key` events, down then up, unless they edit a composition. A
  hardware keyboard types the same way, with no soft keyboard shown.
  - **`w.keyboardInset()`** is `f32`: how much of the content's bottom the soft keyboard covers, in points, never
    more than the content's height; 0 when none shows, with a hardware keyboard, on the desktop systems, and for a
    scripted window until its script gives one. It is not part of `safeArea()` and includes the part of the safe
    area's bottom that the keyboard covers, so a program keeps clear of the larger of the two. A new inset gives
    `Resized` at the content's size. While a screen turns, a system may give insets in passing that it then
    corrects, each with its `Resized`.
  - **`w.setTextInputKind(WindowTextKind)`** (`borrow mut`) takes `Text` (the default), `Number`, `Decimal`,
    `Email`, `Url` or `Password`: the keyboard that text input shows, at once when one is shown; for `Password`,
    the input method neither learns nor suggests. The desktop systems ignore it.
  - **`w.setReturnKey(WindowReturnKey)`** (`borrow mut`; ADR 0161) takes `Default`, `Done`, `Go`, `Next`, `Search`
    or `Send`: what the soft keyboard's Return key says, at once when a keyboard is shown. It is the key's face only:
    the key gives `Key.Enter` whichever it shows, and what Enter does in a field is the program's. The desktop
    systems ignore it.
  - **Backends.** iOS: a hidden `UITextField` in the window's view (`CeeSafeTextField`), first responder while text
    input is on, with automatic capitals, correction and spell checking off since it never holds more than the
    composition: text without a marked range is committed and taken out of the field, the marked text is the
    composition, `deleteBackward` in an empty field is Backspace, Return is Enter; the inset is from
    `UIKeyboardWillChangeFrameNotification`. Android: one Java class, `org.ceesafe.window.InputView`, embedded in
    the runtime as a dex file (`runtime/android`, `tools/gen_android_dex.py`) and loaded from memory
    (`InMemoryDexClassLoader`) at the first `setTextInput(true)`, so an app has no Java of its own. Its
    `InputConnection` gives committed text, the composing text and the keys to the runtime; a hardware keyboard's
    keys that no one took are typed through it too. The program's calls reach the activity's thread through a pipe
    on its looper. The inset is `WindowInsets.getInsets(ime())`, from Android 11 (0 before it). The user's Back
    hides the keyboard without ending text input; a tap on the window then shows it again.
- **The app's life** (ADR 0159). A phone's system takes an app off the screen when the user leaves it, may stop it
  soon after, and may end its process at any time without another word. **`w.nextAppEvent()`** (`borrow mut`) is
  `WindowAppEvent?`: the next of `Background`, `Foreground` and `MemoryWarning`, in order, or null; it never blocks.
  - **`Background`**: the app is off the screen (not merely covered or without focus, which is `Focus(false)`).
    **`Foreground`**: it is on the screen again. They alternate, a window being in the foreground when it opens.
    **`MemoryWarning`**: memory is short; it may come in either state, more than once.
  - **Queue.** App events are queued beside the events, so no `WindowEvent` variant is added; a queued one ends
    `waitFrame`, `waitEvent` and `Window.waitAny`. A window keeps at most 16 not taken, and drops the oldest.
  - **Time to save.** After a program takes `Background`, the system is held off until the program next waits or
    polls (`waitEvent`, `waitFrame`, `waitAny`, `nextEvent`): iOS, a background task, some seconds, which the system
    may cut short; Android, the activity's `onStop` not returning, two seconds at most, and only for a program that
    has called `nextAppEvent`. What the program saves before then is saved; a program saves at `Background`, since
    the process's end is not an event.
  - **In the background** `present` and `presentChanged` show nothing and are `Ok`; waits work as ever.
  - **Backends.** iOS: the scene delegate's `sceneDidEnterBackground:` and `sceneWillEnterForeground:`, the
    application delegate's `applicationDidReceiveMemoryWarning:`, `beginBackgroundTaskWithExpirationHandler:`.
    Android: the activity's `onStop`, `onStart` and `onLowMemory`. Desktop systems give no app events.
- **Settings and waiting.**
  - `w.setCursor(WindowCursor)` takes `Default`, `Pointer`, `Text`, `Crosshair`, `Grab`, `ResizeHorizontal`,
    `ResizeVertical` or `Hidden`, shown while the pointer is over the content. `Hidden` (ADR 0321) shows no pointer
    there, for a program that draws its own (a virtual machine's guest, a game); the system's is back over the frame
    and outside: on macOS an `NSCursor` of a transparent image, on Windows `SetCursor(NULL)`, on X11 a cursor of a
    1×1 pixmap that shows nothing, on Wayland `wl_pointer.set_cursor` with no surface.
  - `w.setTitle(title)` sets the title.
  - `w.waitFrame()` returns when about 1/60 s has passed since the previous `waitFrame`, or earlier when an event
    arrives or the window is woken, so an idle loop does not spin. A queued menu choice (ADR 0146), drop (ADR 0150)
    or touch (ADR 0155) counts as an event in it and in the two waits below, and a change of the drag over the window as a wake.
  - `w.waitEvent(timeoutMs: u32)` (ADR 0142) returns when an event is queued (`nextEvent` would return one), when the
    window was woken since a `waitEvent` or `waitFrame` last returned, or after `timeoutMs` milliseconds, whichever is
    first; 0 returns at once. It does not tick, so an idle window that waits uses no CPU. While it waits the window
    takes the system's events: a system event that gives the program none, such as a repaint or another program's
    request for the clipboard, is handled and does not end the wait.
  - `Window.waitAny(timeoutMs: u32)` (ADR 0145), a static function, returns when any window the program has open
    has an event queued, when any of them was woken since a wait on it last returned, or after `timeoutMs`
    milliseconds, whichever is first; 0 returns at once. Like `waitEvent` it does not tick, and every window takes
    the system's events while it waits. It does not say which window is ready: the program drains each window's
    `nextEvent` after it returns. With no window open it sleeps for `timeoutMs`. On any thread but the program's
    first, which can have no window open, it is that sleep too, and touches no window.
  - **Events of several windows.** Each window's events go to that window's queue, whichever window's `nextEvent`
    or wait took them from the system: a window never takes another's events.
- **Waking** (ADR 0142). `w.waker()` is a `WindowWaker`, a struct with one private `u64`: it is Copy and `Send`, so a
  thread or an async task holds a copy.
  - `waker.wake()`, on any thread or task, makes the window's current `waitEvent`, `waitFrame` or `Window.waitAny`
    return promptly, or the next one at once. Wakes before the window waits again are one. `waitAny` takes the wake
    of every window; `waitEvent` and `waitFrame` take their own window's only. A wake is not an event: the program reads
    what it was woken for (a channel, its own state) after each wait returns, and before it waits again, so a wake
    that comes while it is busy is never lost.
  - After the window is dropped, `wake` does nothing: each window's waker names it by an id that is never reused in
    the process.
  - **Async tasks.** An async body cannot sleep (§32.3), so the UI loop is not a task. Tasks run under `Async.run`
    on another thread, send their results on a `Channel` (ADR 0032) and call `wake`, and the UI loop takes them
    with `tryRecv` after `waitEvent`.
  - **Backends.** Every window has a signal that its waits include: a non-blocking pipe on POSIX systems, an event
    on Windows. macOS: `wake` also signals a run loop source on the main run loop, whose callback, on the main
    thread, posts an application-defined event that ends `nextEventMatchingMask:`; the pump drops it. Windows:
    `MsgWaitForMultipleObjectsEx` with the event, `QS_ALLINPUT` and `MWMO_INPUTAVAILABLE`. X11: `poll` on the
    connection and the pipe. For `waitAny` (ADR 0145), the process has one more signal, which every `wake` sets too:
    its wait is the system's (on X11, `poll` on every window's connection) with that one signal, however many
    windows are open.
- **Accessibility** (ADR 0164). A window is a frame of pixels, so the program tells the system what it holds.
  - **`w.setAccessNodes(nodes: Slice<WindowAccessNode>, text: Slice<u8>)`** (`borrow mut`) gives the window's
    elements in reading order, replacing the last list whole. A `WindowAccessNode` is a Copy struct: `id: u64` (the
    program's, the same from one list to the next, never 0, once in a list); `role: WindowAccessRole` (`Text`,
    `Button`, `Checkbox`, `Radio`, `TextField`, `Slider`, `Tab`, `ListItem`, `MenuItem`, `Dropdown`, `Image`);
    `flags: u32`, the sum of `WindowAccessNode.checked()`, `selected()`, `focused()`, `disabled()`, `expanded()`
    and `secure()`; `x`, `y`, `width`, `height: f32` in points from the content's top left; `min`, `max`,
    `now: f64` for a slider; `labelStart`, `labelLength`, `valueStart`, `valueLength: u32`, ranges of `text`
    (UTF-8); and `caret` and `anchor: u32`, a text field's caret and the other end of its selection as byte
    offsets into its value (equal when nothing is selected; 0 for another element); and `layer: u32`, 0 for the
    page and higher for what is drawn over it (a dropdown's open list, a menu, a dialog). Where elements overlap,
    the element at a point (macOS's `accessibilityHitTest:`, UI Automation's `ElementProviderFromPoint`, TalkBack's
    exploring finger) is the highest layer's, and of one layer the latest in the list. The runtime copies both, compares the list with the last by `id`, and tells the system what was added,
    removed, renamed or changed value, state or focus; an element whose `id` is in both lists is the same element
    to the system. A range outside `text`, a caret or anchor past its value's end, an `id` of 0, an `id` given
    twice, and a `parent` that is not a container before the element are panics. When memory runs out
    the last list stays.
  - **Containers** (ADR 0207). `WindowAccessRole` also has `Group`, `List`, `Menu`, `MenuBar`, `TabList`, `Table`,
    `Row`, `Cell` and `ColumnHeader`; all but `ColumnHeader` are containers. A node's `parent: u64` is the `id` of
    the container it is in (0 for the window), which comes before it in the list; `row` and `column: u32` are its
    place in its container from 1 (an item's or a table row's `row`, a cell's or a column header's `row` and
    `column`), and a container's `rows` and `columns: u32` how many items, or rows and columns, it has, those not in
    the list too (a virtual list's rows off the screen). The runtime numbers what is 0: an item's place among its
    container's children, a cell's column among its row's and its row its row's, a container's children, a table's
    longest row. Each system hears the tree: its readers say "3 of 40", "row 2, column 3" and a cell's column
    header. On macOS a container is an element whose `accessibilityChildren` are its children (the content view's
    are the top level's), with `accessibilityIndex`, `accessibilityRowCount`, `accessibilityColumnCount`, a
    table's `accessibilityRows` and `accessibilityColumnHeaderUIElements`, and a cell's row and column index
    ranges. Under UI Automation (Windows) the tree is the providers' navigation, containers have the control types
    Group, List, Menu, MenuBar, Tab, DataGrid and DataItem (a row, a cell) and HeaderItem (a column header), an item
    its `PositionInSet` and `SizeOfSet`, a table the Grid and Table patterns (its cells by row and column, its column
    headers) and its cells and headers the GridItem and TableItem patterns; a table's row is invoked and selected as
    a list's row is. Under AT-SPI (Linux, FreeBSD) a node's parent is its container's object, a container's
    children its own, with the roles panel, list, menu, menu bar, page tab list, table, table row, table cell and
    table column header; an item has the attributes `posinset` and `setsize`; a table has the Table interface (its
    rows and columns, its cells by row and column, its column headers) and its cells and headers the TableCell
    interface. On iOS a container that holds something is an accessibility container VoiceOver does not stop on,
    whose elements are its children and whose `accessibilityContainerType` is a semantic group (`Group`), a list
    (`List`, `Menu`, `MenuBar`, `TabList`) or a data table (`Table`); a `TabList` has the tab bar trait, so
    VoiceOver says a tab's place; a table answers `UIAccessibilityContainerDataTable` (its counts, the element at
    a row and column, a column's headers) and its `Cell`s and `ColumnHeader`s their row and column; iOS has no
    rows, so a `Row` with a name is one element as wide as the table, what it holds (its cells too) left out,
    since its name says it; one with no name is only its cells' container, or, holding nothing, an element itself;
    iOS says no place for a list's or a menu's item. On Android a container is a virtual view whose children are what it holds, the view's the top level's;
    a `Group` is a `ViewGroup`, a `List`, a `Menu`, a `MenuBar` and a `TabList` a `ListView` and a `Table` a
    `GridView`, each with a `CollectionInfo` (a list's and a menu's `rows` in one column, a menu bar's and a tab
    list's in one row, a table's `rows` and `columns`); what a list, menu, menu bar or tab list holds, and a table's
    `Cell`s and `ColumnHeader`s (headings), have a `CollectionItemInfo` with their place from 0, so TalkBack says "2
    of 6, in list, 6 items" and "row 4, in grid, 10001 rows, 4 columns"; a container that holds something is not
    focusable, pressed or under an exploring finger; a `Row` is as on iOS: one with a name is a button across the
    table's columns and what it holds is left out; one with no name that holds cells is a `ViewGroup`.
  - **Dialogs** (ADR 0430). `WindowAccessRole.Dialog` is a container too: a dialog, sheet or alert over the window,
    named by its title. While the list holds one, a screen reader stays in the last: the runtime keeps that dialog
    and what it holds, at any depth, and gives the system nothing else of the list, so an element behind the dialog
    is not read, found at a point or asked for (a request of it is not queued) until a list without it. The dialog
    is then one of the window's own elements. On macOS it is a group with the subrole `AXDialog`; under UI
    Automation the control type Window with `IsDialog`; under AT-SPI the role dialog with the state modal; on iOS a
    semantic group with `accessibilityViewIsModal`; on Android a `ViewGroup`, which TalkBack does not name a dialog.
  - **`w.takeAccessAction() -> WindowAccessRequest?`** (`borrow mut`) is the oldest request not yet taken, or
    null; it never blocks. A `WindowAccessRequest` is `id: u64` and `action: WindowAccessAction` (`Press`, `Focus`,
    `Increment`, `Decrement`). A request is queued when something asks it of an element of the current list (not
    of a `disabled` one), and ends `waitEvent`, `waitFrame` and `Window.waitAny` as an event does. The runtime
    changes nothing: the program does what is asked, and says so in its next list. A window keeps at most 16
    requests not taken; a newer one is dropped.
  - **`w.takeAccessWrite() -> WindowAccessWrite?`** (`borrow mut`, ADR 0451) is the oldest write not yet taken, or
    null; it never blocks. A reader, a voice control or a testing tool writes into a text field: its whole text, its
    selection, or a text in place of the selection. A `WindowAccessWrite` is `id: u64`, `kind:
    WindowAccessWriteKind` (`Value`, `Selection`, `Insert`) and, for a `Selection`, `caret` and `anchor: u32`: byte
    offsets into the value the current list gives the element, each at a character's start and not past the
    value's end (0 for the other kinds). A write is queued when it is asked of an element of the current list
    whose role is `TextField` and which is not `disabled`, and ends the waits as a request does. The runtime
    changes nothing: the element's value and selection stay what the list says, and a program that refuses a
    write (a field of digits only) says its old value in its next list. A window keeps at most 8 writes not taken
    and a text of at most 65,536 bytes; a write past either is dropped. The order of writes is kept; the order
    between a write and a request is not, as two methods take them.
  - **`w.accessWriteText() -> StringView`** (`borrow this`) is the text of the write last taken, a `Value`'s or an
    `Insert`'s (an empty `Insert` deletes the selection). It is empty for a `Selection` and before a write was
    taken. The window owns it until the next `takeAccessWrite`.
  - **`w.accessActive() -> bool`** is whether anything has asked the system for the window's elements since it
    opened. A program may leave `setAccessNodes` out while it is false; it does not go back to false.
  - **`w.announce(text: StringView)`** (`borrow mut`) says `text` through a screen reader now, without moving its
    cursor. Nothing happens when none runs.
  - **A scripted window** takes `access:ID,ACTION` (`press`, `focus`, `increment`, `decrement`; `ID` a decimal
    number from 1): a request of element `ID`, queued if the list has it. Its `accessActive` is false, and
    `announce` does nothing. It takes `write:ID,value:TEXT`, `write:ID,select:CARET,ANCHOR` and
    `write:ID,insert:TEXT` (ADR 0451): a write to element `ID`, queued as a reader's is. `TEXT` runs to the item's
    end (it holds no `;` and no line break) and may be empty; `CARET` and `ANCHOR` are byte offsets, brought to a
    character's start and into the value. An `ID` of 0, another kind and a selection without both numbers are a
    malformed script.
  - **Backends.** macOS: each node is a `CeeSafeAccessElement`, an `NSAccessibilityElement` whose parent is the
    content view. The view is a group (`AXGroup`) whose `accessibilityChildren` and
    `accessibilityChildrenInNavigationOrder` are the elements in the list's order, which is then the order
    VoiceOver moves in (the elements of a view that is no element itself are read by where they are on the
    screen); it also answers `accessibilityHitTest:` and `accessibilityFocusedUIElement`, and the first such
    question makes `accessActive` true. An element answers its frame from the list as it is, in screen coordinates.
    The roles are `AXStaticText` (the name is its value), `AXButton`, `AXCheckBox` and `AXRadioButton` (the value
    is 1 when `checked`), `AXTextField` (`AXSecureTextField` when `secure`, and then no value), `AXSlider` (value,
    minimum and maximum, and the node's value text, when it has one, as the value's description: what is said
    instead of a share of the range), `AXRadioButton` with the subrole `AXTabButton` (the value is 1 when
    `selected`), `AXButton` for a `ListItem`, `AXMenuItem`, `AXPopUpButton` and `AXImage`. A `TextField`'s element
    is a `CeeSafeAccessText`, which also answers for its text as one line (`accessibilityNumberOfCharacters`,
    `…StringForRange:`, `…AttributedStringForRange:`, the visible range, the line calls), for its selection from
    the node's `caret` and `anchor`, in UTF-16 units (`accessibilitySelectedTextRange`, `…SelectedText`), and that
    its value, selection and focus can be set (`accessibilityIsAttributeSettable:`), which is what makes it "edit
    text" to VoiceOver: it then reads the field's contents, and says each character the caret passes when
    `AXSelectedTextChanged` is posted, which it is when the caret, the anchor or the value changed. An empty
    field has no value (given an empty string, VoiceOver says the field's name in its place). What changes a
    field's text and caret is the program: for the keyboard, and for a write (ADR 0451). The element's
    `setAccessibilityValue:` queues a `Value`, `setAccessibilitySelectedTextRange:` a `Selection` (the range's
    UTF-16 units as bytes; the caret is the range's end) and `setAccessibilitySelectedText:` an `Insert`; a string
    with attributes is its text, and what is no string is not taken. The element keeps the program's value: the
    runtime's own store of it goes to `NSAccessibilityElement`, a reader's does not. A `secure` field's selection
    is not taken, since its element has no text to count in, and the element says so before the write: its
    selected range cannot be set (`isAccessibilitySelectorAllowed:` for the setter, which is what the system asks
    for another process's `AXUIElementIsAttributeSettable`). AppKit's setters answer nothing, so the set call
    itself is answered "done" all the same, as it is for a write to a disabled field, which still says that it can
    be set (VoiceOver calls a field that says otherwise "text", not "edit text"), and for a write that finds no
    room or is too long. `accessibilityPerformPress`, `…Increment`, `…Decrement` and `setAccessibilityFocused:` queue the
    requests. The notifications posted are `AXLayoutChanged` on the view when elements came or went,
    `AXValueChanged`, `AXTitleChanged`, `AXSelectedTextChanged` and `AXFocusedUIElementChanged` on an element, and `AXAnnouncementRequested`
    for `announce`. iOS: each node is a `CeeSafeAccessElement`, a `UIAccessibilityElement` whose
    container is the window's view; the view's `accessibilityElements` are the elements in the list's order, the
    order VoiceOver moves in, and an element's place is its `accessibilityFrameInContainerSpace`. iOS has traits
    and no roles: `Text` is static text; `Button`, `Tab`, `Radio`, `ListItem`, `MenuItem` and `Dropdown` are
    buttons, selected when `selected` (a `Radio` when `checked`), a `Dropdown` with its value; a `Checkbox` is a
    toggle button with the value `1` or `0`, said "on" and "off" (iOS 17; a button with that value before); a
    `Slider` is adjustable, its value the node's value text or else its share of the range as `40%`; an `Image` is
    an image; a `TextField` has its name and value and no trait; `disabled` is not enabled. `accessibilityActivate`
    queues `Press` (which is how a field gets the keyboard, as a tap does), `accessibilityIncrement` and
    `…Decrement` the steps; `Focus` is never asked. `UIAccessibilityLayoutChangedNotification` is posted when
    elements came or went, and `announce` posts an announcement. `accessActive` is whether VoiceOver runs
    (`UIAccessibilityIsVoiceOverRunning`), read when the window takes its events. A field's `caret` and `anchor`
    are not used. Android: an `org.ceesafe.window.AccessView`, a view the size of the
    window that draws nothing and takes no touch, made when the program first gives a list; its
    `AccessibilityNodeProvider` describes the list as virtual views, children of the view (or of their container's
    view, ADR 0207) in the list's order. A
    virtual view's number is the element's `id` folded to 31 bits (two of a list that fold to one number: the
    first is kept). Each says the widget its role is (`TextView`, `Button`, `CheckBox`, `RadioButton`, `EditText`,
    `SeekBar`, `Spinner`, `ImageView`; a `Tab`, a `ListItem` and a `MenuItem` are buttons), its name as its
    content description with its value after it, checked for a `Checkbox` and a `Radio`, selected, enabled, a
    slider's range, and its bounds on the screen in pixels. `ACTION_CLICK` queues `Press`, a slider's
    `ACTION_SCROLL_FORWARD` and `…BACKWARD` the steps; `Focus` is never asked. The view keeps TalkBack's cursor
    (`ACTION_ACCESSIBILITY_FOCUS`), and turns the hover events of a finger exploring the screen into the entering
    and leaving of the element under it, for which the runtime leaves a touch screen's hover events to the views.
    A changed list sends `TYPE_WINDOW_CONTENT_CHANGED`; `announce` is `announceForAccessibility`. `accessActive`
    is true once a node was asked for. The list goes from the program's thread to the activity's packed in bytes,
    and requests come back under the runtime's lock. TalkBack's own focus rectangle is not drawn: the window's
    surface is the program's. A field gives its selection from `caret` and `anchor`, in UTF-16 units, and unless
    it is `disabled` it can be written (ADR 0451): `ACTION_SET_TEXT` queues a `Value`, and `ACTION_SET_SELECTION`
    a `Selection`, the caret the selection's end (without a start and an end the selection is taken away and
    the caret stays); a place past the text is refused, and so is what is not queued. An `Insert` is never asked.
    Windows: UI Automation providers, which NVDA
    and Narrator read. The window answers `WM_GETOBJECT` for UI Automation's root with a fragment root
    (`IRawElementProviderSimple`, `…Fragment`, `…FragmentRoot`) whose host provider is the window's own and whose
    children are the list's elements in its order; the first such question makes `accessActive` true. Each
    element is a provider of its own, kept while its `id` is in the list, with the runtime id `{3, id's low half,
    id's high half}` and its bounds on the screen in pixels. The control types are `Text`, `Button`, `CheckBox`,
    `RadioButton`, `Edit`, `Slider`, `TabItem`, `ListItem`, `MenuItem`, `ComboBox` and `Image`. The patterns: a
    `Button`, a `ListItem` and a `MenuItem` are invoked; a `Checkbox` is toggled; a `Radio`, a `Tab` and a
    `ListItem` are selection items (selected when `checked` or `selected`); a `Slider` has a range value, and
    setting it above or below its value asks one step (a slider that gives its value as text, a count, has its own
    range; any other is given as a percentage, 0 to 100, because a reader says a slider's value as a whole number:
    NVDA says "0" for 0.5 of 0 to 1); a `TextField` and a `Dropdown` have a value. A
    client sets a field's, which queues a `Value` (ADR 0451) and is refused for a `disabled` field
    (`UIA_E_ELEMENTNOTENABLED`), a text over 65,536 bytes (`E_INVALIDARG`) and a write that finds no room
    (`UIA_E_INVALIDOPERATION`); a `Dropdown`'s it cannot. There is no text pattern, so a `Selection` and an
    `Insert` are never asked on Windows. A `Dropdown` expands and collapses by a press. `Invoke`, `Toggle`, `Select`, `Expand` and
    `Collapse` queue `Press`, and a fragment's `SetFocus` queues `Focus`; a `disabled` element answers
    `UIA_E_ELEMENTNOTENABLED`, and one that left the list `UIA_E_ELEMENTNOTAVAILABLE`. While a client listens, a
    changed list raises a structure change of the root and property changes of a control's name, value, range
    value, toggle state, selection and expansion (the name of plain text that changes, a clock, is not told).
    **The focus is told**: when the window gets the keyboard focus, when an element takes it or gives it up, and
    once after the provider is first given out to a window that has it already, a focus-changed event is raised
    for the element whose node is `focused`, or else for the window. UI Automation does not watch a window that
    has a provider of its own, and a reader that hears no such event goes on believing the last window is in
    front. The providers are server-side ones (`ProviderOptions_ServerSideProvider`, 2: a client-side one's
    events go nowhere), and every event is raised with the lock let go, since a client's question on another
    thread may be what the event waits for; `announce` raises a notification (Windows
    10 1709 on). The interfaces are written in the runtime as their vtables and their functions come from
    `uiautomationcore.dll` and `oleaut32.dll`, loaded at first use. A provider is called on threads of UI
    Automation's: the providers and the list are under one lock, and what was asked is queued when the window
    takes its messages. A field's `caret` and `anchor` are not used. Linux and FreeBSD (X11): AT-SPI 2 on the
    accessibility bus, through `libdbus-1.so.3` loaded with `dlopen` at the first `open`, which asks the session
    bus for the accessibility bus's address (`org.a11y.Bus`), connects to it and embeds the application's root in
    the registry's desktop (`Socket.Embed`); without the library or the bus, or with `CEESAFE_NO_ATSPI` set in the
    environment, there is no reader and the rest is as before. The root, `/org/a11y/atspi/accessible/root`, is an
    `application` named after the program (`/proc/self/comm`); each window is a `frame` under it named by its title,
    active while it has the keyboard; each node is a child of its window's frame in the list's order, its path the
    frame's and its `id`. The roles are `label`, `push button`, `check box`, `radio button`, `entry` (`password
    text` when `secure`), `slider`, `page tab`, `list item`, `menu item`, `combo box` and `image`, with the states
    their flags are (`checked`, `selected`, `focused`, `expanded`, and `enabled` and `sensitive` unless `disabled`;
    a field is `editable` and `single line`). Every object answers `Accessible` and, but the root, `Component`
    (extents in screen, window or parent coordinates, the element at a point, `GrabFocus`, which queues `Focus`);
    every node but a `Text`, a field, a slider and an image `Action` (one action, `press`, or `toggle` for a
    checkbox or radio, which queues `Press`); a slider `Value` (read only); a field `Text`, its value in characters with its
    caret and selection from `caret` and `anchor`, and its characters, words and line, and `EditableText`. A
    field's writes (ADR 0451), in characters: `SetCaretOffset`, `SetSelection`, `AddSelection` and
    `RemoveSelection` queue a `Selection` (the caret at the end asked, -1 the text's end; a `secure` field's too,
    counted in the value the list gives it), `SetTextContents` a `Value`, and `InsertText` and `DeleteText` a
    `Selection` and an `Insert`, both or neither; each answers false when nothing is queued. `CutText` and
    `PasteText` answer false: the runtime does not use the clipboard for a reader. The registry's ping
    (`org.freedesktop.DBus.Peer`) is answered, and an empty cache (`org.a11y.atspi.Cache.GetItems`), so clients ask
    each object. The signals are `ChildrenChanged` on the frame when elements came or went (and on the root when a
    window opened or closed), `PropertyChange` for a control's name and a slider's value, `TextChanged` and
    `TextCaretMoved` for a field, `StateChanged` for the flags, `Window` `Activate` and `Deactivate`, and an
    `Announcement` for `announce`. Every question is answered on the program's first thread, from the window's
    pump and its waits, which wake for the bus too; the first makes `accessActive` true.
- **Effects.** `open`, `openWith`, `openStyled`, `minimize`, `toggleMaximized`, `setVisible`, `setFrame`, `present`, `presentChanged`, `waitFrame`, `waitEvent`, `waitAny` and `setTitle` may
  sleep (`@effects(sleep)`). `setTextInput`, `setRawKeys`, `setClipboardText`, `clipboardText`, `setMenu` and the `FileDialog`
  functions may sleep and allocate. `Menu`'s `addMenu`, `addItem` and `addSeparator`, and `nextDrop` and `setAccessNodes`, allocate.
  `nextEvent`, `nextMenuChoice`, `dragOver`, `setTouches`, `setBackWanted`, `nextTouch`, `size`, `scale`, `workArea`, `safeArea`, `keyboardInset`, `setTextInputKind`, `setReturnKey`, `nextAppEvent`, `takeAccessAction`, `takeAccessWrite`, `accessWriteText`, `accessActive`, `announce`, `nativeHandle`, `setCursor`, `setTextInputArea`,
  `programTitleBar`, `setTitleBar`, `maximized`, `composition`, `compositionCaret`, `waker`, `WindowWaker.wake` and the drop have no effect.
- **Backends** (`runtime/hosted/ceesafe_rt_window.c`):
  - **macOS:** AppKit through the Objective-C runtime, loaded with `dlopen` at the first `open`, so no program
    links it;
  - **Windows:** Win32 and GDI. A window's icon (ADR 0453), in its title bar, the taskbar and Alt+Tab, is the first
    icon group in the program's own `.exe`, which is the one Explorer shows for the file, or the system's generic one
    when it has none;
  - **Linux:** Wayland or X11 (ADR 0205), chosen at the first `open` for the process: `CEESAFE_WINDOW_SYSTEM=wayland`
    or `=x11` in the environment chooses; else Wayland when `WAYLAND_DISPLAY` (or `WAYLAND_SOCKET`) names a
    compositor the runtime can connect to, and X11 when not. X11: `libX11.so.6` loaded with `dlopen`. Wayland:
    `libwayland-client.so.0` and `libxkbcommon.so.0` loaded with `dlopen`, and `libdecor-0.so.0` for the title bar
    when the compositor draws none (GNOME), with libdecor's cairo plugin, given to it in
    `$XDG_RUNTIME_DIR/ceesafe-libdecor` unless the environment names `LIBDECOR_PLUGIN_DIR`. Asked for, without a compositor
    or the two libraries `open` is `NoDisplay`. One connection serves the process's windows. A window shows
    shared-memory frames over its size in points (`wp_viewporter`), and `scale()` is the compositor's fractional
    scale (`wp_fractional_scale_v1`, else its integral buffer scale); keys come from xkbcommon over the
    compositor's keymap, repeated by the runtime at the seat's rate; the pointer, the wheel (a notch is a line,
    `axis_value120`), touches (`wl_touch`) and the cursor's shape (`wp_cursor_shape_v1`) as on X11. `nativeHandle`
    is `Wayland(display, surface)`. The input method is the seat's `zwp_text_input_v3`, enabled while text input
    is on, with the field's kind as its content type and `setTextInputArea` as its cursor rectangle; its composition
    is `Composition` and what it commits `Text`. The clipboard and drops are the seat's `wl_data_device`:
    `setClipboardText` offers UTF-8 text as the selection, with the serial of the last input the process took (so
    `Resources` before any input, which a compositor requires); `clipboardText` reads the selection's text through
    a pipe; a drag that offers `text/uri-list` is accepted with the copy action, its files counted for `dragOver`
    and their paths given to `nextDrop`. AT-SPI is as on X11, but a frame's screen coordinates are the
    window's: a Wayland window does not know where it is. A Wayland window has the focus when the compositor gives
    it the keyboard, which it reports with `Focus(true)`; one opened without the launcher's activation token
    (`XDG_ACTIVATION_TOKEN`, which the runtime passes on and removes from the environment) may not have it until
    clicked;
  - **iOS** (ADR 0154): UIKit through the Objective-C runtime, loaded with `dlopen`, for a windowed build
    (`windowed = true` or `--windowed`, ADR 0151). The build's start runs `UIApplicationMain`, with the scene life
    cycle (configured from code, so Info.plist needs no scene manifest; iOS 27 requires it); once the application
    has launched, it calls the program's `main` again, on the main thread from the run loop, and the process exits
    with `main`'s code. `open` makes the window in the application's window scene, waiting for it (ten seconds at
    most, else `NoDisplay`). The run loop runs while the program polls or waits (`CFRunLoopRunInMode`). One window, which
    fills the screen whatever size `open` asks: `size()` is the view's size in points and `scale()` the screen's; a
    rotation gives `Resized`, the window's scene becoming inactive and active again `Focus`. `safeArea()` is the
    view's (ADR 0156). Frames are `CGImage`s in the view's layer. While touches are off, the first touch is the primary pointer
    (`PointerButton` down, `PointerMoved`, `PointerButton` up when it ends or is cancelled); on, every finger is a
    touch (ADR 0155). The clipboard is
    `UIPasteboard`'s. Text input is the soft keyboard's (ADR 0157). There is no title, cursor, menu or file dialog
    (`setMenu` and the dialogs are `Unsupported`), and no `Closed`. Without a windowed build, or a host's
    `ceesafe_window_start()` (§28.6, ADR 0200), `open` is `NoDisplay`;
  - **Android** (ADR 0154): a NativeActivity's library (built with the NDK's clang, `--cflag -shared --cflag -fPIC
    --cflag -landroid --cflag -llog`, `--windowed`, API level 25 or later: ADR 0188; 28 before it). Below API level
    26 the runtime's Java is written to the app's code cache and loaded from there, and below 28 a process is started
    with `vfork` and `exec` instead of `posix_spawn` (ADR 0188 §2.1, §2.2). The runtime's `ANativeActivity_onCreate`
    starts `main` on a thread of its own, which is the program's first thread for `Window`; when `main` returns, the
    activity is finished and the process ends with its code. Standard output and error go to logcat (tag `ceesafe`).
    One window, the activity's, waited for by `open` (ten seconds at most, else `NoDisplay`): its size in points is
    its pixels over the density's scale (`dpi / 160`), and `safeArea()` its insets (ADR 0156). Frames are copied into the `ANativeWindow`'s buffer
    (`RGBX_8888`). Touches are as on iOS (ADR 0155); the window's focus gives `Focus`; the
    activity's end (Back, or the system's) gives `Closed`, after which `present` shows nothing. The activity's input
    queue and window are used under one lock that its callbacks take too. The clipboard is `ClipboardManager`'s
    plain text (ADR 0154 §4, amended 2026-11-25; Android 10 and later give it only to the app in front). There is no
    title, cursor, menu or file dialog. Text input is
    the soft keyboard's (ADR 0157).

  The runtime file is part of a build only when the program calls a window function.
- **Scripted windows** (for tests, ADR 0069 §2.3). When the environment variable `CEESAFE_WINDOW_SCRIPT` names a
  file, `open` makes a window that exists only in memory, on any system:
  - **Size and scale.** Its size is the requested one, until a `resize`, and its scale is 1, until a `scale`.
  - **Frames.** Frame *n* is the time after the *n*-th `present`. The script's events for frame *n* are what
    `nextEvent` returns then, in the script's order.
  - **Script grammar.** The file holds `;`-separated `FRAME:WHAT` items:
    - `move:X,Y`;
    - `down:B,X,Y` and `up:B,X,Y`, with B 0 to 2 for primary, secondary and middle;
    - `click:X,Y`: a primary down on FRAME and its up on FRAME+1;
    - `wheel:DX,DY`;
    - each of these four may end with one more number, M, the modifiers held (ADR 0429): a whole number from 0 to 15,
      1 Shift, 2 Control, 4 Alt and 8 Command added up, as `down:0,X,Y,1` for a Shift-press. None is 0;
    - `key:NAME` (down then up), `keydown:NAME` and `keyup:NAME`; NAME `back` is the system's Back (ADR 0233),
      which, when the program does not want it as the item is delivered, is `Closed` (its release nothing). Each may
      end with `,M`, the modifiers held, as the four above: `key:a,2` is Control with A, and the `Key` events carry
      them. A modifier key alone is no key and has no name (`keydown:control` is no item); the key `,` is `key:,`,
      and with modifiers `key:,,M`;
    - `type:TEXT`: one `Text` per character;
    - `resize:W,H`, `focus:0|1` and `close`;
    - `scale:S`, with S above 0 and at most 16: a `Resized` at the current size when S is a new scale;
    - `app:background`, `app:foreground` and `app:memory` (ADR 0159): the app event, for `nextAppEvent`;
    - `keyboard:H` (ADR 0157), a number of points, not negative: the soft keyboard's inset, at most the content's
      height, with a `Resized` at the current size when it is a new one;
    - `safe:LEFT,TOP,RIGHT,BOTTOM` (ADR 0156), four numbers of points, none negative: the window's safe area, with
      a `Resized` at the current size when it is a new one;
    - `compose:C:TEXT` (ADR 0141): the composition becomes TEXT, with the caret at byte C. It is delivered only while
      text input is on. C must be at most TEXT's length and at a character's start;
    - `clipboard:TEXT` puts TEXT on the window's scripted clipboard, which `setClipboardText` and `clipboardText` also
      use. `clipboard`, without a colon, leaves it with no text. The clipboard starts with no text;
    - `menu:ID` (ADR 0146), ID a decimal `u32`: the user chooses the item ID. `nextMenuChoice` hands the choice out
      only if the window's menu then has an enabled item ID, and drops it otherwise, since the system never delivers
      a choice of a missing or disabled item. `setMenu` is accepted on a scripted window;
    - `position:LAT,LON,METRES` (ADR 0463) is, from FRAME, where the device is, for the program's `Locator`.
    - `stopsharing` (ADR 0463) presses, from FRAME, the button in the notification of a `Locator` that shares.
    - `dialog:PATH|PATH…` (ADR 0146) is, from FRAME, an answer for the window's file dialogs: the paths, of which a
      dialog for one path takes the first. `dialog`, without a colon, is a cancel. Each dialog takes the earliest
      answer that is due, and is cancelled when none is;
    - `dragover:X,Y:N` (ADR 0150), N a decimal count of at least 1: a drag of N files is over the window at X,Y;
      `dragleave` (no colon): it left;
    - `drop:X,Y:PATH|PATH…` (ADR 0150): files are dropped at X,Y, which ends the drag. The paths are the script's
      bytes, so one that is not UTF-8 tests that it is left out;
    - `touch:ID,PHASE,X,Y` (ADR 0155), ID a decimal number naming a finger in the script and PHASE `began`, `moved`,
      `ended` or `cancelled`: that finger on the window's touch screen, given as a system's would be (the pointer
      while touches are off; numbered by the runtime while they are on). Its time is its frame's at 60 frames a
      second.
  - **Key names:** `tab`, `enter`, `escape`, `backspace`, `delete`, `left`, `right`, `up`, `down`, `home`, `end`,
    `pageup`, `pagedown`, `space`, `back` (ADR 0233), `f1`…`f12`, or one character.
  - **Frame dump.** When `CEESAFE_WINDOW_DUMP` names a file, each `present` to a frames window replaces it with the line
    `ceesafe-window W H`, then the W×H pixels as RGBA bytes.
  - **Waiting.** `waitFrame` returns at once. `waitEvent` returns at once while the script still holds events (they
    come with presents), an event is queued or the window was woken; once the script has given every event, it waits
    for a wake or its timeout, as an idle window does (ADR 0142). `Window.waitAny` returns at once while any
    scripted window's script still holds events, and otherwise waits as `waitEvent` does, for every window
    (ADR 0145). Every window opened while the variable is set reads the same file.
  - **Errors.** A script that cannot be read or parsed makes `open` `Resources`, and one line on standard error
    names the file and, when it was read, the first item that was not understood:
    `CEESAFE_WINDOW_SCRIPT: 'FILE': the item '0:keydown:control' is not understood`.
- **Hosted only.** In freestanding code these types are not defined (N0200). The interpreter answers `Unsupported`
  to `open` and `openWith`, so no window is open there and no call on a `Window` is reached, the file dialogs, drops
  and drags included. A `Menu`, a `WindowDrop` and a `WindowDragOver` are built there as natively. `Window.waitAny`, which
  needs no window, sleeps there for its timeout on the virtual clock (ADR 0075 §2.6).

- **Printing a PDF** (ADR 0178): `FileDialog.printFile(window, title, file)` gives the PDF at `file` to the system's
  print dialog, `title` naming the job: `Ok(true)` when it was printed, `Ok(false)` when the user cancelled,
  `Resources` when the file is not a PDF the system reads. Modal, as the file dialogs are. macOS (PDFKit's print
  operation), iOS (AirPrint's print sheet), Android (PrintManager's dialog), Windows (the print dialog, the pages
  rendered by Windows.Data.Pdf; ADR 0178 §6); `Unsupported` on Linux and FreeBSD.

### 26.14 Process limits (ADR 0104)
- `ProcessLimits.openFiles()` (lib/std): `Result<OpenFileLimit, IoError>`, the open-file limit: `current` (the soft
  limit, the most descriptors the process may hold now) and `maximum` (the hard limit, the most `current` may be
  raised to without privilege). u64's maximum stands for unlimited. POSIX `getrlimit(RLIMIT_NOFILE)`; on Windows,
  whose handles have no count limit, both are u64's maximum.
- `ProcessLimits.raiseOpenFiles(to)`: `Result<u64, IoError>`. It raises the soft limit to `to`, at most the hard
  limit, and on Apple systems at most `kern.maxfilesperproc` (or `OPEN_MAX`, 10,240, where a release refuses more),
  and returns the soft limit afterwards. It never lowers it: a `to` at or below the soft limit changes nothing. It
  cannot raise the hard limit. Windows answers u64's maximum and changes nothing.
- The runtime never raises the limit by itself: a program that needs more descriptors, a server, calls
  `raiseOpenFiles` once at start.
- Hosted only: in freestanding code these types are not defined (N0200). The interpreter answers `Unsupported`.

### 26.15 Process signals (ADRs 0125, 0140 and 0326)
- `ProcessSignal` (lib/std) is a request to the process from outside it: `Interrupt` (POSIX `SIGINT`, Ctrl+C in a
  terminal; Windows' Ctrl+C), `Terminate` (POSIX `SIGTERM`; Windows' Ctrl+Break, which is what
  `ChildProcess.terminate` sends (§26.16, ADR 0173 §9), console close, logoff and
  shutdown) or `Hangup` (POSIX `SIGHUP`, ADR 0140: the terminal went away, or, for a daemon, by convention a request to
  read its configuration again; never on Windows, which has no such request), `User1` or `User2` (POSIX `SIGUSR1`
  and `SIGUSR2`, ADR 0326: no meaning of their own, the program gives them one, such as reopening its log files or a
  server's lame-duck mode; never on Windows). No other signal is touched.
- **The default is unchanged.** The runtime installs no handler by itself: until a program subscribes, and after its
  subscription is destroyed, such a request ends the process at once, as the system's default does.
- `ProcessSignals.subscribe()`: `Result<ProcessSignals, IoError>`, the process's subscription, a move type that
  needs drop. There is one at a time: `Err(IoError.AlreadyExists)` while another lives; `Err(IoError.Unsupported)`
  where the system has no such requests (the interpreter's sandbox). It is `Send` and `Share`: threads and
  tasks use it by reference.
- **A process made by `fork`** (C's, through `extern "C"`; lib/std starts none that way) has no subscription,
  whatever its parent had (since 0.65.1): a request ends it as it would have before, and it may subscribe for itself.
  The parent's `ProcessSignals`, copied into the child with the rest of memory, receives nothing there, and its
  destruction in the child ends nothing. The parent's subscription is as it was.
- While it lives, a request does not end the process and is kept in arrival order, up to eight; requests nobody takes
  beyond that are dropped.
  - `signals.poll()`: `ProcessSignal?`, the oldest request, or `null` at once. It never waits.
  - `signals.wait()`: `ProcessSignal`, blocking the thread until there is one (N0295 in async code).
  - `await signals.waitAsync()`: `Result<ProcessSignal, AsyncError>`, parking the task until there is one;
    `Err(AsyncError.Cancelled)` if the task is cancelled first (§40.7), and a request is then still there for the
    next call. `Async.race(server, async () => await signals.waitAsync())` stops a server at a request.
- **Its destruction restores what the signals did before.** A program that wants a second Ctrl+C to end it at once
  drops the subscription when it begins to stop; while it keeps it, further requests are only queued.
- **No code of the program runs in a signal handler.** The runtime's handler sets a bit atomically and writes a byte
  to a pipe (both async-signal-safe); a thread of the runtime, which lives as long as the subscription, turns that
  into a message on the subscription's channel (ADR 0032). On Windows the console's own handler thread sends it; for
  the close, logoff and shutdown events it then does not return, so the process lives until `main` returns or the
  system's limit (5 s for a close).
- The interpreter subscribes its own process through the C library's `signal()` and looks at what arrived where the
  program asks or waits; on Windows it sees Ctrl+C and Ctrl+Break only, and `SIGHUP`, `SIGUSR1` and `SIGUSR2` on POSIX hosts. It runs one thread at a time (§38): while a
  thread waits in `signals.wait()`, no other thread runs.
- Hosted only: in freestanding code these types are not defined (N0200).
- `SIGWINCH`, a terminal's new size, is no `ProcessSignal`: it ends no process, and Windows tells of a new size with
  the keys. A `RawTerminal`'s wait gives it (§26.35, ADR 0468).

### 26.16 Child processes (ADR 0169)
- `Process.spawn(program, arguments, options)`: `Result<ChildProcess, IoError>`. It starts `program` (an
  `OsStringView`, §22.6, found on `PATH` as for `Process.run`) with `arguments` and returns: the child runs beside
  this program, with its working directory and the environment the options give. A program that cannot be started is
  `NotFound` and the like. On Windows the command line is §26.5's, and a batch file is refused (`InvalidInput`).
  - `arguments` is a `borrow Vector<StringView>` or a `borrow Vector<OsStringView>` (ADR 0258 §2.4): the checker
    calls lib/std's `HostServices` function of the call's name, or its `…Os` form, by the vector's element type. So it
    is for `capture`, `captureWith`, `runWith` and `spawnWith`.
  - `options: borrow ChildOptions` (lib/std; by value before ADR 0258) says what the child's standard `input`, `output`
    and `error` are, each a `ChildStream`: `Inherit` (the parent's), `Null` (the null device) or `Piped` (a pipe to
    this process, ADR 0280; see `takeInput` below).
    `ChildOptions.inherit()` and `ChildOptions.quiet()` are all three of one kind, and
    `ChildOptions.streams(input, output, error)` each its own; its fields `input`, `output` and `error` are public.
  - **The child's environment** (ADR 0258): `options.setEnvironment(name, value)` (`OsStringView`s; a literal is
    accepted) gives the child `name` with `value`; `options.removeEnvironment(name)` takes `name` away;
    `options.clearEnvironment()` starts the child's environment empty and forgets the changes made before it. The
    first two are `Result<void, AllocError>`. The changes are applied in order to this process's environment (or the
    empty one) when a child starts, a later change of a name replacing an earlier one; with none, the child has this
    process's environment. At the start, an empty name, a name with `=` or a zero byte, a value with a zero byte, a
    change naming `CEESAFE_HANDOVER` (the runtime's, §26.18), and on Windows bytes that are not well-formed WTF-8, are
    `InvalidInput`. Names compare as the system compares them: bytes on POSIX, without case on Windows. The program is
    looked up on the child's `PATH` when the options set it (§26.5, ADR 0259 §2.4), else on this process's. CosmoOS: a change is `Unsupported`.
  - `ChildOptions` has a private field since ADR 0258: it is not Copy, and is made by its functions, not a literal
    (N0296).
- `ChildProcess` (lib/std) is the parent's hold on the child: a move type that needs drop.
  - `child.id()`: `u64`, the system's id of the process.
  - **Piped streams** (ADR 0280): `child.takeInput()` is `ChildInput?`, `child.takeOutput()` and `child.takeErrors()`
    are `ChildOutput?`: the parent's end of a stream started `Piped`, once (null after, and for a stream that is not
    piped). `ChildInput.write(bytes)` writes all of them, waiting while the pipe is full: `Result<void, IoError>`,
    `BrokenPipe` once the child no longer reads (no signal is raised). `ChildOutput.read(into)` waits until the child
    has written: `Result<usize, IoError>`, 0 once the child closed the stream and everything was read. Both block the
    thread (`@effects(sleep)`): async code calls them through `Async.blocking`. Dropping one closes its pipe (the
    child reads the end of its input); dropping the `ChildProcess` closes the ends not taken. The parent's ends are
    never inherited by a child. `Process.run` and `runWith`, which wait, close the pipes at once. The interpreter
    starts no children (`Unsupported`).
  - `child.poll()`: `Result<ChildExit?, IoError>`: how the child ended, or `null` at once while it runs.
  - `child.wait()`: `Result<ChildExit, IoError>`, blocking the thread until it ends (N0295 in async code, which
    polls on a timer). The exit is kept: `poll` and `wait` give it again.
  - `child.terminate()`: `Result<void, IoError>`: asks it to end. POSIX: `SIGTERM`, which a `ProcessSignals`
    subscription in the child receives as `Terminate` (§26.15). Windows: a console control event to the child's
    process group, which it was started as.
  - `child.kill()`: ends it at once: `SIGKILL`; `TerminateProcess`.
  - After its exit has been seen, `terminate` and `kill` do nothing and return `Ok`: an id the system may have
    given to another process is never signalled.
  - **Dropping it neither ends the child nor waits for it.** The child goes on; when it has ended the runtime
    forgets it (POSIX: it is reaped at a later `spawn` or `poll` of any child, so it is no zombie for the parent's
    life). A program that wants its children gone ends them.
- `ChildExit` (lib/std): `Status(i32)`, the status it returned or gave `Process.exit`, or `Signal(i32)`, the signal
  that ended it (POSIX; on Windows a killed child is `Status(1)`).
- `Process.id()`: `u64`, this process's id. `Process.executable()`: `Result<String, IoError>`, the path of the
  running program, with which a program starts itself again as a worker; `Process.executableOs()` (ADR 0257):
  `Result<OsString, IoError>`, the same in the system's encoding.
- **What the child shares** is what the system gives any new program: the environment, the working directory and
  the streams above. There is no `fork`: a child is a program started, not a copy of the parent.
- **Where.** Hosted only. The interpreter, which runs one program and starts none: `spawn` and
  `executable` are `IoError.Unsupported`, and `Process.id()` is 0. CosmoOS (ADR 0432): as POSIX, with three
  differences. A child that exits with a status of 128 or more is reported as ended by a signal, the system's own
  answer; `executable` is worked out from the program's first argument and `PATH`, without following links, since the
  system names no process's program; and a child's own environment is `Unsupported` (§26.5).

### 26.17 Named shared memory (ADR 0172)
- `SharedMemory.create(name, bytes)` (lib/std): `Result<SharedMemory, IoError>`. Makes memory of `bytes` rounded up
  to the system's pages, zeroed, under `name`; `AlreadyExists` if the name is taken. `SharedMemory.open(name)` maps
  all of the memory another process, or this one, made under the name; `NotFound` if there is none. The size is
  fixed when it is made.
- **A name** is 1 to 30 bytes of `A`–`Z`, `a`–`z`, `0`–`9`, `.`, `_`, `-`, on every system; anything else, and a
  size of zero, is `InvalidInput`. It is the user's (POSIX: the object has mode 0600) or the session's (Windows).
- **The value** is a move type that needs drop, and is Send and Share. `length()` is its size in bytes, `words()`
  that divided by 8, and `word(index)` a `borrow AtomicU64` of word `index`; an index past `words()` panics.
  `address()` is the mapping's address as a `*mut u8`: reading or writing through it is `unsafe` (§27), since
  another process may write the same bytes at any moment. The memory is mapped at another address in each
  process, so what is kept in it is numbers, never a pointer or a view.
- **Dropping it** unmaps the memory, and the value `create` returned also removes the name. The memory lives until
  the last process that maps it lets go. A creator that does not end by dropping it (it is killed, it panics)
  leaves the name on POSIX; on Windows the object goes with its last handle. `SharedMemory.remove(name)` takes a
  name that was left: `NotFound` if there is none, and always on Windows.
- An allocation budget (§40.9) does not count it.
- **Where.** Hosted, on Linux, macOS, FreeBSD and Windows. On Android, on CosmoOS and under `ceesafec run --interp`
  `create`, `open` and `remove` are `Unsupported` (a bad name is `InvalidInput` first).

### 26.18 What a child is handed (ADR 0173)
- A **`Handover`** (lib/std) lists what a child is to have of its parent's: `listener(l)` a TCP listener
  (`AsyncTcpListener`), `datagrams(s)` a UDP socket (`AsyncUdpSocket`), `memory(m)` shared memory (§26.17). Each
  returns the place it was given, from 0, as a `Result<u32, IoError>`; at most 16 places (`InvalidInput` past
  them). Listing a thing gives the handover a hold of its own on it, let go of when the handover is dropped: the
  parent keeps what it listed and may drop it, and one handover serves every child that is to have the same
  things.
- **`Process.spawnWith(program, arguments, options, handover)`** is `Process.spawn` (§26.16) with the list.
- **`Process.inherited()`** is the child's `Inherited`: `count()`; `kind(place)`, an `InheritedKind?`
  (`Listener`, `Datagrams`, `Memory`; `null` past the end and for a place that was taken); and `listener(place)`,
  `datagrams(place)` and `memory(place)`, which move the thing out. A place is taken once: asking again, for
  another kind, or past the end is `Err(IoError.NotFound)`. In a program started with nothing handed over it is
  empty.
- **What is shared is the thing itself.** Both processes accept from the one socket, and the system gives each
  connection to one of them, which one being its choice; both map the one memory. Closing or dropping it in one
  process does not close it in the other.
- **`SharedMemory.anonymous(bytes)`**: memory with no name, which another process reaches only by being handed
  it.
- **A child has nothing else of its parent's** but the three standard streams, whether it is started by
  `spawn`, `spawnWith`, `Process.run` or `Process.capture`: the descriptors the runtime opens are closed in a
  program it starts. A program the child starts is handed nothing of what the child was handed.
- **`Process.spawn`, `spawnWith` and `ChildProcess.poll` do not block**, and async code may call them;
  `ChildProcess.wait` blocks (N0295 there).
- **Where.** Hosted, on Linux, macOS, FreeBSD and Windows. On Android and CosmoOS `spawnWith` is `Unsupported`.
  Under `ceesafec run --interp` `spawnWith`, `Handover`'s listings and `SharedMemory.anonymous` are `Unsupported`,
  and `Process.inherited()` is empty.

### 26.19 Bluetooth printers (ADR 0177)
- **`Bluetooth.pairedPrinters()`** (lib/std): `Result<Vector<BluetoothDevice>, BluetoothError>`, the paired devices
  that offer a serial port (Classic Bluetooth's Serial Port Profile), in the system's order.
  **`Bluetooth.scanPrinters(milliseconds)`**: the Bluetooth Low Energy devices in range that advertise a printer's
  service (`18F0`, `FF00`, `E7810A71-73AE-499D-8C15-FAA9AEF0C3F2`), found within the time, each once.
- A **`BluetoothDevice`** is a `name` (as the system shows it; may be empty), an `address` (the system's id for it:
  `00:11:22:AA:BB:CC`, or on Apple's systems for a Low Energy device a UUID) and a `transport`,
  `BluetoothTransport.Classic` or `LowEnergy`. A program may keep the address and build the value again later.
- **`BluetoothLink.open(device)`** connects: Classic, an RFCOMM channel to the device's Serial Port Profile; Low
  Energy, the first characteristic of a printer's service that takes writes. **`link.write(bytes)`** writes all of
  them, in order, and returns once the system has taken them (Low Energy: in pieces of the largest length the
  connection allows, acknowledged where the characteristic acknowledges writes). The link is a move type that needs
  drop; dropping it closes the connection.
- **Every call blocks** until it is done and may be made from any thread; a windowed program makes them off its UI
  thread. None needs the window's run loop.
- **`BluetoothError`**: `Unsupported` (the system has no such Bluetooth), `Off` (the adapter is off), `Denied` (the
  user refused, or the program does not say why it uses Bluetooth where the system requires it), `NotFound` (not
  paired, not in range), `Refused` (it would not connect), `Lost` (the link broke), `Resources`.
- **Permissions.** Android asks the user at the first call that needs one (`BLUETOOTH_CONNECT`, and `BLUETOOTH_SCAN`
  for a scan); iOS and a bundled macOS app need `NSBluetoothAlwaysUsageDescription` in their Info.plist, and the
  system asks at the first use. Windows asks nothing.
- **Testing.** `CEESAFE_BLUETOOTH_SCRIPT=<file>` replaces the system's devices, on every system, by the file's lines:
  `paired ADDRESS NAME`, `nearby ADDRESS NAME`, `off`, `denied`, `refuse ADDRESS`, `lose ADDRESS N` (the link breaks
  once `N` bytes are written). `CEESAFE_BLUETOOTH_DUMP=<file>` receives `open ADDRESS`, `write HEX` and
  `close ADDRESS` lines for what the links do.
- **Where** (ADR 0177 §5, step by step): Android, macOS and Windows, both transports; iOS, Low Energy
  (`pairedPrinters` and a Classic link are `Unsupported`). Linux, FreeBSD, CosmoOS and `ceesafec run --interp`:
  `Unsupported`. Until a system's step is done, its calls are `Unsupported` too.

### 26.20 Shared mappings of a file (ADR 0232)
- **`f.mapShared(offset: u64, length: usize)`** (lib/std's `SharedMapping.mapShared(f, offset, length)`; `f`
  borrowed for the call): `Result<SharedMapping, IoError>`, bytes `offset` to `offset + length - 1` of the file
  mapped shared. What one mapping writes, every mapping of those bytes sees, in this process and in others, and so
  do the file's reads and writes. `offset` need not be aligned. `length` 0, or a range that ends past 2^63 - 1, is
  `InvalidInput`; a file not open for reading and writing (`openReadWrite`, `openOrCreate`, `createNew`,
  `createReadWrite`) is `BadDescriptor`.
- **The file covers the region first**: a shorter file is extended with zero bytes (POSIX: one byte written at the
  region's last byte, which never shortens a file another process grew; Windows: the mapping object's size), and
  never shortened.
- **The value** is a move type that needs drop, Send and Share; it does not borrow the `File`, which may be dropped
  first. Dropping it unmaps the region. A program that needs more of the file maps another region (SQLite maps its
  `-shm` 32 KiB at a time); regions may overlap.
- **Access is by copies and atomics, never a slice** (another process may write the bytes at any moment, §25):
  `m.readAt(at: usize, into: SliceMut<u8>)` and `m.writeAt(at, bytes: Slice<u8>)` copy (a copy taken while another
  process writes may mix old and new bytes); `m.load32(at, LoadOrdering)`, `m.store32(at, value, StoreOrdering)`,
  `m.compareExchange32(at, expected, desired, Ordering) -> Result<u32, u32>`, `m.fetchAdd32(at, value, Ordering)`,
  and `load64`, `store64`, `compareExchange64`, `fetchAdd64`, are `AtomicU32`'s and `AtomicU64`'s `…With`
  operations (§38.3, ADR 0021) on the bytes at `at`, atomic between processes, in the host's byte order; so are
  `load16`, `store16`, `compareExchange16` and `fetchAdd16` on a `u16` (ADR 0235 §2.1: SQLite's hash slots).
  `SharedMapping.fence()` is a sequentially consistent fence. `m.sync()` writes the region's changed pages to the
  file and waits (`msync`; `FlushViewOfFile` on Windows). `m.length()` and `m.offset()` describe the region.
- **A copy whose bytes are not all inside the region panics**, and so does an atomic whose bytes are not, or whose
  file offset (`offset() + at`) is not a multiple of its size.
- **A file shortened under a mapping** by another party (another process, or the program's own `f.setLength`):
  natively an access to a page wholly past the new end ends the program by `SIGBUS`, the system's default; the
  access does not complete, so nothing wrong is read or written (ADR 0232 §2.3). Windows refuses to shorten a mapped
  file. It is not made an `IoError` (ADR 0235 §2.3: only a process-wide signal handler that jumps out of a copy could).
- **`f.mapSharedReadOnly(offset: u64, length: usize)`** (ADR 0235 §2.2; lib/std's
  `ReadOnlyMapping.mapSharedReadOnly(f, offset, length)`): `Result<ReadOnlyMapping, IoError>`, the same bytes mapped
  shared for reading only (`PROT_READ`; Windows `PAGE_READONLY`), from any `File` open for reading (`File.open`
  too); one open only for writing is `BadDescriptor`. The file is never extended: a range that ends past its length is
  `InvalidInput`, as are `length` 0 and a range past 2^63 - 1. `ReadOnlyMapping` has `r.length()`, `r.offset()`,
  `r.readAt(at, into)`, `r.load16(at, LoadOrdering)` and `r.load32(at, LoadOrdering)`, with `SharedMapping`'s bounds,
  alignment, atomicity and `fence`; no method writes, so a write is an error of the checker. It has no `load64` (a
  32-bit x86 host's 64-bit atomic load may write). It is a move type that needs drop, Send and Share.
- **`MappedRead`** (ADR 0254; lib/std): the interface both mapping types implement, so code that only reads is
  generic over them (`fn f<M: MappedRead>(m: borrow M)`, or `borrow dyn MappedRead`): `length()`, `offset()`,
  `readAt(at, into)`, `load16(at, LoadOrdering)` and `load32(at, LoadOrdering)`, each `@effects()`. It has nothing
  that writes and no `load64`. `SharedMapping`'s and `ReadOnlyMapping`'s five methods are those of their
  `impl MappedRead` (§21.1: a type has one member of each name), and are called on either type as before. A type of
  the program's own may implement it (a block kept in memory) with the same contract: `length` bytes standing for
  the file's bytes from `offset`, and a panic for an access outside them or a load not aligned to its size.
- `mapShared`, `mapSharedReadOnly` and `sync` have the `sleep` effect; the copies, atomics and the fence none.
- **Where.** Hosted, on Linux, macOS, FreeBSD and the other BSDs, Android and Windows; `Unsupported` on CosmoOS.
  Under `ceesafec run --interp` a mapping is modelled by the file itself (ADR 0232 §2.5): each copy and atomic is a
  positional read or write of the file, so the program's mappings and threads see one memory and other processes see
  its bytes, but an interpreted atomic is not atomic against another process; integers are little-endian; a file
  shortened under the mapping, or removed or renamed while mapped, is a fault at the next access; `--sandbox`
  refuses it.

### 26.21 The system's secret store (ADR 0242)
- **`Secrets.read(app, name)`** (lib/std): `Result<Vector<u8>?, SecretError>`, the secret `name` of the app `app`,
  or `null` when there is none. **`Secrets.write(app, name, value: Slice<u8>)`**: `Result<void, SecretError>`, makes
  or replaces it; a reader sees the old value or the new, never part of one. **`Secrets.remove(app, name)`**:
  `Result<void, SecretError>`, `Ok` when there was none.
- **Names and sizes.** `app` is not empty, holds no `/`, `\` or zero byte, is not `.` or `..`, and is at most 128
  bytes (as `Directory.appData`'s name). `name` is 1 to 128 ASCII letters, digits, `.`, `-` and `_`, not `.` or `..`.
  A value is at most `Secrets.valueLimit()`, 65,536 bytes. Any other is `InvalidInput`, before the system is asked.
- **`SecretError`**: `Unsupported` (no store on this system), `InvalidInput`, `Locked` (not readable until the user
  unlocks the device or signs in), `Denied` (the system refused this program), `Failed`.
- **Every call blocks** and may be made from any thread; each has the `sleep` effect.
- **Where.** macOS and iOS: a keychain item (generic password, service `app`, account `name`), this device only,
  readable after the first unlock; on macOS in the data protection keychain when the program is entitled to it, else
  in the login keychain, where a rebuilt program may make macOS ask the user once to read what an older build wrote.
  Android (a program with an activity): each value sealed with an AES-256-GCM key of the Android Keystore (alias
  `ceesafe.secrets.<app>`), in the app's no-backup folder. Windows: DPAPI for the current user, in
  `%LOCALAPPDATA%\<app>\secrets`. Linux, FreeBSD, CosmoOS and `ceesafec run --interp`: `Unsupported`. A value never
  leaves the device it was written on.
- **In a group** (ADR 0246): `Secrets.readIn(group, app, name)`, `writeIn` and `removeIn` keep the secret in the
  keychain group `group` (an App Group, or a team-prefixed keychain group) an app shares with its extensions, on
  Apple's systems; elsewhere the group changes nothing. A call without a group names the app's own group only.
- **Testing.** `CEESAFE_SECRETS_DIR=<folder>` keeps the values natively as plain files `<folder>/<app>/<name>`
  instead, on every system; never for a real app's secrets.
- **Device keys** (ADR 0275): `DeviceKey.obtain(app, name, challenge)` is `Result<DeviceKeyInfo, SecretError>`: the
  device's P-256 key, made when there is none in the Secure Enclave or the Android Keystore (StrongBox, else the TEE;
  on Apple's systems the keychain where the Enclave cannot hold it), never exportable, not bound to the user's
  presence; a new key attested over `challenge` (Android's certificate chain, or App Attest's object over
  SHA-256(challenge || SPKI)); an empty challenge asks for none. `DeviceKeyInfo` holds the SPKI (`publicKey`),
  `created`, `hardware` (`bool?`), `attestation` (`KeyAttestation`: `None`, `AndroidKeyChain`, `AppleAppAttest`),
  `certificates` and `appAttest`. `publicKey(app, name)` and `sign(app, name, message)` (ECDSA, SHA-256, DER) are
  `Result<Vector<u8>?, SecretError>`, null without a key; `remove(app, name)` is `Result<void, SecretError>`. Windows,
  Linux, FreeBSD, `CEESAFE_SECRETS_DIR` and the interpreter: `Unsupported`.

### 26.22 Local notifications (ADR 0243)
- **`Notifications.requestPermission()`** (lib/std): `Result<void, NotificationError>`, asks the user once whether
  the app may notify; `Ok` when it may (already, or now), `Denied` when not. **`Notifications.show(id, title,
  body)`**: shows a notification at once, replacing the one shown with the same `id`; a tap opens the app.
  **`Notifications.clear(id)`**: removes it; `Ok` when there is none.
- **Names and sizes.** `id` is 1 to 64 ASCII letters, digits, `.`, `-`, `_` and `:`; `title` at most 256 bytes and
  `body` at most 4,096, neither with a zero byte. Any other is `InvalidInput`, before the system is asked.
- **`NotificationError`**: `Unsupported`, `InvalidInput`, `Denied` (refused, or turned off by the user), `Failed`.
- **Every call blocks** until the system has it, and may be made from any thread but the window's; each has the
  `sleep` effect.
- **Where.** Android (a program with an activity): one channel named after the app, high importance, the app's icon;
  the app declares `POST_NOTIFICATIONS`, which Android 13 and later ask the user for. iOS, and macOS in a bundled app:
  `UNUserNotificationCenter`, the default sound; nothing is shown while the app is in the foreground. Windows, Linux,
  FreeBSD, CosmoOS, a command-line program on macOS and `ceesafec run --interp`: `Unsupported`.
- **Testing.** `CEESAFE_NOTIFICATIONS_DUMP=<file>` appends `permission`, `show ID<TAB>TITLE<TAB>BODY` and `clear ID`
  lines to the file instead (a tab, newline and backslash in a text written `\t`, `\n`, `\\`), natively on every
  system, and every call is then `Ok`.
- **The tapped notification** (ADR 0325). **`Notifications.opened()`**: `String?`, the id of a notification the
  user tapped, as `show` was given it, or null when no tap waits. Each tap is given once, oldest first; at most eight
  wait, and a ninth drops the oldest. It never waits, has no effect, and may be called from any thread, the window's
  too. iOS: the runtime's delegate of `UNUserNotificationCenter`, set as the app launches; a tap on
  `IncomingCalls.offer`'s notice (`call:<callId>`) is also that call's `Answered` event. Android: CeeUI's
  `CallChoice` activity where the APK has it, else the intent that started the app. Elsewhere, and under
  `ceesafec run --interp`, always null. `CEESAFE_NOTIFICATIONS_OPENED=<id>` makes a native run's first call give
  that id (an id `show` would refuse is ignored).

### 26.23 Push tokens (ADR 0244)
- **`Push.register()`** (lib/std): `Result<PushToken, PushError>`, registers with the system's push service and returns
  this device's token, blocking until it comes (30 seconds at most), from any thread but the window's; the `sleep`
  effect. A program registers each run and sends the token to its server.
- **`PushToken`**: `service` (`PushService.Apns`, `Fcm`), `token` (APNs: the device token's bytes in hex), and
  `sandbox`: a development build's, whose pushes go to APNs's sandbox.
- **`PushError`**: `Unsupported`, `Denied` (not signed for push, or the service refused), `Failed`.
- **Where.** iOS, a windowed app: APNs, through the runtime's app delegate; the app's signing grants `aps-environment`
  (only a profile of an explicit App ID with Push Notifications does); a development build (one that carries
  `embedded.mobileprovision` with `aps-environment` `development`) is `sandbox`. Android, a windowed app whose APK
  carries Firebase Messaging and its configuration (ADR 0249; CeeUI's `ceeui-pack --firebase`): FCM, through the app's
  own Firebase, found by reflection; without Firebase `Unsupported`, and no token in the time `Failed`. While the
  program runs, the Java system property `ceesafe.program` is `running`, so the app's own messaging service can leave a
  push to it. macOS, Windows, Linux, FreeBSD, CosmoOS, a program with no window and `ceesafec run --interp`:
  `Unsupported`.
- **Testing.** `CEESAFE_PUSH_TOKEN=<text>` is the token instead, natively on every system: `apns:HEX`,
  `apns-sandbox:HEX` or `fcm:TOKEN`.
- **A notification service extension** (ADR 0246): a windowed program built into an iOS app's `PlugIns/<name>.appex`
  runs its `main` on a thread of its own while the extension lives; `NotificationExtension.next(milliseconds)` is
  `Result<PushRequest?, PushError>`, the next push (`title`, `body`, `payload`: its `userInfo` as JSON) or null in
  the time; `NotificationExtension.deliver(request, title, body)` shows it so (an empty title keeps the push's); one
  not delivered in iOS's time is shown as it came. On Android (ADR 0263) the extension is a program the APK's Firebase
  service hands each push to, in a process of its own (`:push`), while the app's program is not running (`payload`:
  the data as JSON); one not delivered within 8 seconds is shown as it came. Elsewhere `Unsupported`. `CEESAFE_PUSH_REQUEST=<file>` (title,
  body, payload on three lines) is one push instead, on every system, a delivery appended to
  `CEESAFE_NOTIFICATIONS_DUMP` as `deliver TITLE<TAB>BODY`.
- **`AppGroup.folder(group)`**: `String?`, an App Group's folder on Apple's systems, which an app and its extensions
  share; on Android, which has no groups, the app's files folder, which its processes share (ADR 0263); null where
  there is none.
- **`CloudFolder.folder(container)`** (ADR 0373): `String?`, an iCloud container's folder on Apple's systems, whose files
  the system keeps in the person's iCloud; null where there is none (no iCloud account, an app not signed for it,
  another system, `ceesafec run --interp`). **`CloudFolder.fetch(path)`**: `CloudState?`, where a file in it is, asking
  iCloud for it when it is not here: `Missing`, `Coming`, `Here` (not in iCloud yet) or `Sent` (in both). Both have the
  `sleep` effect. `CEESAFE_CLOUD_FOLDER=<dir>` is any container's folder instead, natively on every system, where a
  file there is `Sent` and another `Missing`.

### 26.24 Making a photo smaller (ADR 0266)

- **`PhotoFile.shrink(from: StringView, to: StringView, longest: u32, quality: f32)`** is `Result<PhotoSize,
  IoError>`: the photo at `from` (whatever the system decodes: JPEG, PNG, HEIC) turned upright (its EXIF orientation
  applied to the pixels), scaled so its longest side is at most `longest` pixels and never enlarged, written to `to`
  as a JPEG at `quality` (0 to 1, in thousandths) with none of its metadata. A `PhotoSize` is the result's `w` and
  `h`.
- **Errors**: `Unsupported` where CeeSafe uses no codec of the system's (Linux, FreeBSD, a program on Android with no
  window, `ceesafec run --interp`); `NotFound` for a `from` that is not there; `InvalidInput` for
  a file that is no photo the system reads, or `longest` of 0; `Other(5)` when the JPEG could not be written.
- **Systems**: macOS and iOS, ImageIO (`CGImageSourceCreateThumbnailAtIndex` with the transform, decoding no more than
  it needs; `CGImageDestination`), loaded with dlopen; Android, `org.ceesafe.window.Photos` in the runtime's dex
  (`BitmapFactory` at a power-of-two fraction, `ExifInterface`'s orientation, `Bitmap.compress`); Windows, WIC through
  COM (its scaler, flip-rotator from the EXIF orientation, and JPEG encoder), ole32.dll loaded at first use. The runtime file is
  `ceesafe_rt_image.c`, linked into a program that calls it.
- **`PhotoFile.videoFrame(from, to, longest, quality)`** (ADR 0273) is the same for a video's first frame: upright
  (the video's rotation applied), its longest side at most `longest`, a JPEG at `quality`, with the same errors. macOS
  and iOS: AVFoundation's `AVAssetImageGenerator`; Android: `Photos.videoFrame` (`MediaMetadataRetriever`); elsewhere
  `Unsupported`.
- **`VideoFile.milliseconds(from)`** (ADR 0374) is `Result<u64, IoError>`, how long a video plays, with the same errors:
  macOS and iOS, `AVURLAsset`'s duration; Android, `Photos.videoLength`; elsewhere `Unsupported`.
- **`VideoFile.shrink(from, to, longest, seconds)`** (ADR 0374) is `Result<void, IoError>`: the video encoded again as an
  MP4 at `to`, which is replaced: at most `longest` pixels on its longest side (the largest of 640, 960, 1280 and 1920
  within it, 640 at the least; never enlarged), its first `seconds` alone when that is not 0, its index first, without
  where it was taken. The call waits for it. `InvalidInput` also when `to` is `from`; `Other(5)` when the encoder failed,
  and then nothing is at `to`. macOS and iOS: `AVAssetExportSession`; elsewhere `Unsupported`.

### 26.25 Transparent huge pages (ADR 0284)

- **`ProcessMemory.disableTransparentHugePages()`** (lib/std) is `Result<bool, IoError>`. It opts the process out of
  transparent huge pages: Linux `prctl(PR_SET_THP_DISABLE, 1)` (kernel 3.15 and later), after which neither
  khugepaged nor a page fault backs the process's anonymous memory with huge pages. Its threads share the setting and
  its children inherit it. Memory already backed by huge pages stays so until it is freed.
- **`true`** once the process is out; **`false`** where the system has no transparent huge pages for a process to opt
  out of (macOS, iOS, Windows, FreeBSD), and nothing changes there.
- **Why a program calls it:** with THP `always`, khugepaged collapses any 2 MiB range with as few pages in use as its
  `max_ptes_none` allows (by default one) into a huge page, so a large, mostly untouched allocation becomes resident
  whole. A server that pre-spawns task frames calls it once at start.
- **Errors:** the system's (`Other(errno)`). Hosted only: in freestanding code the type is not defined (N0200). The
  interpreter answers `Unsupported`.

### 26.26 Virtual network interfaces (ADR 0300)

- **`VirtualNetwork.start(options: VirtualNetworkOptions)`** (lib/std `vnet.cee`) is `Result<VirtualNetwork, IoError>`:
  a virtual Ethernet interface on a network the computer makes for virtual machines, whose frames the program reads
  and writes as a VM's network card would. It waits until the system has made the interface.
- **`VirtualNetworkOptions`**: `shared()` (NAT through the computer, its DHCP and DNS; the computer is the router),
  `hostOnly()`, `bridged(name)` (on a physical interface's network: one of `VirtualNetwork.bridgeableInterfaces()`);
  then `.isolated()` (no traffic with the network's other interfaces), `.macAddress(mac)` (frames carry the program's
  MAC address; without it the system gives one), `.subnet(start, end, mask)` (shared and host-only).
- **`VirtualNetwork`** (`@noncopy`; its drop stops the interface and waits for it): `macAddress()`, `mtu()`,
  `maxPacketSize()` (a frame's largest, its header included), `subnet()` (a `VirtualSubnet`: the computer's address
  on the network and the mask); `read(mut frames)` appends the frames waiting, at most 64 (none is not an error);
  `write(frame)` sends one; `wait(timeoutMs) -> Result<bool, IoError>` is true when frames arrived since the last wait
  (read until none is left after each true); `writer()` is a `VirtualNetworkWriter` that writes from another thread
  and fails with `BadDescriptor` once the interface is stopped.
- **Systems**: macOS's vmnet.framework, loaded with dlopen at the first start (no program links it); its blocks are
  the runtime's (`ceesafe_rt_vnet.c`, linked into a program that calls it). The program needs the
  `com.apple.security.virtualization` entitlement (ADR 0295's signing carries it); without it the system refuses:
  `PermissionDenied`. Elsewhere, and in the interpreter, every call is `Unsupported`.
- **Errors**: `PermissionDenied` (refused), `InvalidInput` (an option the system does not take), `OutOfMemory`,
  `Other(errno)` for the rest; `BadDescriptor` for a writer whose interface stopped.

### 26.27 File status, symbolic links, owners, times, open options, directories and volumes (ADR 0299)

- **Status** (lib/std `fs.cee`'s types; the functions are `File`'s, `Directory`'s and an open file's): `File.status(path)`
  (`stat`), `File.linkStatus(path)` (`lstat`: a link's own) and `f.status()` (`fstat`) are `Result<FileStatus, IoError>`.
  A `FileStatus` has `kind: FileKind` (`File`, `Directory`, `SymbolicLink`, `Fifo`, `Socket`, `CharacterDevice`,
  `BlockDevice`, `Other`), `permissions` (the low twelve mode bits), `size`, `allocated` (`st_blocks` × 512), `links`,
  `user`, `group`, `inode`, `device`, `specialDevice`, `blockSize`, `accessed`, `modified`, `changed` (`UnixTime`s;
  `changed` is the status change time) and `created: UnixTime?` (macOS's birth time).
- **Symbolic links**: `File.createSymbolicLink(target, path)` (the target stored as given) and
  `File.readSymbolicLink(path) -> Result<OsString, IoError>`.
- **Owners, times, a link's mode**: `File.setOwner(path, user: u32?, group: u32?, follow: bool)` (null keeps one;
  `follow` false is `lchown`); `File.setTimes(path, accessed: FileTime, modified: FileTime, follow: bool)` and
  `f.setTimes(accessed, modified)`, with `enum FileTime { Keep, Now, At(UnixTime) }`; `File.setLinkPermissions(path,
  mode)` (`fchmodat(AT_SYMLINK_NOFOLLOW)`; Linux changes no link's own mode: `Unsupported` there).
- **Opening**: `File.openWith(path, OpenOptions)`, the builder `OpenOptions.of()` with `read()`, `write()`, `append()`,
  `truncate()`, `create(mode)`, `exclusive()`, `noFollow()` (no link as the last name), `noSymbolicLinks()` (none
  anywhere: `O_NOFOLLOW_ANY`, `openat2(RESOLVE_NO_SYMLINKS)`; `Unsupported` where the system cannot) and `directory()`.
  It opens through the built-in `File.openFlags(path, flags: u32, mode: u32)` (flags 1 read, 2 write, 4 append,
  8 truncate, 16 create, 32 exclusive, 64 no follow, 128 no links, 256 a directory). An open file's `syncAll()`,
  `syncData()` and `setLength(n)` (ADR 0075) are the ADR's `sync`, `syncData` and `setLength`.
- **No links on the way** (`PathOptions.of().noSymbolicLinks()`): `File.statusWith` (a link as the last name refused
  too), `linkStatusWith`, `createSymbolicLinkWith`, `readSymbolicLinkWith`, `setOwnerWith`, `setTimesWith`,
  `setLinkPermissionsWith`, `removeWith`, `renameWith`, `linkWith`, and `Directory.createWithOptions`, `removeWith`,
  `entriesWith`: the parent is opened refusing links anywhere (macOS `O_NOFOLLOW_ANY`, Linux `openat2`, other POSIX
  systems and a Linux without `openat2` (a kernel before 5.6) one name at a time with `openat(O_NOFOLLOW)`) and the last name is acted on relative to it without following
  it. A link on the way is `SymbolicLink`. A server that builds paths from names it was given (a file server for a
  virtual machine) never leaves its folder through a link.
- **Directories and volumes**: `Directory.entries(path) -> Vector<DirectoryEntry>` (`name: OsString`, `kind`, `inode`;
  `.` and `..` left out), `Directory.createWith(path, mode)`, `Directory.volume(path) -> VolumeStatus` (`statvfs`:
  `total`, `free`, `available` in bytes, `blockSize`, `fragmentSize`, `blocks`, `freeBlocks`, `availableBlocks`,
  `files`, `freeFiles`, `nameMax`).
- **Systems**: macOS, Linux, the BSDs (`ceesafe_rt_io.c`). Windows, CosmoOS and the interpreter answer `Unsupported`
  (the interpreter's `File.openFlags` models read, write, append, truncate, create and exclusive); Windows is a later
  step (ADR 0299 §2.6).

### 26.28 macOS virtual machines (ADRs 0309, 0310, 0312, 0318)

lib/std `macvm.cee`: macOS guests on Apple silicon through Apple's Virtualization.framework.

- **`MacRestoreImage`**: `load(path)` reads an install image (an IPSW; `NotFound`, `InvalidInput` for a file that is
  not one); `latest()` names the newest this Mac supports without downloading it, `latestUrl()` its URL;
  `requirements() -> MacRequirements?` (`hardwareModel: Vector<u8>`, `minimumCpus: u32`, `minimumMemoryMib: u64`;
  null when this Mac cannot run that macOS); `version() -> String` ("26.1 (25B78)"); `url() -> String`.
- **`MacPlatform`**: `create(auxPath, hardwareModel)` makes a machine identifier and the auxiliary storage file (the
  machine's NVRAM; `AlreadyExists` when the file is there, `InvalidInput` for bytes that are not a hardware model,
  `Unsupported` for one this Mac cannot run); `identity() -> Vector<u8>`, the hardware model and machine identifier
  as one opaque byte string of the runtime's layout, which the program keeps; `open(auxPath, identity)` takes them
  back (read by `MacVirtualMachine.create`).
- **`MacVmConfig`**: a builder, `create(platform, cpus, memoryMib)`, then `.disk(path, readOnly)` (raw images, the
  first the boot disk), `.network(MacNetwork.nat(mac) | MacNetwork.none())`, `.display(width, height,
  pixelsPerInch)`, `.share(tag, folder, readOnly)` (each a folder in the guest's Finder, under the automount tag),
  `.sound(output, input)`, `.keyboardAndTrackpad()` (the Mac's, on by default; USB ones before macOS 14 and 13).
  Entropy and a memory balloon are always there. Nothing touches the system before `MacVirtualMachine.create`.
- **`MacVirtualMachine`** (`@noncopy`, Send and Share; its drop stops the machine at once and waits): `create(config)`
  validates (a size or device the framework refuses is `InvalidInput`, the CPUs and memory checked first against
  the framework's limits and the Mac's memory); `install(ipsw, progress)`, `progress` a `fn(f64)` called with the
  fraction done; `start()`, `requestStop()` (the power button), `stop()` (at once), `pause()`, `resume()`,
  `saveState(path)` (a paused machine) and `restoreState(path)` (into a stopped one, which is then paused), macOS 14
  and later, else `Unsupported`; `state() -> MacVmState` (`Stopped`, `Starting`, `Running`, `Pausing`, `Paused`,
  `Resuming`, `Stopping`, `Saving`, `Restoring`, `Error`); `waitUntilStopped(timeoutMs) -> Result<MacVmStop?,
  IoError>` (null after the time; `MacVmStop` is `GuestShutDown`, `Stopped` — at once, or never started — or
  `Error(text)`); `runWindow(title, width, height) -> MacVmStop` and `runHeadless() -> MacVmStop`, on the main thread
  only, the application's loop with a window of the machine's view (keyboard and trackpad; the guest's display
  follows the window on macOS 14) or none, until the machine stops or the window is closed (then `requestStop`, and
  `stop` if the guest has not stopped in 20 s); `lastErrorText() -> String`, the framework's text for this thread's
  last failed call.
- **Threads**: the machine lives on the main queue (a view needs it). A call on the main thread runs there and waits
  running the main run loop; a call on another thread runs its part on the main queue and waits, so the main thread
  must then be serving it (in `runWindow`, `runHeadless` or a call of these types).
- **Systems**: `ceesafe_rt_vz.c`, linked into a program that uses it, loads Virtualization.framework (and AppKit for
  the window) with dlopen. The program needs the `com.apple.security.virtualization` entitlement (ADR 0295's
  signing): without it `create` and the framework's image calls are `PermissionDenied`. On other systems, Intel
  Macs, before macOS 12 and in the interpreter every call that reaches the system is `Unsupported`.
- **Errors**: `PermissionDenied`, `InvalidInput`, `NotFound`, `AlreadyExists`, `StorageFull`, `Unsupported`,
  `OutOfMemory`; `Other(errno)` for the framework's other errors. `IoError` carries no text: the framework's is
  `MacVirtualMachine.lastErrorText()`.
- **Screen and input (ADR 0310)**: while the machine is in `runWindow` or `runHeadless` (whose view is in a window
  off screen, never shown or activated), `screenshot() -> Result<MacScreen, IoError>` gives the guest's display as
  8-bit RGBA rows from the top at the size the display has (`InvalidInput` before a view or a first frame);
  `key(MacKey, MacModifiers, down)` sends a key by its macOS virtual key code (`MacKey.of(u16)`, `letter`, `digit`,
  `function(n)` and named keys; a modifier's own key changes the modifiers), `pointer(x, y)` moves the pointer to a
  pixel of the display (`InvalidInput` outside it; a drag with a button held), `button(MacButton, down)` presses or
  releases `Left`, `Right` or `Middle` at the pointer. `scroll(dx, dy)` is `Unsupported`: the view takes no scroll
  a program makes. No Screen Recording or Accessibility permission is involved: nothing is read from or posted to
  the window server's event stream.
- **Console ports (ADR 0312)**: `MacVmConfig.consolePort(name)` adds a named port (1 to 63 bytes of printable ASCII,
  up to four) of a virtio console, which a program in the guest opens as a file (`/dev/cu.NAME` in macOS);
  `readPort(name, into, timeoutMs) -> Result<usize, IoError>` gives what the guest wrote (0 after the timeout),
  `writePort(name, bytes)` queues bytes for it (1 MiB, then `StorageFull`), `portIsOpen(name) -> bool` says whether a
  program in the guest holds it; `NotFound` for another name; macOS 13 and later, else `Unsupported`. The runtime
  joins each port to two pipes (`VZFileHandleSerialPortAttachment`); the console's delegate tells it the opens.
- **Drops and drags (ADR 0318)**, on any thread, while `runWindow` shows the machine: `vm.nextDrop()` is the paths of
  the next files dropped on its window (`Vector<String>?`, files only, at most 64 queued); `vm.offerDrag(items: borrow
  WindowDragItems)` gives what the window drags out when the pointer leaves the machine's view with the left button
  held (pressed in the view): the runtime starts that drag from the event itself (an offer is used once, a new one
  replaces it; `InvalidInput` for no item, more than 4096, or a name that is not one); `vm.withdrawDrag()` takes it
  back. `vm.nextPromise()`, `vm.keepPromise(id, written)` and `vm.nextDragEnd()` are §26.13's (ADR 0315) on the
  machine; its promises fail by themselves after 10 minutes, or when its window goes. The guest still holds its button
  after the drag: the program releases it (`key`, then `button`). The window's content is a container view of the
  runtime's around the framework's view, a file-URL drop target and the drag's source.

### 26.29 The host's USB devices (ADR 0322)

- **`UsbHost.devices()`** (lib/std `usb.cee`) is `Result<Vector<UsbDeviceInfo>, IoError>`: the USB devices plugged in,
  hubs included, possibly none. `UsbDeviceInfo`: `location: u64` (where it is plugged in, the same while it stays
  there), `vendor`, `product`, `release` (`u16`), `deviceClass: u8`, `speed: UsbSpeed` (`Low`, `Full`, `High`, `Super`,
  `SuperPlus`), `claimed: bool` (a system driver has it), and its `name`, `maker` and `serial` strings ("" when it has
  none).
- **`UsbHost.open(location, options: UsbOpen) -> Result<UsbDeviceHandle, IoError>`**: `UsbOpen.plain()` opens it as it
  is (a claimed device opens, but its claimed interfaces are `PermissionDenied`); `UsbOpen.capture()` takes it from its
  system drivers first and gives it back when the handle is dropped (macOS: root or Apple's
  com.apple.vm.device-access entitlement, else `PermissionDenied`, the device left with its drivers). `NotFound`:
  nothing plugged in there.
- **`UsbDeviceHandle`** (`@noncopy`; its drop closes the device, giving a captured one back): `descriptor()` (the
  device descriptor), `configurationDescriptor(index)` (whole, its interfaces' and endpoints' after it),
  `setConfiguration(value)`, `control(setup: [u8; 8], data, timeoutMs) -> Result<usize, IoError>` on the default pipe
  (the setup packet's direction bit says whether `data` is read into or written from), `reset()`,
  `claimInterface(number, alternate) -> Result<UsbInterfaceHandle, IoError>`.
- **`UsbInterfaceHandle`** (`@noncopy`; its drop releases it): `bulkIn`, `bulkOut`, `interruptIn`, `interruptOut` by
  endpoint address with a timeout in milliseconds, the bytes moved; `clearStall(endpoint)`; `endpoints()` is a
  `UsbEndpoints` (`transferIn`, `transferOut`, `clearStall`) for other threads, two endpoints at once from two
  threads, `BadDescriptor` once the interface is released.
- **Errors**: a stalled endpoint `BrokenPipe` (then `clearStall`), a device unplugged `NotConnected`, no answer within
  the timeout `TimedOut`, an endpoint the interface lacks or of the wrong direction `NotFound` or `InvalidInput`.
  Every call blocks its caller. No isochronous transfers.
- **Systems**: macOS's IOKit (IOUSBLib), loaded with dlopen (`ceesafe_rt_usb.c`, linked into a program that calls
  it). Elsewhere, and in the interpreter, every call is `Unsupported`.

### 26.30 Byte streams: `Reader` and `Writer` (ADR 0349)

lib/core's `Reader` and `Writer` join the types that read and write bytes, so one function takes a file, a socket, a
pipe, a standard stream, a slice or a vector. They are in lib/core, so freestanding code implements and uses them too.

- `interface Reader`: `read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>`, at most `into.length`
  bytes into the front of `into`, 0 only at the end of the stream (or for an empty `into`); and two default methods.
  `readExact(into) -> Result<bool, IoError>` fills `into` whole and answers `true`, or `false` when the stream ended
  first (what was read is then in `into` but not counted). `readToEnd(out: borrow mut Vector<u8>) ->
  Result<usize, IoError>` appends the rest of the stream to `out` and answers how many bytes; a failed allocation is
  `IoError.OutOfMemory`, and what was appended before stays.
- `interface Writer`: `write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>` writes every byte or fails,
  as `File.write` does, so no caller loops over a short write; `flush(borrow mut this) -> Result<void, IoError>`
  hands on what the writer holds buffered, and by default does nothing.
- `SliceReader<region r>` (lib/core): `SliceReader.of(bytes)` reads a borrowed `Slice<u8>`; `remaining()` is what
  is left. `Vector<u8>` is a `Writer` whose `write` appends (`IoError.OutOfMemory` if it cannot grow, the vector
  unchanged). `Streams.copy(mut from, mut to) -> Result<u64, IoError>` copies a `Reader` to a `Writer` until the
  end, through an 8 KiB buffer on the stack, and answers the bytes copied; it does not flush.
- lib/std: `File` and `TcpStream` are both, through impls whose methods forward to the built-in ones (built-in
  methods are not adopted, §21.1). `ChildOutput` is a `Reader` and `ChildInput` a `Writer`, adopting their own
  `read` and `write`. `Console.input()`, `Console.output()` and `Console.error()` (hosted) give `StandardInput` (a
  `Reader`, as `Console.read`), `StandardOutput` (a `Writer`, in order with `Console.write`; `flush` is
  `Console.flush()`) and `StandardError` (a `Writer` that writes its bytes as they are, standard output flushed
  first, as `Console.writeError`). They hold nothing, so any number may exist.
- lib/std's asynchronous ones (§40): `AsyncReader` (`async fn read(borrow this, into: SliceMut<u8>) ->
  Result<usize, AsyncError>`, with `readExact` and `readToEnd` by default, a failed allocation
  `AsyncError.Io(IoError.OutOfMemory)`) and `AsyncWriter` (`async fn write(borrow this, bytes: Slice<u8>) ->
  Result<void, AsyncError>`, every byte or an error; `finish` ends the writing half, by default nothing). Their
  receivers are `borrow this`, as the sockets' own methods are, so one task can read while another writes.
  `AsyncTcpStream`, `AsyncUnixStream` and `AsyncVsockStream` are both, adopting their own `read` and `write`;
  `AsyncConsole.output()` gives `AsyncStandardOutput`, an `AsyncWriter` in order with `AsyncConsole.write`; the sockets'
  `finish` is their `shutdownWrite`. `AsyncStreams.copy(from, to) -> Result<u64, AsyncError>` is `Streams.copy`'s
  counterpart, and `AsyncStreams.pump(a, b) -> Result<void, AsyncError>` copies both ways at once, each direction until
  its reader ends and then finishing the other side's writing, and returns when both have ended; the first error cancels
  the other direction and is the result.
- Buffered adapters (lib/std): `BufferedReader.over(reader, capacity)` is a `Reader` that reads `R` in blocks and adds
  `readLine(line: borrow mut String) -> Result<bool, IoError>` (as `Console.readLine`: false at the end, `\n` or
  `\r\n` taken off, a line that is not UTF-8 `InvalidInput` and consumed) and `readUntil(byte, out: borrow mut
  Vector<u8>) -> Result<usize, IoError>` (through `byte`, or to the end; 0 only at the end).
  `BufferedWriter.over(writer, capacity)` is a `Writer` that holds small writes; a write as large as its capacity goes
  straight through; `flush` writes what it holds and flushes `W`, and its drop writes what is left and ignores an
  error, as `File`'s drop does, so a program that must know calls `flush`. Each holds its stream by value, so `R` and
  `W` are unscoped types (N0274 otherwise), and `inner()` lends it. `AsyncBufferedReader` (`read`, `readUntil`,
  `readLine`) and `AsyncBufferedWriter` (`write`, `flush`, `finish`) are their counterparts over an `AsyncReader` and
  an `AsyncWriter`; their methods take `borrow mut this`, so one task uses one at a time, and they do not implement
  the asynchronous interfaces, whose `borrow this` would let two tasks share the buffer. A drop cannot await: an
  `AsyncBufferedWriter` dropped holding bytes panics in a debug build and loses them in a release one.

### 26.31 Checked formatting: `format` and `Display` (ADR 0350)

`dest.format("user {} is {} years old", name, age)` appends text with values in it, checked at compile time.

- The forms: `dest.format(template, values…)` appends to `dest`; `String.format(template, values…) ->
  Result<String, AllocError>` makes a new string; `Console.format`, `Console.formatLine` write to standard output and
  `Console.formatError`, `Console.formatErrorLine` to standard error (`void`, as `write` and `writeLine`). The
  template is a string literal written in the call (N0367). A call `x.format(…)` whose first argument is a string
  literal is always this form; another type's own method named `format` is called with any other first argument.
- Holes: `{}` takes the next value, in order; `{name}` takes the name `name` in scope where the call stands (a local,
  a parameter, `this`, a constant or a static), and `{name.a.b}` a path of its fields (ADR 0352 §2.2). After a colon, a spec: a fill character and an alignment (`<` left, `>` right,
  `^` centred), `0` (zeros after the sign, up to the width), a width, `.` and a precision (the digits after a float's
  point, rounding its exact value half to even), and `x`, `X` (hexadecimal, lower or upper case), `o`, `b` or `c` (an
  integer as the character it is; U+FFFD for one that is no Unicode scalar value), each if wanted: `{total:*>10.2}`.
  The width counts characters (Unicode scalar values). A brace meant as text is `\{` and `\}` (or `\u{7B}`, `\u{7D}`)
  in an ordinary literal and `{{` and `}}` in a raw one. N0400 does not look at a template.
- Each hole's value is shown by its type: lib/core's `interface Display { fn display<S: TextSink>(borrow this, out:
  borrow mut S, spec: FormatSpec); }`, implemented for every integer type (to the right by default), `f32` and `f64`
  (§35.7's shortest text without a precision; `Infinity` and `NaN` as that text), `bool` (`true`, `false`),
  `String` and `ByteString` (its UTF-8, each ill-formed part as U+FFFD), all text to the left by default. A view
  cannot implement `Display` (a `borrow` of a view would be a reference to a reference, §25.4): a `StringView`, a
  `ByteStringView` and a `StringView?` are shown through `Show.text`, `Show.bytes` and `Show.optionalText`, and an
  optional of another type through `Show.optional`, `null` for none. A program implements `Display` for its own types;
  `FormatSpec` says what the hole asked for, and `Show` has the padding and the numbers (`Show.padded`,
  `Show.integer`, `Show.float`, `Show.text`, `Show.characters`). A value of a type without `Display`, and a spec that
  does not fit a built-in type (a radix on a text, a precision on an integer, `c` on a float, zeros on a `bool`), are
  N0368. A program's own type takes any spec.
- `x.toString() -> Result<String, AllocError>` (ADR 0391 §2.1) is a default method of `Display`: `String.format("{}",
  x)`, so every type that implements `Display` has it, the integer types, `f32`, `f64`, `bool`, `String` and
  `ByteString` among them. A type with a method `toString` of its own calls its own, also through a bound `T: Display`.
- Of the same ADR (§2.2, §2.3): lib/core's `FloatClass`, implemented for `f32` and `f64`, gives `x.isNaN()`,
  `x.isInfinite()` and `x.isFinite()`, tests of the bits, in every profile; lib/std's `AppendAscii` gives a `String`
  `appendAscii(b: u8) -> Result<void, AllocError>`, the ASCII character whose byte is `b`, which panics for a byte
  of 128 or more. Text is ordered by `compare` (`TextView`, an `i32`, by the bytes).
- Destinations: a type that implements `FormatTarget<E>` (`fn put(borrow mut this, text: StringView) ->
  Result<void, E>`: `String` and `Vector<u8>`, `E = AllocError`) is written through a `FormatRun`, which keeps the
  first error and appends nothing after it; the call is `Result<void, E>`. A `TextSink` (`TextWriter`, which cuts
  and never fails, or a program's own) is written through a `SinkRun`, and the call is `void`. A `Writer` (§26.30)
  is written through a `WriterTarget`, which gathers the text in 256 bytes on the stack and writes when they are
  full and at the end; the call is `Result<void, IoError>`. Any other receiver is N0369.
- What runs: the checker rewrites the call into a block a reader could have written, and nothing after it knows the
  word `format`: the destination's run is made, then each value with a call in it is computed into a local, in
  order (as a call's arguments are before the call), then `put` of each piece of text and `display` (or a `Show`
  function) of each value, borrowed, with the hole's `FormatSpec`, then the run's `end()`, the call's value:

  ```ceesafe
  { var run = FormatRun.start(mut dest); run.put("a "); x.display(mut run, FormatSpec.plain()); run.end() }
  ```

- Interpolated strings (ADR 0352): `$"User: {name}, age: {age}"` (grammar.md §1.6) is a template whose holes name
  their values: `{name}` or `{name.a.b}`, with a spec as above; a `{}` hole, and one that computes its value
  (`{a + b}`), are N0367. Its value is lib/core's `Interpolation<r>`, made by `Interpolation.of` over a closure that
  writes the text and shows each hole as above into a `borrow mut TextOut` (a `TextSink` that passes each piece on to
  the sink showing the string). It borrows what the holes name
  (region `r`), allocates nothing, and implements `Display`: a width pads its text as a text (the rest of a spec does
  not apply); `String.format($"…")` and `String.format("{}", s)` make a `String` of it. Given to `Console.write`,
  `writeLine`, `writeError` or `writeErrorLine`, it is that `format` itself (`Console.writeLine($"x = {x}")` is
  `Console.formatLine("x = {x}")`, with no closure); as the template of a `format` it is the same template. It is
  not returned from the function that writes it, and a value it names cannot change while it lives (§36).

### 26.32 Civil dates and times (ADR 0390)

The proleptic Gregorian calendar of ISO 8601 and RFC 3339, years -9999 to 9999 (year 0 is 1 BC).

- **lib/core** (`lib/core/calendar.cee`, every profile): `Weekday` (Monday to Sunday; `isoNumber`,
  `daysFromSunday`, `plus`, `name`, `shortName`), `Date`, `TimeOfDay`, `DateTime { public date: Date; public time:
  TimeOfDay; }` (a civil time with no offset), `OffsetDateTime` (a civil time and its offset, less than a day either
  way: one instant) and `DateFormatError { OutOfMemory, BadDirective(usize) }`. Each is `Copy`, has `==`
  (`@derive(Equal)`; on `OffsetDateTime` the fields, so `12:00+03:00` and `09:00Z` are not `==`), `Display` and
  `compare(other) -> i32` (on `OffsetDateTime`, of the instants).
- Constructors that could leave the range return an optional (`Date.of`, `Date.fromDaysSinceEpoch`, `TimeOfDay.of`,
  `OffsetDateTime.of`, `fromUnix`, and the readers); arithmetic (`plusDays`, `plusMonths`, `plusYears`,
  `DateTime.plusSeconds`, `plusNanoseconds`) panics outside it, beside `checked…` forms that return an optional.
  `plusMonths` and `plusYears` clamp the day to the new month's last.
- Reading: `Date.parse` (`YYYY-MM-DD`), `TimeOfDay.parse` (`HH:MM`, `HH:MM:SS`, a fraction of 1 to 9 digits),
  `DateTime.parse` (a `T`, `t` or a space between), `OffsetDateTime.parseRfc3339` (RFC 3339 §5.6's `date-time`; `Z`,
  `z` or `±hh:mm`, `-00:00` as 0, a second of 60 read as 59, more than nine digits of fraction refused).
- Writing: `Display` writes ISO 8601 and RFC 3339: `2026-10-05`, `-0044-03-15`, `09:05:47` with the fraction's
  significant digits (`.25`), `2026-10-05T09:05:47`, and `…Z` for offset 0 or `…+03:00` (`+hh:mm:ss` for an offset
  with seconds). `formatted(pattern) -> Result<String, DateFormatError>` and `appendFormatted(mut out, pattern)` take
  (not `format`, whose call with a literal is §26.31's checked formatting)
  `strftime`'s directives: `%Y %y %m %d %e %j %H %I %M %S %p %f %3f %6f %a %A %b %B %u %w %F %T %z %:z %s %%`, `-`
  after `%` dropping a number's padding, English names; `%z` and `%:z` write an offset's seconds when it has any
  (`-045602`, `-04:56:02`, as `Display` does). A directive the value has nothing for (`%H` of a `Date`, `%z`
  of a `DateTime`), an unknown one and a trailing `%` are `BadDirective(offset of its %)`, and nothing is appended.
- **lib/std** (`lib/std/host.cee`): `UnixTime` has `==`, `compare`, `plusSeconds`, `plusNanoseconds`, `utc()`,
  `local()`, `withOffset(seconds)`, `inZone(zone)` (each an `OffsetDateTime?`, null outside the range, since a
  `UnixTime` may be any `i64`), `UnixTime.of(x)`, `UnixTime.parseRfc3339(text)` and `Display` (RFC 3339 in UTC;
  `@seconds.nanoseconds` outside the range). `Clock.utcNow()` and `Clock.localNow()` are `OffsetDateTime`s.
- `interface TimeZone { fn offsetAt(borrow this, at: UnixTime) -> i32; fn resolve(borrow this, local: DateTime) ->
  OffsetDateTime?; }`: `resolve`'s default gives, where the clocks went back and `local` happened twice, the earlier
  instant, and where they went forward and it never happened, `local` moved forward by the gap's length (RFC 9557's
  `compatible`). `FixedZone.utc()`, `FixedZone.of(seconds)` and `SystemZone.create()` (the zone `Clock.localOffset`
  reads; UTC in the interpreter) implement it; a tz database's zone is one more type that does.

### 26.33 A PDF's pages (ADR 0418)

- **`PdfDocument.open(path: StringView)`** is `Result<PdfDocument, PdfError>`: the PDF at `path`, read by the system's
  own renderer. A `PdfDocument` is `@noncopy`; its drop closes it. It needs no window, and it may be used on any thread,
  one call at a time: pages are drawn off the UI thread (`Async.blocking`).
- **`pageCount()`** is the number of pages; **`pageSize(index)`** is `Result<PdfPageSize, PdfError>`, the page's
  `width` and `height` in points (1/72 inch), as it is shown: its crop box, turned by its rotation.
- **`render(index, width: u32, height: u32, pixels: SliceMut<u32>)`** is `Result<void, PdfError>`: the page scaled to
  fill `width` × `height` pixels, on white, row by row from the top, each pixel `0xAABBGGRR` with alpha 255 (what
  `Raster.imagePixelsMut` takes). The caller keeps the aspect ratio.
- **Errors** (`PdfError`): `Unsupported` where there is no renderer (Linux, FreeBSD, `ceesafec run --interp`, a
  freestanding build); `NotPdf` for a path that is not there or a file the system does not read as a PDF, a
  password-protected one included; `NoPage` for an index past the last page; `TooLarge` for more than 16 777 216
  pixels, a width or height of 0, or `pixels` shorter than `width × height`; `Failed` when the renderer failed.
- **Systems**: macOS and iOS, CoreGraphics' `CGPDFDocument` drawn into an RGBA bitmap context over the caller's pixels,
  loaded with dlopen; Android, `org.ceesafe.window.PdfPages` in the runtime's dex (`PdfRenderer` over a
  `ParcelFileDescriptor`, into an `ARGB_8888` bitmap filled white, its thread attached to the VM for the call);
  Windows, `Windows.Data.Pdf` (the renderer printing uses, ADR 0178 §6), COM set up for each call. The code is in the
  window runtime's file, linked into a program that calls it.

### 26.34 A file replaced whole: `FileReplacement` (ADR 0443)

lib/std's `FileReplacement` writes a new content for the file at a path beside it and puts it in its place at once: a
reader, a crash and a power cut see the old file or the new one, never a part of it. It is `@linear` (§14.8): every
way out of the code that has one ends it with `commit` or `discard`. Hosted only; its calls may sleep, so a task makes
the whole replacement in one `Async.blocking`.

- `FileReplacement.create(path)`: `Result<FileReplacement, IoError>`. It opens a new file in the path's directory, named
  `.ceesafe-`, sixteen random hexadecimal digits and `.tmp`. The path need not exist; its directory must. A path without a
  last name (empty, or ending with a separator) is `InvalidInput`.
- `r.write(bytes)`: `Result<void, IoError>`, every byte after what was written before. `r.file()`: `borrow mut File`, the
  new file, to write it in another way. `r.temporaryPath()`: `OsStringView`, its path until `commit`.
- `r.commit()`: `Result<void, IoError>`. It syncs the file (`File.syncAll`), closes it, renames it over the path
  (`File.rename`) and syncs the directory (`Directory.sync`). After an error of the sync or the rename the old file is as
  it was and the new one is removed; after an error of the last step the new file is at the path, and a power cut may
  still bring the old one back.
- `r.discard()` removes the new file, and the file at the path stays as it was.
- The new file has a created file's permissions (§26.3), not those of the file it replaces;
  `File.setPermissions(r.temporaryPath(), mode)` before the first `write` gives it others. A symbolic link at the path
  is itself replaced. A crash before the end leaves the new file under its own name.

### 26.35 The terminal a program runs in: `Console.terminalSize` and `RawTerminal` (ADR 0468)

lib/std gives a program that fills its terminal what it needs of it: the terminal's size, keys as they are typed, and
word of a new size in the same wait. Hosted only.

- `Console.terminalSize(stream)`: `TerminalSize?`, the `columns` and `rows` (`u32` each) of the terminal that the
  standard stream is (`ConsoleStream.Input`, `Output` or `Error`, §26.9), or `null` when the stream is no terminal or
  the terminal tells no size. It changes nothing: a program that only wraps its lines asks it and is done. On Windows
  it is the console's window, not its buffer.
- `RawTerminal.open()`: `Result<RawTerminal, IoError>`. Standard input's terminal is made raw: no echo, no line
  editing, no flow control, and no signals from keys, so Ctrl+C is the byte 3 and not `ProcessSignal.Interrupt`
  (§26.15). What the program writes reaches the terminal unchanged: a line ends `\r\n`. On Windows the console gives
  keys as the escape sequences a Unix terminal sends, and heeds those a program writes. `Err(IoError.Unsupported)`
  when standard input is no terminal, on CosmoOS and in the interpreter; `Err(IoError.AlreadyExists)` while another
  `RawTerminal` lives: there is one for the process at a time. The value is `@noncopy`. Nothing is written to the
  terminal: another screen, a hidden cursor, the mouse and marks around pasted text are escape sequences the program
  writes, and takes back, itself.
- The waits give a `TerminalInput`: `Bytes(n)`, the `n` bytes written to the start of the buffer; `Resized(size)`;
  or `Closed`.
  - `t.read(mut buffer)` blocks the thread until one of them comes, and `t.readTimeout(mut buffer, ms)` for `ms`
    milliseconds at most, then giving `null`. Both flush standard output first, so that what was drawn is seen, and
    both are N0295 in async code. `t.poll(mut buffer)` gives what is there or `null` at once. `await
    t.readAsync(mut buffer)` parks the task (`Result<TerminalInput, AsyncError>`). A cancelled task's `readAsync` is
    `Err(AsyncError.Cancelled)` at once (§40.7), also while input waits, and takes nothing: what was typed is there
    for the next wait. `poll` and `readAsync` do not flush: a task writes with `AsyncConsole` (§40.4), which holds
    nothing back.
  - **Bytes** are what the terminal sent, in order: UTF-8 for characters, escape sequences for the other keys, the
    mouse and pasted text. A wait takes all that is there, as far as the buffer has room; the rest waits. A
    character or a sequence may be divided between two waits. Turning them into keys is a package's work, not
    lib/std's: the sequences depend on the terminal and on what the program asked of it.
  - **Resized** carries the size the terminal has when the wait returns. Several changes that nobody took are one. A
    terminal that is given the size it had tells of it too, which is how one asks to be drawn anew. `t.size()` gives
    the size at any time: standard output's terminal, or standard input's when output is redirected, and 80 by 24
    for a terminal that tells none.
  - **Closed** comes when the terminal is gone or its input has ended, and again on every later wait.
- **Putting the terminal back.** The value's drop puts the terminal's settings back as they were. What was typed
  and not read may be lost with it: what the runtime had taken from the terminal is dropped, and what the terminal
  still held stays for whoever reads next. `Process.exit` and a panic put them back too (a panic after its line is
  printed). A signal that ends the process does not, as in C: a program that may be ended by `SIGTERM` or `SIGHUP`
  subscribes with `ProcessSignals` (§26.15) and drops its `RawTerminal` when it is asked to end. A child made by
  `Process.spawn` (§26.16) inherits the terminal as it is.
- While a `RawTerminal` lives the program reads its keys from it: which of it and `Console.read` or
  `Console.readLine` a byte reaches is not defined.
- **The runtime** (`ceesafe_rt_terminal.c`, linked into a program that opens one): a thread, which exists only while
  the terminal is open, sends each byte into a channel lib/std made, and waits for room, so no key is dropped. POSIX:
  `termios` on descriptor 0; `SIGWINCH`, whose handler only writes a byte to a pipe the thread waits on, as the
  signal subscription's does. Windows: `SetConsoleMode` (`ENABLE_VIRTUAL_TERMINAL_INPUT` with `ENABLE_WINDOW_INPUT`;
  for output `ENABLE_VIRTUAL_TERMINAL_PROCESSING` and `DISABLE_NEWLINE_AUTO_RETURN`) and `ReadConsoleInputW`, whose
  records hold the keys and each new size.
- **The interpreter** makes no terminal raw and asks none for its size: `open` is `Unsupported` and
  `Console.terminalSize` is `null` under `run --interp`.

```ceesafe
fn main() {
    let Ok(opened) = RawTerminal.open() else { return; };
    var terminal = opened;
    var keys = [0u8; 64];
    loop {
        match (terminal.read(mut keys[..])) {
            TerminalInput.Bytes(n) => {
                if (n > 0 && keys[0] == 'q') { break; }
                Console.write($"{n} bytes\r\n");
            }
            TerminalInput.Resized(size) => { Console.write($"{size.columns} by {size.rows}\r\n"); }
            TerminalInput.Closed => { break; }
        }
    }
}
```

### 26.36 A program in a terminal of its own: `ChildTerminal` (ADR 0470)

§26.16 starts a program whose streams are pipes, and §26.35 is the terminal a program runs in. A `ChildTerminal` is
what a terminal window, a multiplexer or an SSH server holds for each shell: a program that was started in a new
terminal, and that terminal's other end. Hosted only.

- `ChildTerminal.spawn(program, arguments, options, size)`: `Result<ChildTerminal, IoError>`. `program` is found on
  `PATH` as `Process.spawn` finds it (§26.16), and `spawnOs` takes arguments that are OS strings. The new terminal has
  `size` (a `TerminalSize`, §26.35; each side from 1 to 32,767 cells, and a side outside that is the nearest of the
  two) and is the program's standard input, output and error. So the program sees what it would in a window:
  `Console.isTerminal` is true, `Console.terminalSize` is `size`, and what is typed is echoed, made into lines, and
  Ctrl+C is a signal, until the program sets the terminal otherwise, as a `RawTerminal` does. The environment is this
  process's with the changes of `options`; the streams of `options` are not used, and a `TERM` is the caller's to
  set. On Unix the program leads a session of its own whose controlling terminal the new terminal is, every signal
  is as a new process has it, and it has no descriptor of this process's. `Err(IoError.NotFound)` when there is no
  such program; `Err(IoError.Unsupported)` on Android, iOS and CosmoOS, on a Windows before 10 1809, and in the
  interpreter. The value is `@noncopy`.
- `t.write(bytes)`: `Result<void, IoError>`. The bytes are typed: the program reads them as keys, through the
  terminal. Enter is `\r`, and Ctrl+C is the byte 3, which the terminal makes a signal to the programs in front. It
  waits while the terminal's input is full, so it is N0295 in async code, which calls it through `Async.blocking`.
  What is typed to a terminal that nothing has any more is lost, or an `Err`, as the system has it.
- The reads give what the program printed, as the terminal sends it: a line ends `\r\n`, and colours and the cursor
  are escape sequences. Each gives the count of bytes written to the start of the buffer, as many as there are and
  the buffer has room for, and **0 once the terminal has ended** and all it printed was read; a buffer without room
  gives 0 too. `t.read(mut buffer)` blocks the thread until there is something, and `t.readTimeout(mut buffer, ms)`
  for `ms` milliseconds at most, then giving `null`; both are N0295 in async code. `t.poll(mut buffer)` gives what is
  there, or `null` at once. `await t.readAsync(mut buffer)` parks the task (`Result<usize, AsyncError>`); a cancelled
  task's `readAsync` is `Err(AsyncError.Cancelled)` at once (§40.7), also while output waits, and takes nothing. A
  program that is not read is held back when the terminal is full, as by a full pipe: nothing it prints is dropped.
- **The program's end and the terminal's are two things.** `t.exited()` (`Result<ChildExit?, IoError>`, at once) and
  `t.wait()` (`Result<ChildExit, IoError>`, blocking) tell how the program ended, as `ChildProcess.poll` and `wait`
  do (§26.16). On Unix the terminal ends when every process that had it has closed it: a shell may end and leave a
  program behind that still prints, and the reads go on until that one is done. On Windows the terminal ends when the
  program has ended. `t.id()` is the system's id of the program's process.
- `t.resize(size)` gives the terminal a new size, and `t.size()` is the size it was last given. The programs in front
  are told: SIGWINCH on Unix, which a `RawTerminal` there gives as `TerminalInput.Resized`.
- `t.hangUp()` hangs up, as closing a terminal's window does. Unix: SIGHUP to the program's process group and to
  the group in front of the terminal, which a program may catch or ignore; the terminal stays, and what they still
  print can be read. Windows: the console is closed, which tells what is attached to it to end, and ends the
  terminal. `t.kill()` ends the program at once (SIGKILL, and the group in front with it; `TerminateProcess`, and
  the console is closed). Once the program's exit was seen neither signals its process, whose id may be another's
  by then.
- **Many terminals, one wait.** `t.notify(notices, tag)` has the `u64` `tag` sent to the `Channel<u64>` `notices`:
  once at once, then whenever the program has printed something after a read found nothing, and when the terminal
  has ended. A program gives each of its terminals the same channel and a tag of its own, waits with the channel's
  `recv`, `recvTimeout` or `recvAsync` (§38, §40), and on a tag calls that terminal's `poll` until it gives `null`
  or 0. Other things it waits for can send into the same channel. The runtime waits while the channel is full, and
  the terminal's output with it; a channel with room for two notices of each terminal never makes one wait. A
  second `notify` names another channel or tag from then on.
- **The drop** hangs up as `hangUp` does and closes the terminal; what was printed and not read is dropped. It does
  not wait for the program: one that still runs goes on without a terminal, and the runtime forgets it when it has
  ended, as a dropped `ChildProcess` (§26.16). A program that is to outlive its starter is started with
  `Process.spawn`.
- **The runtime** (`ceesafe_host_terminal_start` in `ceesafe_rt_io.c`; the terminal's other end in
  `ceesafe_rt_terminal.c`, linked into a program that has one). POSIX: `posix_openpt`, then `fork`; the child calls
  `setsid`, opens the terminal and takes it with `TIOCSCTTY`, and `execve`s; a pipe that closes on `execve` carries
  `errno` back when that fails, so a program that does not exist is an `Err` of `spawn` and not a child that ends
  with 127. Windows: `CreatePseudoConsole`, and a wait on the child that closes the console when it has ended, since
  a console's output ends only then. A thread for each terminal reads what is printed and sends it into a channel
  lib/std made, and waits for room.
- **The interpreter** starts no program: `spawn` is `Unsupported` under `run --interp`, as `Process.spawn` is.

```ceesafe
fn main() {
    var arguments = Vector<StringView>.create();
    arguments.push("-c")!;
    arguments.push("read name; echo hello, $name")!;
    let size = TerminalSize { columns: 80, rows: 24 };
    let Ok(started) = ChildTerminal.spawn("sh", arguments, ChildOptions.inherit(), size) else { return; };
    var terminal = started;
    terminal.write("world\r".bytes())!;
    var shown = [0u8; 256];
    loop {
        let n = terminal.read(mut shown[..]);
        if (n == 0) { break; }
        Console.writeBytes(shown[..n]);
    }
    if (terminal.wait() is Ok(ChildExit.Status(status))) { Console.writeLine(status); }
}
```

## 27. Raw pointers and `unsafe` (M8a)

The contract that unsafe code must keep, and what the compiler and the interpreter check, is in
`unsafe.md`. This section gives the typing rules.

```ceesafe
/// Safety: `p` points to `n` initialised `u32`s that nothing else writes while this runs.
unsafe fn sum(p: *u32, n: usize) -> u64 {
    var total: u64 = 0;
    for (i in 0..n) { total += p.add(i).read() as u64; }
    return total;
}

/// Safety: the pointer comes from a live array and stays inside it.
fn main() -> i32 {
    var a = [1u32, 2, 3, 4];
    let p = borrow mut a[0] as *mut u32;
    unsafe { p.add(3).write(10); }
    Console.writeLine(unsafe { sum(p, a.length) });   // 16
    return 0;
}
```

### 27.1 Types
- `*T` (read-only) and `*mut T` (writable) are **raw pointers** to `T`. `T` is any value type, or
  `void` for an untyped pointer (`*void`, C's `void *`). It may not be a reference, slice,
  `StringView` or other scoped type (§19.1, §25.3), or `never` (N0281). Since M8d it may be a type
  parameter: an instantiation with a scoped type argument is then N0274, as for a box of `T`.
- A raw pointer is one machine address: 8 bytes, aligned to 8, on a 64-bit target; 4 and 4 on a 32-bit one. It is **Copy**, needs no
  drop, holds no loans and is not scoped (U3). So it may appear anywhere a Copy value may: locals,
  parameters, results, fields, payloads and array elements. Constants of pointer type are not
  supported (N0216).
- `*mut T` coerces to `*T` wherever a `*T` is expected (like `SliceMut<T>` to `Slice<T>`).
- `==` and `!=` compare two pointers of the same type (after that coercion) by address. Ordering
  comparisons are not defined on pointers (N0207); compare `p as usize` instead.

### 27.2 Making pointers (safe)
Making and converting a pointer is safe; only using one is not (§27.3).
- `r as *T` for a reference `r: borrow T` or `borrow mut T`, and `r as *mut T` for `r: borrow mut T`.
  `borrow x as *T` parses as `(borrow x) as *T` (grammar §2.1). The borrow ends at once: the pointer
  holds no loan, so later uses of `x` are not checked against it. A `borrow mut` variable or field is
  **reborrowed** for the cast, as for every other use of one (§13.3), not moved: after
  `let p = r as *mut T;` the reference `r` is still usable (ADR 0114 §2.4).
- `s.ptr` for a slice `s`: `*T` for `Slice<T>`, `*mut T` for `SliceMut<T>`; for a `StringView`, `*u8`.
  It is the address of element 0 (of where it would be, for an empty slice).
- `p as *U` and `p as *mut U` for any raw pointer `p`, whatever its pointee and mutability.
- `p as usize` for any raw pointer, and `n as *T` / `n as *mut T` for `n: usize` (also `*void`).
  An integer literal converts too: `0 as *mut T` is the **null pointer** (there is no `null`
  pointer literal: `null` is the empty optional, §22.1).
- `p.isNull()`: `bool`.

### 27.3 Using pointers (unsafe)
These are allowed only in an unsafe context (§27.4; N0280 otherwise). `p` is a raw pointer
expression, evaluated once.
- `p.read()`: the `T` at `p`, moved out (copied, for a Copy `T`). Afterwards the memory holds no `T`: the
  unsafe code must not read it as one, drop it or let anything else use it as one until it writes a new value
  there (`unsafe.md` U2). A type holding C state (§33) is N0282, since C state never moves. Since ADR 0027; before
  it, `T` had to be Copy.
- `p.write(v)`: moves `v` to `p` (copies, for a Copy `T`) without reading or destroying what was there. `p` must be
  a `*mut T` (N0282). It returns `void`. For a type with `@placed` methods (§33.3) the store is a placement: they
  run at `p` afterwards, as for `Box.create`, and `v` may be the struct literal without its C state that
  `Box.create` takes (§33.2).
- `p.readVolatile()` and `p.writeVolatile(v)` (§29.1) still need a Copy `T`.
- `p.readUnaligned()` and `p.writeUnaligned(v)` (ADR 0093) are `read` and `write` through a pointer that need not be
  aligned for `T`: a `u32` at any byte offset, a field of a packed C struct. `T` is Copy (N0282): a value moved out
  of an unaligned place could not be borrowed there to put one back. The value is in the machine's byte order, as
  with `read`; a format with a fixed order uses `readLE`/`readBE` on a byte slice (§16), or `byteSwap`. The C is a
  byte copy, which compilers lower to one load or store.
- `p.add(n)` and `p.sub(n)` (`n: usize`) and `p.offset(n)` (`n: isize`): the pointer `n` elements
  (`n × size(T)` bytes) after (`sub`: before) `p`, with the type of `p`. The arithmetic wraps modulo
  2^64; it never panics.
- `Ptr.toBorrow(p)`: a `borrow T` to the `T` at `p`; `Ptr.toBorrowMut(p)`: a `borrow mut T`, for
  `p: *mut T` (N0282 for `*T`). The reference holds **no loans** (U3): the borrow checker cannot
  protect it, so the unsafe code that makes it must bound its use, typically by returning it from a
  function whose signature ties it to a parameter (§13.5).
- `Slice.fromRaw(p, n)`: a `Slice<T>` of the `n` elements from `p`; `SliceMut.fromRaw(p, n)`: a
  `SliceMut<T>`, for `p: *mut T`. Like `Ptr.toBorrow`, the slice holds no loans.
- `Box.fromRaw(p)` (§34.2); `Vector.fromRaw`, `Vector.intoForeign`, `Vector.fromForeign` and `v.setLength(n)`
  (§23.3, ADR 0090).
- Calling an `unsafe fn` (§27.4).
- None of these is defined for `*void`: cast it to a typed pointer first (N0282).

### 27.4 Unsafe contexts
- `unsafe { statements }` is a statement; `unsafe { e }` is an expression whose value is `e`'s
  (grammar §2). In statement position, `unsafe {` always starts the statement form.
- `unsafe fn` (a modifier after the visibility): calling the function is an unsafe operation, and its
  body is an unsafe context. `main` may not be `unsafe` (N0219). Methods may be `unsafe`; since C5,
  interface methods may be too (§30.1), and an `impl` must match (N0267).
- Everything lexically inside an unsafe block, an unsafe expression or the body of an `unsafe fn`
  is in an unsafe context, including deferred statements. A nested `unsafe` is allowed.
- **The Safety rule** (U2): an `unsafe fn`, an interface's method without a body included, and every
  function whose body contains an `unsafe` block or expression, must carry a doc comment (grammar §1.2) with a line that starts with
  `Safety:`. It states the contract: what callers must guarantee (for an `unsafe fn`) or why the
  unsafe operations inside are sound (for a safe function). Without one, N0283.
- Safe code is checked exactly as before. An unsafe context only *permits* the operations of §27.3;
  it never relaxes the type, move, borrow or region rules for anything else.

### 27.5 Lowering
- **NIR**: `p.read()` and `p.write(v)` are a copy from, and an assignment to, the place `(*t)` of a
  temporary `t` holding `p`: the same `Deref` projection as references, through a pointer.
  `Ptr.toBorrow`, `Ptr.toBorrowMut` and the pointer casts are `Cast`s; the arithmetic, `isNull`,
  `.ptr` and `fromRaw` are built-ins. The move and borrow checkers ignore places through raw
  pointers (no loans, no moves, no mutability check beyond §27.3).
- **C** (c-backend §2): see `unsafe.md` §4. Pointer arithmetic is done on `uintptr_t`, so generated
  C never computes an out-of-object pointer.
- **Placement** (M5, `memory-model.md` §5.1 rule 1c): a function that makes a raw pointer from a
  reference or calls `Ptr.toBorrow`/`toBorrowMut` or `fromRaw` keeps all its boxes on the heap
  ("address exposed").

Diagnostics: N0280 (an unsafe operation outside an unsafe context), N0281 (an invalid pointee
type), N0282 (a pointer operation the pointer or its pointee does not allow), N0283 (no `Safety:`
doc comment). Invalid pointer casts are N0208.

## 28. C interoperability (M8b)

```ceesafe
extern "C" {
    fn strlen(s: *CChar) -> usize;
    fn puts(s: *CChar) -> i32;
}

@repr(C)
struct Point { x: i32; y: i32; }

/// The Manhattan length of a point, callable from C as `geo_length(struct Point)`.
@export("geo_length")
fn length(p: Point) -> i32 => abs32(p.x) + abs32(p.y);

fn abs32(v: i32) -> i32 { if (v < 0) { return -v; } return v; }

/// Safety: the literal ends in a zero byte, as `puts` and `strlen` need.
fn main() -> i32 {
    let text = "hello from C\0";
    let p = text.ptr as *CChar;
    unsafe { puts(p); }
    return truncate<i32>(unsafe { strlen(p) });
}
```

### 28.1 Attributes
An item may be preceded by attributes `@name` or `@name(arguments)` (grammar §2). The known ones:

| Attribute | On | Meaning |
|---|---|---|
| `@export`, `@export("symbol")` | a top-level, non-generic function; a constant (C9); a static (ADR 0080) | callable from C under `symbol` (default: the function's name); for a constant or a static, C data under that name, §28.4, §39.6 |
| `@cname("name")` | a field of an imported C struct (C9); an `extern "C"` function or static (ADR 0080) | its C member name, when that is not a CeeSafe identifier, §31.1; the C symbol of a function or static, §28.2, §39.6 |
| `@cvalue("expression")` | a constant of an `extern "C"` block (ADR 0080) | the C constant expression whose value C asserts, §28.2 |
| `@header("path", …)` | an `extern "C"` block | the C headers that define the block's types, constants and `static inline` functions, §28.2, §31.1 |
| `@ctype("cname")` | a struct, union or enum of an `extern "C"` block | its C spelling, for a typedef, instead of `struct name`, `union name` or `enum name`, §31.1, §31.3 |
| `@constant` | a function or method; a function of an `extern "C"` block | callable in a static initialiser; in a block, a C macro that expands to a constant initialiser, §39.4 |
| `@repr(C)` | a non-generic struct | a C-compatible struct, §28.5 |
| `@repr(u8)` … `@repr(i64)` | a non-generic enum without payloads | passed to and from C as that integer type, §28.5 |
| `@effects(…)` | a function, method or `extern` function | the effects it may have (§32.2) |
| `@effectsOf(p, …)` | a function or method | its effects at a call include those of the closure or function passed for each named parameter (§32.5) |
| `@neverPanics` | a function, method, `drop` block, `extern` function, interface method or function type | nothing it does may panic; on an `extern` function a trusted declaration, and `@neverPanics(trusted)` a trusted claim about a body (§32.6, ADR 0439); on an interface method it holds every impl (§37.3), on a function type every value (§36.3) |
| `@from` | a variant of an enum, with exactly one payload | `?` converts an error of the payload's type into this variant (ADR 0075; §17.4) |
| `@into` | a method `fn m(this) -> F` of a struct or of an enum's `impl` block, one per type | `?` converts an error of the method's type into `F` by calling it (ADR 0128; §17.4) |
| `@context(atomic)`, `@context(irq)` | a function or method; `atomic` also a struct | a context that forbids effects (§32.3) |
| `@placed` | a method `fn m(borrow mut this)` | the type's placement initialiser (§33.3) |
| `@callback` | a top-level function | a C address without a symbol, for C callbacks (§34.1) |
| `@align(n)` | a non-generic struct | at least `n`-byte alignment (M8d, §29.4) |
| `@noncopy` | a struct | a move type even if every field is Copy (OD-7; M8d) |
| `@linear` | a struct | a move type whose values are never dropped: a function ends each (§14.8, ADR 0443; **N0378** where it cannot be) |
| `@threadSafe` | a struct of the libraries, or of a package whose `ceesafe.toml` says `trusted = true` (ADR 0025) | the type is `Send` and `Share` by declaration (§38.3); N0290 in any other package |
| `@interiorMutable` | lib/core's `RawCell` | its contents change through a shared loan (§41.1; ADR 0084 §2.1); N0290 anywhere else |
| `@cfg("NAME")`, `@cfg("!NAME")`, `@cfg("A", "B")` | an `@export` function; an `extern "C"` function, static, constant, imported type or block, or a field of an imported struct or union (ADR 0080, ADR 0179, ADR 0461) | its C symbol only in builds where the C macro `NAME` is non-zero (ADR 0043); a C item or member that only those builds have, used only inside `if (cfg("NAME"))` (N0350), §28.4. Several names hold where each does |
| `@test` | a top-level function with no parameters, not generic, not exported, returning `void` or `Result<void, E>` | a test that `ceesafec test` runs (ADR 0049; tooling.md §10); `build` leaves it out, and only the generated harness may call it (**N0348** otherwise) |
| `@builder(m)` | a struct | a builder target: a builder body's statement draws its value `v` into a target of this type with `v.m(mut target)` (§36.6, ADR 0357) |
| `@builder` | a function or method; a parameter's function type, before `fn` | a builder body: its statements' values are drawn into its target, its one `borrow mut` parameter of a builder target's type; on a parameter's type, a closure literal given for it is one (§36.6, ADR 0357). Elsewhere N0371 |
| `@derive(Equal, HashKey, OrderKey)` | a struct or enum | one or more of these, each once: `==` and `!=`, a `HashKey` impl, an `OrderKey` impl (ADR 0087 §2.3, §28.7) |
| `@tracksCaller` | a function, method, interface method or impl method; not an `@export`, `@callback`, `@test` or `@constant` function, `main`, a drop block or an `extern` function | a hidden parameter, the location of the call that invoked it, which `Location.caller()` reads; an interface method's is needed on every impl, and an impl's on its interface method (§43.5, ADR 0389) |

An unknown attribute, a known one in the wrong place or with the wrong arguments, or the same
attribute twice is N0290.

### 28.2 `extern "C"` blocks
- `extern "C" { … }` at the top level declares functions defined in C: `fn name(parameters) ->
  Result;`, each optionally preceded by attributes and a visibility, with no body, receiver, type
  parameters or region parameters (N0290). `"C"` is the only ABI (N0290).
- Calling an extern function is an unsafe operation (U1, N0280): CeeSafe cannot check what C does.
- Its C name is its CeeSafe name. It must be a valid C identifier that is not a C keyword (or `bool`,
  `true`, `false`, `NULL`, `main`), and not owned by the runtime and generated code (starting with `ceesafe_`,
  `cee_`, `CEE_`, or `cee` and an uppercase letter; c-backend §2.1): N0292. A name C reserves (starting with `__`,
  or `_` and an uppercase letter) is allowed for an extern function or an imported static (§39.6), by its name or
  its `@cname`: an import defines no symbol, it names one the platform defines, such as a linker script's section
  bounds (`__start_data`) or a C implementation's helpers (ADR 0328). So is the name of an imported C type (§31),
  its tag or its `@ctype`: the header defines it (`struct _STARTUPINFOW`; ADR 0461 §2.2). Every name a program
  *defines* stays unreserved: an `@export`'s symbol, a static's, a `@repr(C)` struct's or `@repr` enum's name, a
  member, a `@cfg` macro (N0292).
  Two declarations, or a declaration and an `@export`, with one C name are N0201, even in different packages: a C
  name has one declaration, which other packages call through its package (`sys.strlen`) when it is `public` (ADR
  0081 §2.1). Of the declarations of one C name, one owns it and N0201 is reported at each of the others, after the
  other checks of foreign interfaces. A library's declaration (`lib/core`, `std`, `kernel`) owns it before any
  package's. Otherwise a declaration may own the name when no other declaration of it is in a package its package
  depends on, directly or not, so a dependency's owns it before its dependant's; of those that may, the owner is the
  one whose package's name comes first (bytewise; names are unique in a build), and within one package the first in the
  package's file order (tooling.md §4), then in the file: the choice does not depend on the order of `[dependencies]`
  (ADR 0081 §7). A note gives the owner's package and position. When the owner's package is a *direct* dependency of
  this declaration's (one its `[dependencies]` names, which `sys.strlen` needs) and both are extern declarations, the
  message says to call `sys.strlen` and remove this declaration, or, when sys's is not `public`, to make it `public`
  there; and if the two are identical in CeeSafe (the same parameter and result types, none of them in error,
  variadic-ness and attributes, `@cname` and `@effects` among them; an identical C signature is not enough), a fix
  removes this declaration: its lines, with its doc comment and a trailing `//` comment, and its `extern "C"` block
  when it was the block's only declaration. The fix does not change its call sites (ADR 0081 §2.2).
- Parameter and result types must be **FFI-safe** (§28.3), or N0291.
- **`@cname("symbol")`** on an extern function (ADR 0080 §3.5) gives its C symbol when its CeeSafe name must differ,
  as when a struct has the name (`struct cosmofs_stats` and `cosmofs_stats()`). The symbol follows the rules above.
- **Effect aliases** (ADR 0181). One package may declare a C function a second time, under its own CeeSafe name with
  `@cname`, when the two differ only in their effect lists (§32.2): the same parameter and result types, both
  variadic or neither, both `unsafe` or neither. `ioctl` for its blocking requests and, as
  `@cname("ioctl") @effects() fn ioctlPrompt(…)`, for the ones that return at once. Each call has its declaration's
  effects; the C is one symbol. Any other second declaration of the name is N0201, as above.
- **One C name, a declaration for each system** (ADR 0461 §2.3). C functions of one package may have one C name when
  their `@cfg` conditions **exclude each other**, so that no build has two of them: each has its own CeeSafe name and
  a `@cname`, its own parameter and result types, and is called inside the `cfg` blocks of its condition (§28.4).
  `poll`'s count is `unsigned long` on Linux and `unsigned int` on macOS:
  `@cfg("target.linux") @cname("poll") fn pollLinux(entries: *mut pollfd, count: usize, timeout: i32) -> i32;` beside
  `@cfg("target.macos") @cname("poll") fn pollMac(entries: *mut pollfd, count: u32, timeout: i32) -> i32;`. Each
  prototype is written inside its `#if`. Two conditions exclude each other when their names show it: `"NAME"` and
  `"!NAME"`; two different systems of `target.linux`, `target.android`, `target.macos`, `target.ios`,
  `target.windows` and `target.freebsd`; `target.windows` and `target.unix`; a name and the negation of one it
  implies (`target.linux` and `"!target.unix"`); two different processors (`arch.x86_64` and `arch.arm64`); and two
  conditions of several names when a name of one excludes a name of the other. `target.glibc` counts as
  `target.linux`. Any other pair is N0201, and the message says that the conditions do not exclude each other
  (`"HAVE_EPOLL"` and `"HAVE_KQUEUE"`: nothing shows that no build defines both). Every pair of the name's
  declarations is compared.
- **C constants** (ADR 0080 §3.1; grammar.md §2's `ExternConst`). In a block with a `@header`:
  - `const NAME: T = v;` is an ordinary constant (§10) with that value, which the generated C asserts equal to C's
    `NAME` (an object-like macro or an enumerator): `_Static_assert((NAME) == v, "…")`, naming the declaration's file
    and line. `T` is an integer type (an imported enum among them) or `bool` (N0291). `@cvalue("expression")` names a C
    constant expression in `NAME`'s place: `@cvalue("sizeof(struct stat)") const STAT_SIZE: usize = 144;`, or an
    `offsetof`. The string holds no quote, backslash or line break (N0290); it appears only in the assertion. `NAME`,
    without `@cvalue`, is a valid, unreserved C identifier (N0292).
  - `const NAME: T;` imports C's value: a read-only static (§39) whose C initialiser is `NAME` (or the `@cvalue`
    expression), so it is read at run time and is not a constant expression. `T` is an integer, `bool` or `*CChar` (a
    string macro; N0291). The interpreter cannot run a program that has one (a fault at start).
  - **A constant only some builds have** (ADR 0461 §2.1). `@cfg("NAME")` on either form, or the `@cfg` of its block,
    is for a name that only some systems' headers define (`O_PATH`, `SYS_ppoll`): the first form's assertion and the
    second's static are written inside `#if` (§28.4), and the constant is **configured code**, read only inside a
    `cfg` block of its condition (N0350). So it is in no other constant's value, array length or static's
    initialiser: those are evaluated for every build. Without `@cfg`, C names the constant in
    every build, and a system whose headers lack it does not compile.
- A function that a `@header` defines `static inline` may be declared and called (ADR 0030): the generated prototype
  has no storage class, so it takes the definition's internal linkage (C11 §6.2.2p4–5). CosmoOS's `list.h` helpers are
  called so (lib/kernel's `List`).
- **Variadic functions** (ADR 0041 §3.3). `fn klog(level: u32, format: *CChar, ...);` declares a C variadic
  function: `...` ends its parameters, which must not be empty (N0290), and it is allowed in an `extern "C"` block
  only (N0100). A call passes the parameters as for any C function and then any number of further arguments, each of
  a type that C's default argument promotions (C11 §6.5.2.2p6–7) leave unchanged: `i32`, `u32`, `i64`, `u64`,
  `isize`, `usize`, `f64` or a raw pointer, `*CChar` among them, passed as its C type (§28.3). A narrower integer,
  `bool`, `f32` or anything else is N0347, whose message says how to widen it with `as`. Fewer arguments than
  parameters is N0209.
  - Like every C call, it is unsafe (N0280), and here the `/// Safety:` comment carries more: whether the further
    arguments agree with what the callee reads (a format string's conversions, a count) is not something CeeSafe
    checks, and C checks only a literal format, while the generated C passes a pointer.
  - It is called directly, with no wrapper function, so it has no C function pointer type and cannot be one (N0291),
    and it cannot return a `@repr` enum, which a wrapper would check (N0291). A unit that calls one disables C's
    warnings about a format that is not a literal (`-Wformat-security`, `-Wformat-nonliteral`), for the reason above.
  - **Formatting without a variadic call** (ADR 0041 §3.3). lib/core's `TextWriter<region r>`
    (`lib/core/format.cee`, every profile) writes into a caller's `SliceMut<u8>` as `snprintf` does, with no
    allocation: `create(buffer)`, then `text(s)`, `bytes(b)`, `byte(b)`, `decimal(u64)`, `signed(i64)` and
    `hex(u64, width)`; what does not fit is cut, the text stays zero-terminated in a buffer of at least one byte, and
    `written()`, `length()`, `wanted()` (every byte asked for, as `snprintf`'s result), `truncated()` and `cText()`
    (a `*CChar` to it) read it. lib/kernel's `KernelLog` (`lib/kernel/log.cee`, `--kernel cosmoos`) sends one:
    `send(level, line)` is `klog(level, "%s", text)`, `write(level, message)` a fixed message, and `panic(line)` is
    CosmoOS's `panic("%s", text)`; `LogLevel` is log.h's levels, `LOG_LINE_MAX` its 256. These are the only variadic
    calls, with a fixed format, so a port's messages are safe code.

### 28.3 FFI-safe types and their C types
| CeeSafe | C, in prototypes and in `ceesafe_exports.h` |
|---|---|
| `i8`…`i64`, `u8`…`u64` | `int8_t`…`int64_t`, `uint8_t`…`uint64_t` |
| `usize`, `isize` | `size_t`, `ptrdiff_t` |
| `CLong`, `CULong` (ADR 0080) | `long`, `unsigned long` |
| `CChar` (ADR 0080) | `char` |
| `CU8x16` (ADR 0308) | `ceesafe_u8x16`: `uint8_t __attribute__((vector_size(16)))` |
| `bool` | `bool` |
| `f32`, `f64` (§35.1) | `float`, `double` |
| `*T`, `*mut T` | `T const *`, `T *`, where `T` is an integer, `bool`, a float, `CU8x16`, a `@repr(C)` struct, or (recursively) such a pointer |
| `*void`, `*mut void` | `const void *`, `void *` |
| `*CChar`, `*mut CChar` | `const char *`, `char *` |
| a `@repr(C)` struct `S` | `struct S` |
| a `@repr(uN)` / `@repr(iN)` enum | that integer type |
| `void` (results only) | `void` |

Nothing else crosses: references, slices, string views, boxes, arrays, optionals, results and other
structs and enums are N0291. (Arrays and imported C types may be fields of a `@repr(C)` struct, §28.5.) (A slice crosses as its `.ptr` and `.length`; a pointer to any other
CeeSafe value crosses as `*void`.) A `@repr` enum crosses by value only, not behind a pointer or as a
field of a `@repr(C)` struct: inside CeeSafe it is not a plain integer.

`CChar` is C's `char`, whose signedness differs between targets. Since ADR 0080 §3.5 it is also a value: a parameter,
result, local or field of C's `char`, 8 bits with no arithmetic. `b as CChar` (from `u8`) and `c as u8` convert it
(C's conversion, modulo 256 on every target), `==` and `!=` compare it, and nothing else applies (N0207, N0208); `p as
*u8` and `q as *CChar` convert pointers. It exists so that declarations of C library functions match the C library's own
prototypes exactly.

`CU8x16` (ADR 0308) is C's 128-bit vector of 16 bytes, as C APIs hand SIMD registers across (Hypervisor.framework's
`hv_simd_fp_uchar16_t`, NEON's `uint8x16_t`). It is a value of 16 bytes aligned to 16, copyable, `Send` and `Share`:
a parameter, a result, a pointer's target (`*CU8x16`, `*mut CU8x16`), a field of a `@repr(C)` struct (at a 16-byte
aligned offset, which the layout computes and asserts as for any field, §28.5) and a member of an imported struct
(§31.1). Its C type is `typedef uint8_t ceesafe_u8x16 __attribute__((vector_size(16)));`, defined by the generated C
and by `ceesafe_exports.h` where they use it: with GCC and clang this is the same type and calling convention as
clang's `ext_vector_type(16) uint8_t`, NEON's `uint8x16_t` and x86-64's 16-byte vectors, so a C prototype spelled
with any of them takes it (AArch64 passes it in a SIMD register). MSVC has no `vector_size`: a program that uses
`CU8x16` stops there at `#error "CU8x16 needs GCC or clang (ADR 0308)"`. Its operations are these and no others:
- `CU8x16.of(bytes: [u8; 16]) -> CU8x16` and `CU8x16.zero() -> CU8x16`;
- `v.bytes() -> [u8; 16]`, element 0 first: element `i` is lane `i`, the byte at the `i`-th lowest address;
- `==` and `!=`, over all 16 bytes.
There is no arithmetic, comparison or lane access (N0207), no `as` to or from it (N0208), and a `[u8; 16]` is not a
`CU8x16` (N0205): `CU8x16.of` makes one. The interpreter holds it as its 16 bytes.

`CLong` and `CULong` (ADR 0080 §3.5) are C's `long` and `unsigned long`: integer types of their own, of the target's
width, spelled `long` and `unsigned long` in C. The width is 32 bits in a hosted build for Windows (LLP64) and 64 bits
on every other 64-bit target (LP64), freestanding ones included, but for UEFI (below). A hosted build is for the system
`--target` names, or without it the one ceesafec runs on (ADR 0438). The width is part
of the layouts ceesafec computes and asserts, so `[CULong; 3]` is 12 bytes on Windows and 24 elsewhere. A generated C
file that uses one asserts `sizeof(long)`, so C generated for one target and compiled for another whose `long` is
another width fails to compile.

**The width is the target system's, not the C compiler's.** `check` runs no C compiler, and `--target` chooses none
(`--cc` and `--cflag` do), so the width is the rule above, whichever machine ceesafec runs on. Consequences:
- **A program's validity can depend on its target.** `n as CLong`, with `n` an `i64`, is accepted for macOS and Linux
  and is N0208 for Windows, where `as` would lose information; a `@repr(C)` struct with a `CLong` field has another
  size and layout there. Code meant for both converts with `truncate<CLong>` or `checkedTruncate<CLong>` (or from
  `i32`), and `check --target windows` checks it for Windows on any machine.
- **C generated for one kind of system and compiled for the other fails to compile**, at the `_Static_assert(sizeof(long)
  == …)` every C file that uses `CLong` or `CULong` carries ("C's long is not the width of CeeSafe's CLong on this
  target"): never a program that runs with the wrong width. To make C for Windows on another system, give `--target
  windows`, and to make C for another system on Windows, that system's name.
- **A freestanding build is LP64 on every host, unless it is for UEFI** (ADR 0327): with `--target uefi`, which only
  `--profile freestanding` takes, it is LLP64 (`CLong` and `CULong` are 32 bits; pointers, `isize` and `usize` 64),
  as a UEFI application's C is (`x86_64-unknown-windows`, `aarch64-unknown-windows`). C generated for one model and
  compiled for the other stops at the same assertion.

### 28.4 Exports
- `@export` makes a top-level, non-generic, non-method function callable from C, with the C types of
  §28.3 (N0291 otherwise). `main` cannot be exported (N0290). The symbol must be a valid, unreserved
  C name (N0292) and unique (N0201).
- The function stays an ordinary CeeSafe function too. Its body is checked like any other; an
  exported function is not unsafe to call from CeeSafe.
- **Configured exports** (ADR 0043). `@cfg("NAME")` on an `@export` function puts its C definition, its prototype and
  its line in `ceesafe_exports.h` inside `#if NAME` … `#endif`: the symbol exists in the builds where the C macro `NAME`
  is non-zero, as C's `#if NAME` around a definition would have it, and a header may define a stub of that name in the
  others. The CeeSafe function is compiled and checked in every build, and CeeSafe code may call it in any. `NAME` is
  the macro's name as a string, a valid C identifier (N0292), or `"!NAME"` for the builds where it is zero (ADR 0080);
  `@cfg` without it is N0290.
- **Configured code** (ADR 0080 §3.3). What only some builds' C has is used only where it exists:
  - `@cfg("NAME")` (or `"!NAME"`) on an `extern "C"` function, for one a header declares only in some builds: its
    prototype and wrapper are emitted inside `#if NAME`. On a field of an imported struct or union, for a member only
    some builds' struct has: its `_Generic` and `sizeof` checks (§31.3) are inside `#if NAME`. On a C constant
    (§28.2) and on an imported C type (§31.1), for a name only some builds' headers define (ADR 0461).
  - `if (cfg("NAME")) { … } else { … }`, whose condition is the call `cfg` of string literals (each `"NAME"` or
    `"!NAME"`, a C identifier or a target or processor condition below: N0292) while nothing the program declares is named `cfg`,
    is C's `#if NAME` … `#else` … `#endif`: the blocks are compiled in the builds where the condition holds, or does not. `else if (cfg(…))` chains
    and `cfg` blocks nest. It is a statement: `cfg` as a value (`let x = if (cfg("X")) 1 else 2;`) is an unknown
    function (N0200). Both blocks are checked in every build, as one program. A closure written in a `cfg` block
    is that block's code: its body is compiled in the builds where the conditions around its literal hold, so it
    names what only those builds have as the block does, and only they make the closure.
  - A configured C function, field, static, constant or type may be used only inside a `cfg` block of its own
    condition (N0350), so every build's C compiles. A configured export is not configured CeeSafe code: its CeeSafe
    function exists in every build.
  - **Several names** (ADR 0461 §2.5). `cfg("A", "B")` and `@cfg("A", "B")` hold where every name holds: C's
    `#if A && B`, each name with its own `!`. In the block of `if (cfg("A", "B"))` each name holds, as in two nested
    blocks; in its `else` nothing is known of any one of them. An item under `@cfg("A", "B")` is used where both hold:
    inside `if (cfg("A", "B"))`, or inside nested blocks that give each name. Every argument is a string (N0290 for
    an attribute's).
  - A macro the build does not define is 0, as in C's `#if`. The emitted test is written `#if defined(NAME) && NAME`
    (`#if !(defined(NAME) && NAME)` for `"!NAME"`), here and for a configured export, which is `#if NAME` without
    `-Wundef`'s warning (c-backend.md §1) in a build that leaves the macro undefined.
  - The interpreter takes every macro as 0: `cfg("NAME")` is false, `cfg("!NAME")` true. A target condition is the
    interpreter's own host's (ADR 0179).
  - **Target conditions** (ADR 0179). `"target.linux"`, `"target.android"`, `"target.macos"`, `"target.ios"`,
    `"target.windows"`, `"target.freebsd"` and `"target.unix"` (any of Linux, Android, macOS, iOS and FreeBSD), each
    also with `!`, name the system the C is compiled for, as each C compiler says it: `linux` is `__linux__` without
    `__ANDROID__`; `macos` and `ios` are `__APPLE__` told apart by `TARGET_OS_IPHONE` (`<TargetConditionals.h>`, which
    `rt.h` includes on Apple systems); `windows` is `_WIN32`; `freebsd` is `__FreeBSD__`; `unix` is `__unix__` or
    `__APPLE__`. They are allowed wherever a `cfg` name is (`@cfg` on a C function, field, static or block, and
    `if (cfg(…))`). Another `target.` name is N0292 with the list. A compiler's own macro (`__linux__`, `_WIN32`,
    `__APPLE__`…) is N0292 with the target condition that replaces it, since those differ by compiler and mix Android
    with Linux and iOS with macOS. A block of `"target.linux"` (or any Unix target) may use what is configured for
    `"target.unix"`. A block of a name may also use what is configured for the negation of a name that no build has
    together with it (the pairs that exclude each other, above): a Mac is no Windows, so a block of `"target.macos"`,
    of `"target.linux"` or of `"target.unix"` may use what is configured for `"!target.windows"`, a block of
    `"target.windows"` what is configured for `"!target.unix"`, and a block of `"arch.x86_64"` what is configured for
    `"!arch.arm64"`. Not the other way: a block of `"!target.macos"` may be compiled for Windows, and a block of
    `"target.linux"` may have the GNU C library, so what is configured for `"!target.windows"` in the first and for
    `"!target.glibc"` in the second is N0350.
  - **The C library** (ADR 0461 §2.5). `"target.glibc"` is Linux with the GNU C library: `target.linux`'s test and
    `defined(__GLIBC__) && !defined(__UCLIBC__)`, which the library's headers answer (`rt.h` includes them). A block
    of it may use what is configured for `"target.linux"` and `"target.unix"`. There is no condition for musl, which
    defines no macro for itself: `@cfg("target.linux", "!target.glibc")` is Linux with another library. `__GLIBC__`
    itself is N0292, with the condition. (`ioctl`'s request is `unsigned long` in the GNU library and `int` in
    musl: two declarations of the one name, §28.2.)
  - **Processor conditions** (ADR 0461 §2.4). `"arch.x86_64"`, `"arch.arm64"`, `"arch.x86"` and `"arch.armv7"`, each
    also with `!`, name the processor the C is compiled for, by the names `--arch` takes: `__x86_64__` or `_M_X64`;
    `__aarch64__` or `_M_ARM64`; `__i386__` or `_M_IX86`; `__arm__` or `_M_ARM`. They are allowed wherever a `cfg`
    name is. Another `arch.` name is N0292 with the list, and a compiler's own macro for a processor (`__x86_64__`,
    `_M_ARM64`) is N0292 with the condition that replaces it. The interpreter answers for the machine it runs on,
    which is x86-64 or arm64.
  - **Configured C blocks** (ADR 0179). `@cfg("NAME")` on an `extern "C"` block configures everything in it: its
    functions and statics, its constants and imported types (ADR 0461 §2.1, §2.2), and its `@header` includes, which
    are emitted inside `#if` (in the generated C and in `ceesafe_exports.h`): a header that only some systems have
    (`<IOKit/IOKitLib.h>`, `<sys/epoll.h>`). An item's own `@cfg` there is N0290: one condition per item, the
    block's, which may have several names.
  - **Configured statics** (ADR 0179). `@cfg("NAME")` on a C static (§39.4), or its block's, makes it configured
    code as a configured function is (N0350 outside a `cfg` block of its condition). It is read-only: a configured
    `static mut` is N0290. Its address is taken where it is used, inside the `#if`.
  - A switch read at run time through a C constant macro (§39.4, `static DEBUG: bool = CONFIG_DEBUG_ON();`) remains
    for code every build can compile.
- **`callerAddress()`** (ADR 0030), valid only in an `@export` function's own body (N0340; not in a closure inside it),
  is a `usize`: the address the exported symbol's call returns to, as C's `__builtin_return_address(0)` in the
  export's wrapper (MSVC: `_ReturnAddress()`), passed to the body as a hidden argument so that inlining cannot change
  it. When CeeSafe calls the function, or the interpreter runs it, it is 0. CosmoOS's lockdep names call sites with it.
- A C caller must call it with the declared types. A C value for a `@repr` enum parameter that is
  not one of its variants panics (`invalid enum value from C`) before the body runs.
- **Exported constants** (C9, ADR 0014). `@export` or `@export("symbol")` on a constant (§10) of integer or
  `bool` type, or of a constant array type `[E; N]`, defines read-only C data with that symbol (default: the
  constant's name): `const CT symbol = v;` or `const CE symbol[N] = { … };`, declared in `ceesafe_exports.h` as
  `extern const CT symbol;` / `extern const CE symbol[N];`. The symbol follows the rules for functions (N0292,
  N0201). In CeeSafe the constant is used as any other constant.

### 28.5 C-compatible structs and enums
- `@repr(C)` on a struct fixes its layout to C's rules (fields in declaration order, each aligned,
  the size rounded up to the alignment; CeeSafe's layout already is this, and M9 may reorder only
  structs without it). Its fields must be integers, `bool`, raw pointers as in §28.3, `@repr(C)`
  structs, imported C types by value (§31; ADR 0029), `CU8x16` (ADR 0308, at a 16-byte aligned offset), arrays
  `[E; N]` of any of these (ADR 0029), or `AtomicU32`,
  `AtomicU64` and `AtomicUSize` (ADR 0041; not `AtomicBool`, a `u32` where C's `bool` is a byte), and their
  names valid, unreserved C identifiers (N0291, N0292). In C it is `struct S`
  with members named as in CeeSafe, of the types CeeSafe uses inside its own C (`usize` is `uint64_t`,
  pointers have no `const`), so that the generated code and C code that includes `ceesafe_exports.h`
  declare the same struct type. It is otherwise an ordinary struct.
- **C names.** A `@repr(C)` struct's C tag, and a `@repr` enum's C type name (`typedef uint8_t Shade;` and its
  constants `Shade_Light`, …, in `ceesafe_exports.h`), are the name it is declared with, in every package: a
  dependency `geo`'s `Point`, which CeeSafe calls `geo.Point`, is `struct Point` in C, in prototypes and in the
  exports header, as in `geo`'s own build, so C code that includes the header names it as declared. (Its internal
  name in the generated C, `ceeT_3geo_Point`, has the package's, c-backend.md §2.1.) A C name has one declaration, as
  for extern functions (§28.2; ADR 0081 §2.1): two `@repr(C)` structs with one name are N0201, even in different
  packages, and so are two `@repr` enums, or a `@repr` enum and a C function, export or exported constant, with one
  name (a struct tag is in C's other name space, so a struct and a function may share a name). The owner is chosen as
  in §28.2 (a dependency's before its dependant's, then by package name), and N0201 is reported at each other
  declaration, with a note at the owner's. An ordinary struct or enum has no such rule: its C name has its package's,
  so two packages may each declare one with the same name. Up to 0.27.0 a dependency's `@repr` type was spelled with
  its CeeSafe name in C (`struct geo.Point`), and every build that used one failed in the C compiler.
- An atomic field (ADR 0041 §3.1) is its integer member in C: `uint32_t`, `uint64_t`, and `uint64_t` for
  `AtomicUSize`, as for `usize`. CeeSafe reaches it only through the atomic type's methods, which are the
  `__atomic_*` operations on the member's address, so C code that includes `ceesafe_exports.h` shares it by applying
  `__atomic_*` to the member (a non-atomic C access while CeeSafe may access it is a data race in C).
- An array field is the C array member `CE f[N]` (nested arrays `CE f[N][M]`); in CeeSafe it is an ordinary array.
- **C state** (ADR 0029). A `@repr(C)` struct with a field of an imported C type, directly or in an array or a
  `@repr(C)` field, is C-laid-out (§33.1), and every rule of §33 applies: it is never moved, copied or assigned in
  CeeSafe, and crosses to C only behind a pointer (N0294); CeeSafe makes one only in place (`Box.create` and its
  `@placed` initialiser, or a static). C makes one wherever C makes a struct: embedded in another struct, in a
  static, on the stack. CeeSafe code that receives a pointer to one relies on C having initialised it, which the
  exported function's `/// Safety:` comment states (§27.4). It may not have a `drop` (N0291): C makes and discards
  it without calling CeeSafe, so the drop would never run.
- `@repr(uN)` / `@repr(iN)` on an enum without payloads gives each variant its index (0, 1, …) as
  that integer type, which must hold every index (N0290). Across the boundary the enum is that
  integer; a value from C that is not a variant's index panics (`invalid enum value from C`).

### 28.6 Building with C
- `ceesafec build` accepts C source files (`.c`) besides CeeSafe files. They are compiled with the generated
  C and linked into the program, with the same C compiler and flags.
- Every C file of the build has the runtime's headers on its include path. `ceesafe/foreign.h` (ADR 0060) is CeeSafe's
  allocator for C code: `ceesafe_alloc(size, CEE_ALLOC_FOREIGN)`, `ceesafe_realloc(p, size, CEE_ALLOC_FOREIGN)` and
  `ceesafe_free(p, CEE_ALLOC_FOREIGN)`, which follow `malloc`, `realloc` and `free` (`free(NULL)` does nothing,
  `realloc(NULL, n)` allocates; aligned to max(16, `alignof(max_align_t)`), so for any C type; a failed realloc keeps
  the block). Their attempts are counted
  and fault-injected in one sequence with CeeSafe's (`CEESAFE_FAIL_ALLOC_AT`), but a block live at exit is not a
  leak: the report gives such blocks on a line of their own (memory-model.md §3.2). A C library's global state, kept
  until the process ends, may live there, such as OpenSSL's through `CRYPTO_set_mem_functions` in test builds.
  `CEE_ALLOC_FOREIGN_INIT` (ADR 0061) is for a C library's one-time initialisation, which cannot survive a failed
  allocation: never failed and not counted as an attempt, its blocks held with `CEE_ALLOC_FOREIGN`'s (either number
  may reallocate or free them). With them, a program may have
  its `main` in C instead of in CeeSafe.
- **A program without a CeeSafe `main`** (a C, C++ or Rust host; ADR 0088) is linked from `build --emit lib`'s archive
  (tooling.md §8.3) or `--emit obj`'s object, and starts the runtime with `ceesafe_init` from `ceesafe/embed.h`, which
  every build that writes headers writes beside `ceesafe/rt.h`, and `--emit lib` beside its output (with the exports
  header). The archive has no C `main` unless `--lib-main` asks for it. Its config gives the program arguments (copied), the
  allocation report and failure injection (`fail_alloc_at`, `alloc_report`, or the environment's variables with
  `CEESAFE_INIT_ENVIRONMENT`), a panic hook, and an allocator (below). `ceesafe_init` must happen before every call into CeeSafe on every
  thread, once; then exports may be called from any host thread at once. `ceesafe_shutdown` prints the report when one
  was asked for and returns the live blocks. A host that never calls `ceesafe_init` gets what 0.27.0 gave: no program
  arguments, the environment's variables ignored, and the printed panic. The generated `main` calls the same two
  functions, so a CeeSafe `main` and a host start the runtime one way.
- **A host's windows** (ADR 0200). A host that opens windows calls `ceesafe_window_start()` (`ceesafe/embed.h`) first in
  its `main`, before `ceesafe_init`: what a windowed build's `main` does first. On iOS its first call runs the
  application and does not return, and the launched application calls the process's `main` again, where it returns
  at once (so what `main` does before it happens twice); on Windows it gives a program without a console its standard
  streams; elsewhere it does nothing. On Android the host's library is the NativeActivity's and defines `main`, which
  the runtime calls on its thread (§36's Android); `ceesafe/android.h`, which every hosted build writes beside
  `ceesafe/embed.h`, declares `ceesafe_android_vm()` and `ceesafe_android_activity()`, the activity's VM and Java
  object (a global reference the runtime keeps), so the host reaches its own classes through the activity's class
  loader. Both are NULL before the activity is made; the header is empty on other systems.
- **The host's allocator** (ADR 0088 §2.5). The config's `allocator`, four functions and a context, takes every
  block the runtime allocates: CeeSafe's own, the runtime's buffers, `argv`'s copy and a C library's through
  `ceesafe/foreign.h`. It sits under the accounting, so the report, failure injection and `FailingAllocator` work
  with it, and an injected failure never reaches it. Its contract is malloc's, but every block is aligned to
  max(16, `alignof(max_align_t)`) (a block that is not panics, `CEE_PANIC_ALLOCATOR`); it is called from any thread,
  and stays valid with its context until the process exits. It cannot change under live blocks: given after the
  runtime has allocated, it is `CEESAFE_INIT_LATE`. Each side frees what it allocated through its own code: a block
  CeeSafe hands out comes back through an export, even when both use one heap.
- **A vector's buffer that changes sides** (ADR 0090 §2.3) is the exception: `Vector.intoForeign` and
  `Vector.fromForeign` (§23.3). The contract:
  1. Both sides use one allocator: the host's, given to `ceesafe_init`, or, when none was given, the C library's.
  2. A block CeeSafe gives holds `capacity × size(T)` bytes, at least 1. It is aligned to
     max(16, `alignof(max_align_t)`) when CeeSafe allocated or grew it; a block that was taken and is given back
     without having grown is the block as taken. The host frees or reallocates it with the function its hook's
     `free` or `realloc` calls. The host's functions must treat it as a block of their own of that size: an
     allocator that keeps the size or alignment it was asked for outside the block, and checks them at `free`,
     cannot adopt.
  3. A block CeeSafe takes came from that same allocator, holds at least `capacity × size(T)` bytes, and is aligned
     for `T`; it need not be 16-aligned.
  4. The hook's `realloc`, given any block of its allocator, also one aligned below 16, returns a block aligned to
     max(16, `alignof(max_align_t)`). The runtime grows a taken vector through it and checks the result, so a
     `realloc` that grew an 8-aligned block in place is reported as a broken hook (`CEE_PANIC_ALLOCATOR`). A host
     that never gives CeeSafe a block is not affected.
  An export that takes the caller's vector calls `fromForeign`, passes the vector on by `borrow mut`, calls
  `intoForeign` whatever the result was, and writes the three parts back: take, work, give, with no early return
  between.
- **Panics in a host** (ADR 0088 §2.4). The panic hook is called on the panicking thread (the caller's, a thread
  CeeSafe spawned, an `Async.runWorkers` worker, or one C calls a `@callback` on) with the kind, the reason, the message
  and the CeeSafe location; the executor's own aborts arrive as `CEE_PANIC_ASYNC` with their message and no file. The
  hook must end the process or never return, must not call CeeSafe, and may not escape (`longjmp`, an exception, an
  unwind): panic = abort stays the rule. If it returns, the line is printed and the process aborts. It runs once per
  panicking thread, so several threads panicking at once are in it at once; a hook serialises its own reports. Every
  export and
  every `@callback` entry checks a per-thread panicked flag first: on a thread that has panicked, the call prints that
  panic's line and aborts.
- When a program has `@export` functions or `@repr` types, ceesafec also writes `ceesafe_exports.h`: the
  `@repr` structs and enums, and a prototype for each export. C files include it as
  `#include "ceesafe_exports.h"`.
- `run --interp` runs no C code. Calls to extern functions are interpreted only for a model of a few
  C library functions (`intermediate-representation.md` §5.4); any other is an interpreter fault.

Diagnostics: N0290 (attribute or extern declaration misuse), N0291 (a type that is not FFI-safe),
N0292 (a C name that is invalid, a C keyword, or reserved). Calls to extern functions outside an
unsafe context are N0280.

### 28.7 `@derive` (ADR 0087 §2.3)

`@derive(…)` on a struct or enum names one or more of `Equal`, `HashKey` and `OrderKey`, each once, and no others
(N0290). Each writes an `impl`, ordinary code that is checked as written (`--dump-hir` shows it) and whose diagnostics
point at the derive's name in the attribute. A generic type's impl has the type's own parameters; for `HashKey` and
`OrderKey`, each type parameter (not a const parameter, §20.5) is also bounded by that interface.

- **`Equal`** writes `impl DerivedEqual<S> for S` (lib/core). `derivedEqual(borrow this, other: borrow S) -> bool`
  compares the fields in declaration order, joined by `&&`; for an enum, the variant, then its payloads. `a == b` on
  `S` is `a.derivedEqual(b)` and `a != b` its negation, both lending their operands. Each field's type must have
  `==` (N0207 at the attribute, naming the field): what §6 and §16.2 give `==` (integers, `bool`, fieldless enums,
  slices, vectors and arrays of them, `StringView`, raw pointers), floats (IEEE: `NaN != NaN`), `String` (its text),
  another `Equal` type and slices, arrays and vectors of what §16.2 compares, at any depth (the same length and equal
  elements in order, through lib/core's `DerivedEqualElements<T>`; `==` on them works outside derives too), a cell whose contents have it
  (§41.2), and through `borrow T` and `Box<T>` the referent. A
  field written `T?` compares as two `null`s being equal, or two payloads compared through borrows. A generic type
  has `==` for the instances whose arguments have it, checked at the first `==` on an instance (N0222); in generic
  code over an opaque `T`, `==` stays N0207, and so does a `[T; 2]` or `Vector<T>` field's, each instance checking
  its element type. `DerivedEqual` is implemented only by `@derive(Equal)`, by the compiler for each fieldless enum
  without one (the same variant, kept in the program only where something calls it), and by lib/core for the
  built-in types, each as the `==` the type already has (ADR 0456 §2.2–§2.4): an `impl` of it in other source is
  N0290, so `==` keeps one meaning (language-spec.md §6: no operator overloading).
- **`HashKey`** writes `impl HashKey<S> for S` (§24.3) and needs `Equal` (N0290 otherwise). `hash` feeds each field
  in order through lib/std's `deriveHash(field, mut h)`, which needs the field's type to implement `HashKey` (N0268),
  except for a fieldless enum without one, whose variant index is hashed as a `u32`; an enum's variant index, as a
  `u32`, comes before its payloads. `sameAs` is `derivedEqual`.
- **`OrderKey`** writes `impl OrderKey<S> for S` (lib/std, ADR 0075 §2.4): `compareKey` compares the fields
  lexicographically, in declaration order, through `deriveCompare(a, b)` (N0268 for a field type without `OrderKey`,
  but a fieldless enum without one compares its variant index); an enum compares its variant index first. Declaration order is the order the author asks for; there is still no
  `<` on the type.

For a two-field struct, `@derive(Equal, HashKey, OrderKey) struct Point { x: i32; y: i32; }` writes:

```ceesafe
impl DerivedEqual<Point> for Point {
    fn derivedEqual(borrow this, other: borrow Point) -> bool => this.x == other.x && this.y == other.y;
}
impl HashKey<Point> for Point {
    fn hash(borrow this, h: borrow mut Hasher) {
        deriveHash(this.x, mut h);
        deriveHash(this.y, mut h);
    }
    fn sameAs(borrow this, other: borrow Point) -> bool => this.derivedEqual(other);
}
impl OrderKey<Point> for Point {
    fn compareKey(borrow this, other: borrow Point) -> i32 {
        let c0 = deriveCompare(this.x, other.x);
        if (c0 != 0) {
            return c0;
        }
        let c1 = deriveCompare(this.y, other.y);
        if (c1 != 0) {
            return c1;
        }
        return 0;
    }
}
```

Diagnostics: N0290 (a derive that is not one of the three, repeated, HashKey without Equal, `@derive` on anything but
a struct or enum, a hand-written `impl DerivedEqual`), N0207 (a field without `==`), N0268 (a field type without the
interface), N0222 (a generic instance whose field type has no `==`).

## 29. Systems capabilities (M8d)

```ceesafe
@repr(C)
struct UartRegs { data: Volatile<u32>; status: Volatile<u32>; }

struct Uart {
    regs: MmioPtr<UartRegs>;

    /// Safety: `base` is the mapped address of a PL011-compatible UART that no other `Uart` aliases.
    public unsafe fn attach(base: usize) -> Uart => Uart { regs: MmioPtr<UartRegs>.at(base) };

    public fn putByte(borrow mut this, b: u8) {
        while ((this.regs.get().status.read() & 0x20) != 0) { Cpu.spinHint(); }
        this.regs.getMut().data.write(b as u32);
    }
}
```

### 29.1 Volatile accesses (unsafe)
`p.readVolatile()` and `p.writeVolatile(v)` are `read` and `write` (§27.3, same rules: unsafe, Copy
pointee, `*mut T` to write) as **volatile** accesses: each is performed exactly once, in program
order with every other volatile access and call, with the access width of `T`, never merged,
split, cached or removed. In C they are `*(volatile T *)p`. They are for memory-mapped registers
and memory shared with hardware; they do not order accesses between processors (that needs
atomics, C7).

### 29.2 `lib/core`: CeeSafe sources bundled with the compiler
Some core types are written in CeeSafe itself, over raw pointers and `unsafe` (ADR 0007 decision 1).
Their sources live in `lib/core/*.cee`, are embedded in `ceesafec`, and are part of every package, in
both profiles. A package may shadow one of their names with its own item (§2, ADR 0075 §5). Code from `lib/core` is
type-, move- and borrow-checked like user code; functions and types the package does not use are
not emitted, and `--dump-hir`/`--dump-nir` leave them out.

| Type | What it is |
|---|---|
| `Volatile<T: Copy>` | A cell whose value is read and written only by volatile accesses: `v.read()` (`borrow this`), `v.write(x)` (`borrow mut this`). One field of type `T`, so it has `T`'s layout and may be a `@repr(C)` field |
| `MmioPtr<T>` | The address of a memory-mapped `T` (typically a `@repr(C)` struct of `Volatile` registers). `unsafe MmioPtr<T>.at(address: usize)` makes one; `p.get()` is a `borrow T` and `p.getMut()` (`borrow mut this`) a `borrow mut T`, tied to `p` by their signatures (§13.5), so register access needs no `unsafe`; `p.address()` is the `usize` |
| `PhysAddr`, `VirtAddr` | Distinct address types (`cosmoos/kernel-memory-and-lifetimes.md`): `PhysAddr.of(bits: u64)`, `a.bits()`, `a.offset(n: u64)` (checked). No conversion between them, or to and from integers, except through `of` and `bits` |

The contract of `MmioPtr<T>.at` (its `Safety:` line): the address is mapped, aligned for `T`, and no
other `MmioPtr` or reference aliases the registers; the program then reaches them only through this
value.

### 29.3 CPU and target queries
- `Cpu.spinHint()`: a hint inside a busy-wait loop (`pause` on x86-64, `yield` on AArch64, nothing
  elsewhere). `void`, safe, allowed in both profiles.
- `Target.pointerBits()`: `u32`, the target's pointer width: 64, or 32 for `--arch armv7` and `--arch x86` (ADR 0192).
  `Target.isX86_64()` and `Target.isAArch64()`: `bool`, the architecture the generated C is
  compiled for. They are decided by the C compiler, not by `ceesafec` (the generated C is the same for
  every LP64 target), so they are not constants: use them in ordinary conditions. The interpreter
  answers for the machine it runs on.

### 29.4 `@align(n)`
`@align(n)` on a non-generic struct, with `n` a power of two from 1 to 4096, raises the struct's
alignment to at least `n` (its size is rounded up to it). In C, the first member is declared
`_Alignas(n)`. It may be combined with `@repr(C)`. N0290 for other `n` or places.

### 29.5 C function pointers
- `extern "C" fn(T1, …, Tn) -> R` is the type of a pointer to a C function (grammar §2). Its
  parameter and result types must be FFI-safe (§28.3) and not `@repr` enums (N0291). It is one
  address, Copy, holds no loans, and is FFI-safe itself, so C callbacks can be passed to and
  returned from C.
- **Values.** The name of an `extern "C"` function, an `@export` function or a `@callback` function (§34.1) is a value of that
  type where such a type is expected (a typed `let`, an argument, a field, a return value) and the
  signatures are equal. Only those functions have a C address; naming another function there is
  N0291. `0 as extern "C" fn(…) -> R` is the null pointer, `f.isNull()` tests for it, and `f as usize`
  is its address. Both are static initialisers too (§39.4, ADR 0042): an ops table's entries.
- **From an address** (ADR 0043): `n as extern "C" fn(…) -> R` for `n: usize` is the function pointer to that address,
  as `n as *T` is a raw pointer (§27.2), so a hook can be published in an `AtomicUSize` and read back. Making it is safe;
  calling through it is unsafe, as for any C function pointer, and a wrong address is that call's obligation.
- **Calls.** `f(args)`, with `f` a local, parameter or field of such a type, calls through the
  pointer. It is unsafe (N0280): the pointer may be null or point to anything. Its effects are the type's effect list
  (below), `sleep` and `alloc` without one (§32.1).
- **Effect lists** (ADR 0181). `@effects(e, …) extern "C" fn(…) -> R` is a C function pointer type whose calls have
  those effects, as §36.3's are for `fn` types: a COM method that returns at once (`@effects() extern "C" fn(…)`) can
  be called from an async fn or under `@context(atomic)`. The list is part of the type, and without one it is both
  effects, the type it always was. A named C function (an `extern "C"`, `@export` or `@callback` function) given such
  a type is checked after effect inference, its effects among the list (N0295); any other value converts only to a
  type whose list includes its own (N0299). The list is CeeSafe's promise about C it cannot see, made where the type
  is written, as `@effects` on an `extern "C"` declaration is (§32.2). In C the types are one.
- CeeSafe functions that are neither exported nor `@callback` (§34.1, C7d) have no C address. CeeSafe-level function
  values (`fn(…) -> R`) and closures are §36 (M11 G8).

### 29.6 Entry points
A hosted program's entry point is `main`, called by the generated C `main` (§11). A freestanding
package has no `main` (`profiles.md` §4.1): its entry points are its `@export` functions,
which the environment calls (a kernel's `init`, a boot stub's `kmain`, a callback). An export's
symbol may start with one `_` and a lowercase letter (`_start`), the names platforms use for entry
symbols (§28.2 reserves only `__` and `_` with an uppercase letter); other reserved C names stay N0292.

Diagnostics: no new codes. Volatile accesses outside an unsafe context are N0280; a function pointer
type or value that cannot cross to C is N0291; a misused `@align` is N0290.

## 30. User-defined allocators (C5)

```ceesafe
extern "C" {
    fn kmalloc(size: usize, flags: u32) -> *mut void;
    fn kfree(p: *mut void);
}

/// CosmoOS's kernel heap: kmalloc and kfree (integrations/cosmoos/c5/kernel.cee).
struct KernelHeap {}

impl Allocator for KernelHeap {
    /// Safety: kmalloc returns null or a block of `layout.size` bytes, 16-byte aligned.
    fn allocate(borrow this, layout: Layout) -> Result<*mut u8, AllocError> {
        if (layout.align > 16) { return Err(AllocError.OutOfMemory); }
        let p = unsafe { kmalloc(layout.size, 0) } as *mut u8;
        if (p.isNull()) { return Err(AllocError.OutOfMemory); }
        return Ok(p);
    }
    /// Safety: the caller passes a block this allocator returned (Box guarantees it).
    unsafe fn deallocate(borrow this, p: *mut u8, layout: Layout) { kfree(p as *mut void); }
}

fn make() -> Result<Box<u64, KernelHeap>, AllocError> => Box.createIn(KernelHeap {}, 42u64);
```

### 30.1 `Layout` and `Allocator` (`lib/core/alloc.cee`)
- `struct Layout { size: usize; align: usize; }`: a block's size in bytes and its alignment (a power of
  two).
- `interface Allocator`, with two methods:
  - `fn allocate(borrow this, layout: Layout) -> Result<*mut u8, AllocError>`: a block of at least
    `layout.size` bytes aligned to `layout.align`, or `Err` (never a null `Ok`);
  - `unsafe fn deallocate(borrow this, p: *mut u8, layout: Layout)`: returns a block. Its contract:
    `p` came from `allocate` of this allocator type with the same layout, and is returned once.
- Interface methods may be `unsafe` (lifting §27.4's earlier rule); an `impl` must match the
  interface's `unsafe` (N0267).
- **`layoutOf<T>()`** (ADR 0027): `T`'s size and alignment as a `Layout`, from `TargetInfo`. For a type holding
  C state (§33), whose size only the C compiler knows (§31.2), it is C's `sizeof`/`_Alignof` of `T`'s C type, so
  `ceesafec run --interp` cannot evaluate it. It takes one type argument and no arguments (N0209), and is a static
  initialiser (§39.4). ADR 0027 named it `Layout.of<T>()`; CeeSafe has no type arguments on a member call, so it is a
  function, like `truncate<T>`.
- **`offsetOf<T>(field)`** (ADR 0030): the offset in bytes of `field` in the struct type `T`, as `usize`. From
  `TargetInfo` for a CeeSafe layout; for a C-laid-out or imported `T` (§31, §33), C's `offsetof`, so `ceesafec run --interp`
  cannot evaluate it. It takes one type argument and a field's name (N0209); a `T` that is not a struct, or has no such
  field, is N0339. A static initialiser (§39.4). It reads no memory, so it is not unsafe; recovering a struct from a
  member's address with it is raw-pointer arithmetic, which is (lib/kernel's `containerOf`). ADR 0030 wrote it
  `offsetOf(T, field)`; a type is no expression in CeeSafe, so it takes `T` as a type argument, like `layoutOf<T>()`.

### 30.2 Allocator types
- A **user-defined allocator** is a non-generic struct **with no fields** that implements `Allocator`.
  It may be the `A` of `Box<T, A>`, and `Box.createIn(a, v)` takes a value of it. Having no fields, it
  has no state that a box would need to carry: a `Box<T, A>` stays one pointer, and dropping it
  needs no allocator value (the memory-model's free-standing allocators, §3.2 there). State that an
  allocator needs (counters, a C handle) lives on the C side or in global C state.
- An allocation of either built-in allocator also fails when it would pass the current allocation budget (§40.9,
  ADR 0170).
- The built-in allocators are `SystemHeap`, `FailingAllocator` and `SecretHeap` (§42.2). `Vector`, `String`,
  `SlotMap`, `StableVector`, `Arena` and `Pool` take only those (N0263): their growth is in the C runtime, which
  cannot call CeeSafe methods.
- A type named as a box's allocator that is not a struct without fields implementing `Allocator` is
  N0263.

### 30.3 Semantics
- `Box.createIn(a, v)` with a user allocator calls `allocate(Layout { size: size(T), align: align(T) })`
  once. On `Err`, it destroys `v` and returns `Err(AllocError.OutOfMemory)`; on `Ok(p)`, it moves `v`
  to `p`. Destroying the box destroys the contents, then calls `deallocate(p, the same layout)`
  once (H1). The compiler only calls `deallocate` with blocks `allocate` returned, so the contract
  holds for every safe program.
- A `size(T)` of 0 is never requested: such boxes still allocate one byte (as `SystemHeap` does).
- User allocators are not placement-transparent (M5): their boxes stay on the heap.
- They are allowed in the freestanding profile (`profiles.md` §4.1): `Box` with a user
  allocator needs no hosted runtime. `Box.create` (`SystemHeap`) stays hosted-only.

Diagnostics: N0263 (a box allocator that is not one), N0267 (an `impl` whose `unsafe` differs).

## 31. C struct types imported from headers (C6b; ADR 0008)

```ceesafe
@header("kernel/bootinfo.h")
extern "C" {
    struct cosmoboot_info {      // only the fields CeeSafe uses, by their C names
        fb_phys: u64;
        fb_width: u32;
    }
    struct bootinfo_framebuffer { phys: u64; width: u32; }
    struct cosmoboot_mem_entry;  // opaque: only pointed to
}

fn pixels(info: borrow cosmoboot_info) -> u64 => info.fb_width as u64;

fn copyOut(info: borrow cosmoboot_info, out: borrow mut bootinfo_framebuffer) {
    out.phys = info.fb_phys;
    out.width = info.fb_width;
}
```

### 31.1 Declarations
- Inside an `extern "C"` block, `struct name { field: Type; … }` declares an **imported C type**: a type
  that a C header defines, seen through the fields CeeSafe declares. `struct name;` imports one with no
  fields (opaque). The grammar is grammar.md §2's `ExternStruct`.
- `@header("path", …)` on the block names the headers that define its types, one string per header,
  as C's `#include "path"` would find them (the build's `-I` paths, then the generated file's
  directory). A block that declares a struct needs a `@header` (N0290). A header string must be
  non-empty and must not contain `"`, `\`, or a line break (N0290).
- The type's C spelling is `struct name`. With `@ctype("cname")` on the declaration, it is `cname`
  instead, for a C typedef (`typedef struct {…} cname;`). The name, the `@ctype` name and every field
  name must be valid, unreserved C identifiers (§28.2, N0292).
- Fields are declared with their C member names, in any order, and only those CeeSafe uses. Their types
  must be integers, `bool`, raw pointers whose pointee C can name (§28.3, including imported types),
  (since C7b, §33.1) imported types, for embedded members, (since C9) **arrays** `[E; N]` of integers,
  `bool`, imported types or (ADR 0080 §3.5) raw pointers and `extern "C" fn` types, for C array members `CE name[N]`
  (`struct dev *spare[4]` is `spare: [*mut dev; 4]`; its elements are read and assigned), or (ADR 0041) `AtomicU32`,
  `AtomicU64` or `AtomicUSize` for a `uint32_t`, `uint64_t` or `size_t` member, and (ADR 0080 §3.5) `AtomicU8` for a
  `uint8_t` one, or (ADR 0308) `CU8x16`, or an array of them, for a vector of 16 bytes; otherwise N0291. An embedded member is checked
  with `_Generic` only, since CeeSafe has no size for it. A field's declared type must be exactly the member's C type, under §28.3's mapping (`u32`
  is `uint32_t`, `usize` is `size_t`, `*CChar` is `const char *`, `*mut T` is `T *`, `[u8; 16]` is `uint8_t[16]`).
  This is checked when the C is compiled (§31.3), not by ceesafec. A C `char`, `signed char` or `unsigned char`
  member is declared `u8`, and an array of them `[u8; N]` (ADR 0034): C lets any object be read and written as
  bytes, and a byte's value does not depend on `char`'s signedness. (A `char` parameter or result is `CChar`, §28.3.) The
  address of a `u8` member, when it is borrowed, converts to `uint8_t *` in the C.
- **Volatile** (ADR 0345). A pointer field also matches a pointer to volatile, one level, at the pointee: `*mut T`
  is `T *` or `volatile T *`, and `*T` is `const T *` or `const volatile T *` (CosmoOS's `volatile void *base` is
  `base: *mut void`). Device memory behind it is read and written with `readVolatile` and `writeVolatile` (§29.1); a
  plain `read` through it is not volatile. A volatile member itself (`volatile uint32_t`, `T *volatile`) is declared
  with its plain type: every access is C's member access (§31.3), which is volatile as the header declares it.
- **Unions** (ADR 0041 §3.2). Inside an imported struct, `union { a: T; b: U; }` declares the members of a C11
  anonymous union member, reached as `r.a` and `r.b` (C's `p->a`). In the block, `union name { … }` declares an
  **imported union**, spelled `union name` in C (or its `@ctype`), used as an imported struct is (behind a pointer or
  reference, or embedded as a field) and its members reached the same way; `union name;` imports one opaque. A
  union needs a member, and an anonymous union holds no union of its own (N0107; grammar.md §2's `ExternUnion` and
  `AnonymousUnion`). `union` is a word only there: elsewhere it is an identifier.
  - The members of one union share storage, so a member's type must be one every bit pattern is a value of: an
    integer, a raw pointer, an array of these, or an imported type whose declared fields are such (N0346). Reading a
    member after another was written reinterprets bytes, as C11 allows (C11 §6.5.2.3 note 95), and can never make an
    invalid value; `bool`, function pointers, atomics and imported types holding them are refused.
  - The borrow checker treats every member of one union as **one place** (§31.2).
- **Atomic fields** (ADR 0041 §3.1). A member that C code reads and changes with `__atomic_*` (a statistic, a
  reference count, a flag word shared between CPUs) is declared with the atomic type over its integer. The atomic
  type is laid out exactly as its integer (§38.3), and the `_Generic` check compares the member with that integer
  type. The field is a place of the atomic type, which CeeSafe reaches only through the type's methods: each is the
  `__atomic_*` operation on the member's address. That C, too, accesses it only atomically is the C side's obligation,
  as for any state C shares. `AtomicBool` is refused (N0291): it is a `u32`, and C's `bool` a byte.
- **`@cname("name")`** on a field (C9) gives its C member name when that is a CeeSafe keyword (`type`, `in`,
  `match`, …); CeeSafe code uses the declared name. The C name must be a valid, unreserved C identifier (N0292),
  and no two fields may have the same C name (N0228). `@cname` anywhere else is N0290.
- An imported struct has no methods, `drop` block, type or region parameters, or other attributes
  (N0290). Its visibility is that of a struct.
- **A type only some builds have** (ADR 0461 §2.2). `@cfg("NAME")` on an imported struct, union or enum (§31.6), or
  its block's `@cfg`, is for a type that only some systems' headers define (`struct epoll_event` of `sys/epoll.h`).
  Its checks against the header (§31.3) are written inside `#if`, and it is **configured code** (§28.4), named in two
  places only (N0350 elsewhere):
  - in a C declaration under a condition that gives the type's: a parameter or result of a configured C function,
    the type of a configured C static or constant, a field of another configured imported type, or a field that has
    the `@cfg` itself;
  - in a function's body, inside a `cfg` block of the condition: a local's type, a cast, a closure's parameter.
  It is no parameter or result of a CeeSafe function (an `@export` and a `@callback` among them), no field of a
  CeeSafe struct or payload of an enum, no other static's or constant's type, and no type argument, written or
  inferred (`Vector<*mut epoll_event>`, `identity(event)`): each of those is C that every build compiles. Its fields
  are read and written only inside a `cfg` block of the condition (N0350). A buffer for such a type is bytes, or
  integers for the alignment, cast to a pointer inside the block; its size is a configured constant with
  `@cvalue("sizeof(struct epoll_event)")` (§28.2).

### 31.2 Use
- CeeSafe never knows an imported type's size, alignment or field offsets: they are the C compiler's,
  under the build's flags. So an imported type `T` appears only behind a pointer or a reference:
  `*T`, `*mut T`, `borrow T`, `borrow mut T`, and (since C7b, §33) by value as a struct field or a box's
  contents. As the type of a local, parameter, result, array element, optional, or type argument, it is
  N0294. No value of it exists in CeeSafe: it is
  neither Copy nor movable, and has no struct literal (N0294) and no drop. The one exception is a `static mut` item's
  initialiser (§39.4, ADR 0042), which is C's designated initialiser for the static's C object, not a value.
- **Field places.** Through a reference, `r.f` is a place of the declared field type, as for any
  struct (§12): read it, assign it through `borrow mut`, or borrow it. The borrow checker treats
  it like any field place. A field of raw pointer type, `usize` or `isize` can be read and assigned
  but not borrowed (N0294): its C member type (`const char *`, `size_t`) is not the C type CeeSafe
  uses for the value (`char *`, `uint64_t`), so a pointer to it would have the wrong type in C.
- **Union members** (ADR 0041 §3.2). The members of one union (§31.1) are one place: borrowing, assigning or using
  any member, or a place inside it, conflicts with a live loan of any other member as it would with a loan of the
  same member (B1–B2; N0240–N0242). Fields outside the union stay separate places.
- **Array fields** (C9) are array places of their declared type, as in any struct (§16): `r.f[i]` is
  bounds-checked against `N`, `r.f[a..b]` is a slice (mutable through `borrow mut`), and when the element is
  an integer or `bool` the field can be read and assigned whole. An array of an imported type is
  C-laid-out (§33.1): its elements are places of the imported type, used through their fields or borrowed, and
  the array itself is never a value.
- **Raw pointers.** Making, casting and comparing pointers to imported types is safe (§27.2), and
  `Ptr.toBorrow` / `Ptr.toBorrowMut` make references from them (unsafe, §27.3). `add`, `sub` and `offset`
  (unsafe, §27.3) step by the C type's size (since C9): C does the arithmetic. What would copy a value or make a
  slice of one is N0294: `read`, `write`, `readVolatile`, `writeVolatile`, and `Slice.fromRaw` /
  `SliceMut.fromRaw`.
- **Across the boundary**, `*T` and `*mut T` are FFI-safe (§28.3): `struct name const *` and
  `struct name *` (or the `@ctype` name) in prototypes. The type itself is not, by value (N0291).

### 31.3 Lowering
- The generated C includes every `@header`, after `ceesafe/rt.h`, once each, in the order the blocks
  appear (files in command-line order); `ceesafe_exports.h` includes them too.
- CeeSafe emits no definition, typedef or layout assertion for an imported type, and names it by its
  C spelling. A type only some builds have (§31.1, ADR 0461 §2.2) is the exception: the C names it by a name of its
  own, `ceeI_<name>_<n>`, which every build's C defines after the headers, as the header's type where the condition
  holds and as a stand-in where it does not (a struct of one byte; for an enum, its integer). So a pointer to it, and
  a variable of an imported enum, is C in every build, and what needs the header's type (a field, the checks) is
  inside `#if`. A field place is C's member access (`(*p).f`). Pointer fields are converted through
  `uintptr_t` when read and written, as at exports (c-backend.md §2.3), so that `const` in the
  header's member type causes no warning.
- For every declared field `f` of type `F` (C type `CF`), the generated C asserts both
  `_Generic(((S *)0)->f, CF: 1, default: 0)` (for a pointer field, also `CF`'s pointer to volatile, ADR 0345:
  `T *: 1, T volatile *: 1`) and `sizeof(((S *)0)->f) == size(F)`, with a message
  naming the struct, the field and the declaration's file and line. Neither expression is
  evaluated. A header that lacks a field, or has it with another type in some configuration, fails
  to compile; it cannot miscompile.
- A field of an imported enum spelled `enum name` (§31.6) is asserted with `_Generic(&((S *)0)->f, enum name *: 1,
  default: 0)`: Clang targeting Windows reads `enum name:` in an association as an enum with a fixed underlying type (a
  Microsoft extension) and refuses it.
- An array field `f: [E; N]` (C9) is asserted with `_Generic(&((S *)0)->f, CE (*)[N]: 1, default: 0)`, exact
  where `_Generic` of the member itself would see a decayed pointer, and, for integer and `bool` elements, with
  the size of CeeSafe's array. It is reached without CeeSafe's array struct (`struct { CE e[N]; }`, c-backend.md §2),
  which would be an access through a type the C array does not have (ADR 0250): an element is
  `((CE *)(uintptr_t)&(*p).f)[i]` (through `uintptr_t`, as `p` may be a `const` pointer), a borrow of the member is
  that pointer (a borrowed array is a pointer to its first innermost element), and a whole array read from or written
  to it is copied as bytes. No copy is made otherwise.

### 31.4 The interpreter
`run --interp` has no headers, so it has no layout for an imported type. A function that accesses
a field of one is an interpreter fault (exit status 70) when it does so. Passing pointers to imported
types along is fine.

### 31.5 Profiles
Imported types are platform-neutral (`profiles.md` §5). They are allowed in every profile.
The same declarations work with CosmoOS's, Linux's or a C library's headers.

Diagnostics: N0290 (a misplaced attribute, a block without `@header`, a bad header string, a member
an imported struct cannot have), N0291 (a field type C and CeeSafe do not both spell), N0292 (a C name),
N0294 (an imported type used where CeeSafe would need its size, or a borrow of a pointer or size field).

### 31.6 Imported enums (ADR 0079)
- Inside an `extern "C"` block, `enum name: I;` imports a **C enum type** (grammar.md §2's `ExternEnum`), where `I` is
  `u8`, `u16`, `u32`, `u64`, `i8`, `i16`, `i32` or `i64`: the integer type the C compiler gives the enum. Any other
  type is N0291. Its C spelling is `enum name`, or with `@ctype("cname")` (its one attribute; any other is N0290)
  `cname`, for a typedef. Both names must be valid C identifiers (N0292); the header defines them, so either may be
  one C reserves (ADR 0461 §2.2). `@cfg` on it is §31.1's. The block needs a `@header`
  (N0290). The name is declared in the item scope as a struct's is; its visibility is a struct's.
- **It is an integer type of its own**: `I`'s width and signedness, and every rule of integers (§13: literals,
  arithmetic, comparison, the checked, wrapping and saturating operations, integer patterns), but a type distinct
  from `I` and from every other. `as` converts between it and integers under §13's rules, so `v as u32` and
  `n as vnode_type` are lossless for `I = u32`. It is `Copy` and may appear wherever an integer may.
- Enumerators are not imported: a value is an integer constant of the type (`const VNODE_DIR: vnode_type = 2;`).
- It is FFI-safe wherever `I` is (§28.3) and is spelled with its C spelling in prototypes, `@export` and `@callback`
  definitions, `extern "C" fn` types, imported struct fields (whose `_Generic` check names it) and locals. A function
  pointer type of C's with an enum parameter is therefore the same C type as CeeSafe's, which a call through a pointer
  needs (UBSan's `-fsanitize=function` refuses a call whose pointer type names `unsigned int` where the function's
  says `enum`, though C calls the two compatible).
- **Lowering.** A generated C file that uses the type asserts, once and before its first use, that C gives the enum
  `I`'s width and signedness: `_Static_assert(sizeof(T) == sizeof(CI) && (T)-1 < (T)1, "…")` for its C spelling `T`
  and `I`'s C type `CI` when `I` is signed, with `>` when it is unsigned, and a message naming the type and the
  declaration's file and line. A header whose enum the C compiler lays out as another integer fails to compile.
  `_Generic` cannot state it: MSVC makes no enum compatible with any integer type. Its mangled name is its own (`N`,
  the length, the name).
- **The integer is the target's** (C11 §6.7.2.2 ¶4 leaves it to the implementation), and values of the type are C's
  enum in the generated code, so C's arithmetic and comparisons on them are CeeSafe's only when it has `I`'s width and
  signedness. GCC
  and Clang on Linux and macOS give an enum whose enumerators are all non-negative `unsigned int` (`u32`) and one with a
  negative enumerator `int` (`i32`); MSVC, and Clang targeting Windows, give every enum `int`. So one declaration fits
  every target only where the header's enum has the same integer on all of them, as one with a negative enumerator
  does (`i32`). Elsewhere the assertion stops the build on the target whose integer differs; ceesafec never accepts
  an integer of the right width but the wrong signedness.
- The interpreter runs it as an integer of `I`'s width.

Diagnostics: N0290 (an attribute other than `@ctype`, a block without `@header`), N0291 (an integer type C does not give
an enum), N0292 (a C name).

## 32. Context effects (C7a; ADR 0009)

```ceesafe
extern "C" {
    @effects(sleep)
    fn mutex_lock(m: *mut mutex);
    @effects()
    fn spin_unlock(l: *mut spinlock_t);
}

/// Holding one is an atomic context: nothing may sleep while it is live.
@context(atomic)
struct SpinGuard { lock: *mut spinlock_t; drop { unsafe { spin_unlock(this.lock); } } }

@context(irq)
fn onInterrupt(count: borrow mut u64) { count += 1; }   // may neither sleep nor allocate
```

### 32.1 Effects
- There are three effects: **`sleep`** (the code may block the thread), **`alloc`** (it may allocate memory from a
  heap), and, since L1 (ADR 0031), **`suspend`** (it may suspend the current task: an `await`, §40.2).
- The effects of a function are those of every operation its body may perform, including everything it
  calls and every value it drops (drop glue, `drop` blocks, a box's deallocation). They are inferred over the
  whole package. Recursion is handled by iterating to a fixed point.
- **Across packages** (ADR 0082 §2.7): a dependency's function whose body `check` does not check again has the
  effects its package's interface record gives it, those the dependency's own check inferred; generic code, async
  functions and functions with a closure parameter are inferred where they are used, as before.
- **Explanations.** A diagnostic about an effect (N0295, N0360) names the chain of operations from where it is
  reported to where the effect comes from: for each function on the chain, an operation whose chain ends in an
  operation rather than in a call that may do anything (a C function or a `dyn` method without an effect list, or for
  a write any of them), then the shortest such chain, then the first in the function's order among those. None of
  this depends on the order the program's functions or packages are looked at, and a closure is named by its place in
  its function (`the closure 2 in parse`, `{closure environment 2 in parse}`), not by its line, so a chain through a
  dependency reads the same whether the dependency comes from its record or is checked with the program (ADR 0082
  §2.7, §8.5).
- Operations have these effects:

| Operation | Effects |
|---|---|
| a call of a CeeSafe function | that function's effects |
| a call of an `extern` function | its `@effects` if declared; otherwise `sleep` and `alloc` |
| a call through a C function pointer (§29.5) | `sleep` and `alloc` |
| a call through a function value or closure (§36) | its type's effect list (§36.3); without one, `sleep` and `alloc` |
| `Box.create`, and `Box.createIn` with a built-in allocator | `alloc` |
| `Box.createIn` with a user allocator (§30), dropping such a box | the effects of its `allocate`, or of its `deallocate` |
| allocating from an `Arena`, a `Scratch` frame or a `Pool`, making one; `Vector.withCapacity`, `push`; `String.append`, `withCapacity`; `StableVector.push`; `SlotMap.insert` | `alloc` |
| allocating from a `FixedBufferAllocator`; every other built-in operation on values, pointers and collections | none |
| console, file, socket and process operations (§26) | `sleep` (and `alloc` for `Process.run`) |
| dropping a value | the effects of its drop glue: `drop` blocks, the contents' drops, deallocations |
| `await e` (§40.2), and the library's `Async.park()` | `suspend`, and the effects of starting the awaited task (§40.6) |

### 32.2 Declaring effects
- `@effects(e, …)`, with each `e` one of `sleep`, `alloc` and `suspend`, and `@effects()` for none:
  - on an `extern` function, it **declares** what the C function may do. CeeSafe trusts it, as it trusts a
    prototype: a wrong declaration is a wrong binding (R-2);
  - on a CeeSafe function or method, it is an **upper bound**. The inferred effects must be among those
    declared (N0295, reported at an operation that has the extra effect).
- An unknown effect name, or `@effects` twice, is N0290.

### 32.3 Contexts
- `@context(atomic)` on a function forbids `sleep` and `suspend` in its body. `@context(irq)`, code that may run in a
  hardware interrupt, forbids `sleep`, `alloc` and `suspend` (`cosmoos/kernel-memory-and-lifetimes.md` KQ-1: IRQ
  handlers do not allocate). An operation with a forbidden effect is N0295.
- **An async fn or async closure body (§40) is a context that forbids `sleep`** (ADR 0031 §3.2): blocking would stall
  every task of its thread. `Async.blocking` (§40.4) is the bridge.
- `@context(atomic)` on a struct makes holding a value of it an atomic context. At every point of a function
  where a local that holds such a value (the struct itself, or a type containing it by value) may be live,
  `sleep` and `suspend` are forbidden (N0295): a spin guard may not be held across an `await`. A local is live from its initialisation until it is dropped, moved away or
  its storage ends, and a parameter from the function's entry. "May be live" joins over the control-flow
  paths. Dropping the holder itself is checked as if it were no longer live.
- A context restricts the body it is declared on, not callers: any code may call an `@context(irq)` function.
  A function called from an atomic context is checked through its inferred effects.
- Generic functions and structs are checked in each instantiation. An error is reported once.

### 32.4 What this proves
The checker proves that CeeSafe code performs no operation whose declared or inferred effects its context
forbids. It relies on the `@effects` of extern functions being right, and proves nothing about C code. It
does not prove freedom from deadlock or lock-order inversions. In CosmoOS, `might_sleep()` and lockdep remain
the runtime check behind it (ADR 0009).

Effects are checked in every profile. Only `@context`, `@effects` bounds on CeeSafe functions, and
`@context(atomic)` types create obligations, so code that uses none is unaffected.

Diagnostics: N0295 (an operation with an effect its context or `@effects` bound forbids; the message names the
chain of calls that leads to the operation), N0290 (misused `@effects` or `@context`, or an effect name other than
`sleep`, `alloc` and `suspend`).

### 32.5 Effects of closure arguments: `@effectsOf` (OD-9c; ADR 0020)
```ceesafe
@effectsOf(test)
fn count(values: Slice<i32>, test: borrow fn(i32) -> bool) -> i32 {
    var n = 0;
    for (v in values) { if (test(v)) { n += 1; } }    // not count's own effect: its caller's
    return n;
}

fn isEven(v: i32) -> bool => v % 2 == 0;

@context(atomic)
fn underLock(values: Slice<i32>, limit: i32) -> i32 {
    return count(values, (v) => v > limit) + count(values, isEven);   // allowed: neither closure sleeps
}
```
- **The attribute.** `@effectsOf(p, …)` on a function or method names some of its parameters. Each must be of a
  function or closure type (`fn(…)`, `borrow fn(…)`, `borrow mut fn(…)`, with or without an effect list), or it is
  N0336. It changes no type. With `@effects(…)`, the bound applies to the function's own effects.
- **Inside the function**, a call through such a parameter `p`, or through a local that holds `p` (copied, cast or
  reborrowed from it and assigned nothing else), is not one of the function's own effects. So is passing `p` as the
  argument for another function's `@effectsOf` parameter. Every other use is as before: `p` passed to a function
  without the attribute, stored, or captured has its type's effect list wherever it is called.
- **At a call**, the effects are the callee's own, plus, for each of its `@effectsOf` parameters, the argument's:

  | Argument | Its effects |
  |---|---|
  | a closure literal, or a local known to hold one (optimisations.md §5.1: every assignment to it is that literal, or copies or reborrows of a local that holds it) | the literal's body's inferred effects |
  | a named function (§36.1), adapted to a closure | that function's inferred effects: the adapter calls it directly |
  | the caller's own `@effectsOf` parameter, or a local that holds it | none: the caller's caller counts it |
  | anything else | its type's effect list (both effects without one, §36.3) |

  N0295 names the argument in its chain: "it calls 'count' with the closure 1 in main, which calls …".
- **As a value**, an `@effectsOf` function (§36.1) has its own effects plus each named parameter's type list.
- **Why this is sound.** A parameter is never assigned (N0211), and a closure or function value cannot be `var`
  (N0246), so every call through `p` during a call runs the argument the caller passed, whose effects the caller
  counted. Anything made from `p` other than a copy or reborrow is counted by its type, where it is called.
- lib/core's `sortBy`, `forEach`, `any`, `all`, `partitionPoint` and `retain` (§36.4) are `@effectsOf` their closure, and so are
  `sortBy`'s helpers.
- **Async arguments** (ADR 0037). An `@effectsOf` parameter of closure type also takes an async closure literal
  (§40.3) whose task's result is the closure type's, or a named async fn of that signature (§36.1), unless the type's
  effect list lacks `suspend` (N0295). The call is then a task (§40.1): `await f(…)`, `Async.run(f(…))`,
  `Async.boxed(alloc, f(…))` or a spawn's body; N0342 elsewhere. It runs `f`'s **async instance** for those arguments,
  one per (`f`, the closures bound to its parameters), whether `f` is sync or async: a copy of `f` in which each call
  through such a parameter, or a
  local holding it, awaits the closure, and passing it on to another function's `@effectsOf` parameter awaits that
  function's instance.
  - The instance is checked as an async fn (§40.1), and its errors are reported at the call that made it, since its
    code may be the library's: a blocking call is N0295, and an instance that calls itself with its closure is N0343.
    Any other use of the closure (stored, captured, passed to a parameter without `@effectsOf`) is N0342: it would
    be called without an await.
  - The call's effects are `f`'s own, the closure's (`suspend` among them) and the instance's. Cancellation is the
    closure's (§40.7): `f` sees only what its awaits return.
  - `f` sees only values, so lib/core's functions work as they are: `await v.forEach(async (x) => …)`,
    `await v.retain(async (x) => …)`, `await s.sortBy(async (a, b) => …)` (its introsort is iterative, so its
    instance's frame has a size).

### 32.6 Functions that cannot panic: `@neverPanics` (ADR 0439)
```ceesafe
@neverPanics
fn digit(b: u8) -> u32? {
    if (b < 48 || b > 57) {
        return null;
    }
    return (b - 48) as u32;    // cannot overflow: b is at least 48 here
}
```
- **The bound.** `@neverPanics` on a function, a method or a `drop` block says that no operation in its body, and nothing
  it calls or drops, may panic. An operation that may is N0374, reported there, with the chain of calls and a note at
  the operation it ends in. The attribute removes no check and changes nothing at run time. Its one argument is
  `trusted`, below. It is separate from `@effects`, and `@effects()` says nothing about panics.
- **What may panic**, and when it does not count:

  | Operation | Does not count when |
  |---|---|
  | an index `a[i]` (§16.3), and those `swap` checks | optimisations.md §2 shows `i < length` |
  | a slice `a[lo..hi]` (§16.3) | the same facts show `lo ≤ hi ≤ length`; of text (§23.1), its ends must be boundaries too, by optimisations.md §2.9 |
  | `copyFrom` (§16.5) | the same facts show the lengths equal |
  | integer `+`, `-`, `*` and negation (§6) | optimisations.md §3 shows that it cannot overflow |
  | integer `/` and `%` | the divisor's lower bound (optimisations.md §3.2) is at least 1, or it is a constant other than 0 and −1 |
  | `<<` and `>>` | the amount's bounds lie from 0 to below the width |
  | `as` to an integer that is narrower on a 32-bit target (ADR 0192) | the value's bounds fit |
  | `truncate` of a float to an integer (§35.5); `abs` of a signed integer | never |
  | `e!` (§17, §22), and the implicit one of `out-of-memory = "panic"` (ADR 0261) | never; the unwrap inside `o ?? x` and `o == p` is after its own test and does not count |
  | `panic(…)`, `assert(…)` | never. `debugAssert` does not count: release builds leave it out. Nor does the function's own `ensures`; its own `requires` counts as held (§44.4) |
  | a scratch frame (§19.6), a vector's `setLength`, a `RefCell`'s borrow that is checked at the call (§41.3) | never |
  | an enum value from C (§28.5): the result of a C function, a parameter of an `@export` or `@callback` function | never |
  | `Async.run`, `Async.runWorkers` (§40.4), which stop a program whose every task is parked | never |

- **The rules decide, not the optimiser.** What the facts show is what optimisations.md says they show, on the
  function as it was checked. `--no-bce`, `--no-oce`, `-g` and the C compiler change nothing. Those rules are thereby
  part of which programs are accepted: a rule may be added, and taking one away is a change to the language.
- **Calls.**
  - A function of the same package is looked into, as effects are inferred: it needs no attribute.
  - Another package's function, the library's among them, may panic unless it is declared `@neverPanics`. So may the
    `drop` block of another package's type. That is stricter than effects: a promise is its author's to give, and an
    index added to a function that promised nothing breaks nobody.
  - A C function may panic, through a callback, unless its declaration has the attribute, which is trusted as
    `@effects` is (R-2). A call through a C function pointer may panic.
  - A call through a closure or function value may panic, unless its type has `@neverPanics` (§36.3), it is a literal
    known there, or it is the function's own `@effectsOf` parameter (§32.5), whose calls are its caller's. One through
    `dyn` may panic unless the interface's method has the attribute (§37.3).
  - A call of a function with a `requires` (§44) may panic unless what holds before the call shows each of them, in every
    build, checked there or not (§44.4).
  - What `@derive` writes (§28.1) is looked into in every package, like a function of the caller's own: it has no author
    who could promise anything, and it calls what its fields' types have.
- **Generic functions** are held to their own operations, once, in the generic version. What one does through a type
  parameter, a method of its bound or dropping a `T`, belongs to the instantiation: for a type argument whose method
  may panic, the error is at the `@neverPanics` caller, and the chain names the method. The same holds for a method the
  type argument takes from its interface's default, and for a type argument that is `dyn I`. A `drop` block that a generic
  function of another package runs is looked at there too.
- **A claim: `@neverPanics(trusted)`.** For a body whose reason the rules cannot follow, as a hash masked to its table's
  length:

  ```ceesafe
  struct Ring {
      slots: Vector<u32>;    // 16, set in `create` and nowhere else

      /// The slot of `hash`.
      /// Never panics: `slots` has 16 elements, and a number masked by 15 is below 16.
      @neverPanics(trusted)
      fn slot(borrow this, hash: usize) -> u32 => this.slots[hash & 15];
  }
  ```

  - Its body is not held to the bound, and callers take the function as one that cannot panic. That goes for the
    functions of its package that it calls; one that is called from elsewhere too is looked into there.
  - What it does through a type parameter or its own `@effectsOf` parameter is still its caller's, as above: a claim
    speaks for the function's own code, whatever the type argument.
  - Its doc comment has a line that starts with `Never panics:` and gives the reason (N0283). The text goes on to the
    next empty line.
  - It stands on a function, a method or a `drop` block of any package. On a C function it is N0290: the plain
    attribute is trusted there already.
  - It costs no memory safety: every check stays, and a wrong claim panics where the program would have.
  - `ceesafec audit` counts claims and lists each with its reason (tooling.md §14.1).
- **The library.** The functions of lib/core and lib/std whose panic is not part of what they document have the
  attribute, checked by the compiler or claimed; their API pages show it. One that has not may panic. Of its interfaces
  only `Any` has it: on one that a program may implement it would refuse programs that are correct today. So what calls
  through a field of a plain function type, as the iterator chains do and a `$"…"` kept as a value, may panic.
- **Threads and tasks.** The closure given to `Thread.spawn`, `both` and `service`, `Async.blocking`, a scope, a set,
  `race`, `all` and `timeout` counts as called where it is handed over: its panic ends the same process. A child of
  `spawnIsolated` does not count (§40.10). The bound of an async function covers its body and what it awaits.
- **What it does not cover.** A `@neverPanics` function can still be ended by a stack overflow or by the system for
  want of memory; by a stop of the runtime's own (an executor with no memory for its bookkeeping or a frame, a host's
  allocator that breaks its contract); by its caller's `runBound` (§40.11); by a panic of a thread it did not start;
  and by a wrong `@neverPanics(trusted)`, or a wrong `@neverPanics` on a C function. Nor does it say that the function returns, or returns the right value.
- **What it costs.** Nothing where the attribute is not used: the analysis runs for the functions that have it and for
  what they reach.

### 32.7 A stated recursion depth: `@recursionDepth` (ADR 0458)

```ceesafe
const LEVELS: u32 = 4;

/// Frees `table` and, below the leaf level, every table it points to.
/// Recursion depth: one frame for each level, from the root's 0 to the leaves' LEVELS - 1.
@recursionDepth(LEVELS)
fn freeLevel(table: u64, level: u32) { … }
```

- `@recursionDepth(N)` on a function or a method claims that at most N frames of it are active at once, on any thread.
  N is an integer from 1 to 4294967295, of any integer type, written as a literal or as a constant's name (a `const`,
  or a C constant's `@cvalue`). An attribute's argument is not an expression (grammar.md's `AttributeArg`), so `@recursionDepth(NEST +
  1)` does not parse: give the sum a `const` of its own.
- The doc comment must have a `Recursion depth:` line saying why, as a `@neverPanics(trusted)` must have its
  `Never panics:` line.
- **N0379** refuses a `@recursionDepth` without that line, with no argument or more than one, or with an N that is
  0, too large, or not a constant (a parameter, a value known only at run time). As with any attribute, writing it
  twice, or on a C function, an interface method or a declaration that is not a function, is N0290.
- **Nothing checks the claim.** It changes nothing the program does, and it is no part of the function's type: callers
  see no difference, and a generic function's claim holds for each of its instances.
- **What reads it.**
  - `ceesafec stack` counts a recursion as bounded when every cycle of it goes through a function that states a depth.
    It then gives the path a size, where it would have counted one round (tooling.md §15.1).
  - `ceesafec audit` lists each claim with its reason (tooling.md §14.1).
- **It costs no memory safety.** A wrong claim makes a stack check pass a path that can overflow: on a hosted system
  the guard page still stops the program, and in a kernel nothing does (`threat-model.md` §3).

## 33. C state embedded by value (C7b; ADR 0009 §2)

```ceesafe
@header("kernel/spinlock.h")
extern "C" {
    @ctype("spinlock_t")
    struct spinlock_t;
    @effects()
    fn spinlock_init(lock: *mut spinlock_t, name: *CChar);
}

/// A lock and the data it protects; the C compiler lays it out, and it never moves.
struct SpinLock<T> {
    raw: spinlock_t;   // by value, zero-filled when made
    name: *CChar;
    data: T;

    /// Runs at the lock's final address, before anything can use it.
    @placed
    fn init(borrow mut this) { unsafe { spinlock_init(borrow mut this.raw as *mut spinlock_t, this.name); } }
}

fn make(name: *CChar) -> Result<Box<SpinLock<u64>, KernelHeap>, AllocError> =>
    Box.createIn(KernelHeap {}, SpinLock { name: name, data: 0 });   // `raw` is left out
```

### 33.1 C-laid-out types
- A struct field may have an imported C type (§31) by value. In a CeeSafe struct, it embeds that C state; in an
  imported struct, it declares an embedded member (`struct mutex { lock: spinlock_t; }`); in a `@repr(C)` struct, it
  is C state that C code may embed too (§28.5, ADR 0029).
- A type is **C-laid-out** if it is an imported type, an array of a C-laid-out type (C9), or a struct with a
  field of a C-laid-out type. Like
  an imported type (§31.2), it has no CeeSafe layout. Generated C defines a C-laid-out CeeSafe struct with its
  real member types, so the C compiler lays it out, and asserts nothing about its size, alignment or offsets.
  Allocation sizes come from C's `sizeof`, as for every type.
- A C-laid-out type appears by value only as a field of another struct, as the contents of a `Box`, or (C9) as
  the element of an array that itself appears so. As a local, parameter, result, optional, enum payload or any
  other type argument, it is N0294.

### 33.2 Made in place, never moved
- C state may point into itself once initialised (an empty list head points to itself), so a C-laid-out
  value is never moved, copied or assigned. Every move of one is N0294.
- The only way to make one is a **struct literal given directly to `Box.create` or `Box.createIn`**, or
  nested as a field of such a literal. Fields of imported type are left out of the literal and are
  **zero-filled** (C's `{0}`). Writing one is N0294: CeeSafe has no values of imported types.
- **C locals** (ADR 0080 §3.4). `var s: T;`, with no initialiser, of an imported C type or of a C-laid-out struct, is
  C's zero-filled object on the stack (`s = (T){0};` where it is declared), at a fixed place for its scope. It is
  borrowed, its fields used and its address taken (`borrow mut s as *mut T`) as any place; it is never moved, copied
  or assigned whole (N0294, as above), and not in an `async` function, whose frame moves (N0294). The interpreter
  cannot make one (a fault, as for any C state, §33.4).
- A C-laid-out value lives in its box until the box is dropped. Its contents are borrowed (`borrow`,
  `borrow mut`, through `Ptr.toBorrow` of a pointer to them) but never moved out. Dropping the box runs the
  contents' drop glue in place, then frees them.

### 33.3 `@placed` methods
- `@placed` on a method `fn m(borrow mut this)` with no other parameters and no result makes it the type's
  **placement initialiser**. A struct has at most one. Misuse is N0290.
- When `Box.create`/`Box.createIn` has placed a C-laid-out value in its box, and before it returns, the
  compiler calls the `@placed` methods of the value's fields' types, depth first, innermost first, in field
  order, and then the type's own. No other code can see the value before then. A `@placed` method runs C's
  initialisers (`spinlock_init`, `mutex_init`, `kobject_init`) at the value's final address.
- A box whose allocation fails runs no `@placed` method: the value is dropped, as in §18.2.
- The effects of `Box.create`/`Box.createIn` (§32.1) include those of the `@placed` methods they run.

### 33.4 The interpreter
`run --interp` has no C layout, so making, allocating or accessing a C-laid-out value is an interpreter
fault (exit status 70), as for imported types (§31.4).

Diagnostics: N0294 (a C-laid-out type by value outside a field or a box; a move of one; a literal of one
outside `Box.create`/`createIn`; an imported field in a literal), N0290 (a misused `@placed`).

## 34. Callbacks into CeeSafe, and raw boxes (C7d)

```ceesafe
@header("kernel/object.h")
extern "C" {
    struct kobject;
    struct kobject_type { name: *CChar; release: extern "C" fn(*mut kobject); }
}

/// The kernel calls this when the last reference goes; one C function per instance.
/// Safety: `obj` is the first field of a `KObject<T>` made by `KRef<T>.create`, and this runs once.
@callback
unsafe fn release<T>(obj: *mut kobject) {
    let object: Box<KObject<T>, KernelHeap> = Box.fromRaw(obj as *mut KObject<T>);
}   // dropping `object` drops the data and frees it

// … this.ktype.release = release<T>;   in KObject<T>'s @placed method
```

### 34.1 `@callback`: C addresses of CeeSafe functions
- `@callback` on a top-level function gives it a C address, as `@export` does (§29.5), without a
  symbol. Where an `extern "C" fn` type is expected, its name is a value of that type if the
  signatures are equal. A generic function is named with its type arguments (`release<T>` inside
  generic code, `release<u64>` outside), and each instance has its own C function.
- Its parameter and result types must be FFI-safe (§28.3) and must not mention its type parameters,
  so every instance has the same C signature (N0291). It may be an `unsafe fn`: its `Safety:` line
  states what the C caller guarantees. `@callback` with `@export` is N0290.
- Generated C gives each instance used as a value a `static` function with the C types, which
  converts its arguments and result as an export does (c-backend.md §2.3). Calling through the pointer
  is unsafe and has the `sleep` and `alloc` effects (§32.1). The callback's own body is checked like any
  other function's.

### 34.2 `Box.intoRaw` and `Box.fromRaw`
- `Box.intoRaw(b)` consumes the box `b: Box<T, A>` and returns `*mut T`, the address of its contents.
  Nothing is dropped or freed: the caller owns the memory, and leaks it unless it gives it back. It is
  safe (a leak is not undefined behaviour). It is for handing ownership to C: a kernel object, a deferred
  free.
- `Box.fromRaw(p)` (unsafe, §27.3) turns `p: *mut T` back into a box. The box type, and with it the
  allocator, comes from the expected type (`let b: Box<T, KernelHeap> = unsafe { Box.fromRaw(p) }`);
  without one it is N0205. Contract: `p` came from `Box.intoRaw` of a box of exactly that type, and is
  given back once.
- Neither applies to pool boxes (N0205). Neither has an effect. In the interpreter both work as in C.

### 34.3 A struct's first field
The fields of a struct, including a C-laid-out one (§33), are laid out in declaration order, so the
address of a struct is the address of its first field (C11 6.7.2.1p15). A pointer to the first field
converted with `as` is a pointer to the struct, which is how a kernel callback that receives the
embedded `struct kobject *` or `struct quiesce_head *` finds its object. Since C7d, a field of an
imported struct may also have a C function pointer type (§29.5), such as `kobject_type.release`.

Diagnostics: N0291 (a callback whose C signature is not FFI-safe or depends on its type
parameters), N0290 (`@callback` misused), N0205 (`Box.fromRaw` without a box type).

## 35. Floating-point types (M11 G7; ADR 0011)

```ceesafe
fn mean(values: Slice<f64>) -> f64 {
    var sum = 0.0;
    for (v in values) { sum += v; }
    return sum / round<f64>(values.length);
}

fn main() {
    let samples = [1.5, 2.25, 4.0];
    let m = mean(samples[..]);              // 2.5833…
    Console.writeLine(truncate<i64>(m * 1000.0));   // 2583: toward zero
    let x: f32 = 0.1;                       // the f32 nearest 0.1
    Console.writeLine(x.bits());            // 1036831949
}
```

### 35.1 Types and values
- `f32` and `f64` are IEEE 754 binary32 and binary64. Their layout comes from `TargetInfo` (size and alignment 4 and
  8 on both supported targets). They are Copy, need no drop, hold no loans, and are FFI-safe (C `float` and
  `double`, §28.3).
- The floating-point environment is the default one, and CeeSafe code never changes it: rounding to nearest, ties to
  even; no traps; status flags are never read.
- Every operation rounds its exact result once, to its type. There is no fused multiply-add and no evaluation in a
  wider type (§35.6).

### 35.2 Literals
- A float literal (grammar.md §1.5: `1.5`, `1e9`, `2.5e-3`, `6.02e23f64`) has type `f32` or `f64`. Its value is the
  decimal value rounded to nearest (ties to even) in that type, once: `0.1f32` is the `f32` nearest 0.1, not the
  `f64` nearest 0.1 rounded again.
- With a suffix, the type is the suffix's. Without one, the literal is *flexible* (§5): it takes an expected `f32`
  or `f64` (looking through an optional, as integer literals do) and otherwise defaults to `f64`. A flexible float
  literal where an integer type is expected, or an integer literal where a float type is expected, is N0205: there
  are no implicit conversions (write `1.0`, or `round<f64>(n)`).
- A literal whose value rounds to infinity in its type is N0206 (`1e39f32`). A literal that rounds to zero is
  zero.
- `-` before a literal is the negation operator (§35.3), so `-0.0` is negative zero.

### 35.3 Operators
| Operators | Operand types | Result | Behaviour |
|---|---|---|---|
| `+ - * /` | the same float type | that type | IEEE 754, rounded to nearest even. **Never panics**: overflow gives ±infinity, `x / 0.0` gives ±infinity, and `0.0 / 0.0`, `inf - inf` and `0.0 * inf` give NaN |
| unary `-` | float | same | flips the sign, also of zeros and NaNs |
| `== != < <= > >=` | the same float type | `bool` | IEEE comparisons: NaN is unequal to everything, itself included, and is neither less nor greater; `-0.0 == 0.0` |
| `+= -= *= /=` | | | as `x = x op y` (§6) |

- Float arithmetic is the one arithmetic that does not panic on an unrepresentable result (OD-6 is about
  integers; ADR 0011 Q2).
- `%`, the bitwise operators and the shifts are not defined on floats (N0207).
- Floats cannot be `match` scrutinees or patterns (N0207, §15.2).
- **NaN bits are not portable.** Which NaN an operation produces is not specified: x86-64 and AArch64 differ in its
  sign (inferred from their default NaNs). A NaN compares, converts and prints alike whatever its bits; only `bits()`
  (§35.5) shows the difference.

### 35.4 Conversions
- **`as`** stays lossless (§7): it converts a value only to a type that holds every value of the source type exactly.
  For floats, these are:
  - `f32 as f64`;
  - `i8`, `i16`, `u8` and `u16` as `f32` or `f64`;
  - `i32` and `u32` as `f64`.

  Any other `as` from or to a float type is N0208.
- **`round<T>(e)`**: `e` of any integer or float type, `T` a float type. The result is `e` rounded to nearest (ties
  to even) in `T`. It is always defined: an `f64` too large for `f32` becomes ±infinity, and NaN stays NaN.
- **`truncate<T>(e)`** with `e` of a float type and `T` an integer type rounds toward zero. It **panics** with
  "float out of range" if `e` is NaN or ±infinity, or if the rounded value does not fit in `T`. (`truncate` between
  integer types is unchanged, §7.) A float `T` is N0207: use `round`.
- **`checkedTruncate<T>(e)`**: as `truncate`, but the result is `T?`, `null` where `truncate` would panic.
- **`saturatingTruncate<T>(e)`**: as `truncate`, but a value below `T`'s range gives its minimum and one above gives
  its maximum. NaN gives 0. It never panics.
- `checkedTruncate` and `saturatingTruncate` need a float or integer `e` (an integer `e` converts as in §7, ADR 0074
  §2.9) and an integer `T`, and `round` a float `T` (N0207 otherwise). All four take exactly one type argument
  (N0216).

### 35.5 Representation
- `f.bits()` is the IEEE representation of `f`: a `u32` for `f32`, a `u64` for `f64`. `f32.fromBits(u)` (`u: u32`) and
  `f64.fromBits(u)` (`u: u64`) make a float from a representation; every pattern is a value, some of them NaNs.
- The names `bits` and `fromBits` are reserved on float types, as the overflow methods are on integers (§6).

### 35.6 C and the interpreter
- `f32` and `f64` are C `float` and `double`. A float literal is emitted by its bits (`cee_f64_from_bits`), so its
  value never depends on the C compiler's decimal conversion.
- In a program that uses floats, `rt.h` requires `FLT_EVAL_METHOD == 0` (no wider evaluation) and IEEE formats
  (`FLT_RADIX == 2`, `FLT_MANT_DIG == 24`, `DBL_MANT_DIG == 53`), and disables contraction with
  `#pragma STDC FP_CONTRACT OFF` (clang) and `#pragma fp_contract(off)` (MSVC). The generated `main.c` asks for this
  with `#define CEE_FLOATS` when the program has a float local, parameter, result or constant. A program without
  floats needs none of it. That matters for kernels built with `-mgeneral-regs-only`: x86-64 then has no SSE, and
  `FLT_EVAL_METHOD` is not 0. gcc ignores the standard pragma, but does not contract under `-std=c11`,
  which CeeSafe's builds use. `ceesafec` also passes `-ffp-contract=off` to clang and gcc. Integrations that compile CeeSafe's
  C must not enable contraction or `-ffast-math` (c-backend.md §1).
- Conversions in C have no undefined behaviour:
  - `truncate` and its variants compare the value with the target's exact bounds before converting (C11 6.3.1.4);
  - `round<f32>` of an `f64` outside `f32`'s range gives the infinity directly, not through a C conversion
    (C11 6.3.1.5).
- The interpreter computes in CeeSafe's own `f32` and `f64` (`ceesafec`'s C `float` and `double`), which round the same way. Compiled and interpreted programs
  give the same results, NaN bits aside (§35.3).
- Not in G7 (ADR 0011 §3.8): `%`, a math library beyond §35.8, and other float formats. Parsing floats from text came
  with ADR 0071 (§16.6), the math library with ADR 0218 (§35.8; `x.truncatingRemainder(y)` is C's `fmod`, so `%`
  remains undefined on floats). Hexadecimal float literals are not in the language.

### 35.7 Printing (M11 G7b)
- `Console.write`, `Console.writeLine` and `String.appendNumber` accept `f32` and `f64` (and references to them).
- **The digits** are the shortest decimal that reads back as the same value. Reading back means rounding to nearest,
  ties to even, in the value's own type, so an `f32` prints with `f32`'s shortest digits: `0.1f32` prints as `0.1`.
  When several decimals of that length read back, the nearest to the value is printed, and on a tie the one with an
  even last digit.
- **The layout** is that of ECMAScript's Number::toString (ECMA-262 §6.1.6.1.20). Write the decimal as
  0.d1…dk × 10^n with no trailing zeros. Then:
  - if k ≤ n ≤ 21, the digits and n − k zeros: `100`, `100000000000000000000`;
  - if 0 < n ≤ 21, a point after n digits: `1.5`, `123456.789`;
  - if −6 < n ≤ 0, `0.`, then −n zeros, then the digits: `0.000001`;
  - otherwise one digit, a point and the rest if k > 1, `e`, the sign of n − 1 (`+` or `-`), and |n − 1|:
    `1e+21`, `1.5e-7`, `5e-324`.
- `NaN`, `Infinity` and `-Infinity`. Both zeros print as `0`, as in ECMAScript; `bits()` tells them apart.
- In C, the digits come from Schubfach (R. Giulietti, 2020; `runtime/hosted/ceesafe_rt_float.c`), with integer
  arithmetic only and a table of 617 powers of ten generated exactly. It differs from the paper's Java code in one
  place: a result may have one digit. Java needs at least two, so that code tries one digit fewer only from three
  digits on, and gives `4.9e-324`.

  The file is linked only into programs that print a float. The interpreter finds the same digits by an exact search
  over rationals instead (`src/interpreter/float_format.cee`).

### 35.8 Math methods (M11 G7c; ADR 0011 §5 Q5; ADR 0218)
| Method | Result | Behaviour |
|---|---|---|
| `x.sqrt()` | same type | the square root, correctly rounded (IEEE `squareRoot`). `(-0.0).sqrt()` is `-0.0`; a negative operand or NaN gives NaN |
| `x.abs()` | same type | `x` with its sign cleared, NaN included |
| `x.floor()`, `x.ceil()` | same type | the nearest integral value below or above (IEEE `roundToIntegralTowardNegative`/`Positive`). Integral values, infinities and NaN are unchanged, and a zero result keeps `x`'s sign: `(-0.5).ceil()` is `-0.0` |
| `x.min(y)`, `x.max(y)` | same type | IEEE 754-2019 `minimum`/`maximum`: NaN if either is NaN, and `-0.0` is below `0.0`. `y` is checked against `x`'s type, so a flexible literal takes it |
| `x.trunc()` | same type | the nearest integral value toward zero (IEEE `roundToIntegralTowardZero`; C's `trunc`) |
| `x.round()` | same type | the nearest integral value, halves away from zero (IEEE `roundToIntegralTiesToAway`; C's `round`): `2.5` gives `3.0`, `-0.5` gives `-0.0`, `0.49999999999999994` gives `0.0` |
| `x.roundEven()` | same type | the nearest integral value, halves to even (IEEE `roundToIntegralTiesToEven`; C's `rint` in the default rounding mode): `2.5` gives `2.0` |
| `x.copySign(y)` | same type | `x`'s magnitude with `y`'s sign bit, NaN included (IEEE `copySign`) |

For `trunc`, `round` and `roundEven`, as for `floor` and `ceil`: integral values, infinities and NaN are unchanged,
and a zero result keeps `x`'s sign.

**The C library's functions (ADR 0218).** Each of these is the platform C library's function of the name given, for
`f64`, or its `f` form (`expf` …) for `f32`; operands of two or three are checked against `x`'s type, as `min`'s are:

| Method | C | Method | C | Method | C |
|---|---|---|---|---|---|
| `x.exp()` | `exp` | `x.sin()` | `sin` | `x.sinh()` | `sinh` |
| `x.exp2()` | `exp2` | `x.cos()` | `cos` | `x.cosh()` | `cosh` |
| `x.expM1()` | `expm1` | `x.tan()` | `tan` | `x.tanh()` | `tanh` |
| `x.ln()` | `log` | `x.asin()` | `asin` | `x.asinh()` | `asinh` |
| `x.log2()` | `log2` | `x.acos()` | `acos` | `x.acosh()` | `acosh` |
| `x.log10()` | `log10` | `x.atan()` | `atan` | `x.atanh()` | `atanh` |
| `x.ln1p()` | `log1p` | `y.atan2(x)` | `atan2(y, x)` | `x.cbrt()` | `cbrt` |
| `x.pow(y)` | `pow` | `x.hypot(y)` | `hypot` | `x.logB()` | `logb` |
| `x.fma(y, z)` | `fma`: `x × y + z`, rounded once | `x.remainder(y)` | `remainder` (IEEE `remainder`) | `x.truncatingRemainder(y)` | `fmod` |
| `x.scaleB(n)` | `scalbn`: `x × 2ⁿ`, `n: i32` | | | | |

- **Results.** Whatever the platform's libm gives, NaN, infinities, signed zeros and domain errors included, which
  C11 Annex F specifies for a libm that follows it (glibc's, macOS's and FreeBSD's do; the Windows C runtime's
  mostly): `(-1.0).ln()` is NaN, `0.0.ln()` is `-Infinity`, `1000.0.exp()` is `Infinity`, `(-0.0).sin()` is `-0.0`,
  `0.0.atan2(-0.0)` is π. None panics, and `errno` is not part of the result. An inexact result's last bits are the
  libm's and may differ from one platform to another: `fma`, `remainder`, `truncatingRemainder`, `scaleB` and `logB`
  are exact, and the others are as accurate as the platform makes them (correctly rounded or within an ulp or two on
  those named).
- **Which libm (ADR 0248).** The system's, on the machine the program runs on, whatever C compiler built it: on
  Linux, macOS, FreeBSD, Android and iOS the system libm the program links; on Windows the system's C runtime,
  ucrtbase.dll, for every compiler (`cl`, which would otherwise copy its SDK's static UCRT into the program, clang,
  and MinGW-w64 gcc of either flavour), loaded from System32 at the first call; where it cannot be loaded (Windows 7
  or 8.1 without the UCRT update), the C library the program was linked with. So two builds of a program on one
  machine agree bit for bit, and agree with the system's own dynamically linked programs (Python's `math` …).
  Results may differ between systems and between versions of one system; a statically linked program of another
  language (sqlite.org's `sqlite3.exe`) carries its own copy and may differ in the last bit.
- **frexp.** `x.logB()` is `x`'s exponent as a float (`-Infinity` for a zero, `Infinity` for an infinity, NaN for
  NaN) and `x.scaleB(n)` scales by a power of two, so for a finite non-zero `x`,
  `x.scaleB(-truncate<i32>(x.logB()))` is the significand in [1, 2). C's `frexp` returns two values, which CeeSafe has
  no type for (ADR 0216).
- **In C** each is a call of `ceesafe_math_<C name>_f64`/`_f32` in `ceesafe_rt_math.c`, a runtime file of its own that
  calls the libm function and nothing more (on Windows through the pointer it resolved in ucrtbase.dll). Being a separate translation unit, it never sees a constant operand, so
  no C compiler evaluates a call at compile time or rewrites it (gcc folds `exp(2.0)` with MPFR; clang turns
  `pow(2.0, y)` into `exp2(y)`), and the result is the libm's at run time. A program links the file only if it calls
  one of them, and the link then adds `-lm`, except on Windows (tooling.md §8.3). With `--emit lib` the host links
  libm (c-backend.md §1).
- **In the interpreter** each calls the same libm function, from ceesafec (`src/interpreter/math.cee`), so a program
  prints the same under `run --interp` as its build does on the same machine. On Windows the interpreter's is the C
  library ceesafec was linked with, not yet ucrtbase.dll whatever built ceesafec (ADR 0248 §2.3): a ceesafec built by
  `cl` (the seed's and the releases') carries its SDK's static UCRT, which may differ from ucrtbase.dll in the last
  bit.
- **Hosted only.** With `--profile freestanding` a call of one is N0293: CosmoOS has no libm. `trunc`, `round`,
  `roundEven` and `copySign`, like the methods above them, are in every profile.

The rest:

- None of the methods of the first table panics, and none calls a C math library: CosmoOS has no libm.
  - `floor`, `ceil`, `trunc`, `round`, `roundEven`, `abs`, `copySign`, `min` and `max` are exact portable C over
    integers and bits in `rt.h`. On baseline x86-64 there is no instruction for `floor` or `ceil`; `roundsd` needs
    SSE4.1.
  - `sqrt` is the hardware square root, which is correctly rounded on both targets. It is reached through
    `__builtin_elementwise_sqrt` with clang and `__builtin_sqrt` with gcc, built with `-fno-math-errno` (ceesafec passes
    it), so it never sets `errno` or calls `sqrt`. MSVC uses its C runtime's `sqrt`.
- The interpreter uses CeeSafe's own methods of the same names, so it computes what compiled code does; `trunc`,
  `round` and `roundEven` it computes as `rt.h` does, from `floor` and `ceil`.
- The names of every method of this section, and `bits` and `fromBits`, are reserved on float types: an interface
  method of one of those names cannot be implemented for a float type (N0228). Wrong argument counts are N0209, and an
  operand of another type (`scaleB`'s of another than `i32`) N0205.

### 35.9 `--no-float` (M11 G7c; ADR 0011 §3.7)
- `ceesafec build --no-float` and `ceesafec check --no-float` reject every float type, float literal and `f32.fromBits`/
  `f64.fromBits` with N0297. Every float value starts at one of those, so nothing of the program computes with
  floats.
- It is meant for kernels and other code built without FP registers. CosmoOS's kernel builds pass it (`c4.py` to
  `c8.py`), and `check-fpregs.sh` remains the backstop. Floats in the generic freestanding profile are otherwise
  allowed (`profiles.md` §1).
- The libraries are not checked this way: lib/core's float parser (§16.6) is reached only through `parseFloat<f64>` or
  `parseFloat<f32>`, whose type argument the program writes and N0297 rejects, and a function nothing calls is not
  emitted (ADR 0071 §2.5).
- In the corpus, a line `// option: no-float` checks a file this way (testing.md §3).

Diagnostics: none new. Mismatched float types, and float literals where an integer is expected, are N0205.
A literal that overflows is N0206. Operators that are not defined on floats are N0207, and so are float match
scrutinees and wrong argument or target types of the conversions. A lossy `as` is N0208. Wrong type-argument counts
are N0216.

## 36. Function values and closures (M11 G8; ADR 0012)

### 36.1 Function types and values (G8a)
```ceesafe
fn double(x: i32) -> i32 => x * 2;
fn negate(x: i32) -> i32 => -x;

fn applyTwice(f: fn(i32) -> i32, x: i32) -> i32 => f(f(x));

fn main() {
    Console.writeLine(applyTwice(double, 5));       // 20
    let pick: fn(i32) -> i32 = if (true) negate else double;
    Console.writeLine(pick(3));                     // -3
    let id = identity<i64>;                         // a generic function, named with its type arguments
    Console.writeLine(id(7));
}

fn identity<T>(x: T) -> T => x;
```
- **The type** `fn(T1, …, Tn) -> R` (`fn(T1, …, Tn)` when `R` is `void`) is a plain function value: one code
  address. It is Copy, needs no drop, holds no loans (it is not scoped), and is not FFI-safe: C function pointers stay
  `extern "C" fn(…)` (§29.5). Two function types are the same type when their parameter and result types are.
- **Values.** The name of a package function is a value of its function type:
  - wherever a value can be (`let f = double;`), or where a function type is expected, which must then equal the
    function's;
  - a generic function is named with its type arguments (`identity<i64>`), giving that instance.

  Methods are not values: they are only named through their type or receiver. These functions are not values
  either, N0298 (a new code):
  - `extern` and `unsafe` functions, since a call through a value is safe;
  - functions with region parameters (§25), since their signatures can store an argument's loans in another
    argument, which a function type cannot say;
  - any function whose flows let one argument's loans be stored through another (§25.6: a `borrow mut` parameter
    that another parameter flows into, by a type parameter or a bound), for the same reason (ADR 0131 §2.10):
    `fn pushT<T>(out: borrow mut Vector<T>, v: T)` is no value as `pushT<StringView>`, nor as `pushT<T>` in generic
    code; `pushT<i32>` is one, since a `Vector<i32>` holds no loan. **A function type carries no flows between its
    arguments**: a call through a function value stores nothing through them, and gives its result the loans of
    every argument (§25.7 rule 5);
  - `main`.
- **Calls.** `f(args)`, with `f` a local, parameter or field of a function type, calls the function it holds. The
  arguments are checked against the parameter types as in any call (§8, §13.2). The call is safe. Its effects are
  the type's effect list (§36.3), else `sleep` and `alloc` (§32.1), as for a C function pointer.
- **References.** Parameter and result types may be references or other scoped types. A reference result needs
  exactly one reference (or scoped) parameter: a function type has no names to write a source list with (N0245,
  §13.5). The borrow checker gives a call's result the loans of every reference argument. That is sound for every
  function the value can hold, because such a function's result can only come from its parameters (no region
  parameters, above).
- **Not in G8a:** `==` on function values (N0207). Closures are §36.2, and effect lists on function types §36.3.
- **C.** A function type is a C function pointer typedef `ceeN_…` over the functions' C signatures. A value is the
  function's address, and a call is an indirect call.
- **Async functions** are values of the async function types, §36.1a, not of `fn(…)` types: a named async fn where a
  `fn(…)` type is expected is N0298.

### 36.1a Async function types: `async fn(…) -> R` (ADR 0375 §2.1)
```ceesafe
async fn double(n: u32) -> u32 { let _ = await Timer.sleep(1); return n * 2; }
async fn square(n: u32) -> u32 => n * n;

struct Step { run: async fn(u32) -> u32; }

async fn applyAll(steps: borrow Vector<Step>, n: u32) -> u32 {
    var value = n;
    for (step in steps) { value = await step.run(value); }   // a call through a value is a task
    return value;
}

fn main() {
    var steps = Vector<Step>.create();
    steps.push(Step { run: double })!;
    steps.push(Step { run: square })!;
    steps.push(Step { run: async (n) => n + 1 })!;            // a literal that captures nothing
    Console.writeLine(Async.run(applyAll(steps, 3)));         // 37
}
```
- **The type** `async fn(T1, …, Tn) -> R` is a plain async function value: like `fn(…) -> R` (§36.1) one code
  address, Copy, no drop, no loans, not FFI-safe. It may carry an effect list, `@effects(alloc) async fn(u32) -> R`
  (§36.3); without one, a call's task has `suspend` and `alloc`, as an async `dyn` method without one has (§37.3).
  Two async function types are the same type when their parameters, results and effect lists are; an `async fn` type
  and a `fn` type are never the same (N0205).
- **Values.**
  - A named async fn (a generic one with its type arguments, `echo<u32>`) is a value of its async function type,
    wherever a value can be, as a named function is (§36.1). N0298's other cases (§36.1) stay: `extern`, `unsafe`,
    region parameters, flows between arguments, `main`. Where a `fn(…)` type is expected it is N0298.
  - An `async (x, …) => body` literal that captures nothing is a value where an async function type is expected; its
    parameter and result types come from that type, and its body is an async body (§40.3). A sync literal where an
    async function type is expected is N0205. A literal that captures is §40.3's (an argument of `spawn`, `race`,
    `all`, `shield` or an `@effectsOf` parameter) or an owning async closure (§36.5a).
- **Calls.** `f(args)`, with `f` a local, parameter or field of an async function type (`this.handler(request)`), is
  a task (§40.1): it is awaited, run, spawned or given to `Async.boxed`, and **N0342** anywhere else, exactly as a
  call of a named async fn. Its effects are the type's.
- **Frames** (§40.6). The awaiter's waiting storage has room for the largest frame among the async functions
  converted to that type anywhere in the program, which is compiled whole, as for an async `dyn` method (§40.1, ADR
  0036 §3.6): async function types that differ only in their effect lists share that room. An await through a value
  that may reach the function awaiting is stacked (ADR 0056), and **N0343** stays where §40.1 keeps it.
  `--explain-frames` reports such an await as `the await through 'async fn(u32) -> u32'`, with the largest function.
- **Cancellation** (§40.7) of a task called through a value is that of the function's own task: its frame is dropped
  where it returns, and the value itself holds nothing to drop.
- **C** (c-backend.md §3a). A value is a pointer to the function's **descriptor**, `ceeDT_<m>`, one per async function
  converted to a value: its start adapter and its frame's size. An await through the value starts the callee in the
  awaiter's storage through the descriptor; the resume function is the frame's own, as for a `dyn` call.

### 36.2 Closures (G8b)
**A closure's statements are the enclosing function's, for loans** (ADR 0131). Its body is checked first, and what
it does with its captures is accounted where the closure is made:
- a call `g()` gives its result the loans the closure's environment holds, as a deep result (§25.6), and those of
  the call's arguments. `let g = () => s.get(); return g();` in `fn first<T, S: Source<T>>(s: S) -> T` returns what
  `s` holds and, `s` being captured by reference, a loan of `s`. It is refused in two places, because the closure's
  body and the function it is written in are checked apart, the body first, and each reports what it finds:
  - **N0245 at `s.get()`, in the closure's body.** The body is checked as a function whose hidden first parameter
    is the closure's environment, and the environment is no source of the closure's result (a closure's type has no
    names to write a source list with, §36.1). So a result that may hold a loan (of a scoped type, or of a type
    that mentions a type parameter without a `Send` bound, §25.7 rule 5) and is made from a capture is N0245
    there, whatever the enclosing function does with the closure, and even if it never calls it;
  - **N0244 at `return g();`, in `first`.** The call's result holds a loan of `s`, a local of `first`, and `first`
    returns it.

  Neither is reported when the result's type holds no loan (`T: Send`);
- a closure whose body stores what it captures through one of its captures (`() => into.keep(v)`, `() =>
  out.push(v)`, `() => { into.text = v; }`, `() => { into = Holder { text: v }; }`, an inner closure that does) is a
  store, where the closure is made, through that capture, of the loans of the captures whose values the body may
  store there (ADR 0210): N0272 there if `into` is a `borrow mut` parameter and `v` a view of a local, exactly as the
  statement written inline. A capture the body only reads, counts in or passes on is not stored:
  `() => { out.n += 1; return this.dispatch(mut ctx); }` stores `this` through `ctx` and nothing through or from
  `out`. Which captures a stored value may come from is found by the body's statements, and errs on the side of more:
  a local that a statement writes, or could write through, may hold what any place the statement reads holds; where
  that cannot be followed, it is every other capture, as it was for every store before. Whether the closure is called does not matter.
  A closure's own parameter stored through a capture is N0272 in its body, as before.

```ceesafe
fn countIf(values: Slice<i32>, keep: borrow fn(i32) -> bool) -> i32 {
    var n = 0;
    for (v in values) { if (keep(v)) { n += 1; } }
    return n;
}

fn forEach(values: Slice<i32>, visit: borrow mut fn(i32)) {
    for (v in values) { visit(v); }
}

fn main() {
    let values = [3, 8, 1, 9, 4];
    let limit = 4;
    Console.writeLine(countIf(values[..], (v) => v > limit));     // 2: captures `limit`
    var total = 0;
    forEach(values[..], (v) => { total += v; });                   // changes `total`: a borrow mut fn
    Console.writeLine(total);                                       // 25
    let twice = (x: i32) => x * 2;                                  // captures nothing: a plain fn(i32) -> i32
    Console.writeLine(twice(21));
}
```
- **Literals** (grammar.md §2): `(x: i32, y) => expression` or `(x) => { statements }`, with `()` for none. A `(` … `)` followed
  by `=>` is a closure; a parenthesised expression cannot be followed by `=>`. A **trailing block** (ADR 0356) is the
  literal `() => { statements }` written after a call, its last argument: `f(x) { … }`, or `f { … }` when it is the
  only one. Its parameter must take a closure or function without parameters (or be a `@builder` one, §36.6):
  otherwise N0370. `move` and `async` literals are written in the parentheses. The body is a block or an expression,
  which extends as far right as an expression can (as for branches, §15.3).
- **Parameter types** are written, or taken from an expected function or closure type. The **result type** is the
  expected type's, else the expression body's type, else, for a block, its first `return`'s type (ADR 0380): every
  other `return` must have it (N0205), and a block that returns no value is `void`. A first `return Ok(x)` takes its
  error type from the block's first `?` on a `Result` before it (`let a = query(n)?; return Ok(a + 1);` is a
  `Result<i32, E>` with `query`'s `E`); without one it is N0260. This is the rule of a thread's body (§38.2), of an
  `async move` child (§40.4) and of a closure matched in generic inference (§20.2). A parameter without a type and
  without an expected type is N0236.
- **Captures.** The body may name the enclosing function's locals and parameters, `this` included, also from nested
  closures. Each one named is *captured by reference*:
  - **mutably** if the body assigns to it or to a place rooted at it, passes it as `mut`, borrows it mutably, calls
    a `borrow mut this` method or mutating collection method on it, or, for a `borrow mut` variable or field, uses it
    where a `borrow mut` is expected, which reborrows it (§13.3): `() => grow(s)` with `s: borrow mut String` captures
    `s` mutably, so the closure holds a mutable loan on the string while it is live;
  - **shared** otherwise.
  - **Field-precise** (M13 G5): a captured struct local that the body reaches only through its fields (`s.width`,
    `s.items[s.next]`), never whole, is captured as one reference per field it names, so the closure borrows those
    fields and the enclosing code may use the others. A nested closure that captures the local field by field names
    those fields in the closure around it, which captures them in turn and builds the inner environment from its own
    (ADR 0423): `hold(mut app.shown) { twice { app.count += 1; } }` lends `app.count` and `app.shown`, not `app` twice.
    A nested closure that captures the local whole makes it whole. The mode (shared or mutable) is
    still decided per local. A local behind a reference (`this`) is captured whole.
- **Types.**
  - A literal that captures nothing is a plain function value, `fn(…) -> R` (§36.1).
  - One that captures is a **closure**: `borrow fn(…) -> R` if every capture is shared, `borrow mut fn(…) -> R` if any is
    mutable.
  - A closure type is a reference (§13): `borrow fn` is Copy, and `borrow mut fn` is unique and reborrowed at each
    call. Both are scoped, and allowed where references are (§13.1, §25): parameters, `let` locals, fields of aggregates
    with region parameters (`borrow(r) fn(…)`), and elements of scoped collections.
  - In source, `borrow fn(…)` always means a closure type: a reference to a plain function value cannot be written.
- **Loans.** A closure's value carries the loans of its captures, shared or mutable, and a loan of its *environment*.
  The environment is a hidden local of the block that contains the literal, holding references to the captures.
  So, by the rules that already apply to references (B1–B5, `lifetimes.md`):
  - a captured variable cannot be changed, moved or ended while a closure that captures it is live;
  - nothing else may use a mutably captured one then;
  - a closure cannot be used after its block, nor returned from its function (N0243, N0244).
- **Conversions.**
  - Where a closure type is expected, a plain function value converts to it (an adapter closure). For a named
    function the adapter calls it directly; for any other value it holds a copy and calls through it.
  - A `borrow fn` converts to a `borrow mut fn`: calling a shared closure changes nothing.
  - A `borrow mut fn` where a `borrow fn` is expected is N0299 (a new code): a shared copy could call it while it is
    changing what it captures. So is a capturing closure where a plain `fn` is expected.
- **Calls** `f(args)` are as for function values (§36.1): safe, with the effects of the type's effect list (§36.3), else `sleep` and `alloc`.
  A call reborrows the closure, and a call of a closure that the function made applies what its body stores (§25.7
  rule 7, ADR 0471): `let f = () => { s.append("…")!; join(Two { a: borrow mut keep, b: s.view() }); }; f(); f();`
  is N0241 at the second call, since the first keeps a view of `s` in `keep` and the second would change `s`. Such a
  closure cannot be given on (N0298): a function that takes a `borrow mut fn()` may call it twice, and its type does
  not say what a call keeps. A closure that stores only a view it captured, or whose captures are all shared, can.
- **In the body**, `return` returns from the closure. `break` and `continue` cannot leave it (N0214, as outside a loop).
  `?` propagates from the closure, whose result type must allow it (N0261). A captured value cannot be moved out:
  the body reaches it through a reference (N0251).
- **C.** The environment is a struct `ceeE_…` whose first member is the code pointer, followed by one pointer per
  capture. The closure's value is a pointer to that first member (C11 6.7.2.1p15). The body is a `static` function
  taking `const void *env` first. A call is `(*f)(f, args…)`. The code pointer's member is `f_0code`, and a
  field-precise capture's `f_0<local>__<field>`: the digit, which starts no identifier, keeps them apart from a
  captured local's `f_<local>`, whatever its name.

### 36.3 Effect lists on function and closure types (G8b′; ADR 0012 §3.7)
```ceesafe
extern "C" { @effects() fn spin_lock(l: *mut spinlock_t); @effects() fn spin_unlock(l: *mut spinlock_t); }

@context(atomic)
fn countUnderLock(lock: *mut spinlock_t, values: Slice<i32>, keep: borrow @effects() fn(i32) -> bool) -> i32 {
    unsafe { spin_lock(lock); }
    var n = 0;
    for (v in values) { if (keep(v)) { n += 1; } }    // allowed: `keep` neither sleeps nor allocates
    unsafe { spin_unlock(lock); }
    return n;
}

fn isEven(v: i32) -> bool => v % 2 == 0;
fn noisy(v: i32) -> bool { Console.writeLine(v); return true; }

fn demo(lock: *mut spinlock_t, values: Slice<i32>) {
    let limit = 4;
    let quiet: @effects() fn(i32) -> bool = isEven;    // checked: `isEven` has no effects
    countUnderLock(lock, values, (v) => v > limit);    // the literal's body is held to @effects()
    countUnderLock(lock, values, noisy);               // N0295: 'noisy' may sleep: it does console I/O
}
```
- **Syntax** (grammar.md §2): `@effects(e, …)` written immediately before `fn` in a function type, with each `e`
  `sleep`, `alloc` or `suspend` as in §32.2: `@effects() fn(i32) -> bool`, and for closures `borrow @effects() fn(i32)` and
  `borrow mut @effects(alloc) fn(i32)`. Only `@neverPanics`, below, may stand beside it (N0290), and only `fn` or
  `extern "C" fn` may follow it (a syntax error otherwise): a C function pointer type's list is §29.5's (ADR 0181).
- **The type.** The effect list is part of a function or closure type: `@effects() fn(i32)` and `fn(i32)` are different
  types. A type without a list may have `sleep` and `alloc`, so `fn(i32)` is the same type as
  `@effects(sleep, alloc) fn(i32)`. It never has `suspend`: only an async closure's call suspends, and that is a task
  (§40.3), not an effect of a sync call. A list may name `suspend`: an `@effectsOf` parameter of such a type takes an
  async closure (§32.5).
  Everything else (Copy, scoped, loans, C representation) is as in §36.1 and §36.2.
- **Calls** through a value of such a type have the type's effects (§32.1). Without a list, that is `sleep` and `alloc`.
  Through an async function type or a `dyn async fn` without a list it is `suspend` and `alloc` (§36.1a, ADR 0375).
- **Values.** Every value of a type with an effect list has at most those effects:
  - a **named function** used where such a type is expected (§36.1) is checked after effect inference: its inferred
    effects must be among the list (N0295, reported where it is named, with the chain of calls);
  - a **closure literal** used where such a type is expected has the list as its body's upper bound, as `@effects` is
    on a function (§32.2; N0295 in the body). So does the adapter closure of a plain function value (§36.2);
  - otherwise a value converts only to a type whose list includes its own: `@effects() fn(i32)` converts to
    `@effects(alloc) fn(i32)` and to `fn(i32)`, and `borrow @effects() fn(i32)` to `borrow fn(i32)` (with the kind
    conversions of §36.2). The reverse is N0299: a value whose effects are not known to be in the list.
- **Inference does not narrow types.** A named function or closure literal with no expected type gets the type
  without a list, whatever its effects: `let f = isEven;` is a `fn(i32) -> bool`, which cannot be passed where an
  `@effects() fn(i32) -> bool` is expected. Write the type (`let f: @effects() fn(i32) -> bool = isEven;`).
- **`@neverPanics`** (§32.6, ADR 0439 §2.6) before `fn`, beside a list or without one, says that no call through a value
  of the type may panic: `@neverPanics fn(u32) -> u32`, `borrow @neverPanics @effects() fn(u8)`,
  `Box<dyn @neverPanics fn()>`, `@neverPanics extern "C" fn(i32) -> i32`. It is part of the type as a list is, and it is no
  effect: `@effects()` says nothing about panics, and a type without `@neverPanics` may panic.
  - A **named function** given where such a type is expected is held to it there (N0374), as a call of it in a
    `@neverPanics` function would be. One whose `@effectsOf` parameter has a type without `@neverPanics` may panic: a caller
    through the type does not know what the function calls.
  - A **closure literal** given there is held to it in its body (N0374).
  - Any other value converts from the type with `@neverPanics` to the same type without it, never the reverse (N0299),
    where lists convert. Two `dyn fn` types convert neither way, as with lists: write a closure that calls the value.
  - In generic code each of the two is looked at again in every instance, for what its type arguments bring. The error
    is where the program made the instance.
  - It takes no arguments (N0290): a value is held to it, or it has a claim of its own (`@neverPanics(trusted) fn f`).
- **C.** The list changes nothing in C, nor does `@neverPanics`: the typedefs of two types that differ only in them name
  the same C type, so a conversion between them needs no cast.

### 36.4 Library methods taking closures (G8c; ADR 0012 §3.9)
```ceesafe
fn main() {
    var values = [5, 3, 9, 1, 4];
    values[..].sortBy((a, b) => a - b);                    // 1 3 4 5 9
    var total = 0;
    values[..].forEach((v) => { total += v; });            // 22
    Console.writeLine(values[..].any((v) => v > 8));       // true
    Console.writeLine(values[..].all((v) => v % 2 == 1));  // false
    var names = Vector<String>.create();
    // … push some names …
    names.sortBy((a, b) => a.view().length as i32 - b.view().length as i32);   // move-type elements: fine
    names.retain((n) => n.view().length > 3);
}
```
- **Methods.** Each takes a closure (§36.2); a plain function value converts to one, so `s.sortBy(compare)` works.
  The closure's parameters are references to the elements, so the element type may be any type, Copy or not:

| Method | Receiver | Closure type | Result |
|---|---|---|---|
| `s.sortBy(cmp)` | `SliceMut<T>`, or a vector (lending its elements mutably) | `borrow mut fn(borrow T, borrow T) -> i32` | `void` |
| `s.sortStableBy(cmp)` (ADR 0225) | as `sortBy` | as `sortBy` | `void` |
| `s.forEach(visit)` | `Slice<T>` (a `SliceMut<T>` coerces), or a vector | `borrow mut fn(borrow T)` | `void` |
| `s.any(test)`, `s.all(test)` | as `forEach` | `borrow mut fn(borrow T) -> bool` | `bool` |
| `s.partitionPoint(test)` (ADR 0104) | as `forEach` | `borrow mut fn(borrow T) -> bool` | `usize` |
| `v.retain(keep)` | a `Vector<T, A>` (a mutable place) | `borrow mut fn(borrow T) -> bool` | `void` |

  The closure types are `borrow mut fn`, so a closure that changes what it captures may be passed, and so may a
  shared one (§36.2). A slicing expression `a[lo..hi]` is a receiver as for `fill` (§16.5): `a[..].sortBy(cmp)`.
- **`sortBy`** orders the elements so that `cmp(borrow s[i], borrow s[i + 1]) <= 0` for each `i`, when `cmp` is a
  consistent total order: negative for "less", zero for "equal", positive for "greater".
  - It is **not stable**: equal elements may end in any order. The order chosen is a deterministic function of the
    input and of `cmp`'s results.
  - It allocates nothing, calls `cmp` O(n log n) times in the worst case, and uses O(log n) stack: an introsort
    (ADR 0057): quicksort with a median-of-three pivot and a partition without a branch on `cmp`'s result; the
    elements equal to an earlier pivot set aside in one pass; insertion sort below 17 elements; heapsort past a
    depth of 2·log₂ n. A slice that is one ascending run from the start is left as it is, and one strictly
    descending run is reversed, after at most n − 1 calls of `cmp`.
  - If `cmp` is not a consistent order, or changes what it captures, the elements end in some order: they are
    still a permutation of the input, and nothing panics or misbehaves.
- **`sortStableBy`** (ADR 0225) orders the elements as `sortBy` does, and is **stable**: elements for which `cmp`
  returns zero keep the order they had. With an inconsistent `cmp` it behaves as `sortBy` does.
  - It allocates nothing, calls `cmp` O(n log n) times, makes O(n log² n) swaps and uses O(1) stack beyond a fixed
    frame: insertion sort of blocks of 20 elements, then the blocks merged pairwise, bottom up, by SymMerge (Kim and
    Kutzner), which merges in place with binary searches and rotations. It is slower than `sortBy` on long inputs,
    which is why `sortBy` stays the unstable introsort.
- **`partitionPoint`** (ADR 0104) is a binary search. For a slice **partitioned** by `test` (every element for which
  it returns `true` comes before every element for which it returns `false`) it returns the index of the first
  element for which `test` is false: the length if there is none, 0 for an empty slice. So for a slice sorted by a
  key, `s.partitionPoint((e) => e.key < k)` is where `k` is or would be inserted, and `(e) => e.key <= k` the index
  after the last `k`.
  - It calls `test` at most ⌈log₂ n⌉ + 1 times, on elements chosen by the length and the earlier results, allocates
    nothing, and never panics. On a slice that is not partitioned, or with a `test` that changes what it captures,
    the result is some index of the slice or its length.
  - The number of steps depends on the length alone, so the loop's own branch does not wait for `test`'s results.
    Written by hand as a loop that ends when two bounds meet, the same search took 16 ns where this takes 9 (2,000
    elements, random keys; ADR 0104).
- **`forEach`** calls `visit` on each element in index order. **`any`** calls `test` in index order until it returns
  `true` (then `true`; `false` for an empty slice), and **`all`** until it returns `false` (then `false`; `true` for
  an empty slice).
- **`retain`** calls `keep` once on each element in index order. It keeps the elements for which it returned `true`,
  in their order, and destroys the others after the last call. The vector's capacity is unchanged.
- **Loans.** The receiver is evaluated first and lent for the whole call (mutably for `sortBy`, `swap` and `retain`),
  so the closure cannot capture it: `v.retain((x) => x < v.length)` is N0241, as for any other conflicting loan.
- **Effects.** The methods are `@effectsOf` their closure (§32.5): a call has the closure's effects, plus `retain`'s
  destruction of the elements it removes. So `s.sortBy((a, b) => a - b)` may be used in `@context(atomic)` and
  `@context(irq)` code, and `s.sortBy(compare)` may too if `compare` neither sleeps nor allocates.
- **Implementation.** The methods are CeeSafe code in `lib/core/slices.cee`: static functions of the generic structs
  `SliceAlgorithms<T>` and `VectorAlgorithms<T, A>`, which the method calls name (so `SliceAlgorithms<i32>.sortBy(s,
  cmp)` is the same call). They use only safe CeeSafe and `swap` (§16.5).

### 36.4a Iterator chains (ADR 0264)
```ceesafe
let long = names.iter().filter((s) => s.length > 2).map((s) => s.length).collect()?;
let total = levels.values().sum();
let parts = Chain.of(text.split(",")).map((p) => p.length).collect()?;
```
- **Chains.** lib/core's `Chain<T, I: Iterator<T>>` (`lib/core/chains.cee`) holds an iterator of `T` and implements
  `Iterator<T>`, so `for (x in chain)` works. It is lazy: values are computed when a consumer or a `for` asks.
- **Where one starts.** `s.iter()` on a slice, an array or a vector: `Chain<borrow T, SliceItems<T>>`, the elements
  lent in index order. `s.values()`: `Chain<T, SliceValues<T>>`, the elements copied, for a Copy `T` (else N0205,
  which names `iter()`). `Chain.of(it)`: any iterator. A slicing expression is a receiver as for `any`: `a[1..].iter()`.
  They are `SliceIteration<T>.iter(s)` and `SliceValueIteration<T>.values(s)`; the chain borrows the slice.
- **Adapters**, each a method that consumes the chain and returns another: `map(f)` (`borrow(r) fn(T) -> U`, `U` from
  `f`), `take(n)`, `skip(n)`, `enumerate()` (`Indexed<T>`, fields `index: usize` and `value: T`), `zip(other)` (any
  `Iterator<U>`; `Paired<T, U>`, fields `first` and `second`; ends with the shorter); and, for a Copy `T`, `filter(p)`,
  `takeWhile(p)` and `skipWhile(p)` (`borrow(r) fn(T) -> bool`). An adapter's closure is borrowed for the region `r`
  of the chain it returns, so a chain lives where its closures do.
- **Consumers**: `collect()` (`Result<Vector<T>, AllocError>`; a `T` where a failure stops the program, §17.7),
  `count()` (`usize`), `fold(init, f)` (`A: Send`, `borrow mut fn(A, T) -> A`), `forEach(f)`; and, for a Copy `T`,
  `any(p)`, `all(p)` (stopping at the first value that decides), `find(p)` (`T?`) and `position(p)` (`usize?`).
- **Numbers** (ADR 0269). lib/core's `Number<T>` (`zero()`, `plus(other)`, `less(other)`) is implemented for the
  integer and float types, and a program may implement it for its own. On a chain of a `T: Number<T> + Copy`:
  `sum()` (`T`, the values added left to right from `T.zero()`, which is the sum of an empty chain; an integer
  overflow panics, as `+` does), `min()` and `max()` (`T?`, the first of equal values, null when empty; a float NaN is
  less than nothing). A `fold` that starts from an integer literal takes the literal's type (§20.2): `fold(0, …)` is
  an `i32` accumulator, so another type is written `fold(0usize, …)`.
- **Copy values.** The adapters and consumers that test a value give or keep it afterwards, so they take the value
  itself and need `T: Copy` (a lent element, a number). On a chain of another type they are N0268.
- **Not provided**: `copied()` (an impl cannot name
  `Chain<borrow T, I>`, N0267; `values()`, or `map((x) => *x)`); the adapters as default methods of `Iterator<T>`
  (an interface method could not declare a region until ADR 0427, §25.1).
- **Cost.** A chain's closures are called through its stages' fields, which closure specialisation reaches when they
  are known where the chain is made (optimisations.md §5.1, ADR 0267): the calls are direct, and a chain whose
  closures are the work takes 1.2 times the loop in ADR 0267's measurement (3.3 times before it).
- **N0200** on a slice or a vector for a chain's method (`[1, 2, 3].map(f)`) says to start one with `iter()` or
  `values()`.

### 36.5 Owning closures: `move` literals and `dyn fn` (M13 G3; ADR 0015 §3.6)
```ceesafe
fn adder(n: u64) -> Box<dyn fn(u64) -> u64> {
    return Box.create(move (x: u64) => x + n)!;      // n is moved (here, copied) into the closure
}

fn counter() -> Box<dyn mut fn() -> u64> {
    var count: u64 = 0;
    return Box.create(move () => { count += 1; return count; })!;
}

fn main() {
    let add2 = adder(2);
    Console.writeLine(add2(3));                      // 5
    var next = counter();
    next();
    Console.writeLine(next());                       // 2
    var names = Vector<String>.create();
    names.push(String.create())!;
    let size: Box<dyn fn() -> usize> = Box.create(move () => names.length)!; // a closure owning the vector: Box<dyn fn() -> usize>
    Console.writeLine(size());                       // 1
}
```
- **Types.** `dyn fn(T…) -> R` and `dyn mut fn(T…) -> R` (with an optional effect list, `dyn @effects() fn(…)`) are
  `dyn` types (§37): unsized, so they appear only behind a reference or in a box. `Box<dyn fn(T…) -> R, A>` is an
  **owning closure**: a move type that needs drop, which may be returned, stored in fields and collections, and
  outlive the function that made it. `borrow fn(…)` (§36.2) is unchanged and is not written `borrow dyn fn`.
- **Move literals.** `move (x: T, …) => body` is a closure literal that captures **by move**: each local it names is
  moved into the closure when the literal is evaluated, or copied if its type is Copy. Afterwards the local is moved
  out (§14.3), as after any move. The parameter rules, `return`, `break` and `?` are those of §36.2.
- **Where.** A move literal may only be the value argument of `Box.create(…)` or `Box.createIn(a, …)` whose expected
  result is a `Box<dyn fn…, A>` or a `Box<dyn mut fn…, A>`. Its parameter and result types come from that type.
  Anywhere else it is **N0333** (its own type is unnamed; OD-9a).
  - The call's expected type gives that box in two ways. Under `?` or `!` with an expected `Box<dyn fn…, A>` (§17.4),
    the call is checked as a `Result<Box<dyn fn…, A>, AllocError>`, and `e?`'s or `e!`'s box coerces to it. Where the
    call itself is expected to be a `Result<Box<dyn fn…, A>, AllocError>` (a `let`'s type, an argument, a returned
    value, a field), the call **has that type**: `Ok` holds the box coerced to the `dyn fn` type, as `?` would give
    it, and `Err` the AllocError. So a function whose error type is another reports running out of memory itself:
    `let made: Result<Box<dyn fn(u32) -> u32>, AllocError> = Box.create(move (n) => n + extra);` and then
    `made.mapErr((e) => RouteError.OutOfMemory)?`, a `match` or `made.ok() ?? …`.
  - Only an expected type reaches the call: the receiver of a method (`Box.create(move …).mapErr(f)?`), a `match`'s
    scrutinee and a `let` without a type have none, so the literal there is N0333. The `Err` type must be
    AllocError, as `Box.create` reports (N0205 otherwise).
- **Captures.** A move literal may not capture a scoped value (§19.1): a reference, a view, a slice, a closure, or a
  value with region parameters. That is **N0332**: the box would outlive the loan.
- **Mutation.** A body that assigns to a capture, borrows it mutably or calls a mutating method on it changes the
  closure's own copy. It makes the literal a `dyn mut fn`: where a `dyn fn` is expected, that is N0299. A captured
  value cannot be moved out of a boxed body (N0251, which names the captured variable): it belongs to the closure,
  which may be called again. There is no closure type that is called once; the literals below are the ones known to
  run once. A capture of a Copy type that the body changes, where the function reads the variable after the literal,
  is warning **N0403** (ADR 0113): the closure changed its copy, and the read sees the old value.
- **Run-once environments** (ADR 0074 §2.3, ADR 0112). An `async move` child (§40.4, §40.5) and the literal of
  `Thread.spawn(move () => …)` (§38.2) and of `Async.blocking(move () => …)` (§40.4, ADR 0379) run their body at
  most once, so the body may move each capture out, once: `s.spawn(async move () => await serve(stream))`,
  `Thread.spawn(move () => text)`, `Async.blocking(move () => connection.close())`. A second move is N0250, and
  a capture whose type has a drop block cannot be partly moved (N0252). The body drops, as it returns, the captures it
  did not move, as a function drops its locals (§14.5): one that may or may not have been moved has a drop flag. A
  cancelled body returns along a normal path (§40.6), so it drops them there too; a child that never starts drops its
  whole environment at once. A field-precise capture (§36.2) is a reference and is never movable.
- **Calls.** `f(args)` where `f` is a place of type `Box<dyn fn…>`, `borrow dyn fn…`, or a reference to such a box,
  calls the closure. A `dyn mut fn` needs mutable access: a `var` box, or a `borrow mut`, else N0248. A call has the
  effects of the type's effect list, else `sleep` and `alloc` (§36.3).
- **Drop.** Dropping the box destroys the captured values, in capture order, then frees the box.
- **Representation.** The closure's environment, a struct of the captured values after the code pointer, is the box's
  contents. The box is a `dyn` pair (§37.4) whose table has one entry, the body.

Diagnostics: N0332 (a scoped capture), N0333 (a move literal outside `Box.create`).

### 36.5a Owning async closures: `Box<dyn async fn(…) -> R>` (ADR 0375 §2.2)
```ceesafe
fn greeter(greeting: String) -> Box<dyn async fn(u32) -> usize> {
    return Box.create(async move (n: u32) => {
        let _ = await Timer.sleep(1);
        return greeting.length + n as usize;         // the closure owns `greeting`
    })!;
}

fn counter() -> Box<dyn async mut fn() -> u64> {
    var count: u64 = 0;
    return Box.create(async move () => { count += 1; return count; })!;
}

async fn twice(
    greet: borrow Box<dyn async fn(u32) -> usize>,
    next: borrow mut Box<dyn async mut fn() -> u64>,
) -> usize {
    let a = await greet(1);
    let b = await greet(2);
    let _ = await next();
    return a + b + await next() as usize;
}

fn main() {
    let greet = greeter(String.from("hello")!);
    var next = counter();
    Console.writeLine(Async.run(twice(greet, mut next)));   // 15
}
```
- **Types.** `dyn async fn(T…) -> R` and `dyn async mut fn(T…) -> R`, with an optional effect list (`dyn async
  @effects(alloc) fn(…)`) and `+ Send`, `+ Share` as for any `dyn` type (§37, §38.4). Like `dyn fn` (§36.5) they are
  unsized: in a `Box<…, A>` (an **owning async closure**) or behind a reference. `dyn async` names only function
  types (N0100 otherwise).
- **Literals.** `async move (x, …) => body` is accepted as the value argument of `Box.create(…)` or
  `Box.createIn(a, …)` whose expected result is such a box, as a `move` literal is for `dyn fn` (§36.5), under `?` or
  `!` or where the call is expected to be a `Result<Box<dyn async fn…, A>, AllocError>`, which it then is; its
  parameter and result types come from that type. A sync `move` literal where a `dyn async fn` box is expected, or an `async
  move` literal where a `dyn fn` box is, is N0205; elsewhere an `async move` literal that is not a run-once child
  (§36.5) is **N0333**. It captures by move, may not capture a scoped value (**N0332**), and its body is an async
  body: it may await and forbids `sleep`.
- **It may run again.** Unlike an `async move` child, the body may be called any number of times, so a capture may
  not be moved out of it (**N0251**, §36.5). A body that changes a capture makes it a `dyn async mut fn`: where a `dyn
  async fn` is expected, that is **N0299**.
- **Calls.** `f(args)` on a place of such a box, or of a `borrow dyn async fn`, is a task (§40.1): awaited, run,
  spawned or given to `Async.boxed`, else **N0342**. While the task runs it borrows the box: shared for `dyn async fn`
  (two tasks may run one closure at once, and with `+ Share` on two workers), mutably for `dyn async mut fn` (a `var`
  box or a `borrow mut`, N0248; a second call while the first is live is N0241). The arguments are lent to the task's
  frame as for any async call. The effects are the type's list, else `suspend` and `alloc`.
- **Frames** as in §36.1a, over the bodies coerced to that `dyn async fn` type anywhere in the program (with or
  without `+ Send`/`+ Share`, and `mut` or not, one family). Each body is one instance, like an impl's method. A
  body's frame holds a pointer to the environment, not a copy: the environment stays in the box, which the call
  borrows.
- **Cancellation.** A cancelled call drops its frame (its locals and its own temporaries) as it returns, and not the
  closure: the captures stay in the box for the next call.
- **Drop.** Dropping the box drops the captures, in capture order, then frees it, whether the closure ran, ran many
  times, or never ran.
- **Representation.** The box is a `dyn` pair whose table has one entry, the body's start function with its frame's
  size (ADR 0036 §3.6), and the drop glue, size and alignment of the environment; the environment is the box's
  contents.

### 36.6 Builder blocks (ADR 0357)
```ceesafe
@builder(draw)
struct Frame { lines: u32; }

struct Mark {
    n: u32;
    fn draw(this, f: borrow mut Frame) { f.lines += this.n; }
}

fn mark(n: u32) -> Mark => Mark { n: n };

struct Group<region r> {
    content: borrow mut(r) fn(borrow mut Frame);
    fn draw(this, f: borrow mut Frame) { (this.content)(mut f); }
}

fn group<region r>(content: borrow mut(r) @builder fn(borrow mut Frame)) -> Group<r> => Group { content: content };

@builder fn page(show: bool, f: borrow mut Frame) {
    mark(1);                                    // f.lines += 1: `mark(1).draw(mut f);`
    if (show) { mark(2); }
    group { mark(3); f.lines += 10; }           // the block's parameter is named `f` too (below)
    let _ = mark(4);                            // kept, not drawn
}
```
- **Targets.** `@builder(m)` on a struct makes it a builder target, whose values are drawn with the method `m`.
- **Builder bodies.** A function or method marked `@builder` is one: its target is its one parameter `borrow mut T`
  with `T` a builder target, and it returns nothing (N0371 otherwise). A closure literal given for a parameter whose
  type is written `@builder fn(borrow mut T)` (behind any reference, `borrow mut(r) @builder fn(…)`) is one: its target
  is its one parameter. `@builder` there changes how the literal is checked, not the type: `@builder fn(X)` is
  `fn(X)`. Only a function's or method's parameter type may say it (N0371).
- **The rewrite.** In a builder body with target `t` of type `borrow mut T…`, `T` marked `@builder(m)`, an expression
  statement whose value is not `void` is drawn: `e;` is `e.m(mut t);`, checked as that call (N0372 if `e`'s type has
  no such method, or its `m` returns a value). It applies at any depth of the body's blocks (`if`, `else`, `match`
  arms, `for`, `while`, `loop`, `unsafe`), not in a nested closure that is not itself a builder body, nor to a
  `defer`'s statement. A `void` call, a `let`, an assignment and `let _ = e;` are as anywhere. In a builder body a
  struct literal is a statement too (a component, `Row { name: n };`), which N0225 refuses elsewhere. The value's
  temporaries live to the end of the statement, so a value may borrow what it shows.
- **The target's name** (ADR 0357 §2.3). A trailing block given for a builder parameter writes no parameter: it is
  named as the target of the builder body around it (`f` above), the one closure parameter that may have the name of
  a local in scope (N0203 is not reported). The outer target is lent to the call that draws the value while the block
  runs, so it could not be used there anyway. Outside a builder body the parameter has no name a program can write.
- **A view not drawn.** Outside a builder body, a statement whose value has the drawing method of a builder target
  (`m(this, …: borrow mut T…)`, `T` marked `@builder(m)`) is warning N0410.
- **Loans.** A container that keeps its content closure (`Group<r>`, or one whose closure takes a target with a
  region, `Stack<r, f>` with `content: borrow mut(r) fn(borrow mut Frame<f>)`) lends the target's region (§25.6), so
  drawing it does not store the closure's loans into the target.
- **C.** Nothing new: the rewrite makes ordinary calls.

## 37. Dynamic dispatch: `dyn` (M13 G2; ADR 0015)
```ceesafe
interface Shape {
    fn area(borrow this) -> u64;
    fn grow(borrow mut this, by: u64);
}

struct Square { side: u64; }
impl Shape for Square {
    fn area(borrow this) -> u64 => this.side * this.side;
    fn grow(borrow mut this, by: u64) { this.side += by; }
}

struct Rect { w: u64; h: u64; }
impl Shape for Rect {
    fn area(borrow this) -> u64 => this.w * this.h;
    fn grow(borrow mut this, by: u64) { this.w += by; }
}

fn total(shapes: borrow Vector<Box<dyn Shape>>) -> u64 {
    var t: u64 = 0;
    for (s in shapes) { t += s.area(); }          // a call through the table
    return t;
}

fn main() {
    var shapes = Vector<Box<dyn Shape>>.create();
    shapes.push(Box.create(Square { side: 3 })!)!; // Box<Square> coerces to Box<dyn Shape>
    shapes.push(Box.create(Rect { w: 2, h: 5 })!)!;
    Console.writeLine(total(shapes));              // 19
    var sq = Square { side: 1 };
    let r: borrow mut dyn Shape = borrow mut sq;   // a reference coerces too
    r.grow(2);
    Console.writeLine(sq.side);                    // 3
}
```

### 37.1 The type `dyn I`
- For an interface instantiation `I` (§21: `Shape`, `Comparable<i32>`), **`dyn I`** is the type of "a value of some
  type that implements `I`". Its size is not known, so, like `[T]` (§16), it is **unsized**: it appears only behind
  a pointer.
  - `borrow dyn I` and `borrow mut dyn I` are references (§13). They are scoped, follow every reference rule, and
    `borrow dyn I` is Copy.
  - `Box<dyn I, A>` (and `Box<dyn I>` for `SystemHeap`) owns its value (§18.2). It is a move type that needs drop.
  - Anywhere else, `dyn I` is **N0330**: a local, parameter or result of type `dyn I`, a field, an array or vector
    element, an optional, a type argument (`Vector<dyn I>`; `Vector<Box<dyn I>>` is fine), or an element of a slice
    type.
- **Dyn-compatible interfaces** (amended by ADR 0086 §2.3). `dyn I` is **N0331**, naming the member, if a method of
  `I` takes `this` by value, has no receiver (a static function), has type or const parameters of its own (§20.5),
  has region parameters of its own, or names `Self` outside its receiver, or if `I` has region parameters, an
  associated type or a constant, or requires `Copy`; and the same for each of its supertraits (§21.1, ADR 0427). Defaults do not matter: a default is in the table like any method. The
  rule keeps `T = dyn I` sound (`dyn I` implements `I` for bounds, §37.2): generic code may call `T.create(…)`,
  which no table answers, and every member it lets through is a method with a reference receiver, which the table
  holds. A generic interface is checked once its type arguments are given. An async method does not make an
  interface incompatible (§40.1, ADR 0036).
- `dyn` is a keyword in types only (grammar.md §2). `dyn I` binds tighter than `borrow`, so `borrow dyn I` is a
  reference to a `dyn I`.

### 37.2 Coercions
- A value converts to a `dyn` type only where that type is **expected**: an annotated `let`, an argument, a field
  initialiser, a `return`, or an argument of a collection method such as `push`. Inference never invents a `dyn`
  type.
  - `borrow T` → `borrow dyn I`, and `borrow mut T` → `borrow mut dyn I` (or `borrow dyn I`). A `borrow mut T`
    variable or field converts through a reborrow, as every use of a `borrow mut` does (§13.3): it stays usable
    after the reborrow ends, and is frozen while it lives (B4). Where `borrow dyn I` is expected, that reborrow is a
    shared one, of a `borrow mut dyn I` too: a field `f: borrow mut(r) dyn I` can be lent so behind a `borrow this`,
    and its methods that take `borrow this` called;
  - `Box<T, A>` → `Box<dyn I, A>`: a move of the box, with no new allocation. The allocator type must be the same.
- `T` must implement `I` (§21.1), else **N0268**, as for an unsatisfied bound.
- A `borrow mut T` does not become a `borrow mut dyn I` where a method of `T` for `I` keeps, through what `this`
  refers to, a view of what `this` holds or refers to (a store that lends its holder, §25.7 rule 7; ADR 0471 §2.3):
  **N0298**. A caller of the `dyn` cannot know what a call keeps, and its next call could change it. Such a `T` is
  called on its own type, where the second call is checked (N0241), or lent as a `borrow dyn I`.
- **Scoped `T` behind a reference** (ADR 0064 §3.2, OD-10a). A type with region parameters that implements `I`
  (§25.3), such as `View<r>`, coerces to `borrow dyn I` and `borrow mut dyn I`. The `dyn` reference carries the loan
  of the reference it came from. As for any `borrow(a) View<r>`, `r` outlives `a`, so the referent's loans outlive
  the `dyn` reference, and borrowing the value keeps its loans alive (B4). No region is written on the `dyn` type.
  Other scoped types (references, closures, views, slices) are not `dyn` (they implement no interface), and
  `Box<dyn I>` takes no scoped `T` (**N0246**, at the `Box<T>` itself, §18.2): a box owns its value, and its type keeps no region.
- `T` must be a sized type: a struct, an enum, or a built-in type such as `i32`. A `dyn I` does not coerce to another
  `dyn` type, and there is no conversion back to `T` (no downcasting; OD-10b).
- **`dyn I` implements `I`** (ADR 0064 §3.1). For bounds, `dyn I` (and `dyn I + Send`) implements its own
  interface, with the same type arguments: each method calls through the value's table. So a generic
  `fn layout<M: Metrics>(m: borrow M)` takes a `borrow dyn Metrics` as well as a `borrow Fixed`, with `M = dyn Metrics`.
  `dyn I` is unsized, so it may be a type argument only where the generic holds it behind a reference or a box:
  - A function instance whose parameters, locals or result hold a `dyn` value by value is N0222 at the use, with the
    reason.
  - A user struct or enum instantiated with `dyn I` (`ByRef<dyn I>`, written or inferred) is N0330 if it holds the
    value by value (`struct Wrap<T> { inner: T }`).

### 37.3 Calls
- `x.m(args)`, where `x` is a `borrow dyn I`, a `borrow mut dyn I`, a `Box<dyn I, A>`, or a place of one of these
  types, calls the method `m` of `I` through the value's table. The method is that of `T`'s `impl I for T`.
- The receiver rules are those of a reference to `T` (§13, §21.1):
  - a `borrow this` method may be called through any of the three;
  - a `borrow mut this` method needs mutable access: a `borrow mut dyn I`, or a mutable place of `Box<dyn I, A>`.
    Through a `borrow dyn I` it is N0248, as for any value behind a shared reference.
- Only `I`'s methods can be called. `T`'s other methods and fields are not visible through `dyn I` (N0234).
- **Async methods** (§40.1, ADR 0036). For an async method, `x.m(args)` is a task (N0342 unless awaited, run or
  boxed): `await x.m(args)` has the method's result type, as through `T: I`. The receiver and the arguments are lent
  to the callee's frame until it returns.
  `dyn async fn(…)` and `dyn async mut fn(…)` are the owning async closures' types (§36.5a, ADR 0375): a `dyn` type
  of one async method, called as `f(args)`.
- **Effects** (§32). An interface method may carry an effect list, which bounds every `impl` of it:

  ```ceesafe
  interface Visitor {
      @effects() fn visit(borrow mut this, value: u64);
  }
  ```

  An `impl` method whose effects exceed its interface's list is N0295, reported at the `impl` method. A call through
  `dyn I` has the effects of `I`'s list, or `sleep` and `alloc` without one, as for a closure without a list (§36.3);
  an async method without one has `suspend` and `alloc`, since an async body cannot sleep (ADR 0036).
  A call on a generic `T: I` is unchanged: it has the effects of the instantiated method (§21.2).
- **`@neverPanics`** (§32.6, ADR 0439 §2.6). An interface method may have it, without arguments (N0290). It then holds
  every `impl`'s method of that name, which need not repeat it, and the method's default: an operation of one that may
  panic is N0374 there. An impl's method may claim it (`@neverPanics(trusted)`). A call through `dyn I` cannot panic then,
  and may without it. For a generic impl, and a default an impl takes, what the type arguments bring is looked at in
  every instance, whose error is where the program made it.
- **A type's own method that an impl adopts** (§21.1) is held to the interface's effect list and to its `@neverPanics` as
  an impl's method is, by what it does: it need not declare them. What breaks one is reported at the impl (**N0295**,
  **N0374**).
- **Drop.** Dropping a `Box<dyn I, A>` destroys its value with `T`'s drop glue, then frees it with `A`.

### 37.4 Representation (c-backend.md §2)
- A `borrow dyn I`, a `borrow mut dyn I` and a `Box<dyn I, A>` with a zero-sized `A` are each two words:
  `{ data, vt }`. `data` points at the value, and `vt` points at the table for (`T`, `I`). A slot holds `T`'s
  method for the slot's interface (`I`, or the supertrait that declares it), whatever other interface or instance gives
  `T` a method of the same name (§21.4, ADR 0229, ADR 0448).
- The table is a `static const` struct per pair (`T`, `I`) that a coercion names. It holds the drop glue, the value's
  size and alignment (for a user allocator's `deallocate`), then one function per method of `I`, in declaration
  order. Each function is a generated adapter taking `void *` as its receiver, so no function is called through a
  pointer of another type. An async method's entry starts `T`'s method in the frame of a call through the table, and
  the table also holds the size of that frame for `T` (§40.6, c-backend.md §3a).
- `dyn I` values have no address identity beyond `data`. Two `borrow dyn I` values are not comparable (N0207).

Diagnostics: N0330 (`dyn I` not behind a pointer), N0331 (an interface that is not dyn-compatible).

## 38. Threads (M13 G4; ADR 0016)
```ceesafe
struct Counter { n: u64; }

fn main() {
    let counter = Arc<Mutex<Counter>>.create(Mutex<Counter>.create(Counter { n: 0 })!)!;
    var workers = Vector<Thread<u64>>.create();
    for (i in 0..4u64) {
        let mine = counter.clone();                    // another owner, moved into the thread
        workers.push(Thread.spawn(move () => {
            var guard = mine.get().lock();
            let data = guard.data();
            data.n += i + 1;
            return i * 10;
        })!)!;
    }
    var total: u64 = 0;
    loop {
        match (workers.pop()) {
            Some(t) => { total += t.join(); }
            null => { break; }
        }
    }
    Console.writeLine(total);                          // 60
    var guard = counter.get().lock();
    Console.writeLine(guard.data().n);                 // 10
}
```
- Static functions of the library's generic types take their type arguments, as for any generic struct (§20.2):
  `Arc<Mutex<Counter>>.create(…)`.

### 38.1 `Send` and `Share`
- Two properties of types, **inferred** and never declared by user code (v1), which may also be used as bounds, like
  `Copy` (§21.2): `<T: Send>`, `<T: Send + Share>`.
- **`Send`**: a value may be moved to another thread. It holds for:
  - integers, floats and `bool`;
  - structs and enums whose fields and payloads are all `Send`, and arrays of a `Send` element;
  - `Box<T>`, `Vector<T>`, `String`, `SlotMap<T>`, `StableVector<T>` and `Handle<T>`, with `T: Send` and the system
    heap (or `FailingAllocator`);
  - `File`, `TcpListener`, `TcpStream`;
  - `Box<dyn I + Send>` and `Box<dyn fn(…) -> R + Send>`, and with `+ Share` (§38.4);
  - the library's thread-safe types (§38.3): `Arc<T>`, `Mutex<T>`, the atomics.
- It fails for:
  - references, slices, views and every other scoped type (§19.1), a scoped `@threadSafe` type included (§38.3):
    no type that may hold a loan is Send, which §25.7 rule 5 relies on;
  - closures (`borrow fn`), function values aside (`fn(…)` and `extern "C" fn(…)` are `Send`, and `Share`: a code
    address, the same in every thread; ADR 0091 §2.1);
  - raw pointers and imported C types;
  - a box or collection with a user allocator;
  - regions and pools;
  - `Thread<T>` (§38.2);
  - `Box<dyn I>` and `Box<dyn fn…>` without `+ Send`.
- **`Share`**: shared references to a value may be used from several threads at once. It holds for a `Send` type
  that does not own, through any path of fields, payloads, elements or box contents, a value that changes through a
  shared reference (ReachesSharedChange):
  - a `StableVector<T, A>`, whose `push` takes `borrow this` (§24.2);
  - a `RawCell<T>` (§41.1), so every cell (`Cell<T>`, `RefCell<T>`) and every type holding one (ADR 0084 §2.2);
  - a `dyn` box, `Box<dyn I + Send>` or `Box<dyn fn… + Send>`: what it holds is not known, and may be such a value
    (a `dyn … + Share` box is not, §38.4: the walk stops there);
  - a type parameter without a `Share` bound.

  The walk stops at the library's thread-safe types (§38.3), which are `Share` by design: `Mutex<StableVector<T>>` is
  `Share`. `Thread<T>` is not `Send`, so not `Share`. (Until 2026-11-09, every `Send` type was `Share`, which let two
  threads push to one shared `StableVector`, or share a `dyn` box, in safe code: a data race. ADR 0084 added the
  cells.) A type that holds a cell is still `Send` when its contents are: a cell may move to another thread, not be
  used from two at once.
- Inference is structural and recursive. A recursive type is `Send` unless a path through it reaches a type that is
  not. Generic code knows only its bounds: a `T` is `Send` only under a `T: Send` bound.

### 38.2 Spawning and joining
- **`Thread.spawn(move () => body)`** starts a thread that runs the move literal's body (§36.5) and returns
  `Result<Thread<T>, SpawnError>`, where `T` is the body's result type: an expression body's type, and for a block
  the type of its first `return` with a value (`void` if it has none), unless a `Thread<T>` is expected. Every other
  `return` of the block is checked against that type, and so is a `?` or a `return` without a value written before
  it, once it is known (N0261, N0215). The first `return`'s value is checked with no expected type, as an expression
  body is: `Ok(v)` or `Err(e)` alone there is N0260. `SpawnError` is the enum
  `SpawnError.Resources` (the thread or its closure could not be allocated).
  - The literal takes no parameters. Its captures must be `Send` (**N0334**), and so must `T` (**N0334**).
  - `Thread.spawn` also takes a `Box<dyn mut fn() -> T + Send>` (§38.3); any other argument that is not a move
    literal, a `Box<dyn fn() -> T + Send>` among them, is **N0333**.
  - A move literal is allowed here as well as in `Box.create` (amending §36.5).
  - The thread calls the literal's body once, so it is a run-once environment (§36.5, ADR 0112): the body may move a
    capture out, as in `Thread.spawn(move () => text)`, whose thread gives the string back through `join`. The body
    drops the captures it did not move as it returns, on the new thread; if the thread cannot be started, `spawn`
    drops them all. A boxed closure passed to `spawn` is an ordinary owning closure, and moves nothing out (N0251).
  - A capture that holds a loan is **N0332**, as for any move literal: the thread could outlive it.
- **`Thread<T>`** is a move type that needs drop. `t.join()` consumes it, waits for the thread to finish, and
  returns its `T`. Dropping a `Thread<T>` that was not joined waits for it and destroys its result. There are no
  detached threads: every thread a program starts has ended before `main` returns, except a service thread (below).
- **Service threads** (ADR 0182). `Thread.service(name, move () => body)` starts a thread that runs for the process:
  an event loop that library code starts when it is first needed, with nowhere to keep a handle and nothing to wait
  for at exit. `name` is a `StringView` naming the thread to debuggers and the system's tools (its first 15 bytes, where
  the system names threads: Linux, macOS, Windows 10 and later). The literal is checked as `spawn`'s, with a `void`
  body: no parameters, captures `Send` (N0334) and owned (a capture that holds a loan is N0332, as it could outlive
  it), a move literal (N0333). The result is `Result<void, SpawnError>`: there is no `Thread<T>`, so it is never
  joined. `main` returning ends the process with the thread wherever it is; the captures it still holds are not
  dropped, as nothing of the process is. A body that returns drops what it did not move and frees its environment,
  on its own thread. This is the one exception to "no detached threads", and named so where it is written.
- **`t.isFinished()`** (ADR 0222 §2.3) borrows a `Thread<T>`: `true` once the thread's body has returned, so a
  `join()` after it does not wait. It never waits. A server keeps its client threads in a vector and joins the
  finished ones (`clients.swapRemove(k).join()`) now and then. In the interpreter it only answers: a thread runs
  there when the caller waits, so a loop that polls must wait between polls (`Thread.sleep`).
- **`Thread.sleep(ms: u64)`** (ADR 0222 §2.1; lib/std's `ThreadServices.sleep`, hosted): the calling thread waits at
  least `ms` milliseconds (`nanosleep`, resumed for the time left after a signal; `Sleep` on Windows); 0 returns at
  once. A task waits with `await Timer.sleep(ms)` instead. In the interpreter it is a wait on the virtual clock
  (§40.8): other threads run, and when every thread waits, the clock moves to the earliest deadline.
- **`Thread.cpuCount() -> u32`** (ADR 0237 §2.1; lib/std's `ThreadServices.cpuCount`, hosted): how many CPUs the process
  may run on, at least 1: on Linux those of its affinity mask (`taskset`, a container's cpuset), elsewhere the online
  ones. A CPU-time quota does not count. The interpreter answers 1. It has no effect (§32).
- A panic in any thread aborts the process (OD-5).
- **Effects** (§32): `spawn` and `service` have `sleep` and `alloc`. `join`, dropping a `Thread<T>`, and
  `Thread.sleep` have `sleep`; `isFinished` has none.

### 38.3 Shared state (library types: `lib/std/sync.cee`, and the atomics in `lib/core/atomics.cee`)
- **`Arc<T: Share>`**: shared ownership.
  - `Arc.create(v)` returns `Result<Arc<T>, AllocError>`. `a.clone()` returns another owner of the same value, and
    `a.get()` returns a `borrow T` (shared only).
  - `a.getMut()` (ADR 0224) returns `(borrow mut T)?`: the value, lent exclusively for as long as `a` is, when `a`
    is its only owner (the count is 1), and `null` otherwise. It takes `borrow mut this`, so no other owner can be
    made from `a` meanwhile, and `Arc` has no weak references, so a count of 1 stays 1 for the loan. The count is
    read sequentially consistently, after every earlier owner's drop. Values that several owners change are put in
    a `Mutex`: `Arc<Mutex<T>>`.
  - The count is atomic. The last owner's drop destroys the value and frees it.
- **`Mutex<T: Send>`**: mutual exclusion.
  - `Mutex.create(v)` returns `Result<Mutex<T>, AllocError>`; the platform lock is allocated.
  - `m.lock()` waits for the lock and returns a `MutexGuard<T>`, scoped to `m` like C7's guards. Its `data()` lends
    `borrow mut T`, and its drop unlocks. The data is held in a `RawCell<T>` (§41.1), since the guard changes it while
    the mutex is shared. `T: Send` already refuses every loan-holding `T`, so N0351 cannot arise there.
  - **Poisoning** (ADR 0175 §2.6). A mutex that an isolated task held when it trapped (§40.10) is poisoned:
    `lock()` and `tryLock()` on it panic (`PanicKind.Poisoned`), since the data may break its invariant.
    `m.recover()` and `m.tryRecover()` take the lock whether or not it is poisoned; the guard's `poisoned()` says
    which, and its `heal()` clears the mark. `AsyncMutex` has the same (`lock`, `recover`, `poisoned`, `heal`).
    `OnceLock`'s initialiser runs in a critical section: a panic in it ends the process.
  - `m.tryLock()` (ADR 0112) is `MutexGuard<T>?`: the guard if no thread holds the lock, else null, at once. It
    never waits, so it has no effect and async code may call it. The thread that holds the lock gets null too: the
    lock is not recursive.
  - A guard unlocks where it is dropped: at the end of its block, or earlier where it is moved away, as by
    `let _ = guard;` (§14.3).

  - `lock` has the `sleep` effect.
- **Atomics**: `AtomicU32`, `AtomicU64`, `AtomicUSize` and `AtomicBool`, in every profile (ADR 0026). Each operation
  is a static inline function of the runtime header, so it compiles to the machine's atomic instructions.
  - `create(v)`, then `load()`, `store(v)`, `swap(v)` and `compareExchange(expected, new)` (returns
    `Result<T, T>`, `Err` with the current value).
  - The integer types also have `fetchAdd(v)` and `fetchSub(v)`, which wrap, and (ADR 0041) `fetchOr(v)` and
    `fetchAnd(v)`; each returns the value before the change.
  - **Layout.** `AtomicU32` and `AtomicU64` are laid out exactly as `u32` and `u64` (size and alignment, checked by
    `_Static_assert` in every unit), and `AtomicUSize` as `usize`; so an atomic may be a field of a `@repr(C)` or
    imported struct, as its integer member (§28.5, §31.1; ADR 0041). `AtomicBool` is a `u32`.
  - Every operation takes `borrow this`, is sequentially consistent, and has no effect.
  - **With an ordering** (ADR 0021): `loadWith(o: LoadOrdering)`, `storeWith(v, o: StoreOrdering)`, and
    `swapWith`, `compareExchangeWith`, `fetchAddWith`, `fetchSubWith`, `fetchOrWith`, `fetchAndWith` taking
    `o: Ordering` (`AtomicBool` has the first four). The enums are `LoadOrdering { Relaxed, Acquire, SequentiallyConsistent }`, `StoreOrdering { Relaxed, Release,
    SequentiallyConsistent }` and `Ordering { Relaxed, Acquire, Release, AcquireRelease, SequentiallyConsistent }`, with
    C11's meanings (C11 §7.17.3). A load cannot be given release ordering, nor a store acquire, which C11 leaves
    undefined. A compare-exchange that fails orders as a load: `AcquireRelease` as `Acquire`, `Release` as `Relaxed`.
  - An ordering changes which values an operation may observe, never whether two accesses race: every access is
    still atomic, so T1–T3 are unchanged. A too-weak ordering is a logic error that neither the interpreter (which runs
    one thread at a time, a sequentially consistent execution) nor ThreadSanitizer can find.
- **`OnceLock<T: Send + Share>`** (ADR 0096): `OnceCell` (§41.4) for a value that threads share, with the same
  members. It is written at most once through a shared reference and lent as `borrow T` from then on: an index or
  a cache built on first use.
  - `getOrInit(init)` and `tryInit(init)` run the initialiser of an empty cell under one lock for the process
    (`ceesafe_mutex_once_lock`, c-backend.md §6); a thread that arrives meanwhile waits and then reads the value. The
    lock is recursive, so an initialiser may fill another `OnceLock`; initialisers of different cells do not run at
    the same time. They and `set` have the `sleep` effect, so an `async fn` cannot call them (N0295, §40.1).
  - A full cell is read with one atomic load and no lock; `get` has no effect.
  - An initialiser that asks its own cell panics: "cell initialised recursively".
  - It holds no lock of its own, so `create()` does not allocate and cannot fail.
  - Not a static's initialiser yet: its storage is a `T?`, and an optional is not a static initialiser (§39.4).
- These types are `Send` and `Share` by the library's declaration (`@threadSafe`, accepted only in the library's
  own files). Their `unsafe` internals are argued in `ownership.md` T1–T3.

### 38.4 `dyn … + Send`
- `dyn I + Send` and `dyn fn(…) -> R + Send` (and with `mut`) are `dyn` types (§37, §36.5) whose boxes are `Send`,
  but not `Share` (§38.1): a box may move to another thread, not be read from two at once. A
  coercion to one needs `T: Send`, which for a move literal means `Send` captures (N0334). A `dyn … + Send` converts to
  the same `dyn` type without `+ Send` (the same value: they share their C representation and tables), never the
  other way. `Thread.spawn(f)` with `f: Box<dyn mut fn() -> T + Send>` runs a closure made elsewhere.
- **`dyn … + Share`** (ADR 0084 §2.5): `dyn I + Share` and `dyn fn(…) -> R + Share` (and with `mut`) are `dyn` types
  whose boxes are `Send` and `Share`; `+ Share` implies `+ Send`, as `Share` implies `Send`, and `+ Send + Share` is
  the same type. A coercion to one needs `T: Share` (N0334 otherwise: a value holding a cell, §41, or a closure
  capturing one, cannot become one). ReachesSharedChange stops at such a box, so `Arc<Box<dyn I + Share>>` is allowed
  and both `Thread.both` children may read one. It converts to `dyn I + Send` and to `dyn I` (the same value and
  tables), never the other way.


### 38.5 Profiles
- Threads, `Arc` and `Mutex` are in the **hosted profile**: hosts with pthreads or Win32 threads, and CosmoOS
  userland over `cosmo_thread_*` and `cosmo_mutex_*` (`profiles.md`). In a freestanding build their names are
  N0293. The kernel uses lib/kernel's locks (ADR 0025). The atomics and their orderings are in `lib/core`, in every
  profile (ADR 0026). A thread's stack is at least 512 KiB on every host (c-backend.md §4.3, ADR 0436).
- `lib/std/` is the hosted library: compiled into hosted packages only. Like `lib/core` (§29.2), a package may shadow
  its names, and only what a program uses is emitted.

### 38.6 Fork-join: `Thread.both` (OD-25; ADR 0018)
- **`Thread.both(a, b)`** runs `a` on a new thread and `b` on the calling thread, waits until both have finished, and
  returns `void`. It is in the hosted profile, with `Thread` (§38.5).
  - Each argument is a closure literal with no parameters and a `void` result (§36.2), or a function value of type
    `fn()` (§36.1). A closure that is not a literal (a variable or a parameter of type `borrow fn()`) is refused
    (**N0334**): its captures cannot be seen, and the rule below is about them.
  - Results travel through captures: `Thread.both(() => { low = sum(halves.left); }, () => { high = sum(halves.right); });`
- **Captures.** `a` runs on another thread while `b` runs on this one, so each capture of either closure must be safe
  to use from another thread at the same time:
  - a capture used **shared** needs a **`Share`** type, where, for this rule only, `borrow T`, `Slice<T>` and
    `StringView` are `Share` when `T` is, and an optional of one of these when it is (cee-proxy's F22);
  - a capture used **mutably** needs a **`Send`** type, where, for this rule only, `borrow mut T` and `SliceMut<T>`
    are `Send` when `T` is, and an optional of one of these;
  - a captured closure is refused;
  - otherwise **N0334**, naming the capture and its type.
  These extended rules apply here only: outside `Thread.both` references are neither `Send` nor `Share` (§38.1).
- **Loans.** Both closures are arguments of one call, so both, and every loan they carry, are live for the whole call
  (§36.2): the borrow checker refuses captures of one value by both where either changes it (B-rules, N0241), and
  nothing either captures can be changed, moved or ended until `both` returns.
- **No failure.** If the new thread cannot be started (its runtime record cannot be allocated, or the platform
  refuses), `both` runs `a` and then `b` on the calling thread. The result is the same either way, so `both` returns
  `void` and a program cannot tell whether `a` ran in parallel.
- A panic in either closure aborts the process (OD-5).
- **Effects** (§32): `sleep` and `alloc`.

Diagnostics: N0334 (a value that is not `Send` where one must cross to another thread; for `Thread.both`, a capture
that may not be used from two threads at once, or an argument that is not a literal or a function value).

## 39. Static items (M14 K1; ADR 0024)

```ceesafe
static OPENED: AtomicU64 = AtomicU64.constant(0);
static NAME: StringView = "ceesafe";

fn openOne() -> u64 => OPENED.fetchAdd(1) + 1;
fn opened() -> borrow(static) AtomicU64 => borrow OPENED;

static mut BOOT_FLAGS: u32 = 0;

/// Safety: called once on the boot CPU, before anything else reads BOOT_FLAGS.
unsafe fn setBootFlags(flags: u32) { BOOT_FLAGS = flags; }
```

### 39.1 The item
- `static NAME: T = e;` and `static mut NAME: T = e;` at package level, with an optional visibility, like `const`
  (§10). The type is required. A static is never generic, and a function cannot declare one (N0337).
- A static is one value for the life of the program, at a fixed address. It is never dropped: a `T` with a `drop` is
  allowed, and its drop never runs.

### 39.2 `static`
- `T` must be `Share` (§38.1), because every thread may use a static (N0337). Views of static string data are the
  one exception, since they cannot change and outlive everything: `T` may be `StringView`, and in a `static` (not a
  `static mut`) also `[StringView; N]`, whose initialiser is an array of string literals or constant views (ADR 0066).
  Such a table is a place, so unlike a constant table (§10) it is sliced and borrowed where it is named:
  `static LEVELS: [StringView; 3] = ["Low", "Medium", "High"];` then `f(LEVELS[..])`. A lib/core `CStr` (§22.3)
  initialised by a `c"…"` is static string data too (ADR 0087 §2.4), and so is a `Slice<u8>` in a `static` initialised
  by `embed` (§10.1), by a constant view's `.bytes()` (§10) or by a constant holding one, and, in a `static`, an array
  of them (`static FILES: [Slice<u8>; 2] = [embed("a.bin"), embed("b.bin")];`).
- **Read-only C objects** (ADR 0091 §2.2). `T` may also be a C-object type, which is not `Share`: an imported C
  struct (§31), a raw pointer, or an array of these or of `extern "C" fn` values (which are `Share` themselves,
  §38.1). Such a static is C's `const` object: a system-call table, an operations table, the record that points at
  one. It cannot change and it outlives everything, as static string data does. It is emitted `const` (`static
  const` when it is not exported, §39.6), so a header that declares it without `const` does not compile against it.
  A type with an atomic member, directly, embedded or in an element, is refused (N0337): an atomic exists to be
  changed, and such an object is a `static mut` (§39.3). A pointer in a read-only object may point at a `static
  mut`: the pointer is constant, what it points at is not. Following a raw pointer read from one is an unsafe
  operation, as always.
- **Scalar data** (ADR 0098). A plain `static` of an integer, a float, a `bool`, a `CChar`, or an array of these is
  emitted `const` too (`static const` when it is not exported, §39.6): nothing writes it, so it belongs in read-only
  data, as C's `static const` table does.
- `NAME` in an expression denotes the place `*S`, where `S` is a reference to the static of type `borrow(static) T`.
  `static` is the built-in region of §25.1, which outlives everything. So a static is used exactly as a value behind
  a shared reference is:
  - it can be read when `T` is `Copy`, borrowed (`borrow NAME`, `borrow NAME.field`), and its methods taking
    `borrow this` called;
  - it cannot be assigned or moved, and nothing reached through it can be changed (§13.2: N0211, N0248; a move out of
    it is N0251, as for any place behind a reference);
  - a reference to it, or to anything in it, has the `static` region. It may be returned from a function whose return
    type names `static` (`borrow(static) T`, §13.5), stored, and sent to another thread.
- Mutation goes through `T`'s own synchronisation: an atomic's operations, a lock's guard.

### 39.3 `static mut`
- `T` need not be `Share`.
- `NAME` denotes the place `*S` with `S: borrow(static) mut T`, so it can be read, assigned, borrowed mutably and moved
  out of as such a place can.
- **Every use is an unsafe operation** (§27.3), N0280 outside an unsafe context. The unsafe code's `/// Safety:`
  comment must argue what the checker cannot. Two uses give two references that may alias, and two threads may race
  on it (`unsafe.md` U3).
- **What may be written** (ADR 0067). `S` refers to memory that outlives every borrow, so a value written to it, or
  into it, may carry no loan: N0272 otherwise. Static data carries none: a string literal, a constant view, or a
  view read from another static, and a call's result whose type names only `static` (§25.6, ADR 0068). A view of a
  local or of a parameter is rejected. The unsafe block makes the use unsafe; it does not lift this rule.
- **C objects** (ADR 0042). `T` may be an imported C type (§31), or hold one: a device, a protocol's ops table. C
  code reaches it through the addresses CeeSafe gives it and writes it, which is why it is a `static mut`. A C object
  that nothing writes is a plain `static` (§39.2, read-only C objects). Its initialiser is C's (§39.4).

### 39.4 Static initialisers
`e` is evaluated at compile time to a C constant initialiser. It must be a **static initialiser** (N0338 otherwise):
- a constant expression of an integer, `bool` or float type (§10), or a constant's name;
- `"…".ptr as *T`, a string literal's address, for a C string (`"name\0".ptr as *CChar`; §28);
- a string literal, as a `StringView`, or a constant concatenation of constant views (`PREFIX + "name"`, §10; ADR
  0087 §2.7), as a `StringView` or, with a `c"…"` right operand, a `CStr`;
- `embed(path)` as a `Slice<u8>`, `embedText(path)` as a `StringView` (§10.1), and a constant view's `.bytes()` as a
  `Slice<u8>` (§10);
- a struct literal (§12) whose fields are static initialisers. Private fields may be given only where §12 allows it:
  inside the struct's own functions, so inside its `@constant` constructors (below);
- an **array literal by index** (ADR 0091 §2.3), `[i: e, j: f]`, where the static's type gives the array's length:
  a table indexed by a number, each entry beside its number, as C's designated initialisers write one.

  ```ceesafe
  static TABLE: [extern "C" fn(*mut syscall_args) -> i64; SYS_COUNT] = [SYS_exit: sys_exit, SYS_write: sys_write];
  ```

  Each index is a constant expression of an integer type, not negative and below the length, and no index is given
  twice; the indexes may come in any order. An element that is not named is zero: 0, `false`, a null pointer or C
  function pointer, or an imported C struct with every member zero. An element of any other type must be named,
  since CeeSafe has no zero for it. A literal is by index throughout or not at all (a mixed one is a syntax
  error). Each failure is N0338, and so is the form anywhere but a static's initialiser. The checker replaces it
  with the array literal of every element, so the rest of this section, and the C emitted, are an array
  literal's;
- an array literal or repeat (`[e; N]`) of static initialisers. In a static's type and initialiser the elements may
  be of a non-Copy type with no `drop` block, such as atomics (ADR 0075 §2.15): a static is never moved out of or
  destroyed, and `[e; N]` there evaluates `e` N times at compile time, so `static SLOTS: [AtomicU64; 4] =
  [AtomicU64.constant(0); 4];` is a table of shared counters, `SLOTS[i].fetchAdd(1)`. ADR 0198 makes this the rule
  everywhere (§16.1, §16.2). A library's static is emitted in C only where compiled code uses it;
- a call of a `@constant` function whose arguments are static initialisers;
- an optional's `null` (ADR 0211 §2.1): a null pointer, or the tag 0. `Some(e)` and any other enum value are not;
- `Vector<T>.empty()`, `Vector<T>.create()`, `String.create()` (ADR 0211 §2.2): an empty vector or string owns no
  memory, and `empty` is `create` under the name that reads well here. So a static may hold a value that allocates
  later, behind a lock: `static TABLE: Mutex<Vector<u64>> = Mutex<Vector<u64>>.constant(Vector<u64>.empty());`,
  `static CONFIG: OnceLock<Config> = OnceLock<Config>.constant();` (lib/std). A static is never destroyed, so what it
  comes to own lives until the process ends. One exception, for the tools: **a run that counts allocations**
  (`CEESAFE_ALLOC_REPORT`, an injected failure, `ceesafec test`) destroys the statics that need drop when `main`
  returns, the last declared first, before the report, so that what they own is not reported as live (ADR 0211
  §2.5). `Process.exit` and a panic do not;
- a call of a C constant macro whose arguments are static initialisers or `here` (below);
- `layoutOf<T>()` (§30.1).

- **For C objects** (ADR 0042), where the expected type is an imported C type, an `extern "C" fn` or a raw pointer:
  - a struct literal of an imported type (§31.2's one exception), naming any of its declared fields: the members it
    does not name are zero, as C's designated initialisers leave them (C11 §6.7.9p21), whether CeeSafe declares them
    or not. A `[u8; N]` member (a C `char` array, ADR 0034) may be given a string literal of at most `N` bytes, which
    C zero-pads (longer: N0338);
  - the name of an `extern "C"`, `@export` or `@callback` function: its C address (§29.5);
  - `borrow S as *T`, `borrow mut S as *mut T`, and the same of a field of `S` or an element at a constant index, for
    a static `S` (any static, declared before or after): its address, an address constant (C11 §6.6p9). Taking a
    `static mut`'s address is not an unsafe use. `S`'s value, or a field's, is N0338;
  - `0 as extern "C" fn(…) -> R` and `0 as *T`: null.

Not in v1: enum values (including optionals), references other than the static string data above, closures, and
`dyn`. Each of these is N0338.

**`@constant` functions.** `@constant` on a function or method (generic or not) makes it callable in a static
initialiser. Its body must be a single expression (`=> e`, or `{ return e; }`) that is a static initialiser in which
its parameters may also appear (N0338). It is an ordinary function too, callable at run time with the same result. A
call in an initialiser substitutes the arguments for the parameters, and instantiates generic code as any call does.

**C constant macros.** `@constant` on a function in an `extern "C"` block (§28.2) declares a C macro that expands to a
constant initialiser of its result type: `@constant fn SPINLOCK_INIT(name: *CChar) -> spinlock_t;`. It may be called
only in static initialisers and `@constant` bodies (N0338 elsewhere). CeeSafe trusts the declaration, as it trusts an
extern's `@effects` (R-2).

**`here`** (ADR 0027). As an argument of a C constant macro, `here` is the address of the place the macro's result
initialises, with type `*mut T` for the macro's result type `T` (N0338 if the parameter's pointee is another type).
Through nested `@constant` constructors the place is the whole path: in
`static TABLE: Mutex<Table> = Mutex<Table>.constant(name, data)`, the constructor's `MUTEX_INIT_AT(here, name)` is
given the address of `TABLE`'s field `raw`. So a macro may build C state that points to itself, as CosmoOS's list
heads, wait queues and mutexes do. `here` is a name, not a keyword: a variable or item called `here` hides it, and
outside static construction it is an ordinary unknown name (N0200). Anywhere else in a static initialiser or a
`@constant` body, including as an argument of a `@constant` function, it is N0338. A function that uses it builds C
state, so it is compile-time only (below).

**C state built in place** (§33.3). A type with a `@placed init` may be in a static only through a `@constant`
constructor, whose initialiser must leave the value as `init` would: for CosmoOS's locks, the C macro does. `init`
does not run for a static.

**C state at compile time** (§33.1–§33.2). C state is otherwise only made in place, by `Box.create`, and never held as
a value. A static initialiser is the other way to make it, at the static's fixed address, so three places may hold it:
- a static's type, which may hold C state: a static never moves;
- a C constant macro's result type, an imported C type (not FFI-checked: it is C's initialiser, not a value crossing a
  call; §28.3);
- a `@constant` function's result type, and its struct literal, which may give a C-state field the result of a C
  constant macro.

A `@constant` function whose result holds C state is **compile-time only**: it is evaluated in static initialisers
and other `@constant` bodies, called anywhere else is N0338, and it is never compiled to C.

### 39.5 Lowering
- A static is a C object at file scope named `ceeS_<name>` (with the package's name for a dependency's, as in §2.1 of
  `c-backend.md`), `static` unless `--split` places it in `ceesafe_instances.c` and renames it (c-backend §2.4). It is not
  `const` in C, because its methods may write through the pointers they derive from it.
- Its initialiser is the evaluated value: a designated initialiser for a struct (`{ .f_count = 0 }`), braces for an
  array, the macro call for a C constant macro, `(const char *)"…"` for a string literal's address, and a string
  view literal for a `StringView`. `here` is `(&ceeS_<name>.<field>…)`, an address constant (C11 §6.6p9), and
  `layoutOf<T>()` of a C-laid-out `T` is `{ .f_size = sizeof(…), .f_align = _Alignof(…) }`.
- `S` is `&ceeS_<name>`.
- **C objects** (ADR 0042): an imported type's literal is a designated initialiser over its C member names
  (`{ .name = "lo", .mtu = 65535, .ops = ((struct netif_ops *)&ceeS_LO_OPS) }`); a function's address is its C symbol
  (the extern's name, the export's, or a callback's `ceeW_` function, declared before the statics); a static's address
  is `((T)&ceeS_<name>.<member>…)`. When an initialiser holds a static's address, every static is first declared by a
  tentative definition (C11 §6.9.2), so the order of the items does not matter.
- The interpreter evaluates every initialiser before `main` into its memory. A C constant macro has no value it can
  compute, so a program whose statics use one cannot be interpreted (a fault at start).

Diagnostics: N0337 (a static whose type is not `Share`, or one that is generic or local), N0338 (an initialiser or
`@constant` body that is not a static initialiser, or a C constant macro used elsewhere), N0280 (a use of a
`static mut` outside an unsafe context).

### 39.6 C data (ADR 0080 §3.2)
- **Exported statics.** `@export` or `@export("symbol")` on a `static` or `static mut` makes it C data with external
  linkage under `symbol` (default: its name), declared in `ceesafe_exports.h`. Its type is one C spells (§28.5's member
  types: integers, `bool`, `CChar`, atomics, raw pointers, `extern "C" fn` types, `@repr(C)` and imported C types; N0291
  otherwise); an array is not supported yet (N0216). The symbol follows §28.4's rules (N0292, N0201).
  - A `static mut` is C's `T symbol = …;`: C may read and write it, and every CeeSafe use stays unsafe (§39.3).
  - A plain `static` holding no atomic is C's `const T symbol = …;`, matching a header's `extern const struct ops
    data_ops;`, and may be of an imported C type: neither side writes it. A plain static of a C-object type that is
    not exported is `static const` (§39.2, read-only C objects; ADR 0091 §2.2).
- **Imported statics.** In an `extern "C"` block, `static NAME: T;` and `static mut NAME: T;` declare data its headers
  define (`extern T NAME;`), named `NAME` in C or its `@cname("symbol")`, of a type as above; arrays included
  (`static names: [*CChar; 8];` for `extern const char *const names[8];`). A `static mut` is used as one (unsafe); a
  plain `static` is read-only, for `const` C data and for data C changes only atomically (an atomic type).
  Its symbol may be one C reserves (`__ex_table_start`, a linker script's bound), §28.2 and ADR 0328.
- **Lowering.** The C object is named by its symbol instead of `ceeS_<name>`. No definition is emitted for an imported
  static. A use takes its address through `uintptr_t` to CeeSafe's pointer type, as for a C array member (§31.3), which
  also drops a `const`.
- The interpreter has none of C's data: a program with an imported static, or with a `const NAME: T;`, faults at start.

### 39.7 Constant tables (ADR 0385)

- An array literal is a **constant table** when every element is a constant (a literal, a `const`, a constant
  operation on them, a string literal's view, a plain struct literal of those) and the array's type is one a `static`
  may hold (§39.2: `Share`, holding no reference but static string data). An array of arrays is not a table.
- A **slice of a constant table**, `[…][range]` written in a function, is a slice of anonymous static data, of region
  `static`: it may be returned as `Slice<static, T>` (or `Slice<T>` where the result's source is `static`, §25.6),
  stored in a static's place, and outlives every local:
  `fn hidden() -> Slice<static, StringView> => ["password", "remember_token"][..];`. Each such literal is one
  static of the program, with no name (`ceeS_0table<k>` in C); the data is immutable, so identical tables may share
  their bytes. A mutable slice (`borrow mut […][..]`) is never promoted.
- Only a slice taken directly of the literal is: `let a = [1, 2, 3];` is a local array, and a literal that is not a
  constant table stays a temporary (N0244 when a slice of it is returned). The result's region is still written:
  `-> Slice<StringView>` with no reference parameter is N0245, whose message shows the form above.

## 40. Async functions and structured concurrency (L1; ADR 0031)

```ceesafe
async fn fetchBoth(net: borrow Net, a: StringView, b: StringView) -> Result<Pair, NetError> {
    var left = Buffer.withCapacity(4096)?;
    var right = Buffer.withCapacity(4096)?;
    await Async.scope(NetError.OutOfMemory, (s) => {
        s.spawn(async () => { await net.get(a, mut left)?; return Ok(); });   // borrows `left` from this frame
        s.spawn(async () => { await net.get(b, mut right)?; return Ok(); });  // capturing `left` here too: N0241
    })?;                                                                         // both children have returned
    return Ok(Pair { left: left, right: right });
}

fn main() {
    let result = Async.run(fetchBoth(Net.system(), "a.example", "b.example"));
}
```
(`Net`, `Buffer` and `Pair` stand for library or user types.)

### 40.1 Async functions and tasks
- **`async fn f(…) -> T`** (grammar.md §2), at package level, as a method, or as an interface method. An `extern`
  function, a `drop` block and a `@constant` function cannot be async (N0290). `async` comes after `unsafe`.
- **Interface methods.** An impl's method is async exactly when the interface's is (N0267). Through a type parameter
  (`T: I`) each instance awaits the concrete method, whose frame is known. Through `dyn I` (§37.3, ADR 0036) the
  awaiter's frame has room for the largest frame of `I.m` among the types coerced to `dyn I` anywhere in the
  program: the program is compiled whole, so that set is known. `dyn I` and `dyn I + Send` have one such frame,
  with room for the types coerced to either, since `+ Send` changes no layout (bug B15). An await through the table that may reach its own
  frame is recursion through `await` (below). `Async.boxed` takes such a call too, with a frame of the receiver's own
  size.
- **A call of an async fn is a task**, not a value: it runs nothing until it is awaited (§40.2), run (§40.4) or spawned
  (§40.5). So is a call through an `async fn(…)` value (§36.1a) or an owning async closure (§36.5a), whose awaiter's
  frame has room for the largest function or body converted to that type, as through `dyn` (ADR 0375). A task call anywhere else (a `let`, an argument of any other call, a field, a return) is **N0342**. There is
  no type of tasks in v1, so a task cannot be stored, returned or passed on.
- **Arguments** are evaluated at the call, in order, and moved or lent into the task's frame. Borrowed arguments stay
  borrowed until the task has returned (§40.6), by the rules for references (§13, `lifetimes.md`).
- **The body** is checked like a function body with result type `T`, with three differences: it may `await`
  (§40.2); it is a context that forbids `sleep` (§32.3), so a blocking call is N0295 with its chain of calls; and its
  effects (§32.1) are those of its operations, `suspend` among them if it awaits.
- **Recursion through `await`** (an async fn that awaits itself, directly, through other async fns, or through `dyn`)
  would make its frame contain itself. In the hosted profile each await on such a cycle is **stacked** (ADR 0056): its
  callee's frame comes from the task's **frame stack**, and the awaiter holds a pointer to it, so the program is
  written as sync recursion is. The stack grows in 16 KiB chunks (or a frame's size), which a returning call gives
  back to its executor's pool (up to 64) for the next tasks; if no chunk can be had, the program panics (`async frame
  stack: out of memory`), as a sync program whose call stack overflows stops. Awaits not on a cycle are embedded as
  before. `--explain-frames` names the stacked ones. **N0343** remains where there is no frame stack (the freestanding
  profile), for a cycle through a `race` or `all` child, and for a cycle of **embedded** awaits alone (ADR 0387
  §2.2): an `@effectsOf` function's async instance (§32.5) lays its closure's frame out in its own, so its awaits are
  embedded, and so is its closure's call of the same instance; a cycle that also passes any other await (a direct
  call, a call through `dyn`) has that await stacked, and is accepted. So a handler that runs a boxed `dyn Handler`
  inside `MARK.scope(v, async () => await this.inner.handle())`, which may be itself, compiles; an instance that
  calls itself with its own closure is N0343. A recursive *sync* call from an async fn is an ordinary call.
- **`await Async.boxed(alloc, f(…))`** awaits a task whose frame comes from `alloc` (an allocator type, as for
  `Box.createIn`, §30) and is given back when it returns; the awaiting frame holds only a pointer, so recursion through
  it is allowed. Its value is `Result<T, AllocError>`: `Err(AllocError.OutOfMemory)` if the frame cannot be had, and
  then the task does not run. N0343's sure fix is `Async.boxed(SystemHeap {}, f(…))!`; in hosted code it keeps the
  failure as a value where a stacked await would panic.
- A generic async fn is checked once and instantiated like any generic function (§20.3).

### 40.2 `await`
- **`await e`**: `e` must be a task (a call of an async fn or an async closure), or one of the `Async` operations that
  produce one (§40.4); otherwise **N0342**. Its value is the task's result, of the task's result type.
- `await` is allowed only in the body of an async fn or async closure: anywhere else, including a sync closure inside an
  async fn, a `drop` block and a deferred statement, it is **N0341**.
- **What it means.** The current task runs `e` to completion; while `e` waits, other tasks of the same thread may run.
  Every `await` is therefore a point where other tasks run and where cancellation may be observed (§40.7). Nothing else
  suspends a task.
- **Borrows across `await`.** A frame never moves (§40.6), so a reference to a local may be held across an `await` with
  no extra rule. The borrow checker treats `await e` as a call: what `e` borrows is borrowed until it returns.
- **Effects:** `suspend` (§32.1), so an `await` while a `@context(atomic)` value may be live is N0295.

### 40.3 Async closures
- **`async (x, …) => body`** (grammar.md §2.1) is a closure literal (§36.2) whose call is a task. Its captures, their
  modes and their loans are §36.2's. `return` and `?` in the body return from the closure's task.
- It is accepted as the argument of `spawn`, `race`, `all` and `shield` (§40.4, §40.5), or of an `@effectsOf`
  parameter (§32.5, ADR 0037), the way §38.6 accepts only literals: its captures must be visible where it is used
  (N0342 elsewhere). A named async fn becomes such a closure for an `@effectsOf` parameter.
- Two more places take one (ADR 0375): a literal that **captures nothing** where an async function type is expected
  is a value of that type (§36.1a), and an **`async move`** literal is an owning async closure as the value of
  `Box.create` where a `Box<dyn async fn…>` is expected (§36.5a). A named async fn is a value of its async function
  type (§36.1a), never of a `fn(…)` type or a sync closure's (N0298).
- Its body is an async body: it may await and forbids `sleep`.

### 40.4 The `Async` operations
`Async` is a built-in type, like `Thread` (§38), in the hosted profile until L1 A4 (§38.5). Every operation below
except `run`, `runWorkers`, `checkpoint`, `isCancelled` and `blocking`'s closure produces a task, so it is written
after `await`; `checkpoint` and `isCancelled` are plain calls that never suspend (`await` on one is N0342).

| Operation | Result | Notes |
|---|---|---|
| `Async.run(f(…))` | `T`, the task's result | Runs the task on this thread until it returns. Sync code only: it has `sleep` and `alloc`, so in async code it is N0295. The operand is a call of an async fn: `Async.scope`, `all`, `race`, `timeout` and the others are awaited inside one, so as the operand they are N0342 (0.15.2) |
| `Async.runWorkers(n, f(…))` | `T` | `Async.run` with `n` workers, this thread among them (`n: u32`; ADR 0038): `n − 1` more threads, started for the run and joined when it returns, may take its `spawnSend` children (§40.5). A worker that cannot start is skipped: the result is the same. Hosted only |
| `Async.scope(oom, body)`, `Async.scopeIn(alloc, oom, body)` | `Result<void, E>` | §40.5 |
| `Async.race(a, b)` | `Result<Raced<T>, E>` | Two async closures of result `Result<T, E>`, run at once. The first to return decides: an `Ok` wins and the other is cancelled and awaited; `Raced<T>` (lib/std) holds `winner: u32` (0 or 1), `value: T`, and `other: T?`, the loser's value if it also returned `Ok`. An `Err` first is the result. The children's type comes from an expected `Result<Raced<T>, E>`, else from `a`'s expression body, or from the first `return` of `a`'s block if `a` is `async move` (as a thread's block, §38.2). `T` cannot be `void` (N0226): `Raced<T>` holds the winner's value, and no value has that type; children with nothing to return give a `bool` |
| `Async.all(a, b)` | `Result<void, E>` | Two async closures of result `Result<void, E>`, run at once; the first `Err` cancels the other and is the result. Results travel through captures, as in §38.6. Without an expected type or an expression body for `a`, `E` is `AsyncError`. The two may not capture one local where either changes it (N0241) |
| `Async.shield(ms, body)` | the body's result | Runs an async closure with cancellation ignored (§40.7) for at most `ms: u64` milliseconds. The body's result type is the expected one; without one, an expression body's own, and a block body's `Result<void, AsyncError>` |
| `Async.timeout(ms, timedOut, body)`, `Async.deadline(at, timedOut, body)` | `Result<T, E>` | ADR 0046. Runs `body`, an async closure of result `Result<T, E>`, beside a deadline `ms: u64` milliseconds from the call (`timeout`) or at `at: u64` on `Timer.now()`'s clock (`deadline`). `timeout`'s deadline, as `Timer.sleep(ms)`'s, is never early on the monotonic clock: `Timer.now()` truncates to whole milliseconds, so it is `Timer.now() + ms + 1` (`ms` > 0; the runtime's `ceesafe_async_deadline`), and it may end up to a millisecond late besides the wake's own delay; the interpreter's virtual clock is exact, and its deadline is `Timer.now() + ms`. If the body returns first, its result is the result. Once the deadline passes first, the body is cancelled and awaited: a late `Ok` is kept, and any `Err` becomes `timedOut: E`, which is evaluated before the body starts and dropped if unused. A cancellation from outside gives the body's own result, never `timedOut`; a tie is decided by which task runs first, as in `race`. The body's type comes from an expected `Result<T, E>`, else from its expression body, or from the first `return` of its block if it is `async move` (as a thread's block, §38.2) |
| `Async.checkpoint(cancelled)` | `Result<void, E>` | `Err(cancelled)` if the current task is cancelled and not shielded, else `Ok`: a cancellation point for long computations. A call of lib/std's `AsyncControl<E>.checkpoint` |
| `Async.isCancelled()` | `bool` | Whether the current task is cancelled and not shielded (`AsyncControl<E>.isCancelled`) |
| `Async.runBound(ms, mode)` | `bool` | The program's bound on one resume of a task, `ms: u64` (0: none), and what a task in no isolated unit past it does, `mode: RunBound`; `false` in a build without polls (§40.11, ADR 0186). Hosted only |
| `Async.overruns()` | `u64` | How many tasks ran past their bound, ended or not (§40.11). Hosted only |
| `Async.blocking(closure)` | `T` | Runs a sync closure literal with no parameters on a worker thread and waits for it without blocking other tasks. Its captures follow §38.6's rule and `T` must be `Send` (N0334). A `move` literal (ADR 0379) owns its captures instead, each of which must be `Send` (N0334): its body runs once, so it may move each out, and drops the rest (§36.5). If no worker can be started, it runs on the calling thread: the result is the same. The body's effects are the worker's (the task has `suspend`), and the wait is not cancelled: a cancelled task still waits for its worker |
| `Async.park()`, `Async.waker()` | `void`, `u64` | Library-only primitives (**N0345** elsewhere): suspend the current task until its waker is woken; the current task's waker id |
| `AsyncSignal.create()`, `s.raise()`, `await s.wait()` | `AsyncSignal`, `void`, `Result<void, AsyncError>` | lib/core (ADR 0039): `raise` is `@effects()`, so another thread or an `@context(irq)` handler may call it; `wait` parks the task until a raise, which a raise before the wait satisfies. One task waits at a time; a cancelled wait returns `Err(Cancelled)` |

`race`, `all`, `shield`, `timeout` and `deadline` place their children's frames in the caller's frame, so they never
allocate. A child of `race` or `all`, and the body of `timeout` or `deadline`, may be `async move () => …` (ADR 0074
§2.3): it owns what it captures, moved into its frame, and as it runs once its body may move a capture out (§36.5).
`let r = await Async.timeout(ms, E.Timeout, async move () => await TlsStream.accept(stream, cfg));` gives `stream`
to the body: after the deadline it is gone, dropped as the cancelled body returned. Two children of one `race` or
`all` may not both capture a local where one changes it (N0241); a local moved into one is moved (N0250 in the
other). The library
(`lib/std/async.cee`, Decision 0008) builds everything that waits for the outside world on `park` and `waker`: timers,
console (`AsyncConsole`), files (`AsyncFiles`: each operation on a worker thread, through `Async.blocking`, since a
regular file is always ready), sockets (`AsyncTcpListener`, `AsyncTcpStream`, and the virtio sockets
`AsyncVsockListener`, `AsyncVsockStream`, the Unix domain sockets `AsyncUnixListener`, `AsyncUnixStream`, and the ICMP
echo socket `AsyncPingSocket`, on non-blocking descriptors; and
`AsyncSockets`, the same calls on raw descriptors for code with its own wait loop; their addresses below), a
descriptor the program owns (`AsyncFd`, ADR 0183: `await AsyncFd.readable(fd)` and `writable(fd)` park the task until
the executor's reactor says the descriptor may be ready, after an operation on it would have blocked, as the reactor
learns readiness from edges; the program retries, since a wake may be early; `AsyncFd.closing(fd)` before the
program's own `close`; POSIX hosts, `IoError.Unsupported` on Windows), `AsyncMutex<T>` (a guard that may be
held across `await`, its waiters served first come, first served), and channels (`Channel<T: Send>`, ADR 0032: `create(capacity)`,
`clone`, `close`, blocking `send`/`recv` for threads, `await sendAsync`/`recvAsync` for tasks; `trySend` and
`tryRecv`, which never wait and have no effect, and `isClosed()`, ADR 0060: `tryRecv` is the next buffered value or
null, empty or closed, and a channel is drained when `isClosed()` and then `tryRecv()` is null; and, ADR 0222 §2.2,
`recvTimeout(ms)` for threads, `Result<T?, AsyncError>`: as `recv`, but `Err(AsyncError.TimedOut)` when no value came
and the channel did not close within `ms` milliseconds on the monotonic clock, the thread blocked meanwhile on the
channel's condition variable; a buffered value is taken even when `ms` is 0; effect `sleep`; in the interpreter a
wait on the virtual clock, as `Thread.sleep`, §38.2). Its operations return `Result<T, AsyncError>`,
where `AsyncError` has four variants:

| Variant | Meaning | What `?` converts into it, in a function that returns `Result<_, AsyncError>` |
|---|---|---|
| `Cancelled` | the task was cancelled while it waited (§40.7) | `SendError.Cancelled(v)`, dropping `v` |
| `TimedOut` | a shield's time is up (§40.7); the usual `timedOut` value of `Async.timeout` | nothing |
| `Io(IoError)` | the kernel refused the operation | an `IoError`: `Io` is `@from` (§17.4, ADR 0111), for a socket's `bind`, `port` or `shutdownWrite`, which do not wait |
| `Closed` | the other side of this channel, or this endpoint, was closed, so the operation can never succeed (ADR 0128) | `SendError.Closed(v)`, dropping `v` |

**A send's error** (ADR 0128). `await ch.sendAsync(v)` returns `Result<void, SendError<T>>`, and `SendError<T>` is
`Closed(T)` or `Cancelled(T)`: a send that fails gives the value back (ADR 0032 §3.3). `SendError<T>.reason()`
drops the value and returns `AsyncError.Closed` or `AsyncError.Cancelled`; it is `@into` (§17.4), so
`await ch.sendAsync(v)?` in a function that returns `Result<_, AsyncError>` returns `Err(error.reason())`, and the
value is destroyed there. A program that wants the value back matches on the `SendError`. The sends that give the
value back without a reason do not convert: `trySend(v)` (`Err(v)` from a channel that is full or closed) and the
blocking `send(v)` (`Err(v)`: closed) return `Result<void, T>`, and `?` on them is N0261 unless `T` is itself an
error the function converts. A full channel is an answer, not a failure of the channel: the caller of `trySend`
reads it, and tests `isClosed()` to tell the two apart. `Closed` is never the end of a stream: a receive from a
closed, drained channel is `Ok(null)`.

A channel's `create(0)` panics ("a channel needs a capacity of at least 1", ADR 0032 §3.1).

**Socket addresses** (lib/std's `net.cee`, ADR 0044):

- `SocketAddress` is an enum: `V4([u8; 4], u16)` and `V6([u8; 16], u16, u32)`, the address bytes in network order,
  the port, and an IPv6 scope id (0: none). Through the interface `SocketEndpoint` it has `port()`, `withPort(p)`,
  `isLoopback()`, `isUnspecified()` and `write(w: borrow mut TextWriter)`: `127.0.0.1:8080`, `[::1]:8080`,
  `[fe80::1%2]:8080`, IPv6 in RFC 5952's canonical form (lowercase, the first longest run of two or more zero groups
  as `::`, an IPv4-mapped address's last 32 bits dotted), the scope as its number.
- An enum has no functions of its own (§15.1), so the constructors are `SocketAddresses`': `parse(text)` (`a.b.c.d:port`,
  `[v6]:port`, `[v6%zone]:port`; the zone a number or an interface's name, which the runtime resolves where it can,
  not on Windows), `parseIp(text, port)` (without the port), each `SocketAddress?`; and `v4Any(port)`, `v6Any(port)`,
  `v4Loopback(port)`, `v6Loopback(port)`. IPv4 parts are 1 to 3 digits without leading zeros, at most 255; IPv6 text
  is RFC 4291 §2.2's.
- `ListenOptions` has `backlog: u32` (0: `SOMAXCONN`), `reuseAddress` (`SO_REUSEADDR`; ignored on Windows, whose
  option lets another socket take the port), `reusePort` (`SO_REUSEPORT`; `Unsupported` where the platform has none,
  Windows), and `v6Only` (`IPV6_V6ONLY`, always set explicitly on an IPv6 socket); `ListenOptions.defaults()` is
  `{ backlog: 0, reuseAddress: true, reusePort: false, v6Only: false }`.
- `AsyncTcpListener.bindWith(address, options)` and `listener.localAddress()`, both `Result<_, IoError>`;
  `bind(text, port)` takes IPv4 or IPv6 text and the defaults. `await AsyncTcpStream.connectTo(address)`; on a stream,
  `peerAddress()`, `localAddress()`, `shutdownRead()` and the setters of §26.4, none async. A dual-stack listener's
  IPv4 peer is `V4`, not `::ffff:a.b.c.d`.
- `stream.peekNow(into)` (ADR 0287), not async: `Result<usize?, IoError>`, what has arrived copied into `into` without
  taking it and without waiting (`recv` with `MSG_PEEK | MSG_DONTWAIT`; on Windows a `MSG_PEEK` on the non-blocking
  socket). The count, the bytes still there for the next `read`; 0 when the peer has ended its writing (a close or a
  half-close); null when nothing has arrived. An empty `into` is `InvalidInput`. The interpreter answers `Unsupported`.
- `await stream.peek(into)` (ADR 0344), `borrow this`: `Result<usize, AsyncError>`, `peekNow` that waits. The task
  parks until something has arrived, then copies it into `into` without taking it: the count, the bytes still there
  for the next `read`; 0 when the peer has ended its writing. Cancelled (within `Async.timeout`, for one), it takes
  nothing, and the stream is as it was. A readiness wait then `MSG_PEEK` on POSIX; on Windows' completion port a
  zero-byte overlapped `WSARecv`, then the peek. An empty `into` is `Io(InvalidInput)`; `Io(Unsupported)` where
  `peekNow` is (CosmoOS, the interpreter).
- `listener.stopAccepting()` (ADR 0297), not async, `borrow this`: `Result<void, IoError>`. The listening socket is
  closed now, so the kernel refuses new connections; a task waiting in `accept`, and every later `accept`, gets
  `Err(AsyncError.Closed)`; a second stop is `Ok`. Only this process's hold closes (a `Handover`'s copy keeps
  listening). The number stays the listener's, pointing at the runtime's placeholder, until the drop closes it once.
  A waiting `accept` is not woken when the stop comes from a thread that is not a worker of its run (a plain thread,
  an `Async.blocking` call), and one in flight in io_uring on another worker or before Linux 5.19 waits for a
  connection and may return it after the stop (ADR 0297 §2.3). `Unsupported` on Windows, CosmoOS, freestanding and in
  the interpreter.

**The machine's addresses** (lib/std, ADR 0276): `NetworkInterfaces.addresses()` is `Result<Vector<NetworkAddress>,
IoError>`, every IPv4 and IPv6 address of every interface in the system's order, each with `interfaceName`,
`interfaceIndex`, `address` (port 0; an IPv6 link-local one's scope id is the interface's index), `prefixLength`, `up`
(up and running) and `loopback`. It is `getifaddrs` on macOS, Linux, the BSDs, iOS and Android from API level 24, and
`GetAdaptersAddresses` (iphlpapi, loaded at the first call, so nothing more is linked) on Windows; `Err(Unsupported)`
elsewhere (CosmoOS userland, an older Android). The interpreter answers a fixed machine: `lo`, index 1, up and loopback,
with `127.0.0.1/8` and `::1/128`.

**Name resolution** (lib/std, ADR 0048): `await AsyncDns.resolve(host, port)` is `Result<Vector<SocketAddress>,
AsyncError>`: the addresses of both families, each with `port`, in the resolver's order, duplicates removed, never
empty.
- A literal (`SocketAddresses.parseIp`) is itself at once.
- Otherwise `getaddrinfo` (`GetAddrInfoW` on Windows; `AF_UNSPEC`, `SOCK_STREAM`, no flags) runs on one of at most four
  resolver threads, the rest queued. The name is passed as given (an internationalised one in its ASCII form).
- A cancelled task returns `Err(Cancelled)` at once; its lookup is unqueued, or left to its thread, which frees it.
- Errors are `Io` kinds: `HostNotFound` (no such name, or no address; ADR 0060, before which it was `NotFound`),
  `TimedOut` (a temporary failure), `InvalidInput` (empty, over 253 bytes, a NUL), `OutOfMemory`, `Unsupported`
  (CosmoOS userland; the interpreter, which knows only literals, `localhost`, as 127.0.0.1 then ::1, and names under
  the reserved `.invalid`, RFC 6761 §6.4, which are `HostNotFound`).

**Vectored sends** (lib/std, ADR 0045):

- `IoParts<region r>` (`net.cee`) is a list of up to eight byte parts, a value built by copying, since a slice is not an
  array element (§25.4): `IoParts.of(a)`, then `parts.then(b)`, which is `IoParts<r>?`, null when eight are there
  already. `count()`, `part(i)` (empty past the last), `totalLength()`, and `after(n)`: the bytes after the first `n`,
  as parts, whole parts dropped and the one where byte `n` falls cut; no parts from `totalLength()` on. Empty parts are
  allowed and send nothing.
- `await stream.writeVectored(borrow parts)` is one step: the task waits until the socket takes at least one byte, and
  the result, `Result<usize, AsyncError>`, is how many it took, which may stop inside any part. Empty parts return
  `Ok(0)` without a system call. `await stream.writeAllVectored(borrow parts)` sends every byte, as `write` does for
  one slice. `await AsyncSockets.sendVectored(fd, borrow parts)` is the one step on a raw descriptor. Errors and
  cancellation are `write`'s (§40.7): a send the kernel completed before the cancellation reports its count.
- `IoList<region r>` (`net.cee`, ADR 0314) is a list of byte parts of any length, for many buffers sent at once without a
  copy: `var list = IoList.create();`, then `list.push(part)` or `list.pushParts(parts)` (an `IoParts`), each
  `Result<void, AllocError>`; `count()`, `part(i)` (empty past the last), `totalLength()`, `clear()` (the capacity
  kept). Every part has the list's region, so each buffer stays alive and unchanged while the list lives.
  `await stream.writeList(borrow list, skip)` is one step from byte `skip` on (`Ok(0)` when nothing is left), and
  `await stream.writeAllList(borrow list)` sends every byte; `await AsyncSockets.sendList(fd, borrow list, skip)` is
  the step on a raw descriptor. A step gives the kernel at most the system's `IOV_MAX` parts (`sysconf`, 1024 on
  Windows), a partial send past it. Errors and cancellation are `writeVectored`'s: a cancelled step returns only once
  the kernel is done with the parts.

**Sending files** (lib/std, ADR 0051):

- `await stream.sendFile(borrow file, offset, length)` (`file: borrow File`, `offset` and `length` `u64`) is one step:
  the task waits until the socket takes at least one byte of the file from `offset`, and the result,
  `Result<u64, AsyncError>`, is how many went; 0 if the file ends at `offset`. A `length` of 0 is `Ok(0)` without a
  system call. The file's own position is neither used nor moved, so one file may be sent on several streams at once.
- `await stream.sendFileAll(borrow file, offset, length)` sends `length` bytes in as many steps as the socket needs; if
  the file ends first, the result is `Err(Io(InvalidInput))`, with the bytes before its end sent.
- Where the system has no file send for the socket and the file (the runtime's `CEE_ASYNC_NO_SENDFILE`), a step reads
  at most 64 KiB at the offset on a worker thread (`Async.blocking`) and writes them: the same results, through a
  copy. Errors and cancellation are `write`'s (§40.7).
- A send to a connection the peer has reset is an error (`BrokenPipe` or `ConnectionReset`), never a signal
  (ADR 0078 §2): on Linux, where `sendfile` has no `MSG_NOSIGNAL`, the runtime blocks SIGPIPE on the thread for each
  call and takes one the call raised, whatever the call returned. The process's disposition of SIGPIPE is unchanged.

**Virtio sockets** (lib/std, ADR 0292): stream sockets of `AF_VSOCK`, between a virtual machine and its host.

- `VsockAddress` is a context id and a port (`cid`, `port`, `u32`; `@derive(Equal)`): `of(cid, port)`, `host(port)`
  (CID 2), `local(port)` (CID 1, the loopback transport), `any(port)` (CID `0xFFFFFFFF`, a listener's);
  `VsockAddress.anyPort()` is `0xFFFFFFFF`, a port the system chooses. It is not a `SocketAddress` variant: no text
  form, no DNS, no TCP options.
- `AsyncVsockListener.bind(port)` (any CID, the system's backlog) and `bindTo(address, backlog)` are
  `Result<AsyncVsockListener, IoError>`, not async; `await listener.accept()` is a `Result<AsyncVsockStream,
  AsyncError>`; `localAddress()`. `await AsyncVsockStream.connect(address)`; on a stream, `read`, `write` (every
  byte), `shutdownRead()`, `shutdownWrite()`, `localAddress()`, `peerAddress()`. Each type owns its descriptor and
  closes it when destroyed.
- Linux only. Every call is `IoError.Unsupported` on other systems, on a Linux machine with no vsock transport (no
  virtio socket device: the kernel's `ENODEV`), and in the interpreter.

**Unix domain sockets** (lib/std, ADR 0298): stream sockets of `AF_UNIX`, named by a path in the file system.

- `AsyncUnixListener.bind(path)` (the system's backlog) and `bindWith(path, backlog)` are
  `Result<AsyncUnixListener, IoError>`, not async; `path()` is the path it was bound to; `await listener.accept()` is
  a `Result<AsyncUnixStream, AsyncError>`. Destroying the listener closes its socket **and removes its file**; a file
  left by a program that ended without that (a crash) makes the next `bind` of the path `AddressInUse`.
- `await AsyncUnixStream.connect(path)`: `NotFound` with no file, `ConnectionRefused` with nothing listening on it; on
  a stream, `read`, `write` (every byte), `shutdownRead()`, `shutdownWrite()`, and `peerUserId()`, the effective user
  id of the process at the other end when it connected (`getpeereid`, `SO_PEERCRED`). Each type owns its descriptor
  and closes it when destroyed.
- A path is UTF-8, relative ones from the working directory. An empty path, one with a zero byte, or one longer than
  the system's `sun_path` takes with its terminator (103 bytes on macOS and the BSDs, 107 on Linux) is
  `InvalidInput`; Linux's abstract names are not offered. The socket file gets the process's umask: a socket private
  to its user goes in a folder only that user can enter.
- macOS, Linux, the BSDs and CosmoOS (ADR 0432). Every call is `IoError.Unsupported` on Windows (ADR 0298 §6) and
  in the interpreter.
- **Datagram sockets** (ADR 0347): `AsyncUnixDatagram`, `AF_UNIX` `SOCK_DGRAM`, as the system logger's `/dev/log`
  (Linux) and `/var/run/syslog` (macOS) are. `AsyncUnixDatagram.unbound()`, `bind(path)` and `connect(path)` are
  `Result<AsyncUnixDatagram, IoError>`, not async (a datagram connect does not wait); `path()` is the bound path, or
  `null`. `await s.send(bytes)` (to the connected socket) and `await s.sendTo(bytes, path)` send one datagram, whole or
  not at all (one too long is `InvalidInput`), the task parking while the receiver's queue is full; `await
  s.recv(buffer)` is a `UnixReceived { length, truncated }`, one datagram, the rest of a longer one gone. `connect` and
  `sendTo` give `NotFound` with no file, `ConnectionRefused` with nothing bound to a socket file (and, on Linux, for a
  file that is no socket; macOS gives `Other(ENOTSOCK)`), and `Other(EPROTOTYPE)` for a stream socket's file, so a
  caller can try `AsyncUnixStream.connect` instead, as Go's log/syslog does. Destroying a socket of `bind` removes its
  file; paths and platforms as above.

**UDP** (lib/std, ADR 0050):

- `AsyncUdpSocket.bind(address, options)` (`UdpOptions`: `reuseAddress`, `reusePort`, `v6Only`, `sendBuffer`,
  `recvBuffer`, `receiveEcn`, `receiveLocal`; `UdpOptions.defaults()` sets none) is `Result<AsyncUdpSocket, IoError>`,
  not async; port 0 lets the system choose. `localAddress()` is the bound address. The socket owns its descriptor and
  closes it when destroyed.
- `await s.sendTo(bytes, to)` sends one datagram, whole or not at all: `Result<void, AsyncError>`. A datagram too long
  for the system is `Io(InvalidInput)`. An empty slice sends an empty datagram.
- `await s.recvFrom(buffer)` waits for one datagram: `Datagram { length, from, truncated }`. A datagram longer than the
  buffer fills it, and `truncated` says the rest is gone.
- `await s.sendMsg(borrow message)` sends a `UdpMessage { parts, to, from, ecn, segmentSize }`: the parts (an
  `IoParts`, §40.4) as one datagram, from the local address `from` if given (packet info), with the ECN bits `ecn`
  (0: not set). With `segmentSize > 0` the bytes are sent as datagrams of that size, the last shorter: in one call
  where the system can (Linux's `UDP_SEGMENT`, up to 64 segments), else one by one. The result is the bytes sent, whole
  segments only: if a segment fails after others went, the bytes before it; if the first fails, its error.
- `await s.recvMsg(buffer)` is `UdpReceived { length, truncated, from, to, ecn }`: `to` is the local address the
  datagram arrived at, with the socket's port (with `receiveLocal`; else null), `ecn` its ECN bits (with `receiveEcn`;
  else 0).
- An IPv4 peer of a dual-stack IPv6 socket is reported as `V4`, and a `V4` destination is sent IPv4-mapped. A port
  unreachable is not reported on a later receive (on Windows `SIO_UDP_CONNRESET` turns its report off). Windows refuses
  a sender's ECN value 3 (CE) as `Io(InvalidInput)`. CosmoOS userland has no UDP yet: `bind` is `Io(Unsupported)`.
- Cancellation is `read`'s and `write`'s (§40.7). `AsyncSockets.udpBind`, `udpSend` and `udpRecv` are the raw calls
  on descriptors, one try each, for code that runs its own wait loop.

**ICMP echo** (lib/std, ADR 0301): ping without privileges, on the ICMP datagram socket of macOS and Linux.

- `AsyncPingSocket.openV4()` and `openV6()` are `Result<AsyncPingSocket, IoError>`, not async. `await s.send(to,
  identifier, sequence, payload)` sends one echo request (type 8, or 128 for ICMPv6; the IPv4 checksum computed by the
  library, ICMPv6's by the kernel); `to`'s port is ignored, `to` of the other family or a payload over 65000 bytes is
  `Io(InvalidInput)`. `await s.recv(buffer)` waits for the next echo reply to this socket and is `PingReply { from,
  identifier, sequence, length, truncated, hopLimit }`, the payload copied into `buffer` (`truncated` when it was
  longer); `hopLimit` is the reply's TTL where the system gives it (macOS, IPv4), else null. Other ICMP messages are
  skipped; macOS's IPv4 header in front of each message is removed.
- The identifier: macOS keeps the one sent; Linux replaces it with the socket's own, which `s.identifier()` answers
  (null where the system keeps the program's). A program answering for someone else (a NAT) maps (address, sequence)
  back to the original identifier itself.
- macOS, and Linux for the groups in `net.ipv4.ping_group_range` (`PermissionDenied` outside them). Every call is
  `IoError.Unsupported` on the BSDs (raw sockets need root), on Windows (`IcmpSendEcho2`, a later step, ADR 0301 §2.2),
  on CosmoOS and in the interpreter.

**Whole files** (lib/std, ADR 0365). An async fn reads and writes files with `AsyncFiles`, never with `File`, whose
calls block their thread (N0295; the diagnostic names `AsyncFiles` and `AsyncConsole`). Besides the operations on an
open file, `AsyncFiles` has whole-file and path operations, each on a worker thread through `Async.blocking`:

- `await AsyncFiles.readBytes(path)` is `Result<Vector<u8>, AsyncError>`, the whole regular file, read a mebibyte a
  step: a cancelled task stops between steps (`Err(Cancelled)`, or `TimedOut` past its shield, §40.7), the file
  closed. A directory is `Io(IsDirectory)`, a FIFO, device or socket `Io(InvalidInput)` (as `File.openRegular`: a read
  that may never end is refused). `readText(path)` is `Result<String, AsyncError>`: `readBytes`, then
  `Io(InvalidInput)` if the bytes are not UTF-8.
- `writeBytes(path, bytes)` and `writeText(path, text)` create or truncate the file and write it all;
  `appendBytes` and `appendText` add to its end, created if missing (`File.openAppend`). Each is one call on a worker
  thread: a cancelled task does not start it, and once started it finishes. Neither is atomic for readers: write
  another name, then `AsyncFiles.rename`.
- `exists(path)` (`bool`), `pathKind(path)` (`PathKind?`), `pathModified(path)` (`UnixTime`), `status(path)`
  (`FileStatus`, §26.27; `Io(Unsupported)` where `File.status` is), `list(path)` (`Vector<String>`, sorted),
  `remove(path)`, `createDirectory(path)` and `removeDirectory(path)` are `File`'s and `Directory`'s calls of the same
  meaning, awaited; each starts only if the task is not cancelled.
- `AsyncConsole.writeErrorLine(text)` writes `text` and a newline to standard error, beside `write`, `writeLine` and
  `writeError`.

### 40.5 Scopes
- **`await Async.scopeIn(alloc, oom, (s) => { … })`**, and `Async.scope(oom, body)` with the system heap (and the
  `alloc` effect). With `scopeIn`, each child's task and frame come from `alloc` and go back to it when the child
returns; the spawn has the effects of its `allocate` and `deallocate`. `body` is a sync closure literal taking the scope `s` and returning `void`. `oom: E` is the error the
  scope reports if a child's frame cannot be allocated (ADR 0031 §3.3, as amended).
- **`s.spawn(async () => …)`** starts a child whose result type must be `Result<void, E>`, the same `E` for every child
  of the scope. It returns `void`. The child's frame comes from the scope's allocator. If it cannot be allocated, the
  child is not started, the scope's other children are cancelled, and the scope's result is `Err(oom)`.
- **`s.spawnSend(async () => …)`** (ADR 0038) is `spawn` for a child that any worker of `Async.runWorkers` may run.
  It may move only before it starts: once started it runs, and everything it awaits or spawns starts, on that worker,
  so frames never cross threads. What it is given does: its captures follow `Thread.both`'s rule (§38.6), so one it
  reads needs `Share` and one it changes `Send`, references counting by their target, and a captured closure is
  refused. Its error type must be `Send`, and its frame comes from the system heap (not `Async.scopeIn`'s allocator).
  Each of these is **N0334**. A child's error cancels its siblings wherever they run. Under `Async.run`, which has
  one worker, `spawnSend` is `spawn`.
- **The scope returns only after every child has returned.** Its result is `Ok()` if every child returned `Ok`;
  otherwise the first `Err` (in the order the children returned), after the first `Err` has cancelled the others.
- **The body is a block** of the awaiting function, not a closure (ADR 0031 §6.6): `s` is not a local, and names the
  scope only in `s.spawn(…)`. `return`, `?`, `break` and `continue` cannot leave the body (**N0214**).
- **The scope-loan rule**, on the children's captures (§36.2), local by local:
  - every child's captures are borrowed from its `spawn` until the scope returns, and the awaiting function is
    suspended from the body's end until then;
  - two children capturing one local where either changes it are **N0241**;
  - a statement of the body that uses a local a child has captured is **N0241**;
  - a child that captures one of the body's own locals, which end when the body does while the child may still run,
    is **N0344**: a child borrows from the function that awaits the scope, never from the body.
  - **Copies** (ADR 0033): a child holds its own copy of each local it reads and does not change whose type is
    `Copy`, whoever owns it, taken when it is spawned. A body local may be captured so, which is how a loop spawns a
    child per iteration (`for (k in 0..v.length) { let r = borrow v[k]; s.spawn(async () => await f(r)); }`). A
    child's frame holds its own copy of its closure's environment, made when it starts.
  - **What a child holds lasts until the scope returns** (§3.2): every loan a child's environment carries, from a
    copied borrow or a borrow moved in, is live from its spawn until the scope's wait, in every iteration of a loop
    that spawns. So the body cannot change what a child borrows (N0240, N0241), and a child cannot borrow a local of
    one iteration of the body (N0243 when it ends, N0240 when the next iteration makes it again). The borrow checker
    holds each spawn's environment until its scope's wait, and `Builtin(AsyncScopeStart, [site])` at the body's start
    ends what the scope's previous run held (intermediate-representation.md).
  - **`async move () => …`** (§3.3) moves every capture into the child's frame, as a `move` literal moves into its
    environment (§36.5): the body cannot use what it moved (N0250), and the child drops what it owns when it returns
    (a cancelled child returns early). A child that cannot be started (no frame) drops it at once. A borrow may be
    moved in, and is held until the scope returns as a copied one is; it makes the environment scoped (§25). The
    child's body runs once, so it may move its captures out (§36.5, ADR 0074 §2.3).
- **No `Send` or `Share` check** applies to children: they run on the scope's own thread (ADR 0031 §3.5).
- There is no detached task: every task a program starts has returned before `Async.run` returns.

**Task sets** (ADR 0053): children started while the set runs, from any function the set is passed to.

- **`await Async.tasks(limit, oom, async (set) => …)`** is `Result<void, E>`, `E` being `oom`'s type, which must be
  `Copy` (N0268) and `Send` (N0334; ADR 0131: the body is a function value called with a borrow of the set, so an
  `E` that could hold a loan could hold one of the set). It is a call of lib/core's `AsyncTasks<E>.run` (ADR 0037): the body runs in the awaiting task, as
  the set's owner, with `set: borrow TaskSet<E>`, and may pass the set to the functions it calls. When the body has
  returned, the set waits for every child. Its children's tasks and frames come from the system heap, so it is hosted
  only (N0293). **`await Async.tasksIn(alloc, limit, oom, body)`** takes them from `alloc`'s allocator type instead
  (an allocator, N0263), as `Async.scopeIn` does, in every profile: lib/core's `AsyncTasksIn<E, A>.run` gives the set
  its allocator when it starts, so a spawn in any function uses it.
- **`await set.spawn(async move () => …)`** starts a child of result `Result<void, E>` and is `Result<void, E>`: while
  `limit` children run, the task waits for one to return. **`await set.spawnSend(child)`** is the same, but the child
  may run on another worker of `Async.runWorkers` (ADR 0038): each capture and `E` must be `Send` (N0334); a set from
  `tasksIn` with a user allocator starts it on this worker, since its frame is freed where it returns. Once the set or its task is cancelled, or if the child's
  frame cannot be allocated, it starts nothing and is `Err(oom)`; the set goes on. **`set.trySpawn(child)`** is `bool`,
  false instead of waiting (or once cancelled, or with no frame); it is not awaited. `set` is a local or parameter of
  type `TaskSet<E>` or a reference to one. Not awaiting `spawn` is N0342; a child that is not an `async move` literal
  with no parameters is N0209.
- **A child owns what it captures** (N0349): each capture is moved or copied, and its type holds no loan (no reference,
  slice, `StringView`, or struct with region parameters), since a child may outlive the code that started it. So a
  child cannot capture the set: shared state goes through `Arc` or a `Channel`, or values are passed down.
- **Errors.** A child's `Err` cancels no sibling; the set keeps the first. The body's `Err` cancels every child. The
  set's result, once the body and every child have returned, is the body's `Err`, else the first child's, else `oom`
  if a child's frame could not be allocated, else `Ok`. A cancellation of the set's owner reaches every child (§40.7),
  since the owner is the task that awaits the set.

### 40.6 Frames
- Each async fn or async closure has a **frame**: its parameters, the locals it needs across a suspension point (or
  borrows), storage for what it waits on (the awaited task's frame, shared by every await site), its result and its
  resume state. Its size is known at compile time, and `ceesafec build --explain-frames` reports it (c-backend.md §3a).
- **A frame is placed once and never moves.** The root frame of `Async.run` is in its caller's storage. An awaited
  task's frame is in its awaiter's frame. A child's frame is from its scope's allocator, and `race`, `all` and `shield`
  embed their children's. So every reference into a frame is valid until its task returns.
- **A frame is destroyed only after its task returns.** Cancellation never destroys a frame (§40.7). Its locals are
  dropped as the task returns, in the order of §14.
- Lowering: `intermediate-representation.md` (`StartTask`, `Await`, `Park`) and `c-backend.md` (frame structs and
  resume functions).

### 40.7 Cancellation
- **Cancelling a task sets its flag.** A scope cancels its children when one fails or one cannot start (§40.5), `race`
  and `all` cancel the other child, `timeout` and `deadline` cancel their body at the deadline (ADR 0046), and the
  runtime may cancel a root task (the `CEESAFE_CANCEL_AT` sweep,
  `testing.md`). The flag is inherited: an awaited task shares its awaiter's, and a scope's children are cancelled with
  the task that owns the scope. A cancellation wakes the tasks it reaches that wait on a deadline, a descriptor or a
  cancellable wake, so they see it; a task it does not reach is left parked (bug B5: every waiting task used to be
  woken, to retry and park again, at every cancellation).
- **Only the library's waiting operations observe it,** together with `Async.checkpoint` and `Async.isCancelled`: a
  cancelled task's next such operation returns `Err(AsyncError.Cancelled)` at once, or, for an operation already
  waiting, as soon as it can do so safely (a completion-based read first cancels and waits for the kernel's operation).
  Code between them runs normally, so cancellation is visible only at an `await`.
- Cleanup is ordinary code: `?` returns the error, and the frame's locals are dropped as the task returns.
- **`Async.shield(ms, body)`:** within `body`, the library's operations ignore the flag. Once `ms` milliseconds have
  passed since the shield began, they return `Err(AsyncError.TimedOut)`, never `Cancelled`. After the shield the flag
  is observed again.

### 40.8 The interpreter and determinism
- The interpreter runs tasks on one thread with a virtual clock (timers fire in deadline order without waiting; the wall
  clock, §26.11, is 2000-01-01 plus it) and a
  run order fixed by a seed. A program whose output does not depend on timing prints the same in C and in the
  interpreter. Bytes on a socket come in real time, so while a task waits on one, the interpreter waits for the
  sockets before the clock jumps to a deadline: for the virtual time left to it, at most 100 ms of real time. A read
  whose bytes another task wrote just before is so not overtaken by a later deadline. It has one worker: `Async.runWorkers(n, …)` is `Async.run`, and `spawnSend` is `spawn` (ADR 0038). A
  program's output must not depend on which worker ran what.
- **Profiles** (profiles.md §4, ADR 0039): in the freestanding profile the executor runs over its environment's hooks.
  Children need `Async.scopeIn`, and threads and I/O stay hosted.

Diagnostics: N0341 (`await` outside an async fn or async closure), N0342 (a task that is not awaited, run or spawned,
or an operand of `await` that is not a task), N0343 (recursion through `await`), N0344 (a spawned child that captures
the scope body's own locals), N0345 (`Async.park` or `Async.waker` outside the library); N0295 (blocking in async
code, `await` while a `@context(atomic)` value is live, `Async.run` in async code); N0241 (conflicting captures of a
scope's children); N0334 (`Async.blocking`'s captures and result, and `spawnSend`'s captures, error type and allocator).

### 40.9 Allocation budgets (ADR 0170)
- `Budget.enter(bytes)` (lib/std): `Result<Budget, AllocError>`. The `Budget` is a move type that needs drop; while
  it lives it is the **current budget** of the code that runs: of the task, in async code, and of the thread
  otherwise. Dropping it makes the budget it was entered in current again.
- **An allocation that would take what the current budget holds over its limit fails**, as an allocation fails
  when the system has no memory: `Err(AllocError.OutOfMemory)` from `push`, `Box.create`, `String.append` and the
  rest. Nothing else changes, so the code that handles a failed allocation handles this one. Code that unwraps an
  allocation (`push(x)!`) panics, and a panic ends the process (§14.5), under a budget as outside one.
- **What is held** is the sum of the sizes of the blocks of the system allocator (and `FailingAllocator` and
  `SecretHeap`, whose blocks count with their header, §42.2) that were
  allocated while the budget was current and are not yet freed, as the C library sizes them. A block freed while a
  budget is current is taken off it, whoever allocated it, never below zero. A block that is freed where no budget
  is current stays counted until the budget ends: the count is then too high, never too low. Memory a C library
  allocates for itself is not counted.
- **Tasks.** A task is made under the budget that is current where it is made (`Async.all`, `Async.race`, a
  scope's `spawn`), and the budget stays the task's across every `await`, on whichever worker runs it. A thread
  started under a budget (`Thread.spawn`) is not under it.
- **Nesting.** A budget entered while another is current counts against both, and fails at whichever limit is
  reached first.
- `Budget.held()` and `Budget.limit()`: `usize?`, the current budget's, `null` where none is current.
- **Cost.** A program that enters no budget allocates as before (ADR 0101's inline path). While any budget lives
  in the process every allocation and free goes through the runtime's functions.
- **Where.** Hosted only. `Budget.enter` is `Err(AllocError.OutOfMemory)` where a block's size cannot be told:
  under a host's allocator hook (§42), on CosmoOS. Under `ceesafec run --interp` a budget is entered and left and
  holds nothing back: `held()` and `limit()` are `null` there.

### 40.10 Isolated tasks (ADR 0175)
- **`await set.spawnIsolated(crashed, async move () => …)`** is `set.spawn` (§40.5) for a child that is the root
  of an **isolation unit**. `crashed` is an `E`. The result is `Result<u64, E>`: a number that names the child,
  or `Err(oom)` as `spawn`'s. The number is 0 if there was no memory to isolate the child, which then is an
  ordinary one. Hosted only.
- **`set.trySpawnIsolated(crashed, async move () => …)`** (amendment 1) is `trySpawn` for such a child: `u64?`, its
  number, or `null` when the set is full or cancelled, the child then not started. Its child follows the same rules.
- **The unit** is the child and every task made under it, by it or by them: what it awaits, the children of its
  `race`, `all`, `shield` and `timeout`, of each `Async.scope` and task set opened in it. An isolated child started
  inside a unit is a unit of its own, and ends with the outer one. A unit's tasks run on the worker that started
  it: `spawnSend` inside one is `spawn`.
- **A panic in a task of a unit ends the unit and nothing else**, where a panic elsewhere ends the process
  (§14.5):
  - no task of the unit runs again, whatever would have woken it;
  - the set counts the child as returned with `Err(crashed)`: it cancels no sibling, and the set keeps the first;
  - each `Mutex` and `AsyncMutex` a task of the unit holds is poisoned and released (§38.3);
  - **nothing the unit held is freed, dropped or closed**: its frames, its blocks, its descriptors, its channel
    handles. What can still reach them finds them as they were. The bytes are counted.
- **It ends the process, as any panic, when** the task holds a `Critical`; when C's frames lie between the
  executor and the panic (a `@callback` or an export that C called since the task was resumed), or the panic is on
  another thread than the one that runs the task (`Async.blocking`'s closure); or the panic is the runtime's own.
- **The child's captures** hold no loan (N0349) and are `Send` (N0334): what it shares with its parent is then
  only what is safe to leave half way, or is the program's to mark.
- **`Critical.enter()`** (lib/core) is a value: while it lives in a task of a unit, a panic in that unit ends the
  process. It is for a change to shared state that has no lock: several atomics that must agree, words of shared
  memory, anything through `unsafe`. Outside a unit it does nothing.
- **What is reported.** The panic's line, with the unit: `ceesafe panic: index out of bounds at serve.cee:214:9
  (isolated task 5731: ended alone)`; the panic hook (ADR 0088), with `isolated_task` set. `set.crashes()` is how
  many of the set's isolated children have trapped. `Isolation.watch(set, channel)` (lib/std) has each put in a
  `Channel<TaskCrash>` without waiting: `task`, `kind()` (a `PanicKind`) and `leakedBytes`; one that does not fit
  is counted (`set.missedCrashes()`). `Isolation.report()` gives the process's `crashes` and `leakedBytes`.
- **One isolated child cancelled** (ADR 0319). `set.cancel(task)`, with the number `spawnIsolated` or
  `trySpawnIsolated` returned, cancels that child and every task under it as the set's own cancellation would
  (§40.5, §40.7: each sees `Cancelled` at its current or next wait, after any shield), and no other. It is true if
  the child was running; false if it had ended or trapped, for 0 (a child that could not be isolated), and for a
  number that is not this set's child. The child's result is its own, given to the set as any child's is. Plain
  children (`spawn`, `trySpawn`) have no number and are not cancelled alone.
- **What `leakedBytes` counts** is what the unit's budget holds at the trap: what its tasks allocated and did not
  free, its root's block (its task and frame, with the captures in it), and what its maker said it gave it with
  `Isolation.given(task, bytes)` (lib/std) after starting it: buffers the maker allocated and moved into its captures
  (ADR 0290). `given` adds to the live child's count only; a child that has ended or crashed, or is not one begun on
  this thread, is left as it is.
- **`stream.closer()`** (lib/std, `AsyncTcpStream`) is a `StreamCloser`, a second hold on the stream's socket:
  `shutdown()` ends the connection for the peer whoever holds the stream. An owner keeps it for a connection it
  gives to an isolated child. Once that child has crashed, `unsafe closer.closeCrashed(crash)` closes the stream's
  own descriptor, which the crash would otherwise leave open for the life of the process (ADR 0289): `Ok(true)` if
  closed, `Ok(false)` if left open because the number was closed since the closer was made (its close epoch moved;
  on Linux, also when its inode is not the hold's; on Windows, the socket id's count of closes), a task of a live
  unit waits on it, or the platform cannot tell (the interpreter). Its `Safety:` is the caller's: the stream was given
  to that child and never left it.
- **Cost.** A program with no isolated child runs the code it ran. While a unit exists, every allocation goes
  through the runtime's functions (as under a budget, §40.9), each resume of a unit's task sets a jump point, and
  each entry from C is counted.
- **The interpreter** does the same, so a program's handling of a crash runs under `ceesafec test`. There
  `leakedBytes` is 0 (so `Isolation.given` does nothing), and `closer()` is `Unsupported`.
- **Under `ceesafec test`** a crash is the child's, not the test's: its panic line does not make the test panicked,
  and the blocks the crashed units still reach at the end, what they captured included (`ceesafe alloc: isolated
  leaked=<k>`, memory-model.md), are not its leak (tooling.md, the test outcomes; amendments 1 and 2).

### 40.11 A bound on running without waiting (ADR 0186)
- **`Async.runBound(ms, mode)`** sets the program's bound: one resume of a task, from the executor taking it to the
  task waiting or returning, may last at most `ms` milliseconds (`u64`; 0, the default, is none). `mode` is a
  `RunBound` (lib/core): `RunBound.Count` or `RunBound.Panic` (below). The result is `bool`: `false` in a build
  without polls, where nothing sees the bound. It may be called again; the latest bound is the program's. Hosted
  only (N0293).
- **`await set.spawnIsolatedBound(ms, crashed, async move () => …)`** and **`set.trySpawnIsolatedBound(ms, crashed,
  …)`** are §40.10's isolated starts with the unit's own bound, `ms: u64`, in place of the program's: every task of
  the unit has its innermost unit's bound, else the program's. Their results and rules are `spawnIsolated`'s and
  `trySpawnIsolated`'s (N0209 for a child that is not a literal, N0205 for a bound that is not a `u64`).
- **Polls.** A build with polls (`polls = true` in the root manifest, `--polls`, or `--cflag -DCEE_POLLS=1`: tooling.md
  §4.1, ADR 0190) has a poll wherever a task could run without end: at the head of every block a retreating edge of a
  function's graph targets (a loop's header), and at the entry of every function on a cycle of the call graph, a call
  through a function value, a closure or a `dyn` method counting as a call to every function that may be its target. An
  innermost counted loop (a `for` over a range or a sequence, with no loop in its body) whose end is known only when it
  starts polls once on entry and then once every 1 024 iterations; one whose bounds are constants at most 1 024 apart
  has no poll, since it ends by itself. A function or method marked **`@noPoll`** has none (it takes no arguments:
  N0290). A build without the macro has the polls' places in its C, but they compile to nothing, and the program's code
  is what it would be without them (c-backend.md §3b). The freestanding profile has none (`CEE_POLLS` there is the C
  compiler's error).
- **A task past its bound** is caught at its next poll, between its bound and about a quarter of it later, never
  before it:
  - **in an isolated unit**, it panics with `PanicKind.Overran` (§14.5), and §40.10 ends its unit alone: `ceesafe
    panic: a task ran 312 ms without waiting, past its bound of 250 ms at parse.cee:88:9 (isolated task 17: ended
    alone)`. Holding a `Critical`, or under C's frames, it is ended at the first poll outside them;
  - **in no unit**, with `RunBound.Count`, it is counted and a line says so on standard error (`ceesafe overrun:
    …; counted, not ended`), once a resume, and it goes on; with `RunBound.Panic` it panics, which ends the process.
- **`Async.overruns()`** (`u64`) is how many tasks ran past their bound, ended or not.
- **Not caught:** a task blocked or computing in C, or in a system call (its next poll after the call sees it);
  `Async.blocking`'s closures, which run on other threads; the runtime's own operations. A task past its bound is
  ended, not paused; under a slice (§40.12) a task of an isolated unit is paused first, and the bound counts its
  slices.
- **The interpreter** has the same rule with fuel, since its clock (§40.8) does not move while a task computes: a
  resume may take 10 000 steps (block transitions and calls, outside `@noPoll` functions) for each millisecond of
  its bound. `Async.runBound` is `true` there.

### 40.12 Slices: an isolated unit paused, not ended (ADR 0189)
- **`Async.runSlice(ms)`** sets the program's slice: one resume of a task of an isolated unit (§40.10) may run `ms`
  milliseconds (`u64`; 0, the default, is none) before it is **paused** at its next poll that may pause, and the
  executor runs its other tasks. The result is `bool`: `false`, and nothing changes, in a build without polls
  (§40.11) and on a target with no stack switching (32-bit targets; freestanding builds have no polls). It may be
  called again; the latest slice is the program's. Hosted only (N0293).
- **A paused task** goes on from its poll when its turn comes again: it is put at the back of its executor's ready
  queue, after the tasks that what came meanwhile readied (descriptors, wakes, timers), and it resumes on the thread
  that paused it. Its frames stay where they are: a resume under a slice runs on a stack of its own, 8 MiB of address
  space with a guard page, whose overflow ends the process as the thread's would. A task in no unit is never paused.
- **Where it is not paused.** A poll pauses only where all of these hold, else it lets the task go on and a later poll
  asks again: the unit holds no `Critical` and no `Mutex` (lib/std's blocking lock; an `AsyncMutex` may be held), no
  C frames are between the executor and the poll, the poll is not inside a nested `Async.run`, and its function calls
  no C function itself. A poll in a function that does (an `extern "C"` function or a C function pointer) is
  `CEE_POLL_END`: it may end its task past the bound, never pause it (c-backend.md §3b).
- **With a bound** (§40.11), the bound counts the time one resume has run, measured over its slices at each pause,
  not the time it waited paused (ADR 0193): a unit past it is ended with `PanicKind.Overran` as before, at most about
  a slice late. A slice alone lets a unit compute without end,
  sharing its thread.
- **Readiness ends a slice** (ADR 0203): a resume that has run 200 µs or more is also paused, at its next poll that
  may pause, once its thread's reactor has events to collect (a request, a reply, a wake), so the tasks they wake do
  not wait for the rest of the slice. Windows keeps the time alone.
- **`Async.pauses()`** (`u64`) is how many times a task has been paused. A pause writes nothing to standard error.
- **The interpreter** takes a slice and pauses nothing: its clock does not move while a task computes (§40.8), so a
  pause would change nothing a program can see. `Async.runSlice` is `true` there, and `Async.pauses()` is 0.

### 40.13 Task-local values (ADR 0366)
- **A key** is a static of type `TaskLocal<T>` (lib/std, hosted), made by `TaskLocal<T>.create()`, a constant:
  `static REQUEST: TaskLocal<Request> = TaskLocal<Request>.create();`. `TaskLocal` is `@noncopy`: the key is its
  address, so it is used where it is, never copied out (N0251). `T` must be `Share` (N0334): the value is read from
  other threads (a `spawnSend` child, an `Async.blocking` closure).
- **`KEY.scope(value, body)`** binds `value` for `body`, a closure with no parameters, and returns the body's result.
  It is `@effectsOf(body)` (§32.5): with an async closure it is awaited, `await KEY.scope(v, async () => …)`, and binds
  the value for that task; with a plain closure it binds it for the code the closure runs, on this thread or task.
  The value moves into the call and is dropped when it returns, after the body, also a body that ends cancelled
  (§40.7). An inner `scope` of the same key hides the outer one for its body. A block body that returns `Ok()` names
  the result type, which its `return` cannot give: `KEY.scope<Result<void, AsyncError>>(v, async () => { …; return
  Ok(); })`.
- **`KEY.with(f)`** calls `f` with a borrow of the innermost value bound to the key where it is called, and is
  `f`'s result as `R?`: null where none is bound. `f` may be an async closure (`await KEY.with(async (v) => …)`). The
  borrow lasts for `f`'s call: `f` cannot return it (N0245) or store it, or a view of it, where it outlives the call
  (N0272). With an `f` that returns nothing, `R` is `void` and the result a unit optional (§15, ADR 0394): `Some()`
  where a value was bound and `f` ran, null where none was; `KEY.with(f).isSome()` asks which, and a statement
  `KEY.with(f);` discards it. `KEY.get()`, for a `Copy` `T`, is a copy of the value, `T?`;
  `KEY.isSet()` is whether one is bound.
- **Who sees a binding.** The body, everything it calls and awaits, and what it starts while the binding stands: a
  child of `Async.scope` (`spawn`, `spawnSend`, on any worker of `Async.runWorkers`), of `race`, `all`, `timeout`,
  `deadline` and `shield`, an `Async.blocking` closure, and the root task of an `Async.run` made in the body. A child
  of a task set (ADR 0053) sees what the task that began the set saw then, not a binding made inside the set's body,
  which may end before the child. A thread (§38.2) starts with none. Another task's bindings are never seen. A child
  can outlive no binding it sees: each of these is joined, or its set ended, before the `scope` that bound it returns.
- **Runtime.** Each binding is a record in the frame of its `scope` call (task frames never move, §40.6); the running
  task's list of them is a field of its task record, and a thread outside tasks has one of its own. A task gets its
  maker's list when it is made, and a blocking worker the waiting task's for the call. Nothing is allocated and
  nothing is copied; a lookup walks the list. The interpreter keeps the same lists.

## 41. Interior mutability: `RawCell`, `Cell`, `RefCell` and `OnceCell` (ADR 0084, ADR 0096)

A shared loan freezes the value it borrows (`ownership.md` B2), with one exception: the contents of a `RawCell`. The
three cells are lib/core types (`lib/core/cells.cee`), in every profile. A type that reaches a cell is `Send` when its
contents are, never `Share` unless the path to the cell passes through a library `@threadSafe` type (§38.1): so a
cell captured shared by `Thread.both` (N0334), `Arc<Cell<u32>>` (`Arc`'s `T: Share`, N0334) and
`static C: Cell<u32>` (N0337, §39.2) are refused.

### 41.1 `RawCell<T>`: the primitive
- A struct declared `@interiorMutable` and `@noncopy` in lib/core. `@interiorMutable` is accepted only in lib/core's
  own files (N0290 elsewhere), and user code may not claim `@threadSafe` for a type holding one. A `RawCell<T>` has
  `T`'s size and alignment (one field).
- **Never Copy.** A cell, and every struct or enum holding one, is a move type (`@noncopy`, §14.1): a copy would read
  the contents behind a live guard's back. A copy of a `Cell` is `Cell<T>.create(c.get())`.
- `RawCell<T>.create(v)`; `c.pointer()` (`borrow this`) returns `*mut T`, safe to take and `unsafe` to use;
  `c.getMut()` (`borrow mut this`) returns `borrow mut T`; `c.intoInner()` (`this`) returns `T`.
- **The rule it changes** (amending `ownership.md` B2, `unsafe.md` §2's `p.write` and `Ptr.toBorrowMut` rows and its
  pointers made from references, and ADR 0010): the `T` inside a `RawCell` may be read and written through
  `c.pointer()` while shared loans of the cell, or of a value that holds it, are live. A `borrow mut` of the cell still
  excludes every other access (B1). Unsafe code still must not make two live `borrow mut T` from the pointer, nor
  write while a `borrow T` made from it is live.
- `T` may not hold loans (a reference, view, closure or other scoped type, §19.1): **N0351**, "a cell of a
  loan-holding type", reported at the type that names the cell, also when the cell is inside a generic struct
  instantiated with such a type. The raw-pointer rule of §27.1 already forbids the pointer; refusing at the type avoids
  needing variance for regions.
- **C.** A `borrow T` stays a `const T *`, which C allows to be written through when the object is not `const`; no
  value that holds a `RawCell` in its own storage is declared `const` (an exported immutable static, §39.5), and a
  cell is never a tracked local (`optimisations.md` §2.3).
- In the interpreter a cell is ordinary memory.

### 41.2 `Cell<T: Copy>`
- `Cell<T>.create(v)`; `c.get()` returns a copy of the contents; `c.set(v)` stores `v`; `c.replace(v)` stores `v` and
  returns the old contents; these take `borrow this`, so any number of shared loans of the cell coexist with them.
  `c.getMut()` (`borrow mut this`) lends `borrow mut T`, and `c.intoInner()` (`this`) returns the contents.
- `T` is bounded `Copy` on the struct (an inherent impl cannot add a bound, §21.1): `Cell<Box<u32>>` is N0268. A
  non-Copy value that is replaced or taken through a shared reference is a `RefCell<T?>` (§41.3).
- No method lends a reference to the contents, so a change is never seen through a stale reference, and a call
  between two methods, such as a re-entrant callback that sets the cell through a second shared reference, is
  harmless. A Copy `T` has no `drop`, so `set` runs no user code.
- **`==` and `!=`.** Two `Cell<T>` compare their contents, `a.get() == b.get()`, when `T` has the operator (numbers,
  `bool`, fieldless enums, raw pointers, arrays and cells of them): N0207 otherwise.
- `get` is one load and `set` one store through the cell's pointer, in functions small enough for the C compiler to
  inline. A cell's value is never a tracked fact (`optimisations.md` §2.3).

### 41.3 `RefCell<T>`: checked shared and exclusive access
- `RefCell<T>.create(v)`. Its state is one `Cell<isize>` beside the contents: 0 free, `n > 0` readers, −1 writing.
- `c.read()` returns a `CellRef<T>` and `c.write()` a `CellRefMut<T>` (`borrow` is a reserved word, so Rust's
  `borrow()` and `borrow_mut()` are `read()` and `write()`). Both take `borrow this`. Each guard is a scoped struct
  over a region of the cell, written like `MutexGuard` (§38.3): `CellRef`'s `data()` (`borrow this`) lends
  `borrow T`, `CellRefMut`'s `data()` (`borrow mut this`) lends `borrow mut T`. Dropping a guard gives the access
  back.
- **On conflict it panics** with "cell already borrowed": `write` while any guard is live, `read` while a
  `CellRefMut` is (or when the reader count would pass 2^31 − 1, the same on every target). A program's call is
  checked at the call, so the panic names the program's line, in both back ends; in a freestanding program it is an
  explicit panic (`CEE_PANIC_EXPLICIT`). Panic is abort (OD-5).
- `c.tryRead()` and `c.tryWrite()` return the guard, or `null` in the same cases.
- `c.replace(v)` stores `v` and returns the old contents, and `c.take()`, on a `RefCell<T?>` only, returns them and
  leaves `null` (lib/core's `RefCellTaking<T>.take`). Both panic as `write` does. The old value is moved out before
  they return, so its `drop` runs in the caller with no guard live, and may use the cell again. `c.getMut()`
  (`borrow mut this`) and `c.intoInner()` (`this`) need no check. `RefCell` has no `==`: it would take a read guard
  and could panic.
- **Why it is sound.** A guard is scoped to the cell (§25.4), so it cannot outlive it (N0243), be stored past it, or
  cross a thread (scoped types are not `Send`). The reference `data()` lends is tied to the guard (§13.5), so the
  B-rules end it before the guard's drop resets the state. The cell cannot be copied behind a guard's back (§41.1).
- **Guards made in a condition.** An `if` or `while` condition is its own statement (§14.5): a guard that is one of
  its temporaries ends once the condition is evaluated, before the body or the `else` block runs, and on every pass
  of a `while`. So `if (c.read().data().isEmpty()) { … } else { c.write()… }` does not panic, nor does an `if`
  expression whose branch writes. A `match` scrutinee's temporaries live until the end of the `match` (§18.4), as
  Rust's do. `e is P` (§15.4) follows the same rule: a guard made in its condition ends with the condition, or, when
  a binding borrows from it, with the then-branch or the pass of the `while` body, never in the `else` block.
- **Across `await`.** A local guard live where an async fn or async closure may suspend is warning **N0405**:
  another task resumed meanwhile panics on the same cell. A local counts if it holds a guard in its own storage or in
  what it owns: a struct or enum field, an optional, an array, a `Box`, a `Vector`, a `StableVector`, a `SlotMap`, or
  a closure's environment. Tasks that cross threads already need `Send` captures, and a guard is not `Send`.
- A `RefCell` in a task frame is fine (frames never move, `ownership.md` A1).

### 41.4 `OnceCell<T>`: written once, then lent (ADR 0096)
A cell that holds nothing or one `T`. It is filled at most once through a shared reference, and from then on lends
`borrow T` for as long as the cell is borrowed, with no guard: a value built on first use, such as an index a
struct keeps beside its data. `OnceLock<T>` (§38.3) is the same for values that threads share.

| Member | Type | Does |
|---|---|---|
| `OnceCell<T>.create()` | `OnceCell<T>` | an empty cell |
| `c.get()` | `borrow T?` | the value, or `null` while the cell is empty |
| `c.getOrInit(init)` | `borrow T`; `init: borrow mut fn() -> T` | the value; an empty cell runs `init` and stores its result first |
| `c.tryInit<E>(init)` | `Result<void, E>`; `init: borrow mut fn() -> Result<T, E>` | fills an empty cell; on `Err` the cell stays empty and the error is returned; a full cell is left alone and `init` does not run |
| `c.set(value)` | `Result<void, T>` | stores `value` in an empty cell; otherwise gives the value back |
| `c.getMut()` | `(borrow mut T)?` | the value, through an exclusive borrow of the cell |
| `c.take()` | `T?` | the value, leaving the cell empty; through an exclusive borrow |
| `c.intoInner()` | `T?` | the value, the cell consumed |

- **Why it is sound.** No method writes a full cell through a shared reference: `set` refuses, and an initialiser
  runs only in an empty cell, which has lent nothing. `take` and `getMut` need the cell exclusively, when no
  `borrow T` from it can be live (B-rules). So a `borrow T` from the cell never sees a change.
- **An initialiser that asks its own cell** panics, "cell initialised recursively": it would read a value that is
  not there yet.
- **A fallible initialiser.** Allocation can fail, so most initialisers return a `Result`. `tryInit` fills the cell
  or returns the error, and `get()!` or `getOrInit` then lends the value. It does not return the reference itself:
  a reference inside a `Result` cannot name which of two reference parameters it is borrowed from (§25.6, N0246).
  `E` is written at the call when the closure's result does not give it: `c.tryInit<AllocError>(() => build())`.
- **Drop.** The cell drops its value, if it has one.
- Like the other cells it is `Send` when `T` is and never `Share`: it is refused in a `static` (N0337) and in an
  `Arc` (N0334).

## 42. Secrets: `Secret.wipe` and `SecretHeap` (ADR 0197)

A key's bytes are left behind wherever a program, or the C compiler, stops using them: a local a `drop` zeroes with
plain stores (the C compiler removes stores no later read observes, C11 5.1.2.3), a buffer a vector outgrew, the
place a value was moved from. CeeSafe gives a key type two tools: `Secret.wipe`, a wipe the C compiler keeps, for the
bytes a value holds inline, and `SecretHeap` (§42.2), an allocator whose blocks are wiped before they are freed, for
keeping the secret in one place a move does not copy. What either guarantees, and what neither can, is listed in
§42.3. For code that computes on secrets, `Secret.barrier` (§42.5) keeps the C compiler from turning a mask back into
a choice it might branch on.

### 42.1 `Secret.wipe(mut place)`

```ceesafe
struct Schedule {
    words: [u32; 60];
    rounds: u32;

    drop {
        Secret.wipe(mut this.words); // every byte zero, and the stores kept
        Secret.wipe(mut this.rounds);
    }
}
```

- `Secret.wipe(mut place)` sets every byte of the place to zero, through the runtime's `ceesafe_wipe(&place, sizeof
  place)` (§2.1 of the ADR): a store of zeros followed by a compiler barrier that takes the pointer, so neither the C
  compiler nor a link-time optimiser removes it. It returns `void`.
- `Secret.wipe(mut bytes[a..b])`, the slice form, wipes a mutable slice's elements: their count times their size. A
  `SliceMut<T>` binding is written `mut s`.
- **Zeroable types.** The place's type, or the slice's element type, must be one whose every value may be all zero
  bytes: an integer, a float, `bool`, a raw pointer, an array of a zeroable type, or a struct with no `drop` whose
  fields are all zeroable. All zero bytes are then a value of the type, so the place stays readable and nothing is
  `unsafe`. Any other type (an enum, an optional, a reference, a box, a vector, a type parameter, a struct with a
  `drop` or with a field that is not zeroable) is **N0365**, which names the first field that is not.
- A struct with a `drop` is wiped field by field, from its own `drop` (`Secret.wipe(mut this.key)`): the value
  itself is not zeroable, as zero bytes would be dropped as if they were it.
- It has no effects (`@effects()`): a `drop`, async code, a `debugAssert`'s callee and the freestanding profile may
  call it. The interpreter sets the bytes to zero.
- `Secret` is a built-in name like `Console` (§2): a package's own item named `Secret` hides it.

### 42.2 `SecretHeap`

```ceesafe
struct MasterKey {
    id: u32;
    key: Box<[u8; 32], SecretHeap>; // a Vector<MasterKey> moves pointers only
}
```

`SecretHeap` is the third built-in allocator type (§18.1): a field-less Copy struct, passed to the runtime as
`CEE_ALLOC_SECRET` (4). Every container that takes a built-in allocator takes it: `Box<T, SecretHeap>`,
`Vector<T, SecretHeap>`, `String<SecretHeap>`, `SlotMap<T, SecretHeap>`, `StableVector<T, SecretHeap>`, and an
`Arena` made with `SecretHeap {}`. A box's bytes do not move when the box does, only its pointer, so a key kept in a
`SecretHeap` box has one copy, in one block.

- **A block is wiped before it goes back.** A free of a `SecretHeap` block sets it to zero whole (with
  `ceesafe_wipe`, §42.1), then gives it to the platform allocator or the host's hook. Each block carries a header of
  `CEE_HEAP_ALIGN` bytes (16 or more) that holds its size, so the wipe needs nothing from the C library.
- **Growth never uses `realloc`.** A `SecretHeap` buffer grows by allocating the new block, copying, and freeing (so
  wiping) the old one. A failed growth leaves the old block live and unchanged, as for the other allocators (one
  attempt).
- **Slots given up are wiped.** `pop`, `truncate`, `clear`, `remove`, `swapRemove`, `retain` and `resize` down on a
  `SecretHeap` vector or string, and `remove` on a `SecretHeap` slot map, set the slots they vacate to zero after
  the element is moved out or destroyed, so a live buffer holds no bytes of an element it no longer has.
- **Never stack-placed.** Placement (`c-backend.md` §2.2) leaves `SecretHeap` boxes on the heap, as it does a user
  allocator's: their bytes never take a stack slot.
- **Never on the fast path.** The runtime's inline `malloc`/`free` path (ADR 0101) is for `SystemHeap` alone.
- **Counted like the others.** The allocation report's `live`, `CEESAFE_FAIL_ALLOC_AT`, `ceesafec test --sweep alloc`
  and allocation budgets (§40.9; a block counts with its header) include it. `FailingAllocator.failAfter` does not.
- **Not given to C.** `Vector.intoForeign` and `Vector.fromForeign` (§23.3) of a `SecretHeap` vector are N0263: C
  would free the block with its own `free`, unwiped and past the header.
- `SecretHeap` is a reserved name (§2).

### 42.3 What is and is not guaranteed

**Guaranteed** on every target, at every optimisation level, link-time optimisation included:
- every `SecretHeap` block is all zeros before it is returned to the platform allocator or the host's hook, by a
  free, by growth, or by a container's drop;
- every slot a `SecretHeap` container vacates (§42.2) is zeroed;
- every `Secret.wipe` is performed, at the place named.

**Not guaranteed:**
- **registers**, general and vector, and the C compiler's own temporaries and spills;
- **places a program copies to itself**: a `[u8; 32]` local it reads a key into, a moved inline value's old slot
  (the reason to keep keys in a box);
- **swap and hibernation**, which may write pages to disk, and **core dumps**, which include live secret blocks
  (servers should turn core dumps off: `RLIMIT_CORE` 0, Linux `prctl(PR_SET_DUMPABLE, 0)`; and use encrypted swap);
- **`fork`**: a child gets copies of the pages;
- **the kernel's and other processes' view** of the memory (ptrace, `/proc/pid/mem`).
- **constant time**: `Secret.barrier` (§42.5) guides the C compiler; whether an instruction takes the same time for
  every value is the CPU's business (on Arm, DIT; on x86-64, Intel's list of data-operand-independent instructions).

`mlock` and `MADV_DONTDUMP` are not used: they would need a page allocator for secret blocks (ADR 0197 §5 question
4).

### 42.4 Checking it: the freed-block scan

`ceesafec test --scan-freed` (and `CEESAFE_SCAN_FREED=1` for a built program) keeps every freed block of every
CeeSafe allocator in a quarantine, as it was at its free and never reused, and makes growth allocate, copy and free
for every allocator, so the C library's `realloc` frees no block out of sight. lib/std's
`Testing.freedHolds(pattern: Slice<u8>) -> bool` is whether a kept block holds the bytes of `pattern`; it is `false`
while the scan is off. The interpreter keeps its own freed blocks the same way, so `ceesafec test --interp
--scan-freed` agrees. A test shows that `SystemHeap` leaves a key behind and `SecretHeap` does not:

```ceesafe
@test
fn secretVectorsLeaveNothing() -> Result<void, TestFailure> {
    let key = [0x5Au8, 0xC3, 0x17, 0xE8, 0x42, 0x99, 0x0D, 0x7B];
    var v = Vector<u8, SecretHeap>.create();
    for (i in 0..64usize) { v.extend(key[..])!; } // it grows, and each old block is wiped
    v.clear();
    return Check.isFalse(Testing.freedHolds(key[..]), "the key in a freed block");
}
```

### 42.5 `Secret.barrier(x)` (ADR 0324)

```ceesafe
// All ones when bit is 1, zero when it is 0; the compiler cannot tell which, so cannot make a choice of it.
let mask = Secret.barrier(0u64.wrappingSub(bit));
let r = (a & mask) | (b & ~mask);
```

- `Secret.barrier(x)` is `x`, unchanged, of `x`'s own type, which must be an unsigned integer (`u8`, `u16`, `u32`,
  `u64`, `usize`); any other type is **N0366**. The argument is checked against the expected type, so a literal
  adapts.
- Code that keeps secrets out of its branches chooses with masks. The C compiler sees that a mask made from a bit can
  only be all ones or zero, and may make a select of it (`csel`, `cmov`) or a branch; which one is a cost heuristic
  that can change between compiler releases. Through the barrier, the compiler no longer knows the value, so the
  mask stays a mask.
- **The C:** `ceesafe_barrier_u64(x)` and its siblings, `static inline` in `rt.h`. With GCC and clang, an empty `asm`
  that takes the value in a register and gives it back (`__asm__("" : "+r"(x))`): no instruction. With MSVC, a store
  to a `volatile` local and a load from it. The interpreter returns the value.
- It has no effects (`@effects()`): a `drop`, async code and the freestanding profile may call it.
- lib/std's `ConstantTime` (`select`, `selectU32`, `selectU8`, `selectBytes`, `isZero`, `equal`) is written with it.
- `x.carryingAdd` and `x.borrowingSub` (§6, ADR 0332) give a carry the compiler also knows to be 0 or 1: a mask made
  from one goes through the barrier the same way.

## 43. Types at run time: `typeId`, `typeName` and `Any` (ADR 0362)

```ceesafe
struct Config { port: u16; }
struct Mailer { sent: u32; }

/// One value of each type, found by its type: a service container.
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

fn main() {
    var app = Container { parts: HashMap<TypeId, Box<dyn Any + Send + Share>>.create() };
    app.put(Config { port: 8000 })!;
    app.put(Mailer { sent: 0 })!;
    Console.writeLine(app.part<Config>()!.port);   // 8000
    Console.writeLine(app.part<u32>().isNull());   // true
    Console.writeLine(typeName<Vector<Config>>()); // Vector<Config>
}
```

### 43.1 `typeId<T>()` and `TypeId`
- **`typeId<T>()`** is lib/core's `TypeId` of the type `T`. It takes one type argument and no arguments (N0209), and,
  like `layoutOf<T>()` (§30.1), is folded to a constant: it reads nothing at run time. In generic code each instance
  has its own type's id (§20.4): `typeId<T>()` in `put<T>` above is `Config`'s in `put<Config>`.
- Two ids are equal iff they are one type's. Types are the same as everywhere else: `Vector<Config>` named in two
  functions is one type, `dyn Any` and `dyn Any + Send` are two, and so are `[u8; 4]` and `[u8; 5]`.
- A type that holds loans (§19.1, §25.3: a reference, a view, a slice, a closure that borrows, a struct or enum with
  region parameters, or one made of such a type) has no id: **N0412**. Regions are erased (§25.5), so `View<r>` and
  `View<s>` would have one, and a downcast (§43.3) could then change a loan's region.
- **The value** is FNV-1a (64 bits) of the type's name as `typeName<T>()` gives it (§43.2). Should two types of one
  program have one name (a program's own `Layout` beside lib/core's) or two names one hash, the type asked for later
  is hashed with `#1`, `#2`, … after its name until its id is new. The checker asks in the same order whenever it
  checks the same sources, so an id is the same in every build of a program, on every target, compiled and
  interpreted, and it is no address. It is the program's: another program, or the same one after its types change,
  may give one id to another type, so a type id is not a type's name to store or send.
- `TypeId` is a struct of lib/core with one private `u64`: Copy, `Send` and `Share`, compared with `==` and `!=`
  (`@derive(Equal)`), a `HashKey` of lib/std (§24.3), and `id.bits()` is its number. A program makes one only with
  `typeId<T>()`.

### 43.2 `typeName<T>()`
- **`typeName<T>()`** is `T`'s name as a `StringView` of the program's static text, written as messages write
  types: `i32`, `Vector<Config>`, `Box<dyn Any + Send>`, a dependency's item with its package's name
  (`httpserver.Router`), the root package's own items without it (`HomeController`). One type argument and no
  arguments (N0209); any type, one that holds loans too (`typeName<StringView>()`); folded to a constant.
- It is for people: a route list, a log line, a message. It is not unique (a program's `Layout` and lib/core's are
  both `Layout`), so a program compares types with `typeId<T>()`.

### 43.3 `Any`
- **`interface Any { @effects() fn typeId(borrow this) -> TypeId; }`** (lib/core) is implemented by every type that has a size
  (§37.2) and holds no loans: every type with an id but `void` and the `dyn` types. `dyn Any` implements it as any
  `dyn I` implements `I` (§37.2), through its table. lib/core's `impl<T> Any for T`, whose `typeId` is
  `typeId<T>()`, is the one impl: the compiler makes it for a type when the type is asked for `Any` (a bound
  `T: Any`, a coercion to `dyn Any`, a call `x.typeId()`, a supertrait `interface Service: Any`), as it makes a generic impl's for an instance (§20.4,
  ADR 0165). A type parameter implements `Any` only through a bound `T: Any`. In generic code a type that names type
  parameters (`Vector<T>`) is taken to implement it, and each instance asks again with its own types. `typeId` has no
  effects (§32.5), so a `dyn Any` is asked its type in async code too, and `Downcast`'s functions are called there.
- An `impl Any for X` in a program is **N0411**: the type id a `dyn Any` gives is always its value's type's, and the
  downcasts trust it. A type that holds loans does not implement `Any`; asked for it, as a bound or by a coercion, it
  is N0268.
- `Box<dyn Any>`, `Box<dyn Any + Send + Share>`, `borrow dyn Any` and `borrow mut dyn Any` are `dyn` types (§37): a
  `Box<T>` or a `borrow T` coerces to one, and `+ Send` and `+ Share` are checked as there (§38.4).
- **Getting the value back.** §37.2 has no conversion from a `dyn I` back to its type; for `dyn Any` there is one,
  checked, in lib/core's `Downcast`. Each compares the value's type id with `T`'s (`T: Any`) and gives the value as
  a `T` only when they are equal:

  | Function | Result |
  |---|---|
  | `Downcast.is<T>(value: borrow dyn Any)` | `bool` |
  | `Downcast.to<T>(value: borrow dyn Any)` | `borrow T?`, the loan `value`'s (§13.5) |
  | `Downcast.toMut<T>(value: borrow mut dyn Any)` | `borrow mut T?` |
  | `Downcast.box<T>(value: Box<dyn Any>)` | `Result<Box<T>, Box<dyn Any>>`: `Err` gives back the box, unchanged |
  | `Downcast.boxSend<T>(…)`, `Downcast.boxShared<T>(…)` | the same for `Box<dyn Any + Send>` and `Box<dyn Any + Send + Share>`, given back as they were |

  A `borrow Box<dyn Any + Send + Share>` (what a map's `get` lends) is a `borrow dyn Any` for `to` (§37.2, §38.4).
- A `dyn I` does not become a `dyn Any` (§37.2: no `dyn` type converts to another), even where `I` requires `Any`
  (`interface Service: Any`): a `dyn Service` can say its `typeId()`, and is kept as a `Box<dyn Any>` to be
  downcast.

### 43.4 A `dyn` value's data address
`Downcast` is written in lib/core with two pointer operations, which are for any `dyn` type (they amend §27.2 and
§34.2):

- `r as *void`, and `r as *mut void` for a `borrow mut`, where `r` is a `dyn` reference (not a `dyn fn`): the
  address of the value it lends, without its table. Making it is safe; using it is unsafe (§27.3).
- `Box.intoRaw(b)` of a `Box<dyn I, A>` or `Box<dyn fn…, A>` is a `*mut void`, the value's address; its table is
  forgotten with the box, and nothing is dropped or freed. `Box.fromRaw` may take the address back only as a box of
  the value's own type (§34.2's contract), which is what `Downcast.box` does once the ids are equal.

### 43.5 Where a call was written: `Location`, `@tracksCaller` and `functionName` (ADR 0389)

```ceesafe
struct Task {
    at: Location;
    every: u32;
}

@tracksCaller
fn schedule(every: u32) -> Task => Task { at: Location.caller(), every: every };

@tracksCaller
fn daily() -> Task => schedule(86400); // a helper layer: the location is its caller's

fn prune() {}

fn main() {
    let t = daily();
    Console.writeLine($"{t.at} every {t.every}s"); // src/main.cee:15:13 every 86400s
    Console.writeLine(functionName(prune));        // prune
    Console.writeLine(Location.here().line());     // 18
}
```

- **`Location`** is a struct of lib/core: a file, a line and a column, which `loc.file()` (a `StringView<static>`),
  `loc.line()` and `loc.column()` (`u32`) give, and `loc.write(w)` (a `TextWriter`) and a `format` hole (`Display`)
  show as `file:line:column`. It is Copy, `Send` and `Share`, compared with `==`, and holds no loans, so any struct
  may keep one. Its fields are private to lib/core: only the compiler makes one, always of the program's static
  text.
- **The file** is the path of the source file relative to its package's root, with `/` separators
  (`src/console/kernel.cee`); a dependency's is prefixed by its package's name (`httpserver/src/router.cee`), and a
  library's is its own (`lib/core/…`). Files given to the compiler alone, outside a package, have their source path
  (c-backend.md §7). The text depends on no host path, so a program's C is the same wherever its packages are (ADR 0389
  §4; tooling.md §4.4.2). Lines and columns count from 1, columns in UTF-16 code units, as
  diagnostics and panics count them.
- **`Location.here()`** is the location of that call, the start of the expression `Location.here()`, folded to a
  constant.
- **`@tracksCaller`** on a function or method (§28.1) gives it a hidden parameter: the location of the call that
  invoked it, the start of the call expression (`schedule.call(…)` at its `schedule`). In its body,
  **`Location.caller()`** reads it. A call from the body of another `@tracksCaller` function passes that function's
  own caller's location on, so a layer of tracked helpers changes nothing the caller sees. `Location.caller()`
  anywhere else is **N0290**, with a fix that adds the attribute to the function; in a closure, which has no caller
  of its own, it is N0290 too (read it into a local before the closure).
- **The attribute is not part of a function's type.** A `@tracksCaller` function named as a function value
  (`let f = schedule;`) is a value that calls it with the location where the value was made, its name written; a
  closure that calls one passes the location of that call. An interface method may carry `@tracksCaller`: a call of
  it, directly, through `dyn` or through a bound, passes the call's location, and every impl must carry it too
  (**N0290**, with a fix). An impl method may carry it only if its interface method does (**N0290**): a call through
  the interface would pass none. A type's own method that an impl adopts (§21.1) is held to both, at the impl.
- **Async.** An `async fn` may carry it: the location is an argument of the task like any other.
- **`functionName(f)`**, where `f` is a function's name written at the call — a function of the package (`prune`), a
  dependency's (`httpserver.serve`), a generic function (`identity`, or `identity<i32>`) or a struct's or enum's
  function (`Scheduler.run`) — is a `StringView<static>` of its name as messages write it, folded to a constant. A
  value, such as a local holding a function value, has no name: **N0298**. There is no name for a function value at
  run time: a value is an address (§36.1).

Diagnostics: N0411 (an `impl Any` in a program), N0412 (`typeId` of a type that holds loans); N0290 (`@tracksCaller`
in a wrong place, `Location.caller()` outside a `@tracksCaller` function, an impl and its interface method that
disagree on it), N0298 (`functionName` of a value).

## 44. Contracts: `requires`, `ensures` and `invariant` (ADR 0440)

A function says what must hold when it is called and what holds when it returns, in its signature, where a caller, the
documentation and the tools read it. Tests check it. **No clause is ever trusted for memory safety**: a build that
does not check a clause keeps every check it had.

```ceesafe
struct Ring {
    items: Vector<u32>;

    fn length(borrow this) -> usize => this.items.length;

    /// The element `at` places after the first.
    fn at(borrow this, at: usize) -> u32
        requires (at < this.length(), "past the last element")
        ensures (result == this.items[at])
    {
        return this.items[at];
    }

    fn add(borrow mut this, value: u32)
        ensures (this.length() == old(this.length()) + 1)
    {
        this.items.push(value)!;
    }
}
```

### 44.1 Clauses

- **`requires (c)`** and **`ensures (c)`** stand between a function's result type (or its parameters) and its body, any
  number of each, every `requires` first (**N0375**). `c` is a `bool`. **`requires (c, "text")`** adds a message, a
  string literal, which a failure shows after the condition.
- **Where.** On a function or a method, `async` ones among them. Not on a function of an `extern "C"` block, an
  `@export`, `@callback`, `@test` or `@constant` function or `main`, whose caller or body knows no clause. An
  interface's method may have them (§44.5). An impl's method, or a type's own that an impl adopts (§21.1), may have an `ensures` but not a
  `requires`: a caller through the interface could not know it. Each is **N0375**.
- **A condition changes nothing.** It is held to what `debugAssert`'s arguments are (§8, **N0360**): it may read,
  allocate, and change its own locals.
- **What it names.** An `ensures` sees what the function's body does before its first statement. A `requires` names only
  what a caller may, so that a caller can test it first: on a public function of a public type, public items, methods
  and fields; on one the whole package sees, nothing that is private to its file; on a private one, anything. Else it
  is **N0375** at the name.
- **What a `requires` reads.** Nothing that may change between a caller's test and the call: a `static mut`, or what is in a
  cell, an atomic, a lock, a `StableVector` or an arena, whether it reads that itself or through functions of its package
  that it calls (**N0375** at the clause; ADR 0441 §2.3). Pass the value as an argument.

### 44.2 `result` and `old`

- In an `ensures`, **`result`** is the value the function returns, a local that cannot be assigned or moved. A function
  that returns nothing has none (N0200). A parameter of that name is N0375.
- **`old(e)`**, in an `ensures` and not in a closure there, is `e` as it was when the function was called, after its
  `requires` were checked. It sees the parameters, and neither `result` nor what the clause itself binds (N0200). Its
  type must be Copy and hold no loans (N0375): keep what the condition compares.
- The parameters are what they are when the function returns. One the body has moved is gone (N0250), and a `borrow mut`
  one holds what the body left there.

### 44.3 When they are checked

- **`ceesafec test`, the interpreter and `build -g`** check every clause; `--no-debug-assertions` turns that off, and
  `--debug-assertions` turns it on in any build. A `build` without either checks none, unless the root package's manifest
  says `contracts = "requires"` (tooling.md §4.1): then it checks each `requires`, in every package.
- **A `requires`** is checked when the function is called, after the arguments are evaluated, in the order written. If it
  is false the program panics **at the call**: `'Ring.at' requires (at < this.length()): past the last element at
  src/main.cee:12:9`. The function gets that place as a `@tracksCaller` one does (§43.5), by a hidden parameter that only
  a build that checks has. So a function with a `requires` named as a value reports where the value was made. The call
  is the one written, also in a function with a `requires` of its own; a `@tracksCaller` function passes its caller's on.
- **An `ensures`** is checked wherever the function returns, by `return`, by `?` or at its end: after the result is made,
  and before what the function owns is dropped and its deferred statements run. If it is false the program panics at
  the clause.
- **An `async fn`** checks its `requires` when its task starts. A call of one runs nothing before that, and is a task that
  can be neither stored nor passed on (§40.1), so nothing comes between the two.

### 44.4 What is shown, not run

- **Constants.** A call whose constant arguments make a `requires` false, whatever the others are, is **N0376**, in a branch
  that is never taken too: `half(n, 0)` where `half` has `requires (by != 0)`. A constant is a literal, a `const` or what
  those compute, not a local. An instance of a generic function is not looked at, its generic version is.
- **In a `@neverPanics` function** (§32.6) a call of one with a `requires` is **N0374** unless each such clause is shown to
  hold there. That is so in every build, checked or not, so that the build does not decide what is accepted.
- **How it is shown.** The clause is read with what the call is given in the place of the parameters, and followed with the
  facts of optimisations.md §2 and §3 that hold before the call. Each `&&`, `||`, `!` and `if` in it that the facts decide
  goes one way, any other both, with what it says as a fact. The clause is shown if no way through it is false, and
  nothing on a way can panic: `at + n <= s.length` needs an `at + n` that fits. So it is shown by the same test in the
  caller, also in parts (`if (a) { if (b)`), turned round (`if (!c) { return; }`) or by one that says more.
- **What it can be about**: integers, `bool`s, the lengths of slices, text and vectors, their fields and paths of fields, and
  calls that only read (optimisations.md §2.3, Calls). A function of the same package whose body is `=> e`, with `e` a
  comparison of those or `!` of such a call, is that comparison: `if (!p.isEmpty())` shows `requires (this.length() > 0)`.
  Nothing else is followed: a float, an element, a `match`, a closure. What an argument lends as `mut` is what it was
  before the call.
- **A change ends it**: an assignment, a `borrow mut` argument or a method that may write what the test read. An `ensures`
  shows nothing: after `r.put(0, x)` nothing is known about `r.length()`.
- **The function's own `requires`** counts as a fact in its body, for this alone: `requires (at < items.length)` shows
  `items[at]`. The promise then reads: it does not panic if what it requires holds. Its `ensures` and its struct's
  invariants do not count, as `debugAssert` does not.
- **Never shown** are the `requires` of an interface's method, by any call of it or of an impl's (§44.5), and those of an
  `async` function. A function with a `requires`, given where a type has the bound, is N0374 too: its caller sees no clause.
- **The library's functions say what they require** in the same way: `s.splitAt(mid)`, `s.copyWithin(from, to, count)`, the
  fixed-width readers and writers of §16.5, `v.insert(at, x)`, `v.remove(at)`, `v.swapRemove(at)` and a string's
  `truncate`. Those that check at the program's line in every build (§16.3) still do; for `@neverPanics` the clause is what
  is asked for. Room for `n` elements from `at` may be written `at + n <= s.length`,
  `s.length >= n && at <= s.length - n` or `at <= s.length && s.length - at >= n`: each shows the others.
- **No clause is trusted for memory safety.** In a build that checks each `requires`, one that has been checked removes what
  it shows of the body's bounds and overflow checks. In every other build all of them stay, and a wrong call panics at the
  index or the operator.

### 44.5 Interfaces

- **The clauses of an interface's method hold for every impl**, and are checked for a call through a bound, through
  `dyn`, by `I.m(x)` or on a value of the type. The impl's method is what runs between them; the parameters have the
  names that the interface gives them.
- **A type's own method that an impl adopts** (§21.1) is the interface's method for a call through the interface. A call
  of it on a value is a call of the type's method, and checks only that one's clauses.
- **They are checked once at the interface**, implemented or not, as a default is: with `Self` opaque, they may name what
  the interface and its supertraits have. A condition that calls a method of `Self` is held to §44.1's rule for each type
  too, at the clause: the impl's method may write where another's does not (N0360).
- **A parameter that the method takes by value** is the impl's: an `ensures` cannot name it (N0250), and `old` can.
- **An impl's method** may have an `ensures` of its own, checked first. It has no `requires` (§44.1).
- **A default** with clauses is a function like any other, and so is the copy of it that an impl inherits.

### 44.6 Invariants

```ceesafe
struct Queue {
    items: Vector<u32>;
    head: usize;

    invariant (this.head <= this.items.length);

    fn create() -> Queue => Queue { items: Vector<u32>.create(), head: 0 };

    fn skip(borrow mut this) {
        this.head += 1;
    }
}
```

- **`invariant (c);`** and **`invariant (c, "text");`** are members of a struct, any number of them. `c` is a `bool` that
  sees `this`, as in a method that takes `borrow this`, and what the struct's file has, private members among them. It
  sees nothing of the functions it is checked in. It has no visibility (N0107) and no attributes (N0290).
- **It is checked where a function of the struct returns**, with what `ensures` it has and after them (§44.3): of `this`
  in a method that takes `borrow mut this`, and of a result that is the struct, an optional of it or a `Result` whose `Ok`
  is one. The functions of the struct are those in its body and in every `impl` for it, an interface's among them. If it
  is false the program panics at the function's name: `'Queue.skip' breaks invariant (this.head <= this.items.length) at
  src/main.cee:10:8`.
- **It is not checked** in a drop block, in a `@constant` function, for a value made by a struct literal elsewhere, or for
  a field assigned outside the struct's functions: the next function of the struct that returns sees that. Nor in a
  method whose result can still write to `this` (a `borrow mut T`, or a type with a region other than a shared borrow):
  the caller has yet to do that.
- **A method called from another** is checked like any other. So one that breaks an invariant for a while does it in one
  body, or through functions that take the fields.
- **It changes nothing** (§44.1, N0360), and it cannot call a function of its struct that returns the struct, whose check
  would call it again (**N0375**).
- **When**: with every `ensures` (§44.3), so in no release build. It does not count for `@neverPanics`, as `debugAssert` does
  not (§32.6).

Diagnostics: N0375 (a clause in a wrong place or of a wrong form, or a `requires` that reads what may change before the
call), N0360 (one that changes something), N0374 (a call in a `@neverPanics` function whose `requires` is not shown), N0376
(one whose constants break it).

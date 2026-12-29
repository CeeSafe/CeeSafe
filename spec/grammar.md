# CeeSafe Grammar

Status: normative. It began as the grammar of Milestone 1, and each later milestone and ADR extended it: a
production's comment names the milestone or ADR that added it. Any syntax not listed here is rejected by the parser.

Notation: EBNF. `'x'` is a literal token, `X?` optional, `X*` zero or more, `X+` one or more.
`(* … *)` is a comment.

## 1. Lexical grammar

### 1.1 Source text
- UTF-8. A leading BOM is ignored. Line terminators: `\n`, `\r\n`, `\r`.
- Columns in diagnostics are 1-based and count UTF-16 code units. Lines are 1-based.
- Non-ASCII characters may appear only inside comments, string literals and char
  literals.

### 1.2 Whitespace and comments
- Whitespace: space, tab, line terminators, form feed.
- `// ...` to end of line. `/* ... */` block comments do **not** nest. An unterminated block
  comment is error N0003.
- Comments and whitespace are discarded by the parser, except doc comments (M8a). The lexer records every comment's span
  for the formatter (M10 T1, formatting.md).
- **Doc comments** (M8a): a line comment that starts with exactly `///` (not `////`). A run of doc
  comment lines, with only whitespace between them, is attached to the declaration whose first token
  follows the run directly. Its text is each line after `///` with leading spaces removed. Doc
  comments elsewhere are ordinary comments. Used by the `Safety:` rule (type-system.md §27.4).

### 1.3 Identifiers and keywords
```
Identifier = IdentStart IdentContinue*      (not a keyword)
IdentStart = 'A'..'Z' | 'a'..'z' | '_'
IdentContinue = IdentStart | '0'..'9'
```
A lone `_` is the token `Underscore`: the wildcard of a pattern (type-system.md §15.2) and of `let _ = e;` (§2).

Keywords (all reserved, whether or not the language uses them yet):
```
as borrow break const continue defer drop else enum extern false fn for if impl
import in interface internal let loop match move mut namespace null own private
public return Self static struct this true type unsafe using var where while
async await yield macro
```
A keyword where a name goes (`let move = 1;`, `fn f(move: u32)`, a field `move: u32;`, a variant `move(u32)`) is one
N0100, "…, which is a reserved word: choose another name"; the word is passed over as the name, and the declaration
is parsed as it would be with a name (ADR 0195 §2.3).
Primitive type names (`i32`, `u64`, `bool`, `void`, …) are **identifiers**,
resolved by name resolution, not keywords.

`is` (ADR 0085 §2.8) is **contextual**: it is the operator of `e is P` (§2.1) only where a complete operand is followed
by the identifier `is`; everywhere else it is an identifier, so `c.types.is(t, k)` and a local named `is` keep working.

`import`, `public`, `internal` and `private` (ADR 0370) are **contextual** too, decided by the next token alone:
`import` is the keyword when a name other than `is` follows it; a visibility is the keyword when a name other than
`is` follows it, or a word that begins a declaration (`fn`, `struct`, `enum`, `interface`, `const`, `static`,
`extern`, `unsafe`, `async`, `impl`, `type`, `import`, or another visibility). Everywhere else each is an identifier:
a local, parameter, field, loop variable or function (`for (import in chunk.imports)`, `pair.public`,
`public private: u32;`).

`drop`, `using`, `own` and `where` (ADR 0378) are **contextual** the same way: `drop` is the keyword when `{` follows
it (a struct's `drop { … }` block); `using`, `own` and `where` are keywords when a name other than `is` follows them
(`using name = e;`; `own` and `where` are kept for features to come). Everywhere else each is an identifier: a method,
function, field, parameter, local or loop variable (`schema.drop("users")`, `query.where("votes", 1)`,
`column.using(e)`, `let own = 1;`). After `struct`, `enum`, `interface`, `type` and `namespace` they stay keywords,
so no item is named by them (N0100). The other keywords stay reserved.

`requires` and `ensures` (ADR 0440) are **contextual** too: each begins a clause only between a function's result type
(or its parameters) and its body, where `(` follows it. `result` and `old` are no keywords at all: they have a meaning
in an `ensures` (type-system.md §44.2). `invariant` begins a member of a struct where `(` follows it, as a field's name
has a `:` there. Everywhere else all five are identifiers.

`class` (ADR 0195 §2.3) is **contextual** too: at the start of an item, followed by an identifier (`class Foo { … }`),
it is N0101 "CeeSafe has no classes: declare a 'struct' (behind 'Box' for a value with identity; language-spec.md
Ex4)"; everywhere else it is an identifier, so `class: StorageClass` is a field and `class` a parameter or local.

`Self` (ADR 0086 §2.2) names a type: in an interface, the implementing type; in an `impl` block and in a struct's or
enum's body, the target type with its parameters. It is written where a type name is, as the first part of a
`QualifiedName` in a type (`Self`, `Self.Item`, also as a type argument: `Vector<Self>.create()`), as a primary
expression (`Self { … }`, `Self.create(…)`, `Self.MAX`) and as the first part of a pattern's qualified name
(`Self.Idle`, `Self.Busy(n)`, `Self.TAB`). Declaring anything named `Self` is N0100, as for every keyword.

### 1.4 Integer literals
```
IntLiteral = (Decimal | '0x' HexDigits | '0b' BinDigits | '0o' OctDigits) IntSuffix?
IntSuffix  = 'i8'|'i16'|'i32'|'i64'|'isize'|'u8'|'u16'|'u32'|'u64'|'usize'
Decimal    = Digit ('_'? Digit)*                (* HexDigits, BinDigits and OctDigits likewise, with their digits *)
Digit      = '0'..'9'
```
- `_` separators are allowed only *between* digits (`1_000`, `0xFF_FF`). A separator
  at the start or end of the digit sequence, or doubled, is error N0010.
- The value must fit in 64 bits (unsigned), otherwise N0004. Whether it fits the
  *type* is checked later (type checking).
- A digit invalid for the radix is N0008. A missing digit after a prefix is N0008. An unknown suffix is N0009.
- Decimal literals have no leading-zero restriction, and there is no octal-by-leading-zero:
  `010` is ten.

### 1.5 Float literals (typed since M11 G7: type-system.md §35.2)
```
FloatLiteral = Decimal '.' Decimal Exponent? FloatSuffix? | Decimal Exponent FloatSuffix?
Exponent = ('e'|'E') ('+'|'-')? Decimal
FloatSuffix = 'f32' | 'f64'
```
`1.` and `.5` are not float literals. `1..2` lexes as `1` `..` `2`.

### 1.6 String and char literals
- `"..."` on one line. Escapes: `\n \r \t \\ \" \' \0 \{ \} \u{H..H}` (1–6 hex digits,
  a Unicode scalar value). `\{` and `\}` are the braces themselves; `\{` marks braces that are meant as text, so
  that N0400 does not warn (ADR 0073 §2.4). Other escapes are N0006. A newline or EOF before the closing quote is N0005.
- `"""` begins a raw literal, which may span lines (ADR 0074 §2.6):

  ```ceesafe
  let query = """
      SELECT id, name
      FROM users
      """;
  ```

  - The opening `"""` ends its line. If text other than spaces and tabs follows it, it is a **one-line raw literal**
    (ADR 0378): its content is the text up to the next `"""` on that line, which closes it, with no escape and no
    indentation removed (`"""{"email": "a@b.co"}"""` is `{"email": "a@b.co"}`); tokens may follow. Its content may
    not be empty, and may not end with `"` (the closing `"""` would be ambiguous): N0011. A line with no closing
    `"""` is N0005. The rules below are the multi-line form's.
  - The content is the lines that follow, up to the first line holding only spaces or tabs and then `"""`. That
    closing line's `"""` ends the literal; tokens may follow it on the line. A content line may hold `"""` among
    other text.
  - The closing line's indentation is removed from every content line. A content line that is not blank and does not
    start with that indentation is N0011. A blank line (only spaces and tabs) is empty.
  - Content lines are joined by `\n`, also in a CRLF file. There is no final newline: the value above is
    `SELECT id, name\nFROM users`.
  - There are no escapes: `\` is a backslash, and `{` is a brace (N0400 does not apply).
  - EOF before the closing line is N0005.
  - The token is a string literal, the same as `"..."` after the lexer.
- `c"..."` is a C string (ADR 0087 §2.4): a `"..."` literal with the same escapes, whose value is a lib/core
  `CStr<static>` (`type-system.md` §22.3). The compiler appends the NUL byte that ends it, so a `\0` in it is N0006.
  `c` must touch the `"`: `c "x"` is the name `c` followed by a literal.
- **Literal prefixes.** A single letter immediately before `"`, not part of a longer identifier, is a reserved literal
  prefix: N0100 for any but `c`, and for `c` before a raw literal (`c"""`). `b"…"` is not defined: string patterns
  are typed by the scrutinee (ADR 0085 §2.7).
- `$"..."` is an interpolated string (ADR 0352; `type-system.md` §26.31): a `"..."` literal with the same escapes,
  whose unescaped braces are holes, `{name}`, `{a.b}` or either with a spec after `:`. `$` must touch the `"`, and is
  no other token. A raw literal cannot take it (`$"""` is N0100), and a `$"..."` where only a plain literal stands
  (an `extern` ABI, an attribute's argument, a pattern) is N0100.
- `'c'`: exactly one Unicode scalar value or one escape. Otherwise N0007. Its value is the scalar value, as an
  integer literal (`type-system.md` §4, M11); it may also be a pattern.

In §2, `StringLiteral` is the token of `"..."`, of a raw `"""` literal, of `c"..."` and of `$"..."`, and
`CharLiteral` that of `'c'`.

### 1.7 Punctuation and operators
```
( ) { } [ ] , ; : . .. ..= @ ? ?? -> =>
+ - * / % ! & | ^ ~ && || << 
= == != < <= > >=
+= -= *= /= %= &= |= ^= <<=
```
The lexer **never** produces `>>` or `>>=`. It emits single `>` (and `>=`) tokens.
The parser forms the shift operator `>>` from two *adjacent* `>` tokens, and `>>=` from `>`
immediately followed by `>=`. That keeps nested generic arguments
(`A<B<C>>`) unambiguous in later milestones.

`..=` is one token (ADR 0085 §2.4): the inclusive range of a pattern, `'a'..='z'`, and only that. In an expression it
is N0100 with the hint that ranges there are half-open (`0..10`).

`??` is one token (ADR 0072): the fallback operator in an expression (§2.1), and two `?` in a type (`T??`, an
optional of an optional). The expression `x??`, `?` applied twice, is written `(x?)?`: a `??` that no operand follows
is N0100 with that hint.

`::` is not a token. Where other languages write it, CeeSafe writes `.` (an enum's variant `E.V`, a type's function
`S<T>.f()`, a package's item `p.x`), and type arguments follow a name directly (`f<T>(…)`). Two adjacent colons are
N0100, which says so and has a fix (`tooling.md` §5.2); the rest of the file is then read as if the `::` were a `.`,
or, before `<`, as if it were not there, so that it is the only error the `::` causes.

Any other character is N0001 (unexpected character).

## 2. Syntactic grammar

```
CompilationUnit = NamespaceDecl? ImportDecl* Item* EOF
NamespaceDecl   = 'namespace' QualifiedName ';'     (* retired by ADR 0013: accepted, no effect *)
ImportDecl      = 'public'? 'import' Identifier ('.' Identifier)? ';'   (* M10 T5: a dependency, or one of its items; type-system.md §2 *)
                (* 'public import' re-exports what it imports (ADR 0364); 'internal'/'private' before 'import' is N0100 *)
QualifiedName   = Identifier ('.' Identifier)*

Item       = Attribute* Visibility? (FunctionDecl | ConstDecl | StaticDecl | StructDecl | EnumDecl | InterfaceDecl
                                     | ImplDecl | ExternBlock)
Attribute  = '@' Identifier ('(' AttributeArg (',' AttributeArg)* ')')?   (* M8b; type-system.md §28.1 *)
AttributeArg = Identifier | StringLiteral | IntLiteral
ExternBlock = 'extern' StringLiteral '{' (ExternFn | ExternStruct | ExternUnion | ExternEnum | ExternConst | ExternStatic)* '}'  (* M8b; §28.2 *)
ExternStruct = Attribute* Visibility? 'struct' Identifier ('{' (ExternField | AnonymousUnion)* '}' | ';')   (* C6b; type-system.md §31 *)
ExternUnion = Attribute* Visibility? 'union' Identifier ('{' ExternField+ '}' | ';')   (* ADR 0041; type-system.md §31.1 *)
ExternEnum = Attribute* Visibility? 'enum' Identifier ':' Type ';'   (* ADR 0079; type-system.md §31.6 *)
ExternConst = Attribute* Visibility? 'const' Identifier ':' Type ('=' Expr)? ';'   (* ADR 0080; type-system.md §28.2 *)
ExternStatic = Attribute* Visibility? 'static' 'mut'? Identifier ':' Type ';'   (* ADR 0080; type-system.md §39.6 *)
AnonymousUnion = 'union' '{' ExternField+ '}'                               (* ADR 0041: a C11 anonymous union member *)
ExternField = Attribute* FieldDecl                                           (* C9: @cname; type-system.md §31.1 *)
ExternFn   = Attribute* Visibility? 'fn' Identifier '(' (Param (',' Param)* (',' '...')? ','?)? ')' ('->' Type)? ';'   (* `...`: ADR 0041 *)
TypeParams = '<' TypeParam (',' TypeParam)* ','? '>'          (* M6a; type-system.md §20; ','?: ADR 0460 *)
InterfaceDecl = 'interface' Identifier TypeParams? (':' Type ('+' Type)*)? '{' (MethodSig | InterfaceConst | AssocTypeDecl)* '}'
                                            (* M6b; §21; supertraits: ADR 0086 §2.6 *)
InterfaceConst = 'const' Identifier ':' Type ('=' Expr)? ';'   (* ADR 0086 §2.4: the value is a default *)
AssocTypeDecl = 'type' Identifier (':' Type ('+' Type)*)? ';'   (* ADR 0086 §2.5 *)
MethodSig  = Attribute* 'fn' Identifier TypeParams? '(' ParamList? ')' ('->' Type)? Clause* (';' | FunctionBody)
                                            (* attributes: M13 G2, `@effects`, `@neverPanics`, §37.3; a FunctionBody is a default, ADR 0086 §2.1 *)
ImplDecl   = 'impl' TypeParams? Type 'for' Type '{' (Attribute* 'public'? FunctionDecl | ConstDecl | AssocTypeDef)* '}'
                                            (* M6b; §21; TypeParams: ADR 0054; attributes C7a; ConstDecl and
                                               AssocTypeDef: ADR 0086 §2.4, §2.5; `public` has no effect, and no other
                                               modifier is accepted: ADR 0109 §2.5 *)
           | 'impl' TypeParams? Type '{' (Attribute* Visibility? FunctionDecl | Visibility? ConstDecl)* '}'
                                            (* inherent: ADR 0064 §1; §21.1; ConstDecl: ADR 0074 §2.7, and N0216 in an
                                               impl with TypeParams *)
AssocTypeDef = 'type' Identifier '=' Type ';'
MemberCall = Expr '.' Identifier ('<' GenericArg (',' GenericArg)* '>')? '(' ArgList? ')'   (* type arguments: ADR 0064 §1 *)
TypeParam  = 'region' Identifier (':' Identifier ('+' Identifier)*)?
                                                               (* M6x: a region, before any type parameter; §25.1.
                                                                  Its bounds, the regions it outlives: ADR 0134,
                                                                  type-system.md §25.8. The parser reads a Type
                                                                  for each; one that is not a region parameter's
                                                                  name is N0273 *)
           | 'const' Identifier ':' Type                       (* ADR 0083: a const parameter; type-system.md §20.5 *)
           | Identifier (':' Type ('+' Type)*)?                (* bounds: M6b *)
(* `region` is contextual: only `region` followed by a name declares a region. In a type, a region
   argument is a region name or `static`, written first in the argument list (`Token<src>`,
   `StringView<r>`, `Slice<r, T>`) or in `borrow(r) T`; type-system.md §25.2. *)
EnumDecl   = 'enum' Identifier TypeParams? '{' (Variant (',' Variant)* ','?)? '}'        (* M2d *)
Variant    = ('@' 'from')? Identifier ('(' Type (',' Type)* ','? ')')?   (* `@from`: ADR 0075 §2.3 *)
Visibility = 'public' | 'internal' | 'private'

FunctionDecl = 'unsafe'? 'async'? 'fn' Identifier TypeParams? '(' ParamList? ')' ('->' Type)? Clause* FunctionBody
                                            (* 'unsafe': M8a; 'async': L1, type-system.md §40, ADR 0031 *)
Clause       = ('requires' | 'ensures') '(' Expr (',' Expr)? ')'   (* ADR 0440; type-system.md §44 *)
ParamList    = (Receiver | Param) (',' Param)* ','?
Receiver     = ('borrow' 'mut'?)? 'this'   (* M2a: by value; M2b: reference receivers *)
Param        = Identifier ':' Type ('=' Expr)?   (* a default: ADR 0428, type-system.md §8 *)

StructDecl   = 'struct' Identifier TypeParams? '{' Member* '}'          (* M2a; TypeParams M6a *)
Member       = Visibility? FieldDecl | Attribute* Visibility? FunctionDecl | Attribute* DropBlock | Invariant   (* method attributes: C7a, type-system.md §32; a drop block's: `@neverPanics`, §32.6 *)
             | Visibility? ConstDecl                                (* ADR 0074 §2.7: an associated constant, type-system.md §10 *)
DropBlock    = 'drop' Block                (* M2c *)
Invariant    = 'invariant' '(' Expr (',' Expr)? ')' ';'   (* ADR 0440; type-system.md §44.6 *)
FieldDecl    = Identifier ':' Type ';'
FunctionBody = Block | '=>' Expr ';'

ConstDecl = 'const' Identifier ':' Type '=' Expr ';'
StaticDecl = 'static' 'mut'? Identifier ':' Type '=' Expr ';'   (* M14 K1; type-system.md §39 *)

Type = QualifiedName
     | 'borrow' 'mut'? Sources? Type          (* M2b references; Sources only in return types *)
     | '[' Type ';' Expr ']'                   (* M2d fixed array; the length: type-system.md §16.1, ADR 0083 §2.7 *)
     | ('Slice' | 'SliceMut') '<' Type '>'     (* M2d slices *)
     | 'Result' '<' Type ',' Type '>'          (* M3a; type-system.md §17 *)
     | Type '?'                                (* M6c: optional; `borrow T?` is an optional reference *)
     | '(' Type ')'                            (* M11 (G6): `borrow (T?)` is a reference to an optional *)
     | Attribute* 'async'? 'fn' '(' (Type (',' Type)*)? ')' ('->' Type)?   (* M11 (G8a): a function value,
                                               type-system.md §36.1; G8b′: `@effects(…)`, `@neverPanics` before `fn`, §36.3;
                                               `@builder` in a parameter's type, §36.6 (ADR 0357); `async fn(…)`:
                                               an async function value, §36.1a (ADR 0375) *)
     | Identifier '<' GenericArg (',' GenericArg)* '>'   (* M6a: an instantiation of a generic struct or enum; also
                                                  Box, Pool, … *)
     | 'extern' StringLiteral 'fn' '(' (Type (',' Type)*)? ')' ('->' Type)?   (* M8d: a pointer to a C function,
                                                  `extern "C" fn(i32) -> i32`; type-system.md §29.5 *)
     | '*' 'mut'? Type                         (* M8a: raw pointer; type-system.md §27 *)
     | 'dyn' Type DynMarker*                   (* M13 G2: an interface instantiation; only behind `borrow` or in
                                                  `Box<…>`; type-system.md §37. `dyn` is a keyword only here *)
     | 'dyn' 'async'? 'mut'? Attribute* 'fn' '(' (Type (',' Type)*)? ')' ('->' Type)? DynMarker*
                                               (* M13 G3: an owning closure's type, §36.5; with `async`, an
                                                  owning async closure's, §36.5a (ADR 0375) *)
DynMarker = '+' ('Send' | 'Share')               (* type-system.md §38.4; `Share`: ADR 0084 §2.5 *)
Sources = '(' Source (',' Source)* ')'           (* only if a type follows the ')'; else '(' Type ')' *)
Source  = Identifier | 'this' | 'static'         (* a parameter, the receiver, or a region (type-system.md §25.2) *)
GenericArg = Type | ConstArg                     (* ADR 0083; type-system.md §20.5 *)
ConstArg   = 'true' | 'false' | IntLiteral | '(' Expr ')'
           (* a name or `E.V` parses as a Type; the parameter's kind decides (N0354). `'(' Expr ')'` only in a type:
              a `(` that a type follows (`(borrow T)`, `(*T)`, `(fn …)`, `(dyn I)`, `(T?)`, `(T)?`) is a Type *)

Block = '{' Statement* '}'
Statement = Block
          | LocalDecl
          | IfStmt
          | 'while' '(' Expr ')' Block
          | 'loop' Block
          | 'break' ';'
          | 'continue' ';'
          | 'return' Expr? ';'
          | 'using' Identifier (':' Type)? '=' Expr ';'      (* M2c *)
          | 'defer' Statement                               (* M2c *)
          | MatchStmt                                       (* M2d; type-system.md §15.2 *)
          | 'for' '(' (Identifier | '_') 'in' Expr ('..' Expr)? ')' Block   (* M2d; type-system.md §16.4; '_': ADR 0421 *)
          | 'unsafe' Block                                  (* M8a; type-system.md §27.4 *)
          | Expr AssignOp Expr ';'        (* assignment: a statement, not an expression *)
          | Expr ';'
LocalDecl = ('let' | 'var') Identifier (':' Type)? ('=' Expr)? ';'   (* a function's result type may be a tuple: ADR 0285 §3.3 *)
          | 'let' '_' '=' Expr ';'          (* ADR 0072: evaluates Expr and destroys its value, as `Expr;` *)
          | 'let' Pattern '=' Expr 'else' Block ';'   (* ADR 0117; type-system.md §15.5: Block must leave *)
          | 'let' StructPattern '=' Expr ';'          (* ADR 0123; §15.5: the pattern cannot fail *)
          | 'let' TuplePattern '=' Tuple ('else' Block)? ';'   (* ADR 0285; §15.5: as many values as patterns *)
IfStmt    = 'if' '(' Expr ')' Block ('else' (IfStmt | Block))?
AssignOp  = '=' | '+=' | '-=' | '*=' | '/=' | '%=' | '&=' | '|=' | '^=' | '<<=' | '>>='
```

`MatchStmt`, its `Scrutinee`, `Tuple`, `Arm` and `Pattern` (with `Bound`, `SliceItem`, `Literal`, `Payload` and
`Binding`; a `TuplePattern` is a `PrimPattern` of two to six patterns) are defined once, in type-system.md §15.2, beside the rules that give them meaning; `Guard` is in §2.1 below. `Expr` is defined by
§2.1: its precedence table, over the operands that `Primary`, `Postfix` and `Await` produce.

Notes:
- Braces are **mandatory** after `if`, `else`, `while` and `loop`, so there is no dangling-else ambiguity.
- An expression statement whose expression ends with a trailing block (ADR 0356 §2.3) may omit its `;`, as a
  statement that ends with an `if`'s or a loop's block does.
- Assignment is a statement, so `if (x = 1)` is a syntax error. The assignment target
  must be a name, `this`, a member access or an element (N0104 otherwise). Whether it is
  *assignable* (a `var`, or `this` in a `borrow mut this` method: ADR 0107) is checked later.
- A `LocalDecl` without an initialiser must have a type annotation (enforced by the
  checker, not the parser).
- After `let`, a pattern is read when one starts there that cannot be a declared name: a literal, `null`, `-1`,
  `(`, `[`, a string, `|`, or a name followed by `(`, `.`, `@`, `{` or `|` (ADR 0117, ADR 0123). Then `else` and its
  block are required: `let Some(v) = x;` is N0100, and so are `var` and a type annotation with `else`. Only a struct
  pattern, `let P { x, y } = e;`, may stand without `else` (ADR 0123 §2.4). A single name followed by `=` is a
  declaration; when `else` follows its value, it is a `let … else` whose pattern is that name.
- A struct pattern (ADR 0123; type-system.md §15.2) is a name followed by `{`. In a pattern that cannot be a struct
  literal or a block: an arm's block follows `=>`, and a condition that tests with `is` is parenthesised
  (`if (p is P { x: 0, .. }) { … }`).

### 2.1 Expressions and precedence

From lowest to highest binding. All binary levels are left-associative except
comparisons, which are **non-associative**: `a < b < c` is error N0103, and `??`, which is right-associative.

| Level | Operators | Notes |
|---|---|---|
| 0 | `??` | right-assoc, short-circuit (ADR 0072; type-system.md §22.1). An unparenthesised `\|\|` or `&&` operand beside it is N0100. The right operand may be a block, `a ?? { … }` (ADR 0138 §2), read as a branch of an `if` is |
| 1 | `\|\|` | short-circuit |
| 2 | `&&` | short-circuit |
| 3 | `== != < <= > >=`, `is` | non-associative. `e is P` (ADR 0085 §2.8; type-system.md §15.4): after `is` the pattern grammar reads as far as it can, so a `\|` there is an or-pattern: `(c is 'a') \| flag` needs the parentheses |
| 4 | `\|` | |
| 5 | `^` | |
| 6 | `&` | |
| 7 | `<< >>` | |
| 8 | `+ -` | |
| 9 | `* / %` | |
| 10 | `as` | `Expr 'as' Type`, left-assoc (`x as u32 as u64`). A primitive type name (`u8` … `u64`, `i8` … `i64`, `usize`, `isize`, `f32`, `f64`, `bool`, `char`) takes no type arguments, so `a as u64 < b` is `(a as u64) < b` (ADR 0075 §2.13) |
| 11 | unary `- ! ~` (ADR 0176), `*` (ADR 0075 §2.14: reading through a reference), `borrow`, `borrow mut`, `move`; `await` (L1) | prefix, right-assoc (`- -x`); `await`'s operand: below |
| 12 | postfix: call `(...)`, member `.name`, index and slice `[...]`, `?` (propagate), `!` (unwrap) | left to right: `Postfix` below |

The ordering puts bitwise operators **above** comparisons (as in Rust and Swift), so
`x & 1 == 0` parses as `(x & 1) == 0`. This avoids a well-known C/C# pitfall.

```
Primary = IntLiteral | FloatLiteral | StringLiteral | CharLiteral | 'true' | 'false' | 'null'
        | Identifier GenericArgs? | '(' Expr ')' | 'this'
        | 'Self' | 'Self' '{' FieldInits? '}'               (* ADR 0086 §2.2; §1.3 *)
        | 'unsafe' '{' Expr '}'                              (* M8a: an unsafe expression *)
        | IfExpr | MatchExpr                                 (* M11 (G5): type-system.md §15.3 *)
        | '(' (ClosureParam (',' ClosureParam)*)? ')' '=>' (Block | Expr)   (* M11 (G8b): a closure, §36.2 *)
        | 'move' '(' (ClosureParam (',' ClosureParam)*)? ')' '=>' (Block | Expr)   (* M13 G3: a move literal, §36.5 *)
        | 'async' 'move'? '(' (ClosureParam (',' ClosureParam)*)? ')' '=>' (Block | Expr)
                                                     (* L1: an async closure, §40.3; `move`: a child that owns what it
                                                        captures, §40.5, ADR 0033 *)
        | Identifier ('.' Identifier)? GenericArgs? '{' FieldInits? '}'
                                                     (* struct literal, M2a; GenericArgs M6a; `dep.Point { … }`,
                                                        `dep.Pair<u8> { … }`: a dependency's type, type-system.md §2 *)
        | '[' Expr (',' Expr)* ','? ']' | '[' Expr ';' IntLiteral ']'   (* array literals, M2d *)
        | '[' ']'                                    (* the empty slice, ADR 0075 §2.9 *)
        | '[' Expr ':' Expr (',' Expr ':' Expr)* ','? ']'   (* an array by index, in a static's initialiser:
                                                        type-system.md §39.4, ADR 0091 §2.3 *)
IsTest  = Operand 'is' Pattern                       (* level 3; Pattern: type-system.md §15.2, §15.4 *)
Operand = Expr                                       (* of levels 4 to 12: what a level 3 operator takes on its left *)
ClosureParam = Identifier (':' Type)?             (* a '(' … ')' followed by '=>' is a closure *)
IfExpr    = 'if' '(' Expr ')' Branch 'else' (IfExpr | Branch)
MatchExpr = 'match' Scrutinee '{' (ValueArm (',' ValueArm)* ','?)? '}'   (* Scrutinee, Tuple: type-system.md §15.2 *)
ValueArm  = Pattern Guard? '=>' Branch               (* Guard: type-system.md §15.2 *)
Guard     = 'if' '(' Expr ')'                        (* ADR 0085 §2.2; an `Arm` of a MatchStmt takes one too *)
Branch    = Expr | Block | ValueBlock                (* a Block branch must not complete *)
ValueBlock = '{' Statement* Expr '}'                 (* its last Expr has no ';' (ADR 0073 §2.3) *)
FieldInits = FieldInit (',' FieldInit)* ','?
FieldInit  = Identifier ':' Expr
GenericArgs = '<' GenericArg (',' GenericArg)* '>'   (* only when followed by '(', '.' or '{' — see below *)
Postfix = Primary ( '(' ArgList? ')' TrailingBlock? | '.' Identifier | '[' IndexOrRange ']'
                  | '?' | '!' )*                     (* M3a: propagate / unwrap a Result *)
        | Primary TrailingBlock Postfix'*            (* ADR 0356 §2.2: `VStack { … }`, the block the only argument,
                                                        after a name or a member whose `{` opens no struct literal *)
TrailingBlock = Block                                (* ADR 0356: the closure `() => Block`, the call's last argument;
                                                        after it only `.`, `?` and `!` continue: `(` and `[` do not *)
IndexOrRange = Expr | Expr? '..' Expr?               (* M2d: element or slice *)
ArgList = Arg (',' Arg)* ','?
Arg     = 'mut' Expr | Expr                (* `mut x` for a `borrow mut` parameter, M2b *)
Await   = 'await' AwaitOperand ( '?' | '!' ) PostfixRest*         (* L1; type-system.md §40.2, ADR 0031 §3.1 *)
        | 'await' AwaitOperand
AwaitOperand = Primary ( '(' ArgList? ')' | '.' Identifier | '[' IndexOrRange ']' )*
PostfixRest  = '(' ArgList? ')' | '.' Identifier | '[' IndexOrRange ']' | '?' | '!'
```

**`await`** (L1, ADR 0031 §3.1): its operand is a primary followed by calls, member accesses and indexes, and the first
`?` or `!` ends it. That suffix, and every postfix after it, applies to the awaited value: `await f(x)?` is
`(await f(x))?`, and `await f(x)?.len` is `((await f(x))?).len`. A task is never a `Result`, so a `?` that the
operand would take could never type.

**Generic arguments in expressions** (`truncate<i64>(x)`, and since M6a `id<i32>(x)`,
`Pair<u8>.make()` and `Pair<u8> { … }`): after an identifier, `<` starts generic arguments if the
tokens up to the matching `>` can only form types (identifiers, `.`, `,`, `;`, `*` (M8a), `?` (M9a: optional
types, as in `Vector<Box<Pair>?>.create()`), integer literals, `borrow`, `mut`, and balanced `<…>` and `[…]`), or
const arguments (ADR 0083: `true` and `false`; not `( … )`), and the `>` is followed by `(`, `.` or `{`, or (since
C7d, for a generic function's instance as a value, `release<T>`, type-system §34.1) by `)`, `,`, `;`
or `]`, which cannot follow a comparison's `>` (it needs an operand). Otherwise `<` is the less-than
operator. Write `(f < T) > (x)` to mean the comparison. Since 0.26.0 (ADR 0083 §2.1), `f(i < k, true, j > (k))` is
the call `i<k, true, j>(k)`, an error where `i` is not generic: write `(i < k)`; `f(i < (k), j > (k))` still
compares, since `(` cannot be a generic argument in an expression.

**Struct literals** (M2a): in expression position, an identifier *immediately followed by `{`* is
a struct literal when the braces are empty or start with a name and `:` (`Point { x: 1 }`, `Empty {}`), or with a
name and `,` or `}` (Rust's shorthand, `Point { x, y }`, which the literal then refuses: N0100, write `x: x`). This
is unambiguous in CeeSafe because every `{` that opens a block follows a keyword (`else`, `loop`), a `)` (conditions
are parenthesised) or a type (`-> T {`), no statement starts with a name and `:` or `,`, and no block is a name
alone (a block ends in a value only as a branch).

**Trailing blocks** (ADR 0356): a `{` right after a call's `)` opens a trailing block, the closure `() => { … }`
given as the call's last argument: `f(x) { … }` is `f(x, () => { … })`. After a name or a member (`a.b`), a `{` that
opens no struct literal (above) is a call whose only argument is the block: `f { … }` is `f() { … }`. `Name {}` is a
struct literal for the parser, and the checker reads it as the call `Name() {}` when `Name` is a function. An
expression statement that ends with a trailing block (or with `Name {}`) needs no `;`. No trailing block is read in
an `await` operand, nor in a condition written without its parentheses (reported).

A `Receiver` (`this`) is only meaningful as the first parameter of a function declared inside a
`struct`. The parser accepts it as any first parameter; the checker rejects it elsewhere (N0232).

### 2.2 Nesting limit (M15 S3)

Nesting is limited to **1,000 levels** per file. Each of these is one level:
- a nested block or statement;
- a type (each `Box<…>` inside another is one level);
- a pattern;
- a unary operand;
- each link of a left-associative chain, so `1 + 1 + 1` is two levels deep, as are `a.b.c` and `f()()`. The links
  are binary operators, `as`, calls, members, indexes, `?` and `!`.

Every later pass recurses over the tree the parser builds, so its depth is what is bounded. Past the limit the parser
reports **N0110** once, at the token where the limit was passed, and stops parsing that file. No other diagnostic in
the file follows it. Hand-written code stays far below the limit: none of the repository's 525 files comes near it.
Before M15, 100,000 levels overflowed ceesafec's stack, ending with SIGSEGV and no message (#3). ceesafec runs every command
on its own 256 MiB stack, so input within the limit compiles whatever the operating system's main-thread stack is
(1 MiB on Windows; measured in milestone-15.md S3).

## 3. Error recovery (normative for diagnostics tests)

- Expected-token errors (N0100) are reported at the current token. When the missing
  token is `;`, they are reported at the end of the previous token instead. The missing token is
  *not* consumed.
- After an error, the parser suppresses further diagnostics until it re-synchronises:
  - in a block: at the next `;` (consumed), `}` (not consumed), or statement keyword
    (`let var if while loop return break continue`). Balanced `{ }` groups are skipped
    whole. An item keyword (`fn`, visibility) ends the block, which reports the missing `}`;
  - inside a `struct` body: at the next member start (identifier followed by `:`, `fn`, or a
    visibility keyword) or the closing `}`;
  - at the top level: at the next declaration keyword (`fn const public internal private
    namespace struct class enum interface impl let var static extern import using type`)
    outside any skipped `{ }` group, or at EOF. Each misplaced declaration is therefore reported
    once (N0101).
- Every parse loop consumes at least one token per iteration or terminates, so
  parsing always terminates.
- Past the nesting limit (§2.2), N0110 ends the file's parse: no later diagnostic is reported in
  that file.

# ADR 0460 — Type parameter lists: a trailing comma, and `fmt` breaks a list that does not fit

- Status: **Accepted**, 2026-12-29 ("Build it as drafted", with §6's four questions as recommended), and built: §8
  says where the build differs from the draft. The owner asked for the recorded gaps to be fixed ("We need to fix
  bugs/gaps found in CeeSafe") and picked this one to be written next ("Type parameter lists").
- It comes from CeeSafe/laravel's `CEESAFE_GAPS.md`: "A list of type parameters can't span lines: `fn f<\n A,\n B,\n>(`
  and `impl<\n ...\n> I for T` are N0100, and `ceesafec fmt` doesn't wrap one, so a header with three or four bounded
  parameters is one long line."
- §1's findings are mine: ceesafec built from main `3ee202b7` (0.95.134 with the changes of 2026-12-29), Linux x64.
- **Decided:** the grammar takes a comma after the last type parameter, as it does after the last parameter, and
  `ceesafec fmt` breaks a type parameter list, one parameter to a line, when its line fits in no other way. No file
  that is formatted today changes unless it has such a line (§2.3).
- Scope:
  - `spec/grammar.md` §2, one `','?` in `TypeParams`, and the book's Appendix H and type-system.md §20.1, which hold
    the same rule;
  - `spec/formatting.md` §3.3 (which lists are broken) and §3.4 (the order);
  - the parser (`parseTypeParameters`, `src/syntax/parser.cee`);
  - the formatter (`fmtWalkTypeParameters`, `src/formatting/formatter.cee`);
  - `tests/formatting` and the corpus's parse-pass and parse-fail;
  - no change to the checker, to a type, to a diagnostic's code or to the editors' grammar, which takes the comma
    already (`editors/tree-sitter-ceesafe/grammar.js`, `type_parameters`).

## 1. Context

### 1.1 What main does

1. **A list over several lines parses**, in a function, a struct and the other declarations, when no comma follows
   the last parameter:

   ```ceesafe
   fn both<
       A: Named,
       B: Named
   >(a: borrow A, b: borrow B) -> usize => a.name().length + b.name().length;
   ```

   So the entry's "can't span lines" is not what main does. What it met is the next point.
2. **A comma after the last parameter is an error**, on one line or several:

   ```text
   struct Pair<
       A,
       B,
   > {
   error[N0100]: expected identifier, found '>'
   ```

   A parameter list, an argument list, a struct literal, an array literal, an attribute's arguments and an enum's
   variants all take that comma (grammar.md §2). A list written one element to a line is written with it everywhere
   else, so it is the first thing a writer tries here.
3. **`ceesafec fmt` joins the list again.** It rewrites the function of point 1 as
   `fn both<A: Named, B: Named>(a: borrow A, b: borrow B) -> usize => …`, since formatting.md §3.3 says: "Type
   parameters, generic arguments, closure parameters and function-type parameters are never broken."
4. **A header that is too long stays too long.** `fmt` breaks the parameter list, and when the line is still past
   120 columns nothing on it is left to break. `fmt --check` passes with the line as it is.

So a writer cannot shorten such a header: the break they write is undone, and the comma is refused.

### 1.2 How often

Among the packages read for this (CeeSafe's own `src` and `lib`, the editor, CeeUI, ceessh, httpclient, mailserver,
CeeDocker, the AWS, MySQL and Redis clients, CeeUsb, CeeSafe.Web, CosmoStore and Laravel), four headers stay past 120
columns after `fmt` because of their type parameters, all in Laravel (§8 has how this was counted again with the
build):

| Where | Columns |
|---|---|
| `src/feature.cee`, `defineRich<S: …, V: …, F: …>(` | 121 |
| `src/event.cee`, `impl<E: …, L: …> ErasedListener for QueuedPush<E, L> {` | 122 |
| `src/application.cee`, `fakeRichFeatureUsing<S: …, V: …, F: …>(` | 131 |
| `src/feature.cee`, `impl<S: …, F: …, H: …, O: …> Handler<AppState> for FeatureRoute<S, F, H, O> {` | 177 |

Each has three or four parameters with two to four bounds. The `impl` headers have no parameter list to break, so
their whole length is the type parameters and the two types.

## 2. Decision (proposed)

### 2.1 The grammar takes the comma

```
TypeParams = '<' TypeParam (',' TypeParam)* ','? '>'
```

in every declaration that has one: a function, a method's signature, a struct, an enum, an interface and an `impl`.
Region and const parameters are parameters of the same list. `<>`, `<,A>` and `<A,,B>` stay errors. The comma means
nothing: the list is the same list.

### 2.2 `fmt` lays a broken list out as any other

A type parameter list becomes a list of formatting.md §3.3. On one line it has no trailing comma (`<A, B,>` loses
it). Broken, it is laid out as a block: `<` ends its line, the parameters are one level in, `>` starts a line at the
header's indentation, and the last parameter is followed by a comma.

```ceesafe
public fn defineRich<
    S: HasFeatures + Any,
    V: ToJson + FromJson + Send + Share,
    F: RichFeature<S, V> + Send + Share,
>(
    borrow mut this,
    flag: F,
) {
```

```ceesafe
impl<
    S: RequestScope + Any,
    F: Flag<S> + Send + Share,
    H: Handler<AppState> + Send + Share,
    O: Handler<AppState> + Send + Share,
> Handler<AppState> for FeatureRoute<S, F, H, O> {
```

A list is broken when its author broke it, as §3.3 says of every list (an element started on a new line starts a
new line), or by §2.3.

### 2.3 It is the last thing `fmt` breaks

Formatting.md §3.4 breaks one construct of a line that does not fit, taking the first kind of seven in order. A type
parameter list is a new eighth kind, after the chain of member calls. So:

- A header's parameter list breaks first, as today. Its type parameters break only if the line is still too long.
- A file that `fmt --check` accepts today is accepted after the change, unless it has a line past 120 columns that
  only a type parameter list can shorten. In the packages of §1.2 those are Laravel's four headers.
- A type parameter list that fits is never broken by `fmt`.

### 2.4 What stays as it is

Generic arguments, in a type (`Map<K, V>`) and in an expression (`f<A, B>(x)`), closure parameters and function-type
parameters are still never broken, and take no trailing comma. None of the recorded long lines comes from them
(§5, question 2).

## 3. Checks

- **`parse-pass`**: the comma after the last parameter in each of the six declarations, with a region parameter and
  a const parameter, on one line and on several.
- **`parse-fail`**: `<>`, `<,A>` and `<A,,B>` are still N0100.
- **`tests/formatting/type-parameters.cee`** and its `.formatted.cee`: a function and an `impl` whose lists are
  broken because nothing else fits; a function whose parameter list breaks and whose type parameters then fit, and
  stay on the line; an author's broken list, kept; `<A, B,>` on one line, which loses its comma; and that formatting
  the result again changes nothing.
- **Nothing else moves**: `fmt --check` over CeeSafe's own sources reports no file, and the formatter's other
  tests (`tests/formatting`, the `fmt snapshots` step) give what they gave.
- **The editors' grammar** parses the new parse-pass file (the `grammar` job of `tests.yml`).

## 4. Alternatives

- **`fmt` breaks the list and writes no comma.** No grammar change, and every released compiler parses the result.
  But this list would be the one broken list without the comma, and adding a parameter would change two lines
  instead of one. The writer who types the comma, as after every other list, would still get N0100.
- **The comma, and no change to `fmt`.** The author's break would still be joined, so the header would still be one
  line.
- **Breaking the type parameters before the parameter list**, in the order they are written. Every function with a
  type parameter and a long parameter list would be laid out anew, in every package. §2.3 changes none of them.
- **A `where` clause after the signature**, as Rust has, which moves the bounds out of the list. It is a change to
  the language for a problem of layout, and `where` has been an ordinary name since ADR 0378.
- **Nothing.** A writer can shorten some headers today by naming a set of bounds once, since an interface may list
  the interfaces it needs (ADR 0086 §2.6), and one bound then stands for several. But each type must then
  implement the new interface, and `Send` and `Share`, which most of the four headers' bounds are, are not
  interfaces and cannot be listed so (N0204).

## 5. Consequences

- A header with long bounds can be formatted to fit, and `fmt` does it.
- Laravel's four headers change the first time it is formatted with the new version, so its `fmt --check` fails
  until then, as after any change to the formatter. No other package read for this has such a line.
- A file with a broken type parameter list has the trailing comma, which 0.95.134 and earlier refuse. A package that
  must build with an older compiler keeps such headers under 120 columns, as it does today.
- The release's seed builds the compiler's own sources with ceesafec 0.95.117 (docs/release.md, step 2), which
  refuses the comma too. No line of `src` needs it today. One that comes to need it is kept under 120 columns until
  the seed is a version that takes it.

## 6. Recommendation and questions (answered 2026-12-29: as recommended)

**Build §2 as written.** Questions for the owner:

1. **The comma, or a broken list without one (§4's first alternative)?** *Recommended:* the comma. It is what every
   other broken list has, and the editors' grammar takes it already.
2. **Generic arguments too?** `Map<K, V,>` in a type and `f<A, B,>(x)` in an expression could take the comma and be
   broken by the same rule. *Recommended:* not here. No recorded line needs it, and an argument list in an expression
   is told from `<` and `>` as operators by what follows it (grammar.md §2), which is a reason to change it alone, if
   at all.
3. **The order: last (§2.3)?** *Recommended:* yes, so that code that is formatted today does not change.
4. **Is an author's broken list kept when it would fit on one line?** *Recommended:* yes, as for every other list
   (formatting.md §3.3). The other choice is that `fmt` joins any list that fits, which would make this list the one
   exception.

## 7. Tests

§3's, each with its expected output written by hand. The parse-pass and formatting tests fail on main today (N0100,
and a list joined or left long); the parse-fail test passes before and after.

## 8. As built (2026-12-29)

§2 is built as written: the parser takes the comma (`parseTypeParameters`, `src/syntax/parser.cee`), and the
formatter makes a declaration's type parameters a list with its own, last, priority (`fmtWalkTypeParameters` and
`priorityTypeParameters`, `src/formatting/formatter.cee`). Where the build differs from the draft, or adds to it:

1. **One reviewed snapshot changed**, where §3 said that the formatter's other tests give what they gave.
   `tests/formatting/region-bounds.cee` has a list its author broke, `struct Parser<region scratch,` and
   `region input: scratch> {` on the next line. `fmt` joined it; by question 4 it is now kept, laid out as a block
   with its comma. No other file of `tests/formatting` formats differently.
2. **An author's broken list keeps the author's lines**, as §3.3 says of every list: `A, B,` written on one line of
   a broken list stays one line. A list that `fmt` breaks has one parameter to a line. A comment inside a list
   breaks it, as in any list.
3. **The editors' grammar check does not read `parse-pass`** (`tools/tree_sitter_check.py` parses `src`, `lib` and
   the corpus programs that compile), so §3's last point is held by a program instead:
   `run-pass/adr0460-type-parameter-lists.cee`, which also shows that the lists mean what they meant, natively and
   in the interpreter.
4. **`<A, B,,>` is in the parse-fail test too**: one comma, not any number.
5. **§1.2, counted again.** Each `.cee` file of the thirteen packages (2,112 files) was formatted by the compiler
   before the change and by the one after it. The results are the same text for all but three files, Laravel's
   `src/feature.cee`, `src/event.cee` and `src/application.cee`, where the four headers of §1.2 and nothing else
   change. Five more headers with type parameters are past 120 columns as they are written (two in httpclient's
   tests, one each in the MySQL client's, CeeSafe.Web's and Laravel's): their files are not formatted, and `fmt`
   shortens each by its parameter list, before and after. Of CeeSafe's own `src`, `lib`, `benchmarks`,
   `integrations`, `book` and `tests`, only the snapshot of point 1 and this ADR's new tests format differently.

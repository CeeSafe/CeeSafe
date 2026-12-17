# ADR 0378 — `drop`, `using`, `own` and `where` are names where nothing begins; a raw `"""` literal on one line

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers); asked for by the Laravel
  for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md: "`drop`, `using`, `own` and `where` are reserved words" and "A raw
  `"""` literal can't be on one line (N0011)"). Two lexer questions, answered apart (§6).
- Scope: grammar.md §1.3 (the contextual words) and §1.6 (raw literals); the lexer (src/syntax/lexer.cee); the
  formatter (a one-line raw literal is kept on its line); the TextMate and Tree-sitter grammars; language-spec.md §3
  (its sentence on `own T`, which is not so); the corpus and the guide. No change to the parser's rules, the AST, the
  checker or the backends.

## 1. Context

### 1.1 The four words

1. Laravel's API names methods `Schema::drop("users")`, a changed column's `->using(...)`, and every query's
   `where(...)`. The port wrote `Schema.dropTable`, `ColumnDefinition.convertUsing`, and named locals otherwise.
2. With 0.95.102 (2026-12-17):

   ```text
   fn drop(borrow this, table: StringView) { }
   error[N0100]: expected identifier, found 'drop', which is a reserved word: choose another name (grammar.md §1.3)
   let where = 1;
   error[N0100]: expected identifier, found 'where', which is a reserved word: choose another name (grammar.md §1.3)
   ```

3. ADR 0370 made the four declaration words contextual and kept the rest reserved because they "appear inside bodies
   or types, or are kept for features to come". For these four that holds less than it seemed:
   - `drop` begins only a struct's `drop { … }` block, where the next token is always `{`;
   - `using` begins only the statement `using name = e;` (`using name: T = e;`), where the next token is a name;
   - `own` is not used by the parser at all: `fn f(t: own String)` is N0105, "expected type, found 'own'", though
     language-spec.md §3 says `own T` is "accepted for readability";
   - `where` is not used either: ADR 0130 §3 kept it reserved for a possible `where` clause, which would be followed
     by a name (`where T: Copy`).
4. As in ADR 0370, a name is never followed by a name in a program that parses (except before the contextual `is`),
   and a name followed by `{` is a struct literal, which a lowercase `drop` type would be the only one to need.

### 1.2 One-line raw literals

5. A raw literal's opening `"""` must end its line (grammar.md §1.6, ADR 0074 §2.6). Short JSON in tests is three
   lines each, or an escaped string:

   ```text
   let j = """{"email": "a@b.co"}""";
   error[N0011]: a raw string literal's opening '"""' must end its line
   ```

   Anything after the opening `"""` on its line is N0011 today, so a one-line form has no meaning to break.

## 2. Decision

### 2.1 Contextual words (by the next token, as ADR 0370)

- `drop` is the keyword when the next token is `{`.
- `using`, `own` and `where` are keywords when the next token is a name other than `is`.
- Everywhere else each is a name: a function, method, field, parameter, local, loop variable or binding
  (`schema.drop("users")`, `query.where("votes", 1)`, `column.using(expression)`, `let own = 1;`).
- Items (structs, enums, interfaces) still cannot be named by them, as a struct literal `drop { … }` or a type `own T`
  would read as the keyword: N0100 there, with the message as today.
- `own` and `where` stay keywords in their contextual places though nothing uses them yet, so a later `own T` or
  `where` clause needs no new reservation. language-spec.md §3's sentence on `own T` is corrected to say it is
  reserved, not accepted.

### 2.2 A raw literal on one line

- `"""` followed on its line by text other than spaces and tabs begins a **one-line raw literal**: its content is the
  text up to the next `"""` on that line, which closes it. Tokens may follow.
- No escapes, no indentation removal, no newline: `"""{"email": "a@b.co"}"""` is `{"email": "a@b.co"}`.
- The content may not be empty, may not hold `"""`, and may not end with `"` (the closing `"""` would then be
  ambiguous): N0011 with a message that says so. A line with no closing `"""` is N0005, as for an unterminated
  literal.
- The multi-line form is unchanged: an opening `"""` that ends its line begins it.
- `$"""` stays N0100 (ADR 0352).

## 3. Alternatives considered

- **Keep the four words reserved.** Each port renames the methods Laravel, SQL builders and resource APIs give
  these names, and every reader meets the renamed API.
- **Make every keyword contextual.** As ADR 0370 §3: words used inside bodies and types (`move`, `type`, `in`, `as`)
  need the parser to decide.
- **Drop the reservation of `own` and `where`** (plain identifiers). Simpler, but a later feature would have to make
  them keywords again where a name is followed by a name, which this ADR's rule already does.
- **One-line raw literals with more quotes** (C#'s `""""…""""` to hold `"""` or a final `"`). More than the need;
  an escaped string holds those.

## 4. Consequences

- **Compatibility.** No program that parses today changes: every use of the words as keywords is followed by the
  token the rule names, and every one-line raw literal is N0011 today.
- **Tools.** The lexer decides from the next token, so the parser, formatter, language server and token dump agree.
  The TextMate grammar still colours the words as keywords (it sees no next token), as for ADR 0370's; the Tree-sitter
  grammar takes them as names where a name is valid. Both grammars learn the one-line raw literal.
- **Formatter.** A one-line raw literal is a token like any string, kept on its line.
- Safety, ownership, determinism and the C backend: unaffected (a lexical change; the token after the lexer is the
  same `StringLiteral`).

## 5. Testing

- run-pass: `drop`, `using`, `own`, `where` as methods, fields, parameters, locals and loop variables, beside a real
  `drop { … }` block and a `using` statement; natively and with `--interp`.
- parse-fail: `struct drop {}` (N0100); `own String` as a type (N0105, unchanged).
- run-pass: one-line raw literals with quotes, backslashes and braces inside, followed by tokens on the line.
- lex-fail: `""""""` (empty), `"""a""""` (ends with `"`), no closing `"""` on the line (N0005).
- tools/tree_sitter_check.py over the corpus; the VS Code keyword test.

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Make `drop` (before `{`), and `using`, `own`, `where` (before a name), contextual (§2.1)? Recommended: **yes**.
2. Keep `own` and `where` as contextual keywords for later features, and correct language-spec.md §3's claim that
   `own T` is accepted? Recommended: **yes**.
3. Add one-line raw literals (§2.2)? Recommended: **yes**.

## 7. Implementation (2026-12-17)

- The lexer (`src/syntax/lexer.cee`, `resolveDeclarationWords`) decides the four words from the next token, as ADR
  0370's; after `struct`, `enum`, `interface`, `type` and `namespace` they stay keywords, so an item named by one is
  N0100 as before. `lexOneLineRawString` reads a one-line raw literal; the multi-line form is unchanged.
- grammar.md §1.3 and §1.6; language-spec.md §3 now says `own` is reserved, not accepted; the guide for agents and
  the agents' template (AGENTS.md) no longer list the four as reserved names.
- The formatter keeps a one-line raw literal on its line as any string token.
- The Tree-sitter scanner reads a one-line raw literal, and a field may be named `drop` (grammar regenerated with
  tree-sitter-cli 0.27.2; `tools/tree_sitter_check.py --highlights`: 936 files, 0 problems); the TextMate grammar
  matches a one-line raw literal (a case in `editors/vscode/test/grammar.test.mjs`). Zed's grammar `rev`
  (editors/zed/extension.toml) is to move to a commit with this grammar when it is released.
- Tests: `run-pass/adr0378-contextual-words.cee`, `parse-fail/adr0378-contextual-words.cee`,
  `parse-fail/adr0378-one-line-raw-literals.cee`; `parse-fail/raw-string-layout.cee` and
  `parse-fail/adr0352-interpolation.cee` changed, since text after an opening `"""` is now a one-line literal.

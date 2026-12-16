# ADR 0370 — `import`, `public`, `internal` and `private` are names where no declaration begins

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/lang`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for the
  owner are §6.
- Scope: grammar.md §1.3 (the contextual words), the lexer (src/syntax/lexer.cee), the Tree-sitter grammar (a field's
  name), the corpus and the guide. No change to the parser's rules, the AST, the checker or the backends.

## 1. Context

1. The gap: "`import` and `internal` are reserved words, so they can't name a variable (`for (import in
   chunk.imports)`)". Vite's manifest has a field `imports`; the port named its loop variable `imported`.
2. Every keyword is reserved (grammar.md §1.3): `let import = 1;` is N0100, "a reserved word: choose another name".
   Two words are already contextual: `is` (ADR 0085) and `class` (ADR 0195).
3. Four words only ever **begin a declaration**: `import` (a file's import), and the visibilities `public`, `internal`
   and `private` (an item, a member, an `extern` block's declaration). Nowhere in the grammar does one stand inside an
   expression, a type or a pattern. They are also the four most likely, of the reserved words, to be a name in data a
   program models: a manifest's `imports`, a key pair's `public` and `private` halves (`pair.public`), a JSON field
   `internal`.
4. The other reserved words are not like them: `type`, `move`, `drop`, `own`, `where`, `in`, `as`, `static`,
   `using`, `defer` and the rest appear inside bodies or types, or are kept for features to come (`yield`, `macro`,
   `own`), where a name of the same spelling would make the grammar depend on more than the next token.

## 2. Decision

`import`, `public`, `internal` and `private` are **contextual**:

- `import` is the keyword when the next token is a name (other than the contextual `is`): `import geometry;`,
  `public import geometry.Point;`.
- `public`, `internal` and `private` are the keyword when the next token is a name (other than `is`), or a word that
  begins a declaration: `fn`, `struct`, `enum`, `interface`, `const`, `static`, `extern`, `unsafe`, `async`, `impl`,
  `type`, `import`, or another visibility.
- Everywhere else each is a name: a local, parameter, field, loop variable, binding, function, method or member
  (`pair.public`, `for (import in chunk.imports)`, `fn import(n: u32)`, `KeyPair { public: 3, private: 4 }`,
  `public public: u32;`).

The choice is made by the lexer from the next token alone, so it is the same for the parser, the formatter, the
language server and every other reader of the tokens, and the token dump of a program that names none of them is
unchanged. It never changes a program that parses today: every use of these words as keywords is followed by such a
token, and no name is followed by one in a program that parses (two names in a row are always an error, except before
the contextual `is`, which is why `is` is left out: `if (public is Some(n))`).

## 3. Alternatives

- **Keep them reserved** (the gap's workaround, a synonym). The cost is small for one program and paid by every
  program that models data with these names; the change costs one pass over the tokens and nothing else.
- **Make every keyword contextual.** Words used inside bodies and types (`move`, `type`, `in`, `as`) would need the
  parser, not the next token, to decide, and words kept for later (`yield`, `macro`) would no longer be free to take.
- **Only `import` and `internal`, as the gap names.** `public` and `private` are the same kind of word with the same
  rule, and `pair.public` is the likelier name. Taking all four keeps one rule for the declaration words.

## 4. Consequences

- `let import = …`, `fn f(public: u32)`, `x.private`, a field `internal: bool;`, a function `fn import()` are
  accepted. A program that used other names is unchanged.
- The VS Code (TextMate) grammar still colours the four words as keywords wherever they stand: a regular expression
  sees no next token, and its keyword list is checked against the compiler's (editors/vscode/test/keywords.test.mjs).
  The Tree-sitter grammar (Zed) reads them as names already, since its lexer looks only for the tokens valid where it
  is; a struct field's name, where a visibility may also begin the member, takes them by name.
- A misplaced `import foo;` inside a function, which was N0100 at `import`, is still an error, now as a statement that
  does not parse.

## 5. Tests

- `run-pass/adr0370-declaration-words.cee`: the four words as fields (with and without a visibility), a struct
  literal's fields, a function, parameters, locals, a loop variable, a match binding, beside `is` and `as`; natively
  and with `--interp`.
- `parse-pass/adr0364-reexports.cee`: `public import` and `public fn import(public: u32)` in its AST dump.
- tools/tree_sitter_check.py over the corpus (the new test included).

## 6. Questions for the owner

1. Make `import`, `public`, `internal` and `private` contextual, by the next token (§2)? Recommended: **yes**.
2. Leave the other reserved words reserved (§1.4)? Recommended: **yes**.

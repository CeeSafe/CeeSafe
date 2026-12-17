# ADR 0393 — The syntax tree as specified JSON, with doc comments: `parse --dump-ast=json`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md).
- Scope: `ceesafec parse` (src/main.cee's options), a JSON writer beside src/syntax/ast_printer.cee, tooling.md (a new
  §13 for the format, §12.1's option table), the guide's ceesafec page, the corpus (`.ast.json` snapshots). No change
  to the language, the parser's rules or the AST tables.

## 1. Context

1. The gap: "`ceesafec parse --dump-ast` leaves out doc comments, and its format isn't specified; there is no JSON
   form." The port's code generator, `laravel-gen` (`gen/`), writes what Laravel for Rust's `#[derive(Model)]` macro
   would, since CeeSafe has no macros (ADR 0087): it runs `ceesafec parse --dump-ast` on each model file and reads
   the S-expressions back with its own reader (`gen/src/tree.cee`).
2. What that costs today:
   - **No doc comments.** A model's settings could be its fields' doc comments or attributes in the source (as
     Laravel's `#[model(table = "...")]`); they are functions in `impl Model` instead (`fn table() => "users"`),
     which the generator recognises by shape, and "an unknown form is an error, not a guess".
   - **No positions.** The tree has no lines or columns, so the generator cannot point at the field it refuses.
   - **Not specified.** tooling.md lists `--dump-ast` among the public options with no format; ast_printer.cee says
     "the format is the reference's byte for byte" (the predecessor's corpus snapshots,
     `tests/reference/tests/corpus/parse-pass/*.ast`). A tool reading it depends on output that may change in any
     release; the generator's error "ceesafec's syntax tree isn't in a form that laravel-gen knows" is that risk.
   - **Its own reader.** Every tool writes an S-expression reader, where JSON has one in every language (CeeSafeLibs'
     `json` among them).
3. Verified with ceesafec 0.95.102 (2026-12-17): for

   ```ceesafe
   /// A user.
   @derive(Equal)
   public struct User {
       /// The name.
       public name: StringView<static>;
   }
   ```

   `parse --dump-ast` prints `(unit (@derive Equal) (struct public User (field public name (StringView static))))`
   (on several lines): neither doc comment, and no position. `--dump-ast=json` and `--format json` are usage errors.
4. The information is there: the AST keeps every node's span (byte offsets), a function's doc comment
   (`Function.doc`), and the lexer keeps every doc comment with its token (`DocComment`), which `ceesafec doc`
   already pairs with each declaration (src/documentation/doc_generator.cee, `docCommentBefore`).

## 2. Decision

### 2.1 The option

`ceesafec parse --dump-ast=json [files…]` (also `--dump-ast json`) writes **one JSON document** on standard output:
the syntax tree of each file, with positions and doc comments, in the format of §2.2, which tooling.md §13 specifies
and which is versioned as `--diagnostics-format=json` is (tooling.md §5.1). Without files, in a package, it is the
root package's files: its sources, then its test files.

`--dump-ast` alone (and `=sexpr`) stays the S-expression form, unchanged, so the corpus' snapshots stay valid; tooling.md
says that form is for the compiler's own tests and **not specified**, and points tools to the JSON form.

Syntax errors: a file that does not parse has `"tree": null` and its diagnostics in the document's `diagnostics`
array, in §5.1's form; the exit status is 1, as `parse` with errors is today. `--diagnostics-format=json` with
`--dump-ast=json` is allowed and changes nothing (the one document carries both).

### 2.2 The document

```json
{
  "version": 1,
  "files": [
    {
      "file": "src/models/user.cee",
      "package": "app",
      "role": "source",
      "tree": {
        "kind": "unit",
        "span": { "start": { "line": 1, "column": 1, "offset": 0 }, "end": { "line": 9, "column": 1, "offset": 140 } },
        "items": [
          {
            "kind": "struct",
            "span": { … },
            "doc": "A user.",
            "attributes": [ { "kind": "attribute", "name": "derive", "arguments": [ { "kind": "name", "name": "Equal", "span": { … } } ], "span": { … } } ],
            "visibility": "public",
            "name": "User",
            "nameSpan": { … },
            "typeParameters": [],
            "regionParameters": [],
            "fields": [
              {
                "kind": "field",
                "span": { … },
                "doc": "The name.",
                "attributes": [],
                "visibility": "public",
                "name": "name",
                "type": { "kind": "namedType", "name": "StringView", "regions": [ "static" ], "arguments": [], "span": { … } }
              }
            ]
          }
        ]
      }
    }
  ],
  "diagnostics": []
}
```

- **Nodes.** Every node is an object with `kind` (a string) and `span`, then its own members. The kinds and their
  members are grammar.md §2's productions, one table per category in tooling.md §13 (items, members, statements,
  expressions, patterns, types, attributes): for each kind, its members, their JSON types, and which may be `null`.
  The whole language is covered, bodies included: `fn table() => "users"` is a `function` whose `expressionBody` is
  `{ "kind": "string", "value": "users", … }`.
- **Positions.** `start` and `end` (exclusive) each give a 1-based `line`, a 1-based `column` in UTF-16 code units
  (as diagnostics count them, §5.1), and a 0-based byte `offset` into the file. A declaration's `nameSpan` is its
  name's.
- **Doc comments.** `doc` is on every declaration that grammar.md §1.2 attaches one to (items, fields, enum variants,
  methods, interface members, `drop` blocks): the text as grammar.md §1.2 defines it, each line after `///` with
  leading spaces removed, lines joined with `\n`, exactly what `ceesafec doc` prints. A declaration without one has
  `"doc": null`. Other comments are not in the tree.
- **Text.** Names, literals and doc comments are JSON strings (UTF-8, escaped as RFC 8259 requires). A string
  literal's `value` is its value, escapes applied, raw `"""` literals with their indentation removed; an integer or
  float literal keeps its source `text` and its `suffix` (`u8`, `f32`), so no precision is lost.
- **Files.** `file` is the path as diagnostics print it (§5.1); `package` is the package's name in package mode and
  absent for files given on the command line; `role` is `"source"` or `"test"`.
- **Order.** Members in the order tooling.md §13 lists them, items and arguments in source order, one line of output
  (as `--diagnostics-format=json`), so that the same files give the same bytes.

### 2.3 Stability

- `version` is the format's. Within a version, kinds and members **may be added** (a new language feature adds
  nodes, a new member defaults to absent in older output), and are **never removed, renamed or retyped**; a reader
  must ignore members and kinds it does not know. A change that removes or renames is version 2, and `--dump-ast=json`
  keeps writing version 1 for one minor release after version 2 appears, behind `--dump-ast=json1`.
- tooling.md §13 is generated from the writer's tables and checked by `tools/spec_check.py`, so the specification
  and the output cannot drift.

### 2.4 The MCP server

The MCP server gains `ceesafe_parse` (`files` or `package`, as `ceesafe_check`), answering this document, so an agent
writing a generator reads the same tree without a shell.

## 3. Alternatives

- **Add doc comments and positions to the S-expressions, and specify them.** The 55 reference snapshots would all
  change, every tool would still need an S-expression reader, and the format's grammar (when is a word a name, a
  keyword, a literal?) would need specifying too. JSON needs neither.
- **`ceesafec doc --format json`.** `doc` already pairs doc comments with declarations, but documents only the
  public surface and signatures, not bodies or private items; laravel-gen reads the bodies of `impl Model` and private
  fields.
- **The checked tree (HIR) as JSON**, with types resolved. Much more useful to some tools, but it ties the format to
  the checker's internals, needs the program to type-check (a generator runs before the generated code exists), and
  is far larger to specify. It can come later as `check --dump-hir=json` with its own ADR.
- **Expose the parser as a CeeSafe package** (the compiler is written in CeeSafe, src/syntax/). A generator would
  then import it, with no process and no JSON. But the compiler's sources are not an API, and freezing the AST tables
  would bind every parser change; the JSON is a narrower contract.
- **A macro system instead of generators.** By design not (ADR 0087).

## 4. Consequences

- laravel-gen replaces `gen/src/tree.cee` with CeeSafeLibs' `json`, can read model settings from doc comments or
  attributes, and reports the line and column of what it refuses.
- `--dump-ast` (S-expressions) is documented as unspecified and internal-in-spirit, though it stays public and
  unchanged.
- The format's table is a second description of grammar.md §2; `tools/spec_check.py` keeps them in step.
- Implementation size: **medium**: a JSON writer over the AST tables (about 1,500 lines, as large as
  ast_printer.cee's 1,218 since it walks the same nodes, plus positions and doc comments), the option, tooling.md
  §13, snapshots, and the MCP tool.

## 5. Testing

- Every `parse-pass` and `run-pass` program in the corpus gets an `.ast.json` snapshot compared by
  `tools/run_corpus.py`; each document is checked to be valid JSON, and every node's `kind` and members against
  tooling.md §13's tables (a test that walks the document).
- `parse-pass/adr0393-docs.cee`: doc comments on every kind of declaration that takes one, `////` (not a doc
  comment), a doc comment before attributes, a run broken by a blank line, a doc comment on a `drop` block.
- Positions: a file with tabs, CRLF line ends, and characters outside the BMP (UTF-16 columns), checked against
  `--diagnostics-format=json`'s for an error at the same token.
- A file with a syntax error: `"tree": null`, the diagnostic, exit status 1.
- The MCP tool through `tools/mcp_package_check.py`.

## 6. Questions for the owner

1. Add **`parse --dump-ast=json`**, a specified, versioned JSON tree with positions and doc comments, and keep the
   S-expression form unchanged and unspecified (§2.1)? Recommended: **yes**.
2. Cover the **whole syntax**, bodies included, rather than declarations only (§2.2)? Recommended: **yes**:
   generators read bodies (`fn table() => "users"`), and a declarations-only format would need a second version
   soon.
3. The stability rule: **additions within a version, removals only in a new version** (§2.3)? Recommended: **yes**,
   as for diagnostics' JSON.
4. Add the **`ceesafe_parse` MCP tool** (§2.4)? Recommended: **yes**, small and in keeping with `ceesafe_check`.

**Answers (the owner, 2026-12-17):** 1. yes, as recommended; 2. yes, as recommended; 3. yes, as recommended; 4. yes, as recommended.

## 7. Implementation (2026-12-17)

- `src/syntax/ast_json.cee` writes the document from the parser's tables; `parse --dump-ast=json` (and `--dump-ast
  json`, `=json1`; `=sexpr` is the old form) in `src/main.cee`, and the MCP tool `ceesafe_parse` in
  `src/tooling/mcp_server.cee`, share `syntaxTreesJson`. Specified in tooling.md §13 (the kinds' tables), §6.3 (the
  tool) and §12.1 (the option), with the guide's command-line and agents pages.
- **Changes from §2.2, decided while implementing:**
  - Kinds are unique across the categories, so that a reader needs no context to know a node: an expression's `if`,
    `match`, `unsafe` and block are `ifExpression`, `matchExpression`, `unsafeExpression` and `blockExpression`, and
    every pattern's kind ends in `Pattern`. Types end in `Type` (`namedType` as §2.2 shows).
  - `namedType` has no `regions` member: the parser keeps region arguments among the type arguments, so they are
    `namedType` nodes in `arguments`.
  - A `_` among a variant pattern's bindings has no span in the tree: it is a `wildcardPattern` whose `span` is
    `null`, the one exception, which tooling.md §13 states.
  - `doc` is grammar.md §1.2's text as the lexer keeps it (all spaces and tabs after `///` removed), which is what
    the compiler pairs with declarations; `ceesafec doc` removes only one space so that Markdown indentation is kept.
    §2.2 said both; the lexer's is the grammar's.
  - §2.3's "tooling.md §13 is generated from the writer's tables": instead, `tools/ast_json_check.py` (contract step
    `astjson`) checks the output against the tables, kind by kind and member by member, for every parse-pass and
    run-pass program of the corpus, and fails on a kind of the tables that no program produces. That keeps the
    specification and the writer in step without a generator; §5's per-program `.ast.json` snapshots are not added,
    since the check covers every node's form and its positions and doc comments are computed independently.
- Tests: `tools/ast_json_check.py`: the corpus's parse-pass and run-pass programs and `tests/astjson/` (`docs.cee`:
  doc comments on every kind of declaration that takes one, before attributes, across a blank line, `////`;
  `positions.cee`: tabs, CRLF and lone CR line ends, characters outside the BMP; `forms.cee`: an imported C enum and an
  indexed array, which the corpus lacks). Positions and doc comments are
  worked out by the script from the files' bytes (an independent oracle), not taken from the compiler. A syntax error
  gives `"tree": null`, the diagnostic and status 1; a package gives `package` and `role`. `tools/mcp_test_check.py`
  checks `ceesafe_parse` is listed and answers the document.
- Also: the book's appendix E (`--dump-ast`'s row) and appendix I (`ceesafe_parse` in the tools' table), and
  tools/contract_tests.py's `astjson` step.
- Run on 2026-12-17 with out/ceesafec built from this tree: `tools/ast_json_check.py`, 637 files and 99 kinds,
  0 problems; `tools/mcp_test_check.py`, `tools/mcp_api_check.py`, `tools/cli_check.py` (61 options against the help
  text and §12.1), `tools/guide_check.py`, `tools/book_appendix_check.py` and `tools/spec_check.py`, 0 problems.

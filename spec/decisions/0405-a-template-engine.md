# ADR 0405 — A template engine, a MiniJinja-compatible subset: CeeSafeLibs' `jinja`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `jinja` (new): lexer, parser, a tree-walking renderer, the built-in filters, tests and
  functions; `tests/`, `tools/oracle`. Depends on lib/std and CeeSafeLibs' `json`. No change to the language,
  lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md: "Template engine — views and mail templates. This package has a small step for the root view
   (`{{ }}` holes, `~`, calls, comments); MiniJinja's statements (`{% if %}`, `{% for %}`), filters and inheritance
   aren't there." The stopgap is `src/view.cee` (414 lines).
2. Laravel for Rust renders every view with MiniJinja 2 (`templates.md`, `views.md`; `laravel-rust-http`'s
   `view/jinja.rs`): `resources/views/*.html`, names with dots (`layouts.app`), HTML auto-escaping, undefined
   behaviour `SemiStrict` (an undefined value is an error when printed or iterated, false in a test), a loader that
   finds views and vendor views, and Laravel's own filters and functions (`date`, `for_humans`, `js`, `escape`,
   `vite`, `url`, `route`, `head`, `csrf_field`, `error`, `old`, `session`, `attributes`, `feature`).
3. Mail makes it a Phase 5 blocker: a mailable renders `mail.<name>`, and Laravel's own `laravel::mail.layout`,
   `message` and `components` use `extends`, `block`, `macro`, `call` and `caller()` (`mail.md`, "Customizing the
   components").
4. What templates use, from `templates.md`: `{{ }}`, `{% %}`, `{# #}`, `-` whitespace control, `raw`; expressions
   with literals, lists, maps, attributes, items, slices, arithmetic, `~`, comparisons, `in`, `and`/`or`/`not`,
   `x if c else y`, `is` tests, filters with arguments and keywords, calls; `if`/`elif`/`else`, `for` with `else`,
   an inline `if`, `loop.*`, `break`/`continue`; `set` (and block `set`), `with`, `namespace()`; `extends`, `block`,
   `super()`; `include` with `ignore missing`; `import`, `from … import`, `macro` with defaults, `call`; about forty
   filters and twenty tests; `range`, `dict`, `namespace`, `debug`.

## 2. Decision

```ceesafe
var env = Environment.create()?;
env.setLoader(Box.create(ViewFinder.create(basePath)?)?);         // impl TemplateLoader: name -> source text
env.setAutoEscape(AutoEscape.Html);
env.setUndefined(Undefined.SemiStrict);
env.addFilter("money", Box.create(Money {})?)?;                   // impl Filter
env.addFunction("csrf_field", Box.create(CsrfField {})?)?;        // impl Function
let page = env.template("users.index")?;                          // parsed once, kept by name
let html = page.render(borrow context)?;                          // context: Value (a map); Result<String, TemplateError>
let text = env.renderString("Hello {{ name }}", borrow context)?;
```

1. **Values.** `Value` is `Undefined`, `None`, `Bool`, `Int(i64)`, `Float(f64)`, `String` (with a `safe` mark),
   `Bytes`, `List`, `Map` (insertion-ordered, string keys), `Macro`, `Namespace`, and `Object(Arc<dyn TemplateObject>)`
   for values a host computes lazily. `Value.fromJson(borrow JsonValue)` and `ToValue` (implemented for the
   built-in types, `String`, `Vector<T>`, `JsonValue`) bring data in; the port's `data!`-like builder makes maps.
   Values are reference-counted inside so `loop`, `set` and macro arguments do not copy lists.
2. **Syntax and meaning are MiniJinja 2's** for everything §1.4 lists, with its defaults: no `trim_blocks` or
   `lstrip_blocks` unless set, the last newline kept or dropped as MiniJinja's `keep_trailing_newline` (false), `-`
   and `+` whitespace control, Python's operator precedence, integer division `//`, `**`, `%` on numbers only, string
   concatenation with `~` and `+`, `loop.index`, `index0`, `revindex`, `first`, `last`, `length`, `previtem`,
   `nextitem`, `cycle()`, `changed()`, and `loop(…)` for `recursive` loops. Escaping is MiniJinja's HTML escape
   (`& < > " '`, and `/` as `&#x2f;`), which the port's stopgap already matches byte for byte.
3. **Filters**: `upper`, `lower`, `title`, `capitalize`, `trim`, `replace`, `split`, `lines`, `format`, `urlencode`,
   `length`, `count`, `join`, `first`, `last`, `min`, `max`, `sum`, `sort`, `reverse`, `unique`, `map`, `select`,
   `reject`, `selectattr`, `rejectattr`, `groupby`, `batch`, `slice`, `round`, `abs`, `int`, `float`, `items`,
   `dictsort`, `default`/`d`, `safe`, `escape`/`e`, `tojson`, `pprint`, `list`, `string`, `bool`, `attr`,
   `indent`, and `minijinja-contrib`'s `truncate` and `wordcount`, which Laravel's documentation points to.
   **Tests**: `defined`, `undefined`, `none`, `true`, `false`, `boolean`,
   `number`, `integer`, `float`, `string`, `sequence`, `mapping`, `iterable`, `safe`, `odd`, `even`,
   `divisibleby`, `eq`/`==`, `ne`, `lt`, `le`, `gt`, `ge`, `in`, `startingwith`, `endingwith`, `filter`, `test`.
   **Functions**: `range`, `dict`, `namespace`, `debug`. Laravel's own (`date`, `for_humans`, `js`, `vite`, ...)
   are the port's, registered as above.
4. **Host functions read the render's state**: `Function.call(borrow this, state: borrow State, args: borrow
   Arguments) -> Result<Value, TemplateError>`; `state.lookup("errors")`, `state.templateName()`, and
   `state.host()`, a `borrow dyn Any` (ADR 0362) the caller passes to `renderWith`, through which `csrf_token`,
   `session` and `old` reach the request without globals.
5. **Errors** carry a kind, the template's name, line and column, and a message; `describe` writes the line and a
   caret, which Laravel's debug page shows. A template that loops for ever or recurses without end stops with
   `TooDeep` (recursion over 500 levels: includes, macros, `recursive` loops) or `OutOfFuel` when the host set a fuel
   limit (an instruction count per render, off by default).
6. **Out of the first version**: `{% filter %}` blocks, `{% autoescape %}` blocks, `{% do %}`, the `|tojson` of
   arbitrary host objects beyond `Value`, async rendering, compiling templates to CeeSafe ahead of time, sandboxing,
   i18n extensions, and MiniJinja's `Undefined.Chainable`.

## 3. Alternatives

- **Port MiniJinja's code**: the shortest path to exact behaviour, but MiniJinja is Apache-2.0, which a
  GPL-2.0-only package cannot take in (ADR 0400 §4). It is used as the oracle instead (§5).
- **Compile templates to CeeSafe at build time**, through the port's generator: type-checked views and no
  interpreter, but Laravel resolves templates by name at run time, vendor views override built-in ones, and
  `renderString` renders text it never saw at build time. A compiler can come later over the same parser.
- **A smaller engine (Mustache, or the port's stopgap grown)**: less code, but every Laravel view and mail template
  would be rewritten, and Laravel for Rust's own mail components need inheritance and macros.
- **Values as `JsonValue` directly**: no new type, but JSON has no undefined, safe strings, macros or namespaces,
  and copying a JSON tree per `set` is slow; `Value.fromJson` keeps the bridge one call.

## 4. Consequences

- Safety: no `unsafe`; the parser and renderer use explicit stacks or bounded recursion (§2.5), so a hostile or
  broken template cannot overflow the C stack. Auto-escaping is on for `.html` names by default.
- The port replaces `src/view.cee` and can render Laravel's mail components and every documented view.
- Licence: the package is GPL-2.0-only with the OpenSSL exception, like CeeSafeLibs; it is written from Jinja's and
  MiniJinja's documentation, and MiniJinja runs only as an external oracle.

## 5. Testing

- `tests/cases/`: about 600 templates with contexts and expected output or error kind. The expected outputs are
  produced by `tools/oracle`, a small Rust program on MiniJinja 2 with the port's settings (HTML escape, SemiStrict),
  and checked in CI so a MiniJinja update that changes one is seen; the expectations themselves are reviewed edits.
- Laravel for Rust's template and mail tests, ported; the port's root view rendered byte for byte as before.
- A differential fuzzer: random templates from a grammar, rendered by both, compared (output or error kind).
- `--sweep alloc`; deep nesting, 100,000-item loops and long `~` chains for time and memory.

## 6. Size estimate

About 7,000 to 9,000 lines: lexer and parser 2,000, renderer 2,500, values 1,000, filters and tests 2,000; with
4,000 of tests. Five to six person-weeks, the largest of the libraries here.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **A MiniJinja-compatible subset in CeeSafeLibs, named `jinja`**? Recommended: **yes**.
2. **Written from the documentation, MiniJinja only as an oracle** (licence)? Recommended: **yes**.
3. **A tree-walking interpreter first, a build-time compiler maybe later**? Recommended: **yes**.
4. **Host state through `renderWith(context, host: borrow dyn Any)`** rather than task-local values? Recommended:
   **yes**: explicit, and it works outside a request (mail rendered by a queue worker).
5. **SemiStrict undefined as the port's setting, Lenient as the library's default** (MiniJinja's own default)?
   Recommended: **yes**.

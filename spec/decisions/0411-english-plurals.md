# ADR 0411 — English plurals and singulars: CeeSafeLibs' `inflect`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `inflect` (new): the rules, irregulars and uncountables, `tests/`, `tools/oracle`. Depends on
  CeeSafeLibs' `regex` (ADR 0369). No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md: "Pluralizer — `Str::plural`, table names from model names".
2. Laravel for Rust (`strings.md`, "Plurals"; `laravel-rust-core`'s `str/inflect.rs`): `"photo".plural()` is
   `photos`, `category` `categories`, `child` `children`, `BlogPost` `BlogPosts`, `"people".singular()` `person`;
   in a name the last word changes and keeps its case; an all-capitals acronym takes a lower-case `s` (`APIs`); a
   plural or uncountable word stays (`sheep`). It splits the last word itself and calls the `pluralizer` crate 0.6,
   a Rust port of the JavaScript `pluralize` library, with its ordered regular-expression rules, irregular pairs and
   uncountable list, and case restoration (`Person` gives `People`, `PERSON` gives `PEOPLE`).
3. The framework uses it for model tables (`BlogPost` → `blog_posts`), foreign keys and `constrained()`, relation
   and route parameter names (`model/route.rs`), and the `make:*` commands. The port has English's regular plural
   only (`src/schema.cee:589`), and each model names its table.
4. `pluralize`'s rules are regular expressions with `$1`-style replacements and no look-around, which ADR 0369's
   `regex` runs as written.

## 2. Decision

```ceesafe
let p = Inflect.plural("category")?;          // Result<String, AllocError>: "categories"
let s = Inflect.singular("People")?;          // "Person"
let isPlural = Inflect.isPlural("sheep");     // true
let label = Inflect.pluralize("item", count, true)?;   // "3 items", as pluralize(word, count, inclusive)
```

1. **`pluralize`'s rules, as `pluralizer` 0.6 has them**: the plural and singular rule lists in their order (later
   rules win), the irregular pairs, the uncountable words and patterns, and case restoration (all lower, all upper,
   title case, or the original's case letter by letter). Compiled once, on first use, into `Regex`es kept in a
   `OnceLock` (lib/std), so the package is safe to call from any thread.
2. **Words, not names**: `inflect` changes one word. Laravel's handling of names (the last word of `BlogPost` or
   `blog_posts`, acronyms such as `API` → `APIs`) is Laravel for Rust's own `inflect.rs`, 120 lines, which stays in
   the port on top of this package.
3. **Additions by the program**: `Inflector.create()` with `addPlural(rule, replacement)`, `addSingular`,
   `addIrregular`, `addUncountable`, as `pluralize`'s API; `Inflect.plural` and the rest use the default set.
4. **Out**: other languages, ordinals, `titleize` and the rest of Rails' inflector, which Laravel's `Str` has
   elsewhere.

## 3. Alternatives

- **The rules written as code**, without `regex`: no dependency, but about 200 rules to turn into hand-written
  matching, and a harder comparison with the original lists. `regex` exists now.
- **Doctrine's inflector** (what PHP Laravel uses): different rules and results from Laravel for Rust's; the port
  follows Laravel for Rust.
- **In the port only**: it is small, but other CeeSafe programs (generators, CLIs that print counts) want it, and the
  port wants the regular-expression rules isolated from its string helpers.

## 4. Consequences

- The port gets Laravel for Rust's `plural` and `singular`, so models can derive table names as the framework does,
  and `make:*` names files as it does.
- Safety: no `unsafe`; the rules are fixed text, compiled once; user words are bounded by the caller.
- Licence: `pluralize` (JavaScript) and `pluralizer` (Rust) are MIT; the rule lists are taken under MIT, with the
  notices in the package's README and source.

## 5. Testing

- The test tables of `pluralize` (several hundred singular and plural pairs) and of `pluralizer`, both ways.
- `tools/oracle`: a Rust program on `pluralizer` 0.6 runs a word list (the 10,000 most common English nouns, and every
  word in the rules) and the package compares every answer.
- Laravel for Rust's `inflect.rs` tests, ported with the port's wrapper.

## 6. Size estimate

About 400 to 600 lines, half of them the rule lists, with 300 lines of tests and the oracle's word list. Three to
four days.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **An `inflect` package in CeeSafeLibs on `regex`**? Recommended: **yes**.
2. **`pluralizer` 0.6's rules exactly**, not Doctrine's or Rails'? Recommended: **yes**: they are what Laravel for
   Rust produces.
3. **Laravel's name handling (last word, acronyms) in the port**? Recommended: **yes**.

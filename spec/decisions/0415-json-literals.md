# ADR 0415 — JSON literals without macros: CeeSafeLibs' `Json.literal`, `Json.value` and chained `with`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers). Asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md, "json": "No literal for a JSON value (`json!`)"). To be
  implemented in CeeSafeLibs' `json` (branch `claude/laravel-gaps`). Probed with ceesafec 0.95.102 and CeeSafeLibs'
  `json` at b4bd46d, through stand-ins written outside the package (§5).
- Scope: CeeSafeLibs' `json`: `src/parse.cee` (a private option for single-quoted strings), `src/write.cee` (a
  private mode of `JsonWriter` that builds a tree), `src/typed.cee` (`Json.literal`, `Json.value`), `src/value.cee`
  (`JsonValue.with`, `JsonValue.and`), `tests/`, README. No change to the language, lib/core or lib/std.

## 1. Context

1. Rust programs write JSON values with serde_json's `json!` macro: `json!({ "message": "Not Found" })`. Laravel for
   Rust 0.3.0 calls it 2,072 times in its crates (doc comments included); 1,683 of them (81%) hold only constants,
   the rest put locals or calls in it (`json!({ "ok": false, "error": error })`). Laravel's tests are mostly
   `assert_json(json!({...}))`, `assert_json_fragment` and `assert_database_has`.
2. CeeSafe has no macros (ADR 0087). The json package's README says "builders stand in for serde's json! macro":
   `JsonValue.object()`, then `insert(key, value)?` per member, with `JsonValue.string(text)?` for each string. The
   port has 27 such objects so far, in `src/` and `tests/`, and wraps `insert`, `push` and `string` in helpers
   (`tests/support.cee`'s `put`, `append`, `str`) that turn `AllocError` into `TestFailure`. A three-element array
   in an object is seven lines (`tests/application.cee`, `assertJsonRefuses`).
3. Two facts of the language shape any answer:
   - **A raw literal spans lines.** `"""` must end its line (grammar.md §1.6, N0011), so a one-line JSON text is an
     ordinary literal with every quote escaped: `"{\"message\": \"Not Found\"}"`. Multi-line texts read well as
     raw literals.
   - **A panic names the place it happens, not the caller.** There is no caller-location attribute (Rust's
     `#[track_caller]`). A library that panics on a bad literal reports its own line; `!` on an `Err` reports the
     caller's line but not the reason ("unwrapped an Err value at src/main.cee:5:24", probed).
4. `$"…"` (ADR 0352) cannot carry JSON values: a hole is shown as text through `Display`, so the sink cannot tell
   a hole from the template, and a string hole would be pasted without quotes or escapes.

## 2. Decision

```ceesafe
r.assertJson(Json.literal("{'message': 'Not Found'}")!)?;          // §2.1, §2.2
let body = Json.literal("""
    {"data": [{"name": "Taylor"}, {"name": "Abigail"}], "meta": {"page": 1}}
    """)!;
let refusal = Json.literal("{'ok': false}")!.with("error", error)?;  // §2.3: any ToJson value
let row = Json.value(user)?;                                         // serde_json::to_value
```

1. **`Json.literal(text: StringView) -> Result<JsonValue, AllocError>`** parses the program's own text. The text
   is the program's, so a syntax error is a bug in it, as an index out of range is: it **panics**, with the parser's
   message, the line and column inside the literal, and the literal's first 40 bytes (`Json.literal: trailing
   comma at line 1 column 9 in {"a": 1,}`), since the panic's location is in the json package (§1.3). Running out
   of memory stays a `Result`, as everywhere in the package (README, "Errors"); a package with `out-of-memory =
   "panic"` (ADR 0261) writes no `!`. The limits are `ParseOptions.defaults()`'s.
2. **Single-quoted strings, in literals only.** `Json.literal` also takes `'…'` for a string or a key, with JSON's
   escapes and `\'`, so a one-line literal needs no backslashes. A double-quoted string may hold `'` and the other
   way round. `Json.parse` is unchanged and stays strict (RFC 8259): this is a private parser option, not in
   `ParseOptions`. Everything else is JSON: no comments, no trailing commas, no bare keys.
3. **A duplicate key in a literal panics**, as a syntax error does (`rejectDuplicateKeys`): in a program's own text
   it is a typo. serde's `json!` keeps the last one silently.
4. **Values from the program go in after the literal**, by type, through `ToJson`:
   - `Json.value<T: ToJson>(v: borrow T) -> Result<JsonValue, JsonWriteError>` makes a tree of any `ToJson` value,
     a program's struct included (serde_json's `to_value`). `JsonWriter` gains a private mode that builds the tree
     as it is written, so no text is made and parsed. `NonFiniteNumber` is its error, as when writing.
   - `JsonValue.with<T: ToJson>(this, key: StringView, v: borrow T) -> Result<JsonValue, JsonWriteError>` inserts
     `Json.value(v)` into an object and returns it, so calls chain; `and<T: ToJson>(this, v: borrow T)` pushes onto an
     array. On a value of another kind they panic (a bug, as §2.1). `insert` and `push` stay as they are.
   - A value deep inside a literal is put with `pointerMut` or built in its own chain and given to `with`.
5. **The README's "builders stand in for serde's json! macro" becomes this**, with the table of §3's translations
   for porters.

## 3. Consequences

- The 81% of `json!` calls that hold only constants port to one call each: `json!({ "a": 1 })` is
  `Json.literal("{'a': 1}")!`, a multi-line `json!` a raw literal. A porting tool can do it mechanically: the
  JSON text is the macro's tokens, with Rust's `"…"` kept or turned into `'…'`. The rest are a literal of the
  constant members plus one `with` per value; a value in the middle of an array or a nested object needs its own
  chain, which is more text than `json!`, though far less than `insert`.
- A bad literal is found when its line runs, not when it compiles. Tests run every literal they assert with, and a
  handler's literal is run by the test of its route; a literal on a path no test takes can still fail in
  production. §4 keeps a compile-time check open.
- Each call parses its text at run time (not measured; the parser is linear and short texts are cheap), with an allocation per value, as
  `json!` allocates. A handler that answers the same body many times keeps it in a field and clones it.
- `Json.value` makes the tree form of a typed value available, which `assertDatabaseHas` and friends want anyway.
- The single-quote form is a second JSON dialect in the package. It is never read from outside: only
  `Json.literal` takes it, and only the program writes its argument.

## 4. Options not taken

- **A literal prefix, `j"…"`** (ADR 0087 §2.4 reserves single letters): the compiler would parse JSON and build a
  `JsonValue`, a type of a library it does not know. It ties the language to one package, as `json!` does not tie
  Rust to serde_json.
- **Interpolated holes, `Json.literal($"{"error": {error}}")`**: holes are text (§1.4), so a string would be pasted
  unquoted, a JSON injection. Typed holes would need ADR 0352's closure to hand each value to an interface instead
  of `Display`: a language change for one library.
- **Placeholders in the text** (`Json.template("{'error': ?}", [JsonValue.string(error)?])`): the values are
  matched to `?` by position and checked only at run time; `with` names the key and takes any `ToJson` value.
- **A builder only**, `JsonValue.object().with("message", "Not Found")?`: the 81% that are constants would be as
  long as today's `insert` chains, minus the helpers. It stays, as §2.4, for the values.
- **A compile-time check of the literal**, by a general mechanism (an attribute on a parameter naming a function
  of the library that the checker runs in the interpreter on a constant argument): it would serve `Regex.compile`,
  SQL texts and this, and needs rules for what a check may do (time, allocation, no I/O) and how its errors read.
  Its own ADR, once a second library asks; until then tests find bad literals.
- **A one-line raw literal** (`"""{"a": 1}"""` on one line, today N0011): it would remove the need for §2.2 and
  help SQL and regex texts too, but it is a grammar change with its own questions (a `"""` inside, the formatter).
  Proposed separately if the owner wants it (§6.5).
- **`Result<JsonValue, JsonError>` from `Json.literal`**: callers would write `!`, whose panic names their line but
  not the reason (§1.3), or `?`, which in a test needs a conversion to `TestFailure` that the port writes by hand
  today. A bad literal is not a condition the program handles.

## 5. Tests

- Probe (done, ceesafec 0.95.102, interpreter): stand-ins for `literal`, `value` (through `encode` and `parse`)
  and a chained `with` as free functions check and run: `with(with(literal("""…""")!, "error", error)?, "count",
  n)?` writes `{"ok":false,"tags":["a","b"],"nested":{"y":2},"error":"bad token","count":7}`, and a trailing comma
  panics with `trailing comma at line 1 column 9`, located in the stand-in.
- Every accepted file of `tests/JSONTestSuite` gives the same tree through `Json.literal` as through `Json.parse`;
  every refused one panics (a run-fail example per kind, `// expect-panic`), so the literal is no laxer than §2.2.
- Single quotes: keys, values, escapes, `\'`, mixed quotes, an unclosed `'`; `Json.parse` still refuses them.
- `Json.value` against `Json.encode` then `Json.parse` for every `ToJson` impl of the package and a derived-style
  struct, nested 128 deep, NaN (`NonFiniteNumber`, nothing built); `with` on an object, replacing a key in place,
  `and` on an array, both on a wrong kind (run-fail).
- `--sweep alloc` over the new functions: no panic but the syntax ones, no leak.
- The port's `tests/application.cee` rewritten with them, as the measure of the gap.

## 6. Questions for the owner

1. **Add `Json.literal`, panicking on a syntax error, `Result` only for memory?** Recommended: **yes**, for §2.1's
   and §4's last reasons.
2. **Take `'…'` strings in literals?** Recommended: **yes**, in `Json.literal` only: most `json!` calls are one
   line, and `\"` in every one of them is the noise this ADR removes.
3. **Duplicate keys in a literal panic?** Recommended: **yes**.
4. **`Json.value`, `with` and `and` through a tree-building `JsonWriter`?** Recommended: **yes**: any `ToJson`
   value goes in, the program's own types included, with no new interface.
5. **A one-line raw literal in the language, or a compile-time literal check (§4)?** Recommended: **not now**; each
   its own ADR, when a second library needs it.
6. **A caller-location attribute, so a library's panic names the caller's line (§1.3)?** Recommended: **not in
   this ADR**: the message carries the literal's start instead; worth an ADR of its own if other libraries panic on
   their callers' mistakes.

### 6.1 Answers (2026-12-17)

The owner took every recommended answer: (1) yes, `Json.literal` panics on a syntax error and returns a `Result`
only for memory; (2) yes, `'…'` strings in `Json.literal` only; (3) yes, a duplicate key in a literal panics; (4)
yes, `Json.value`, `with` and `and` through a tree-building `JsonWriter`; (5) not now, a one-line raw literal and a
compile-time literal check are each their own ADR; (6) not in this ADR, a caller-location attribute.

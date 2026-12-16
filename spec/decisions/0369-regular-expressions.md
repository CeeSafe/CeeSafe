# ADR 0369 — Regular expressions in linear time: CeeSafeLibs' `regex`

- Status: **Accepted** by the owner 2026-12-16 ("Accept and release", with the answers §6 proposes), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md). Implemented on CeeSafeLibs' branch `regex`, merged into
  its `main` with CeeSafe 0.95.102.
- Scope: CeeSafeLibs' `regex` (new): `src/` (syntax, character sets, compiler, Pike VM, the API), `tests/`,
  `tools/gen_cases.py`, `tools/rust-oracle`, `tools/fuzz`. No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md lists "Regex" as missing, needed by Laravel's `regex` and `not_regex` validation rules, its routing
   constraints (`where('id', '[0-9]+')`) and CORS's `allowed_origins_patterns`. CeeSafe and CeeSafeLibs have no
   regular expressions; a port writes each pattern out by hand as code.
2. The patterns in those places come from configuration and, for validation, may come from anyone who writes a
   rule. A backtracking engine (PCRE, Python's `re`) can take exponential time on `(a*)*b` against a line of `a`s,
   which a server must not allow. Rust's `regex` crate, which the port follows, guarantees time linear in the text.
3. Writing it in CeeSafe, with no C, keeps it memory safe and lets it run in the interpreter and on every target.
4. A method of CeeSafe cannot say that its scoped result borrows from both the receiver and another parameter: ADR
   0160 §2 leaves `borrow(r) this` out until a case is met. `re.find(text)` is such a case: its `Match` holds a view
   of `text`, and an iterator of matches needs the compiled program as well.

## 2. Decision

```ceesafe
let route = Regex.compile("^/users/(?P<id>[0-9]+)$")?;      // Result<Regex, RegexError>
match (route.captures(path)?) {                             // Captures<r>?, r being the path's region
    Some(c) => { let id = c.name("id"); }                   // Match<r>?: start, end, text
    null => {}
}
let shown = date.replaceAll(text, "$month/${year}")?;
```

1. **A Pike VM.** The pattern is parsed to a tree, compiled to a program of `Char`, `Class`, `Split`, `Jump`,
   `Save`, `Look` and `Match` instructions, and run as a set of threads that all step over one character at a time,
   each thread with its own row of group positions. A state is entered at most once a position, so a search is
   O(text × states), whatever the pattern. The ε-closure uses a stack on the heap, not recursion. The working memory
   is allocated once a search (two sets of states with their rows), so `isMatch`, `find`, `captures` and the rest
   return `Result<…, AllocError>`, as lib/std's allocating calls do; the iterators allocate nothing a match.
2. **Rust's syntax and meaning, a common subset.** Literals, `.`, classes with ranges and negation, POSIX classes,
   `\d \w \s` and their negations, `^ $ \A \z \b \B`, alternation, groups (capturing, `(?: )`, `(?P<n> )`,
   `(?<n> )`), `* + ? {n} {n,} {n,m}` and their lazy forms, the flags `i m s U` (scoped and turned off with `-`), and
   the escapes `\n \t \x.. \x{..} \u.. \U..`. Leftmost-first matching; successive matches as Rust's (an empty match
   where the last one ended is skipped); `$` the end of the text only; `$1`, `$name`, `${name}` and `$$` in
   replacements, a missing group being empty. Offsets are bytes; `.` takes one UTF-8 character.
3. **`\d \w \s \b` are ASCII.** Rust makes them Unicode by default, PHP's PCRE (what Laravel's patterns are written
   for, without `/u`) and Python's `re.ASCII` make them ASCII. Unicode tables for them would be most of the library.
   `(?i)` folds case in ASCII, Latin-1, Latin Extended-A and Additional, Greek and Cyrillic with simple folding (as
   Rust's), `ſ`, the Kelvin and Angstrom signs and `µ` included; `\d \w \s` inside a class are not folded.
4. **Refused, each with its own error kind and the offset in the pattern:** look-around and backreferences (they
   cannot be matched in linear time; Rust refuses them too), `\p{..}`, nested classes and set operations, the flags
   `x`, `u` and `R`, a repetition of a repetition (`a**`, which Rust takes), and patterns past the limits: 128 nested
   groups, a count over 100000, a program over 100000 instructions once counts are written out. The limits keep the
   parser's and compiler's recursion and a program's size bounded.
5. **`Regex` holds its program in an `Arc`** (lib/std). `Match<r>`, `Captures<r>`, `Matches<r>` and `Split<r>`
   borrow only the text, with a clone of the `Arc` where they need the program. So they need no region of the
   `Regex` (§1.4), a `Regex` can be kept in a struct and searched while its matches live, `clone` is cheap, and a
   `Regex` may go to another thread (`Program` is `Share`).
6. **API**: `compile`, `isMatch`, `find`, `findAt`, `findAll`, `captures`, `capturesAt`, `capturesAll` (a `Vector`
   of `Captures`), `replace`, `replaceAll`, `split`, `escape`, `captureCount`, `groupIndex`, `groupName`, `pattern`;
   `Captures.get`, `name`, `length`, `expand`. `RegexError` has a `kind` with a `message()` and an `offset`;
   `describe` writes `unclosed group at offset 1`.

## 3. Consequences

- Laravel's port can check `regex` rules, route constraints and origin patterns at run time, without a search that
  a pattern can make slow. A PHP pattern's delimiters and trailing flags (`/^[a-z]+$/i`) are the port's to take off;
  `i`, `m` and `s` become `(?i)`, `(?m)`, `(?s)` in front. A rule that uses look-around or `\1` is refused when it
  is compiled, with the reason, and stays the port's to write as code.
- Every search runs the VM: a literal over 1 MB takes about 25 ms and `\b\w+\b` about 60 ms in a native build on
  Linux. Requests' fields and paths are short; log scanning would want a DFA or a literal prefilter (§4).
- `regex` is a library with `Result` for every allocation, like `json`, so callers decide what an allocation
  failure does (ADR 0261).

## 4. Options not taken

- **Backtracking**, as PCRE: look-around and backreferences would come for free, and so would exponential time.
- **PCRE2 or Rust's crate through C**: fast and complete, but C with `unsafe` bindings where a safe design exists,
  and neither runs in the interpreter.
- **A lazy DFA or a one-pass engine besides the VM**, as Rust's crate has: several times faster on long texts, and
  as much code again. It can be added behind the same API when a program needs it.
- **Unicode `\d \w \s \b`** with Rust's tables: larger, and not what PHP's patterns mean.
- **Results that borrow the `Regex`** (`Match<r>` with `r` both the text's and the receiver's region): needs the
  language feature ADR 0160 §2 left out (§6.3). Plain functions `Regex.find(re, text)` with two named regions would
  work today but read worse than methods and would still need the `Arc` for iterators kept in a struct.
- **An iterator for `capturesAll`**: each `Captures` owns its row of positions, so `next` would allocate and return
  a `Result`, which `for` cannot take. A `Vector`, as `Directory.list` returns, is the plain form.

## 5. Tests

- `tests/cases.txt`: 300 cases (matches with groups, replacements, splits, refusals) written by
  `tools/gen_cases.py` with Python's `re` as the oracle where it agrees with Rust, and by hand where it does not;
  `tools/rust-oracle` checks the same file against Rust's `regex` 1.x: none differ.
- `tools/fuzz/run.sh`: random patterns and texts against Rust's crate; about 200000 cases, no difference beyond the
  refusals of §2.4.
- Linear time: the VM's visits are counted and must stay within (length + 1) × states for `(a*)*b`, `(a|aa)*b`,
  `(a?){50}a{50}b`, `(.*)*b` and others on 10000 to 20000 characters.
- The API by hand, every error kind with its offset, folding, 128 nested groups, a `Regex` in another thread.
- `ceesafec test` natively and with `--interp`; `--sweep alloc` finds no panic, crash or leak at a failed
  allocation.

## 6. Questions for the owner

1. **Add `regex` to CeeSafeLibs?** Recommended: **yes**.
2. **`\d \w \s \b` ASCII?** Recommended: **yes**, for §2.3's reasons; Unicode forms can come later behind a flag
   (`(?u)`, refused now).
3. **ADR 0160's case is met: name the receiver's region (`borrow(r) this`)?** Recommended: **later**. The `Arc`
   costs one atomic count a search and makes `Regex` shareable, which a server wants anyway; the language change
   is worth its own ADR when a second library meets it.
4. **Refuse `a**` and `a{2}{3}`, which Rust takes?** Recommended: **yes**: they are almost always a typo, and the
   error points at the second quantifier.
5. **Limits of 128 nested groups, counts up to 100000 and 100000 instructions?** Recommended: **yes**: Rust's are
   larger in instructions (by memory size), ours are the same order as `json`'s 128 levels.

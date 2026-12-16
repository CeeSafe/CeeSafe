# ADR 0368 — Unicode's character classes and simple case mappings

- Status: **Proposed — implemented** 2026-12-16 on the branch `gap/envtext`, asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md; the owner: "Assign sub agents to work on CEESAFE_GAPS.md"). Its questions for the
  owner are §6.
- Scope: lib/core/unicode.cee (`Unicode`), lib/core/unicode_tables.cee (generated), tools/gen_unicode.py,
  type-system.md §22.7, spec/api/core.md, guide/builtins.md and the corpus. No change to the language or the compiler.

## 1. Context

1. The port's CEESAFE_GAPS.md: "No Unicode character classes (letters, digits, is_alphanumeric)". dotenvy, which the
   port follows for `.env` files, ends a `$NAME` reference at the first character that is not alphanumeric in
   Unicode's sense (`char::is_alphanumeric`): `$ИМЯ` and `$Größe` are names. The port could only test ASCII.
2. lib/core had nothing of the kind: `TextChar` (a code point and its position, from `t.chars()`) has no predicates,
   and the only character test is the private `ByteScan.isAsciiSpace`. A program that needs a class today copies
   ranges by hand.
3. The data is the Unicode Character Database. Tables must be small (lib/core goes into every program's sources, and
   into a program's C when used), and the version must be stated and reproducible.

## 2. Decision

```ceesafe
for (ch in "Grüße_2½ x".chars()) {
    if (!Unicode.isAlphanumeric(ch.value) && ch.value != '_') { break; }
}
let upper = Unicode.toUppercase('ü');   // 'Ü'
```

### 2.1 The functions

`Unicode`, a struct of static functions in lib/core, of a code point as a `u32` (a character literal's type and
`TextChar.value`'s):

| Function | Unicode's definition | Rust's |
|---|---|---|
| `isAlphabetic(c)` | Alphabetic (DerivedCoreProperties.txt) | `char::is_alphabetic` |
| `isNumeric(c)` | general category Nd, Nl or No | `char::is_numeric` |
| `isAlphanumeric(c)` | either | `char::is_alphanumeric` |
| `isWhitespace(c)` | White_Space (PropList.txt) | `char::is_whitespace` |
| `isLowercase(c)`, `isUppercase(c)` | Lowercase, Uppercase (DerivedCoreProperties.txt) | `char::is_lowercase`, `is_uppercase` |
| `toUppercase(c)`, `toLowercase(c)` | the simple case mapping (UnicodeData.txt fields 12, 13) | one code point of `to_uppercase` |
| `version()` | `"17.0.0"` | `char::UNICODE_VERSION` |

A value that is no scalar value (a surrogate, past U+10FFFF) is in no class and maps to itself: nothing panics, and no
type `Char` is needed for the functions to be total.

### 2.2 The data: Unicode 17.0.0

- `tools/gen_unicode.py --ucd DIR` reads DerivedCoreProperties.txt, PropList.txt and UnicodeData.txt of 17.0.0 (it
  checks the first two's version lines and UnicodeData.txt's SHA-256) and writes lib/core/unicode_tables.cee. Before
  writing, it reads all 1,114,112 code points back through the tables as unicode.cee does and stops on a difference.
- A set is a sorted run of `u32`s, one per range of consecutive code points (first in the high 21 bits, length less
  one in the low 11), searched by halves: Alphabetic 816 ranges, numeric 146, Lowercase 677, Uppercase 660,
  White_Space 10. A mapping is a run of `[first, last, delta, stride]` entries, stride 1 or 2 (the alternating
  upper/lower pairs of Latin Extended, Greek, Cyrillic): to upper 204 runs, to lower 186. About 3,900 `u32`s, 15.6 KB
  of data in all; a program's C has only the tables its calls reach (ADR 0360).
- ASCII is answered without a table.
- The files were taken from unicode-org's own repositories (unicodetools' data/ucd/17.0.0 and ICU 78.1's unidata,
  whose parsed data are the same); the generator's header names where to get them.

## 3. Consequences

- The port's `.env` reader ends `$NAME` where dotenvy does; any program can classify and case-map a code point.
- lib/core is about 50 KB of source larger (the tables file); no program's C changes unless it calls `Unicode`.
- A new Unicode version is a run of the generator, a changed `version()`, and an ADR, since the answers change.

## 4. Options not taken

- **Methods on `TextChar` (`ch.isAlphabetic()`).** `TextChar` carries a position; the functions are of the code point,
  which also comes from a literal or a decoder. Methods can be added on top (question 1).
- **A `Char` type.** A new built-in type is a language change; a `u32` with total functions does the work.
- **Full case mapping (SpecialCasing.txt), titlecase and string-level `toUppercase`.** One code point to several
  (`ß` to `SS`), context (Greek final sigma) and locale (Turkish `i`) are a text API, not a code-point one (question 2).
- **General categories as an enum, scripts, normalization, grapheme clusters.** Larger tables for needs nobody has
  asked for; each can follow with its own ADR from the same generator.
- **Two-level (trie) tables.** Faster for dense lookups, but two to four times larger here; a binary search over at
  most 816 ranges is ten steps.
- **Only ASCII plus Latin-1.** dotenvy's names are Unicode's, and so is every port that follows Rust's `char`.

## 5. Tests

- Corpus `run-pass/adr0368-unicode.cee`: the classes and both mappings of 41 code points (ASCII, Latin-1, the titlecase
  `ǅ` and its pair, Greek sigma and final sigma, Deseret, fullwidth Latin, CJK, Hangul, an emoji, Arabic-Indic and
  Devanagari digits, Roman numerals, `²`, `½`, the Unicode spaces, recently added code points, a surrogate,
  U+110000), whose expected lines were computed from the UCD by a separate script, not by CeeSafe; a dotenvy-style
  name scan; natively and in the interpreter.
- Outside the corpus, once: a native program printed every code point's classes and mappings, and they equalled an
  independent parse of the UCD for all 1,114,112 (149,131 not trivially false or identity).

## 6. Questions for the owner

1. Add methods on `TextChar` that call these (`ch.isAlphanumeric()`)? (Yes / no)
2. Add full case mapping of text (`StringView.toUppercase()` into a `String`, with SpecialCasing.txt)? (Yes / no)
3. Keep Rust's definition of numeric (Nd, Nl and No) rather than decimal digits (Nd) only? (Yes / no)

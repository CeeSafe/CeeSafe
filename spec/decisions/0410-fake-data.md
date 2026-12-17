# ADR 0410 — Fake data for factories and seeders: CeeSafeLibs' `fake`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `fake` (new): a seeded generator, English data lists, `tests/`, `tools/oracle`. Depends on
  lib/std only (and ADR 0407's `time` for dates, ADR 0409's `validate` for UUIDs and ULIDs, both optional through
  plain `UnixTime` and bytes if those are not accepted). No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md: "Fake data — model factories. `src/faker.cee` has its own generator and short lists of names,
   words and places, where Laravel for Rust uses the crate `fake`; a CeeSafeLibs package could hold them."
2. Laravel for Rust's `Faker` (`factories.md`, "Fake data"; `laravel-rust-database`'s `model/faker.rs`) wraps
   `fake` 5.1 with the `en` locale over rand's `StdRng`: `name`, `first_name`, `last_name`, `user_name`, `email`,
   `word`, `words`, `slug`, `sentence`, `paragraph`, `paragraphs`, `number` over a range, `decimal`, `float`,
   `boolean(percent)`, `pick`, `past`, `future`, `between`, `past_date`, `future_date`, `date_between`, `company`,
   `city`, `state`, `postal_code`, `country`, `country_code`, `street_address`, `phone_number`, `url`, `ipv4`,
   `ipv6`, `uuid`, `ulid`, `alphanumeric`, and `unique()` that never repeats a value in the running application.
   `#[laravel::test]` seeds the faker from the test's name; `Faker::seed(42)` makes a seeder repeatable.
3. The port's stopgap (`src/faker.cee`, 531 lines) has the same methods over lists of about 100 entries each and a
   generator of its own, "so the same seed gives other values than there". The porting plan's Phase 3 is done "when
   `laravel migrate` and `laravel db:seed` produce the same tables and rows as the Rust skeleton", which, for a
   seeded factory, means the same values.

## 2. Decision

```ceesafe
var fake = Faker.seeded(42);                         // or Faker.fromEntropy()
let name = fake.name()?;                             // Result<String, AllocError>
let email = fake.unique().email()?;                  // a value not given before by this Faker
let n = fake.integer(1, 100);                        // inclusive, i64
let when = fake.future(86400 * 7);                   // UnixTime within a week
let words = fake.words(3)?;  let text = fake.paragraph()?;
let pick = fake.pick(["draft", "published"]);
```

1. **The data is `fake` 5.1's `en` locale**: first and last names, name formats, lorem words, company names and
   suffixes, city, street and state names, postcodes and building number patterns, country names and codes, phone
   formats, free e-mail domains, URL patterns. Lists are generated into `src/data_en.cee` by `tools/gen_data.py`
   from the crate's sources at a pinned version.
2. **The same values for the same seed, for the methods of §1.2.** A `Compat` generator reproduces rand's `StdRng`
   (ChaCha12, seeded by `seed_from_u64` as rand does) and the sampling rand and `fake` use for them (uniform integer
   and float ranges, `choose`, booleans), at the versions in Laravel for Rust 0.3.0's lock (`fake` 5.1.0 and its
   `rand`). Methods `fake` has that Laravel does not use are not promised to match.
3. **`unique()`** keeps a `HashMap` of given values per method, redraws up to 10 times, then, as Laravel for Rust,
   adds a number; for `alphanumeric` it gives up with an error after 1,000 draws (the stopgap stops the program).
4. **API shape**: methods return `Result<String, AllocError>` where they build text; ranges are two inclusive bounds
   (no `RangeBounds` in CeeSafe); times are `UnixTime` (or ADR 0407's `Timestamp` and `Date` when that exists).
5. **Out of the first version**: other locales, images, credit cards, bank numbers, file paths, Markdown and HTML
   generators, `fake`'s `Dummy` derive (the port's generator does what it did).

## 3. Alternatives

- **Keep the port's own lists and generator**: smaller and done, but seeded rows differ from Laravel for Rust's, and
  every other CeeSafe program that wants test data writes its own again.
- **Same lists, own generator**: no need to follow rand's algorithms, but no row-for-row comparison with the Rust
  skeleton; the comparison is the port's cheapest proof that factories and seeders behave the same.
- **Generate data from PHP Faker's lists** (Laravel PHP's): MIT too, but Laravel for Rust uses `fake`, and the port
  follows Laravel for Rust.

## 4. Consequences

- The port deletes `src/faker.cee` and its factories and seeders produce Laravel for Rust's rows for the same seed.
- Following rand's algorithms ties `fake` to the versions pinned in Laravel for Rust 0.3.0: a later Laravel for Rust
  that updates `fake` or `rand` needs this package's compatibility updated, which the oracle (§5) shows at once.
- Safety: no `unsafe`; `Compat` is not a cryptographic generator and says so; `Faker.fromEntropy` seeds from
  lib/std's `Random`.
- Licence: `fake` and `rand` are MIT or Apache-2.0; their data and algorithms are taken under MIT, with their notices
  in the package's README and in the generated data file. `fake`'s English data comes from Faker (Ruby), also MIT.

## 5. Testing

- `tools/oracle`: a Rust program on `fake` 5.1.0 and rand at Laravel for Rust 0.3.0's versions prints, for seeds 0 to
  999, the first 50 values of every method of §1.2; the package's tests compare them, value for value.
- `unique()` exhausting a small list; `integer` and `float` at their bounds; ChaCha12 against its published vectors.
- The port's factory and seeder tests and the differential `db:seed` comparison with the Rust skeleton.
- `--sweep alloc`.

## 6. Size estimate

About 1,200 to 1,600 lines of code and 3,000 lines of generated data, with 800 of tests. Two person-weeks, most of
it matching rand's sampling.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **A `fake` package in CeeSafeLibs, with `fake`'s English data**? Recommended: **yes**.
2. **Bit-for-bit the same values as Laravel for Rust for the same seed**, at its pinned versions? Recommended:
   **yes**, for the methods Laravel uses: it makes `db:seed` comparable row for row.
3. **Other locales later**? Recommended: **yes, later**.

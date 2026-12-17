# ADR 0407 — Civil dates, times and the IANA time zones: CeeSafeLibs' `time` and `tzdata`

- Status: **Proposed**, asked for by the Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `time` (new: civil types, instants, spans, zones, formatting and parsing; reads the system's
  zone files) and `tzdata` (new: the IANA database built into the program with `embed`). Depend on lib/std only.
  No change to the language, lib/core or lib/std (`UnixTime`, `Clock.localOffset` and `ZoneName` stay as they are).

## 1. Context

1. CEESAFE_GAPS.md has two rows: "Time zone database — Carbon-style dates in a zone, the scheduler's zones", and,
   under the language, "No standard date or time-of-day type: `UnixTime` and `Clock.localOffset` only, with no civil
   date, no RFC 3339 reading or writing, and no formatting". The port's stopgap is in `src/schedule.cee` (Hinnant's
   days-to-civil and civil-to-days, RFC 3339 `timestamp(text)`, its own formatting), and httpserver's `Cron` has its
   own private civil helpers and a `Zone` of UTC, the system's zone or a fixed offset only. A task in
   `America/New_York` is `Zone.Fixed(…)`, wrong half the year.
2. Laravel for Rust re-exports Jiff as `laravel::time` (`time.md`): `Timestamp`, `Zoned` (`ZonedDateTime`),
   `civil::Date`, `DateTime` and `Time`, spans (`1.week()`, `2.hours().minutes(30)`) with calendar arithmetic (a
   month after January 31 is February 28; days across DST keep the time of day), `in_tz("America/Chicago")`,
   `start_of_day`, `first_of_month`, `round`, `until`/`since` with a largest unit, strftime `format` and `strptime`,
   RFC 3339 and RFC 9557 parsing (`2026-10-05T14:30:00-05:00[America/Chicago]`). It uses them for models'
   timestamps, the `date` filter (0405), date validation (`date`, `datetime`, `date_format`, `timezone`, `after`, …),
   the scheduler's `timezone(...)`, and queue delays. "Jiff includes the IANA time zone database, so names like
   `America/Chicago` work even on a server that doesn't have one installed."
3. The IANA tz database changes several times a year. A program built today must see a later change, which is why
   systems ship it as files (`/usr/share/zoneinfo`) apart from programs; a container `FROM scratch` has none.

## 2. Decision

```ceesafe
let zone = TimeZone.named("America/Chicago")?;                     // Result<TimeZone, TimeError>
let now = Zoned.now(borrow zone);                                  // from Clock.now()
let meeting = Date.create(2026, 10, 5)?.at(14, 30, 0, 0)?.inZone(borrow zone)?;
let later = now.plus(Span.months(1).days(2))?;                     // calendar-aware; Result, never a panic
let start = now.startOfDay()?;
let days = Timestamp.now().until(deadline, Unit.Day)?.days();
let text = now.format("%B %-d, %Y")?;                              // "October 5, 2026"
let at = Timestamp.parse("2026-10-05T19:30:00Z")?;
let z = Zoned.parse("2026-10-05T14:30:00-05:00[America/Chicago]")?;
let d = Date.strptime("%d/%m/%Y", "29/02/2024")?;
```

1. **Types, as Jiff's**: `Date`, `Time` and `DateTime` (civil, proleptic Gregorian, years -9999 to 9999), `Timestamp`
   (an instant, seconds and nanoseconds, convertible to and from lib/std's `UnixTime`), `Offset`, `TimeZone`
   (`Utc`, a fixed `Offset`, or rules read from a TZif file, shared in an `Arc`), `Zoned` (a `Timestamp` with a
   `TimeZone`), `Span` (years to nanoseconds, each signed) and `SignedDuration`. All `Copy` except `TimeZone` and
   `Zoned`. `OrderKey` and `Equal` where comparison makes sense; a `Span` compares only through `toDuration`.
2. **Arithmetic and meaning are Jiff's**: months clamp to the month's last day, days and larger units follow the
   zone's civil clock, hours and smaller follow the instant; a civil time in a gap or fold is resolved `compatible`
   (later for a gap, earlier for a fold) unless `Disambiguation` says otherwise; overflow is an error, never a wrap.
3. **Zones**: `TimeZone.named` looks for a TZif file (versions 1 to 4, with the POSIX `TZ` footer for times past its
   last transition) under `TZDIR`, then `/usr/share/zoneinfo`, `/usr/lib/zoneinfo`, `/usr/share/lib/zoneinfo`, then in
   the bundled database if the program depends on `tzdata`; `TimeZone.system()` is `TZ`, `/etc/localtime`'s target or
   its contents, else UTC. Zones read are cached by name for the process (`TimeZones.cache`), and
   `TimeZones.names()` lists them (for Laravel's `timezone` rule). Windows names zones otherwise; there, only the
   bundled database is used.
4. **`tzdata`**: the database compiled with `zic -b slim` into one file of about 400 KB, `embed`ded, with its
   version (`2026x`) and a generator `tools/gen_tzdata.py` that fetches a release, checks its signature, compiles
   and writes it. Updated with each tz release; a program that wants the newest without rebuilding uses the system's.
5. **Formatting and parsing**: strftime and strptime with Jiff's directives (`%Y %m %d %e %H %I %M %S %f %.f %p %Z
   %z %:z %A %a %B %b %j %U %W %V %G %s %Q %%` and the `-`, `_`, `0`, `^`, `#` flags), English names only;
   RFC 3339 and RFC 9557 (zone annotation in brackets) both ways; ISO 8601 dates, weeks and durations (`P1Y2M`).
   A bad format string is an error at the call, not a panic.
6. **Out of the first version**: calendars other than Gregorian, leap seconds, localized names, Windows zone names,
   `for_humans` (Laravel's wording; the port's, on `until`).

## 3. Alternatives

- **Civil dates in lib/std**: many languages put them in the standard library, and httpserver's `Cron` could use them
  without a dependency; but the zone database must be updatable without a compiler release, and the formatting and
  parsing surface is large. lib/std can take `Date` and `Timestamp` later if a third user asks; this ADR keeps them
  together.
- **The system's database only**: no 400 KB in a binary, but a `FROM scratch` container or a minimal image fails at
  `TimeZone.named`, which Laravel promises works.
- **The bundled database only**: reproducible, but stale between rebuilds; Jiff prefers the system's on Unix too.
- **libc's `localtime_r` with `TZ` set per call**: no parser, but process-global, not thread-safe, and only one zone
  at a time.

## 4. Consequences

- The port replaces `schedule.cee`'s civil code and fixed-offset zones; the scheduler's `timezone("America/New_York")`
  becomes right across DST; validation gets `date`, `datetime`, `date_format`, `timezone` and the comparisons; the
  template engine gets `date`. httpserver's `Cron` could take a `time.TimeZone` later (its owners' choice).
- Safety: no `unsafe`; TZif files are untrusted input, read with every count and offset checked (a fuzzer test).
- Licence: the tz database is in the public domain. Jiff is MIT or Unlicense, so its algorithms may be followed, and
  its tests used, with attribution in the package's README.

## 5. Testing

- The oracle is Jiff, from `tools/oracle` (a Rust program): for every zone in the database, every transition from
  1900 to 2100 and a sample of instants, the offset, abbreviation and civil time compared; arithmetic of random spans
  on random zoned times, compared; formatting and parsing of every directive. Python's `zoneinfo` as a second oracle
  for transitions.
- System files and the bundled database give the same answers for the same tz version.
- The port's scheduler tests in zones, its date validation tests, and `schedule:list` output against Laravel for Rust.
- TZif reader under a fuzzer; `--sweep alloc`; the interpreter with the bundled database (no file access needed).

## 6. Size estimate

`time` about 4,500 to 6,000 lines (types and arithmetic 2,500, TZif and POSIX rules 800, strftime and strptime 1,200,
RFC and ISO parsing 600), with 3,000 of tests; `tzdata` a generator and the data. Four person-weeks.

## 7. Questions for the owner

1. **CeeSafeLibs, not lib/std**? Recommended: **yes**, for §3's reason (tz updates without a compiler release).
2. **The system's database first, the bundled one as a fallback a program opts into by depending on `tzdata`**?
   Recommended: **yes**, as Jiff on Unix.
3. **Jiff's types and semantics as the model**, `Span` included? Recommended: **yes**: Laravel for Rust's API is
   Jiff's, so the port maps one to one.
4. **English names only in `%A` and `%B`**? Recommended: **yes**; i18n's catalogs can supply others later.

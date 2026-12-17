# ADR 0407 — The IANA time zones, spans and zoned arithmetic: CeeSafeLibs' `time` and `tzdata`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), narrowed to build on
  ADR 0390, asked for by the Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `time` (new: named zones implementing ADR 0390's `TimeZone`, the TZif and POSIX `TZ` reader,
  `Zoned`, Jiff-style spans and arithmetic, `strptime`-style parsing, RFC 9557) and `tzdata` (new: the IANA database
  built into the program with `embed`). They depend on lib/core's and lib/std's civil types and `TimeZone` (ADR 0390)
  and on nothing else. No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md: "Time zone database — Carbon-style dates in a zone, the scheduler's zones". httpserver's `Zone`
   is UTC, the system's zone or a fixed offset, so a task in `America/New_York` is `Zone.Fixed(…)`, wrong half the
   year.
2. ADR 0390 (accepted 2026-12-17) gives the civil types and their arithmetic in lib/core (`Weekday`, `Date`,
   `TimeOfDay`, `DateTime`, `OffsetDateTime`), and in lib/std `UnixTime`'s conversions, RFC 3339, `strftime`
   formatting, and the `TimeZone` interface (`offsetAt`, and `resolve` with the `compatible` default) with
   `FixedZone` and `SystemZone`. It leaves out named zones and the tz database ("which another ADR proposes", its
   §2.6 says how they plug in), reading by pattern (its question 5), and a duration or span type.
3. What Laravel for Rust (`time.md`, Jiff) still needs beyond that: `in_tz("America/Chicago")`; a zoned time that keeps
   its zone through arithmetic (`ZonedDateTime`); spans of several units (`2.hours().minutes(30)`, `1.month()`) with
   days following the zone's clock across DST and hours following the instant; `until`/`since` with a largest unit;
   `start_of_day`, `round`; `strptime` (`civil::Date::strptime("%d/%m/%Y", …)`, the `date_format` validation rule);
   RFC 9557 text (`2026-10-05T14:30:00-05:00[America/Chicago]`); and "Jiff includes the IANA time zone database, so
   names like `America/Chicago` work even on a server that doesn't have one installed."
4. The tz database changes several times a year, which is why systems ship it as files (`/usr/share/zoneinfo`) apart
   from programs; a container `FROM scratch` has none.

## 2. Decision

```ceesafe
let chicago = TzZone.named("America/Chicago")?;                    // Result<TzZone, TimeError>; implements TimeZone
let at = Clock.now().inZone(borrow chicago)!;                       // ADR 0390: an OffsetDateTime
let now = Zoned.now(chicago.clone());                               // the instant and its zone, kept together
let later = now.plus(Span.months(1).days(2))?;                      // calendar-aware, in the zone
let start = now.startOfDay()?;
let left = Zoned.now(chicago.clone()).until(borrow deadline, Unit.Day)?.days();
let z = Zoned.parse("2026-10-05T14:30:00-05:00[America/Chicago]")?;   // RFC 9557
let d = Parse.date("%d/%m/%Y", "29/02/2024")?;                      // a lib/core Date
let text = now.format("%B %-d, %Y %Z")?;                            // ADR 0390's directives, plus %Z and %Q
```

1. **No civil type of its own.** Dates, times of day, civil date-times, offset date-times and weekdays are ADR 0390's;
   instants are `UnixTime`. `time` adds only what 0390 left out.
2. **`TzZone`** implements 0390's `TimeZone`: `offsetAt` from its transitions, and `resolve` overridden with a binary
   search of them (same `compatible` answers as the default, faster). It also gives `name()`, `abbreviationAt(at)`
   (`CDT`), `isDst(at)`, `transitions(from, to)`. Its rules are shared in an `Arc`, so `clone` is cheap and a zone goes
   to other threads.
3. **Where zones come from**: `TzZone.named` reads a TZif file (versions 1 to 4, with the POSIX `TZ` footer for times
   past the last transition) under `TZDIR`, then `/usr/share/zoneinfo`, `/usr/lib/zoneinfo`,
   `/usr/share/lib/zoneinfo`, then the bundled database if the program depends on `tzdata`. `TzZone.system()` is `TZ`,
   `/etc/localtime`'s target or contents, else UTC. Zones read are cached by name for the process;
   `TzZones.names()` lists them (Laravel's `timezone` rule). Windows names zones otherwise: there, only the bundled
   database. Names are checked (no `..`, no absolute paths) before a file is opened.
4. **`tzdata`**: the database compiled with `zic -b slim` into one file of about 400 KB, `embed`ded, with its version
   (`2026x`), written by `tools/gen_tzdata.py` from a signed release. A program opts in by depending on it and calling
   `TzData.install()` once; one that wants the newest data without rebuilding uses the system's.
5. **`Zoned`**: a `UnixTime` and a `TzZone` (or any 0390 `TimeZone` through `Zoned.withZone`), with `dateTime()`,
   `offsetDateTime()`, `inZone(other)`, `compare` by instant, `Display` as RFC 9557 (`…-05:00[America/Chicago]`).
6. **Spans and arithmetic, as Jiff's**: `Span` holds signed years, months, weeks, days, hours, minutes, seconds and
   nanoseconds (`Span.hours(2).minutes(30)`); `Zoned.plus` adds years, months, weeks and days on the civil date in the
   zone (months clamping as 0390's `plusMonths`) and resolves the result with the zone's `resolve` (`compatible`),
   then adds the smaller units to the instant. `until`/`since` with a largest `Unit` give a `Span`; `round(Unit,
   Rounding)`, `startOfDay`, `endOfDay`, `firstOfMonth`, `lastOfMonth`. Every operation that can leave 0390's range of
   years returns a `Result`. `Span.parse`/`Display` use ISO 8601 durations (`P1Y2M3DT4H`).
7. **Parsing by pattern** (0390's question 5): `Parse.date`, `Parse.time`, `Parse.dateTime`, `Parse.offsetDateTime`
   and `Parse.zoned` take 0390's directives plus `%Z` and `%Q` (an IANA name), with Jiff's `strptime` rules: the
   whole text must match, numbers are exact width unless the `-` flag is given, a date must exist.
8. **Out of the first version**: calendars other than Gregorian, leap seconds, localized names, Windows zone names,
   `for_humans` (Laravel's wording, the port's, on `until`).

## 3. Alternatives

- **The first draft of this ADR**: `time` with civil types of its own, as Jiff. Rejected by the owner in favour of
  ADR 0390's types in lib/core, so a date in httpserver, the port and this package is one type.
- **Named zones in lib/std**: one dependency less, but the tz database must be updatable without a compiler release.
- **The system's database only**: no 400 KB in a binary, but a minimal container fails at `TzZone.named`, which
  Laravel promises works. **The bundled database only**: stale between rebuilds; Jiff prefers the system's on Unix.
- **libc's `localtime_r` with `TZ` set per call**: process-global, not thread-safe, one zone at a time.

## 4. Consequences

- The port's scheduler takes a `TzZone` (httpserver's `Cron` taking 0390's `TimeZone`, its own decision 0003), so
  `timezone("America/New_York")` is right across DST; validation gets `date_format` and `timezone`; the template
  engine's `date(tz=…)` filter works.
- Safety: no `unsafe`; TZif files are untrusted input, read with every count and offset checked, under a fuzzer.
- Licence: the tz database is in the public domain. Jiff is MIT or Unlicense; its algorithms may be followed and its
  tests used, with attribution in the package's README.

## 5. Testing

- The oracle is Jiff, from `tools/oracle` (a Rust program): for every zone, every transition from 1900 to 2100 and a
  sample of instants, the offset, abbreviation and civil time compared; random spans added to random zoned times;
  `strptime` of every directive. Python's `zoneinfo` as a second oracle for transitions.
- System files and the bundled database give the same answers for the same tz version.
- The port's scheduler tests in zones and its date validation tests.
- The TZif reader under a fuzzer; `--sweep alloc`; the interpreter with the bundled database.

## 6. Size estimate

`time` about 3,000 to 4,000 lines (TZif and POSIX rules 800, `Zoned` and spans 1,500, parsing 800, RFC 9557 300), with
2,000 of tests; `tzdata` a generator and the data. Three person-weeks, after ADR 0390 is implemented.

## 7. Questions for the owner (answered 2026-12-17, as recommended)

1. **CeeSafeLibs, not lib/std**, for the zones? **Yes**, so tz updates need no compiler release.
2. **The system's database first, the bundled one as a fallback a program opts into by depending on `tzdata`**?
   **Yes**, as Jiff on Unix.
3. **Jiff's spans and zoned semantics as the model**, on ADR 0390's civil types? **Yes** (narrowed: 0390's types, not
   Jiff's).
4. **English names only in `%A`, `%B` and when parsing them**? **Yes**.

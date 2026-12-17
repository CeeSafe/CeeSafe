# ADR 0390 — Civil dates, times of day, RFC 3339 and date formatting

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md).
- Scope: a new lib/core file, `lib/core/calendar.cee` (`Weekday`, `Date`, `TimeOfDay`, `DateTime`, `OffsetDateTime`,
  `DateFormatError`); lib/std/host.cee (`UnixTime`'s new methods and `Display`, the `TimeZone` interface,
  `FixedZone`, `SystemZone`, `Clock.utcNow`, `Clock.localNow`); type-system.md §26.11 and a new §26.32;
  spec/api/core.md and std.md (generated); guide/builtins.md; the corpus. No change to the language, the compiler, the
  runtime or the interpreter: everything is CeeSafe code over `Clock.now` and `Clock.localOffset`, which exist.
- Not in scope: named time zones (`America/New_York`) and the tz database, which another ADR proposes. §2.6 says how
  they plug in.

## 1. Context

1. The gap: "No standard date or time-of-day type: `UnixTime` and `Clock.localOffset` only, with no civil date (year,
   month, day, weekday), no RFC 3339 reading or writing, and no formatting." Laravel needs it for the scheduler's next
   run (`2026-10-05 08:01:00`), `schedule:list --json`'s dates, `app.travel_to("2026-10-05T09:05:47Z".parse())`, and
   Carbon-style dates generally.
2. The workaround: the port's `src/schedule.cee` carries its own `CivilTime` struct, Howard Hinnant's days-to-civil
   and civil-to-days, `isLeapYear`, `daysInMonth`, a 60-line RFC 3339 reader (`timestamp(text) -> UnixTime?`) and its
   own `2026-10-05 08:01:00` writer. httpserver's `Cron` has the same civil arithmetic again, private (`civil`,
   `offsetAt`, CEESAFE_GAPS.md's httpserver table), so the port cannot reuse it either. Every program that shows a
   date writes this code again, and the off-by-one cases (negative days, February 29th, years before 1970, offsets
   that cross midnight) are where it goes wrong.
3. type-system.md §26.11 says so in as many words: "Calendar dates and formatting are not part of the library, and of
   time zones only the local offset and abbreviation are."
4. Verified with ceesafec 0.95.102 (2026-12-17): `ceesafec doc Date`, `DateTime`, `Weekday`, `parseRfc3339` find
   nothing; `UnixTime` has `seconds`, `nanoseconds` and `millis()` only, and no `==` (N0207, it has no
   `@derive(Equal)`); `Console.writeLine(Clock.now())` is refused, as `UnixTime` is not `Display`.
5. What exists to build on: `UnixTime { seconds: i64, nanoseconds: u32 }` (POSIX time, leap seconds not counted),
   `Clock.now()`, `Clock.localOffset(at) -> i32` (seconds east of UTC, ADR 0153), `Clock.localZoneName(at)` (ADR 0351),
   `Display` and `TextSink` (ADR 0350), and checked interpolation (`$"{date}"`, ADR 0352).

## 2. Decision

```ceesafe
let now = Clock.utcNow();                                   // OffsetDateTime, offset 0
Console.writeLine($"{now}");                                // 2026-12-17T09:05:47.25Z
let next = Date.of(2026, 10, 5)!.plusDays(1);               // Date? → Date
Console.writeLine($"{next} is a {next.weekday()}");         // 2026-10-06 is a Tuesday
let at = UnixTime.parseRfc3339("2026-10-05T09:05:47Z") ?? { return; };
let shown = at.utc()!.formatted("%F %T")!;                     // "2026-10-05 09:05:47", schedule:list's form
let local = at.local()!;                                    // OffsetDateTime in the system's zone
Console.writeLine(local.formatted("%a %e %b %Y, %-I:%M %p %:z")!);  // Mon  5 Oct 2026, 12:05 PM +03:00
```

### 2.1 Where the types live

The calendar is arithmetic with no host in it, so the civil types are **lib/core**'s (`lib/core/calendar.cee`), and
freestanding code (a kernel's RTC, FAT and ext4 timestamps, a TLS certificate's validity in firmware) has them too.
`UnixTime`, `Clock` and time zones are lib/std's, as today, and the conversions between an instant and a civil time
are lib/std's methods and functions (§2.5).

The calendar is the proleptic Gregorian calendar, as ISO 8601 and RFC 3339 use it. Years run from **-9999 to 9999**
(year 0 is 1 BC). That range is jiff's and covers every date RFC 3339 can write; it keeps every value in a few bytes
and every computation inside `i64` without overflow checks of its own. A value outside it cannot be made: each
constructor that could leave it returns an optional, and each arithmetic method panics outside it, as integer
arithmetic does, beside a `checked…` form that returns an optional.

Every type here is `Copy`, has `@derive(Equal)`, implements `Display`, and has `compare(this, other) -> i32`
(negative, zero, positive), the form `sortBy` takes (`v.sortBy((a, b) => a.compare(*b))`).

### 2.2 `Weekday`

```ceesafe
public enum Weekday { Monday, Tuesday, Wednesday, Thursday, Friday, Saturday, Sunday }   // ISO 8601's order
```

- `w.isoNumber() -> u32`: Monday 1 to Sunday 7. `Weekday.fromIsoNumber(n: u32) -> Weekday?`.
- `w.daysFromSunday() -> u32`: Sunday 0 to Saturday 6, cron's and C's `tm_wday`. `Weekday.fromDaysFromSunday(n)`.
- `w.plus(days: i64) -> Weekday`: the weekday `days` later (or earlier, negative).
- `w.name() -> StringView<static>` (`Monday`), `w.shortName()` (`Mon`): English, as `%A` and `%a` write them.
  `Display` writes `name()`.

### 2.3 `Date`, `TimeOfDay`, `DateTime`

```ceesafe
@derive(Equal) public struct Date { /* year: i16, month: u8, day: u8, private */ }
```

- `Date.of(year: i32, month: u32, day: u32) -> Date?`: null for a day the month does not have or a year outside the
  range. `Date.fromDaysSinceEpoch(days: i64) -> Date?` (0 is 1970-01-01). `Date.parse(text) -> Date?`: exactly
  `YYYY-MM-DD`, four digits of year.
- `d.year() -> i32`, `d.month() -> u32` (1 to 12), `d.day() -> u32` (1 to 31), `d.weekday() -> Weekday`,
  `d.dayOfYear() -> u32` (1 to 366), `d.daysSinceEpoch() -> i64`.
- `d.plusDays(n: i64) -> Date`; `d.plusMonths(n: i64) -> Date` and `d.plusYears(n: i64) -> Date`, whose day is clamped
  to the new month's last (2026-01-31 plus one month is 2026-02-28; 2028-02-29 plus one year is 2029-02-28: Java's
  and jiff's rule, and Carbon's `addMonthsNoOverflow`, which is what a scheduler wants); each panics outside the range,
  and `checkedPlusDays`, `checkedPlusMonths`, `checkedPlusYears` return `Date?` instead.
- `d.daysUntil(other: Date) -> i64` (negative when `other` is earlier), `d.firstOfMonth()`, `d.lastOfMonth()`,
  `d.next(day: Weekday) -> Date` and `d.previous(day: Weekday) -> Date` (strictly after or before `d`).
- `Date.isLeapYear(year: i32) -> bool`, `Date.daysInMonth(year: i32, month: u32) -> u32` (0 for a month that is not
  1 to 12).
- `Display`: `2026-10-05`; a year below 0 as `-0044-03-15` (ISO 8601's sign and four digits).

```ceesafe
@derive(Equal) public struct TimeOfDay { /* hour, minute, second: u8; nanosecond: u32, private */ }
```

- `TimeOfDay.of(hour: u32, minute: u32, second: u32) -> TimeOfDay?`, `TimeOfDay.ofNanosecond(hour, minute, second,
  nanosecond: u32) -> TimeOfDay?`, `TimeOfDay.midnight()`, `TimeOfDay.fromSecondsOfDay(s: u32) -> TimeOfDay?`
  (0 to 86,399). Seconds run 0 to 59: there is no leap second, as `UnixTime` counts none.
- `TimeOfDay.parse(text) -> TimeOfDay?`: `HH:MM`, `HH:MM:SS` or `HH:MM:SS.f` with 1 to 9 digits of fraction.
- `t.hour()`, `t.minute()`, `t.second()`, `t.nanosecond()`, `t.secondsOfDay() -> u32`, `t.nanosecondsOfDay() -> u64`.
- `Display`: `09:05:47`, and `.25`, `.000001` and so on when the nanoseconds are not 0, the fraction's trailing zeros
  dropped (Go's RFC3339Nano, jiff).

```ceesafe
@derive(Equal) public struct DateTime { public date: Date; public time: TimeOfDay; }
```

A civil date and time with no offset: what a wall clock shows (Java's `LocalDateTime`, jiff's `civil::DateTime`). Its
fields are public, as each is valid by itself and every pair is a valid `DateTime`.

- `DateTime.of(date, time)`; `DateTime.parse(text) -> DateTime?`: a `Date`, then `T`, `t` or one space, then a
  `TimeOfDay` with seconds.
- `dt.plusSeconds(n: i64)`, `dt.plusNanoseconds(n: i64)`, `dt.plusDays(n: i64)`, `plusMonths`, `plusYears` (on the
  date, the time kept), each with its `checked…` form. These are civil: a day is always 86,400 seconds here, as no
  zone is involved.
- `dt.secondsSinceEpochAsUtc() -> i64`: the seconds from 1970-01-01T00:00 to `dt`, as if both were UTC, and
  `DateTime.fromSecondsSinceEpochAsUtc(seconds: i64, nanosecond: u32) -> DateTime?`: the civil arithmetic the port's
  `civilOf` and `daysFromCivil` are, by name.
- `Display`: `2026-10-05T09:05:47`, ISO 8601's form (the fraction as `TimeOfDay`'s).

### 2.4 `OffsetDateTime` and RFC 3339

```ceesafe
@derive(Equal) public struct OffsetDateTime { /* local: DateTime; offset: i32, private */ }
```

A civil time and its offset from UTC: one instant, as RFC 3339 writes it.

- `OffsetDateTime.of(local: DateTime, offsetSeconds: i32) -> OffsetDateTime?`: null for an offset of a day or more
  either way, or a value whose instant (`local` minus the offset) leaves the range of years.
- `x.local() -> DateTime`, `x.date()`, `x.time()`, `x.offsetSeconds() -> i32`.
- `x.unixSeconds() -> i64` and `x.nanosecond() -> u32`: the instant, for lib/std's `UnixTime.of(x)` and for
  freestanding code.
- `x.withOffset(offsetSeconds: i32) -> OffsetDateTime?`: the same instant at another offset.
- `x.compare(other)` compares **instants**: `2026-10-05T12:00+03:00` and `2026-10-05T09:00Z` compare 0. `==` compares
  the fields (`@derive(Equal)`), so those two are not `==`; the guide says so beside the method.
- `OffsetDateTime.parseRfc3339(text: StringView) -> OffsetDateTime?`: RFC 3339 §5.6's `date-time`, exactly: four
  digits of year, `T` or `t` (or one space, which §5.6's note allows), seconds required, 1 to 9 digits of fraction
  (more is null, not rounded), `Z`, `z` or `±hh:mm`. `-00:00` ("offset unknown") reads as 0. A seconds field of `60`
  (a leap second) reads as `59` with the fraction kept, jiff's rule, since `UnixTime` has no leap second; a `60` that
  is not at the end of a UTC minute's last second is still accepted the same way.
- `Display` writes RFC 3339: `2026-10-05T09:05:47Z` for offset 0, `2026-10-05T12:05:47+03:00` otherwise, the fraction
  as `TimeOfDay`'s. An offset with seconds (a historical local mean time, which `localOffset` can give) is written
  `+hh:mm:ss`, as ISO 8601-1:2019 allows and RFC 3339 does not: the alternative is to write a different instant.

### 2.5 lib/std: instants, zones and the clock

On `UnixTime` (lib/std/host.cee):

- `@derive(Equal)`, `t.compare(other) -> i32`, `t.plusSeconds(n: i64) -> UnixTime`, `t.plusNanoseconds(n: i64) ->
  UnixTime` (panicking on `i64` overflow, as `+` does).
- `t.utc() -> OffsetDateTime?`, `t.local() -> OffsetDateTime?` (the offset `Clock.localOffset(t)` gives),
  `t.withOffset(offsetSeconds: i32) -> OffsetDateTime?`, `t.inZone<Z: TimeZone>(zone: borrow Z) -> OffsetDateTime?`:
  null for a `UnixTime` whose date leaves the range. These are optionals, not panics, because a `UnixTime` comes from
  outside (a file's time, a network message) and may be any `i64`.
- `UnixTime.of(x: OffsetDateTime) -> UnixTime`; `UnixTime.parseRfc3339(text) -> UnixTime?` (the port's `timestamp`).
- `Display`: RFC 3339 in UTC, `2026-10-05T09:05:47Z`; outside the range of years, `@<seconds>.<nanoseconds>`, as no
  date can be written.

On `Clock`: `Clock.utcNow() -> OffsetDateTime` and `Clock.localNow() -> OffsetDateTime`. They panic if the system's
clock is outside years -9999 to 9999, which no system clock can be set to.

### 2.6 Time zones

```ceesafe
public interface TimeZone {
    /// The seconds to add to UTC to get this zone's civil time at `at`.
    fn offsetAt(borrow this, at: UnixTime) -> i32;
    /// The instant at which this zone's clocks show `local` (default below).
    fn resolve(borrow this, local: DateTime) -> OffsetDateTime? => /* default */;
}
public struct FixedZone { … }    // FixedZone.utc(), FixedZone.of(seconds: i32) -> FixedZone?
public struct SystemZone { … }   // SystemZone.create(): Clock.localOffset's zone
```

- `resolve`'s default finds the offsets the zone has around `local` (it asks `offsetAt` at `local` read as UTC, then
  at the instants those offsets give, the usual two steps) and chooses, where the clocks went back and `local`
  happened twice (a fold), the **earlier** instant, and where the clocks went forward and `local` never happened (a
  gap), `local` moved forward by the gap's length (02:30 on a spring-forward night in New York is 03:30 EDT). That is
  RFC 9557's and Temporal's `compatible`, and Java's `ZonedDateTime.of`, and it is what Carbon does: what a scheduler
  or a "same time tomorrow" wants. Null only outside the range of years.
- A tz database's zone (the other ADR's `America/New_York`) is one more type that implements `TimeZone`; it may
  override `resolve` with its transitions, which is faster. Nothing here changes when it comes: `t.inZone(newYork)`,
  `newYork.resolve(dt)` and `$"{x}"` already have their final shape. httpserver's `Zone` enum (UTC, the system's,
  a fixed offset) maps to `FixedZone` and `SystemZone`, and its `Cron` can take a `TimeZone` and drop its private
  civil code.
- `SystemZone` in the interpreter is UTC, as `Clock.localOffset` is 0 there.

### 2.7 Formatting

`d.formatted(pattern: StringView) -> Result<String, DateFormatError>` (named `format` until the implementation;
see §7) and `d.appendFormatted(mut out: String, pattern:
StringView) -> Result<void, DateFormatError>`, on `Date`, `TimeOfDay`, `DateTime` and `OffsetDateTime`. The pattern is
`strftime`'s (C, POSIX, Python, Rust's chrono and jiff, Ruby): text is copied, and `%` starts a directive.

| Directive | Writes | Directive | Writes |
|---|---|---|---|
| `%Y` | year, at least 4 digits (`2026`, `-0044`) | `%y` | the year's last two digits |
| `%m` | month `01`–`12` | `%d` | day `01`–`31` |
| `%e` | day, space-padded (` 5`) | `%j` | day of the year `001`–`366` |
| `%H` | hour `00`–`23` | `%I` | hour `01`–`12` |
| `%M` | minute `00`–`59` | `%S` | second `00`–`59` |
| `%p` | `AM` or `PM` | `%f` | nanoseconds, 9 digits; `%3f`, `%6f` the first 3 or 6 |
| `%a`, `%A` | `Mon`, `Monday` | `%b`, `%B` | `Oct`, `October` |
| `%u` | ISO weekday `1`–`7` | `%w` | weekday `0`–`6`, Sunday 0 |
| `%F` | `%Y-%m-%d` | `%T` | `%H:%M:%S` |
| `%z` | offset `+0300` | `%:z` | offset `+03:00` |
| `%s` | the Unix seconds | `%%` | `%` |

- `-` after `%` drops the padding of a number (`%-d` is `5`, `%-I` is `1`): Carbon's `j` and `g`, glibc's flag.
- Names are English only; a locale is not part of this ADR.
- A directive the value has nothing for (`%H` on a `Date`, `%z` or `%s` on a `DateTime`), an unknown one, and a
  pattern ending in `%`, are `DateFormatError.BadDirective(at)`, `at` the byte offset of its `%`; a failed
  allocation is `DateFormatError.OutOfMemory`. Nothing is appended after an error past what was written.

```ceesafe
public enum DateFormatError { OutOfMemory, BadDirective(usize) }
```

Reading by a pattern (`strptime`, Carbon's `createFromFormat`) is not part of this ADR (§6, question 5).

## 3. Alternatives

- **Leave it to a CeeSafeLibs package.** Dates are in every standard library the port's users come from (Go's `time`,
  Java's `java.time`, .NET's `DateTime`, Python's `datetime`); Rust's lack of one is why chrono and jiff exist, and why
  two incompatible date types meet in most Rust programs. lib/std already owns `UnixTime`, the clock and the local
  offset, and httpserver already needs the arithmetic.
- **One type, a `DateTime` with an optional zone** (.NET's `DateTime` with its `Kind`, PHP's `DateTime`). The kinds
  mix in arithmetic and comparison, which is .NET's best known date bug. Separate civil and offset types, as Java,
  jiff and Temporal have, cost a few more names.
- **Store years as `i32` without a limit** (Java's ±999,999,999). Every operation then needs overflow checks, and a
  year past 9999 cannot be written as RFC 3339 anyway.
- **Panicking conversions from `UnixTime`.** Simpler at the call, but a corrupt file time would then stop a program
  that lists a directory.
- **A `Duration` type for the arithmetic.** CeeSafe's timers and sleeps take `u64` milliseconds, and `plusSeconds`,
  `plusDays` and `plusMonths` are what the port's code and Laravel's API do. A duration type can come later without
  changing these.
- **Carbon's (PHP's) format letters, `Y-m-d H:i:s`.** Laravel's users know them, but no other language does, and a
  letter that is text needs escaping (`\T`). `strftime`'s `%` is what C, Python, Rust and Ruby programmers know; the
  port can map Carbon's letters onto it in its own `Carbon` type.

## 4. Consequences

- The port drops `CivilTime`, `civilOf`, `daysFromCivil`, `isLeapYear`, `daysInMonth`, `digitsOf`, `timestamp` and
  `dateTimeText` from `src/schedule.cee` (about 170 lines), and `schedule:list` writes `next.utc()!.formatted("%F %T")`.
  httpserver can drop its private `civil` and `offsetAt`.
- type-system.md §26.11 loses "Calendar dates and formatting are not part of the library"; a new §26.32 describes the
  types; the guide's builtins page gains a section "Dates and times".
- lib/core grows by about 900 lines, lib/std by about 150. Nothing allocates except `format` and `appendFormatted`.
- `UnixTime` gains `@derive(Equal)` and `Display`. A program that defined its own `==` helper or `Display`-like method
  for it is unaffected; one with an `impl Display for UnixTime` of its own gets the duplicate-implementation error and
  removes it (none in the corpus or the CeeSafe repositories, searched 2026-12-17).
- No new names collide with lib/core's or lib/std's (`Date`, `TimeOfDay`, `DateTime`, `OffsetDateTime`, `Weekday`,
  `TimeZone`, `FixedZone`, `SystemZone`, `DateFormatError`, searched). A program's own type of one of these names
  shadows the library's, as with every library name; the port's `Weekday` (`src/schedule.cee`) is such a type and
  keeps working until it is removed.
- Implementation size: **medium**: about 1,100 lines of library, 400 of tests, the spec section and the guide; no
  compiler or runtime work.

## 5. Testing

- `run-pass/adr0390-calendar.cee` (natively and with `--interp`): `Date.of` at month ends, February 29th in 2000,
  2024, 1900 (null) and 2100 (null); `fromDaysSinceEpoch` and `daysSinceEpoch` round trips for every day from -9999-01-01
  to 9999-12-31 in steps of 997 days, and for every day of 1969 to 1971; weekdays of known dates (1970-01-01 Thursday,
  2000-01-01 Saturday, 0000-01-01 Saturday); `plusMonths` clamping; `next` and `previous`.
- `run-pass/adr0390-rfc3339.cee`: the RFC's own examples (§5.8), `Z`, `z`, `-00:00`, a space for `T`, 1 to 9 digits
  of fraction, 10 digits (null), `60` seconds, a missing seconds field (null), February 30th (null), offsets `+23:59`
  and `-23:59`, round trips through `Display`, and the port's `timestamp` tests moved here.
- `run-pass/adr0390-format.cee`: every directive on a date before 1970, after 2038 and in the year -44; `%-d`,
  `%-I`; `BadDirective`'s offsets for `%H` on a `Date`, `%q`, and a trailing `%`.
- `run-pass/adr0390-zones.cee`: `FixedZone.resolve`; a `TimeZone` written in the test with a gap and a fold (New
  York's 2026 rules by hand) to check `resolve`'s default, both ways round; `SystemZone` under `--interp` is UTC.
- `compile-fail/adr0390-*.cee`: `==` between `Date` and `DateTime` (N0207-family), a `DateTime` with private-field
  construction (`Date { … }` outside lib/core).
- Differential: 10,000 random instants formatted with `%F %T %z %j %u %a` compared with `date -u -d @…` (GNU
  coreutils) in `tools/`, once, recorded in the implementation note.

## 6. Questions for the owner

1. Put `Date`, `TimeOfDay`, `DateTime`, `OffsetDateTime` and `Weekday` in **lib/core**, and the `UnixTime`
   conversions, zones and clock in lib/std (§2.1)? Recommended: **yes**: the arithmetic needs no host, and kernels and
   firmware meet civil dates (FAT, RTCs, certificates).
2. Years **-9999 to 9999**, constructors that return optionals, arithmetic that panics beside `checked…` forms
   (§2.1)? Recommended: **yes**.
3. `UnixTime.utc()`, `local()`, `withOffset()` and `inZone()` return **optionals** rather than panicking (§2.5)?
   Recommended: **yes**, since a `UnixTime` may come from a file or the network.
4. `TimeZone.resolve`'s default for gaps and folds is **`compatible`** (earlier in a fold, forward in a gap), with no
   other choice offered yet (§2.6)? Recommended: **yes**; a `resolveStrict` returning null in a gap or fold can be
   added when someone needs it.
5. Formatting with **`strftime`'s directives**, English names, no reading by pattern for now (§2.7)? Recommended:
   **yes**; `strptime`-style reading can follow in its own ADR, and a compile-time check of a literal pattern (as ADR
   0350 checks interpolation) can come with it.
6. A leap second (`:60`) in RFC 3339 text reads as `:59` (§2.4)? Recommended: **yes** (jiff's choice; Go refuses
   it, and a refused log line is worse than one second's error).
7. Write an offset with seconds as `+hh:mm:ss` rather than refusing or rounding (§2.4)? Recommended: **yes**.

**Answers (the owner, 2026-12-17):** 1. yes, as recommended; 2. yes, as recommended; 3. yes, as recommended; 4. yes, as recommended; 5. yes, as recommended; 6. yes, as recommended; 7. yes, as recommended.

## 7. Implementation (2026-12-17)

- lib/core/calendar.cee: `Weekday`, `Date`, `TimeOfDay`, `DateTime`, `OffsetDateTime`, `DateFormatError`, as §2.2
  to §2.4 and §2.7 specify them; lib/std/host.cee: `UnixTime`'s `@derive(Equal)`, `compare`, `plusSeconds`,
  `plusNanoseconds`, `utc`, `local`, `withOffset`, `inZone`, `of`, `parseRfc3339` and `Display`, `TimeZone` with
  `resolve`'s default, `FixedZone`, `SystemZone`, `Clock.utcNow` and `Clock.localNow`. No compiler or runtime change.
- *A reviewed change of name:* `format(pattern)` is **`formatted(pattern)`**. A call `x.format("…")` whose first
  argument is a string literal is always checked formatting (type-system.md §26.31, ADR 0350), which would write into
  `x`, so a method of that name could not be called with a literal pattern, which is the usual call.
  `appendFormatted` keeps its name. The types and every other signature are as §2 gives them.
- *Added:* `OffsetDateTime.fromUnix(seconds: i64, nanosecond: u32, offsetSeconds: i32) -> OffsetDateTime?`, the
  inverse of `unixSeconds` and `nanosecond`, which lib/std's conversions use and freestanding code may.
- type-system.md §26.11 and a new §26.32; guide/builtins.md "Dates and times" (its example is run by
  tools/guide_check.py).
- Tests: `run-pass/adr0390-calendar.cee`, `adr0390-rfc3339.cee`, `adr0390-format.cee`, `adr0390-zones.cee`.
  The expected values come from Python's `datetime` (proleptic Gregorian, shifted by whole 400-year cycles of 146,097
  days, a multiple of 7, for years outside 1 to 9999) and `date`, not from this code.
- *The differential §5 proposes, done more widely:* tools/calendar_differential.py, a step of tools/contract_tests.py
  (skipped where GNU `date` is missing). It draws 10,000 cases from a fixed seed (390) and runs
  tests/calendar/differential.cee, built once, against GNU `date` with `LC_ALL=C`: `formatted` with patterns drawn
  from every directive of type-system.md §26.32 (`%f` against `%N`), in UTC and fixed offsets (`TZ=FIX±hh:mm:ss`,
  some with seconds), years 1000 to 9999 (30%); `inZone(SystemZone.create())` under `TZ=America/New_York`,
  `Europe/London` and `Australia/Lord_Howe` (its half-hour change), 40% of them within a day of one of the zone's
  changes, found with Python's `zoneinfo` (30%); `Display` against `date -u +%Y-%m-%dT%H:%M:%S.%N%:z` with the
  fraction's zeros trimmed and `+00:00` as `Z` (15%); `parseRfc3339` against `date -d`, and 20 texts RFC 3339 refuses,
  which must read as null (15%); `SystemZone.resolve` of local times, against `date -d` away from changes and against
  `zoneinfo`'s `fold=0` (the earlier in a fold, forward in a gap, Q4) at them (10%).
- Run on 2026-12-17, GNU coreutils 9.4, out/ceesafec built from this tree: seed 390, 10,000 cases (F 3000, Z 3000,
  W 1500, R 1500, L 893, 61 in folds, 46 in gaps), 0 problems; seeds 7 and 11 with `--cases 40000`, 0 problems each.
  No defect in this code was found. The two differences found were GNU's, and the script allows for them:
  `date`'s `%z` and `%:z` drop an offset's seconds (New York's LMT, -4:56:02, prints `-0456`), where ours writes them
  as Q7's answer says, so the script compares them with `%::z`; and `date`'s `%s` goes back through `mktime`, which
  in a fold can pick the other instant (`TZ=Europe/London date -d @-864604177 +%s` prints -864600577), so `%s` is
  compared with the instant's own seconds. `run-pass/adr0390-offset-seconds.cee` keeps the first as a regression
  test (an LMT offset under `%z`, `%:z`, `%s` and `Display`; values from Python's `datetime`), natively with
  `--check-leaks` and with `--interp`, passing; type-system.md §26.32 now says that `%z` and `%:z` write seconds.
- Run on 2026-12-17 with out/ceesafec built from this tree: `run_corpus.py --filter adr039`, natively with
  `--check-leaks` and with `--interp`, all pass; the whole corpus (`run_corpus.py --jobs 3`): every family passes but
  for four network programs that fail the same way with the compiler before these ADRs (`async-tcp-ipv6`,
  `tcp-ipv6-options`, `async-udp`, `async-udp-plain`: the machine has no IPv6 and drops UDP) and the four snapshots
  ADR 0391's change moves (updated with it); tools/guide_check.py, 226 examples, 0 problems.
- lib/core has no module-level constant: one would be in every program's HIR dump (the check-pass snapshots), so the
  range of dates is written as literals.

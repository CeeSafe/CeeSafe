# ADR 0351 — The local time zone's abbreviation

- Status: **Accepted** by the owner, 2026-12-14 ("I accept ADR 0351 as recommended"): §5's questions as
  recommended. Raised by the nats-ceesafe port (nats-server logs times with Go's
  `time.Time.String()`).
- Scope: lib/std's `Clock` (`lib/std/host.cee`), the hosted runtime (`runtime/hosted/ceesafe_rt_io.c`), the
  interpreter (`src/interpreter/io.cee`), the API page, the corpus. No change of language or compiler.

## 1. Context

1. Go's `time.Time.String()` writes a local time as `2026-12-14 00:05:06 +0300 +03`: the offset, then the zone's
   abbreviation from the system's time zone data: `+03` for Asia/Riyadh, `EST` or `EDT` for New York, `CET`, `UTC`.
   nats-server logs an operator JWT's issue time so, and nats-ceesafe must print the same line.
2. lib/std has `Clock.localOffset(at) -> i32` (ADR 0153), the seconds east of UTC at `at`, from `localtime_r`'s
   `tm_gmtoff` (Unix) and the time zone API (Windows), 0 in the interpreter and on CosmoOS. It has no name.
3. On Unix the name is `localtime_r`'s `tm_zone`, which reads the same `TZ` and `/etc/localtime` as Go, so the two
   agree. Windows has no abbreviations: its zones have long names ("Arab Standard Time"), and Go keeps a table of its
   own there.

## 2. Decision

1. `Clock.localZoneName(at: UnixTime) -> ZoneName`: the abbreviation of the local zone in effect at `at`, daylight
   saving included. It does not allocate, so it cannot fail: `ZoneName` is a small value, a `Copy` struct of at most 15
   bytes with `fn view(borrow this) -> StringView`.
2. What it holds:
   - Unix (Linux, macOS, the BSDs, Android): `tm_zone` from `localtime_r`, when it is 1 to 15 bytes of printable ASCII.
   - Otherwise, and on Windows: the numeric form Go uses for a zone without an abbreviation, the sign, two digits of
     hours and two of minutes, from `localOffset(at)`: `+0300`, `-0500`, `+0530`, and `+0000` for 0.
   - The interpreter and CosmoOS userland: `UTC`, as `localOffset` is 0 there, so runs stay reproducible.

   *Corrected while implementing, 2026-12-14 (a reviewed edit):* this point first gave the numeric form as `+03`,
   `-05`, `+0530`, with `UTC` for 0. Go writes `±hhmm` always (`time.FixedZone("", 10800)` formats as `+0300`, and 0
   as `+0000`); `+03` is tzdata's own abbreviation for Asia/Riyadh, which the system gives. The form now is Go's.
3. A time `localtime_r` refuses (out of `time_t`'s range) gives the numeric form of the offset `localOffset` gives
   for it.

**Implementation note, 2026-12-14.** The interpreter's and CosmoOS's runtimes give `UTC` themselves. The numeric form
is lib/std's public `ZoneName.ofOffset(seconds: i32)`, so a
program can name a fixed offset as Go does and the corpus can test the form on its own, the same in every run.

## 3. Consequences and tests

- Runtime `ceesafe_clock_local_zone_name(seconds, out, room) -> u32` writes the bytes and returns their count, 0 when
  the system has no name; lib/std makes the numeric form, so the rule is written once.
- The API page lists `ZoneName` and `Clock.localZoneName`; type-system.md's clock bullet names it beside `localOffset`.
- Corpus `run-pass/adr0351-zone-name-new-york.cee` (`// env: TZ=America/New_York`: `EST` in January, `EDT` in July)
  and `adr0351-zone-name-riyadh.cee` (`TZ=Asia/Riyadh`: `+03`), with tzdata's names as Go prints them
  (`time.Unix(t, 0).Zone()`, recorded in the tests); in the interpreter both hold `UTC` at offset 0, which the tests
  accept as such. `adr0351-zone-name-offsets.cee`: `ZoneName.ofOffset` for 0, whole hours, half and quarter hours,
  the extremes and under a minute either side of 0, against Go's `time.FixedZone`.

## 4. Not in this ADR

- Names of zones other than the local one, and the zone's IANA name (`Asia/Riyadh`): a time zone database is a
  library's, not `Clock`'s.
- Windows abbreviations from a table such as Go's: the numeric form is exact, and a table would need keeping.

## 5. Questions for the owner

1. The name: `localZoneName`, beside `localOffset` (recommended), or `localZoneAbbreviation`.
2. A fixed `ZoneName` value that cannot fail (recommended) rather than `Result<String, AllocError>`.
3. The numeric form on Windows (recommended) rather than Windows' long names.

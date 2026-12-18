#!/usr/bin/env python3
"""ADR 0390 §5: lib/core's and lib/std's dates and times against GNU `date`, over 10,000 cases from a fixed seed.

tests/calendar/differential.cee, built with the compiler under test, answers each case; GNU `date` (coreutils, with
LC_ALL=C) answers the same, grouped into one `date -f` run per time zone and format. The cases:

- F: an instant at UTC or at a fixed offset (TZ set to a POSIX offset such as `FIX-05:30`), `formatted(pattern)`,
  for patterns that use every directive and the `-` flag; years 1000 to 9999, where GNU pads the year as ISO 8601 does.
  GNU's `%z` and `%:z` leave out an offset's seconds; ADR 0390 §2.4 writes them (`-045602`, `-04:56:02`), so the
  offsets are compared with GNU's `%::z`, written as ADR 0390 §2.7 writes `%z` and `%:z`. GNU's `%s` converts the
  local time back with mktime, which is an hour off in some folds (London's in 1942), so `%s` is compared with the
  instant's own seconds.
- Z: an instant in the system zone, TZ set to America/New_York, Europe/London and Australia/Lord_Howe (a 30-minute
  change), `inZone(SystemZone)` and `formatted(pattern)`; many near the clocks' changes.
- W: an instant at a fixed offset written as RFC 3339 (`Display`), against `date +%Y-%m-%dT%H:%M:%S.%N%:z` with the
  fraction's trailing zeros and the `.` of an empty one taken off and `+00:00` written `Z`, as RFC 3339 and ADR 0390
  §2.5 write it.
- R: RFC 3339 text read by `UnixTime.parseRfc3339`, against `date -d TEXT +'%s %N'`; and text that RFC 3339 does not
  allow (a 30 February, hour 24, no offset, a one-digit month, an offset of 24 hours), which must give null.
- L: a local date and time in the system zone, `SystemZone.resolve`, against `date -d 'YYYY-MM-DD HH:MM:SS' +%s`
  where the time is neither in a gap nor in a fold; there (where `date`'s choice is mktime's), against ADR 0390
  §2.6's rule as Python's zoneinfo computes it with fold=0: the earlier instant in a fold, and a time in a gap moved
  forward by the gap.

usage: python3 tools/calendar_differential.py --compiler out/ceesafec [--cases 10000] [--seed 390]
"""

import argparse
import collections
import datetime
import os
import random
import shutil
import subprocess
import sys
import tempfile
import zoneinfo

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
PROGRAM = os.path.join(ROOT, "tests", "calendar", "differential.cee")
ZONES = ["America/New_York", "Europe/London", "Australia/Lord_Howe"]
DIRECTIVES = ["%Y", "%y", "%m", "%d", "%e", "%j", "%a", "%A", "%b", "%B", "%u", "%w", "%F", "%H", "%I", "%M", "%S",
              "%p", "%f", "%3f", "%6f", "%9f", "%T", "%z", "%:z", "%s", "%%", "%-m", "%-d", "%-e", "%-j", "%-H", "%-I",
              "%-M", "%-S", "%-y"]
GNU = {"%f": "%N", "%3f": "%3N", "%6f": "%6N", "%9f": "%9N"}
SECONDS_1000 = -30610224000 + 86400 * 2  # 1000-01-03T00:00:00Z: a local date in year 1000 at any offset
SECONDS_9999 = 253402300800 - 86400 * 2  # 9999-12-30T00:00:00Z
SECONDS_1900 = -2208988800
SECONDS_2100 = 4102444800
UTC = datetime.timezone.utc


def gnu_pattern(pattern):
    """`pattern` for GNU `date`, directive by directive. GNU's `%z` and `%:z` leave out an offset's seconds (a zone's
    local mean time, -04:56:02 in New York before 1883), which ADR 0390 §2.4 writes: `%::z`, marked, gives them, and
    `ours_offsets` writes the marked text as ours does."""
    out, i = [], 0
    while i < len(pattern):
        if pattern[i] != "%":
            out.append(pattern[i])
            i += 1
            continue
        for directive in sorted(DIRECTIVES, key=len, reverse=True):
            if pattern.startswith(directive, i):
                break
        else:
            directive = pattern[i:i + 2]
        if directive == "%z":
            out.append("\x01%::z\x02")
        elif directive == "%s":
            out.append("\x05")  # the instant's own seconds: GNU's %s goes back through mktime, wrong in a fold
        elif directive == "%:z":
            out.append("\x03%::z\x04")
        else:
            out.append(GNU.get(directive, directive))
        i += len(directive)
    return "".join(out)


def ours_offsets(text):
    """GNU's marked `%::z` offsets (`+hh:mm:ss`) as ADR 0390 §2.7 writes `%z` and `%:z`: `+hhmm` and `+hh:mm`, with
    the seconds after them only when there are some."""
    def offsets(text, start, end, colons):
        while start in text:
            a = text.index(start)
            b = text.index(end, a)
            value = text[a + 1:b]
            if value.endswith(":00"):
                value = value[:-3]
            text = text[:a] + (value if colons else value.replace(":", "")) + text[b + 1:]
        return text
    return offsets(offsets(text, "\x01", "\x02", False), "\x03", "\x04", True)


def patterns(rng):
    """Every directive alone, then combinations with literal text between them."""
    found = list(DIRECTIVES)
    for _ in range(24):
        parts = rng.sample(DIRECTIVES, rng.randint(2, 6))
        found.append("".join(p + rng.choice([" ", "-", ":", "/", "T", "at ", ""]) for p in parts).strip() or "%F")
    found.append("%Y-%m-%dT%H:%M:%S.%9f%:z")
    found.append("%a, %d %b %Y %H:%M:%S %z")
    return found


def gnu_tz(offset):
    """A POSIX TZ for `offset` seconds east of UTC (POSIX counts west)."""
    sign = "-" if offset >= 0 else "+"
    a = abs(offset)
    return f"FIX{sign}{a // 3600:02d}:{a % 3600 // 60:02d}:{a % 60:02d}"


def at_text(seconds, nanos):
    """`@seconds.nanos` for `date -d`, exact for negative instants too."""
    if nanos == 0:
        return f"@{seconds}"
    if seconds >= 0:
        return f"@{seconds}.{nanos:09d}"
    return f"@-{-seconds - 1}.{10**9 - nanos:09d}"


def instant(rng, low, high):
    seconds = rng.randint(low, high)
    nanos = rng.choice([0, 0, rng.randint(0, 999) * 1000000, rng.randint(0, 999999999)])
    return seconds, nanos


def transitions(zone, first, last):
    """The instants (Unix seconds) at which `zone`'s offset changes, years first to last."""
    tz = zoneinfo.ZoneInfo(zone)
    found = []
    step = 6 * 3600
    t = int(datetime.datetime(first, 1, 1, tzinfo=UTC).timestamp())
    end = int(datetime.datetime(last, 12, 31, tzinfo=UTC).timestamp())

    def offset(s):
        return datetime.datetime.fromtimestamp(s, tz).utcoffset()
    previous = offset(t)
    while t < end:
        current = offset(t + step)
        if current != previous:
            lo, hi = t, t + step
            while hi - lo > 1:
                mid = (lo + hi) // 2
                if offset(mid) == previous:
                    lo = mid
                else:
                    hi = mid
            found.append(hi)
            previous = current
        t += step
    return found


def local_kind(zone, local):
    """'gap', 'fold' or 'plain' for a naive local datetime in `zone`, and the instant ADR 0390 §2.6 gives it."""
    tz = zoneinfo.ZoneInfo(zone)
    a = local.replace(tzinfo=tz, fold=0)
    b = local.replace(tzinfo=tz, fold=1)
    back = a.astimezone(UTC).astimezone(tz).replace(tzinfo=None)
    seconds = int(a.timestamp())
    if back != local:
        return "gap", seconds
    if a.utcoffset() != b.utcoffset():
        return "fold", min(seconds, int(b.timestamp()))
    return "plain", seconds


def make_cases(rng, total):
    cases = []  # (kind, tz, input line for ours, gnu: (format, input) or None, expected or None)
    pats = patterns(rng)
    offsets = sorted({0} | {rng.randint(-1439, 1439) * 60 for _ in range(24)} | {19800, -34200, 50400, -43200})
    n_f, n_z, n_w, n_r = total * 3 // 10, total * 3 // 10, total * 15 // 100, total * 15 // 100
    n_l = total - n_f - n_z - n_w - n_r
    k = 0
    for i in range(n_f):
        pattern = pats[i % len(pats)]
        offset = 0 if i % 3 == 0 else rng.choice(offsets)
        seconds, nanos = instant(rng, SECONDS_1000, SECONDS_9999) if rng.random() < 0.5 else \
            instant(rng, SECONDS_1900, SECONDS_2100)
        cases.append(("F", gnu_tz(offset), f"F\t{seconds}\t{nanos}\t{offset}\t{pattern}",
                      (gnu_pattern(pattern), at_text(seconds, nanos)), None))
    changes = {zone: transitions(zone, 1900, 2100) for zone in ZONES}
    for i in range(n_z):
        zone = ZONES[i % len(ZONES)]
        pattern = pats[(i // len(ZONES)) % len(pats)]
        r = rng.random()
        if r < 0.4 and changes[zone]:
            seconds = rng.choice(changes[zone]) + rng.randint(-7200, 7200)
            nanos = rng.randint(0, 999999999)
        elif r < 0.8:
            seconds, nanos = instant(rng, SECONDS_1900, SECONDS_2100)
        else:
            seconds, nanos = instant(rng, SECONDS_1000, SECONDS_9999)
        cases.append(("Z", zone, f"Z\t{seconds}\t{nanos}\t{pattern}", (gnu_pattern(pattern), at_text(seconds, nanos)),
                      None))
    for i in range(n_w):
        offset = 0 if i % 4 == 0 else rng.choice(offsets)
        seconds, nanos = instant(rng, SECONDS_1000, SECONDS_9999)
        cases.append(("W", gnu_tz(offset), f"W\t{seconds}\t{nanos}\t{offset}",
                      ("%Y-%m-%dT%H:%M:%S.%N%:z", at_text(seconds, nanos)), None))
    invalid = ["2026-02-30T00:00:00Z", "2026-02-29T12:00:00Z", "1900-02-29T00:00:00Z", "2026-04-31T00:00:00Z",
               "2026-10-05T24:00:00Z", "2026-10-05T23:60:00Z", "2026-10-05T09:05:47", "2026-1-05T09:05:47Z",
               "2026-10-05T09:05:47+24:00", "2026-10-05T09:05:47+0300", "2026-10-05T09:05:47.Z",
               "2026-10-05T9:05:47Z", "2026-13-05T09:05:47Z", "2026-00-05T09:05:47Z", "2026-10-00T09:05:47Z",
               "2026-10-05 09:05:47Z extra", "", "T", "2026-10-05T09:05:47+03:60", "2026-10-05T09:05:47.1234567890Z"]
    for i in range(n_r):
        if i < len(invalid):
            cases.append(("R", "UTC0", f"R\t{invalid[i]}", None, "null"))
            continue
        day = datetime.date(1000, 1, 1) + datetime.timedelta(days=rng.randint(0, 3287181))
        frac = rng.choice(["", "", "." + "".join(rng.choice("0123456789") for _ in range(rng.randint(1, 9)))])
        if rng.random() < 0.3:
            zone = "Z"
        else:
            m = rng.randint(-1439, 1439)
            zone = ("+" if m >= 0 else "-") + f"{abs(m) // 60:02d}:{abs(m) % 60:02d}"
        text = (f"{day.isoformat()}T{rng.randint(0, 23):02d}:{rng.randint(0, 59):02d}:{rng.randint(0, 59):02d}"
                f"{frac}{zone}")
        cases.append(("R", "UTC0", f"R\t{text}", ("%s %N", text), None))
    for i in range(n_l):
        zone = ZONES[i % len(ZONES)]
        if rng.random() < 0.25 and changes[zone]:
            t = rng.choice(changes[zone])
            before = datetime.datetime.fromtimestamp(t - 1, zoneinfo.ZoneInfo(zone)).replace(tzinfo=None)
            local = before + datetime.timedelta(seconds=rng.randint(-3600, 3600))
        else:
            local = datetime.datetime(1900, 1, 1) + datetime.timedelta(seconds=rng.randint(0, 6311347199))
        local = local.replace(microsecond=0)
        kind, seconds = local_kind(zone, local)
        text = local.strftime("%Y-%m-%d %H:%M:%S")
        if kind == "plain":
            cases.append(("L", zone, f"L\t{text}", ("%s", text), None))
        else:
            cases.append(("L" + kind, zone, f"L\t{text}", None, str(seconds)))
        k += 1
    return cases


def normal_rfc3339(text):
    """GNU's `%Y-%m-%dT%H:%M:%S.%N%:z` as RFC 3339 writes it here: no trailing zeros, Z for UTC."""
    head, rest = text.split(".", 1)
    digits, offset = rest[:9], rest[9:]
    digits = digits.rstrip("0")
    return head + ("." + digits if digits else "") + ("Z" if offset == "+00:00" else offset)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--cases", type=int, default=10000)
    parser.add_argument("--seed", type=int, default=390)
    args = parser.parse_args()
    if shutil.which("date") is None or "GNU" not in subprocess.run(["date", "--version"], capture_output=True,
                                                                    text=True).stdout:
        print("calendar_differential: skipped, no GNU date")
        return
    rng = random.Random(args.seed)
    cases = make_cases(rng, args.cases)
    env = dict(os.environ, LC_ALL="C")
    problems = []
    with tempfile.TemporaryDirectory(prefix="ceesafe-calendar-") as work:
        exe = os.path.join(work, "differential")
        p = subprocess.run([os.path.abspath(args.compiler), "build", PROGRAM, "-o", exe], capture_output=True,
                           text=True)
        if p.returncode != 0:
            print(f"calendar_differential: the program does not build: {p.stderr[-800:]}")
            sys.exit(1)
        # Ours: one run per TZ.
        ours = {}
        by_tz = collections.defaultdict(list)
        for index, case in enumerate(cases):
            by_tz[case[1]].append(index)
        for tz, indexes in by_tz.items():
            p = subprocess.run([exe], input="".join(cases[i][2] + "\n" for i in indexes), capture_output=True,
                               text=True, env=dict(env, TZ=tz if "/" not in tz else tz))
            lines = p.stdout.split("\n")
            if p.returncode != 0 or len(lines) < len(indexes):
                problems.append(f"the program failed with TZ={tz}: {p.returncode} {p.stderr[-300:]!r}")
                continue
            for i, line in zip(indexes, lines):
                ours[i] = line
        # GNU date: one `date -f` per TZ and format.
        theirs = {}
        groups = collections.defaultdict(list)
        for index, case in enumerate(cases):
            if case[3] is not None:
                groups[(case[1], case[3][0])].append(index)
        for (tz, fmt), indexes in groups.items():
            p = subprocess.run(["date", "-f", "-", "+" + fmt], input="".join(cases[i][3][1] + "\n" for i in indexes),
                               capture_output=True, text=True, env=dict(env, TZ=tz))
            lines = p.stdout.split("\n")
            if p.returncode != 0 or len(lines) < len(indexes):
                problems.append(f"date -f with TZ={tz} +{fmt}: {p.returncode} {p.stderr[:300]!r}")
                continue
            for i, line in zip(indexes, lines):
                theirs[i] = line
        counts = collections.Counter()
        for index, (kind, tz, line, gnu, expected) in enumerate(cases):
            if index not in ours or (gnu is not None and index not in theirs):
                continue
            counts[kind] += 1
            got = ours[index]
            if expected is None:
                want = theirs[index]
                if kind == "W":
                    want = normal_rfc3339(want)
                elif kind in ("F", "Z"):
                    want = ours_offsets(want).replace("\x05", line.split("\t")[1])
                elif kind == "R":
                    s, n = want.split()
                    want = f"{s} {int(n)}"
            else:
                want = expected
            if got != want:
                problems.append(f"{kind} TZ={tz} {line!r}: ours {got!r}, expected {want!r}")
    summary = ", ".join(f"{k} {counts[k]}" for k in sorted(counts))
    print(f"calendar_differential: {len(cases)} cases (seed {args.seed}; {summary}); {len(problems)} problems")
    for problem in problems[:40]:
        print("  FAIL " + problem)
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()

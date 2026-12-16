#!/usr/bin/env python3
"""Writes lib/core/unicode_tables.cee: the tables of lib/core's `Unicode` (ADR 0368), from the Unicode Character
Database, version 17.0.0.

The UCD's files are read from a directory given with --ucd, which must hold:

- DerivedCoreProperties.txt (Alphabetic, Lowercase, Uppercase),
- PropList.txt (White_Space),
- UnicodeData.txt (the general categories Nd, Nl and No, and the simple case mappings, fields 12 and 13),

each of version 17.0.0: the first line of the first two names it, and UnicodeData.txt (which names no version) must
have the SHA-256 below. They are at https://www.unicode.org/Public/17.0.0/ucd/, and the same data is in
unicode-org/unicodetools (unicodetools/data/ucd/17.0.0/) and in ICU 78.1 (icu4c/source/data/unidata/).

The tables (lib/core/unicode.cee reads them):

- a set of code points is a sorted run of u32s, one per range of consecutive code points: the range's first code
  point in the high 21 bits and its length less one in the low 11 (a range longer than 2,048 is cut into several), so
  a lookup is a binary search over one u32 per range;
- a simple case mapping is a sorted run of entries of four u32s, [first, last, delta, stride]: each code point c from
  `first` to `last`, stepping by `stride` (1 or 2), maps to c + delta (delta as a wrapping u32); every other code point
  maps to itself.

Before it writes them the generator reads every code point back through the tables, as unicode.cee does, and stops
on any difference from the UCD.

usage: python3 tools/gen_unicode.py --ucd DIR   (formats with $CEESAFEC, default out/ceesafec)
"""

import argparse
import hashlib
import os
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
VERSION = "17.0.0"
UNICODE_DATA_SHA256 = "2e1efc1dcb59c575eedf5ccae60f95229f706ee6d031835247d843c11d96470c"
LAST = 0x10FFFF


def read_properties(path, wanted):
    """The code points of each property in `wanted`, from a file of `range ; property` lines."""
    sets = {name: set() for name in wanted}
    with open(path, encoding="utf-8") as f:
        first = f.readline()
        stem = os.path.basename(path)[: -len(".txt")]
        if first.strip() != f"# {stem}-{VERSION}.txt":
            sys.exit(f"{path}: not version {VERSION} (first line {first.strip()!r})")
        for line in f:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [x.strip() for x in line.split(";")]
            if fields[1] not in sets:
                continue
            low, _, high = fields[0].partition("..")
            sets[fields[1]].update(range(int(low, 16), int(high or low, 16) + 1))
    return sets


def read_unicode_data(path):
    """The numeric code points (Nd, Nl, No) and the simple uppercase and lowercase mappings."""
    with open(path, "rb") as f:
        data = f.read()
    if hashlib.sha256(data).hexdigest() != UNICODE_DATA_SHA256:
        sys.exit(f"{path}: not UnicodeData.txt of version {VERSION} (its SHA-256 differs)")
    numeric, upper, lower = set(), {}, {}
    start = None
    for line in data.decode("utf-8").splitlines():
        fields = line.split(";")
        code = int(fields[0], 16)
        name, category = fields[1], fields[2]
        if name.endswith(", First>"):
            start = code
            continue
        codes = range(start, code + 1) if name.endswith(", Last>") else range(code, code + 1)
        for c in codes:
            if category in ("Nd", "Nl", "No"):
                numeric.add(c)
            if fields[12]:
                upper[c] = int(fields[12], 16)
            if fields[13]:
                lower[c] = int(fields[13], 16)
    return numeric, upper, lower


def ranges(points):
    """The set as packed u32s: start << 11 | (length - 1), a range at most 2,048 long."""
    out = []
    ordered = sorted(points)
    i = 0
    while i < len(ordered):
        j = i
        while j + 1 < len(ordered) and ordered[j + 1] == ordered[j] + 1 and j + 1 - i < 2048:
            j += 1
        out.append((ordered[i] << 11) | (j - i))
        i = j + 1
    return out


def in_ranges(table, c):
    """unicode.cee's lookup: the last range starting at or before c, and whether c is in it."""
    low, high = 0, len(table)
    while low < high:
        mid = (low + high) // 2
        if (table[mid] >> 11) <= c:
            low = mid + 1
        else:
            high = mid
    if low == 0:
        return False
    entry = table[low - 1]
    return c - (entry >> 11) <= (entry & 0x7FF)


def mapping_runs(mapping):
    """The mapping as [first, last, delta, stride] runs, in order and without overlap: consecutive keys with one delta
    (stride 1), or every other code point with one delta where the code points between map to themselves (stride 2,
    the alternating capitals and small letters of Latin Extended-A and the like)."""
    keys = sorted(c for c in mapping if mapping[c] != c)
    changed = set(keys)
    runs = []
    i = 0
    while i < len(keys):
        c = keys[i]
        delta = mapping[c] - c
        last1 = c
        while last1 + 1 in changed and mapping[last1 + 1] - (last1 + 1) == delta:
            last1 += 1
        last2 = c
        while (last2 + 2 in changed and mapping[last2 + 2] - (last2 + 2) == delta and last2 + 1 not in changed):
            last2 += 2
        if (last2 - c) // 2 > last1 - c:
            last, stride = last2, 2
        else:
            last, stride = last1, 1
        runs.append((c, last, delta & 0xFFFFFFFF, stride))
        while i < len(keys) and keys[i] <= last:
            i += 1
    return runs


def map_lookup(runs, c):
    low, high = 0, len(runs)
    while low < high:
        mid = (low + high) // 2
        if runs[mid][0] <= c:
            low = mid + 1
        else:
            high = mid
    if low == 0:
        return c
    first, last, delta, stride = runs[low - 1]
    if c > last or (c - first) % stride != 0:
        return c
    return (c + delta) & 0xFFFFFFFF


def check_runs(runs):
    for k in range(1, len(runs)):
        if runs[k][0] <= runs[k - 1][1]:
            # overlapping runs: an interleaved stride-2 run inside another; the lookup would miss the earlier one
            return False
    return True


def emit_u32s(out, name, doc, values, per_line=8):
    out.append(f"/// {doc}")
    out.append(f"static {name}: [u32; {len(values)}] = [")
    for k in range(0, len(values), per_line):
        out.append("    " + ", ".join(f"0x{v:08X}" for v in values[k : k + per_line]) + ",")
    out.append("];")
    out.append("")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--ucd", required=True, help="the directory of the UCD's files, version " + VERSION)
    args = parser.parse_args()
    props = read_properties(os.path.join(args.ucd, "DerivedCoreProperties.txt"), ("Alphabetic", "Lowercase", "Uppercase"))
    white = read_properties(os.path.join(args.ucd, "PropList.txt"), ("White_Space",))["White_Space"]
    numeric, upper, lower = read_unicode_data(os.path.join(args.ucd, "UnicodeData.txt"))

    sets = [
        ("ALPHABETIC", "Alphabetic (DerivedCoreProperties.txt)", props["Alphabetic"]),
        ("NUMERIC", "The general categories Nd, Nl and No (UnicodeData.txt)", numeric),
        ("LOWERCASE", "Lowercase (DerivedCoreProperties.txt)", props["Lowercase"]),
        ("UPPERCASE", "Uppercase (DerivedCoreProperties.txt)", props["Uppercase"]),
        ("WHITE_SPACE", "White_Space (PropList.txt)", white),
    ]
    tables = []
    for name, doc, points in sets:
        packed = ranges(points)
        for c in range(LAST + 1):
            if in_ranges(packed, c) != (c in points):
                sys.exit(f"{name}: U+{c:04X} reads back wrong")
        tables.append((name, doc, packed))
    maps = []
    for name, doc, mapping in (
        ("TO_UPPERCASE", "Simple uppercase mappings (UnicodeData.txt field 12)", upper),
        ("TO_LOWERCASE", "Simple lowercase mappings (UnicodeData.txt field 13)", lower),
    ):
        runs = mapping_runs(mapping)
        if not check_runs(runs):
            sys.exit(f"{name}: runs overlap")
        for c in range(LAST + 1):
            if map_lookup(runs, c) != mapping.get(c, c):
                sys.exit(f"{name}: U+{c:04X} reads back wrong")
        maps.append((name, doc, runs))

    out = [
        "// GENERATED by tools/gen_unicode.py from the Unicode Character Database 17.0.0: edit that, not this file. The",
        "// tables of lib/core/unicode.cee (ADR 0368). A set is one u32 per range, its first code point << 11 | its length",
        "// less one; a case mapping is four u32s per run, [first, last, delta, stride].",
        "",
    ]
    for name, doc, packed in tables:
        emit_u32s(out, f"UNICODE_{name}", f"{doc}: {len(packed)} ranges.", packed)
    for name, doc, runs in maps:
        flat = [x for run in runs for x in run]
        emit_u32s(out, f"UNICODE_{name}", f"{doc}: {len(runs)} runs.", flat, per_line=8)
    path = os.path.join(ROOT, "lib", "core", "unicode_tables.cee")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    compiler = os.environ.get("CEESAFEC", os.path.join(ROOT, "out", "ceesafec"))
    subprocess.run([compiler, "fmt", path], check=True)
    for name, _, packed in tables:
        print(f"{name}: {len(packed)} ranges")
    for name, _, runs in maps:
        print(f"{name}: {len(runs)} runs")


if __name__ == "__main__":
    main()

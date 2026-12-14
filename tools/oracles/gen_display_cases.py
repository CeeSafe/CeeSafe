#!/usr/bin/env python3
"""Writes tests/reference/tests/corpus/run-pass/adr0350-format-cases.cee: ADR 0350's `format` holes on every built-in
type lib/core shows, each against Python's `format` with the same spec, which pads, aligns and rounds as ADR 0350 §2.2
says: width in characters, `0` after the sign, `.N` rounding the exact binary value half to even.

Where ADR 0350 differs from Python, the expectation is written from the rule, not from Python:
- a float with no precision is its shortest text as `Console.write` prints it (type-system.md §35.7, ECMAScript's
  Number::toString: `1e+21`, `1e-7`, `NaN`, `Infinity`, and `0` for negative zero), computed here from Python's
  shortest digits (`repr`, and for f32 the fewest digits that read back as the same f32);
- `Infinity` and `NaN` keep that text with a precision, where Python writes `inf` and `nan`;
- `bool` is the text `true` or `false`, where Python's `bool` is an integer;
- a `ByteString` is its UTF-8 with each ill-formed part as U+FFFD (Python's `decode("utf-8", "replace")`);
- an optional with no value is the text `null`.

usage: python3 tools/oracles/gen_display_cases.py   (formats with $CEESAFEC, default out/ceesafec)
"""

import math
import os
import struct
import subprocess

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "tests", "reference", "tests", "corpus", "run-pass", "adr0350-format-cases.cee")


def f64_literal(x):
    bits = struct.unpack("<Q", struct.pack("<d", x))[0]
    return f"f64.fromBits(0x{bits:016X})"


def f32_literal(x):
    bits = struct.unpack("<I", struct.pack("<f", x))[0]
    return f"f32.fromBits(0x{bits:08X})"


def ecma(digits, n):
    """ECMAScript's layout of 0.digits × 10^n (ECMA-262 Number::toString, §6.1.6.1.20)."""
    k = len(digits)
    if k <= n <= 21:
        return digits + "0" * (n - k)
    if 0 < n <= 21:
        return digits[:n] + "." + digits[n:]
    if -6 < n <= 0:
        return "0." + "0" * (-n) + digits
    e = n - 1
    sign = "+" if e >= 0 else "-"
    mantissa = digits if k == 1 else digits[0] + "." + digits[1:]
    return f"{mantissa}e{sign}{abs(e)}"


def split(text):
    """The digits and exponent n of a Python `%e`/repr text, as 0.digits × 10^n."""
    if "e" in text:
        mantissa, exponent = text.split("e")
        e = int(exponent)
    else:
        mantissa, e = text, 0
    if "." in mantissa:
        whole, fraction = mantissa.split(".")
    else:
        whole, fraction = mantissa, ""
    digits = (whole + fraction).lstrip("0")
    n = len(whole) + e - (len(whole + fraction) - len((whole + fraction).lstrip("0")))
    digits = digits.rstrip("0") or "0"
    return digits, n


def shortest(x, single):
    """§35.7's text of `x` (an f64, or the f32 it holds when `single`)."""
    if math.isnan(x):
        return "NaN"
    if math.isinf(x):
        return "Infinity" if x > 0 else "-Infinity"
    if x == 0:
        return "0"
    sign = "-" if x < 0 else ""
    x = abs(x)
    if single:
        x = struct.unpack("<f", struct.pack("<f", x))[0]  # the f32's own value, not the double it was written as
        target = struct.pack("<f", x)
        for p in range(1, 10):
            text = "%.*e" % (p - 1, x)
            try:
                if struct.pack("<f", float(text)) == target:
                    break
            except OverflowError:
                pass  # rounded past f32's largest
    else:
        text = repr(x)
    digits, n = split(text)
    return sign + ecma(digits, n)


def pad(text, width, align, fill, numeric):
    if len(text) >= width:
        return text
    room = width - len(text)
    if align == "":
        align = ">" if numeric else "<"
    if align == "<":
        return text + fill * room
    if align == ">":
        return fill * room + text
    return fill * (room // 2) + text + fill * (room - room // 2)


def zeros(text, width):
    """`0` after the sign, up to the width (Python's `=` alignment with `0`)."""
    if len(text) >= width:
        return text
    sign = "-" if text.startswith("-") else ""
    return sign + "0" * (width - len(text)) + text[len(sign):]


# usize stops at 2^32 - 1: the cases run on 32-bit targets too (linux32 in CI).
INTEGER_TYPES = [
    ("u8", 0, 255), ("u16", 0, 65535), ("u32", 0, 2**32 - 1), ("u64", 0, 2**64 - 1), ("usize", 0, 2**32 - 1),
    ("i8", -128, 127), ("i16", -32768, 32767), ("i32", -2**31, 2**31 - 1), ("i64", -2**63, 2**63 - 1),
]
INTEGER_SPECS = ["", "x", "X", "o", "b", "08", "08x", "<6", ">6", "^7", "*^9", "é>6", "3c", "<3c", "03c"]
FLOAT_SPECS = ["", ".0", ".1", ".2", ".3", ".17", "10.3", "<10", "^12.2", "010.2", "010", "*>9"]
F64_VALUES = [0.0, -0.0, 1.5, -1.5, 0.1, 1e21, 1e-7, 123456789.125, 2.5, 0.125, -1.005, 5e-324,
              1.7976931348623157e308, 1 / 3, float("nan"), float("inf"), float("-inf"), 100.0, 0.000001]
F32_VALUES = [0.1, 1 / 3, 3.4028234663852886e38, 1.401298464324817e-45, 16777216.0, -2.5]
TEXT_SPECS = ["", "8", "<8", ">8", "^8", "*^9", "é>6", "2"]
TEXTS = ["", "Zoë", "abc", "日本語"]


def integer_literal(typ, v):
    if v < 0:
        if typ == "i64" and v == -2**63:
            return "(-9223372036854775807i64 - 1)"
        return f"({v}{typ})"
    return f"{v}{typ}"


def integer_case(v, spec):
    if spec.endswith("c"):
        body = spec[:-1]
        if v not in (65, 233, 255):
            return None  # control characters, and values Python refuses (ADR 0350 shows U+FFFD: by hand)
        return format(v, spec)
    return format(v, spec)


def float_case(x, spec, single):
    width = 0
    align = ""
    fill = " "
    body = spec
    if body and body[0] in "<>^":
        align, body = body[0], body[1:]
    elif len(body) > 1 and body[1] in "<>^":
        fill, align, body = body[0], body[1], body[2:]
    zero = body.startswith("0") and len(body) > 1
    if zero:
        body = body[1:]
    precision = None
    if "." in body:
        w, p = body.split(".")
        precision = int(p)
    else:
        w = body
    width = int(w) if w else 0
    special = math.isnan(x) or math.isinf(x)
    if precision is None or special:
        text = shortest(x, single)
    else:
        value = struct.unpack("<f", struct.pack("<f", x))[0] if single else x
        text = format(value, f".{precision}f")
    if zero and align == "":
        return zeros(text, width)
    return pad(text, width, align, fill, True)


def text_case(t, spec):
    return format(t, spec)


def main():
    body = []
    lines = []

    def case(spec, value_expr, expected):
        hole = "{" + (":" + spec if spec else "") + "}"
        body.append(f'    Console.formatLine("[{hole}]", {value_expr});')
        lines.append(f"[{expected}]")

    for typ, low, high in INTEGER_TYPES:
        for v in sorted({low, high, 0, 1, 65 if high >= 65 else 1, 233 if high >= 233 else 1}):
            for spec in INTEGER_SPECS:
                expected = integer_case(v, spec)
                if expected is not None:
                    case(spec, integer_literal(typ, v), expected)
    for x in F64_VALUES:
        for spec in FLOAT_SPECS:
            case(spec, f64_literal(x), float_case(x, spec, False))
    for x in F32_VALUES:
        for spec in FLOAT_SPECS:
            case(spec, f32_literal(x), float_case(x, spec, True))
    for t in TEXTS:
        for spec in TEXT_SPECS:
            case(spec, '"' + t + '"', text_case(t, spec))
            body.append(f'    owned("{t}", "{spec}");')
            lines.append(f"[{text_case(t, spec)}]")
    for spec in ["", "6", ">6", "^7"]:
        case(spec, "true", pad("true", int(spec.lstrip("<>^") or 0), spec[:1] if spec[:1] in "<>^" else "", " ", False))
        case(spec, "false", pad("false", int(spec.lstrip("<>^") or 0), spec[:1] if spec[:1] in "<>^" else "", " ", False))
    raw = b"ab\xffc\xe2\x82"
    for spec in ["", "6", ">6", "*^8"]:
        body.append(f'    bytes("{spec}");')
        lines.append("[" + format(raw.decode("utf-8", "replace"), spec) + "]")
    for spec in ["", "5", "<5", "x"]:
        case(spec, "some", format(42, spec))
        # `null` is text: to the left unless the hole says otherwise.
        case(spec, "none", pad("null", int(spec.lstrip("<>^x") or 0), spec[:1] if spec[:1] in "<>^" else "", " ", False))
    for spec in ["", "6", ">6"]:
        case(spec, "someText", format("Zoë", spec))
        case(spec, "noText", format("null", spec))

    holes = {}
    owned_fn = """fn owned(text: StringView, spec: StringView) {
    var s = String.create();
    s.append(text)!;
    // The same holes on a String, chosen at run time: one call for each spec of TEXT_SPECS.
    if (spec == "") { Console.formatLine("[{}]", s); }
    else if (spec == "8") { Console.formatLine("[{:8}]", s); }
    else if (spec == "<8") { Console.formatLine("[{:<8}]", s); }
    else if (spec == ">8") { Console.formatLine("[{:>8}]", s); }
    else if (spec == "^8") { Console.formatLine("[{:^8}]", s); }
    else if (spec == "*^9") { Console.formatLine("[{:*^9}]", s); }
    else if (spec == "é>6") { Console.formatLine("[{:é>6}]", s); }
    else { Console.formatLine("[{:2}]", s); }
}

/// A ByteString of "ab", 0xFF, "c" and a cut-off "€" (E2 82): shown with replacements.
fn bytes(spec: StringView) {
    var b = ByteString.create();
    b.append("ab")!;
    b.appendByte(0xFF)!;
    b.append("c")!;
    b.appendByte(0xE2)!;
    b.appendByte(0x82)!;
    if (spec == "") { Console.formatLine("[{}]", b); }
    else if (spec == "6") { Console.formatLine("[{:6}]", b); }
    else if (spec == ">6") { Console.formatLine("[{:>6}]", b); }
    else { Console.formatLine("[{:*^8}]", b); }
}
"""
    # The cases in functions of 20 each: one function of a thousand calls takes the C compiler half a minute.
    parts = []
    calls = []
    for k in range(0, len(body), 20):
        name = f"part{k // 20}"
        lines_of = "\n".join(body[k:k + 20])
        parts.append(f"""fn {name}(some: u32?, none: u32?, someText: StringView?, noText: StringView?) {{
{lines_of}
}}
""")
        calls.append(f"    {name}(some, none, someText, noText);")
    source = f"""// Generated by tools/oracles/gen_display_cases.py; do not edit.
// ADR 0350: `format` holes on lib/core's Display types, against Python's `format` (see the generator for where the
// ADR's rule is written instead: shortest floats, Infinity and NaN, bool, ByteString, null).

{owned_fn}
{chr(10).join(parts)}
fn main() {{
    let some: u32? = Some(42);
    let none: u32? = null;
    let someText: StringView? = Some("Zoë");
    let noText: StringView? = null;
{chr(10).join(calls)}
}}
""" + "".join(f"// expect-stdout: {line}\n" for line in lines)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(source)
    formatter = os.environ.get("CEESAFEC", os.path.join(ROOT, "out", "ceesafec"))
    subprocess.run([formatter, "fmt", OUT], check=True)
    print(f"gen_display_cases: wrote {OUT} ({len(lines)} expected lines)")


if __name__ == "__main__":
    main()

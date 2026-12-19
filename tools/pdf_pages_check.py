#!/usr/bin/env python3
"""lib/std's PdfDocument (ADR 0418): a PDF's pages drawn by the system's renderer.

A PDF of two pages, 200 x 100 points, each with a red square in its top-left quarter (0..100 across, 50..100 up); the
second page has /Rotate 90, so it is shown 100 x 200 with the square in its top-right quarter. A program opens it,
reads the sizes, draws each page and prints a few pixels, which are checked: red where the square is, white where it
is not. It also checks the errors: a missing file and a text file are NotPdf, a page past the last NoPage, too many
pixels TooLarge. Where the system has no renderer (Linux, FreeBSD) the program must answer Unsupported.

usage: python3 tools/pdf_pages_check.py --ceesafec out/ceesafec
"""
import argparse
import os
import platform
import subprocess
import sys
import tempfile


def pdf_bytes():
    content = b"1 0 0 rg 0 50 100 50 re f\n"
    objects = [
        b"<< /Type /Catalog /Pages 2 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Contents 5 0 R >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Rotate 90 /Contents 5 0 R >>",
        b"<< /Length %d >>\nstream\n" % len(content) + content + b"endstream",
    ]
    out = bytearray(b"%PDF-1.4\n")
    offsets = []
    for i, body in enumerate(objects):
        offsets.append(len(out))
        out += b"%d 0 obj\n" % (i + 1) + body + b"\nendobj\n"
    xref = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objects) + 1)
    for o in offsets:
        out += b"%010d 00000 n \n" % o
    out += b"trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objects) + 1, xref)
    return bytes(out)


PROGRAM = """
fn pixel(pixels: borrow Vector<u32>, width: u32, x: u32, y: u32) -> StringView {
    let p = pixels[(y * width + x) as usize];
    let r = p & 0xFF;
    let g = (p >> 8) & 0xFF;
    let b = (p >> 16) & 0xFF;
    if (p >> 24 != 255) {
        return "clear";
    }
    if (r > 200 && g < 60 && b < 60) {
        return "red";
    }
    if (r > 230 && g > 230 && b > 230) {
        return "white";
    }
    return "other";
}

fn errorName(e: PdfError) -> StringView => match (e) {
    PdfError.Unsupported => "Unsupported",
    PdfError.NotPdf => "NotPdf",
    PdfError.NoPage => "NoPage",
    PdfError.TooLarge => "TooLarge",
    PdfError.Failed => "Failed",
};

fn say(parts: Slice<StringView>) {
    var line = String.create();
    for (part in parts) {
        line.append(part)!;
    }
    Console.writeLine(line.view());
}

fn number(n: i64) -> String {
    var s = String.create();
    s.appendNumber(n)!;
    return s;
}

fn main() {
    let path = String.from(Environment.variable("PDF_PAGES") ?? "")!;
    let pdf = match (PdfDocument.open(path.view())) {
        Ok(d) => d,
        Err(e) => {
            Console.writeLine(errorName(e));
            return;
        }
    };
    say(["pages ", number(truncate<i64>(pdf.pageCount())).view()][..]);
    for (i in 0..pdf.pageCount()) {
        let size = pdf.pageSize(i)!;
        let w = truncate<u32>(truncate<i64>(size.width * 2.0));
        let h = truncate<u32>(truncate<i64>(size.height * 2.0));
        say(["size ", number(truncate<i64>(i)).view(), " ", number(truncate<i64>(size.width)).view(), " ",
            number(truncate<i64>(size.height)).view()][..]);
        var pixels = Vector<u32>.create();
        for (k in 0..(w as usize * h as usize)) {
            pixels.push(0)!;
        }
        match (pdf.render(i, w, h, pixels.viewMut())) {
            Ok() => {}
            Err(e) => {
                say(["render ", number(truncate<i64>(i)).view(), " ", errorName(e)][..]);
                continue;
            }
        }
        // Each quarter's middle: top left, top right, bottom left, bottom right.
        say(["page ", number(truncate<i64>(i)).view(), " ", pixel(pixels, w, w / 4, h / 4), " ",
            pixel(pixels, w, w * 3 / 4, h / 4), " ", pixel(pixels, w, w / 4, h * 3 / 4), " ",
            pixel(pixels, w, w * 3 / 4, h * 3 / 4)][..]);
    }
    match (pdf.pageSize(2)) {
        Ok(_) => { Console.writeLine("past the end: a size"); }
        Err(e) => { say(["past the end: ", errorName(e)][..]); }
    }
    var few = Vector<u32>.create();
    few.push(0)!;
    match (pdf.render(0, 10, 10, few.viewMut())) {
        Ok() => { Console.writeLine("too few: drawn"); }
        Err(e) => { say(["too few: ", errorName(e)][..]); }
    }
    let text = String.from(Environment.variable("PDF_TEXT") ?? "")!;
    match (PdfDocument.open(text.view())) {
        Ok(_) => { Console.writeLine("text: opened"); }
        Err(e) => { say(["text: ", errorName(e)][..]); }
    }
    let missing = String.from(Environment.variable("PDF_MISSING") ?? "")!;
    match (PdfDocument.open(missing.view())) {
        Ok(_) => { Console.writeLine("missing: opened"); }
        Err(e) => { say(["missing: ", errorName(e)][..]); }
    }
}
"""

EXPECTED = [
    "pages 2",
    "size 0 200 100",
    "page 0 red white white white",
    "size 1 100 200",
    "page 1 white red white white",
    "past the end: NoPage",
    "too few: TooLarge",
    "text: NotPdf",
    "missing: NotPdf",
]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ceesafec", required=True)
    args = parser.parse_args()
    compiler = os.path.abspath(args.ceesafec)
    with tempfile.TemporaryDirectory(prefix="pdf-pages-") as work:
        pdf = os.path.join(work, "two pages.pdf")
        with open(pdf, "wb") as f:
            f.write(pdf_bytes())
        text = os.path.join(work, "note.txt")
        with open(text, "w") as f:
            f.write("not a PDF\n")
        source = os.path.join(work, "pages.cee")
        with open(source, "w") as f:
            f.write(PROGRAM)
        exe = os.path.join(work, "pages")
        built = subprocess.run([compiler, "build", source, "-o", exe], capture_output=True, text=True)
        if built.returncode != 0:
            print(built.stdout + built.stderr)
            print("pdf_pages_check: the program did not build")
            return 1
        env = dict(os.environ, PDF_PAGES=pdf, PDF_TEXT=text, PDF_MISSING=os.path.join(work, "none.pdf"))
        ran = subprocess.run([exe], capture_output=True, text=True, timeout=120, env=env)
        lines = ran.stdout.strip().splitlines()
        system = platform.system()
        if system in ("Darwin", "Windows"):
            expected = EXPECTED
        else:
            expected = ["Unsupported"]
        problems = 0
        for i, want in enumerate(expected):
            got = lines[i] if i < len(lines) else "(nothing)"
            if got != want:
                print(f"FAIL line {i + 1}: {got!r}, expected {want!r}")
                problems += 1
        if len(lines) != len(expected):
            print(f"FAIL {len(lines)} lines, expected {len(expected)}: {ran.stdout}{ran.stderr}")
            problems += 1
        # The interpreter has no renderer: PdfDocument.open is Unsupported there on every system.
        interp = subprocess.run([compiler, "run", "--interp", source], capture_output=True, text=True, timeout=300,
                                env=env)
        if interp.stdout.strip() != "Unsupported":
            print(f"FAIL the interpreter answered {interp.stdout.strip()!r}, expected 'Unsupported'{interp.stderr}")
            problems += 1
        print(f"pdf_pages_check: {system}, two pages (one turned), four errors and the interpreter: {problems} problems")
        return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

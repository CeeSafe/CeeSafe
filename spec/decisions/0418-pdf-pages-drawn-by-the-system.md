# ADR 0418 — A PDF's pages drawn by the system's own renderer: lib/std's `PdfDocument`

- Status: **Accepted** by the owner, 2026-12-18 ("Yes, I accept ADR 0418"); **implemented** in PR #25 and released in
  ceesafec 0.95.111. Asked for by MobilePOS ("I also want a PDF viewer in the app"; the owner chose the pages drawn on
  the phone over pictures drawn by the server or the system's viewer app).
- Scope: lib/std (a new `PdfDocument`, beside `FileDialog.printFile`, ADR 0178), the window runtime (one renderer per
  system), the runtime's Android dex (one helper class), the guide. No change to the language. CeeUI's viewer control,
  which shows the pages this draws, is CeeUI's own work and not decided here.

## 1. Context

An app makes a report as a PDF (CeeSafeReporting) and can share it (`ShareSheet`) or print it (ADR 0178), but it
cannot show it: CeeSafe has no way to turn a PDF's page into pixels. Every system the apps run on has a PDF renderer
of its own: Android's `android.graphics.pdf.PdfRenderer` (API 21), CoreGraphics' `CGPDFDocument` on iOS and macOS,
and `Windows.Data.Pdf`, which the runtime already uses to print on Windows (ADR 0178 §6).

## 2. Decision

1. **`PdfDocument`** in lib/std:
   - `PdfDocument.open(path: StringView) -> Result<PdfDocument, PdfError>`: the PDF at `path`, read by the system.
   - `pageCount(borrow this) -> usize`.
   - `pageSize(borrow this, index: usize) -> Result<PdfPageSize, PdfError>`: the page's width and height in points
     (1/72 inch), as it is shown: its crop box, turned by its rotation.
   - `render(borrow this, index: usize, width: u32, height: u32, pixels: SliceMut<u32>) -> Result<void, PdfError>`:
     the page scaled to fill `width` × `height` pixels on white, row by row from the top, each pixel `0xAABBGGRR`
     (bytes R, G, B, A in memory, alpha 255): what CeeUI's `Raster.imagePixelsMut` takes. `pixels` holds at least
     `width × height`.
   - Dropped, it closes the document.
   - `PdfError { Unsupported, NotPdf, NoPage, TooLarge, Failed }`: no renderer on this system (Linux, FreeBSD, the
     interpreter, a freestanding build); a file the system cannot read as a PDF (or none, or a password-protected one);
     an index past the last page; `width × height` past 16 777 216 pixels or `pixels` too short; the system's renderer
     failed.
2. **It needs no window** and may run on any thread: an app draws pages off its UI thread (`Async.blocking`), since a
   page takes tens of milliseconds. One `PdfDocument` is used by one thread at a time (it is not `Sync`); the runtime
   serializes what the system requires (Android's `PdfRenderer` opens one page at a time).
3. **Per system.**
   - **Android:** a helper class in the runtime's dex, `org.ceesafe.window.PdfPages`, over `PdfRenderer` and a
     `ParcelFileDescriptor`: a page is rendered to an ARGB_8888 `Bitmap` filled white first, then copied out as RGBA.
     The runtime attaches the calling thread to the VM for the call when it is not attached.
   - **iOS and macOS:** CoreGraphics, already loaded by the window runtime (dlopen): `CGPDFDocumentCreateWithURL`, the
     page's crop box and rotation (`CGPDFPageGetDrawingTransform`), drawn with `CGContextDrawPDFPage` into an RGBA
     bitmap context filled white. No PDFKit.
   - **Windows:** the renderer ADR 0178 §6 prints with (`Windows.Data.Pdf`'s `PdfDocument`, a page rendered to a BMP
     stream at the size asked), its pixels turned to RGBA.
   - **Linux and FreeBSD:** `Unsupported` (no renderer every system has; deferred, as ADR 0178's printing).
4. **A scripted window's tests** need no script: `PdfDocument` reads a real file. `tools/pdf_pages_check.py` renders a
   fixture of two pages (one turned) on the systems that have a renderer and checks known pixels.

## 3. Options not taken

- **Pages drawn by the server as pictures** (CeeSafeReporting's image export): only for reports the server made, and
  only online. The owner chose the system's renderer.
- **The system's viewer app** (`Launcher.openFile`): it leaves the app.
- **A PDF renderer written in CeeSafe:** a PDF's fonts, images and graphics need years of work to draw correctly;
  each system's renderer is already there and correct.
- **PDFKit on Apple systems:** CoreGraphics draws the same pages and is already loaded; PDFKit adds a framework for
  nothing a page's pixels need.

## 4. Consequences

- Linux and FreeBSD apps cannot show a PDF until a renderer is chosen for them.
- What the systems draw may differ in anti-aliasing and font hinting: tests compare pixels away from glyph edges.

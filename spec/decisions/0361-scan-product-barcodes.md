# ADR 0361 — The code scanner reads product barcodes

- Status: **Accepted** by the owner, 2026-12-16: asked for MobilePOS (a phone app that reads an item's barcode and
  shows its balance), "extend CeeSafe" was chosen over an app that only types barcodes, with the symbologies EAN-13,
  EAN-8, UPC, Code 128 and Code 39; iOS by asking the system for them, Android by a decoder written in CeeSafe.
- Scope: `lib/std/window.cee` (`ScanCodes`, `CodeScanner.openFor`), `runtime/hosted/ceesafe_rt_window.c`
  (`ceesafe_scanner_open`'s arguments), `runtime/android/org/ceesafe/window/Scanner.java`, type-system.md §26.13,
  `spec/api/std.md`, `tools/window_check.py`. The decoder is CeeSafeLibs' `barcode` (new). No change to the language.

## 1. Context

1. `CodeScanner` (ADR 0274) reads QR codes only: iOS is asked for `AVMetadataObjectTypeQRCode` alone, and the bar over
   the camera says "Scan the QR code", in English, whatever the app's language.
2. A shop's items carry line barcodes. The 12 550 barcodes of the ERP database MobilePOS is for are mostly 13 and 12
   digits (EAN-13, UPC-A), then 14, 8 and 7 digits, and short ones of the shop's own printing.
3. AVFoundation reads these too, when asked. Android's frames are the program's to read, as with QR codes.

## 2. Decision

```
var scanner = CodeScanner.openFor(mut window, ScanCodes.Barcodes, "Scan the item")?;
```

1. **`ScanCodes`**: `Qr`, `Barcodes` (the line barcodes: EAN-13 with UPC-A, EAN-8, UPC-E, Code 128, Code 39 and
   ITF-14, the code on cartons, which is where the 14 digits are from) or `All`.
2. **`CodeScanner.openFor(window, codes, title)`**: as `open`, for those codes and with the program's own title, which
   may be in any language; an empty title shows none. `open(window)` stays what it was: `Qr`, "Scan the QR code".
3. `poll`, `code`, `luminance` and the rest are unchanged. The text of a UPC-A code is its EAN-13 form, 13 digits with
   a 0 first: so AVFoundation gives it, and so does `barcode`. A UPC-E code is its 8 digits as printed.
4. Where `codes` is not `Qr`:
   - The viewfinder is a wide one, 84 % of the screen's shorter side by 42 %.
   - iOS reads only what is near the viewfinder (`rectOfInterest`), as a shelf has many barcodes. A QR code is read
     anywhere in the picture, as before.
   - Android's frames are the size nearest 1280 by 720 in place of 640 by 480: an EAN-13's 95 modules over 70 % of an
     upright phone's picture are 3.5 pixels each at 640 by 480, and 5.3 at 1280 by 720.
5. A type the device does not offer (`availableMetadataObjectTypes`) is left out: asking for one raises an
   exception. If none is left, `Unsupported`.

## 3. Consequences

- MobilePOS scans an item on an iPhone with the system's own reader, and on Android with CeeSafe's, without Play
  services.
- The frames on Android are 3 times as large with barcodes: 0.9 MB, copied twice for each frame the program takes.
  `barcode` reads lines of it, not all of it.

## 4. Options not taken

- **Every code in `open`**: Marivil's scan of a safety number would stop at a barcode in the picture, and the title
  would be wrong.
- **A set of single symbologies**: an app knows that it wants products, seldom which symbology. A read barcode's kind
  can be added when a program needs it.
- **Google's code scanner** for Android: as in ADR 0274 §4.

## 5. Tests

- `tools/window_check.py`: `openFor` from a scripted window, as `open`.
- CeeSafeLibs' `barcode`: codes drawn and read back, turned, blurred, shaded and noisy, and pictures without a code.
- MobilePOS on an iPhone and on an Android phone.

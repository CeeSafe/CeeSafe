# ADR 0283 — Desktop control: a shared desktop's picture, input, clipboard and permissions

- Status: **Accepted** 2026-11-30. The owner asked for Cee Support's Mac capture tool, Swift, to be CeeSafe, and chose
  lib/std over an Objective-C file in the app, for macOS and Windows both ("CeeSafe lib/std ADR").
- Scope: lib/std (`lib/std/desktop.cee`: `DesktopAccess`, `DesktopPicture`, `DesktopSize`, `DesktopInput`,
  `SystemClipboard`), `runtime/hosted/ceesafe_rt_window.c` (`ceesafe_desktop_*`), the C backend (`ceesafe_desktop_`
  links the window runtime), type-system.md §26.13.

## 1. Context

A desktop-sharing tool captures the screen, posts the helper's pointer and keys, moves clipboard text and files, and
needs the system's permissions for these. Cee Support's capture tools did that in Swift (macOS) and C# (Windows);
its Windows tool, ported to CeeSafe, called Win32 through `extern "C"`. macOS's are Objective-C (ScreenCaptureKit,
NSPasteboard), which a CeeSafe program cannot call: `objc_msgSend` needs a declaration per signature, and a second
declaration of one C symbol may differ only in its effects (ADR 0181). CeeSafe's runtime already reaches them
(`Window`, `CallVideo`).

## 2. Decision

```ceesafe
if (!DesktopAccess.screen()) { DesktopAccess.ask(); }
let size = DesktopPicture.capture(1280, mut pixels)?;      // BGR rows, the longer side at most 1280
var input = DesktopInput.start()?;                          // Resources without the permission
input.pointer(32768, 32768, 1);                             // the left button pressed mid-screen
input.key(WindowKey.Character('v'), 8);                     // command-V
var board = SystemClipboard.open()?;
if (board.changes() != seen) { let text = board.text(); let files = board.files(); }
board.setFile("C:\\Users\\me\\AppData\\Local\\Temp\\x\\a.txt")?;
```

- **macOS**: the permissions from CoreGraphics (`CGPreflightScreenCaptureAccess`, `CGRequestScreenCaptureAccess`)
  and the accessibility API (`AXIsProcessTrusted`, `AXIsProcessTrustedWithOptions` with the prompt); the picture from
  `SCScreenshotManager` (macOS 14) with the main display's filter, found once and kept, and a configuration of the
  picture's size, its image drawn into RGBX rows and turned into BGR; input as CGEvents posted to the HID tap (mouse
  down, up, dragged and moved; line scrolls; `CGEventKeyboardSetUnicodeString` for text; key codes of a US layout,
  with the modifiers' flags); the clipboard through NSPasteboard's general board (`changeCount`, its string unless it
  holds file URLs, file URLs read with `NSPasteboardURLReadingFileURLsOnlyKey`, `writeObjects:` of one NSURL).
- **Windows**: the permissions are the desktop's being signed-in and visible (`WSF_VISIBLE`, as .NET's
  `UserInteractive`); the picture from GDI (`StretchBlt` with `HALFTONE`, `GetDIBits` at 24 bits); input through
  `SendInput` (absolute moves, button changes, wheel lines × 120, `KEYEVENTF_UNICODE` for text, virtual keys with the
  extended flag for the navigation keys); the clipboard through a message-only window of the runtime's that owns what
  is put on it, its messages handled at each call, opened with ten tries 20 ms apart: `GetClipboardSequenceNumber`,
  `CF_UNICODETEXT` unless `CF_HDROP` is there, `DragQueryFileW` (shell32.dll, found at first use), `CF_HDROP` with
  the preferred drop effect copy for `setFile`.
- Keys are lib/std's `WindowKey`, so a program names them the same way on both systems; the runtime maps them.
- **The C backend** links the window runtime for any `ceesafe_desktop_` call, for ADR 0282's `DesktopSound` too,
  which 0.95.32 linked only beside `CallAudio` (fixed there).
- Elsewhere: `Unsupported`, and `DesktopAccess`'s answers false.

## 3. Alternatives

- **An Objective-C file in the app** (as Cee Support's helper keeps C for OpenSSL): it works, for one program; the
  owner chose lib/std, which other programs and the Windows tool share.
- **Each tool calling its system directly** where it can (Windows' Win32 is C): the Mac tool cannot, and two copies
  of the same protocol diverge.

## 4. Questions

- None open.

## 5. Testing

- 2026-11-30, a program using all of it (the picture written as a JPEG, a clipboard text round trip that puts back
  what was there, input started without posting): macOS 27 arm64: both permissions, a 1280 × 800 picture, upright and
  in its colours; the text round trip, its changes counted.
- Cee Support Capture, one CeeSafe program for both systems on this API:
  - macOS: `check` ok; `serve` CONTROL and JPEG frames; the clipboard's text set, its own change not reported,
    another program's copy reported.
  - Windows 11 x64 (gcc), in the signed-in session: `check` ok; three frames; text set and read back; a staged file
    put on the clipboard as Explorer copies one (`Get-Clipboard -Format FileDropList` lists it); `discard` clears it.
- The window runtime compiles with clang `-Wall -Wextra -Wcast-qual -Werror` (macOS) and gcc `-Wall -Wextra -Werror`
  (Windows x64).

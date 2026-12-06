# ADR 0320 — Frameless windows

- Status: **Accepted** by the owner, 2026-12-06 ("Yes, I approve ADR 0320"), §5's defaults; implemented the same day
  (§7). Raised by CeeVM: Coherence shows each of a Windows guest's windows as a Mac window
  of its own, and the guest's window brings its own title bar and buttons; the owner, seeing the Mac's buttons over
  the guest's, asked for one set only, the guest's (2026-12-06). `WindowStyle` has the system's title bar, the
  program's (ADR 0206: the system's buttons stay), and a panel (ADR 0293: no frame, but it never takes the keyboard,
  is not in the Dock or the window switcher, and floats above other programs' windows). None is a plain window
  without a frame.
- Scope: `lib/std/window.cee`, `runtime/hosted/ceesafe_rt_window.c`, type-system.md §26.13, `spec/api/std.md`
  (generated), `tools/window_check.py`, the corpus. No language, emitter or interpreter change.

## 1. Context

- **What the program draws.** A program that draws its whole window, title bar and buttons included (a guest's
  window, a game, a kiosk, a splash screen with its own close button), wants the system to draw nothing around it,
  and still to be an ordinary window: it takes the keyboard when clicked, it is in the Dock's or the taskbar's list
  and the window switcher, other programs' windows go above it.
- **The systems.**
  - macOS: an `NSWindow` with `NSWindowStyleMaskBorderless` has no title bar and no buttons; such a window refuses to
    become the key window (it takes no keys) unless its class answers `canBecomeKeyWindow` with YES, and
    `canBecomeMainWindow` likewise. A borderless window keeps its shadow (`setHasShadow:`).
  - Windows: a `WS_POPUP` window without `WS_CAPTION` or `WS_THICKFRAME` has no frame; with `WS_EX_APPWINDOW` it is in
    the taskbar; it takes the keyboard when activated as any window does.
  - X11: `_MOTIF_WM_HINTS` with no decorations asks the window manager for none (GNOME, KDE, Xfce honour it).
  - Wayland: libdecor draws the frame the compositor does not (ADR 0205); without it there is none.

## 2. Decision

- **`WindowStyle.Frameless`**: a window without a title bar, a frame or the system's buttons, which is otherwise an
  ordinary window: it becomes the active window and takes the keyboard when clicked or shown, it is in the Dock's
  window list, the taskbar and the window switcher, and other windows go above it. The person cannot move or resize
  it (nothing to hold): the program places and sizes it with `setFrame` (ADR 0293), and closes it by dropping it. It
  opens centred on the screen, as `System`'s window does. Everything else (events, `present`, `setVisible`, drops
  and drags) is as for any window.
- **macOS**: a borderless `NSWindow` of the runtime's class `CeeSafeFramelessWindow` (an `NSWindow` subclass added
  with `class_addMethod`, as the runtime's view and delegate classes are) whose `canBecomeKeyWindow` and
  `canBecomeMainWindow` answer YES; with a shadow; activated when shown, as `System`'s window is.
- **Windows**: `WS_POPUP | WS_CLIPCHILDREN`, `WS_EX_APPWINDOW`.
- **X11**: `_MOTIF_WM_HINTS` flags 2 (decorations), decorations 0.
- **Wayland**: no libdecor frame for it.
- The scripted window and the interpreter take it as `System`.

## 3. Alternatives considered

- **Hiding the system's buttons of the program's title bar** (`ProgramTitleBar` with an option): the window would
  still be titled (on macOS a full-size content view under a transparent bar) and the system would still move it by
  its top strip, while the program's own picture there (the guest's title bar) wants the presses.
- **A panel that takes the keyboard**: a panel floats above other programs' windows and is out of the switcher, which
  an ordinary window must not be.

## 4. Consequences

- New `WindowStyle` variant `Frameless`: an exhaustive `match` over `WindowStyle` in a program gains a case (the
  enum is matched in programs rarely; lib/std's own matches are updated).
- CeeVM's Coherence opens a guest's windows with a caption as `Frameless`: one set of buttons, the guest's.

## 5. Questions for the owner

1. **One style** (`Frameless`), placed and sized by the program only, not movable by the person.
2. **Opens centred**, then the program places it.

## 6. Testing

- `tools/window_check.py --display` on macOS: a frameless window opens, is the key window after a click, takes keys,
  has no title bar (its frame equals its content), is in the window list; `setFrame` places it.
- The corpus: `check-pass` of the style's use.
- CeeVM on the owner's Mac: Coherence's Notepad without the Mac's buttons, typing into it.

## 7. Implementation and evidence (2026-12-06)

- `lib/std/window.cee`: `WindowStyle.Frameless` (style 3 above the surface's number).
- `runtime/hosted/ceesafe_rt_window.c`: `frameless` in the window's record; macOS `CeeSafeFramelessWindow` and a
  borderless style mask with a shadow; Windows `WS_POPUP | WS_CLIPCHILDREN` with `WS_EX_APPWINDOW`; X11 the Motif
  hints; Wayland no libdecor frame. The runtime compiles warning-free for macOS, Linux and Windows.
- `tests/reference/tests/corpus/check-pass/window-frameless.cee`.
- On the owner's Mac, CeeVM's Coherence opened Windows 11's Notepad as a frameless window: Windows' own title bar and
  buttons only, typing into it after a click, moved by its own title bar (the owner, 2026-12-06).

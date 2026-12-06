# ADR 0321 — A window without the pointer

- Status: **Accepted** by the owner, 2026-12-06 ("Yes, I approve ADR 0321"), §4's default; implemented the same day
  (§6). Raised by CeeVM: a guest (Windows, in CeeVM's own window or in Coherence's) draws
  its own pointer into its screen, and the Mac's arrow was drawn over it, so the owner saw two pointers (2026-12-06).
  `WindowCursor` has the system's shapes but no "none".
- Scope: `lib/std/window.cee`, `runtime/hosted/ceesafe_rt_window.c` (the cursor code of each backend), type-system.md
  §26.13, `spec/api/std.md` (generated), the corpus. No language, emitter or interpreter change.

## 1. Context

- A program that draws the pointer itself (a virtual machine's guest, a game, a drawing program's brush outline)
  wants the system's pointer gone while it is over its window, and back when it leaves.
- **The systems.** macOS: an `NSCursor` made of a transparent image (`initWithImage:hotSpot:`), set where the
  runtime sets its other cursors (the window's cursor rectangle, and at each move inside it); `[NSCursor hide]` hides
  it everywhere, not per window, so it is not used. Windows: `SetCursor(NULL)` at `WM_SETCURSOR` in the client area.
  X11: a cursor of a 1×1 pixmap whose mask is clear (`XCreatePixmapCursor`). Wayland: `wl_pointer.set_cursor` with a
  null surface.

## 2. Decision

- **`WindowCursor.Hidden`**: while the pointer is over the window's content, no pointer is shown; outside it, and
  over the title bar and frame, the system's as before. `setCursor(WindowCursor.Hidden)` sets it as any shape.
- Backends as §1 says; the scripted window records it as any shape.

## 3. Consequences

- New `WindowCursor` variant `Hidden` (an exhaustive `match` over `WindowCursor` gains a case).
- CeeVM hides the Mac's pointer over a guest's picture, in its window and in Coherence's.

## 4. Questions for the owner

1. **Hidden only over the content**, the system's pointer back over the frame and outside.

## 5. Testing

- The corpus: a `check-pass` of its use; `tools/window_check.py` scripted: the shape recorded.
- CeeVM on the owner's Mac: one pointer (the guest's) over Notepad in Coherence and over the VM's window.

## 6. Implementation and evidence (2026-12-06)

- `lib/std/window.cee`: `WindowCursor.Hidden` (7).
- `runtime/hosted/ceesafe_rt_window.c`: macOS a transparent `NSCursor` made once; Windows `SetCursor(NULL)` at
  `WM_SETCURSOR`; X11 a pixmap cursor made once (`XCreatePixmap`, `XCreatePixmapCursor`); Wayland `set_cursor` with
  no surface. Warning-free for macOS, Linux and Windows.
- `tests/reference/tests/corpus/check-pass/window-hidden-cursor.cee`.
- CeeVM on the owner's Mac: one pointer, the guest's, over Notepad in Coherence (the owner confirmed, 2026-12-06).

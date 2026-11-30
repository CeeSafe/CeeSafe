# ADR 0286 — Linux desktop control through the desktop's portals

- Status: **Accepted** 2026-11-30. The owner asked for Cee Support's "Get support" on Linux (a Fedora client offered
  only "Give support") and chose to go ahead with an ADR for it.
- Scope: `runtime/hosted/ceesafe_rt_window.c` (`ceesafe_desktop_*` on Linux), lib/std's documentation of
  `DesktopAccess`, `DesktopPicture`, `DesktopInput` and `SystemClipboard` (`lib/std/desktop.cee`), type-system.md
  §26.13. ADR 0283's API is unchanged.

## 1. Context

ADR 0283 gave lib/std the desktop control a remote-support tool needs, on macOS and Windows; Linux answered
`Unsupported`. On a Wayland desktop no program may read the screen or post input by itself: the compositor offers
them through xdg-desktop-portal, whose ScreenCast and RemoteDesktop interfaces ask the user, then hand over a PipeWire
stream of the screen and accept input calls. X11 desktops have the same portals. GNOME (Fedora's desktop) implements
both; KDE does too.

## 2. Decision

The same calls as on the other systems, through one portal session per process:

- **The session.** The first `DesktopPicture.capture` or `DesktopInput.start` connects to the session bus (the
  runtime's libdbus loader, AT-SPI's), creates a RemoteDesktop session, selects the keyboard and pointer with
  `persist_mode` 2 (until revoked), selects one monitor's screen cast with the cursor drawn in, and starts it. The
  desktop shows its dialog then; the call waits two minutes for the user's answer. Each request's `Response` signal
  is matched before any request is made.
- **Asking once.** The restore token the desktop gives back is kept in
  `$XDG_STATE_HOME/ceesafe/desktop-<program>.token` (`~/.local/state/ceesafe/…` without the variable, mode 0600) and
  offered at the next start, so a later process of the same program starts without the dialog while the user's
  choice stands; each start replaces the token, as the portal requires.
- **The picture.** The screen cast's PipeWire remote (`OpenPipeWireRemote`) is read with libpipewire-0.3, loaded
  with `dlopen` like libdbus, its few structs declared in the runtime, so building needs no headers. The stream asks
  for raw video in a 4-byte RGB layout (BGRx first) at any size; mapped shared-memory buffers; a thread loop keeps the
  latest frame. `capture` waits up to 5 s for the first, then averages the frame down to the asked size and writes
  BGR rows. A stream that ends (the user stopped sharing) makes `capture` `Resources`.
- **Input.** `pointer` is `NotifyPointerMotionAbsolute` on the stream, in the stream's size the portal reported,
  then `NotifyPointerButton` (evdev's `BTN_LEFT`, `BTN_RIGHT`, `BTN_MIDDLE`) for each changed button; `scroll` is
  `NotifyPointerAxisDiscrete` (the portal's steps are positive down, lib/std's lines positive up); `text` is the code
  point's keysym (Latin-1's are the code point, the rest `0x01000000` plus it) pressed and released; `key` is the
  named key's keysym, a `Character` as the US key's lower-case keysym, with the modifiers' keysyms (Shift, Control,
  Alt, Super) around it. Keysyms, not key codes, so the desktop types them with its own layout.
- **Access.** `DesktopAccess.screen()` and `input()` are true where there are a session bus and PipeWire (the
  desktop asks the user itself at the start); `ask()` does nothing.
- **The clipboard** stays `Unsupported`: Wayland gives the clipboard to a focused window only.

## 3. Alternatives

- **GNOME's own D-Bus APIs** (`org.gnome.Mutter.ScreenCast`, `RemoteDesktop`): no dialog, but GNOME only, and the
  user would never be asked; the portals are the desktop-neutral, user-approved way.
- **The Screenshot portal** for pictures: one PNG file per picture, too slow for a remote desktop's frames.
- **X11's XGetImage and XTEST**: not on Wayland, where Fedora's sessions are.
- **The portals' Clipboard interface** (with a RemoteDesktop session): newer than the desktops this targets; left
  for a later ADR.

## 4. Questions

- The clipboard on Linux (§3's last alternative), and call audio (ADR 0277, 0281), which Linux lacks too.

## 5. Testing

- 2026-11-30, Fedora 45 (GNOME 51, xdg-desktop-portal 1.22, PipeWire 1.6) in a VM, Wayland session:
  - The window runtime compiles with gcc and clang, `-std=c11 -Wall -Wextra -Wcast-qual -Werror`, at -O0 and -O2;
    macOS's clang too.
  - Cee Support Capture (`check`, `serve`) through Cee Support: the owner shared the Fedora desktop with a helper on
    another computer. GNOME asked once; the screen came as 1024×768 BGRx; the helper's pointer, keys and scrolling
    (its direction too) worked. The restore token was written.
  - Without the user's answer the start gives up after two minutes; the picture is then `Resources` and the input
    does not start (Cee Support's tool says `VIEW`).

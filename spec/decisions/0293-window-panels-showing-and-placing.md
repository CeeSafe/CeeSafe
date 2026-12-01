# ADR 0293 — Panels, and showing, hiding and placing windows

- Status: **Accepted** 2026-12-01. The owner asked for Cee Support's session panel: "when connected we need to hide
  main window and show connected notification with animation", like TeamViewer's corner panel, "When clicked it will
  show only the arrow mark"; on Linux, the owner chose a best effort where GNOME's Wayland cannot place a window.
- Scope: `lib/std/window.cee` (`WindowStyle.Panel`, `Window.setVisible`, `workArea`, `setFrame`),
  `runtime/hosted/ceesafe_rt_window.c` (macOS, Windows, X11, Wayland), type-system.md §26.13.

## 1. Context

A program whose work goes on in the background (a support session, a recording, a call) shows a small window that
stays above the others in a corner of the screen, while its main window gets out of the way. lib/std could open
windows only with a frame, in the system's place and order, and could not hide one or move it: the program had a
main window it could minimize at most, and no corner to put anything in.

## 2. Decision

- **`WindowStyle.Panel`** for `Window.openStyled`: a window without a frame or a title bar that the person neither
  moves nor resizes, kept above other programs' windows, left out of the taskbar, the Dock and the window switcher,
  and not taking the keyboard when it is shown or clicked (its first click acts). It opens 16 points in from the work
  area's bottom right.
  - macOS: an `NSPanel`, borderless and non-activating (`NSWindowStyleMaskNonactivatingPanel`), a floating panel at
    `NSFloatingWindowLevel`, not hidden when the application is inactive, on every Space and beside full-screen
    windows, out of the window cycle; transparent with 10-point round corners and a shadow; shown by
    `orderFrontRegardless`. The content view accepts the first mouse for a panel's window only.
  - Windows: `WS_POPUP` with `WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE`, shown by `SW_SHOWNOACTIVATE`,
    with DWM's round corner preference (Windows 11; square before).
  - X11: `_MOTIF_WM_HINTS` without decorations, `_NET_WM_WINDOW_TYPE_UTILITY`, `_NET_WM_STATE` above, sticky and out
    of the taskbar and pager, `WM_HINTS` taking no input, and `WM_NORMAL_HINTS` with the place and fixed size.
  - Wayland: an X11 window through Xwayland when there is one (`DISPLAY` set), as above: xdg-shell lets no client
    place or stack a toplevel (GNOME centres it among the other windows), and wlr-layer-shell, which would, GNOME has
    not. The process's other windows stay Wayland's; each window is pumped and waited for on its own connection, and
    `waitAny` watches the Wayland connection and up to eight X11 panels' together. Without Xwayland, or if the X11
    window cannot be opened, the panel is an `xdg_toplevel` with neither libdecor's frame nor the compositor's
    decorations, its least and greatest sizes its own, which the compositor places.
- **`w.setVisible(visible: bool)`**: hidden, a window stays open but is not on the screen, in the taskbar or the
  Dock's window list, and has no events; shown, it comes to the front (a panel without the keyboard, any other window
  activated) and has a `Resized` at its size so that the program draws it. macOS `orderOut:` and
  `makeKeyAndOrderFront:`; Windows `ShowWindow`; X11 `XUnmapWindow` and `XMapWindow`; Wayland a null buffer, which
  unmaps the toplevel (libdecor's frame with it), then a commit without one, which xdg-shell takes as the initial
  commit again: the compositor's configure comes, and the program's next frame maps the window. While hidden or
  unconfigured, a Wayland window's frames are not attached.
- **`w.workArea() -> WindowArea`**: the work area of the window's screen in points from the desktop's top left,
  without the menu bar, the Dock or the taskbar: AppKit's `visibleFrame` (y turned to go down from the top of the
  screen with the menu bar), the monitor's `rcWork` over its scale, `_NET_WORKAREA` of `_NET_CURRENT_DESKTOP`. All 0
  on Wayland, in script runs, on iOS and Android.
- **`w.setFrame(area: WindowArea) -> bool`**: the window's content placed at `area` in those points and made that
  size, as a resize by the person would (a `Resized`). True when placed. macOS `frameRectForContentRect:` and
  `setFrame:display:`; Windows `AdjustWindowRectEx` (a program's title bar keeping no caption) and `SetWindowPos`
  without activating or reordering; X11 `WM_NORMAL_HINTS` (StaticGravity: the place is the content's) and
  `XMoveResizeWindow`. On Wayland the size alone, for a window without libdecor's frame, and false; script runs take
  the size and say false; iOS and Android take nothing. Calling it once a frame animates the window.

## 3. Alternatives

- **One call that slides a panel in and out** (the runtime animating): the program's own animation is a loop it
  already has, and the panel's content (what slides, what stays) is the program's.
- **Moving a panel partly off the screen** to hide it, instead of resizing it: with a second monitor beyond that
  edge, the hidden part shows there.
- **A notification** (Notification Center, toast, libnotify): it goes away by itself and cannot hold the session's
  controls.
- **Minimizing the main window** instead of hiding it: it stays in the taskbar and the Dock, and the person brings
  it back where the program cannot help them.
- **wlr-layer-shell on Wayland**: KDE's and wlroots' compositors have it; GNOME, where Cee Support's people are, does
  not. It can follow.

## 4. Questions

- A Wayland session without Xwayland (rare now; GNOME starts it on demand) has a panel GNOME places. wlr-layer-shell
  could give KDE's and wlroots' compositors a native one.

## 5. Testing

- 2026-12-01, macOS 27 (arm64): a probe opened a window and a 300 by 120 panel: the panel came up in the work area's
  bottom right (work area 0, 30, 1440, 805) with round corners above the Dock; `setFrame` true; the main window hid
  and came back; the panel's width animated from 300 to 40 and back once a frame, a screenshot at 40 points showing
  it at the screen's edge. Cee Support's session panel (its trial with a stand-in relay client): it slid in when the
  session opened with the main window hidden; its tab, clicked through System Events, slid it out to the tab alone
  and back; Open showed the main window; End closed the panel and showed the main window.
- 2026-12-01, the owner's session between the Fedora PC and the Mac: the Mac's panel in its corner, Fedora's (a
  Wayland toplevel then) in the centre of the screen, as GNOME places it; hence the X11 panel on Wayland.
  With it, the owner's next session had Fedora's panel in its corner too ("Perfect! Now it's rightly placed on
  Fedora too").
- The window runtime compiles with gcc and clang, `-std=c11 -Wall -Wextra -Wcast-qual -Werror`, at -O0 and -O2 on
  Fedora 45, and macOS's clang.

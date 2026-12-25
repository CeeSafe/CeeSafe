# ADR 0445 — `Window.setDarkMode`: Android's bars over a program's content

- Status: **Accepted** by the owner, 2026-12-25 ("Go ahead", asked whether to accept it and merge it). Implemented the same day.
- Scope: `lib/std/window.cee` (`Window.setDarkMode`), `runtime/hosted/ceesafe_rt_window.c`
  (`ceesafe_window_set_dark_mode`), type-system.md §26.13, `spec/api/std.md`.

## 1. Context

- On a phone the system draws its status bar (the clock, the battery) and its navigation bar over the program's content.
  Android draws their icons light unless the activity says that its content is light. `ceeui-pack` can say so once, in
  the activity's theme, from the launch screen's colour. A program with a theme of its own changes it while it runs: a
  CeeUI app in its light theme had white icons on a near-white page (a Moto g35 with Android 15, 2026-12-25).
- iOS chooses the icons by what is under them: in the iPhone 17 Pro simulator they were right in both of the system's
  themes by both of the app's, without any of this.
- A program cannot do this itself. Android's views may be used only on the activity's thread, which the runtime alone
  reaches (`ui_pipe`, ADR 0157).

## 2. Decision

```
window.setDarkMode(true);    // the content is dark: light icons over it
window.setDarkMode(false);   // the content is light: dark icons
```

- **Android**: the icons of the status and the navigation bar. From Android 11 by
  `WindowInsetsController.setSystemBarsAppearance`; the older `SYSTEM_UI_FLAG_LIGHT_STATUS_BAR` and
  `SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR` are set too, since a theme's `windowLightStatusBar` stands in them. The wish is
  recorded and applied on the activity's thread, and again to an activity made anew in the same process.
- Until the first call, all is as before. The same value again returns at once, so a program may call it every frame.
- Elsewhere, and in a scripted window, it does nothing. It returns nothing: no program can act on a failure.

## 3. Consequences

- CeeUI's pane passes on `ui.isDarkMode()` in each frame, so its apps change nothing.
- Android 7 has no dark navigation buttons (`SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR` is Android 8's): they stay white.

## 4. Options not taken

- **The window's `overrideUserInterfaceStyle` on iOS**: tried, and nothing changed. The status bar was right without it,
  and the keyboard of a dark app on a light phone stayed light with it. An iOS before 17 was not tried.
- **A third value, the system's theme**: not calling means that, and no program has asked to go back to it.
- **The title bar of macOS and Windows** (`NSAppearance`, `DWMWA_USE_IMMERSIVE_DARK_MODE`): it changes how every
  desktop app looks, which nobody has asked for. The name leaves room for it.
- **Only the status bar**: over a light content the navigation bar needs the same.

## 5. Tests

- A Moto g35, an Android 17 and an Android 7.1 emulator, with a CeeUI app: dark, then light, through Home and back, and
  after Back and a new start.
- `tools/window_check.py`: a scripted window goes on.

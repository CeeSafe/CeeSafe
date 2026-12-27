# ADR 0453 — A window's icon on Windows is its program's own

- Status: **Accepted** by the owner, 2026-12-27 ("Yes, I accept ADR 0453 as written"), who had asked for the fix and for
  this ADR.
- Scope: `runtime/hosted/ceesafe_rt_window.c` (the Win32 window class), type-system.md §26.13,
  `tools/window_check.py`. No language, library, compiler or manifest change.

## 1. Context

- On Windows every CeeSafe window shows the system's generic icon, in its title bar, the taskbar and Alt+Tab. The
  runtime registers its window class with `IDI_APPLICATION`, and nothing in the API or `ceesafe.toml` changes that.
- It holds for a program whose `.exe` has an icon too: Explorer shows the icon for the file, and the window does not.
  Found with CeeDownloader on Windows 10 (0.95.124): `WM_GETICON` answers 0, and the class's icon is the generic one.
- A program can work around it only with `unsafe`: `nativeHandle()`, then `WM_SETICON` through `extern "C"`.

## 2. Decision

- When the runtime registers its window class, it looks for an **icon group** (`RT_GROUP_ICON`) in the program's own
  `.exe`, and takes the first that `EnumResourceNamesW` gives, which is the one Explorer shows for the file.
- The class gets that icon twice, each loaded at its own size: the large one (`SM_CXICON`), and the title bar's
  (`SM_CXSMICON`). One size scaled to the other is blurred, and an `.ico` often draws the small one differently.
- A program with no icon group gets `IDI_APPLICATION`, as before.
- The `.exe` is the process's (`GetModuleHandleW(NULL)`), also where the runtime is in a DLL: the icon is the
  program's, not the library's.

## 3. Consequences

- A program gets its icon by having one in its `.exe`, put there by any resource compiler or by `UpdateResourceW`
  after the build. `ceesafec` does neither yet (§4). CeeDownloader's deploy script does the second.
- A program that already has an icon group shows it in its windows from the release on, with no change of its own.
- All windows of a program have the same icon, since they share the class.
- The sizes are the main display's at the time of the first `open`. On a display with another scale Windows scales
  the icon, as it did the generic one.
- A status item with no picture (ADR 0334) keeps the generic icon: it has `setImage` for its own.
- Nothing changes on other systems: macOS takes the icon from the app's bundle, and Linux from its desktop entry.

## 4. Options not taken

- **`icon = "app.ico"` in `ceesafe.toml`**, which would put the icon in the `.exe` at build time. It is the natural next
  step, and works with this decision unchanged, but it is a manifest and toolchain change (a resource writer, and what
  it means on other systems), with an ADR of its own.
- **`Window.setIcon(png)`**: an icon chosen while the program runs. No program has asked for one, and it would leave
  the file in Explorer without an icon.
- **`ExtractIconExW` on the program's path**: it finds the same group, but needs shell32 and the path, and gives the
  system's sizes only.
- **A fixed resource number** (1, or 32512): resource compilers and frameworks number the group differently, and a
  program with another number would keep the generic icon with nothing to say why.

## 5. Tests

- `tools/window_check.py --display`, on Windows: a program without an icon group has the generic icon. The same `.exe`
  with a group whose small pictures are green and whose large ones are red has a red large icon and a green title-bar
  one.

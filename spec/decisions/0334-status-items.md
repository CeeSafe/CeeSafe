# ADR 0334 — Status items: an icon in the menu bar or the tray, its menu, and a program with no window open

- Status: **Accepted** by the owner, 2026-12-09 ("ADR 0334 accepted, go ahead", said in the ceevpn session and
  relayed from it), with §5 answered as recommended; implemented the same day on the branch `adr/0334-status-items`
  (§6). Asked for by the ceevpn session at the owner's request: a VPN client that lives in the menu bar (its state,
  Connect and Disconnect) and opens a CeeUI window only for its settings. ADR 0334 is claimed with the other CeeSafe
  sessions (ceetls-c2 holds 0332 and 0333).
- Scope:
  - `lib/std/window.cee`: `StatusItem`; `Window.waitAny`'s wait with no window open.
  - `runtime/hosted/ceesafe_rt_window.c`: the status item on macOS (NSStatusItem, NSMenu) and Windows
    (`Shell_NotifyIcon`, `TrackPopupMenu`); the application's activation policy on macOS; the scripted status item.
  - The interpreter's table of runtime calls (`src/interpreter/io.cee`): the new calls are `Unsupported`.
  - Documentation: type-system.md §26.13, `spec/api/std.md` (generated).
  - Tests: `tools/window_check.py`, the corpus.

  It adds no language feature and no diagnostic. It changes no existing call; the one behaviour that changes is
  macOS's activation policy, and only for a program that has a status item (§2.4).

## 1. Context

- **What there is.** A program's menus are a window's (`Window.setMenu`, ADR 0146): on macOS the application's menu
  bar while the window is the key window. A program waits on its windows (`waitEvent`, `waitFrame`, `waitAny`,
  ADRs 0142 and 0145). With no window open, `Window.waitAny` sleeps for its timeout and takes none of the system's
  events, and a wake from another thread does not end it. The runtime's NSApplication is a regular application (a
  Dock icon, the menu bar) from its first window on.
- **What is asked.** A program in the menu bar (macOS's NSStatusItem; Windows' notification area, "the tray"): an
  icon that adapts to light and dark, an optional short title beside it ("229 ms"), both changed at any time; a menu
  of items (enabled or not, checked or not), status lines that cannot be chosen, and separators; each choice reaching
  the program with the item's id. The program runs with no window open and no Dock icon, and opens a window on
  demand (Settings…), as often as it likes. Its state is polled on another thread, which must be able to end the main
  thread's wait at once.
- **Elsewhere.** Electron's `Tray`, Qt's `QSystemTrayIcon`, Tauri's tray: an icon, a tooltip or title, and a native
  menu; each runs with no window. Linux has no single API: the freedesktop StatusNotifierItem (D-Bus) is what KDE,
  and GNOME with an extension, show.

## 2. Decision

### 2.1 `StatusItem` (lib/std)

```ceesafe
var menu = Menu.create();
menu.addMenu("")?;                                   // a status item's menu: its Menu's one top-level menu
menu.addItem(STATE, "Connected · 229 ms", null)?;
menu.setEnabled(STATE, false);                       // a status line: an item that cannot be chosen
menu.addSeparator()?;
menu.addItem(CONNECT, "Disconnect", null)?;
menu.addItem(SETTINGS, "Settings…", null)?;
menu.addItem(QUIT, "Quit", null)?;

var item = StatusItem.create()?;
item.setSymbol("lock.shield")?;                      // or item.setImage(pngBytes, true): a template image
item.setTitle("229 ms");
item.setMenu(borrow menu)?;
let waker = item.waker();                            // Copy and Send: a polling thread ends the wait below
loop {
    Window.waitAny(3000);
    loop {
        match (item.nextChoice()) {
            Some(id) => { /* act on the item `id` */ }
            null => { break; }
        }
    }
}
```

- **`StatusItem.create() -> Result<StatusItem, WindowError>`** puts an item with no icon and no title in the menu bar
  (at the left of the others, as macOS adds them) or the tray. `Unsupported` on iOS, Android, Linux (§5) and in the
  interpreter; `NotMainThread` off the window thread, which a status item claims as `Window.open` does (ADR 0201);
  `Resources` if the system refused it. A program may have
  more than one. **Dropping it** removes it.
- **`setSymbol(name: StringView) -> Result<void, WindowError>`**: an SF Symbol by name, drawn as a template (macOS
  11 and later). `Unsupported` on Windows and for a name the system does not know (the icon is then unchanged).
- **`setImage(png: Slice<u8>, template: bool) -> Result<void, WindowError>`**: an icon from PNG bytes, scaled to the
  bar's height (18 points on macOS, 16 pixels at the display's scale on Windows). A template image's colour is
  ignored and its alpha drawn in the bar's ink, so it adapts to light and dark, as macOS's own icons do; Windows draws
  the image as it is. `Unsupported` for bytes that are not a PNG the system decodes.
- **`setTitle(text: StringView)`**: text beside the icon on macOS (empty for none); on Windows the icon's tooltip,
  which has no text beside it. It returns nothing: a title that cannot be shown is shown cut.
- **`setMenu(menu: borrow Menu) -> Result<void, WindowError>`**: the item's menu, shown when the item is clicked; an
  empty `Menu` removes it, and a click is then a choice of id 0. Its entries are those of the `Menu`'s one top-level
  menu, whose title is not shown; `Unsupported` for a `Menu` with more than one, or with an entry before it. Items'
  shortcuts are not shown. As with `Window.setMenu`, the item keeps a copy: a change shows when it is set again.
- **`nextChoice(borrow mut this) -> u32?`**: the id of a chosen item, oldest first, as `Window.nextMenuChoice`.
- **`waker(borrow this) -> WindowWaker`**: ADR 0142's waker, which ends `Window.waitAny` (§2.2) from any thread or
  task. It does nothing once the item is dropped.
- `StatusItem` is neither Copy nor Send, as `Window` is not.

### 2.2 Waiting with no window open

`Window.waitAny(timeoutMs)` with no window open but a status item:

- takes the system's events while it sleeps (clicks on the item, its menu, a window being opened);
- returns when an item is chosen, when a status item's waker wakes it, or at the timeout.

With no window and no status item it still sleeps for its timeout, as ADR 0145 says. A waker of a status item also
ends a `waitAny` while windows are open. `waitEvent` and `waitFrame` are a window's and do not change.

### 2.3 While a menu is open

On macOS, AppKit tracks an open menu in a loop of its own on the main thread, inside the runtime's wait: the program's
loop does not run until the menu closes. So:

- **Nothing reaches the program while the menu is open.** A choice is queued when the menu closes on it. There is no
  event when the menu is about to open (`menuNeedsUpdate:`): the program could not answer it before the menu is drawn.
  A program keeps its menu current as its state changes, and sets it again.
- **A wake while the menu is open is kept**, not lost: `waitAny` returns as soon as the menu closes. Changes to the
  title, the icon or the menu are made by the program's own thread (the item is not Send), so they are made then.
- Windows' `TrackPopupMenu` is the same: it returns when the menu closes.

### 2.4 The Dock icon and windows opened on demand (macOS)

- While a program has a status item and **no window open**, it is an accessory application
  (`NSApplicationActivationPolicyAccessory`): no Dock icon, no application menu bar.
- **Opening a window** makes it a regular application (Dock icon, the window's menu bar) and brings it to the front
  (`activateIgnoringOtherApps:`), since an accessory application's new window would otherwise open behind the
  active one. **Closing its last window** makes it an accessory again.
- A program with no status item is regular from its first window on, as now.
- **Closing the last window never ends the program.** The runtime does not run `[NSApp run]` and has no
  terminate-after-last-window-closed; a window's close is a `Closed` event the program acts on, as now. A window can be
  opened and dropped again and again.
- Neither the status item nor the accessory policy needs an application bundle (`LSUIElement`): a plain binary,
  started from a LaunchAgent, has both.

### 2.5 Windows

`Shell_NotifyIconW` (`NIM_ADD`, `NIM_MODIFY`, `NIM_DELETE`) on a message-only window the runtime makes once for the
program's status items; a left or right click shows the menu with `TrackPopupMenu` (after `SetForegroundWindow`, so it
closes when the user clicks elsewhere). The icon is made from the PNG with `CreateIconFromResourceEx`. If Explorer
restarts (`TaskbarCreated`), the runtime adds its items again.

### 2.6 Tests

The scripted window (ADR 0069 §2.3) has a scripted status item: `StatusItem.create` in a scripted program records the
icon, the title and the menu, and a script line chooses an item by id (`status choose <id>`). `tools/window_check.py`
checks the native calls on macOS and Windows, as for menus.

## 3. Consequences

- A menu bar or tray program can be written with lib/std alone; CeeUI needs nothing new (it draws in whatever `Window`
  it is given, opened and dropped as the program likes).
- The runtime's NSApplication changes its activation policy as windows open and close, but only in a program that
  has a status item.
- Linux programs get `Unsupported`, and must say so or fall back to a window.

## 4. Alternatives

- **An enum `StatusIcon { Symbol, Image }`** passed to `create`: the two setters are simpler to call and to change
  one at a time, and `create` with no icon lets a program set either.
- **A menu built from its own entries API** (`StatusMenu`): `Menu` already has items, separators, enabled and checked,
  and an id per item; one top-level menu is its shape for a status item.
- **An event when the menu opens**: the program's loop cannot run before the menu is drawn (§2.3), so the event would
  only arrive after the menu closed.

## 5. Questions for the owner (the lead's recommendation first)

1. **Linux.** `Unsupported` for now (recommended), or StatusNotifierItem over D-Bus in this ADR. The runtime has no
   D-Bus client yet; a later ADR can add one with this.
2. **Windows' title.** As the tooltip (recommended): the tray has no text beside an icon.
3. **The activation policy.** Switched as windows open and close (recommended), or accessory for as long as a status
   item exists, the window brought to front without a Dock icon.

## 6. Implementation (2026-12-09)

- **lib/std** (`window.cee`): `StatusItem` as §2.1, over seven runtime calls (`ceesafe_status_open`, `_close`,
  `_set_icon`, `_set_title`, `_set_menu`, `_choice`, `_waker`). `create` claims the window thread as `Window.open`
  does (ADR 0201), and is `NotMainThread` off it: on Windows and Linux no thread is the window thread before the first
  open, so a program whose first call is `StatusItem.create` would otherwise have none.
- **The runtime** (`ceesafe_rt_window.c`): status items are a list beside the open windows, each with a wake id from
  the windows' sequence; `ceesafe_window_wake` looks there too, and `waitAny` counts their choices and wakes as it does
  windows'. With no window of its own open, `waitAny` takes the system's events itself (`cee_native_status_pump`) and
  waits on them (`cee_native_status_wait`).
  - **macOS:** an `NSStatusItem` of variable length; its button's image (`imageWithSystemSymbolName:` or
    `initWithData:`, 18 points high, `setTemplate:`), title (`NSImageLeft` with a title) and target (a
    `CeeSafeStatusTarget` per item, whose `click:` is a choice of 0); an `NSMenu` with `setAutoenablesItems:` off,
    whose items send `choose:` with their id as the tag. `cee_mac_status_policy` sets the activation policy at each
    status item's create and drop and each window's open and close (a panel does not count), and activates the program
    when a window opens; AppKit is loaded as an accessory when a status item loads it, so no Dock icon shows even for
    a moment.
  - **Windows:** `Shell_NotifyIconW` from shell32.dll, loaded at first use, on a hidden top-level window
    (`CeeSafeStatusItems`) that receives the icons' callback message and `TaskbarCreated`. Each item's uID tells them
    apart. The icon is `CreateIconFromResourceEx` of the PNG at `SM_CXSMICON`; the application's icon until one is
    set. A click builds the menu from the item's copy and runs `TrackPopupMenuEx` with `TPM_RETURNCMD`.
  - **Scripted** (§2.6): `CEESAFE_STATUS_SCRIPT`'s ids, one whenever none is queued, a choice the user could not make
    passed over; each change a line of `CEESAFE_STATUS_DUMP`. A script line was not added: a status item has no
    window, and its script would have no frame to belong to.
- **The interpreter** (`src/interpreter/io.cee`): `ceesafe_status_open` is `Unsupported`; no other call is reachable.
- **Tests:** `tools/window_check.py`'s status items step (scripted: the choices, a refused PNG and a refused menu of
  two top-level menus, a waker from another thread, the dump).
- **Checked by hand:**
  - macOS 27 (arm64): the item and its title in the menu bar; through System Events, Connect (the menu then shows
    Connected, a checked Disconnect, the status line disabled), Settings… (a window: the program is `Foreground` and
    in front; closed, `UIElement` again and still running) and Quit; a wake from another thread ends a 5 s `waitAny`
    after 300 ms, natively and scripted.
  - Windows 11 (arm64, MSVC; run in the signed-in session): the icon from a PNG, `setSymbol` `Unsupported`, the
    wake, a click with no menu (id 0), and the menu's Disconnect and Quit chosen with the keyboard. The runtime
    compiles with `cl /std:c11 /W3 /WX`.

# ADR 0429 — The modifiers held at a pointer button

- Status: **Accepted** by the owner, 2026-12-20 ("Yes, I accept ADRs 0425–0430 as recommended"): every question for the
  owner answered as recommended. Proposed the same day; **implemented** in PR #33 and released in ceesafec 0.95.114
  (§6). Found by CeeUI while adding lists with many rows chosen: Shift-click (a range) and Command-click or
  Control-click (one more row) cannot be told from a plain click on the desktop, because a pointer event carries no
  modifiers and a modifier key alone sends no event.
- Scope: type-system.md §26.13 (`std/window`), lib/std `window.cee` (`Window.modifiers`, the decoding of event 5),
  the hosted runtime's button events on each system (`runtime/hosted/ceesafe_rt_window.c`), and
  `tools/window_check.py`'s scripted events.

## 1. Context

`WindowEvent.Key(key, down, repeat, modifiers)` carries `WindowModifiers { shift, control, alt, command }`.
`WindowEvent.PointerButton(button, down, x, y)` carries none, nor do `PointerMoved` and `Wheel`. And a modifier key
pressed alone is no `Key` event on any system (CeeUI's desktop host, `ceeui-desktop/src/platform.cee:258`: "A
modifier key alone sends nothing on every system, so the held modifiers come with each key"). So a program learns
which modifiers are held only when some other key goes down, and a Shift-click after no key press looks like a click.

Every system the runtime supports has the state at the click: `NSEvent.modifierFlags` on macOS, `MK_SHIFT` and
`MK_CONTROL` in a mouse message's `wParam` (and `GetKeyState(VK_MENU)`) on Windows, the `state` field of an X11
button event, the keyboard's last `modifiers` event on Wayland, `MotionEvent.getMetaState()` on Android. The runtime
already writes four fields for each event (`Window.nextEvent`, `window.cee:767`), and a button event uses two
(`cee_window_push(w, CEE_EVENT_BUTTON, button, down, 0, 0, x, y)`).

Four packages in CeeSafeApps match on `PointerButton(button, down, x, y)` (CeeVM's display and coherence view,
CeeSupport's viewer, CeeUI's desktop host), so a
fifth payload would break each of them.

## 2. Decision

1. **`window.modifiers()`** (`borrow this`) → `WindowModifiers`: the modifiers that were held at the last event
   `nextEvent` returned that carries them, a `PointerButton`, a `Key` or a `Wheel`. Before any such event, none.
2. **The runtime gives them with each button and wheel event**, in the third field, coded as a key event's fourth is
   (`Window.modifiersOf`). The scripted window (`cee_window_script_add`) takes an optional `modifiers` key for
   `button`, `click` and `wheel` lines.
3. **`WindowEvent` is unchanged.** A program that wants the modifiers of a click reads `window.modifiers()` when it
   handles the `PointerButton`. No existing match breaks.
4. **`command`** is the Command key on macOS and iOS, and the Windows key elsewhere, as for key events. A program that
   wants "add to the selection" reads `command` on macOS and `control` elsewhere, as for its shortcuts.

## 3. Options not taken

- **A fifth payload on `PointerButton`** (`PointerButton(button, down, x, y, modifiers)`), like `Key`. It is the most
  regular, but breaks every match in four packages, and CeeSafe has no way to deprecate a variant's shape.
- **A new event, `PointerButtonWith(…)`, beside the old one.** Two events for one thing, and a program must handle
  both or pick one per system.
- **Send modifier keys alone as `Key` events.** The systems do not report them the same way (macOS sends
  `flagsChanged`, Windows `WM_KEYDOWN` with `VK_SHIFT`, Wayland a `modifiers` event), and a program would still have
  to track them itself, as CeeUI does today.

## 4. Consequences

- `run-pass/adr0429-modifiers-at-a-pointer-button.cee` (proposed): a scripted Shift-click and a plain click;
  `modifiers()` reads `shift` after the first and nothing after the second.
- CeeUI's desktop host reads `window.modifiers()` at each button and gives the Ui the click's modifiers, so its
  lists take Shift-click and Command-click on every system. (Its web host has the same gap, in CeeUI alone: the page
  sends `event.shiftKey` with keys only, and can send it with pointer events without any change here.)

## 5. Questions for the owner

1. `Window.modifiers()` (recommended), or a fifth payload with the matches in CeeSafeApps updated in the same change?
2. Include `PointerMoved` (a drag that changes with Alt held) in §2.1, or only buttons and the wheel (recommended for
   now)?

## 6. As implemented (2026-12-20)

- `Window.modifiers()` returns a field the window keeps, set by `nextEvent` from the third of a button's or a
  wheel's four fields and from a key's fourth (`lib/std/window.cee`).
- The runtime fills the third field at every button and wheel it queues: macOS from the event's `modifierFlags`
  (`cee_mac_modifiers`), Windows from `cee_win32_modifiers` (the keys' state, as for keys), X11 from the event's
  `state` (`cee_x_modifiers`), Wayland from the keyboard's last modifiers (`cee_wl_modifiers`). iOS's and Android's
  touches give none.
- The scripted window's `down`, `up`, `click` and `wheel` take one more number, the modifiers, from 0 to 15
  (type-system.md §26.13); anything else is a malformed script.
- Checked (2026-12-20): `python3 tools/window_check.py --compiler out/ceesafec`, 73 checks, 0 problems. Its traced
  program prints `modifiers()` after each button and wheel, and the script has a Shift-click, an Alt wheel turn and a
  Control-Command press; modifiers of 16 and of 1.5 are malformed scripts. The runtime compiles with no error or
  warning (`-Wall -Wextra`) for macOS (cc), and for Windows and Linux (`zig cc -target x86_64-windows-gnu`,
  `x86_64-linux-gnu`, `aarch64-linux-gnu`), as before the change.
- Not run: a real window's Shift-click on each system (`window_check.py --display`, which needs a window server and
  a person's session). That is for the owner's machines, as ADR 0207's checks were.

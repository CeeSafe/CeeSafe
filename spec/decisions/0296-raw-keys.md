# ADR 0296 — Raw keys: every physical key, for programs that pass the keyboard on

- Status: **Accepted** by the owner, 2026-12-02 ("I accept the ADR as written"), its three questions as proposed
  (§5). Raised by CeeVM, a virtual machine manager written in CeeSafe: its window gives the guest a keyboard, and a
  guest needs the physical key, not the character the host's layout makes of it. The same holds for a remote desktop
  client, a terminal emulator's key bindings and games.
- Scope: lib/std `window.cee` (type-system.md §26.13): `Window.setRawKeys`, `WindowEvent.RawKey`; the hosted
  runtime's window back ends (`ceesafe_rt_window.c`: macOS, Windows, X11, Wayland); `tools/window_check.py`. No
  language change.
- Released: ceesafec 0.95.47, 2026-12-02.

## 1. Context

`WindowEvent.Key(key, down, repeat, modifiers)` names a key for a user interface:

- Letters, digits and punctuation are `WindowKey.Character(c)`, the character **on the layout in use**: on a French
  AZERTY keyboard the key left of Tab's row gives `a` where a US keyboard gives `q`. A guest with its own layout setting
  then types the wrong letters, and a key that makes no character on the host's layout (a dead key) reaches it as
  nothing or as a composition.
- A modifier pressed alone gives no event (macOS reports modifiers in `flagsChanged:`, which the runtime does not
  handle); only the modifier set of the next key says Shift was down. A guest cannot see Shift pressed and released,
  nor tell left from right Shift.
- With text input on (ADR 0141) keys go to the input method; with a menu (ADR 0146) a shortcut is the menu's; ⌘Q and
  ⌘W become `Closed`. A guest's own ⌘ shortcuts never reach it.
- Keys still down when the window loses focus give no release, so a guest would see them stuck.

None of this is wrong for a user interface. A program that is itself a keyboard for something else needs the other
view: which physical key, down or up, every key.

## 2. Decision

### 2.1 The API

```ceesafe
public enum WindowEvent {
    …
    /// A physical key went down or up, while raw keys are on (`Window.setRawKeys`): its USB HID usage (page 7).
    RawKey(u32, bool),
}

impl Window {
    /// Raw keys (ADR 0296): while on, every key of the keyboard is a `RawKey`, and nothing else; false where the
    /// system cannot give them (the interpreter, iOS, Android), and then nothing changes.
    public fn setRawKeys(borrow mut this, on: bool) -> bool;
}
```

- **The code is the key's USB HID usage** on the Keyboard/Keypad page (0x07): `0x04` is the key a US layout labels
  A, `0x2C` the space bar, `0xE0`–`0xE7` left and right Control, Shift, Alt/Option and GUI/⌘. It names a position,
  is the same on every system, and is what a guest's USB keyboard sends; Linux's evdev codes, Windows' scan codes and
  macOS's key codes are each a fixed table away from it. Each back end has its table: macOS `keyCode` to usage, Windows
  scan code (with the extended bit) to usage, X11 and Wayland evdev code (X keycode − 8) to usage. A key with no usage
  (a vendor key) is not reported.
- **Modifiers are keys**: Shift, Control, Alt/Option, ⌘/Windows, left and right, each with its own down and up
  (macOS's `flagsChanged:`, compared with the last flags; Windows' `WM_KEYDOWN`/`WM_SYSKEYDOWN` with the scan code;
  X11's key events). Caps Lock gives a down and an up at each press.
- **Repeat is the receiver's**: the system's auto-repeat gives no further `RawKey`, since a guest repeats keys itself.

### 2.2 While raw keys are on

- No `Key`, `Text` or `Composition` events come from the keyboard, and the input method is not given the keys (text
  input is as if off; it returns to its state when raw keys go off).
- A menu's key equivalents (ADR 0146) are not performed: the key goes to the program. ⌘Q and ⌘W do not close the
  window; its close button still gives `Closed`. The program gives its own way out (CeeVM's: a key combination it
  watches for).
- When the window loses focus, or raw keys go off, a `RawKey(code, false)` is queued for every key the runtime
  reported down and not up, so nothing stays held.
- What the system keeps for itself is not seen: ⌘Tab, Mission Control and the Globe/Fn key on macOS, Ctrl+Alt+Del
  and Win+L on Windows, the compositor's shortcuts on Wayland. Capturing those needs privileges (macOS's event taps
  need Accessibility permission) and is not in this ADR.
- Pointer events are unchanged.

## 3. Consequences

- A guest keyboard is exact on any host layout: the guest's own layout setting decides what a key types, as on a
  physical machine.
- A program using raw keys loses the host's text input for that window: it is for windows that pass the keyboard on,
  not for text fields. A program wanting both switches with `setRawKeys` (CeeVM: on while its VM view has focus).
- Existing programs see no change: raw keys are off until asked for.

## 4. Testing

- `tools/window_check.py` gains script items that inject native key events (the runtime's script facility, as for
  `compose:`) and expects `RawKey` usages for letters on a US and a French layout name, both Shifts, Caps Lock, ⌘Q not
  closing, and releases on focus loss; with raw keys off, the existing `Key` expectations are unchanged.
- By hand on macOS: CeeVM's window with a Linux guest, `evtest` in the guest reading the virtio keyboard, keys pressed
  on the host. On Windows and Linux (X11, Wayland), the same with the window check's probe program.

## 5. Questions for the owner (answered as proposed)

1. USB HID usages (proposed), or each system's own codes with a table in lib/std to convert?
2. Should raw keys also report the system's auto-repeat (marked as a repeat), for programs that want it?
3. Pointer lock (relative motion, a hidden and held cursor), which a guest without an absolute pointer needs, in this
   ADR or its own? Proposed: its own, when a guest needs it (CeeVM's guests use an absolute tablet).

## 6. Implementation notes

- The runtime keeps the usages reported down (a bit each): a down while down (the system's repeat, X11's and Wayland's
  included) and an up never reported down (a key held when raw keys came on) give nothing, and the release on focus
  loss or raw keys off walks the same bits, in usage order.
- The tables are plain arrays compiled on every system, so the scripted window checks all three: `mackey:CODE,DOWN`,
  `winkey:SCAN,DOWN` and `evdevkey:CODE,DOWN` script items, a `RawKey` while raw keys are on and nothing while off.
  They stand in for §4's native injection with layout names, since a raw key's usage does not depend on the layout;
  ⌘Q not closing, `flagsChanged:` and the input method's absence are checked by hand.
- `RawKey` is a new `WindowEvent` variant, as `Composition` was (ADR 0141): a program that matches `WindowEvent`
  without a `_` arm gains an arm to write (CeeUI's desktop platform did).

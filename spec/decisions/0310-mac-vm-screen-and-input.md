# ADR 0310 — A macOS virtual machine's screen and input from the program

- Status: **Accepted** by the owner, 2026-12-05 ("Accept as proposed"), its two questions as proposed. Extends
  ADR 0309 (§2.2's first item). No language change. Implemented: the runtime's `ceesafe_vz_screenshot` and
  `ceesafe_vz_input`. `scroll` is `Unsupported`: wheel events made by the program (in lines, or continuous in pixels
  with their phases; located in the view; handed to its `scrollWheel:` or to its window) changed nothing in the guest
  (2026-12-05, macOS 27 host and guest), so it refuses rather than answer for nothing, as §3 says. `MacKey.code(u16)`
  is `MacKey.of(u16)`: `code` is the key's field. The guest may change its display's size (a 1280×800 display ran at
  2048×1280 in the setup assistant): `screenshot` and the pointer follow the size it has.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`): its engine for Linux, Windows and FreeBSD guests answers
  `screenshot`, `key`, `type`, `move`, `click` and `scroll` on its control socket, which its Control Center (the
  thumbnails and preview of each VM) and its tests use. Its macOS guests (ADR 0309's `MacVirtualMachine`) answer none
  of them: the framework draws the guest's screen into its own view and takes input only from the person at it.
- Scope: lib/std `macvm.cee`; the hosted runtime `ceesafe_rt_vz.c`; `rt.h`; type-system.md §26.28;
  `spec/api/std.md`; the corpus (a run-pass, `Unsupported` where there is no framework).

## 1. Context

- **The framework has no API for either.** `VZVirtualMachineView` (an `NSView`) shows the guest's display and sends
  the guest what the person types and does over it; there is no frame buffer to read and no call that injects input.
  (Its private `_VZVNCServer` would do both; private API is not an option for std.)
- **A probe showed both work through the view** (2026-12-05, macOS 27 host, a macOS 27.2.1 guest at its setup
  assistant; an Objective-C probe signed with only `com.apple.security.virtualization`):
  - the view in a **borderless window placed off screen** (-6000, -6000), ordered in but never activated, with the
    app's policy *accessory*: the guest's display is drawn into it as into a visible one, and nothing appears on the
    screen, in the Dock, or takes the focus;
  - **pixels**: the view's layer tree holds the display as an `IOSurface` (BGRA, the guest's own size, 1280×800 for a
    1280×800 display); `cacheDisplayInRect:toBitmapImageRep:` gives the same picture at the backing scale
    (2560×1600). Both matched the guest's screen (the "merhaba" welcome, then the language list), with no Screen
    Recording permission (neither asks the window server);
  - **input**: `NSEvent`s made by the program (`keyEventWithType:`, `mouseEventWithType:`) and handed to the view's
    `keyDown:`/`keyUp:`/`mouseDown:`/`mouseUp:` reach the guest: a click and the keys a, b, c took the setup
    assistant from its welcome to its language list, the "a" choosing the first language starting with it. No
    Accessibility permission (nothing is posted to the system's event stream).
- **A headless machine has no view today** (ADR 0309's `runHeadless`): it would need the off-screen one.

## 2. Decision

### 2.1 The library (lib/std `macvm.cee`)

```ceesafe
let screen = vm.screenshot()?;                       // the guest's display now: RGBA, its own size
save(screen.width, screen.height, screen.pixels.view());
vm.key(MacKey.of(0x00), MacModifiers.none(), true)?; // 'a' down (macOS virtual key code kVK_ANSI_A)
vm.key(MacKey.of(0x00), MacModifiers.none(), false)?;
vm.pointer(640, 400)?;                                // display pixels, from the top left
vm.button(MacButton.Left, true)?;
vm.button(MacButton.Left, false)?;
vm.scroll(0, -3)?;                                    // lines: down three
```

- **`MacVirtualMachine.screenshot() -> Result<MacScreen, IoError>`**: `MacScreen { width: u32, height: u32,
  pixels: Vector<u8> }`, 8-bit RGBA rows from the top, the size of the guest's display (not the window's).
  `InvalidInput` before the machine has drawn its first frame (stopped, starting); a paused machine gives its last.
- **`key(code: MacKey, modifiers: MacModifiers, down: bool)`**: a key by its macOS virtual key code (`MacKey.of(u16)`,
  Carbon's `kVK_*`; named constants for the letters, digits, return, tab, space, delete, escape, the arrows and the
  function keys), the modifiers held (`MacModifiers` flags: shift, control, option, command, caps lock, fn). A
  program maps text to keys itself (the guest's keyboard layout is the guest's): std gives the codes, not a layout.
- **`pointer(x: u32, y: u32)`**: the pointer to a point of the guest's display, in its pixels from the top left
  (outside it: `InvalidInput`); **`button(button: MacButton, down: bool)`** (`Left`, `Right`, `Middle`) at the
  pointer; **`scroll(dx: i32, dy: i32)`** in lines (negative `dy` down).
- **The view is always there**: `runHeadless` puts it in a borderless window off screen, never shown, never
  activated (the app an *accessory*: no Dock icon, no menu bar); `runWindow` uses its own. So the calls above are the
  same headless or in a window, and from any thread (they run on the main queue and wait, as the others).
  `Unsupported` where `MacVirtualMachine` is (off macOS, Intel, the interpreter).
- **What the runtime does** (not part of the API; it may change with the framework): pixels from the view's
  `IOSurface`, else `cacheDisplayInRect:` scaled to the display; input as `NSEvent`s to the view, its coordinates
  scaled from the display's pixels to the view's points, flipped.

### 2.2 Still later

ADR 0309 §2.2's other items: the view inside a std `Window`; Linux guests; vmnet networks.

## 3. Consequences

- CeeVM's `ceevm-macengine` answers `screenshot`, `size`, `key`, `type`, `move`, `click` and `scroll` as its other
  engine does (mapping its key names and its text to `MacKey`s), so macOS guests get thumbnails in the Control
  Center and the same scripted tests as the other guests (the setup assistant driven and checked from a test).
- The runtime relies on two things Apple does not promise: that the view draws when its window is off screen, and
  that it accepts events the program makes. Both are checked by CeeVM's tests on each new macOS; if either stops, the
  calls fail (`Unsupported`) rather than lie (a screenshot of a view that has drawn nothing is `InvalidInput`).

## 4. Questions for the owner

1. The API as §2.1: `screenshot()` returning RGBA at the display's size; input as macOS virtual key codes, modifiers,
   and pointer, button and scroll in display pixels; text-to-keys left to the program. (Proposed: yes.)
2. `runHeadless` with an off-screen view, so headless machines have screenshots and input too. (Proposed: yes.)

## 5. Testing

- The corpus: a run-pass where every new call is `Unsupported` (the interpreter, and hosts without the framework),
  and `MacKey`/`MacModifiers` values build and compare.
- On an Apple silicon Mac with an installed macOS guest (not in the corpus): CeeVM's test boots a copy headless,
  takes screenshots until the setup assistant shows (pixels that change), sends a click and keys, and checks the
  picture changed; and the probe's checks (no window on screen, no permission asked).

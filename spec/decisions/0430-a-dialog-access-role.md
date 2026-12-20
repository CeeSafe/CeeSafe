# ADR 0430 — A `Dialog` access role: a modal container a screen reader stays in

- Status: **Accepted** by the owner, 2026-12-20 ("Yes, I accept ADRs 0425–0430 as recommended"): every question for the
  owner answered as recommended. Proposed the same day; **implemented** in PR #33 and released in ceesafec 0.95.114
  (§6). Found by CeeUI while adding confirmation dialogs: its own `AccessRole.Dialog` (code 20, a container) has no
  `WindowAccessRole` to become on the desktop, so `ceeui-desktop` gives it `Group`, and a screen reader neither says
  "dialog" nor keeps its reading inside the sheet, alert or dialog while it is open.
- Scope: type-system.md §26.13 (`std/window`), lib/std `window.cee` (`WindowAccessRole.Dialog`, code 20), the hosted
  runtime's role tables on each system (`runtime/hosted/ceesafe_rt_window.c`, Android's `AccessView`), ADR 0207's
  list of containers; tested by hand with each system's screen reader, as ADR 0207 was.

## 1. Context

ADR 0164 gave a window's elements roles for a screen reader, and ADR 0207 added containers (`Group` 11 to `Cell` 18;
`ColumnHeader` 19 is not one). Each system's table has `CEE_ACCESS_ROLES` (20) entries (`ceesafe_rt_window.c:424`),
and `CEE_ACCESS_CONTAINER(role)` is `Group` to `Cell`.

A program that draws its own sheets and alerts in the window, as CeeUI does, has no way to say that one is modal. A
modal container matters in two ways to a screen reader:

- it **says** what it is ("dialog", "alert"), with its name;
- it **keeps** navigation inside it while it is open. Without that, a VoiceOver or Narrator user swipes out of the
  alert into the controls behind it, which the program does not let a pointer reach.

Every system has both: `accessibilityViewIsModal` on iOS; `AXSheet` or a group with the `AXDialog` subrole on
macOS; UI Automation's `Window` control type with `IsDialog` on Windows; AT-SPI's `DIALOG` role and the `MODAL`
state on Linux; a pane title and a modal node on Android; `role="dialog"` and `aria-modal="true"` on the web.

## 2. Decision

1. **`WindowAccessRole.Dialog`**, code 20: a container (ADR 0207) whose elements give it as their `parent`. Its name
   is the dialog's title. `CEE_ACCESS_ROLES` becomes 21 and `CEE_ACCESS_CONTAINER` takes in 20.
2. **It is modal while it is in the nodes**: each system's screen reader is told to keep its reading inside the
   dialog's elements, with the system's own mechanism (§1). Elements outside it stay in the nodes, so a program
   draws them as it does, and reading returns to them when the dialog is gone.
3. **Two dialogs at once**: the last one in the nodes is modal (a confirmation over a sheet).
4. **Where a system has no dialog role** to name, the runtime uses its group role with the modal mark, so no system
   is left without the behaviour that matters most.

## 3. Options not taken

- **A `modal` flag on `Group`** (`WindowAccessNode.modal`). It gives the behaviour, but not "dialog" when the reader
  arrives, and `std/window`'s roles otherwise say what an element is by its role alone.
- **`Dialog` and `Alert` apart**, as AT-SPI and the web have. An alert is a dialog that the reader announces at once.
  Left out until a program needs the difference; CeeUI's alerts are read as dialogs with their message as name.
- **Leave it to the program** (move the focus into the sheet, hide the rest from the nodes). It keeps the reader in,
  but a program would have to drop and restore the nodes behind it each time, and the reader still does not say
  "dialog".

## 4. Consequences

- A proposed run-pass test that a node list with a `Dialog` (two buttons, over a list) is accepted by
  `setAccessNodes` and coded 20. The behaviour itself, what each reader says and that it stays in the dialog, is
  checked by hand on each system with its screen reader, as ADR 0207's containers were (ADR 0207 §7 to §13).
- CeeUI's `ceeui-desktop` maps its `AccessRole.Dialog` to `WindowAccessRole.Dialog` in place of `Group`, and removes
  the comment that says why it cannot.
- The role tables of each system grow by one entry, which must be checked against each system's documentation and a
  screen reader during the implementation, as ADR 0207's were.

## 5. Questions for the owner

1. Accept `Dialog` as one role (recommended), or `Dialog` and `Alert`?
2. Modal by role (§2.2, recommended), or a separate `modal` mark that a `Dialog` may lack?

## 6. As implemented

- The modal filter keeps a node when it is the Dialog or its container was kept, read from the indices already
  moved, not by walking containers upwards over nodes the filter has moved down (found in PR #33's review: a
  background child between the dialog's own was kept). `tools/window_check.py`'s dialog case has that order.
 (2026-12-20)

- `WindowAccessRole.Dialog` is code 20 (`lib/std/window.cee`); the runtime's `CEE_ACCESS_ROLES` is 21 and
  `CEE_ACCESS_CONTAINER` takes in 20.
- **Modal by the runtime, on every system.** §2.2 asked for each system's own mechanism. The runtime does one
  thing for all of them, after the list is checked and numbered: while it holds a Dialog, it keeps the last one and
  what it holds and leaves the rest out of what the system and the script are given (`cee_access_modal`). So the
  reader cannot read, find at a point or ask for an element behind the dialog, on every system, and a scripted
  window shows it. Each system's mark is given as well: macOS a group with the subrole `AXDialog`; UI Automation the
  control type Window (50032) with `IsDialog` (30174); AT-SPI the role dialog (16) with the state modal (16); iOS a
  semantic group with `accessibilityViewIsModal`; Android a `ViewGroup` (§2.4: TalkBack names no dialog), its dex
  made again (`tools/gen_android_dex.py`).
- Checked (2026-12-20): `python3 tools/window_check.py --compiler out/ceesafec`, 74 checks, 0 problems, among them
  "a dialog keeps a reader in it": with a Dialog open, presses on its buttons are queued and one on Save, behind it,
  is not; in the list given without it, Save is asked for again and the dialog's buttons are not. The runtime
  compiles with no error or warning (`-Wall -Wextra`) for macOS, iOS (`xcrun --sdk iphoneos`), Android (the NDK's
  clang, API 25), Windows and Linux (`zig cc`), as before the change; `gen_android_dex.py --check` passes.
- Not run: what each screen reader says, by hand on each system (§4), which is for the owner's machines.

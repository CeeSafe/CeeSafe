# ADR 0430 — A `Dialog` access role: a modal container a screen reader stays in

- Status: **Accepted** by the owner, 2026-12-20 ("Yes, I accept ADRs 0425–0430 as recommended"): every question for
  the owner answered as recommended. Proposed the same day. Found by CeeUI while adding confirmation dialogs: its own
  `AccessRole.Dialog` (code 20, a container) has no `WindowAccessRole` to become on the desktop, so `ceeui-desktop`
  gives it `Group`, and a screen reader neither says "dialog" nor keeps its reading inside the sheet, alert or dialog
  while it is open.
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

# ADR 0318 — Files dropped on and dragged out of a macOS virtual machine's window

- Status: **Accepted** by the owner, 2026-12-05 ("Yes, I approve ADR 0318 with those defaults"), §5's defaults;
  implemented the same day (§7). Raised by CeeVM: the owner chose drag and drop for macOS guests, both ways, after
  Windows guests had it (CeeVM's engine draws its own window, a `Window`, and uses ADR 0150 and ADR 0315). A macOS
  guest's window is not a `Window`: `MacVirtualMachine.runWindow` (ADR 0309) shows Apple's `VZVirtualMachineView` in a
  window of the runtime's own, and holds the program's first thread until the machine stops, so the program can call
  nothing there and the window takes no drops.
- Scope: `lib/std/macvm.cee`, `runtime/hosted/ceesafe_rt_vz.c`, type-system.md (the macOS virtual machine section),
  `spec/api/std.md` (generated), the corpus. No language, emitter or interpreter change.

## 1. Context

- **Drops** (ADR 0150's on a `Window`): a view registered for file URLs, its `NSDraggingDestination` methods queueing
  the paths. `VZVirtualMachineView` registers for nothing (macOS 27): a drag over it finds no destination.
- **Drags out** (ADR 0315's on a `Window`): `beginDraggingSessionWithItems:event:source:` from the latest mouse event
  of a button held, the items files or promises (`NSFilePromiseProvider`), and the promises written once the drop
  lands. In a VM's window the program cannot start it: the runtime holds the main thread in its event loop, and the
  program's other threads cannot call AppKit. Nor does the program see the window's mouse events (the view takes
  them, for the guest).
- **CeeVM's use.** The guest's agent says which files a drag in the guest holds once it reaches the guest's screen
  edge; when the Mac's pointer leaves the window with the button held, the Mac's drag must start from that very
  moment's event.

## 2. Decision

### 2.1 The API (lib/std/macvm.cee), every call on any thread

```ceesafe
// another thread, while runWindow holds the first:
loop {
    match (vm.nextDrop()) { Some(paths) => { /* send them to the guest */ } null => {} }
    vm.offerDrag(borrow items);            // the guest has a drag of files at its screen's edge
    vm.withdrawDrag();                     // it has not (any more)
    match (vm.nextPromise()) { Some(p) => { /* fetch p.path, then */ vm.keepPromise(p.id, true); } null => {} }
    match (vm.nextDragEnd()) { Some(end) => { /* release the guest's drag: key Escape, then the button up */ } null => {} }
}
```

- **`vm.nextDrop() -> Vector<String>?`**: the paths of the next files dropped on the machine's window (absolute,
  UTF-8, at least one), or null; it never blocks. Only files: a drag of anything else is refused, as in ADR 0150. At
  most 64 drops queued.
- **`vm.offerDrag(items: borrow WindowDragItems) -> Result<void, IoError>`** and **`vm.withdrawDrag()`**: what the
  window drags out (ADR 0315's `WindowDragItems`, files or promises) when the pointer leaves the machine's view with the
  left button held, pressed in the view. The runtime starts the drag itself, from that event, on the main thread; an
  offer is used once (a drag starts from it, then it is gone) and replaces an earlier one. `InvalidInput` for no item,
  more than 4096, or a name with a separator.
- **`vm.nextPromise() -> WindowPromise?`**, **`vm.keepPromise(id: u64, written: bool)`**, **`vm.nextDragEnd() ->
  WindowDragEnd?`**: as ADR 0315's on a `Window`, the values the same types, on any thread. A promise not kept within
  10 minutes fails by itself, as do those of a machine that stops.
- The guest still holds its button when the Mac's drag ends (the view never had the release): the program releases
  it (ADR 0310's `key` and `button`), Escape first where the guest's own drag must not land.
- `runHeadless` windows take no drops and start no drags (they are off screen).

### 2.2 The runtime

- **Drops**: the window's content view becomes a plain `NSView` of the runtime's class (`CeeSafeVmContainer`) holding
  the `VZVirtualMachineView` at its full size (autoresizing); the container registers for `NSPasteboardTypeFileURL`
  and is the `NSDraggingDestination` (ADR 0150's methods: copy, files only). The machine's view stays first responder,
  so keys and the pointer reach the guest as before. The queue is under the runtime's lock (`cee_vz_lock`).
- **Drags**: the run loop looks at each event before `sendEvent:`: a left mouse-down in the view keeps the event
  (retained), a mouse-dragged replaces it, a mouse-up drops it. A mouse-dragged outside the view's bounds with an
  offer present starts the session (`beginDraggingSessionWithItems:event:source:`, the container the source, copy
  only); the offer is consumed. ADR 0315's promise delegate is the runtime's own class here
  (`CeeSafeVmPromiseDelegate`), queueing under the lock and keeping the completion handlers (`_Block_copy`); `keepPromise`
  calls one from any thread (the handler may be called from any thread).

## 3. Alternatives considered

- **Run the machine's window as a `Window`**: `runWindow` would need the window runtime's pump with the framework's
  view inside it, a rewrite of ADR 0309's design for this one feature.
- **A callback the runtime calls on the main thread** to let the program start the drag: program code inside AppKit's
  event handling, which the runtime's queues avoid (ADRs 0146, 0150, 0315).
- **The program starting the drag** (`vm.startDrag(items)`) from its own thread: it would have to send the request to
  the main thread and the mouse event it needs would be gone or stale by then; the offer lets the runtime start it at
  the event itself.

## 4. Consequences

- New API on `MacVirtualMachine`: `nextDrop`, `offerDrag`, `withdrawDrag`, `nextPromise`, `keepPromise`,
  `nextDragEnd`. No new types (ADR 0315's are used).
- A machine's window now accepts file drags (the system shows a copy cursor), where it showed no drop.

## 5. Questions for the owner

1. **An offer** started by the runtime when the pointer leaves the view, not a `startDrag` call (§3).
2. **The guest's button** released by the program (Escape first), not by the runtime.
3. **Drops anywhere on the view**, not per region; files only.

## 6. Testing

- The corpus: `run-pass/mac-vm-drag.cee`, the calls on a machine that is not running (`nextDrop` null, `offerDrag` of
  no item `InvalidInput`), natively.
- On the owner's Mac with the macOS guest (CeeVM): a Finder drop onto the window arrives as `nextDrop`'s paths; with an
  offer of a promise, pressing in the window and leaving it starts the drag, Finder asks for the promise, the program
  writes and keeps it, and `nextDragEnd` says dropped.

## 7. Implementation (2026-12-05)

- `lib/std/macvm.cee`: `nextDrop`, `offerDrag`, `withdrawDrag`, `nextPromise`, `keepPromise`, `nextDragEnd` (§2.1).
- `runtime/hosted/ceesafe_rt_vz.c`: `CeeSafeVmContainer` (the window's content: the machine's view inside it,
  autoresized; a file-URL drop target; the drags' source), `CeeSafeVmPromiseDelegate`, the run loop's look at each
  left-button event (the press kept, its drags following it, one outside the view with an offer starting the drag),
  the queues under `cee_vz_lock`, the promises failed when the window goes; stubs elsewhere than macOS.
- `src/interpreter/io.cee`: the five calls' signatures, Unsupported.
- `tests/reference/tests/corpus/run-pass/adr0318-mac-vm-drag-and-drop.cee`, natively and in the interpreter.
- The owner's check with CeeVM's macOS guest: §6.

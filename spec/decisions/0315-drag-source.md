# ADR 0315 — Dragging files out of a window

- Status: **Accepted** by the owner, 2026-12-05 ("Yes, I approve ADR 0315"), with §5's defaults; implemented the same
  day (§7). Raised by CeeVM: a person drags files in a virtual machine's guest (Windows
  Explorer) out of the VM's window and drops them in Finder, as Parallels allows. ADR 0150 made a window a drop
  target; a program cannot yet start a drag. The owner chose "real drag out" over copy and paste of files and over
  the shared folder alone (2026-12-05).
- Scope: `lib/std/window.cee`, `runtime/hosted/ceesafe_rt_window.c` (macOS; the other backends answer
  `Unsupported`), type-system.md §26.13, `spec/api/std.md` (generated), `tools/window_check.py`, the corpus. No
  language, emitter or interpreter change.

## 1. Context

- **What a person does.** They press on something in a program's window (a file in a list, an attachment, a guest's
  file in a VM), move with the button held, and the system's drag begins: an image follows the pointer out of the
  window, Finder or another program highlights where it would land, and on release the files are there.
- **Files that exist and files that do not yet.** A file manager drags files it has (their paths). A program whose
  files live elsewhere (a mail's attachment, a cloud folder, a VM's guest) drags a *promise*: names only, and when
  the drop lands the target says where, and the program writes the files there. CeeVM's guest files are promises:
  they reach the Mac only after the drop, over the guest agent's channel.
- **The systems.**
  - macOS: a view starts a session with `beginDraggingSessionWithItems:event:source:`, given the mouse event that
    began the drag (a `mouseDown:` or `mouseDragged:` with the button still down) and one `NSDraggingItem` each
    holding a pasteboard writer: an `NSURL` (a file that exists) or an `NSFilePromiseProvider` (macOS 10.12; a
    promise, with a file type and a delegate). The source (`NSDraggingSource`) says which operations it allows
    (`draggingSession:sourceOperationMaskForDraggingContext:`) and hears the end
    (`draggingSession:endedAtPoint:operation:`). A promise's delegate is asked the file's name
    (`filePromiseProvider:fileNameForType:`) and, after the drop, to write it
    (`filePromiseProvider:writePromiseToURL:completionHandler:`, on the provider's operation queue, the main queue by
    default); the target waits until the completion handler is called (with `nil`, or an error). A promised folder
    has the type `public.folder` and is written as a directory.
  - Windows: `DoDragDrop` with an `IDataObject` and an `IDropSource`; it runs its own modal loop until the drop.
    Existing files are `CF_HDROP`; promised ones are virtual files (`CFSTR_FILEDESCRIPTORW` with
    `CFSTR_FILECONTENTS` as streams), which Explorer reads at the drop.
  - X11: XDND as a source (the mirror of ADR 0150's target), and promises through the XDS protocol
    (`XdndDirectSave0`), which few file managers implement.
- **The runtime's pump** (ADR 0142, 0145) takes AppKit's events with `nextEventMatchingMask:` and queues them: a
  program learns of a press or a move after its wait returns, so a drag is started from the program's code after the
  event, not from AppKit's callback. AppKit's documentation asks for the event that began the drag, and
  in practice accepts the latest mouse event while the button is still down; whether the session then runs from the
  runtime's own pump (AppKit tracks drags in `NSEventTrackingRunLoopMode`) is the first thing the implementation
  checks (§6), before the rest is built.

## 2. Decision

### 2.1 The API (lib/std)

```ceesafe
// a press, then a move with the button held, out of the list or past the window's edge:
match (window.startDrag(WindowDragItems.Files(paths))) { ... }        // files that exist
match (window.startDrag(WindowDragItems.Promises(items))) { ... }     // files written after the drop

loop {
    window.waitEvent(1000);
    loop {
        let promise = window.nextPromise() ?? { break; };
        // write promise.path (a file, or a folder if promise.folder), then:
        window.keepPromise(promise.id, true);
    }
    match (window.nextDragEnd()) { Some(end) => { /* end.drag, end.dropped */ } null => {} }
}
```

- **`WindowDragItems`**: `Files(Vector<String>)` (absolute paths of files and folders that exist) or
  `Promises(Vector<WindowPromised>)`, `WindowPromised { name: String, folder: bool }` (a name without a separator).
  At least one item, at most 4096. (Owned values: a type holding borrowed views would need a region parameter.)
- **`w.startDrag(items: borrow WindowDragItems) -> Result<u64, WindowError>`** (`borrow mut`): starts the system's drag of the items from the
  pointer, and gives the drag's number (1 and up, per program). Only while a pointer button is held that was pressed
  in the window, and before its release has been taken: otherwise `Unsupported`, as on a backend without drags
  (Windows, X11, Wayland, the interpreter and the scripted window for now). The operation offered is copy, and the
  drag image is the system's icon for each item's kind.
- **`w.nextPromise() -> WindowPromise?`** (`borrow mut`): a promise the drop asks to be kept, `WindowPromise { id:
  u64, drag: u64, index: u32, path: String, folder: bool }`: write the item `index` of drag `drag` at `path`
  (absolute, chosen by the target: the folder it landed in and the name, which the target may have changed to one
  free there), a directory if `folder`. Queued beside the events (64 at most), and a queued one ends `waitEvent`,
  `waitFrame` and `Window.waitAny`. It never blocks.
- **`w.keepPromise(id: u64, written: bool)`**: tells the target the item is written (or failed: the target shows
  its error); a promise not kept within 10 minutes is failed by the runtime, so a target never waits for ever. A
  program writes the item on any thread but calls `keepPromise` on the first, as every `Window` call.
- **`w.nextDragEnd() -> WindowDragEnd?`**: `WindowDragEnd { drag: u64, dropped: bool }`, a drag's end: dropped
  somewhere that took it, or not (released over nothing, or cancelled with Escape). Promises a drop asks for come
  before its end, or soon after it (a target may ask later): a program keeps its means of writing them until each is
  kept.
- **Effects:** `startDrag` and `nextPromise` allocate; all run on the program's first thread.

### 2.2 The macOS backend

- The window keeps the latest left, right or other mouse-down and mouse-dragged events it translated (retained, and
  released at the up), and whether the button is down: `startDrag` without one is `Unsupported`.
- Items: an `NSDraggingItem` with an `NSURL` (`fileURLWithPath:`) per file, or with an `NSFilePromiseProvider` per
  promise, its file type `public.data` or `public.folder`, its delegate an instance of a class the runtime adds
  (`CeeSafeFilePromiseDelegate`, with `class_addMethod`, as ADR 0150's dragging destination methods are), its
  `userInfo` the drag and index. The dragging frame is the pointer's point, the image `NSWorkspace`'s `iconForFile:`
  (files) or `iconForContentType:` (promises).
- The source is the content view (`CeeSafeContentView` gains `draggingSession:sourceOperationMaskForDraggingContext:`,
  copy, and `draggingSession:endedAtPoint:operation:`, which queues the end: `dropped` when the operation is not
  none).
- `writePromiseToURL:completionHandler:` queues a `WindowPromise` with the URL's path and keeps the completion
  handler (`_Block_copy`), posts the runtime's wake (ADR 0142 §2.4), and returns; `keepPromise` calls it with `nil` or
  an `NSError` and releases it. The provider's operation queue is its default, the main queue, so the delegate runs on
  the program's first thread inside AppKit's run loop (a pump's or a wait's) and touches the window's queues as every
  other callback does; the target is another process, so nothing waits on the program's thread.
- Run from the pump: the session needs nothing more than the pump and waits the runtime already has (§7: the drag
  followed the pointer and landed while the program waited in `waitEvent`).

### 2.3 The runtime

- `ceesafe_window_start_drag(window, kind, items, count) -> i64`: the drag's number, or a negative `WindowError`.
- `ceesafe_window_promise(window, &id, &drag, &index, &folder, &path) -> i64`, `ceesafe_window_keep_promise(window,
  id, written)`, `ceesafe_window_drag_end(window, &drag) -> i32` (-1 none, 0 not dropped, 1 dropped).

## 3. Alternatives considered

- **Files only, no promises.** CeeVM would have to fetch every file before the drag can start (seconds for large
  files, while the person holds the button), or start a drag of empty placeholder files. Promises are the system's
  answer for this, and the same API carries files that exist.
- **A callback to write a promise** in place of a queue. The runtime's pattern is queues beside the events (ADRs 0146,
  0150), and a callback from AppKit would run program code inside AppKit's tracking.
- **Windows and X11 now.** Windows' virtual files need an `IDataObject` with `IStream`s and its own modal loop;
  XDS is little used. They can follow in their own ADRs under the same API; until then `startDrag` is `Unsupported`
  there, which a program handles as it handles a backend without menus.
- **Moves.** A source that deletes what was dragged needs the target's word that it copied; copy only is offered.

## 4. Consequences

- **New API:** `WindowDragItems`, `WindowPromised`, `WindowPromise`, `WindowDragEnd`, `Window.startDrag`,
  `Window.nextPromise`, `Window.keepPromise`, `Window.nextDragEnd`. No new `WindowEvent` or `WindowError` variant.
- **macOS only** at first; elsewhere `Unsupported`.
- **CeeVM's use** (its own work, not this ADR's): the guest's agent reports a drag of files that reaches the edge of
  the guest's screen; when the pointer leaves the guest's picture with the button held, the engine starts a drag of
  promises with the guest files' names; each promise is fetched over the agent's channel into its path.

## 5. Questions for the owner

1. **Promises and files in one call** (`WindowDragItems`), or two calls?
2. **The drag's start:** only while a button pressed in the window is held (the system's rule on macOS), else
   `Unsupported`.
3. **macOS first**, Windows (virtual files) and X11 (XDND source, XDS) in later ADRs.
4. **A promise not kept in 10 minutes** is failed by the runtime.
5. **Copy only**, no move.

## 6. Testing

- `tools/window_check.py --display` on macOS: a helper program (Objective-C, as ADR 0150's) presses in a CeeSafe
  test window and moves out of it with `CGEventPost`; the test program starts a drag of a file and of two promises
  (a file and a folder); the helper's window, an `NSDraggingDestination` that takes file URLs and promises
  (`NSFilePromiseReceiver`), receives the drop; the program keeps the promises; the helper checks the files' bytes and
  the folder, and the program sees `WindowDragEnd { dropped: true }`. Then a drag released over nothing (`dropped:
  false`, no promise asked), Escape during a drag, `startDrag` with no button down (`Unsupported`), and a promise
  failed (`keepPromise(id, false)`: the receiver's error).
- The corpus: `check-pass/window-drag.cee` (the API's use), `run-pass/window-drag.cee` (the values built, natively and
  in the interpreter, where `startDrag` is `Unsupported`).

## 7. Implementation and evidence (2026-12-05)

**Files:**
- `lib/std/window.cee`: `WindowPromised`, `WindowDragItems`, `WindowPromise`, `WindowDragEnd`, `Window.startDrag`,
  `Window.nextPromise`, `Window.keepPromise`, `Window.nextDragEnd` (§2.1).
- `runtime/hosted/ceesafe_rt_window.c`: the queues and the four entry points (shared), the macOS backend (§2.2): the
  kept mouse event, the source's two methods on `CeeSafeContentView`, `CeeSafeFilePromiseDelegate`, the handlers kept
  and failed at their time or at the window's close. Elsewhere `startDrag` is `Unsupported`.
- `tests/reference/tests/corpus/run-pass/window-drag.cee`: the values, natively and in the interpreter.

**Tests.** On the owner's Mac (macOS 27, M1), a CeeSafe program opened a window and started a drag of two promises,
a file and a folder, when the pointer moved 8 points with the button held; the owner dragged it to the Finder
desktop. Finder asked for both; the program wrote them after the drop (`CeeSafe promise.txt`, 43 bytes; `CeeSafe
promised folder/inside.txt`, 28 bytes) and kept the promises; both were on the desktop with those bytes. The
`window_check.py --display` case of §6 (a helper posting the mouse) is not yet written: it moves the person's own
pointer, and is for a run the owner schedules.

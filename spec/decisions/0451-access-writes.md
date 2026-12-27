# ADR 0451 — What a screen reader writes into a text field

- Status: **Accepted**, 2026-12-26, by the owner: "I accept the ADR", to the record as proposed with step 1 built
  (§7). The owner had asked for it ("Yes, go ahead", to "Shall I write the CeeSafe decision record for a reader's
  writes and build the macOS part"). Asked for by MurshiSoft through the session "CeeUI
  SwiftUI compatibility upgrade plan" (their gap G15). It amends ADR 0164 §2.3 ("No text editing protocol") and closes
  the point that ADR 0164 §6 left open: "a reader setting a field's selection or value itself".
- Scope: `lib/std/window.cee` (`WindowAccessWriteKind`, `WindowAccessWrite`, two methods of `Window`),
  `runtime/hosted/ceesafe_rt_window.c`, type-system.md §26.13, `spec/api/std.md` (generated),
  `tools/window_check.py`. No compiler change, no change to the language.
- Step 1 of §4, the API and macOS, is built with this ADR (§7). Steps 2 to 4, Windows, Linux with FreeBSD, and
  Android, followed on 2026-12-27 (§8 to §10).

## 1. Context

- **A reader can read a field and cannot write it.** ADR 0164 gives a program a reader's four actions (`Press`,
  `Focus`, `Increment`, `Decrement`). A field's text is typed through the keyboard, and §2.3 said so on purpose.
- **Not every tool has a keyboard to type with.** A voice control sets a field's text, a password manager fills it,
  an automation tool sets it, and VoiceOver's own editing commands set the selection and replace it. Each asks the
  system's accessibility API to write, not to press keys.
- **What a window answers today**, seen by MurshiSoft in a real window on macOS (2026-12-26, CeeUI `3c230a9`):
  - setting `AXValue` on a field reports success, and the field stays as it was;
  - setting `AXSelectedTextRange` reports success, and nothing is selected;
  - setting `AXSelectedText` fails.

  The first two are worse than a failure: the tool believes it wrote.
- **Why**: on macOS the element says its value and selection can be set (ADR 0164 §6: that is what makes it "edit
  text" to VoiceOver), and AppKit's own `setAccessibilityValue:` keeps what it is given in the element, which the
  next list replaces. On Windows `IValueProvider::SetValue` refuses (§9), and on Linux `SetCaretOffset` answers
  false (§11): honest, and no more useful.
- **The systems agree on three writes**:

  | The write | macOS | Windows | Linux | Android |
  |---|---|---|---|---|
  | The whole text | `AXValue` | `IValueProvider::SetValue` | `EditableText.SetTextContents` | `ACTION_SET_TEXT` |
  | The selection | `AXSelectedTextRange` | `ITextRangeProvider::Select` | `Text.SetCaretOffset`, `SetSelection` | `ACTION_SET_SELECTION` |
  | A text in place of the selection | `AXSelectedText` | none | `EditableText.InsertText`, `DeleteText` | `ACTION_PASTE`, `ACTION_CUT` |

## 2. Decision

```
match (window.takeAccessWrite()) {                // what the reader wrote, one at a time
    Some(w) => { /* w.id, w.kind, w.caret, w.anchor, window.accessWriteText() */ }
    null => {}
}
```

### 2.1 The types

- **`WindowAccessWriteKind`**: `Value` (the field's whole text), `Selection` (its caret and the other end of its
  selection), `Insert` (a text in place of the selection; an empty one deletes it).
- **`WindowAccessWrite`**, a Copy struct: `id: u64`, the element's; `kind`; and `caret` and `anchor: u32`, a
  `Selection`'s, as byte offsets into the value the program last gave for the element, each at a character's
  start and not past the value's end. They are 0 for the other two kinds.

### 2.2 The methods

- **`w.takeAccessWrite() -> WindowAccessWrite?`** (`borrow mut`): the oldest write not yet taken, or null. It never
  blocks. A write is queued when the reader asks it of an element of the current list whose role is `TextField` and
  which is not `disabled`; the window's wait ends, as for an action. The program does it, or not: the runtime
  changes nothing, and the element's value and selection stay what the last list said until the next one.
- **`w.accessWriteText() -> StringView`** (`borrow this`): the text of the write last taken, a `Value`'s or an
  `Insert`'s. Empty for a `Selection`, and before any write was taken. The window owns it until the next
  `takeAccessWrite`.
- Both do nothing in the interpreter (`takeAccessWrite` is null) and on a system whose step is not done (§4).

### 2.3 What the runtime does

- **It converts.** The system's offsets (UTF-16 units on macOS and Android, characters on Linux)
  become bytes of the element's value in the current list; the system's text becomes UTF-8.
- **It keeps 8 writes not taken**, and a text of 65,536 bytes at most. A write that finds no room, a longer text, a
  text for which there is no memory, and a write to an element that is not in the list, is no field or is disabled,
  is not queued: the system is told that the write failed, where it has a way to be told.
- **It answers the system at once**, before the program has seen the write: "done" means queued. A program that
  refuses a write (a field that takes digits only) shows its old value in its next list, which the reader hears.
- **A `secure` field** takes a `Value` and an `Insert`. Its `Selection` is taken only where the system gives the
  reader the field's text to count in: macOS gives a secure field no text (ADR 0164 §6), so a selection there is
  refused.
- **The order of writes is kept**, as that of actions is. The order between a write and an action is not: they are
  taken by two methods. A program that takes actions first and then writes, each frame, does what a reader means
  in every case seen (a focus, then a selection, then a text).

### 2.4 What the runtime still does not do

- **No text model.** The runtime has the value as one string. Lines, words and marked ranges stay the program's.
- **No undo of its own**, and no clipboard: a reader's cut is an `Insert` of nothing after the reader copied the
  selection itself, where a system asks it so.

## 3. Alternatives considered

- **A reader's writes as keys**: select all, then type the text. A value would arrive as a paste the program cannot
  tell from the user's, a control character in it would be a key, and the field would need the focus first, which a
  "set value" does not ask for.
- **New cases of `WindowAccessAction`** with the text beside. A new case breaks every exhaustive `match` of the
  enum in programs that exist (ADR 0164 §4 on `WindowEvent`), and a request that carries text is no Copy struct.
- **The text in a buffer the program gives** (`takeAccessWrite(mut bytes[..])`). A text longer than the buffer
  would be cut or lost; `composition()` already gives a view of the window's own copy (ADR 0141).
- **The runtime changes its own copy of the value** when it queues a write, so that a reader that reads back at
  once sees it. The program may refuse or change the text, and the list would then say something that was never
  on the screen.
- **Refusing all three honestly on macOS** (saying the value cannot be set). VoiceOver then calls the field "text"
  and no longer reads the characters the caret passes (ADR 0164 §6).

## 4. Order of work

1. **The API and macOS**: `setAccessibilityValue:`, `setAccessibilitySelectedTextRange:` and
   `setAccessibilitySelectedText:` of a field's element. Checked in the process by `window_check`, and from
   another process by an accessibility client and through System Events, as MurshiSoft's tools ask.
2. **Windows**: `IValueProvider::SetValue`, and `IsReadOnly` false. A selection needs a text pattern
   (`ITextProvider`), which the providers do not have; whether to add it is decided with that step.
3. **Linux and FreeBSD**: `Text.SetCaretOffset` and `SetSelection`, and the `EditableText` interface.
4. **Android**: `ACTION_SET_TEXT` and `ACTION_SET_SELECTION` of the node provider.

iOS has no step: UIKit gives an element no way to be written, and a voice control there works through `UITextInput`
on the first responder, which the keyboard's text already goes through (ADR 0157).

## 5. What an implementation must show

- `CEESAFE_WINDOW_SCRIPT`: `write:ID,value:TEXT`, `write:ID,select:CARET,ANCHOR` and `write:ID,insert:TEXT` queue a
  write as a reader's would be, so the API is checked on every system without a reader.
- For each system as its step is done: each write asked through the system's API arriving in `takeAccessWrite`
  with its text and with offsets in bytes, for a value with characters of one, two, three and four bytes; the
  system told that a write to a disabled field, to an element that is no field, and a ninth write, failed.
- That a program which never calls these is unchanged, but for the writes that the system is now told have failed
  or been taken.

## 6. What changes for programs that exist

- Nothing in the language or in a program's source.
- On macOS a tool that set a field's value was told "done" and nothing happened. It is still told "done", and the
  write now waits in a queue that an older program never reads. A program that wants the writes takes them; one
  that does not is as before.

## 7. Step 1 as implemented: the API and macOS

- **The queue** is the runtime's, for every system: `cee_access_write` takes a write only for an element of the
  current list that is a `TextField` and not disabled, copies its text, and brings a selection's offsets to a
  character's start and into the value. The script items of §5 go through it, so do macOS's setters, and the
  later steps will.
- **macOS.** `CeeSafeAccessText` has `setAccessibilityValue:`, `setAccessibilitySelectedTextRange:` and
  `setAccessibilitySelectedText:`, and says that `AXSelectedText` can be set, as it said of the value and the
  range. The runtime stores a field's value by the same `setAccessibilityValue:`: a flag set around its own call
  sends that one on to `NSAccessibilityElement`, and any other is a reader's. A selection's caret is the range's
  end and its anchor the range's start (AppKit's range has no direction). A string with attributes is taken as its
  text; a value that is no string is not taken.
- **Not reported on macOS**: AppKit's three setters answer nothing, so the one that asked is told "done" for a
  write to a disabled field and for a ninth write too (seen: `AXUIElementSetAttributeValue` answers
  `kAXErrorSuccess` for a disabled field, and no write is queued).
- **Told beforehand by "cannot be set"** (2026-12-27, after MurshiSoft tried its own windows with 0.95.127): a
  client set a selected range in a `SecureField`, was told "done", and the selected text it set next went to the
  field's end and not in place of the range. The step as first built left every field's three attributes "can be
  set", since what VoiceOver calls a field that says otherwise was not tried. A reader that is told nothing after
  the write has one way to know before it, which is to ask, so a secure field's element now answers that its
  selected range cannot be set. The system asks `isAccessibilitySelectorAllowed:` with the setter for another
  process (seen: `accessibilityIsAttributeSettable:` alone changes the answer in the process and not for
  `AXUIElementIsAttributeSettable`); both say the same. The set call is still answered `kAXErrorSuccess`, and no
  write is queued.
- **Heard with VoiceOver** (macOS 27, the same day, the released 0.95.127 beside the change): a secure field is
  "Pin, secure text field" with the range settable and without, and a plain field "Name, edit text" in both. A
  disabled field is "Off, dimmed, edit text" while it says that its value can be set, and "Off, dimmed, text"
  when it says that it cannot: a label's words. So a disabled field keeps saying "can be set", and a write to it
  stays unreported.
- **Checked** (`tools/window_check.py`, item 19; 101 checks with `--display` on macOS 27, 83 without):
  - by script: the three kinds in order with their text; offsets inside a character of two, three and four bytes
    and past the end; a disabled field, a button and an unknown element not queued; nine selections in a frame, the
    ninth dropped; a text of 65,536 bytes taken and one of 65,537 not; a write ending a `waitEvent` of 20 s; four
    malformed scripts;
  - in the process, AppKit's setters on the field's element: a value with characters of one to four bytes, ranges
    in UTF-16 units arriving as bytes (one that starts inside a pair of units is at the character's start), an
    insert and an empty one, an `NSAttributedString`, an `NSNumber` (not taken), a secure field's value (taken) and
    selection (not taken); the element still says the program's value after a write, and the new one after the
    next list;
  - from another process, an accessibility client (`AXUIElementSetAttributeValue` of `AXValue`,
    `AXSelectedTextRange` and `AXSelectedText`): all three arrive.
- **With CeeUI**, whose text fields take the three writes (its pull request 111) and whose window loop passes
  them on: a client in another process wrote a value, a selected range and a selected text into a `TextField`, a
  `SecureField` and a `TextEditor` of a real window, and read the new values back. It showed what a toolkit must
  mind: a tool sends a selection in one field, a text for it and a selection in the next field before one frame
  is drawn, so the writes of one field are done before the focus goes to the next.
- **System Events** (`set value of text field 1 …`) arrives as a `Value`, and `set value of attribute
  "AXSelectedText"` as an `Insert`. Its `set value of attribute "AXSelectedTextRange" … to {2, 3}` is told "done"
  and nothing arrives: AppleScript's list is not the range value AppKit takes. A client that sends a range does.
- **Not tried**: VoiceOver itself, and Voice Control. What a reader does with a field whose writes are now taken
  (whether VoiceOver sets a range as its cursor moves in a field) is to be heard before the step is called done
  for readers; for testing tools it is.
- **The interpreter** has no window, as before: `takeAccessWrite` is null there.

## 8. Step 2 as implemented: Windows

- **`IValueProvider::SetValue`** of a `TextField` queues a `Value`, and `IsReadOnly` is false unless the field is
  disabled. UI Automation calls it on a thread of its own, so the write is kept beside the providers, under their
  lock, and the window's pump queues it; the count of writes not taken covers both places, so the ninth is refused
  at once.
- **The client is told**: `UIA_E_ELEMENTNOTENABLED` for a disabled field, `E_INVALIDARG` for a text over 65,536
  bytes, `UIA_E_INVALIDOPERATION` for an element that is no field and for a write that finds no room.
- **No text pattern**, which §4 left to this step. `ITextProvider` is a text model: ranges that move by character,
  word, line and page, compare, find text, and give their attributes and rectangles, over a text the runtime has as
  one string without its layout (§2.4). A provider that did only `Select` would tell a reader that the field can be
  read by lines and words, and answer wrongly. So on Windows a reader sets a field's whole text, and does not set its
  selection or replace a part of it. A pattern of its own is another record's decision, and would first serve
  reading: NVDA reads the characters the caret passes through it.
- **Checked** (`tools/window_check.py --display` on Windows 11 x64): a UI Automation client in another process sets
  values with characters of one to four bytes, an empty one and one of 65,536 bytes, which arrive; a text of
  65,537 bytes, one to a disabled field and the ninth write not taken are refused.

## 9. Step 3 as implemented: Linux and FreeBSD

- **`Text`**: `SetCaretOffset`, `SetSelection` (of selection 0, the one there is), `AddSelection` and
  `RemoveSelection` queue a `Selection`. The caret is at the end asked and the anchor at the start; -1 is the
  text's end. An offset outside the text answers false.
- **`EditableText`**, which a field's `GetInterfaces` now names: `SetTextContents` queues a `Value`. `InsertText`
  and `DeleteText` name a place of their own, so each is two writes, a `Selection` and then an `Insert`, queued
  together or not at all.
- **`CutText`, `PasteText` and `CopyText`** need the clipboard, which is not a reader's through the runtime (§2.4):
  the first two answer false, and the last, which answers nothing in AT-SPI, is an unknown method.
- **A secure field** takes a selection here: the list's value, which the program has masked, is what `Text` gives a
  reader to count in. An offset is into that value, as everywhere.
- **Every write is answered as it went**: false for a disabled field, a text too long and a ninth write. All of it
  runs on the program's first thread, from the pump.
- **Checked** (`tools/atspi_check.py` on Debian 13 under Xvfb, with at-spi2-core 2.56): each call above through
  pyatspi in another process, with characters of one to four bytes, and what the program then takes.
- **Found on the way**: `waitFrame` counted its next tick from when the last one was due, not from when it
  returned. Every early return moved that a tick further ahead, so a window whose events came faster than 60 a second
  (a reader's questions here, on every system a waker) stood still afterwards, up to a tick for each. The tick is now
  counted from the return, as §26.13 says it is (`tools/window_check.py`, item 20).

## 10. Step 4 as implemented: Android

- **`ACTION_SET_TEXT`** of a `TextField`'s node queues a `Value` and **`ACTION_SET_SELECTION`** a `Selection`, its
  end the caret. A disabled field does not name the two actions. Without a start and an end, `ACTION_SET_SELECTION`
  takes the selection away, as Android defines it. Offsets are UTF-16 units; one inside a pair is at the
  character's start, and one past the text is refused.
- **The node gives its selection** (`setTextSelection`), from the list's `caret` and `anchor`, so that a service
  knows what it replaces.
- **An `Insert` is never asked.** §1's table named `ACTION_PASTE` and `ACTION_CUT` for it: both are the clipboard's,
  and the node does not offer them (§2.4). A service sets the whole text.
- **Across threads**: the view's method runs on the activity's thread and answers whether the write is kept; the
  program's pump queues it. What is not taken when the window closes is dropped.
- **Checked** on the emulator (Android API 37) with a `UiAutomation` client in another process: values with
  characters of one to four bytes, forward and backward selections, an offset inside a pair; refused: a disabled
  field, a button, an offset past the text, a text of 65,537 bytes and the ninth write. No tool in the repository
  repeats this.

## 11. Not tried on any system

A reader or a voice control that writes by itself: VoiceOver, Voice Control, Narrator, NVDA, Orca, TalkBack and Voice
Access. What was tried is each system's API, by a client that asks what they would ask.

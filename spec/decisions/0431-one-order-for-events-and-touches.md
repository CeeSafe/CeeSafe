# ADR 0431 — One order for a window's events and touches

- Status: **Proposed** 2026-12-22 and **implemented** on branch `feat/window-input-order`, after the owner's "Go ahead"
  to the proposal (number every touch and every window event from one counter per window, and let a program read the
  number). Released in ceesafec 0.95.119 (pull request 48). Found by CeeUI: on a phone, a tap made between two typed letters in one slow frame cannot be
  placed among them, so the letters after the tap can go to the field that had the focus before it.
- Scope: type-system.md §26.13 (`std/window`), lib/std `window.cee` (`Window.eventOrder`, `Window.touchOrder`), the
  hosted runtime's two queues and Android's typed text (`runtime/hosted/ceesafe_rt_window.c`), and
  `tools/window_check.py`.

## 1. Context

A window has two queues (ADR 0155): events (`nextEvent`: keys, typed text, the pointer) and touches (`nextTouch`).
Each is in order, but nothing says which of an event and a touch came first. A program that draws a frame at a time
reads all of one and then all of the other. With a letter, a tap on another field and a second letter in one frame, it
cannot tell whether the tap was before the letters, between them or after.

CeeUI's web host has one stream from the page and keeps the order (CeeUI 0.2.4). Its phone hosts cannot.

On Android there is a second cause. Touches come through the activity's input queue, and what the input method typed
comes from the activity's thread into a buffer of its own. The program's thread took all the input queue's events and
then all the typed text, so within one read the typed text always came after the touches.

## 2. Decision

1. **One counter per window.** Every event and every touch gets the next number, from 1, as it is queued.
2. **`window.eventOrder()`** (`borrow this`) → `u64`: the number of the event `nextEvent` last returned; 0 before the
   first. **`window.touchOrder()`** → `u64`: the same for the touch `nextTouch` last returned.
3. **`WindowEvent` and `WindowTouch` are unchanged**, as in ADR 0429: no match and no struct literal breaks.
4. **A full touch queue** (ADR 0155): a move that takes a queued move's place keeps that move's number, so the
   numbers a queue hands out always rise.
5. **Android:** each record of typed text carries the time it came, on the monotonic clock, which is the clock of the
   input events' times. The program's thread queues what was typed up to an input event's time before that event,
   and the rest after the last.

## 3. Options not taken

- **A field on `WindowTouch` and a payload on each `WindowEvent`.** Regular, but it breaks every match on an event
  and every `WindowTouch` literal in CeeSafeApps.
- **Touches as events** (one queue). ADR 0155 kept them apart so that no `WindowEvent` variant is added and a
  program that does not follow fingers pays nothing; that still holds.
- **Times alone.** A touch has a time, but an event has none on most systems, and the clocks of a key and a touch are
  not the same one everywhere.

## 4. Consequences

- A program merges the two queues by the numbers: the smaller came first. A program that reads neither number is
  unchanged.
- On Android the place of typed text is by the time the input method committed it, which is a little after the key
  was touched on the keyboard. A tap on the window that follows a key by less than the input method takes to commit
  can still come before that key's letter. The input method is another process, and its key's own time does not
  reach the app.
- iOS queues both from the main thread as they come, so the counter alone is enough there.
- CeeUI's phone hosts can put touches and events through the one order its web host uses.

## 5. Questions for the owner

1. The names `eventOrder` and `touchOrder` (recommended), or others?

## 6. As implemented (2026-12-22)

- `cee_window_push` and `cee_touch_queue` number what they queue from the window's `inputs`;
  `ceesafe_window_poll` and `ceesafe_window_touch` keep the number of what they hand out;
  `ceesafe_window_input_order(window, touch)` reads it.
- Android: `cee_android_typed` writes the time after each record's type and length, and `cee_native_pump` calls
  `cee_android_typed_until` before each input event and once after the last.
- Checked (2026-12-22): `python3 tools/window_check.py --compiler out/ceesafec`, 75 checks, 0 problems. Its new case
  scripts a letter, a finger down, a letter, the finger up and a letter in one frame, and reads the events at 1, 3
  and 5 and the touches at 2 and 4.
- Checked on a phone (2026-12-22): a Moto G35 (Android 15) with its own soft keyboard, and a CeeUI test app of two
  text fields whose frames take 1.5 s, so that everything typed lands in one read. Taps were injected without waiting
  for the app (`InputManager.injectInputEvent` in its asynchronous mode, from a small class run with `app_process`;
  the `input` command waits for the app after each tap and cannot do this). With the first field focused: `ab`, a
  tap on the second field, `cd` gave `ab` and `cd`; `ab`, tap 2, `cd`, tap 1, `ef` gave `abef` and `cd`; tap 2, `ab`
  gave nothing and `ab`; `a`, tap 2, `b`, tap 1, `c`, tap 2, `d` gave `ac` and `bd`. Twelve runs, taps 150, 90 and
  50 ms apart, all as typed. The same app built with CeeUI 0.2.4 and ceesafec 0.95.118 put every letter in the first
  field in each of four runs.
- Checked in the iOS simulator (iPhone 17 Pro, iOS 27): the same app, with a library inserted into it that types
  into the runtime's text field and calls the view's touch methods in one burst. The four cases above, and one with
  a Backspace after the tap, were as typed; with CeeUI 0.2.4 none was.
- Checked on an iPhone (2026-12-22): an iPhone 14 Plus (iOS 27.2.1), the same app with frames of 3 s and the same
  library inside it. The four cases were as typed (`ab` and `cd`; `abef` and `cd`; nothing and `ab`; `ac` and `bd`);
  with CeeUI 0.2.4 and ceesafec 0.95.118 every letter went to the first field. One run began after the app had lost
  the focus (the phone's cable was plugged in then) and so lost its first letter; run again, it was as typed. Typed
  by hand on the phone's keyboard (the owner), `ab`, a tap on the second field and `cd` gave `ab` and `cd`, each
  letter in a frame of its own.
- Not run: fingers fast enough to put a tap and letters in one frame on an iPhone (the library's touches call the
  view's methods, and do not come through the system's own delivery), and other Android versions and keyboards.

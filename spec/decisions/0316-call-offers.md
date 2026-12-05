# ADR 0316 — A call to join: the system's quiet call notice

- Status: **Accepted** 2026-12-05 (the owner: "continue", after the device test of group calls), implemented the
  same day for Android and iOS, tested on the owner's Moto (§5). Raised by Marivil's CeeUI port: a group's call (the MAUI app's rooms) is joined,
  not answered. While the port is in the background, the only way to show one today is `IncomingCalls.ring`
  (ADR 0278), which rings like a 1:1 call. The MAUI app shows such a call quietly, with Join and Dismiss.
- Scope: `lib/std/window.cee` (`IncomingCalls.offer`), `runtime/hosted/ceesafe_rt_window.c` (`ceesafe_calls_offer`),
  `runtime/android/org/ceesafe/window/CallNotice.java` (`offer`), `tools/gen_android_dex.py`'s output,
  type-system.md §26.13, `spec/api/std.md` (generated), `tools/window_check.py`. No language, emitter or interpreter
  change.

## 1. Context

- **What a person sees.** Someone starts a call in a group. Everyone else in the group is told that the call is going
  on and may join it, or not. It doesn't ring: in a group of twenty, twenty phones would ring for a call that four
  can join.
- **The MAUI app** (`IncomingCallService.StartGroup` on Android, `GroupCallNotifications` on iOS):
  - On Android, a heads-up notification, "Ada started a call — join?", with Join and Dismiss. It vibrates once,
    without a ringtone, and goes by itself after 40 s.
  - On iOS, a local notification with the default sound, whose tap (or its Join action) joins.
- **What CeeSafe has.** `IncomingCalls.ring(callId, name)` shows the system's ringing call: CallKit on iOS, and on
  Android the call notification, full screen over the lock screen, ringing for 45 s. `Notifications.show` (ADR 0243)
  shows a plain notification, but its tap is not reported to the program (ADR 0243 §6.2). Neither shows a
  call to join.

## 2. Decision

```
IncomingCalls.offer(callId, "Checklist", "Ada started a call");  // quiet: Join, or swipe away
match (IncomingCalls.next()) {
    Some(e) => { if (e.kind is IncomingCallKind.Answered) { join(e.callId.view()); } }   // Join, or the tap
    null => {}
}
IncomingCalls.end(callId);                                        // the call is over: the notice goes
```

- `offer(callId, title, text)` shows the call `callId` as a call to join: the system's notice, without ringing.
  - Joining it (its Join, or a tap on it) gives an `Answered` event for `callId`, with `title` as its name, through
    `next` as `ring`'s Answer does.
  - A notice swiped away gives no event: the program has nothing to do for a call it does not join.
  - `end(callId)` takes it away, as it takes away `ring`'s.
  - A second `offer` with the same `callId` replaces the first.
- **Android**: a notification (`CallNotice.offer`) on a channel of its own, "Calls to join", of high importance
  (heads-up), without sound and with one vibration of 400 ms. It has the title and text given, the category `call`,
  one action, Join, and it goes after 40 s. Its Join and its body start the app with the choice "answer", the same
  way as `ring`'s Answer (CeeUI's `CallChoice`, or the app's own activity). It is tagged `call:<callId>`, so `end`
  cancels it as it cancels `ring`'s.
- **iOS**: a local notification (UNUserNotificationCenter, as `Notifications.show` makes one) with the title and
  text, the default sound once, and the id `call:<callId>`; `end` removes it. Its tap opens the app but is not yet
  reported (§4).
- **Elsewhere** none, as `ring`: `offer` does nothing.

## 3. Alternatives

- **`ring` for a group's call**: what the port does today. It rings every member's phone, full screen, for a call
  that may already be full.
- **`Notifications.show`**: quiet, but neither its tap nor an action reaches the program, and its channel (named
  after the app) is the user's setting for every notification the app shows, not for calls.
- **A CallStyle notification** (Android 12's `Notification.CallStyle.forIncomingCall`), which the MAUI app uses: the
  system requires it to be a foreground service's notification or to have a full-screen intent. A full-screen intent
  turns the screen on over the lock screen for every group call, which is what a call to join should not do; and a
  foreground service needs the packer's manifest for a notice the runtime can show without one.
- **A Dismiss action**: the MAUI app has one because its notification is a foreground service's, which cannot be
  swiped away. This one can be; a Dismiss that does not open the app would need a broadcast receiver in the APK's
  manifest, for nothing a swipe doesn't do.

## 4. Questions

- **iOS's Join.** Reporting the tap (and a Join action, a notification category) needs a UNUserNotificationCenter
  delegate set at the app's launch, before the tap that launches it. That is ADR 0243's open question §6.2 (which
  notification was tapped), and answers both. Until then, a tap opens the app as it was.
- **A call to join pushed while the program is not running**: on Android, CeeUI's PushService could show this same
  notice for a push of its own kind, as it shows `ring`'s for a call push. That is the packer's, and the program's
  push format's, to decide.

## 5. Testing

- `tools/window_check.py` (2026-12-05, `--compiler out/ceesafec`): `offer` compiled, a scripted window's does
  nothing; 71 checks, 0 problems. `tools/spec_check.py`: 0 problems.
- On the owner's Moto (2026-12-05), Marivil's port in the background, built with this branch's compiler: two group
  calls started from the iPhone's MAUI app each showed the notice as a heads-up on "Calls to join" (the system's log:
  `sound=null`, the channel's vibration `[0, 400]`), with no ringtone; each Join started CeeUI's CallChoice, brought
  the port forward and took the notice away (removal reason 8, a click), and the port joined the call (its audio
  ran: the system's microphone indicator).
- Not run: a swipe (the system's own, which tells the program nothing), the call's end before a Join, iOS (the
  owner's iPhone runs the MAUI app).

# ADR 0278 — Incoming calls while the app is not running

- Status: **Accepted** 2026-11-28, for Marivil's CeeUI port (its phase 5, calls: "Start" ringing, the owner chose it
  after TURN). Implemented the same day; tested on the owner's Moto (§5).
- Scope: `lib/std/window.cee` (`IncomingCalls`, `IncomingCallEvent`, `IncomingCallKind`),
  `runtime/hosted/ceesafe_rt_window.c` (PushKit and CallKit on iOS; `ceesafe_calls_*`),
  `runtime/android/org/ceesafe/window/CallNotice.java` (new), `tools/gen_android_dex.py`, `src/backend/c_backend.cee`,
  type-system.md §26.13, `spec/api/std.md`, `tools/window_check.py`; CeeUI's packer (`--calls`: iOS's `voip` and
  `audio` background modes; Android's `USE_FULL_SCREEN_INTENT`, PushService's call notification, `CallChoice`).

## 1. Context

- A messenger's call must ring when the app is not running. iOS wakes an app for a VoIP push (PushKit) only if it
  reports the call to CallKit at once, which shows the system's call screen; the MAUI app does this
  (`CallKitBridge.cs`), its server pushing a call to the `ios-voip` token on the `<bundle>.voip` topic. Android has no
  such API: an FCM data message wakes the app's messaging service, which shows a full-screen call notification (the
  MAUI app's `IncomingCallService`).
- A CeeSafe program may not be running when the push comes (iOS launches the app in the background for it; Android
  runs the messaging service alone), so the first step is the runtime's own.

## 2. Decision

```
match (IncomingCalls.next()) {                 // a few times a second
    Some(e) => match (e.kind) {
        IncomingCallKind.Answered => { answer(e.callId); }
        IncomingCallKind.Declined => { decline(e.callId); }
        _ => {}
    },
    null => {}
}
IncomingCalls.ring(callId, name);              // a call learnt of in the background: the system rings
IncomingCalls.end(callId);                     // the call is over: the system's call goes
let token = IncomingCalls.voipToken();         // iOS: for the server's VoIP pushes
```

- **iOS**: at launch (`application:didFinishLaunchingWithOptions:`), an app whose Info.plist lists the `voip`
  background mode gets a `PKPushRegistry` for VoIP and a `CXProvider` (one call, video allowed, generic handles). A
  VoIP push is reported with `reportNewIncomingCallWithUUID:update:completion:` from its `callId`, `fromName` (or
  `fromPhone`) and `video`, before the completion handler is called, and gives a `Ringing` event. CallKit's Answer,
  End (Declined before an answer, Ended after) and mute are events; `end(callId)` reports the call ended. The token
  is kept for `voipToken`. The delegates' classes adopt `CXProviderDelegate` and `PKPushRegistryDelegate`: CallKit
  answers none of its actions for a delegate whose class does not, however it responds to the selectors (they time
  out, and the call ends). A call shows once, however many pushes come for it (the server may hold several of the
  device's VoIP tokens). The answer sets the audio session's category before it is fulfilled; `CallAudio.start`
  then leaves the session's activation to CallKit (`setActive` fails with `!pri` during a CallKit call) and starts
  the audio unit once `provider:didActivateAudioSession:` has come. `answer(callId)` answers through
  `CXCallController`, so that an Accept in the app is CallKit's answer too.
- **Android**: CeeUI's PushService shows a call push (`kind` "call") that comes while the program is not running as a
  call notification (CallStyle from API level 31, full screen over the lock screen, ringing, 45 s) and cancels it
  for `call-end`. Its Answer, Decline and body go to CeeUI's `CallChoice`, an activity without a window that leaves
  the choice in the system property `ceesafe.call.choice` (the runtime's classes load in another class loader) and
  brings the app forward; `next` reads it at most four times a second, and the launch intent too. `ring` shows the
  same notification from the program (CallNotice.show), for a call it learnt of while in the background.
- **Elsewhere** none: `next` gives null, `voipToken` null, `ring` and `end` do nothing.

## 3. Alternatives

- **Android's ConnectionService** (the telecom framework): more of the system's call handling, but a self-managed
  connection service is a larger surface; the MAUI app does without it.
- **The program handling the push itself on iOS**: it may not be running in time; iOS's rule is the runtime's to keep.

## 4. Questions

- None open.

## 5. Testing

- `tools/window_check.py`: every function compiled, and a scripted window's none.
- On the owner's Moto (2026-11-28): with the port swiped away, the iPhone's MAUI app called it; the Moto rang with the
  call notification, Answer opened the port and connected the call, and Decline declined it ("Perfect. Now worked
  both ways").
- On the owner's iPhone (2026-11-28): with the port locked or swiped away, the Moto's port called it; the push woke
  it, CallKit rang, its Answer connected the call ("Perfect! It worked."). Before the protocols were adopted CallKit
  logged "Delegate does not respond" for every action, and the call ended after "connecting".

# ADR 0325 — The tapped notification: `Notifications.opened()`

- Status: **Proposed**, 2026-12-06. Raised by Marivil's CeeUI port. ADR 0243 left its question §6.2 open: the
  program is not told which notification was tapped. The port shows a message's notification while it is off the
  screen, and its tap should open that chat. ADR 0316 left its iOS question §4 open: tapping a call to join should
  join it. The owner: "Continue to the next" (2026-12-06).
- Scope: `lib/std/notifications.cee` (`Notifications.opened`), `runtime/hosted/ceesafe_rt_notify.c`
  (`ceesafe_notify_opened`), `runtime/hosted/ceesafe_rt_window.c` (iOS: a `UNUserNotificationCenter` delegate set as
  the app launches), `runtime/android/org/ceesafe/window/Notify.java` (the tap's intent),
  `tools/gen_android_dex.py`'s output, type-system.md §26.22, `spec/api/std.md` (generated),
  `tools/notify_check.py`. No language, emitter or interpreter change. Outside CeeSafe: CeeUI's packer gives an app
  that notifies its `CallChoice` activity (§2).

## 1. Context

- **What a person does.** A message arrives while the app is in the background, and its notification shows. The
  person taps it and expects that chat, not the app as they left it. In a group's call notice (ADR 0316) on iOS, the
  tap should join the call, as Join does on Android.
- **What CeeSafe has.** `Notifications.show(id, title, body)` posts the notification with the program's id.
  - On iOS, the tap opens the app, but no delegate of `UNUserNotificationCenter` receives it.
  - On Android, the tap starts the app's launcher intent. The app's activity is `singleTask` (CeeUI's packer), so
    an app that is already running is brought forward, and the new intent goes to `onNewIntent`, which
    `NativeActivity` drops. Only a cold start's intent reaches the program.
- **Calls** already solved Android's half of this for ADR 0278 and ADR 0316. The notification's intent starts
  CeeUI's `CallChoice`, a windowless activity. It leaves the choice in a system property, which the runtime's
  `CallNotice.take` reads, and brings the app forward.

## 2. Decision

```
match (Notifications.opened()) {        // never waits; each tap once
    Some(id) => { openChat(id.view()); },
    null => {}
}
```

- `Notifications.opened()` is `String?`: the id of a notification the user tapped (as `show` was given it), or null
  when no tap is waiting. Each tap is given once, oldest first, and at most eight wait; a ninth tap drops the oldest.
  It never waits, and may be called from any thread, the window's included. A program asks once a frame, or when
  it comes to the foreground.
- **iOS**: as the app launches (`application:didFinishLaunchingWithOptions:`), the runtime sets a delegate on
  `UNUserNotificationCenter`. iOS gives a tap that launched the app to that delegate once it is set.
  - `userNotificationCenter:didReceiveNotificationResponse:withCompletionHandler:` keeps the request's identifier
    for `opened`, then calls the completion handler.
  - A tap on a call to join (the id `call:<callId>` that `IncomingCalls.offer` showed) is also IncomingCalls'
    `Answered` event for `callId`, with the notification's title as its name, as Android's Join is (ADR 0316 §2).
  - Nothing else changes: the delegate does not answer `willPresentNotification:`, so a notification still does
    not show while the app is in the foreground (ADR 0243 §2).
- **Android**: `Notify.show`'s tap starts CeeUI's `CallChoice` where the APK has it, else the launcher intent. Either
  way the intent carries the id as `ceesafe.notification.opened`.
  - `CallChoice` leaves the id in the system property `ceesafe.notification.opened` and brings the app forward.
  - `Notify.opened` takes the property, or else the activity's own intent (a cold start), once.
  - `ceesafe_notify_opened` asks Java at most four times a second, as `ceesafe_calls_next` does.
  - CeeUI's packer gives `CallChoice` to an app packed with `--notifications`, as it does with `--calls`.
- **macOS, Windows, Linux, FreeBSD, CosmoOS**: always null (macOS's bundled apps: a later step, §4).
- **Testing**: `CEESAFE_NOTIFICATIONS_OPENED=<id>` makes the first `opened()` of the run give that id, natively on
  every system, as `CEESAFE_NOTIFICATIONS_DUMP` stands in for the system's notifications.

## 3. Alternatives

- **A window event** (`WindowEvent.NotificationOpened`): the tap may come before the program opens its window (a
  cold start), and a program with no window (an extension) shows notifications too. A queue the program asks has
  neither problem, and `IncomingCalls.next` already works that way.
- **Opening the app with a URL** (a custom scheme): the app would declare the scheme, and any other app could open
  the chat with it.
- **On Android, the launcher intent only**: a running app would never hear of the tap, which is the common case.

## 4. Questions

- **macOS's bundled apps** have the same `UNUserNotificationCenter`. Their delegate would be set where the AppKit
  app starts; left for when a Mac app needs it.
- **Actions on a notification** (Reply, Mark as read): each is a category and an action id. They are left for a
  later ADR.

## 5. Testing

- Proposed:
  - `tools/notify_check.py`: `opened()` is null, and with `CEESAFE_NOTIFICATIONS_OPENED` it gives the id once.
  - On the owner's devices: on the Moto and the iPhone, with Marivil's port in the background, a message's
    notification opens its chat; on the iPhone, a group call's notice joins the call.

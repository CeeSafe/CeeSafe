# ADR 0331 — Permission states: what the user has allowed, asking, and the app's page in the system's settings

- Status: **Accepted** by the owner 2026-12-08 ("I accept ADR 0331 as written. Go ahead"), with §6 answered as
  recommended; implemented the same day on the branch `feat/permissions` (§8). Drafted at the owner's word ("Go ahead
  draft a new ADR") for Marivil's CeeUI port, whose MAUI app has a Permissions page (Settings → Permissions) that the
  port cannot build without this. ADR 0331 and window dialog kinds 16 and 17 are claimed with the other CeeSafe
  sessions (ceetls, cosmoos, nats-ceesafe hold neither).
- Scope:
  - `lib/std/window.cee`: `Permission`, `PermissionState`, `Permissions`; `lib/std/notifications.cee`: the
    notifications' state and request.
  - `runtime/hosted/ceesafe_rt_window.c`: dialog kinds 16 (a state) and 17 (a request, or the settings page);
    `ceesafe_rt_notify.c`: `ceesafe_notify_state`.
  - `runtime/android/org/ceesafe/window/Permits.java` (new), `Picker.java`, `Notify.java`; `tools/gen_android_dex.py`.
  - The interpreter's table of runtime calls (`src/interpreter/io.cee`: `ceesafe_notify_state` is `Unsupported`).
  - Documentation: type-system.md §26.13, `spec/api/std.md`.
  - Tests: `tools/window_check.py`.

  It adds no language feature and no diagnostic. It changes no existing call: `AudioRecorder.start`,
  `CodeScanner.open`, `CallAudio.start`, `CallVideo.start`, `Contacts.read` and `Notifications.requestPermission` still
  ask their permission themselves, as ADRs 0243, 0271, 0272, 0274, 0277 and 0279 say.

## 1. Context

- **What there is.** Each feature that needs the user's permission asks for it when it starts (dialog kinds 11, 13 and
  15; `Notifications.requestPermission`). A refusal comes back as `Resources` (or `NotificationError.Denied`). A
  program can learn a permission's state only by starting the feature, and that may show the system's prompt.
- **Why that is not enough.** iOS shows a permission's prompt **once**. After "Don't Allow", every further request is
  refused at once and shows nothing, so a feature started again just fails. Android does the same after a second
  refusal (and from Android 11 after a dismissal too). The only way back is the app's page in the system's settings.
  MAUI's Permissions view model records why the page exists: a callee who dismissed the camera prompt during a video
  call sent black video on every call after that, with no error on either phone, until they reinstalled the app.
- **MAUI's page.** It lists five permissions, each with a purpose and a state:
  - Microphone (essential): "Voice and video calls, and voice messages".
  - Camera (essential): "Video calls, photos, and scanning codes".
  - Notifications (essential): "Alerts for new messages and incoming calls".
  - Photos: "Attaching pictures and saving media you receive".
  - Contacts: "Finding which of your contacts use Marivil".

  Each row shows "Allowed", "Limited access", "Blocked", "Turned off on this device", "Restricted" or "Not set up
  yet". A row not yet asked offers **Allow**, which shows the system's prompt; any other row that is not allowed
  offers **Open Settings**. A banner names the essential ones that are off. MAUI gets the states from
  `Permissions.CheckStatusAsync`, the prompt from `Permissions.RequestAsync`, and the settings page from
  `AppInfo.ShowSettingsUI`.
- **What the port lacks.** All three. The port can show the rows, but not their states, not an Allow that only asks,
  and not Open Settings.

## 2. Decision

```
match (Permissions.state(mut window, Permission.Camera)?) {
    PermissionState.NotAsked => { let now = Permissions.request(mut window, Permission.Camera)?; }
    PermissionState.Allowed => {}
    PermissionState.Limited => {}
    _ => { Permissions.openSettings(mut window)?; }   // the only way back after a refusal
}
```

1. **`Permission`**: an enum, one variant for each permission a CeeSafe feature asks for.
   - `Microphone`: `AudioRecorder`, `CallAudio`.
   - `Camera`: `CodeScanner`, `CallVideo`, `MediaPicker`'s capture.
   - `Notifications`: ADR 0243's notifications, and ADR 0263's pushes as they show.
   - `Photos`: the photo library, beyond what ADR 0265's pickers give with no permission.
   - `Contacts`: `Contacts.read`.

   A later feature that needs a permission adds a variant. The enum is not `@nonExhaustive` because of that: a program's
   `match` names the ones it shows and ends with `_`.
2. **`PermissionState`**: an enum with these variants. MAUI's states are the names, except that its `Unknown` is the
   clearer `NotAsked` and its `Disabled` is `Off`.
   - `Allowed`.
   - `Limited`: allowed in part. This is iOS 14's chosen photos, iOS 18's chosen contacts, and Android 14's chosen
     photos.
   - `NotAsked`: the system will still show its prompt.
   - `Blocked`: refused, and the system will not ask again. Only the settings page changes it.
   - `Restricted`: not the user's to give: parental controls or a device's management (iOS's `restricted`).
   - `Off`: turned off for every app on this device. This is Windows' "Let desktop apps access your microphone",
     Android 12's microphone and camera toggles, and macOS's notifications switched off for the system.
3. **`Permissions.state(window, permission) -> Result<PermissionState, WindowError>`** says the state without showing
   anything.
   - `Unsupported` is returned only where the window cannot answer at all (§3).
   - Where the system has no such permission, the answer is `Allowed`. Linux and FreeBSD gate none of these for a
     program that is not sandboxed.
4. **`Permissions.request(window, permission) -> Result<PermissionState, WindowError>`** shows the system's prompt when
   the state is `NotAsked`, and returns the state after it.
   - In any other state it returns the state and shows nothing. A program cannot spend a prompt it does not have; MAUI's
     page, which then opens the settings, depends on this.
   - `Notifications` goes through `Notifications.requestPermission` (ADR 0243). The state that results is read back,
     so a refusal is `Blocked`, not an error.
   - A program needs the same declarations as the feature: the packer's `--microphone`, `--camera`, `--contacts`,
     `--photos` and notifications. Without the usage description iOS would end the app, so the request returns
     `Resources` and asks nothing, as `Contacts.read` does.
5. **`Permissions.openSettings(window) -> Result<void, WindowError>`** opens this app's page in the system's settings,
   where its permissions are switched. Returning does not mean the user changed anything. A program asks `state` again
   when its window comes back to the front: CeeUI's app is told that (ADR 0159), and MAUI's page reloads then.
6. **Dialog kinds.**
   - **16**: a state. Its value is the permission's number, and its answer is one byte, the state's number.
   - **17**: a request (text `request` and the permission's number), or the settings page (text `settings`).

   A scripted window answers kind 16 from the script's `permission:NAME:STATE` items, and `NotAsked` without one. It
   answers kind 17's request from `NotAsked` from its next `dialog` item (as kinds 13 and 15 do): `granted` gives
   `Allowed`, `limited` `Limited`, anything else (or none) `Blocked`, and the state is kept. The settings page takes
   the next `dialog` item, as opening a link does (ADR 0268). `tools/window_check.py` checks all three.

## 3. Each system

| | state | request | settings page |
|---|---|---|---|
| **iOS** | `AVCaptureDevice authorizationStatusForMediaType:` (audio, video); `UNUserNotificationCenter getNotificationSettings`; `PHPhotoLibrary authorizationStatusForAccessLevel:` (read-write); `CNContactStore authorizationStatusForEntityType:` | each one's `request…` | `UIApplicationOpenSettingsURLString` |
| **Android** | `checkSelfPermission`, with what the runtime recorded (below); `NotificationManager.areNotificationsEnabled`; `SensorPrivacyManager` (12+) for `Off` | `requestPermissions`, as the existing kinds do | `ACTION_APPLICATION_DETAILS_SETTINGS` for the package |
| **macOS** | as iOS (no photos' `Limited`); notifications as iOS | as iOS | `x-apple.systempreferences:com.apple.preference.security?Privacy_<Microphone, Camera, Contacts, Photos>`, and the Notifications pane for notifications |
| **Windows** | the microphone and the camera from the consent store (`HKCU\…\CapabilityAccessManager\ConsentStore\<microphone, webcam>`, its `NonPackaged` value): `Allow` → `Allowed`, `Deny` → `Off`; the others `Allowed` | the state, without a prompt (Windows asks none for a desktop app) | `ms-settings:privacy-microphone`, `ms-settings:privacy-webcam` (others: `ms-settings:appsfeatures`) |
| **Linux, FreeBSD** | `Allowed` | the state | `Unsupported` |

- **Android cannot tell "not asked" from "blocked".** `checkSelfPermission` says denied for both, and
  `shouldShowRequestPermissionRationale` is false for both. So `Permits.java` records each permission the app has
  requested (in the app's private `SharedPreferences`, `ceesafe.permits`). A denied permission is then:
  - `NotAsked` when it was never requested.
  - `Blocked` when it was requested and the rationale is false.
  - `NotAsked` when the rationale is true: the system will still ask once.

  Every request, including those of kinds 11, 13 and 15, is recorded. A permission the system resets (Android 11's
  auto-reset for an unused app) reads as granted false with the rationale false, and so is `Blocked`. That is wrong
  only until the next request, which shows the prompt and corrects it.
- **Android's photos.**
  - Android 13 and later: `READ_MEDIA_IMAGES` and `READ_MEDIA_VIDEO`. `READ_MEDIA_VISUAL_USER_SELECTED` alone (14 and
    later) is `Limited`.
  - Android 10 to 12: `READ_EXTERNAL_STORAGE`.
  - Android 7.1 to 9: `WRITE_EXTERNAL_STORAGE`, which ADR 0265 already asks to save a capture.

  Picking (ADR 0265) and saving to `MediaStore` from Android 10 need none of these. §6.2 asks what `Photos` reports
  where nothing is needed.

## 4. Alternatives not taken

- **A `state` on each feature** (`AudioRecorder.permission(window)`, `CodeScanner.permission(window)`): five
  functions and five more requests for one idea. A settings page wants a list it can loop over, so one enum serves it
  better.
- **`request` that shows the prompt in any state**: on iOS and Android that is a no-op after a refusal. A program would
  have to know that, which is why MAUI's view model carries its long comment.
- **`openSettings` taking the permission**, to open its own pane: only macOS and Windows have a pane for each. iOS and
  Android have one page for the app. A later ADR can add that if a program needs it.
- **Only the state, the settings page left to `Url.open`** (ADR 0268, kind 10): iOS's settings URL works that way, but
  Android's page is an intent, not a URL, and macOS's and Windows' URLs differ for each permission.

## 5. Consequences

- Marivil's port gets MAUI's Permissions page: the rows, the banner, Allow and Open Settings.
- A program can also check before starting a feature. For example, a call can say "Camera is blocked — open Settings"
  instead of sending black video, which is the bug that led to MAUI's page.
- The Android runtime keeps a small private record of the permissions it has asked for. Clearing the app's data clears
  it too, along with the permissions themselves.

## 6. Questions for the owner

1. **The variants.** The five above are MAUI's. Should `Location` and `Bluetooth` (ADR 0177's printers ask for it on
   Android) be added now, or when a feature needs them? Recommended: when a feature needs them.
2. **`Photos` where no permission is needed** (Android 10 and later, for what ADR 0265 does): `Allowed`, or a seventh
   state `NotNeeded`, which lets a page hide the row? Recommended: `Allowed`. MAUI shows the row, and a page that hides
   it can ask the platform.
3. **Linux and FreeBSD's `openSettings`**: `Unsupported`, or open the desktop's settings (`gnome-control-center`,
   `systemsettings`) when one is on `PATH`? Recommended: `Unsupported`. Nothing there would show this app's
   permissions.
4. **Which platforms first.** Recommended: Android and iOS, where the prompt is shown once; macOS and Windows in the
   same change if they are small; the rest reports `Allowed`.

## 7. How it is checked

- `tools/window_check.py`: the scripted window's states, a request in each state (the prompt only from `NotAsked`),
  and the settings page recorded.
- The Moto (Android 15), in Marivil's port:
  - Each state read without a prompt.
  - Allow from `NotAsked`.
  - Two refusals, then `Blocked`.
  - Open Settings shows the app's page; switching on there and coming back reads `Allowed`.

  Only on a test install: on the production account, the owner presses Allow.
- The owner's iPhone, the same checks once it is available. The Mac and the Windows laptop read the microphone's and
  the camera's states.

## 8. As implemented

The implementation differs from the text above in these places, each because a system or the API allows nothing
else:

- **Notifications do not go through the window.** lib/std's `Permissions` asks `ceesafe_rt_notify.c`'s
  `ceesafe_notify_state` (iOS and a bundled macOS app: `UNUserNotificationCenter`'s authorization status; Android:
  `Permits.java`), and a request from `NotAsked` is `Notifications.requestPermission`. Where `Notifications` is
  `Unsupported` (Windows, Linux, FreeBSD, a command-line program on macOS, the interpreter), so is their state.
  `CEESAFE_NOTIFICATIONS_DUMP` writes `state` and answers `Allowed`.
- **Android never says `Off`.** Android 12's microphone and camera switches have no public API that reads them (only
  `SensorPrivacyManager.supportsSensorToggle`), so a switched-off sensor reads as allowed.
- **Android's photos** (§6.2): `Allowed` from Android 10, where picking and saving need nothing; `Limited` on Android 14
  and later when the app holds `READ_MEDIA_VISUAL_USER_SELECTED` without `READ_MEDIA_IMAGES`; before Android 10,
  `WRITE_EXTERNAL_STORAGE`'s state.
- **`openSettings` takes no permission** (§2.5), so macOS opens the Privacy & Security settings and Windows
  `ms-settings:privacy`, not a permission's own pane (§3's table).
- **Android's notifications before Android 13** have no prompt: `Allowed` when they are on, else `Blocked`.

Tested 2026-12-08 on macOS (arm64): `tools/window_check.py` (71 checks, 0 problems, with the permission states step),
`tools/notify_check.py` (9 cases, 0 problems); the runtime compiles with `-Wall -Wextra -Werror` for macOS, iOS and
Android (NDK 28, API 26). On the Moto (Android 15), in Marivil's port: the five states read without a prompt, each as
`dumpsys package` has it; Open Settings shows the app's App info, and Back comes back to the app (first opened as a
new task, Back went to the Settings app's own last page: fixed by starting it in the app's task), where the states are
read again. Not tried there: a request, which is the owner's to press on the production account. On Windows the runtime
compiles with MSVC (Visual Studio 2026, arm64, `/W3 /WX`); not yet run there. Not yet tried: the iPhone.


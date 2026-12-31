# ADR 0463 — Where the device is: a position once, while the app is open, and while it shares in the background

- Status: **Accepted** by the owner 2026-12-29, with §6 answered as recommended, for Marivil's CeeUI port: sending one's
  location, and sharing it live for a time the user chose. `LocateFor.App` is implemented (§7), run in the iOS
  Simulator and an Android emulator, and on a Moto g35 and an iPhone 14 Plus; `Sharing` is not.
- Scope:
  - `lib/std/window.cee`: `Locator`, `Position`, `LocateFor`; a `Location` variant of `Permission` (ADR 0331 §6.1
    left it for the feature that needs it).
  - `runtime/hosted/ceesafe_rt_window.c`: the permission in dialog kinds 16 and 17, a dialog kind that asks it as the
    feature starts (19, the next free one), and the calls that start, read and stop a locator.
  - `runtime/android/org/ceesafe/window/Locate.java` (new), `Permits.java`, `Picker.java`; `tools/gen_android_dex.py`.
  - The interpreter's table of runtime calls: `Unsupported`.
  - Documentation: type-system.md §26.13, `spec/api/std.md`. Tests: `tools/window_check.py`.
  - CeeUI's packer, in its own repository: `--location TEXT` and `--location-background` (§2.6).

  It adds no language feature and no diagnostic.

## 1. Context

- A messenger sends a place, or a position that moves for an hour. Nothing in CeeSafe reads where a device is.
- **iOS and macOS**: CoreLocation's `CLLocationManager`. Its delegate is called on the thread that made it, which needs
  a run loop. iOS ends no app that asks without `NSLocationWhenInUseUsageDescription`, but shows nothing and answers
  nothing. With the background mode `location`, `allowsBackgroundLocationUpdates` and updates **started while the app is
  in front**, "While Using the App" is enough to go on in the background; iOS shows its own indicator meanwhile.
- **Android**: `android.location.LocationManager`, a part of the system. From Android 12 it has a fused provider; Google
  Play's services have another, which a phone without them lacks. `ACCESS_COARSE_LOCATION` and `ACCESS_FINE_LOCATION`
  are asked together, and the user may give only the coarse one (Android 12). A **foreground service** of the type
  `location`, started while the app is in front, goes on in the background with the "while using" permission. It needs
  `FOREGROUND_SERVICE`, from Android 14 `FOREGROUND_SERVICE_LOCATION` too, and a notification that stays while it runs.
- **Neither needs "Always"** (`ACCESS_BACKGROUND_LOCATION`, `requestAlwaysAuthorization`), which both stores question
  hardest. That permission is for starting in the background, which no program has asked for.
- `Location` is taken: lib/core's place in a source file (ADR 0389).

## 2. Decision

```
var here = Locator.start(mut window, LocateFor.App)?;   // asks the permission the first time
loop {                                                   // each frame, or on the program's own thread
    match (here.next()?) {
        Some(p) => { use(p.latitude, p.longitude, p.accuracy); }
        null => {}                                       // nothing new since
    }
}
here.stop();
```

1. **`Position`** (Copy): `latitude` and `longitude` in degrees (WGS 84, `f64`), `accuracy` in metres (the radius the
   system gives, about 68 % sure), and `at`, when it was measured, in milliseconds since 1970. Nothing else is given:
   altitude, speed and course can be added when a program needs them.
2. **`Locator.start(window, for) -> Result<Locator, WindowError>`** asks the permission when it was not asked, then
   starts. One runs at a time in a program; a second is `Resources`. `Resources` too when the permission is refused, the
   app does not declare it, or location is switched off for the device: `Permissions.state` tells the first and the last
   apart (`Blocked`, `Off`).
3. **`LocateFor`** says how long it is to go on:
   - `App`: while the app is in front. In the background it gives nothing, and it goes on when the app is back.
   - `Sharing(title, text)`: in the background too, screen locked or not. It must be started while the app is in front.
     On Android `title` and `text` are the words of the notification that stays; a tap on it opens the app. iOS shows
     its own indicator. An app not packed with `--location-background` gets `Unsupported`.
4. **`Locator` is `@noncopy`**, and stops when it is dropped. `next()`, `stop()` and `drop` take no window and may be
   called on any one thread, as `CallAudio`'s are: a program that shares sends from a thread of its own, while no frame
   is drawn. `next()` never waits. It gives the newest position measured since the last call, **not** each one between,
   and never one the system kept from more than ten seconds before the start (§7). It is `Err(Resources)` once the
   permission has been taken away or location switched off, so a program can say so rather than share a place that no
   longer changes.
5. **How often**: as the device moves by about ten metres, and no more than once a second for `App` or once in five
   seconds for `Sharing`. The numbers are the runtime's, not the program's: they decide the battery's use.
6. **The packer**: `--location TEXT` writes `NSLocationWhenInUseUsageDescription` and Android's two permissions;
   `--location-background` adds iOS's background mode `location`, and on Android the two foreground-service permissions
   and a service of the type `location`. The runtime's Java is loaded by another class loader than the APK's own classes
   (`CallNotice.java`), and the system starts a service by its name in the APK, so the service's class is the packer's,
   as `PushService` is.
7. **`Permission.Location`**: `Limited` is a coarse position only (iOS's "Precise Location" off, Android's coarse one).
   `Off` is location switched off for the device. A `match` over `Permission` ends with `_` already (ADR 0331 §2.1).
8. **A scripted window** answers `next()` from its script's `position:LAT:LON:METRES` items, one a call; with none left
   it answers null. `permission:Location:STATE` and the `dialog` items work as for the other permissions.

| | `App` | `Sharing` |
|---|---|---|
| iOS | CoreLocation | background mode, started in front |
| Android | `LocationManager`: the fused provider from Android 12, else GPS and network | a foreground service |
| macOS | CoreLocation, in a bundled app | as `App`: a Mac's app in the background still runs |
| Windows, Linux, FreeBSD | `Unsupported` | `Unsupported` |

## 3. Consequences

- **Sharing ends with the program.** When the user swipes the app away, or the system ends it, no position is read any
  more: a program that shares must give what it sends an end of its own, which the other side keeps. Starting again by
  itself would need "Always" (§1).
- No position leaves the device through this: the system's own services may use the network to find it, as they do for
  every app.
- An app with `--location-background` has more to declare: Google Play's foreground-service form, and both stores'
  privacy answers.

## 4. Options not taken

- **A callback for each position**: the runtime calls no program code from the system's threads elsewhere either;
  `next()` is how `CallAudio` and the scanner are read.
- **Google Play's fused provider**: better fixes on old phones, for a library in every APK and none on phones without
  Google.
- **One call that waits for a position**: the first may take many seconds, and the window would stand still meanwhile.
- **"Always", geofences, visits**: nothing asked for them.
- **Addresses for a position** (geocoding): it sends the position to a company's server. A program that wants it can do
  so knowingly.
- **A map**: that is CeeUI's.

## 5. How it is checked

- `tools/window_check.py`: a scripted window's positions; each permission state; `Resources` after a refusal and for a
  second locator; `Sharing` without its declaration.
- On the Moto and the owner's iPhone, in a test build of Marivil: the prompt; a position indoors and outdoors; only the
  coarse one given; location switched off while it runs; `Sharing` for 15 minutes with the screen locked, walking; the
  notification or indicator gone at `stop`, and when the app is swiped away.
- **To be found out first**, because the design rests on it: that a thread of the program goes on running on both phones
  through those 15 minutes, and that Android's service keeps the process when the activity is destroyed. The result is
  written here before the rest is built.

## 6. Questions for the owner (answered 2026-12-29: each as recommended)

1. **One API for once, open and in the background** (§2.3), rather than `App` alone now? Recommended: yes. Marivil needs
   both, and `App` can be implemented and released first.
2. **A coarse position**: give it, with its accuracy (kilometres), or refuse it? Recommended: give it. The person chose
   it, and Marivil's card says how exact a place is.
3. **Systems**: the phones and macOS now, as with Contacts (recommended), or Windows (WinRT's `Geolocator`) and Linux
   (GeoClue) too?
4. **The Android notification's Stop button**: a button in it that ends sharing without opening the app, which `next()`
   then reports? Recommended: yes, as part of `Sharing`. It is not in §2 yet, because the button's word must be the
   program's, in the user's language.

## 7. As implemented: `LocateFor.App` (2026-12-29)

Where it differs from the text above:

- **No dialog kind of its own.** `Locator.start` asks through `Permissions.request` (kind 17) and goes on from `Allowed`
  and `Limited`. The scope's kind 19 is not used.
- **`LocateFor` has `App` alone.** `Sharing(title, text)` is added with its implementation, and with the Stop button of
  §6.4. There is no `stop()`: a locator stops at its drop.
- **No distance filter for `App`**: a position a second at the most, whether or not the device moved. The first positions
  are inexact, and a filter of ten metres holds back a more exact one of the same place. §2.5's ten metres are for
  `Sharing`.
- **`Off` is told before the permission** on every system: with location switched off a permission given would find
  nothing, and iOS says "denied" for it.
- **macOS** needs the app's `NSLocationWhenInUseUsageDescription` too: with none no prompt is shown and no answer comes,
  so the request is `Resources`.
- **Android 7 to 11** listen to the satellites' provider and the network's, and keep the more exact, until it is ten
  seconds old. With the approximate permission only, the network's alone.
- **The script's item** is `position:LAT,LON,METRES`, with commas, as the other items' numbers are.
- `accuracy` is -1 where Android gives none.
- **A position from up to ten seconds before the start is given.** For a device that lies still iOS gave one position,
  measured 0.26 s before the start, and no other for the next 14 s (seen in the iOS 26 Simulator): with none from before
  the start, a program waited in vain. `at` tells when it was measured.
- **Android with the approximate permission alone** lowers the request to low power and one position in ten minutes, from
  the Wi-Fi and the cells, and hands over the one it had as the request is made. Under the rule of ten seconds a Moto g35
  therefore gave none in 50 s. There a position from up to ten minutes before the start is given, and the last one the
  system knows is asked for at the start: the same phone then gave one at once, within 2000 m.

## 8. As implemented: `LocateFor.Sharing` (2026-12-31)

What §5 asked to be found out first, with a program that reads its locator on a thread of its own and connects to a
server every ten seconds:

- **A Moto g35 (Android 16), 23 minutes on, 16 of them from the lock of its screen**, carried about, on its battery, the
  last 8 of the 16 in deep Doze (`dumpsys deviceidle force-idle`): the thread, which wakes each half second, was never
  late by more than some milliseconds while the screen was locked, and 28 positions came. No wake lock is needed. Its
  network failed for 6 minutes, out of the Wi-Fi's reach on a phone without a SIM card, and came back by itself.
- **An iPhone 14 Plus (iOS 27.3), 22 minutes in the background in two stretches**, the screen locked for parts of both,
  the longest less than 9 minutes: no gap, and each connection made. An unbroken 15 minutes was not had.
- **A program that keeps the processor busy may be stopped by iOS.** The first one drew without end (100 % of a core, for
  which iOS wrote a `cpu_resource` report), and half a minute after the lock it ran no more, though its process was
  there. The same program with an idle window went on. The cause was not proved further.
- **Android's service does not keep a program whose activity is destroyed**: the window gets `Closed`, and the program
  ends, as it does without a service. Swiped away, the app ended, and the notification went with it. In the background
  the activity stays.

Where it differs from the text above:

- **`Sharing(title, text, stop)`**: the third text is the name of the notification's button (§6.4). Pressed, `next()` is
  `Err(Resources)`, and `Locator.stopped()` tells that it was the button. An empty name gives no button.
- **How often** (§2.5): the runtime gives a position when five seconds have passed since the one before and the device has
  moved by ten metres, *or its place is known more exactly by as much*: the first positions are inexact, and a filter of
  distance alone holds back a better one of the same place. One held back is kept, not dropped: a device that stops
  gives no other. The systems' own distance filters are not used.
- **The service's class** is `org.ceesafe.LocationService`. It and `Locate.java`, which have different class loaders, tell
  each other how the sharing is in the system property `ceesafe.location`.
- **The notification's channel** has the notification's title as its name, the only words there are in the user's
  language, and makes no sound.
- **Without `POST_NOTIFICATIONS`** (Android 13) the sharing goes on, and its notification does not show in the shade: a
  program that relies on the button asks for that permission first.
- **A scripted window** takes the item `stopsharing` for a press of the button, and does not ask how the app is packed.

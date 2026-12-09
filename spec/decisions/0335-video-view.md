# ADR 0335 — Video views: a video file played inside a window, under the program's own controls

- Status: **Accepted** by the owner, 2026-12-09 ("Go ahead with new ADR 0335 so that it plays like Maui does"), for
  Marivil's CeeUI port: MAUI's NativeVideoViewerPage plays a video inside the page, under a bar and a transport the
  app draws itself (play and pause, the time played, a scrubber, the length). The owner asked for the feature; the
  choices of §5 are the lead's, made as recommended, and stand until the owner changes them. ADR 0335 is claimed with
  the other CeeSafe sessions (ceetls-c2's next is 0336).
- Scope:
  - `lib/std/window.cee`: `VideoView`.
  - `runtime/hosted/ceesafe_rt_window.c`: the view on iOS and macOS (AVPlayer and AVPlayerLayer), and on Android
    (`runtime/android/org/ceesafe/window/Film.java`: MediaPlayer on a SurfaceView); the scripted view.
  - The interpreter needs nothing: a `VideoView` needs a `Window`, which the interpreter cannot open.
  - Documentation: type-system.md §26.13, `spec/api/std.md` (generated).
  - Tests: `tools/window_check.py`.

  It adds no language feature and no diagnostic, and changes no existing call. ADR 0273's `VideoPlayer.show` stays:
  the system's own player, where a program wants it, and where there is no `VideoView`.

## 1. Context

- **What there is.** ADR 0273 plays a video in the system's player over the app (`VideoPlayer.show`): AVKit's
  controller on iOS, an AVPlayerView window on macOS, a dialog with a VideoView on Android; Windows and Linux open the
  file in the system's app. Its controls are the system's, and on iOS AVKit's inline controls hid their scrubber
  (MAUI's reason for drawing its own). ADR 0273 §4 left "frames drawn by CeeUI" for later: a decoder on each system,
  and sound kept in time with the frames.
- **What ADR 0279 already has.** Call video shows the other side's video in layers under the window's pixels: from
  its first `place`, the window's content is a layer of its own above them and its alpha is honoured, so CeeUI leaves
  those rectangles transparent and draws the call's controls over them (iOS and macOS: sublayers of the host layer;
  Android: SurfaceViews in a parent behind the translucent window).
- **What is asked.** MAUI's viewer: black, a bar at the top (Back, who sent it and when, Share), the video fitted
  below it, and over the video's bottom a transport of the app's own: a play or pause button, the time played, a
  scrubber that seeks while it is dragged, and the length. The video plays with its sound, stops at its end, and can
  be played again.

## 2. Decision

### 2.1 `VideoView` (lib/std)

```ceesafe
var video = VideoView.open(mut window, path)?;   // loaded, paused at the start
video.place(Some(box));                          // where, in points; CeeUI leaves the box transparent
video.play();
video.pause();
video.seek(ms);                                  // to that time, in milliseconds
let at = video.position();                       // u64, milliseconds
let length = video.duration();                   // u64?, milliseconds: null until known
let on = video.playing();                        // false once paused, or at the end
let done = video.ended();                        // the end was reached (and nothing since)
// its drop stops it and takes it away
```

- **`VideoView.open(window, path)`** is `Result<VideoView, WindowError>`: the file at `path`, loaded, paused at its
  start, not yet shown. `Resources` when there is no file there, or four are open already (in the program);
  a file the system cannot play opens, shows nothing, and its `duration` stays null. `Unsupported` on Windows, Linux
  and FreeBSD (§5); `NotMainThread` off the window thread.
- **`place(box: WindowBox?)`**: the rectangle of the window, in points from its top left, where the video shows,
  fitted inside it at its own shape (never cut) and centred, the rest of the rectangle black; null hides it. It is
  a layer under the window's pixels, as ADR 0279's: CeeUI leaves the rectangle transparent (alpha 0) and draws over
  it. A view shows nothing until its first `place`.
- **`play()`** plays from where it is, with its sound; at the end it plays from the start. **`pause()`** stops it
  where it is. **`seek(ms)`** goes to that time (clamped to the length), as near as the system can (iOS and macOS
  exactly, with no tolerance; Android to the nearest frame, `SEEK_CLOSEST`), playing or paused as it was.
- **`position()`**, **`duration()`**, **`playing()`** and **`ended()`** read the player's state at once; they never
  block. `ended` is true from the end until the next `play` or `seek`; `playing` is false then.
- **No events.** A program that shows the time played redraws while it plays: it waits with a timeout (MAUI's
  transport moves four times a second) rather than taking an event.
- **The drop** stops the player and takes its layer away; with no other video under the window (a call's or another
  view's), the window's pixels are opaque again.

### 2.2 Sound

- **iOS:** the audio session's category is Playback while a view plays (the sound plays with the ring switch on
  silent, as in MAUI and every video app), and the program's earlier category is restored at its pause or drop;
  during a call (ADR 0277's session) the category is left as it is.
- **macOS and Android:** the system's output; Android's stream is music (`USAGE_MEDIA`).

### 2.3 Where

- **iOS and macOS:** an `AVPlayer` of an `AVPlayerItem` of the file's URL, shown by an `AVPlayerLayer`
  (`AVLayerVideoGravityResizeAspect`, a black background) in the window's host layer under its pixels, below a call's
  layers. AVFoundation is opened at the first call. The state is the item's (`status`, `duration`) and the player's
  (`currentTime`, `rate`); its end is `AVPlayerItemDidPlayToEndTimeNotification`'s, kept as a flag.
- **Android:** `Film.java`: a `MediaPlayer` (`setDataSource`, `prepareAsync`) on a SurfaceView in the parent behind
  the window that ADR 0279's call video uses (shared now, so either may make it), fitted inside the box from the
  video's size. The window is made translucent from the first `place`.
- **Elsewhere** (Windows, Linux, FreeBSD): `Unsupported` (§5); a program falls back to `VideoPlayer.show` or
  `Launcher.openFile`.

### 2.4 Scripted

A scripted window (`CEESAFE_WINDOW_SCRIPT`) has scripted views: `open` takes any file that is there (else
`Resources`); the length is `CEESAFE_VIDEO_LENGTH` milliseconds (default 10000); while playing, the position moves
with the monotonic clock; `ended` at the length. Each call is a line of `CEESAFE_VIDEO_DUMP`: `open PATH`, `place X Y
W H` or `hide`, `play`, `pause`, `seek MS`, `close`.

### 2.5 Tests

`tools/window_check.py`'s video view step, scripted: a missing file refused; play, a seek, the position moving and
stopping at a pause; the end; the dump. Checked by hand on the iPhone, the Mac and the Moto in Marivil's viewer.

## 3. Consequences

- MAUI's viewer can be matched: the video, the app's own transport over it, sound, the end, a replay.
- A program owns the controls, so it must redraw while the video plays: a frame every quarter second or so.
- Windows and Linux keep the system's player until a later ADR (§5).

## 4. Alternatives

- **Frames drawn by CeeUI** (ADR 0273 §4): a decoder on each system, frames copied into the CeeUI image each frame,
  and the sound kept in time with them. Far more work, more power, and no better here: the layer under the window is
  what call video already does, and the system keeps picture and sound together.
- **The system's controls, embedded** (AVPlayerViewController as a child, Android's MediaController): what ADR 0273
  avoided for MAUI's reason: iOS hid the inline scrubber, and the two systems' controls look nothing alike.
- **Events for the time played and the end:** would need a wake from the player's threads into the window's wait;
  polling while the program redraws anyway is simpler and enough.

## 5. Questions (decided by the lead, as recommended)

1. **Windows and Linux:** `Unsupported` now. Windows could use Media Foundation's IMFMediaEngine under a
   DirectComposition visual, and Linux GStreamer; neither has a layer under the window's pixels yet (ADR 0279 is
   `Unsupported` there too). A later ADR, with call video's.
2. **Several at once:** up to four per window (a chat's inline videos, later), though Marivil shows one.
3. **iOS's ring switch:** a video plays its sound on silent (Playback), as MAUI's and every video app's do.

## 6. Implementation (2026-12-09)

- **lib/std** (`window.cee`): `VideoView` over five runtime calls (`ceesafe_video_view_open`, `_place`, `_set`, `_get`,
  `_close`); `set` and `get` are `@effects()` (they hand an order to the player or read its state, and never wait).
- **The runtime** (`ceesafe_rt_window.c`): a table of four views. A scripted window's are the runtime's own (§2.4).
  - **iOS and macOS:** AVFoundation through the voice notes' loader. The `AVPlayer` (`actionAtItemEnd` Pause) and its
    `AVPlayerLayer` are made where `open` is called; the layer is inserted at index 0 of call video's host layer, its
    frame set and the window's pixels given their alpha (`cee_video_content`) on the main thread. The state is read
    from the item's `status` and `duration` and the player's `currentTime` and `rate` (`CMTime` through
    `objc_msgSend_stret` on Intel Macs); the end is the time at the length with the rate 0. A seek has no tolerance.
    Closing makes the pixels opaque again only when no other view is placed and no call video runs.
  - **Android:** `Film.java`: four slots of a `MediaPlayer` (`USAGE_MEDIA`, `CONTENT_TYPE_MOVIE`, `prepareAsync`; a
    play or seek before it is prepared is kept and done then) and a `SurfaceView` added first to `Under.java`'s parent
    (under call video's), fitted from `onVideoSizeChanged`. `Under.java` is call video's parent behind the window,
    taken out of `CallVideo.java` and counted, so the window stays translucent while either uses it.
- **Tests:** `tools/window_check.py`'s video views step (scripted).
- **Checked by hand:** macOS 27 (arm64): a 6 s H.264 clip with sound in a 600 by 380 box of a 640 by 480 window
  whose frame is transparent but for a bar: fitted with black above and below, the bar drawn over it; played, sought
  to 4 s, paused (the position held), played again, and ended at 6000 ms. The iOS 26 Simulator (iPhone 17): the
  same clip in a 350 by 300 box under a transparent frame, with the same seek, pause, play and end. The Android
  emulator (API 37, arm64): the same, through `Film.java` (the seek to the nearest frame, 4000 ms). The runtime compiles with `-Werror` for
  macOS (arm64 and x86_64), iOS and Android. Marivil's viewer: its app test, through its host's interface.

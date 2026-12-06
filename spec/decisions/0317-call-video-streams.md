# ADR 0317 — Call video from several people: one decoder and one view for each

- Status: **Accepted** 2026-12-06 (the owner, after the device test: "It's working well"), implemented the same
  day for iOS, macOS and Android, tested on the owner's iPhone and Moto (§5). Raised by Marivil's CeeUI port: a group's call (the MAUI app's rooms, a mesh of up
  to four) with video shows each other member's camera in a tile of its own. `CallVideo` (ADR 0279) decodes and shows
  one other side's video, so the port joins a video room with voice only. The owner: "Go ahead" (2026-12-06).
- Scope: `lib/std/window.cee` (`CallVideo.showFrom`, `placeStream`, `endStream`), `runtime/hosted/ceesafe_rt_window.c`
  (iOS and macOS: a display layer and a format for each stream; `ceesafe_call_video_show_stream`, `place`'s `which`),
  `runtime/android/org/ceesafe/window/CallVideo.java` (a decoder, a thread and a SurfaceView for each stream),
  `tools/gen_android_dex.py`'s output, type-system.md §26.13, `spec/api/std.md` (generated), `tools/window_check.py`.
  No language, emitter or interpreter change.

## 1. Context

- **What a person sees.** In a group's video call each other member's camera fills a tile of its own: two people
  side by side, three or four in a grid. Each tile shows that member's video as it comes; a member who leaves takes
  their tile away.
- **The MAUI app** (`IosGroupCallEngine`, `AndroidGroupCallEngine`) encodes the camera once (720 by 1280, 1.8 Mbit/s
  at most for all the links together) and sends the same frames on every link. It decodes each member's video on its
  own decoder (VideoToolbox, MediaCodec) into that member's view.
- **What CeeSafe has.** `CallVideo` (ADR 0279) gives the encoder's frames to the program, which may send them on as
  many links as it likes: the sending side needs nothing new. It has one decoder and one remote layer:
  `show(accessUnit)` decodes into it, `place(remote, preview)` puts it and the camera's preview in the window. A
  second member's frames given to `show` would start the one decoder again on each change of member, and show both
  in one place.

## 2. Decision

```
var video = CallVideo.start(mut window, VideoSettings.call())?;   // as ADR 0279: one camera, one encoder
// for each member's link k (0 to 3), its access units as webrtc's assembler gives them:
if (!video.showFrom(k, unit.view())) { link.requestKeyframe(); }   // false while that decoder waits for a keyframe
video.placeStream(k, Some(tile));                                   // where member k's video is; null hides it
video.place(null, Some(preview));                                   // the camera's preview, as before
video.endStream(k);                                                 // member k left: its decoder and view go
```

- A call video has up to four remote **streams**, numbered 0 to 3. Each has its own decoder and its own view, as
  ADR 0279's remote video has: frames are dropped until its first SPS and PPS, a new SPS starts a new format, and its
  `showFrom` is false while it waits for a keyframe. A stream exists from its first `showFrom` or its first
  `placeStream` that shows it (one that hides a stream not yet made does not make it). On iOS and macOS its layers
  are made on the main thread: a `showFrom` from another thread before they are drops its unit (false), and the
  program's keyframe request brings the next.
- `showFrom(stream, accessUnit)` is ADR 0279's `show` for that stream; `show(accessUnit)` is `showFrom(0, ...)`.
- `placeStream(stream, box)` puts that stream's view at a rectangle of the window, in points, or hides it (null);
  `place(remote, preview)` places stream 0 and the preview, as before. Each view fills its rectangle as ADR 0279's
  remote video does (never cutting more than 40% of the picture across). All the streams' views are under the
  window's pixels and under the preview.
- `endStream(stream)` stops that stream's decoder and takes its view away; the stream may be used again, from a new
  first keyframe. `stop` (or the call video's drop) ends them all.
- A stream number above 3 does nothing (`showFrom` is false).
- **iOS and macOS**: an AVSampleBufferDisplayLayer and a CMVideoFormatDescription for each stream, made at its first
  use, in the layer that holds ADR 0279's remote layer; stream 0 is that layer.
- **Android**: a decoder (MediaCodec), its thread and queue, and a SurfaceView for each stream, as ADR 0279's one
  remote video; the views are in the same parent, behind the window, the preview over them.
- **Elsewhere**: `Unsupported`, as `CallVideo.start` is.

## 3. Alternatives

- **A `CallVideo` for each member**: each would start its own camera and encoder. The camera is the system's one
  resource, and the MAUI app encodes once for all links.
- **A separate `VideoDecoder` type** whose views the program places: the decoders and the views belong to the call's
  layers, under the window and with the preview, which `CallVideo` already owns; a second owner of those layers would
  have to agree with it about their order.
- **One picture of all the members** (the program composing the tiles): every frame would be decoded to memory,
  composed and shown again, where the system now decodes straight to the screen.
- **More than four streams**: the MAUI app's rooms hold four people, so three others; four leaves one spare. Each
  stream is a hardware decoder, of which phones have few.

## 4. Questions

- None open.

## 5. Testing

- `tools/window_check.py` (2026-12-06, `--compiler out/ceesafec`): `showFrom`, `placeStream` and `endStream`
  compiled, a scripted window's call video `Unsupported`; 71 checks, 0 problems. `tools/spec_check.py`: 0 problems.
  The runtime compiles without warnings (`-Wall -Wextra`) for macOS and iOS; the Android classes build into the dex.
- Marivil's port (its group calls' mesh carrying video, each member a stream, placed in tiles), built with this
  branch's compiler: its 38 tests pass against the test server.
- On the owner's devices (2026-12-06): a group video call between the port on the iPhone and the port on the Moto,
  each showing the other's video in its tile (stream 0) with its own preview over it: "It's working well".
- Not run: three or four members (streams 1 to 3 at once), a member leaving mid-call (`endStream`), macOS.

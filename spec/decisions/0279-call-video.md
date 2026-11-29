# ADR 0279 — Call video: the camera encoded as H.264, the other side's shown by the system under the window

- Status: **Accepted** 2026-11-29, for Marivil's CeeUI port (its phase 5, calls: video after audio, ADRs 0277 and
  0278). The owner chose the system's layer under CeeUI's pixels for the other side's video (§3).
- Scope: `lib/std/window.cee` (`CallVideo`, `VideoSettings`, `EncodedFrame`), `runtime/hosted/ceesafe_rt_window.c`
  (`ceesafe_call_video_*`; the window's content in a layer of its own above the video), an Android class
  (`CallVideo.java`), `tools/gen_android_dex.py`, `src/backend/c_backend.cee` (the window runtime is linked for
  `ceesafe_call_video_`), type-system.md §26.13, `spec/api/std.md`, `tools/window_check.py`.

## 1. Context

- A video call sends the camera as H.264 and shows the other side's H.264. The MAUI app (surveyed in Marivil's
  PORT-PLAN, "Video") encodes with VideoToolbox on iOS and MediaCodec on Android (Constrained Baseline, portrait, a
  real capture clock, SPS and PPS before every IDR, an IDR on request), decodes and shows with an
  AVSampleBufferDisplayLayer on iOS and a MediaCodec decoder to a surface on Android, and previews the camera with the
  system's preview layer. RTP, RTCP and their repairs are CeeSafeLibs' `rtp` and `webrtc` (H.264 packetization, NACK,
  RTX, PLI); this ADR is the part only the system can do: the camera, the codecs and the screen.
- CeeUI draws a window in software and presents its pixels (`Window.present`). Video at 30 frames a second, full
  screen on a phone, is the system's hardware's to decode and to put on the screen.

## 2. Decision

```
var video = CallVideo.start(mut window, VideoSettings.call())?;   // the camera's permission, then the front camera
while (video.take() is Some(f)) {                                  // the encoder's frames: Annex B, 90 kHz times
    session.sendVideo(f.data.view(), f.timestamp, now);
}
video.show(frame.data.view());                // the other side's access unit, decoded and shown by the system
video.place(Some(remote), Some(preview));     // where, in points; CeeUI leaves those rectangles transparent
video.requestKeyframe();                      // a PLI came
video.setBitrate(900000);                     // the receiver's reports and REMB
video.setCamera(false);                       // the camera off: no frames, the preview hidden
```

- **Sending**: the front camera at `VideoSettings`' size and rate (`call()`: 720 by 1280 portrait, 30 a second,
  1.5 Mbit/s; the phones take their camera's whole 4:3 view, sent as 960 by 1280), encoded by the system as H.264 Constrained Baseline in real time, no frame reordering, an IDR at the
  start, on `requestKeyframe` and otherwise every 300 frames. `take` gives each encoded frame as an Annex B access unit
  (00 00 00 01 before each NAL unit; the SPS and PPS before each IDR), with `keyframe` and its RTP timestamp at 90 kHz
  from the capture clock. At most eight frames wait; a ninth drops the oldest and makes the next an IDR. iOS sends the
  front camera upright and mirrored, as the MAUI app does; macOS its camera as it is (the receiver takes any size).
- **Receiving**: `show` takes an access unit as `webrtc`'s assembler gives it: frames are dropped until an SPS and
  PPS have come, and a new SPS (another size) starts a new format. The system decodes it and shows it in the remote
  rectangle at once (the program paces), filling it but never cutting more than 40% of the picture across: shapes
  that differ more (a landscape camera in a portrait window) fill part of the way, the rest black bars (the owner's
  choice, after both filling and fitting were tried).
- **Where**: `place(remote, preview)` puts the remote video and the camera's preview (mirrored) at rectangles of the
  window, in points; null hides one. They are layers under the window's pixels: from the first `place`, the window's
  content is a layer of its own above them, and its pixels' alpha is honoured, so CeeUI leaves the rectangles
  transparent (alpha 0) and draws the call's controls over them.
- **iOS and macOS**: AVCaptureSession, an AVCaptureVideoDataOutput of NV12 on a serial queue, VTCompressionSession
  (its frames' AVCC converted to Annex B; the parameter sets from the format description before an IDR);
  AVSampleBufferDisplayLayer for the remote video (Annex B to AVCC, CMVideoFormatDescription from the parameter
  sets, each sample shown at once); AVCaptureVideoPreviewLayer for the preview. AVFoundation, CoreMedia and
  VideoToolbox are opened at the first call, so no program links them. iOS's audio session is the call's (ADR 0277),
  and the capture session does not configure it.
- **Android**: `CallVideo.java`: Camera2's front camera into an ImageReader (YUV 4:2:0), each frame turned upright
  (portrait, by the sensor's orientation) into the encoder's NV12 or I420 and fed to a MediaCodec H.264 encoder
  (Baseline, level 3.1, CBR where offered); its output, the codec's parameter sets before each keyframe, waits for
  the program. A MediaCodec decoder, configured from the first SPS and PPS, shows the other side's video, and the
  camera's preview goes to a second surface; from API level 33 both are child surfaces of the window's
  (SurfaceControl, under its own layer, SurfaceViews behind the window, in a parent that keeps their transparent-region request (the system otherwise
  leaves the window undrawn over them, the call's controls with it), placed in the presented frame's pixels (the
  window's surface is scaled from the frame's size to the screen's, and its children with it). The window is
  made translucent and presented as RGBA while the video shows. After the decoder starts it drops frames until a
  keyframe, and `show` says so, so that the program asks for one. `requestKeyframe` is
  `PARAMETER_KEY_REQUEST_SYNC_FRAME`, the bitrate `PARAMETER_KEY_VIDEO_BITRATE`.
- **The permission** is the camera's, dialog kind 15 (the code scanner's, ADR 0274), now on macOS too: asked once,
  `Resources` when refused.
- **Elsewhere** (Windows, Linux, FreeBSD): `Unsupported`; the interpreter has no window.

## 3. Alternatives

- **Frames decoded to pixels and drawn by CeeUI** (the owner chose against it, 2026-11-29): every layer of CeeUI's
  composes with them (rounded corners, animations), the same on every system, but the window's software raster would
  repaint the video at 30 frames a second, full screen on a phone: CPU and battery the system's own layer does not
  spend.
- **The encoder's raw frames to the program** (YUV), encoded in CeeSafe: no H.264 encoder in CeeSafe can match the
  system's hardware one, and the MAUI app uses the system's.
- **A CeeSafe callback on the capture thread**: as for call audio (ADR 0277), the system's threads must not wait on
  CeeSafe; frames wait in the runtime instead.

## 4. Questions

- Answered: the system's layer under CeeUI's pixels (the owner, 2026-11-29). The front camera only and no camera
  switch, as the MAUI app; its resolution ladder (720p down to 180x320 as the bitrate falls) is the program's, by
  `setBitrate` now and a size change later if a call needs it.

## 5. Testing

- `tools/window_check.py`: every method compiled, and a scripted window's refused camera.
- On the Mac (2026-11-29): a program encoding its camera and showing its own frames decoded (a loop through `take`
  and `show`), the window transparent but for a red bar: 339 to 343 frames in 11.8 s of capture (29 a second), every
  one shown, 4 keyframes (the first, one asked, the 300-frame backstop), about 1.6 Mbit/s for the 1.5 asked; the
  decoded camera filled the window under its pixels, the preview top right, the bar opaque over both. The first try
  showed black: macOS presents through IOSurfaces, which the window's layer showed as opaque; while the video shows,
  it presents images that keep their alpha.
- Marivil's port on the Mac in a video call with the MAUI app on the owner's iPhone (2026-11-29), each side calling
  the other: video both ways ("Perfect! It worked.").
- The iPhone's port in video calls with the Mac's (2026-11-29), answered in the app or on iOS's call screen: video both
  ways ("It's working").
- The Moto's port with the Mac's (2026-11-29): video both ways; on the way the window's controls were cut away over
  the video (the transparent-region request), the video and the preview were placed in the screen's pixels rather
  than the frame's (found by the system's own layer list), and the first picture waited 10 s for the encoder's
  periodic keyframe (the decoder now asks). Filling the screen whatever the shapes looked zoomed in; filling with at
  most 40% cut, and the phones' whole 4:3 view, "All look good" on the Moto, the iPhone and the Mac.

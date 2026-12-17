# ADR 0374 — A video's length, a smaller video, and a recording with a limit

- Status: **Accepted and implemented** (the owner, releasing it: "Yes release CeeSafe version 0.95.104"); proposed 2026-12-17 on the branch `feat/video-files`, for Marivil's CeeUI port (its MAUI app
  makes an iPhone's videos smaller before they are sent, and has round video notes of a minute at most).
- Scope: `lib/std/photo.cee` (`VideoFile`), `lib/std/window.cee` (`MediaPicker.captureVideo`),
  `runtime/hosted/ceesafe_rt_image.c`, `ceesafe_rt_window.c` (the capture dialog's limit), `Photos.java`, `Picker.java`,
  type-system.md §26.13 and §26.24, `spec/api/std.md`, `tools/window_check.py`.

## 1. Context

- An iPhone's camera writes about 100 MB a minute; a chat's video needs a tenth of it. ADR 0266 makes a photo smaller, and
  nothing made a video so.
- A program that takes short videos alone could neither tell the camera nor find out how long one is.

## 2. Decision

1. **`VideoFile.milliseconds(from)`** on Apple's systems and Android.
2. **`VideoFile.shrink(from, to, longest, seconds)`** on Apple's systems, with `AVAssetExportSession`: its sizes are fixed,
   so `longest` picks the largest within it. `seconds` keeps the beginning alone. The location goes
   (`metadataItemFilterForSharing`), as `PhotoFile.shrink` drops a photo's metadata.
3. **The call waits.** The programs that need it have a thread for it (`Async.blocking`), as with the photos.
4. **Android: `Unsupported`**: the phone has no exporter for its apps, only the codecs (`MediaCodec`); its cameras write a
   tenth of an iPhone's size already. Windows (Media Foundation) and Linux wait for a program that needs them.
5. **`MediaPicker.captureVideo(window, seconds)`**: the camera stops by itself. A name of its own, since a limit means
   nothing for a photo.

## 3. Options not taken

- **A transcoder over `MediaCodec`**: a surface, GL and a muxer, for a small gain on files that are small.
- **Progress, or an end from outside**: no program has asked; a later function can give both.

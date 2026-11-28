# ADR 0277 — Call audio: the microphone and the speaker at once, with the system's echo cancellation

- Status: **Accepted** 2026-11-28, for Marivil's CeeUI port (its phase 5, calls; the owner chose WebRTC and Opus in
  CeeSafe, as the MAUI app does in C#, and the phones and macOS for its features). Implemented the same day (§5).
- Scope: `lib/std/window.cee` (`CallAudio`), `runtime/hosted/ceesafe_rt_window.c` (`ceesafe_call_audio_*`),
  `runtime/android/org/ceesafe/window/CallAudio.java` (new), `tools/gen_android_dex.py`, `src/backend/c_backend.cee`
  (the window runtime is linked for `ceesafe_call_audio_`), type-system.md §26.13, `spec/api/std.md`,
  `tools/window_check.py`.

## 1. Context

- A call plays the other side's voice while it records this side's, and the speaker's sound must not go back to the
  other side: the system's echo canceller, which knows what it plays, takes it out. Voice notes (ADR 0272) record or
  play files, one at a time.
- The MAUI app uses iOS's audio unit with voice processing and Android's AudioRecord from `VOICE_COMMUNICATION` with
  the platform's echo canceller, and feeds 20 ms frames of 48 kHz mono PCM to its Opus coder.

## 2. Decision

```
var audio = CallAudio.start(mut window, false)?;   // the microphone's permission; the earpiece
let n = audio.read(mut mic[..]);                   // captured since the last call
let taken = audio.write(decoded[..]);              // to play; audio.queued() says how much waits
audio.setMuted(true);
audio.setSpeaker(true);
```

- **Samples**: 48 kHz, mono, `i16`, both ways. Two rings of a second each sit between the program and the system's
  audio threads; `read` and `write` never wait, so an app's event loop or a call's task moves 20 ms at a time. Where
  the speaker runs out, it plays silence; where the capture ring is full, the oldest samples go. `read`, `write`,
  `queued`, `setMuted` and `setSpeaker` have no effects (`@effects()`), so async code calls them; `start` and the
  drop (which stops the system's audio) may wait, as any call into the system may.
- **iOS and macOS**: one VoiceProcessingIO audio unit (AudioToolbox, opened at the first call, so no program links
  it), input and output enabled, 16-bit mono at 48 kHz on the program's side; its input callback renders the processed
  microphone into the capture ring, its render callback drains the play ring. iOS's audio session is PlayAndRecord in
  VoiceChat mode, Bluetooth headsets allowed, at 48 kHz, the loudspeaker by `overrideOutputAudioPort`.
- **Android**: `CallAudio.java`: the AudioManager in `MODE_IN_COMMUNICATION`, an AudioRecord from
  `VOICE_COMMUNICATION` with the AcousticEchoCanceler, NoiseSuppressor and AutomaticGainControl the device has, an
  AudioTrack of `USAGE_VOICE_COMMUNICATION` in the same audio session, a thread for each; the loudspeaker or the
  earpiece by `setCommunicationDevice` (API level 31) or `setSpeakerphoneOn`. Stopping puts the mode back.
- **The permission** is the microphone's, dialog kind 13, as for a voice note (the packer's `--microphone`).
- **Elsewhere** (Windows, Linux, FreeBSD): `Unsupported`, as for voice notes; the interpreter has no window.

## 3. Alternatives

- **A callback into CeeSafe on the audio thread**: real-time threads must not allocate or block, which safe code
  cannot promise; the rings keep CeeSafe on its own threads.
- **Separate recorder and player streams** without voice processing: no echo cancellation, so the other side hears
  itself.

## 4. Questions

- None open: the phones and macOS, as for the port's other features; 48 kHz mono, as the MAUI app sends.

## 5. Testing

- `tools/window_check.py`: every method compiled, and a scripted window's refused microphone.
- On the Mac (2026-11-28): a program playing a 440 Hz tone while reading the microphone got 48,000 samples a second
  each way and the tone cancelled from the capture (its level 0 after the first half second); with the program silent,
  speech from another program through the same speakers was captured (level 60 to 180). The phones are checked with
  Marivil's calls.

# ADR 0281 — Call audio on Windows

- Status: **Accepted** 2026-11-30. The owner chose voice for Cee Support's sessions between macOS and Windows, with
  CeeSafe first ("CeeSafe ADR, then voice"): `CallAudio` (ADR 0277) was `Unsupported` on Windows.
- Scope: `runtime/hosted/ceesafe_rt_window.c` (`ceesafe_call_audio_*` on Windows; the microphone's permission, the
  dialogs' kind 13, on Windows), lib/std's `CallAudio` documentation, type-system.md §26.13. No change to the API.

## 1. Context

`CallAudio` gives a call's microphone and speaker at once, 48 kHz mono `i16`, through the system's voice processing,
on iOS, macOS and Android (ADR 0277). Cee Support's desktop sessions run between macOS and Windows, so voice in them
needs Windows' half. A call's audio needs the echo of what plays taken out of what the microphone hears; Windows gives
that in its Voice Capture DSP (`CLSID_CWMAudioAEC`), a DirectX Media Object that every Windows since Vista has, x64
and arm64 alike.

## 2. Decision

- **Capture**: the Voice Capture DSP in system mode (`MFPKEY_WMAAECMA_SYSTEM_MODE` = `SINGLE_CHANNEL_AEC`). It opens
  the default microphone itself and listens to the default output, whose echo it cancels, with its noise suppressor
  and gain control. Its output is set to 16 kHz mono PCM (what it gives), read every 10 ms through an `IMediaBuffer`
  of the runtime's, and interpolated to 48 kHz (each step in thirds) into the capture ring.
- **Playback**: WASAPI on the default output (`eRender`, `eConsole`, as the DSP listens to), shared mode, 48 kHz mono
  16-bit with `AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | SRC_DEFAULT_QUALITY` (the system converts to the device's own
  format), 200 ms of buffer, filled from the play ring each 10 ms, silence when it is empty.
- **One thread of the runtime's** turns both, in the multithreaded apartment; the program's thread meets it through
  the two one-producer, one-consumer rings that Apple's side has (a second each way), their counters published after
  full barriers (`MemoryBarrier`), which cl, clang and gcc all have.
- **No link flags**: COM's functions come from ole32.dll at first use (as the file dialogs' do, ADR 0146) and the
  GUIDs are written in the runtime, so no program needs `uuid`, `ole32`, `msdmo` or `ksuser`.
- **The microphone's permission**: a desktop program is not asked; the system's privacy settings allow its
  microphone or not. The dialogs' kind 13 answers granted on Windows, and a refusal, or no device, is `Resources`
  when `start` opens the DSP or the output.
- `setSpeaker` does nothing (a desktop plays through its output); `setMuted` makes `read` give zeros. One call at a
  time, as elsewhere.

## 3. Alternatives

- **A communications-category WASAPI capture stream** (`AudioCategory_Communications`), relying on the device's
  driver for echo cancellation: whether there is any depends on the driver.
- **Echo cancellation in CeeSafe** (a WebRTC-style AEC over WASAPI's capture and the render's loopback): far more
  code, for what Windows gives.

## 4. Questions

- None open.

## 5. Testing

- 2026-11-30, a program (`CallAudio.startGranted`, 2 s of the microphone, 2 s with a 440 Hz tone written to play,
  0.6 s muted) built by this branch's compiler, made from its C seed:
  - Windows 11 x64 (a laptop's own microphone and speakers; MinGW gcc 16.2): it started; the microphone gave its
    samples (rms 890 in a quiet room); while the tone played through the laptop's speakers the microphone's rms was
    284, the tone's echo cancelled; muted, 82 (what was captured before); the play ring drained to 0.
  - Windows 11 arm64 (Parallels; MSVC 18, cl /W4 /WX on the runtime): it started; samples came (rms 20, the virtual
    microphone's), muted 0, the play ring drained to 0.
- The window runtime compiles with gcc `-Wall -Wextra -Werror` and cl `/W4 /WX` (arm64).

# ADR 0282 — Desktop sound: what the computer plays, without this program's own

- Status: **Accepted** 2026-11-30. The owner asked for the shared computer's sound in Cee Support's sessions, turned
  on and off by the person helping, on Windows and macOS both ("Both before testing").
- Scope: lib/std (`DesktopSound`), `runtime/hosted/ceesafe_rt_window.c` (`ceesafe_desktop_sound_*`), type-system.md
  §26.13.

## 1. Context

A desktop-sharing program sends the shared computer's sound with its picture. Cee Support's helper also plays a
call's audio (ADR 0277, 0281) on that computer: what the other side says. Sent back with the computer's sound, the
other side would hear itself. So the capture must leave out the program's own sound, which both systems can do.

## 2. Decision

```ceesafe
var sound = DesktopSound.start()?;   // Resources when the system refuses (no permission, no output)
let n = sound.read(mut samples[..]); // 48 kHz mono i16 played since; never waits
```

- **Windows 10 2004 or later**: `ActivateAudioInterfaceAsync` on `VAD\Process_Loopback` with
  `AUDIOCLIENT_ACTIVATION_PARAMS` of process loopback, this process's id, `EXCLUDE_TARGET_PROCESS_TREE`: the output's
  mix without this process and its children. A shared stream with `AUDCLNT_STREAMFLAGS_LOOPBACK`, 48 kHz stereo 16-bit
  (made mono), read by a runtime thread every 10 ms into a second's ring. The completion handler is the runtime's
  agile COM object; mmdevapi.dll's function is found at first use, so an older Windows is `Unsupported` and no
  program needs a link flag.
- **macOS 13 or later**: an `SCStream` of the main display with `capturesAudio` and `excludesCurrentProcessAudio`,
  48 kHz mono, its picture 2 × 2 at a frame a second (a stream always has one; its frames are dropped); its audio
  sample buffers are taken on a queue of the runtime's into the ring (float or 16-bit, planar or not). The process
  needs the Screen Recording permission (`CGPreflightScreenCaptureAccess`); without it, `Resources`.
- Elsewhere `Unsupported`. One capture at a time; the drop stops it.

## 3. Alternatives

- **The whole output's loopback** (`AUDCLNT_STREAMFLAGS_LOOPBACK` on the render endpoint): it includes the program's
  own call audio, so the other side hears itself.
- **Excluding by application on macOS** (`SCContentFilter` without the program's app): a helper process without an
  app bundle is not one of ScreenCaptureKit's applications.

## 4. Questions

- None open.

## 5. Testing

- 2026-11-30, a program that starts a `DesktopSound`, plays a tone through its own `CallAudio`, then has another
  program play a sound:
  - macOS 27 (arm64): this program's tone captured as silence (rms 0); `afplay`'s sound captured (rms 896).
  - Windows 11 x64: started and captured (another program was playing throughout, so the exclusion was not measured
    there).
- Cee Support (its version 4 sessions): a laptop's YouTube sound heard on the Mac helping it (the owner, 2026-11-30).
- The window runtime compiles with clang `-Wall -Wextra -Wcast-qual -Werror` (macOS), gcc `-Wall -Wextra -Werror`
  (Windows x64) and cl `/W4 /WX` (Windows arm64).

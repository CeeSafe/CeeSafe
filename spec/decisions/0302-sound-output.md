# ADR 0302 — Sound output: a stereo stream to the speakers

- Status: **Accepted** by the owner, 2026-12-03 ("Accept as proposed"), its three questions as proposed; implemented
  for macOS and Linux, with Windows a later step. Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), a virtual machine
  manager written in CeeSafe: its guests (Windows through a USB speaker, Linux through it or a future virtio-sound)
  play 48 kHz 16-bit stereo, which the engine must hand to the Mac's output as it arrives. std had no way to.
- Scope: lib/std `window.cee` (`SoundOutput`, beside `CallAudio` and `DesktopSound`); the hosted window runtime
  (`ceesafe_rt_window.c`: `ceesafe_sound_output_*`), which the C backend links for a program that uses them
  (`c_backend.cee`, as it does for `ceesafe_desktop_*`); type-system.md §26.13; `spec/api/std.md`; the corpus
  (check-pass/sound-output). No language change.

## 1. Context

What std plays today:

- **`AudioPlayer`** (ADR 0272) plays a file the system decodes. A VM's sound is a live stream, not a file.
- **`CallAudio`** (ADR 0277, 0281, 0288) plays and records at once, **mono**, through the system's **voice
  processing** (echo canceller, noise suppressor, automatic gain), and asks the **microphone's permission** first (on
  macOS a prompt; CallAudio cannot be had without it). Music and a guest's system sounds come out of it as a phone
  call does: mono, gain-ridden, ducking the Mac's other sound; and a VM that never records must not ask for the
  microphone.
- **`DesktopSound`** (ADR 0282) captures what the computer plays; it plays nothing.

So a program that makes its own sound (a VM, a synthesizer, a game, an emulator) has no output in std.

What the systems offer without a permission:

- **macOS**: an AudioUnit of type `kAudioUnitType_Output`, subtype `kAudioUnitSubType_DefaultOutput` (AudioToolbox,
  which the runtime already opens for CallAudio): the default output device, following the user's choice of device
  as it changes, a render callback on the system's audio thread asking for frames. No permission, no prompt.
- **Windows**: WASAPI on the default render endpoint, shared mode, event-driven (as CallAudio's player, ADR 0281).
- **Linux**: a PipeWire playback stream (as ADR 0288's), else `Unsupported`.

## 2. Decision

```ceesafe
var out = SoundOutput.start(48000, 2)?;   // the default output; Resources when there is none
let taken = out.write(samples[..]);       // interleaved i16; never waits; fewer taken when the ring is full
let waiting = out.queued();               // frames not yet played
out.setVolume(0.5);                       // 0.0 to 1.0, applied by the runtime
```

- **`SoundOutput.start(rate: u32, channels: u32) -> Result<SoundOutput, WindowError>`**: rates 8000 to 192000,
  one or two channels (`Unsupported` otherwise). The runtime asks the system for that format and converts where the
  device's differs (the systems do: AudioUnit's converter, WASAPI's `AUTOCONVERTPCM`, PipeWire's adapter).
- **`write(samples: Slice<i16>) -> usize`**: interleaved 16-bit samples into a ring of a second's frames; how many
  samples were taken. Never waits, as CallAudio's `write`: a producer paced by its own clock (a guest's) keeps
  writing; the caller decides what to do with what did not fit.
- **`queued() -> usize`**: frames written and not yet played, for a caller that keeps latency low (CeeVM keeps
  about 40 ms).
- **When the ring runs dry** the system's callback plays silence (no click from repeated samples) and counts it
  (`underruns() -> u64`), so a program can grow its buffering.
- **`setVolume(v: f32)`**, **`setMuted(on: bool)`**: the stream's own, not the system's.
- **The drop** stops the stream and gives the device back. Several outputs may exist at once (each its own stream;
  the system mixes them).
- **No window needed**: a command-line engine (CeeVM's is one) plays. Not in the interpreter (`Unsupported`).
- **Windows**: WASAPI as CallAudio's player, a later step; `Unsupported` until then.
- **iOS and Android**: `Unsupported` in this ADR (their audio sessions and AudioTrack would come with a need).
  **FreeBSD**: `Unsupported`.

## 3. Alternatives

- **CallAudio with a flag to skip voice processing and the microphone.** It is a call's two-way audio by design (its
  ring, its permission, its routing to the earpiece on phones); a flag would make it two things.
- **Writing to a file and `AudioPlayer`.** Seconds of latency, and a file per sound.
- **CeeVM with its own C.** CeeSafe apps have no C of their own; the runtime is where the systems are reached.
- **AudioQueue on macOS** in place of an AudioUnit: it adds its own buffering (latency) and still needs the same
  converter; the AudioUnit is what CallAudio's runtime code already loads.

## 4. Questions

1. Float samples (`Slice<f32>`) as well as `i16`? Proposed: `i16` only now; f32 when a program needs it.
2. Choosing an output device (not only the default)? Proposed: the default only, following the user's choice.
3. Recording (a guest's microphone) as a `SoundInput` in the same ADR? Proposed: later, its own ADR, since it brings
   the microphone permission.

## 5. Testing

Done 2026-12-03:

- macOS 27 (arm64): check-pass/sound-output run (muted, so the test makes no sound): 12,288 frames played in
  250 ms against 12,034 expected (the unit pulls in blocks); a write past the full ring took fewer samples at once;
  `underruns()` counted once it ran dry.
- Ubuntu 26.04 (arm64, PipeWire 1.x, its Dummy Output as the default sink): the same program, built from the C it
  emits for Linux: 11,776 frames played in 250 ms against 12,008 expected; the full ring and the underruns as on
  macOS.
- The window runtime compiles with clang `-Wall -Wextra -Wcast-qual -Werror` (macOS) and gcc 15
  `-Wall -Wextra -Werror` (Ubuntu).

Planned:

- A program that plays a 440 Hz tone for two seconds through `SoundOutput` while `DesktopSound` (ADR 0282, from
  another process) captures it: the tone's frequency and length within 1%; `underruns()` 0 when written ahead.
- `write` past a full ring takes fewer samples and does not block; `queued` falls as it plays.
- CeeVM: a Windows guest's sound through its USB speaker heard on the Mac (the owner).
- The window runtime compiles with the same warning flags as before (clang, gcc, cl).

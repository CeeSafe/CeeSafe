# ADR 0288 — Call audio, desktop sound and the clipboard on Linux

- Status: **Accepted** 2026-12-01. The owner noted that Cee Support had no clipboard, voice or microphone on Linux
  after ADR 0286 ("We have not added clipboard/voice/microphone support on linux").
- Scope: `runtime/hosted/ceesafe_rt_window.c` (`ceesafe_call_audio_*`, `ceesafe_desktop_sound_*` and
  `ceesafe_desktop_clipboard_*` on Linux), lib/std's documentation of `CallAudio`, `DesktopSound` and
  `SystemClipboard`, type-system.md §26.13. No change to the API.

## 1. Context

`CallAudio` (ADR 0277, 0281), `DesktopSound` (ADR 0282) and `SystemClipboard` (ADR 0283) were `Unsupported` on Linux,
so a session with a Linux side had no voice, no shared sound and no shared clipboard. Linux desktops' audio is PipeWire
(Fedora, Ubuntu and Debian since their 2021–2023 releases), whose library the runtime already loads for the screen
(ADR 0286). PipeWire ships an echo canceller with WebRTC's audio processing. On Wayland a program without a focused
window has no clipboard, except through xdg-desktop-portal's Clipboard interface on a remote desktop session, which a
program sharing its desktop already holds (ADR 0286).

## 2. Decision

- **`CallAudio`**: PipeWire's echo canceller (`libpipewire-module-echo-cancel` with `aec/libspa-aec-webrtc`), loaded
  into the call's own PipeWire context, makes a source (the default microphone with the echo taken out) and a sink
  (playing to the default output, the echo's reference). The call captures from that source and plays to that sink,
  48 kHz mono 16-bit, on a thread loop of the runtime's that fills and drains the same two rings as Apple's and
  Windows' (their counters with acquire and release ordering). The canceller's nodes have session priority 0, so the
  desktop does not make them its defaults; they go when the call stops. Without the module or WebRTC's library, the
  call uses the default microphone and output, without cancelling. A desktop program is not asked for the microphone
  (the dialogs' kind 13 answers granted, as on Windows); `setSpeaker` does nothing; `setMuted` makes `read` give
  zeros.
- **`DesktopSound`**: a stereo capture stream that the session manager links to nothing (`node.autoconnect` false).
  The runtime watches PipeWire's registry and links every playback stream (`Stream/Output/Audio`) whose
  `application.process.id` is neither this process nor a descendant of it to the stream, each output port to the input
  port of its side (a mono or centre port to both), as they come and go. PipeWire mixes them; the runtime makes them
  mono into the ring. This process's own call audio, its canceller's playback included, is left out, as ADR 0282 asks.
- **`SystemClipboard`**: the portal's Clipboard on the process's remote desktop session.
  `RequestClipboard` is asked between `CreateSession` and `Start`, and `Start`'s `clipboard_enabled` says whether the
  session has it; `open` starts the session (the desktop's one dialog, ADR 0286) and is `Unsupported` without it.
  `SelectionOwnerChanged` bumps `changes()` and names the offered text type (UTF-8 text first) and files type;
  `text()` reads the text through `SelectionRead`'s pipe once per change, giving up after 3 s; `setText` offers the
  text types with `SetSelection` and answers each `SelectionTransfer` by writing the text to `SelectionWrite`'s pipe.
  Copied files are a URI list: `files()` reads `text/uri-list` (or GNOME Files' `x-special/gnome-copied-files`, its
  "copy" or "cut" line skipped) and gives the local paths of its `file:` URIs (no host, or `localhost`),
  percent-decoded; while files are offered `text()` has none, as on macOS and Windows (GNOME Files offers the paths as
  text too). `setFile` offers the file's percent-encoded URI in both types; `clear()` offers no types, as the portal
  cannot empty the selection. The bus's signals are taken whenever the program reaches the clipboard or takes a
  picture.

## 3. Alternatives

- **No echo cancelling on Linux** (plain streams with `media.role` Communication): what the helper says comes back
  from the shared computer's speakers.
- **WebRTC's audio processing linked into the runtime**: a C++ library to build for every target, for what PipeWire
  gives.
- **The whole output's monitor** for the desktop sound: it includes the call's own audio, so the other side hears
  itself (ADR 0282's reason).
- **A separate portal session for the clipboard**: a second dialog, and two sessions racing for one restore token.
- **Wayland's data-control protocols** (`ext-data-control-v1`, `zwlr_data_control`): wlroots compositors and KDE have
  them, GNOME does not.

## 4. Questions

- None open. The first draft left copied files out, taking a URI list for a list of paths only the copying computer
  could use; but the program reading the clipboard runs on that computer, as on macOS and Windows, and the owner's
  first session test pasted a Fedora file's path on the Mac as text.

## 5. Testing

- 2026-12-01, Fedora 45 (GNOME 51, PipeWire 1.6.9, WirePlumber) in a VM with no sound device of its own: a null sink
  made the default output and a source made from its monitor the default microphone, so what plays is heard back as
  an echo. A program built by this branch's compiler:
  - `CallAudio`: the microphone gave 48 kHz (141,000 samples in 3 s); a 440 Hz tone written to play drained; the
    speaker's recording had the tone at rms 5656 and the raw microphone heard it at 5656, while the call's capture
    was rms 0: the echo cancelled. Muted, zeros. The first runs found that the session manager sometimes left the
    call's streams unlinked when they asked for the canceller's nodes before those reached the server; the start now
    waits for both in the registry (at most 2 s) before connecting, and three runs in a row, the first right after
    the devices were made, all worked.
  - `DesktopSound`: this program's own tone through `CallAudio` captured as rms 0 (samples flowing); `pw-play`'s
    sound captured at rms 4589.
  - The window runtime compiles with gcc and clang, `-std=c11 -Wall -Wextra -Wcast-qual -Werror`, at -O0 and -O2;
    macOS's clang too.
- 2026-12-01, the owner's sessions between a Fedora 45 PC (GNOME, PipeWire 1.6.9, its own microphone and speakers)
  sharing its desktop and a Mac helping, in Cee Support built by this branch's compiler: voice both ways and the
  microphone worked. The first clipboard test pasted a file copied in GNOME Files on the Mac as its path's text (the
  draft had no files), which led to `files()`, `setFile` and no text while files are offered; then a file copied in
  Finder pasted into a Files folder on Fedora, and a file copied in Files pasted into Finder (Cee Support's protocol
  version 5 carrying it from the host). The URI list's encoding and decoding were checked on their own (spaces, `%`,
  `#`, UTF-8, GNOME's "copy" line, another host's and `%00` URIs left out).

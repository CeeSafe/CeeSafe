// SPDX-License-Identifier: MIT
// Call audio (ADR 0277): the microphone and the speaker at once, 48 kHz mono 16-bit, through Android's voice path: an
// AudioRecord from VOICE_COMMUNICATION (the platform's echo canceller, noise suppressor and gain control, attached when
// the device has them) and an AudioTrack of USAGE_VOICE_COMMUNICATION, with the AudioManager in communication mode.
// Two threads of its own move the samples to and from rings the program's thread reads and writes without waiting.
// RECORD_AUDIO is asked first by Picker (dialog kind 13). One call at a time.
package org.ceesafe.window;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.AudioDeviceInfo;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioRecord;
import android.media.AudioTrack;
import android.media.MediaRecorder;
import android.media.audiofx.AcousticEchoCanceler;
import android.media.audiofx.AutomaticGainControl;
import android.media.audiofx.NoiseSuppressor;
import android.os.Build;
import android.os.Process;

final class CallAudio {
    private CallAudio() {}

    private static final int RATE = 48000;
    private static final int RING = RATE;   // a second each way

    private static final Object lock = new Object();
    private static short[] captured = new short[RING];
    private static int capturedHead, capturedTail;
    private static short[] playing = new short[RING];
    private static int playingHead, playingTail;
    private static volatile boolean running;
    private static volatile boolean muted;
    private static AudioRecord record;
    private static AudioTrack track;
    private static AudioManager manager;
    private static int previousMode;
    private static Thread capture, playback;
    private static AcousticEchoCanceler echo;
    private static NoiseSuppressor noise;
    private static AutomaticGainControl gain;

    /** Starts the call's audio; false when the microphone or the speaker cannot be had. */
    static boolean start(Context context, boolean speaker) {
        stop();
        try {
            manager = (AudioManager) context.getSystemService(Context.AUDIO_SERVICE);
            previousMode = manager.getMode();
            manager.setMode(AudioManager.MODE_IN_COMMUNICATION);
            route(speaker);
            int recordMin = AudioRecord.getMinBufferSize(RATE, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT);
            record = new AudioRecord(MediaRecorder.AudioSource.VOICE_COMMUNICATION, RATE, AudioFormat.CHANNEL_IN_MONO,
                    AudioFormat.ENCODING_PCM_16BIT, Math.max(recordMin, RATE / 50 * 2 * 4));
            if (record.getState() != AudioRecord.STATE_INITIALIZED) {
                stop();
                return false;
            }
            int session = record.getAudioSessionId();
            if (AcousticEchoCanceler.isAvailable()) {
                echo = AcousticEchoCanceler.create(session);
                if (echo != null) echo.setEnabled(true);
            }
            if (NoiseSuppressor.isAvailable()) {
                noise = NoiseSuppressor.create(session);
                if (noise != null) noise.setEnabled(true);
            }
            if (AutomaticGainControl.isAvailable()) {
                gain = AutomaticGainControl.create(session);
                if (gain != null) gain.setEnabled(true);
            }
            int trackMin = AudioTrack.getMinBufferSize(RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);
            track = new AudioTrack.Builder()
                    .setAudioAttributes(new AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_VOICE_COMMUNICATION)
                            .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH).build())
                    .setAudioFormat(new AudioFormat.Builder().setSampleRate(RATE)
                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                            .setChannelMask(AudioFormat.CHANNEL_OUT_MONO).build())
                    .setBufferSizeInBytes(Math.max(trackMin, RATE / 50 * 2 * 2))
                    .setTransferMode(AudioTrack.MODE_STREAM)
                    .setSessionId(session)
                    .build();
            synchronized (lock) {
                capturedHead = capturedTail = playingHead = playingTail = 0;
            }
            muted = false;
            running = true;
            record.startRecording();
            track.play();
            capture = new Thread(CallAudio::captureLoop, "ceesafe-call-capture");
            playback = new Thread(CallAudio::playbackLoop, "ceesafe-call-playback");
            capture.start();
            playback.start();
            return true;
        } catch (Exception e) {
            stop();
            return false;
        }
    }

    private static void captureLoop() {
        Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO);
        short[] chunk = new short[RATE / 100];
        while (running) {
            int n = record.read(chunk, 0, chunk.length);
            if (n <= 0) continue;
            synchronized (lock) {
                for (int k = 0; k < n; k++) {
                    if (capturedHead - capturedTail >= RING) capturedTail++; // full: the oldest goes
                    captured[capturedHead % RING] = muted ? 0 : chunk[k];
                    capturedHead++;
                }
            }
        }
    }

    private static void playbackLoop() {
        Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO);
        short[] chunk = new short[RATE / 100];
        while (running) {
            int n = 0;
            synchronized (lock) {
                while (n < chunk.length && playingTail < playingHead) {
                    chunk[n++] = playing[playingTail % RING];
                    playingTail++;
                }
            }
            while (n < chunk.length) chunk[n++] = 0; // nothing to play: silence keeps the track going
            track.write(chunk, 0, chunk.length);   // blocks for about 10 ms
        }
    }

    /** Captured samples into `into`, as many as there are and fit: how many. */
    static int read(short[] into) {
        synchronized (lock) {
            int n = 0;
            while (n < into.length && capturedTail < capturedHead) {
                into[n++] = captured[capturedTail % RING];
                capturedTail++;
            }
            return n;
        }
    }

    /** Samples to play, `count` of `from`, as many as fit: how many were taken. */
    static int write(short[] from, int count) {
        synchronized (lock) {
            int n = 0;
            while (n < count && playingHead - playingTail < RING) {
                playing[playingHead % RING] = from[n++];
                playingHead++;
            }
            return n;
        }
    }

    /** Samples waiting to be played. */
    static int queued() {
        synchronized (lock) {
            return playingHead - playingTail;
        }
    }

    static void setMuted(boolean on) {
        muted = on;
    }

    static void setSpeaker(boolean on) {
        if (manager != null) route(on);
    }

    @SuppressWarnings("deprecation")
    private static void route(boolean speaker) {
        if (Build.VERSION.SDK_INT >= 31) {
            int want = speaker ? AudioDeviceInfo.TYPE_BUILTIN_SPEAKER : AudioDeviceInfo.TYPE_BUILTIN_EARPIECE;
            for (AudioDeviceInfo d : manager.getAvailableCommunicationDevices()) {
                if (d.getType() == want) {
                    manager.setCommunicationDevice(d);
                    return;
                }
            }
            manager.clearCommunicationDevice();
        } else {
            manager.setSpeakerphoneOn(speaker);
        }
    }

    /** Ends the call's audio, and the audio manager goes back to its mode. */
    @SuppressWarnings("deprecation")
    static void stop() {
        running = false;
        try {
            if (capture != null) capture.join(200);
            if (playback != null) playback.join(200);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
        capture = playback = null;
        if (record != null) {
            try { record.stop(); } catch (RuntimeException e) { /* never started */ }
            record.release();
            record = null;
        }
        if (track != null) {
            try { track.stop(); } catch (RuntimeException e) { /* never started */ }
            track.release();
            track = null;
        }
        if (echo != null) { echo.release(); echo = null; }
        if (noise != null) { noise.release(); noise = null; }
        if (gain != null) { gain.release(); gain = null; }
        if (manager != null) {
            if (Build.VERSION.SDK_INT >= 31) manager.clearCommunicationDevice();
            else manager.setSpeakerphoneOn(false);
            manager.setMode(previousMode);
            manager = null;
        }
    }
}

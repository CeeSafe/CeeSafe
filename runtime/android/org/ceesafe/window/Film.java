// SPDX-License-Identifier: MIT
// Video views (ADR 0335): a video file played by a MediaPlayer on a SurfaceView behind the activity's window (Under's
// parent, shared with call video), fitted inside the rectangle the program places, under the program's own controls.
// Up to four at once, each a slot; the handle is the slot plus one. The program's thread opens them and reads their
// state; the views are made, placed and taken away on the activity's thread. The player's events (prepared, the end,
// an error) come on the main looper.

package org.ceesafe.window;

import android.app.Activity;
import android.content.Context;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.view.Gravity;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.ViewGroup;
import android.widget.FrameLayout;

import java.io.File;

final class Film {
    private static final int SLOTS = 4;
    private static final Slot[] slots = new Slot[SLOTS];

    private Film() {}

    private static final class Slot {
        Activity activity;
        MediaPlayer player;
        SurfaceView view;
        boolean underTaken;
        volatile boolean prepared, failed, ended, playing, wantPlay;
        volatile int duration = -1;
        volatile int seekTo = -1;
        int videoWidth, videoHeight;
        final int[] box = new int[4];
        boolean shown;

        /** The view at the video's shape inside the box, centred; on the activity's thread. */
        void fit() {
            SurfaceView v = view;
            if (v == null) {
                return;
            }
            int x = box[0], y = box[1], w = box[2], h = box[3];
            if (videoWidth > 0 && videoHeight > 0 && w > 0 && h > 0) {
                double scale = Math.min((double) w / videoWidth, (double) h / videoHeight);
                int sw = (int) Math.round(videoWidth * scale), sh = (int) Math.round(videoHeight * scale);
                x += (w - sw) / 2;
                y += (h - sh) / 2;
                w = sw;
                h = sh;
            }
            FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(Math.max(1, w), Math.max(1, h),
                    Gravity.TOP | Gravity.START);
            params.leftMargin = x;
            params.topMargin = y;
            v.setLayoutParams(params);
            v.setVisibility(shown ? android.view.View.VISIBLE : android.view.View.INVISIBLE);
        }
    }

    /** The file at `path` in a free slot: its handle; -1 when it cannot be played, -2 when every slot is taken. */
    static int open(Context context, String path) {
        if (!(context instanceof Activity) || path == null || !new File(path).isFile()) {
            return -1;
        }
        int k = 0;
        synchronized (slots) {
            while (k < SLOTS && slots[k] != null) {
                k++;
            }
            if (k == SLOTS) {
                return -2;
            }
            slots[k] = new Slot();
        }
        final Slot s = slots[k];
        s.activity = (Activity) context;
        MediaPlayer p = new MediaPlayer();
        try {
            p.setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE).build());
            p.setDataSource(path);
        } catch (Throwable e) {
            p.release();
            synchronized (slots) {
                slots[k] = null;
            }
            return -1;
        }
        p.setOnPreparedListener(mp -> {
            s.prepared = true;
            s.duration = Math.max(0, mp.getDuration());
            if (s.seekTo >= 0) {
                seekNow(s, s.seekTo);
                s.seekTo = -1;
            }
            if (s.wantPlay) {
                mp.start();
            }
        });
        p.setOnVideoSizeChangedListener((mp, w, h) -> {
            s.videoWidth = w;
            s.videoHeight = h;
            s.activity.runOnUiThread(s::fit);
        });
        p.setOnCompletionListener(mp -> {
            s.playing = false;
            s.wantPlay = false;
            s.ended = true;
        });
        p.setOnErrorListener((mp, what, extra) -> {
            s.failed = true;
            s.playing = false;
            return true;
        });
        s.player = p;
        p.prepareAsync();
        return k + 1;
    }

    private static Slot slot(int handle) {
        synchronized (slots) {
            return handle >= 1 && handle <= SLOTS ? slots[handle - 1] : null;
        }
    }

    private static void seekNow(Slot s, int ms) {
        try {
            s.player.seekTo(ms, MediaPlayer.SEEK_CLOSEST);
        } catch (Throwable ignored) {
        }
    }

    /** The view where the video shows, in the window surface's pixels; hidden when `shown` is false. */
    static void place(int handle, double x, double y, double w, double h, boolean shown) {
        final Slot s = slot(handle);
        if (s == null) {
            return;
        }
        final Activity a = s.activity;
        a.runOnUiThread(() -> {
            if (s.player == null) {
                return;
            }
            s.box[0] = (int) Math.round(x);
            s.box[1] = (int) Math.round(y);
            s.box[2] = (int) Math.round(w);
            s.box[3] = (int) Math.round(h);
            s.shown = shown;
            if (s.view == null) {
                if (!shown) {
                    return;
                }
                FrameLayout parent = Under.take(a);
                s.underTaken = true;
                SurfaceView v = new SurfaceView(a);
                v.getHolder().addCallback(new SurfaceHolder.Callback() {
                    @Override public void surfaceCreated(SurfaceHolder holder) {
                        MediaPlayer p = s.player;
                        if (p != null) {
                            p.setDisplay(holder);
                        }
                    }
                    @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {}
                    @Override public void surfaceDestroyed(SurfaceHolder holder) {
                        MediaPlayer p = s.player;
                        if (p != null) {
                            try {
                                p.setDisplay(null);
                            } catch (Throwable ignored) {
                            }
                        }
                    }
                });
                // Under call video's views: added first.
                parent.addView(v, 0, new FrameLayout.LayoutParams(1, 1, Gravity.TOP | Gravity.START));
                s.view = v;
            }
            s.fit();
        });
    }

    /** `what` 0 play, 1 pause, 2 seek to `value` milliseconds. */
    static void set(int handle, int what, long value) {
        Slot s = slot(handle);
        if (s == null || s.player == null) {
            return;
        }
        MediaPlayer p = s.player;
        try {
            if (what == 0) {
                if (s.ended) {
                    s.ended = false;
                    if (s.prepared) {
                        seekNow(s, 0);
                    }
                }
                s.wantPlay = true;
                s.playing = !s.failed;
                if (s.prepared) {
                    p.start();
                }
            } else if (what == 1) {
                s.wantPlay = false;
                s.playing = false;
                if (s.prepared && p.isPlaying()) {
                    p.pause();
                }
            } else if (what == 2) {
                int ms = (int) Math.max(0, Math.min(value, Integer.MAX_VALUE));
                if (s.duration >= 0) {
                    ms = Math.min(ms, s.duration);
                }
                s.ended = false;
                if (s.prepared) {
                    seekNow(s, ms);
                } else {
                    s.seekTo = ms;
                }
            }
        } catch (Throwable ignored) {
        }
    }

    /** `what` 0 the position, 1 the length (-1 until known), 2 playing, 3 ended. */
    static long get(int handle, int what) {
        Slot s = slot(handle);
        if (s == null || s.player == null) {
            return what == 1 ? -1 : 0;
        }
        switch (what) {
            case 0:
                if (s.ended && s.duration >= 0) {
                    return s.duration;
                }
                if (!s.prepared) {
                    return Math.max(0, s.seekTo);
                }
                try {
                    return Math.max(0, s.player.getCurrentPosition());
                } catch (Throwable e) {
                    return 0;
                }
            case 1:
                return s.failed ? -1 : s.duration;
            case 2:
                return s.playing ? 1 : 0;
            default:
                return s.ended ? 1 : 0;
        }
    }

    /** Stops the player and takes its view away. */
    static void close(int handle) {
        final Slot s = slot(handle);
        if (s == null) {
            return;
        }
        synchronized (slots) {
            slots[handle - 1] = null;
        }
        MediaPlayer p = s.player;
        s.player = null;
        if (p != null) {
            try {
                p.release();
            } catch (Throwable ignored) {
            }
        }
        final Activity a = s.activity;
        a.runOnUiThread(() -> {
            SurfaceView v = s.view;
            s.view = null;
            if (v != null && v.getParent() instanceof ViewGroup) {
                ((ViewGroup) v.getParent()).removeView(v);
            }
            if (s.underTaken) {
                Under.give(a);
            }
        });
    }
}

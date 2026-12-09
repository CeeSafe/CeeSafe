// SPDX-License-Identifier: MIT
// The parent behind the activity's window that videos are shown in (ADRs 0279 and 0335): call video's SurfaceViews
// and the video views'. While any of them uses it the window is translucent, so the program's pixels show over the
// videos with their alpha; with the last one gone it is taken away and the window is opaque again. On the activity's
// thread only.

package org.ceesafe.window;

import android.app.Activity;
import android.graphics.PixelFormat;
import android.view.ViewGroup;
import android.widget.FrameLayout;

final class Under {
    private static FrameLayout holder;
    private static int users;

    private Under() {}

    /** The parent, made with the first user. */
    static FrameLayout take(Activity a) {
        if (users++ == 0 || holder == null) {
            a.getWindow().setFormat(PixelFormat.TRANSLUCENT);
            // A SurfaceView asks its window for a transparent region, which the system then leaves undrawn: the
            // runtime's window (a NativeActivity's, drawn by the program) would be cut away over the video, the
            // controls over it with it. This parent keeps the request; the window's own alpha shows the video.
            holder = new FrameLayout(a) {
                @Override public void requestTransparentRegion(android.view.View child) {}
            };
            a.addContentView(holder, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
        }
        return holder;
    }

    /** A user is done with it; the last takes it away. */
    static void give(Activity a) {
        if (users == 0 || --users > 0) {
            return;
        }
        FrameLayout parent = holder;
        holder = null;
        if (parent != null && parent.getParent() instanceof ViewGroup) {
            ((ViewGroup) parent.getParent()).removeView(parent);
        }
        a.getWindow().setFormat(PixelFormat.RGBX_8888);
    }
}

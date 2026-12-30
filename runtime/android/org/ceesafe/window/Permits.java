// Permission states (ADR 0331): what the user has allowed of each permission a CeeSafe feature asks for, the system's
// prompt while it can still be shown, and the app's page in the system's settings. Compiled into the runtime's dex by
// tools/gen_android_dex.py with the other classes here; Picker starts it, as it starts the other dialogs.
//
// Android says "denied" both before a permission was ever asked and after the user refused it for good, and its
// rationale is false in both cases. So every request the runtime makes is recorded (record, in the app's private
// SharedPreferences "ceesafe.permits"): a denied permission that was never requested is NotAsked, one requested whose
// rationale is false is Blocked, and one whose rationale is true is NotAsked (the system asks once more).
package org.ceesafe.window;

import android.Manifest;
import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;

final class Permits {
    /** lib/std's Permission, by number. */
    static final int MICROPHONE = 0;
    static final int CAMERA = 1;
    static final int NOTIFICATIONS = 2;
    static final int PHOTOS = 3;
    static final int CONTACTS = 4;
    static final int LOCATION = 5;
    /** lib/std's PermissionState, by number. */
    static final int ALLOWED = 0;
    static final int LIMITED = 1;
    static final int NOT_ASKED = 2;
    static final int BLOCKED = 3;
    static final int OFF = 5;

    private static final String STORE = "ceesafe.permits";
    private static final String NOTIFY = "android.permission.POST_NOTIFICATIONS";
    private static final String MEDIA_IMAGES = "android.permission.READ_MEDIA_IMAGES";
    private static final String MEDIA_VIDEO = "android.permission.READ_MEDIA_VIDEO";
    private static final String MEDIA_CHOSEN = "android.permission.READ_MEDIA_VISUAL_USER_SELECTED";

    private Permits() {}

    /** The system's permissions behind `which`; none where nothing is asked (the state is then Allowed). */
    static String[] of(int which) {
        switch (which) {
            case MICROPHONE:
                return new String[] {Manifest.permission.RECORD_AUDIO};
            case CAMERA:
                return new String[] {Manifest.permission.CAMERA};
            case CONTACTS:
                return new String[] {Manifest.permission.READ_CONTACTS};
            case LOCATION:
                // Together: from Android 12 the exact one is not asked alone, and the user may give the coarse one only.
                return new String[] {Manifest.permission.ACCESS_FINE_LOCATION,
                    Manifest.permission.ACCESS_COARSE_LOCATION};
            case NOTIFICATIONS:
                return Build.VERSION.SDK_INT >= 33 ? new String[] {NOTIFY} : new String[0];
            case PHOTOS:
                // Picking (the photo picker) and saving (MediaStore) need nothing from Android 10 (ADR 0331 §6.2);
                // before it a capture is saved with WRITE_EXTERNAL_STORAGE (ADR 0265).
                return Build.VERSION.SDK_INT < 29 ? new String[] {Manifest.permission.WRITE_EXTERNAL_STORAGE}
                                                  : new String[0];
            default:
                return new String[0];
        }
    }

    /** Notes that the runtime asked for `permissions`, so that a later refusal reads as Blocked. */
    static void record(Context context, String[] permissions) {
        SharedPreferences.Editor editor = context.getSharedPreferences(STORE, Context.MODE_PRIVATE).edit();
        for (String p : permissions) {
            editor.putBoolean(p, true);
        }
        editor.apply();
    }

    /** The state of `which`, from each of its permissions. Off is location's alone: Android 12's microphone and camera
        switches have no public API that reads them (only supportsSensorToggle), so a switched-off sensor reads as
        allowed. */
    static int state(Context context, int which) {
        if (which == NOTIFICATIONS && Build.VERSION.SDK_INT < 33) {
            return Notify.enabled(context) ? ALLOWED : BLOCKED; // switched in the settings only: no prompt
        }
        if (which == PHOTOS && Build.VERSION.SDK_INT >= 34
                && context.checkSelfPermission(MEDIA_IMAGES) != PackageManager.PERMISSION_GRANTED
                && context.checkSelfPermission(MEDIA_CHOSEN) == PackageManager.PERMISSION_GRANTED) {
            return LIMITED; // the photos the user chose, should the app have asked for them
        }
        if (which == LOCATION) {
            if (!Locate.on(context)) {
                return OFF; // for every app: a permission given now would find nothing
            }
            if (context.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED
                    && context.checkSelfPermission(Manifest.permission.ACCESS_COARSE_LOCATION)
                        == PackageManager.PERMISSION_GRANTED) {
                return LIMITED; // the approximate place only
            }
        }
        String[] permissions = of(which);
        SharedPreferences store = context.getSharedPreferences(STORE, Context.MODE_PRIVATE);
        int state = ALLOWED;
        for (String p : permissions) {
            if (context.checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED) {
                continue;
            }
            boolean again = context instanceof Activity && ((Activity) context).shouldShowRequestPermissionRationale(p);
            state = Math.max(state, !store.getBoolean(p, false) || again ? NOT_ASKED : BLOCKED);
        }
        if (state == ALLOWED && which == NOTIFICATIONS && !Notify.enabled(context)) {
            return BLOCKED; // allowed, then switched off in the settings
        }
        return state;
    }

    /** The answer's bytes: the state's digit, then the zero byte that ends a path. */
    static byte[] answer(int state) {
        return new byte[] {(byte) ('0' + state), 0};
    }

    /** This app's page in the system's settings, in the app's own task: Back comes back to the app (a new task would be
        the Settings app's, whose Back goes to whatever it showed before). */
    static void openSettings(Activity activity) {
        activity.startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
            Uri.fromParts("package", activity.getPackageName(), null)));
    }
}

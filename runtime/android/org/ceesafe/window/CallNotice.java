// SPDX-License-Identifier: MIT
// Incoming calls (ADR 0278): the call notification a push showed while the app's program was not running (CeeUI's
// PushService shows it, with Answer and Decline) starts the activity with the user's choice in its intent. The
// program takes that choice once, and ends the notification when the call is over.
package org.ceesafe.window;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Person;
import android.content.Context;
import android.content.Intent;
import android.media.AudioAttributes;
import android.media.RingtoneManager;
import android.os.Build;

final class CallNotice {
    private CallNotice() {}

    /** The extras PushService puts in the activity's intent. */
    static final String ACTION = "ceesafe.call.action";
    static final String ID = "ceesafe.call.id";
    static final String NAME = "ceesafe.call.name";

    /** Where CeeUI's CallChoice activity (in the app's process, another class loader) leaves the user's choice. */
    static final String PROPERTY = "ceesafe.call.choice";

    /**
     * The user's choice, once: {action ("answer", "decline" or "show"), call id, name}; null for none. CallChoice left
     * it in a system property; an activity started without CallChoice has it in its intent.
     */
    static String[] take(Activity activity) {
        String left = System.getProperty(PROPERTY);
        if (left != null && left.length() > 0) {
            System.clearProperty(PROPERTY);
            String[] parts = left.split("\n", -1);
            if (parts.length == 3) {
                cancel(activity, parts[1]);
                return parts;
            }
        }
        Intent intent = activity.getIntent();
        if (intent == null) {
            return null;
        }
        String action = intent.getStringExtra(ACTION);
        if (action == null) {
            return null;
        }
        String id = intent.getStringExtra(ID);
        String name = intent.getStringExtra(NAME);
        intent.removeExtra(ACTION);
        intent.removeExtra(ID);
        intent.removeExtra(NAME);
        if (id != null) {
            cancel(activity, id);
        }
        return new String[] {action, id != null ? id : "", name != null ? name : ""};
    }

    /**
     * The incoming call `id` from `name` as the system's call notification: full screen over the lock screen (or a
     * heads-up one while the phone is in use), ringing, with Decline and Answer, gone after 45 s. Each button, and the
     * notification itself ("show"), starts the app's activity with the choice in its intent (take gives it). The same
     * notification PushService (CeeUI's packer) shows for a call push while the program is not running.
     */
    static void show(Context context, String id, String name) {
        NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) {
            return;
        }
        String channel = "ceesafe-calls";
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel calls = new NotificationChannel(channel, "Calls", NotificationManager.IMPORTANCE_HIGH);
            calls.setSound(RingtoneManager.getDefaultUri(RingtoneManager.TYPE_RINGTONE), new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_NOTIFICATION_RINGTONE).build());
            calls.enableVibration(true);
            manager.createNotificationChannel(calls);
        }
        PendingIntent full = choice(context, id, name, "show", 1);
        PendingIntent answer = choice(context, id, name, "answer", 2);
        PendingIntent decline = choice(context, id, name, "decline", 3);
        if (full == null || answer == null || decline == null) {
            return;
        }
        Notification.Builder builder = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(context, channel)
                : new Notification.Builder(context);
        int icon = context.getApplicationInfo().icon;
        builder.setSmallIcon(icon != 0 ? icon : android.R.drawable.sym_call_incoming) // an APK may have no icon
                .setContentTitle(name)
                .setContentText("Incoming call")
                .setCategory(Notification.CATEGORY_CALL)
                .setOngoing(true)
                .setAutoCancel(false)
                .setContentIntent(full)
                .setFullScreenIntent(full, true);
        if (Build.VERSION.SDK_INT >= 26) {
            builder.setTimeoutAfter(45000);
        }
        if (Build.VERSION.SDK_INT >= 31) {
            builder.setStyle(Notification.CallStyle.forIncomingCall(new Person.Builder().setName(name).build(), decline, answer));
        } else {
            builder.addAction(new Notification.Action.Builder(null, "Decline", decline).build());
            builder.addAction(new Notification.Action.Builder(null, "Answer", answer).build());
        }
        manager.notify("call:" + id, 1, builder.build());
    }

    /**
     * The call `id` as a call to join (ADR 0316): a heads-up notification with `title` and `text`, quiet (a channel
     * of its own, no sound, one vibration), with Join, gone after 40 s. Its Join and its body start the app with the
     * choice "answer" (take gives it, named `title`); a swipe takes it away and tells nothing. Tagged as show's is, so
     * cancel takes it away too.
     */
    static void offer(Context context, String id, String title, String text) {
        NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) {
            return;
        }
        String channel = "ceesafe-call-offers";
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel offers = new NotificationChannel(channel, "Calls to join",
                    NotificationManager.IMPORTANCE_HIGH);
            offers.setSound(null, null);
            offers.enableVibration(true);
            offers.setVibrationPattern(new long[] {0, 400});
            manager.createNotificationChannel(offers);
        }
        PendingIntent join = choice(context, id, title, "answer", 2);
        if (join == null) {
            return;
        }
        Notification.Builder builder = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(context, channel)
                : new Notification.Builder(context);
        int icon = context.getApplicationInfo().icon;
        builder.setSmallIcon(icon != 0 ? icon : android.R.drawable.sym_call_incoming) // an APK may have no icon
                .setContentTitle(title)
                .setContentText(text)
                .setCategory(Notification.CATEGORY_CALL)
                .setAutoCancel(true)
                .setContentIntent(join)
                .addAction(new Notification.Action.Builder(null, "Join", join).build());
        if (Build.VERSION.SDK_INT >= 26) {
            builder.setTimeoutAfter(40000);
        } else {
            builder.setPriority(Notification.PRIORITY_HIGH);
            builder.setVibrate(new long[] {0, 400});
        }
        manager.notify("call:" + id, 1, builder.build());
    }

    private static PendingIntent choice(Context context, String id, String name, String action, int which) {
        // CeeUI's CallChoice (the packer's --calls) where the APK has it; the app's own activity otherwise.
        Intent launch = new Intent().setClassName(context.getPackageName(), "org.ceeui.pack.CallChoice");
        if (context.getPackageManager().resolveActivity(launch, 0) == null) {
            launch = context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        }
        if (launch == null) {
            return null;
        }
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        launch.putExtra(ACTION, action);
        launch.putExtra(ID, id);
        launch.putExtra(NAME, name);
        int flags = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0);
        return PendingIntent.getActivity(context, (id.hashCode() & 0xFFFFFF) * 4 + which, launch, flags);
    }

    /** The call `id`'s notification goes. */
    static void cancel(Context context, String id) {
        NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager != null) {
            manager.cancel("call:" + id, 1);
        }
    }
}

// Where the device is (ADR 0463): the system's LocationManager, read by the program through ceesafe_locator_next.
// Compiled into the runtime's dex by tools/gen_android_dex.py with the other classes here. Permits asks the permission.
//
// From Android 12 the system has a fused provider, which joins the satellites, the Wi-Fi and the cells; before it the
// satellites' and the network's are both listened to and the better of the two kept. Google Play's services are not used.
package org.ceesafe.window;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.location.Location;
import android.location.LocationListener;
import android.location.LocationManager;
import android.location.LocationRequest;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import java.util.concurrent.Executor;

final class Locate implements LocationListener, Executor {
    /** next's answers: a position written, nothing new, and no more to come (refused or switched off). */
    private static final int NEW = 1;
    private static final int NOTHING = 0;
    private static final int ENDED = -1;
    /** How old the position kept may be before a less exact one takes its place, in nanoseconds. */
    private static final long STALE = 10_000_000_000L;
    /** How long before the start a position may have been measured, in nanoseconds (CEE_LOCATE_KEPT). */
    private static final long KEPT = 10_000_000_000L;
    /** The same with the approximate permission alone, for which the system measures once in ten minutes at the most and
        gives what it had meanwhile: a place within kilometres is as true then. */
    private static final long KEPT_COARSE = 600_000_000_000L;
    /** How often it is looked at whether the permission and the switch are still there, in nanoseconds. */
    private static final long LOOK = 1_000_000_000L;

    private static Locate running;

    private final LocationManager manager;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final long started = SystemClock.elapsedRealtimeNanos();
    private final long kept;
    private Location last;
    private boolean fresh;
    private long looked;

    private Locate(LocationManager manager, boolean fine) {
        this.manager = manager;
        this.kept = fine ? KEPT : KEPT_COARSE;
    }

    /** Whether location is switched on for the device. */
    static boolean on(Context context) {
        LocationManager manager = (LocationManager) context.getSystemService(Context.LOCATION_SERVICE);
        if (manager == null) {
            return false;
        }
        if (Build.VERSION.SDK_INT >= 28) {
            return manager.isLocationEnabled();
        }
        return manager.isProviderEnabled(LocationManager.GPS_PROVIDER)
            || manager.isProviderEnabled(LocationManager.NETWORK_PROVIDER);
    }

    private static boolean granted(Context context, String permission) {
        return context.checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED;
    }

    private static boolean allowed(Context context) {
        return granted(context, Manifest.permission.ACCESS_FINE_LOCATION)
            || granted(context, Manifest.permission.ACCESS_COARSE_LOCATION);
    }

    /** Starts listening, once a second at the most; false when nothing here can say where the device is. */
    static synchronized boolean start(Context context) {
        stop();
        LocationManager manager = (LocationManager) context.getSystemService(Context.LOCATION_SERVICE);
        if (manager == null || !allowed(context) || !on(context)) {
            return false;
        }
        // The satellites' provider takes the exact permission only (before Android 12).
        boolean fine = granted(context, Manifest.permission.ACCESS_FINE_LOCATION);
        Locate made = new Locate(manager, fine);
        boolean any = false;
        try {
            if (Build.VERSION.SDK_INT >= 31 && manager.hasProvider(LocationManager.FUSED_PROVIDER)) {
                LocationRequest request = new LocationRequest.Builder(1000)
                    .setQuality(LocationRequest.QUALITY_HIGH_ACCURACY).build();
                manager.requestLocationUpdates(LocationManager.FUSED_PROVIDER, request, made, made);
                any = true;
            } else {
                String[] providers = {LocationManager.GPS_PROVIDER, LocationManager.NETWORK_PROVIDER};
                for (String provider : providers) {
                    if ((fine || !provider.equals(LocationManager.GPS_PROVIDER))
                            && manager.getAllProviders().contains(provider)) {
                        manager.requestLocationUpdates(provider, 1000, 0, made, Looper.getMainLooper());
                        any = true;
                    }
                }
            }
        } catch (SecurityException | IllegalArgumentException refused) {
            any = false;
        }
        if (!any) {
            manager.removeUpdates(made);
            return false;
        }
        running = made;
        if (!fine) {
            made.takeKept();
        }
        return true;
    }

    /** What the system knows already, for the approximate permission: it may not measure again for minutes. */
    private void takeKept() {
        for (String provider : manager.getProviders(true)) {
            if (provider.equals(LocationManager.GPS_PROVIDER)) {
                continue; // before Android 12 the exact permission's
            }
            try {
                Location known = manager.getLastKnownLocation(provider);
                if (known != null) {
                    take(this, known);
                }
            } catch (SecurityException refused) {
                // this provider is not for the approximate permission
            }
        }
    }

    static synchronized void stop() {
        if (running != null) {
            running.manager.removeUpdates(running);
            running = null;
        }
    }

    /** The newest position since the last call into `out`: latitude, longitude, metres (-1 unknown), milliseconds. */
    static synchronized int next(Context context, double[] out) {
        Locate here = running;
        if (here == null) {
            return ENDED;
        }
        if (here.fresh) {
            here.fresh = false;
            out[0] = here.last.getLatitude();
            out[1] = here.last.getLongitude();
            out[2] = here.last.hasAccuracy() ? here.last.getAccuracy() : -1.0;
            out[3] = (double) here.last.getTime();
            return NEW;
        }
        long now = SystemClock.elapsedRealtimeNanos();
        if (now - here.looked >= LOOK) {
            here.looked = now;
            if (!allowed(context) || !on(context)) {
                return ENDED;
            }
        }
        return NOTHING;
    }

    private static synchronized void take(Locate from, Location found) {
        if (from != running || found.getElapsedRealtimeNanos() < from.started - from.kept) {
            return; // stopped meanwhile, or one the system had kept from long before
        }
        Location last = from.last;
        boolean better = last == null || !last.hasAccuracy()
            || found.getElapsedRealtimeNanos() - last.getElapsedRealtimeNanos() > STALE
            || (found.hasAccuracy() && found.getAccuracy() <= last.getAccuracy())
            || (last.getProvider() != null && last.getProvider().equals(found.getProvider()));
        if (better) {
            from.last = found;
            from.fresh = true;
        }
    }

    @Override
    public void execute(Runnable task) {
        main.post(task);
    }

    @Override
    public void onLocationChanged(Location found) {
        take(this, found);
    }

    // Without a body in Android before 11, where the system calls them.
    @Override
    public void onStatusChanged(String provider, int status, Bundle extras) {}

    @Override
    public void onProviderEnabled(String provider) {}

    @Override
    public void onProviderDisabled(String provider) {}
}

// An access token for a Google account on the phone (ADR 0372), compiled into the runtime's embedded dex by
// tools/gen_android_dex.py. Edit it here, then run the generator.
//
// Android's own AccountManager: the system's account chooser (which needs no permission, and makes the chosen account
// visible to the app), then a token for the scope from the account's authenticator, Google Play services, which shows
// its consent page over the activity when the person has not agreed yet. It knows the app by its package's name and
// signing certificate, registered as an Android OAuth client in the app's Google project.
package org.ceesafe.window;

import android.accounts.Account;
import android.accounts.AccountManager;
import android.accounts.OperationCanceledException;
import android.app.Activity;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import java.nio.charset.StandardCharsets;

final class Accounts {
    private static final String GOOGLE = "com.google";

    private Accounts() {}

    /** Whether the phone has Google accounts at all. */
    static boolean here(Activity activity) {
        for (android.accounts.AuthenticatorDescription one : AccountManager.get(activity).getAuthenticatorTypes()) {
            if (GOOGLE.equals(one.type)) {
                return true;
            }
        }
        return false;
    }

    /** Whether the account `name` can be asked without the chooser. Before Android 8 an app cannot tell. */
    static boolean known(Activity activity, String name) {
        if (name.isEmpty() || Build.VERSION.SDK_INT < 26) {
            return !name.isEmpty();
        }
        for (Account one : AccountManager.get(activity).getAccountsByType(GOOGLE)) {
            if (one.name.equals(name)) {
                return true;
            }
        }
        return false;
    }

    @SuppressWarnings("deprecation") // the form of before Android 8
    static Intent chooser() {
        String[] types = {GOOGLE};
        return Build.VERSION.SDK_INT >= 26
            ? AccountManager.newChooseAccountIntent(null, null, types, null, null, null, null)
            : AccountManager.newChooseAccountIntent(null, null, types, true, null, null, null, null);
    }

    /** Answers the account's name and a token for `scope`, from a thread of its own: 1 with both, 0 when the person
        refused, -1 a failure. `stale` is a token the service no longer took: it is forgotten first. */
    static void token(final Activity activity, final String name, final String scope, final String stale) {
        new Thread(new Runnable() {
            @Override
            public void run() {
                int status = -1;
                byte[] answer = null;
                try {
                    AccountManager manager = AccountManager.get(activity);
                    if (!stale.isEmpty()) {
                        manager.invalidateAuthToken(GOOGLE, stale);
                    }
                    Bundle result = manager.getAuthToken(new Account(name, GOOGLE), "oauth2:" + scope, null, activity,
                        null, null).getResult();
                    String token = result.getString(AccountManager.KEY_AUTHTOKEN);
                    if (token != null) {
                        answer = (name + "\0" + token + "\0").getBytes(StandardCharsets.UTF_8);
                        status = 1;
                    }
                } catch (OperationCanceledException e) {
                    status = 0;
                } catch (Exception e) { // no network, or Google does not know the app: the log says which
                    Log.w("CeeSafe", "no token for the Google account: " + e);
                }
                Picker.answer(status, answer);
            }
        }, "ceesafe-account").start();
    }
}

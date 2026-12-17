# ADR 0372 — A Google account's access token on Android

- Status: **Accepted and implemented** (the owner, releasing it: "Yes release CeeSafe version 0.95.104"); proposed 2026-12-17 on the branch `feat/google-account`, for Marivil's CeeUI port (the
  backup of the chats in the person's Google Drive, as its MAUI app keeps one).
- Scope: `lib/std/window.cee` (`GoogleAccount`), `runtime/hosted/ceesafe_rt_window.c` (dialog kind 18),
  `runtime/android/org/ceesafe/window/Accounts.java` (new) and `Picker.java`, type-system.md §26.13, `spec/api/std.md`,
  `tools/window_check.py`.

## 1. Context

- Where ADR 0373 gives a folder in iCloud, Android has none: what outlives an app goes to Google Drive, over its web API.
  That needs an OAuth access token for an account the phone already holds.
- A native program has no Google Play services library; but the system's own `AccountManager` reaches the same
  authenticator (the MAUI app takes its tokens there too).

## 2. Decision

1. **`GoogleAccount.authorize(window, scope, account, stale) -> Result<GoogleAccount?, WindowError>`**, a dialog like
   the others (ADR 0158): the system's account chooser (no permission; the chosen account becomes visible to the app),
   then `getAuthToken` for `oauth2:SCOPE`, whose consent page the system shows when it is needed.
2. **The program keeps the name, not the token.** Asked with the name, nothing is shown once the person has agreed. An
   account that is no longer on the phone brings the chooser back.
3. **`stale`**: the phone keeps tokens past their hour, so one refused with 401 is given back to be forgotten.
4. **Elsewhere `Unsupported`**: no other system holds Google accounts for its apps. A sign-in on the web (RFC 8252) is a
   program's or a library's, with a browser and a redirect.
5. **Testing**: a scripted window's `dialog` answer, `name|token`.

## 3. Options not taken

- **Google's Identity library (`AuthorizationClient`)**: a library in every APK that uses it, for the same token.
- **Any account type**: one parameter more, for authenticators no program here has asked for.

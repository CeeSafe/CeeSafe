# ADR 0373 — A folder in the person's iCloud

- Status: **Accepted and implemented** (the owner, releasing it: "Yes release CeeSafe version 0.95.104"); proposed 2026-12-17 on the branch `feat/cloud-folder`, for Marivil's CeeUI port (phase 6: a
  backup of the chats in the person's own cloud, as its MAUI app keeps one).
- Scope: `lib/std/push.cee` (`CloudFolder`, `CloudState`), `runtime/hosted/ceesafe_rt_push.c`, the interpreter,
  type-system.md §26.23, `spec/api/std.md`, `tools/push_check.py`.

## 1. Context

- An app's own files go with the app. What must outlive it, or reach the person's next phone, goes in their cloud; on
  Apple's systems an app signed for an **iCloud container** has a folder the system keeps there, with no sign-in.
- The folder is found with one method of `NSFileManager`'s, and its files are ordinary files. But a file may be in
  iCloud only, and a file just written may not be there yet. An app that says "backed up" at the write says it too soon.

## 2. Decision

1. **`CloudFolder.folder(container) -> String?`**: `URLForUbiquityContainerIdentifier:`. Null without an iCloud account,
   the entitlement, or iCloud. It may take seconds the first time: the `sleep` effect.
2. **`CloudFolder.fetch(path) -> CloudState?`**: one call both asks and tells, `Missing`, `Coming`, `Here` or `Sent`,
   from the file's `NSURLUbiquitousItemDownloadingStatusKey` and `NSURLUbiquitousItemIsUploadedKey`, and
   `startDownloadingUbiquitousItemAtURL:error:` when it is not here. `Missing` is what this device has heard: the list
   of a new device's files comes some time after the sign-in, so a program asks for a while before it believes it.
3. **Reading and writing are `File`'s.** A whole file is written beside and renamed, as anywhere.
4. **Testing**: `CEESAFE_CLOUD_FOLDER=<dir>`, on every system.
5. **Signing**: CeeUI's packer gives the entitlements (`ceeui-pack ios --icloud ID`).

## 3. Options not taken

- **A message when the state changes** (`NSMetadataQuery`): it needs a run loop and a query kept alive. A backup is
  asked about a few times while its screen is open.
- **One API for iCloud and Google Drive**: Drive is a sign-in and a web API, with no folder; a program can have both
  behind its own interface, as Marivil has.
- **CloudKit**: records and their schemas, for more than keeping a file.

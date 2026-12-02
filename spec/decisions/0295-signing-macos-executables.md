# ADR 0295 — Signing a macOS executable with its entitlements

- Status: **Accepted** by the owner, 2026-12-01 ("I'm okay with all your proposals and I accept ADR 0295 as written"):
  §6's three questions as proposed (a certificate implies the hardened runtime; `CEESAFE_SIGN_IDENTITY` is read; a
  dependency's `entitlements` has no effect). Proposed the same day. Raised by CeeVM, a virtual
  machine manager written in CeeSafe: a program that calls Hypervisor.framework's `hv_vm_create` must carry the
  `com.apple.security.hypervisor` entitlement, or the call returns `HV_DENIED`. Today every build is followed by a
  `codesign` run by hand, and `ceesafec test` cannot build such a test program.
- Scope: tooling.md §4.1 (the manifest's `[target.macos]`) and the build (§4.4: `build`, `test`); a new option
  `--sign`; `src/packages/manifest.cee`, `src/host/build.cee`, `src/host/toolchain.cee`; a contract test. No language
  change, no runtime change. Notarization is not in this ADR (§5).
- Released: ceesafec 0.95.47, 2026-12-02.

## 1. Context

- **Entitlements are part of the signature.** On macOS a program's entitlements are a property list embedded in its
  code signature; the kernel and the frameworks read them from there. Apple's linker signs every arm64 executable ad
  hoc, without entitlements, so what `ceesafec build` writes today has none.
- **Some entitlements need only an ad hoc signature.** `com.apple.security.hypervisor`,
  `com.apple.security.virtualization`, `com.apple.security.cs.allow-jit` and the App Sandbox's are honoured on a program
  signed ad hoc (`codesign --sign -`) on the Mac that built it. Others (`com.apple.vm.networking`,
  `com.apple.vm.device-access`, iCloud's, push's) are honoured only under a provisioning profile and a certificate of
  Apple's; signing does not grant them, and the program fails at run time as before.
- **Distribution needs a Developer ID signature with the hardened runtime.** A program given to another Mac is signed
  with a "Developer ID Application" certificate, with the hardened runtime (`--options runtime`) and a secure timestamp
  (`--timestamp`), then notarized by Apple. Notarization refuses a program without the hardened runtime. The hardened
  runtime refuses what an entitlement does not allow (JIT memory, unsigned libraries, a debugger), so the entitlements
  must be given in the same signature.
- **Who knows what.** The entitlements a program needs are a property of the program: they belong in its manifest, with
  its sources. The certificate is a property of the machine and its owner: it does not belong in a manifest that is
  committed and published. A Mac may hold several certificates of the same name (renewals), which `codesign` then
  refuses as ambiguous; a certificate's SHA-1 hash names one exactly.
- **Today's workaround** is a script around `ceesafec build`. It does not reach `ceesafec test`, which builds and
  starts its test programs in one step, so a test of a VMM cannot be a `ceesafec test`.

## 2. Decision

### 2.1 The manifest

`[target.macos]` takes `entitlements`, a property-list file, relative to the package, not starting with `-`:

```toml
[target.macos]
frameworks = ["Hypervisor"]
entitlements = "hypervisor.entitlements"
```

- It is the **root package's**: only the package being built is signed, so only its `entitlements` applies. A
  dependency's is checked (§2.4) and has no effect, as `polls` (ADR 0190). A library that needs an entitlement says so
  in its documentation; its users put it in theirs.
- In `[package]` or another system's table it is N0321, as `frameworks` is (ADR 0184): only Apple's systems have
  entitlements. `[target.ios]` is not given the key: an iOS program is signed by its packager, with its profile.
- Its value may start with `$NAME` or `${NAME}`, as a directory may (ADR 0047). The file's existence is checked when it
  is used (§2.2), not when the manifest is read; its content is not checked by ceesafec: `codesign` reports a malformed
  property list.

### 2.2 The build

After `ceesafec build` or `test` links an executable for macOS (`run` interprets, and links nothing), the build signs it when the root package has
`entitlements`, or when an identity is given (§2.3):

```text
codesign --force --sign <identity> [--entitlements <file>] [--options runtime --timestamp] <executable>
```

- The identity is `-` (ad hoc) unless one is given. With a certificate, the hardened runtime and the timestamp are
  added: they are what notarization needs, and a certificate is given for no other reason. With `-` they are not:
  an ad hoc signature cannot be notarized, and the hardened runtime would only refuse what the developer is testing.
- Without `entitlements` and without an identity nothing is run, and the executable is what the linker wrote, as now.
- `--emit c`, `--emit obj` and `--emit lib` sign nothing: they write no executable. The interpreter signs nothing.
- `codesign` is the one in `PATH` (`/usr/bin/codesign`). It is run once per executable, after the link; a `test` that
  builds several test programs signs each.
- If `codesign` cannot be started, or fails, the build fails with its message and status, as for the C compiler; the
  unsigned executable is left where it was written, so it can be inspected. On a host that is not macOS, a build for
  macOS that would sign fails: "signing a macOS executable needs macOS's codesign".

### 2.3 The identity

`--sign <identity>` names the certificate, or `-`: a name as Keychain Access shows it ("Developer ID Application: …")
or its 40-digit SHA-1, passed to `codesign` as given. Without the option, the environment variable
`CEESAFE_SIGN_IDENTITY` gives it, so that a developer's machine or a CI job sets it once. Neither is read from a
manifest. `--sign` with `--emit c`, `obj` or `lib`, or for a target that is not macOS, is a usage error (status 2).

### 2.4 Errors

- `entitlements` that is not a string, or names a path starting with `-`: N0321, "'entitlements' is a property-list
  file relative to the package: entitlements = \"app.entitlements\" (ADR 0295)".
- `entitlements` in `[package]`, `[target.linux]`, `[target.windows]` or `[target.ios]`: N0321, saying it belongs in
  `[target.macos]`.
- A file that does not exist when the build signs: a build error naming the file and the package.

## 3. Consequences

- A VMM, a sandboxed tool or a JIT is built and tested with the ordinary commands: CeeVM's phase 0 is built with
  `ceesafec build` and runs, with no script.
- The signature changes the executable's bytes after the link. A reproducible build is reproducible before signing; a
  Developer ID signature carries a timestamp and is never byte-for-byte reproducible, as anywhere on macOS.
- A Developer ID build reaches Apple's timestamp server, so it needs the network; an ad hoc one does not.
- The certificate stays outside the repository; nothing in a published package names a person or a team.

## 4. Testing

- A contract test, macOS only (skipped elsewhere with a note): a program whose manifest has `[target.macos]
  entitlements` naming a plist with `com.apple.security.hypervisor` is built; `codesign --display --entitlements -`
  shows the key, `codesign --verify --strict` passes, and the program, which calls `hv_vm_get_max_vcpu_count` and
  `hv_vm_create`, exits 0. Built again without the key, it shows no entitlements and `hv_vm_create` is refused
  (`HV_DENIED`).
- `--sign -` and `CEESAFE_SIGN_IDENTITY=-` sign without entitlements; `--sign` with `--emit c` and with `--target
  linux` exit 2; a missing file fails the build with its name; `entitlements` in `[package]` and in `[target.linux]`
  is N0321; a dependency's `entitlements` changes nothing.
- A Developer ID certificate cannot be in CI: signing with one, `--options runtime` and the timestamp present
  (`codesign --display --verbose=2`), and `spctl --assess` after notarization, are verified by hand on a Mac that has
  one, and recorded.

## 5. Not in this ADR: notarization and app bundles

Notarization submits an app, a disk image or an installer package to Apple and staples the ticket to it. A bare
executable cannot be stapled, and the programs that need notarizing are shipped as apps. So notarization belongs to the
packager that makes the bundle: for CeeUI apps, `ceeui-pack macos`, which then signs the bundle's executables inside
out (each with its own entitlements, as CeeVM's engine and its app need different ones), signs the bundle, submits it
with `xcrun notarytool` (authenticated by an App Store Connect API key or a keychain profile that the developer gives,
never the repository), waits, and staples. That is a change to CeeUI, decided there, and it uses this ADR's signing for
the executables it bundles.

## 6. Questions for the owner, answered

1. A certificate implies the hardened runtime and the timestamp: there is no separate `--hardened-runtime`.
2. `CEESAFE_SIGN_IDENTITY` gives the identity when `--sign` does not.
3. A dependency's `entitlements` has no effect; the root package names every entitlement its program has.

## 7. Implementation notes (2026-12-01)

- `[target.macos] entitlements` is read by `readEntitlements` (src/packages/manifest.cee) into `Manifest.entitlements`,
  absolute; the path handling of `lib-dirs` and `include-dirs` (`$NAME`, relative to the package) is now one function,
  `manifestPath`, for all three. `collectNativeLinks` (src/main.cee) takes the root's alone into
  `NativeBuild.entitlements`. `--sign` is an option of `build` and `test`; `buildFiles` (src/host/build.cee) refuses it
  for `--emit c`, `obj`, `lib` and other targets, and `signExecutable` runs `codesign` after a successful link.
- Found while implementing: `ceesafec run` only interprets (`run needs --interp`), so the draft's "build, run and
  test" is "build and test" above; nothing else changed from the draft.
- **Verified** (macOS 27.0.1, Apple M1, 2026-12-01): `python3 tools/signing_check.py --ceesafec out/ceesafec`, 7 cases,
  0 problems, `hv_vm_create` run (succeeds with the entitlement, `HV_DENIED` without); the compiler before this ADR
  gives 8 problems. CeeVM's phase 0 and its engine, with `entitlements` in their manifests, build signed and run with
  no `codesign` step. Not verified: a Developer ID signature and notarization (by hand, §4).

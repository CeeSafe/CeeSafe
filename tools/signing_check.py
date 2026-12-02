#!/usr/bin/env python3
"""Signing a macOS executable with its entitlements (ADR 0295), checked on macOS against `codesign` and the kernel.

In a temporary package whose program calls Hypervisor.framework's `hv_vm_create`:

1. `[target.macos] entitlements` naming a plist with `com.apple.security.hypervisor`: `ceesafec build` signs the
   executable; `codesign --display --entitlements` shows the key, `codesign --verify --strict` passes, and, where the
   hypervisor is available (`sysctl kern.hv_support`), the program creates its VM.
2. Without the key: the executable carries no entitlements, and `hv_vm_create` is refused.
3. `--sign -` and `CEESAFE_SIGN_IDENTITY=-` sign ad hoc without entitlements.
4. Usage errors (status 2): `--sign` with `--emit c`, and for `--target linux`.
5. N0321: `entitlements` in `[package]` and in `[target.linux]`; a value that is not a string (an array).
6. A file that does not exist fails the build, naming it.
7. A dependency's `entitlements` has no effect.

The expectations are written from the ADR, not from the tool's output. Exit status 2, with the reason, off macOS:
not a pass.

usage: python3 tools/signing_check.py --ceesafec out/ceesafec
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

ENTITLEMENTS = """<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>com.apple.security.hypervisor</key>
    <true/>
</dict>
</plist>
"""

PROGRAM = """extern "C" {
    fn hv_vm_create(config: *mut void) -> i32;
    fn hv_vm_destroy() -> i32;
}

/// Creates the process's VM and says whether it could.
/// Safety: a null configuration asks for the defaults; the VM is destroyed when it was made.
fn main() -> i32 {
    let status = unsafe { hv_vm_create(0 as *mut void) };
    if (status == 0) {
        let _ = unsafe { hv_vm_destroy() };
        Console.writeLine("created");
        return 0;
    }
    Console.writeLine("denied");
    return 3;
}
"""

problems = []


def problem(text):
    problems.append(text)
    print(f"signing_check: FAIL: {text}")


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


def package(directory, name, tables, program=PROGRAM, kind="executable", dependencies=""):
    """A package: `tables` follow [package]'s keys as written (a key of [package], or whole tables)."""
    manifest = f'[package]\nname = "{name}"\nversion = "0.1.0"\nkind = "{kind}"\n{tables}\n'
    if dependencies:
        manifest += f"\n[dependencies]\n{dependencies}\n"
    write(os.path.join(directory, "ceesafe.toml"), manifest)
    write(os.path.join(directory, "src", "main.cee" if kind == "executable" else "lib.cee"), program)
    write(os.path.join(directory, "app.entitlements"), ENTITLEMENTS)


def run(arguments, cwd, env=None):
    return subprocess.run(arguments, cwd=cwd, capture_output=True, text=True,
                          env=dict(os.environ, **(env or {})))


def entitlements_of(executable):
    p = subprocess.run(["codesign", "--display", "--entitlements", "-", executable], capture_output=True, text=True)
    return p.stdout + p.stderr


def hypervisor_available():
    p = subprocess.run(["sysctl", "-n", "kern.hv_support"], capture_output=True, text=True)
    return p.stdout.strip() == "1"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ceesafec", required=True)
    args = parser.parse_args()
    cee = os.path.abspath(args.ceesafec)
    if sys.platform != "darwin":
        print("signing_check: skipped: signing a macOS executable is checked on macOS (ADR 0295)")
        return 2
    if shutil.which("codesign") is None:
        print("signing_check: skipped: no codesign")
        return 2
    hv = hypervisor_available()
    # A signing identity in the environment would change cases 1, 2 and 6; the checks set their own.
    clean = {"CEESAFE_SIGN_IDENTITY": ""}
    with tempfile.TemporaryDirectory() as tmp:
        # 1. Entitlements from the manifest.
        app = os.path.join(tmp, "app")
        package(app, "app", '[target.macos]\nframeworks = ["Hypervisor"]\nentitlements = "app.entitlements"\n')
        exe = os.path.join(app, "out", "app")
        b = run([cee, "build", "-o", exe], app, clean)
        if b.returncode != 0:
            problem(f"1: the build fails:\n{(b.stdout + b.stderr)[:2000]}")
        else:
            if "com.apple.security.hypervisor" not in entitlements_of(exe):
                problem("1: the signature has no com.apple.security.hypervisor")
            if subprocess.run(["codesign", "--verify", "--strict", exe], capture_output=True).returncode != 0:
                problem("1: codesign --verify --strict fails")
            if hv:
                r = run([exe], app)
                if r.returncode != 0 or "created" not in r.stdout:
                    problem(f"1: with the entitlement, hv_vm_create fails: {r.stdout.strip()}")

        # 2. Without the key.
        bare = os.path.join(tmp, "bare")
        package(bare, "bare", '[target.macos]\nframeworks = ["Hypervisor"]\n')
        exe = os.path.join(bare, "out", "bare")
        b = run([cee, "build", "-o", exe], bare, clean)
        if b.returncode != 0:
            problem(f"2: the build fails:\n{(b.stdout + b.stderr)[:2000]}")
        else:
            if "com.apple.security.hypervisor" in entitlements_of(exe):
                problem("2: an executable without the key is signed with it")
            if hv:
                r = run([exe], bare)
                if r.returncode != 3 or "denied" not in r.stdout:
                    problem(f"2: without the entitlement, hv_vm_create is not refused: {r.stdout.strip()}")

            # 3. --sign - and CEESAFE_SIGN_IDENTITY=-, without entitlements.
            for how, extra, env in (("--sign -", ["--sign", "-"], clean), ("CEESAFE_SIGN_IDENTITY=-", [],
                                                                            {"CEESAFE_SIGN_IDENTITY": "-"})):
                b = run([cee, "build", "-o", exe] + extra, bare, env)
                v = subprocess.run(["codesign", "--verify", "--strict", exe], capture_output=True)
                if b.returncode != 0 or v.returncode != 0:
                    problem(f"3: {how}: the build or its signature fails: {(b.stdout + b.stderr)[:500]}")

            # 4. Usage errors.
            for how, extra in (("--emit c", ["--emit", "c", "-o", os.path.join(bare, "out", "c")]),
                               ("--target linux", ["--target", "linux", "-o", exe + "-linux"])):
                b = run([cee, "build", "--sign", "-"] + extra, bare, clean)
                if b.returncode != 2 or "--sign signs an executable built for macOS" not in b.stderr:
                    problem(f"4: --sign with {how} is not a usage error (status {b.returncode}): {b.stderr[:300]}")

        # 5. N0321.
        for how, tables in (
            ("[package]", 'entitlements = "app.entitlements"\n'),
            ("[target.linux]", '[target.linux]\nentitlements = "app.entitlements"\n'),
            ("an array", '[target.macos]\nentitlements = ["app.entitlements"]\n'),
        ):
            bad = os.path.join(tmp, "bad")
            shutil.rmtree(bad, ignore_errors=True)
            package(bad, "bad", tables)
            c = run([cee, "check"], bad, clean)
            said = c.stdout + c.stderr
            if c.returncode == 0 or "N0321" not in said or "'entitlements'" not in said or "ADR 0295" not in said:
                problem(f"5: entitlements in {how} is not ADR 0295's N0321: {said[:300]}")

        # 6. A missing file.
        missing = os.path.join(tmp, "missing")
        package(missing, "missing", '[target.macos]\nframeworks = ["Hypervisor"]\nentitlements = "none.entitlements"\n')
        b = run([cee, "build", "-o", os.path.join(missing, "out", "missing")], missing, clean)
        if b.returncode == 0 or "none.entitlements" not in b.stderr:
            problem(f"6: a missing entitlements file does not fail the build by name: {b.stderr[:300]}")

        # 7. A dependency's entitlements have no effect.
        lib = os.path.join(tmp, "lib")
        package(lib, "lib", '[target.macos]\nentitlements = "app.entitlements"\n',
                program="/// Nothing.\npublic fn nothing() {}\n", kind="library")
        user = os.path.join(tmp, "user")
        package(user, "user", '[target.macos]\nframeworks = ["Hypervisor"]\n', dependencies='lib = { path = "../lib" }')
        f = run([cee, "fetch"], user, clean)
        exe = os.path.join(user, "out", "user")
        b = run([cee, "build", "-o", exe], user, clean)
        if f.returncode != 0 or b.returncode != 0:
            problem(f"7: the build fails:\n{(f.stdout + f.stderr + b.stdout + b.stderr)[:2000]}")
        elif "com.apple.security.hypervisor" in entitlements_of(exe):
            problem("7: a dependency's entitlements reached the root's executable")

    note = "" if hv else " (the hypervisor is not available here: hv_vm_create was not run)"
    print(f"signing_check: 7 cases, {len(problems)} problems{note}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

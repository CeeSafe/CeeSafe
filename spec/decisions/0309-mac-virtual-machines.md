# ADR 0309 — macOS virtual machines (Apple's Virtualization framework)

- Status: **Accepted** by the owner, 2026-12-04 ("Yes, I accept it as proposed"), its two questions as proposed;
  §2.1 implemented for macOS 12 and later on Apple silicon, `Unsupported` elsewhere and in the interpreter; §2.2
  later (type-system.md §26.28), its first item (screenshots and input) by ADR 0310. As vmnet and AppKit are, Virtualization.framework is loaded with dlopen by the
  runtime's `ceesafe_rt_vz.c`, which only a program that uses `macvm.cee` carries. Beside §2.1: `IoError` carries no
  text, so the framework's is `MacVirtualMachine.lastErrorText()`; `MacRestoreImage.latest()` (the newest image's
  requirements and version without downloading it, `url()` its URL, which `latestUrl()` returns) lets a program make
  a platform before it has the image; `MacVmStop.Stopped` names a stop that is neither the guest's nor an error
  (`stop()`, a window's close the guest did not answer in 20 s, a machine never started). `MacPlatform.open` reads
  nothing: `MacVirtualMachine.create` reads the file (`NotFound`) and the identity (`InvalidInput`).
  `restoreState` restores into a stopped machine, as the framework requires, which is then paused. A hardware model
  this Mac cannot run is `Unsupported`. Without the entitlement the framework's image calls fail with errors of its
  own; the runtime answers `PermissionDenied` then. Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), a virtual machine manager written
  in CeeSafe: it runs Linux, Windows and FreeBSD guests on its own engine (Hypervisor.framework, its own devices), and
  its next phase is **macOS guests**, which Apple allows on Apple silicon only through **Virtualization.framework**
  (Parallels does the same: its `prl_macvm_app` uses some fifty `VZ*` classes). Its owner chose (2026-12-04) a std
  service over the runtime, as for vmnet (ADR 0300) and sound (ADR 0302), rather than Objective-C and blocks in the
  language.
- Scope: lib/std (a new `macvm.cee`); the hosted runtime (`ceesafe_rt_vz.c`, macOS on Apple silicon only, linking
  Virtualization.framework when used); `rt.h`; the interpreter and other systems (`Unsupported`); type-system.md,
  `spec/api/std.md`; the corpus (a run-pass that loads no image and accepts `Unsupported`, a configuration that is
  validated and refused for a bad size). No language change.

## 1. Context

- **What a macOS guest needs** (macOS 12 and later as host; the APIs below as of macOS 14 unless marked):
  - *An install image*: an IPSW. `VZMacOSRestoreImage loadFileURL:completionHandler:` reads one;
    `fetchLatestSupportedWithCompletionHandler:` names the newest one this Mac can run (its URL, to download).
    `mostFeaturefulSupportedConfiguration` gives its requirements: a **hardware model** (`VZMacHardwareModel`, kept
    as bytes: `dataRepresentation`), the least CPUs and memory; null when this Mac cannot run that macOS.
  - *A platform*: `VZMacPlatformConfiguration`: the hardware model, a **machine identifier** (`VZMacMachineIdentifier`,
    made once and kept as bytes: it is the VM's identity, as a serial number is a Mac's), and an **auxiliary storage**
    file (`VZMacAuxiliaryStorage`: the VM's NVRAM, made once with the hardware model, opened after).
  - *Devices*: virtio block disks (`VZVirtioBlockDeviceConfiguration` over `VZDiskImageStorageDeviceAttachment`: a
    raw image file, read-only or not), a virtio network device (`VZNATNetworkDeviceAttachment`: the Mac's shared
    network; a MAC address), Mac graphics (`VZMacGraphicsDeviceConfiguration`: displays of a size and density), a
    Mac keyboard and trackpad (`VZMacKeyboardConfiguration`, `VZMacTrackpadConfiguration`; USB ones before macOS 14),
    virtio sound (`VZVirtioSoundDeviceConfiguration`, the Mac's output and input), shared folders
    (`VZVirtioFileSystemDeviceConfiguration` with the automount tag: they appear in the guest's Finder), entropy and
    a memory balloon.
  - *Its life*: `VZVirtualMachine` over a validated configuration (`validateWithError:`), bound to a dispatch queue;
    `start`, `requestStopWithError:` (the power button: the guest shuts down), `stop` (at once), `pause`, `resume`,
    and since macOS 14 **`saveMachineStateToURL:`** and **`restoreMachineStateFromURL:`** (a suspend, on the paused
    machine; the file is tied to the configuration). A delegate hears `guestDidStopVirtualMachine:` and
    `virtualMachine:didStopWithError:`. `VZMacOSInstaller` installs the IPSW onto the disk, its progress an
    `NSProgress`.
  - *Its screen*: `VZVirtualMachineView` (an NSView) shows the display and takes the keyboard and pointer; with a view
    the machine must live on the **main queue**. There is no framebuffer to read otherwise.
- **Who may.** The `com.apple.security.virtualization` entitlement (not restricted: ad-hoc signing carries it, ADR
  0295), which CeeVM's engine already has for vmnet. macOS guests need Apple silicon.
- **Why the runtime.** Everything is Objective-C: classes, completion blocks on queues, a delegate object, an NSView.
  The runtime already reaches Objective-C from C (`objc_msgSend` cast to each call's type) and builds blocks for
  windows (ADR 0137), the clipboard, notifications and vmnet (ADR 0300). A safe surface over a few dozen runtime
  functions is far smaller than Objective-C in the language, and keeps CeeVM free of C.
- **What a program does today.** Nothing: no CeeSafe program can run a macOS guest.

## 2. Decision

### 2.1 The library (lib/std `macvm.cee`)

```ceesafe
// Once, to make a VM: the image's requirements, a new platform (identity and NVRAM), an empty disk, the install.
let image = MacRestoreImage.load("~/Downloads/UniversalMac_26.1_Restore.ipsw")?;
let needs = image.requirements() ?? { return Err(...); };     // this Mac cannot run that macOS
let platform = MacPlatform.create("vm/aux.img", needs.hardwareModel.view())?;   // keep platform.identity()
var config = MacVmConfig.create(platform, 4, 8192)            // CPUs, MiB
    .disk("vm/disk.img", false)
    .network(MacNetwork.nat([0x52, 0x54, 0, 1, 2, 3]))
    .display(1920, 1200, 144)
    .share("Home", "/Users/me/Shared", false);
let vm = MacVirtualMachine.create(config)?;                   // validated here
vm.install("~/Downloads/UniversalMac_26.1_Restore.ipsw", (done: f64) => { /* progress 0..1 */ })?;

// Every start after: the platform from its saved identity and NVRAM.
let platform = MacPlatform.open("vm/aux.img", identity.view())?;
let vm = MacVirtualMachine.create(config)?;
vm.start()?;
let why = vm.runWindow("macOS", 1440, 900);                  // the main thread: its window until the machine stops
```

- **`MacRestoreImage`**: `load(path)`; `latestUrl() -> Result<String, IoError>` (the newest IPSW this Mac supports,
  for the program to download); `requirements() -> MacRequirements?` (`hardwareModel: Vector<u8>`, `minimumCpus`,
  `minimumMemoryMib`; null when this Mac cannot run it); `version() -> String` ("26.1 (25B78)").
- **`MacPlatform`**: `create(auxPath, hardwareModel)` (a new machine identifier and a new auxiliary storage file;
  `AlreadyExists` if the file is there); `open(auxPath, identity)`; `identity() -> Vector<u8>` (the hardware model and
  machine identifier, as one opaque byte string for the program to keep beside the VM; the runtime's own layout).
- **`MacVmConfig`** (a builder; nothing touches the system until `create`): `create(platform, cpus, memoryMib)`;
  `.disk(path, readOnly)` (raw images; the first is the boot disk), `.network(MacNetwork.nat(mac) | none())`,
  `.display(width, height, pixelsPerInch)`, `.share(tag, folder, readOnly)` (several: under the automount tag, each
  a folder in the guest's Finder), `.sound(output: bool, input: bool)`, `.keyboardAndTrackpad()` (the Mac ones, on
  by default; USB ones on macOS 13). Entropy and a memory balloon are always there.
- **`MacVirtualMachine`** (`@noncopy`; its drop stops the machine and waits): `create(config)` (validates: a
  configuration the framework refuses is `InvalidInput`, its reason in the runtime's message); `install(ipsw,
  progress)`; `start()`, `requestStop()` (the power button), `stop()` (at once), `pause()`, `resume()`,
  `saveState(path)` and `restoreState(path)` (macOS 14 and later, on a paused machine; `Unsupported` before);
  `state() -> MacVmState` (`Stopped`, `Starting`, `Running`, `Pausing`, `Paused`, `Resuming`, `Stopping`, `Saving`,
  `Restoring`, `Error`); `waitUntilStopped(timeoutMs) -> Result<MacVmStop?, IoError>` (`GuestShutDown`,
  `Error(text)`); `runWindow(title, width, height) -> MacVmStop` and `runHeadless() -> MacVmStop`: on the **main
  thread**, the app's loop (a window with the machine's view, which takes the keyboard and trackpad and resizes the
  guest's display with it; or none) until the machine stops or the window closes (then `requestStop`, and `stop` if
  the guest has not stopped in 20 s). Every other call is safe from any thread: it runs on the main queue and waits.
  It is Send and Share.
- **Errors** are `IoError`s: a refused entitlement is `PermissionDenied`; a configuration or image the framework
  refuses is `InvalidInput`; a missing file `NotFound`; others `Other`, with the framework's text in the runtime's
  message. Everything is `Unsupported` off macOS, on Intel Macs, in the interpreter, and before macOS 12 (and the
  macOS 14 calls before macOS 14).
- **Linking**: Virtualization.framework (and AppKit for the window) is linked when the program uses `macvm.cee`.

### 2.2 Later (not in this ADR's first step)

- Screenshots and input from a program (the view's contents as pixels; keys and clicks sent to the view), for CeeVM's
  control socket.
- The machine's view inside a std `Window` (ADR 0137's native handles) instead of a window of its own.
- Linux guests through Virtualization.framework (`VZLinuxBootLoader`, `VZEFIBootLoader`) and Rosetta for Linux.
- vmnet's shared and bridged networks (ADR 0300) as a guest's network (`VZBridgedNetworkDeviceAttachment` needs a
  restricted entitlement; `VZVmnetNetworkDeviceAttachment`, macOS 26, takes a vmnet network).

## 3. Consequences

- CeeVM gains `ceevm-macengine`, a second engine for macOS guests: a VM folder of type `.macvm` holds the disk, the
  auxiliary storage and the platform's identity; the launcher starts the engine that fits. Its window is the
  framework's view; its suspend is the framework's saved state.
- The runtime carries Virtualization.framework's Objective-C, blocks and main-queue rules; programs see a blocking,
  thread-safe interface, like vmnet's.

## 4. Questions for the owner

1. The names: `MacVirtualMachine`, `MacVmConfig`, `MacPlatform`, `MacRestoreImage`, `macvm.cee`. (Proposed: as
   written.)
2. The first step as §2.1 (install, run in a window or headless, power and pause, save and restore), with screenshots
   and input from the program, std-window embedding and Linux guests later (§2.2)? (Proposed: yes.)

## 5. Testing

- The corpus: run-pass (`MacRestoreImage.load` of a missing file is `NotFound`; elsewhere every call is
  `Unsupported`); a configuration with 0 CPUs or more memory than the Mac has is `InvalidInput` from `create`.
- On an Apple silicon Mac with an IPSW (not in the corpus: an IPSW is ~15 GB): a probe under `probes/` that loads the
  image, prints its requirements and version, makes a platform and a VM, and validates it; and CeeVM's own tests
  (install, boot to the setup assistant, power button, pause and resume, save and restore).

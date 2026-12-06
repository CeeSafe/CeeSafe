# ADR 0322 — The host's USB devices

- Status: **Accepted** by the owner, 2026-12-06 ("Yes, I approve ADR 0322. Go ahead"), §5's defaults; implemented
  the same day (§7). Raised by CeeVM: USB passthrough, a USB device plugged into the Mac given to a
  guest (the owner chose it, with a USB flash drive to test and a small root helper for the devices macOS drives).
  CeeSafe has no way to reach a USB device: a program sees one only as what a system driver makes of it (a disk, a
  serial port, a keyboard).
- Scope: `lib/std/usb.cee` (new), `runtime/hosted/ceesafe_rt_usb.c` (new), `runtime/include/ceesafe/rt.h`,
  type-system.md (a new section), `spec/api/std.md` (generated), the interpreter (stubs), the corpus. No language or
  emitter change.

## 1. Context

- **What a program does.** It lists the USB devices plugged in (vendor and product, names, where), opens one, picks
  its configuration, claims an interface, and runs transfers on the device's endpoints: control transfers on the
  default pipe, bulk and interrupt transfers on the others, in and out. A virtual machine forwards a guest's
  transfers this way; a programmer, a firmware updater or a lab instrument's tool talks to its device directly.
- **macOS.** IOKit's user-space USB interface (IOUSBLib: `IOUSBDeviceInterface` and `IOUSBInterfaceInterface`, COM
  interfaces in C, reached through `IOCreatePlugInInterfaceForService`) opens a device and its interfaces. A device
  whose interfaces a macOS driver has (a flash drive, a keyboard, a serial adapter) cannot be opened until it is
  taken from that driver: `USBDeviceReEnumerate` with the capture flag (macOS 10.15+) detaches the drivers, which
  macOS allows to a process running as root or holding Apple's restricted com.apple.vm.device-access entitlement;
  released, the device is re-enumerated and its drivers take it again. A device no driver has is opened by any user.
- **Linux** (usbfs, `/dev/bus/usb`, with `USBDEVFS_DISCONNECT` to detach a driver) and **Windows** (WinUSB, only for
  a device bound to WinUSB) can follow under the same API; until then they answer `Unsupported`.

## 2. Decision

### 2.1 The API (lib/std/usb.cee)

```ceesafe
for (d in UsbHost.devices()?.view()) { /* d.vendor, d.product, d.name, d.location, d.speed, d.claimed */ }
var device = UsbHost.open(location, UsbOpen.capture())?;      // capture: take it from its macOS driver (root)
device.setConfiguration(1)?;
var interface = device.claimInterface(0, 0)?;                // interface 0, alternate setting 0
let n = device.control(setup, mut buffer[..], 1000)?;        // the default pipe
let m = interface.bulkIn(0x81, mut data[..], 5000)?;         // an endpoint, by its address
interface.bulkOut(0x02, payload, 5000)?;
interface.interruptIn(0x83, mut report[..], 100)?;
// dropped: the interface released, the device closed and, if captured, given back to macOS's drivers
```

- **`UsbHost.devices() -> Result<Vector<UsbDeviceInfo>, IoError>`**: each device plugged in: `vendor: u16`,
  `product: u16`, `release: u16` (bcdDevice), `deviceClass: u8`, `name: String` (its product string, else ""),
  `maker: String` (its manufacturer string), `serial: String`, `location: u64` (stable while it stays plugged in
  where it is), `speed: UsbSpeed` (`Low`, `Full`, `High`, `Super`, `SuperPlus`), `claimed: bool` (a system driver has
  it: opening it needs `capture`).
- **`UsbHost.open(location: u64, options: UsbOpen) -> Result<UsbDeviceHandle, IoError>`**: `UsbOpen.plain()` or
  `UsbOpen.capture()`. A capture refused (not root, no entitlement): `PermissionDenied`; nothing plugged in there:
  `NotFound`. A claimed device opens plain (IOKit allows it), but its claimed interfaces are `PermissionDenied`.
- **`UsbDeviceHandle`**: `descriptor() -> Vector<u8>` (its device descriptor, 18 bytes) and
  `configurationDescriptor(index) -> Result<Vector<u8>, IoError>` (whole, with its interfaces and endpoints);
  `setConfiguration(value)`; `control(setup: [u8; 8], data: SliceMut<u8>, timeoutMs) -> Result<usize, IoError>` (the
  setup packet as the USB specification lays it out; `data` read into or written from by its direction);
  `claimInterface(number, alternate) -> Result<UsbInterfaceHandle, IoError>`; `reset()`. Dropping it closes the
  device and, if captured, gives it back.
- **`UsbInterfaceHandle`**: `bulkIn`, `bulkOut`, `interruptIn`, `interruptOut` by endpoint address, each with a
  timeout in milliseconds (`TimedOut` when it passes), giving the bytes moved; `clearStall(endpoint)`; dropping it
  releases the interface. A stalled endpoint is `BrokenPipe`, which a program clears; a device unplugged
  `NotConnected`. `endpoints()` gives a `UsbEndpoints` handle for other threads (`BadDescriptor` once released).
- **Threads.** Every call blocks its caller (the transfers run on IOKit's synchronous calls); handles are `Send`, and
  one interface's endpoints may be used from several threads at once (a VM runs its bulk in and out side by side).
- **Isochronous transfers** (webcams, audio) are not in this ADR.

### 2.2 The runtime (ceesafe_rt_usb.c)

- IOKit and CoreFoundation are loaded with dlopen, as the other macOS runtimes load their frameworks; the device is
  found by its location (`kUSBDevicePropertyLocationID`) in the IOUSBHostDevice services; the plug-in interfaces are
  the newest the system has (`kIOUSBDeviceInterfaceID650`, `kIOUSBInterfaceInterfaceID700`).
- Capture: `USBDeviceOpenSeize`, else `USBDeviceReEnumerate(kUSBReEnumerateCaptureDeviceMask)` and an open of the
  re-enumerated device; at close `USBDeviceReEnumerate(kUSBReEnumerateReleaseDeviceMask)`.
- Handles are numbers into a table under a lock, as ceesafe_rt_vz.c's machines are.

## 3. Alternatives considered

- **IOUSBHost (Objective-C, macOS 10.15+)**: newer, but its capture option needs the entitlement alone, where
  IOUSBLib's re-enumeration also lets root capture.
- **libusb**: a C dependency CeeSafe does not ship; the runtime's own IOKit calls are fewer lines than its glue.
- **The device handle passed to an unprivileged process**: IOKit's handles are Mach port rights of the process that
  opened them, not file descriptors; a root helper therefore carries out the transfers itself (CeeVM's design).

## 4. Consequences

- A new module and types: `UsbHost`, `UsbDeviceInfo`, `UsbSpeed`, `UsbOpen`, `UsbDeviceHandle`, `UsbInterfaceHandle`.
- macOS first; Linux and Windows answer `Unsupported` until later ADRs.

## 5. Questions for the owner

1. **IOUSBLib** (root may capture) rather than IOUSBHost (entitlement only).
2. **Blocking calls** on the caller's thread; no async form in this ADR.
3. **No isochronous transfers** yet.

## 6. Testing

- The corpus: `run-pass` of the values and of `UsbHost.devices()` (a list, possibly empty; `Unsupported` in the
  interpreter).
- On the owner's Mac: the flash drive listed (vendor, product, claimed); opened with capture as root; its device and
  configuration descriptors read; a mass-storage INQUIRY and READ(10) of its first sector through bulk transfers
  (Bulk-Only Transport); released, macOS mounts it again.

## 7. Implementation and evidence (2026-12-06)

- `lib/std/usb.cee` (§2.1, with `UsbEndpoints` for other threads), `runtime/hosted/ceesafe_rt_usb.c` (IOKit and
  CoreFoundation through dlsym: the object needs only libc), `rt.h`, `src/backend/c_backend.cee` (the file linked
  when a program calls `ceesafe_usb_`), `src/interpreter/io.cee` (Unsupported), type-system.md §26.29,
  `tests/reference/tests/corpus/run-pass/adr0322-usb-host-devices.cee` (natively and in the interpreter).
- **Capture without root**: macOS re-enumerates the device and answers success, but its drivers take it again at
  once. The runtime checks after a capture that no driver has the device, and answers `PermissionDenied` when one
  does (the drive stayed mounted).
- **The owner's flash drive** (SanDisk 3.2Gen1, 0781:55ab, 61.5 GB FAT32), 2026-12-06: listed, claimed. Without root
  the interface of a plain open and the capture were `PermissionDenied`, the volume still mounted. As root (the
  volume unmounted first): captured; device descriptor (18 bytes, USB 3.2); configuration 1 (44 bytes, interface 0,
  bulk in 0x81, out 0x02); Bulk-Only Transport INQUIRY ("USB", "SanDisk 3.2Gen1"), READ CAPACITY (120176640 blocks
  of 512 bytes), READ(10) of block 0 (the boot signature 55 AA, partition type 0x0B FAT32, as `diskutil` says); at
  the drop the drive went back to macOS, which mounted it again.

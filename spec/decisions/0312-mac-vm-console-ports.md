# ADR 0312 — A macOS virtual machine's console ports

- Status: **Accepted** by the owner, 2026-12-05 ("Accept as proposed"), its question as proposed. Extends ADR 0309
  (`MacVmConfig`, `MacVirtualMachine`). No language change.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`): its guest agent, a CeeSafe program in the guest, puts a resumed
  guest's clock right and reports the guest's addresses. In Linux and FreeBSD guests it talks to the engine over a
  named virtio console port, in Windows over a USB serial port (both CeeVM's own devices). A macOS guest's devices
  are Virtualization.framework's, and `MacVmConfig` offers no channel between a program on the Mac and one in the
  guest.
- Scope: lib/std `macvm.cee`; the hosted runtime `ceesafe_rt_vz.c`; `rt.h`; type-system.md §26.28;
  `spec/api/std.md`; the interpreter (`Unsupported`); the corpus.

## 1. Context

- **The framework's console** (macOS 13 and later): `VZVirtioConsoleDeviceConfiguration` holds ports
  (`VZVirtioConsolePortConfiguration`), each with a `name` and an attachment; `VZFileHandleSerialPortAttachment`
  joins a port to a pair of file handles, which the host program reads and writes. `VZVirtioConsoleDevice`'s
  delegate is told when a program in the guest opens or closes a port (`consoleDevice:didOpenPort:`,
  `didClosePort:`).
- **In a macOS guest** a named port is a terminal device, `/dev/cu.NAME` (one report: a port named
  `myserialport` was `/dev/cu.myserialport` in a macOS 14 guest; unnamed ones were `/dev/cu.virtio`,
  `/dev/cu.virtio1`). Linux guests show the same ports as `/dev/virtio-ports/NAME`. The same report saw bytes from
  the host not reach the guest's program; a terminal not made raw (as FreeBSD's port needed, CeeVM 9f027c7) is the
  likely cause, to be checked here.
- **The alternative** is vsock (`VZVirtioSocketDevice`), which macOS guests have too, but a program in the guest
  would need `AF_VSOCK` sockets, which lib/std lacks; a console port is a file to it.

## 2. Decision

### 2.1 The library (lib/std `macvm.cee`)

```ceesafe
var config = MacVmConfig.create(platform, 4, 8192)
    .disk("vm/disk.img", false)
    .consolePort("org.ceevm.agent.0");               // a named port of a virtio console
let vm = MacVirtualMachine.create(config)?;
// another thread, while the main thread is in runWindow or runHeadless:
var buffer = [0u8; 4096];
let n = vm.readPort("org.ceevm.agent.0", mut buffer[..], 200)?;  // what the guest wrote; 0 after 200 ms of nothing
vm.writePort("org.ceevm.agent.0", "0 time 1796455474237295000\n".bytes())?;
let open = vm.portIsOpen("org.ceevm.agent.0");       // a program in the guest holds it open
```

- **`MacVmConfig.consolePort(name: StringView) -> MacVmConfig`**: a port named `name` (1 to 63 bytes, printable
  ASCII), up to four, on one virtio console device. Nothing touches the system before `MacVirtualMachine.create`.
- **`MacVirtualMachine.readPort(name, into: SliceMut<u8>, timeoutMs: u32) -> Result<usize, IoError>`**: the bytes
  the guest wrote to the port and this program has not read, at most `into.length`, waiting up to `timeoutMs` for
  some; `Ok(0)` when none came. **`writePort(name, bytes: Slice<u8>) -> Result<void, IoError>`**: bytes for the
  guest; they wait (up to 1 MiB, then `StorageFull`) until a program in the guest reads them.
  **`portIsOpen(name) -> bool`**: a program in the guest holds the port open (the delegate's open and close;
  false before macOS 13's delegate, or when unknown). A name that is not one of the configuration's ports is
  `NotFound`. These are safe from any thread, as `MacVirtualMachine`'s other calls; reading and writing need no
  main-thread help (they are the runtime's pipes).
- **`Unsupported`** before macOS 13, and where `MacVirtualMachine` is (off macOS, Intel, the interpreter).
- **What the runtime does** (not the API): one `VZVirtioConsoleDeviceConfiguration`, a port configuration per name
  (`isConsole` false), each attached with `VZFileHandleSerialPortAttachment` to two pipes it holds; its reads poll
  the guest's pipe with the timeout, its writes go to the other through a buffer; a delegate (the machine's own
  class) records each port's open and close.

### 2.2 Unchanged

A machine without ports has no console device, as before.

## 3. Consequences

- CeeVM's macOS engine gives its guests the port `org.ceevm.agent.0` and runs the same agent protocol as its other
  engine (the time after a resume, the guest's addresses); its agent, built for macOS, opens `/dev/cu.org.ceevm.
  agent.0`, makes it raw, and runs as a launchd daemon.
- Saved state (`saveState`, `restoreState`) is the framework's: bytes in flight in the runtime's buffers are not in
  it, and a program in the guest that held the port open after a restore holds it still.

## 4. Questions for the owner

1. The API as §2.1: ports named in the configuration, read with a timeout and written through a buffer, their
   open state from the framework's delegate. (Proposed: yes.)

## 5. Testing

- The corpus: a run-pass where a configuration with ports is refused or unsupported as ADR 0309's test's are, and
  the calls are `Unsupported` in the interpreter.
- On an Apple silicon Mac with an installed macOS guest (not in the corpus): CeeVM's macOS engine with the agent in
  the guest: its hello read through `readPort`, the time sent with `writePort` and set, after a suspend and a
  resume as well.

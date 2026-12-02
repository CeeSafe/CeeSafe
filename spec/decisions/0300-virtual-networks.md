# ADR 0300 — Virtual network interfaces (macOS vmnet)

- Status: **Accepted** by the owner, 2026-12-02 ("I accept ADR 0299 and 0300 as written"), its three questions as
  proposed; §2.1 implemented for macOS (shared, host-only, bridged), `Unsupported` elsewhere and in the interpreter;
  §2.2 later. IoError carries no text, so the entitlement a refusal points to is named in the documentation
  (type-system.md §26.26), not in the error. Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), a virtual machine manager written
  in CeeSafe. Its guests reach the network through a user-mode NAT in the engine (CeeVM's own TCP/UDP relay): the
  guest gets out, but the Mac cannot reach the guest (no ping, no port without a forward), and the guest cannot be
  reached from other VMs. Parallels, UTM and Apple's Virtualization framework give a guest an address on a network the
  Mac shares (192.168.64.x): the Mac pings it and connects to any of its ports, and VMs see one another. On macOS that
  network is **vmnet.framework**.
- Scope: lib/std (a new `vnet.cee`, `VirtualNetwork`); the hosted runtime (`ceesafe_rt_vmnet.c`, macOS only, linking
  vmnet.framework when used); `rt.h`; the interpreter and other systems (`Unsupported`); type-system.md,
  `spec/api/std.md`; the corpus (a run-pass that asks for an interface and accepts `Unsupported` or `Denied`). No
  language change.
- Released: ceesafec 0.95.47, 2026-12-02.

## 1. Context

- **vmnet.** `vmnet_start_interface(desc, queue, handler)` makes a virtual Ethernet interface in one of three modes:
  **shared** (NAT through the Mac's default route, DHCP and DNS from the Mac, the Mac at 192.168.64.1), **host-only**
  (the Mac and the VMs, no way out), **bridged** (on a physical interface's network). The handler, a block on a
  dispatch queue, gives the interface's MAC address, MTU and largest packet. `vmnet_read` and `vmnet_write` move
  batches of Ethernet frames (`struct vmpktdesc`, iovecs); `vmnet_interface_set_event_callback` calls a block when
  packets are waiting; `vmnet_stop_interface` ends it. macOS 26 adds **networks** (`vmnet_network_create`: a subnet,
  port forwarding rules, DHCP reservations; interfaces started on one share it, and a network can be handed to another
  process by an XPC serialization).
- **Who may.** Measured on macOS 27 (2026-12-02, an ad-hoc signed probe run by an ordinary user): shared mode, by the
  classic call and by a macOS 26 network, succeeds **with the `com.apple.security.virtualization` entitlement** and
  fails without it (`VMNET_FAILURE`, `VMNET_INVALID_ACCESS`); `com.apple.security.hypervisor` alone is not enough.
  That entitlement is not restricted: ad-hoc signing carries it (ADR 0295's signing). Older systems needed root or the
  restricted `com.apple.vm.networking`; bridged mode may still. The library does not decide: it starts the interface
  and reports `Denied` when the system refuses.
- **Why the runtime.** The API is blocks on dispatch queues. cbind (ADR 0095) generates C declarations, not block
  literals, and CeeSafe has no block type; the runtime's C already holds blocks and Objective-C for windows (ADR 0137),
  the clipboard and notifications. A safe surface over a handful of runtime functions is smaller than block interop in
  the language, and no other caller needs blocks yet.
- **What a program does today.** A user-mode NAT of its own (CeeVM's, 860 lines) or `unsafe` C.

## 2. Decision

### 2.1 The library (lib/std `vnet.cee`)

```ceesafe
let net = VirtualNetwork.start(VirtualNetworkOptions.shared())?;   // blocks until vmnet answers
let mac = net.macAddress();                                        // [u8; 6], for the guest's NIC
var frames = Vector<Vector<u8>>.create();
loop {
    net.wait(100)?;                                                // packets waiting, or 100 ms gone
    net.read(mut frames)?;                                         // appends what is waiting, up to 64 frames
    for (f in frames.view()) { /* give f to the guest */ }
    frames.clear();
}
net.write(frame)?;                                                 // one Ethernet frame to the network
```

- **`VirtualNetworkOptions`**: `shared()`, `hostOnly()`, `bridged(interfaceName)`; `.isolated()` (cannot reach the
  other interfaces of the network: `vmnet_enable_isolation_key`); `.macAddress([u8; 6])` (asks for a fixed one, as a
  VM's saved NIC wants: `vmnet_mac_address_key`, where the system honours it; otherwise it picks); `.subnet(start,
  end, mask)` for shared and host-only (`vmnet_start_address_key`…).
- **`VirtualNetwork`** (`@noncopy`; its drop stops the interface and waits for the stop): `start(options)`;
  `macAddress()`, `mtu()`, `maxPacketSize()`, `subnet()` (what the system chose: the Mac's address on it, the mask);
  `read(mut frames: Vector<Vector<u8>>)` (appends the waiting frames, each at most `maxPacketSize`; none is not an
  error); `write(frame: Slice<u8>)`; `wait(timeoutMs) -> Result<bool, IoError>` (true when packets are waiting: the
  event block signals a condition the runtime keeps); `bridgeableInterfaces() -> Vector<String>`
  (`vmnet_copy_shared_interface_list`). It is Send, not Share: one thread reads, and a `Mutex` shares it when another
  writes; or `writer()` gives a second handle that only writes (vmnet's read and write are safe from two threads).
- **Errors** are `IoError`s: the system's refusal (`VMNET_INVALID_ACCESS`, a missing entitlement) is
  `PermissionDenied`, with the entitlement named in the runtime's message; `VMNET_INVALID_ARGUMENT` is `InvalidInput`;
  others `Other`. Every operation is `Unsupported` off macOS, in the interpreter, and before macOS 10.15.
- **Linking**: vmnet.framework is linked when the program uses `VirtualNetwork` (as the window's frameworks are), so
  other programs do not load it.

### 2.2 Later (not in this ADR's first step)

- macOS 26's networks (`vmnet_network_create`): port forwarding rules, DHCP reservations, a network shared by several
  engine processes through its XPC serialization (the manager makes the network, each VM's engine joins it).
- Linux: a tap device on a bridge (needs `CAP_NET_ADMIN`), behind the same type.

## 3. Consequences

- CeeVM's engine gains a `--net shared` (and `host`) mode beside its NAT: the guest's virtio-net frames go to and from
  a `VirtualNetwork`; the guest takes 192.168.64.x by DHCP; the Mac reaches it on any port. The engine's signing adds
  `com.apple.security.virtualization`. The NAT stays as the mode that needs no entitlement, and for other systems.
- The runtime carries vmnet's blocks; programs see a blocking, thread-friendly interface, like the rest of std's I/O.

## 4. Questions for the owner

1. A std `VirtualNetwork` over the runtime, rather than block support in the language or cbind? (Proposed: std.)
2. The first step: shared, host-only and bridged over the classic API, with macOS 26 networks later? (Proposed: yes.)
3. The names: `VirtualNetwork`, `VirtualNetworkOptions`, `vnet.cee`. (Proposed: as written.)

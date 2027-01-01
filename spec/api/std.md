# lib/std

- [struct AsyncConsole](#struct-asyncconsole)
- [struct AsyncFd](#struct-asyncfd)
- [struct AsyncTcpListener](#struct-asynctcplistener)
- [struct StreamCloser](#struct-streamcloser)
- [struct AsyncTcpStream](#struct-asynctcpstream)
- [struct VsockAddress](#struct-vsockaddress)
- [struct AsyncVsockListener](#struct-asyncvsocklistener)
- [struct AsyncVsockStream](#struct-asyncvsockstream)
- [struct AsyncUnixListener](#struct-asyncunixlistener)
- [struct AsyncUnixStream](#struct-asyncunixstream)
- [struct AsyncUnixDatagram](#struct-asyncunixdatagram)
- [struct UnixReceived](#struct-unixreceived)
- [struct AsyncUdpSocket](#struct-asyncudpsocket)
- [struct AsyncPingSocket](#struct-asyncpingsocket)
- [struct AsyncSockets](#struct-asyncsockets)
- [struct AsyncFiles](#struct-asyncfiles)
- [interface AsyncReader](#interface-asyncreader)
- [interface AsyncWriter](#interface-asyncwriter)
- [struct AsyncStandardOutput](#struct-asyncstandardoutput)
- [struct AsyncStreams](#struct-asyncstreams)
- [enum BluetoothTransport](#enum-bluetoothtransport)
- [enum BluetoothError](#enum-bluetootherror)
- [struct BluetoothDevice](#struct-bluetoothdevice)
- [struct Bluetooth](#struct-bluetooth)
- [struct BluetoothLink](#struct-bluetoothlink)
- [struct Budget](#struct-budget)
- [struct BufferedReader](#struct-bufferedreader)
- [struct BufferedWriter](#struct-bufferedwriter)
- [struct AsyncBufferedReader](#struct-asyncbufferedreader)
- [struct AsyncBufferedWriter](#struct-asyncbufferedwriter)
- [struct ChaCha20Poly1305](#struct-chacha20poly1305)
- [enum SendError](#enum-senderror)
- [struct Channel](#struct-channel)
- [struct AsyncMutex](#struct-asyncmutex)
- [struct AsyncMutexGuard](#struct-asyncmutexguard)
- [struct Crc32](#struct-crc32)
- [struct Crc32c](#struct-crc32c)
- [struct Crc64Nvme](#struct-crc64nvme)
- [struct Adler32](#struct-adler32)
- [struct Xxh64](#struct-xxh64)
- [struct Md5](#struct-md5)
- [struct Sha1](#struct-sha1)
- [struct Sha256](#struct-sha256)
- [struct HmacSha256](#struct-hmacsha256)
- [struct Pbkdf2HmacSha256](#struct-pbkdf2hmacsha256)
- [struct Aes256Gcm](#struct-aes256gcm)
- [struct Aes128Gcm](#struct-aes128gcm)
- [struct Aes128](#struct-aes128)
- [struct Aes256](#struct-aes256)
- [struct Pkcs7](#struct-pkcs7)
- [struct ConstantTime](#struct-constanttime)
- [interface HashKey](#interface-hashkey)
- [struct Hasher](#struct-hasher)
- [fn deriveHash](#fn-derivehash)
- [struct HashMap](#struct-hashmap)
- [enum DecodeError](#enum-decodeerror)
- [enum DeflateFormat](#enum-deflateformat)
- [struct Progress](#struct-progress)
- [struct Inflater](#struct-inflater)
- [struct Deflater](#struct-deflater)
- [struct Deflate](#struct-deflate)
- [struct Zlib](#struct-zlib)
- [struct Gzip](#struct-gzip)
- [struct Snappy](#struct-snappy)
- [struct Zstd](#struct-zstd)
- [struct ZstdDecoder](#struct-zstddecoder)
- [struct ZstdDictionary](#struct-zstddictionary)
- [struct ZstdWorkspace](#struct-zstdworkspace)
- [struct ZstdEncoder](#struct-zstdencoder)
- [struct DesktopAccess](#struct-desktopaccess)
- [struct DesktopSize](#struct-desktopsize)
- [struct DesktopPicture](#struct-desktoppicture)
- [struct DesktopInput](#struct-desktopinput)
- [struct SystemClipboard](#struct-systemclipboard)
- [struct FileReplacement](#struct-filereplacement)
- [interface AppendAscii](#interface-appendascii)
- [struct TextAppend](#struct-textappend)
- [struct TextAppender](#struct-textappender)
- [struct ByteAppend](#struct-byteappend)
- [struct ByteAppender](#struct-byteappender)
- [enum FileKind](#enum-filekind)
- [struct FileStatus](#struct-filestatus)
- [enum FileTime](#enum-filetime)
- [struct PathOptions](#struct-pathoptions)
- [struct OpenOptions](#struct-openoptions)
- [struct DirectoryEntry](#struct-directoryentry)
- [struct VolumeStatus](#struct-volumestatus)
- [enum PathKind](#enum-pathkind)
- [struct ProcessOutput](#struct-processoutput)
- [enum ChildStream](#enum-childstream)
- [enum InheritedKind](#enum-inheritedkind)
- [struct Handover](#struct-handover)
- [struct Inherited](#struct-inherited)
- [struct ChildOptions](#struct-childoptions)
- [enum ChildExit](#enum-childexit)
- [struct ChildProcess](#struct-childprocess)
- [struct ChildInput](#struct-childinput)
- [struct ChildOutput](#struct-childoutput)
- [struct Environment](#struct-environment)
- [struct EnvironmentVariable](#struct-environmentvariable)
- [struct EnvironmentVariableOs](#struct-environmentvariableos)
- [struct EnvironmentVariables](#struct-environmentvariables)
- [struct EnvironmentVariablesOs](#struct-environmentvariablesos)
- [struct OpenFileLimit](#struct-openfilelimit)
- [struct ProcessLimits](#struct-processlimits)
- [struct ProcessMemory](#struct-processmemory)
- [enum ProcessSignal](#enum-processsignal)
- [struct ProcessSignals](#struct-processsignals)
- [struct TerminalSize](#struct-terminalsize)
- [enum TerminalInput](#enum-terminalinput)
- [struct RawTerminal](#struct-rawterminal)
- [struct ChildTerminal](#struct-childterminal)
- [struct VolumeSpace](#struct-volumespace)
- [struct Directory](#struct-directory)
- [struct HostServices](#struct-hostservices)
- [struct FileMetadata](#struct-filemetadata)
- [enum FileLock](#enum-filelock)
- [struct FileLocks](#struct-filelocks)
- [enum ConsoleStream](#enum-consolestream)
- [struct ZoneName](#struct-zonename)
- [struct UnixTime](#struct-unixtime)
- [interface TimeZone](#interface-timezone)
- [struct FixedZone](#struct-fixedzone)
- [struct SystemZone](#struct-systemzone)
- [struct Clock](#struct-clock)
- [struct Random](#struct-random)
- [struct IsolationReport](#struct-isolationreport)
- [struct Isolation](#struct-isolation)
- [struct MacRequirements](#struct-macrequirements)
- [struct MacRestoreImage](#struct-macrestoreimage)
- [struct MacPlatform](#struct-macplatform)
- [struct MacNetwork](#struct-macnetwork)
- [struct MacVmConfig](#struct-macvmconfig)
- [enum MacVmState](#enum-macvmstate)
- [struct MacScreen](#struct-macscreen)
- [struct MacKey](#struct-mackey)
- [struct MacModifiers](#struct-macmodifiers)
- [enum MacButton](#enum-macbutton)
- [enum MacVmStop](#enum-macvmstop)
- [struct MacVirtualMachine](#struct-macvirtualmachine)
- [interface MappedRead](#interface-mappedread)
- [struct SharedMapping](#struct-sharedmapping)
- [struct ReadOnlyMapping](#struct-readonlymapping)
- [struct Montgomery](#struct-montgomery)
- [enum SocketAddress](#enum-socketaddress)
- [interface SocketEndpoint](#interface-socketendpoint)
- [struct SocketAddresses](#struct-socketaddresses)
- [struct ListenOptions](#struct-listenoptions)
- [struct IoParts](#struct-ioparts)
- [struct IoList](#struct-iolist)
- [struct UdpOptions](#struct-udpoptions)
- [struct Datagram](#struct-datagram)
- [struct PingReply](#struct-pingreply)
- [struct UdpReceived](#struct-udpreceived)
- [struct UdpMessage](#struct-udpmessage)
- [struct AsyncDns](#struct-asyncdns)
- [struct NetworkAddress](#struct-networkaddress)
- [struct NetworkInterfaces](#struct-networkinterfaces)
- [enum NotificationError](#enum-notificationerror)
- [struct Notifications](#struct-notifications)
- [interface OrderKey](#interface-orderkey)
- [fn deriveCompare](#fn-derivecompare)
- [struct OrderedCursor](#struct-orderedcursor)
- [struct OrderedMap](#struct-orderedmap)
- [struct PhotoSize](#struct-photosize)
- [struct PhotoFile](#struct-photofile)
- [struct VideoFile](#struct-videofile)
- [enum PushError](#enum-pusherror)
- [enum PushService](#enum-pushservice)
- [struct PushToken](#struct-pushtoken)
- [struct Push](#struct-push)
- [struct PushRequest](#struct-pushrequest)
- [struct NotificationExtension](#struct-notificationextension)
- [struct AppGroup](#struct-appgroup)
- [enum CloudState](#enum-cloudstate)
- [struct CloudFolder](#struct-cloudfolder)
- [enum SecretError](#enum-secreterror)
- [struct Secrets](#struct-secrets)
- [enum KeyAttestation](#enum-keyattestation)
- [struct DeviceKeyInfo](#struct-devicekeyinfo)
- [struct DeviceKey](#struct-devicekey)
- [struct SharedMemory](#struct-sharedmemory)
- [struct StandardInput](#struct-standardinput)
- [struct StandardOutput](#struct-standardoutput)
- [struct StandardError](#struct-standarderror)
- [struct ConsoleText](#struct-consoletext)
- [struct ThreadServices](#struct-threadservices)
- [struct Mutex](#struct-mutex)
- [struct MutexGuard](#struct-mutexguard)
- [struct Arc](#struct-arc)
- [enum SpawnError](#enum-spawnerror)
- [struct OnceLock](#struct-oncelock)
- [struct TaskLocal](#struct-tasklocal)
- [struct Testing](#struct-testing)
- [struct TestFailure](#struct-testfailure)
- [struct Check](#struct-check)
- [struct CheckResult](#struct-checkresult)
- [struct TestRun](#struct-testrun)
- [enum UsbSpeed](#enum-usbspeed)
- [struct UsbDeviceInfo](#struct-usbdeviceinfo)
- [struct UsbOpen](#struct-usbopen)
- [struct UsbHost](#struct-usbhost)
- [struct UsbDeviceHandle](#struct-usbdevicehandle)
- [struct UsbInterfaceHandle](#struct-usbinterfacehandle)
- [struct UsbEndpoints](#struct-usbendpoints)
- [struct VirtualNetworkOptions](#struct-virtualnetworkoptions)
- [struct VirtualSubnet](#struct-virtualsubnet)
- [struct VirtualNetwork](#struct-virtualnetwork)
- [struct VirtualNetworkWriter](#struct-virtualnetworkwriter)
- [enum WindowError](#enum-windowerror)
- [enum WindowSurface](#enum-windowsurface)
- [enum WindowHandle](#enum-windowhandle)
- [struct WindowSize](#struct-windowsize)
- [struct WindowInsets](#struct-windowinsets)
- [enum WindowReturnKey](#enum-windowreturnkey)
- [enum WindowTextKind](#enum-windowtextkind)
- [enum WindowAppEvent](#enum-windowappevent)
- [struct WindowBox](#struct-windowbox)
- [enum WindowButton](#enum-windowbutton)
- [struct WindowModifiers](#struct-windowmodifiers)
- [enum WindowKey](#enum-windowkey)
- [enum WindowCursor](#enum-windowcursor)
- [enum WindowStyle](#enum-windowstyle)
- [struct WindowArea](#struct-windowarea)
- [struct WindowTitleBar](#struct-windowtitlebar)
- [enum WindowEvent](#enum-windowevent)
- [struct WindowDrop](#struct-windowdrop)
- [struct WindowDragOver](#struct-windowdragover)
- [struct WindowPromised](#struct-windowpromised)
- [enum WindowDragItems](#enum-windowdragitems)
- [struct WindowPromise](#struct-windowpromise)
- [struct WindowDragEnd](#struct-windowdragend)
- [enum WindowTouchPhase](#enum-windowtouchphase)
- [struct WindowTouch](#struct-windowtouch)
- [enum WindowAccessRole](#enum-windowaccessrole)
- [struct WindowAccessNode](#struct-windowaccessnode)
- [enum WindowAccessAction](#enum-windowaccessaction)
- [struct WindowAccessRequest](#struct-windowaccessrequest)
- [enum WindowAccessWriteKind](#enum-windowaccesswritekind)
- [struct WindowAccessWrite](#struct-windowaccesswrite)
- [struct WindowWaker](#struct-windowwaker)
- [struct Window](#struct-window)
- [struct MenuShortcut](#struct-menushortcut)
- [struct Menu](#struct-menu)
- [struct StatusItem](#struct-statusitem)
- [struct FileDialog](#struct-filedialog)
- [enum MediaKind](#enum-mediakind)
- [struct PickedMedia](#struct-pickedmedia)
- [struct MediaPicker](#struct-mediapicker)
- [struct ShareSheet](#struct-sharesheet)
- [struct Launcher](#struct-launcher)
- [enum HapticKind](#enum-haptickind)
- [struct Haptics](#struct-haptics)
- [struct Contact](#struct-contact)
- [struct Contacts](#struct-contacts)
- [struct GoogleAccount](#struct-googleaccount)
- [enum Permission](#enum-permission)
- [enum PermissionState](#enum-permissionstate)
- [struct Permissions](#struct-permissions)
- [struct Position](#struct-position)
- [enum LocateFor](#enum-locatefor)
- [struct Locator](#struct-locator)
- [struct AudioRecorder](#struct-audiorecorder)
- [struct AudioPlayer](#struct-audioplayer)
- [enum PdfError](#enum-pdferror)
- [struct PdfPageSize](#struct-pdfpagesize)
- [struct PdfDocument](#struct-pdfdocument)
- [struct CallAudio](#struct-callaudio)
- [struct SoundOutput](#struct-soundoutput)
- [struct VideoSettings](#struct-videosettings)
- [struct EncodedFrame](#struct-encodedframe)
- [struct DesktopSound](#struct-desktopsound)
- [struct CallVideo](#struct-callvideo)
- [enum IncomingCallKind](#enum-incomingcallkind)
- [struct IncomingCallEvent](#struct-incomingcallevent)
- [struct IncomingCalls](#struct-incomingcalls)
- [struct VideoPlayer](#struct-videoplayer)
- [struct VideoView](#struct-videoview)
- [enum ScanState](#enum-scanstate)
- [enum ScanCodes](#enum-scancodes)
- [struct CodeScanner](#struct-codescanner)

## struct AsyncConsole

```ceesafe
public struct AsyncConsole
```

Console output for tasks: in order with Console's, and never blocking the thread (ADR 0031 §3.5).

### AsyncConsole.write

```ceesafe
@neverPanics
public async fn write(text: StringView) -> Result<void, AsyncError>
```

Writes `text` to standard output.

### AsyncConsole.writeLine

```ceesafe
@neverPanics
public async fn writeLine(text: StringView) -> Result<void, AsyncError>
```

Writes `text` and a newline to standard output.

### AsyncConsole.writeError

```ceesafe
@neverPanics
public async fn writeError(text: StringView) -> Result<void, AsyncError>
```

Writes `text` to standard error.

### AsyncConsole.writeErrorLine

```ceesafe
@neverPanics
public async fn writeErrorLine(text: StringView) -> Result<void, AsyncError>
```

Writes `text` and a newline to standard error (ADR 0365 §2.4).

### AsyncConsole.output

```ceesafe
@neverPanics
public fn output() -> AsyncStandardOutput
```

Standard output as an `AsyncWriter` (ADR 0349 §2.4), in order with `write`.

## struct AsyncFd

```ceesafe
public struct AsyncFd
```

Readiness of a descriptor the program owns, for tasks (ADR 0183; type-system.md §40.4): a device's or a pipe's, set
non-blocking by the program, which does its own I/O on it. The executor waits for it with every other descriptor it
waits for (kqueue, epoll edge-triggered, or poll), so the task parks with no thread of its own.

The executor learns readiness from edges: call `readable` or `writable` only after an operation on the descriptor
would have blocked (EAGAIN), and retry the operation when it returns, which may be early. A descriptor the program
closes itself is announced first with `closing`, so a later one under the same number is waited for again.

POSIX hosts only: on Windows, whose executor waits for sockets only, both return `Err(Io(Unsupported))`.

### AsyncFd.readable

```ceesafe
@neverPanics
public async fn readable(fd: i32) -> Result<void, AsyncError>
```

Parks the task until `fd` may be readable (POLLIN): Err(Cancelled) or Err(TimedOut) if the task is cancelled
or its shield's time is up, before or while it waits (type-system.md §40.7).
Safety: the runtime only records the descriptor for the executor's wait.

### AsyncFd.writable

```ceesafe
@neverPanics
public async fn writable(fd: i32) -> Result<void, AsyncError>
```

Parks the task until `fd` may be writable (POLLOUT; usbfs reports a finished URB so): as `readable`.
Safety: as `readable`.

### AsyncFd.closing

```ceesafe
@neverPanics
public fn closing(fd: i32)
```

Before the program closes `fd` with its own call: the executor forgets what it knew of the number.
Safety: the runtime only moves a counter.

## struct AsyncTcpListener

```ceesafe
@noncopy
public struct AsyncTcpListener {
    drop { … }
}
```

A TCP listener for tasks (type-system.md §40.4): `accept` parks the task until a connection arrives. Its socket is
non-blocking; the drop closes it. `stopAccepting` closes it sooner, through a shared borrow (ADR 0297).

### AsyncTcpListener.bind

```ceesafe
@neverPanics
public fn bind(address: StringView, port: u16) -> Result<AsyncTcpListener, IoError>
```

Listens on `address` (IPv4 or IPv6 text, without a zone) and `port` (0: any free port), with
`ListenOptions.defaults()`.
Safety: the runtime reads the address only during the call.

### AsyncTcpListener.bindWith

```ceesafe
@neverPanics
public fn bindWith(address: SocketAddress, options: ListenOptions) -> Result<AsyncTcpListener, IoError>
```

Listens on `address` with `options` (ADR 0044 §3.2).
Safety: the runtime reads the address only during the call.

### AsyncTcpListener.localAddress

```ceesafe
@neverPanics
public fn localAddress(borrow this) -> Result<SocketAddress, IoError>
```

The address it listens on.

### AsyncTcpListener.port

```ceesafe
@neverPanics
public fn port(borrow this) -> Result<u16, IoError>
```

The port it listens on.
Safety: the descriptor is this listener's.

### AsyncTcpListener.accept

```ceesafe
@neverPanics
public async fn accept(borrow this) -> Result<AsyncTcpStream, AsyncError>
```

The next connection; the task parks until one arrives. `Err(Closed)` once `stopAccepting` has closed the
socket, at once for a call after it and on waking for one that waited (ADR 0297).
Safety: the descriptor is this listener's; a new one becomes the stream's.

### AsyncTcpListener.stopAccepting

```ceesafe
@neverPanics
public fn stopAccepting(borrow this) -> Result<void, IoError>
```

Stops accepting (ADR 0297): the listening socket is closed now, through a shared borrow, so the tasks that
share the listener need not give it back first. The kernel then refuses new connections at once (a client gets
a refusal, `ConnectionRefused`, not a wait) and resets those it had completed but not yet handed over. A task
waiting in `accept` wakes with `Err(Closed)`, and every later `accept` is `Closed` at once. A second stop is
`Ok` and does nothing; the drop closes what is left once.

Only this process's hold on the socket is closed: one that another process inherited (`Handover`, ADR 0173)
keeps listening. The number stays the listener's until its drop, pointing at a placeholder, so no other socket
takes it while a task may still use it; `localAddress` and `port` fail after the stop.

A waiting `accept` does not wake with `Closed` in two cases. The stop comes from a thread that is not a worker of
the waiter's run (a plain thread, or an `Async.blocking` call): nothing tells the waiter's executor, whose reactor
forgot the socket, so the accept may wait for ever; call it from a task of the run. Or the accept is in flight in
io_uring (`CEESAFE_REACTOR_URING=1`) on another worker, or on Linux before 5.19: it holds the socket, which keeps
listening until a connection comes, and the accept may then return that connection after the stop.

`Unsupported` where the runtime has no such stop: on Windows, CosmoOS and freestanding, and in the interpreter
(whose stage-0 build has no such call). The listener is then left as it was.
Safety: the runtime points the descriptor at its placeholder, which only this listener's drop closes.

## struct StreamCloser

```ceesafe
@noncopy
public struct StreamCloser {
    drop { … }
}
```

A second hold on a stream's socket (`AsyncTcpStream.closer()`, ADR 0175 §2.7): it can end the connection, and,
once the isolated task the stream was given to has crashed, close the stream's own descriptor (ADR 0289). The
socket is closed when the stream and every closer of it are dropped.

### StreamCloser.shutdown

```ceesafe
@neverPanics
public fn shutdown(borrow this) -> Result<void, IoError>
```

Ends the connection in both directions: the peer sees the end, and the stream's reads and writes fail.
Safety: the hold is the runtime's, alive until this value's drop.

### StreamCloser.closeCrashed

```ceesafe
@neverPanics
public unsafe fn closeCrashed(borrow this, crash: borrow TaskCrash) -> Result<bool, IoError>
```

Closes the stream's own descriptor, the one the stream held, after the isolated task the stream was given to
has crashed (ADR 0289): a crashed unit's descriptors are otherwise never closed (ADR 0175 §2.4). `Ok(true)` if
it was closed; `Ok(false)` if it was left open, as before: the number was closed since this closer was made (and
may be another socket's now), a task of a live unit waits on it, or the platform cannot tell (the interpreter). Shut it first (`shutdown`), so the peer sees the end; this closer's own hold stays until its drop.
Safety: the caller guarantees that the stream was given to the task whose crash is `crash`, and that the
stream never left that task: it was not sent, returned or moved into another task, so no live code holds it.

## struct AsyncTcpStream

```ceesafe
@noncopy
public struct AsyncTcpStream {
    drop { … }
}
```

A TCP stream for tasks (type-system.md §40.4): `read` and `write` park the task until the socket is ready. Its
socket is non-blocking; the drop closes it.

### AsyncTcpStream.closer

```ceesafe
@neverPanics
public fn closer(borrow this) -> Result<StreamCloser, IoError>
```

A second hold on this stream's socket, for an owner that gives the stream away (to an isolated task, ADR
0175 §2.7): `shutdown()` on it ends the connection whoever holds the stream.
Safety: the runtime duplicates the socket's descriptor, or says why not, and reads the number's close epoch.

### AsyncTcpStream.connect

```ceesafe
@neverPanics
public async fn connect(address: StringView, port: u16) -> Result<AsyncTcpStream, AsyncError>
```

Connects to `address` (IPv4 or IPv6 text, without a zone) and `port`; the task parks until the connection is
made or refused.
Safety: the runtime reads the address only during the call; the descriptor becomes the stream's at once, so an
error closes it.

### AsyncTcpStream.connectTo

```ceesafe
@neverPanics
public async fn connectTo(address: SocketAddress) -> Result<AsyncTcpStream, AsyncError>
```

Connects to `address` (ADR 0044 §3.3); the task parks until the connection is made or refused.
Safety: the runtime reads the address only during each step; the descriptor becomes the stream's at once.

### AsyncTcpStream.setNoDelay

```ceesafe
@neverPanics
public fn setNoDelay(borrow this, on: bool) -> Result<void, IoError>
```

TCP_NODELAY: send small writes at once instead of gathering them (Nagle's algorithm off).

### AsyncTcpStream.setKeepAlive

```ceesafe
@neverPanics
public fn setKeepAlive(borrow this, idleSeconds: u32?) -> Result<void, IoError>
```

SO_KEEPALIVE: probe an idle connection, after `idleSeconds` of quiet (0: the system's time); null: off.

### AsyncTcpStream.setSendBuffer

```ceesafe
@neverPanics
public fn setSendBuffer(borrow this, bytes: u32) -> Result<void, IoError>
```

SO_SNDBUF: the kernel's send buffer, in bytes (it may round the size, and Linux doubles it).

### AsyncTcpStream.setRecvBuffer

```ceesafe
@neverPanics
public fn setRecvBuffer(borrow this, bytes: u32) -> Result<void, IoError>
```

SO_RCVBUF: the kernel's receive buffer, in bytes (as setSendBuffer).

### AsyncTcpStream.setLinger

```ceesafe
@neverPanics
public fn setLinger(borrow this, seconds: u32?) -> Result<void, IoError>
```

SO_LINGER: how long the close waits for unsent data, in seconds; 0 makes the close reset the connection;
null restores the default (the close returns at once and the kernel sends the rest).

### AsyncTcpStream.peerAddress

```ceesafe
@neverPanics
public fn peerAddress(borrow this) -> Result<SocketAddress, IoError>
```

The peer's address (an IPv4 peer of a dual-stack listener as V4).

### AsyncTcpStream.localAddress

```ceesafe
@neverPanics
public fn localAddress(borrow this) -> Result<SocketAddress, IoError>
```

This end's address.

### AsyncTcpStream.shutdownRead

```ceesafe
@neverPanics
public fn shutdownRead(borrow this) -> Result<void, IoError>
```

Ends this side's reading: what arrives afterwards is discarded, and a read returns 0.
Safety: the descriptor is this stream's.

### AsyncTcpStream.peekNow

```ceesafe
@neverPanics
public fn peekNow(borrow this, into: SliceMut<u8>) -> Result<usize?, IoError>
```

What has arrived, copied into `into` without taking it and without waiting (ADR 0287): the count, the bytes
still there for the next `read`; 0 when the peer has ended its writing (a close, or a half-close); null when
nothing has arrived yet. One system call, no timer and no wait: a pool checks an idle connection with it before
reusing it (0 or a stray byte: the peer closed it, or broke the protocol), and a server can sniff a protocol
before deciding how to read. `into` must not be empty (`InvalidInput`).

### AsyncTcpStream.peek

```ceesafe
@neverPanics
public async fn peek(borrow this, into: SliceMut<u8>) -> Result<usize, AsyncError>
```

What has arrived, copied into `into` without taking it (ADR 0344): the count, the bytes still there for the next
`read`; 0 when the peer has ended its writing. The task parks until something is there to peek: `peekNow` that
waits. Within `Async.timeout` (or any cancellation) it takes nothing either way, so a protocol can be sniffed
for a while before the stream is handed on whole, to a TLS handshake for one. `into` must not be empty
(`Io(InvalidInput)`); where `peekNow` is Unsupported, so is this.
Safety: the runtime writes at most the buffer's length, during each step only.

### AsyncTcpStream.read

```ceesafe
@neverPanics
public async fn read(borrow this, buffer: SliceMut<u8>) -> Result<usize, AsyncError>
```

Reads into `buffer`: the count, 0 at the end of the stream; the task parks until there is something to read.
Safety: the runtime writes at most the buffer's length, during the call only.

### AsyncTcpStream.write

```ceesafe
@neverPanics(trusted)
public async fn write(borrow this, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Writes every byte; the task parks whenever the socket cannot take more.
Safety: the runtime reads at most the slice's length, during the call only.

Never panics: each step takes at most the bytes it is given, so `done` is at most the length.

### AsyncTcpStream.writeVectored

```ceesafe
@neverPanics
public async fn writeVectored(borrow this, parts: borrow IoParts) -> Result<usize, AsyncError>
```

Sends from `parts` in one step (ADR 0045 §3.2): the task parks until the socket takes at least one byte, and the
result is how many it took, which may stop inside any part. Empty parts send nothing and return 0.

### AsyncTcpStream.writeAllVectored

```ceesafe
public async fn writeAllVectored(borrow this, parts: borrow IoParts) -> Result<void, AsyncError>
```

Sends every byte of `parts`, in as many steps as the socket needs.

### AsyncTcpStream.writeList

```ceesafe
@neverPanics
public async fn writeList(borrow this, parts: borrow IoList, skip: usize) -> Result<usize, AsyncError>
```

Sends from `parts`, after its first `skip` bytes, in one step (ADR 0314 §3.2): the task parks until the socket
takes at least one byte, and the result is how many it took, which may stop inside any part. A step gives the
kernel at most the system's `IOV_MAX` parts. Nothing left after `skip` sends nothing and returns 0.

### AsyncTcpStream.writeAllList

```ceesafe
public async fn writeAllList(borrow this, parts: borrow IoList) -> Result<void, AsyncError>
```

Sends every byte of `parts`, in as many steps as the socket needs.

### AsyncTcpStream.sendFile

```ceesafe
@neverPanics
public async fn sendFile(borrow this, file: borrow File, offset: u64, length: u64) -> Result<u64, AsyncError>
```

Sends from `file` at `offset`, at most `length` bytes, in one step (ADR 0051): the task parks until the socket
takes at least one byte, and the result is how many went, 0 if the file ends at `offset`. The file's own position
is neither used nor moved, so one file may be sent on several streams at once. Where the system cannot send a
file (ceesafe_async_op_sendfile's CEE_ASYNC_NO_SENDFILE), the step reads at most 64 KiB at `offset` on a worker
thread and writes them: the same results, through a copy.
Safety: the runtime reads the file's descriptor during the call only, and lends the kernel no buffer.

### AsyncTcpStream.sendFileAll

```ceesafe
public async fn sendFileAll(borrow this, file: borrow File, offset: u64, length: u64) -> Result<void, AsyncError>
```

Sends `length` bytes of `file` from `offset`, in as many steps as the socket needs. If the file ends first, the
result is `Io(InvalidInput)`, with the bytes before its end sent.

### AsyncTcpStream.shutdownWrite

```ceesafe
@neverPanics
public fn shutdownWrite(borrow this) -> Result<void, IoError>
```

Ends this side's writing, so the peer reads the end of the stream.
Safety: the descriptor is this stream's.

### AsyncTcpStream.finish

```ceesafe
@neverPanics
async fn finish(borrow this) -> Result<void, AsyncError>
```

Implements `AsyncReader`.

Implements `AsyncWriter`.

## struct VsockAddress

```ceesafe
@derive(Equal)
public struct VsockAddress
```

A virtio socket address (ADR 0292): a context id (CID) and a port. CID 2 is the host, 1 this machine's loopback,
`0xFFFFFFFF` any (to listen); a virtual machine has its own CID, which its host gives it. Ports are 32-bit; binding
one below 1024 needs `CAP_NET_BIND_SERVICE`.

### VsockAddress.of

```ceesafe
@neverPanics
public fn of(cid: u32, port: u32) -> VsockAddress
```

`port` at `cid`.

### VsockAddress.host

```ceesafe
@neverPanics
public fn host(port: u32) -> VsockAddress
```

`port` on the host of this virtual machine (CID 2, VMADDR_CID_HOST).

### VsockAddress.local

```ceesafe
@neverPanics
public fn local(port: u32) -> VsockAddress
```

`port` on this machine, through the loopback transport (CID 1, VMADDR_CID_LOCAL; Linux's `vsock_loopback`).

### VsockAddress.any

```ceesafe
@neverPanics
public fn any(port: u32) -> VsockAddress
```

`port` on any CID: a listener's (VMADDR_CID_ANY).

### VsockAddress.anyPort

```ceesafe
@neverPanics
public fn anyPort() -> u32
```

The port that lets the system choose one (VMADDR_PORT_ANY).

## struct AsyncVsockListener

```ceesafe
@noncopy
public struct AsyncVsockListener {
    drop { … }
}
```

A virtio socket listener for tasks (ADR 0292): `accept` parks the task until a connection arrives. Linux only: on
other systems, or on one with no vsock transport, `bind` is `IoError.Unsupported`. Its socket is non-blocking; the
drop closes it.

### AsyncVsockListener.bind

```ceesafe
@neverPanics
public fn bind(port: u32) -> Result<AsyncVsockListener, IoError>
```

Listens on `port` of any CID (`VsockAddress.anyPort()`: a port the system chooses), with the system's backlog.

### AsyncVsockListener.bindTo

```ceesafe
@neverPanics
public fn bindTo(address: VsockAddress, backlog: u32) -> Result<AsyncVsockListener, IoError>
```

Listens on `address` with `backlog` pending connections (0: the system's maximum).
Safety: the runtime takes integers only; the descriptor becomes the listener's at once.

### AsyncVsockListener.localAddress

```ceesafe
@neverPanics
public fn localAddress(borrow this) -> Result<VsockAddress, IoError>
```

The address it listens on (its port, if the system chose it).

### AsyncVsockListener.accept

```ceesafe
@neverPanics
public async fn accept(borrow this) -> Result<AsyncVsockStream, AsyncError>
```

The next connection; the task parks until one arrives.
Safety: the descriptor is this listener's; a new one becomes the stream's.

## struct AsyncVsockStream

```ceesafe
@noncopy
public struct AsyncVsockStream {
    drop { … }
}
```

A virtio socket stream for tasks (ADR 0292): `read` and `write` park the task until the socket is ready. Linux
only: elsewhere, or with no vsock transport, `connect` is `IoError.Unsupported`. Its socket is non-blocking; the drop
closes it.

### AsyncVsockStream.connect

```ceesafe
@neverPanics
public async fn connect(address: VsockAddress) -> Result<AsyncVsockStream, AsyncError>
```

Connects to `address` (`VsockAddress.host(port)` from a virtual machine); the task parks until the connection is
made or refused (a CID with nothing listening on the port: `ConnectionReset` or `ConnectionRefused`).
Safety: the runtime takes integers only; the descriptor becomes the stream's at once.

### AsyncVsockStream.localAddress

```ceesafe
@neverPanics
public fn localAddress(borrow this) -> Result<VsockAddress, IoError>
```

This end's address.

### AsyncVsockStream.peerAddress

```ceesafe
@neverPanics
public fn peerAddress(borrow this) -> Result<VsockAddress, IoError>
```

The other end's address.

### AsyncVsockStream.read

```ceesafe
@neverPanics
public async fn read(borrow this, buffer: SliceMut<u8>) -> Result<usize, AsyncError>
```

Reads into `buffer`: the count (0: the peer ended its writing); the task parks until something arrives.
Safety: the runtime writes at most the buffer's length, during the call only.

### AsyncVsockStream.write

```ceesafe
@neverPanics(trusted)
public async fn write(borrow this, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Writes every byte; the task parks whenever the socket cannot take more.
Safety: the runtime reads at most the slice's length, during the call only.

Never panics: each step takes at most the bytes it is given, so `done` is at most the length.

### AsyncVsockStream.shutdownRead

```ceesafe
@neverPanics
public fn shutdownRead(borrow this) -> Result<void, IoError>
```

Ends this side's reading.
Safety: the descriptor is this stream's.

### AsyncVsockStream.shutdownWrite

```ceesafe
@neverPanics
public fn shutdownWrite(borrow this) -> Result<void, IoError>
```

Ends this side's writing, so the peer reads the end of the stream.
Safety: the descriptor is this stream's.

### AsyncVsockStream.finish

```ceesafe
@neverPanics
async fn finish(borrow this) -> Result<void, AsyncError>
```

Implements `AsyncReader`.

Implements `AsyncWriter`.

## struct AsyncUnixListener

```ceesafe
@noncopy
public struct AsyncUnixListener {
    drop { … }
}
```

A Unix domain socket listener for tasks (ADR 0298): a stream socket bound to a path in the file system, which a
client connects to by that path; connecting needs write permission on the file, so a socket in a folder only its
user can enter is private to that user. `accept` parks the task until a client connects. The drop closes the socket
and removes its file. macOS, Linux, the BSDs and CosmoOS; on Windows and in the interpreter `bind` is
`IoError.Unsupported`.

### AsyncUnixListener.bind

```ceesafe
@neverPanics
public fn bind(path: StringView) -> Result<AsyncUnixListener, IoError>
```

Listens on `path` with the system's backlog. A path that exists (a socket file a listener left when its program
crashed, among others) is `AddressInUse`; an empty path, one with a zero byte, or one longer than the system
allows (103 bytes on macOS and the BSDs, 107 on Linux) is `InvalidInput`.

### AsyncUnixListener.bindWith

```ceesafe
@neverPanics
public fn bindWith(path: StringView, backlog: u32) -> Result<AsyncUnixListener, IoError>
```

Listens on `path` with `backlog` pending connections (0: the system's maximum).
Safety: the runtime reads the path's bytes during the call only; the descriptor becomes the listener's at once.

### AsyncUnixListener.path

```ceesafe
@neverPanics
public fn path(borrow this) -> StringView
```

The path it listens on.

### AsyncUnixListener.accept

```ceesafe
@neverPanics
public async fn accept(borrow this) -> Result<AsyncUnixStream, AsyncError>
```

The next connection; the task parks until one arrives.
Safety: the descriptor is this listener's; a new one becomes the stream's.

## struct AsyncUnixStream

```ceesafe
@noncopy
public struct AsyncUnixStream {
    drop { … }
}
```

A Unix domain socket stream for tasks (ADR 0298): `read` and `write` park the task until the socket is ready. The
drop closes it. macOS, Linux and the BSDs; elsewhere `connect` is `IoError.Unsupported`.

### AsyncUnixStream.connect

```ceesafe
@neverPanics
public async fn connect(path: StringView) -> Result<AsyncUnixStream, AsyncError>
```

Connects to the listener at `path`; the task parks until the connection is made. A file with nothing listening
is `ConnectionRefused`, no file `NotFound`, a path the system cannot take `InvalidInput`.
Safety: the runtime reads the path's bytes during each call only; the descriptor becomes the stream's at once.

### AsyncUnixStream.peerUserId

```ceesafe
@neverPanics
public fn peerUserId(borrow this) -> Result<u32, IoError>
```

The effective user id of the process at the other end, as it was when it connected (`getpeereid`,
`SO_PEERCRED`).
Safety: the runtime writes the local during the call only.

### AsyncUnixStream.read

```ceesafe
@neverPanics
public async fn read(borrow this, buffer: SliceMut<u8>) -> Result<usize, AsyncError>
```

Reads into `buffer`: the count (0: the peer ended its writing); the task parks until something arrives.
Safety: the runtime writes at most the buffer's length, during the call only.

### AsyncUnixStream.write

```ceesafe
@neverPanics(trusted)
public async fn write(borrow this, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Writes every byte; the task parks whenever the socket cannot take more.
Safety: the runtime reads at most the slice's length, during the call only.

Never panics: each step takes at most the bytes it is given, so `done` is at most the length.

### AsyncUnixStream.shutdownRead

```ceesafe
@neverPanics
public fn shutdownRead(borrow this) -> Result<void, IoError>
```

Ends this side's reading.
Safety: the descriptor is this stream's.

### AsyncUnixStream.shutdownWrite

```ceesafe
@neverPanics
public fn shutdownWrite(borrow this) -> Result<void, IoError>
```

Ends this side's writing, so the peer reads the end of the stream.
Safety: the descriptor is this stream's.

### AsyncUnixStream.finish

```ceesafe
@neverPanics
async fn finish(borrow this) -> Result<void, AsyncError>
```

Implements `AsyncReader`.

Implements `AsyncWriter`.

## struct AsyncUnixDatagram

```ceesafe
@noncopy
public struct AsyncUnixDatagram {
    drop { … }
}
```

A Unix domain datagram socket for tasks (ADR 0347): `AF_UNIX` `SOCK_DGRAM`, named by a path in the file system, as
the system logger's `/dev/log` (Linux) and `/var/run/syslog` (macOS) are. Each datagram is sent whole or not at
all, and received one at a time, a longer one than the buffer reported as truncated. `send` and `recv` park the task
until the socket is ready. The drop closes it, and removes the file of a socket made by `bind`. macOS, Linux and
the BSDs; on Windows, CosmoOS and in the interpreter every call is `IoError.Unsupported`.

### AsyncUnixDatagram.unbound

```ceesafe
@neverPanics
public fn unbound() -> Result<AsyncUnixDatagram, IoError>
```

A socket bound to no path: it sends with `sendTo`, and can receive nothing that names it.

### AsyncUnixDatagram.bind

```ceesafe
@neverPanics
public fn bind(path: StringView) -> Result<AsyncUnixDatagram, IoError>
```

A socket bound to `path`, to receive what is sent there. A path that exists (a socket file a program left when
it crashed, among others) is `AddressInUse`; an empty path, one with a zero byte, or one longer than the system
allows (103 bytes on macOS and the BSDs, 107 on Linux) is `InvalidInput`.

### AsyncUnixDatagram.connect

```ceesafe
@neverPanics
public fn connect(path: StringView) -> Result<AsyncUnixDatagram, IoError>
```

An unbound socket connected to the socket at `path`, to `send` to it; at once, as a datagram connect does not
wait. No file is `NotFound`, a file with nothing bound to it `ConnectionRefused`, a path the system cannot take
`InvalidInput`, and a stream socket's file the platform's wrong-type error, `Other(EPROTOTYPE)` (a caller can
then try `AsyncUnixStream.connect`).
Safety: the runtime reads the path's bytes during the call only.

### AsyncUnixDatagram.path

```ceesafe
@neverPanics
public fn path(borrow this) -> StringView?
```

The path it is bound to, or null for a socket of `unbound` or `connect`.

### AsyncUnixDatagram.send

```ceesafe
@neverPanics
public async fn send(borrow this, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Sends `bytes` as one datagram to the socket it is connected to: whole, or not at all (one too long for the
system is `Io(InvalidInput)`); the task parks while the receiver's queue is full. A socket that is not
connected is `Io(NotConnected)` (Linux) or the platform's error; a receiver that went away
`Io(ConnectionRefused)`. An empty slice sends an empty datagram.
Safety: the runtime reads at most the slice's length, during the call only.

### AsyncUnixDatagram.sendTo

```ceesafe
@neverPanics
public async fn sendTo(borrow this, bytes: Slice<u8>, path: StringView) -> Result<void, AsyncError>
```

Sends `bytes` as one datagram to the socket at `path`: whole, or not at all; errors as `connect`'s and
`send`'s.
Safety: the runtime reads the slice and the path's bytes during each call only.

### AsyncUnixDatagram.recv

```ceesafe
@neverPanics
public async fn recv(borrow this, buffer: SliceMut<u8>) -> Result<UnixReceived, AsyncError>
```

Waits for one datagram, into `buffer`: its length, and whether it was longer than the buffer (the rest is
gone).
Safety: the runtime writes at most the buffer's length and the flag, during the call only.

## struct UnixReceived

```ceesafe
public struct UnixReceived {
    public length: usize;
    public truncated: bool;
}
```

One datagram `AsyncUnixDatagram.recv` took (ADR 0347).

## struct AsyncUdpSocket

```ceesafe
public struct AsyncUdpSocket {
    drop { … }
}
```

A UDP socket for tasks (ADR 0050): datagrams sent whole or not at all, and received one at a time, a longer one than
the buffer reported as truncated. `sendTo` and `recvFrom` are the common case; `sendMsg` and `recvMsg` add the
local address, ECN bits and segments that QUIC needs.

### AsyncUdpSocket.bind

```ceesafe
@neverPanics
public fn bind(address: SocketAddress, options: UdpOptions) -> Result<AsyncUdpSocket, IoError>
```

A socket bound to `address` (port 0: the system chooses), with `options`.
Safety: the runtime reads the address only during the call; the descriptor becomes the socket's at once, so an
error closes it.

### AsyncUdpSocket.localAddress

```ceesafe
@neverPanics
public fn localAddress(borrow this) -> Result<SocketAddress, IoError>
```

The address it is bound to.

### AsyncUdpSocket.sendTo

```ceesafe
@neverPanics
public async fn sendTo(borrow this, bytes: Slice<u8>, to: SocketAddress) -> Result<void, AsyncError>
```

Sends `bytes` as one datagram to `to`: whole, or not at all (a datagram too long for the path is
`Io(InvalidInput)`). An empty slice sends an empty datagram.

### AsyncUdpSocket.recvFrom

```ceesafe
@neverPanics
public async fn recvFrom(borrow this, buffer: SliceMut<u8>) -> Result<Datagram, AsyncError>
```

Waits for one datagram, into `buffer`.

### AsyncUdpSocket.sendMsg

```ceesafe
public async fn sendMsg(borrow this, message: borrow UdpMessage) -> Result<usize, AsyncError>
```

Sends `message` (ADR 0050 §3.1): one datagram of its parts, or with `segmentSize` > 0 datagrams of that many
bytes each, the last one shorter, in one call where the system can (Linux's UDP_SEGMENT) and one by one
elsewhere. The result is the bytes sent: always whole segments. If a segment fails after others went, the result
is the bytes of those before it; if the first fails, its error.

### AsyncUdpSocket.recvMsg

```ceesafe
@neverPanics
public async fn recvMsg(borrow this, buffer: SliceMut<u8>) -> Result<UdpReceived, AsyncError>
```

Waits for one datagram, into `buffer`, with what `UdpOptions` asked to be reported about it.
Safety: the runtime writes at most the buffer's length; the buffer stays borrowed until the operation is
complete, which this frame outlives (an operation abandoned by a cancellation is waited for, §40.7).

## struct AsyncPingSocket

```ceesafe
public struct AsyncPingSocket
```

ICMP echo (ping) for tasks (ADR 0301): the ICMP datagram socket a normal user may open on macOS and Linux (within
`net.ipv4.ping_group_range`). Only echo requests go out and only the echo replies that answer this socket come back.
`Unsupported` on the BSDs, Windows (a later step), CosmoOS and in the interpreter; `PermissionDenied` where Linux
refuses this user.

### AsyncPingSocket.openV4

```ceesafe
@neverPanics
public fn openV4() -> Result<AsyncPingSocket, IoError>
```

An ICMP (IPv4) echo socket.

### AsyncPingSocket.openV6

```ceesafe
@neverPanics
public fn openV6() -> Result<AsyncPingSocket, IoError>
```

An ICMPv6 echo socket.

### AsyncPingSocket.identifier

```ceesafe
@neverPanics
public fn identifier(borrow this) -> u16?
```

The identifier replies carry where the system chooses it (Linux: the socket's own); null where the system keeps
the one `send` was given (macOS).

### AsyncPingSocket.send

```ceesafe
public async fn send(
    borrow this,
    to: SocketAddress,
    identifier: u16,
    sequence: u16,
    payload: Slice<u8>,
) -> Result<void, AsyncError>
```

Sends an echo request to `to` (its port is ignored): `identifier`, `sequence` and `payload`, at most 65000 bytes.
`to` of the other family is `Io(InvalidInput)`.

### AsyncPingSocket.recv

```ceesafe
public async fn recv(borrow this, buffer: SliceMut<u8>) -> Result<PingReply, AsyncError>
```

Waits for an echo reply and copies its payload into `buffer`.

## struct AsyncSockets

```ceesafe
public struct AsyncSockets
```

The non-blocking socket calls under AsyncTcpListener and AsyncTcpStream, one at a time, on descriptors: a value
>= 0, `wouldBlock()`, or a negated errno. For code that runs its own wait loop, as the interpreter does; programs use
the async types, which own their descriptors.

### AsyncSockets.wouldBlock

```ceesafe
@neverPanics
public fn wouldBlock() -> i64
```

### AsyncSockets.listen

```ceesafe
@neverPanics
public fn listen(address: StringView, port: u16) -> i64
```

Safety: the runtime reads the address during the call only.

### AsyncSockets.port

```ceesafe
@neverPanics
public fn port(fd: i32) -> i64
```

Safety: on a descriptor the runtime only asks the kernel.

### AsyncSockets.accept

```ceesafe
@neverPanics
public fn accept(fd: i32) -> i64
```

Safety: as port.

### AsyncSockets.connect

```ceesafe
@neverPanics
public fn connect(address: StringView, port: u16) -> i64
```

Safety: as listen.

### AsyncSockets.connected

```ceesafe
@neverPanics
public fn connected(fd: i32) -> i64
```

Safety: as port.

### AsyncSockets.read

```ceesafe
@neverPanics
public fn read(fd: i32, buffer: SliceMut<u8>) -> i64
```

Safety: the runtime writes at most the buffer's length, during the call only.

### AsyncSockets.peek

```ceesafe
@neverPanics
public fn peek(fd: i32, buffer: SliceMut<u8>) -> i64
```

What has arrived, copied into `buffer` without taking it and without waiting (ADR 0287): the count (0: the
peer has ended its writing), `wouldBlock()` when nothing has, or a negated errno (-EINVAL for an empty buffer).
Safety: the runtime writes at most the buffer's length, during the call only.

### AsyncSockets.send

```ceesafe
@neverPanics
public fn send(fd: i32, bytes: Slice<u8>) -> i64
```

Safety: the runtime reads at most the slice's length, during the call only.

### AsyncSockets.shutdownWrite

```ceesafe
@neverPanics
public fn shutdownWrite(fd: i32) -> i64
```

Safety: as port.

### AsyncSockets.listenAt

```ceesafe
@neverPanics
public fn listenAt(family: u32, bytes: Slice<u8>, port: u16, scope: u32, backlog: u32, flags: u32) -> i64
```

ADR 0044's calls on descriptors, for the interpreter's models: a listener at an address's fields (`bytes`
has 16, of which IPv4 uses 4), with a backlog and rt.h's CEE_LISTEN_* flags.
Safety: the runtime reads the 16 bytes during the call only (checked: fewer is -EINVAL).

### AsyncSockets.connectAt

```ceesafe
@neverPanics
public fn connectAt(family: u32, bytes: Slice<u8>, port: u16, scope: u32) -> i64
```

A connection started to an address's fields, as `connect`.
Safety: as listenAt.

### AsyncSockets.name

```ceesafe
@neverPanics
public fn name(fd: i32, peer: u32, bytes: SliceMut<u8>, scope: borrow mut u32) -> i64
```

The socket's own (`peer` 0) or its peer's (1) address: its 16 bytes and scope written; (family << 16) | port,
or a negated errno.
Safety: the runtime writes 16 bytes (checked) and the scope during the call only.

### AsyncSockets.setOption

```ceesafe
@neverPanics
public fn setOption(fd: i32, option: u32, value: i64) -> i64
```

Sets rt.h's CEE_SOCKET_OPTION_* `option` to `value`: 0 or a negated errno.
Safety: as port.

### AsyncSockets.shutdownRead

```ceesafe
@neverPanics
public fn shutdownRead(fd: i32) -> i64
```

Safety: as port.

### AsyncSockets.sendList

```ceesafe
@neverPanics
public async fn sendList(fd: i32, parts: borrow IoList, skip: usize) -> Result<usize, AsyncError>
```

One send of `parts`, after its first `skip` bytes, on a descriptor (ADR 0314 §3.2): the task parks until the
socket takes at least one byte; the count may stop inside any part. A step gives the kernel at most the
system's `IOV_MAX` parts. Nothing left after `skip` sends nothing and returns 0.
Safety: the parts stay borrowed until the operation completes, and its record is in this task's frame.

### AsyncSockets.sendVectored

```ceesafe
@neverPanics
public async fn sendVectored(fd: i32, parts: borrow IoParts) -> Result<usize, AsyncError>
```

One vectored send on a descriptor (ADR 0045 §3.2): the task parks until the socket takes at least one byte;
the count may stop inside any part. Empty parts send nothing and return 0.
Safety: the parts stay borrowed until the operation completes, and its record is in this task's frame.

### AsyncSockets.udpBind

```ceesafe
@neverPanics
public fn udpBind(
    family: u32,
    bytes: Slice<u8>,
    port: u16,
    scope: u32,
    flags: u32,
    sendBuffer: u32,
    receiveBuffer: u32,
) -> i64
```

A UDP socket bound to the address's fields (ADR 0050), with UdpOptions' flags and the buffer sizes: the
descriptor, or a negated errno.
Safety: the runtime reads the 16 address bytes during the call only.

### AsyncSockets.udpSend

```ceesafe
@neverPanics
public fn udpSend(
    fd: i32,
    data: Slice<u8>,
    socketFamily: u32,
    family: u32,
    bytes: Slice<u8>,
    port: u16,
    scope: u32,
) -> i64
```

One datagram of `data` to the address's fields, from a socket of `socketFamily`: the count, `wouldBlock()`, or
a negated errno.
Safety: the runtime reads the data and the 16 address bytes during the call only.

### AsyncSockets.udpRecv

```ceesafe
@neverPanics
public fn udpRecv(
    fd: i32,
    buffer: SliceMut<u8>,
    bytes: SliceMut<u8>,
    scope: borrow mut u32,
    info: borrow mut u32,
) -> i64
```

One datagram into `buffer`: its length there, `wouldBlock()`, or a negated errno; the peer's 16 bytes and scope,
and in `info` (family << 24) | (truncated << 16) | port.
Safety: the runtime writes at most the buffer's length and 16 address bytes, during the call only.

### AsyncSockets.interfaceIndex

```ceesafe
@neverPanics
public fn interfaceIndex(name: Slice<u8>) -> u32
```

An interface's index by name (an IPv6 zone), 0 if there is none (lib/std's net.cee declares the call).
Safety: the runtime reads the name during the call only.

### AsyncSockets.close

```ceesafe
@neverPanics
public fn close(fd: i32)
```

Safety: as port.

### AsyncSockets.poll

```ceesafe
@neverPanics
public fn poll(fds: Slice<i32>, events: Slice<u32>, ready: SliceMut<u32>, timeout: i64) -> i64
```

Waits up to `timeout` ms (-1: no limit) for any descriptor: `events[k]` 1 readable, 2 writable; `ready[k]`
receives each one's readiness. The count ready, 0 on timeout, or a negated errno.
Safety: the three slices have `fds.length` elements (checked), read and written during the call only.

## struct AsyncFiles

```ceesafe
public struct AsyncFiles
```

Files for tasks (type-system.md §40.4): a regular file is always ready to the kernel's readiness calls, so each
operation runs on a worker thread (Async.blocking) while the task waits.

### AsyncFiles.open

```ceesafe
@neverPanics
public async fn open(path: StringView) -> Result<File, AsyncError>
```

Opens `path` for reading.

### AsyncFiles.openRegular

```ceesafe
@neverPanics
public async fn openRegular(path: StringView) -> Result<File, AsyncError>
```

Opens `path` for reading if it is a regular file (ADR 0078 §3): never waits on a FIFO; `IsDirectory` for a
directory, `InvalidInput` for anything else that is not a regular file.

### AsyncFiles.modified

```ceesafe
@neverPanics
public async fn modified(file: borrow mut File) -> Result<UnixTime, AsyncError>
```

The open file's last modification time, read from the file (ADR 0078 §3).

### AsyncFiles.kind

```ceesafe
@neverPanics
public async fn kind(file: borrow mut File) -> Result<PathKind, AsyncError>
```

What the open file is, read from the file (ADR 0078 §3).

### AsyncFiles.create

```ceesafe
@neverPanics
public async fn create(path: StringView) -> Result<File, AsyncError>
```

Creates or truncates `path` for writing.

### AsyncFiles.read

```ceesafe
@neverPanics
public async fn read(file: borrow mut File, buffer: SliceMut<u8>) -> Result<usize, AsyncError>
```

Reads into `buffer`: the count, 0 at the end of the file.

### AsyncFiles.write

```ceesafe
@neverPanics
public async fn write(file: borrow mut File, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Writes every byte.

### AsyncFiles.openReadWrite

```ceesafe
@neverPanics
public async fn openReadWrite(path: StringView) -> Result<File, AsyncError>
```

Opens an existing `path` for reading and writing (ADR 0075 §2.1).

### AsyncFiles.openOrCreate

```ceesafe
@neverPanics
public async fn openOrCreate(path: StringView) -> Result<File, AsyncError>
```

Opens `path` for reading and writing, creating it if missing; never truncates (ADR 0075 §2.1).

### AsyncFiles.createNew

```ceesafe
@neverPanics
public async fn createNew(path: StringView) -> Result<File, AsyncError>
```

Creates `path` for reading and writing; `AlreadyExists` if it exists (ADR 0075 §2.1).

### AsyncFiles.readAt

```ceesafe
@neverPanics
public async fn readAt(file: borrow mut File, buffer: SliceMut<u8>, offset: u64) -> Result<usize, AsyncError>
```

One read at `offset` into `buffer`: the count, 0 at or past the end (ADR 0075 §2.1).

### AsyncFiles.length

```ceesafe
@neverPanics
public async fn length(file: borrow mut File) -> Result<u64, AsyncError>
```

The file's length in bytes (ADR 0075 §2.1).

### AsyncFiles.writeAt

```ceesafe
@neverPanics
public async fn writeAt(file: borrow mut File, bytes: Slice<u8>, offset: u64) -> Result<void, AsyncError>
```

Writes every byte at `offset` (ADR 0075 §2.1).

### AsyncFiles.syncData

```ceesafe
@neverPanics
public async fn syncData(file: borrow mut File) -> Result<void, AsyncError>
```

Makes the data, and the metadata needed to read it, durable (ADR 0075 §2.1). After a failure the durable contents are unknown.

### AsyncFiles.syncDataOrdered

```ceesafe
@neverPanics
public async fn syncDataOrdered(file: borrow mut File) -> Result<void, AsyncError>
```

`File.syncDataOrdered` on a worker thread (ADR 0323): durable against a crash of the process or the system,
ordered against a power loss.

### AsyncFiles.syncAll

```ceesafe
@neverPanics
public async fn syncAll(file: borrow mut File) -> Result<void, AsyncError>
```

`syncData` with all metadata (ADR 0075 §2.1).

### AsyncFiles.setLength

```ceesafe
@neverPanics
public async fn setLength(file: borrow mut File, length: u64) -> Result<void, AsyncError>
```

Truncates or zero-extends the file to `length` bytes (ADR 0075 §2.1).

### AsyncFiles.rename

```ceesafe
@neverPanics
public async fn rename(from: StringView, to: StringView) -> Result<void, AsyncError>
```

Renames `from` to `to`, atomically replacing it (ADR 0075 §2.1).

### AsyncFiles.syncDirectory

```ceesafe
@neverPanics
public async fn syncDirectory(path: StringView) -> Result<void, AsyncError>
```

Makes a directory's entries durable (ADR 0075 §2.1).

### AsyncFiles.readBytes

```ceesafe
@neverPanics
public async fn readBytes(path: StringView) -> Result<Vector<u8>, AsyncError>
```

The whole regular file at `path` (ADR 0365 §2.1). It is read a mebibyte a step, each on a worker thread, and a
cancelled task stops between steps with `Err(Cancelled)` (or `TimedOut` past its shield), the file closed. A
directory is `Io(IsDirectory)`, a FIFO, device or socket `Io(InvalidInput)` (`File.openRegular`): a read that
may never end is refused, not waited for. A failed allocation is `Io(OutOfMemory)`.

### AsyncFiles.readText

```ceesafe
@neverPanics
public async fn readText(path: StringView) -> Result<String, AsyncError>
```

The whole regular file at `path` as text (ADR 0365 §2.1): `readBytes`, then `Io(InvalidInput)` if it is not
UTF-8. The string takes the bytes' buffer.

### AsyncFiles.writeBytes

```ceesafe
@neverPanics
public async fn writeBytes(path: StringView, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Creates or truncates `path` and writes every byte of `bytes` (ADR 0365 §2.2), in one call on a worker thread:
a cancelled task does not start it, and once started it finishes, so a cancellation never leaves the file half
written by this call. It is not atomic for readers: write another name, then `rename`, for that.

### AsyncFiles.writeText

```ceesafe
@neverPanics
public async fn writeText(path: StringView, text: StringView) -> Result<void, AsyncError>
```

`writeBytes` of `text`'s UTF-8 bytes.

### AsyncFiles.appendBytes

```ceesafe
@neverPanics
public async fn appendBytes(path: StringView, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Appends every byte of `bytes` to `path`, created if missing (`File.openAppend`: each write at the end), as
`writeBytes` does: started only if the task is not cancelled, then finished (ADR 0365 §2.2).

### AsyncFiles.appendText

```ceesafe
@neverPanics
public async fn appendText(path: StringView, text: StringView) -> Result<void, AsyncError>
```

`appendBytes` of `text`'s UTF-8 bytes.

### AsyncFiles.exists

```ceesafe
@neverPanics
public async fn exists(path: StringView) -> Result<bool, AsyncError>
```

Whether anything is at `path`, following symbolic links (`File.kind`; ADR 0365 §2.3).

### AsyncFiles.pathKind

```ceesafe
@neverPanics
public async fn pathKind(path: StringView) -> Result<PathKind?, AsyncError>
```

What is at `path`, following symbolic links, or null if nothing is (`File.kind`; ADR 0365 §2.3).

### AsyncFiles.pathModified

```ceesafe
@neverPanics
public async fn pathModified(path: StringView) -> Result<UnixTime, AsyncError>
```

The last modification time of the file at `path` (`File.modified`; ADR 0365 §2.3).

### AsyncFiles.status

```ceesafe
@neverPanics
public async fn status(path: StringView) -> Result<FileStatus, AsyncError>
```

The status of what is at `path`, following symbolic links (`File.status`, type-system.md §26.27; ADR 0365
§2.3): its kind, size, permissions, owners and times. `Io(Unsupported)` where `File.status` is.

### AsyncFiles.list

```ceesafe
@neverPanics
public async fn list(path: StringView) -> Result<Vector<String>, AsyncError>
```

The names in the directory `path`, sorted by byte value (`Directory.list`; ADR 0365 §2.3).

### AsyncFiles.remove

```ceesafe
@neverPanics
public async fn remove(path: StringView) -> Result<void, AsyncError>
```

Removes the file at `path` (`File.remove`; ADR 0365 §2.3).

### AsyncFiles.createDirectory

```ceesafe
@neverPanics
public async fn createDirectory(path: StringView) -> Result<void, AsyncError>
```

Makes the directory `path` (`Directory.create`; ADR 0365 §2.3).

### AsyncFiles.removeDirectory

```ceesafe
@neverPanics
public async fn removeDirectory(path: StringView) -> Result<void, AsyncError>
```

Removes the empty directory `path` (`Directory.remove`; ADR 0365 §2.3).

## interface AsyncReader

```ceesafe
public interface AsyncReader {
    async fn read(borrow this, into: SliceMut<u8>) -> Result<usize, AsyncError>;
    async fn readExact(borrow this, into: SliceMut<u8>) -> Result<bool, AsyncError> {
        var done: usize = 0;
        while (done < into.length) {
            let n = await this.read(mut into[done..])?;
            if (n == 0) {
                return Ok(false);
            }
            done = done + n;
        }
        return Ok(true);
    }
    async fn readToEnd(borrow this, out: borrow mut Vector<u8>) -> Result<usize, AsyncError> {
        var buffer: [u8; 4096] = [0; 4096];
        var total: usize = 0;
        loop {
            let n = await this.read(mut buffer[..])?;
            if (n == 0) {
                return Ok(total);
            }
            if (out.extend(buffer[..n]).isErr()) {
                return Err(AsyncError.Io(IoError.OutOfMemory));
            }
            total = total + n;
        }
    }
}
```

A source of bytes for tasks: a socket. The receiver is `borrow this`, as the sockets' own `read` is, so one task
can read while another writes the same stream.

## interface AsyncWriter

```ceesafe
public interface AsyncWriter {
    async fn write(borrow this, bytes: Slice<u8>) -> Result<void, AsyncError>;
    async fn finish(borrow this) -> Result<void, AsyncError> => Ok();
}
```

A sink of bytes for tasks: a socket, standard output. `write` writes every byte or fails.

## struct AsyncStandardOutput

```ceesafe
public struct AsyncStandardOutput
```

Standard output as an `AsyncWriter`: `AsyncConsole.output()`. It holds nothing; what it writes keeps its order
with `AsyncConsole.write`.

### AsyncStandardOutput.write

```ceesafe
@neverPanics
async fn write(borrow this, bytes: Slice<u8>) -> Result<void, AsyncError>
```

Implements `AsyncWriter`.

## struct AsyncStreams

```ceesafe
public struct AsyncStreams
```

Moving bytes between asynchronous streams: static functions; the struct has no fields and is never made.

### AsyncStreams.copy

```ceesafe
public async fn copy<R: AsyncReader, W: AsyncWriter>(from: borrow R, to: borrow W) -> Result<u64, AsyncError>
```

Copies `from` to `to` until `from` ends, through an 8 KiB buffer in the task's frame: the bytes copied.

### AsyncStreams.pump

```ceesafe
public async fn pump<A: AsyncReader + AsyncWriter, B: AsyncReader + AsyncWriter>(
    a: borrow A,
    b: borrow B,
) -> Result<void, AsyncError>
```

Copies `a` to `b` and `b` to `a` at once, each direction until its reader ends, when the other side's writing
is finished (`finish`, the half-close passed on); returns when both have ended. The first error cancels the
other direction and is the result.

## enum BluetoothTransport

```ceesafe
public enum BluetoothTransport {
    Classic,
    LowEnergy,
}
```

How a device is reached: Classic Bluetooth's serial port (RFCOMM, the Serial Port Profile), or Bluetooth Low
Energy (a GATT characteristic that takes writes).

## enum BluetoothError

```ceesafe
public enum BluetoothError {
    Unsupported,
    Off,
    Denied,
    NotFound,
    Refused,
    Lost,
    Resources,
}
```

Why a Bluetooth call failed.

## struct BluetoothDevice

```ceesafe
public struct BluetoothDevice {
    public name: String;
    public address: String;
    public transport: BluetoothTransport;
}
```

A printer the system knows (paired) or found (a scan).

## struct Bluetooth

```ceesafe
public struct Bluetooth
```

The printers a program can reach (ADR 0177). Every call blocks until done and may be made from any thread: a
windowed program makes them off its UI thread.

```
let printers = Bluetooth.pairedPrinters()?;          // Android, macOS, Windows
var link = BluetoothLink.open(printers[0])?;
link.write(receipt.view())?;                          // ESC/POS bytes
```

### Bluetooth.pairedPrinters

```ceesafe
public fn pairedPrinters() -> Result<Vector<BluetoothDevice>, BluetoothError>
```

The paired devices that offer a serial port (Classic), in the system's order. Android, macOS and Windows;
`Unsupported` on iOS, which lets no program use Classic Bluetooth's serial port.

### Bluetooth.scanPrinters

```ceesafe
public fn scanPrinters(milliseconds: u32) -> Result<Vector<BluetoothDevice>, BluetoothError>
```

The Low Energy devices in range that advertise a printer's service (`18F0`, `FF00`, or
`E7810A71-73AE-499D-8C15-FAA9AEF0C3F2`), found within `milliseconds`. Every system; on iOS the only way to find
a printer.

## struct BluetoothLink

```ceesafe
@noncopy
public struct BluetoothLink {
    drop { … }
}
```

A connection to a printer (ADR 0177): bytes written in order, each `write` returning once the system has taken
them (Low Energy: once the printer has acknowledged them, where its characteristic acknowledges writes). Dropping
it closes it.

### BluetoothLink.open

```ceesafe
public fn open(device: borrow BluetoothDevice) -> Result<BluetoothLink, BluetoothError>
```

Connects to `device`: Classic, to its Serial Port Profile's channel; Low Energy, to the first characteristic of
a printer's service that takes writes.
Safety: the runtime reads the address during the call; the link it gives is kept and given back once (drop).

### BluetoothLink.write

```ceesafe
public fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, BluetoothError>
```

Writes `bytes`, all of them, in order.
Safety: the link is the runtime's, open until drop; the runtime reads the bytes during the call.

## struct Budget

```ceesafe
@noncopy
public struct Budget {
    drop { … }
}
```

A bound on the memory held at once by the code that runs while this value lives, and by the tasks that code
starts: a request, a parser, a test.

```
let budget = Budget.enter(8 * 1048576)?;
let answer = await handle(request)?;     // an allocation past 8 MiB fails here, as any failed allocation does
```

While it lives, an allocation that would take what is held over the limit fails with `AllocError.OutOfMemory`,
from `push`, `Box.create`, `String.append` and the rest: the code that handles a failed allocation handles this
one. What is held is the size of the blocks allocated under it and not yet freed, as the C library sizes them. A
block freed under it is taken off, whoever allocated it, never below zero; a block that leaves it and is freed
elsewhere stays counted. A budget entered inside another counts against both.

In async code the budget is the task's: it stays current across an `await`, and a task started while it is
current is under it. A thread started under it is not. It is not a sandbox: memory that C libraries take for
themselves is not counted. Hosted only; under `ceesafec run --interp` it holds nothing back.

### Budget.enter

```ceesafe
@neverPanics
public fn enter(bytes: usize) -> Result<Budget, AllocError>
```

A budget of `bytes`, current until this value is dropped. `Err(AllocError.OutOfMemory)` if there is no memory
for its record, or where the system cannot tell a block's size (under a host's allocator hook).
Safety: the runtime gives a record or null, and the record is given back once, in `drop`.

### Budget.held

```ceesafe
@neverPanics
public fn held() -> usize?
```

What the current budget holds now, in bytes; null outside any.
Safety: the runtime only reads the thread's current budget.

### Budget.limit

```ceesafe
@neverPanics
public fn limit() -> usize?
```

The current budget's limit; null outside any.
Safety: as `held`.

## struct BufferedReader

```ceesafe
public struct BufferedReader<R: Reader>
```

A `Reader` that reads `R` in blocks of its capacity and hands the bytes out as asked: `readLine` and `readUntil`
read a line or up to a byte without a call per byte. `R` is held by value, so it is an unscoped type (a file, a
socket, a pipe, standard input); a slice is in memory already, and `SliceReader` reads it.

### BufferedReader.over

```ceesafe
@neverPanics
public fn over(reader: R, capacity: usize) -> Result<BufferedReader<R>, AllocError>
```

A reader over `reader` holding at most `capacity` bytes (at least 1); the buffer is allocated now.

### BufferedReader.inner

```ceesafe
@neverPanics
public fn inner(borrow mut this) -> borrow mut R
```

The reader underneath. Bytes already buffered are not in it any more.

### BufferedReader.buffered

```ceesafe
public fn buffered(borrow this) -> Slice<u8>
```

The bytes buffered and not yet handed out.

### BufferedReader.readUntil

```ceesafe
public fn readUntil(borrow mut this, byte: u8, out: borrow mut Vector<u8>) -> Result<usize, IoError>
```

Appends the bytes up to and including the next `byte` to `out`, or up to the end of the stream: how many, 0
only at the end. A failed allocation is `IoError.OutOfMemory`; what was appended before stays.

### BufferedReader.readLine

```ceesafe
public fn readLine(borrow mut this, line: borrow mut String) -> Result<bool, IoError>
```

Reads the next line into `line`, replacing what it held, without its ending (`\n` or `\r\n`), as
`Console.readLine` does: true with a line, which may be empty; false at the end of the stream. A line that is
not UTF-8 is `IoError.InvalidInput`, and is consumed.

### BufferedReader.read

```ceesafe
fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>
```

Implements `Reader`.

## struct BufferedWriter

```ceesafe
public struct BufferedWriter<W: Writer> {
    drop { … }
}
```

A `Writer` that gathers small writes and hands them to `W` in blocks of its capacity. `flush` writes what it holds
and flushes `W`. Its drop writes what is left and ignores an error, as `File`'s drop ignores one from closing: a
program that must know calls `flush` first.

### BufferedWriter.over

```ceesafe
@neverPanics
public fn over(writer: W, capacity: usize) -> Result<BufferedWriter<W>, AllocError>
```

A writer over `writer` holding at most `capacity` bytes (at least 1); the buffer is allocated now.

### BufferedWriter.inner

```ceesafe
@neverPanics
public fn inner(borrow mut this) -> borrow mut W
```

The writer underneath. Bytes still buffered have not reached it: `flush` first.

### BufferedWriter.buffered

```ceesafe
@neverPanics
public fn buffered(borrow this) -> Slice<u8>
```

The bytes held and not yet written.

### BufferedWriter.write

```ceesafe
@neverPanics(trusted)
fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>
```

Never panics: the lengths of two runs of bytes in memory are below usize's maximum together.

### BufferedWriter.flush

```ceesafe
@neverPanics
fn flush(borrow mut this) -> Result<void, IoError>
```

Implements `Writer`.

## struct AsyncBufferedReader

```ceesafe
public struct AsyncBufferedReader<R: AsyncReader>
```

`BufferedReader` for tasks, over an `AsyncReader`. Its methods take `borrow mut this`: one task reads it at a time,
which the compiler checks, so it does not implement `AsyncReader`, whose `borrow this` would let two tasks share
the buffer (ADR 0349 §2.5, amendment). `R` is held by value: an unscoped type, as a socket.

### AsyncBufferedReader.over

```ceesafe
@neverPanics
public fn over(reader: R, capacity: usize) -> Result<AsyncBufferedReader<R>, AllocError>
```

A reader over `reader` holding at most `capacity` bytes (at least 1); the buffer is allocated now.

### AsyncBufferedReader.inner

```ceesafe
@neverPanics
public fn inner(borrow mut this) -> borrow mut R
```

The reader underneath. Bytes already buffered are not in it any more.

### AsyncBufferedReader.buffered

```ceesafe
public fn buffered(borrow this) -> Slice<u8>
```

The bytes buffered and not yet handed out.

### AsyncBufferedReader.read

```ceesafe
public async fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, AsyncError>
```

As `AsyncReader.read`: at most `into.length` bytes, 0 only at the end of the stream.

### AsyncBufferedReader.readUntil

```ceesafe
public async fn readUntil(borrow mut this, byte: u8, out: borrow mut Vector<u8>) -> Result<usize, AsyncError>
```

As `BufferedReader.readUntil`: the bytes up to and including `byte`, or to the end, appended to `out`.

### AsyncBufferedReader.readLine

```ceesafe
public async fn readLine(borrow mut this, line: borrow mut String) -> Result<bool, AsyncError>
```

As `BufferedReader.readLine`: the next line into `line` without its ending; false at the end; a line that is
not UTF-8 is `AsyncError.Io(IoError.InvalidInput)`, and is consumed.

## struct AsyncBufferedWriter

```ceesafe
public struct AsyncBufferedWriter<W: AsyncWriter> {
    drop { … }
}
```

`BufferedWriter` for tasks, over an `AsyncWriter`, with `borrow mut this` methods (as `AsyncBufferedReader`).
A drop cannot await, so it cannot write what is held: `flush` or `finish` first. Dropped holding bytes, it panics
in a debug build and loses them in a release one.

### AsyncBufferedWriter.over

```ceesafe
@neverPanics
public fn over(writer: W, capacity: usize) -> Result<AsyncBufferedWriter<W>, AllocError>
```

A writer over `writer` holding at most `capacity` bytes (at least 1); the buffer is allocated now.

### AsyncBufferedWriter.inner

```ceesafe
@neverPanics
public fn inner(borrow mut this) -> borrow mut W
```

The writer underneath. Bytes still buffered have not reached it: `flush` first.

### AsyncBufferedWriter.buffered

```ceesafe
@neverPanics
public fn buffered(borrow this) -> Slice<u8>
```

The bytes held and not yet written.

### AsyncBufferedWriter.write

```ceesafe
@neverPanics(trusted)
public async fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, AsyncError>
```

As `AsyncWriter.write`: every byte, or an error; small writes are held until the buffer is full.
Never panics: the lengths of two runs of bytes in memory are below usize's maximum together.

### AsyncBufferedWriter.flush

```ceesafe
@neverPanics
public async fn flush(borrow mut this) -> Result<void, AsyncError>
```

Writes what is held to `W`.

### AsyncBufferedWriter.finish

```ceesafe
@neverPanics
public async fn finish(borrow mut this) -> Result<void, AsyncError>
```

`flush`, then `W`'s `finish`: the reader at the other end reads the end of the stream.

## struct ChaCha20Poly1305

```ceesafe
public struct ChaCha20Poly1305 {
    drop { … }
}
```

ChaCha20-Poly1305 (RFC 8439 §2.8): a 32-byte key, a 12-byte nonce and a 16-byte tag. `seal` encrypts a buffer in
place and returns the tag over it and over associated data that is authenticated and not encrypted; `open` checks
the tag and decrypts, or refuses. Its API is `Aes256Gcm`'s.

**A nonce must never be used twice with one key.** Two messages sealed under the same key and nonce give away the
XOR of their texts and the Poly1305 key, with which tags can be forged. Use a counter that never repeats under the
key, or a key made for one message; `Random.fill` gives keys. The key is wiped when the value is dropped.

### ChaCha20Poly1305.create

```ceesafe
@neverPanics
public fn create(key: Slice<u8>) -> ChaCha20Poly1305?
```

A cipher for `key`; null unless the key is 32 bytes.
Safety: `ceesafe_chacha20poly1305_available` reads nothing of the program's and only answers whether the
runtime has its eight-block code on this machine.

### ChaCha20Poly1305.seal

```ceesafe
public fn seal(borrow this, nonce: [u8; 12], associated: Slice<u8>, data: SliceMut<u8>) -> [u8; 16]
```

Encrypts `data` in place under `nonce` and returns the tag of `associated` and the ciphertext. Panics if
`data` is longer than 2^38 - 64 bytes, the most one nonce's key stream covers.
Safety: the runtime reads the key's 32 bytes, the nonce's 12 and the associated data, reads and writes
`data`'s length, and writes the tag's 16 bytes, during the call only.

### ChaCha20Poly1305.open

```ceesafe
public fn open(
    borrow this,
    nonce: [u8; 12],
    associated: Slice<u8>,
    data: SliceMut<u8>,
    tag: [u8; 16],
) -> bool
```

Checks `tag` against `associated` and the ciphertext `data`, in time that does not depend on where they
differ. True, and `data` decrypted in place, when the tag is theirs; false, and `data` zeroed, when it is not:
nothing of a text that was changed is given back. Panics as `seal` does for a longer `data`.
Safety: as `seal`; the tag's 16 bytes are read.

## enum SendError

```ceesafe
public enum SendError<T> {
    Closed(T),
    Cancelled(T),
}
```

Why `sendAsync` gave a value back: the channel is closed, or the task was cancelled (ADR 0032 §3.3).

### SendError.reason

```ceesafe
@into
@neverPanics
public fn reason(this) -> AsyncError
```

Why the send failed, without the value, which is dropped: `AsyncError.Closed` or `AsyncError.Cancelled`. It is
`@into` (ADR 0128; type-system.md §17.4): in a function that returns `Result<_, AsyncError>`,
`await channel.sendAsync(v)?` returns `Err(error.reason())`. Match on the error instead to keep the value.

## struct Channel

```ceesafe
@threadSafe
@noncopy
public struct Channel<T: Send> {
    drop { … }
}
```

A bounded channel (ADR 0032): every handle may send and receive; `clone` makes another handle to the same channel,
and the last handle's drop drops the values still in it.

### Channel.create

```ceesafe
public fn create(capacity: usize) -> Result<Channel<T>, AllocError>
```

A channel of `capacity` values, its buffer allocated once. A capacity of 0 panics: rendezvous channels are not
in v1 (ADR 0032 §5).
Safety: the runtime's channel is reference counted; this handle holds one count until its drop.

### Channel.clone

```ceesafe
@neverPanics
public fn clone(borrow this) -> Channel<T>
```

Another handle to the same channel.
Safety: it takes a count of the runtime's channel, given back by its drop.

### Channel.close

```ceesafe
@neverPanics
public fn close(borrow this)
```

Every later send fails; receivers take what is buffered, then see the end.
Safety: the runtime's channel is alive while this handle is.

### Channel.isClosed

```ceesafe
@neverPanics
public fn isClosed(borrow this) -> bool
```

Whether `close` has been called (ADR 0060). Values sent before it may still be buffered: the channel is drained
when `isClosed()` is true and a `tryRecv()` after it is `null`, in that order.
Safety: as `close`.

### Channel.send

```ceesafe
@neverPanics
public fn send(borrow this, value: T) -> Result<void, T>
```

Sends `value`, waiting while the channel is full; `Err(value)` if it is closed.
Safety: a slot from begin_send is the channel's, under its lock until end_send, and holds no value.

### Channel.trySend

```ceesafe
@neverPanics
public fn trySend(borrow this, value: T) -> Result<void, T>
```

Sends `value` if there is room now, without waiting: `Err(value)` if the channel is full or closed. It has no
effect, so a `drop` block may call it.
Safety: as `send`.

### Channel.tryRecv

```ceesafe
@neverPanics
public fn tryRecv(borrow this) -> T?
```

The next value if one is buffered, else `null` at once, whether the channel is empty or closed and empty
(ADR 0060; `isClosed` tells the two apart). It has no effect, so async code and a `drop` block may call it.
Safety: as `recv`.

### Channel.recv

```ceesafe
@neverPanics
public fn recv(borrow this) -> T?
```

The next value, waiting while the channel is empty; `null` once it is closed and empty.
Safety: a slot from begin_recv is the channel's, under its lock until end_recv, and holds a value.

### Channel.recvTimeout

```ceesafe
@neverPanics
public fn recvTimeout(borrow this, ms: u64) -> Result<T?, AsyncError>
```

The next value, waiting at most `ms` milliseconds on the monotonic clock (ADR 0222 §2.2): `Ok(Some(v))`, or
`Ok(null)` once the channel is closed and empty, as `recv`; `Err(AsyncError.TimedOut)` if neither came in
time, which is never early (as `Timer.sleep`'s). A buffered value is taken even when `ms` is 0. The thread blocks
meanwhile; it does not spin.
Safety: as `recv`; ceesafe_async_deadline only reads the clock.

### Channel.sendAsync

```ceesafe
@neverPanics
public async fn sendAsync(borrow this, value: T) -> Result<void, SendError<T>>
```

Sends `value` from a task, parking it while the channel is full: other tasks of its thread run meanwhile. A
closed channel or a cancelled task gives the value back. Under `?` in a function that returns `AsyncError`
the value is dropped and the error is `AsyncError.Closed` or `AsyncError.Cancelled` (`SendError.reason`).
Safety: as `send`; the wait node is in this task's frame and leaves the queue before the task returns.

### Channel.recvAsync

```ceesafe
@neverPanics
public async fn recvAsync(borrow this) -> Result<T?, AsyncError>
```

The next value for a task, parking it while the channel is empty; `null` once it is closed and empty;
`Err(AsyncError.Cancelled)` only while it has taken nothing, so no value is lost.
Safety: as `recv`; the wait node is in this task's frame and leaves the queue before the task returns.

## struct AsyncMutex

```ceesafe
@threadSafe
@noncopy
public struct AsyncMutex<T: Send>
```

Mutual exclusion for tasks (type-system.md §40.4): `await lock()` parks the task while another holds it, and the
guard may be held across `await`. Its token is the one value of a channel of capacity 1: taking it locks, and the
guard's drop puts it back without waiting.

### AsyncMutex.create

```ceesafe
public fn create(data: T) -> Result<AsyncMutex<T>, AllocError>
```

A mutex holding `data`, unlocked.

### AsyncMutex.lock

```ceesafe
public async fn lock(borrow this) -> Result<AsyncMutexGuard<T>, AsyncError>
```

Waits for the lock; `Err(AsyncError.Cancelled)` if the task is cancelled first. It panics
(`PanicKind.Poisoned`) if an isolated task that held the lock trapped (ADR 0175 §2.6); `recover` is for code
that can repair the data.
Safety: the token is back before the panic, so the next task to lock meets the mark too.

### AsyncMutex.recover

```ceesafe
public async fn recover(borrow this) -> Result<AsyncMutexGuard<T>, AsyncError>
```

`lock`, whether or not the mutex is poisoned: `guard.poisoned()` says which, and `guard.heal()` clears the
mark.

## struct AsyncMutexGuard

```ceesafe
public struct AsyncMutexGuard<region r, T: Send> {
    drop { … }
}
```

Holding an AsyncMutex: `data()` lends the protected value; dropping the guard unlocks.

### AsyncMutexGuard.data

```ceesafe
@neverPanics
public fn data(borrow mut this) -> borrow mut T
```

Safety: the guard holds the token, so no other task or thread reaches the data, and the loan ends before the
guard's drop.

### AsyncMutexGuard.poisoned

```ceesafe
@neverPanics
public fn poisoned(borrow this) -> bool
```

Whether an isolated task that held the lock trapped, and nothing has healed it since (ADR 0175 §2.6).

### AsyncMutexGuard.heal

```ceesafe
@neverPanics
public fn heal(borrow this)
```

Clears the mark: the data is whole again.

## struct Crc32

```ceesafe
public struct Crc32
```

CRC-32 (IEEE 802.3, ISO-HDLC: polynomial 0x04C11DB7, reflected, initial value and final XOR all ones), the checksum
of the S3 `x-amz-checksum-crc32` header, gzip, zip and PNG, and zlib's `crc32`. `Crc32.of("123456789".bytes())` is
0xCBF43926.

### Crc32.create

```ceesafe
@neverPanics
public fn create() -> Crc32
```

A checksum of no bytes yet.

### Crc32.update

```ceesafe
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`: through the CPU where the runtime has a path for it (the CRC extension's `crc32x` on AArch64,
carry-less multiply folding on x86-64; ADR 0194 §2.3), as many bytes as that path takes at a time, else, and
for the rest, eight at a time through the slicing tables, then one at a time.
Safety: the runtime reads at most the slice's length, during the call only, and keeps no pointer.

Never panics: `i` counts bytes that are there, at least 8 where two words are read, and each index into the
tables' 2,048 values is a byte plus at most 7·256.

### Crc32.finish

```ceesafe
@neverPanics
public fn finish(borrow this) -> u32
```

The checksum of the bytes fed so far. It does not change the state: more bytes may be fed after it.

### Crc32.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>) -> u32
```

The checksum of `bytes`, in one call.

## struct Crc32c

```ceesafe
public struct Crc32c
```

CRC-32C (Castagnoli: polynomial 0x1EDC6F41, reflected, initial value and final XOR all ones), the checksum of
iSCSI, ext4, Btrfs and the S3 `x-amz-checksum-crc32c` header. `Crc32c.of("123456789".bytes())` is 0xE3069283.

### Crc32c.create

```ceesafe
@neverPanics
public fn create() -> Crc32c
```

A checksum of no bytes yet.

### Crc32c.update

```ceesafe
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`: through the CPU's CRC-32C instruction where it has one (SSE4.2 on x86-64, the CRC extension on
AArch64; ADR 0089), else eight at a time through the slicing tables, then the rest one at a time.
Safety: the runtime reads at most the slice's length, during the call only, and keeps no pointer.

Never panics: `i` counts bytes that are there, at least 8 where two words are read, and each index into the
tables' 2,048 values is a byte plus at most 7·256.

### Crc32c.finish

```ceesafe
@neverPanics
public fn finish(borrow this) -> u32
```

The checksum of the bytes fed so far. It does not change the state: more bytes may be fed after it.

### Crc32c.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>) -> u32
```

The checksum of `bytes`, in one call.

## struct Crc64Nvme

```ceesafe
public struct Crc64Nvme
```

CRC-64/NVME (polynomial 0xAD93D23594C93659, reflected, initial value and final XOR all ones), the checksum of the
S3 `x-amz-checksum-crc64nvme` header. `Crc64Nvme.of("123456789".bytes())` is 0xAE8B14860A799888.

### Crc64Nvme.create

```ceesafe
@neverPanics
public fn create() -> Crc64Nvme
```

A checksum of no bytes yet.

### Crc64Nvme.update

```ceesafe
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`: eight at a time through the slicing tables, then the rest one at a time.
Never panics: `i` counts bytes that are there, at least 8 where a word is read, and each index into the tables'
2,048 values is a byte plus at most 7·256.

### Crc64Nvme.finish

```ceesafe
@neverPanics
public fn finish(borrow this) -> u64
```

The checksum of the bytes fed so far. It does not change the state: more bytes may be fed after it.

### Crc64Nvme.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>) -> u64
```

The checksum of `bytes`, in one call.

## struct Adler32

```ceesafe
public struct Adler32
```

Adler-32 (RFC 1950 §8.2), zlib's checksum: two sums modulo 65521, the second of the first's running values, as
`(b << 16) | a`. `Adler32.of("123456789".bytes())` is 0x091E01DE. It is weak for short inputs and no hash: it is
here for the zlib format (ADR 0196).

### Adler32.create

```ceesafe
@neverPanics
public fn create() -> Adler32
```

A checksum of no bytes yet (1).

### Adler32.update

```ceesafe
@effects()
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`: in runs of 5,552, the most for which neither sum can pass 2^32 before it is reduced, eight
bytes at a time and then the rest one at a time.
Never panics: `i` counts bytes that are there, and 5,552 bytes are the most for which neither sum passes 2^32
(RFC 1950's bound).

### Adler32.finish

```ceesafe
@neverPanics
public fn finish(borrow this) -> u32
```

The checksum of the bytes fed so far. It does not change the state: more bytes may be fed after it.

### Adler32.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>) -> u32
```

The checksum of `bytes`, in one call.

## struct Xxh64

```ceesafe
public struct Xxh64
```

XXH64 (xxHash's specification), a fast 64-bit hash with a seed: zstd's content checksum is the low 32 bits of the
XXH64 of a frame's bytes with seed 0 (ADR 0196). `Xxh64.of("123456789".bytes(), 0)` is 0x8CB841DB40E6AE83. It is
not a cryptographic hash: anyone can make collisions, so it detects accidents only.

### Xxh64.create

```ceesafe
@neverPanics
public fn create(seed: u64) -> Xxh64
```

A hash of no bytes yet, with `seed`.

### Xxh64.update

```ceesafe
@effects()
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`: 32 at a time, the rest kept for the next call or `finish`.
Never panics: `used` is below 32, so what is copied after it fits the buffer, and a stripe is read where 32
bytes are.

### Xxh64.finish

```ceesafe
@effects()
@neverPanics(trusted)
public fn finish(borrow this) -> u64
```

The hash of the bytes fed so far. It does not change the state: more bytes may be fed after it.
Never panics: `used` is below 32, and `i` counts bytes that are there, as many as each read takes.

### Xxh64.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>, seed: u64) -> u64
```

The hash of `bytes` with `seed`, in one call.

## struct Md5

```ceesafe
public struct Md5
```

MD5 (RFC 1321): a 16-byte digest. **MD5 is broken as a signature**: collisions are cheap to make, so it must
never authenticate anything or stand for a value an attacker chooses. It is here for S3 ETags and `Content-MD5`
only, which detect accidental corruption. For anything else use Sha256 or HmacSha256.

### Md5.create

```ceesafe
@neverPanics
public fn create() -> Md5
```

A digest of no bytes yet.

### Md5.update

```ceesafe
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`. Whole blocks are compressed straight from `bytes`; only a partial block is copied.
Never panics: `used` is below 64: it goes back to 0 when it would be 64; and a block is read where 64 bytes are.

### Md5.finish

```ceesafe
@neverPanics(trusted)
public fn finish(borrow this) -> [u8; 16]
```

The digest of the bytes fed so far. It does not change the state: more bytes may be fed after it.
Never panics: `used` is below 64, so the padding is at most 72 bytes.

### Md5.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>) -> [u8; 16]
```

The digest of `bytes`, in one call.

## struct Sha1

```ceesafe
public struct Sha1
```

SHA-1 (FIPS 180-4 §6.1): a 20-byte digest. **SHA-1 is broken for collisions** (SHAttered, 2017): two inputs with
the same digest can be made, so it must never sign, authenticate or name a value an attacker chooses. It is here
for the protocols that name it: S3's `x-amz-checksum-sha1`, the WebSocket handshake, Git's object ids. For anything
else use Sha256, or HmacSha256 for a code under a key.

### Sha1.create

```ceesafe
@neverPanics
public fn create() -> Sha1
```

A digest of no bytes yet.

### Sha1.update

```ceesafe
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`. Whole blocks are compressed straight from `bytes`; only a partial block is copied.
Never panics: `used` is below 64: it goes back to 0 when it would be 64; and a block is read where 64 bytes are.

### Sha1.finish

```ceesafe
@neverPanics(trusted)
public fn finish(borrow this) -> [u8; 20]
```

The digest of the bytes fed so far. It does not change the state: more bytes may be fed after it.
Never panics: `used` is below 64, so the padding is at most 72 bytes.

### Sha1.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>) -> [u8; 20]
```

The digest of `bytes`, in one call.

## struct Sha256

```ceesafe
public struct Sha256
```

SHA-256 (FIPS 180-4): a 32-byte digest.

### Sha256.create

```ceesafe
@neverPanics
public fn create() -> Sha256
```

A digest of no bytes yet.

### Sha256.update

```ceesafe
@neverPanics(trusted)
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes`. Whole blocks are compressed straight from `bytes`, all of them in one call where the CPU has
SHA-256 instructions (the SHA extensions on x86-64, the SHA2 extension on AArch64; ADR 0337); a partial block is
copied whole, not byte by byte (ADR 0346).
Never panics: `used` is below 64, so what is copied after it fits the block, and `whole` counts the blocks that
are there after `k`.

### Sha256.finish

```ceesafe
@neverPanics
public fn finish(borrow this) -> [u8; 32]
```

The digest of the bytes fed so far. It does not change the state: more bytes may be fed after it.

### Sha256.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<u8>) -> [u8; 32]
```

The digest of `bytes`, in one call.

## struct HmacSha256

```ceesafe
public struct HmacSha256 {
    drop { … }
}
```

HMAC-SHA-256 (RFC 2104, FIPS 198-1): a 32-byte message authentication code under a key of any length. A key longer
than SHA-256's 64-byte block is first replaced by its SHA-256. Compare two codes in constant time, not with an
early exit, where an attacker can time the comparison.

### HmacSha256.create

```ceesafe
@neverPanics(trusted)
public fn create(key: Slice<u8>) -> HmacSha256
```

A code under `key` of no bytes yet.
Never panics: a key copied as it is has at most 64 bytes, and a longer one's digest 32.

### HmacSha256.clone

```ceesafe
@neverPanics
public fn clone(borrow this) -> HmacSha256
```

A second code with the same key and the bytes fed so far, to feed apart. A code is not copied by `=`, since
its drop wipes its key (ADR 0194 §2.1).

### HmacSha256.update

```ceesafe
@neverPanics
public fn update(borrow mut this, bytes: Slice<u8>)
```

Feeds `bytes` of the message.

### HmacSha256.finish

```ceesafe
@neverPanics
public fn finish(borrow this) -> [u8; 32]
```

The code of the bytes fed so far. It does not change the state: more bytes may be fed after it.

### HmacSha256.of

```ceesafe
@neverPanics
public fn of(key: Slice<u8>, bytes: Slice<u8>) -> [u8; 32]
```

The code of `bytes` under `key`, in one call.

## struct Pbkdf2HmacSha256

```ceesafe
public struct Pbkdf2HmacSha256
```

PBKDF2 with HMAC-SHA-256 (RFC 8018 §5.2): a key derived from a password and a salt by many rounds of HMAC-SHA-256,
to store a password's hash or to key a cipher from a password. The same bytes as `HmacSha256` taken round by round,
at the cost of two SHA-256 blocks a round (ADR 0346).

### Pbkdf2HmacSha256.derive

```ceesafe
public fn derive(password: Slice<u8>, salt: Slice<u8>, iterations: u32, into: SliceMut<u8>)
```

Fills `into` with the key derived from `password` and `salt` by `iterations` rounds: its first 32 bytes are the
first block, `T_1`, and so on, the last one cut. Panics where `iterations` is 0, or `into` is longer than
(2^32 - 1)·32 bytes (RFC 8018 §5.2).

## struct Aes256Gcm

```ceesafe
public struct Aes256Gcm {
    drop { … }
}
```

AES-256 in Galois/Counter Mode: `seal` encrypts a buffer in place and returns a 16-byte tag over it and over
associated data that is authenticated and not encrypted; `open` checks the tag and decrypts, or refuses.

**A nonce must never be used twice with one key.** Two messages sealed under the same key and nonce give away the
XOR of their texts and let tags be forged. Use a counter that never repeats under the key, or a key made for one
message; `Random.fill` gives keys. The value holds the expanded key, and wipes it when it is dropped.

### Aes256Gcm.create

```ceesafe
public fn create(key: Slice<u8>) -> Aes256Gcm?
```

A cipher for `key`; null unless the key is 32 bytes.
Safety: the runtime reads 32 bytes of the key and writes the 368 of the schedule, during the call only.

### Aes256Gcm.seal

```ceesafe
public fn seal(borrow this, nonce: [u8; 12], associated: Slice<u8>, data: SliceMut<u8>) -> [u8; 16]
```

Encrypts `data` in place under `nonce` and returns the tag of `associated` and the ciphertext. Panics if
`data` is longer than 2^36 - 32 bytes, GCM's limit for one nonce.
Safety: the runtime reads the schedule, the nonce's 12 bytes and the associated data, reads and writes
`data`'s length, and writes the tag's 16 bytes, during the call only.

### Aes256Gcm.open

```ceesafe
public fn open(
    borrow this,
    nonce: [u8; 12],
    associated: Slice<u8>,
    data: SliceMut<u8>,
    tag: [u8; 16],
) -> bool
```

Checks `tag` against `associated` and the ciphertext `data`, in time that does not depend on where they
differ. True, and `data` decrypted in place, when the tag is theirs; false, and `data` zeroed, when it is not:
nothing of a text that was changed is given back. Panics as `seal` does for a longer `data`.
Safety: as `seal`; the tag's 16 bytes are read.

## struct Aes128Gcm

```ceesafe
public struct Aes128Gcm {
    drop { … }
}
```

AES-128 in Galois/Counter Mode (ADR 0305): `Aes256Gcm` with a 16-byte key and ten rounds, for formats whose
writers choose 128-bit keys (Iceberg's and Parquet's encryption do by default). For a format of one's own, choose
`Aes256Gcm`. `seal` encrypts a buffer in place and returns a 16-byte tag over it and over associated data that is
authenticated and not encrypted; `open` checks the tag and decrypts, or refuses.

**A nonce must never be used twice with one key.** Two messages sealed under the same key and nonce give away the
XOR of their texts and let tags be forged. Use a counter that never repeats under the key, or a key made for one
message; `Random.fill` gives keys. The value holds the expanded key, and wipes it when it is dropped.

### Aes128Gcm.create

```ceesafe
public fn create(key: Slice<u8>) -> Aes128Gcm?
```

A cipher for `key`; null unless the key is 16 bytes.
Safety: the runtime reads 16 bytes of the key and writes the 304 of its schedule, during the call only.

### Aes128Gcm.seal

```ceesafe
public fn seal(borrow this, nonce: [u8; 12], associated: Slice<u8>, data: SliceMut<u8>) -> [u8; 16]
```

Encrypts `data` in place under `nonce` and returns the tag of `associated` and the ciphertext. Panics if
`data` is longer than 2^36 - 32 bytes, GCM's limit for one nonce.
Safety: the runtime reads the schedule, the nonce's 12 bytes and the associated data, reads and writes
`data`'s length, and writes the tag's 16 bytes, during the call only.

### Aes128Gcm.open

```ceesafe
public fn open(
    borrow this,
    nonce: [u8; 12],
    associated: Slice<u8>,
    data: SliceMut<u8>,
    tag: [u8; 16],
) -> bool
```

Checks `tag` against `associated` and the ciphertext `data`, in time that does not depend on where they
differ. True, and `data` decrypted in place, when the tag is theirs; false, and `data` zeroed, when it is not:
nothing of a text that was changed is given back. Panics as `seal` does for a longer `data`.
Safety: as `seal`; the tag's 16 bytes are read.

## struct Aes128

```ceesafe
public struct Aes128 {
    drop { … }
}
```

The AES-128 block cipher (ADR 0329): one 16-byte block encrypted under a 16-byte key, for protocols that specify a
single AES block, such as QUIC's header protection (RFC 9001 §5.4.3), or a mode that a protocol builds on it.

**It is not a way to encrypt data.** One block at a time with one key is ECB, which shows which blocks of a message
are equal; for data, use `Aes256Gcm`. It runs on the CPU's AES instructions where there are any and in constant
time without them, as the GCM types do. The value holds the expanded key, and wipes it when it is dropped.

### Aes128.create

```ceesafe
public fn create(key: Slice<u8>) -> Aes128?
```

A cipher for `key`; null unless the key is 16 bytes.
Safety: the runtime reads 16 bytes of the key and writes the 304 of its schedule, during the call only.

### Aes128.encryptBlock

```ceesafe
public fn encryptBlock(borrow this, block: borrow mut [u8; 16])
```

Encrypts `block` in place.

### Aes128.counterMode

```ceesafe
public fn counterMode(borrow this, counter: [u8; 16], data: SliceMut<u8>)
```

Counter mode (ADR 0341): XORs `data` in place with the key stream E(counter), E(counter + 1), …, the counter
being the 16 bytes read as one big-endian number and wrapping mod 2^128 (NIST SP 800-38A's counter mode, and
OpenSSL's AES-CTR). Encrypting and decrypting are the same call. Each call starts at `counter`; a last part
of a block uses as much of its key stream as it needs.

**It does not authenticate.** A changed ciphertext bit changes the same plaintext bit and nothing notices: use
it only where the protocol checks the ciphertext itself (SRTP's HMAC, an encrypt-then-MAC). **Two calls whose
counter ranges overlap under one key give away the XOR of their texts.** For data of one's own, use
`Aes256Gcm`.

### Aes128.decryptBlock

```ceesafe
public fn decryptBlock(borrow this, block: borrow mut [u8; 16])
```

Decrypts `block` in place: the inverse of `encryptBlock` (ADR 0354).

### Aes128.cbcEncrypt

```ceesafe
public fn cbcEncrypt(borrow this, iv: [u8; 16], data: SliceMut<u8>) -> [u8; 16]?
```

CBC (ADR 0354; NIST SP 800-38A §6.2) in place, from `iv`: each block XORed with the previous ciphertext block,
the first with `iv`, and encrypted. Returns the block to give as `iv` to a call over the data that follows; null,
and `data` unchanged, unless `data.length` is a multiple of 16. Padding is the caller's: `Pkcs7.pad`.

**It does not authenticate.** A changed ciphertext block garbles its own block of plaintext and flips chosen
bits of the next. Use it to read and write formats that specify CBC and check a MAC over the ciphertext first
(Signal's messages, encrypt-then-MAC). **The `iv` must be unpredictable for each message under a key**:
`Random.fill` gives one. For data of one's own, use `Aes256Gcm`.

### Aes128.cbcDecrypt

```ceesafe
public fn cbcDecrypt(borrow this, iv: [u8; 16], data: SliceMut<u8>) -> [u8; 16]?
```

The inverse of `cbcEncrypt`, in place (ADR 0354). Returns the block to give as `iv` to a call over the data
that follows (the last block of ciphertext, which this call overwrites); null, and `data` unchanged, unless
`data.length` is a multiple of 16. `Pkcs7.unpaddedLength` then finds the end of padded text. As `cbcEncrypt`,
it does not authenticate: check the MAC before decrypting.

## struct Aes256

```ceesafe
public struct Aes256 {
    drop { … }
}
```

The AES-256 block cipher (ADR 0329): `Aes128` with a 32-byte key and fourteen rounds. As with `Aes128`, it is not a
way to encrypt data: for that, use `Aes256Gcm`.

### Aes256.create

```ceesafe
public fn create(key: Slice<u8>) -> Aes256?
```

A cipher for `key`; null unless the key is 32 bytes.
Safety: the runtime reads 32 bytes of the key and writes the 368 of its schedule, during the call only.

### Aes256.encryptBlock

```ceesafe
public fn encryptBlock(borrow this, block: borrow mut [u8; 16])
```

Encrypts `block` in place.

### Aes256.counterMode

```ceesafe
public fn counterMode(borrow this, counter: [u8; 16], data: SliceMut<u8>)
```

Counter mode (ADR 0341): XORs `data` in place with the key stream E(counter), E(counter + 1), …, the counter
being the 16 bytes read as one big-endian number and wrapping mod 2^128 (NIST SP 800-38A's counter mode, and
OpenSSL's AES-CTR). Encrypting and decrypting are the same call. Each call starts at `counter`; a last part
of a block uses as much of its key stream as it needs.

**It does not authenticate.** A changed ciphertext bit changes the same plaintext bit and nothing notices: use
it only where the protocol checks the ciphertext itself (SRTP's HMAC, an encrypt-then-MAC). **Two calls whose
counter ranges overlap under one key give away the XOR of their texts.** For data of one's own, use
`Aes256Gcm`.

### Aes256.decryptBlock

```ceesafe
public fn decryptBlock(borrow this, block: borrow mut [u8; 16])
```

Decrypts `block` in place: the inverse of `encryptBlock` (ADR 0354).

### Aes256.cbcEncrypt

```ceesafe
public fn cbcEncrypt(borrow this, iv: [u8; 16], data: SliceMut<u8>) -> [u8; 16]?
```

CBC (ADR 0354; NIST SP 800-38A §6.2) in place, from `iv`: each block XORed with the previous ciphertext block,
the first with `iv`, and encrypted. Returns the block to give as `iv` to a call over the data that follows; null,
and `data` unchanged, unless `data.length` is a multiple of 16. Padding is the caller's: `Pkcs7.pad`.

**It does not authenticate.** A changed ciphertext block garbles its own block of plaintext and flips chosen
bits of the next. Use it to read and write formats that specify CBC and check a MAC over the ciphertext first
(Signal's messages, encrypt-then-MAC). **The `iv` must be unpredictable for each message under a key**:
`Random.fill` gives one. For data of one's own, use `Aes256Gcm`.

### Aes256.cbcDecrypt

```ceesafe
public fn cbcDecrypt(borrow this, iv: [u8; 16], data: SliceMut<u8>) -> [u8; 16]?
```

The inverse of `cbcEncrypt`, in place (ADR 0354). Returns the block to give as `iv` to a call over the data
that follows (the last block of ciphertext, which this call overwrites); null, and `data` unchanged, unless
`data.length` is a multiple of 16. `Pkcs7.unpaddedLength` then finds the end of padded text. As `cbcEncrypt`,
it does not authenticate: check the MAC before decrypting.

## struct Pkcs7

```ceesafe
public struct Pkcs7
```

PKCS#7 padding for 16-byte blocks (ADR 0354; RFC 5652 §6.3), as CBC uses it.

### Pkcs7.pad

```ceesafe
@neverPanics
public fn pad(data: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Appends 1 to 16 bytes, each the count, so that `data`'s length becomes a multiple of 16.

### Pkcs7.unpaddedLength

```ceesafe
public fn unpaddedLength(data: Slice<u8>) -> usize?
```

The length of `data` without its padding; null unless `data` is a non-empty multiple of 16 bytes whose last
byte `n` is 1 to 16 and whose last `n` bytes are each `n`. All 16 bytes of the last block are read and the
checks combined with masks, so the time taken does not say which byte was wrong.

## struct ConstantTime

```ceesafe
public struct ConstantTime
```

Comparisons for secrets.

### ConstantTime.equal

```ceesafe
@neverPanics
public fn equal(a: Slice<u8>, b: Slice<u8>) -> bool
```

Whether two slices hold the same bytes, in time that depends on their lengths only: every byte is compared,
wherever the first difference is. For tags, digests and tokens, where `==` would tell an attacker how much of a
guess was right. Slices of different lengths are different.

### ConstantTime.isZero

```ceesafe
@neverPanics
public fn isZero(x: u64) -> u64
```

1 when `x` is 0, else 0, computed without a comparison and passed through `Secret.barrier` (ADR 0324 §2.2), so
the C compiler cannot turn it into a branch.

### ConstantTime.select

```ceesafe
@neverPanics
public fn select(choice: u64, a: u64, b: u64) -> u64
```

`a` when `choice` is 1, `b` when it is 0 (only its lowest bit counts), through a mask the C compiler cannot see
(ADR 0324 §2.2): no branch and no select it could make one of.

### ConstantTime.selectU32

```ceesafe
@neverPanics
public fn selectU32(choice: u32, a: u32, b: u32) -> u32
```

`select` for `u32` values.

### ConstantTime.selectU8

```ceesafe
@neverPanics
public fn selectU8(choice: u8, a: u8, b: u8) -> u8
```

`select` for bytes.

### ConstantTime.selectBytes

```ceesafe
public fn selectBytes(choice: u8, a: Slice<u8>, b: Slice<u8>, into: SliceMut<u8>)
```

`into[i] = select(choice, a[i], b[i])` for every byte: `a` when `choice` is 1, `b` when it is 0. The three
slices have the same length, which is public; a difference panics.

## interface HashKey

```ceesafe
public interface HashKey<K> {
    fn hash(borrow this, h: borrow mut Hasher);
    fn sameAs(borrow this, other: borrow K) -> bool;
}
```

A key of a HashMap (ADR 0052 §3.1): `K: HashKey<K>`, since an interface has no `Self`.

## struct Hasher

```ceesafe
public struct Hasher
```

SipHash-1-3 (one compression round, three finalisation rounds), keyed by 128 bits: a hash an attacker cannot aim
collisions at without the key.

### Hasher.create

```ceesafe
@neverPanics
public fn create(k0: u64, k1: u64) -> Hasher
```

A hasher keyed by `k0` and `k1`.

### Hasher.bytes

```ceesafe
@neverPanics(trusted)
public fn bytes(borrow mut this, data: Slice<u8>)
```

Feeds `data`. While nothing is pending, whole eight-byte words are compressed as they are read (the same
message blocks, little-endian, as byte by byte).
Never panics: `k` counts bytes that are there, and `pending` is below 8: it goes back to 0 when it would be 8.

### Hasher.u64

```ceesafe
@neverPanics
public fn u64(borrow mut this, value: u64)
```

Feeds `value`'s eight bytes, little-endian. With nothing pending they are one message block.

### Hasher.finish

```ceesafe
@neverPanics
public fn finish(borrow this) -> u64
```

The hash of what was fed.

## fn deriveHash

```ceesafe
@neverPanics
public fn deriveHash<K: HashKey<K>>(key: borrow K, h: borrow mut Hasher)
```

Feeds `key` to `h` through its `HashKey`: what a derived `hash` does for each field (ADR 0087 §2.3). A field type
without one is N0268 at the `@derive`.

## struct HashMap

```ceesafe
public struct HashMap<K: HashKey<K>, V>
```

A map from keys to values (ADR 0052 §3.2). Iteration (`keyAt`, `valueAt` for 0..length) is in insertion order, except
that a removal moves the last entry into the removed one's place. Only `put` allocates; a failed `put` leaves the map
as it was.

### HashMap.create

```ceesafe
@neverPanics
public fn create() -> HashMap<K, V>
```

An empty map keyed by the process's random key.
Safety: the runtime writes two words into the array, which outlives the call.

### HashMap.withSeed

```ceesafe
@neverPanics
public fn withSeed(k0: u64, k1: u64) -> HashMap<K, V>
```

An empty map keyed by `k0` and `k1`: for tests, and for keys no one chooses against it.

### HashMap.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

How many entries.

### HashMap.get

```ceesafe
@neverPanics(trusted)
public fn get(borrow this, key: borrow K) -> borrow(this) V?
```

The value of `key`, if it is there.
Never panics: `probe` gives a slot that holds an entry, and there are as many values as keys.

### HashMap.getMut

```ceesafe
@neverPanics(trusted)
public fn getMut(borrow mut this, key: borrow K) -> borrow mut(this) V?
```

The same, to change it.
Never panics: `probe` gives a slot that holds an entry, and there are as many values as keys.

### HashMap.contains

```ceesafe
@neverPanics
public fn contains(borrow this, key: borrow K) -> bool
```

Whether `key` is there.

### HashMap.keyAt

```ceesafe
public fn keyAt(borrow this, i: usize) -> borrow(this) K
```

The key of entry `i` (0 ≤ i < length).

### HashMap.valueAt

```ceesafe
public fn valueAt(borrow this, i: usize) -> borrow(this) V
```

The value of entry `i` (0 ≤ i < length).

### HashMap.put

```ceesafe
@neverPanics(trusted)
public fn put(borrow mut this, key: K, value: V) -> Result<V?, AllocError>
```

Puts `value` at `key`: the old value if the key was there, else null. A failure leaves the map as it was. A map
holds at most 2^32 − 1 entries (a slot's entry field); one more is OutOfMemory.
Never panics: as for `probe`, whose slots hold entries; a quarter of the table stays empty, so `empty` and
`place` find a slot, and an entry's index is below 2^32.

### HashMap.remove

```ceesafe
@neverPanics(trusted)
public fn remove(borrow mut this, key: borrow K) -> V?
```

Takes `key` out: its value, or null. The last entry moves into its place (ADR 0052 §2).
Never panics: as for `probe`; the entry taken out is there, so there is a last one, and the last one's slot is
in the table, which the search for it goes round.

### HashMap.clear

```ceesafe
@neverPanics
public fn clear(borrow mut this)
```

Takes every entry out; the table keeps its size.

## enum DecodeError

```ceesafe
public enum DecodeError {
    Malformed,
    TooLarge,
    Unsupported,
    ChecksumMismatch,
    @from OutOfMemory(AllocError),
}
```

Why compressed bytes did not decode.

## enum DeflateFormat

```ceesafe
public enum DeflateFormat {
    Raw,
    Zlib,
    Gzip,
}
```

The framing of a deflate stream: none (RFC 1951, Avro's `deflate`), zlib's (RFC 1950: a 2-byte header and an
Adler-32) or gzip's (RFC 1952: a header with optional fields, a CRC-32 and the length).

## struct Progress

```ceesafe
public struct Progress {
    public read: usize;
    public written: usize;
    public done: bool;
}
```

What one `Inflater.step` did: how many input bytes it read, how many it wrote, and whether the stream ended. When
`done`, the stream's last byte (its trailer's, with a framing) was the `read`th: the next data begins there.

## struct Inflater

```ceesafe
public struct Inflater
```

A deflate decoder that streams: each `step` reads what it can of the input and writes what it can into the
caller's slice, and returns where it stopped. It allocates its tables and a 32 KiB window at `create` and nothing
after, so `step` has no effect (`@effects()`): async code and a `drop` block may call it. Its work is in
proportion to the slices it is given, so async code decodes some 64 KiB at a time, or hands a whole buffer to
`Async.blocking`.

The limit applies to everything a decoder writes, over all steps: output past it is `TooLarge`, found before it is
written. No input panics a decoder: every refusal is a `DecodeError`, and after one, each later step returns it
again. Where RFC 1951 leaves room, zlib decides: incomplete codes are refused except a single one-bit code,
distance codes 30 and 31 and length codes 286 and 287 are `Malformed`, and so is a distance before the stream's
start (or the window `setWindow` gave).

With gzip, a step after `done` that is given input decodes the next member, as `gunzip` does; with the other
formats it reads nothing and is `done` again.

Decoding is not constant time.

### Inflater.create

```ceesafe
public fn create(format: DeflateFormat, limit: u64) -> Result<Inflater, AllocError>
```

A decoder of `format` that writes at most `limit` bytes in all. Allocates its tables and its window, about
58 KiB.

### Inflater.setWindow

```ceesafe
@effects()
public fn setWindow(borrow mut this, history: Slice<u8>)
```

Gives the decoder `history` as the bytes before the stream, which back-references may reach: a preset
dictionary (RFC 1950's FDICT, RFC 7692's context). Call it before the first step; only its last 32 KiB count.
A zlib stream that names a dictionary then needs this one's Adler-32.

### Inflater.step

```ceesafe
@effects()
public fn step(borrow mut this, input: Slice<u8>, out: SliceMut<u8>) -> Result<Progress, DecodeError>
```

Decodes from `input` into `out` until the input is used up, `out` is full, or the stream ends (`done`). Input
it reads but cannot use yet (part of a code) it keeps, so the next step continues with the bytes after `read`.

## struct Deflater

```ceesafe
public struct Deflater
```

A deflate encoder that streams: `update` appends what it can encode of its input and keeps the rest of a block,
`flush` ends the block where the input ends and appends an empty stored block (a sync flush: everything given so
far can be decoded, and later blocks may still refer back to it), and `finish` ends the stream with its trailer.
After `finish` the encoder starts a new stream (with gzip, a new member). It allocates about 400 KiB at `create`
(260 KiB at levels 0 to 3); its output is bounded by its input plus 5 bytes for each 64 KiB and the framing.

Levels are zlib's in meaning: 0 stores, 1 to 3 match greedily with a single hash probe, 4 to 9 search hash chains
and match lazily, longer at each level; 6 is the usual default, and a level above 9 is 9. The output is not
zlib's byte for byte, and any deflate decoder reads it.

Compression leaks the content through the length (CRIME, BREACH): do not compress a secret together with bytes an
attacker chooses.

### Deflater.create

```ceesafe
public fn create(format: DeflateFormat, level: u32) -> Result<Deflater, AllocError>
```

An encoder of `format` at `level` (0 to 9).

### Deflater.update

```ceesafe
public fn update(borrow mut this, input: Slice<u8>, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes `input`, appending to `out` whatever blocks it completes.

### Deflater.flush

```ceesafe
public fn flush(borrow mut this, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes everything given so far and ends it on a byte with an empty stored block (zlib's Z_SYNC_FLUSH), so a
decoder given the output so far decodes all of the input so far.

### Deflater.finish

```ceesafe
public fn finish(borrow mut this, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes the rest, ends the stream with its final block and trailer, and starts a new stream.

## struct Deflate

```ceesafe
public struct Deflate
```

Raw deflate (RFC 1951) in whole buffers: Avro's `deflate` codec, and the body of zlib and gzip.

### Deflate.decompress

```ceesafe
public fn decompress(input: Slice<u8>, limit: usize, out: borrow mut Vector<u8>) -> Result<void, DecodeError>
```

Decodes all of `input`, one raw deflate stream, onto the end of `out`, at most `limit` bytes. Bytes after the
stream's final block are `Malformed` (an `Inflater` reports where a stream ends, for data after one). On an
error, `out` is as it was.

### Deflate.compress

```ceesafe
public fn compress(input: Slice<u8>, level: u32, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes `input` at `level` (0 to 9; see `Deflater`) onto the end of `out`.

## struct Zlib

```ceesafe
public struct Zlib
```

The zlib format (RFC 1950) in whole buffers: a 2-byte header, deflate, and the Adler-32 of the data.

### Zlib.decompress

```ceesafe
public fn decompress(input: Slice<u8>, limit: usize, out: borrow mut Vector<u8>) -> Result<void, DecodeError>
```

Decodes all of `input`, one zlib stream, onto the end of `out`, at most `limit` bytes. A stream that needs a
preset dictionary is `Unsupported` (an `Inflater` takes one, `setWindow`); bytes after the stream are
`Malformed`. On an error, `out` is as it was.

### Zlib.compress

```ceesafe
public fn compress(input: Slice<u8>, level: u32, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes `input` at `level` (0 to 9; see `Deflater`) onto the end of `out`.

## struct Gzip

```ceesafe
public struct Gzip
```

The gzip format (RFC 1952) in whole buffers: members of a header, deflate, the CRC-32 and the length.

### Gzip.decompress

```ceesafe
public fn decompress(input: Slice<u8>, limit: usize, out: borrow mut Vector<u8>) -> Result<void, DecodeError>
```

Decodes all of `input`, one or more gzip members in turn, onto the end of `out`, at most `limit` bytes in all.
The header's optional fields are read and skipped, its CRC checked if it has one. Bytes after a member that do
not begin another are `Malformed`, and so is an empty input. On an error, `out` is as it was.

### Gzip.compress

```ceesafe
public fn compress(input: Slice<u8>, level: u32, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes `input` at `level` (0 to 9; see `Deflater`) onto the end of `out`, as one member with no name and a
modification time of 0.

## struct Snappy

```ceesafe
public struct Snappy
```

Snappy's raw block format in whole buffers: Parquet's `SNAPPY` pages, and Avro's `snappy` blocks, which are a raw
block followed by the big-endian CRC-32 (`Crc32`) of the decoded bytes. The raw format does not stream (one length,
copies from anywhere before), so there is no stream type; snappy's framing format (`sNaPpY` chunks) is not handled.

No input panics the decoder: every refusal is a `DecodeError`. Decoding is not constant time, and neither is
compression's output length: do not compress a secret with bytes an attacker chooses.

### Snappy.length

```ceesafe
@effects()
public fn length(input: Slice<u8>) -> usize?
```

The uncompressed length a block's preamble states, read from the preamble alone, or `null` if it is not a
varint of at most five bytes and 32 bits. It is what the block claims: only `decompress` checks it.

### Snappy.decompress

```ceesafe
public fn decompress(input: Slice<u8>, limit: usize, out: borrow mut Vector<u8>) -> Result<void, DecodeError>
```

Decodes all of `input`, one raw snappy block, onto the end of `out`, at most `limit` bytes. A stated length
above `limit` is `TooLarge`, and one longer than a block of this size could produce is `Malformed`, both
before anything is allocated; the stated length is then allocated once, and decoding needs no more. A copy before the
start (or of offset 0), an element cut short, and output that disagrees with the preamble (short of it, or
past it: bytes after the block) are `Malformed`. On an error, `out` is as it was.

### Snappy.compress

```ceesafe
public fn compress(input: Slice<u8>, level: u32, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes `input` onto the end of `out` as one raw block, as libsnappy does. Snappy has one level: `level` is
ignored. The block is at most 32 + n + n / 6 bytes for n of input. An input of more than 2^32 - 1 bytes, which
the preamble cannot state, panics.

## struct Zstd

```ceesafe
public struct Zstd
```

Zstandard's frame format (RFC 8878) in whole buffers: Parquet's `ZSTD` pages (PyIceberg's default, and Iceberg's
since 1.4) and Avro's `zstandard` blocks. `ZstdDecoder` and `ZstdEncoder` stream.

No input panics the decoder: every refusal is a `DecodeError`. Neither direction is constant time.

### Zstd.decompress

```ceesafe
public fn decompress(input: Slice<u8>, limit: usize, out: borrow mut Vector<u8>) -> Result<void, DecodeError>
```

Decodes all of `input`, one or more frames in turn, onto the end of `out`, at most `limit` bytes in all.
Skippable frames are skipped (an input of them alone decodes to nothing); an empty input, and bytes after the
last frame that do not begin another, are `Malformed`. A frame that needs a dictionary is `Unsupported`; one
whose window is above 2 GiB is `TooLarge`, and so is one whose stated content size is above what `limit`
leaves, before anything is allocated (`out` grows to the stated size at once, or as blocks need it if no size
is stated). Output that disagrees with the stated size, or a content size no frame of its length could
produce, is `Malformed`; a wrong checksum is `ChecksumMismatch`. On an error, `out` is as it was.

### Zstd.compress

```ceesafe
public fn compress(input: Slice<u8>, level: u32, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Compresses all of `input` as one frame onto the end of `out`, at `level`: libzstd's levels 1 to 9, in meaning
and parameters (its `clevels.h`, for the input's size); 0 is its default, 3, and a level above 9 is 9. The
frame states the content size and has no checksum (`ZstdEncoder` writes one). Its window is the input's size,
or the level's if that is smaller (512 KiB at level 1, 1 MiB at 2, 2 MiB at 3 to 8, 4 MiB at 9). Memory is the
level's tables, cut to the input's size, and a block's scratch: about 1.5 MiB for 1 MiB at level 3, 0.3 MiB for
16 KiB; the input is read where it is. Any zstd decoder reads the frame; it is not libzstd's byte for byte. On
an error, `out` is as it was.

Compression leaks the content through the length (CRIME, BREACH): do not compress a secret together with
bytes an attacker chooses.

## struct ZstdDecoder

```ceesafe
public struct ZstdDecoder
```

A Zstandard decoder that streams (RFC 8878): each `step` reads what it can of the input and writes what it can
into the caller's slice, and returns where it stopped. `create` allocates all its memory, at most `windowLimit` +
406 KiB: a ring of the largest window it accepts and a block, a block's input, and the tables. `step` allocates
nothing (`@effects()`), so async code and a `drop` block may call it; its work is in proportion to the slices it is
given, so async code decodes some 64 KiB at a time, or hands a whole buffer to `Async.blocking`.

A frame whose window is above `windowLimit` is `TooLarge`: a frame may ask for up to 2 GiB here (3.75 TiB by the
format), and libzstd's own default limit is 2^27 bytes (128 MiB), a reasonable choice. A single-segment frame's
window is its content size. The `limit` applies to everything the decoder writes, over all steps and frames: output
past it is `TooLarge`, found before it is written, and so is a frame whose stated content size is above what the
limit leaves. The other refusals are `Zstd.decompress`'s, and after one, each later step returns it again.

`done` is true at the end of a frame (its checksum read, if it has one), when all its bytes are written; `read`
then says where the next data begins. A step after `done` that is given input decodes the next frame. Skippable
frames are skipped: a step goes on past one to the next frame, and is `done` if the input ends after it.

Decoding is not constant time.

### ZstdDecoder.create

```ceesafe
public fn create(limit: u64, windowLimit: usize) -> Result<ZstdDecoder, AllocError>
```

A decoder that writes at most `limit` bytes in all and takes windows of up to `windowLimit` bytes (at most
2 GiB). Allocates its ring (`windowLimit` and a block: 128 KiB, or `windowLimit` if that is smaller), a block's
input (as large), and its tables and a block's literals, about 150 KiB.

### ZstdDecoder.step

```ceesafe
@effects()
public fn step(borrow mut this, input: Slice<u8>, out: SliceMut<u8>) -> Result<Progress, DecodeError>
```

Decodes from `input` into `out` until the input is used up, `out` is full, or a frame ends (`done`). Input it
reads but cannot use yet (part of a header or of a compressed block) it keeps, so the next step continues with
the bytes after `read`.

## struct ZstdDictionary

```ceesafe
public struct ZstdDictionary
```

Content that comes before a frame: what it has in common with the input is written as references to it. An encoder
and a decoder must have the same bytes: nothing in a frame names its dictionary, so keep `bytes` (or a hash of
them) with the frames. It never changes once made, so threads may share one.

### ZstdDictionary.create

```ceesafe
public fn create(content: Slice<u8>, level: u32) -> Result<ZstdDictionary, DecodeError>
```

A dictionary of the bytes `content`, to encode at `level` (as `Zstd.compress`'s; its tables are 384 KiB for
112 KiB at level 3). Content that begins with zstd's dictionary magic (a file `zstd --train` wrote) is
`Unsupported`, and content above 1 GiB is `TooLarge`.

### ZstdDictionary.forDecoding

```ceesafe
public fn forDecoding(content: Slice<u8>) -> Result<ZstdDictionary, DecodeError>
```

A dictionary that only decodes: its bytes without the encoder's tables.

### ZstdDictionary.train

```ceesafe
@effects(alloc)
public fn train(samples: Slice<u8>, sizes: Slice<usize>, capacity: usize) -> Result<Vector<u8>, AllocError>
```

The content of a dictionary for inputs like the samples, at most `capacity` bytes: `samples` holds them one
after the other and `sizes` the length of each (what `sizes` does not cover is not read). Some 100 times
`capacity` of samples serve best, and 100 KiB is a usual capacity. Empty if the samples have nothing in common
(or are under 8 bytes). The same samples always give the same bytes. It takes 6 MiB of memory and a copy of the samples while it
runs, and some 0.1 s for each MiB
of samples.

The content is pieces of the samples as they are: it is as secret as they are.

### ZstdDictionary.bytes

```ceesafe
@neverPanics
public fn bytes(borrow this) -> Slice<u8>
```

Its content, as given to `create` or `forDecoding`: what to keep with the frames made with it.

## struct ZstdWorkspace

```ceesafe
public struct ZstdWorkspace
```

The memory that coding with a dictionary needs, kept from call to call so that small inputs cost little: one for
each thread that codes. It holds a copy of the last dictionary and input, and grows to the largest it was given.

### ZstdWorkspace.create

```ceesafe
@effects()
public fn create() -> ZstdWorkspace
```

It allocates nothing until it is used.

### ZstdWorkspace.compress

```ceesafe
public fn compress(
    borrow mut this,
    input: Slice<u8>,
    dictionary: borrow ZstdDictionary,
    out: borrow mut Vector<u8>,
) -> Result<void, AllocError>
```

Compresses all of `input` as one frame onto the end of `out`, at the dictionary's level (3 for one made by
`forDecoding`, whose tables are then filled at each call). The frame states the content size and has neither
checksum nor dictionary ID; a zstd decoder given the same bytes as a raw dictionary reads it. An input above
1 GiB is compressed without the dictionary. On an error, `out` is as it was.

Compression leaks the content, the dictionary's too, through the length (CRIME, BREACH).

### ZstdWorkspace.decompress

```ceesafe
public fn decompress(
    borrow mut this,
    input: Slice<u8>,
    dictionary: borrow ZstdDictionary,
    limit: usize,
    out: borrow mut Vector<u8>,
) -> Result<void, DecodeError>
```

Decodes `input`, one frame made with `dictionary`, onto the end of `out`, at most `limit` bytes. The refusals
are `Zstd.decompress`'s; a frame made with other bytes is `Malformed`, or decodes to other output unless it
has a checksum. On an error, `out` is as it was.

## struct ZstdEncoder

```ceesafe
public struct ZstdEncoder
```

A Zstandard encoder that streams (RFC 8878): `update` appends the blocks its input completes and keeps the rest,
`flush` writes what it holds as blocks, so a decoder given the output so far decodes all of the input so far
(libzstd's ZSTD_e_flush), and `finish` ends the frame with its last block and, if asked for, its checksum. After
`finish` the next `update` begins a new frame. A frame states its window and not its content size.

Levels are libzstd's in meaning and parameters, 1 to 9 (its `clevels.h` for inputs of unknown size): 0 is its
default, 3, and a level above 9 is 9. The window is 512 KiB at level 1, 1 MiB at 2, 2 MiB at 3 to 8 and 4 MiB at 9.
`create` allocates the level's tables and a block's scratch, about 0.8 MiB at level 1, 1.5 MiB at 3 and 12.8 MiB at
9; the input is held in a buffer that grows as it comes, to twice the window. Nothing else is allocated but `out`.
After an `AllocError` the frame being written cannot be finished: start a new encoder. The output is not libzstd's
byte for byte, and any zstd decoder reads it.

Compression leaks the content through the length (CRIME, BREACH): do not compress a secret together with bytes an
attacker chooses.

### ZstdEncoder.create

```ceesafe
@effects(alloc)
public fn create(level: u32, checksum: bool) -> Result<ZstdEncoder, AllocError>
```

An encoder at `level` that ends each frame with its XXH64 checksum if `checksum`.

### ZstdEncoder.update

```ceesafe
@effects(alloc)
public fn update(borrow mut this, input: Slice<u8>, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes `input`, appending to `out` the blocks it completes.

### ZstdEncoder.flush

```ceesafe
@effects(alloc)
public fn flush(borrow mut this, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes everything given so far as blocks, so a decoder given the output so far decodes all of it.

### ZstdEncoder.finish

```ceesafe
@effects(alloc)
public fn finish(borrow mut this, out: borrow mut Vector<u8>) -> Result<void, AllocError>
```

Encodes the rest, ends the frame with its last block and checksum, and makes ready for a new frame.

## struct DesktopAccess

```ceesafe
public struct DesktopAccess
```

What the system lets this process do to the desktop (ADR 0283).

### DesktopAccess.screen

```ceesafe
public fn screen() -> bool
```

Whether it may see the screen: macOS, the Screen Recording permission; Windows, a signed-in, visible desktop
(not a service's); Linux, a session bus and PipeWire, the desktop asking the user itself when the picture or
input starts (ADR 0286); elsewhere false.
Safety: the runtime only asks the system.

### DesktopAccess.input

```ceesafe
public fn input() -> bool
```

Whether it may post input: macOS, the Accessibility permission; Windows and Linux, as `screen`; elsewhere false.
Safety: as `screen`.

### DesktopAccess.ask

```ceesafe
public fn ask()
```

Asks for both where the system asks: macOS shows its prompts for Screen Recording and Accessibility (the user
grants them in System Settings, and the process may need starting again); elsewhere nothing (Linux asks at the
start).
Safety: as `screen`.

## struct DesktopSize

```ceesafe
public struct DesktopSize {
    public width: u32;
    public height: u32;
}
```

A picture's size, in pixels.

## struct DesktopPicture

```ceesafe
public struct DesktopPicture
```

The main display's picture (ADR 0283).

### DesktopPicture.capture

```ceesafe
public fn capture(longest: u32, into: borrow mut Vector<u8>) -> Result<DesktopSize, WindowError>
```

The main display now, scaled so that its longer side is at most `longest` (its shape kept; never enlarged),
with the pointer, as 3-byte pixels in blue-green-red order, rows `width * 3` bytes apart, top row first, in
`into` (resized to fit): its size. macOS: ScreenCaptureKit (macOS 14 or later; the Screen Recording
permission); Windows: GDI; Linux: the portals' screen cast over PipeWire, which the user allows once in the
desktop's dialog (ADR 0286). `Resources` when the system or the user refuses, `Unsupported` elsewhere.
Safety: the runtime writes at most the vector's length, and says the size it needs when that is more.

## struct DesktopInput

```ceesafe
@noncopy
public struct DesktopInput {
    drop { … }
}
```

Synthetic input to the desktop, as if from its own mouse and keyboard (ADR 0283). macOS: CGEvent (the
Accessibility permission); Windows: SendInput; Linux: the portals' remote desktop, by keysym (ADR 0286). The buttons
it holds are let go at its drop.

### DesktopInput.start

```ceesafe
public fn start() -> Result<DesktopInput, WindowError>
```

Ready to post input. `Resources` without the permission, `Unsupported` elsewhere.
Safety: the runtime's input is given back once, at the drop.

### DesktopInput.pointer

```ceesafe
public fn pointer(borrow mut this, x: u32, y: u32, buttons: u32)
```

The pointer to (`x`, `y`), each 0 to 65535 across the main display, with `buttons` held (left 1, right 2,
middle 4): a button whose state changed is pressed or let go there; with none changed and one held, a drag.
Safety: the runtime posts events.

### DesktopInput.scroll

```ceesafe
public fn scroll(borrow mut this, lines: i32, columns: i32)
```

A wheel's turn by `lines` (positive away from the user) and `columns` (positive to the right), at most 120
each way.
Safety: as `pointer`.

### DesktopInput.text

```ceesafe
public fn text(borrow mut this, codepoint: u32)
```

`codepoint` typed, whatever the keyboard's layout (not a control character, a surrogate, or past U+10FFFF).
Safety: as `pointer`.

### DesktopInput.key

```ceesafe
public fn key(borrow mut this, key: WindowKey, modifiers: u32)
```

`key` pressed and let go with `modifiers` held (shift 1, control 2, alt or option 4, command or the Windows
key 8): a shortcut. A `Character` is a letter, digit or punctuation key of a US layout; keys the system has no
code for do nothing.
Safety: as `pointer`.

### DesktopInput.release

```ceesafe
public fn release(borrow mut this)
```

Every button this input holds let go.
Safety: as `pointer`.

## struct SystemClipboard

```ceesafe
@noncopy
public struct SystemClipboard {
    drop { … }
}
```

The system's clipboard, without a window (ADR 0283): text, and copied files as a file manager copies them.
macOS: NSPasteboard; Windows: the clipboard through a hidden window of the runtime's, which owns what is put on it;
Linux (ADR 0288): through the portals' Clipboard on the process's remote desktop session, which `open` starts (the
desktop's one dialog, as for the picture and input), `Unsupported` when the desktop does not give it (Wayland gives
no other clipboard to a process without a window); copied files are a URI list of this computer's `file:` URIs.

### SystemClipboard.open

```ceesafe
public fn open() -> Result<SystemClipboard, WindowError>
```

The clipboard. `Unsupported` where there is none to reach.
Safety: the runtime's clipboard is given back once, at the drop.

### SystemClipboard.changes

```ceesafe
public fn changes(borrow this) -> u64
```

A number that changes whenever the clipboard's contents do (macOS's change count, Windows' sequence number).
Safety: the runtime only asks the system.

### SystemClipboard.text

```ceesafe
public fn text(borrow mut this) -> String?
```

Its text, when it holds text and no files; null otherwise (or when it is busy).
Safety: the runtime writes at most the vector's length, and says the length it needs when that is more.

### SystemClipboard.files

```ceesafe
public fn files(borrow mut this) -> Vector<String>
```

The paths of the files it holds, as a file manager copied them; empty when it holds none.
Safety: as `text`.

### SystemClipboard.setText

```ceesafe
public fn setText(borrow mut this, text: StringView) -> Result<void, WindowError>
```

`text` put on the clipboard, replacing what it held.
Safety: the runtime copies the text during the call.

### SystemClipboard.setFile

```ceesafe
public fn setFile(borrow mut this, path: StringView) -> Result<void, WindowError>
```

The file at `path` (absolute) put on the clipboard as a file manager copies one, for pasting into a folder.
Safety: as `setText`.

### SystemClipboard.clear

```ceesafe
public fn clear(borrow mut this)
```

The clipboard emptied.
Safety: the runtime only asks the system.

## struct FileReplacement

```ceesafe
@linear
public struct FileReplacement
```

A new content for the file at a path, written beside it and put in its place at once, so that a reader, a crash and a
power cut see the old file or the new one and never a part of it.

It is `@linear` (type-system.md §14.8): every way out of the code that has one ends it with `commit` or `discard`.
Until then the content is in a file of its own in the same directory. A crash before the end leaves that file, whose
name starts with `.ceesafe-` and ends with `.tmp`.

### FileReplacement.create

```ceesafe
public fn create(path: OsStringView) -> Result<FileReplacement, IoError>
```

Starts a replacement of the file at `path`, which need not exist; its directory must. The new file has a created
file's permissions, not those of the file it replaces: `File.setPermissions(r.temporaryPath(), mode)` before the
first `write` gives it others. A symbolic link at `path` is itself replaced. `InvalidInput` for a path that names
no file: an empty one, or one that ends with a separator.

### FileReplacement.write

```ceesafe
public fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>
```

Writes every byte of `bytes` after what was written before.

### FileReplacement.file

```ceesafe
public fn file(borrow mut this) -> borrow mut File
```

The new file, to write it in another way: `r.file().writeAt(…)`.

### FileReplacement.temporaryPath

```ceesafe
public fn temporaryPath(borrow this) -> OsStringView
```

The path of the new file until `commit`.

### FileReplacement.commit

```ceesafe
public fn commit(this) -> Result<void, IoError>
```

Makes the new file durable and gives it the path, in place of the file there; then makes that durable.

After an error of the first two steps, the sync and the rename, the old file is as it was and the new one is
removed. After an error of the last, the sync of the directory, the new file is at the path, and a power cut may
still bring the old one back.

### FileReplacement.discard

```ceesafe
public fn discard(this)
```

Removes the new file; the file at the path stays as it was. An error of the removal is ignored: what is left is
the file that a crash leaves.

## interface AppendAscii

```ceesafe
public interface AppendAscii {
    fn appendAscii(borrow mut this, b: u8) -> Result<void, AllocError>;
}
```

`s.appendAscii(b)` on a `String` (ADR 0391 §2.3): one ASCII character, given as its byte.

## struct TextAppend

```ceesafe
public struct TextAppend<region r>
```

`s.add()` on a `String` (ADR 0217 §7.1): the checker calls `TextAppend.add(mut s)`. The struct is never made.

### TextAppend.add

```ceesafe
@neverPanics
public fn add(out: borrow mut(r) String) -> TextAppender<r>
```

## struct TextAppender

```ceesafe
public struct TextAppender<region r>
```

Text appended to a `String` a step at a time, each step returning the appender so the next can follow:
`line.add().text("status ").number(code).done()?`. A step whose allocation fails appends nothing more and marks the
appender, so one `done()` at the end reports it; what earlier steps appended stays (ADR 0217).

### TextAppender.text

```ceesafe
@neverPanics
public fn text(borrow mut this, s: StringView) -> borrow mut TextAppender
```

`s`, as `append(s)`.

### TextAppender.char

```ceesafe
@neverPanics
public fn char(borrow mut this, c: u32) -> borrow mut TextAppender
```

The character `c` in UTF-8, as `appendChar(c)`: nothing for a value that is not a Unicode scalar value, which is
not a failure.

### TextAppender.number

```ceesafe
@neverPanics
public fn number(borrow mut this, n: u64) -> borrow mut TextAppender
```

`n` in decimal, as `appendNumber(n)`.

### TextAppender.decimal

```ceesafe
@neverPanics
public fn decimal(borrow mut this, n: u64) -> borrow mut TextAppender
```

`n` in decimal: `number(n)` under the name lib/core's `TextWriter` gives it (ADR 0348).

### TextAppender.signed

```ceesafe
@neverPanics
public fn signed(borrow mut this, n: i64) -> borrow mut TextAppender
```

`n` in decimal with its sign, as `appendNumber(n)`.

### TextAppender.hex

```ceesafe
@neverPanics
public fn hex(borrow mut this, value: u64, minWidth: u32, upper: bool) -> borrow mut TextAppender
```

`value` in hexadecimal, at least `minWidth` digits, uppercase when `upper`, as `appendHex`.

### TextAppender.padded

```ceesafe
public fn padded(
    borrow mut this,
    text: StringView,
    width: usize,
    align: TextAlign,
    fill: u32,
) -> borrow mut TextAppender
```

`text` in a field `width` characters wide, filled with `fill` where `align` puts it, as `appendPadded`.

### TextAppender.fixed

```ceesafe
@neverPanics
public fn fixed(borrow mut this, value: f64, digits: u32) -> borrow mut TextAppender
```

`value` with `digits` digits after the point, rounded half to even, as `appendFixed`.

### TextAppender.done

```ceesafe
@neverPanics
public fn done(borrow mut this) -> Result<void, AllocError>
```

Whether every step appended: `Err(AllocError.OutOfMemory)` if one could not allocate.

## struct ByteAppend

```ceesafe
public struct ByteAppend<region r>
```

`v.add()` on a `Vector<u8>` (ADR 0217 §7.1): the checker calls `ByteAppend.add(mut v)`. The struct is never made.

### ByteAppend.add

```ceesafe
@neverPanics
public fn add(out: borrow mut(r) Vector<u8>) -> ByteAppender<r>
```

## struct ByteAppender

```ceesafe
public struct ByteAppender<region r>
```

Text appended to a `Vector<u8>` a step at a time, as TextAppender appends to a `String` (ADR 0217): each step
returns the appender, a failed allocation marks it, and `done()` reports it.

### ByteAppender.text

```ceesafe
@neverPanics
public fn text(borrow mut this, s: StringView) -> borrow mut ByteAppender
```

The bytes of `s`.

### ByteAppender.char

```ceesafe
@neverPanics
public fn char(borrow mut this, c: u32) -> borrow mut ByteAppender
```

The character `c` in UTF-8, as `appendChar(c)`: nothing for a value that is not a Unicode scalar value, which is
not a failure.

### ByteAppender.number

```ceesafe
@neverPanics
public fn number(borrow mut this, n: u64) -> borrow mut ByteAppender
```

`n` in decimal.

### ByteAppender.decimal

```ceesafe
@neverPanics
public fn decimal(borrow mut this, n: u64) -> borrow mut ByteAppender
```

`n` in decimal: `number(n)` under the name lib/core's `TextWriter` gives it (ADR 0348).

### ByteAppender.signed

```ceesafe
@neverPanics
public fn signed(borrow mut this, n: i64) -> borrow mut ByteAppender
```

`n` in decimal with its sign.

### ByteAppender.hex

```ceesafe
@neverPanics
public fn hex(borrow mut this, value: u64, minWidth: u32, upper: bool) -> borrow mut ByteAppender
```

`value` in hexadecimal, at least `minWidth` digits, uppercase when `upper`, as `appendHex`.

### ByteAppender.padded

```ceesafe
public fn padded(
    borrow mut this,
    text: StringView,
    width: usize,
    align: TextAlign,
    fill: u32,
) -> borrow mut ByteAppender
```

`text` in a field `width` characters wide, filled with `fill` where `align` puts it, as `appendPadded`.

### ByteAppender.fixed

```ceesafe
@neverPanics
public fn fixed(borrow mut this, value: f64, digits: u32) -> borrow mut ByteAppender
```

`value` with `digits` digits after the point, rounded half to even, as `appendFixed`.

### ByteAppender.done

```ceesafe
@neverPanics
public fn done(borrow mut this) -> Result<void, AllocError>
```

Whether every step appended: `Err(AllocError.OutOfMemory)` if one could not allocate.

## enum FileKind

```ceesafe
public enum FileKind {
    File,
    Directory,
    SymbolicLink,
    Fifo,
    Socket,
    CharacterDevice,
    BlockDevice,
    Other,
}
```

What a path names (ADR 0299 §2.1). A symbolic link is told apart only by `File.linkStatus`.

## struct FileStatus

```ceesafe
public struct FileStatus {
    public kind: FileKind;
    public permissions: u32;
    public size: u64;
    public allocated: u64;
    public links: u64;
    public user: u32;
    public group: u32;
    public inode: u64;
    public device: u64;
    public specialDevice: u64;
    public blockSize: u32;
    public accessed: UnixTime;
    public modified: UnixTime;
    public changed: UnixTime;
    public created: UnixTime?;
}
```

`stat`'s answer (ADR 0299 §2.1).

## enum FileTime

```ceesafe
public enum FileTime {
    Keep,
    Now,
    At(UnixTime),
}
```

A time to set (ADR 0299 §2.2): left as it is, the current time, or a given one.

## struct PathOptions

```ceesafe
public struct PathOptions
```

How a path operation treats symbolic links on the way (ADR 0299 §2.4).

### PathOptions.of

```ceesafe
@neverPanics
public fn of() -> PathOptions
```

Links followed as the operation's own rules say.

### PathOptions.noSymbolicLinks

```ceesafe
@neverPanics
public fn noSymbolicLinks(this) -> PathOptions
```

No symbolic link anywhere in the path is followed: one on the way is `IoError.SymbolicLink`, and the last name
is acted on itself. `Unsupported` where the system cannot promise it, never a silent follow.

## struct OpenOptions

```ceesafe
public struct OpenOptions
```

How `File.openWith` opens (ADR 0299 §2.3): `OpenOptions.of().read()`, `.write().create(0o644).exclusive()`, ...

### OpenOptions.of

```ceesafe
@neverPanics
public fn of() -> OpenOptions
```

No access yet: add `read()`, `write()` or `append()`.

### OpenOptions.read

```ceesafe
@neverPanics
public fn read(this) -> OpenOptions
```

### OpenOptions.write

```ceesafe
@neverPanics
public fn write(this) -> OpenOptions
```

### OpenOptions.append

```ceesafe
@neverPanics
public fn append(this) -> OpenOptions
```

Each write goes to the file's end.

### OpenOptions.truncate

```ceesafe
@neverPanics
public fn truncate(this) -> OpenOptions
```

An existing file is emptied.

### OpenOptions.create

```ceesafe
@neverPanics
public fn create(this, mode: u32) -> OpenOptions
```

A missing file is made, with `mode` (less the process's umask).

### OpenOptions.exclusive

```ceesafe
@neverPanics
public fn exclusive(this) -> OpenOptions
```

With `create`: `AlreadyExists` when the file is there.

### OpenOptions.noFollow

```ceesafe
@neverPanics
public fn noFollow(this) -> OpenOptions
```

A symbolic link as the last name is refused (`IoError.SymbolicLink`).

### OpenOptions.noSymbolicLinks

```ceesafe
@neverPanics
public fn noSymbolicLinks(this) -> OpenOptions
```

A symbolic link anywhere in the path is refused (`IoError.SymbolicLink`); `Unsupported` where the system cannot.

### OpenOptions.directory

```ceesafe
@neverPanics
public fn directory(this) -> OpenOptions
```

Only a directory is opened.

## struct DirectoryEntry

```ceesafe
public struct DirectoryEntry {
    public name: OsString;
    public kind: FileKind;
    public inode: u64;
}
```

One entry of `Directory.entries` (ADR 0299 §2.5).

## struct VolumeStatus

```ceesafe
public struct VolumeStatus {
    public total: u64;
    public free: u64;
    public available: u64;
    public blockSize: u64;
    public fragmentSize: u64;
    public blocks: u64;
    public freeBlocks: u64;
    public availableBlocks: u64;
    public files: u64;
    public freeFiles: u64;
    public nameMax: u64;
}
```

`statvfs`'s answer (ADR 0299 §2.5), with `VolumeSpace`'s three in bytes.

## enum PathKind

```ceesafe
public enum PathKind {
    File,
    Directory,
    Other,
}
```

What is at a path (`File.kind`, type-system.md §26.8).

## struct ProcessOutput

```ceesafe
public struct ProcessOutput {
    public status: i32;
    public stdout: Vector<u8>;
    public stderr: Vector<u8>;
}
```

A finished program's exit status and what it wrote (`Process.capture`, type-system.md §26.7).

## enum ChildStream

```ceesafe
public enum ChildStream {
    Inherit,
    Null,
    Piped,
}
```

What one of a child's standard streams is (`ChildOptions`, ADR 0169).

## enum InheritedKind

```ceesafe
public enum InheritedKind {
    Listener,
    Datagrams,
    Memory,
}
```

What a place of a handover holds (type-system.md §26.18, ADR 0173).

## struct Handover

```ceesafe
@noncopy
public struct Handover {
    drop { … }
}
```

What a child is to have of its parent's: listeners, UDP sockets and shared memory, in the order they are listed
(type-system.md §26.18, ADR 0173).

```
var handover = Handover.create();
let socket = handover.listener(listener)?;       // place 0
let counters = handover.memory(shared)?;         // place 1
let child = Process.spawnWith(me.view(), arguments, ChildOptions.inherit(), handover)?;
```

Listing a thing gives the handover a hold of its own on it, which it lets go of when it is dropped: the parent
keeps what it listed, may drop it, and one handover serves every child that is to have the same things. What
is shared is the thing itself: both processes accept from the one socket and map the one memory, and closing
it in one does not close it in the other. The child has nothing else of its parent's but the three standard
streams. At most 16 places.

### Handover.create

```ceesafe
@neverPanics
public fn create() -> Handover
```

A handover of nothing.

### Handover.length

```ceesafe
@neverPanics
public fn length(borrow this) -> u32
```

How many places it has.

### Handover.listener

```ceesafe
@neverPanics
public fn listener(borrow mut this, listener: borrow AsyncTcpListener) -> Result<u32, IoError>
```

Lists a TCP listener: its place. `InvalidInput` past 16 places, or for a listener that has stopped accepting
(ADR 0297: its socket is closed).

### Handover.datagrams

```ceesafe
@neverPanics
public fn datagrams(borrow mut this, socket: borrow AsyncUdpSocket) -> Result<u32, IoError>
```

Lists a UDP socket: its place. `InvalidInput` past 16 places.

### Handover.memory

```ceesafe
@neverPanics
public fn memory(borrow mut this, memory: borrow SharedMemory) -> Result<u32, IoError>
```

Lists shared memory: its place. `InvalidInput` past 16 places.

## struct Inherited

```ceesafe
public struct Inherited
```

What this process was handed by the one that started it (type-system.md §26.18, ADR 0173): `Process.inherited()`.

```
var given = Process.inherited();
let listener = given.listener(0)?;      // the same socket as the parent's
let shared = given.memory(1)?;          // the same memory
```

Each place is taken once: asking again, for another kind, or past the end is `Err(IoError.NotFound)`. In a
program that was started with nothing handed over it is empty. A program this one starts is handed nothing of
it.

### Inherited.count

```ceesafe
@neverPanics
public fn count(borrow this) -> u32
```

How many places there are.

### Inherited.kind

```ceesafe
@neverPanics
public fn kind(borrow this, place: u32) -> InheritedKind?
```

What place `place` holds; null if it is past the end or was taken.
Safety: the runtime writes at most the 16 bytes of `kinds`.

### Inherited.listener

```ceesafe
@neverPanics
public fn listener(borrow mut this, place: u32) -> Result<AsyncTcpListener, IoError>
```

Takes the TCP listener at `place`.

### Inherited.datagrams

```ceesafe
@neverPanics
public fn datagrams(borrow mut this, place: u32) -> Result<AsyncUdpSocket, IoError>
```

Takes the UDP socket at `place`.

### Inherited.memory

```ceesafe
@neverPanics
public fn memory(borrow mut this, place: u32) -> Result<SharedMemory, IoError>
```

Takes the shared memory at `place`.

## struct ChildOptions

```ceesafe
public struct ChildOptions {
    public input: ChildStream;
    public output: ChildStream;
    public error: ChildStream;
}
```

How `Process.spawn`, `spawnWith` and `runWith` start a program, and `captureWith`'s environment (type-system.md
§26.16, ADRs 0169 and 0258): the child's three standard streams, and the changes to its environment.

```
var options = ChildOptions.quiet();
options.setEnvironment("HOME", home.view())?;
options.removeEnvironment("LANG")?;
let status = Process.runWith("sqlite3", arguments, options)?;
```

### ChildOptions.inherit

```ceesafe
@neverPanics
public fn inherit() -> ChildOptions
```

The parent's three streams.

### ChildOptions.quiet

```ceesafe
@neverPanics
public fn quiet() -> ChildOptions
```

No input and no output: the null device for all three.

### ChildOptions.streams

```ceesafe
@neverPanics
public fn streams(input: ChildStream, output: ChildStream, error: ChildStream) -> ChildOptions
```

The three streams, each its own, and the parent's environment (ADR 0258: a literal can no longer be written).

### ChildOptions.setEnvironment

```ceesafe
@neverPanics
public fn setEnvironment(borrow mut this, name: OsStringView, value: OsStringView) -> Result<void, AllocError>
```

The child has `name` with `value` (a literal or a `StringView` too), replacing what an earlier change or the
parent gave it. The name is checked when a child starts: empty, with `=` or a zero byte, it is `InvalidInput`.

### ChildOptions.removeEnvironment

```ceesafe
@neverPanics
public fn removeEnvironment(borrow mut this, name: OsStringView) -> Result<void, AllocError>
```

The child does not have `name`.

### ChildOptions.clearEnvironment

```ceesafe
@neverPanics
public fn clearEnvironment(borrow mut this)
```

The child starts with an empty environment: the changes made before are forgotten, and the ones made after are
its only variables.

## enum ChildExit

```ceesafe
public enum ChildExit {
    Status(i32),
    Signal(i32),
}
```

How a child process ended (ADR 0169).

## struct ChildProcess

```ceesafe
@noncopy
public struct ChildProcess {
    drop { … }
}
```

A program started by `Process.spawn` that runs beside this one: the parent's hold on it (type-system.md §26.16,
ADR 0169). Dropping it neither ends the child nor waits for it: a program that wants its children gone ends them.

### ChildProcess.takeInput

```ceesafe
@neverPanics
public fn takeInput(borrow mut this) -> ChildInput?
```

The child's standard input, when it is piped (ADR 0280): once; null after, or when it is not piped.

### ChildProcess.takeOutput

```ceesafe
@neverPanics
public fn takeOutput(borrow mut this) -> ChildOutput?
```

The child's standard output, when it is piped: once; null after, or when it is not piped.

### ChildProcess.takeErrors

```ceesafe
@neverPanics
public fn takeErrors(borrow mut this) -> ChildOutput?
```

The child's standard error, when it is piped: once; null after, or when it is not piped.

### ChildProcess.id

```ceesafe
@neverPanics
public fn id(borrow this) -> u64
```

The system's id of the process.

### ChildProcess.poll

```ceesafe
@neverPanics
public fn poll(borrow mut this) -> Result<ChildExit?, IoError>
```

How the child ended, if it has: at once, without waiting.
Safety: the handle is the one the runtime gave for this child, which this value alone holds.

### ChildProcess.wait

```ceesafe
@neverPanics
public fn wait(borrow mut this) -> Result<ChildExit, IoError>
```

Waits for the child to end, blocking the thread. In async code, `poll` on a timer (N0295).
Safety: as `poll`.

### ChildProcess.terminate

```ceesafe
@neverPanics
public fn terminate(borrow this) -> Result<void, IoError>
```

Asks the child to end: SIGTERM, which a `ProcessSignals` subscription in the child receives as `Terminate`; on
Windows, a console control event to its process group. Nothing, once its exit has been seen.
Safety: as `poll`; a child whose exit was seen is never signalled, so an id the system has given to another
process is not.

### ChildProcess.kill

```ceesafe
@neverPanics
public fn kill(borrow this) -> Result<void, IoError>
```

Ends the child at once: SIGKILL; `TerminateProcess`. Nothing, once its exit has been seen.
Safety: as `terminate`.

## struct ChildInput

```ceesafe
@noncopy
public struct ChildInput {
    drop { … }
}
```

A child's standard input, piped (type-system.md §26.16, ADR 0280): what is written here, the child reads.
Dropping it closes the pipe, and the child reads the end of its input. Writing waits while the pipe is full: async
code writes through `Async.blocking`.

### ChildInput.write

```ceesafe
@neverPanics(trusted)
public fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>
```

Writes all of `bytes`, waiting while the pipe is full. `BrokenPipe` once the child no longer reads (it closed
its input, or ended); no signal is raised.
Safety: the runtime reads at most the slice's length.

Never panics: each step takes at most the bytes it is given, so `at` is at most the length.

Implements `Writer`.

## struct ChildOutput

```ceesafe
@noncopy
public struct ChildOutput {
    drop { … }
}
```

A child's standard output or error, piped (type-system.md §26.16, ADR 0280): what the child writes, read here.
Reading waits for the child to write: async code reads through `Async.blocking`. Dropping it closes the pipe.

### ChildOutput.read

```ceesafe
@neverPanics
public fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>
```

What the child has written, as much as fits in `into`, waiting until there is some: how many bytes, 0 once the
child has closed the stream (or ended) and everything was read.
Safety: the runtime writes at most the slice's length.

Implements `Reader`.

## struct Environment

```ceesafe
public struct Environment
```

The environment the program started with (type-system.md §26.9).

### Environment.hostName

```ceesafe
@neverPanics
public fn hostName() -> Result<String, IoError>
```

The machine's host name (ADR 0347), as the system has it when called: uname(2)'s nodename on macOS, Linux and
the BSDs, the DNS host name (`GetComputerNameExW`) on Windows; Go's `os.Hostname`. A name that is not UTF-8 is
`InvalidInput`; on CosmoOS and in the interpreter it is `Unsupported`.
Safety: the runtime writes at most the buffer's 4096 bytes, during the call only.

### Environment.variable

```ceesafe
@neverPanics
public fn variable(name: StringView) -> StringView<static>?
```

The value of the variable `name` as static text, or null if it is not set or not valid UTF-8. The text is
static whatever `name`'s region (ADR 0367): it stays valid after the variable is set again or removed.
Safety: the runtime returns getenv's text, which it never frees or rewrites: a change of the environment
(`setVariable`, `removeVariable`) keeps every text it replaces (ADR 0367 §2.3). C code that calls setenv
breaks this, as it does in C.

### Environment.variableOs

```ceesafe
@neverPanics
public fn variableOs(name: OsStringView) -> OsStringView<static>?
```

The value of the variable `name` in the system's encoding (ADR 0257), or null if it is not set. On Windows
names compare without case.
Safety: as `variable`; on Windows the runtime's copy of the environment, made once and changed only by
`setVariable` and `removeVariable`, keeps every text for the process's life.

### Environment.setVariable

```ceesafe
@neverPanics
public fn setVariable(name: OsStringView, value: OsStringView) -> Result<void, IoError>
```

Sets the variable `name` to `value` for this process, and for the children it starts after (ADR 0367): what
`variable` and `variables` give from then on, and what C code that calls getenv sees. A name is 1 to 4,095
bytes with no `=` and no zero byte, a value has no zero byte: otherwise `InvalidInput`, and nothing changes.
`Unsupported` on CosmoOS and in the interpreter.

The text is kept for the process's life, as every view of the environment is static: each call keeps its
`name=value`, so a program that sets a variable in a loop holds each value it set. Set the environment at
start, before the threads that read it: the runtime makes each change whole, so a thread that reads the
environment meanwhile (CeeSafe's calls, and the C library's own, such as its time zone's) sees it before or
after, never torn; but C code that itself calls setenv or putenv on another thread is not covered (§2.4).
Safety: the runtime copies both texts, reading at most their lengths, and frees nothing a view may hold.

### Environment.removeVariable

```ceesafe
@neverPanics
public fn removeVariable(name: OsStringView) -> Result<void, IoError>
```

Removes the variable `name` from this process's environment, and from that of the children it starts after
(ADR 0367); nothing if it is not set. A name with `=` or a zero byte, or empty, is `InvalidInput`.
`Unsupported` on CosmoOS and in the interpreter. A view of its value that the program holds stays valid.
Safety: the runtime reads at most the name's length, and frees nothing a view may hold.

### Environment.variables

```ceesafe
@neverPanics
public fn variables() -> Result<EnvironmentVariables<static>, IoError>
```

The variables of the environment as text, as they are at the call (ADR 0367): an iterator of
`EnvironmentVariable`s, each name once, in the system's order. A variable whose name or value is not UTF-8 is
left out (`variablesOs` has it). `OutOfMemory` if the list cannot be made; `Unsupported` on CosmoOS and in the
interpreter.

```ceesafe
for (v in Environment.variables()?) {
    Console.writeLine($"{v.name}={v.value}");
}
```

### Environment.variablesOs

```ceesafe
@neverPanics
public fn variablesOs() -> Result<EnvironmentVariablesOs<static>, IoError>
```

The variables of the environment in the system's encoding (ADR 0257), as they are at the call: every one,
each name once, in the system's order. Otherwise as `variables`.

## struct EnvironmentVariable

```ceesafe
public struct EnvironmentVariable<region r> {
    public name: StringView<r>;
    public value: StringView<r>;
}
```

A variable of the environment as text (`Environment.variables()`, ADR 0367). The environment's are
`EnvironmentVariable<static>`: views of static text, which stay valid after the variable is set again or removed.

## struct EnvironmentVariableOs

```ceesafe
public struct EnvironmentVariableOs<region r> {
    public name: OsStringView<r>;
    public value: OsStringView<r>;
}
```

A variable of the environment in the system's encoding (`Environment.variablesOs()`, ADR 0367).

## struct EnvironmentVariables

```ceesafe
public struct EnvironmentVariables<region r>
```

The variables of the environment as text, as they were when listed (`Environment.variables()`, ADR 0367).

### EnvironmentVariables.next

```ceesafe
@neverPanics(trusted)
fn next(borrow mut this) -> EnvironmentVariable<r>?
```

The next variable whose name and value are UTF-8, or null after the last.
Never panics: `position` is below the length where it is read, and both texts are there where they are
unwrapped.

Implements `Iterator<EnvironmentVariable<r>>`.

## struct EnvironmentVariablesOs

```ceesafe
public struct EnvironmentVariablesOs<region r>
```

The variables of the environment in the system's encoding, as they were when listed
(`Environment.variablesOs()`, ADR 0367).

### EnvironmentVariablesOs.next

```ceesafe
@neverPanics(trusted)
fn next(borrow mut this) -> EnvironmentVariableOs<r>?
```

The next variable, or null after the last.
Never panics: `position` is below the length where it is read.

Implements `Iterator<EnvironmentVariableOs<r>>`.

## struct OpenFileLimit

```ceesafe
public struct OpenFileLimit {
    public current: u64;
    public maximum: u64;
}
```

The process's open-file limit (`ProcessLimits.openFiles`, ADR 0104). u64's maximum stands for "unlimited".

## struct ProcessLimits

```ceesafe
public struct ProcessLimits
```

Limits the system puts on the process (type-system.md §26.12, ADR 0104). Hosted only; the interpreter answers
`Unsupported`.

### ProcessLimits.openFiles

```ceesafe
@neverPanics
public fn openFiles() -> Result<OpenFileLimit, IoError>
```

The open-file limit: POSIX `getrlimit(RLIMIT_NOFILE)`. Windows' handles have no count limit: both are u64's
maximum there.
Safety: the runtime writes the two values during the call only.

### ProcessLimits.raiseOpenFiles

```ceesafe
@neverPanics
public fn raiseOpenFiles(to: u64) -> Result<u64, IoError>
```

Raises the soft open-file limit to `to`, at most the hard limit (and, on Apple systems, the kernel's
`kern.maxfilesperproc`, or `OPEN_MAX` where an older release refuses more), and returns the soft limit
afterwards. It never lowers it. A server calls it once at start: `ProcessLimits.raiseOpenFiles(u64.max)`.
Safety: the runtime writes the value during the call only.

## struct ProcessMemory

```ceesafe
public struct ProcessMemory
```

How the system backs the process's memory (type-system.md §26.25, ADR 0284). Hosted only; the interpreter answers
`Unsupported`.

### ProcessMemory.disableTransparentHugePages

```ceesafe
@neverPanics
public fn disableTransparentHugePages() -> Result<bool, IoError>
```

Opts the process out of transparent huge pages: Linux `prctl(PR_SET_THP_DISABLE, 1)`, which its threads
share and its children inherit. `true` once it is out; `false` where the system has no transparent huge pages
to opt out of (macOS, Windows, FreeBSD), which changes nothing. A server that keeps large, mostly untouched
allocations (pre-spawned task frames) calls it once at start: with THP `always`, khugepaged would otherwise
back them whole.
Safety: the runtime takes no argument and keeps nothing of the program's.

## enum ProcessSignal

```ceesafe
public enum ProcessSignal {
    Interrupt,
    Terminate,
    Hangup,
    User1,
    User2,
}
```

A request to the process from outside it (`ProcessSignals`, type-system.md §26.15, ADRs 0125, 0140 and 0326).

## struct ProcessSignals

```ceesafe
@noncopy
public struct ProcessSignals {
    drop { … }
}
```

The process's subscription to the requests to end it (type-system.md §26.15, ADR 0125). Before a program
subscribes, and after the subscription is dropped, such a request ends the process at once, as the system's
default does. While the subscription lives, each request is kept for the program instead: `poll` asks without
waiting, `wait` blocks a thread, and `waitAsync` parks a task (so `Async.race(server, signals.waitAsync())` is a
server's shutdown). There is one subscription for the process at a time; threads and tasks share it by
reference. Requests that arrive faster than they are taken are merged: up to eight are kept. `SIGHUP` is kept
as `Hangup` (ADR 0140), `SIGUSR1` and `SIGUSR2` as `User1` and `User2` (ADR 0326), and no other signal is touched.
Hosted only.

### ProcessSignals.subscribe

```ceesafe
public fn subscribe() -> Result<ProcessSignals, IoError>
```

Subscribes. `Err(IoError.AlreadyExists)` while another subscription lives, `Err(IoError.Unsupported)` where
the system has no such requests.
Safety: the runtime takes its own count of the channel, and gives it back when the subscription ends, which
is this value's drop.

### ProcessSignals.poll

```ceesafe
@neverPanics
public fn poll(borrow this) -> ProcessSignal?
```

The oldest request not yet taken, or `null` at once if there is none. It never waits, so async code may call
it.

### ProcessSignals.wait

```ceesafe
@neverPanics
public fn wait(borrow this) -> ProcessSignal
```

Waits for a request, blocking the thread. In async code use `waitAsync` (N0295).

### ProcessSignals.waitAsync

```ceesafe
@neverPanics
public async fn waitAsync(borrow this) -> Result<ProcessSignal, AsyncError>
```

Waits for a request, parking the task: other tasks run meanwhile. `Err(AsyncError.Cancelled)` if the task is
cancelled first; a request is then still there for the next call.

## struct TerminalSize

```ceesafe
public struct TerminalSize {
    public columns: u32;
    public rows: u32;
}
```

A terminal's size in character cells (`Console.terminalSize`, `RawTerminal.size`; type-system.md §26.35, ADR 0468).

## enum TerminalInput

```ceesafe
public enum TerminalInput {
    Bytes(usize),
    Resized(TerminalSize),
    Closed,
}
```

What a wait on a `RawTerminal` gives (type-system.md §26.35, ADR 0468).

## struct RawTerminal

```ceesafe
@noncopy
public struct RawTerminal {
    drop { … }
}
```

The terminal the program runs in, while keys come as they are typed (type-system.md §26.35, ADR 0468): unprinted,
without waiting for Enter, and Ctrl+C is the byte 3, not a request to end the process. What the program writes
reaches the terminal unchanged, so a line ends `\r\n`. One wait gives what was typed, a new size, or the end:
`poll` asks without waiting, `read` blocks a thread, `readTimeout` for a time at most, and `readAsync` parks a
task. There is one for the process at a time. Its drop puts the terminal back as it was; so do `Process.exit` and
a panic. A signal that ends the process does not: a program that may be ended by one subscribes with
`ProcessSignals` and drops this first. Nothing is written to the terminal: another screen, a hidden cursor and
the mouse are escape sequences the program writes, and takes back, itself. While it lives, `Console.read` and
`Console.readLine` are not for the same bytes. Hosted only.

### RawTerminal.open

```ceesafe
public fn open() -> Result<RawTerminal, IoError>
```

Makes the terminal raw. `Err(IoError.Unsupported)` when standard input is no terminal, or where there are no
terminals; `Err(IoError.AlreadyExists)` while another `RawTerminal` lives.
Safety: the runtime takes its own count of the channel, and gives it back when the terminal is closed, which
is this value's drop.

### RawTerminal.size

```ceesafe
@neverPanics
public fn size(borrow this) -> TerminalSize
```

The terminal's size now: standard output's terminal, or standard input's when output is redirected. 80 by 24
for a terminal that tells none.

### RawTerminal.poll

```ceesafe
public fn poll(borrow mut this, into: SliceMut<u8>) -> TerminalInput?
```

What is there, or `null` at once if nothing is. It never waits, so async code may call it; it does not flush
standard output.

### RawTerminal.read

```ceesafe
public fn read(borrow mut this, into: SliceMut<u8>) -> TerminalInput
```

Waits for bytes, a new size or the end, blocking the thread; standard output is flushed first, so that what
was drawn is seen. In async code use `readAsync` (N0295).

### RawTerminal.readTimeout

```ceesafe
public fn readTimeout(borrow mut this, into: SliceMut<u8>, ms: u64) -> TerminalInput?
```

As `read`, waiting `ms` milliseconds at most: `null` if nothing came in that time.

### RawTerminal.readAsync

```ceesafe
public async fn readAsync(borrow mut this, into: SliceMut<u8>) -> Result<TerminalInput, AsyncError>
```

Waits as `read`, parking the task: other tasks run meanwhile. `Err(AsyncError.Cancelled)` if the task is
cancelled, at once and also when input waits; what was typed is then still there for the next wait. It does
not flush standard output.

## struct ChildTerminal

```ceesafe
@noncopy
public struct ChildTerminal {
    drop { … }
}
```

A program that runs in a terminal of its own, and that terminal's other end (type-system.md §26.36, ADR 0470):
what a terminal window, a multiplexer or an SSH server holds for each shell. The program's three streams are the
terminal, so it sees what it would in a window: `Console.isTerminal` is true there, it is given a size and told of
a new one, and what is typed is echoed, made into lines, and Ctrl+C is a signal, until the program sets the
terminal otherwise (as `RawTerminal` does). `write` types; the four reads give what the program prints, as the
terminal sends it: a line ends `\r\n`, and colours and the cursor are escape sequences. `poll` asks without
waiting, `read` blocks a thread, `readTimeout` for a time at most, and `readAsync` parks a task.

The program's end and the terminal's are two things. `exited` and `wait` tell how the program ended. The reads
give 0 once the terminal has ended and all it printed was read: on Unix that is when every process that had the
terminal has closed it, which a program the first one left behind may do later; on Windows, when the program has
ended.

A program with many terminals gives each the same channel with `notify`, and waits there.

Dropping it hangs up, as closing a window does, and closes the terminal; it does not wait for the program to end.
Hosted only: `Err(IoError.Unsupported)` from `spawn` on Android, iOS and CosmoOS, on a Windows before 10 1809,
and under `ceesafec run --interp`.

### ChildTerminal.spawn

```ceesafe
public fn spawn(
    program: OsStringView,
    arguments: borrow Vector<StringView>,
    options: borrow ChildOptions,
    size: TerminalSize,
) -> Result<ChildTerminal, IoError>
```

Starts `program`, found on `PATH` as `Process.spawn` finds it, with `arguments`, in a new terminal of `size`
(each side from 1 to 32767 cells). The terminal is the program's standard input, output and error, and on
Unix the program leads a session of its own whose controlling terminal it is, with every signal as a new
process has it. Its environment is this process's with the changes of `options`; the streams of `options`
are not used, and a `TERM` is the caller's to set. `Err(IoError.NotFound)` when there is no such program.

### ChildTerminal.spawnOs

```ceesafe
public fn spawnOs(
    program: OsStringView,
    arguments: borrow Vector<OsStringView>,
    options: borrow ChildOptions,
    size: TerminalSize,
) -> Result<ChildTerminal, IoError>
```

`spawn` with arguments that are OS strings.

### ChildTerminal.id

```ceesafe
@neverPanics
public fn id(borrow this) -> u64
```

The system's id of the program's process.

### ChildTerminal.write

```ceesafe
@neverPanics(trusted)
public fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>
```

Types `bytes`: the program reads them as keys, through the terminal. Enter is `\r`; Ctrl+C is the byte 3, which
the terminal makes a signal to the programs in front. It waits while the terminal's input is full: async
code calls it through `Async.blocking`. What is typed to a terminal that nothing has any more is lost, or an
`Err`, as the system has it.
Safety: the runtime reads at most the slice's length.

Never panics: each step takes at most the bytes it is given, so `at` is at most the length.

### ChildTerminal.poll

```ceesafe
public fn poll(borrow mut this, into: SliceMut<u8>) -> usize?
```

What the program printed and nobody read yet, as much as `into` has room for: how many bytes, 0 once the
terminal has ended, or `null` at once if there is nothing now. It never waits, so async code may call it.

### ChildTerminal.read

```ceesafe
public fn read(borrow mut this, into: SliceMut<u8>) -> usize
```

Waits until the program has printed something, blocking the thread: how many bytes were written to the start
of `into`, or 0 once the terminal has ended. In async code use `readAsync` (N0295).

### ChildTerminal.readTimeout

```ceesafe
public fn readTimeout(borrow mut this, into: SliceMut<u8>, ms: u64) -> usize?
```

As `read`, waiting `ms` milliseconds at most: `null` if nothing came in that time.

### ChildTerminal.readAsync

```ceesafe
public async fn readAsync(borrow mut this, into: SliceMut<u8>) -> Result<usize, AsyncError>
```

Waits as `read`, parking the task: other tasks run meanwhile. `Err(AsyncError.Cancelled)` if the task is
cancelled, at once and also when output waits; what the program printed is then still there for the next
read.

### ChildTerminal.resize

```ceesafe
@neverPanics
public fn resize(borrow mut this, size: TerminalSize) -> Result<void, IoError>
```

Gives the terminal a new size (each side from 1 to 32767 cells). The programs in front are told: SIGWINCH on
Unix, which a `RawTerminal` there gives as `TerminalInput.Resized`.
Safety: the runtime gives the terminal this value holds a size.

### ChildTerminal.size

```ceesafe
@neverPanics
public fn size(borrow this) -> TerminalSize
```

The size the terminal was last given, by `spawn` or `resize`.

### ChildTerminal.exited

```ceesafe
@neverPanics
public fn exited(borrow mut this) -> Result<ChildExit?, IoError>
```

How the program ended, if it has: at once, without waiting.
Safety: the handle is the one the runtime gave for this child, which this value alone holds.

### ChildTerminal.wait

```ceesafe
@neverPanics
public fn wait(borrow mut this) -> Result<ChildExit, IoError>
```

Waits for the program to end, blocking the thread. In async code, `exited` after `readAsync` gave 0, or on a
timer (N0295). A program that prints more than the terminal holds waits to be read, and does not end before.
Safety: as `exited`.

### ChildTerminal.hangUp

```ceesafe
@neverPanics
public fn hangUp(borrow this) -> Result<void, IoError>
```

Hangs up, as closing a terminal's window does. Unix: SIGHUP to the program's process group and to the group
in front of the terminal, which a program may catch or ignore; the terminal stays, and what they still
print can be read. Windows: the console is closed, which tells what is attached to it to end, and ends the
terminal.
Safety: the runtime signals only the groups of the terminal this value holds.

### ChildTerminal.kill

```ceesafe
@neverPanics
public fn kill(borrow this) -> Result<void, IoError>
```

Ends the program at once, and on Unix the group in front of the terminal with it: SIGKILL;
`TerminateProcess`, and the console is closed.
Safety: as `hangUp`.

### ChildTerminal.notify

```ceesafe
@neverPanics
public fn notify(borrow mut this, notices: borrow Channel<u64>, tag: u64)
```

Has `tag` sent to `notices`: once now, then whenever the program has printed something after a read found
nothing, and when the terminal has ended. So a program with many terminals gives them one channel and a tag
each, waits with the channel's `recv`, `recvTimeout` or `recvAsync`, and on a tag calls that terminal's
`poll` until it gives `null` (or 0, the end). Other things the program waits for can send into the same
channel. The runtime's thread waits while the channel is full, and the terminal's output with it: a channel
with room for two notices of each terminal never makes one wait. A second call names another channel or tag
from then on.
Safety: the runtime takes its own count of the channel, and gives it back when another is named or the
terminal is closed.

## struct VolumeSpace

```ceesafe
public struct VolumeSpace {
    public total: u64;
    public free: u64;
    public available: u64;
}
```

Directories (type-system.md §26.10).
A volume's bytes (`Directory.space`, ADR 0077).

## struct Directory

```ceesafe
public struct Directory
```

### Directory.createWith

```ceesafe
@neverPanics
public fn createWith(path: OsStringView, mode: u32) -> Result<void, IoError>
```

One directory made with `mode` (less the umask) (ADR 0299 §2.5); `AlreadyExists` if something is there.
Safety: the runtime reads the path's bytes during the call only.

### Directory.createWithOptions

```ceesafe
@neverPanics
public fn createWithOptions(path: OsStringView, mode: u32, options: PathOptions) -> Result<void, IoError>
```

`createWith`, refusing symbolic links on the way with `noSymbolicLinks` (ADR 0299 §2.4).
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### Directory.removeWith

```ceesafe
@neverPanics
public fn removeWith(path: OsStringView, options: PathOptions) -> Result<void, IoError>
```

`Directory.remove`, refusing symbolic links on the way (ADR 0299 §2.4).
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### Directory.entries

```ceesafe
public fn entries(path: OsStringView) -> Result<Vector<DirectoryEntry>, IoError>
```

The directory's entries, `.` and `..` left out, with their kinds and inodes (ADR 0299 §2.5).

### Directory.entriesWith

```ceesafe
public fn entriesWith(path: OsStringView, options: PathOptions) -> Result<Vector<DirectoryEntry>, IoError>
```

`entries`, refusing symbolic links on the way, the directory itself included (ADR 0299 §2.4).
Safety: the runtime writes at most the vector's length and says the length it needs.

### Directory.volume

```ceesafe
public fn volume(path: OsStringView) -> Result<VolumeStatus, IoError>
```

The volume holding `path` (`statvfs`, ADR 0299 §2.5).
Safety: the runtime reads the path's bytes and writes the 64 bytes of the buffer during the call only.

### Directory.create

```ceesafe
@neverPanics
public fn create(path: OsStringView) -> Result<void, IoError>
```

Makes one directory; `AlreadyExists` if something is there already.
Safety: the runtime reads the path's bytes during the call only.

### Directory.remove

```ceesafe
@neverPanics
public fn remove(path: OsStringView) -> Result<void, IoError>
```

Removes an empty directory.
Safety: the runtime reads the path's bytes during the call only.

### Directory.space

```ceesafe
@neverPanics
public fn space(path: OsStringView) -> Result<VolumeSpace, IoError>
```

The bytes of the volume that holds `path` (ADR 0077): `total`, `free`, and `available` to this process, which
is at most `free` where the system keeps a reserve for its administrator. POSIX `statvfs`; Windows
`GetDiskFreeSpaceExA`. A storage engine stops writing before `available` runs out. The interpreter answers
`Unsupported`.
Safety: the runtime reads the path's bytes and writes the three values during the call only.

### Directory.sync

```ceesafe
@neverPanics
public fn sync(path: OsStringView) -> Result<void, IoError>
```

Makes the directory's entries durable: the files created, renamed or removed in it survive a power cut once
this returns (ADR 0075 §2.1). POSIX: `fsync` of the directory, `F_FULLFSYNC` on Apple systems. Windows journals
directory entries and cannot flush a directory: there it checks the path is a directory and does nothing else.
Safety: the runtime reads the path's bytes during the call only.

### Directory.list

```ceesafe
@neverPanics
public fn list(path: OsStringView) -> Result<Vector<String>, IoError>
```

The names in a directory, without `.` and `..`, sorted by byte value so programs stay deterministic. A name
that is not valid UTF-8 is `InvalidInput`: skipping it could make a program miss a file without a word.
Safety: the listing is closed on every path out (`defer`), and each name is copied before the next call
reuses the runtime's buffer.

### Directory.listOs

```ceesafe
@neverPanics
public fn listOs(path: OsStringView) -> Result<Vector<OsString>, IoError>
```

The names in a directory, as `list` gives them, in the system's encoding (ADR 0257): none is refused.
Safety: the listing is closed on every path out (`defer`), and each name is copied before the next call
reuses the runtime's buffer.

### Directory.temporary

```ceesafe
@neverPanics
public fn temporary() -> Result<String, IoError>
```

A new, empty directory that only this user can enter, under the platform's temporary directory. The caller
removes it.
Safety: the runtime writes at most the buffer's length.

### Directory.appData

```ceesafe
@neverPanics
public fn appData(name: OsStringView) -> Result<String, IoError>
```

The folder for this app's own data, kept from one run to the next, made if it is missing (ADR 0159). `name` is
the app's folder name: `InvalidInput` when it is empty, holds a separator, or is "." or "..". macOS and iOS:
`Library/Application Support/<name>` in the user's home (on iOS, the app's container); Windows:
`%APPDATA%\<name>`; Android: `<name>` in the app's files folder; elsewhere `$XDG_DATA_HOME/<name>`, or
`~/.local/share/<name>`. A phone's system may empty `Directory.temporary()`'s folder; this one it keeps.
Safety: the runtime reads the name's bytes during the call only, and writes at most the buffer's length.

### Directory.current

```ceesafe
@neverPanics
public fn current() -> Result<String, IoError>
```

The working directory.
Safety: the runtime writes at most the buffer's length.

### Directory.currentOs

```ceesafe
@neverPanics
public fn currentOs() -> Result<OsString, IoError>
```

The working directory, in the system's encoding (ADR 0257).
Safety: the runtime writes at most the buffer's length.

## struct HostServices

```ceesafe
public struct HostServices
```

The functions behind `Process.capture` and `File.kind`.

### HostServices.capture

```ceesafe
@neverPanics
public fn capture(
    program: OsStringView,
    arguments: borrow Vector<StringView>,
    input: Slice<u8>?,
) -> Result<ProcessOutput, IoError>
```

`Process.capture(program, arguments, input)` (type-system.md §26.7): runs `program`, found on `PATH`, with
`arguments`, `input` as its standard input (empty if null), and returns its exit status and what it wrote to
standard output and standard error. The streams go through files in a private temporary directory, removed
before this returns, so a program that writes much to both cannot block (ADR 0028).

### HostServices.captureOs

```ceesafe
@neverPanics
public fn captureOs(
    program: OsStringView,
    arguments: borrow Vector<OsStringView>,
    input: Slice<u8>?,
) -> Result<ProcessOutput, IoError>
```

`Process.capture` with arguments that are OS strings (ADR 0258 §2.4).

### HostServices.captureWith

```ceesafe
@neverPanics
public fn captureWith(
    program: OsStringView,
    arguments: borrow Vector<StringView>,
    input: Slice<u8>?,
    options: borrow ChildOptions,
) -> Result<ProcessOutput, IoError>
```

`Process.captureWith(program, arguments, input, options)` (ADR 0258): `capture`, the child having the
environment `options` gives. The streams are capture's own: the options' are not used.

### HostServices.captureWithOs

```ceesafe
@neverPanics
public fn captureWithOs(
    program: OsStringView,
    arguments: borrow Vector<OsStringView>,
    input: Slice<u8>?,
    options: borrow ChildOptions,
) -> Result<ProcessOutput, IoError>
```

`Process.captureWith` with arguments that are OS strings.

### HostServices.runWith

```ceesafe
@neverPanics
public fn runWith(
    program: OsStringView,
    arguments: borrow Vector<StringView>,
    options: borrow ChildOptions,
) -> Result<i32, IoError>
```

`Process.runWith(program, arguments, options)` (ADR 0258): `Process.run` with the options' streams and
environment. It waits, and returns the exit status, or 128 plus the signal that ended the child.

### HostServices.runWithOs

```ceesafe
@neverPanics
public fn runWithOs(
    program: OsStringView,
    arguments: borrow Vector<OsStringView>,
    options: borrow ChildOptions,
) -> Result<i32, IoError>
```

`Process.runWith` with arguments that are OS strings.

### HostServices.spawn

```ceesafe
@neverPanics
public fn spawn(
    program: OsStringView,
    arguments: borrow Vector<StringView>,
    options: borrow ChildOptions,
) -> Result<ChildProcess, IoError>
```

`Process.spawn(program, arguments, options)` (type-system.md §26.16, ADR 0169): starts `program`, found on
`PATH`, with `arguments`, and returns: the child runs beside this program, with its working directory, the
environment and the streams `options` gives.

### HostServices.spawnOs

```ceesafe
@neverPanics
public fn spawnOs(
    program: OsStringView,
    arguments: borrow Vector<OsStringView>,
    options: borrow ChildOptions,
) -> Result<ChildProcess, IoError>
```

`Process.spawn` with arguments that are OS strings (ADR 0258 §2.4).

### HostServices.spawnWith

```ceesafe
@neverPanics
public fn spawnWith(
    program: OsStringView,
    arguments: borrow Vector<StringView>,
    options: borrow ChildOptions,
    handover: borrow Handover,
) -> Result<ChildProcess, IoError>
```

`Process.spawnWith(program, arguments, options, handover)` (type-system.md §26.18, ADR 0173): `spawn`, and
the child has what `handover` lists, which `Process.inherited()` gives it.

### HostServices.spawnWithOs

```ceesafe
@neverPanics
public fn spawnWithOs(
    program: OsStringView,
    arguments: borrow Vector<OsStringView>,
    options: borrow ChildOptions,
    handover: borrow Handover,
) -> Result<ChildProcess, IoError>
```

`Process.spawnWith` with arguments that are OS strings.

### HostServices.inherited

```ceesafe
@neverPanics
public fn inherited() -> Inherited
```

`Process.inherited()` (type-system.md §26.18, ADR 0173): what this process was handed.
Safety: the runtime writes at most the 16 bytes of `kinds`.

### HostServices.id

```ceesafe
@neverPanics
public fn id() -> u64
```

`Process.id()` (ADR 0169): the system's id of this process.
Safety: the runtime only asks the system.

### HostServices.executable

```ceesafe
@neverPanics
public fn executable() -> Result<String, IoError>
```

`Process.executable()` (ADR 0169): the path of the running program, to start it again.
Safety: the runtime writes at most the buffer's 4096 bytes.

### HostServices.executableOs

```ceesafe
@neverPanics
public fn executableOs() -> Result<OsString, IoError>
```

`Process.executableOs()` (ADR 0257): `executable`, in the system's encoding.
Safety: as `executable`.

### HostServices.argumentOs

```ceesafe
@neverPanics
public fn argumentOs(index: usize) -> OsStringView<static>?
```

`Process.argumentOs(i)` (ADR 0257): argument `i` in the system's encoding, or null past the end.
Safety: the runtime gives a view of the argument it keeps for the process's life, never changed.

### HostServices.kind

```ceesafe
@neverPanics
public fn kind(path: OsStringView) -> Result<PathKind?, IoError>
```

`File.kind(path)` (type-system.md §26.8): what is at `path`, following symbolic links, or null if nothing is.
Safety: the runtime reads the path's bytes during the call only.

### HostServices.flush

```ceesafe
@neverPanics
public fn flush()
```

`Console.flush()` (ADR 0077): writes what standard output holds buffered, so it survives the process being
killed. Standard error is never buffered.
Safety: the runtime only flushes the C library's standard output.

### HostServices.input

```ceesafe
@neverPanics
public fn input() -> StandardInput
```

`Console.input()` (ADR 0349 §2.3): standard input as a `Reader`.

### HostServices.output

```ceesafe
@neverPanics
public fn output() -> StandardOutput
```

`Console.output()` (ADR 0349 §2.3): standard output as a `Writer`, in order with `Console.write`.

### HostServices.error

```ceesafe
@neverPanics
public fn error() -> StandardError
```

`Console.error()` (ADR 0349 §2.3): standard error as a `Writer`, in order with `Console.writeError`.

### HostServices.writeErrorBytes

```ceesafe
@neverPanics
public fn writeErrorBytes(bytes: Slice<u8>)
```

Writes `bytes` to standard error as they are, after flushing standard output, as `Console.writeError` does.
Safety: the runtime reads at most the slice's length, during the call only.

### HostServices.isTerminal

```ceesafe
@neverPanics
public fn isTerminal(stream: ConsoleStream) -> bool
```

`Console.isTerminal(stream)` (ADR 0221 §2.3): whether the standard stream is a terminal a person types at or
reads (`isatty`; on Windows a console, by `GetConsoleMode`, so `NUL` is not one). A pipe, a file or a closed
stream is `false`.
Safety: the runtime only asks the system.

### HostServices.terminalSize

```ceesafe
@neverPanics
public fn terminalSize(stream: ConsoleStream) -> TerminalSize?
```

`Console.terminalSize(stream)` (ADR 0468 §2.1): the columns and rows of the terminal the standard stream is,
or `null` when the stream is no terminal or the terminal tells no size (0 by 0, as some pseudo-terminals
give). It changes nothing. On Windows it is the console's window, not its buffer.
Safety: the runtime only asks the system.

### HostServices.readLine

```ceesafe
@neverPanics(trusted)
public fn readLine(line: borrow mut String) -> Result<bool, IoError>
```

`Console.readLine(mut line)` (ADR 0106): reads the next line of standard input into `line`, replacing what it
held, without the line's ending (`\n`, or `\r\n`). `Ok(true)` with a line, which may be empty; `Ok(false)` at
the end of the input, with `line` empty. The input's last line needs no ending. Standard output is flushed
before the program waits for input, so a prompt is seen first.
Errors, each with `line` empty: `InvalidInput` for a line that is not UTF-8 (the line is consumed, and the
next call reads the one after it), `OutOfMemory`, or the read's error.
Standard input is read a block at a time; `Console.read` takes what a `readLine` left of its block first, so
the two can be mixed.
Safety: the runtime writes at most the chunk's length, during the call only.

Never panics: the runtime gives at most the 4,096 bytes it is asked for, and `count` is not 0 where the last one
is read.

### HostServices.modified

```ceesafe
@neverPanics
public fn modified(path: OsStringView) -> Result<UnixTime, IoError>
```

`File.modified(path)` (ADR 0077): when the file or directory at `path` was last modified, as a `UnixTime`
(`stat`'s `st_mtime`, with nanoseconds where the system keeps them). The interpreter answers `Unsupported`.
Safety: the runtime reads the path's bytes and writes the two values during the call only.

### HostServices.setPermissions

```ceesafe
@neverPanics
public fn setPermissions(path: OsStringView, mode: u32) -> Result<void, IoError>
```

`File.setPermissions(path, mode)` (ADR 0077): POSIX `chmod`, the low 12 bits of `mode` (`0o640`: the owner
reads and writes, the group reads). Windows has only a read-only attribute, set when the owner may not write.
A file created by `File.createNew` and given its permissions before anything is written to it never holds data
others could read. The interpreter answers `Unsupported`.
Safety: the runtime reads the path's bytes during the call only.

### HostServices.rename

```ceesafe
@neverPanics
public fn rename(from: OsStringView, to: OsStringView) -> Result<void, IoError>
```

`File.rename(from, to)` (ADR 0075 §2.1): gives the file at `from` the name `to`, atomically replacing a file
there (POSIX `rename`; Windows `MoveFileExW` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`). The new
name is durable once its directory is synced (`Directory.sync`).
Safety: the runtime reads both paths' bytes during the call only.

### HostServices.link

```ceesafe
@neverPanics
public fn link(existing: StringView, new: StringView) -> Result<void, IoError>
```

`File.link(existing, new)` (ADR 0255): makes `new` a second name of the file `existing` names, a hard link
(POSIX `link`; Windows `CreateHardLinkW`): both names open the same file, and removing one leaves the other.
`new` is never replaced: `AlreadyExists` if it exists. `NotFound` if `existing` or a directory of either path
is missing, `IsDirectory` if `existing` is a directory, `Unsupported` where the file system has no hard links,
`Other` across volumes or past the file's limit of links. The new name is durable once its directory is synced
(`Directory.sync`).
Safety: the runtime reads both paths' bytes during the call only.

### HostServices.clone

```ceesafe
@neverPanics
public fn clone(from: StringView, to: StringView) -> Result<void, IoError>
```

`File.clone(from, to)` (ADR 0303): `to` becomes a copy-on-write clone of the regular file `from`, at once and
sharing its blocks until either changes (macOS `clonefile` on APFS; Linux `ioctl(FICLONE)` on btrfs, XFS,
bcachefs). `AlreadyExists` if `to` exists; `InvalidInput` if `from` is not a regular file (a symbolic link is
not followed); `Unsupported` where the file system cannot clone, or `to` is on another volume, with nothing
left at `to`. The clone has `from`'s permissions. Windows: `Unsupported` for now.
Safety: the runtime reads both paths' bytes during the call only.

### HostServices.copy

```ceesafe
@neverPanics
public fn copy(from: StringView, to: StringView) -> Result<u64, IoError>
```

`File.copy(from, to)` (ADR 0303): `to` gets the bytes of the regular file `from`: a clone where the file system
can, else copied in the kernel (`fcopyfile`, `copy_file_range`), else read and written; the bytes copied (the
file's length). `to` must not exist (`AlreadyExists`); its permissions are a created file's; on failure nothing
is left at `to`. Windows: `Unsupported` for now. CosmoOS: read and written, holes as zeros (ADR 0437).
Safety: the runtime reads both paths' bytes and writes the count during the call only.

### HostServices.status

```ceesafe
@neverPanics
public fn status(path: OsStringView) -> Result<FileStatus, IoError>
```

`File.status(path)` (ADR 0299 §2.1): the file's status, symbolic links followed (`stat`).
Safety: the runtime reads the path's bytes and writes the 136 bytes of the buffer during the call only.

### HostServices.linkStatus

```ceesafe
@neverPanics
public fn linkStatus(path: OsStringView) -> Result<FileStatus, IoError>
```

`File.linkStatus(path)` (ADR 0299 §2.1): a symbolic link's own status, not its target's (`lstat`).

### HostServices.statusWith

```ceesafe
@neverPanics
public fn statusWith(path: OsStringView, options: PathOptions) -> Result<FileStatus, IoError>
```

`File.statusWith(path, options)`: with `noSymbolicLinks`, no link anywhere is followed, the last name
included: a link there is `SymbolicLink` (ADR 0299 §2.4).

### HostServices.linkStatusWith

```ceesafe
@neverPanics
public fn linkStatusWith(path: OsStringView, options: PathOptions) -> Result<FileStatus, IoError>
```

`File.linkStatusWith(path, options)`: `linkStatus`, refusing links on the way with `noSymbolicLinks`.

### HostServices.createSymbolicLink

```ceesafe
@neverPanics
public fn createSymbolicLink(target: OsStringView, path: OsStringView) -> Result<void, IoError>
```

`File.createSymbolicLink(target, path)` (ADR 0299 §2.2): `path` becomes a link to `target`, kept as given.
Safety: the runtime reads both texts' bytes during the call only.

### HostServices.createSymbolicLinkWith

```ceesafe
@neverPanics
public fn createSymbolicLinkWith(
    target: OsStringView,
    path: OsStringView,
    options: PathOptions,
) -> Result<void, IoError>
```

`File.createSymbolicLinkWith(target, path, options)`.
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### HostServices.readSymbolicLink

```ceesafe
@neverPanics
public fn readSymbolicLink(path: OsStringView) -> Result<OsString, IoError>
```

`File.readSymbolicLink(path)` (ADR 0299 §2.2): where the link points, its bytes as stored.

### HostServices.readSymbolicLinkWith

```ceesafe
@neverPanics
public fn readSymbolicLinkWith(path: OsStringView, options: PathOptions) -> Result<OsString, IoError>
```

`File.readSymbolicLinkWith(path, options)`.
Safety: the runtime writes at most the vector's length and says the length it needs.

### HostServices.setOwner

```ceesafe
@neverPanics
public fn setOwner(path: OsStringView, user: u32?, group: u32?, follow: bool) -> Result<void, IoError>
```

`File.setOwner(path, user, group, follow)` (ADR 0299 §2.2): null leaves that one as it is; `follow` false
changes a link itself (`lchown`). The system decides who may (`PermissionDenied`).

### HostServices.setOwnerWith

```ceesafe
@neverPanics
public fn setOwnerWith(
    path: OsStringView,
    user: u32?,
    group: u32?,
    options: PathOptions,
) -> Result<void, IoError>
```

`File.setOwnerWith(path, user, group, options)`: a link as the last name is changed itself.

### HostServices.setTimes

```ceesafe
@neverPanics
public fn setTimes(
    path: OsStringView,
    accessed: FileTime,
    modified: FileTime,
    follow: bool,
) -> Result<void, IoError>
```

`File.setTimes(path, accessed, modified, follow)` (ADR 0299 §2.2, `utimensat`).
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### HostServices.setTimesWith

```ceesafe
@neverPanics
public fn setTimesWith(
    path: OsStringView,
    accessed: FileTime,
    modified: FileTime,
    options: PathOptions,
) -> Result<void, IoError>
```

`File.setTimesWith(path, accessed, modified, options)`: a link as the last name is changed itself.

### HostServices.setLinkPermissions

```ceesafe
@neverPanics
public fn setLinkPermissions(path: OsStringView, mode: u32) -> Result<void, IoError>
```

`File.setLinkPermissions(path, mode)` (ADR 0299 §2.2): a link's own mode (`fchmodat(AT_SYMLINK_NOFOLLOW)`);
Linux changes none: `Unsupported` for a link there.

### HostServices.setLinkPermissionsWith

```ceesafe
@neverPanics
public fn setLinkPermissionsWith(path: OsStringView, mode: u32, options: PathOptions) -> Result<void, IoError>
```

`File.setLinkPermissionsWith(path, mode, options)`.
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### HostServices.removeWith

```ceesafe
@neverPanics
public fn removeWith(path: OsStringView, options: PathOptions) -> Result<void, IoError>
```

`File.removeWith(path, options)` (ADR 0299 §2.4): `File.remove`, refusing links on the way.
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### HostServices.renameWith

```ceesafe
@neverPanics
public fn renameWith(from: OsStringView, to: OsStringView, options: PathOptions) -> Result<void, IoError>
```

`File.renameWith(from, to, options)` (ADR 0299 §2.4): `File.rename`, refusing links on the way.
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### HostServices.linkWith

```ceesafe
@neverPanics
public fn linkWith(existing: OsStringView, new: OsStringView, options: PathOptions) -> Result<void, IoError>
```

`File.linkWith(existing, new, options)` (ADR 0299 §2.4): `File.link`, refusing links on the way; a link named
`existing` is linked itself.
Safety: the runtime reads the paths' bytes (or the file's descriptor) during the call only, and writes at
most the buffers' lengths.

### HostServices.openWith

```ceesafe
@neverPanics
public fn openWith(path: OsStringView, options: OpenOptions) -> Result<File, IoError>
```

`File.openWith(path, options)` (ADR 0299 §2.3).

## struct FileMetadata

```ceesafe
public struct FileMetadata
```

An open file's metadata (ADR 0078 §3), read from the file (`fstat`), not its path: it describes the file that is
read, even if another has been renamed into its place since it was opened. `f.modified()` and `f.kind()` are the
checker's names for FileMetadata.modified(f) and FileMetadata.kind(f).

### FileMetadata.modified

```ceesafe
@neverPanics
public fn modified(file: borrow File) -> Result<UnixTime, IoError>
```

`f.modified()`: when the open file was last modified, with nanoseconds where the system keeps them. The
interpreter answers `Unsupported`, as for `File.modified(path)`.
Safety: the runtime reads the file's descriptor and writes the two values during the call only.

### FileMetadata.kind

```ceesafe
@neverPanics
public fn kind(file: borrow File) -> Result<PathKind, IoError>
```

`f.kind()`: what the open file is. A directory opened for reading is `Directory`; a device, FIFO or socket is
`Other`.
Safety: the runtime reads the file's descriptor during the call only.

### FileMetadata.status

```ceesafe
@neverPanics
public fn status(file: borrow File) -> Result<FileStatus, IoError>
```

`f.status()` (ADR 0299 §2.1): the open file's status (`fstat`).
Safety: the runtime reads the file's descriptor and writes the 136 bytes of the buffer during the call only.

### FileMetadata.setTimes

```ceesafe
@neverPanics
public fn setTimes(file: borrow File, accessed: FileTime, modified: FileTime) -> Result<void, IoError>
```

`f.setTimes(accessed, modified)` (ADR 0299 §2.2, `futimens`).
Safety: the runtime reads the file's descriptor during the call only.

## enum FileLock

```ceesafe
public enum FileLock {
    Shared,
    Exclusive,
}
```

The kind of an advisory lock on bytes of a file (ADR 0220).

## struct FileLocks

```ceesafe
public struct FileLocks
```

Advisory locks on byte ranges of an open file (ADR 0220): POSIX `fcntl` record locks, the ones SQLite and other
programs take, owned by the open `File` where the system has open-file-description locks (Linux, macOS, CosmoOS), else by
the process; `LockFileEx` on Windows. `f.lock(kind, start, length)`, `f.tryLock(…)`, `f.testLock(…)` and
`f.unlock(start, length)` are the checker's names for FileLocks.lock(f, …) and the rest. Dropping the `File`
releases its locks. Portable use: lock a range the `File` does not hold, and unlock exactly a range it locked
(Windows neither converts nor splits a lock; POSIX does both, and a conversion that meets a conflict leaves the
held lock as it was, ADR 0234 §2.3).

With `CEESAFE_LOCK_RULES=portable` or `strict` in the environment (ADR 0256), every host keeps that contract: a
lock over a range the `File` holds panics (under `portable`, converting exactly a held range is allowed), so does
an unlock of a range not locked as given and a `testLock` over the `File`'s own lock, and a lock the `File`'s
access does not allow is `BadDescriptor`, POSIX's answer, on Windows too. A test suite set so on macOS or Linux
fails where a Windows run would.

### FileLocks.lock

```ceesafe
public fn lock(file: borrow File, kind: FileLock, start: u64, length: u64) -> Result<void, IoError>
```

`f.lock(kind, start, length)`: waits until bytes `start` to `start + length - 1` are locked. A range may lie
past the end of the file. `InvalidInput` for `length` 0 or a range that ends past 2^63 - 1; `BadDescriptor`
on POSIX for a shared lock on a file not open for reading, or an exclusive one on a file not open for writing.
Safety: the runtime reads the file's descriptor during the call only.

### FileLocks.tryLock

```ceesafe
public fn tryLock(file: borrow File, kind: FileLock, start: u64, length: u64) -> Result<bool, IoError>
```

`f.tryLock(kind, start, length)`: as `lock`, but never waits: `Ok(true)` if the lock was taken, `Ok(false)`
if another holder's lock conflicts.
Safety: as `lock`.

### FileLocks.testLock

```ceesafe
public fn testLock(file: borrow File, kind: FileLock, start: u64, length: u64) -> Result<FileLock?, IoError>
```

`f.testLock(kind, start, length)` (ADR 0234): null if a `kind` lock on the range could be taken now, else the
kind of another holder's lock that conflicts (for a `Shared` request always `Exclusive`; when several holders
conflict, which one is named is unspecified). On POSIX it takes nothing (`F_OFD_GETLK`, else `F_GETLK`), and
the `File`'s own locks are not counted. On Windows the lock is tried without waiting and released at once, as
SQLite's os_win.c does: another holder may meet it in that instant, and the `File`'s own locks on the range
count as a conflict. Any open `File` may test. The answer is a snapshot: confirm with the lock taken next.
Safety: as `lock`.

### FileLocks.unlock

```ceesafe
public fn unlock(file: borrow File, start: u64, length: u64) -> Result<void, IoError>
```

`f.unlock(start, length)`: releases the file's locks on the range; bytes it does not hold are no error (but see
`CEESAFE_LOCK_RULES` above).
Safety: as `lock`.

## enum ConsoleStream

```ceesafe
public enum ConsoleStream {
    Input,
    Output,
    Error,
}
```

A standard stream, for `Console.isTerminal` (ADR 0221 §2.3).

## struct ZoneName

```ceesafe
public struct ZoneName
```

A time zone's abbreviation (ADR 0351): at most 15 bytes of printable ASCII, a value that needs no allocation.

### ZoneName.view

```ceesafe
@neverPanics(trusted)
public fn view(borrow this) -> StringView
```

The abbreviation, `EST` or `+03`.
Never panics: `length` is at most 15: `Clock.localZoneName` and `ofOffset`, which make the names, write no more.

### ZoneName.ofOffset

```ceesafe
public fn ofOffset(seconds: i32) -> ZoneName
```

The name Go gives a zone without an abbreviation, at `seconds` east of UTC: the sign, two digits of hours and
two of minutes, `+0300`, `-0500`, `+0530`, `+0000` for 0; seconds are dropped. Go's `Format("MST")` of a
`time.FixedZone` with no name.

## struct UnixTime

```ceesafe
@derive(Equal)
public struct UnixTime {
    public seconds: i64;
    public nanoseconds: u32;
}
```

A point in real time (ADR 0055): seconds since 1970-01-01T00:00:00Z, leap seconds not counted (POSIX time), negative
before it, and the nanoseconds after them.

### UnixTime.millis

```ceesafe
public fn millis(borrow this) -> i64
```

The milliseconds since 1970, rounded toward minus infinity (the nanoseconds are never negative).

### UnixTime.compare

```ceesafe
@neverPanics
public fn compare(borrow this, other: UnixTime) -> i32
```

Negative, zero or positive as this instant is before, the same as or after `other` (ADR 0390 §2.5).

### UnixTime.plusSeconds

```ceesafe
public fn plusSeconds(borrow this, n: i64) -> UnixTime
```

The instant `n` seconds later (earlier, negative). Panics on `i64` overflow, as `+` does.

### UnixTime.plusNanoseconds

```ceesafe
public fn plusNanoseconds(borrow this, n: i64) -> UnixTime
```

The instant `n` nanoseconds later (earlier, negative). Panics on `i64` overflow, as `+` does.

### UnixTime.utc

```ceesafe
public fn utc(borrow this) -> OffsetDateTime?
```

This instant in UTC (ADR 0390 §2.5), or null when its date leaves the years -9999 to 9999 or its nanoseconds
are over 999,999,999: a `UnixTime` may come from a file or the network, and be any `i64`.

### UnixTime.local

```ceesafe
public fn local(borrow this) -> OffsetDateTime?
```

This instant at the system's local offset for it (`Clock.localOffset`), or null as `utc`.

### UnixTime.withOffset

```ceesafe
public fn withOffset(borrow this, offsetSeconds: i32) -> OffsetDateTime?
```

This instant at `offsetSeconds` east of UTC, or null as `utc`, or for an offset of a day or more.

### UnixTime.inZone

```ceesafe
public fn inZone<Z: TimeZone>(borrow this, zone: borrow Z) -> OffsetDateTime?
```

This instant in `zone`, at the offset the zone has then, or null as `utc`.

### UnixTime.of

```ceesafe
public fn of(x: OffsetDateTime) -> UnixTime
```

The instant `x` names.

### UnixTime.parseRfc3339

```ceesafe
public fn parseRfc3339(text: StringView) -> UnixTime?
```

The instant an RFC 3339 `date-time` names (`OffsetDateTime.parseRfc3339`), or null.

### UnixTime.display

```ceesafe
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `Display`.

## interface TimeZone

```ceesafe
public interface TimeZone {
    fn offsetAt(borrow this, at: UnixTime) -> i32;
    fn resolve(borrow this, local: DateTime) -> OffsetDateTime? {
        let wall = local.secondsSinceEpochAsUtc();
        let nanos = local.time.nanosecond();
        // The offsets in effect a day either side of `local`, read as UTC, bound the ones that can apply to it.
        let before = this.offsetAt(UnixTime { seconds: wall - 86400, nanoseconds: 0 }) as i64;
        let after = this.offsetAt(UnixTime { seconds: wall + 86400, nanoseconds: 0 }) as i64;
        let around = this.offsetAt(UnixTime { seconds: wall, nanoseconds: 0 }) as i64;
        // Each candidate offset gives an instant; it is valid when the zone has that offset then.
        let first = if (before < after) after else before; // the larger offset gives the earlier instant
        let second = if (before < after) before else after;
        let candidates = [first, around, second];
        for (k in 0..3usize) {
            let offset = candidates[k];
            let instant = wall - offset;
            if ((this.offsetAt(UnixTime { seconds: instant, nanoseconds: nanos }) as i64) == offset) {
                return OffsetDateTime.of(local, truncate<i32>(offset));
            }
        }
        // A gap: no offset fits. The instant at the offset before the gap is the wall time moved forward by its length,
        // shown at the offset after it.
        let instant = wall - second.min(first).min(around);
        let shown = this.offsetAt(UnixTime { seconds: instant, nanoseconds: nanos });
        return OffsetDateTime.fromUnix(instant, nanos, shown);
    }
}
```

A time zone (ADR 0390 §2.6): the offset its clocks have from UTC at each instant. `FixedZone` and `SystemZone`
here; a tz database's zone is one more.

## struct FixedZone

```ceesafe
@derive(Equal)
public struct FixedZone
```

A zone whose offset never changes: UTC, or `+03:00` (ADR 0390 §2.6).

### FixedZone.utc

```ceesafe
@neverPanics
public fn utc() -> FixedZone
```

UTC, offset 0.

### FixedZone.of

```ceesafe
@neverPanics
public fn of(seconds: i32) -> FixedZone?
```

`seconds` east of UTC, or null for a day or more either way.

### FixedZone.offsetSeconds

```ceesafe
@neverPanics
public fn offsetSeconds(borrow this) -> i32
```

Its offset, in seconds east of UTC.

### FixedZone.offsetAt

```ceesafe
@neverPanics
fn offsetAt(borrow this, at: UnixTime) -> i32
```

### FixedZone.resolve

```ceesafe
fn resolve(borrow this, local: DateTime) -> OffsetDateTime?
```

Implements `TimeZone`.

## struct SystemZone

```ceesafe
public struct SystemZone
```

The system's time zone, as `Clock.localOffset` reads it (ADR 0390 §2.6): UTC in the interpreter.

### SystemZone.create

```ceesafe
@neverPanics
public fn create() -> SystemZone
```

The system's zone.

### SystemZone.offsetAt

```ceesafe
@neverPanics
fn offsetAt(borrow this, at: UnixTime) -> i32
```

Implements `TimeZone`.

## struct Clock

```ceesafe
public struct Clock
```

The system's real time (ADR 0055): the date, which may jump backward or forward (NTP, the user). Measure and wait
with `Timer`, whose monotonic clock never jumps. The interpreter answers 2000-01-01T00:00:00Z plus its virtual
clock, so its runs stay reproducible.

### Clock.now

```ceesafe
@neverPanics
public fn now() -> UnixTime
```

Now.
Safety: the runtime writes the two values during the call only.

### Clock.unixMillis

```ceesafe
public fn unixMillis() -> i64
```

Now, in milliseconds since 1970.

### Clock.utcNow

```ceesafe
public fn utcNow() -> OffsetDateTime
```

Now in UTC (ADR 0390 §2.5). Panics if the system's clock is outside the years -9999 to 9999.

### Clock.localNow

```ceesafe
public fn localNow() -> OffsetDateTime
```

Now at the system's local offset (ADR 0390 §2.5). Panics as `utcNow`.

### Clock.set

```ceesafe
@neverPanics
public fn set(at: UnixTime) -> Result<void, IoError>
```

Sets the system's real time to `at` (ADR 0311): one step, which `now()` sees at once; the monotonic clock is
not moved, nor the hardware clock written. `PermissionDenied` without the privilege (root, `CAP_SYS_TIME`;
Windows' `SeSystemtimePrivilege`, which the runtime enables for the call if the process holds it);
`InvalidInput` for a time the system refuses or nanoseconds over 999 999 999; `Unsupported` on iOS, CosmoOS
userland and in the interpreter.
Safety: the runtime takes the two values alone.

### Clock.localOffset

```ceesafe
@neverPanics
public fn localOffset(at: UnixTime) -> i32
```

The seconds to add to UTC to get the local time at `at`, as the system's time zone gives it, daylight saving
included (ADR 0153): 10800 for UTC+3, -18000 for New York in winter and -14400 in summer. 0 in the interpreter,
so its runs stay reproducible, and where the system has no time zone.
Safety: the runtime only reads the system's time zone.

### Clock.localZoneName

```ceesafe
public fn localZoneName(at: UnixTime) -> ZoneName
```

The abbreviation of the local time zone in effect at `at` (ADR 0351), daylight saving included, as Go's `time`
prints it: `EST` or `EDT` for New York, `CET`, `+03` for Riyadh (tzdata's own name), `UTC`. On POSIX systems the
system's own (`localtime_r`'s `tm_zone`, from `TZ` or `/etc/localtime`); `UTC` in CosmoOS userland and in the
interpreter, whose offset is 0; where the system gives none, and on Windows, `ZoneName.ofOffset(localOffset(at))`,
`+0300`.
Safety: the runtime writes at most `room` bytes to the name's own array and only reads the time zone.

### Clock.monotonicNanos

```ceesafe
@neverPanics
public fn monotonicNanos() -> u64
```

Nanoseconds on the monotonic clock, from an arbitrary start (ADR 0075 §2.6): for measuring durations and
latencies, never for the date. It never decreases within a process, and counts the time the device was asleep
(`CLOCK_BOOTTIME` on Linux and Android, `CLOCK_MONOTONIC_RAW` on Apple systems, `QueryPerformanceCounter` on
Windows; ADR 0417). The interpreter answers its virtual clock.
Safety: the runtime only reads the clock.

## struct Random

```ceesafe
public struct Random
```

Random bytes from the system's cryptographic source (ADR 0060): `getrandom` (or `/dev/urandom`) on Linux,
`arc4random_buf` on macOS and the BSDs, `BCryptGenRandom` on Windows, CosmoOS's `getrandom` (ADR 0343); for keys,
nonces, masks and tokens. Each call
reads the source, which is cheap enough to call per message. The interpreter answers a fixed sequence instead, so
its runs stay reproducible: its bytes are not secret.

### Random.fill

```ceesafe
@neverPanics
public fn fill(into: SliceMut<u8>) -> Result<void, IoError>
```

Fills `into` with random bytes. `Err(Unsupported)` where the system has no source; another error if the source
fails, with `into` partly written. It has no effect, so async code and a `drop` block may
call it.
Safety: the runtime writes at most the slice's length, during the call only.

### Random.below

```ceesafe
@neverPanics
public fn below(n: u64) -> Result<u64, IoError>
```

A random integer `r` with `0 <= r < n`, each value equally likely (ADR 0106): `Random.below(100)! + 1` is a
number from 1 to 100. `Err(InvalidInput)` if `n` is 0, as no integer is below it; else `fill`'s error. It
draws eight bytes with `fill`, and again while they fall in the part of the 64-bit range that would make
some values likelier (less than one time in two, whatever `n`), so there is no modulo bias. In the
interpreter it follows `fill`'s fixed sequence: the same numbers every run.

## struct IsolationReport

```ceesafe
public struct IsolationReport {
    public crashes: u64;
    public leakedBytes: u64;
}
```

What the isolated tasks that trapped in this process have cost it (`Isolation.report()`).

## struct Isolation

```ceesafe
public struct Isolation
```

### Isolation.report

```ceesafe
@neverPanics
public fn report() -> IsolationReport
```

The process's totals.
Safety: the runtime writes the two words of `out`.

### Isolation.watch

```ceesafe
@neverPanics
public fn watch<E: Copy>(set: borrow TaskSet<E>, crashes: borrow Channel<TaskCrash>) -> bool
```

Has each crash of `set`'s isolated children put in `crashes` from now, without waiting: one that does not
fit is counted (`set.missedCrashes()`). The set keeps a handle of the channel until it ends. False if there
is no memory for it.
Safety: the runtime takes a count of the channel, which it gives back when the set ends.

### Isolation.given

```ceesafe
@neverPanics
public fn given(task: u64, bytes: u64)
```

Charges the isolated child `task` (what `spawnIsolated` returned) with `bytes` it was given: buffers the caller
allocated and moved into its captures (ADR 0290). They are counted in what it leaks if it crashes. A task that
has ended or crashed, or is not a live isolated child begun on this thread, is left as it is. Too few bytes and
a crash counts less than it leaks; too many and a program that recycles on `leakedBytes` does so sooner.
Safety: the runtime only adds to a count of the child's, if it finds the child.

## struct MacRequirements

```ceesafe
public struct MacRequirements {
    public hardwareModel: Vector<u8>;
    public minimumCpus: u32;
    public minimumMemoryMib: u64;
}
```

What a macOS needs of its virtual machine on this Mac (`MacRestoreImage.requirements()`).

## struct MacRestoreImage

```ceesafe
public struct MacRestoreImage
```

A macOS install image (an IPSW): its version and what it needs of a virtual machine on this Mac.

### MacRestoreImage.load

```ceesafe
public fn load(path: StringView) -> Result<MacRestoreImage, IoError>
```

Reads the image file at `path` (a leading `~` is the home folder): `NotFound` when it is not there,
`InvalidInput` when it is not an install image.
Safety: the runtime reads the path and writes at most `info`'s length during the call only.

### MacRestoreImage.latest

```ceesafe
public fn latest() -> Result<MacRestoreImage, IoError>
```

The newest image this Mac supports, as Apple's servers name it, with its requirements and version, without
downloading it: `url()` is where to download it from.
Safety: the runtime writes at most `info`'s length during the call only.

### MacRestoreImage.latestUrl

```ceesafe
public fn latestUrl() -> Result<String, IoError>
```

The URL of the newest image this Mac supports, for the program to download (`latest().url()`).

### MacRestoreImage.requirements

```ceesafe
public fn requirements(borrow this) -> MacRequirements?
```

What a virtual machine of this macOS needs on this Mac; null when this Mac cannot run it.

### MacRestoreImage.version

```ceesafe
public fn version(borrow this) -> String
```

Its version and build: "26.1 (25B78)".

### MacRestoreImage.url

```ceesafe
public fn url(borrow this) -> String
```

Where it is: the file's path, or for `latest()` the URL to download it from.

## struct MacPlatform

```ceesafe
public struct MacPlatform
```

A virtual Mac's identity and NVRAM: its hardware model, its machine identifier (made once, as a Mac's serial
number is) and its auxiliary storage file. `create` makes them; the program keeps `identity()` beside the machine
and `open`s the platform again from it every time after.

### MacPlatform.create

```ceesafe
public fn create(auxPath: StringView, hardwareModel: Slice<u8>) -> Result<MacPlatform, IoError>
```

A new machine identifier, and a new auxiliary storage file at `auxPath` for `hardwareModel` (a restore image's
`requirements().hardwareModel`): `AlreadyExists` if the file is there, `InvalidInput` for bytes that are not
a hardware model, `Unsupported` for one this Mac cannot run.
Safety: the runtime reads the path and the model and writes at most `identity`'s length during the call only.

### MacPlatform.open

```ceesafe
public fn open(auxPath: StringView, identity: Slice<u8>) -> Result<MacPlatform, IoError>
```

The platform of a machine made before: its auxiliary storage file and the `identity()` it had. Nothing is read
here: `MacVirtualMachine.create` reads the file (`NotFound`) and the identity (`InvalidInput`).

### MacPlatform.identity

```ceesafe
public fn identity(borrow this) -> Vector<u8>
```

The hardware model and the machine identifier, as one opaque byte string (the runtime's layout) for the
program to keep beside the machine.

## struct MacNetwork

```ceesafe
public struct MacNetwork
```

A virtual machine's network: `nat(mac)`, the Mac's own connection shared (NAT, its DHCP and DNS), with the card's
MAC address; or `none()`.

### MacNetwork.nat

```ceesafe
public fn nat(mac: [u8; 6]) -> MacNetwork
```

The Mac's connection, shared: the guest's card has the MAC address `mac` (a unicast address).

### MacNetwork.none

```ceesafe
public fn none() -> MacNetwork
```

No network.

## struct MacVmConfig

```ceesafe
public struct MacVmConfig
```

A virtual machine's description, built with `create` and the other methods; nothing touches the system until
`MacVirtualMachine.create`. Entropy and a memory balloon are always there; the Mac keyboard and trackpad are on
by default.

### MacVmConfig.create

```ceesafe
public fn create(platform: MacPlatform, cpus: u32, memoryMib: u64) -> MacVmConfig
```

A machine of `platform`, `cpus` CPUs and `memoryMib` MiB of memory (checked by `MacVirtualMachine.create`).

### MacVmConfig.disk

```ceesafe
public fn disk(this, path: StringView, readOnly: bool) -> MacVmConfig
```

A disk: a raw image file, read-only or not. The first is the boot disk.

### MacVmConfig.network

```ceesafe
public fn network(this, network: MacNetwork) -> MacVmConfig
```

The network (`MacNetwork.nat(mac)` or `MacNetwork.none()`, the default).

### MacVmConfig.display

```ceesafe
public fn display(this, width: u32, height: u32, pixelsPerInch: u32) -> MacVmConfig
```

A display of `width` by `height` pixels at `pixelsPerInch` (a Mac's: 144 for a Retina display, 80 else).

### MacVmConfig.share

```ceesafe
public fn share(this, tag: StringView, folder: StringView, readOnly: bool) -> MacVmConfig
```

A folder of the Mac shared with the guest, under the automount tag: it appears in the guest's Finder as `tag`.
Several may be given, each with a tag of its own.

### MacVmConfig.consolePort

```ceesafe
public fn consolePort(this, name: StringView) -> MacVmConfig
```

A named port of a virtio console (ADR 0312), up to four: a program in the guest opens it as a file
(`/dev/cu.NAME` in macOS, `/dev/virtio-ports/NAME` in Linux), this program reads and writes it with
`MacVirtualMachine.readPort` and `writePort`. The name is 1 to 63 bytes of printable ASCII (checked by
`MacVirtualMachine.create`); macOS 13 and later.

### MacVmConfig.sound

```ceesafe
public fn sound(this, output: bool, input: bool) -> MacVmConfig
```

Virtio sound: the guest's output to the Mac's speakers, its input from the Mac's microphone.

### MacVmConfig.keyboardAndTrackpad

```ceesafe
public fn keyboardAndTrackpad(this) -> MacVmConfig
```

The Mac keyboard and trackpad (USB ones before macOS 14 and 13); on by default.

## enum MacVmState

```ceesafe
public enum MacVmState {
    Stopped,
    Starting,
    Running,
    Pausing,
    Paused,
    Resuming,
    Stopping,
    Saving,
    Restoring,
    Error,
}
```

A virtual machine's state (the framework's).

## struct MacScreen

```ceesafe
public struct MacScreen {
    public width: u32;
    public height: u32;
    public pixels: Vector<u8>;
}
```

The guest's display at one moment (`MacVirtualMachine.screenshot`, ADR 0310): 8-bit RGBA rows from the top, at the
display's own size in pixels.

## struct MacKey

```ceesafe
public struct MacKey {
    public code: u16;
}
```

A key of the Mac's keyboard by its macOS virtual key code (Carbon's `kVK_*`; ADR 0310). The codes name places on
the keyboard, not characters: which character a key types is the guest's keyboard layout's, so a program maps its
text to keys itself.

### MacKey.of

```ceesafe
public fn of(code: u16) -> MacKey
```

The key of that virtual key code.

### MacKey.letter

```ceesafe
public fn letter(letter: u8) -> MacKey?
```

The key that types `letter` (a to z, either case) on a US keyboard, or null.

### MacKey.digit

```ceesafe
public fn digit(digit: u8) -> MacKey?
```

The key of the digit `digit` (0 to 9) of the main keyboard, or null.

### MacKey.function

```ceesafe
public fn function(n: u8) -> MacKey?
```

The function key F`n` (1 to 12), or null.

### MacKey.returnKey

```ceesafe
public fn returnKey() -> MacKey
```

### MacKey.tab

```ceesafe
public fn tab() -> MacKey
```

### MacKey.space

```ceesafe
public fn space() -> MacKey
```

### MacKey.delete

```ceesafe
public fn delete() -> MacKey
```

Delete (backspace).

### MacKey.forwardDelete

```ceesafe
public fn forwardDelete() -> MacKey
```

Forward delete.

### MacKey.escape

```ceesafe
public fn escape() -> MacKey
```

### MacKey.left

```ceesafe
public fn left() -> MacKey
```

### MacKey.right

```ceesafe
public fn right() -> MacKey
```

### MacKey.down

```ceesafe
public fn down() -> MacKey
```

### MacKey.up

```ceesafe
public fn up() -> MacKey
```

### MacKey.home

```ceesafe
public fn home() -> MacKey
```

### MacKey.end

```ceesafe
public fn end() -> MacKey
```

### MacKey.pageUp

```ceesafe
public fn pageUp() -> MacKey
```

### MacKey.pageDown

```ceesafe
public fn pageDown() -> MacKey
```

### MacKey.shift

```ceesafe
public fn shift() -> MacKey
```

The left shift key; the other modifiers' keys likewise (their presses are the guest's modifier changes).

### MacKey.control

```ceesafe
public fn control() -> MacKey
```

### MacKey.option

```ceesafe
public fn option() -> MacKey
```

### MacKey.command

```ceesafe
public fn command() -> MacKey
```

### MacKey.capsLock

```ceesafe
public fn capsLock() -> MacKey
```

### MacKey.fnKey

```ceesafe
public fn fnKey() -> MacKey
```

## struct MacModifiers

```ceesafe
public struct MacModifiers {
    public bits: u32;
}
```

The modifiers held with a key (ADR 0310): `MacModifiers.none().shift().command()`.

### MacModifiers.none

```ceesafe
public fn none() -> MacModifiers
```

### MacModifiers.shift

```ceesafe
public fn shift(this) -> MacModifiers
```

### MacModifiers.control

```ceesafe
public fn control(this) -> MacModifiers
```

### MacModifiers.option

```ceesafe
public fn option(this) -> MacModifiers
```

### MacModifiers.command

```ceesafe
public fn command(this) -> MacModifiers
```

### MacModifiers.capsLock

```ceesafe
public fn capsLock(this) -> MacModifiers
```

### MacModifiers.fnKey

```ceesafe
public fn fnKey(this) -> MacModifiers
```

## enum MacButton

```ceesafe
public enum MacButton {
    Left,
    Right,
    Middle,
}
```

A button of the guest's pointer (ADR 0310).

## enum MacVmStop

```ceesafe
public enum MacVmStop {
    GuestShutDown,
    Stopped,
    Error(String),
}
```

Why a virtual machine stopped.

## struct MacVirtualMachine

```ceesafe
@noncopy
public struct MacVirtualMachine {
    drop { … }
}
```

A macOS virtual machine (ADR 0309), made of a validated `MacVmConfig`. Its drop stops it at once and waits.

The machine lives on the main thread's queue: `runWindow` and `runHeadless` run on the main thread (the program's
first) until the machine stops. Every other method is safe from any thread (the type is Send and Share): it runs
its part on the main queue and waits, so while another thread calls it the main thread must be in `runWindow` or
`runHeadless` (or in a call of this type).

### MacVirtualMachine.create

```ceesafe
public fn create(config: borrow MacVmConfig) -> Result<MacVirtualMachine, IoError>
```

The machine of `config`, validated: a configuration the framework refuses (0 CPUs, more memory than the Mac
has, a device it does not take) is `InvalidInput`, its reason in `lastErrorText()`; a missing file `NotFound`;
a program without the entitlement `PermissionDenied`.
Safety: the runtime reads the encoded configuration during the call only.

### MacVirtualMachine.install

```ceesafe
public fn install(borrow this, ipsw: StringView, progress: borrow mut fn(f64) -> void) -> Result<void, IoError>
```

Installs the macOS of the image file `ipsw` on the stopped machine's boot disk, calling `progress` with the
fraction done (0 to 1) a few times a second; it returns when the install has ended.
Safety: the runtime reads the path during the call only, and answers the polls from its own state.

### MacVirtualMachine.start

```ceesafe
public fn start(borrow this) -> Result<void, IoError>
```

Starts the machine; it returns once the machine runs.

### MacVirtualMachine.requestStop

```ceesafe
public fn requestStop(borrow this) -> Result<void, IoError>
```

Presses the power button: the guest is asked to shut down (`waitUntilStopped` sees it).

### MacVirtualMachine.stop

```ceesafe
public fn stop(borrow this) -> Result<void, IoError>
```

Stops the machine at once, as pulling its plug would.

### MacVirtualMachine.pause

```ceesafe
public fn pause(borrow this) -> Result<void, IoError>
```

Pauses the running machine.

### MacVirtualMachine.resume

```ceesafe
public fn resume(borrow this) -> Result<void, IoError>
```

Resumes the paused machine.

### MacVirtualMachine.saveState

```ceesafe
public fn saveState(borrow this, path: StringView) -> Result<void, IoError>
```

Saves the paused machine's state to the file `path` (macOS 14 and later, else `Unsupported`); the file is tied
to this configuration.

### MacVirtualMachine.restoreState

```ceesafe
public fn restoreState(borrow this, path: StringView) -> Result<void, IoError>
```

Restores a state `saveState` wrote, into the stopped machine, which is then paused (`resume` runs it); macOS 14
and later, else `Unsupported`.

### MacVirtualMachine.state

```ceesafe
public fn state(borrow this) -> MacVmState
```

Its state now; `Error` when the runtime cannot say.
Safety: the runtime only asks the framework.

### MacVirtualMachine.waitUntilStopped

```ceesafe
public fn waitUntilStopped(borrow this, timeoutMs: u32) -> Result<MacVmStop?, IoError>
```

Waits until the machine stops (null after `timeoutMs`; 0xFFFFFFFF waits with no limit): why it stopped. A
machine that is not running (never started, or already stopped) answers at once.
Safety: the runtime waits on its own state.

### MacVirtualMachine.runWindow

```ceesafe
public fn runWindow(borrow this, title: StringView, width: u32, height: u32) -> MacVmStop
```

On the main thread: a window of `title`, `width` by `height` points, that shows the machine and takes the
keyboard and trackpad (the guest's display follows its size on macOS 14), until the machine stops or the window
is closed; a close presses the power button and, if the guest has not shut down in 20 s, stops it at once.
Off the main thread, or where it is unsupported, `Error` with the reason.
Safety: the runtime reads the title during the call only.

### MacVirtualMachine.runHeadless

```ceesafe
public fn runHeadless(borrow this) -> MacVmStop
```

On the main thread, with no window shown: serves the machine until it stops (another thread controls it). Its
view is in a window off screen, never shown or activated, so `screenshot` and input work as in `runWindow`.
Safety: the runtime waits on its own state.

### MacVirtualMachine.nextDrop

```ceesafe
public fn nextDrop(borrow this) -> Vector<String>?
```

The paths of the next files dropped on the machine's window (ADR 0318), or null; any thread, never blocking.
Only `runWindow`'s window takes drops; a machine not in it, or elsewhere than macOS, has none.
Safety: the runtime writes at most `buffer`'s length and says the length it needs.

### MacVirtualMachine.offerDrag

```ceesafe
public fn offerDrag(borrow this, items: borrow WindowDragItems) -> Result<void, IoError>
```

What the machine's window drags out (ADR 0318) when the pointer leaves the machine's view with the left
button held, pressed in the view: the runtime starts the drag from that event; an offer is used once and
replaces an earlier one. Any thread. `InvalidInput` for no item, more than 4096, a name holding `/` or a path
that is not absolute; `Unsupported` elsewhere than macOS.
Safety: the runtime copies `length` bytes of the encoded items.

### MacVirtualMachine.withdrawDrag

```ceesafe
public fn withdrawDrag(borrow this)
```

No drag out any more (ADR 0318): the guest's drag went back, or ended.
Safety: the runtime only forgets its copy.

### MacVirtualMachine.nextPromise

```ceesafe
public fn nextPromise(borrow this) -> WindowPromise?
```

The next promise a drop asks this machine's window to keep (ADR 0318, as `Window.nextPromise`), or null; any
thread, never blocking.
Safety: the runtime writes the four numbers and at most `buffer`'s length, and says the length it needs.

### MacVirtualMachine.keepPromise

```ceesafe
public fn keepPromise(borrow this, id: u64, written: bool)
```

Tells the drop's target that promise `id` is written (`written`), or failed (ADR 0318); any thread. A promise
not kept within 10 minutes fails by itself, as do those of a machine whose window has gone.
Safety: the runtime only looks the id up.

### MacVirtualMachine.nextDragEnd

```ceesafe
public fn nextDragEnd(borrow this) -> WindowDragEnd?
```

The next drag out's end (ADR 0318), or null; any thread. The guest still holds its button: release it
(`key` Escape first where its own drag must not land, then `button`).
Safety: the runtime writes the drag's number.

### MacVirtualMachine.screenshot

```ceesafe
public fn screenshot(borrow this) -> Result<MacScreen, IoError>
```

The guest's display now (ADR 0310): RGBA at its own size. The machine must be in `runWindow` or `runHeadless`
(another thread asks): before that, or before its first frame, `InvalidInput`; a paused machine gives its last.
Safety: the runtime writes at most `pixels`' length during the call only, and says the size it needs.

### MacVirtualMachine.key

```ceesafe
public fn key(borrow this, key: MacKey, modifiers: MacModifiers, down: bool) -> Result<void, IoError>
```

A key down or up, with `modifiers` held (a modifier's own key changes the guest's modifiers).

### MacVirtualMachine.pointer

```ceesafe
public fn pointer(borrow this, x: u32, y: u32) -> Result<void, IoError>
```

The pointer to the point (`x`, `y`) of the guest's display, in its pixels from the top left (outside it:
`InvalidInput`); with a button held, a drag.

### MacVirtualMachine.button

```ceesafe
public fn button(borrow this, button: MacButton, down: bool) -> Result<void, IoError>
```

A button down or up, at the pointer.

### MacVirtualMachine.scroll

```ceesafe
public fn scroll(borrow this, dx: i32, dy: i32) -> Result<void, IoError>
```

A scroll of `dx` and `dy` lines (negative `dy` scrolls down). `Unsupported` for now: the framework's view
takes no scroll a program makes (ADR 0310's status).

### MacVirtualMachine.readPort

```ceesafe
public fn readPort(borrow this, name: StringView, into: SliceMut<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

What the guest wrote to the console port `name` (ADR 0312) that this program has not read: at most
`into.length` bytes, after waiting up to `timeoutMs` for some; `Ok(0)` when none came. `NotFound` for a name
that is not one of the configuration's ports. Safe from any thread; it waits on the port alone.
Safety: the runtime writes at most `into.length` bytes during the call only.

### MacVirtualMachine.writePort

```ceesafe
public fn writePort(borrow this, name: StringView, bytes: Slice<u8>) -> Result<void, IoError>
```

Bytes for the program in the guest that reads the console port `name`: they wait, up to 1 MiB in all
(`StorageFull` past it), until it reads them.
Safety: the runtime reads the bytes during the call only.

### MacVirtualMachine.portIsOpen

```ceesafe
public fn portIsOpen(borrow this, name: StringView) -> bool
```

Does a program in the guest hold the console port `name` open (as the framework tells it, macOS 13 and later)?
False when it does not, or the port is not one.
Safety: the runtime reads the name during the call only.

### MacVirtualMachine.lastErrorText

```ceesafe
public fn lastErrorText() -> String
```

The framework's text (or the runtime's reason) for this thread's last call of these types that failed; empty
when there is none.
Safety: the runtime writes at most the vector's length and says the length it needs.

## interface MappedRead

```ceesafe
public interface MappedRead {
    @effects()
    fn length(borrow this) -> usize;
    @effects()
    fn offset(borrow this) -> u64;
    @effects()
    fn readAt(borrow this, at: usize, into: SliceMut<u8>);
    @effects()
    fn load16(borrow this, at: usize, order: LoadOrdering) -> u16;
    @effects()
    fn load32(borrow this, at: usize, order: LoadOrdering) -> u32;
}
```

What a mapped region of a file gives a reader (ADR 0254): `SharedMapping` and `ReadOnlyMapping` implement it, so
code that only reads, such as SQLite's wal-index lookups, is written once for both:

```
fn walVersion<M: MappedRead>(block: borrow M) -> u32 => block.load32(0, LoadOrdering.Acquire);
```

It has nothing that writes, and no `load64`, which `ReadOnlyMapping` lacks. A type of the program's own may
implement it too (a block kept in memory): `length` bytes, the region's `offset` in its file, copies and loads of
those bytes, and a panic for an access outside them or a load not aligned to its size in the file. No method has
an effect.

## struct SharedMapping

```ceesafe
@noncopy
public struct SharedMapping {
    drop { … }
}
```

A region of a file mapped shared (ADR 0232): what one mapping writes, every other mapping of those bytes sees,
in this process and in others, and so does a read of the file. SQLite's wal-index (`<database>-shm`) is one.

```
let shm = File.openOrCreate("db-shm")?;
let region = shm.mapShared(0, 32768)?;          // SharedMapping.mapShared(shm, 0, 32768)
var header = [0u8; 48];
region.readAt(0, mut header[..]);              // a copy out
SharedMapping.fence();
let _ = region.compareExchange32(100, 0, 1, Ordering.AcquireRelease);
```

Another process may write the memory at any moment, so it is never a slice: bytes are copied out and in, and
integers (u16, u32, u64) are read and written as atomics, between processes too. An access out of the mapping's bounds, or an
atomic not aligned to its size in the file, panics. The value is Send and Share; dropping it unmaps the region
(the `File` may be dropped before). A program that needs more of the file maps another region, as SQLite maps
32 KiB at a time. Natively, a file shortened by someone else while it is mapped ends the program by `SIGBUS` at
the next access to a page past the new end (§2.3 of the ADR). Hosted, on Linux, macOS, the BSDs, Android and
Windows; under `ceesafec run --interp` it is modelled by reads and writes of the file, whose atomics are not
atomic against another process.

### SharedMapping.mapShared

```ceesafe
@neverPanics
public fn mapShared(file: borrow File, offset: u64, length: usize) -> Result<SharedMapping, IoError>
```

`f.mapShared(offset, length)`: maps bytes `offset` to `offset + length - 1` of `file`, shared, for reading and
writing; a shorter file is first extended with zero bytes (never shortened). `InvalidInput` for `length` 0 or a
range that ends past 2^63 - 1; `BadDescriptor` for a file not open for reading and writing.
Safety: the runtime reads the file's descriptor during the call, and writes the four words of `out`.

### SharedMapping.writeAt

```ceesafe
public fn writeAt(borrow this, at: usize, bytes: Slice<u8>)
```

Copies `bytes` to byte `at` of the region. Panics if they do not all fit inside it.
Safety: as readAt; the runtime reads `bytes` only.

### SharedMapping.store32

```ceesafe
public fn store32(borrow this, at: usize, value: u32, order: StoreOrdering)
```

Stores `value` at byte `at` atomically with `order` (AtomicU32.storeWith). Panics as load32.
Safety: as load32.

### SharedMapping.compareExchange32

```ceesafe
public fn compareExchange32(
    borrow this,
    at: usize,
    expected: u32,
    desired: u32,
    order: Ordering,
) -> Result<u32, u32>
```

Ok(the old value) if the u32 at byte `at` was `expected` and is now `desired`; else Err(the value it has),
atomically between processes, with `order` (AtomicU32.compareExchangeWith). Panics as load32.
Safety: as load32.

### SharedMapping.fetchAdd32

```ceesafe
public fn fetchAdd32(borrow this, at: usize, value: u32, order: Ordering) -> u32
```

Adds `value` to the u32 at byte `at`, wrapping, atomically with `order`; the value before. Panics as load32.
Safety: as load32.

### SharedMapping.store16

```ceesafe
public fn store16(borrow this, at: usize, value: u16, order: StoreOrdering)
```

Stores the u16 `value` at byte `at`, as store32; the neighbouring bytes are untouched. Panics as load16.
Safety: as load32.

### SharedMapping.compareExchange16

```ceesafe
public fn compareExchange16(
    borrow this,
    at: usize,
    expected: u16,
    desired: u16,
    order: Ordering,
) -> Result<u16, u16>
```

compareExchange32 for the u16 at byte `at`. Panics as load16.
Safety: as load32.

### SharedMapping.fetchAdd16

```ceesafe
public fn fetchAdd16(borrow this, at: usize, value: u16, order: Ordering) -> u16
```

fetchAdd32 for the u16 at byte `at`, wrapping. Panics as load16.
Safety: as load32.

### SharedMapping.load64

```ceesafe
public fn load64(borrow this, at: usize, order: LoadOrdering) -> u64
```

The u64 at byte `at`, as load32 (AtomicU64.loadWith). Panics if its eight bytes are not inside the region or
`offset() + at` is not a multiple of 8.
Safety: as load32.

### SharedMapping.store64

```ceesafe
public fn store64(borrow this, at: usize, value: u64, order: StoreOrdering)
```

Stores the u64 `value` at byte `at`, as store32. Panics as load64.
Safety: as load32.

### SharedMapping.compareExchange64

```ceesafe
public fn compareExchange64(
    borrow this,
    at: usize,
    expected: u64,
    desired: u64,
    order: Ordering,
) -> Result<u64, u64>
```

compareExchange32 for the u64 at byte `at`. Panics as load64.
Safety: as load32.

### SharedMapping.fetchAdd64

```ceesafe
public fn fetchAdd64(borrow this, at: usize, value: u64, order: Ordering) -> u64
```

fetchAdd32 for the u64 at byte `at`. Panics as load64.
Safety: as load32.

### SharedMapping.fence

```ceesafe
@neverPanics
public fn fence()
```

A sequentially consistent fence (SQLite's unixShmBarrier): every copy and atomic before it is ordered before
every one after it.
Safety: the runtime only orders memory.

### SharedMapping.sync

```ceesafe
@neverPanics
public fn sync(borrow this) -> Result<void, IoError>
```

Writes the region's changed pages to the file and waits for them (`msync`); on Windows `FlushViewOfFile`, after
which `f.syncAll()` makes the file durable. A change is the file's without it; `sync` is for durability.
Safety: the runtime is given what it mapped.

### SharedMapping.length

```ceesafe
@neverPanics
fn length(borrow this) -> usize
```

Its length in bytes.

### SharedMapping.offset

```ceesafe
@neverPanics
fn offset(borrow this) -> u64
```

Where it starts in the file.

### SharedMapping.readAt

```ceesafe
fn readAt(borrow this, at: usize, into: SliceMut<u8>)
```

Copies `into.length` bytes from byte `at` of the region into `into`. While another process writes the same
bytes, the copy may hold some of the old and some of the new: a protocol (SQLite's two header copies) detects
it. Panics if the bytes are not all inside the region.
Safety: the bytes are inside the mapping, which lives as long as this value; the runtime writes `into` only.

### SharedMapping.load32

```ceesafe
fn load32(borrow this, at: usize, order: LoadOrdering) -> u32
```

The u32 at byte `at`, loaded atomically with `order` (AtomicU32.loadWith). Panics if its four bytes are not
inside the region or `offset() + at` is not a multiple of 4.
Safety: the word is inside the mapping and aligned, and is only ever reached atomically here.

### SharedMapping.load16

```ceesafe
fn load16(borrow this, at: usize, order: LoadOrdering) -> u16
```

The u16 at byte `at`, as load32 (ADR 0235: SQLite's wal-index hash slots). Panics if its two bytes are not
inside the region or `offset() + at` is odd.
Safety: as load32.

Implements `MappedRead`.

## struct ReadOnlyMapping

```ceesafe
@noncopy
public struct ReadOnlyMapping {
    drop { … }
}
```

A region of a file mapped shared for reading only (ADR 0235): SQLite's `readonly_shm`, a `-shm` the program may
not write. It sees what every read-write mapping of those bytes writes, in this process and in others, but has no
method that writes, and its pages are mapped without write access.

```
let shm = File.open("db-shm")?;                      // open for reading only
let region = shm.mapSharedReadOnly(0, 32768)?;       // ReadOnlyMapping.mapSharedReadOnly(shm, 0, 32768)
var header = [0u8; 48];
region.readAt(0, mut header[..]);
SharedMapping.fence();
let slot = region.load16(16384, LoadOrdering.Acquire);
```

The file is never extended: map only bytes it holds. Copies and loads follow `SharedMapping`'s rules (bounds and
alignment panic, loads are atomic between processes, `SharedMapping.fence()` orders them); there is no `load64`,
which a 32-bit x86 host may implement with a write. The value is Send and Share; dropping it unmaps the region.
A file shortened by someone else while it is mapped ends the program by `SIGBUS` at the next access to a page past
the new end, as for `SharedMapping`. Under `ceesafec run --interp` it is modelled by reads of the file.

### ReadOnlyMapping.mapSharedReadOnly

```ceesafe
@neverPanics
public fn mapSharedReadOnly(file: borrow File, offset: u64, length: usize) -> Result<ReadOnlyMapping, IoError>
```

`f.mapSharedReadOnly(offset, length)`: maps bytes `offset` to `offset + length - 1` of `file`, shared, for
reading only. The file must hold them (`InvalidInput` otherwise: it is never extended), and must be open for
reading (`BadDescriptor` for one open only for writing). `InvalidInput` for `length` 0 or a range that ends
past 2^63 - 1.
Safety: the runtime reads the file's descriptor during the call, and writes the four words of `out`.

### ReadOnlyMapping.length

```ceesafe
@neverPanics
fn length(borrow this) -> usize
```

Its length in bytes.

### ReadOnlyMapping.offset

```ceesafe
@neverPanics
fn offset(borrow this) -> u64
```

Where it starts in the file.

### ReadOnlyMapping.readAt

```ceesafe
fn readAt(borrow this, at: usize, into: SliceMut<u8>)
```

Copies `into.length` bytes from byte `at` of the region into `into`, as SharedMapping.readAt. Panics if the
bytes are not all inside the region.
Safety: the bytes are inside the mapping, which lives as long as this value; the runtime writes `into` only.

### ReadOnlyMapping.load16

```ceesafe
fn load16(borrow this, at: usize, order: LoadOrdering) -> u16
```

The u16 at byte `at`, loaded atomically with `order`. Panics if its two bytes are not inside the region or
`offset() + at` is odd.
Safety: the word is inside the mapping and aligned; the runtime's load never writes.

### ReadOnlyMapping.load32

```ceesafe
fn load32(borrow this, at: usize, order: LoadOrdering) -> u32
```

The u32 at byte `at`, loaded atomically with `order`. Panics if its four bytes are not inside the region or
`offset() + at` is not a multiple of 4.
Safety: as load16.

Implements `MappedRead`.

## struct Montgomery

```ceesafe
public struct Montgomery
```

Montgomery multiplication modulo an odd m of n 64-bit limbs, least significant first, with R = 2^(64·n):
`multiply` gives a·b·R⁻¹ mod m and `square` a²·R⁻¹ mod m, fully reduced. Numbers in Montgomery form, x·R mod m,
multiply to the form of their product, so an exponentiation squares and multiplies in it: into it by multiplying
by R² mod m, out of it by multiplying by 1.

`m0` is −m⁻¹ mod 2^64, from the lowest limb alone: `Montgomery.factor(m[0])`. The time taken depends on n only,
never on the values. The struct has no fields and is never made.

### Montgomery.factor

```ceesafe
public fn factor(x: u64) -> u64
```

−x⁻¹ mod 2^64 for an odd x, the `m0` of `multiply` and `square` for a modulus whose lowest limb is x (Newton's
iteration, five steps from x itself, which is its own inverse modulo 8). Panics if x is even.

### Montgomery.multiply

```ceesafe
public fn multiply(out: SliceMut<u64>, a: Slice<u64>, b: Slice<u64>, m: Slice<u64>, m0: u64)
```

Writes a·b·R⁻¹ mod m into `out`, for `a` below R and `b` below m: below m. `out`, `a`, `b` and `m` have the same
length n, from 1 to 128, and `m0` is `Montgomery.factor(m[0])`; panics otherwise, writing nothing.
Safety: the lengths are checked equal and at most 128 first; the runtime reads n limbs of `a`, `b` and `m`
and writes n of `out`, which the borrow rules keep apart from the others.

### Montgomery.square

```ceesafe
public fn square(out: SliceMut<u64>, a: Slice<u64>, m: Slice<u64>, m0: u64)
```

Writes a²·R⁻¹ mod m into `out`, for `a` below m: below m. As `multiply`, with `a` for both factors.
Safety: as `multiply`'s.

## enum SocketAddress

```ceesafe
public enum SocketAddress {
    V4([u8; 4], u16),
    V6([u8; 16], u16, u32),
}
```

An IPv4 or IPv6 endpoint: the address bytes in network order and the port; an IPv6 address also has its scope id
(0: none), which a link-local address needs to say which interface it is on.

### SocketAddress.port

```ceesafe
@neverPanics
fn port(borrow this) -> u16
```

### SocketAddress.withPort

```ceesafe
@neverPanics
fn withPort(borrow this, p: u16) -> SocketAddress
```

### SocketAddress.isLoopback

```ceesafe
@neverPanics
fn isLoopback(borrow this) -> bool
```

### SocketAddress.isUnspecified

```ceesafe
@neverPanics
fn isUnspecified(borrow this) -> bool
```

### SocketAddress.write

```ceesafe
@neverPanics
fn write(borrow this, w: borrow mut TextWriter)
```

Implements `SocketEndpoint`.

## interface SocketEndpoint

```ceesafe
public interface SocketEndpoint {
    fn port(borrow this) -> u16;
    fn withPort(borrow this, p: u16) -> SocketAddress;
    fn isLoopback(borrow this) -> bool;
    fn isUnspecified(borrow this) -> bool;
    fn write(borrow this, w: borrow mut TextWriter);
}
```

What every SocketAddress answers (ADR 0044 §3.1).

## struct SocketAddresses

```ceesafe
public struct SocketAddresses
```

The ways to make a SocketAddress: from text, and the well-known ones. (An enum has no functions of its own,
type-system.md §15.1, so they are here.)

### SocketAddresses.parse

```ceesafe
@neverPanics(trusted)
public fn parse(text: StringView) -> SocketAddress?
```

`a.b.c.d:port`, `[v6]:port` or `[v6%zone]:port`, where the zone is a number or an interface's name; null if
the text is not one.
Never panics: `close` and `colon` are the indexes of bytes that are there, and so is the byte after `close`; a
port has at most five digits.

### SocketAddresses.parseIp

```ceesafe
@neverPanics
public fn parseIp(text: StringView, port: u16) -> SocketAddress?
```

An address without a port (`127.0.0.1`, `::1`, `fe80::1%2`, `fe80::1%en0`) and `port`; null if the text is not
one.

### SocketAddresses.v4Any

```ceesafe
@neverPanics
public fn v4Any(port: u16) -> SocketAddress
```

### SocketAddresses.v6Any

```ceesafe
@neverPanics
public fn v6Any(port: u16) -> SocketAddress
```

### SocketAddresses.v4Loopback

```ceesafe
@neverPanics
public fn v4Loopback(port: u16) -> SocketAddress
```

### SocketAddresses.v6Loopback

```ceesafe
@neverPanics
public fn v6Loopback(port: u16) -> SocketAddress
```

## struct ListenOptions

```ceesafe
public struct ListenOptions {
    public backlog: u32;
    public reuseAddress: bool;
    public reusePort: bool;
    public v6Only: bool;
}
```

How a listener is made (ADR 0044 §3.2). `defaults()`: the platform's largest backlog, the address reusable (as
the runtime always did), no port sharing, and dual stack for an IPv6 address.

### ListenOptions.defaults

```ceesafe
@neverPanics
public fn defaults() -> ListenOptions
```

## struct IoParts

```ceesafe
public struct IoParts<region r>
```

A list of up to eight byte parts sent as one (ADR 0045 §3.1): an HTTP response's head and body, or a chunk's size
line, data and CRLF, in one system call and without a copy. It is a value built by copying, since a slice cannot be
an array element: `IoParts.of(head).then(body)`. Empty parts are allowed and send nothing.

### IoParts.of

```ceesafe
@neverPanics
public fn of(part: Slice<r, u8>) -> IoParts<r>
```

One part.

### IoParts.then

```ceesafe
@neverPanics
public fn then(this, part: Slice<r, u8>) -> IoParts<r>?
```

These parts and `part` after them, or null when there are eight already.

### IoParts.count

```ceesafe
@neverPanics
public fn count(borrow this) -> u32
```

How many parts (0 to 8; 0 only from `after`).

### IoParts.part

```ceesafe
@neverPanics
public fn part(this, i: u32) -> Slice<r, u8>
```

Part `i` (from 0); empty past the last.

### IoParts.totalLength

```ceesafe
public fn totalLength(borrow this) -> usize
```

The number of bytes in every part.

### IoParts.after

```ceesafe
@neverPanics(trusted)
public fn after(this, skip: usize) -> IoParts<r>
```

The bytes after the first `skip`, as parts: whole parts dropped, the part where byte `skip` falls cut. Empty
(no parts) from `totalLength()` on. What a write loop sends after a partial send.
Never panics: `left` is below the length of part `k` where it cuts it, or 0, and `k` is at most the eight parts.

## struct IoList

```ceesafe
public struct IoList<region r>
```

A list of byte parts sent as one, of any length (ADR 0314): a streamed response's buffers, sent in one system call
and without a copy. It grows in place: `var list = IoList.create(); list.push(head)?; list.push(body)?;`. Every part
has the list's region, so each buffer stays alive and unchanged while the list lives. Empty parts are kept and send
nothing. `AsyncTcpStream.writeList` sends it; one step gives the kernel at most the system's `IOV_MAX` parts.

### IoList.create

```ceesafe
@neverPanics
public fn create() -> IoList<r>
```

An empty list. It allocates on its first `push`.

### IoList.push

```ceesafe
@effects(alloc)
@neverPanics
public fn push(borrow mut this, part: Slice<r, u8>) -> Result<void, AllocError>
```

Adds `part` after the others.

### IoList.pushParts

```ceesafe
@effects(alloc)
@neverPanics
public fn pushParts(borrow mut this, parts: IoParts<r>) -> Result<void, AllocError>
```

Adds every part of `parts` after the others.

### IoList.count

```ceesafe
@neverPanics
public fn count(borrow this) -> u32
```

How many parts.

### IoList.part

```ceesafe
@neverPanics(trusted)
public fn part(borrow this, i: u32) -> Slice<r, u8>
```

Part `i` (from 0); empty past the last.
Safety: the address and length are a part's, pushed as a `Slice<r, u8>`; the region keeps its buffer borrowed,
so the bytes are still there and unchanged.

Never panics: `at` is twice a u32, and both words are there: that is compared first.

### IoList.totalLength

```ceesafe
public fn totalLength(borrow this) -> usize
```

The number of bytes in every part.

### IoList.clear

```ceesafe
@neverPanics
public fn clear(borrow mut this)
```

Removes every part; the list keeps its capacity.

## struct UdpOptions

```ceesafe
public struct UdpOptions {
    public reuseAddress: bool;
    public reusePort: bool;
    public v6Only: bool;
    public sendBuffer: u32;
    public recvBuffer: u32;
    public receiveEcn: bool;
    public receiveLocal: bool;
}
```

How a UDP socket is made (ADR 0050 §3.1). `defaults()`: no option set, the system's buffer sizes, and dual stack for
an IPv6 address.

### UdpOptions.defaults

```ceesafe
@neverPanics
public fn defaults() -> UdpOptions
```

## struct Datagram

```ceesafe
public struct Datagram {
    public length: usize;
    public from: SocketAddress;
    public truncated: bool;
}
```

What `AsyncUdpSocket.recvFrom` gives: the datagram's length in the buffer, where it came from, and whether it was
longer than the buffer (the rest is gone).

## struct PingReply

```ceesafe
public struct PingReply {
    public from: SocketAddress;
    public identifier: u16;
    public sequence: u16;
    public length: usize;
    public truncated: bool;
    public hopLimit: u8?;
}
```

An echo reply, from `AsyncPingSocket.recv` (ADR 0301).

## struct UdpReceived

```ceesafe
public struct UdpReceived {
    public length: usize;
    public truncated: bool;
    public from: SocketAddress;
    public to: SocketAddress?;
    public ecn: u8;
}
```

What `AsyncUdpSocket.recvMsg` gives (ADR 0050 §3.1).

## struct UdpMessage

```ceesafe
public struct UdpMessage<region r> {
    public parts: IoParts<r>;
    public to: SocketAddress;
    public from: SocketAddress?;
    public ecn: u8;
    public segmentSize: u16;
}
```

A datagram for `AsyncUdpSocket.sendMsg` (ADR 0050 §3.1): its parts (ADR 0045), where it goes, and optionally the
local address it leaves from, its ECN bits and a segment size.

## struct AsyncDns

```ceesafe
public struct AsyncDns
```

Name resolution for tasks (ADR 0048).

### AsyncDns.resolve

```ceesafe
@neverPanics
public async fn resolve(host: StringView, port: u16) -> Result<Vector<SocketAddress>, AsyncError>
```

The addresses of `host`, each with `port`: both families, in the resolver's order, duplicates removed, never
empty. A literal address is itself, at once. Otherwise the system's resolver runs on one of at most four
resolver threads while the task waits; a cancelled task returns `Err(Cancelled)` at once, and the lookup is left
to its thread. Errors are `AsyncError.Io`: `HostNotFound` (no such name, or no address for it; ADR 0060),
`TimedOut` (a temporary failure: try again), `InvalidInput` (an empty name, one over 253 bytes or with a NUL),
`OutOfMemory`, `Unsupported` (no resolver: CosmoOS, the interpreter for names other than `localhost` and the
reserved `.invalid` ones).
Safety: the runtime copies the name during the start; the lookup's record is the runtime's, ended once by
`DnsLookup`'s drop, so no path leaves it or ends it twice.

## struct NetworkAddress

```ceesafe
public struct NetworkAddress {
    public interfaceName: String;
    public interfaceIndex: u32;
    public address: SocketAddress;
    public prefixLength: u8;
    public up: bool;
    public loopback: bool;
}
```

One of the machine's IP addresses, on one network interface (ADR 0276).

## struct NetworkInterfaces

```ceesafe
public struct NetworkInterfaces
```

The machine's network interfaces (ADR 0276): what a peer-to-peer protocol offers as its own addresses, such as
ICE's host candidates.

### NetworkInterfaces.addresses

```ceesafe
public fn addresses() -> Result<Vector<NetworkAddress>, IoError>
```

Every IPv4 and IPv6 address of every interface, in the system's order: `getifaddrs` on macOS, Linux, the BSDs,
Android (API level 24 and later) and iOS, `GetAdaptersAddresses` on Windows. `Err(Unsupported)` where there is
no such call (CosmoOS userland, an older Android). The interpreter answers 127.0.0.1 and ::1 on "lo", up.
Safety: the runtime writes at most `capacity` bytes into the vector's storage, and says how many it needs.

## enum NotificationError

```ceesafe
public enum NotificationError {
    Unsupported,
    InvalidInput,
    Denied,
    Failed,
}
```

Why a notification call failed.

## struct Notifications

```ceesafe
public struct Notifications
```

The system's notifications (ADR 0243): each blocks until the system has it, and may be called from any thread but
the window's, whose run loop the system's answers need.

An `id` is 1 to 64 ASCII letters, digits, `.`, `-`, `_` and `:`; a `title` at most 256 bytes and a `body` at most
4,096 bytes, neither with a zero byte.

```
Notifications.requestPermission()?;                    // once, before the first
Notifications.show("chat:42", "Bob", "Are you there?")?;
Notifications.clear("chat:42")?;                       // read now
```

Android: one channel named after the app, high importance; the app declares `POST_NOTIFICATIONS`. iOS, and a
bundled macOS app: `UNUserNotificationCenter`; nothing is shown while the app is in the foreground. A tap opens the
app, and `opened` gives its id (ADR 0325). `CEESAFE_NOTIFICATIONS_DUMP=<file>` appends the calls to the file
instead, natively on every system, for tests. Under `ceesafec run --interp` every call is `Unsupported`.

### Notifications.requestPermission

```ceesafe
public fn requestPermission() -> Result<void, NotificationError>
```

Asks the user, once, whether the app may notify: `Ok` when it may, `Denied` when not.
Safety: the runtime call takes no memory of the program's.

### Notifications.show

```ceesafe
public fn show(id: StringView, title: StringView, body: StringView) -> Result<void, NotificationError>
```

Shows a notification, replacing the one shown with the same `id`.
Safety: the runtime reads the views during the call only.

### Notifications.clear

```ceesafe
public fn clear(id: StringView) -> Result<void, NotificationError>
```

Removes the notification `id`; `Ok` when there is none.
Safety: the runtime reads the view during the call only.

### Notifications.opened

```ceesafe
public fn opened() -> String?
```

The id of a notification the user tapped (ADR 0325), as `show` was given it; null when no tap waits. Each tap
once, oldest first (eight wait at most). It never waits, and may be called from any thread, the window's too:
a program asks once a frame, or as it comes to the foreground. iOS: the runtime's delegate of
`UNUserNotificationCenter` (a tap on `IncomingCalls.offer`'s notice is also that call's `Answered`); Android:
CeeUI's `CallChoice`, or the intent that started the app; elsewhere null. `CEESAFE_NOTIFICATIONS_OPENED=<id>`
makes the run's first call give that id, for tests.
Safety: the runtime writes at most `capacity` bytes into the buffer.

## interface OrderKey

```ceesafe
public interface OrderKey<K> {
    fn compareKey(borrow this, other: borrow K) -> i32;
}
```

A key of an OrderedMap (ADR 0075 §2.4): `K: OrderKey<K>`, since an interface has no `Self`. The order must be total
and consistent: `a.compareKey(b)` is negative, zero or positive as `b.compareKey(a)` is positive, zero or negative.

## fn deriveCompare

```ceesafe
@neverPanics
public fn deriveCompare<K: OrderKey<K>>(a: borrow K, b: borrow K) -> i32
```

`a.compareKey(b)`: what a derived `compareKey` does for each field (ADR 0087 §2.3). A field type without an
`OrderKey` is N0268 at the `@derive`.

## struct OrderedCursor

```ceesafe
public struct OrderedCursor
```

A position in an OrderedMap: a node, a slot in it, and the map's version when the cursor was made. A cursor is
read through its map (`keyAt`, `valueAt`); one used after the map changed panics.

## struct OrderedMap

```ceesafe
public struct OrderedMap<K: OrderKey<K>, V>
```

A map whose iteration order is its keys' order (ADR 0075 §2.4): a B-tree of minimum degree 16 (at most 31 entries
a node), its nodes in one arena vector and linked by index, so it needs no `unsafe`. A put past the last key or
before the first splits the full nodes on its path unevenly, 29 entries to 1 with the one on the key's side (ADR
0194 §2.4), so a map loaded in key order, either way, ends up nearly full rather than half empty. Ordered access is through
cursors (`first`, `last`, `seek`, `seekAfter`, `next`, `previous`); a put, a removal or a clear changes the map's
version, and a cursor made before it panics when used ("ordered map changed under a cursor"). Only `put`
allocates; a failed `put` leaves the map as it was.

### OrderedMap.create

```ceesafe
@neverPanics
public fn create() -> OrderedMap<K, V>
```

An empty map. It allocates nothing until the first put.

### OrderedMap.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

How many entries.

### OrderedMap.isEmpty

```ceesafe
@neverPanics
public fn isEmpty(borrow this) -> bool
```

Whether there are none.

### OrderedMap.get

```ceesafe
@neverPanics(trusted)
public fn get(borrow this, key: borrow K) -> borrow(this) V?
```

The value of `key`, if it is there.
Never panics: `find` gives the place of an entry that is there.

### OrderedMap.getMut

```ceesafe
@neverPanics(trusted)
public fn getMut(borrow mut this, key: borrow K) -> borrow mut(this) V?
```

The same, to change it. Changing a value does not change the map's version.
Never panics: `find` gives the place of an entry that is there.

### OrderedMap.contains

```ceesafe
@neverPanics
public fn contains(borrow this, key: borrow K) -> bool
```

Whether `key` is there.

### OrderedMap.put

```ceesafe
public fn put(borrow mut this, key: K, value: V) -> Result<V?, AllocError>
```

Puts `value` at `key`: the old value if the key was there, else null. A failure leaves the map as it was. The
nodes a put may need are allocated before anything changes.

### OrderedMap.remove

```ceesafe
public fn remove(borrow mut this, key: borrow K) -> V?
```

Takes `key` out: its value, or null. The descent keeps every node it enters above the minimum, borrowing from a
sibling or else merging (CLRS's B-TREE-DELETE), so the tree stays balanced. Nothing allocates.

### OrderedMap.clear

```ceesafe
@neverPanics
public fn clear(borrow mut this)
```

Takes every entry out and frees the nodes.

### OrderedMap.first

```ceesafe
@neverPanics(trusted)
public fn first(borrow this) -> OrderedCursor?
```

The least entry, or null if the map is empty.
Never panics: the map has an entry, so its root is there, and a node that is not a leaf has a child.

### OrderedMap.last

```ceesafe
@neverPanics(trusted)
public fn last(borrow this) -> OrderedCursor?
```

The greatest entry, or null if the map is empty.
Never panics: the map has an entry, so its root is there; a node that is not a leaf has a child, and a leaf of a
map that is not empty has a key.

### OrderedMap.seek

```ceesafe
@neverPanics(trusted)
public fn seek(borrow this, key: borrow K) -> OrderedCursor?
```

The first entry whose key is not before `key`, or null if there is none.
Never panics: as for `find`.

### OrderedMap.seekAfter

```ceesafe
@neverPanics(trusted)
public fn seekAfter(borrow this, key: borrow K) -> OrderedCursor?
```

The first entry whose key comes after `key`, or null if there is none.
Never panics: as for `find`: `upperBound` too gives at most the number of keys.

### OrderedMap.next

```ceesafe
public fn next(borrow this, at: OrderedCursor) -> OrderedCursor?
```

The entry after `at`'s, or null at the end.

### OrderedMap.previous

```ceesafe
public fn previous(borrow this, at: OrderedCursor) -> OrderedCursor?
```

The entry before `at`'s, or null at the start.

### OrderedMap.keyAt

```ceesafe
public fn keyAt(borrow this, at: OrderedCursor) -> borrow(this) K
```

The key at `at`.

### OrderedMap.valueAt

```ceesafe
public fn valueAt(borrow this, at: OrderedCursor) -> borrow(this) V
```

The value at `at`.

### OrderedMap.valueAtMut

```ceesafe
public fn valueAtMut(borrow mut this, at: OrderedCursor) -> borrow mut(this) V
```

The value at `at`, to change it. Changing a value does not change the map's version.

## struct PhotoSize

```ceesafe
public struct PhotoSize {
    public w: u32;
    public h: u32;
}
```

A photo's size in pixels, as `PhotoFile.shrink` wrote it.

## struct PhotoFile

```ceesafe
public struct PhotoFile
```

Photos as files (ADR 0266).

```
// A camera's 12 megapixels made a chat photo: 1600 pixels at most, JPEG at 0.82, upright, no metadata.
let size = PhotoFile.shrink("IMG_0042.HEIC", "photo.jpg", 1600, 0.82)?;
// A video's first frame, for its bubble (ADR 0273).
let frame = PhotoFile.videoFrame("clip.mp4", "clip.jpg", 640, 0.8)?;
```

### PhotoFile.shrink

```ceesafe
public fn shrink(from: StringView, to: StringView, longest: u32, quality: f32) -> Result<PhotoSize, IoError>
```

Reads the photo at `from` (JPEG, PNG, HEIC: what the system decodes), turns it upright (its EXIF orientation
applied to the pixels), scales it so its longest side is at most `longest` pixels (never larger), and writes it
to `to` as a JPEG at `quality` (0 to 1), without the photo's metadata (where it was taken, the camera). The new
size. macOS and iOS: ImageIO; Android: BitmapFactory and Bitmap.compress; Windows: WIC. `Unsupported` where the system has no
codec CeeSafe uses (Linux, FreeBSD, a program on Android with no window, the interpreter);
`NotFound` when `from` is not there; `InvalidInput` when it is no photo the system reads, or `longest` is 0;
`Other(5)` when the JPEG could not be written.
Safety: the runtime reads the two paths during the call and writes the two sizes.

### PhotoFile.videoFrame

```ceesafe
public fn videoFrame(from: StringView, to: StringView, longest: u32, quality: f32) -> Result<PhotoSize, IoError>
```

Writes the first frame of the video at `from` (MP4, MOV: what the system plays) to `to` as a JPEG at `quality`
(0 to 1), upright (the video's rotation applied), its longest side at most `longest` pixels: a video's thumbnail
(ADR 0273). The frame's size. macOS and iOS: AVFoundation's AVAssetImageGenerator; Android:
MediaMetadataRetriever. `Unsupported` elsewhere (Windows, Linux, FreeBSD, a program on Android with no window);
`NotFound` when `from` is not there; `InvalidInput` when it is no video the system reads; `Other(5)` when the
JPEG could not be written.

## struct VideoFile

```ceesafe
public struct VideoFile
```

Videos as files (ADR 0374).

```
// A camera's minute, a hundred MB, made a chat's: 1280 pixels at most, the whole of it.
if (VideoFile.milliseconds("IMG_0043.MOV")? > 3000) {
    VideoFile.shrink("IMG_0043.MOV", "clip.mp4", 1280, 0)?;
}
```

### VideoFile.milliseconds

```ceesafe
public fn milliseconds(from: StringView) -> Result<u64, IoError>
```

How long the video at `from` plays, in milliseconds. macOS and iOS: AVFoundation; Android:
MediaMetadataRetriever. `Unsupported` elsewhere (Windows, Linux, FreeBSD, a program on Android with no window);
`NotFound` when `from` is not there; `InvalidInput` when it is no video the system reads.
Safety: the runtime reads the path during the call and writes the length.

### VideoFile.shrink

```ceesafe
public fn shrink(from: StringView, to: StringView, longest: u32, seconds: u32) -> Result<void, IoError>
```

Encodes the video at `from` again as an MP4 at `to` (replaced when it is there): its longest side at most
`longest` pixels (640 at the least, and never enlarged), only its first `seconds` when that is not 0, ready to
be played as it arrives, and without where it was taken. It takes a part of the time the video plays: call it
off the window's thread. The result can be larger than a video that was small already: compare the two.
macOS and iOS: AVFoundation's AVAssetExportSession. `Unsupported` elsewhere; `NotFound` when `from` is not
there; `InvalidInput` when it is no video the system reads, `longest` is 0, or `to` is `from`; `Other(5)` when
it could not be encoded or written (also when an iOS app leaves the screen meanwhile), and `to` is not there.
Safety: the runtime reads the two paths during the call.

## enum PushError

```ceesafe
public enum PushError {
    Unsupported,
    Denied,
    Failed,
}
```

Why no push token came.

## enum PushService

```ceesafe
public enum PushService {
    Apns,
    Fcm,
}
```

The push service a token is for.

## struct PushToken

```ceesafe
public struct PushToken {
    public service: PushService;
    public token: String;
    public sandbox: bool;
}
```

This device's token, and where a server sends to it.

## struct Push

```ceesafe
public struct Push
```

The system's push service (ADR 0244).

```
let device = Push.register()?;          // once a run: the token may change
// send device.token (and device.sandbox) to the app's server
```

iOS: the app registers with APNs (its signing must grant `aps-environment`: CeeUI's packer's `--push`) and the
token comes from Apple; the user's permission to show notifications is `Notifications.requestPermission`'s.
`CEESAFE_PUSH_TOKEN=<text>` is the token instead, natively on every system, for tests (`apns:HEX`,
`apns-sandbox:HEX` or `fcm:TOKEN`). Under `ceesafec run --interp` it is `Unsupported`.

### Push.register

```ceesafe
public fn register() -> Result<PushToken, PushError>
```

Registers with the system's push service and returns this device's token. It blocks until the service answers
(30 seconds at most) and may be called from any thread but the window's.
Safety: the runtime writes at most the buffer's length.

## struct PushRequest

```ceesafe
public struct PushRequest {
    public title: String;
    public body: String;
    public payload: String;
}
```

A push a notification service extension was handed (ADR 0246), to show as it is or rewritten (`deliver`).

## struct NotificationExtension

```ceesafe
public struct NotificationExtension
```

A notification service extension's side of the system (ADR 0246): on iOS, a program built into the app's
`PlugIns/<name>.appex` (CeeUI's packer's `--extension`) runs its `main` while the extension lives and is handed each
push that carries `mutable-content` before the system shows it; it shows what `deliver` gives, or the push as it
came when the system's time (about 30 seconds) runs out. On Android (ADR 0263) the same program, packed beside the
app's (`--extension` with `--firebase`), runs in a process of its own, to which the app's Firebase service hands
each push while the app is not running (its payload: the data as JSON); one not delivered within 8 seconds is shown
as it came. Elsewhere, and in an app, `Unsupported`.
`CEESAFE_PUSH_REQUEST=<file>` is one push instead, on every system (its title, body and payload JSON on three
lines); a delivery is appended to `CEESAFE_NOTIFICATIONS_DUMP` as `deliver TITLE<TAB>BODY`.

```
loop {
    match (NotificationExtension.next(60000)?) {
        Some(push) => { NotificationExtension.deliver(push, "Bob", "the decrypted text")?; }
        null => {}
    }
}
```

### NotificationExtension.next

```ceesafe
public fn next(milliseconds: u32) -> Result<PushRequest?, PushError>
```

The next push, within `milliseconds`, or null when none came.
Safety: the runtime writes at most the buffer's length, and the id.

### NotificationExtension.deliver

```ceesafe
public fn deliver(request: borrow PushRequest, title: StringView, body: StringView) -> Result<void, PushError>
```

Shows the push with `title` (the push's own when empty) and `body`; `Failed` when its time already ran out
(the system showed it as it came).
Safety: the runtime reads the views during the call only.

## struct AppGroup

```ceesafe
public struct AppGroup
```

An App Group's shared folder (ADR 0246): on Apple's systems the folder an app and its extensions both reach, for
the group they are signed with (`group.com.example.app`); on Android, which has no groups, the app's files folder,
which the app and its notification extension's process share (ADR 0263); null where there is none (not signed for
it, or another system).

### AppGroup.folder

```ceesafe
public fn folder(group: StringView) -> String?
```

Safety: the runtime reads the name during the call only, and writes at most the buffer's length.

## enum CloudState

```ceesafe
public enum CloudState {
    Missing,
    Coming,
    Here,
    Sent,
}
```

Where a file of a `CloudFolder` is.

## struct CloudFolder

```ceesafe
public struct CloudFolder
```

An iCloud container's folder (ADR 0373): files an app puts there are kept in the person's own iCloud, where they
outlive the app and reach their other devices. Read and written as any file; the system does the rest.

### CloudFolder.folder

```ceesafe
public fn folder(container: StringView) -> String?
```

The folder of `container` (`iCloud.com.example.app`), made at the first call, which may take seconds: not for
the window's thread. Null where there is none: the person is not signed in to iCloud or keeps it from the app,
the app is not signed for the container, or the system is not Apple's. Files under its `Documents` are shown in
the Files app, others are not.
Safety: the runtime reads the name during the call only, and writes at most the buffer's length.

### CloudFolder.fetch

```ceesafe
public fn fetch(path: StringView) -> CloudState?
```

Where the file at `path` in a container's folder is, asking for it when it is not here: called again until it
is `Here` or `Sent`, and then read. Null for a path that is in no container, or where there is no iCloud.
Safety: the runtime reads the path during the call only.

## enum SecretError

```ceesafe
public enum SecretError {
    Unsupported,
    InvalidInput,
    Locked,
    Denied,
    Failed,
}
```

Why a call to the secret store failed.

## struct Secrets

```ceesafe
public struct Secrets
```

The system's store for an app's secrets (ADR 0242): kept encrypted by the system, readable by this app only, and
never carried to another device. Every call blocks and may be made from any thread.

`app` names the app's own set, as `Directory.appData`'s name names its folder: not empty, no `/` or `\`, not `.`
or `..`, at most 128 bytes. A secret's `name` is 1 to 128 ASCII letters, digits, `.`, `-` and `_`, not `.` or
`..`.

```
Secrets.write("Marivil", "token", token.bytes())?;
match (Secrets.read("Marivil", "token")?) {
    Some(bytes) => {}  // kept since an earlier run
    null => {}         // never written, or removed
}
```

macOS and iOS: a keychain item (service `app`, account `name`), this device only, readable after the first
unlock. Android: sealed with an AES-256-GCM key in the Android Keystore, in the app's no-backup folder. Windows:
DPAPI, for the current user, in `%LOCALAPPDATA%\<app>\secrets`. `CEESAFE_SECRETS_DIR=<folder>` keeps them as plain
files in that folder instead, natively on every system, for tests. Under `ceesafec run --interp` every call is
`Unsupported`.

### Secrets.valueLimit

```ceesafe
@neverPanics
public fn valueLimit() -> usize
```

The largest value `Secrets.write` takes, in bytes (65,536): a store for keys and tokens, not documents.

### Secrets.read

```ceesafe
public fn read(app: StringView, name: StringView) -> Result<Vector<u8>?, SecretError>
```

The secret `name` of `app`, or `null` when there is none.
Safety: the runtime reads the names during the call only, and writes at most the buffer's length.

### Secrets.write

```ceesafe
public fn write(app: StringView, name: StringView, value: Slice<u8>) -> Result<void, SecretError>
```

Makes the secret `name` of `app`, or replaces it; a reader sees the old value or the new, never part of one.
Safety: the runtime reads the names and the value during the call only.

### Secrets.remove

```ceesafe
public fn remove(app: StringView, name: StringView) -> Result<void, SecretError>
```

Removes the secret `name` of `app`; `Ok` when there was none.
Safety: the runtime reads the names during the call only.

### Secrets.readIn

```ceesafe
public fn readIn(group: StringView, app: StringView, name: StringView) -> Result<Vector<u8>?, SecretError>
```

`read`, in the keychain group `group` shared with the app's extensions (ADR 0246): on Apple's systems an App
Group (`group.com.example.app`) or a team-prefixed keychain group the app and its extensions are signed with;
elsewhere the group changes nothing (an app's secrets are its own there). `group` is 1 to 256 bytes.
Safety: the runtime reads the names during the call only, and writes at most the buffer's length.

### Secrets.writeIn

```ceesafe
public fn writeIn(
    group: StringView,
    app: StringView,
    name: StringView,
    value: Slice<u8>,
) -> Result<void, SecretError>
```

`write`, in the shared keychain group `group` (`readIn`).
Safety: the runtime reads the names and the value during the call only.

### Secrets.removeIn

```ceesafe
public fn removeIn(group: StringView, app: StringView, name: StringView) -> Result<void, SecretError>
```

`remove`, in the shared keychain group `group` (`readIn`).
Safety: the runtime reads the names during the call only.

## enum KeyAttestation

```ceesafe
public enum KeyAttestation {
    None,
    AndroidKeyChain,
    AppleAppAttest,
}
```

How a new device key's hardware vouches for it (ADR 0275).

## struct DeviceKeyInfo

```ceesafe
public struct DeviceKeyInfo {
    public publicKey: Vector<u8>;
    public created: bool;
    public hardware: bool?;
    public attestation: KeyAttestation;
    public certificates: Vector<Vector<u8>>;
    public appAttest: Vector<u8>;
}
```

A device key's public half and how it was found (ADR 0275).

## struct DeviceKey

```ceesafe
public struct DeviceKey
```

A device's own signing key (ADR 0275; type-system.md §26.21): a P-256 key the system makes and keeps in hardware
where it can (the Secure Enclave, Android's StrongBox or TEE), whose private half never leaves it: it signs, and
its public half is what a server enrolls. Not bound to the user's presence: it signs in the background. Every call
blocks and may be made from any thread; `app` and `name` are as for `Secrets`.

```
let key = DeviceKey.obtain("Marivil", "device", nonce.bytes())?;   // made the first time, attested then
let signature = DeviceKey.sign("Marivil", "device", payload)? ?? { return reenroll(); };
```

macOS and iOS: the Secure Enclave, tagged "<app>.<name>", after the first unlock, this device only (a key in the
keychain where the Enclave cannot hold it: an unsigned macOS program, a simulator); a new key is attested with App
Attest where the app may. Android: the Android Keystore, alias "ceesafe.key.<app>.<name>", its attestation chain
carrying the challenge. An empty `app` names the key by `name` alone, the tag or alias as the system keeps it: a key
another program of the same app made, such as the version an app replaces. Windows, Linux, FreeBSD, `CEESAFE_SECRETS_DIR` and the interpreter: `Unsupported`.

### DeviceKey.obtain

```ceesafe
public fn obtain(app: StringView, name: StringView, challenge: Slice<u8>) -> Result<DeviceKeyInfo, SecretError>
```

The key, made when there is none: a new key is attested over `challenge` (a server's nonce); an empty
challenge asks for no attestation.
Safety: the runtime reads the names and the challenge during the call, and writes at most the buffer's length.

### DeviceKey.publicKey

```ceesafe
public fn publicKey(app: StringView, name: StringView) -> Result<Vector<u8>?, SecretError>
```

The key's public half (SPKI, DER), or null when there is none. Never makes one.
Safety: as obtain.

### DeviceKey.sign

```ceesafe
public fn sign(app: StringView, name: StringView, message: Slice<u8>) -> Result<Vector<u8>?, SecretError>
```

`message` signed with the key: ECDSA P-256 with SHA-256, DER; null when there is no key.
Safety: as obtain.

### DeviceKey.remove

```ceesafe
public fn remove(app: StringView, name: StringView) -> Result<void, SecretError>
```

Removes the key (nothing when there is none).
Safety: as obtain.

## struct SharedMemory

```ceesafe
@noncopy
public struct SharedMemory {
    drop { … }
}
```

Memory that two processes which share nothing else both reach, by a name one tells the other.

```
let counters = SharedMemory.create("myserver-counters", 4096)?;   // the parent
let counters = SharedMemory.open("myserver-counters")?;           // each child, told the name
counters.word(3).fetchAdd(1);
```

What it gives safely is 64-bit atomic words: what two processes can read and write with no rule between them.
It starts as zeros and its size is fixed. It is mapped at another address in each process, so what is kept in
it is numbers and offsets, never a pointer, a `Box` or a view. Dropping the value unmaps the memory; dropping
the one `create` returned also removes the name, and the memory lives until the last process lets go of it. A
creator that is killed leaves its name behind on POSIX: `remove` takes it.

A name is 1 to 30 bytes of letters, digits, `.`, `_` and `-`, and is the user's (the session's on Windows): a
program picks one that is its own, with `Process.id()` in it. Hosted, on Linux, macOS, FreeBSD and Windows;
`Unsupported` elsewhere and under `ceesafec run --interp`.

### SharedMemory.create

```ceesafe
@neverPanics
public fn create(name: StringView, bytes: usize) -> Result<SharedMemory, IoError>
```

Makes memory of at least `bytes` bytes, zeroed, under `name`. `AlreadyExists` if the name is taken;
`InvalidInput` for a name that is not one, or for no bytes.

### SharedMemory.anonymous

```ceesafe
@neverPanics
public fn anonymous(bytes: usize) -> Result<SharedMemory, IoError>
```

Memory of at least `bytes` bytes, zeroed, with no name: for a child to be handed (`Handover.memory`, ADR
0173), which is the only way another process reaches it. `InvalidInput` for no bytes.
Safety: the runtime writes the three words of `out`.

### SharedMemory.open

```ceesafe
@neverPanics
public fn open(name: StringView) -> Result<SharedMemory, IoError>
```

Maps the memory made under `name`, all of it. `NotFound` if there is none.

### SharedMemory.remove

```ceesafe
@neverPanics
public fn remove(name: StringView) -> Result<void, IoError>
```

Removes a name, for one a process that was killed left behind; the memory goes when the last process that
maps it lets go. `NotFound` if there is no such name, and always on Windows, where none is ever left.
Safety: the runtime reads the name during the call.

### SharedMemory.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

Its size in bytes: what `create` was asked for, rounded up to the system's pages.

### SharedMemory.words

```ceesafe
@neverPanics
public fn words(borrow this) -> usize
```

How many 64-bit words it holds.

### SharedMemory.word

```ceesafe
public fn word(borrow this, index: usize) -> borrow AtomicU64
```

Word `index`, as an atomic. Panics if `index >= words()`.
Safety: the word is inside the mapping, which lives as long as this value, is aligned (a mapping starts on
a page) and is only ever read and written as an atomic through this function.

### SharedMemory.address

```ceesafe
@neverPanics
public fn address(borrow this) -> *mut u8
```

The mapping's address, for code with a layout and a protocol of its own. Reading or writing through it is
`unsafe`: another process may write the same bytes at any moment.

## struct StandardInput

```ceesafe
public struct StandardInput
```

Standard input as a `Reader`: `Console.input()`. It holds nothing, so any number may exist; each reads standard
input as `Console.read` does.

### StandardInput.read

```ceesafe
@neverPanics
fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>
```

Implements `Reader`.

## struct StandardOutput

```ceesafe
public struct StandardOutput
```

Standard output as a `Writer`: `Console.output()`. It holds nothing, so any number may exist; what it writes keeps
its order with `Console.write`, and `flush` is `Console.flush()`.

### StandardOutput.write

```ceesafe
@neverPanics
fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>
```

### StandardOutput.flush

```ceesafe
@neverPanics
fn flush(borrow mut this) -> Result<void, IoError>
```

Implements `Writer`.

## struct StandardError

```ceesafe
public struct StandardError
```

Standard error as a `Writer`: `Console.error()`. It holds nothing, so any number may exist; as
`Console.writeError`, it flushes standard output before each write, and standard error is not buffered.

### StandardError.write

```ceesafe
@neverPanics
fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>
```

Implements `Writer`.

## struct ConsoleText

```ceesafe
public struct ConsoleText
```

`Console.format` and `Console.formatLine` (ADR 0350 §2.1): a `TextSink` over standard output, and over standard
error for `formatError` and `formatErrorLine`, written as `Console.write` and `Console.writeError` write.

### ConsoleText.output

```ceesafe
@neverPanics
public fn output() -> ConsoleText
```

Standard output.

### ConsoleText.errors

```ceesafe
@neverPanics
public fn errors() -> ConsoleText
```

Standard error.

### ConsoleText.end

```ceesafe
@neverPanics
public fn end(this)
```

The end of one `format`: nothing is held.

### ConsoleText.put

```ceesafe
@neverPanics
fn put(borrow mut this, text: StringView)
```

Implements `TextSink`.

## struct ThreadServices

```ceesafe
public struct ThreadServices
```

Thread services that are not a thread's own (ADR 0222): `Thread.sleep(ms)` is the checker's name for
ThreadServices.sleep(ms), as `Console.flush()` is HostServices.flush().

### ThreadServices.sleep

```ceesafe
@neverPanics
public fn sleep(ms: u64)
```

`Thread.sleep(ms)`: the calling thread waits at least `ms` milliseconds; 0 returns at once. It blocks the
thread, so an async function cannot call it (its effect is `sleep`): a task waits with `Timer.sleep(ms)`.
Safety: the runtime only waits.

### ThreadServices.cpuCount

```ceesafe
@neverPanics
public fn cpuCount() -> u32
```

`Thread.cpuCount()`: how many CPUs this process may run on, at least 1 (ADR 0237): on Linux those in its
affinity mask (so `taskset` and a container's cpuset count, a CPU-time quota does not), elsewhere the online
ones. Asked of the system each time; it never waits. The interpreter runs one thread at a time and answers 1.
Safety: the runtime only reads the system's count.

## struct Mutex

```ceesafe
@threadSafe
@noncopy
public struct Mutex<T: Send> {
    drop { … }
}
```

Mutual exclusion: the data is reached only through a guard, which one thread holds at a time.

### Mutex.create

```ceesafe
@neverPanics
public fn create(data: T) -> Result<Mutex<T>, AllocError>
```

A mutex holding `data`; its platform lock is allocated.
Safety: a null lock is reported, never stored.

### Mutex.constant

```ceesafe
@constant
@neverPanics
public fn constant(data: T) -> Mutex<T>
```

A mutex holding `data`, as a static initialiser when `data` is one (type-system.md §39.4):
`static TABLE: Mutex<Vector<u64>> = Mutex<Vector<u64>>.constant(Vector<u64>.empty());`. Its platform lock is
allocated at its first use, where running out of memory panics: `create` reports it instead.

### Mutex.lock

```ceesafe
public fn lock(borrow this) -> MutexGuard<T>
```

Waits for the lock; the guard lends the data until it is dropped. It panics (`PanicKind.Poisoned`) if an
isolated task that held the lock trapped (ADR 0175 §2.6): the data may break its invariant. `recover` is for
code that can repair it.
Safety: `raw` is the lock made in create, destroyed only in drop, when no guard can be live (B-rules).

### Mutex.recover

```ceesafe
public fn recover(borrow this) -> MutexGuard<T>
```

`lock`, whether or not the mutex is poisoned: `guard.poisoned()` says which, and `guard.heal()` clears the
mark once the data is whole again.
Safety: as `lock`.

### Mutex.tryRecover

```ceesafe
public fn tryRecover(borrow this) -> MutexGuard<T>?
```

`tryLock`, whether or not the mutex is poisoned: for async code, which cannot wait for a lock.
Safety: as `tryLock`.

### Mutex.tryLock

```ceesafe
public fn tryLock(borrow this) -> MutexGuard<T>?
```

The guard if no thread holds the lock, else null, at once: it never waits (ADR 0112). The thread that holds
the lock gets null too. It has no effect, so async code may call it.
Safety: as `lock`; the guard exists only when the lock was taken.

## struct MutexGuard

```ceesafe
public struct MutexGuard<region r, T: Send> {
    drop { … }
}
```

Holding a Mutex: `data()` lends the protected value; dropping the guard unlocks.

### MutexGuard.data

```ceesafe
@neverPanics
public fn data(borrow mut this) -> borrow mut T
```

Safety: the guard holds the lock, so no other thread reaches the cell's contents, and the loan ends before the
guard's drop (a RawCell's contents may change while the mutex is shared, §41.1).

### MutexGuard.poisoned

```ceesafe
@neverPanics
public fn poisoned(borrow this) -> bool
```

Whether an isolated task that held the lock trapped, and nothing has healed it since (ADR 0175 §2.6).

### MutexGuard.heal

```ceesafe
@neverPanics
public fn heal(borrow this)
```

Clears the mark: the data is whole again.

## struct Arc

```ceesafe
@threadSafe
@noncopy
public struct Arc<T: Share> {
    drop { … }
}
```

Shared ownership across threads: each clone is an owner, and the last owner's drop destroys the value.

### Arc.create

```ceesafe
@neverPanics
public fn create(value: T) -> Result<Arc<T>, AllocError>
```

Safety: the pointer comes from Box.intoRaw and is given back once, by the last owner's drop.

### Arc.clone

```ceesafe
@neverPanics
public fn clone(borrow this) -> Arc<T>
```

Another owner of the same value.
Safety: this owner keeps the value alive while the count is raised.

### Arc.get

```ceesafe
@neverPanics
public fn get(borrow this) -> borrow T
```

The shared value, for as long as this owner is borrowed.
Safety: the value lives while any owner does; T is Share, so shared references to it may cross threads.

### Arc.getMut

```ceesafe
@neverPanics
public fn getMut(borrow mut this) -> (borrow mut T)?
```

The value, to change in place, when this is its only owner (ADR 0224); null while another owner exists, which
may be reading it on another thread. Values that several owners change go in a `Mutex`: `Arc<Mutex<T>>`.
Safety: a count of one is this owner alone. No other owner can appear while it is borrowed exclusively, since
only an owner makes another (`clone`, through a borrow of it), and Arc has no weak references. The load is
sequentially consistent, so it is ordered after every earlier owner's drop, as the last owner's drop is.

## enum SpawnError

```ceesafe
public enum SpawnError {
    Resources,
}
```

Why Thread.spawn failed: the thread, its record or its closure could not be allocated (type-system.md §38.2).

## struct OnceLock

```ceesafe
@threadSafe
@noncopy
public struct OnceLock<T: Send + Share>
```

A value written at most once and then read from any thread (§38.3, ADR 0096): `OnceCell` (lib/core, §41.4) for
values that threads share. Empty at first, then full for as long as the lock is shared, lending `borrow T`. One
thread runs an initialiser at a time, under one lock for the process; a thread that finds a full cell reads it
with one atomic load and takes no lock. A full cell changes only through an exclusive borrow (`take`, `getMut`).
The state is one byte: 0 empty, 1 the initialiser is running, 2 full.

### OnceLock.create

```ceesafe
@neverPanics
public fn create() -> OnceLock<T>
```

An empty cell.

### OnceLock.constant

```ceesafe
@constant
@neverPanics
public fn constant() -> OnceLock<T>
```

An empty cell, as a static initialiser (type-system.md §39.4): `static CONFIG: OnceLock<Config> =
OnceLock<Config>.constant();`, filled once with `getOrInit` or `tryInit`.

### OnceLock.get

```ceesafe
@neverPanics
public fn get(borrow this) -> borrow T?
```

The value, or null while the cell is empty.

### OnceLock.getOrInit

```ceesafe
public fn getOrInit(borrow this, init: borrow mut fn() -> T) -> borrow(this) T
```

The value; an empty cell runs `init` and stores its result first. Threads that arrive while another runs
`init` wait for it and read its value. Panics if `init` asks this cell for its value ("cell initialised
recursively").
Safety: the write happens under the lock with the state 0 seen there, so no reference to the contents has
been lent and no other thread writes; the old contents are null and need no drop. The lock is released on
every path.

### OnceLock.tryInit

```ceesafe
public fn tryInit<E>(borrow this, init: borrow mut fn() -> Result<T, E>) -> Result<void, E>
```

Fills an empty cell from an initialiser that can fail: on `Err` the cell stays empty and the error is
returned. A full cell is left as it is, and `init` does not run. `get` or `getOrInit` then lends the value.
Panics as getOrInit.
Safety: as getOrInit.

### OnceLock.set

```ceesafe
@neverPanics
public fn set(borrow this, value: T) -> Result<void, T>
```

Stores `value` in an empty cell. A cell that is full, or whose initialiser is running, gives the value back.
Safety: as getOrInit.

### OnceLock.getMut

```ceesafe
@neverPanics
public fn getMut(borrow mut this) -> (borrow mut T)?
```

The value, for as long as the cell is borrowed exclusively; null while the cell is empty.

### OnceLock.take

```ceesafe
@neverPanics
public fn take(borrow mut this) -> T?
```

The value, leaving the cell empty: no reference to it can be live while the cell is borrowed exclusively.
Safety: the contents are read out and null written in their place, so they have one owner.

### OnceLock.intoInner

```ceesafe
@neverPanics
public fn intoInner(this) -> T?
```

The value, the cell consumed.

## struct TaskLocal

```ceesafe
@noncopy // the key is its address: a copy would be another key
public struct TaskLocal<T: Share>
```

A value each task sees as its own: the current request, the signed-in user, a transaction (ADR 0366). Declare the
key once, as a static, then bind a value for a body with `scope` and read it from anything that body runs, at any
depth, with `with` (or `get`, for a `Copy` value):

```ceesafe
static REQUEST: TaskLocal<u64> = TaskLocal<u64>.create();

async fn log(text: StringView) -> Result<void, AsyncError> {
    let id = REQUEST.get() ?? 0;
    let line = String.format($"request {id}: {text}")!;
    return await AsyncConsole.writeLine(line.view());
}

async fn handle(id: u64) -> Result<void, AsyncError> => await REQUEST.scope(id, async () => await log("started"));
```

A body that is a block and returns `Ok()` names the result type, which its `return` cannot give:
`await REQUEST.scope<Result<void, AsyncError>>(id, async () => { …; return Ok(); })`.

- A binding is seen by its body, everything the body awaits, the children it starts (`Async.scope`'s `spawn` and
  `spawnSend`, `race`, `all`, `timeout`, `shield`) and its `Async.blocking` closures, and by an `Async.run` made
  inside it. A task set's child sees what the task that began the set saw then, never a binding made inside the
  set's body, which may end first. A thread a body starts sees none.
- An inner `scope` of the same key hides the outer one for its body; another task's bindings are never seen.
- `T` is `Share`: children on other workers (`spawnSend`) and `Async.blocking` read the value from other threads.
  It is borrowed, never moved out or changed except through its own synchronisation (`Mutex`, atomics).
- The value is dropped when `scope` returns, after its body, including a body that ends cancelled.

### TaskLocal.create

```ceesafe
@constant
@neverPanics
public fn create() -> TaskLocal<T>
```

A key, in a static's initialiser too: `static USER: TaskLocal<User> = TaskLocal<User>.create();`.

### TaskLocal.scope

```ceesafe
@effectsOf(body)
@neverPanics
public fn scope<R>(borrow this, value: T, body: borrow mut fn() -> R) -> R
```

Runs `body` with `value` bound to this key, then drops `value`: the body's result. `body` may be an async
closure, `await KEY.scope(v, async () => …)`, which binds the value for the task and what it starts.
Safety: the record and the value are this call's locals, which stay where they are until it returns; the list
is restored to what it was before it does, so nothing reaches them afterwards.

### TaskLocal.with

```ceesafe
@effectsOf(f)
@neverPanics
public fn with<R>(borrow this, f: borrow mut fn(borrow T) -> R) -> R?
```

Calls `f` with a borrow of the innermost value bound to this key: its result, or null where none is bound.
`f` cannot keep the borrow: it lasts for the call (N0245, N0272). It may be an async closure,
`await KEY.with(async (v) => …)`: the value lives at least as long as the task that reads it.
Safety: a binding on the list is a live `scope` call's, whose `T` is this key's (the key is its address, and
only `scope` of this `TaskLocal<T>` makes bindings of it); the value outlives `f`'s call, since the scope that
bound it returns only after everything that can reach the list.

### TaskLocal.isSet

```ceesafe
@neverPanics
public fn isSet(borrow this) -> bool
```

Whether a value is bound to this key here.

### TaskLocal.get

```ceesafe
@neverPanics
public fn get(borrow this) -> T?
```

A copy of the innermost value bound to this key, or null where none is bound.

## struct Testing

```ceesafe
public struct Testing
```

The freed-block scan (ADR 0197 §4.3, type-system.md §42.4): with `ceesafec test --scan-freed`, or
`CEESAFE_SCAN_FREED=1` for a built program, every freed block of every CeeSafe allocator is kept as it was at its
free. A test then asks whether a secret was left behind.

### Testing.freedHolds

```ceesafe
@neverPanics
public fn freedHolds(pattern: Slice<u8>) -> bool
```

Whether a block freed since the scan began holds the bytes of `pattern`, anywhere in it; `false` while the scan
is off. An empty pattern is found in any kept block.
Safety: the runtime reads the pattern's length of bytes, during the call only.

## struct TestFailure

```ceesafe
public struct TestFailure {
    public message: Vector<u8>;
}
```

What a failed check returns (ADR 0049 §3.2): a message, owned, so it borrows nothing from the test. `ceesafec test`
shows it with the test's name.

### TestFailure.create

```ceesafe
@neverPanics
public fn create(message: StringView) -> TestFailure
```

A failure with `message`. If the message cannot be allocated, the failure has an empty one: it still fails.

## struct Check

```ceesafe
public struct Check
```

The checks of a test (ADR 0049 §3.2): each is `Ok` when it holds, and otherwise `Err` with what was expected, for
`?`. The comparisons are typed: CeeSafe has no equality interface yet for a generic one.

### Check.isTrue

```ceesafe
@neverPanics
public fn isTrue(condition: bool, what: StringView) -> Result<void, TestFailure>
```

`condition` holds; `what` says what it is.

### Check.isFalse

```ceesafe
@neverPanics
public fn isFalse(condition: bool, what: StringView) -> Result<void, TestFailure>
```

`condition` does not hold.

### Check.equalU64

```ceesafe
@neverPanics
public fn equalU64(expected: u64, actual: u64) -> Result<void, TestFailure>
```

`actual` is `expected`.

### Check.equalI64

```ceesafe
@neverPanics
public fn equalI64(expected: i64, actual: i64) -> Result<void, TestFailure>
```

`actual` is `expected`.

### Check.equalText

```ceesafe
@neverPanics
public fn equalText(expected: StringView, actual: StringView) -> Result<void, TestFailure>
```

`actual` is the text `expected`.

### Check.equalTextOf

```ceesafe
@neverPanics
public fn equalTextOf<E: TextView, A: TextView>(expected: E, actual: A) -> Result<void, TestFailure>
```

`actual` is the text `expected`, each of any kind of text (a `StringView`, a `ByteStringView`, bytes; ADR 0260
§2.7), compared by their bytes. A failure shows both, as `equalText` does; text that is not UTF-8 has each of
its bytes past ASCII written `\xHH`.

### Check.equalBytes

```ceesafe
@neverPanics
public fn equalBytes(expected: Slice<u8>, actual: Slice<u8>) -> Result<void, TestFailure>
```

`actual` has the bytes of `expected`; else where they first differ.

### Check.fail

```ceesafe
@neverPanics
public fn fail(message: StringView) -> Result<void, TestFailure>
```

A failure with `message`, always.

## struct CheckResult

```ceesafe
public struct CheckResult<T, E>
```

The checks of a `Result` (ADR 0049 §3.2), a generic struct's since a method declares no type parameters of its own:
`CheckResult<u32, ParseError>.isOk(borrow parsed, "the line parses")?`.

### CheckResult.isOk

```ceesafe
@neverPanics
public fn isOk(r: borrow Result<T, E>, what: StringView) -> Result<void, TestFailure>
```

`r` is `Ok`.

### CheckResult.isErr

```ceesafe
@neverPanics
public fn isErr(r: borrow Result<T, E>, what: StringView) -> Result<void, TestFailure>
```

`r` is `Err`.

## struct TestRun

```ceesafe
public struct TestRun
```

The generated harness's side of the runner protocol, version 1 (ADR 0049 §3.4). Not for tests to call.

### TestRun.begin

```ceesafe
@neverPanics
public fn begin()
```

Before the test: the arguments after the test's name, `<fail-alloc-at> <cancel-at> <timeout-ms>` (0: none),
and `1` after them for `--scan-freed` (ADR 0197 §4.3), turn the runtime's reports and hooks on and arm the
timeout.
Safety: the runtime only records the numbers, and the watchdog only waits and ends the process.

### TestRun.passed

```ceesafe
@neverPanics
public fn passed() -> i32
```

The test passed: its line, and the exit status 0.

### TestRun.failed

```ceesafe
@neverPanics
public fn failed(message: Slice<u8>) -> i32
```

The test failed with `message`: its lines, and the exit status 1.

### TestRun.failedWith

```ceesafe
@neverPanics
public fn failedWith(message: StringView) -> i32
```

The same with a fixed message.

### TestRun.unknown

```ceesafe
@neverPanics
public fn unknown() -> i32
```

No test has the name the runner asked for.

## enum UsbSpeed

```ceesafe
public enum UsbSpeed {
    Low,
    Full,
    High,
    Super,
    SuperPlus,
}
```

A USB device's speed.

## struct UsbDeviceInfo

```ceesafe
public struct UsbDeviceInfo {
    public location: u64;
    public vendor: u16;
    public product: u16;
    public release: u16;
    public deviceClass: u8;
    public speed: UsbSpeed;
    public claimed: bool;
    public name: String;
    public maker: String;
    public serial: String;
}
```

A USB device plugged in (`UsbHost.devices()`).

## struct UsbOpen

```ceesafe
public struct UsbOpen
```

How `UsbHost.open` opens a device.

### UsbOpen.plain

```ceesafe
public fn plain() -> UsbOpen
```

As it is: a device a system driver has is `PermissionDenied`.

### UsbOpen.capture

```ceesafe
public fn capture() -> UsbOpen
```

Taken from its system drivers first (root on macOS), given back when the handle is dropped.

## struct UsbHost

```ceesafe
public struct UsbHost
```

The host's USB devices.

### UsbHost.devices

```ceesafe
public fn devices() -> Result<Vector<UsbDeviceInfo>, IoError>
```

The USB devices plugged in (hubs included).
Safety: the runtime writes at most the vector's length and says the length it needs.

### UsbHost.open

```ceesafe
public fn open(location: u64, options: UsbOpen) -> Result<UsbDeviceHandle, IoError>
```

Opens the device plugged in at `location`. `PermissionDenied`: a system driver has it and `options` does not
capture it, or the capture was refused (not root); `NotFound`: nothing there.
Safety: the runtime keeps the device in its table; the handle is given back once, at the drop.

## struct UsbDeviceHandle

```ceesafe
@noncopy
public struct UsbDeviceHandle {
    drop { … }
}
```

An open USB device (ADR 0322). Its drop closes it and, if it was captured, gives it back to its system drivers.
Its methods are safe from any thread.

### UsbDeviceHandle.descriptor

```ceesafe
public fn descriptor(borrow this) -> Result<Vector<u8>, IoError>
```

Its device descriptor (18 bytes).

### UsbDeviceHandle.configurationDescriptor

```ceesafe
public fn configurationDescriptor(borrow this, index: u8) -> Result<Vector<u8>, IoError>
```

Configuration `index` (0 first) whole: its interfaces' and endpoints' descriptors after its own.

### UsbDeviceHandle.setConfiguration

```ceesafe
public fn setConfiguration(borrow this, value: u8) -> Result<void, IoError>
```

Selects the configuration whose bConfigurationValue is `value` (0: unconfigured).
Safety: the runtime refuses a stale handle.

### UsbDeviceHandle.control

```ceesafe
public fn control(borrow this, setup: [u8; 8], data: SliceMut<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

A control transfer on the default pipe: `setup` the setup packet as the USB specification lays it out (its
direction bit says whether `data` is read into or written from; its wLength, at most `data.length`, how much).
The bytes moved.
Safety: the runtime reads the setup packet and reads or writes at most `data.length` bytes during the call only.

### UsbDeviceHandle.reset

```ceesafe
public fn reset(borrow this) -> Result<void, IoError>
```

Resets the device (it keeps its address and configuration on macOS).
Safety: the runtime refuses a stale handle.

### UsbDeviceHandle.claimInterface

```ceesafe
public fn claimInterface(borrow this, number: u8, alternate: u8) -> Result<UsbInterfaceHandle, IoError>
```

Claims interface `number` of the current configuration, at alternate setting `alternate`. `NotFound`: no such
interface (is the device configured?).
Safety: the runtime keeps the interface in its table; the handle is given back once, at the drop.

## struct UsbInterfaceHandle

```ceesafe
@noncopy
public struct UsbInterfaceHandle {
    drop { … }
}
```

A claimed interface of an open device (ADR 0322); its drop releases it. Transfers name an endpoint by its address
(bit 7 set: in). A stalled endpoint's transfer is `BrokenPipe` (then `clearStall`); a device unplugged,
`NotConnected`; no answer within the timeout, `TimedOut`. `endpoints()` gives handles for other threads.

### UsbInterfaceHandle.endpoints

```ceesafe
public fn endpoints(borrow this) -> UsbEndpoints
```

A handle for this interface's transfers from other threads; `BadDescriptor` once the interface is released.

### UsbInterfaceHandle.bulkIn

```ceesafe
public fn bulkIn(borrow this, endpoint: u8, data: SliceMut<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

A bulk transfer in: at most `data.length` bytes from `endpoint` (0x81..0x8f); the bytes read.

### UsbInterfaceHandle.bulkOut

```ceesafe
public fn bulkOut(borrow this, endpoint: u8, data: Slice<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

A bulk transfer out of `data` to `endpoint` (0x01..0x0f); the bytes written.

### UsbInterfaceHandle.interruptIn

```ceesafe
public fn interruptIn(borrow this, endpoint: u8, data: SliceMut<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

An interrupt transfer in from `endpoint`; the bytes read.

### UsbInterfaceHandle.interruptOut

```ceesafe
public fn interruptOut(borrow this, endpoint: u8, data: Slice<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

An interrupt transfer out to `endpoint`; the bytes written.

### UsbInterfaceHandle.clearStall

```ceesafe
public fn clearStall(borrow this, endpoint: u8) -> Result<void, IoError>
```

Clears a stall of `endpoint`, on the device and here.

## struct UsbEndpoints

```ceesafe
public struct UsbEndpoints
```

Transfers on a `UsbInterfaceHandle`'s endpoints from any thread (bulk or interrupt, by the endpoint's type), two
endpoints at once from two threads; `BadDescriptor` once the interface is released.

### UsbEndpoints.transferIn

```ceesafe
public fn transferIn(borrow this, endpoint: u8, data: SliceMut<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

A transfer in from `endpoint` (bit 7 set), at most `data.length` bytes; the bytes read.
Safety: the runtime writes at most `data.length` bytes during the call only, and refuses a released interface.

### UsbEndpoints.transferOut

```ceesafe
public fn transferOut(borrow this, endpoint: u8, data: Slice<u8>, timeoutMs: u32) -> Result<usize, IoError>
```

A transfer out of `data` to `endpoint` (bit 7 clear); the bytes written.
Safety: the runtime only reads the bytes (its pointer is not const for IOKit's sake), during the call only.

### UsbEndpoints.clearStall

```ceesafe
public fn clearStall(borrow this, endpoint: u8) -> Result<void, IoError>
```

Clears a stall of `endpoint`, on the device and here.
Safety: the runtime refuses a released interface.

## struct VirtualNetworkOptions

```ceesafe
public struct VirtualNetworkOptions
```

How a `VirtualNetwork` reaches the world: built with `shared()`, `hostOnly()` or `bridged(name)`, then the other
methods.

### VirtualNetworkOptions.shared

```ceesafe
public fn shared() -> VirtualNetworkOptions
```

Out through the computer's own connection (NAT), with its DHCP and DNS: the computer is the network's router.

### VirtualNetworkOptions.hostOnly

```ceesafe
public fn hostOnly() -> VirtualNetworkOptions
```

The computer and its virtual machines only.

### VirtualNetworkOptions.bridged

```ceesafe
public fn bridged(name: StringView) -> VirtualNetworkOptions
```

On the network of the physical interface `name` (one of `VirtualNetwork.bridgeableInterfaces()`).

### VirtualNetworkOptions.isolated

```ceesafe
public fn isolated(this) -> VirtualNetworkOptions
```

The interface cannot reach the network's other interfaces (other VMs).

### VirtualNetworkOptions.macAddress

```ceesafe
public fn macAddress(this, mac: [u8; 6]) -> VirtualNetworkOptions
```

Frames carry this MAC address (a VM's saved card); without it, the system gives one (`macAddress()`).

### VirtualNetworkOptions.subnet

```ceesafe
public fn subnet(this, start: StringView, end: StringView, mask: StringView) -> VirtualNetworkOptions
```

The addresses DHCP hands out, `start` to `end`, with `mask` (shared and host-only): "192.168.70.1",
"192.168.70.254", "255.255.255.0". The computer takes `start`.

## struct VirtualSubnet

```ceesafe
public struct VirtualSubnet {
    public address: [u8; 4];
    public mask: [u8; 4];
}
```

The computer's address on a shared or host-only network, and its mask (zeros when the system does not say).

## struct VirtualNetwork

```ceesafe
@noncopy
public struct VirtualNetwork {
    drop { … }
}
```

A virtual Ethernet interface (ADR 0300). Its drop stops it. One thread reads; `writer()` gives a handle another
thread writes with.

### VirtualNetwork.start

```ceesafe
public fn start(options: VirtualNetworkOptions) -> Result<VirtualNetwork, IoError>
```

Starts the interface; it waits until the system has made it (a moment, the first time a network is made).
Safety: the runtime reads the options' text and MAC and writes the 24 bytes of `info` during the call only.

### VirtualNetwork.macAddress

```ceesafe
public fn macAddress(borrow this) -> [u8; 6]
```

The MAC address the interface's frames carry.

### VirtualNetwork.mtu

```ceesafe
public fn mtu(borrow this) -> u32
```

The largest IP packet a frame carries.

### VirtualNetwork.maxPacketSize

```ceesafe
public fn maxPacketSize(borrow this) -> u32
```

The largest frame, its Ethernet header included.

### VirtualNetwork.subnet

```ceesafe
public fn subnet(borrow this) -> VirtualSubnet
```

The computer's address on the network, and its mask.

### VirtualNetwork.read

```ceesafe
public fn read(borrow this, frames: borrow mut Vector<Vector<u8>>) -> Result<void, IoError>
```

Appends the waiting frames to `frames`, at most 64; none waiting is not an error.
Safety: the runtime writes at most the buffer's length.

### VirtualNetwork.write

```ceesafe
public fn write(borrow this, frame: Slice<u8>) -> Result<void, IoError>
```

Sends one Ethernet frame.
Safety: the runtime reads the frame during the call only.

### VirtualNetwork.wait

```ceesafe
public fn wait(borrow this, timeoutMs: u32) -> Result<bool, IoError>
```

Waits until frames arrive (true) or `timeoutMs` has passed (false). Read until none is left after each true:
frames that arrive later wake the next wait.
Safety: the runtime waits on its own state.

### VirtualNetwork.writer

```ceesafe
public fn writer(borrow this) -> VirtualNetworkWriter
```

A handle that writes frames from another thread; it fails with `BadDescriptor` once the interface is stopped.

### VirtualNetwork.bridgeableInterfaces

```ceesafe
public fn bridgeableInterfaces() -> Result<Vector<String>, IoError>
```

The physical interfaces a bridged interface can be on ("en0", ...).
Safety: the runtime writes at most the vector's length and says the length it needs.

## struct VirtualNetworkWriter

```ceesafe
public struct VirtualNetworkWriter
```

Writes frames to a `VirtualNetwork` from another thread (vmnet's writes are safe beside its reads).

### VirtualNetworkWriter.write

```ceesafe
public fn write(borrow this, frame: Slice<u8>) -> Result<void, IoError>
```

Sends one Ethernet frame; `BadDescriptor` once the interface is stopped.
Safety: the runtime reads the frame during the call only, and refuses a stopped interface's handle.

## enum WindowError

```ceesafe
public enum WindowError {
    Unsupported,
    NoDisplay,
    NotMainThread,
    Resources,
}
```

Why a window could not be opened or drawn (§26.13).

## enum WindowSurface

```ceesafe
public enum WindowSurface {
    Frames,
    External,
}
```

Who draws a window's content (§26.13, ADR 0137).

## enum WindowHandle

```ceesafe
public enum WindowHandle {
    AppKit(u64, u64),
    Win32(u64, u64),
    Xlib(u64, u64),
    Wayland(u64, u64),
    UIKit(u64, u64),
    Android(u64, u64),
    Scripted,
}
```

The system's own handles for a window (§26.13, ADR 0137), for `extern "C"` code that draws on it. They are
addresses as integers, which safe code cannot use; they are valid until the `Window` is dropped.

## struct WindowSize

```ceesafe
public struct WindowSize {
    public width: u32;
    public height: u32;
}
```

A window's content size in points.

## struct WindowInsets

```ceesafe
public struct WindowInsets {
    public left: f32;
    public top: f32;
    public right: f32;
    public bottom: f32;
}
```

How far the system covers a window's content from each of its edges, in points (`Window.safeArea`, ADR 0156).

## enum WindowReturnKey

```ceesafe
public enum WindowReturnKey {
    Default,
    Done,
    Go,
    Next,
    Search,
    Send,
}
```

What the soft keyboard's Return key says (`Window.setReturnKey`, ADR 0161): what the key does in the focused field.
The key gives `Key.Enter` whatever it says.

## enum WindowTextKind

```ceesafe
public enum WindowTextKind {
    Text,
    Number,
    Decimal,
    Email,
    Url,
    Password,
}
```

The kind of text a text field takes, which chooses the soft keyboard a phone shows for it
(`Window.setTextInputKind`, ADR 0157).

## enum WindowAppEvent

```ceesafe
public enum WindowAppEvent {
    Background,
    Foreground,
    MemoryWarning,
}
```

What the system tells a phone's app of its life (`Window.nextAppEvent`, ADR 0159).

## struct WindowBox

```ceesafe
public struct WindowBox {
    public x: u32;
    public y: u32;
    public width: u32;
    public height: u32;
}
```

A part of an image that changed (`Window.presentChanged`), in the image's pixels; or the text input area
(`Window.setTextInputArea`), in points from the content's top left.

## enum WindowButton

```ceesafe
public enum WindowButton {
    Primary,
    Secondary,
    Middle,
}
```

A pointer button.

## struct WindowModifiers

```ceesafe
public struct WindowModifiers {
    public shift: bool;
    public control: bool;
    public alt: bool;
    public command: bool;
}
```

The modifier keys held during a key event, and at a click or a wheel's turn (`Window.modifiers`, ADR 0429).
`command` is ⌘ on macOS and the Windows key elsewhere.

## enum WindowKey

```ceesafe
public enum WindowKey {
    Tab,
    Enter,
    Escape,
    Backspace,
    Delete,
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    PageUp,
    PageDown,
    Space,
    Character(u32),
    Function(u8),
    Other(u32),
    Back,
}
```

A key (§26.13): the named keys a UI needs, letters and digits as `Character`, F1 to F12 as `Function`.

## enum WindowCursor

```ceesafe
public enum WindowCursor {
    Default,
    Pointer,
    Text,
    Crosshair,
    Grab,
    ResizeHorizontal,
    ResizeVertical,
    Hidden,
}
```

The pointer's shape over the content.

## enum WindowStyle

```ceesafe
public enum WindowStyle {
    System,
    ProgramTitleBar,
    Frameless,
    Panel,
}
```

Who draws a window's title bar (§26.13, ADR 0206).

## struct WindowArea

```ceesafe
public struct WindowArea {
    public x: f32;
    public y: f32;
    public width: f32;
    public height: f32;
}
```

An area in points from the content's top left (`WindowTitleBar`). One of 0 by 0 is none.

## struct WindowTitleBar

```ceesafe
public struct WindowTitleBar {
    public height: f32;
    public minimize: WindowArea;
    public maximize: WindowArea;
    public close: WindowArea;
    public menu: WindowArea;
}
```

A program's title bar (`Window.setTitleBar`, ADR 0206): its height from the content's top, and where its buttons
are. A press in the bar but in none of them moves the window, a double press maximizes or restores it, and a
secondary press shows the system's window menu; the program draws the buttons and acts on their presses itself.

## enum WindowEvent

```ceesafe
public enum WindowEvent {
    Closed,
    Resized(WindowSize),
    Focus(bool),
    PointerMoved(f32, f32),
    PointerButton(WindowButton, bool, f32, f32),
    Wheel(f32, f32),
    Key(WindowKey, bool, bool, WindowModifiers),
    Text(u32),
    Composition,
    RawKey(u32, bool),
}
```

What happened to a window (§26.13). Positions are points from the content's top left.

## struct WindowDrop

```ceesafe
public struct WindowDrop {
    public x: f32;
    public y: f32;
    public paths: Vector<String>;
}
```

Files dropped on a window (§26.13, ADR 0150): where, in points from the content's top left as pointer events are,
and the files' paths, absolute and UTF-8, at least one.

## struct WindowDragOver

```ceesafe
public struct WindowDragOver {
    public x: f32;
    public y: f32;
    public count: u32;
}
```

A drag of files over a window (§26.13, ADR 0150): where the pointer is, in points from the content's top left, and
how many files the drag holds.

## struct WindowPromised

```ceesafe
public struct WindowPromised {
    public name: String;
    public folder: bool;
}
```

A promised item of a drag out of a window (§26.13, ADR 0315): its name (no separator), and whether it is a folder.

## enum WindowDragItems

```ceesafe
public enum WindowDragItems {
    Files(Vector<String>),
    Promises(Vector<WindowPromised>),
}
```

What a drag out of a window holds (§26.13, ADR 0315): files that exist (absolute paths), or promises, written by
the program after the drop at the paths `Window.nextPromise` gives.

## struct WindowPromise

```ceesafe
public struct WindowPromise {
    public id: u64;
    public drag: u64;
    public index: u32;
    public path: String;
    public folder: bool;
}
```

A promise a drop asks to be kept (§26.13, ADR 0315): write item `index` of drag `drag` at `path` (a directory if
`folder`), then `Window.keepPromise(id, …)`.

## struct WindowDragEnd

```ceesafe
public struct WindowDragEnd {
    public drag: u64;
    public dropped: bool;
}
```

A drag's end (§26.13, ADR 0315): dropped somewhere that took it, or not (released over nothing, or cancelled).

## enum WindowTouchPhase

```ceesafe
public enum WindowTouchPhase {
    Began,
    Moved,
    Ended,
    Cancelled,
}
```

Where a touch is in its finger's life (§26.13, ADR 0155).

## struct WindowTouch

```ceesafe
public struct WindowTouch {
    public id: u32;
    public phase: WindowTouchPhase;
    public x: f32;
    public y: f32;
    public time: u64;
}
```

A finger on a touch screen (§26.13, ADR 0155): `Window.nextTouch`. Each finger gives one `Began`, then `Moved`s,
then exactly one `Ended` or `Cancelled`.

## enum WindowAccessRole

```ceesafe
public enum WindowAccessRole {
    Text,
    Button,
    Checkbox,
    Radio,
    TextField,
    Slider,
    Tab,
    ListItem,
    MenuItem,
    Dropdown,
    Image,
    Group,
    List,
    Menu,
    MenuBar,
    TabList,
    Table,
    Row,
    Cell,
    ColumnHeader,
    Dialog,
}
```

What an element of a window is, to a screen reader (§26.13, ADR 0164).

## struct WindowAccessNode

```ceesafe
public struct WindowAccessNode {
    public id: u64;
    public role: WindowAccessRole;
    public flags: u32;
    public x: f32;
    public y: f32;
    public width: f32;
    public height: f32;
    public min: f64;
    public max: f64;
    public now: f64;
    public labelStart: u32;
    public labelLength: u32;
    public valueStart: u32;
    public valueLength: u32;
    public caret: u32;
    public anchor: u32;
    public layer: u32;
    public parent: u64;
    public row: u32;
    public column: u32;
    public rows: u32;
    public columns: u32;
}
```

An element of a window as a screen reader is told of it (§26.13, ADR 0164): `Window.setAccessNodes`.

### WindowAccessNode.checked

```ceesafe
public fn checked() -> u32
```

### WindowAccessNode.selected

```ceesafe
public fn selected() -> u32
```

### WindowAccessNode.focused

```ceesafe
public fn focused() -> u32
```

### WindowAccessNode.disabled

```ceesafe
public fn disabled() -> u32
```

### WindowAccessNode.expanded

```ceesafe
public fn expanded() -> u32
```

### WindowAccessNode.secure

```ceesafe
public fn secure() -> u32
```

The text is hidden as it is typed.

## enum WindowAccessAction

```ceesafe
public enum WindowAccessAction {
    Press,
    Focus,
    Increment,
    Decrement,
}
```

What a screen reader asks of an element (§26.13, ADR 0164).

## struct WindowAccessRequest

```ceesafe
public struct WindowAccessRequest {
    public id: u64;
    public action: WindowAccessAction;
}
```

A screen reader's request (§26.13, ADR 0164): `Window.takeAccessAction`.

## enum WindowAccessWriteKind

```ceesafe
public enum WindowAccessWriteKind {
    Value,
    Selection,
    Insert,
}
```

What a screen reader, a voice control or an automation tool writes into a text field (§26.13, ADR 0451).

## struct WindowAccessWrite

```ceesafe
public struct WindowAccessWrite {
    public id: u64;
    public kind: WindowAccessWriteKind;
    public caret: u32;
    public anchor: u32;
}
```

A screen reader's write into a text field (§26.13, ADR 0451): `Window.takeAccessWrite`.

## struct WindowWaker

```ceesafe
public struct WindowWaker
```

Wakes a window from any thread or async task (§26.13, ADR 0142): `Window.waker()`. It is a plain value, Copy and
`Send`: the window's id in the runtime's list of open windows, never reused for another window.

### WindowWaker.wake

```ceesafe
public fn wake(borrow this)
```

Makes the window's current `waitEvent`, `waitFrame` or `Window.waitAny` return promptly, or the next one at once.
Wakes before the window waits again count as one. After the window was dropped, it does nothing. It has no
effects, so a task or any thread may call it.
Safety: the runtime looks the id up among the open windows, under its lock, and touches only a window it
finds there.

## struct Window

```ceesafe
public struct Window {
    drop { … }
}
```

A native window (§26.13): a move type that closes the window when dropped. It is used on the program's first
thread only.

### Window.open

```ceesafe
public fn open(title: StringView, width: u32, height: u32) -> Result<Window, WindowError>
```

Opens a resizable window of `width` × `height` points titled `title`, which shows the frames given to
`present`: `openWith(title, width, height, WindowSurface.Frames)`.

### Window.openWith

```ceesafe
public fn openWith(
    title: StringView,
    width: u32,
    height: u32,
    surface: WindowSurface,
) -> Result<Window, WindowError>
```

Opens a resizable window of `width` × `height` points titled `title`, whose content `surface` says who draws
(ADR 0137).
Safety: the runtime reads the title's bytes during the call only, and the handle it returns is this window's
until the drop closes it.

### Window.openStyled

```ceesafe
public fn openStyled(
    title: StringView,
    width: u32,
    height: u32,
    surface: WindowSurface,
    style: WindowStyle,
) -> Result<Window, WindowError>
```

Opens a resizable window of `width` × `height` points titled `title`, whose content `surface` says who draws
and whose title bar `style` says who draws (ADR 0206).
Safety: as openWith.

### Window.nativeHandle

```ceesafe
public fn nativeHandle(borrow this) -> WindowHandle
```

The system's handles for this window (ADR 0137), valid until it is dropped. A program may draw through them
and add layers or child surfaces, but must not close, release or re-parent the window, or replace its delegate
or window procedure.
Safety: the runtime writes the two handles, as integers.

### Window.modifiers

```ceesafe
public fn modifiers(borrow this) -> WindowModifiers
```

The modifier keys held at the last event `nextEvent` handed out that carries them, a `PointerButton`, a
`Wheel` or a `Key` (ADR 0429); none before any. Read while handling a click, it tells a Shift-click or a
Command-click from a click: a modifier key pressed alone is no event, and a pointer event carries none.

### Window.nextEvent

```ceesafe
public fn nextEvent(borrow mut this) -> WindowEvent?
```

The next pending event, or null; it never blocks.
Safety: the runtime writes four fields and two coordinates, the sizes of the arrays it is given.

### Window.present

```ceesafe
public fn present(borrow mut this, pixels: Slice<u32>, width: u32, height: u32) -> Result<void, WindowError>
```

Shows a `width` × `height` image of premultiplied RGBA8 pixels (bytes R, G, B, A), rows top to bottom, scaled
to the content.
Safety: the runtime reads `width × height` pixels, which `pixels` is checked to hold, during the call only.

### Window.presentChanged

```ceesafe
public fn presentChanged(
    borrow mut this,
    pixels: Slice<u32>,
    width: u32,
    height: u32,
    changed: Slice<WindowBox>,
) -> Result<void, WindowError>
```

Like `present`, but only the pixels inside `changed` differ from the last frame presented (§26.13, ADR 0070):
the window shows just those, which saves copying the rest. Without a last frame of this size, with a box
outside the image, or with more than 64 boxes, it is `present`. An empty `changed` shows nothing new.
Safety: the runtime reads `width × height` pixels, which `pixels` is checked to hold, and the boxes, during
the call only.

### Window.size

```ceesafe
public fn size(borrow this) -> WindowSize
```

The content's size in points.
Safety: the runtime writes the two sizes.

### Window.scale

```ceesafe
public fn scale(borrow this) -> f32
```

Pixels per point: 2.0 on a Retina display.
Safety: the runtime writes the scale.

### Window.safeArea

```ceesafe
public fn safeArea(borrow this) -> WindowInsets
```

The safe area (ADR 0156): how far the system covers the content from its left, top, right and bottom edges, in
points: the status bar, a sensor housing or display cutout, the home indicator or the navigation bar, a
screen's rounded corners. A program draws its background over the whole content and keeps what must be seen or
touched inside the insets. All zero where the system covers nothing: on desktop systems, and for a scripted
window until its script says otherwise. A change gives `Resized`, as a change of scale does.
Safety: the runtime writes the four insets.

### Window.keyboardInset

```ceesafe
public fn keyboardInset(borrow this) -> f32
```

How much of the content's bottom the soft keyboard covers, in points (ADR 0157): 0 when none shows, with a
hardware keyboard, and on desktop systems. It is not part of `safeArea()`, and it includes the part of the safe
area's bottom inset that the keyboard covers: a program keeps clear of the larger of the two. A change gives
`Resized`, as a new safe area does.
Safety: the runtime writes the inset.

### Window.setTextInputKind

```ceesafe
public fn setTextInputKind(borrow mut this, kind: WindowTextKind)
```

The kind of text the focused field takes (ADR 0157): which soft keyboard `setTextInput(true)` shows on iOS and
Android, at once when it is already shown; for `Password`, the input method neither learns nor suggests.
Desktop systems ignore it.
Safety: the runtime only reads the number.

### Window.setReturnKey

```ceesafe
public fn setReturnKey(borrow mut this, key: WindowReturnKey)
```

What the soft keyboard's Return key says in the focused field (ADR 0161), on iOS and Android, at once when the
keyboard is shown. It changes the key's face only: the key is `Key.Enter`, and what Enter does is the
program's. Desktop systems ignore it.
Safety: the runtime only reads the number.

### Window.setAccessNodes

```ceesafe
public fn setAccessNodes(borrow mut this, nodes: Slice<WindowAccessNode>, text: Slice<u8>)
```

The window's elements for a screen reader, in reading order, replacing the last list whole (ADR 0164). `text`
holds the names and values the nodes' ranges point into. The runtime copies both, compares the list with the
last by `id`, and tells the system what was added, removed, renamed, moved, or changed value, state or focus.
A range outside `text`, a caret or anchor outside its value, an `id` of 0, an `id` given twice, and a
`parent` that is not a container before the element in the list (ADR 0207) are panics. Where the system's
part is not there yet, and when memory runs out, the last list stays; where it has no containers yet, they
are left out and what they hold is the window's.
Safety: the runtime reads fourteen words for each node and `text.length` bytes during the call.

### Window.takeAccessAction

```ceesafe
public fn takeAccessAction(borrow mut this) -> WindowAccessRequest?
```

The oldest request of a screen reader not yet taken, or null; it never blocks (ADR 0164). A request is queued
when the reader asks it of an element of the current list, and ends `waitEvent`, `waitFrame` and
`Window.waitAny` as an event does. The program does what is asked, or does not: the runtime changes nothing.
A window keeps at most 16 requests not taken; a newer one is dropped.
Safety: the runtime writes the request's fields.

### Window.takeAccessWrite

```ceesafe
public fn takeAccessWrite(borrow mut this) -> WindowAccessWrite?
```

The oldest write of a screen reader not yet taken, or null; it never blocks (ADR 0451). A write is queued when
the reader asks it of an element of the current list whose role is `TextField` and which is not `disabled`,
and ends `waitEvent`, `waitFrame` and `Window.waitAny` as an event does. The program does what is written, or
does not: the runtime changes nothing, and the element's value stays what the last list said. A window keeps
at most 8 writes not taken; a newer one is refused, as is a text longer than 65,536 bytes.
Safety: the runtime writes the write's fields.

### Window.accessWriteText

```ceesafe
public fn accessWriteText(borrow this) -> StringView
```

The text of the write last taken by `takeAccessWrite`: a `Value`'s or an `Insert`'s (ADR 0451). Empty for a
`Selection`, and before any write was taken. The window owns it until the next `takeAccessWrite`.
Safety: the runtime gives its copy of the text, valid UTF-8 of the length it returns, which it replaces only
in `takeAccessWrite`, a `borrow mut` call that the returned view's loan of `this` rules out while the view
lives.

### Window.accessActive

```ceesafe
public fn accessActive(borrow this) -> bool
```

Whether something has asked the system for this window's elements since it opened: a screen reader, a switch,
an automation tool (ADR 0164). A program may leave `setAccessNodes` out while it is false, and gives the list
once it is true. It does not go back to false.
Safety: the runtime reads a flag.

### Window.announce

```ceesafe
public fn announce(borrow mut this, text: StringView)
```

Says `text` through the screen reader now, without moving its cursor: a message arrived, a save finished (ADR
0164). Nothing happens when no reader runs.
Safety: the runtime reads `text.length` bytes during the call.

### Window.nextAppEvent

```ceesafe
public fn nextAppEvent(borrow mut this) -> WindowAppEvent?
```

The next thing the system told this app of its life, in order, or null; it never blocks (ADR 0159). iOS and
Android give them; desktop systems give none. `Background` and `Foreground` alternate, a window being in the
foreground when it opens. They are queued beside the events, and a queued one ends `waitEvent`, `waitFrame`
and `Window.waitAny`. After a `Background` is taken, the system is held off until the program waits or polls
again (some seconds on iOS, two on Android): what a program saves before that is saved. In the background
`present` shows nothing and is `Ok`.
Safety: the runtime returns the event's number, or -1.

### Window.setCursor

```ceesafe
public fn setCursor(borrow mut this, cursor: WindowCursor)
```

The pointer's shape while it is over the content.
Safety: the runtime only reads the cursor's number.

### Window.setTitle

```ceesafe
public fn setTitle(borrow mut this, title: StringView)
```

Sets the title.
Safety: the runtime reads the title's bytes during the call only.

### Window.setDarkMode

```ceesafe
public fn setDarkMode(borrow mut this, dark: bool)
```

Says that the program's content is dark, or light (ADR 0445), so that what Android draws over it can be read:
light icons in the status and navigation bars over a dark content, dark ones over a light one. Until the first
call the activity's theme decides. Elsewhere, and in a scripted window, it does nothing: iOS chooses its status
bar's icons by what is under them. A program calls it when its theme changes; the same value again costs nothing.
Safety: the runtime only sets a value.

### Window.programTitleBar

```ceesafe
public fn programTitleBar(borrow this) -> bool
```

Whether the program draws the window's title bar (ADR 0206): it asked for `WindowStyle.ProgramTitleBar`, and
the system allows it. Only then does a program draw one.
Safety: the runtime only reads the window's record.

### Window.systemButtons

```ceesafe
public fn systemButtons(borrow this) -> WindowArea
```

Where the system's own buttons are in the program's title bar (ADR 0206), with their margins: on macOS the
traffic lights, which stay the system's, centered in the bar's height. A program leaves that area clear and
draws no minimize, maximize or close of its own then. 0 by 0 where the program draws them (Wayland, Windows,
X11) and for a window with the system's title bar. A change of it is a `Resized`.
Safety: the runtime writes the four numbers.

### Window.setTitleBar

```ceesafe
public fn setTitleBar(borrow mut this, bar: WindowTitleBar)
```

The program's title bar as it is drawn now (ADR 0206): given whenever its layout changes. The runtime moves,
maximizes and shows the window menu for presses in the bar outside its buttons, and resizes by the edges.
Safety: the runtime copies the seventeen numbers during the call only.

### Window.minimize

```ceesafe
public fn minimize(borrow mut this)
```

Minimizes the window, where the system lets a program do it (ADR 0206).
Safety: the runtime only asks the system.

### Window.toggleMaximized

```ceesafe
public fn toggleMaximized(borrow mut this)
```

Maximizes the window, or restores it when it is maximized (ADR 0206). The size changes as a `Resized`.
Safety: the runtime only asks the system.

### Window.maximized

```ceesafe
public fn maximized(borrow this) -> bool
```

Whether the window is maximized (ADR 0206); a change of it is a `Resized`.
Safety: the runtime only reads the window's record.

### Window.setVisible

```ceesafe
public fn setVisible(borrow mut this, visible: bool)
```

Hides the window, or shows it again (ADR 0293). Hidden, it is open but not on the screen, in the taskbar or
the Dock's window list, and has no events; shown, it comes to the front (a panel without taking the keyboard)
and has a `Resized` at its size, so the program draws it.
Safety: the runtime only asks the system.

### Window.workArea

```ceesafe
public fn workArea(borrow this) -> WindowArea
```

The work area of the screen the window is on (ADR 0293): x, y, width and height in points from the top left of
the desktop, without the menu bar, the Dock or the taskbar; all 0 where the system says none (Wayland, iOS,
Android).
Safety: the runtime writes four numbers.

### Window.setFrame

```ceesafe
public fn setFrame(borrow mut this, area: WindowArea) -> bool
```

Places the window's content at `area`, in `workArea`'s points, and makes it that size (ADR 0293); the size
comes back as a `Resized`. False where only the size was taken (Wayland, where the compositor places windows) or
nothing was (iOS, Android, a side under 1 point or over the greatest).
Safety: the runtime reads four numbers during the call.

### Window.waitFrame

```ceesafe
public fn waitFrame(borrow mut this)
```

Returns about 1/60 s after the previous call, or earlier when an event arrives or the window is woken
(`WindowWaker`, ADR 0142).
Safety: the runtime only waits on the window it was given.

### Window.waitEvent

```ceesafe
public fn waitEvent(borrow mut this, timeoutMs: u32)
```

Sleeps until an event is queued (`nextEvent` would return one), the window is woken (`WindowWaker.wake`) since
the last `waitEvent` or `waitFrame` returned, or `timeoutMs` milliseconds pass; 0 returns at once. Unlike
`waitFrame` it does not tick, so an idle window uses no CPU. While it sleeps the window takes the system's
events, so it repaints and answers the clipboard (ADR 0142).
Safety: the runtime only waits on the window it was given.

### Window.waitAny

```ceesafe
public fn waitAny(timeoutMs: u32)
```

Sleeps until any window the program has open has an event queued, any of them was woken since a wait on it
last returned, or `timeoutMs` milliseconds pass; 0 returns at once. It takes every window's wake, and does not
say which window is ready: drain each window's `nextEvent` after it returns. Like `waitEvent` it does not tick,
and every window takes the system's events while it sleeps. A `StatusItem` counts as a window here: a choice in
its menu, or its waker, ends the wait, and with no window open the program takes the system's events while it
sleeps (ADR 0334). With no window and no status item, or on any thread but the program's first (which alone can
have one), it sleeps for `timeoutMs` (ADR 0145).
Safety: the runtime waits on the windows of its own list of open windows, on the program's first thread only.

### Window.waker

```ceesafe
public fn waker(borrow this) -> WindowWaker
```

A handle that wakes this window from any thread or task (ADR 0142). It is Copy and `Send`, where `Window` is
neither, and does nothing once the window is dropped.
Safety: the runtime only reads the window's waker id.

### Window.setTextInput

```ceesafe
public fn setTextInput(borrow mut this, on: bool)
```

Turns the system's input method on for this window, when a text field has focus, or off (ADR 0141). While it is
on, the input method may take keys: it composes text (`Composition` events, `composition()`) and commits it as
`Text` events, and a key it takes gives no `Key` event. Turning it off ends a composition. Until the first call,
the window takes text as it always did. On iOS and Android, on also shows the soft keyboard and off hides it
(ADR 0157); its Backspace and Enter are `Key` events.
Safety: the runtime only reads the flag.

### Window.setRawKeys

```ceesafe
public fn setRawKeys(borrow mut this, on: bool) -> bool
```

Raw keys (ADR 0296), for a window that passes the keyboard on (a virtual machine, a remote desktop): while on,
every key is a `RawKey` with its USB HID usage, modifiers and Caps Lock included, and the keyboard gives no
`Key`, `Text` or `Composition`. The input method is off meanwhile, a menu's key equivalents and ⌘Q and ⌘W are
the program's keys, and the system's own repeat gives nothing. Losing focus, or turning raw keys off, gives a
release for every key still down. True when the window can give raw keys; false on iOS and Android, where
nothing changes. Off until the program asks.
Safety: the runtime only reads the flag.

### Window.setTextInputArea

```ceesafe
public fn setTextInputArea(borrow mut this, area: WindowBox)
```

Where the text being composed, or the caret, is: a box in points from the content's top left. The input method
shows its candidates beside it (ADR 0141).
Safety: the runtime only reads the four numbers.

### Window.composition

```ceesafe
public fn composition(borrow this) -> StringView
```

The text the input method is composing, as of the last `Composition` event; empty when there is none
(ADR 0141). The window owns it, and it changes only when `nextEvent` returns `Composition`.
Safety: the runtime gives its copy of the composition, valid UTF-8 of the length it returns, which it replaces
only in `nextEvent`, a `borrow mut` call that the returned view's loan of `this` rules out while the view lives.

### Window.compositionCaret

```ceesafe
public fn compositionCaret(borrow this) -> usize
```

The caret's byte offset in `composition()`, at a character's start (ADR 0141).
Safety: the runtime writes the caret, and the text's address, which is not used.

### Window.setClipboardText

```ceesafe
public fn setClipboardText(borrow mut this, text: StringView) -> Result<void, WindowError>
```

Puts `text` on the system's clipboard, replacing what it held (ADR 0141).
Safety: the runtime copies the text's bytes during the call.

### Window.setMenu

```ceesafe
public fn setMenu(borrow mut this, menu: borrow Menu) -> Result<void, WindowError>
```

Shows `menu` as this window's menus (ADR 0146), replacing the ones it showed; an empty `Menu` removes them. The
window keeps a copy: a later change to `menu` shows only when it is set again. macOS has one menu bar: it shows
the application's menu (About, Hide, Hide Others, Show All, Quit) and then the menus of the window that set
them last, until that window is dropped. Windows: the window's own menu bar. X11 has none: `Unsupported`.
Safety: the runtime copies the entries' bytes, lib/std's encoding of the menu, during the call.

### Window.nextMenuChoice

```ceesafe
public fn nextMenuChoice(borrow mut this) -> u32?
```

The id of the next menu item the user chose in this window's menus, or null; it never blocks (ADR 0146). A
queued choice ends `waitEvent`, `waitFrame` and `Window.waitAny`, as an event does.
Safety: the runtime only returns a number: an id, or -1 for none.

### Window.nextDrop

```ceesafe
public fn nextDrop(borrow mut this) -> WindowDrop?
```

The next drop of files on this window, or null; it never blocks (ADR 0150). Drops are queued beside the events,
in order, and a queued drop ends `waitEvent`, `waitFrame` and `Window.waitAny`, as an event does. A path that is
not valid UTF-8, or that memory ran out for, is left out, and a drop with no path left is skipped. Only files
are dropped: the window refuses a drag of text or other data, so the system shows no drop for it.
Safety: the runtime writes the drop's position, and gives its copy of the paths, each followed by a zero byte,
which it keeps until the next call; they are copied before this returns.

### Window.dragOver

```ceesafe
public fn dragOver(borrow this) -> WindowDragOver?
```

While a drag of files is over this window, where it is and how many files it holds; else null (ADR 0150). It
is the window's state as of the last event the window took from the system: a change (the drag entering,
moving or leaving) ends `waitEvent`, `waitFrame` and `Window.waitAny` as a wake does, so a program redraws its
drop highlight after each wait. A drop ends the drag: the window then has none.
Safety: the runtime only writes the position and returns the count, 0 for no drag.

### Window.startDrag

```ceesafe
public fn startDrag(borrow mut this, items: borrow WindowDragItems) -> Result<u64, WindowError>
```

Starts the system's drag of `items` from the pointer (ADR 0315), and gives its number (1 and up). Only while a
pointer button is held that was pressed in this window and whose release the program has not taken: otherwise
`Unsupported`, as on a backend without drags (only macOS has them), with no items, more than 4096, a name
holding a separator or a path that is not absolute. The operation offered is copy; the image is the system's
icon for each item. Its end comes as `nextDragEnd`, a promise's asking as `nextPromise`.
Safety: the runtime reads `length` bytes of the encoded items.

### Window.nextPromise

```ceesafe
public fn nextPromise(borrow mut this) -> WindowPromise?
```

The next promise a drop asks this window to keep, or null; it never blocks (ADR 0315). Queued beside the
events (64 at most), and a queued one ends `waitEvent`, `waitFrame` and `Window.waitAny`. A path that is not
UTF-8 fails the promise at once and is not given.
Safety: the runtime writes the numbers and gives its copy of the path, followed by a zero byte, which it keeps
until the next call; it is copied before this returns.

### Window.keepPromise

```ceesafe
public fn keepPromise(borrow mut this, id: u64, written: bool)
```

Tells the drop's target that promise `id` is written (`written`), or that it failed, which the target shows
(ADR 0315). A promise not kept within 10 minutes fails by itself; an unknown or kept id does nothing.
Safety: the runtime only looks the id up.

### Window.nextDragEnd

```ceesafe
public fn nextDragEnd(borrow mut this) -> WindowDragEnd?
```

The next drag's end, or null; it never blocks (ADR 0315).
Safety: the runtime writes the drag's number.

### Window.setTouches

```ceesafe
public fn setTouches(borrow mut this, on: bool) -> bool
```

Turns touches on or off (ADR 0155); whether the system gives this window touches: true on iOS and Android and
for a scripted window, false elsewhere, where nothing changes. On, every finger is queued for `nextTouch` and no
finger is the pointer any more (a finger that was, lifts it); off, the default, the first finger down is the
pointer, as ADR 0154 has it, and every finger down when they are turned off is `Cancelled`.
Safety: the runtime reads the flag.

### Window.setBackWanted

```ceesafe
public fn setBackWanted(borrow mut this, on: bool) -> bool
```

Whether the program wants the system's Back (ADR 0233), and whether this window has one: true on Android and for
a scripted window, false elsewhere, where nothing changes. Wanted, Back is a `Key(WindowKey.Back, …)` event and
the system does nothing with it; not wanted, the default, it is the system's, which ends the window (`Closed`).
A program wants it while it has somewhere to go back to (an open page, a dialog) and lets it go at its first
page, so Back leaves the app there, as Android's apps do. While the soft keyboard shows, Back hides it first.
Safety: the runtime reads the flag.

### Window.nextTouch

```ceesafe
public fn nextTouch(borrow mut this) -> WindowTouch?
```

The next touch on this window, or null; it never blocks (ADR 0155). Touches are queued beside the events, in
order, while touches are on, and a queued touch ends `waitEvent`, `waitFrame` and `Window.waitAny`, as an event
does. A window keeps at most 256 touches not taken: when full, a finger's newest move replaces its last queued
one, or else the oldest move goes, or else the oldest finger whose whole life is queued goes.
Safety: the runtime writes the touch's fields.

### Window.eventOrder

```ceesafe
public fn eventOrder(borrow this) -> u64
```

The place of the event `nextEvent` last returned among all this window's events and touches, counted from 1 in
the order they came (ADR 0431); 0 before the first event. With `touchOrder`, a program that reads both puts
what was typed and what was touched back in one order: the smaller number came first.
Safety: the runtime reads the number it keeps for the window.

### Window.touchOrder

```ceesafe
public fn touchOrder(borrow this) -> u64
```

The place of the touch `nextTouch` last returned among all this window's events and touches (ADR 0431), as
`eventOrder` is for an event; 0 before the first touch. A move that took a queued move's place when the queue
was full keeps that move's number.
Safety: the runtime reads the number it keeps for the window.

### Window.clipboardText

```ceesafe
public fn clipboardText(borrow mut this, out: borrow mut String) -> bool
```

Appends the clipboard's text to `out`; false when the clipboard holds no text, its text is not valid UTF-8, or
memory ran out (ADR 0141).
Safety: the runtime gives its copy of the clipboard's text and its length, which it keeps until the next call;
it is copied into `out` before this returns.

## struct MenuShortcut

```ceesafe
public struct MenuShortcut {
    public key: WindowKey;
    public modifiers: WindowModifiers;
}
```

A keyboard shortcut that a menu item shows (§26.13, ADR 0146). On macOS a shortcut of an enabled item chooses it,
and its key gives no `Key` event; on Windows it is the text after the item's title, and the key stays a `Key`.
`Other` keys, `Function` outside 1 to 12, and a `Character` that is not a printable scalar show none.

## struct Menu

```ceesafe
public struct Menu
```

A program's menus (§26.13, ADR 0146): top-level menus in order, each a list of items and separators, which
`Window.setMenu` shows. An item has an id the program chooses, which `Window.nextMenuChoice` gives back when the
user chooses it, a title, an optional shortcut, and whether it is enabled and checked. The titles are copied, so a
`Menu` owns everything it holds. There are no submenus.

### Menu.create

```ceesafe
public fn create() -> Menu
```

An empty menu: `setMenu` with it removes a window's menus.

### Menu.addMenu

```ceesafe
public fn addMenu(borrow mut this, title: StringView) -> Result<void, AllocError>
```

Starts a top-level menu titled `title`: the items added next are its own.

### Menu.addItem

```ceesafe
public fn addItem(
    borrow mut this,
    id: u32,
    title: StringView,
    shortcut: MenuShortcut?,
) -> Result<void, AllocError>
```

Adds an enabled, unchecked item to the last menu added; `setMenu` is `Unsupported` for an item before the
first `addMenu`.

### Menu.addSeparator

```ceesafe
public fn addSeparator(borrow mut this) -> Result<void, AllocError>
```

Adds a separator line to the last menu added.

### Menu.setEnabled

```ceesafe
public fn setEnabled(borrow mut this, id: u32, enabled: bool)
```

Enables or disables every item with the id `id`. A disabled item is shown dimmed and cannot be chosen.

### Menu.setChecked

```ceesafe
public fn setChecked(borrow mut this, id: u32, checked: bool)
```

Shows or hides a check mark beside every item with the id `id`.

## struct StatusItem

```ceesafe
public struct StatusItem {
    drop { … }
}
```

An icon in the menu bar (macOS's NSStatusItem) or the notification area (Windows' tray), with a menu (§26.13,
ADR 0334). A program in the menu bar runs with no window open: `Window.waitAny` takes the system's events while a
status item exists, returns when one of its items is chosen or its `waker` wakes it, and on macOS the program has no
Dock icon while it has no window open (it has one, and is in front, while it has). Dropping it removes it.
iOS, Android, Linux, FreeBSD and the interpreter: `Unsupported`.

```
var menu = Menu.create();
menu.addMenu("")?;
menu.addItem(STATE, "Connected", null)?;
menu.setEnabled(STATE, false); // a status line
menu.addSeparator()?;
menu.addItem(QUIT, "Quit", null)?;
var item = StatusItem.create()?;
item.setSymbol("lock.shield")?;
item.setMenu(borrow menu)?;
loop {
    Window.waitAny(3000);
    loop {
        match (item.nextChoice()) {
            Some(id) => { /* act on `id` */ }
            null => { break; }
        }
    }
}
```

### StatusItem.create

```ceesafe
public fn create() -> Result<StatusItem, WindowError>
```

Puts an item with no icon and no title in the menu bar or the tray. `Unsupported` where there is none (above);
`NotMainThread` on any thread but the window thread (as `Window.open`: the program's first on macOS, the first
that opens a window or a status item elsewhere); `Resources` if the system refused it.
Safety: the handle the runtime returns is this item's until the drop removes it.

### StatusItem.setSymbol

```ceesafe
public fn setSymbol(borrow mut this, name: StringView) -> Result<void, WindowError>
```

Its icon, an SF Symbol by `name` ("lock.shield"), drawn in the bar's ink, so it adapts to light and dark
(macOS 11). `Unsupported` on Windows and for a name the system does not know; the icon is then unchanged.
Safety: the runtime reads the name's bytes during the call only.

### StatusItem.setImage

```ceesafe
public fn setImage(borrow mut this, png: Slice<u8>, template: bool) -> Result<void, WindowError>
```

Its icon from a PNG's bytes, scaled to the bar's height (18 points on macOS; 16 pixels at the display's scale on
Windows). A `template` image's colour is ignored and its alpha drawn in the bar's ink, so it adapts to light and
dark, as the system's own icons do; Windows draws the image as it is. `Unsupported` for bytes that are not a
PNG the system reads.
Safety: the runtime reads the bytes during the call only.

### StatusItem.setTitle

```ceesafe
public fn setTitle(borrow mut this, text: StringView)
```

The text beside its icon on macOS ("229 ms"; empty for none); on Windows its tooltip, as the tray shows no
text beside an icon. A title too long for the bar is cut.
Safety: the runtime copies the text's bytes during the call.

### StatusItem.setMenu

```ceesafe
public fn setMenu(borrow mut this, menu: borrow Menu) -> Result<void, WindowError>
```

Its menu, shown when it is clicked: the entries of `menu`'s one top-level menu, whose title is not shown; a
disabled item is a status line, which cannot be chosen. Items' shortcuts are not shown. An empty `Menu`
removes it, and a click is then a choice of id 0. The item keeps a copy: a change to `menu` shows when it is
set again. `Unsupported` for a `Menu` with more than one top-level menu, or an entry before it.
Safety: the runtime copies the entries' bytes, lib/std's encoding of the menu, during the call.

### StatusItem.nextChoice

```ceesafe
public fn nextChoice(borrow mut this) -> u32?
```

The id of the next item chosen in its menu, oldest first, or null; it never blocks. Nothing is chosen while
the menu is open: the system runs it until it closes (ADR 0334 §2.3).
Safety: the runtime only returns a number: an id, or -1 for none.

### StatusItem.waker

```ceesafe
public fn waker(borrow this) -> WindowWaker
```

A handle that ends `Window.waitAny` from any thread or task (ADR 0142's `WindowWaker`): a thread that polls
the program's state wakes the main thread, which updates the item at once. A wake while the menu is open is
kept: the wait returns when it closes. It does nothing once the item is dropped.
Safety: the runtime only reads the item's waker id.

## struct FileDialog

```ceesafe
public struct FileDialog
```

The system's file dialogs (§26.13, ADR 0146): modal, they return when the user answers. Paths are UTF-8 and
absolute. `extensions` is a comma-separated list of file name extensions without the dot, such as "png,jpg", which
the dialog offers alone; empty offers every file. The program's windows are not repainted by the program while a
dialog runs (the system shows their last frames). macOS: NSOpenPanel and NSSavePanel. Windows: IFileOpenDialog and
IFileSaveDialog, owned by `window`. Linux: `zenity`, or `kdialog`, found on `PATH`, else `Unsupported`.

### FileDialog.openFile

```ceesafe
public fn openFile(
    window: borrow mut Window,
    title: StringView,
    extensions: StringView,
) -> Result<String?, WindowError>
```

One existing file the user chose, or null when they cancelled.

### FileDialog.openFiles

```ceesafe
public fn openFiles(
    window: borrow mut Window,
    title: StringView,
    extensions: StringView,
) -> Result<Vector<String>, WindowError>
```

The existing files the user chose, one or more; empty when they cancelled.

### FileDialog.saveFile

```ceesafe
public fn saveFile(
    window: borrow mut Window,
    title: StringView,
    suggestedName: StringView,
    extensions: StringView,
) -> Result<String?, WindowError>
```

Where the user chose to save a file, the dialog's field starting as `suggestedName`, or null when they
cancelled. The system asks before an existing file is chosen; the program writes the file.

### FileDialog.exportFile

```ceesafe
public fn exportFile(
    window: borrow mut Window,
    title: StringView,
    file: StringView,
    suggestedName: StringView,
) -> Result<bool, WindowError>
```

Gives the existing file at `file` to the user to save where they choose, under `suggestedName` unless they
change it (ADR 0158): true when it was saved, false when they cancelled. The file itself is left as it is. On
iOS and Android the system's picker saves it (a program cannot write outside its own folders there, so
`saveFile` is `Unsupported`); elsewhere it is the save dialog, then a copy to the chosen path, so a program
that writes its document to a file of its own and exports it saves the same way on every system.
`Resources` when the file cannot be read or the copy cannot be written.

### FileDialog.chooseFolder

```ceesafe
public fn chooseFolder(window: borrow mut Window, title: StringView) -> Result<String?, WindowError>
```

One existing folder the user chose, or null when they cancelled.

### FileDialog.printFile

```ceesafe
public fn printFile(
    window: borrow mut Window,
    title: StringView,
    file: StringView,
) -> Result<bool, WindowError>
```

Gives the PDF at `file` to the system's print dialog (ADR 0178), `title` naming the job: true when it was
printed (sent to a printer, or saved by the dialog's own PDF button), false when the user cancelled. Modal, as
the other dialogs are. macOS: PDFKit's print operation; iOS: AirPrint's print sheet; Android: PrintManager's
dialog; Windows: the print dialog, the pages rendered by Windows.Data.Pdf. `Unsupported` on Linux and FreeBSD;
`Resources` when the file is not a PDF the system reads.

## enum MediaKind

```ceesafe
public enum MediaKind {
    Photo,
    Video,
}
```

What a picked or captured file is (ADR 0265): a photo (JPEG, or a PNG, GIF or WebP as it was) or a video (MP4 or
QuickTime).

## struct PickedMedia

```ceesafe
public struct PickedMedia {
    public path: String;
    public kind: MediaKind;
}
```

A photo or a video from the library or the camera (ADR 0265): a copy in the app's temporary folder, the program's
to read with `File` and to delete.

## struct MediaPicker

```ceesafe
public struct MediaPicker
```

The system's photo library and camera (§26.13, ADR 0265): modal, as the file dialogs are. On iOS the photo picker
(PHPicker, no permission) and the camera (UIImagePickerController, which needs the app's `NSCameraUsageDescription`,
and `NSMicrophoneUsageDescription` for a video); on Android the system's photo picker (or the content chooser
before it) and the camera's app. A photo comes as JPEG (a HEIC or HEIF made JPEG at quality 0.9; a PNG, GIF or WebP
as it was), a video as the system gives it. A capture is also kept in the system's gallery (on iOS when the app has
`NSPhotoLibraryAddUsageDescription`). On the desktops `pick` is the open dialog for the photos' and videos' files,
and there is no camera.

```
let picked = MediaPicker.pick(mut window, true, false, 4)?;     // up to four photos
for (item in picked.view()) {
    let bytes = File.readAll(item.path.view())?;
}
match (MediaPicker.capture(mut window, MediaKind.Video)?) {
    Some(video) => {}
    null => {} // cancelled
}
```

### MediaPicker.pick

```ceesafe
public fn pick(
    window: borrow mut Window,
    photos: bool,
    videos: bool,
    limit: u32,
) -> Result<Vector<PickedMedia>, WindowError>
```

Photos, videos or both from the library, up to `limit` of them (1: one, and 0 is taken as 1); empty when the
user cancelled. `Unsupported` when neither `photos` nor `videos` is asked for.

### MediaPicker.capture

```ceesafe
public fn capture(window: borrow mut Window, kind: MediaKind) -> Result<PickedMedia?, WindowError>
```

A photo or a video from the camera, or null when the user cancelled. `Unsupported` where there is no camera
(`canCapture`); `Resources` when the system refused (the camera's permission, or an iOS app without the usage
description, which iOS would end).

### MediaPicker.captureVideo

```ceesafe
public fn captureVideo(window: borrow mut Window, seconds: u32) -> Result<PickedMedia?, WindowError>
```

A video from the camera as `capture`'s, at most `seconds` long (0: no limit; ADR 0374): iOS stops recording
there; on Android the limit is asked of the camera's app, and one that ignores it can give a longer video
(`VideoFile.milliseconds` tells).

### MediaPicker.canCapture

```ceesafe
public fn canCapture(kind: MediaKind) -> bool
```

Whether this device can capture a photo or a video with its camera: false on the desktops and in a simulator.
Safety: the runtime takes a number and answers one.

## struct ShareSheet

```ceesafe
public struct ShareSheet
```

The system's share sheet (§26.13, ADR 0268): another app takes the program's files and text. On iOS the share sheet
(UIActivityViewController), on Android the chooser for a send, each file handed as a `content:` URI of the app's
provider with a grant to read it (the packer declares `org.ceesafe.Files`), on macOS the sharing picker beside the
window. Windows, Linux and FreeBSD have no share sheet: `Unsupported`.

```
ShareSheet.share(mut window, ["photo.jpg"][0..1], "")?;
```

### ShareSheet.share

```ceesafe
public fn share(
    window: borrow mut Window,
    paths: Slice<StringView>,
    text: StringView,
) -> Result<void, WindowError>
```

Offers the files at `paths` and `text` (either may be empty, not both) to the other apps; returns when the sheet
is closed on iOS, at once where the system does not say. Whether the user shared is not answered. `Unsupported`
with nothing to share or a path holding a line break; `Resources` when a file is not there or the system
refused.

## struct Launcher

```ceesafe
public struct Launcher
```

Opening a file or a link with the system (§26.13, ADR 0268): the app the system has for it. iOS previews a file
(UIDocumentInteractionController) or offers the apps that open it, and opens a link with UIApplication; Android
views either (a file as a `content:` URI of the app's provider, as ShareSheet hands it); macOS NSWorkspace, Windows
ShellExecuteW, Linux and FreeBSD `xdg-open`.

```
Launcher.openFile(mut window, "report.pdf")?;
Launcher.openLink(mut window, "https://example.com")?;
```

### Launcher.openFile

```ceesafe
public fn openFile(window: borrow mut Window, path: StringView) -> Result<void, WindowError>
```

Opens the file at `path` in the system's app for its type; returns once it is handed over (on iOS when the
preview is closed). `Unsupported` when no app opens it; `Resources` when it is not there or the system refused.

### Launcher.openLink

```ceesafe
public fn openLink(window: borrow mut Window, url: StringView) -> Result<void, WindowError>
```

Opens `url` in the system's app for it (the browser, mail, the phone), once handed over. Only `http:`, `https:`,
`mailto:` and `tel:` links are opened: any other scheme (`file:`, an app's own) is `Unsupported`, so that a link
from a message neither opens the app's files nor starts another app by its scheme.

## enum HapticKind

```ceesafe
public enum HapticKind {
    Light,
    Medium,
    Heavy,
    Selection,
    Success,
    Warning,
    Error,
}
```

A haptic's feel (ADR 0270): an impact's weight, a selection's tick, or an outcome's pattern.

## struct Haptics

```ceesafe
public struct Haptics
```

Haptics (§26.13, ADR 0270): a short vibration as feedback, as the system's own controls give it. iOS: the feedback
generators (UIImpactFeedbackGenerator, UISelectionFeedbackGenerator, UINotificationFeedbackGenerator); Android:
the window's view's performHapticFeedback, which follows the user's setting for touch feedback and needs no
permission; macOS: NSHapticFeedbackManager (a Force Touch trackpad's). Where there are none (Windows, Linux,
FreeBSD, a device without a vibrator, a scripted window) a haptic does nothing.

```
Haptics.play(mut window, HapticKind.Light);
```

### Haptics.play

```ceesafe
public fn play(window: borrow mut Window, kind: HapticKind)
```

Plays `kind`'s haptic now, or does nothing where the device has none.
Safety: the runtime takes the window and a number, and answers one.

### Haptics.available

```ceesafe
public fn available(window: borrow Window) -> bool
```

Whether this device may play haptics: a phone (iOS; Android with a vibrator) or a Mac; false elsewhere.
Safety: the runtime takes the window and answers a number.

## struct Contact

```ceesafe
public struct Contact {
    public name: String;
    public phones: Vector<String>;
}
```

A contact from the address book (ADR 0271): its name (given and family, else its organization) and its phone
numbers as the address book writes them.

## struct Contacts

```ceesafe
public struct Contacts
```

The address book (§26.13, ADR 0271). `read` asks the system's permission once (iOS and macOS: the app's
`NSContactsUsageDescription`; Android: `READ_CONTACTS`, declared by the packer) and gives every contact with its
numbers; `pick` is the system's picker for one contact (iOS's CNContactPickerViewController, Android's picker of
phone numbers), which needs no permission. Windows, Linux, FreeBSD and the Mac's `pick`: `Unsupported`.

```
let everyone = Contacts.read(mut window)?;
match (Contacts.pick(mut window)?) {
    Some(one) => {}
    null => {} // cancelled
}
```

### Contacts.read

```ceesafe
public fn read(window: borrow mut Window) -> Result<Vector<Contact>, WindowError>
```

Every contact with its numbers; `Resources` when the permission is refused (or an iOS app has no usage
description, which iOS would end it for).

### Contacts.pick

```ceesafe
public fn pick(window: borrow mut Window) -> Result<Contact?, WindowError>
```

One contact chosen in the system's picker (Android: one of its numbers), or null when the user cancelled.

## struct GoogleAccount

```ceesafe
public struct GoogleAccount {
    public name: String;
    public token: String;
}
```

A Google account on the person's phone, and an access token for one of its services (§26.13, ADR 0372): what a
program sends as `Authorization: Bearer` to Google's web APIs. Android only, where the phone holds the accounts;
elsewhere `Unsupported` (as on an Android phone without Google's services), and a program signs in on the web.

Google knows the app by its package's name and signing certificate, which are registered as an Android OAuth client
in the app's Google project; the program has no key or secret.

```
let scope = "https://www.googleapis.com/auth/drive.appdata";
match (GoogleAccount.authorize(mut window, scope, "", "")?) {
    Some(account) => {} // account.name is kept for the next time, account.token is good for about an hour
    null => {} // cancelled, or refused
}
```

### GoogleAccount.authorize

```ceesafe
public fn authorize(
    window: borrow mut Window,
    scope: StringView,
    account: StringView,
    stale: StringView,
) -> Result<GoogleAccount?, WindowError>
```

A token for `scope` (several are separated by spaces). With an empty `account` the person chooses one in the
system's chooser; a name kept from an earlier answer is asked without it, and nothing is shown when the person
has agreed before. `stale` is a token the service no longer took (HTTP 401), or empty: the phone keeps tokens,
and would give the same one again. Null when the person cancelled. It returns when the person has answered.
`Resources`: no connection, or Google does not know the app.

## enum Permission

```ceesafe
public enum Permission {
    Microphone,
    Camera,
    Notifications,
    Photos,
    Contacts,
    Location,
}
```

A permission a CeeSafe feature asks the user for (ADR 0331). A later feature that needs another adds a variant: a
`match` over them names the ones it shows and ends with `_`.

## enum PermissionState

```ceesafe
public enum PermissionState {
    Allowed,
    Limited,
    NotAsked,
    Blocked,
    Restricted,
    Off,
}
```

What the user has allowed of a `Permission` (ADR 0331).

## struct Permissions

```ceesafe
public struct Permissions
```

The user's permissions (ADR 0331): what each is, the system's prompt while it can still be shown, and the app's page
in the system's settings, the only way back after a refusal (iOS shows a prompt once; Android twice).

```
match (Permissions.state(mut window, Permission.Camera)?) {
    PermissionState.NotAsked => { let now = Permissions.request(mut window, Permission.Camera)?; }
    PermissionState.Allowed => {}
    PermissionState.Limited => {}
    _ => { Permissions.openSettings(mut window)?; }
}
```

The features ask their own permission as they start, as before; these say it without starting them. A scripted
window answers `state` from the script's `permission:NAME:STATE` items (NotAsked without one), a request from
`NotAsked` from its next `dialog` item (`dialog:granted` Allowed, `dialog:limited` Limited, anything else Blocked),
and `openSettings` takes its next `dialog` item, as opening a link does.

### Permissions.state

```ceesafe
public fn state(window: borrow mut Window, permission: Permission) -> Result<PermissionState, WindowError>
```

The permission's state, without showing anything. `Unsupported` only where it cannot be told (a command-line
program's notifications on macOS, `ceesafec run --interp`).

### Permissions.request

```ceesafe
public fn request(window: borrow mut Window, permission: Permission) -> Result<PermissionState, WindowError>
```

The system's prompt when the state is `NotAsked`, then the state; in any other state the state, and nothing is
shown (the system would show nothing either). The app declares the permission as the feature needs it (the
packer's `--microphone`, `--camera`, `--contacts`, `--photos`, `--location`); without the usage description iOS
would end the app, so the request is `Resources` and asks nothing.

### Permissions.openSettings

```ceesafe
public fn openSettings(window: borrow mut Window) -> Result<void, WindowError>
```

Opens this app's page in the system's settings (iOS, Android), or the system's privacy settings (macOS,
Windows); `Unsupported` on Linux and FreeBSD. It returns when the page is open: a program asks `state` again as
its window comes back to the front.

## struct Position

```ceesafe
public struct Position {
    public latitude: f64;
    public longitude: f64;
    public accuracy: f64;
    public at: i64;
}
```

Where the device is, as `Locator` measured it (ADR 0463).

## enum LocateFor

```ceesafe
public enum LocateFor<region r> {
    App,
    Sharing(StringView<r>, StringView<r>, StringView<r>),
}
```

How long a `Locator` is to go on (ADR 0463).

## struct Locator

```ceesafe
@noncopy
public struct Locator {
    drop { … }
}
```

Where the device is (§26.13, ADR 0463). iOS and macOS: CLLocationManager (the app's
`NSLocationWhenInUseUsageDescription`, on macOS too); Android: LocationManager (`ACCESS_FINE_LOCATION` and
`ACCESS_COARSE_LOCATION`, declared by the packer), without Google Play's services. Windows, Linux and FreeBSD:
`Unsupported`. One at a time in a program; dropped, it stops. `next`, `stopped` and the drop may be on any one thread:
a program that shares in the background reads it on one of its own, while no frame is drawn.

```
var here = Locator.start(mut window, LocateFor.App)?;
match (here.next()?) { // each frame: it never waits
    Some(p) => {} // p.latitude, p.longitude, within p.accuracy metres
    null => {} // nothing new: the first may take many seconds
}
```

The first positions may be off by kilometres, and the next ones are more exact: a program waits for one that is good
enough, for as long as its user will. A scripted window gives its script's `position:LAT,LON,METRES` items.

### Locator.start

```ceesafe
public fn start(window: borrow mut Window, how: LocateFor) -> Result<Locator, WindowError>
```

Asks the permission when it was not asked yet, and starts, giving a position a second at the most. `Resources`
when the permission is refused or not declared, location is switched off for the device (`Permissions.state`
tells which), or another locator runs.
Safety: the runtime reads the window and the texts during the call only; the locator it gives is given back once (drop).

### Locator.next

```ceesafe
public fn next(borrow mut this) -> Result<Position?, WindowError>
```

The newest position measured since the last call, or null when there is none; never one measured more than ten
seconds before the start (ten minutes on Android with the approximate permission alone, for which the system
measures no more often). It does not wait. `Resources` when there will be no more: the permission was taken back,
or location switched off, or the user ended a sharing (`stopped`).
Safety: the runtime writes four numbers.

### Locator.stopped

```ceesafe
public fn stopped(borrow this) -> bool
```

Whether the user ended a sharing with the button in its notification (Android), once `next` has given
`Resources`. The program drops the locator then.
Safety: a plain call.

## struct AudioRecorder

```ceesafe
@noncopy
public struct AudioRecorder {
    drop { … }
}
```

A voice note being recorded (§26.13, ADR 0272): AAC in an MPEG-4 file (.m4a) from the microphone. iOS and macOS:
AVAudioRecorder (the app's `NSMicrophoneUsageDescription`); Android: MediaRecorder (`RECORD_AUDIO`, declared by the
packer). Windows, Linux and FreeBSD: `Unsupported`. Dropped without `stop`, the recording is cancelled.

```
var note = AudioRecorder.start(mut window, "note.m4a")?;
let loud = note.level();             // 0 to 1, for a meter
let ms = note.stop()?;               // how long it is
```

### AudioRecorder.start

```ceesafe
public fn start(window: borrow mut Window, path: StringView) -> Result<AudioRecorder, WindowError>
```

Asks the microphone's permission (once) and starts recording to `path`, which it writes. `Resources` when the
permission is refused or the microphone cannot be had.
Safety: the runtime reads the path during the call; the recorder it gives is given back once (stop or drop).

### AudioRecorder.level

```ceesafe
public fn level(borrow this) -> f32
```

How loud it is now, 0 (silence) to 1, for a level meter.
Safety: the runtime reads its recorder's meter.

### AudioRecorder.stop

```ceesafe
public fn stop(borrow mut this) -> Result<u64, WindowError>
```

Stops, and the file is the voice note: how long it is, in milliseconds. `Resources` when nothing was recorded.
Safety: the runtime's recorder is given back here, and not again at the drop.

### AudioRecorder.cancel

```ceesafe
public fn cancel(borrow mut this)
```

Stops, and the file is deleted.
Safety: as stop.

## struct AudioPlayer

```ceesafe
@noncopy
public struct AudioPlayer {
    drop { … }
}
```

A sound file being played (§26.13, ADR 0272): a voice note, or any file the system plays (AAC, MP3, WAV). iOS and
macOS: AVAudioPlayer; Android: MediaPlayer. Windows, Linux and FreeBSD: `Unsupported`. Closed at its drop.

```
var player = AudioPlayer.open("note.m4a")?;
player.play();
let at = player.position();          // milliseconds
```

### AudioPlayer.open

```ceesafe
public fn open(path: StringView) -> Result<AudioPlayer, WindowError>
```

The file at `path`, ready to play. `Resources` when it cannot be played.
Safety: the runtime reads the path during the call; the player it gives is given back once (drop).

### AudioPlayer.play

```ceesafe
public fn play(borrow mut this)
```

Plays from where it is (the start, or where it was paused or sought).
Safety: the runtime's player.

### AudioPlayer.pause

```ceesafe
public fn pause(borrow mut this)
```

Safety: the runtime's player.

### AudioPlayer.seek

```ceesafe
public fn seek(borrow mut this, ms: u64)
```

Moves to `ms` milliseconds from the start.
Safety: the runtime's player.

### AudioPlayer.position

```ceesafe
public fn position(borrow this) -> u64
```

Where it is, in milliseconds.
Safety: the runtime's player.

### AudioPlayer.duration

```ceesafe
public fn duration(borrow this) -> u64
```

How long the file is, in milliseconds.
Safety: the runtime's player.

### AudioPlayer.playing

```ceesafe
public fn playing(borrow this) -> bool
```

Whether it is playing now (false once it reaches the end).
Safety: the runtime's player.

## enum PdfError

```ceesafe
@derive(Equal)
public enum PdfError {
    Unsupported,
    NotPdf,
    NoPage,
    TooLarge,
    Failed,
}
```

Why a PDF's page could not be had (ADR 0418).

## struct PdfPageSize

```ceesafe
@derive(Equal)
public struct PdfPageSize {
    public width: f64;
    public height: f64;
}
```

A page's size in points (1/72 inch), as it is shown: its crop box, turned by its rotation.

## struct PdfDocument

```ceesafe
@noncopy
public struct PdfDocument {
    drop { … }
}
```

A PDF read by the system's own renderer, whose pages are drawn into pixels (ADR 0418): to show a report, a statement
or any PDF in the app. Android: PdfRenderer; iOS and macOS: CoreGraphics; Windows: Windows.Data.Pdf. Linux, FreeBSD
and the interpreter: `Unsupported`. It needs no window and may be used on any thread, one at a time: draw pages off
the UI thread (`Async.blocking`), since a page takes tens of milliseconds. Closed at its drop.

```
let pdf = PdfDocument.open("report.pdf")?;
let size = pdf.pageSize(0)?;                         // points
let w: u32 = 1080;
let h = truncate<u32>((size.height * 1080.0 / size.width).round());
var pixels = Vector<u32>.withLength(w as usize * h as usize, 0)?;
pdf.render(0, w, h, mut pixels.viewMut())?;          // 0xAABBGGRR, on white: Raster.imagePixelsMut takes them
```

### PdfDocument.open

```ceesafe
public fn open(path: StringView) -> Result<PdfDocument, PdfError>
```

The PDF at `path`. `NotPdf` when the system does not read it as one; `Unsupported` where there is no renderer.
Safety: the runtime reads the path during the call and writes the handle; the document it gives is given back
once (drop).

### PdfDocument.pageCount

```ceesafe
public fn pageCount(borrow this) -> usize
```

How many pages it has.

### PdfDocument.pageSize

```ceesafe
public fn pageSize(borrow this, index: usize) -> Result<PdfPageSize, PdfError>
```

Page `index`'s size (from 0), in points, as it is shown.
Safety: the runtime's document; it writes the two sizes into `size`.

### PdfDocument.render

```ceesafe
public fn render(
    borrow this,
    index: usize,
    width: u32,
    height: u32,
    pixels: SliceMut<u32>,
) -> Result<void, PdfError>
```

Draws page `index` scaled to fill `width` × `height` pixels on white into `pixels`, row by row from the top,
each pixel 0xAABBGGRR (bytes R, G, B, A, alpha 255). `pixels` holds at least `width × height`; at most
16 777 216 pixels a page.
Safety: the runtime's document; it writes `width × height` pixels, which `pixels` holds (checked).

## struct CallAudio

```ceesafe
@noncopy
public struct CallAudio {
    drop { … }
}
```

A call's audio (§26.13, ADR 0277): the microphone and the speaker at once, 48 kHz mono 16-bit samples, through the
system's voice processing (its echo canceller, noise suppressor and gain control). One at a time. iOS and macOS: a
VoiceProcessingIO audio unit, iOS's audio session in VoiceChat mode; Android: AudioRecord from VOICE_COMMUNICATION
with the platform's AcousticEchoCanceler, and an AudioTrack for voice communication. Windows (ADR 0281): the Voice
Capture DSP's echo canceller on the default microphone and output, and WASAPI to play; no permission is asked (the
system's privacy settings decide). Linux (ADR 0288): PipeWire, through its echo canceller (WebRTC's processing) on
the default microphone and output, or those alone where the canceller is missing; no permission is asked. FreeBSD:
`Unsupported`. `read` and `write` never wait: the system's audio threads fill and drain a second's ring each way.

```
var audio = CallAudio.start(mut window, false)?;   // the microphone's permission, then the earpiece
let n = audio.read(mut mic[..]);                   // what was captured since
audio.write(decoded[..]);                          // to play; audio.queued() says how much waits
```

### CallAudio.start

```ceesafe
public fn start(window: borrow mut Window, speaker: bool) -> Result<CallAudio, WindowError>
```

Asks the microphone's permission (once) and starts: through the loudspeaker (`speaker`) or the earpiece (the
phones; macOS plays through its output). `Resources` when the permission is refused or the audio cannot be had.
Safety: the runtime's call audio is given back once (stop or drop).

### CallAudio.startGranted

```ceesafe
public fn startGranted(speaker: bool) -> Result<CallAudio, WindowError>
```

As `start`, without asking the microphone's permission, for code with no window: a call answered on the system's
call screen while the app is in the background (ADR 0278). The permission must have been given before (a
`start`); where it was not, the system gives silence or `Resources`.
Safety: as start.

### CallAudio.read

```ceesafe
public fn read(borrow mut this, into: SliceMut<i16>) -> usize
```

The samples captured since the last call, as many as fit in `into`: how many.
Safety: the runtime writes at most `into.length` samples.

### CallAudio.write

```ceesafe
public fn write(borrow mut this, samples: Slice<i16>) -> usize
```

Queues `samples` to be played: how many were taken (fewer when a second's worth already waits).
Safety: the runtime reads at most `samples.length` samples.

### CallAudio.queued

```ceesafe
public fn queued(borrow this) -> usize
```

The samples waiting to be played.
Safety: the runtime reads its ring's counters.

### CallAudio.setMuted

```ceesafe
public fn setMuted(borrow mut this, on: bool)
```

Silences the microphone (what `read` gives is zeros) or not.
Safety: the runtime sets a flag.

### CallAudio.setSpeaker

```ceesafe
public fn setSpeaker(borrow mut this, on: bool)
```

The loudspeaker, or the earpiece (the phones).
Safety: the runtime routes its audio.

## struct SoundOutput

```ceesafe
@noncopy
public struct SoundOutput {
    drop { … }
}
```

A program's own sound to the default output (§26.13, ADR 0302): interleaved 16-bit samples at a rate (8000 to
192000) and one or two channels, as they are made: a virtual machine's guest, a synthesizer, a game. No microphone
and no permission; no voice processing. `write` never waits: a second's ring between the program and the system's
audio thread, which plays silence where it runs dry (counted in `underruns` once something was written). Several
may play at once, the system mixing them. macOS: a DefaultOutput audio unit, following the user's choice of output;
Linux: a PipeWire playback stream. Windows, iOS, Android, FreeBSD: `Unsupported`. Stopped at its drop.

```
var out = SoundOutput.start(48000, 2)?;   // the default output; Resources when there is none
let taken = out.write(samples[..]);       // interleaved; fewer when the ring is full
let waiting = out.queued();               // frames not yet played
out.setVolume(0.5);
```

### SoundOutput.start

```ceesafe
public fn start(rate: u32, channels: u32) -> Result<SoundOutput, WindowError>
```

Starts an output at `rate` (8000 to 192000) with `channels` (1 or 2): `Unsupported` for others or where the
system has none of these, `Resources` when the system refuses (no output device).
Safety: the runtime's output is given back once (the drop).

### SoundOutput.write

```ceesafe
public fn write(borrow mut this, samples: Slice<i16>) -> usize
```

Queues interleaved samples to be played: how many were taken (whole frames; fewer when the ring is full).
Safety: the runtime reads at most `samples.length` samples.

### SoundOutput.queued

```ceesafe
public fn queued(borrow this) -> usize
```

The frames written and not yet played.
Safety: the runtime reads its ring's counters.

### SoundOutput.underruns

```ceesafe
public fn underruns(borrow this) -> u64
```

How often the system found the ring dry after something was written.
Safety: the runtime reads a counter.

### SoundOutput.setVolume

```ceesafe
public fn setVolume(borrow mut this, v: f32)
```

The stream's own volume, 0.0 (silent) to 1.0 (as written).
Safety: the runtime sets a value.

### SoundOutput.setMuted

```ceesafe
public fn setMuted(borrow mut this, on: bool)
```

Silences the stream, or not.
Safety: the runtime sets a flag.

## struct VideoSettings

```ceesafe
public struct VideoSettings {
    public width: u32;
    public height: u32;
    public framesPerSecond: u32;
    public bitsPerSecond: u32;
    public front: bool;
}
```

What `CallVideo.start` asks of the camera and its encoder (ADR 0279).

### VideoSettings.call

```ceesafe
public fn call() -> VideoSettings
```

A call's, as the MAUI app sends: 720 by 1280 (portrait), 30 frames a second, 1.5 Mbit/s, the front camera.

## struct EncodedFrame

```ceesafe
public struct EncodedFrame {
    public data: Vector<u8>;
    public timestamp: u32;
    public keyframe: bool;
}
```

One frame the camera's encoder gave: an H.264 access unit, Annex B (00 00 00 01 before each NAL unit; the SPS and
PPS before an IDR), its RTP timestamp at 90 kHz from the capture clock, and whether it is a keyframe.

## struct DesktopSound

```ceesafe
@noncopy
public struct DesktopSound {
    drop { … }
}
```

What the computer plays (§26.13, ADR 0282): the sound of the system's output, without this process's own (nor,
on Windows, its children's), 48 kHz mono 16-bit samples: what a desktop-sharing session sends with its picture. One
at a time. Windows 10 2004 or later: WASAPI's process loopback, excluding this process's tree; macOS 13 or later:
ScreenCaptureKit's audio of the main display, excluding this process's (the process needs the Screen Recording
permission, which a program without a window cannot ask: `Resources` without it). Linux (ADR 0288): PipeWire, the
other programs' playback streams linked to a capture of this process's (its own and its children's left out). iOS,
Android and FreeBSD: `Unsupported`. `read` never waits: the system's audio thread fills a second's ring.

```
var sound = DesktopSound.start()?;
let n = sound.read(mut samples[..]);   // what the computer played since
```

### DesktopSound.start

```ceesafe
public fn start() -> Result<DesktopSound, WindowError>
```

Starts capturing what the computer plays. `Resources` when the system refuses it (no permission, no output).
Safety: the runtime's capture is given back once, at the drop.

### DesktopSound.read

```ceesafe
public fn read(borrow mut this, into: SliceMut<i16>) -> usize
```

The samples played since the last call, as many as fit in `into`: how many.
Safety: the runtime writes at most `into.length` samples.

## struct CallVideo

```ceesafe
@noncopy
public struct CallVideo {
    drop { … }
}
```

A call's video (§26.13, ADR 0279): the camera encoded as H.264 by the system, and the other side's H.264 decoded
and shown by the system in a layer under the window's pixels, with the camera's preview. One at a time. iOS and
macOS: AVCaptureSession, VTCompressionSession, AVSampleBufferDisplayLayer and AVCaptureVideoPreviewLayer.
Windows, Linux and FreeBSD: `Unsupported`. The window's pixels are shown with their alpha from the first `place`:
the program leaves the video's rectangles transparent and draws the call's controls over them.

```
var video = CallVideo.start(mut window, VideoSettings.call())?;   // the camera's permission, then the camera
while (video.take() is Some(f)) { session.sendVideo(f.data.view(), f.timestamp, now); }
video.show(frame.data.view());                                    // the other side's, decoded and shown
video.place(Some(remote), Some(preview));                         // in points from the window's top left
```

### CallVideo.start

```ceesafe
public fn start(window: borrow mut Window, settings: VideoSettings) -> Result<CallVideo, WindowError>
```

Asks the camera's permission (once) and starts the camera and its encoder. `Resources` when the permission is
refused or the camera cannot be had; `Unsupported` where there is no camera.
Safety: the runtime's call video is given back once (stop or drop).

### CallVideo.take

```ceesafe
public fn take(borrow mut this) -> EncodedFrame?
```

The oldest frame the encoder gave and the program has not taken, if any (at most eight wait; a ninth drops the
oldest and makes the next a keyframe).
Safety: the runtime writes at most the buffer's length, and two words.

### CallVideo.show

```ceesafe
public fn show(borrow mut this, accessUnit: Slice<u8>) -> bool
```

The other side's access unit (Annex B, as `webrtc`'s assembler gives it), decoded and shown in the remote
rectangle: whether it was shown. False while the decoder waits for a keyframe (before the first SPS and PPS,
or after the system's decoder started again): ask the other side for one (a PLI).
Safety: the runtime reads `accessUnit.length` bytes.

### CallVideo.place

```ceesafe
public fn place(borrow mut this, remote: WindowBox?, preview: WindowBox?)
```

Where the other side's video and the camera's preview are, in points from the window's top left; null hides
one. The window's pixels are shown with their alpha over them from the first call.
Safety: the runtime moves its layers.

### CallVideo.showFrom

```ceesafe
public fn showFrom(borrow mut this, stream: u32, accessUnit: Slice<u8>) -> bool
```

The remote stream `stream`'s access unit (ADR 0317): another person's video in a call of several, each stream
(0 to 3) with its own decoder and its own view, as `show`'s (which is stream 0). False while that decoder waits
for a keyframe (ask that person for one), and for a stream above 3.
Safety: the runtime reads `accessUnit.length` bytes.

### CallVideo.placeStream

```ceesafe
public fn placeStream(borrow mut this, stream: u32, box: WindowBox?)
```

Where the remote stream `stream`'s video is, in points from the window's top left; null hides it (ADR 0317).
Stream 0 is `place`'s remote video. Every stream's view is under the preview and under the window's pixels.
Safety: the runtime moves its layer.

### CallVideo.endStream

```ceesafe
public fn endStream(borrow mut this, stream: u32)
```

The remote stream `stream` ended (its person left, ADR 0317): its decoder stops and its view goes. A later
`showFrom` or `placeStream` starts it again, from a keyframe.
Safety: the runtime stops the stream's decoder.

### CallVideo.requestKeyframe

```ceesafe
public fn requestKeyframe(borrow mut this)
```

The next frame a keyframe (a PLI or a FIR came).
Safety: the runtime sets a flag.

### CallVideo.setBitrate

```ceesafe
public fn setBitrate(borrow mut this, bitsPerSecond: u32)
```

The encoder's average bitrate, in bits a second (from the receiver's reports and REMB).
Safety: the runtime sets the encoder's rate for its next frame.

### CallVideo.setCamera

```ceesafe
public fn setCamera(borrow mut this, on: bool)
```

The camera on, or off: no frames, the preview hidden (the other side shows its own picture of the caller).
Safety: the runtime sets a flag.

## enum IncomingCallKind

```ceesafe
public enum IncomingCallKind {
    Ringing,
    Answered,
    Declined,
    Ended,
    Muted,
    Unmuted,
}
```

What the user did with a call the system showed (ADR 0278).

## struct IncomingCallEvent

```ceesafe
public struct IncomingCallEvent {
    public kind: IncomingCallKind;
    public callId: String;
    public name: String;
}
```

One of IncomingCalls' events: what happened, to which call (the push's `callId`), and who calls.

## struct IncomingCalls

```ceesafe
public struct IncomingCalls
```

Calls that ring while the app is not running (§26.13, ADR 0278). iOS: an app with the `voip` background mode
(CeeUI's packer's `--calls`) has a PushKit registry and a CallKit provider from its launch; a VoIP push is reported
to CallKit at once from its payload's `callId`, `fromName` (or `fromPhone`) and `video`, so the system's call shows
on the lock screen, and its Answer, Decline, End and mute come here. Android: a call push (data `kind` "call") that
comes while the program is not running shows a full-screen call notification (the packer's PushService), whose
Answer or Decline starts the app: `next` gives that choice once. Elsewhere there are none.

```
// each frame:
match (IncomingCalls.next()) {
    Some(e) => { if (e.kind is IncomingCallKind.Answered) { answer(e.callId.view()); } }
    null => {}
}
IncomingCalls.end(callId);          // the call is over: the system's call goes
```

### IncomingCalls.voipToken

```ceesafe
public fn voipToken() -> String?
```

The VoIP push token (iOS), hex, for the server; null before iOS gives it, and elsewhere.
Safety: the runtime writes at most the buffer's length.

### IncomingCalls.next

```ceesafe
public fn next() -> IncomingCallEvent?
```

The next event, if any.
Safety: the runtime writes zero-ended text within each buffer.

### IncomingCalls.ring

```ceesafe
public fn ring(callId: StringView, name: StringView)
```

Shows the incoming call `callId` from `name` as the system's call, for a program that learnt of it itself while
it was in the background: CallKit's incoming call (iOS, with its Ringing event), Android's call notification.
Nothing elsewhere.
Safety: the runtime reads both texts during the call.

### IncomingCalls.answer

```ceesafe
public fn answer(callId: StringView) -> bool
```

The program's own Accept for the call `callId`: true when the system's call screen has it and answers it, whose
`Answered` event then follows (iOS: CallKit answers, owns the call and activates its audio session, which
`CallAudio` waits for; so answer from that event, with `CallAudio.startGranted`). False when the system does
not have it (Android takes its notification away): the program answers as for any call.
Safety: the runtime reads the id during the call.

### IncomingCalls.offer

```ceesafe
public fn offer(callId: StringView, title: StringView, text: StringView)
```

Shows the call `callId` as a call to join (ADR 0316), for a program that learnt of it itself while it was in the
background: the system's notice with `title` and `text`, without ringing. Joining it (its Join, or a tap) gives
an `Answered` event named `title`; a notice swiped away gives none; `end` takes it away. Android: a heads-up
notification on its own quiet channel, with Join, gone after 40 s. iOS: a local notification (as
`Notifications.show`, with the id `call:<callId>`) whose tap opens the app, not yet reported. Nothing
elsewhere. Not from the window's thread (iOS's notification waits for the system).
Safety: the runtime reads the three texts during the call.

### IncomingCalls.end

```ceesafe
public fn end(callId: StringView)
```

The call `callId` is over (ended here, or by the other side): the system's call screen or notification goes,
and its call to join (`offer`).
Safety: the runtime reads the id during the call.

## struct VideoPlayer

```ceesafe
public struct VideoPlayer
```

A video played in the system's own player over the app (§26.13, ADR 0273): its controls, full screen on the
phones, a window of its own on macOS. `show` returns when the user closes it (Done, Back, the window's close
button). iOS: AVKit's AVPlayerViewController; macOS: AVPlayerView, run modally; Android: a full-screen dialog of a
VideoView with the system's MediaController. Windows, Linux and FreeBSD: `Unsupported` (`Launcher.openFile` opens
the system's player there). A scripted window takes its next `dialog` item.

```
VideoPlayer.show(mut window, "clip.mp4")?;
```

### VideoPlayer.show

```ceesafe
public fn show(window: borrow mut Window, path: StringView) -> Result<void, WindowError>
```

Plays the video at `path` until the user closes the player. `Resources` when there is no file there or it
cannot be played.

## struct VideoView

```ceesafe
@noncopy
public struct VideoView {
    drop { … }
}
```

A video file played inside a window, under the program's own controls (§26.13, ADR 0335): a layer under the
window's pixels, in a rectangle the program places and leaves transparent, as call video's (ADR 0279). It plays
with its sound; the program draws the controls (play, pause, a scrubber) and reads the time played while it
redraws. iOS and macOS: AVPlayer and AVPlayerLayer; Android: MediaPlayer on a SurfaceView. Windows, Linux,
FreeBSD and the interpreter: `Unsupported` (`VideoPlayer.show` or `Launcher.openFile` play it there). A scripted
window has a scripted view (ADR 0335 §2.4).

```
var video = VideoView.open(mut window, "clip.mp4")?;
video.place(Some(WindowBox { x: 0, y: 62, width: 390, height: 600 }));
video.play();
// each frame: draw the transport over the box, from video.position() and video.duration()
```

### VideoView.open

```ceesafe
public fn open(window: borrow mut Window, path: StringView) -> Result<VideoView, WindowError>
```

The video at `path`, loaded, paused at its start, shown nowhere yet. `Resources` when there is no file there
or the system will not play it, or the window has four already; `NotMainThread` off the window thread.
Safety: the runtime reads `path`'s bytes; the view it gives is given back once (drop).

### VideoView.place

```ceesafe
public fn place(borrow mut this, box: WindowBox?)
```

Where the video shows, in points from the window's top left: fitted inside the box at its own shape, centred,
the rest black; null hides it. CeeUI leaves the box transparent and draws over it.
Safety: the runtime moves its layer.

### VideoView.play

```ceesafe
public fn play(borrow mut this)
```

Plays from where it is, with its sound; at its end, from the start.
Safety: the runtime hands the order to the player.

### VideoView.pause

```ceesafe
public fn pause(borrow mut this)
```

Stops where it is.
Safety: the runtime hands the order to the player.

### VideoView.seek

```ceesafe
public fn seek(borrow mut this, milliseconds: u64)
```

Goes to `milliseconds` from the start (at most the length), playing or paused as it was.
Safety: the runtime hands the order to the player.

### VideoView.position

```ceesafe
public fn position(borrow this) -> u64
```

The time played, in milliseconds.
Safety: the runtime reads the player's state.

### VideoView.duration

```ceesafe
public fn duration(borrow this) -> u64?
```

The video's length in milliseconds; null until the system knows it.
Safety: the runtime reads the player's state.

### VideoView.playing

```ceesafe
public fn playing(borrow this) -> bool
```

Whether it plays: false while paused, and from its end.
Safety: the runtime reads the player's state.

### VideoView.ended

```ceesafe
public fn ended(borrow this) -> bool
```

Whether it reached its end, with no `play` or `seek` since.
Safety: the runtime reads the player's state.

## enum ScanState

```ceesafe
public enum ScanState {
    Waiting,
    Code,
    Frame,
    Closed,
}
```

What a code scanner has for the program since it last asked (ADR 0274).

## enum ScanCodes

```ceesafe
public enum ScanCodes {
    Qr,
    Barcodes,
    All,
}
```

The codes a scanner looks for (`CodeScanner.openFor`, ADR 0361).

## struct CodeScanner

```ceesafe
@noncopy
public struct CodeScanner {
    drop { … }
}
```

A live camera over the app, for reading a QR code or a product's barcode (§26.13, ADRs 0274 and 0361): the back
camera's picture full screen with a Cancel button, until the program closes it (at its drop) or the user does. iOS
reads the codes itself (AVFoundation's metadata output); Android gives the frames' luminance, for a decoder of the
program's (CeeSafeLibs' `qrcode` and `barcode`). The camera's permission is asked first (`Resources` when refused).
Windows, Linux, FreeBSD and macOS: `Unsupported`.

```
var scanner = CodeScanner.open(mut window)?;
// each frame of the app:
match (scanner.poll()?) {
    ScanState.Code => found(scanner.code()),
    ScanState.Frame => { /* QrReader.read(scanner.luminance(), scanner.width(), scanner.height(), scanner.width()) */ }
    ScanState.Closed => gone(),
    ScanState.Waiting => {}
}
```

### CodeScanner.open

```ceesafe
public fn open(window: borrow mut Window) -> Result<CodeScanner, WindowError>
```

Asks the camera's permission (once), then shows the scanner over the app, for a QR code.

### CodeScanner.openFor

```ceesafe
public fn openFor(
    window: borrow mut Window,
    codes: ScanCodes,
    title: StringView,
) -> Result<CodeScanner, WindowError>
```

`open` for the codes in `codes`, with a title of the program's own at the top, in any language (none when
empty; at most 255 bytes are shown). For barcodes the viewfinder is wide, iOS reads only what is near it, and
Android's frames are about 1280 by 720 in place of 640 by 480 (ADR 0361).
Safety: the runtime reads the title during the call only; its scanner is given back once (drop).

### CodeScanner.poll

```ceesafe
public fn poll(borrow mut this) -> Result<ScanState, WindowError>
```

What is new: a code, a frame, the scanner closed by the user, or nothing yet. `Resources` when the camera
failed.
Safety: the runtime writes at most the capacities given, and the lengths.

### CodeScanner.code

```ceesafe
public fn code(borrow this) -> Slice<u8>
```

The code the system read, as its text's bytes (after `ScanState.Code`).

### CodeScanner.luminance

```ceesafe
public fn luminance(borrow this) -> Slice<u8>
```

The last frame's luminance, `width` by `height`, row by row (after `ScanState.Frame`).

### CodeScanner.width

```ceesafe
public fn width(borrow this) -> usize
```

### CodeScanner.height

```ceesafe
public fn height(borrow this) -> usize
```

# ADR 0358 — Socket options on CosmoOS through `SYS_setsockopt`

- Status: **Accepted** by the owner, 2026-12-15 ("Yes, I accept ADR 0357 as proposed", under its first number: 0357 was taken), both questions of §5 as
  proposed; **implemented** and released in ceesafec 0.95.96.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`), whose NAT runs on CosmoOS as an `Async.run` executor (ADR 0353), and
  by `integrations/cosmoos/c1.py --corpus`: `async-tcp-reset` and `async-tcp-vectored-reset` fail in the CosmoOS
  guest at `setLinger(Some(0))`, which is `Unsupported` there, before any reset happens. A NAT also wants
  `setNoDelay`, which is `Unsupported` on CosmoOS for the same reason.
- Depends on CosmoOS `SYS_setsockopt` (number 121) and its options, added by the CosmoOS pull request
  "net: setsockopt, with TCP's common options" (roadmap 2.0 NT1's first step). It is tested in the kernel
  (`net-nonblock`), and will be merged after this ADR's runtime passes the corpus against it (§4).
- Scope:
  - `runtime/hosted/ceesafe_rt_io.c`, the CosmoOS branches: `cee_option_set` (the stream options) and
    `cee_listen_endpoint` (the listener's). Regenerate `src/library/runtime.cee` with `tools/gen_runtime.py`.
  - `spec/type-system.md` §26.4, the stream options' "Where the platform has no such option (CosmoOS)" sentence.
  - `spec/profiles.md` §2.2, the CosmoOS user profile's async paragraph: its options, and two facts that have
    changed since ADR 0353 (a process's handles, the listen backlog).
  - `src/library/documents.cee`, which embeds this ADR. Regenerate it with `tools/gen_docs.py`.
  - No change to the language, checker, emitter or library API. Programs on other hosts are unchanged.

## 1. Context

CosmoOS had `SYS_getsockopt` (for `SO_ERROR` and `SO_PEERCRED`) and no `setsockopt` at all, and its libc has none
either. So the runtime defines `CEE_NO_SETSOCKOPT` on CosmoOS, and:

- every stream option, `setNoDelay`, `setKeepAlive`, `setSendBuffer`, `setRecvBuffer` and `setLinger`, is
  `EOPNOTSUPP`, which the library reports as `IoError.Unsupported` (§26.4 says so);
- a listener's `reuseAddress` is skipped, `reusePort` and `v6Only: true` are `EOPNOTSUPP`, and an IPv6 listener with
  `v6Only: false` (the default) is quietly IPv6-only, because CosmoOS's IPv6 sockets never carry IPv4.

CosmoOS now has `SYS_setsockopt`, `(int h, int level, int opt, const void *val, size_t len)`, with Linux's level and
option numbers, and `SYS_getsockopt` reads the same options back. Each option either takes effect or is refused;
none is taken and ignored:

| Option | On CosmoOS |
|---|---|
| `SO_REUSEADDR` | taken; reads 1, since bind already reuses a port left in `TIME_WAIT` |
| `SO_KEEPALIVE` | on by default; off stops the probes |
| `TCP_KEEPIDLE`, `TCP_KEEPINTVL`, `TCP_KEEPCNT` | the connection's own timings; Linux's ranges (1..32767 s, 1..127) |
| `TCP_NODELAY` | kept and read back; CosmoOS delays no send either way |
| `SO_SNDBUF`, `SO_RCVBUF` | taken; the buffers stay 64 KiB, which reads back |
| `SO_LINGER` | off, or on with 0 seconds (the close resets the connection); on with more is `EINVAL` |
| `IPV6_V6ONLY` | 1 is taken; 0 is `EINVAL` |
| any other, or any on a datagram socket | `ENOPROTOOPT` |

An accepted connection takes its listener's keepalive, linger and nodelay settings, as on Linux.

## 2. Decision

### 2.1 The stream options go to `SYS_setsockopt`

On CosmoOS, `cee_option_set` calls `SYS_setsockopt` directly (`cosmo_syscall5`), as ADR 0353 calls `SYS_poll`. The
runtime names the number (121), the levels, the option numbers and `struct cosmo_linger` itself when the CosmoOS
headers lack them, so it still builds against older ones. The options map as on Linux:

- `setNoDelay(on)` sets `TCP_NODELAY`.
- `setKeepAlive(idle)` sets `SO_KEEPALIVE`, then `TCP_KEEPIDLE` when `idle` is above 0.
- `setSendBuffer` and `setRecvBuffer` set `SO_SNDBUF` and `SO_RCVBUF`.
- `setLinger(null)` sets `SO_LINGER` off, and `setLinger(Some(0))` on with 0 seconds.
- `setLinger(Some(n))` with `n` above 0 is `EOPNOTSUPP`, without a call: CosmoOS has no close that waits for the
  send buffer, so the option is one the platform lacks, which §26.4 already reports as `Unsupported`. Passing it on
  would give the kernel's `EINVAL`, `IoError.InvalidInput`, which would say the program's value is wrong.

The errors are the kernel's, through the existing mapping: `ENOPROTOOPT` and `EOPNOTSUPP` are `Unsupported`, and
`EINVAL` (a keepalive time above 32767 s, as on Linux) is `InvalidInput`.

### 2.2 The listener's options

- `reuseAddress` sets `SO_REUSEADDR`, ignoring a failure, as on POSIX.
- `reusePort` stays `EOPNOTSUPP`: CosmoOS has no `SO_REUSEPORT` yet (its roadmap 2.0 MS2).
- `v6Only: true` sets `IPV6_V6ONLY` to 1, so it now works instead of failing.
- `v6Only: false` on an IPv6 listener sets nothing, and the listener stays IPv6-only, as today. This is §5's first
  question.

### 2.3 An older CosmoOS

On a CosmoOS without `SYS_setsockopt`, the call is `ENOSYS`. The runtime reports it as `EOPNOTSUPP`, so every
option is `Unsupported`, as today. It does not ask the kernel ahead of time: each option call finds out for itself,
and an option is rare enough that the failed system call costs nothing worth saving.

### 2.4 What changes for programs

On a CosmoOS with `SYS_setsockopt`:

- `setNoDelay`, `setKeepAlive`, `setSendBuffer`, `setRecvBuffer`, `setLinger(null)` and `setLinger(Some(0))`
  succeed, where they were `Unsupported`.
- `setLinger(Some(0))` followed by closing the stream resets the connection, and the peer's read is
  `ConnectionReset`, as on the other platforms.
- `ListenOptions { v6Only: true }` works.

Nothing changes on an older CosmoOS, or on any other platform.

## 3. Alternatives considered

- **Add `setsockopt` to CosmoOS's libc and call it.** CosmoOS keeps its libc's C from growing (its rule against new
  C), and the runtime reaches `SYS_poll` and `SYS_setnonblock` the same direct way already.
- **Pass `setLinger(Some(n))` through and let it be `InvalidInput`.** The value is valid everywhere else; what
  CosmoOS lacks is the behaviour, which is `Unsupported`'s meaning.
- **Make an IPv6 listener with `v6Only: false` fail with `Unsupported`** (§5, question 1).

## 4. Testing

- `integrations/cosmoos/c1.py --corpus --sockets` in the CosmoOS guest, against the CosmoOS branch with
  `SYS_setsockopt`: `async-tcp-reset` should pass. `async-tcp-vectored-reset` should get past `setLinger` and then
  stop at its vectored write, which CosmoOS lacks (ADR 0353 §6). Every program that passes today should still pass.
- The same corpus against a CosmoOS without `SYS_setsockopt` (main before that pull request): the results do not
  change.
- `python3 tools/contract_tests.py` on macOS, where nothing in this ADR is compiled in.

## 5. Questions for the owner

1. **An IPv6 listener asking for dual stack (`v6Only: false`, the default).** CosmoOS cannot do it. The proposal
   keeps today's behaviour: the listener is IPv6-only, and `spec/profiles.md` §2.2 says so. The alternative is
   `Unsupported`, which is more exact but makes `TcpListener.bind("::", port)` and every IPv6 listener with
   default options fail on CosmoOS, where they work today.
2. **`setLinger(Some(n))` with `n` above 0.** The proposal is `Unsupported` (§2.1). The alternative is to take it as
   0, which would reset connections that asked to wait, or as off, which would not wait either.

## 6. Implementation (2026-12-15)

- `runtime/hosted/ceesafe_rt_io.c`: `cee_cosmo_setopt` and `cee_cosmo_setint` call `SYS_setsockopt` and turn
  `ENOSYS` into `EOPNOTSUPP`; `cee_option_set` and `cee_listen_endpoint` use them on CosmoOS (`CEE_COSMO_SETOPT`).
- CosmoOS PR #587, merged as `316eab9d`, added the call.
- `c1.py --corpus --sockets` in the guest, against that CosmoOS: 26 of the 29 socket programs pass, where 21 did.
  `async-tcp-reset` passes, and so does `async-tcp-vectored-reset`, whose vectored send reports the reset, rather
  than stopping at its vectored write as §4 expected. The three that still fail need
  `sendfile` (`async-send-file`, `async-send-file-reset`) or a dual-stack IPv6 listener (`async-tcp-ipv6`).

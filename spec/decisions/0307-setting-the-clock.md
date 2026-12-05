# ADR 0307 — Setting the system clock

- Status: **Accepted** by the owner, 2026-12-05 ("Accept as proposed"), its question as proposed. Extends ADR 0055
  (the wall clock). No language change.
- Raised by CeeVM (`~/dev/CeeSafeApps/CeeVM`): its guest agent, a CeeSafe program that runs as a service inside each
  guest (Linux, FreeBSD, Windows), must put the guest's clock right after the virtual machine is resumed from a
  suspend: the guest's clock stood still while it was suspended, so it lags by however long that was (minutes,
  days). The host sends the time; the agent sets it. lib/std can read the system's real time (`Clock.now()`) but
  not set it.
- Scope: lib/std `Clock.set`; the hosted runtime (`ceesafe_rt_io.c`); `rt.h`; type-system.md §26.11;
  `spec/api/std.md`; the interpreter (`Unsupported`); the corpus.

## 1. Context

- Every hosted system has one call that sets the real-time clock, and each needs a privilege:
  - Linux, Android and FreeBSD: `clock_settime(CLOCK_REALTIME, …)`; root (`CAP_SYS_TIME`), else `EPERM`.
  - macOS and iOS: `settimeofday`; root, else `EPERM` (iOS refuses every app).
  - Windows: `SetSystemTime` (UTC); the `SeSystemtimePrivilege`, which a service running as LocalSystem holds but
    must enable in its token (`AdjustTokenPrivileges`) before the call, else `ERROR_PRIVILEGE_NOT_HELD`.
- None touches the hardware clock (the RTC), which the system writes back by itself (Linux's 11-minute mode when NTP
  says it is in sync; `hwclock` otherwise). Time daemons (NTP, `systemd-timesyncd`, Windows Time) may step the clock
  again afterwards; a guest's agent and its time daemon agree on the same time.
- A slew (`adjtime`, `adjtimex`, `SetSystemTimeAdjustment`), which moves the clock gradually, fits differences of
  under a second; a resumed guest is minutes or days behind, which a slew would take days to close. Not proposed
  here.

## 2. Decision

```ceesafe
match (Clock.set(UnixTime { seconds: 1796451200, nanoseconds: 0 })) {
    Ok(_) => {}
    Err(IoError.PermissionDenied) => { /* not root, or no SeSystemtimePrivilege */ }
    Err(e) => { /* Unsupported where the system has no such call (iOS, CosmoOS userland) */ }
}
```

- **`Clock.set(at: UnixTime) -> Result<void, IoError>`**: sets the system's real time to `at` (the same POSIX
  time `Clock.now()` reads). The monotonic clock (`monotonicNanos`, `Timer`) is not moved; `Clock.now()` jumps, as it
  may for NTP or the user. `PermissionDenied` without the privilege; `InvalidInput` for a time the system refuses
  (before 1970 where the system takes no such time, `nanoseconds` over 999 999 999, past the system's last date);
  `Unsupported` on iOS, CosmoOS userland, in the interpreter and in the sandbox (`ceesafec mcp`, `ceesafe_run`).
  The hardware clock is not written.
- **What the runtime does**: `clock_settime(CLOCK_REALTIME)` on Linux, Android and FreeBSD; `settimeofday` (to the
  microsecond) on macOS; on Windows, `SeSystemtimePrivilege` enabled in the process's token for the call (and
  disabled again if it was off), then `SetSystemTime` of the UTC time (to the millisecond).
- Async code may call it: it does not block.

## 3. Consequences

- CeeVM's agent sets a resumed guest's time, on each guest system, from one CeeSafe call.
- A program can now move the clock under other programs: like every privileged call, it fails for a program that
  is not given the privilege, and the system's own rules decide who is.

## 4. Questions for the owner

1. `Clock.set(UnixTime)` as §2, a step only, with slewing left for later. (Proposed: yes.)

## 5. Testing

- The corpus: a run-pass that sets the clock to the time it reads, accepting `Ok`, `PermissionDenied` and
  `Unsupported` (a corpus run is not root; the interpreter is `Unsupported`), and `InvalidInput` for 1 000 000 000
  nanoseconds.
- CeeVM's agent: in an Alpine and an Ubuntu guest as root, the clock set to the host's after a suspend of a few
  minutes, `date` before and after; FreeBSD and Windows (as a service) when the agent reaches them.

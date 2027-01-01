# ADR 0417 — The monotonic clock counts the time a device was suspended

- Status: **Accepted** by the owner, 2026-12-18 ("Go ahead"). Proposed the same day; **implemented** in PR #21
  and released in ceesafec 0.95.109, from a fault seen on a phone
  (below). Fixes a bug: no change to the language or to an API's shape.
- It amends ADR 0055 §1's list of the clocks `Timer.now()` reads, and `Clock.monotonicNanos`' documentation
  (ADR 0075 §2.6), on Linux (Android with it) and Apple systems.
- Scope: `ceesafe_async_now` (runtime/hosted/ceesafe_rt_async.c) and `ceesafe_clock_monotonic`
  (runtime/hosted/ceesafe_rt_io.c), and their documentation in lib/core, lib/std and spec/api.

## 1. Context

A phone app (MobilePOS, on Android) kept an HTTP/2 connection to its server, then the phone slept for about 19
minutes. Saving afterwards failed with "connection reset by peer": the request went out on the connection the server's
proxy had closed long before. httpclient retires a connection idle for more than `idleMs` (60 s), measured with
`Timer.now()`; but on Linux `Timer.now()` read `CLOCK_MONOTONIC`, which does not advance while the system is
suspended. To the app the connection had been idle for the minutes the phone was awake, not 19. A GET went through
afterwards only because httpclient may send an idempotent request again; a POST may not be (it may have been done),
so the person saw the error.

Every idle limit, keep-alive, cache age and timeout measured with `Timer.now()` has the same fault on a device that
sleeps: Android phones suspend within seconds of the screen going off. Apple's `Timer.now()` already counted a sleep
(`CLOCK_MONOTONIC` on Darwin does), but `Clock.monotonicNanos` read `CLOCK_UPTIME_RAW`, which does not, while
`Timer.sleep` promises never to end early on that clock.

## 2. Decision

1. On Linux (Android included), `ceesafe_async_now` and `ceesafe_clock_monotonic` read `CLOCK_BOOTTIME`: the
   monotonic clock that also counts the time the system was suspended. It never jumps, as `CLOCK_MONOTONIC` does not;
   it is read through the vDSO as `CLOCK_MONOTONIC` is (Linux 5.6 on, every architecture).
2. On Apple systems `ceesafe_clock_monotonic` reads `CLOCK_MONOTONIC_RAW`, which counts a sleep, as
   `Timer.now()`'s `CLOCK_MONOTONIC` does there. Windows' `QueryPerformanceCounter` already counts a sleep.
3. So the two clocks agree everywhere: a duration measured with either includes the time the device slept, and a
   `Timer.sleep` or timeout that spans a suspend ends at the wake when its time has passed meanwhile.

## 3. Consequences

- An idle limit or timeout is the time that passed, asleep or not: a connection idle across a sleep is not reused.
- A timeout that runs across a suspend now fires at the wake, where before it waited its full length again awake. That
  is what a deadline means; a program that wanted the time awake has no such clock in CeeSafe (none was asked for).
- The waits themselves are unchanged: the runtime turns each deadline into a relative timeout, and compares it only
  with the same clock.

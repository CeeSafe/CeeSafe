# ADR 0326 — `ProcessSignal.User1` and `User2`: SIGUSR1 and SIGUSR2 for a subscribed program

- Status: **Accepted** by the owner, 2026-12-07: "Go ahead and add SIGUSR1 and SIGUSR2 to the runtime
  (lib/std/host.cee in the CeeSafe repo)". Raised by nats-ceesafe (`~/dev/CeeSafeApps/nats-ceesafe`, PLAN.md phase
  6 step 3). Its server is a port of nats-server, which reopens its log file on `SIGUSR1` and enters lame-duck mode on
  `SIGUSR2`. Implemented on branch `feat/user-signals`.
- Scope:
  - lib/std (`lib/std/host.cee`): two more variants of `ProcessSignal`.
  - The hosted runtime (`runtime/hosted/ceesafe_rt_async.c`, the POSIX handler).
  - The interpreter (`src/interpreter/signals.cee`).
  - Documentation: type-system.md §26.15, c-backend.md §6, `guide/async.md`, `guide/builtins.md`,
    `spec/api/std.md`, the book's §21.5.
  - Tests: `tools/signal_check.py` and the corpus.

  There is no change to the checker and no new diagnostic. This ADR amends ADR 0125 §2's "Which requests", as ADR 0140
  did.

## 1. Context

- **ADR 0140** added `SIGHUP`. It listed `SIGUSR1` and `SIGUSR2` as alternatives not taken because nothing had asked
  for them.
- **What asked.** nats-ceesafe needs two signals for 1.0:
  - `nats-server --signal reopen` and the log rotators (logrotate's `postrotate`) send `SIGUSR1` to reopen the log
    file.
  - `--signal ldm` sends `SIGUSR2` to put a server into lame-duck mode. In that mode the server stops accepting
    connections, closes its clients over a period of time, and then exits.

  With ADR 0125, both signals keep their default action, which ends the process. So a log rotation or a lame-duck
  request kills the server, with its clients cut off.
- **What the signals mean.** POSIX gives them no meaning; each program chooses one. Many daemons use them:
  - nginx reopens its logs on `SIGUSR1` and upgrades its binary on `SIGUSR2`;
  - HAProxy and Apache use them for a graceful stop or restart;
  - dd reports its progress on `SIGUSR1` (on Linux).
- **Who matches on `ProcessSignal`.** In CeeSafe's tree, the corpus test and `tools/signal_check.py` match on it. The
  owner's other projects only wait for any request, or name the variants with `is`.

## 2. Decision

```ceesafe
public enum ProcessSignal { Interrupt, Terminate, Hangup, User1, User2 }
```

- **`User1`** is POSIX `SIGUSR1`, and **`User2`** is `SIGUSR2`. While a subscription lives, each is kept for the
  program as the other three are. It is queued, and returned by `poll`, `wait` and `waitAsync`. When nobody takes
  them, it is merged with the others. The default action comes back when the subscription is dropped.
- **Always with the subscription,** as for `Hangup`. A program that subscribes gets all five signals. A program that
  never subscribes keeps every default, so `SIGUSR1` still ends it.
- **The names are neutral.** The signals have no meaning of their own, so the variants claim none. A name such as
  `Reopen` or `LameDuck` would be one program's convention.
- **Windows** has no such requests, so `User1` and `User2` never come there.
- **The runtime's values.** The handler's word gets bits 8 and 16, and the values sent into the subscription's channel
  are 4 and 5 (`CEE_SIGNAL_USER1`, `CEE_SIGNAL_USER2` and their `_BIT`s). The handler is installed for the five
  signals from one table, `cee_signal_numbers`, which also restores them at the drop and in a forked child.
- **The interpreter** asks `signal()` for them on POSIX hosts. Their numbers differ: 10 and 12 on Linux, 30 and 31 on
  macOS and FreeBSD. The interpreter therefore works out the numbers when the program subscribes, and its handler
  compares against those stored numbers.

## 3. Alternatives considered

- **Opt in** (`subscribeWith(user: true)`): the same reasons as in ADR 0140 §3. The enum grows anyway, and a second way
  to subscribe was not worth it.
- **One variant with a number** (`User(n)`): `ProcessSignal` is a plain enum that `is` and `==` test. A payload
  makes every test of it a match, for two values.
- **`SIGQUIT`, `SIGWINCH`, `SIGINFO`:** nothing has asked for them.

## 4. Compatibility

- **A source change** for an exhaustive `match` on `ProcessSignal`. It needs a `User1` arm and a `User2` arm (N0256,
  at the `match`), or a `_` arm. `is`, `if`, `poll() is null` and waiting for any request are unchanged.
- **A behaviour change** for a program that subscribes. `SIGUSR1` and `SIGUSR2` are queued for it instead of ending
  it. A server that stops at any request now stops in good order on them too.
- A program that never subscribes behaves exactly as before.

## 5. Tests

- `tools/signal_check.py` sends `SIGUSR1` and `SIGUSR2` in every case where it sends the other three signals:
  - a server of tasks, on each reactor;
  - a server of threads;
  - one signal taken, then the default after the drop;
  - no subscription at all, where the signal must end the process with its default.

  The programs are built and interpreted.
- The corpus test `run-pass/process-signals.cee` matches all five variants.

## 6. Not in this ADR

- Other signals, signal masks, and sending signals.
- What nats-ceesafe does with `User1` and `User2`: it reopens its log and enters lame-duck mode, in its own
  repository.

## 7. Implementation and evidence

See ROADMAP §10's row for the tests that were run.

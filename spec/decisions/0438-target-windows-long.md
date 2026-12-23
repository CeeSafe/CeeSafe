# ADR 0438 — `--target windows` has Windows' `long`

- Status: **Accepted** by the owner, 2026-12-23 ("Go ahead.", to writing an ADR that makes `--target windows` use
  Windows' 32-bit `long` and implementing it). Raised by ceessh (`CEESAFE_GAPS.md` item 7), whose Windows server is
  made from generated C. Implemented the same day; the checks run are in ROADMAP §10.
- Scope: `targetFor` (`src/types/types.cee`); type-system.md §28.3; tooling.md §12.1's `--target` row;
  `tools/cli_check.py`. It amends ADR 0069 (`long` is 32 bits when ceesafec runs on Windows) and ADR 0171 §3.2
  (`--target` "names the system and nothing else"). No change to the language, the runtime or the libraries, and none to a build without
  `--target`.

## 1. Context

`CLong` and `CULong` are C's `long` and `unsigned long` (ADR 0080 §3.5), 32 bits on Windows (LLP64) and 64 on the
other 64-bit systems (LP64). For a hosted build ceesafec takes the width from the system it runs on, not from
`--target`. On an arm64 Mac, with 0.95.120 and with `main` at 432363a3, 2026-12-23:

```text
extern "C" { fn labs(n: CLong) -> CLong; }
/// Safety: `labs` takes any number but the least.
fn main() { let n = unsafe { labs(-3) }; if (n != 3) { Console.writeLine("wrong"); } }

$ ceesafec build --target windows --arch x86_64 --emit c -o out a.cee
$ zig cc -target x86_64-windows-gnu -std=c11 -Iout -w -c out/main.c -o /dev/null
error: static assertion failed due to requirement 'sizeof(long) == 8'
```

- **It is safe**: the assertion every such file carries stops the build, so no program runs with the wrong width.
- **It is a needless limit.** The C the same sources give on Windows compiles for Windows. Only the machine that
  generates it differs, which the determinism rule (target layout from `TargetInfo` only) is there to prevent.
- **`check --target windows` misses real errors**: `n as CLong`, with `n` an `i64`, passes on a Mac and is N0208 on
  Windows.
- **The other direction has the same cause**: on Windows, `--target linux` or `--target android` gives 32 bits.
- `--target uefi` already sets `long`'s width (ADR 0327), so `--target` has not named "nothing else" since then.

## 2. Decision

1. **A hosted build's `long` is its target system's.** The target is `--target`'s name, or without it the system
   ceesafec runs on: the system whose `[target.NAME]` tables apply (ADR 0171). `windows` is LLP64 (`CLong` and
   `CULong` 32 bits; pointers, `isize` and `usize` 64); every other 64-bit system is LP64.
2. **32-bit `--arch` is unchanged** (ADR 0192): `armv7` and `x86` have a 32-bit `long`.
3. **Freestanding builds are unchanged**: LP64 unless `--target uefi` (ADR 0327, whose question 2 left freestanding
   `--target windows` as it is).
4. **The assertion stays.** `--target` still chooses no C compiler: `--cc` and `--cflag` do. C generated for one
   `long` and compiled for another stops there, as before.

## 3. What changes for a program

- `build --target windows --emit c` on macOS, Linux or FreeBSD gives C that compiles for Windows when the program uses `CLong`.
- On Windows, `--target` with another system's name gives that system's `long`.
- **One build that worked stops**: a program using `CLong`, built with `--target windows` by a compiler for the
  machine itself (`build --target windows` on a Mac without `--cc`), stops at the assertion; so does `test`. The option
  says the program is for Windows and the C compiler builds for macOS. Leave out `--target`, or name a C compiler for Windows.
- `check --target windows` reports what a check on Windows does about `CLong`, N0208 among it.

## 4. Alternatives

- **Leave it**: C for Windows is made on Windows or under Wine. That is a second machine for one integer's width.
- **Read the width from `--cflag --target=…` or ask the C compiler.** ADR 0327 §3 refused the first, and `check` runs
  no C compiler.
- **A new option, `--data-model llp64`**: it allows pairs no system has. ADR 0327 §3 refused it too.

## 5. Testing

`tools/cli_check.py` checks, for each `--target` a hosted build takes and for none, the width the generated C asserts
and whether `i64 as CLong` is N0208. The expected width is clang's own `__SIZEOF_LONG__` for that system's triple where
clang is installed, and otherwise the system's documented model. The check runs in the contract suite and in `windows.yml`, so
both directions are covered.

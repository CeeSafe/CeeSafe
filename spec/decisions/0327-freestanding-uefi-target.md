# ADR 0327 — A freestanding UEFI target: LLP64 for `--profile freestanding`

- Status: **Accepted** by the owner, 2026-12-07 ("I accept the ADR as written."), §5's questions as recommended
  (`--target uefi`; freestanding `--target windows` stays LP64 for now). Proposed the same day on the branch
  `adr/0327-freestanding-llp64` (from 0.95.66). Raised by CosmoOS: its UEFI loader compiles the kernel's key-ring
  lookup (`kernel/security/keyring.c`) into its verified-boot check, so that file could not be ported to CeeSafe while
  type-system.md §28.3 said "A freestanding LLP64 target (UEFI) is not supported".
- Scope: `targetFor` (`src/types/types.cee`) and the command line's `--target`; type-system.md §28.3; profiles.md §4.3
  and §4.4; tooling.md's `--target` list; `tools/freestanding_check.py`. No change to the language's types: `CLong` and
  `CULong` exist since ADR 0080 §3.5, and their width is already a property of the target (ADR 0192).

## 1. Context

A UEFI application is a PE/COFF image built for `x86_64-unknown-windows` or `aarch64-unknown-windows` (clang's
triples; EDK II and every other UEFI toolchain use the same model). Its C data model is LLP64: `long` is 32 bits,
pointers and `long long` are 64. It has no C library and no operating system, which is exactly what `--profile
freestanding` targets (profiles.md §4).

`targetFor(freestanding)` gives every 64-bit freestanding build LP64 (`lp64()`: a 64-bit `long`). Only a *hosted* build
on a Windows host is LLP64 (ADR 0069). So a freestanding package has no way to say that its C target is LLP64, and
type-system.md §28.3 records the gap: "A freestanding LLP64 target (UEFI) is not supported: freestanding builds are LP64
on every host, so C that uses `CLong` stops at the same assertion there."

What a UEFI build of today's freestanding output does, measured on 2026-12-07 with ceesafec 0.95.66 and Apple clang
21 (`clang --target=x86_64-unknown-windows` and `aarch64-unknown-windows`, with CosmoOS's loader flags: `-std=c11
-ffreestanding -fshort-wchar -mno-red-zone -mgeneral-regs-only -mno-stack-arg-probe` on x86-64):

- **The runtime compiles unchanged** for both triples: `ceesafe_rt_core.c` and `ceesafe/rt.h` as the kernel's
  generation writes them (`CEE_FREESTANDING`), with no error or warning. Its `_MSC_VER` branches, which clang defines
  for these triples (`_MSC_VER 1933`, `_WIN32`, `_WIN64`), all test `__clang__` first or exclude it, so clang takes
  the clang branch. No system header is included (profiles.md §4.3 already requires that for every target).
- **A package without `CLong` compiles and is correct**: CosmoOS's draft `keyring.cee` compiled for both triples, and
  its object's undefined symbols are `ceesafe_panic`, `memset` and the package's own `extern "C"` functions, the
  allowlist of profiles.md §4.4.
- **A package with `CLong` is refused at compile time**, by the `_Static_assert(sizeof(long) == 8, …)` every file that
  uses it carries: safe, but the type that exists to match C's `long` cannot be used on the one 64-bit target where its
  width differs.

So the gap is one fact the checker does not know (the target's `long`), not missing runtime support.

## 2. Decision

### 2.1 `--target uefi`

`uefi` joins `--target`'s systems (tooling.md's options table), for `--profile freestanding` only: with `--profile
hosted` it is a usage error, as UEFI has no hosted runtime. It means:

- The target is LLP64: `TargetInfo { pointerBits: 64, longBits: 32, wideAlign: 8 }`. `CLong` and `CULong` are 32
  bits; `isize`, `usize` and pointers stay 64. `--arch` (ADR 0192) still chooses the processor, `x86_64` or `arm64`;
  a 32-bit `--arch` with `uefi` is a usage error, as `armv7` and `x86` are with every target but `android` and
  `linux` (32-bit UEFI is not a target this ADR takes on).
- The manifests' `[target.uefi]` tables apply, as any `--target`'s do.
- `--target` still names the system and nothing else: the C compiler and its triple are `--cc` and `--cflag`'s
  (`--cflag --target=x86_64-unknown-windows`), as for every target. When ceesafec runs the C compiler itself
  (`--emit obj`, `--emit lib`), it adds `-mno-stack-arg-probe` to profiles.md §4.3's freestanding flags, so that a
  large stack frame does not call `__chkstk`, which no UEFI environment provides. The symbol allowlist (§4.4) is
  unchanged.
- There is no relocatable link for COFF (profiles.md §4.3 already refuses one), so the outputs are `--emit c`,
  `--emit obj` and `--emit lib`; the environment links them into its image.

Generated C is otherwise unchanged: a file that uses `CLong` asserts `sizeof(long) == 4`, and every file asserts the
64-bit pointer width, so C generated for `uefi` and compiled for an LP64 target (or the reverse) still stops at
compile time, never runs with the wrong width (§28.3).

### 2.2 The spec

type-system.md §28.3 replaces "A freestanding LLP64 target (UEFI) is not supported" with the rule above: a freestanding
build is LP64 unless `--target uefi` makes it LLP64. profiles.md §4.4's checked triples gain the two UEFI triples.

## 3. Alternatives considered

- **Infer LLP64 from a `--cflag --target=…-windows`.** Implicit: the checker would read a C compiler flag to decide a
  type's width, and `--emit c` builds, which pass no C flags, would have no answer. Refused.
- **A general `--data-model lp64|llp64` flag.** Exact, but it names a property rather than a target, and allows
  combinations no environment has (an LLP64 `--target linux`). A named target keeps validity tied to a real system
  (ADR 0080 §3.5: a program's validity can depend on the host). If another LLP64 freestanding environment appears, it
  gets a name of its own the same way.
- **Leave it unsupported and keep UEFI code in C.** What CosmoOS does today: its loader's key-ring lookup and
  signature check stay C, the one part of verified boot CeeSafe cannot reach. Refused: the gap is small and the code it
  excludes is security code.

## 4. Consequences

- A freestanding package can be built for UEFI, and `CLong`/`CULong` there are C's `long` and `unsigned long`.
- A package built for both LP64 and UEFI that uses `CLong` converts at the boundary as a Windows-and-Linux hosted
  package already does (`truncate<CLong>`, `checkedTruncate<CLong>`; §28.3).
- MSVC (`cl.exe`) as the C compiler for UEFI is not covered: the runtime's `_MSC_VER && !__clang__` branches are for
  hosted Windows. clang is the supported compiler, as profiles.md §4 says for freestanding builds.

## 5. Questions for the owner

1. The name: `--target uefi` (recommended), or `--data-model llp64` (§3)?
2. Should `--target windows` with `--profile freestanding` (a driver or other Windows freestanding code) also be LLP64
   in the same change? Recommended: not now; it has callers' conventions (kernel-mode Windows) this ADR does not study.

## 6. Testing

- `tools/freestanding_check.py` builds its freestanding corpus with `--target uefi` and `--cflag
  --target=x86_64-unknown-windows` (and `aarch64-unknown-windows`, `--arch arm64`) and checks §4.4's allowlist on the objects, as it does for the CosmoOS ELF triples, and
  that no object references `__chkstk`.
- Corpus programs (written from this ADR, failing on 0.95.66): one using `CLong` that compiles under `--target uefi`
  with the C compiler at `x86_64-unknown-windows` and is refused (the `sizeof(long)` assertion) at
  `x86_64-unknown-none-elf`; `CLong as i64` accepted and `i64 as CLong` refused (N0208) under `uefi`, the reverse of
  LP64's second; `--target uefi --profile hosted` and `--target uefi --arch x86` usage errors.
- The integration: CosmoOS's `keyring.cee`, built for its loader with `--target uefi`, and its verified-boot boot
  tests (`make test-security`, a tampered image refused) on both architectures.

## 7. Implementation and evidence

As built, §6's corpus programs are checks of `tools/freestanding_check.py` (`uefi_target`), since the corpus runner
has no way to name a C target: `CLong as i64` accepted and `i64 as CLong` refused (N0208) under `--target uefi`, the
reverse of LP64's; the C `sizeof(long)` assertion holding at `x86_64-unknown-windows` and refused at
`x86_64-unknown-none-elf`; no `__chkstk` in an `--emit lib` object; and the usage errors of `--target uefi`
without `--profile freestanding`, with `run`, and with `--arch x86`. `uefi_programs` builds the five
freestanding programs' C for both Windows triples and checks §4.4's allowlist. The CosmoOS integration (its
`keyring.cee` in the loader, and `make test-security`) follows in CosmoOS once it pins this release. See ROADMAP §10's
row for the tests that were run.

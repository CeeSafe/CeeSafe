# ADR 0360 — An executable without the code it does not use

- Status: **Accepted** by the owner, 2026-12-15 ("Yes, I accept ADR 0360 with these recommendations"), §5's
  questions as recommended: on by default, not with `-g`, and `--keep-unused`. Proposed the same day, after CeeUI's
  size budget failed on 0.95.97.
- Scope: the link of an executable (`--emit exe`): src/host/toolchain.cee, tooling.md §8.3, c-backend.md §1.1, one
  command-line option, the book and the corpus run's flags. No change to the language, the generated C, `--emit c`,
  `--emit obj` or `--emit lib`.

**Implemented, 2026-12-15** (src/host/toolchain.cee, tooling.md §8.3, tools/unused_code_check.py). Where the
implementation settles what the text left open: (1) §2.2's target is what `<cc> <the --cflags> -dumpmachine` says.
`--target` and the host would be wrong for `ceeui-pack`'s Android build, which names the NDK's clang with `--cc` alone.
(2) A target that is neither Apple's nor Linux, FreeBSD or Android gets no flag. (3) `test` links so too, and takes
`--keep-unused`. (4) Android gains nothing yet: its app is a shared library, the generated C and the runtime export
every function of theirs, and an export stays (a one-line program's library is 130 880 bytes stripped, and 131 016 with
`--keep-unused`). Hiding what is not meant as an export is a change of its own.

## 1. Context

1. A hosted program is compiled with the runtime's C files, and the linker keeps all they define. So a program carries
   the runtime's every feature: a program that prints one line has the menu-bar items, the sound output and AES.
2. Each feature added to the runtime makes every program larger. CeeUI's desktop demo, the same source, grew from
   946 KB with 0.95.47 to 1 063 KB with 0.95.97 on macOS, and failed its budget of 1.0 MB. 66 KB of that was one
   buffer, an error fixed apart (branch `fix/runtime-size-and-gcc14`). About 42 KB is features that the demo does not
   use.
3. The linkers can leave out what nothing reaches: Apple's with `-dead_strip`; GNU ld and lld with `--gc-sections`,
   when each function and datum has a section of its own (`-ffunction-sections -fdata-sections`). On macOS the
   compiler already marks its objects so that the linker can divide them.
4. MSVC's `/O2` gives functions their own sections (`/Gy`), and its linker's default without `/DEBUG` is `/OPT:REF`. So
   by its documentation a `cl` release build does this already. This has not been measured.
5. ADR 0088 §1.10 measured these flags on archives linked into a host: the exports run and the panic hook fires.

### Measured

ceesafec 0.95.97 with the buffer's fix, macOS on arm64 and Debian 13 on x86-64 (gcc 14.2, clang 19), stripped, in bytes:

| Program | System | Now | Without unused code | Change |
|---|---|---|---|---|
| Prints one line | macOS | 144 048 | 50 960 | −65 % |
| | Linux, gcc | 134 384 | 18 776 | −86 % |
| | Linux, clang | 130 336 | 18 728 | −86 % |
| CeeUI, headless | macOS | 729 104 | 599 888 | −18 % |
| | Linux, gcc | 975 840 | 814 944 | −16 % |
| | Linux, clang | 872 216 | 715 408 | −18 % |
| CeeUI, desktop | macOS | 997 264 | 836 176 | −16 % |
| | Linux, gcc | 1 296 528 | 1 140 096 | −12 % |
| | Linux, clang | 1 188 656 | 1 019 920 | −14 % |
| ceesafec | macOS | 15 878 784 | 15 498 512 | −2 % |

- **Build time** does not change beyond the noise: CeeUI's desktop took 16.6 s and then 15.4 to 16.1 s on macOS, 89.7
  s and then 90.1 s with gcc on Linux.
- **On Linux the linker's flag alone does nothing** (134 376 bytes): the compile flags are needed too.
- **Behaviour:** on macOS all 656 corpus programs of run-pass, run-fail and ffi pass with `-dead_strip`, and a ceesafec
  linked so runs. On Linux 18 async programs pass with gcc and with clang. The whole corpus on Linux, the sanitizers,
  Windows, iOS and Android have not been run.

## 2. Decision

1. **A release executable is linked without unused code.** `build` and `run` with `--emit exe`, whole or `--split`, add:

   | The target's format | Compile | Link |
   |---|---|---|
   | Mach-O (macOS, iOS) | nothing | `-Wl,-dead_strip` |
   | ELF (Linux, FreeBSD, Android) | `-ffunction-sections -fdata-sections` | `-Wl,--gc-sections` |
   | COFF, `cl` | nothing: §1.4 | nothing |
   | COFF, gcc or clang | nothing | nothing (§2.5) |

2. **The target decides, not the host.** `ceeui-pack` links an Android library on a Mac, where `-dead_strip` would fail.
   The target is the one ADR 0202 uses for `-fPIC`: `--target`, a compiler named for its target, else the host.
3. **They come before the user's `--cflag`s,** so on ELF `--cflag -Wl,--no-gc-sections` still wins. Packages' own C
   files get the compile flags too.
4. **`--keep-unused` turns it off,** on `build` and `run`. Apple's linker has no flag that undoes `-dead_strip`, so
   a later `--cflag` cannot.
5. **Not for:** `-g`, where a function that only the debugger calls should be there; the freestanding profile, whose
   linker script says what to keep; `--emit obj` and `--emit lib`, where the host's link decides (ADR 0088); and MinGW
   and clang on Windows, until they are measured.

## 3. What stays and what goes

- **Stays:** all that `main` reaches, through function pointers and `dyn` tables too; constructors and destructors of
  linked C; with `-shared`, every exported symbol, so Android's `ANativeActivity_onCreate` and JNI's functions.
- **Goes:** a function reached only by its name at run time. On macOS `dlsym(RTLD_DEFAULT, "f")` finds an executable's
  own functions today, and would not find one that nothing else uses. On Linux it finds them only with `-rdynamic`.
  Such a program passes `--keep-unused`, or marks the C function `__attribute__((used))` on macOS, and `retain` too on
  ELF.
- **C libraries:** an object from hand-written assembly without `.subsections_via_symbols` is kept or dropped whole on
  macOS.

## 4. Alternatives

- **Raise CeeUI's budget.** One line, and the next runtime feature asks for it again. Every other program stays as
  large.
- **Set the flags in CeeUI.** Only CeeUI's hosts would gain, and each app would have to repeat them.
- **`--lto`.** It drops unused code as well, but makes the link do the compiler's work, and needs `--split`.
- **Embed only the runtime parts a program uses.** The compiler would have to know which C function needs which. The
  linker knows already.

## 5. Questions for the owner

1. **On by default?** Recommended: **yes**. Rust and Go do it, and a size option that is off helps only those who find
   it.
2. **`-g` builds too?** Recommended: **no**, for §2.5's reason. A debug build's size rarely matters.
3. **The name `--keep-unused`?** Recommended: **yes**. Alternatives: `--no-dead-strip`, which is Apple's word, or no
   option.

## 6. Testing, when accepted

- The contract suite whole on macOS and Linux, with gcc and clang, with ASan and UBSan and TSan: it builds with the
  defaults, so it covers this without a step of its own.
- New: a program that prints one line is under a size limit on each system; a C constructor runs; a function found by
  `dlsym` is gone by default and there with `--keep-unused`; `--split`; a package's C file.
- `ceeui-pack` for the iOS simulator, an iPhone and an Android phone: the app starts, and Back and push still work.
- CeeUI's budgets on its CI, then lowered to what they measure with a third more.

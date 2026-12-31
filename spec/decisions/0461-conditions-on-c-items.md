# ADR 0461 — Conditions on C items: constants and types of one system, one C name declared per system, and conditions for the processor

- Status: **Accepted**, 2026-12-29 ("Build it", to "Should I build ADR 0461 as drafted and open a pull request,
  which is public?", with §6's six questions as recommended), and built: §8 says where the build differs from the
  draft. The owner asked for the recorded gaps to be fixed ("We need to fix bugs/gaps found in CeeSafe") and picked
  this one to be written next ("Conditions on C items").
- It comes from two lists: CeeSafe/ceessh's `CEESAFE_GAPS.md`, numbers 3, 4, 10, 11 and 12, and CeeSafe/RexCee's
  `CEESAFE_FINDINGS.md` (read at `40f05b4d`), numbers 1, 2, 11 and 13. Both packages talk to the system's C on Linux,
  macOS and Windows from one source, and both met the same wall.
- §1's findings are mine: ceesafec 0.95.135 (main `cb20b75a`), Linux x64.
- **Decided:** four additions to configured code (type-system.md §28.4), each small and each on ADR 0179's
  model, where every build checks the whole program and only the C differs:
  1. `@cfg` on a C constant and on an imported C type, alone or in a configured block;
  2. one C name declared once per system, when the declarations' conditions exclude each other;
  3. conditions for the processor, `arch.x86_64` and the others `--arch` takes;
  4. a condition of several names, all of which must hold, and `target.glibc`.
- Not in it (§2.6): sources for one system only, `cfg` as a value, and C enums and structs by value.
- Scope: type-system.md §28.1, §28.2, §28.4 and §31; c-backend.md §5; the checker's foreign interfaces
  (`src/check/ffi.cee`, `checkCfgName` and `cfgImplies` in `src/check/body.cee`); the back end's tests and where it
  writes a constant's and a type's C (`appendCfgTest`, `src/backend/c_interop.cee`); the interpreter's `cfg`.

## 1. Context

### 1.1 What the model is

Configured code (ADR 0043, ADR 0080 §3.3, ADR 0179) is C's `#if` and nothing more: CeeSafe checks both blocks of
`if (cfg("NAME")) { … } else { … }` in every build, as one program, and the C of each block is written inside
`#if`. A C function, a field or a static that only some builds have carries `@cfg("NAME")` and is used only inside a
`cfg` block of its condition (N0350), so every build's C compiles. Target conditions (`target.linux`,
`target.macos`, `target.windows`, …) name the system.

ADR 0179 left two things out on purpose (its §3): "Configured structs and constants in a block: their checks
(`_Generic`, `_Static_assert`) would need the same wrapping and a story for uses outside configured code. Not needed
by any finding; left out." Two packages need them now.

### 1.2 What main does

Each of these was run, and each is the entry it is named for:

| What is written | What 0.95.135 says | Entry |
|---|---|---|
| `@cfg("target.linux") const O_PATH: i32;` in an `extern "C"` block | N0290, "'@cfg' cannot be used on a C constant" | ceessh 11, RexCee 2 |
| `@cfg("target.linux") struct epoll_event;` | N0290, "'@cfg' cannot be used on an imported C type" | ceessh 11 |
| a struct or a constant in a block under `@cfg` | N0290, "a configured 'extern' block ('@cfg') imports C functions and statics only" | ceessh 3, RexCee 13 |
| `umask` declared twice, under `target.linux` and under `target.macos` | N0201, "'umask' is already defined" | ceessh 12, RexCee 1 |
| the same with two CeeSafe names and `@cname("poll")` on each | N0201, "the C name 'poll' … is already used by another C function or export" | RexCee 1 |
| `cfg("target.x86_64")` | N0292, "unknown target condition" | ceessh 10 |
| `cfg("__GLIBC__")` | N0292, "reserved by the C standard" | ceessh 4 |
| `@cfg("target.linux", "!target.glibc")` | N0290, "'@cfg' takes the C macro's name as a string" | ceessh 4 |
| `struct _STARTUPINFOW;` in a block with `windows.h` | N0292, "the C struct name '_STARTUPINFOW' is reserved by the C standard" | RexCee 13 |

And one thing that no message shows. A constant without a condition, `const SYS_ppoll: isize;`, is written into the
C of every build at file scope, outside any `#if`:

```c
static CEE_UNUSED const int64_t ceeS_SYS_ppoll = (int64_t)(SYS_ppoll);
```

So the build fails on a system whose headers lack the name, also when only code under `cfg("target.linux")` reads it
(RexCee 2: "use of undeclared identifier 'SYS_ppoll'" on macOS).

### 1.3 What the packages do instead

- **Numbers written by hand.** RexCee writes each such constant as a number chosen with `cfg`; ceessh uses "only
  constants that every Unix has, and sums for the rest". A number written by hand is the thing an imported constant
  exists to check.
- **A C file.** ceessh has `unix/c/system.c`, with `ceessh_poll`, `ceessh_umask`, `ceessh_initgroups` and others, for
  the calls whose integer types differ between Linux and macOS (`poll`'s count, `umask`'s mode, `initgroups`'s
  group).
- **Another call.** RexCee calls `ppoll` on Linux and `poll` on macOS, and finds Windows's `socket`, `bind` and
  `connect` with `GetProcAddress`.
- **A guess.** ceessh tells the processor from the number of `read` (`SYS_read == 0` is x86-64), and calls
  `syscall(SYS_ioctl, …)` because `ioctl`'s second parameter is `unsigned long` in glibc and `int` in musl.
- **Two packages.** Both keep Unix and Windows code apart in whole packages or in files whose functions "are there
  in all builds and do nothing in most".

## 2. Decision (proposed)

### 2.1 A constant under a condition

`@cfg("NAME")` is allowed on a constant of an `extern "C"` block, and a configured block may declare constants.

- `const NAME: T;` (C's value, read at run time): its C is written inside `#if`, as a configured static's is
  (ADR 0179 §2.4).
- `const NAME: T = v;` (CeeSafe's value, which C asserts): its `_Static_assert` is written inside `#if`.
- Either is **configured code**: read only inside a `cfg` block of its condition (N0350 elsewhere), like a
  configured function. So it is no part of another constant's value, an array's length or a static's initialiser.
  On a system without the name the value means nothing, and N0350 is what says so.

```ceesafe
@header("fcntl.h")
extern "C" {
    const O_RDONLY: i32;
    @cfg("target.linux")
    const O_PATH: i32;
}
```

### 2.2 A type under a condition

`@cfg("NAME")` is allowed on an imported struct, union or enum, and a configured block may declare them: a type that
a header of one system defines (`struct sockaddr_un` of `sys/un.h`, `struct epoll_event`).

- Its checks against the header (`_Generic`, `sizeof`, `_Static_assert`; §31.3) are written inside `#if`.
- It is configured code. It may be named in two places only (N0350 elsewhere):
  - in a declaration under the same condition: a parameter or result of a configured C function, a configured
    static's or constant's type, a field of another configured type;
  - inside a `cfg` block of its condition: a local's type, a literal, a cast, `sizeof`.
- It is no parameter or result of a CeeSafe function, no field of a CeeSafe struct, no static's type and no type
  argument (`Vector<epoll_event>`): each of those is C that every build compiles.
- The back end writes a local of such a type, and every temporary whose C type names it, inside the type's `#if`.
- A field's own `@cfg` inside a configured type stays as it is (ADR 0080; the fix of 2026-12-28 for a target
  condition there).
- **A reserved tag.** An imported type's C name may be one C reserves (`_STARTUPINFOW`), as an imported function's
  may since ADR 0328: the import defines nothing. A type the program defines keeps the rule (N0292).

### 2.3 One C name, a declaration for each system

Several C functions of a package may have one C name when their conditions **exclude each other**: no build has two
of them. Each has its own CeeSafe name and a `@cname`:

```ceesafe
@header("poll.h")
extern "C" {
    struct pollfd { fd: i32; events: i16; revents: i16; }

    @cfg("target.linux") @cname("poll")
    fn pollLinux(entries: *mut pollfd, count: usize, timeout: i32) -> i32;
    @cfg("target.macos") @cname("poll")
    fn pollMac(entries: *mut pollfd, count: u32, timeout: i32) -> i32;
}
```

- Two conditions exclude each other when the compiler can show it from their names alone:
  - `"NAME"` and `"!NAME"`;
  - two different systems of `linux`, `android`, `macos`, `ios`, `windows`, `freebsd`;
  - `target.windows` and `target.unix`, or a Unix system and `!target.unix`;
  - two different processors (§2.4);
  - two conditions of several names (§2.5) when a name of one excludes a name of the other.
- Any other pair is N0201 as today, and the message says that the two conditions do not exclude each other.
- Each declaration is configured code already, so each call is inside a `cfg` block of its condition, and each
  prototype is written inside its `#if`: no build's C has two prototypes of the name.
- The same holds for C statics of one name. An effect alias (ADR 0181) stays what it is: two declarations in one
  build.

### 2.4 Conditions for the processor

`"arch.x86_64"`, `"arch.arm64"`, `"arch.x86"` and `"arch.armv7"`, each also with `!`, wherever a `cfg` name is
allowed. They are the names `--arch` takes.

| Condition | The C test |
|---|---|
| `arch.x86_64` | `defined(__x86_64__) \|\| defined(_M_X64)` |
| `arch.arm64` | `defined(__aarch64__) \|\| defined(_M_ARM64)` |
| `arch.x86` | `defined(__i386__) \|\| defined(_M_IX86)` |
| `arch.armv7` | `defined(__arm__) \|\| defined(_M_ARM)` |

The interpreter answers for its own host, as it does for a target condition. Another `arch.` name is N0292 with the
list, and a compiler's own macro for a processor (`__x86_64__`, `__aarch64__`) stays N0292, now with the condition
that replaces it.

### 2.5 Several names, and the GNU C library

- **Several names.** `@cfg("A", "B")` and `cfg("A", "B")` hold where every name holds: C's `#if A && B`. Nested `cfg`
  blocks say this for statements today; a declaration has no way to. A configured item is used inside `cfg` blocks
  that together hold each of its names. What a condition implies (`target.linux` gives `target.unix`) is as today.
- **`target.glibc`**: Linux with the GNU C library, C's `defined(__GLIBC__) && !defined(__UCLIBC__)` after a header of
  the library is included, which `rt.h` does. It implies `target.linux`. The interpreter answers for its host.
  There is no `target.musl`: musl defines no macro for itself, on purpose. `@cfg("target.linux", "!target.glibc")`
  is "Linux with another library".

```ceesafe
extern "C" {
    @cfg("target.glibc") @cname("ioctl")
    fn ioctlLong(fd: i32, request: CULong, ...) -> i32;
    @cfg("target.linux", "!target.glibc") @cname("ioctl")
    fn ioctlInt(fd: i32, request: i32, ...) -> i32;
}
```

### 2.6 What is not in this decision

- **Sources for one system only** (`[target.windows] sources = […]`; ceessh 3, RexCee 13). With §2.1 to §2.3 one
  package can hold each system's C items, which is what made the packages split. Files that only one system's build
  reads would end "every build checks the whole program", which is what lets `check` on a Mac find a mistake in the
  Windows branch. Not proposed.
- **`cfg` as a value** (`let mac = cfg("target.macos");`; RexCee 11). It can be built, as an `if` and `else` that
  assign. It is a question below, not part of the recommendation: a `bool` invites `if (mac) { … }`, which is no
  `cfg` block, so configured items cannot be used in it.
- **C enums and structs by value in `extern "C"`** (ceessh 8). Another gap, about calls and not conditions.
- **`check --target` and the C side** (RexCee 14). `check` never runs a C compiler, so a C declaration that does
  not fit the system's headers shows only in a build. A sentence in the help and in the guide says so; it comes with
  this change because conditions make the question more common.

## 3. Checks

- **`check-fail`**: N0350 for a configured constant and a configured type used outside a block of its condition, in
  another constant's value, as a CeeSafe function's parameter, as a field of a CeeSafe struct and as a type argument;
  N0201 for two declarations of one C name whose conditions do not exclude each other (`target.linux` and
  `target.unix`; `"A"` and `"B"`); N0292 for an unknown `arch.` name and for `__x86_64__`; N0292 for a reserved tag
  on a type the program defines.
- **`run-pass`**, natively and in the interpreter: a constant and a type of this system, read inside their block;
  `poll` declared for Linux and for macOS, called on the system that runs; an `arch.` condition that prints the
  machine's; `@cfg` with two names.
- **`emit-c`**, a snapshot: each constant's, type's and prototype's C inside its `#if`, a local of a configured
  type inside it too, and nothing of them outside.
- **The other systems' C.** A missing `#if` shows only where another system's C compiler reads the C. The change's
  record says on which systems the run-pass programs were built, and on which they were not.
- **Nothing else moves**: the corpus and the package checks as they are.

## 4. Alternatives

- **C types for the integers that differ** (`CModeT`, `CNfdsT`, `CGidT`), as `CLong` is. Each would be one more type
  with its own width per system, and the list has no end: ceessh's five functions need four, RexCee's sockets on
  Windows more. §2.3 needs no list.
- **One CeeSafe name for the declarations of §2.3** (`fn poll` twice, as RexCee wrote it). A call would then mean
  another function by the `cfg` block around it, and outside one it would mean none. Two names say which.
- **Constants checked only in builds that use them** (RexCee's second wish): the compiler would write a
  constant's C inside the conditions of the blocks that read it. It saves the `@cfg`, but the condition would come
  from the uses, so one read outside a block changes what every build compiles. N0350 at that read is the plainer
  error.
- **Types without the two-places rule** (a configured type anywhere, the compiler finding which functions and
  structs then exist only in some builds): that is conditional items in CeeSafe itself, the option ADR 0043 did not
  take ("every item is checked in every build").
- **Allowing a compiler's own macros** (`cfg("__GLIBC__")`, `cfg("__x86_64__")`) since a test defines nothing: ADR
  0179 refused them for systems because they differ by compiler, and they do for processors (`_M_X64`).
- **Nothing.** The C files and the numbers written by hand stay. Each is a place where CeeSafe's checks stop.

## 5. Consequences

- A package for several systems declares each system's constants, types and functions beside the others, and the
  compiler's N0350 keeps each inside its own blocks.
- ceessh's `unix/c/system.c` and RexCee's numbers can go, at their authors' pace: nothing they have stops
  compiling.
- More of a program's C is inside `#if`, so more of it is compiled only on one system. A mistake in a Windows
  declaration still shows only in a Windows build (RexCee 14).
- The checker's list of what excludes what (§2.3) is small and fixed. Two conditions that exclude each other for a
  reason it cannot see (`"HAVE_EPOLL"` and `"HAVE_KQUEUE"`) stay N0201.

## 6. Recommendation and questions (answered 2026-12-29: as recommended)

**Build §2.1 to §2.5 as written.** Each part stands without the others, so any may be left out. Questions for the
owner:

1. **Constants under a condition, read only inside their blocks (§2.1)?** *Recommended:* yes.
2. **Types under a condition, with the two-places rule, and reserved tags for imported types (§2.2)?**
   *Recommended:* yes. It is the largest part: the back end has to write locals of such a type inside `#if`, and
   what happens to one that lives across an `await` is not tried. If the build shows that it does not hold, it says
   so and stops there.
3. **One C name per system, with a CeeSafe name each (§2.3)?** *Recommended:* yes.
4. **Processor conditions named `arch.` and what `--arch` takes (§2.4)?** *Recommended:* yes. The other choice is
   `target.x86_64`, beside `target.linux`.
5. **Several names in one condition, and `target.glibc` (§2.5)?** *Recommended:* yes to both.
6. **`cfg("…")` as a `bool` value (RexCee 11)?** *Recommended:* not here, for §2.6's reason.

## 7. Tests

§3's. The check-fail and run-pass programs for §2.1 to §2.5 are each refused by 0.95.135 with the messages of §1.2.

## 8. As built (2026-12-29)

§2.1, §2.3, §2.4 and §2.5 are built as written, and §2.2's rule is the draft's; its C is not. Where the build
differs from the draft, or adds to it:

1. **A type only some builds have is spelled with a name every build defines**, where §2.2 said that the back end
   writes a local of such a type, and every temporary whose C type names it, inside the type's `#if`. A function's
   locals are declared at its start, away from the code that uses them; temporaries of several types share a union;
   an async function's are fields of its frame, and a closure's captures fields of its environment. Each would have
   needed its own `#if`. Instead the C names the type `ceeI_<name>_<n>`, and after the headers defines that name:
   the header's type where the condition holds, and where it does not a stand-in, a struct of one byte or the
   enum's integer (c-backend.md §2.3). A pointer to the type and a variable of the enum are then C in every build,
   wherever they are declared, and question 2's untried case, a local that lives across an `await`, needs nothing.
   What needs the header's type stays inside `#if`: its checks, and its fields, which point 3 keeps there.
2. **§2.2's "a local's type, a literal, a cast, `sizeof`" is less than it reads.** An imported struct is never a
   value (type-system.md §31.2), with or without a condition: a local is a pointer or a reference to it, there is
   no literal, and its size is a C constant with `@cvalue("sizeof(struct name)")`, which §2.1 lets a build have.
   An imported enum is a value, and a local of it is allowed inside the block. A buffer for a configured struct is
   bytes, or integers for the alignment, cast inside the block; the guide shows one.
3. **A field of a configured type is configured code**: read and written inside a `cfg` block of the type's
   condition (N0350), as a field with its own `@cfg` is. The draft did not say it; point 1 rests on it.
4. **Type arguments are refused where a generic is instantiated**, written or inferred: a generic struct, enum or
   function, and the built-in `Vector`, `Box`, `Slice`, `SliceMut`, `Result`, `Pool`, `PoolBox`, `SlotMap`,
   `StableVector`, `Handle` and `Thread`. An array or an optional of a pointer to the type, or of the enum, is no
   type argument and is allowed inside the block. A `@callback` function is a CeeSafe function, so it takes
   `*mut void` and casts inside its block.
5. **A declaration is checked once every type is resolved**, and a body where the type is written. So an
   `extern "C"` function is under a condition that *gives* the type's: the same name, one that implies it, or a
   condition of several names that holds it. A field with its own `@cfg` may name the type in a struct every
   build has.
6. **§2.3 compares every pair of a name's declarations**, not each with the first: `four` under
   `target.windows`, under `target.linux` and under `target.unix` is refused for the last two. It is for the
   functions of one package, as written. Two imported statics of one C name were never refused (a static claims no
   C name), so "the same holds for C statics" needed no change.
7. **In a configured block an item's own `@cfg` stays N0290** (ADR 0179's one condition per item), for a constant
   and a type as for a function; the block's condition may have several names. One existing test changed with the
   rule: `check-fail/adr0179-configured-c.cee` expected N0290 for a constant in a configured block, which is now
   that block's constant, used inside its `cfg` block and N0350 outside.
8. **What a condition gives.** `target.glibc` gives `target.linux` and `target.unix`, and `!X` gives `!Y` when `Y`
   gives `X`: inside `if (cfg("!target.unix"))`, an item under `@cfg("!target.linux")` may be used. `target.glibc`'s
   C test repeats `target.linux`'s, so that the first is never true without the second. In the `else` of a
   condition of several names nothing holds, as §2.5 says. Since 2026-12-31 a name also gives `!Y` when no build has
   both it and `Y`, by §2.3's pairs (CeeSafe/RexCee's `CEESAFE_FINDINGS.md`, 44): inside
   `if (cfg("target.macos"))` an item under `@cfg("!target.windows")` may be used, which was N0350 though §2.3
   already knew that no build is both (type-system.md §28.4; `ffi/cfg-systems-exclude.cee`).
9. **The interpreter** answers `arch.x86_64` and `arch.arm64` for the machine it runs on, and `arch.x86` and
   `arch.armv7` as false, since ceesafec itself runs on the two 64-bit processors. For `target.glibc` it asks the C
   library: `confstr(_CS_GNU_LIBC_VERSION)` begins with "glibc" there, and musl answers nothing.
10. **`@cfg` on an `@export`** (ADR 0043) takes several names too: the attribute is read in one place.
11. **Messages.** N0292 for `__GLIBC__` says that the macro is the C library's own; N0201 for two declarations
    whose conditions do not exclude each other says so; N0350 names every name of a condition and writes the `cfg`
    call that holds them.
12. **A limit that is not new.** A closure written inside a `cfg` block is compiled in every build: 0.95.135
    accepts `if (cfg("X")) { let f = () => unsafe { onlyWithX() }; }` and its C fails where `X` does not hold. A
    configured constant, or a field of a configured type, in such a closure fails the same way. This change leaves
    that as it found it; it is recorded for the owner. Since 2026-12-30 such a closure's body is compiled where
    the conditions around its literal hold, as the block is (type-system.md §28.4, c-backend.md §5;
    `ffi/cfg-closures.cee`).
13. **What was tried, and what was not.** Linux x64, GCC 13.3 and Clang 18.1. No other system's C compiler read the
    C here, which §3 asked the change's record to say. In its place the tests have an absent half: items under a
    macro no build defines, and a block whose header does not exist (`ffi/adr0461-configured-items.cee`), so that
    the C where a condition does not hold is compiled in the same build as the C where it does. A pull request's
    workflow is Linux x64 as well. The workflows of a release's tag build corpus programs on Windows, on FreeBSD and
    for 32-bit x86; none runs them on macOS.

# ADR 0307 — On glibc, a program's heap keeps a few MiB it has freed, so a large block is not faulted in again

- Status: **Accepted** by the owner, 2026-12-05 ("I accept ADR 0307 and Web ADR 0029. Go ahead"): §7's three
  questions as recommended. Proposed the same day. Found while working on httpserver's handoff tasks 4 and 5 (h2c `/64k` on few
  connections, and the memory of gathered writes): the run-to-run swings of those numbers are the C library's heap,
  not CeeSafe.Web's code.
- Scope: the hosted runtime's start in a program's own `main` (`ceesafe_rt_init_main`, ADR 0088 §2.2), on Linux with
  glibc. No change to the language, to `SystemHeap`'s contract, to counting and budgets (ADR 0059, `Budget`), to an
  embedding host's `ceesafe_init`, or to any other C library or system.

## 1. Context

### 1.1 What was measured

On `rq` (Xeon D-2123IT, Ubuntu 24.04, glibc 2.39, Linux 6.8): httpserver's benchmark server with CeeSafe.Web `38e7c02`
and this repository's `main` at 0.95.51 (`6eadbb78`), one worker on CPU 0, h2load on CPUs 2 and 3, one request at a
time on each connection (`-m 1`). Page faults are the worker's `minflt` over the run (`/proc/PID/stat`).

h2c `GET /64k`, 16 connections, 8 s, the same binary started again for each run:

| Run | Requests a second | Minor faults |
|---|---:|---:|
| 1 | 12 526 | 1 111 670 |
| 2 | 12 124 | 1 241 148 |
| 3 | 17 421 | 425 993 |
| 4 | 19 174 | 238 521 |
| With `MALLOC_TRIM_THRESHOLD_=268435456 MALLOC_MMAP_THRESHOLD_=268435456`, four runs | 21 627 to 21 808 | 830 to 840 |

Hyper (one Tokio thread, same CPUs): 19 643 to 19 776. A slow run is slow for its whole length, and which runs are slow
changes from start to start. `perf` of a slow run: `memmove` faulting (`asm_exc_page_fault`, `error_entry`,
`sync_regs`, about 18 % of the CPU together) and the kernel clearing the new pages; of a fast run, about 3 %.

**The block.** A uprobe on glibc's `malloc` counted one allocation of 65 536 bytes a response, from one call site and no
other of 16 KiB or more: the 64 KiB body copied into a vector to cross from the stream's task to the connection's
(CeeSafe.Web's Web ADR 0024 §2.1). It is freed once written. glibc gives the top of its heap back to the kernel when
more than `M_TRIM_THRESHOLD` is free there (128 KiB by default, raised by its dynamic rule as large `mmap`ed blocks
are freed), so the next response's block is new pages again: 16 faults and 16 cleared pages for 64 KiB. Whether
the freed block lands at the top of the heap depends on what else was allocated where, which is why the runs differ.

### 1.2 The same in other places

| Case | glibc defaults | With §2's settings |
|---|---:|---:|
| HTTP/1.1 `/stream` (1 MiB in 16 KiB writes, gathered 256 KiB at a time, Web ADR 0026), 16 connections | 2 113, 2 134 a second; 168 000 to 222 000 faults | **2 292, 2 304**; 1 240 to 1 296 faults |
| h2c `/64k`, 16 connections | 18 555, 20 860 | **21 590, 21 672**; 832 to 839 faults |
| h2c `/64k`, 128 connections | 18 321, 17 408 | 18 252, 18 241; 5 831 to 6 181 faults (from 6 001 to 65 744) |
| h2c `/small` (no large block) | 48 568, 47 489 | 48 654, 48 538 (no change) |

On HTTP/1.1 the 256 KiB gather vector is above the default `mmap` threshold, so each is a fresh mapping (`mmap`,
faults, `munmap`). With 128 connections the peak memory is reached anyway and the heap stays large, so the default
behaves well there.

**Memory.** The settings keep at most `M_TRIM_THRESHOLD` freed at the top of the heap: the worker's resident size after
the load ended was 9.5 MiB against 6.4 (HTTP/1.1 `/stream`), 7.8 against 6.5 (h2c `/64k`, 16 connections), 27.9 to
29.3 against 25.5 to 26.7 (128 connections). Peak (`VmHWM`) moved by less than 1.5 MiB in each case.

### 1.3 Who can fix it today

Any program can set glibc's variables in its environment, or call `mallopt` through `extern "C"`. But the cost is
not visible to a program's author: a server is 40 % slower on some starts and not others, and the profile shows
`memmove`, not the allocator. Rust's servers do not meet it in this benchmark because their bodies are not copied;
a CeeSafe program that moves a large owned vector between tasks will.

## 2. Proposal

### 2.1 Two settings at the program's start

In `ceesafe_rt_init_main` (the generated `main`'s call, never an embedding host's `ceesafe_init`), on Linux when the C
library is glibc (`__GLIBC__`), before anything else is allocated by the runtime:

- `mallopt(M_MMAP_THRESHOLD, 1 MiB)`: a block under 1 MiB comes from the heap, not its own mapping.
- `mallopt(M_TRIM_THRESHOLD, 4 MiB)`: the heap's top is given back to the kernel only past 4 MiB free.

Setting either turns off glibc's dynamic threshold (documented in `mallopt(3)`), so both are fixed. A block of 1 MiB
or more is still mapped on its own and unmapped when freed, so a large buffer's memory still goes back at once.

### 2.2 The program's own choice wins

Neither is set when the environment already speaks to glibc's allocator: `GLIBC_TUNABLES` containing `glibc.malloc.`,
or any of `MALLOC_MMAP_THRESHOLD_`, `MALLOC_TRIM_THRESHOLD_`, `MALLOC_TOP_PAD_`, `MALLOC_MMAP_MAX_`. And
`CEESAFE_MALLOC_DEFAULTS=1` leaves glibc's defaults as they are (for a memory-tight deployment, or to compare).

### 2.3 Left as they are

- **musl, macOS, FreeBSD, Windows:** other allocators, not measured here. musl has no `mallopt` that does this.
- **An embedding host** (`ceesafe_init` from C): the process's heap is the host's to tune.
- **CeeSafe.Web's copy itself** (Web ADR 0024 §2.1): a library's choice. A pool of payload vectors there would save
  the copy's allocation on every allocator; this ADR stops the copy from costing page faults on glibc.

## 3. Consequences

- A program on glibc keeps up to 4 MiB of freed heap resident after a burst (measured: up to 3 MiB more after
  the load ended). A program that never frees large blocks sees no difference.
- Blocks between 128 KiB and 1 MiB come from the heap: they can fragment it, where a mapping could not. glibc's
  own dynamic rule raises the threshold up to 32 MiB on 64-bit systems anyway, so 1 MiB is inside what glibc already
  does by itself after the first large free.
- Counting (`CEESAFE_ALLOC_REPORT`, injected failures, `Budget`) counts blocks, not pages: unchanged.

## 4. Alternatives

- **A. Leave it to programs** (httpserver's supervisor could give its workers `MALLOC_TRIM_THRESHOLD_`): each server
  must find this out by profiling, as here.
- **B. `M_TOP_PAD` alone** (4 MiB): measured as good as the trim threshold for `/64k`, but it also makes every heap
  growth 4 MiB larger, idle or not.
- **C. A cache of large blocks in the runtime's allocator** (`ceesafe_platform_alloc`): portable, but it is an
  allocator of its own beside the C library's, with its own fragmentation and thread questions; a later ADR if
  other systems show the same.
- **D. Only the trim threshold:** keeps glibc's dynamic `mmap` rule, which leaves HTTP/1.1's 256 KiB gather vectors
  mapped and unmapped each time until a larger block has been freed.

## 5. Checks

- A test in the runtime's suite: a program that allocates and frees 64 KiB 10 000 times faults fewer than 100 times
  on glibc (`getrusage`'s `ru_minflt`), and with `CEESAFE_MALLOC_DEFAULTS=1` behaves as glibc's defaults.
- `MALLOC_TRIM_THRESHOLD_` set in the environment: the runtime does not call `mallopt` (checked through
  `mallinfo2`'s or a probe's view of the threshold, or by the fault count matching glibc's default).
- Measured again with httpserver's bench on `rq`: the four cases of §1.2, interleaved, three runs each.

## 6. Plan

`runtime/core` (or `runtime/hosted`'s platform start, where `__GLIBC__` is known): a function `cee_heap_tune()`
called from `rt_init` when `generated_main`, under `#if defined(__linux__) && defined(__GLIBC__)`. Docs: the
runtime's page on memory (c-backend.md), and the `CEESAFE_MALLOC_DEFAULTS` variable beside `CEESAFE_ALLOC_REPORT`.
ROADMAP §10.

## 7. Questions for the owner

1. Set glibc's thresholds in the runtime (§2.1), rather than leaving it to each program (§4 A)? Recommended: yes.
2. 1 MiB for `mmap` and 4 MiB for trimming? Recommended: yes; 1 MiB trimming was enough at 16 connections and
   512 KiB was not, so 4 MiB leaves room for more connections at little cost.
3. The opt-out `CEESAFE_MALLOC_DEFAULTS=1`, and the environment's glibc settings respected (§2.2)? Recommended: yes.

## 8. Implementation notes (2026-12-05)

- `ceesafe_platform_heap_tune()` in `runtime/hosted/ceesafe_rt_hosted.c` (declared in `rt.h`), called by `rt_init`
  only for the generated `main`, before argv is copied. Under `__linux__ && __GLIBC__` (not Android); elsewhere it does
  nothing. `CEESAFE_MALLOC_DEFAULTS` counts as set whatever its value. `GLIBC_TUNABLES` is searched for
  `glibc.malloc.` without `<string.h>`.
- `tools/heap_check.py`, in the contract suite as `heap` (it reports and passes where the C library is not glibc). On
  `rq` (glibc 2.39): 122 faults as built; 47 952 with `CEESAFE_MALLOC_DEFAULTS=1`; 47 951 with
  `MALLOC_TRIM_THRESHOLD_=131072`; 47 953 with `GLIBC_TUNABLES=glibc.malloc.trim_threshold=131072`.
- Measured on `rq` as in §1.1: httpserver's bench built by 0.95.51 (A) and by this branch (B), interleaved, three
  rounds, requests a second and faults:

| | A (0.95.51) | B (this ADR) |
|---|---|---|
| HTTP/1.1 `/stream`, 16 connections | 2 134, 2 125, 2 140; 149 549 to 185 341 faults | **2 306, 2 296, 2 306**; 1 224 to 1 246 |
| h2c `/64k`, 16 connections | 12 798, 20 632, 21 043; 23 041 to 1 119 267 | **21 621, 21 541, 21 466**; 829 to 843 |
| h2c `/64k`, 128 connections | 18 311, 16 531, 17 690 | 18 338, 18 155, 16 678 (within noise) |
| h2c `/small`, 16 connections | 47 493, 48 429, 48 547 | 48 287, 47 636, 47 870 (no change) |

  Peak memory moved by less than 1.5 MiB in each row.

/* SPDX-License-Identifier: GPL-2.0-only WITH Classpath-exception-2.0 */
/*
 * CeeSafe runtime platform layer for hosted C environments (Linux, macOS, CosmoOS userland libc).
 * Uses only standard C library functions; Windows (MSVC, best effort) also uses its C runtime's
 * binary-mode and _exit calls (spec/c-backend.md §1.1).
 */
#if defined(_WIN32) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS /* getenv is not deprecated in standard C */
#endif
#include "ceesafe/rt.h"
#include <errno.h>

#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

/* Windows translates "\n" to "\r\n" in text mode: CeeSafe's output is bytes, so both streams become binary. Several
   threads may write at once (ceesafe_atomic_*): the first switches the streams, and the others wait until it has. */
#ifdef _WIN32
static uint32_t ceesafe_binary_state; /* 0 not switched, 1 being switched, 2 switched */
#endif
static void ceesafe_binary_streams(void) {
#ifdef _WIN32
    if (ceesafe_atomic_load_u32(&ceesafe_binary_state) != 2u) {
        if (ceesafe_atomic_cas_u32(&ceesafe_binary_state, 0u, 1u) == 0u) {
            (void)_setmode(_fileno(stdout), _O_BINARY);
            (void)_setmode(_fileno(stderr), _O_BINARY);
            ceesafe_atomic_store_u32(&ceesafe_binary_state, 2u);
        } else {
            while (ceesafe_atomic_load_u32(&ceesafe_binary_state) != 2u) {
            }
        }
    }
#endif
}

/* A windowed program's standard streams (ADR 0151, type-system.md §26.3). Windows gives a GUI program no console, so
   a stream its parent passed no handle has no descriptor in the C runtime (-2 in the UCRT): writes and fflush fail,
   and _setmode on it is an invalid parameter. Before anything is written, each such stream is opened on the parent's
   console (CONOUT$, CONIN$), when attaching to it succeeds, or on NUL, so writes succeed and reads see the end. A
   stream with a valid handle (a redirected file, a pipe, a console handle the parent passed) is kept: attaching is
   tried only when one has none, and a valid one gets its handle back if attaching changed it. */
#ifdef _WIN32
static bool cee_std_handle_valid(HANDLE h) {
    return h != NULL && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN;
}

/* The C runtime's stream `stream` reopened on `device`, its descriptor made `fd` again when the reopening gave another
   (the old descriptor's slot may still count as taken), and the system's standard handle set to it, so Console, the
   descriptor-level reads and a child's inherited handles all see it. A step that fails leaves the stream as it is. */
static void cee_reopen_std(DWORD id, int fd, FILE *stream, const char *device, const char *mode) {
    if (freopen(device, mode, stream) == NULL) {
        return;
    }
    int now = _fileno(stream);
    if (now >= 0 && now != fd) {
        (void)_dup2(now, fd);
    }
    intptr_t handle = _get_osfhandle(fd);
    if (handle != -1 && handle != -2) {
        (void)SetStdHandle(id, (HANDLE)handle);
    }
}
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE
/* iOS (ADR 0154 §2.1): a windowed program starts the application, whose launch calls `main` again. The window runtime
   (ceesafe_rt_window.c), linked when the program opens windows, defines it; without it there is nothing to start, and
   this empty default is linked instead. */
__attribute__((weak)) void ceesafe_window_app_start(void) {}
#endif

/* A windowed build's `main` calls ceesafe_rt_windowed first; a host program's calls ceesafe_window_start (embed.h,
   ADR 0200), which is the same. */
void ceesafe_rt_windowed(void) {
    ceesafe_window_start();
}

void ceesafe_window_start(void) {
#if defined(__APPLE__) && TARGET_OS_IPHONE
    ceesafe_window_app_start(); /* the first call does not return; the second, from the launched application, does */
#endif
#ifdef _WIN32
    static const DWORD ids[3] = {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    HANDLE kept[3];
    bool valid[3];
    bool all = true;
    for (int k = 0; k < 3; k++) {
        kept[k] = GetStdHandle(ids[k]);
        valid[k] = cee_std_handle_valid(kept[k]);
        all = all && valid[k];
    }
    if (all) {
        return; /* every stream redirected or passed: nothing to do */
    }
    bool attached = AttachConsole(ATTACH_PARENT_PROCESS) != 0;
    FILE *streams[3] = {stdin, stdout, stderr};
    for (int k = 0; k < 3; k++) {
        if (valid[k]) {
            if (GetStdHandle(ids[k]) != kept[k]) {
                (void)SetStdHandle(ids[k], kept[k]);
            }
        } else {
            const char *device = !attached ? "NUL" : k == 0 ? "CONIN$" : "CONOUT$";
            cee_reopen_std(ids[k], k, streams[k], device, k == 0 ? "r" : "w");
        }
    }
#endif
}

void ceesafe_platform_write_stdout(const uint8_t *bytes, size_t length) {
    ceesafe_binary_streams();
    (void)fwrite(bytes, 1u, length, stdout);
}

/* `Console.flush()` (ADR 0077): what standard output holds buffered is written. */
int64_t ceesafe_host_console_flush(void) {
    return fflush(stdout) == 0 ? 0 : -(int64_t)EIO;
}

/* `Console.error()`'s write (ADR 0349 §2.3): the bytes as they are, standard output flushed first. */
void ceesafe_host_write_error_bytes(uint8_t const *bytes, uint64_t length) {
    ceesafe_platform_write_stderr(bytes, (size_t)length);
}

void ceesafe_platform_write_stderr(const uint8_t *bytes, size_t length) {
    ceesafe_binary_streams();
    /* Flush stdout first so output printed before a panic appears before the message. */
    (void)fflush(stdout);
    (void)fwrite(bytes, 1u, length, stderr);
}

/* ADR 0468 §2.4: set while a terminal is raw, and called on the way out of the process. One atomic load, so the
   function that is called is the one that was read, whatever another thread stores meanwhile. */
uint64_t ceesafe_exit_hook;

void ceesafe_run_exit_hook(void) {
    uint64_t hook = ceesafe_atomic_load_u64(&ceesafe_exit_hook);
    if (hook != 0u) ((void (*)(void))(uintptr_t)hook)();
}

_Noreturn void ceesafe_platform_exit(int32_t code) {
    (void)fflush(stdout); /* what was written is seen before the terminal's settings change back */
    ceesafe_run_exit_hook();
    exit((int)code); /* flushes stdio */
}

_Noreturn void ceesafe_platform_abort(void) {
    (void)fflush(stdout);
    (void)fflush(stderr);
    ceesafe_run_exit_hook();
#ifdef _WIN32
    _exit(134); /* the status abort() gives on Linux and macOS (128 + SIGABRT); Windows' abort() gives 3 */
#else
    abort();
#endif
}

/* ceesafe_init's CEESAFE_INIT_LATE (ADR 0088 §2.2): set at the first block these functions hand out. A relaxed load
   (a plain one under MSVC, whose volatile accesses are not torn), and a store only the first time. */
uint32_t ceesafe_rt_allocated = 0u;

static void *ceesafe_note_allocated(void *p) {
#if defined(_MSC_VER) && !defined(__clang__)
    if (p != NULL && *(volatile uint32_t *)&ceesafe_rt_allocated == 0u) {
        *(volatile uint32_t *)&ceesafe_rt_allocated = 1u;
    }
#else
    if (p != NULL && __atomic_load_n(&ceesafe_rt_allocated, __ATOMIC_RELAXED) == 0u) {
        __atomic_store_n(&ceesafe_rt_allocated, 1u, __ATOMIC_RELAXED);
    }
#endif
    return p;
}

/* A block from the C library, with no hook installed: noted, and from now on rt.h's inline allocation may be used
   as far as this file is concerned (ADR 0101). The word is read first: it is written once in a program's life. */
static void *ceesafe_note_direct(void *p) {
    (void)ceesafe_note_allocated(p);
#if defined(_MSC_VER) && !defined(__clang__)
    uint32_t watched = *(volatile const uint32_t *)&ceesafe_alloc_watched;
#else
    uint32_t watched = __atomic_load_n(&ceesafe_alloc_watched, __ATOMIC_RELAXED);
#endif
    if (p != NULL && (watched & CEE_ALLOC_WATCH_PLATFORM) != 0u) {
        ceesafe_alloc_watch(CEE_ALLOC_WATCH_PLATFORM, false);
    }
    return p;
}

/* The host's allocator (ADR 0088 §2.5), copied by ceesafe_init (ceesafe_platform_use_allocator) before it publishes
   STARTED, and read without a fence on every allocation after: embed.h's ordering contract makes ceesafe_init happen
   before every call into CeeSafe. Until then, and in a program that never installs one, the C library's, whose blocks
   are 16-aligned on every target CeeSafe supports. */
static ceesafe_allocator host_allocator;
static bool host_allocator_used;

/* The C library's path falls through, a load and an untaken branch beside 0.28.0's direct call: laid out as the taken
   branch, it cost binary-trees 6% (benchmarks/alloc_hook.py). */
#if defined(__GNUC__) || defined(__clang__)
#define CEE_HOOKED() __builtin_expect(host_allocator_used, 0)
#else
#define CEE_HOOKED() host_allocator_used
#endif

void ceesafe_platform_use_allocator(const ceesafe_allocator *allocator) {
    /* Watched until the C library's functions hand out a block again (ADR 0101): never, while a hook is installed. */
    ceesafe_alloc_watch(CEE_ALLOC_WATCH_PLATFORM, true);
    if (allocator != NULL) {
        host_allocator = *allocator;
        host_allocator_used = true;
    } else {
        static const ceesafe_allocator none = {0};
        host_allocator_used = false;
        host_allocator = none;
    }
}

/* A block from the hook: NULL, or aligned to CEE_HEAP_ALIGN. A misaligned block would be undefined behaviour at the
   first 16-aligned access (a task frame, ADR 0088 §1.9), so it panics here, naming the hook: one mask and an untaken
   branch beside an indirect call, so every build checks, not only `-g` ones. */
static void *ceesafe_hook_block(void *p, const char *which) {
    if (p != NULL && ((uintptr_t)p & (CEE_HEAP_ALIGN - 1u)) != 0u) {
        ceesafe_panic_runtime(CEE_PANIC_ALLOCATOR, which);
    }
    return p;
}

/* The hooks are given at least 1 byte: malloc(0) and realloc(p, 0) mean different things in different C libraries. */
void *ceesafe_platform_alloc(size_t size) {
    if (CEE_HOOKED()) {
        void *p = host_allocator.alloc(host_allocator.context, size == 0u ? 1u : size);
        return ceesafe_note_allocated(ceesafe_hook_block(p, "ceesafe_allocator.alloc returned a misaligned block"));
    }
    return ceesafe_note_direct(malloc(size));
}

void *ceesafe_platform_alloc_zeroed(size_t size) {
    if (CEE_HOOKED()) {
        void *p = host_allocator.alloc_zeroed(host_allocator.context, size == 0u ? 1u : size);
        return ceesafe_note_allocated(
            ceesafe_hook_block(p, "ceesafe_allocator.alloc_zeroed returned a misaligned block"));
    }
    return ceesafe_note_direct(calloc(1u, size));
}

void *ceesafe_platform_realloc(void *block, size_t size) {
    if (CEE_HOOKED()) {
        if (block == NULL) {
            return ceesafe_platform_alloc(size); /* realloc(NULL, n) */
        }
        void *p = host_allocator.realloc(host_allocator.context, block, size == 0u ? 1u : size);
        return ceesafe_note_allocated(ceesafe_hook_block(p, "ceesafe_allocator.realloc returned a misaligned block"));
    }
    return ceesafe_note_direct(realloc(block, size));
}

void ceesafe_platform_free(void *p) {
    if (CEE_HOOKED()) {
        if (p != NULL) {
            host_allocator.free(host_allocator.context, p); /* the hook is never given NULL (embed.h) */
        }
        return;
    }
    free(p);
}

/* A block's size as the C library has it (ADR 0170): what a budget counts, so that a free takes off what the
   allocation put on without a header on every block. */
#if defined(__APPLE__)
#include <malloc/malloc.h>
#define CEE_BLOCK_SIZE(p) malloc_size(p)
#elif defined(_WIN32)
#include <malloc.h>
#define CEE_BLOCK_SIZE(p) _msize(p)
#elif defined(__FreeBSD__)
#include <malloc_np.h>
#define CEE_BLOCK_SIZE(p) malloc_usable_size(p)
#elif defined(__linux__) || defined(__ANDROID__)
#include <malloc.h>
#define CEE_BLOCK_SIZE(p) malloc_usable_size(p)
#endif

bool ceesafe_platform_block_sizes(void) {
#if defined(CEE_BLOCK_SIZE)
    return !CEE_HOOKED();
#else
    return false;
#endif
}

size_t ceesafe_platform_block_size(void *p) {
#if defined(CEE_BLOCK_SIZE)
    return p == NULL || CEE_HOOKED() ? 0u : (size_t)CEE_BLOCK_SIZE(p);
#else
    (void)p;
    return 0u;
#endif
}

/* ADR 0307: on glibc, blocks under 1 MiB come from the heap and its top goes back to the kernel only past 4 MiB free,
   so a large block freed and allocated again is not faulted in each time (glibc's dynamic thresholds trim the top at
   128 KiB). Not when the environment speaks to glibc's allocator itself, nor with CEESAFE_MALLOC_DEFAULTS=1. */
void ceesafe_platform_heap_tune(void) {
#if defined(__linux__) && defined(__GLIBC__) && !defined(__ANDROID__)
    static const char *const own[] = {"MALLOC_MMAP_THRESHOLD_", "MALLOC_TRIM_THRESHOLD_", "MALLOC_TOP_PAD_",
                                      "MALLOC_MMAP_MAX_", "CEESAFE_MALLOC_DEFAULTS"};
    for (size_t i = 0u; i < sizeof own / sizeof own[0]; i++) {
        if (getenv(own[i]) != NULL) {
            return;
        }
    }
    const char *tunables = getenv("GLIBC_TUNABLES");
    if (tunables != NULL) {
        static const char key[] = "glibc.malloc.";
        for (const char *at = tunables; *at != '\0'; at++) {
            size_t k = 0u;
            while (key[k] != '\0' && at[k] == key[k]) {
                k++;
            }
            if (key[k] == '\0') {
                return;
            }
        }
    }
    (void)mallopt(M_MMAP_THRESHOLD, 1024 * 1024);
    (void)mallopt(M_TRIM_THRESHOLD, 4 * 1024 * 1024);
#endif
}

uint64_t ceesafe_platform_config(const char *name) {
    const char *text = getenv(name);
    if (text == NULL) {
        return 0u;
    }
    uint64_t value = 0u;
    for (; *text >= '0' && *text <= '9'; text++) {
        value = value * 10u + (uint64_t)(*text - '0');
    }
    return value;
}

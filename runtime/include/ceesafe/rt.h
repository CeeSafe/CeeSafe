/* SPDX-License-Identifier: GPL-2.0-only WITH Classpath-exception-2.0 */
/*
 * CeeSafe runtime: core interface (freestanding).
 *
 * Generated C includes only this header. It uses only C11 freestanding headers and defines the
 * checked operations whose semantics are specified in spec/type-system.md §6-7 and mirrored by
 * CeeSafe.Compiler.Semantics.IntegerSemantics. Platform services (output, exit, abort) are declared
 * at the bottom and supplied by a profile runtime, e.g. runtime/hosted/ceesafe_rt_hosted.c.
 *
 * Define CEE_NO_BUILTIN_OVERFLOW to use the portable overflow checks instead of compiler builtins.
 * The tests exercise both.
 */
#ifndef CEESAFE_RT_H
#define CEESAFE_RT_H
#define CEESAFE_ABI_VERSION 1

#include <float.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#if defined(__APPLE__)
#include <TargetConditionals.h> /* TARGET_OS_IPHONE: target.ios and target.macos (ADR 0179) */
#endif

/* `usize`: a length, an index, a count (ADR 0192 §2.3). The same type as uint64_t on a 64-bit target, so its C is
   unchanged there; uint32_t on a 32-bit one. */
#if UINTPTR_MAX == UINT64_MAX
typedef uint64_t cee_usize;
#else
typedef uint32_t cee_usize;
#endif

/* Floats (type-system.md §35.6): IEEE binary32/binary64, each operation rounded once to its type. Only programs
   that use floats define CEE_FLOATS (the generated main.c, and the float formatter); the others need not meet these
   checks, which a kernel built with -mgeneral-regs-only does not (x86-64 then has no SSE: FLT_EVAL_METHOD != 0). */
#if defined(CEE_FLOATS)
#if FLT_RADIX != 2 || FLT_MANT_DIG != 24 || DBL_MANT_DIG != 53
#error "CeeSafe needs IEEE 754 binary32 float and binary64 double"
#endif
#if defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD != 0
#error "CeeSafe needs FLT_EVAL_METHOD == 0: float and double evaluated in their own precision"
#endif
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif
/* gcc ignores the standard pragma, but does not contract under -std=c11; ceesafec passes -ffp-contract=off too. */
#endif

/* gcc 15's -foptimize-crc, on at -O2, compiles the bit-at-a-time CRC loop as ceesafec writes it (a branch on the low
   bit, in the two `for (;;)` loops of a table's making) to a function with no code at all, whose caller falls into
   the function after it (gcc 15.2 and 15.3, x86-64; tests/corpus/run-pass/crc-table-loop.cee is the loop). The pass
   is turned off for everything after this header: every function of the program and of the runtime. */
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 15
#pragma GCC optimize("no-optimize-crc")
#endif

/* gcc 15's -fipa-bit-cp, on at -O2, works out which bits of a parameter are always zero from its callers' constants, and
   takes a signed maximum or minimum with a constant on the way (`x.max(0)`) for one that always gives the same result:
   with the callers passing 0 and 30000, the function after the `max` was compiled for 0 only, without a word (gcc 15.2
   and a 16 snapshot, x86-64; 13 and 14 are right; tests/c-compilers/gcc-ipa-bit-cp-max.c, and
   tests/corpus/run-pass/max-of-constant-arguments.cee is the shape in CeeSafe). It is GCC's PR 128092, fixed in 17
   (r17-7401) and, on 2026-12-21, in no release of 15 or 16; early 17 snapshots have it, so the version is not bounded
   above. The value ranges (-fipa-vrp) and the constants (-fipa-cp) are right and stay on. */
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 15
#pragma GCC optimize("no-ipa-bit-cp")
#endif

/* gcc's -fdevirtualize, on at -O2, is for C++'s virtual calls, which C has none of; but its IPA analysis asks of each
   pointer argument whether its type contains a polymorphic type, walking the type's fields without remembering what it
   has seen. An async function's frame holds the frames of the functions it awaits, by value, so that walk is as long
   as every path through those frames (millions of fields for a web server's handler): a package's test program spent
   most of an hour there. Turning it off loses nothing in C; clang has no such pass. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-devirtualize")
#endif

/* GCC's -Wmaybe-uninitialized (in -Wall at -O1 and above) is a heuristic, and the generated C trips it where nothing is
 * uninitialised: an enum value is a struct with a union, built by a compound literal that names one member, and copying
 * it copies the others' bytes, which C leaves indeterminate and never reads (c-backend.md §2). CeeSafe's own checker has
 * already proved every value initialised before use (type-system.md §13), so the warning says nothing about the
 * program; this header is included by generated C only, never by a package's own C files. Clang has no such
 * heuristic. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

#if defined(__GNUC__) || defined(__clang__)
#define CEE_UNUSED __attribute__((unused))
#define CEE_COLD __attribute__((cold))
#else
#define CEE_UNUSED
#define CEE_COLD
#endif

/* A function the C compiler must not inline (ADR 0199): one that takes or returns a value of more than 1 KiB by value,
 * whose inlined copies multiply at every call, or one marked `@outOfLine`. */
#if defined(__GNUC__) || defined(__clang__)
#define CEE_NOINLINE __attribute__((noinline))
#elif defined(_MSC_VER)
#define CEE_NOINLINE __declspec(noinline)
#else
#define CEE_NOINLINE
#endif

/* The end of a function with configured code (ADR 0080 §3.3) that no build reaches: every path returned before it.
 * Only for the C compiler's -Wreturn-type, which looks for a return statement and finds none in a build whose
 * configured code ends in an endless loop (c-backend.md §3). */
#if defined(__GNUC__) || defined(__clang__)
#define CEE_UNREACHABLE_END() __builtin_unreachable()
#elif defined(_MSC_VER)
#define CEE_UNREACHABLE_END() __assume(0)
#else
#define CEE_UNREACHABLE_END() ((void)0)
#endif

/* A compiler temporary (`t_<n>`, c-backend.md §7): unused-tolerant, and under clang left out of the debug info. An
   optimised build gives every temporary a variable with a location list, which made the location lists most of a
   generated program's DWARF (CosmoOS's kernel: 4.8 bytes of them per byte of code, against 0.6 for its C). GCC has no
   `nodebug` for variables. `ceesafec build -g` (#line directives on) declares them CEE_UNUSED instead, for debuggers. */
#if defined(__clang__)
#define CEE_TEMP __attribute__((unused, nodebug))
#elif defined(__GNUC__)
#define CEE_TEMP __attribute__((unused))
#else
#define CEE_TEMP
#endif

/*
 * The most-aligned fundamental type: C11's max_align_t, which MSVC's <stddef.h> lacks in C mode; there
 * `double` is the strictest fundamental alignment (8; spec/c-backend.md §1.1).
 */
#if defined(_MSC_VER) && !defined(__clang__)
typedef double cee_max_align_t;
#else
typedef max_align_t cee_max_align_t;
#endif
/* The alignment of every heap block (ceesafe_platform_alloc, ADR 0088 §2.5): max(16, alignof(max_align_t)). */
#define CEE_HEAP_ALIGN (_Alignof(cee_max_align_t) > 16u ? (size_t)_Alignof(cee_max_align_t) : (size_t)16u)

#if !defined(CEE_NO_BUILTIN_OVERFLOW) && (defined(__clang__) || (defined(__GNUC__) && __GNUC__ >= 5))
#define CEE_HAVE_BUILTIN_OVERFLOW 1
#endif

/* ---- Panics ---------------------------------------------------------------------------- */

typedef enum cee_panic_kind {
    CEE_PANIC_OVERFLOW = 1,
    CEE_PANIC_DIVIDE_BY_ZERO = 2,
    CEE_PANIC_SHIFT = 3,
    CEE_PANIC_UNREACHABLE = 4,
    CEE_PANIC_INDEX = 5,
    CEE_PANIC_SLICE = 6,
    CEE_PANIC_UNWRAP = 7,
    CEE_PANIC_SCRATCH = 8,
    CEE_PANIC_UNWRAP_NULL = 9,
    CEE_PANIC_STR_BOUNDARY = 10,
    CEE_PANIC_FFI_ENUM = 11,
    CEE_PANIC_LENGTH = 12,
    CEE_PANIC_FLOAT_RANGE = 13,
    CEE_PANIC_ASYNC = 14, /* the executor cannot go on: every task waits for nothing, or its bookkeeping failed */
    CEE_PANIC_FRAME_STACK = 15, /* a task's frame stack could not grow (ADR 0056 §3.3) */
    CEE_PANIC_EXPLICIT = 16, /* `panic(message)` or a failed `assert` (ADR 0075 §2.8) */
    CEE_PANIC_ALLOCATOR = 17, /* the host's allocator hook broke its contract (ADR 0088 §2.5) */
    CEE_PANIC_POISONED = 18, /* a lock that an isolated task held when it trapped was taken (ADR 0175 §2.6) */
    CEE_PANIC_OVERRAN = 19,  /* a task ran past its bound without waiting (ADR 0186) */
    CEE_PANIC_NARROWING = 20, /* an `as` to usize or isize whose value does not fit on this 32-bit target (ADR 0192) */
    CEE_PANIC_OUT_OF_MEMORY = 21 /* an allocation failed where its package stops on that (ADR 0261) */
} cee_panic_kind;

/* A CeeSafe source location; `file` points to a string in the generated program's file table. */
typedef struct cee_loc {
    const char *file;
    uint32_t line;
    uint32_t column;
} cee_loc;

#define CEE_LOC(file, line, column) ((cee_loc){(file), (line), (column)})

/* The checked helpers below take a pointer to a location constant (`ceeL_<n>` in generated code) and read it only
   when the check fails, so a passing check costs nothing for its location (c-backend.md §6, M9d). */

/* Reports the panic and aborts; never returns (spec/ownership.md §0: panic = abort). Defined by the hosted
   runtime, or by the environment of a freestanding package (profiles.md §4.2). */
CEE_COLD _Noreturn void ceesafe_panic(cee_panic_kind kind, cee_loc loc);

/* The text of a panic kind ("integer overflow", ...), for any ceesafe_panic; in the freestanding core too. */
const char *ceesafe_panic_reason(cee_panic_kind kind);

/* ---- Polls (ADR 0186; type-system.md §40.11) ----
 * The backend writes CEE_POLL(&ceeL_<n>) at every loop header and at the entry of every function that may recurse,
 * and runs an innermost counted loop in chunks of 1 024 iterations under `#if defined(CEE_POLLS)`: the loop tests
 * against the chunk's end, and when its counter reaches that end below its own (CEE_CHUNK_DUE) it polls and sets the
 * next (CEE_CHUNK_END), in a cold block of the one loop (ADR 0304 §2.4). Without CEE_POLLS
 * the poll is empty and the chunks are not compiled, so the program is what it was. With it, a poll
 * is one relaxed load of ceesafe_poll_any, a global, and a branch: no thread-local access, which on Mach-O and Windows
 * costs a call or a lookup in each function. The monitor sets the overdue thread's own ceesafe_poll_word to the epoch
 * of the resume that ran past its bound and counts it in ceesafe_poll_any; ceesafe_poll_slow reads this thread's word,
 * returns if it is 0 (another thread's), and otherwise ends the task, or counts it (ADR 0186 §2.2), or, under a
 * slice, pauses it (ADR 0189 §2.3). A function that calls a C function itself has CEE_POLL_END in place of CEE_POLL:
 * the same poll, whose task may be ended but never paused there. */
#if defined(CEE_POLLS)
#if defined(CEE_FREESTANDING) || defined(CEESAFE_EMBED_FREESTANDING)
#error "CEE_POLLS: a freestanding build has no monitor thread (ADR 0186 §3)"
#endif
extern _Thread_local uint32_t ceesafe_poll_word;
extern uint32_t ceesafe_poll_any; /* how many threads' words are set, by ceesafe_poll_set and ceesafe_poll_clear */
/* The core runtime's: the async runtime's slow path through ceesafe_poll_hook once a bound is in force (a program
 * without tasks has no executor, and its word stays 0). */
CEE_COLD void ceesafe_poll_slow(const cee_loc *loc);
/* The same for a poll in a function that calls a C function itself (CEE_POLL_END): its task may be ended there, never
 * paused (ADR 0189 §2.3, question 3). */
CEE_COLD void ceesafe_poll_slow_end(const cee_loc *loc);
extern void (*ceesafe_poll_hook)(const cee_loc *loc, bool may_pause);
/* Sets a thread's word (the monitor's), and clears this thread's (the executor's), keeping ceesafe_poll_any. */
void ceesafe_poll_set(uint32_t *word, uint32_t epoch);
void ceesafe_poll_clear(void);
#if defined(_MSC_VER) && !defined(__clang__)
#define CEE_POLL_PENDING() (*(volatile uint32_t *)&ceesafe_poll_any != 0u)
#else
#define CEE_POLL_PENDING() __builtin_expect(__atomic_load_n(&ceesafe_poll_any, __ATOMIC_RELAXED) != 0u, 0)
#endif
#define CEE_POLL(loc) do { if (CEE_POLL_PENDING()) ceesafe_poll_slow(loc); } while (0)
#define CEE_POLL_END(loc) do { if (CEE_POLL_PENDING()) ceesafe_poll_slow_end(loc); } while (0)
/* The end of an innermost counted loop's next chunk (ADR 0186 §2.2): `i` 1 024 on, or `end` if that is nearer, or `i`
 * if the loop is done. The difference is taken as unsigned, which is right for a signed counter below its end too,
 * and `i + 1024` is below `end` where it is taken, so it does not overflow. */
#define CEE_CHUNK_END(i, end) ((i) < (end) ? ((uint64_t)(end) - (uint64_t)(i) > 1024u ? (i) + 1024 : (end)) : (i))
/* Whether the loop's counter has reached its chunk's end, which the loop's test asks before it tests against that end:
 * rare, so the poll and the next chunk's end are a cold block of the one loop (ADR 0304 §2.4). */
#if defined(_MSC_VER) && !defined(__clang__)
#define CEE_CHUNK_DUE(i, chunk) ((i) == (chunk))
#else
#define CEE_CHUNK_DUE(i, chunk) __builtin_expect((i) == (chunk), 0)
#endif
/* A small function with a counted loop run in chunks (ADR 0304 §2.4): the chunk's cold block takes it past the size the
 * C compiler inlines unasked, which it was under without polls; `inline` raises that limit. */
#define CEE_POLLED_INLINE inline
#else
#define CEE_POLL(loc) ((void)0)
#define CEE_POLL_END(loc) ((void)0)
#define CEE_POLLED_INLINE
#endif

/* ---- Checked arithmetic: + - * ---------------------------------------------------------- */

#if defined(CEE_HAVE_BUILTIN_OVERFLOW)

#define CEE_ARITH(T, S)                                                                    \
    static inline T cee_add_##S(T a, T b, const cee_loc *loc) {                                    \
        T r;                                                                              \
        if (__builtin_add_overflow(a, b, &r)) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);        \
        return r;                                                                         \
    }                                                                                     \
    static inline T cee_sub_##S(T a, T b, const cee_loc *loc) {                                    \
        T r;                                                                              \
        if (__builtin_sub_overflow(a, b, &r)) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);        \
        return r;                                                                         \
    }                                                                                     \
    static inline T cee_mul_##S(T a, T b, const cee_loc *loc) {                                    \
        T r;                                                                              \
        if (__builtin_mul_overflow(a, b, &r)) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);        \
        return r;                                                                         \
    }
#define CEE_ARITH_SIGNED_NARROW(T, S, MIN, MAX) CEE_ARITH(T, S)
#define CEE_ARITH_UNSIGNED_NARROW(T, S, MAX) CEE_ARITH(T, S)
#define CEE_ARITH_I64 CEE_ARITH(int64_t, i64)
#define CEE_ARITH_U64 CEE_ARITH(uint64_t, u64)

#else /* portable fallback */

/* i8/i16/i32: the exact result always fits in int64_t. */
#define CEE_ARITH_SIGNED_NARROW(T, S, MIN, MAX)                                            \
    static inline T cee_narrow_##S(int64_t r, const cee_loc *loc) {                                \
        if (r < (MIN) || r > (MAX)) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                   \
        return (T)r;                                                                      \
    }                                                                                     \
    static inline T cee_add_##S(T a, T b, const cee_loc *loc) { return cee_narrow_##S((int64_t)a + (int64_t)b, loc); } \
    static inline T cee_sub_##S(T a, T b, const cee_loc *loc) { return cee_narrow_##S((int64_t)a - (int64_t)b, loc); } \
    static inline T cee_mul_##S(T a, T b, const cee_loc *loc) { return cee_narrow_##S((int64_t)a * (int64_t)b, loc); }

/* u8/u16/u32: sums and products always fit in uint64_t; differences are checked first. */
#define CEE_ARITH_UNSIGNED_NARROW(T, S, MAX)                                               \
    static inline T cee_narrow_##S(uint64_t r, const cee_loc *loc) {                               \
        if (r > (MAX)) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                                \
        return (T)r;                                                                      \
    }                                                                                     \
    static inline T cee_add_##S(T a, T b, const cee_loc *loc) { return cee_narrow_##S((uint64_t)a + (uint64_t)b, loc); } \
    static inline T cee_sub_##S(T a, T b, const cee_loc *loc) {                                    \
        if (a < b) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                                    \
        return (T)(a - b);                                                                \
    }                                                                                     \
    static inline T cee_mul_##S(T a, T b, const cee_loc *loc) { return cee_narrow_##S((uint64_t)a * (uint64_t)b, loc); }

/* i64: pre-checks in the style of CERT INT32-C; no operation overflows before the check. */
#define CEE_ARITH_I64                                                                      \
    static inline int64_t cee_add_i64(int64_t a, int64_t b, const cee_loc *loc) {                  \
        if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b))                 \
            ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                                           \
        return a + b;                                                                     \
    }                                                                                     \
    static inline int64_t cee_sub_i64(int64_t a, int64_t b, const cee_loc *loc) {                  \
        if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b))                 \
            ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                                           \
        return a - b;                                                                     \
    }                                                                                     \
    static inline int64_t cee_mul_i64(int64_t a, int64_t b, const cee_loc *loc) {                  \
        if (a > 0) {                                                                      \
            if (b > 0 ? a > INT64_MAX / b : b < INT64_MIN / a)                            \
                ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                                       \
        } else if (a < 0) {                                                               \
            if (b > 0 ? a < INT64_MIN / b : (b < 0 && a < INT64_MAX / b))                 \
                ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                                       \
        }                                                                                 \
        return a * b;                                                                     \
    }

#define CEE_ARITH_U64                                                                      \
    static inline uint64_t cee_add_u64(uint64_t a, uint64_t b, const cee_loc *loc) {               \
        if (a > UINT64_MAX - b) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                       \
        return a + b;                                                                     \
    }                                                                                     \
    static inline uint64_t cee_sub_u64(uint64_t a, uint64_t b, const cee_loc *loc) {               \
        if (a < b) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                                    \
        return a - b;                                                                     \
    }                                                                                     \
    static inline uint64_t cee_mul_u64(uint64_t a, uint64_t b, const cee_loc *loc) {               \
        if (a != 0 && b > UINT64_MAX / a) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);             \
        return a * b;                                                                     \
    }

#endif

CEE_ARITH_SIGNED_NARROW(int8_t, i8, INT8_MIN, INT8_MAX)
CEE_ARITH_SIGNED_NARROW(int16_t, i16, INT16_MIN, INT16_MAX)
CEE_ARITH_SIGNED_NARROW(int32_t, i32, INT32_MIN, INT32_MAX)
CEE_ARITH_I64
CEE_ARITH_UNSIGNED_NARROW(uint8_t, u8, UINT8_MAX)
CEE_ARITH_UNSIGNED_NARROW(uint16_t, u16, UINT16_MAX)
CEE_ARITH_UNSIGNED_NARROW(uint32_t, u32, UINT32_MAX)
CEE_ARITH_U64

/* ---- Division, remainder, negation ------------------------------------------------------ */

/* `/` truncates toward zero; `%` has the dividend's sign; MIN / -1 overflows; MIN % -1 == 0. */
#define CEE_DIV_SIGNED(T, S, MIN)                                                          \
    static inline T cee_div_##S(T a, T b, const cee_loc *loc) {                                    \
        if (b == 0) ceesafe_panic(CEE_PANIC_DIVIDE_BY_ZERO, *loc);                             \
        if (a == (MIN) && b == -1) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                    \
        return (T)(a / b);                                                                \
    }                                                                                     \
    static inline T cee_rem_##S(T a, T b, const cee_loc *loc) {                                    \
        if (b == 0) ceesafe_panic(CEE_PANIC_DIVIDE_BY_ZERO, *loc);                             \
        if (b == -1) return 0; /* avoids the undefined MIN % -1 in C */                   \
        return (T)(a % b);                                                                \
    }                                                                                     \
    static inline T cee_neg_##S(T a, const cee_loc *loc) {                                         \
        if (a == (MIN)) ceesafe_panic(CEE_PANIC_OVERFLOW, *loc);                               \
        return (T)(-a);                                                                   \
    }

#define CEE_DIV_UNSIGNED(T, S)                                                             \
    static inline T cee_div_##S(T a, T b, const cee_loc *loc) {                                    \
        if (b == 0) ceesafe_panic(CEE_PANIC_DIVIDE_BY_ZERO, *loc);                             \
        return (T)(a / b);                                                                \
    }                                                                                     \
    static inline T cee_rem_##S(T a, T b, const cee_loc *loc) {                                    \
        if (b == 0) ceesafe_panic(CEE_PANIC_DIVIDE_BY_ZERO, *loc);                             \
        return (T)(a % b);                                                                \
    }

CEE_DIV_SIGNED(int8_t, i8, INT8_MIN)
CEE_DIV_SIGNED(int16_t, i16, INT16_MIN)
CEE_DIV_SIGNED(int32_t, i32, INT32_MIN)
CEE_DIV_SIGNED(int64_t, i64, INT64_MIN)
CEE_DIV_UNSIGNED(uint8_t, u8)
CEE_DIV_UNSIGNED(uint16_t, u16)
CEE_DIV_UNSIGNED(uint32_t, u32)
CEE_DIV_UNSIGNED(uint64_t, u64)

/* ---- Shifts (left operand unsigned in M1; '>>' is logical) ------------------------------- */

static inline uint64_t cee_shift_amount_u(uint64_t n, uint64_t bits, const cee_loc *loc) {
    if (n >= bits) ceesafe_panic(CEE_PANIC_SHIFT, *loc);
    return n;
}

static inline uint64_t cee_shift_amount_s(int64_t n, uint64_t bits, const cee_loc *loc) {
    if (n < 0 || (uint64_t)n >= bits) ceesafe_panic(CEE_PANIC_SHIFT, *loc);
    return (uint64_t)n;
}

/* `n` has been validated by cee_shift_amount_*; bits shifted out are discarded. */
#define CEE_SHIFT(T, S)                                                                    \
    static inline T cee_shl_##S(T a, uint64_t n) { return (T)((uint64_t)a << n); }         \
    static inline T cee_shr_##S(T a, uint64_t n) { return (T)((uint64_t)a >> n); }

CEE_SHIFT(uint8_t, u8)
CEE_SHIFT(uint16_t, u16)
CEE_SHIFT(uint32_t, u32)
CEE_SHIFT(uint64_t, u64)

/* ---- Reinterpretation (truncate<iN>) ----------------------------------------------------- */

/* Converting an out-of-range value to a signed type is implementation-defined in C11
 * (6.3.1.3p3), so two's-complement reinterpretation is spelled out. */
static inline int8_t cee_as_i8(uint8_t u) { return u <= INT8_MAX ? (int8_t)u : (int8_t)(-(int)(UINT8_MAX - u) - 1); }
static inline int16_t cee_as_i16(uint16_t u) { return u <= INT16_MAX ? (int16_t)u : (int16_t)(-(int)(UINT16_MAX - u) - 1); }
static inline int32_t cee_as_i32(uint32_t u) { return u <= INT32_MAX ? (int32_t)u : (int32_t)(-(int64_t)(UINT32_MAX - u) - 1); }
static inline int64_t cee_as_i64(uint64_t u) { return u <= INT64_MAX ? (int64_t)u : -(int64_t)(UINT64_MAX - u) - 1; }

/* ---- Explicit overflow behaviour: wrapping, checked, saturating (type-system.md §6, M11) ----- */

/* cee_try_op_S(a, b, &r): true and the result in r, or false if it does not fit in the type. */
#if defined(CEE_HAVE_BUILTIN_OVERFLOW)
#define CEE_TRY(T, S)                                                                                  \
    static inline bool cee_try_add_##S(T a, T b, T *r) { return !__builtin_add_overflow(a, b, r); }    \
    static inline bool cee_try_sub_##S(T a, T b, T *r) { return !__builtin_sub_overflow(a, b, r); }    \
    static inline bool cee_try_mul_##S(T a, T b, T *r) { return !__builtin_mul_overflow(a, b, r); }
#define CEE_TRY_SIGNED_NARROW(T, S, MIN, MAX) CEE_TRY(T, S)
#define CEE_TRY_UNSIGNED_NARROW(T, S, MAX) CEE_TRY(T, S)
#define CEE_TRY_I64 CEE_TRY(int64_t, i64)
#define CEE_TRY_U64 CEE_TRY(uint64_t, u64)
#else /* portable fallback, as for the checked operators above */
#define CEE_TRY_SIGNED_NARROW(T, S, MIN, MAX)                                                          \
    static inline bool cee_tryfit_##S(int64_t x, T *r) {                                               \
        if (x < (MIN) || x > (MAX)) return false;                                                     \
        *r = (T)x;                                                                                    \
        return true;                                                                                  \
    }                                                                                                 \
    static inline bool cee_try_add_##S(T a, T b, T *r) { return cee_tryfit_##S((int64_t)a + (int64_t)b, r); } \
    static inline bool cee_try_sub_##S(T a, T b, T *r) { return cee_tryfit_##S((int64_t)a - (int64_t)b, r); } \
    static inline bool cee_try_mul_##S(T a, T b, T *r) { return cee_tryfit_##S((int64_t)a * (int64_t)b, r); }
#define CEE_TRY_UNSIGNED_NARROW(T, S, MAX)                                                             \
    static inline bool cee_tryfit_##S(uint64_t x, T *r) {                                              \
        if (x > (MAX)) return false;                                                                  \
        *r = (T)x;                                                                                    \
        return true;                                                                                  \
    }                                                                                                 \
    static inline bool cee_try_add_##S(T a, T b, T *r) { return cee_tryfit_##S((uint64_t)a + (uint64_t)b, r); } \
    static inline bool cee_try_sub_##S(T a, T b, T *r) {                                               \
        if (a < b) return false;                                                                      \
        *r = (T)(a - b);                                                                              \
        return true;                                                                                  \
    }                                                                                                 \
    static inline bool cee_try_mul_##S(T a, T b, T *r) { return cee_tryfit_##S((uint64_t)a * (uint64_t)b, r); }
#define CEE_TRY_I64                                                                                    \
    static inline bool cee_try_add_i64(int64_t a, int64_t b, int64_t *r) {                             \
        if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return false;               \
        *r = a + b;                                                                                   \
        return true;                                                                                  \
    }                                                                                                 \
    static inline bool cee_try_sub_i64(int64_t a, int64_t b, int64_t *r) {                             \
        if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) return false;               \
        *r = a - b;                                                                                   \
        return true;                                                                                  \
    }                                                                                                 \
    static inline bool cee_try_mul_i64(int64_t a, int64_t b, int64_t *r) {                             \
        if (a > 0) {                                                                                  \
            if (b > 0 ? a > INT64_MAX / b : b < INT64_MIN / a) return false;                          \
        } else if (a < 0) {                                                                           \
            if (b > 0 ? a < INT64_MIN / b : (b < 0 && a < INT64_MAX / b)) return false;               \
        }                                                                                             \
        *r = a * b;                                                                                   \
        return true;                                                                                  \
    }
#define CEE_TRY_U64                                                                                    \
    static inline bool cee_try_add_u64(uint64_t a, uint64_t b, uint64_t *r) {                          \
        if (a > UINT64_MAX - b) return false;                                                         \
        *r = a + b;                                                                                   \
        return true;                                                                                  \
    }                                                                                                 \
    static inline bool cee_try_sub_u64(uint64_t a, uint64_t b, uint64_t *r) {                          \
        if (a < b) return false;                                                                      \
        *r = a - b;                                                                                   \
        return true;                                                                                  \
    }                                                                                                 \
    static inline bool cee_try_mul_u64(uint64_t a, uint64_t b, uint64_t *r) {                          \
        if (a != 0 && b > UINT64_MAX / a) return false;                                               \
        *r = a * b;                                                                                   \
        return true;                                                                                  \
    }
#endif

/* Wrapping: unsigned arithmetic in a type no narrower than unsigned int (so nothing is promoted to int),
   truncated; a signed type wraps through its unsigned twin and converts back with cee_as_iN. */
#define CEE_WRAP_UNSIGNED(T, S, W)                                                                     \
    static inline T cee_wrapping_add_##S(T a, T b) { return (T)((W)a + (W)b); }                        \
    static inline T cee_wrapping_sub_##S(T a, T b) { return (T)((W)a - (W)b); }                        \
    static inline T cee_wrapping_mul_##S(T a, T b) { return (T)((W)a * (W)b); }
#define CEE_WRAP_SIGNED(T, S, U, US)                                                                   \
    static inline T cee_wrapping_add_##S(T a, T b) { return cee_as_##S(cee_wrapping_add_##US((U)a, (U)b)); } \
    static inline T cee_wrapping_sub_##S(T a, T b) { return cee_as_##S(cee_wrapping_sub_##US((U)a, (U)b)); } \
    static inline T cee_wrapping_mul_##S(T a, T b) { return cee_as_##S(cee_wrapping_mul_##US((U)a, (U)b)); }

/* Saturating: the exact result if it fits, else the bound the overflow went past. */
#define CEE_SAT_UNSIGNED(T, S, MAX)                                                                    \
    static inline T cee_saturating_add_##S(T a, T b) { T r; return cee_try_add_##S(a, b, &r) ? r : (MAX); } \
    static inline T cee_saturating_sub_##S(T a, T b) { T r; return cee_try_sub_##S(a, b, &r) ? r : 0u; }   \
    static inline T cee_saturating_mul_##S(T a, T b) { T r; return cee_try_mul_##S(a, b, &r) ? r : (MAX); }
#define CEE_SAT_SIGNED(T, S, MIN, MAX)                                                                 \
    static inline T cee_saturating_add_##S(T a, T b) { T r; return cee_try_add_##S(a, b, &r) ? r : b < 0 ? (MIN) : (MAX); } \
    static inline T cee_saturating_sub_##S(T a, T b) { T r; return cee_try_sub_##S(a, b, &r) ? r : b < 0 ? (MAX) : (MIN); } \
    static inline T cee_saturating_mul_##S(T a, T b) { T r; return cee_try_mul_##S(a, b, &r) ? r : (a < 0) != (b < 0) ? (MIN) : (MAX); }

CEE_TRY_SIGNED_NARROW(int8_t, i8, INT8_MIN, INT8_MAX)
CEE_TRY_SIGNED_NARROW(int16_t, i16, INT16_MIN, INT16_MAX)
CEE_TRY_SIGNED_NARROW(int32_t, i32, INT32_MIN, INT32_MAX)
CEE_TRY_I64
CEE_TRY_UNSIGNED_NARROW(uint8_t, u8, UINT8_MAX)
CEE_TRY_UNSIGNED_NARROW(uint16_t, u16, UINT16_MAX)
CEE_TRY_UNSIGNED_NARROW(uint32_t, u32, UINT32_MAX)
CEE_TRY_U64
CEE_WRAP_UNSIGNED(uint8_t, u8, uint32_t)
CEE_WRAP_UNSIGNED(uint16_t, u16, uint32_t)
CEE_WRAP_UNSIGNED(uint32_t, u32, uint32_t)
CEE_WRAP_UNSIGNED(uint64_t, u64, uint64_t)
CEE_WRAP_SIGNED(int8_t, i8, uint8_t, u8)
CEE_WRAP_SIGNED(int16_t, i16, uint16_t, u16)
CEE_WRAP_SIGNED(int32_t, i32, uint32_t, u32)
CEE_WRAP_SIGNED(int64_t, i64, uint64_t, u64)
CEE_SAT_UNSIGNED(uint8_t, u8, UINT8_MAX)
CEE_SAT_UNSIGNED(uint16_t, u16, UINT16_MAX)
CEE_SAT_UNSIGNED(uint32_t, u32, UINT32_MAX)
CEE_SAT_UNSIGNED(uint64_t, u64, UINT64_MAX)
CEE_SAT_SIGNED(int8_t, i8, INT8_MIN, INT8_MAX)
CEE_SAT_SIGNED(int16_t, i16, INT16_MIN, INT16_MAX)
CEE_SAT_SIGNED(int32_t, i32, INT32_MIN, INT32_MAX)
CEE_SAT_SIGNED(int64_t, i64, INT64_MIN, INT64_MAX)

/* min and max on integers (type-system.md §6): the smaller or larger operand; never overflows. */
#define CEE_MINMAX(T, S)                                                                               \
    static inline T cee_min_##S(T a, T b) { return a <= b ? a : b; }                                   \
    static inline T cee_max_##S(T a, T b) { return a >= b ? a : b; }
CEE_MINMAX(uint8_t, u8)
CEE_MINMAX(uint16_t, u16)
CEE_MINMAX(uint32_t, u32)
CEE_MINMAX(uint64_t, u64)
CEE_MINMAX(int8_t, i8)
CEE_MINMAX(int16_t, i16)
CEE_MINMAX(int32_t, i32)
CEE_MINMAX(int64_t, i64)

/* mulHigh (ADR 0092, type-system.md §6): the upper half of the full product, floor(a * b / 2^bits); never overflows.
   Below 64 bits the product fits the next unsigned type that is no narrower than unsigned int. At 64 bits it is the
   compiler's 128-bit product (GCC, clang), MSVC's intrinsic (x64, ARM64), or four 32-bit products. A signed type
   goes through its unsigned twin: the signed high half is the unsigned one less b where a is negative and less a
   where b is negative, modulo 2^bits. With a 128-bit type the signed 64-bit case is the signed product, shifted
   (GCC and clang shift a negative value arithmetically). */
#define CEE_MULHIGH_NARROW(T, S, W, BITS)                                                              \
    static inline T cee_mul_high_##S(T a, T b) { return (T)(((W)a * (W)b) >> (BITS)); }
CEE_MULHIGH_NARROW(uint8_t, u8, uint32_t, 8)
CEE_MULHIGH_NARROW(uint16_t, u16, uint32_t, 16)
CEE_MULHIGH_NARROW(uint32_t, u32, uint64_t, 32)
#if defined(__SIZEOF_INT128__)
/* __extension__: GCC's -Wpedantic warns of __int128 wherever it is written, except in a declaration marked so. */
__extension__ typedef unsigned __int128 cee_u128;
__extension__ typedef __int128 cee_i128;
static inline uint64_t cee_mul_high_u64(uint64_t a, uint64_t b) {
    return (uint64_t)(((cee_u128)a * (cee_u128)b) >> 64);
}
#elif defined(_MSC_VER) && !defined(__clang__) && (defined(_M_X64) || defined(_M_ARM64))
#include <intrin.h>
static inline uint64_t cee_mul_high_u64(uint64_t a, uint64_t b) { return __umulh(a, b); }
#else
static inline uint64_t cee_mul_high_u64(uint64_t a, uint64_t b) {
    uint64_t al = a & 0xFFFFFFFFu, ah = a >> 32, bl = b & 0xFFFFFFFFu, bh = b >> 32;
    uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    uint64_t mid = (ll >> 32) + (lh & 0xFFFFFFFFu) + (hl & 0xFFFFFFFFu);
    return hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
}
#endif
#define CEE_MULHIGH_SIGNED(T, S, U, US)                                                                \
    static inline T cee_mul_high_##S(T a, T b) {                                                       \
        U high = cee_mul_high_##US((U)a, (U)b);                                                        \
        if (a < 0) high = cee_wrapping_sub_##US(high, (U)b);                                           \
        if (b < 0) high = cee_wrapping_sub_##US(high, (U)a);                                           \
        return cee_as_##S(high);                                                                       \
    }
CEE_MULHIGH_SIGNED(int8_t, i8, uint8_t, u8)
CEE_MULHIGH_SIGNED(int16_t, i16, uint16_t, u16)
CEE_MULHIGH_SIGNED(int32_t, i32, uint32_t, u32)
#if defined(__SIZEOF_INT128__)
static inline int64_t cee_mul_high_i64(int64_t a, int64_t b) { return (int64_t)(((cee_i128)a * (cee_i128)b) >> 64); }
#else
CEE_MULHIGH_SIGNED(int64_t, i64, uint64_t, u64)
#endif

/* Secret.barrier (ADR 0324, type-system.md §42.5): x unchanged, but the C compiler can no longer see what it is, so it
   cannot rebuild a select or a branch from a mask. GCC and clang: an empty asm with the value in a register, which
   costs no instruction. Elsewhere (MSVC): a store to and a load from a volatile local, as ceesafe_wipe does for cl. */
#if defined(__GNUC__) || defined(__clang__)
#define CEE_BARRIER(T, S)                                                                              \
    static inline T ceesafe_barrier_##S(T x) {                                                         \
        __asm__("" : "+r"(x));                                                                         \
        return x;                                                                                      \
    }
#else
#define CEE_BARRIER(T, S)                                                                              \
    static inline T ceesafe_barrier_##S(T x) {                                                         \
        volatile T v = x;                                                                              \
        return v;                                                                                      \
    }
#endif
CEE_BARRIER(uint8_t, u8)
CEE_BARRIER(uint16_t, u16)
CEE_BARRIER(uint32_t, u32)
CEE_BARRIER(uint64_t, u64)

/* carryingAdd and borrowingSub (ADR 0332, type-system.md §6): a + b + (c & 1) and a - b - (c & 1) modulo 2^bits, the
   carry or borrow out (0 or 1) written through the pointer. Below 64 bits, in a wider type. At 64 bits, what compiles
   to one add-with-carry: x86-64's _addcarry_u64 and _subborrow_u64 (GCC, clang, MSVC); clang's and GCC 14's
   __builtin_addcll and __builtin_subcll; a 128-bit sum; else the bits of the operands and the result. Every form is
   free of branches. */
#define CEE_CARRY_NARROW(T, S, W, BITS)                                                                \
    static inline T cee_carrying_add_##S(T a, T b, T c, T *carry) {                                    \
        W s = (W)a + (W)b + (W)(c & 1u);                                                               \
        *carry = (T)(s >> (BITS));                                                                     \
        return (T)s;                                                                                   \
    }                                                                                                  \
    static inline T cee_borrowing_sub_##S(T a, T b, T c, T *borrow) {                                  \
        W d = (W)a - (W)b - (W)(c & 1u);                                                               \
        *borrow = (T)((d >> (BITS)) & 1u);                                                             \
        return (T)d;                                                                                   \
    }
CEE_CARRY_NARROW(uint8_t, u8, uint32_t, 8)
CEE_CARRY_NARROW(uint16_t, u16, uint32_t, 16)
CEE_CARRY_NARROW(uint32_t, u32, uint64_t, 32)
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(_M_ARM64EC)
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#else
#include <immintrin.h>
#endif
static inline uint64_t cee_carrying_add_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *carry) {
    unsigned long long r;
    *carry = _addcarry_u64((unsigned char)(c & 1u), a, b, &r);
    return (uint64_t)r;
}
static inline uint64_t cee_borrowing_sub_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *borrow) {
    unsigned long long r;
    *borrow = _subborrow_u64((unsigned char)(c & 1u), a, b, &r);
    return (uint64_t)r;
}
#elif defined(__has_builtin) && !defined(CEE_NO_ADDC)
#if __has_builtin(__builtin_addcll) && __has_builtin(__builtin_subcll)
#define CEE_CARRY_ADDC 1
#endif
#endif
#if !(defined(__x86_64__) || defined(_M_X64)) || defined(_M_ARM64EC)
#if defined(CEE_CARRY_ADDC)
static inline uint64_t cee_carrying_add_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *carry) {
    unsigned long long out;
    uint64_t r = (uint64_t)__builtin_addcll(a, b, c & 1u, &out);
    *carry = (uint64_t)out;
    return r;
}
static inline uint64_t cee_borrowing_sub_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *borrow) {
    unsigned long long out;
    uint64_t r = (uint64_t)__builtin_subcll(a, b, c & 1u, &out);
    *borrow = (uint64_t)out;
    return r;
}
#elif defined(__SIZEOF_INT128__)
static inline uint64_t cee_carrying_add_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *carry) {
    cee_u128 s = (cee_u128)a + b + (c & 1u);
    *carry = (uint64_t)(s >> 64);
    return (uint64_t)s;
}
static inline uint64_t cee_borrowing_sub_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *borrow) {
    cee_u128 d = (cee_u128)a - b - (c & 1u);
    *borrow = (uint64_t)(d >> 64) & 1u;
    return (uint64_t)d;
}
#else
static inline uint64_t cee_carrying_add_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *carry) {
    uint64_t s1 = a + b, s2 = s1 + (c & 1u);
    *carry = (((a & b) | ((a | b) & ~s1)) >> 63) | (((s1 & (c & 1u)) | ((s1 | (c & 1u)) & ~s2)) >> 63);
    return s2;
}
static inline uint64_t cee_borrowing_sub_u64(uint64_t a, uint64_t b, uint64_t c, uint64_t *borrow) {
    uint64_t d1 = a - b, d2 = d1 - (c & 1u);
    *borrow = (((~a & b) | (~(a ^ b) & d1)) >> 63) | (((~d1 & (c & 1u)) | (~(d1 ^ (c & 1u)) & d2)) >> 63);
    return d2;
}
#endif
#endif

/* wideningMul and carryingMulAdd (ADR 0336, type-system.md §6): x·y + a + c, which is at most 2^(2·bits) - 1 and so
   always fits, its low half returned and its high half written through the pointer (wideningMul is a and c at 0). The
   emitter passes the address of a scalar of the call's own, never a field of the tuple (ADR 0336 §2.3), so that the
   compiler keeps it in a register. Below 64 bits, in a wider type; at 64 bits, one 128-bit expression where the
   compiler has the type (one multiplication, then add-with-carry), else mulHigh's product and the carries' bits.
   Every form is free of branches. */
#define CEE_WIDE_MUL_NARROW(T, S, W, BITS)                                                             \
    static inline T cee_widening_mul_##S(T x, T y, T *high) {                                          \
        W p = (W)x * (W)y;                                                                             \
        *high = (T)(p >> (BITS));                                                                      \
        return (T)p;                                                                                   \
    }                                                                                                  \
    static inline T cee_carrying_mul_add_##S(T x, T y, T a, T c, T *high) {                            \
        W p = (W)x * (W)y + (W)a + (W)c;                                                               \
        *high = (T)(p >> (BITS));                                                                      \
        return (T)p;                                                                                   \
    }
CEE_WIDE_MUL_NARROW(uint8_t, u8, uint32_t, 8)
CEE_WIDE_MUL_NARROW(uint16_t, u16, uint32_t, 16)
CEE_WIDE_MUL_NARROW(uint32_t, u32, uint64_t, 32)
#if defined(__SIZEOF_INT128__)
static inline uint64_t cee_widening_mul_u64(uint64_t x, uint64_t y, uint64_t *high) {
    cee_u128 p = (cee_u128)x * y;
    *high = (uint64_t)(p >> 64);
    return (uint64_t)p;
}
static inline uint64_t cee_carrying_mul_add_u64(uint64_t x, uint64_t y, uint64_t a, uint64_t c, uint64_t *high) {
    cee_u128 p = (cee_u128)x * y + a + c;
    *high = (uint64_t)(p >> 64);
    return (uint64_t)p;
}
#else
static inline uint64_t cee_widening_mul_u64(uint64_t x, uint64_t y, uint64_t *high) {
    *high = cee_mul_high_u64(x, y);
    return x * y;
}
static inline uint64_t cee_carrying_mul_add_u64(uint64_t x, uint64_t y, uint64_t a, uint64_t c, uint64_t *high) {
    uint64_t low = x * y, h = cee_mul_high_u64(x, y);
    uint64_t s1 = low + a, s2 = s1 + c;
    h += ((low & a) | ((low | a) & ~s1)) >> 63;
    h += ((s1 & c) | ((s1 | c) & ~s2)) >> 63;
    *high = h;
    return s2;
}
#endif

/* U32x4 and U64x2 (ADR 0333): 128-bit vectors of four u32 or two u64 lanes. GCC and clang have vector_size, whose
   operators work lane by lane and compile to SSE2 or NEON; elsewhere a struct of lanes, aligned to 16 as the
   vectors are, with loops the compiler may vectorise. Rotations and shifts take the amount modulo the lane's width. */
#if defined(__GNUC__) || defined(__clang__)
typedef uint32_t ceesafe_u32x4 __attribute__((vector_size(16)));
typedef uint64_t ceesafe_u64x2 __attribute__((vector_size(16)));
#define CEE_LANES(V, T, N, W)                                                                                         \
    static inline V V##_of(const T *e) { V v; __builtin_memcpy(&v, e, 16); return v; }                               \
    static inline V V##_splat(T x) { V v = {0}; v += x; return v; }                                                    \
    static inline V V##_zero(void) { V v = {0}; return v; }                                                            \
    static inline T V##_lane(V v, unsigned i) { return v[i]; }                                                          \
    static inline V V##_add(V a, V b) { return a + b; }                                                                \
    static inline V V##_sub(V a, V b) { return a - b; }                                                                \
    static inline V V##_and(V a, V b) { return a & b; }                                                                \
    static inline V V##_or(V a, V b) { return a | b; }                                                                 \
    static inline V V##_xor(V a, V b) { return a ^ b; }                                                                \
    static inline V V##_not(V a) { return ~a; }                                                                        \
    static inline V V##_shl(V a, uint32_t n) { return a << (T)(n & (W - 1)); }                                        \
    static inline V V##_shr(V a, uint32_t n) { return a >> (T)(n & (W - 1)); }                                        \
    static inline V V##_rotl(V a, uint32_t n) {                                                                        \
        T k = (T)(n & (W - 1));                                                                                         \
        return (a << k) | (a >> ((T)(0 - k) & (W - 1)));                                                                \
    }                                                                                                                   \
    static inline V V##_rotr(V a, uint32_t n) {                                                                        \
        T k = (T)(n & (W - 1));                                                                                         \
        return (a >> k) | (a << ((T)(0 - k) & (W - 1)));                                                                \
    }
#else
typedef struct { _Alignas(16) uint32_t l[4]; } ceesafe_u32x4;
typedef struct { _Alignas(16) uint64_t l[2]; } ceesafe_u64x2;
#define CEE_LANES_MAP(V, N, EXPR) { V r; unsigned i; for (i = 0; i < N; i++) { r.l[i] = (EXPR); } return r; }
#define CEE_LANES(V, T, N, W)                                                                                         \
    static inline V V##_of(const T *e) CEE_LANES_MAP(V, N, e[i])                                                       \
    static inline V V##_splat(T x) CEE_LANES_MAP(V, N, x)                                                              \
    static inline V V##_zero(void) CEE_LANES_MAP(V, N, 0)                                                              \
    static inline T V##_lane(V v, unsigned i) { return v.l[i]; }                                                        \
    static inline V V##_add(V a, V b) CEE_LANES_MAP(V, N, (T)(a.l[i] + b.l[i]))                                        \
    static inline V V##_sub(V a, V b) CEE_LANES_MAP(V, N, (T)(a.l[i] - b.l[i]))                                        \
    static inline V V##_and(V a, V b) CEE_LANES_MAP(V, N, a.l[i] & b.l[i])                                             \
    static inline V V##_or(V a, V b) CEE_LANES_MAP(V, N, a.l[i] | b.l[i])                                              \
    static inline V V##_xor(V a, V b) CEE_LANES_MAP(V, N, a.l[i] ^ b.l[i])                                             \
    static inline V V##_not(V a) CEE_LANES_MAP(V, N, (T)~a.l[i])                                                       \
    static inline V V##_shl(V a, uint32_t n) CEE_LANES_MAP(V, N, (T)(a.l[i] << (n & (W - 1))))                         \
    static inline V V##_shr(V a, uint32_t n) CEE_LANES_MAP(V, N, a.l[i] >> (n & (W - 1)))                              \
    static inline V V##_rotl(V a, uint32_t n)                                                                           \
        CEE_LANES_MAP(V, N, (T)((a.l[i] << (n & (W - 1))) | (a.l[i] >> ((0u - n) & (W - 1)))))                          \
    static inline V V##_rotr(V a, uint32_t n)                                                                           \
        CEE_LANES_MAP(V, N, (T)((a.l[i] >> (n & (W - 1))) | (a.l[i] << ((0u - n) & (W - 1)))))
#endif
CEE_LANES(ceesafe_u32x4, uint32_t, 4, 32)
CEE_LANES(ceesafe_u64x2, uint64_t, 2, 64)

/* unsignedAbs (ADR 0063 §2.5): the magnitude in the unsigned type of the same width, so the minimum fits. */
#define CEE_UNSIGNED_ABS(T, S, U) \
    static inline U cee_unsigned_abs_##S(T a) { return a < 0 ? (U)((U)0 - (U)a) : (U)a; }
CEE_UNSIGNED_ABS(int8_t, i8, uint8_t)
CEE_UNSIGNED_ABS(int16_t, i16, uint16_t)
CEE_UNSIGNED_ABS(int32_t, i32, uint32_t)
CEE_UNSIGNED_ABS(int64_t, i64, uint64_t)

/* The bit methods (ADR 0071 §2.3). Amounts are taken modulo the width, so no shift is by the width or more; the
   arithmetic is in a type no narrower than unsigned int, so nothing is promoted to int. Counts of a zero value are
   the width. GCC and clang get their builtins; MSVC gets portable loops (c-backend.md §1.1). */
#define CEE_BITS_UNSIGNED(T, S, W, N)                                                                  \
    static inline T cee_rotl_##S(T x, uint32_t n) {                                                     \
        n &= (N) - 1u;                                                                                  \
        return (T)(n == 0u ? (W)x : ((W)x << n) | ((W)x >> ((N) - n)));                                 \
    }                                                                                                   \
    static inline T cee_rotr_##S(T x, uint32_t n) {                                                     \
        n &= (N) - 1u;                                                                                  \
        return (T)(n == 0u ? (W)x : ((W)x >> n) | ((W)x << ((N) - n)));                                 \
    }                                                                                                   \
    static inline T cee_shl_wrap_##S(T x, uint32_t n) { return (T)((W)x << (n & ((N) - 1u))); }          \
    static inline T cee_shr_wrap_##S(T x, uint32_t n) { return (T)((W)x >> (n & ((N) - 1u))); }          \
    static inline uint32_t cee_popcount_##S(T x) {                                                      \
        uint32_t c = 0u;                                                                                \
        W v = (W)x;                                                                                     \
        while (v != 0u) { v &= v - 1u; c++; }                                                           \
        return c;                                                                                       \
    }                                                                                                   \
    static inline uint32_t cee_clz_##S(T x) {                                                           \
        uint32_t c = 0u;                                                                                \
        W top = (W)1 << ((N) - 1u);                                                                     \
        W v = (W)x;                                                                                     \
        if (v == 0u) return (N);                                                                        \
        while ((v & top) == 0u) { v <<= 1; c++; }                                                       \
        return c;                                                                                       \
    }                                                                                                   \
    static inline uint32_t cee_ctz_##S(T x) {                                                           \
        uint32_t c = 0u;                                                                                \
        W v = (W)x;                                                                                     \
        if (v == 0u) return (N);                                                                        \
        while ((v & 1u) == 0u) { v >>= 1; c++; }                                                        \
        return c;                                                                                       \
    }
CEE_BITS_UNSIGNED(uint8_t, u8, uint32_t, 8u)
CEE_BITS_UNSIGNED(uint16_t, u16, uint32_t, 16u)
#if defined(__GNUC__) || defined(__clang__)
static inline uint32_t cee_rotl_u32(uint32_t x, uint32_t n) { n &= 31u; return n == 0u ? x : (x << n) | (x >> (32u - n)); }
static inline uint32_t cee_rotr_u32(uint32_t x, uint32_t n) { n &= 31u; return n == 0u ? x : (x >> n) | (x << (32u - n)); }
static inline uint32_t cee_shl_wrap_u32(uint32_t x, uint32_t n) { return x << (n & 31u); }
static inline uint32_t cee_shr_wrap_u32(uint32_t x, uint32_t n) { return x >> (n & 31u); }
static inline uint32_t cee_popcount_u32(uint32_t x) {
    /* Not __builtin_popcount: without a popcount instruction GCC calls libgcc, which a freestanding build may not link. */
    x = x - ((x >> 1) & 0x55555555u);
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);
    return (((x + (x >> 4)) & 0x0F0F0F0Fu) * 0x01010101u) >> 24;
}
static inline uint32_t cee_clz_u32(uint32_t x) { return x == 0u ? 32u : (uint32_t)__builtin_clz(x); }
static inline uint32_t cee_ctz_u32(uint32_t x) { return x == 0u ? 32u : (uint32_t)__builtin_ctz(x); }
static inline uint64_t cee_rotl_u64(uint64_t x, uint32_t n) { n &= 63u; return n == 0u ? x : (x << n) | (x >> (64u - n)); }
static inline uint64_t cee_rotr_u64(uint64_t x, uint32_t n) { n &= 63u; return n == 0u ? x : (x >> n) | (x << (64u - n)); }
static inline uint64_t cee_shl_wrap_u64(uint64_t x, uint32_t n) { return x << (n & 63u); }
static inline uint64_t cee_shr_wrap_u64(uint64_t x, uint32_t n) { return x >> (n & 63u); }
static inline uint32_t cee_popcount_u64(uint64_t x) {
    x = x - ((x >> 1) & 0x5555555555555555u);
    x = (x & 0x3333333333333333u) + ((x >> 2) & 0x3333333333333333u);
    return (uint32_t)((((x + (x >> 4)) & 0x0F0F0F0F0F0F0F0Fu) * 0x0101010101010101u) >> 56);
}
static inline uint32_t cee_clz_u64(uint64_t x) { return x == 0u ? 64u : (uint32_t)__builtin_clzll(x); }
static inline uint32_t cee_ctz_u64(uint64_t x) { return x == 0u ? 64u : (uint32_t)__builtin_ctzll(x); }
static inline uint16_t cee_bswap_u16(uint16_t x) { return __builtin_bswap16(x); }
static inline uint32_t cee_bswap_u32(uint32_t x) { return __builtin_bswap32(x); }
static inline uint64_t cee_bswap_u64(uint64_t x) { return __builtin_bswap64(x); }
#else
CEE_BITS_UNSIGNED(uint32_t, u32, uint32_t, 32u)
CEE_BITS_UNSIGNED(uint64_t, u64, uint64_t, 64u)
static inline uint16_t cee_bswap_u16(uint16_t x) { return (uint16_t)(((uint32_t)x << 8) | ((uint32_t)x >> 8)); }
static inline uint32_t cee_bswap_u32(uint32_t x) {
    return (x << 24) | ((x & 0xFF00u) << 8) | ((x >> 8) & 0xFF00u) | (x >> 24);
}
static inline uint64_t cee_bswap_u64(uint64_t x) {
    return ((uint64_t)cee_bswap_u32((uint32_t)x) << 32) | (uint64_t)cee_bswap_u32((uint32_t)(x >> 32));
}
#endif
static inline uint8_t cee_bswap_u8(uint8_t x) { return x; }
static inline int8_t cee_bswap_i8(int8_t x) { return x; }
static inline int16_t cee_bswap_i16(int16_t x) { return cee_as_i16(cee_bswap_u16((uint16_t)x)); }
static inline int32_t cee_bswap_i32(int32_t x) { return cee_as_i32(cee_bswap_u32((uint32_t)x)); }
static inline int64_t cee_bswap_i64(int64_t x) { return cee_as_i64(cee_bswap_u64((uint64_t)x)); }
/* The masking shifts on signed types (ADR 0223). The left shift is the unsigned one, converted back without
   implementation-defined behaviour; the right shift is arithmetic, written so that only non-negative values are
   shifted: for x < 0, ~x is non-negative and ~(~x >> n) is floor(x / 2^n). */
#define CEE_SHIFTS_SIGNED(T, S, US, N)                                                                 \
    static inline T cee_shl_wrap_##S(T x, uint32_t n) { return cee_as_##S(cee_shl_wrap_##US((uint##N##_t)x, n)); } \
    static inline T cee_shr_wrap_##S(T x, uint32_t n) {                                                 \
        n &= (N##u) - 1u;                                                                               \
        return (T)(x < 0 ? ~((T)~x >> n) : x >> n);                                                     \
    }
CEE_SHIFTS_SIGNED(int8_t, i8, u8, 8)
CEE_SHIFTS_SIGNED(int16_t, i16, u16, 16)
CEE_SHIFTS_SIGNED(int32_t, i32, u32, 32)
CEE_SHIFTS_SIGNED(int64_t, i64, u64, 64)

#if defined(CEE_FLOATS)
/* ---- Floats: representation and conversions (type-system.md §35.4–§35.6) ----------------------- */

/* A float from its bits and back; a union reinterprets without aliasing questions (C11 6.5.2.3). */
static inline float cee_f32_from_bits(uint32_t u) { union { uint32_t u; float f; } v; v.u = u; return v.f; }
static inline double cee_f64_from_bits(uint64_t u) { union { uint64_t u; double f; } v; v.u = u; return v.f; }
static inline uint32_t cee_f32_bits(float f) { union { uint32_t u; float f; } v; v.f = f; return v.u; }
static inline uint64_t cee_f64_bits(double f) { union { uint64_t u; double f; } v; v.f = f; return v.u; }

/* round<f32>(d): C leaves converting a finite double beyond FLT_MAX undefined (C11 6.3.1.5), so those values are
   rounded here: up to the midpoint 2^128 - 2^103 they round to FLT_MAX, from it on (ties to even) to infinity. */
static inline float cee_f64_to_f32(double d) {
    double limit = cee_f64_from_bits(0x47EFFFFFF0000000u); /* 2^128 - 2^103 */
    if (d > (double)FLT_MAX) return d >= limit ? cee_f32_from_bits(0x7F800000u) : FLT_MAX;
    if (d < -(double)FLT_MAX) return d <= -limit ? cee_f32_from_bits(0xFF800000u) : -FLT_MAX;
    return (float)d;
}

/* truncate<T>(f) and its variants for each integer type: `x` (an f32 promoted exactly, or an f64) converts only after
   it is known to lie strictly between MIN - 1 and MAX + 1, which C requires (C11 6.3.1.4). The bounds are exact
   doubles: MIN - 1 for 8 to 32 bits; for i64 MIN itself (no double lies between MIN - 1 and MIN); 2^N or 2^(N-1). */
#define CEE_FTOI(T, S, IN_LOW, HIGH, MIN, MAX)                                                             static inline bool cee_ftoi_fits_##S(double x) { return (IN_LOW) && x < (HIGH); }                     static inline T cee_ftoi_##S(double x, const cee_loc *loc) {                                                if (!cee_ftoi_fits_##S(x)) ceesafe_panic(CEE_PANIC_FLOAT_RANGE, *loc);                                     return (T)x;                                                                                      }                                                                                                     static inline bool cee_try_ftoi_##S(double x, T *r) {                                                      if (!cee_ftoi_fits_##S(x)) return false;                                                               *r = (T)x;                                                                                            return true;                                                                                      }                                                                                                     static inline T cee_sat_ftoi_##S(double x) {                                                               if (x != x) return 0;                                                                                 if (x < (HIGH) && !(IN_LOW)) return (MIN);                                                            if (!(x < (HIGH))) return (MAX);                                                                      return (T)x;                                                                                      }
CEE_FTOI(int8_t, i8, x > -129.0, 128.0, INT8_MIN, INT8_MAX)
CEE_FTOI(int16_t, i16, x > -32769.0, 32768.0, INT16_MIN, INT16_MAX)
CEE_FTOI(int32_t, i32, x > -2147483649.0, 2147483648.0, INT32_MIN, INT32_MAX)
CEE_FTOI(int64_t, i64, x >= -9223372036854775808.0, 9223372036854775808.0, INT64_MIN, INT64_MAX)
CEE_FTOI(uint8_t, u8, x > -1.0, 256.0, 0u, UINT8_MAX)
CEE_FTOI(uint16_t, u16, x > -1.0, 65536.0, 0u, UINT16_MAX)
CEE_FTOI(uint32_t, u32, x > -1.0, 4294967296.0, 0u, UINT32_MAX)
CEE_FTOI(uint64_t, u64, x > -1.0, 18446744073709551616.0, 0u, UINT64_MAX)

/* Math methods (type-system.md §35.8). These are never a libm call: CosmoOS has no libm, and baseline x86-64 has no
   instruction for floor or ceil (roundsd needs SSE4.1). The transcendental ones, below, are (ADR 0218). */
#if defined(_MSC_VER) && !defined(__clang__)
#include <math.h> /* MSVC's sqrt is in its C runtime, which every program links */
#endif
static inline double cee_sqrt_f64(double x) {
#if defined(__clang__) && defined(__has_builtin)
#if __has_builtin(__builtin_elementwise_sqrt)
    return __builtin_elementwise_sqrt(x); /* the instruction; never sets errno */
#else
    return __builtin_sqrt(x);
#endif
#elif defined(__GNUC__)
    return __builtin_sqrt(x); /* with -fno-math-errno (ceesafec passes it), the instruction alone */
#else
    return sqrt(x);
#endif
}
static inline float cee_sqrt_f32(float x) {
#if defined(__clang__) && defined(__has_builtin)
#if __has_builtin(__builtin_elementwise_sqrt)
    return __builtin_elementwise_sqrt(x);
#else
    return __builtin_sqrtf(x);
#endif
#elif defined(__GNUC__)
    return __builtin_sqrtf(x);
#else
    return sqrtf(x);
#endif
}
static inline double cee_abs_f64(double x) { return cee_f64_from_bits(cee_f64_bits(x) & ~(UINT64_C(1) << 63)); }
static inline float cee_abs_f32(float x) { return cee_f32_from_bits(cee_f32_bits(x) & ~(UINT32_C(1) << 31)); }
/* The magnitude of m with the sign of s. */
static inline double cee_with_sign_f64(double m, double s) {
    return cee_f64_from_bits((cee_f64_bits(m) & ~(UINT64_C(1) << 63)) | (cee_f64_bits(s) & (UINT64_C(1) << 63)));
}
static inline float cee_with_sign_f32(float m, float s) {
    return cee_f32_from_bits((cee_f32_bits(m) & ~(UINT32_C(1) << 31)) | (cee_f32_bits(s) & (UINT32_C(1) << 31)));
}
/* floor and ceil: a value with |x| >= 2^52 (2^23), an infinity or NaN is already integral; any other converts to an
   integer exactly, toward zero, and one step corrects it. A zero result takes x's sign, as IEEE says. */
static inline double cee_floor_f64(double x) {
    if (!(x > -4503599627370496.0 && x < 4503599627370496.0)) return x;
    double t = (double)(int64_t)x;
    if (t > x) t -= 1.0;
    return t == 0.0 ? cee_with_sign_f64(t, x) : t;
}
static inline double cee_ceil_f64(double x) {
    if (!(x > -4503599627370496.0 && x < 4503599627370496.0)) return x;
    double t = (double)(int64_t)x;
    if (t < x) t += 1.0;
    return t == 0.0 ? cee_with_sign_f64(t, x) : t;
}
static inline float cee_floor_f32(float x) {
    if (!(x > -8388608.0f && x < 8388608.0f)) return x;
    float t = (float)(int32_t)x;
    if (t > x) t -= 1.0f;
    return t == 0.0f ? cee_with_sign_f32(t, x) : t;
}
static inline float cee_ceil_f32(float x) {
    if (!(x > -8388608.0f && x < 8388608.0f)) return x;
    float t = (float)(int32_t)x;
    if (t < x) t += 1.0f;
    return t == 0.0f ? cee_with_sign_f32(t, x) : t;
}
/* IEEE 754-2019 minimum and maximum: a NaN if either operand is one, and -0 below +0. */
static inline double cee_min_f64(double a, double b) {
    if (a != a || b != b) return a + b;
    if (a == b) return (cee_f64_bits(a) >> 63) != 0 ? a : b;
    return a < b ? a : b;
}
static inline double cee_max_f64(double a, double b) {
    if (a != a || b != b) return a + b;
    if (a == b) return (cee_f64_bits(a) >> 63) != 0 ? b : a;
    return a > b ? a : b;
}
static inline float cee_min_f32(float a, float b) {
    if (a != a || b != b) return a + b;
    if (a == b) return (cee_f32_bits(a) >> 31) != 0 ? a : b;
    return a < b ? a : b;
}
static inline float cee_max_f32(float a, float b) {
    if (a != a || b != b) return a + b;
    if (a == b) return (cee_f32_bits(a) >> 31) != 0 ? b : a;
    return a > b ? a : b;
}
/* trunc, round (half away from zero) and roundEven (half to even), exact and portable as floor and ceil are (ADR
   0218 §2.3): a value with |x| >= 2^52 (2^23), an infinity or NaN is already integral; otherwise t, x toward zero, is
   exact, and so is d = x - t (|d| < 1, Sterbenz), which decides the step. A zero result takes x's sign. */
static inline double cee_trunc_f64(double x) {
    if (!(x > -4503599627370496.0 && x < 4503599627370496.0)) return x;
    return cee_with_sign_f64((double)(int64_t)x, x);
}
static inline double cee_round_f64(double x) {
    if (!(x > -4503599627370496.0 && x < 4503599627370496.0)) return x;
    double t = (double)(int64_t)x, d = x - t;
    if (d >= 0.5) t += 1.0;
    else if (d <= -0.5) t -= 1.0;
    return cee_with_sign_f64(t, x);
}
static inline double cee_round_even_f64(double x) {
    if (!(x > -4503599627370496.0 && x < 4503599627370496.0)) return x;
    int64_t i = (int64_t)x;
    double t = (double)i, d = x - t;
    bool odd = (i % 2) != 0;
    if (d > 0.5 || (d == 0.5 && odd)) t += 1.0;
    else if (d < -0.5 || (d == -0.5 && odd)) t -= 1.0;
    return cee_with_sign_f64(t, x);
}
static inline float cee_trunc_f32(float x) {
    if (!(x > -8388608.0f && x < 8388608.0f)) return x;
    return cee_with_sign_f32((float)(int32_t)x, x);
}
static inline float cee_round_f32(float x) {
    if (!(x > -8388608.0f && x < 8388608.0f)) return x;
    float t = (float)(int32_t)x, d = x - t;
    if (d >= 0.5f) t += 1.0f;
    else if (d <= -0.5f) t -= 1.0f;
    return cee_with_sign_f32(t, x);
}
static inline float cee_round_even_f32(float x) {
    if (!(x > -8388608.0f && x < 8388608.0f)) return x;
    int32_t i = (int32_t)x;
    float t = (float)i, d = x - t;
    bool odd = (i % 2) != 0;
    if (d > 0.5f || (d == 0.5f && odd)) t += 1.0f;
    else if (d < -0.5f || (d == -0.5f && odd)) t -= 1.0f;
    return cee_with_sign_f32(t, x);
}
static inline double cee_copy_sign_f64(double x, double y) { return cee_with_sign_f64(x, y); }
static inline float cee_copy_sign_f32(float x, float y) { return cee_with_sign_f32(x, y); }
/* The methods that are the C library's math functions (§35.8, ADR 0218), in ceesafe_rt_math.c (hosted only; the
   checker rejects them in the freestanding profile). */
#define CEE_MATH_DECLARE1(NAME)                                                                                    \
    double ceesafe_math_##NAME##_f64(double x);                                                                    \
    float ceesafe_math_##NAME##_f32(float x);
#define CEE_MATH_DECLARE2(NAME)                                                                                    \
    double ceesafe_math_##NAME##_f64(double x, double y);                                                          \
    float ceesafe_math_##NAME##_f32(float x, float y);
CEE_MATH_DECLARE1(exp)
CEE_MATH_DECLARE1(exp2)
CEE_MATH_DECLARE1(expm1)
CEE_MATH_DECLARE1(log)
CEE_MATH_DECLARE1(log2)
CEE_MATH_DECLARE1(log10)
CEE_MATH_DECLARE1(log1p)
CEE_MATH_DECLARE1(sin)
CEE_MATH_DECLARE1(cos)
CEE_MATH_DECLARE1(tan)
CEE_MATH_DECLARE1(asin)
CEE_MATH_DECLARE1(acos)
CEE_MATH_DECLARE1(atan)
CEE_MATH_DECLARE1(sinh)
CEE_MATH_DECLARE1(cosh)
CEE_MATH_DECLARE1(tanh)
CEE_MATH_DECLARE1(asinh)
CEE_MATH_DECLARE1(acosh)
CEE_MATH_DECLARE1(atanh)
CEE_MATH_DECLARE1(cbrt)
CEE_MATH_DECLARE1(logb)
CEE_MATH_DECLARE2(pow)
CEE_MATH_DECLARE2(atan2)
CEE_MATH_DECLARE2(hypot)
CEE_MATH_DECLARE2(remainder)
CEE_MATH_DECLARE2(fmod)
double ceesafe_math_fma_f64(double x, double y, double z);
float ceesafe_math_fma_f32(float x, float y, float z);
double ceesafe_math_scalbn_f64(double x, int32_t n);
float ceesafe_math_scalbn_f32(float x, int32_t n);
#endif /* CEE_FLOATS */

/* ---- Bounds checks (type-system.md §16.3) ------------------------------------------------- */

static inline void cee_check_index(uint64_t index, uint64_t length, const cee_loc *loc) {
    if (index >= length) ceesafe_panic(CEE_PANIC_INDEX, *loc);
}

/* ---- CPU and target queries (type-system.md §29.3) ----------------------------------------- */

/* callerAddress() (ADR 0030): the address an export's wrapper returns to, taken in the wrapper. A macro, since a
 * function would name its own caller instead. */
#if defined(__GNUC__) || defined(__clang__)
#define cee_return_address() ((uint64_t)(uintptr_t)__builtin_return_address(0))
#elif defined(_MSC_VER)
#define cee_return_address() ((uint64_t)(uintptr_t)_ReturnAddress())
#else
#define cee_return_address() ((uint64_t)0)
#endif

/* A hint inside a busy-wait loop: no effect on the program's meaning. */
static inline void cee_spin_hint(void) {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    __builtin_ia32_pause();
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    __asm__ __volatile__("yield");
#endif
}

/* The architecture the generated C is compiled for: one generated file serves every target of its width. */
static inline bool cee_target_is_x86_64(void) {
#if defined(__x86_64__) || defined(_M_X64)
    return true;
#else
    return false;
#endif
}

static inline bool cee_target_is_aarch64(void) {
#if defined(__aarch64__) || defined(_M_ARM64)
    return true;
#else
    return false;
#endif
}

/* The pointer width the generated C is compiled for, 64 or 32 (ADR 0192 §2.5); the file asserts it is the width the
   compiler laid it out for. */
static inline uint32_t cee_target_bits(void) { return (uint32_t)(sizeof(void *) * 8u); }

/* A constant index that its preceding check rejects: hides the constant from -Warray-bounds (c-backend.md §5). */
static inline uint64_t cee_opaque_index(uint64_t index) { return index; }

/* `as` to usize or isize on a 32-bit target, from a type that fits it on a 64-bit one (ADR 0192 §2.4): the value as
   it was, or a panic where it does not fit. */
static inline uint64_t cee_narrow_u(uint64_t value, uint64_t max, const cee_loc *loc) {
    if (value > max) ceesafe_panic(CEE_PANIC_NARROWING, *loc);
    return value;
}
static inline int64_t cee_narrow_i(int64_t value, int64_t min, int64_t max, const cee_loc *loc) {
    if (value < min || value > max) ceesafe_panic(CEE_PANIC_NARROWING, *loc);
    return value;
}

static inline void cee_check_range(uint64_t low, uint64_t high, uint64_t length, const cee_loc *loc) {
    if (low > high || high > length) ceesafe_panic(CEE_PANIC_SLICE, *loc);
}

/* ---- Bulk slice operations (type-system.md §16.5) ------------------------------------------ */

/*
 * Byte copies, moves and fills. The builtins may lower to calls to memcpy, memmove and memset, which every profile provides
 * (profiles.md §4.4); MSVC builds are hosted, so <string.h> is there.
 */
#if defined(__GNUC__) || defined(__clang__)
#define ceesafe_mem_copy __builtin_memcpy
#define ceesafe_mem_move __builtin_memmove
#define ceesafe_mem_set __builtin_memset
#else
#include <string.h>
#define ceesafe_mem_copy memcpy
#define ceesafe_mem_move memmove
#define ceesafe_mem_set memset
#endif

/*
 * p.readUnaligned() and p.writeUnaligned(v) (ADR 0093): a byte copy between the address and a value of type T, so
 * the pointer need not be aligned for T and the access is valid whatever type the bytes were written as. Compilers
 * lower it to one load or store. The value is an element of an array of one, which an expression of T initialises
 * whether T is a scalar or a struct. The address is passed as a char pointer: a sanitizer checks a memcpy argument's
 * alignment by its type.
 */
#define cee_read_unaligned(T, p) (*(T *)ceesafe_mem_copy((T[1]){0}, (const char *)(p), sizeof(T)))
#define cee_write_unaligned(T, p, v) ((void)ceesafe_mem_copy((char *)(p), (T[1]){v}, sizeof(T)))

/* `d.copyFrom(s)`: the lengths must be equal. */
static inline void cee_check_length(uint64_t source, uint64_t destination, const cee_loc *loc) {
    if (source != destination) ceesafe_panic(CEE_PANIC_LENGTH, *loc);
}

/* `count` elements of `size` bytes, possibly overlapping. A slice from raw parts may be null when empty. */
static inline void cee_slice_copy(void *destination, const void *source, uint64_t count, size_t size) {
    if (count != 0u) ceesafe_mem_move(destination, source, (size_t)count * size);
}

/* Whether every byte of an object is zero: `resize`'s fill value, for the zeroed allocation (ADR 0099). */
static inline bool cee_all_zero(const void *object, size_t size) {
    const unsigned char *bytes = (const unsigned char *)object;
    for (size_t i = 0u; i < size; i++) {
        if (bytes[i] != 0u) return false;
    }
    return true;
}

/* `d.fill(v)` for a one-byte element. */
static inline void cee_slice_fill_byte(void *destination, uint8_t value, uint64_t count) {
    if (count != 0u) ceesafe_mem_set(destination, value, (size_t)count);
}

/* ---- String views (type-system.md §22.2) ------------------------------------------------- */

/* `StringView`: UTF-8 bytes, laid out like a `Slice<u8>`. */
typedef struct cee_str { const uint8_t *ptr; cee_usize len; } cee_str;

/* `panic(message)` and a failed `assert` (ADR 0075 §2.8): hosted, "ceesafe panic: <message> at <location>"; in a
   freestanding package, the environment's ceesafe_panic with CEE_PANIC_EXPLICIT (the message is not shown). */
CEE_COLD _Noreturn void ceesafe_panic_text(cee_str message, cee_loc loc);

/* Embedding (ADR 0088 §2.4), hosted: a runtime abort (no CeeSafe location) reported as a panic of `kind` with the
   runtime's message, through the host's panic hook if there is one. */
CEE_COLD _Noreturn void ceesafe_panic_runtime(cee_panic_kind kind, const char *message);

/* Every export and every @callback entry calls ceesafe_entry_check first (ADR 0088 §2.4): on a thread that has
   panicked (its hook called CeeSafe, or a host escaped the hook and called in again) it prints that panic's line and
   aborts instead of running on broken state. Hosted only: the generated code of a freestanding build does not call
   it. Its cost is a relaxed load of one global and an untaken branch: ceesafe_any_panicked is set at the first panic
   of any thread, and only then does ceesafe_entry_panicked, out of line, read the thread's own flag. The thread-local
   load inline would cost more than the call it guards on Mach-O, where it is a call through the variable's TLV
   descriptor (benchmarks/entry_check.py), and clang evaluates it even when a `&&` before it is false. */
#if !defined(CEE_FREESTANDING)
extern uint32_t ceesafe_any_panicked;
CEE_COLD void ceesafe_entry_panicked(void);
static inline void ceesafe_entry_check(void) {
#if defined(_MSC_VER) && !defined(__clang__)
    uint32_t any = *(volatile uint32_t *)&ceesafe_any_panicked; /* not torn: an aligned 32-bit access */
#else
    uint32_t any = __atomic_load_n(&ceesafe_any_panicked, __ATOMIC_RELAXED);
#endif
    if (any != 0u) ceesafe_entry_panicked();
}
/* Isolated tasks (ADR 0175; runtime/core/ceesafe_rt_core.c says what each is). An export or a @callback counts
   itself in and out while an isolation unit exists, so that a trap under C's frames ends the process and is not
   jumped out of. Elsewhere it costs a load of one global, as ceesafe_entry_check's own test does. */
extern uint32_t ceesafe_units_live;
struct ceesafe_panic_info; /* embed.h */
extern void (*ceesafe_panic_isolate)(const struct ceesafe_panic_info *info);
void ceesafe_panic_notify(const struct ceesafe_panic_info *info);
void ceesafe_entry_counted(int32_t by);
int32_t ceesafe_entry_depth(void);
static inline void ceesafe_entry_enter(void) {
    ceesafe_entry_check();
#if defined(_MSC_VER) && !defined(__clang__)
    uint32_t live = *(volatile uint32_t *)&ceesafe_units_live;
#else
    uint32_t live = __atomic_load_n(&ceesafe_units_live, __ATOMIC_RELAXED);
#endif
    if (live != 0u) ceesafe_entry_counted(1);
}
static inline void ceesafe_entry_leave(void) {
#if defined(_MSC_VER) && !defined(__clang__)
    uint32_t live = *(volatile uint32_t *)&ceesafe_units_live;
#else
    uint32_t live = __atomic_load_n(&ceesafe_units_live, __ATOMIC_RELAXED);
#endif
    if (live != 0u) ceesafe_entry_counted(-1);
}
#endif

/* True if `index` is not inside a UTF-8 multi-byte sequence (the end counts as a boundary). */
static inline bool cee_str_boundary(cee_str text, uint64_t index) {
    return index >= text.len || (text.ptr[index] & 0xC0u) != 0x80u;
}

/* `s.appendNumber(n)` (type-system.md §23.2): the decimal text of n, written at the end of buf, which has room for
   the longest (20 bytes: "-9223372036854775808", "18446744073709551615"); the view is of buf. */
#define CEE_DIGITS 20
static inline cee_str cee_format_u64(uint64_t value, uint8_t *buf) {
    uint8_t *p = buf + CEE_DIGITS;
    do {
        *--p = (uint8_t)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    return (cee_str){ .ptr = p, .len = (cee_usize)(buf + CEE_DIGITS - p) };
}
static inline cee_str cee_format_i64(int64_t value, uint8_t *buf) {
    /* The magnitude in unsigned arithmetic, so INT64_MIN negates without overflow. */
    uint64_t magnitude = value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
    cee_str digits = cee_format_u64(magnitude, buf);
    if (value >= 0) return digits;
    buf[CEE_DIGITS - digits.len - 1u] = (uint8_t)'-';
    return (cee_str){ .ptr = buf + CEE_DIGITS - digits.len - 1u, .len = digits.len + 1u };
}

#if defined(CEE_FLOATS)
/* Console.write and String.appendNumber of a float (type-system.md §35.7): the shortest decimal that reads back as the
   same value, laid out as ECMAScript's Number::toString, written into buf (CEE_FLOAT_CHARS bytes); the view is of buf.
   runtime/hosted/ceesafe_rt_float.c, linked only into programs that print floats. */
#define CEE_FLOAT_CHARS 32
cee_str ceesafe_format_f64(double value, uint8_t *buf);
cee_str ceesafe_format_f32(float value, uint8_t *buf);
#endif
/* `Display` of a float (ADR 0350): the §35.7 text of the float with IEEE bits `bits` (`width` 32 or 64) into `out`
   (CEE_FLOAT_CHARS bytes); the count. runtime/hosted/ceesafe_rt_float.c. */
uint32_t ceesafe_float_text(uint64_t bits, uint32_t width, uint8_t *out);

/* The range check of `s[lo..hi]`, then both bounds on character boundaries. */
static inline void cee_check_str_range(cee_str text, uint64_t low, uint64_t high, const cee_loc *loc) {
    cee_check_range(low, high, text.len, loc);
    if (!cee_str_boundary(text, low) || !cee_str_boundary(text, high)) ceesafe_panic(CEE_PANIC_STR_BOUNDARY, *loc);
}

/* The byte order of two texts (ADR 0383): negative, zero or positive, the shorter of two first when one begins the
   other. */
static inline int32_t ceesafe_str_cmp(cee_str a, cee_str b) {
    uint64_t n = a.len < b.len ? a.len : b.len;
    for (uint64_t i = 0; i < n; i++) {
        if (a.ptr[i] != b.ptr[i]) return (uint8_t)a.ptr[i] < (uint8_t)b.ptr[i] ? -1 : 1;
    }
    return a.len < b.len ? -1 : (a.len > b.len ? 1 : 0);
}

static inline bool ceesafe_str_eq(cee_str a, cee_str b) {
    if (a.len != b.len) return false;
    for (uint64_t i = 0; i < a.len; i++) {
        if (a.ptr[i] != b.ptr[i]) return false;
    }
    return true;
}

/* `==` on arrays and slices of integers, bools and fieldless enums (ADR 0072 §2.4): their bytes, which have no
   padding. Not constant-time. */
static inline bool cee_mem_eq(const void *a, const void *b, size_t size) {
    const uint8_t *x = (const uint8_t *)a;
    const uint8_t *y = (const uint8_t *)b;
    for (size_t i = 0; i < size; i++) {
        if (x[i] != y[i]) return false;
    }
    return true;
}

static inline bool cee_slice_eq(const void *a, uint64_t alen, const void *b, uint64_t blen, size_t size) {
    return alen == blen && (alen == 0 || cee_mem_eq(a, b, (size_t)alen * size));
}

/* ---- Platform services (supplied by the profile runtime) -------------------------------- */

void ceesafe_platform_write_stdout(const uint8_t *bytes, size_t length);
void ceesafe_platform_write_stderr(const uint8_t *bytes, size_t length);
_Noreturn void ceesafe_platform_exit(int32_t code);
_Noreturn void ceesafe_platform_abort(void);
/* The exit hook (ADR 0468 §2.4): the address of a `void (void)` function, or 0. ceesafe_run_exit_hook calls it, if
   it is set; the hosted runtime does so before the process ends by ceesafe_platform_exit or ceesafe_platform_abort,
   and before a panic that ends the process prints its line. The open terminal's settings are put back there
   (ceesafe_rt_terminal.c sets it while a terminal is open). The function may run on any thread and more than once,
   and must only do what a signal handler may. The address is read and written with ceesafe_atomic_load_u64 and
   ceesafe_atomic_store_u64 only: a thread may panic while another opens or drops the terminal. */
extern uint64_t ceesafe_exit_hook;
void ceesafe_run_exit_hook(void);
/* Heap memory; NULL on failure. Aligned to CEE_HEAP_ALIGN, max(16, alignof(max_align_t)): max_align_t is aligned to 8
   on macOS arm64 and under MSVC, and the runtime lays out 16-aligned task frames and slots in these blocks (ADR 0088
   §1.9, §2.5). Hosted, they come from the host's allocator when ceesafe_init installed one, else from the C library. */
void *ceesafe_platform_alloc(size_t size);
/* The same, with every byte zero (a C library's calloc can skip zeroing memory that already is). */
void *ceesafe_platform_alloc_zeroed(size_t size);
/* The bytes the platform heap holds for a block from ceesafe_platform_alloc, as its C library sizes it (ADR 0170), and
   whether it can say: not under a host's allocator hook, nor where the C library has no such function. */
size_t ceesafe_platform_block_size(void *p);
bool ceesafe_platform_block_sizes(void);
/* Allocation budgets (ADR 0170; lib/std's Budget; runtime/core/ceesafe_rt_core.c). Hosted only. ceesafe_budget_enter
   makes a budget of `limit` bytes inside the thread's current one and makes it current: its record, or NULL (no
   memory, or the platform cannot size a block). ceesafe_budget_leave ends it: the one before is current again.
   While a budget is current, an allocation of the system allocator that would take what the budget, or one it is
   inside, holds over its limit fails as if the system had no memory; a free takes the block's size off, never below
   zero. ceesafe_budget_held and ceesafe_budget_limit are the current budget's, -1 for none. The executor keeps a task's
   budget: ceesafe_budget_retain when the task is made (its maker's), ceesafe_budget_swap around each resume,
   ceesafe_budget_release when it ends. */
void *ceesafe_budget_enter(uint64_t limit);
void ceesafe_budget_leave(void *budget);
void *ceesafe_budget_make(uint64_t limit);
uint64_t ceesafe_budget_held_of(void *budget);
void ceesafe_budget_note(void *budget, uint64_t bytes); /* ADR 0290 */
/* A task block of an isolated unit that crashed (ADR 0175 amendment 2): what it reaches at the end, in a run that
   counts allocations, is reported as `isolated leaked`. Nothing in a run that does not count. */
void ceesafe_alloc_dead_root(const void *block);
int64_t ceesafe_budget_held(void);
int64_t ceesafe_budget_limit(void);
void *ceesafe_budget_retain(void);
void *ceesafe_budget_swap(void *next);
void ceesafe_budget_release(void *budget);
/* Resizes a block from ceesafe_platform_alloc, keeping its first bytes; NULL with the block unchanged on failure. */
void *ceesafe_platform_realloc(void *p, size_t size);
void ceesafe_platform_free(void *p);
/* A configuration number from the environment; 0 if absent or not a number (hosted test builds). */
uint64_t ceesafe_platform_config(const char *name);
/* ADR 0307: glibc's heap thresholds for a program's own main (nothing elsewhere, or when the environment sets them). */
void ceesafe_platform_heap_tune(void);
/* Set (relaxed) by the platform's allocation functions at their first success: ceesafe_init's CEESAFE_INIT_LATE
   (ADR 0088 §2.2). */
extern uint32_t ceesafe_rt_allocated;

/* ---- Heap (type-system.md §18; runtime/core/ceesafe_rt_core.c) ------------------------------ */

/* Allocator types, as passed by generated code. */
#define CEE_ALLOC_SYSTEM 0u
#define CEE_ALLOC_FAILING 1u
/* SecretHeap (ADR 0197 §2.3): the platform heap, with every block wiped (ceesafe_wipe) before it is freed, and growth
   by allocating, copying, wiping and freeing, never realloc. Each block has a CEE_HEAP_ALIGN header that holds its
   size. Never on the inline fast path below, never handed to C. */
#define CEE_ALLOC_SECRET 4u
/* CEE_ALLOC_FOREIGN (2u, for C code: ADR 0060), CEE_ALLOC_FOREIGN_INIT (3u, a C library's one-time initialisation:
   ADR 0061) and the three calls are declared in ceesafe/foreign.h, which a package's C files include on their own. */
#include "foreign.h" /* beside this header, whatever the include path */
#include "embed.h"   /* ceesafe_init and ceesafe_shutdown (ADR 0088), which the generated `main` calls */
#if !defined(CEESAFE_EMBED_FREESTANDING)
/* ceesafe_init for the generated `main` alone, outside embed.h: counting starts even when the runtime has already
   allocated (a C constructor through CeeSafe), as it did before ceesafe_init (0.27.0), instead of LATE. A host has
   no way to ask for this: ceesafe_init masks config.flags' reserved bits off. */
int32_t ceesafe_rt_init_main(const ceesafe_config *config);
/* 1 while allocations are counted: the generated `main` then destroys the statics that need drop before
   ceesafe_shutdown (ADR 0211 §2.5). */
uint32_t ceesafe_rt_alloc_counted(void);
/* The generated `main` of a windowed build calls this first (ADR 0151, type-system.md §26.3): on Windows each standard
   stream without a handle is opened on the parent's console, when attaching to it succeeds, or on NUL; a stream with
   a handle (redirected, a pipe) is kept. On iOS it runs the application (ceesafe_window_app_start, ADR 0154).
   Elsewhere it does nothing. It never fails. */
void ceesafe_rt_windowed(void);
/* iOS (ADR 0154): runs UIApplicationMain, whose launched application calls `main` again; the window runtime defines it,
   and the hosted runtime's weak default, for a program without windows, does nothing. */
void ceesafe_window_app_start(void);
/* Installs the host's allocator hook in the platform functions (NULL: the C library's again), from ceesafe_init only,
   before it publishes STARTED (ADR 0088 §2.5). */
void ceesafe_platform_use_allocator(const ceesafe_allocator *allocator);
#endif

/*
 * Allocation for Box and every later heap type. Every attempt is counted, and the attempt numbered
 * CEESAFE_FAIL_ALLOC_AT (1-based, all allocators) fails: the fault-injection hook for the M3 sweep.
 */
/* ceesafe_alloc(size_t size, uint32_t allocator): in ceesafe/foreign.h. */
/* ceesafe_alloc with every byte zero: for a box whose value is all zero bytes, such as `[0u8; N]`. Counted and
   fault-injected like ceesafe_alloc, freed with ceesafe_free. */
void *ceesafe_alloc_zeroed(size_t size, uint32_t allocator);
/* ceesafe_realloc (one attempt, the block unchanged and still live on failure) and ceesafe_free: in
   ceesafe/foreign.h. */
#if !defined(CEE_FREESTANDING) && !defined(CEESAFE_EMBED_FREESTANDING)
/*
 * The system allocator's fast path (ADR 0101). Hosted only: a freestanding build has no C library, and its generated
 * C sees CEESAFE_EMBED_FREESTANDING (from its embed.h, included above), its runtime files CEE_FREESTANDING. ceesafe_alloc_watched is zero when an allocation is the C library's
 * and nothing watches it: the runtime neither counts nor fails allocations (CEE_ALLOC_WATCH_COUNTED clear), and the
 * platform functions are the C library's with their first block noted (CEE_ALLOC_WATCH_PLATFORM clear). Then
 * ceesafe_alloc and ceesafe_free of CEE_ALLOC_SYSTEM are malloc and free, inline: one relaxed load and an untaken
 * branch beside the call. Otherwise, and for every other allocator, the functions in ceesafe_rt_core.c, which do
 * exactly what they did. The word starts watched, and is changed only by ceesafe_alloc_watch.
 *
 * The names are macros from here on, for the generated code and the rest of the runtime; ceesafe_rt_core.c, which
 * defines the functions, removes them. A package's C files see ceesafe/foreign.h alone and call the functions.
 */
#include <stdlib.h>
#define CEE_ALLOC_WATCH_COUNTED 1u
#define CEE_ALLOC_WATCH_PLATFORM 2u
#define CEE_ALLOC_WATCH_BUDGET 4u /* an allocation budget is live somewhere in the process (ADR 0170) */
extern uint32_t ceesafe_alloc_watched;
void ceesafe_alloc_watch(uint32_t bit, bool on);

static inline bool cee_alloc_unwatched(void) {
#if defined(_MSC_VER) && !defined(__clang__)
    return *(volatile const uint32_t *)&ceesafe_alloc_watched == 0u;
#else
    return __builtin_expect(__atomic_load_n(&ceesafe_alloc_watched, __ATOMIC_RELAXED) == 0u, 1);
#endif
}

static inline void *cee_alloc_inline(size_t size, uint32_t allocator) {
    if (allocator == CEE_ALLOC_SYSTEM && cee_alloc_unwatched()) {
        return malloc(size == 0u ? 1u : size);
    }
    return ceesafe_alloc(size, allocator);
}

static inline void cee_free_inline(void *p, uint32_t allocator) {
    if (allocator == CEE_ALLOC_SYSTEM && cee_alloc_unwatched()) {
        free(p);
        return;
    }
    ceesafe_free(p, allocator);
}

/* Only CEE_ALLOC_SYSTEM is inline: CEE_ALLOC_SECRET's blocks (ADR 0197 §2.3) always go through ceesafe_rt_core.c. */
#define ceesafe_alloc(size, allocator) cee_alloc_inline(size, allocator)
#define ceesafe_free(p, allocator) cee_free_inline(p, allocator)
#endif

/* A vector's block changes sides (Vector.intoForeign, Vector.fromForeign; ADR 0090 §2.3): the report's `live` loses
   or gains it, and its last line counts both. Not allocation attempts. */
void ceesafe_alloc_given(void);
void ceesafe_alloc_taken(void);
/* FailingAllocator.failAfter(n) / FailingAllocator.reset(). */
void ceesafe_fail_after(uint64_t n);
void ceesafe_fail_reset(void);
/* `ceesafec test`'s harness (ADR 0049): turns the allocation report and the cancellation report on, and sets the
   allocation that fails and the suspension that cancels (0: none), overriding CEESAFE_FAIL_ALLOC_AT and
   CEESAFE_CANCEL_AT. ceesafe_thread_watchdog ends the process with status 124 after `ms` (0: never). */
void ceesafe_test_begin(uint64_t fail_alloc_at, uint64_t cancel_at);
extern uint64_t ceesafe_test_cancel_at;
extern bool ceesafe_test_reports;
void ceesafe_thread_watchdog(uint64_t ms);

/* ---- Process signals (ADR 0125; type-system.md §26.15; runtime/hosted/ceesafe_rt_async.c, with the channels) ----
 * ceesafe_signal_subscribe starts the process's one subscription: until ceesafe_signal_unsubscribe, a request to end
 * the process (SIGINT, SIGTERM; Windows' console control events) is sent into `channel`, a ceesafe_chan of u32 the
 * runtime takes a count of, as 1 (interrupt) or 2 (terminate), and dropped if the channel is full. 0, or a negated
 * errno: EEXIST while a subscription lasts, EOPNOTSUPP where there are no signals. Unsubscribing restores what the
 * signals did before; it names the subscription's channel, and does nothing for any other (there is no subscription,
 * or the value is a parent's, in a process made by fork(), which starts with none). Both may be called from any
 * thread. */
int64_t ceesafe_signal_subscribe(void *channel);
void ceesafe_signal_unsubscribe(void *channel);

/* ---- The terminal a program runs in (ADR 0468; type-system.md §26.35; runtime/hosted/ceesafe_rt_terminal.c) ------
 * ceesafe_terminal_open keeps the settings of standard input's terminal and makes it raw (no echo, no line, no
 * signals from keys, nothing done to what is written; on Windows the console's modes, with keys as escape
 * sequences). Until ceesafe_terminal_close a thread of the runtime sends into `channel`, a ceesafe_chan of u32 the
 * runtime takes a count of: each byte typed as its value, 0x100 when the terminal was given a size, 0x101 at the end
 * of its input. It waits for room: no value is dropped. One 0x100 stands for every change since the last
 * ceesafe_terminal_resize_taken, which lib/std calls when it takes one. 0, or a negated errno: EEXIST while a terminal
 * is open, EOPNOTSUPP when standard input is no terminal. Closing puts the settings back, closes the channel, ends the
 * thread and gives the count back; it does nothing if `channel` is not the open terminal's. */
int64_t ceesafe_terminal_open(void *channel);
void ceesafe_terminal_close(void *channel);
void ceesafe_terminal_resize_taken(void);

/* ---- A child in a terminal of its own (ADR 0470; type-system.md §26.36; lib/std's ChildTerminal) -----------------
 * ceesafe_host_terminal_start (ceesafe_rt_io.c, with the other children) makes a terminal of `columns` by `rows`
 * cells (each from 1 to 32767) and starts argv[0], found on PATH as ceesafe_host_child_start finds it, with the
 * terminal as its three streams and the environment of `changes`. POSIX: a pseudo-terminal, and the child leads a
 * session of its own whose controlling terminal it is (fork, setsid, TIOCSCTTY, execve; its signals are the
 * defaults, and it has no other descriptor of this process). Windows: a pseudo console (CreatePseudoConsole, Windows
 * 10 1809 and later). The child's process id, with `*handle` what ceesafe_host_child_poll, _wait and _forget take,
 * and the terminal's other end in `ends[0..4]`; or a negated errno: what exec failed with, EOPNOTSUPP where there
 * are no such terminals (Android, iOS, CosmoOS, a Windows before 1809).
 * ceesafe_terminal_child_open (ceesafe_rt_terminal.c) takes the ends, which are its own from then on, also when it
 * fails: a thread of the runtime reads what the child prints and sends it into `channel`, a ceesafe_chan of u64 the
 * runtime takes a count of. A word holds one to seven bytes, their count in its top byte and the first in its lowest;
 * the word 0xFF << 56 says that the terminal has ended (POSIX: every process that had it has closed it; Windows: the
 * child has ended, and the console was closed for it). The thread waits for room: nothing is dropped. `*terminal` is
 * what the other calls take.
 * _write gives bytes to the terminal as typed ones: how many it took (it waits while the terminal's input is full),
 * or a negated errno. _resize gives the terminal a size. _signal hangs up (`kill_it` 0: SIGHUP; Windows closes the
 * console, which ends what is attached to it) or kills (SIGKILL; TerminateProcess) the child's process group and the
 * group in front; `child` is the child's handle, or 0 once its exit was seen, when only the group in front is told.
 * _notify has `tag` sent to `notices`, a ceesafe_chan of u64 the runtime takes a count of: once now, then whenever
 * words are sent after _idle was called, and when the terminal has ended. lib/std calls _idle when it finds the
 * channel empty. _close hangs up as _signal does, closes the terminal and the channel, ends the thread and gives the
 * counts back. */
int64_t ceesafe_host_terminal_start(void const *arguments, uint64_t count, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint32_t columns, uint32_t rows, uint64_t *handle, uint64_t *ends);
int64_t ceesafe_terminal_child_open(const uint64_t *ends, void *channel, uint64_t *terminal);
int64_t ceesafe_terminal_child_write(uint64_t terminal, uint8_t const *bytes, uint64_t length);
int64_t ceesafe_terminal_child_resize(uint64_t terminal, uint32_t columns, uint32_t rows);
int64_t ceesafe_terminal_child_signal(uint64_t terminal, uint64_t child, uint32_t kill_it);
void ceesafe_terminal_child_notify(uint64_t terminal, void *notices, uint64_t tag);
void ceesafe_terminal_child_idle(uint64_t terminal);
void ceesafe_terminal_child_close(uint64_t terminal, uint64_t child);

/* ---- Threads and mutexes (type-system.md §38; runtime/hosted/ceesafe_rt_thread.c), and atomics (here) ---------- */

typedef struct cee_thread cee_thread;
/* Starts a thread running body(arg); NULL if it or its record could not be made. */
cee_thread *ceesafe_thread_start(void *(*body)(void *), void *arg);
/* Waits for the thread to end, then frees its record. */
void ceesafe_thread_join(cee_thread *t);
/* A service thread (type-system.md §38.2, ADR 0182): starts body(arg) named `name` (the first 15 bytes, where the
   platform names threads) and never joins it; the thread frees its own record. 0 if it could not be started. */
int ceesafe_thread_service(void *(*body)(void *), void *arg, const uint8_t *name, uint64_t length);
/* ADR 0222 §2.3: whether the thread's body has returned (a sequentially consistent load of the flag its entry sets
   after the body), so a join after a true answer does not wait. It never waits. */
bool ceesafe_thread_finished(cee_thread *t);
/* ADR 0222 §2.1: the calling thread waits at least `ms` milliseconds; 0 returns at once. */
void ceesafe_thread_sleep(uint64_t ms);
/* ADR 0237: how many CPUs this process may run on, at least 1. It never waits. */
uint32_t ceesafe_thread_cpu_count(void);
/* A platform mutex in allocated memory, or NULL. */
void *ceesafe_mutex_create(void);
void ceesafe_mutex_lock(void *m);
/* True if the lock was free and is now held; never waits (ADR 0112). */
bool ceesafe_mutex_try_lock(void *m);
void ceesafe_mutex_unlock(void *m);
void ceesafe_mutex_destroy(void *m);
/* The lock a OnceLock's initialiser runs under (ADR 0096): one for the process, not allocated, and recursive, so an
 * initialiser may fill another OnceLock. */
void ceesafe_mutex_once_lock(void);
void ceesafe_mutex_once_unlock(void);
/* ---- Atomics (§38.3): sequentially consistent, and with an ordering (ADR 0021); compare-exchange returns the
 * previous value. Static inline (ADR 0026), so an operation is its instructions where the compiler inlines it, and
 * a freestanding build needs no runtime for them. An ordering is lib/core's code: 0 relaxed, 1 acquire, 2 release, 3 acquire-release, 4 sequentially
 * consistent. lib/core passes a load only 0, 1 or 4 and a store only 0, 2 or 4, so no ordering C11 leaves undefined
 * reaches a builtin. --------------------------------------------------------------------------------------------- */

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
static inline uint64_t ceesafe_atomic_load_u64(uint64_t *p) { return (uint64_t)_InterlockedCompareExchange64((volatile __int64 *)p, 0, 0); }
static inline void ceesafe_atomic_store_u64(uint64_t *p, uint64_t v) { (void)_InterlockedExchange64((volatile __int64 *)p, (__int64)v); }
static inline uint64_t ceesafe_atomic_swap_u64(uint64_t *p, uint64_t v) { return (uint64_t)_InterlockedExchange64((volatile __int64 *)p, (__int64)v); }
static inline uint64_t ceesafe_atomic_cas_u64(uint64_t *p, uint64_t expected, uint64_t desired) {
    return (uint64_t)_InterlockedCompareExchange64((volatile __int64 *)p, (__int64)desired, (__int64)expected);
}
static inline uint64_t ceesafe_atomic_add_u64(uint64_t *p, uint64_t v) { return (uint64_t)_InterlockedExchangeAdd64((volatile __int64 *)p, (__int64)v); }
static inline uint32_t ceesafe_atomic_load_u32(uint32_t *p) { return (uint32_t)_InterlockedCompareExchange((volatile long *)p, 0, 0); }
static inline void ceesafe_atomic_store_u32(uint32_t *p, uint32_t v) { (void)_InterlockedExchange((volatile long *)p, (long)v); }
static inline uint32_t ceesafe_atomic_swap_u32(uint32_t *p, uint32_t v) { return (uint32_t)_InterlockedExchange((volatile long *)p, (long)v); }
static inline uint32_t ceesafe_atomic_cas_u32(uint32_t *p, uint32_t expected, uint32_t desired) {
    return (uint32_t)_InterlockedCompareExchange((volatile long *)p, (long)desired, (long)expected);
}
static inline uint32_t ceesafe_atomic_add_u32(uint32_t *p, uint32_t v) { return (uint32_t)_InterlockedExchangeAdd((volatile long *)p, (long)v); }
/* fetchOr and fetchAnd (ADR 0041). */
static inline uint64_t ceesafe_atomic_or_u64(uint64_t *p, uint64_t v) { return (uint64_t)_InterlockedOr64((volatile __int64 *)p, (__int64)v); }
static inline uint64_t ceesafe_atomic_and_u64(uint64_t *p, uint64_t v) { return (uint64_t)_InterlockedAnd64((volatile __int64 *)p, (__int64)v); }
static inline uint32_t ceesafe_atomic_or_u32(uint32_t *p, uint32_t v) { return (uint32_t)_InterlockedOr((volatile long *)p, (long)v); }
static inline uint32_t ceesafe_atomic_and_u32(uint32_t *p, uint32_t v) { return (uint32_t)_InterlockedAnd((volatile long *)p, (long)v); }
/* Every _Interlocked intrinsic is a full barrier: a correct, stronger, implementation of each ordering. */
static inline uint64_t ceesafe_atomic_load_ord_u64(uint64_t *p, int32_t o) { (void)o; return ceesafe_atomic_load_u64(p); }
static inline void ceesafe_atomic_store_ord_u64(uint64_t *p, uint64_t v, int32_t o) { (void)o; ceesafe_atomic_store_u64(p, v); }
static inline uint64_t ceesafe_atomic_swap_ord_u64(uint64_t *p, uint64_t v, int32_t o) { (void)o; return ceesafe_atomic_swap_u64(p, v); }
static inline uint64_t ceesafe_atomic_cas_ord_u64(uint64_t *p, uint64_t e, uint64_t d, int32_t o) { (void)o; return ceesafe_atomic_cas_u64(p, e, d); }
static inline uint64_t ceesafe_atomic_add_ord_u64(uint64_t *p, uint64_t v, int32_t o) { (void)o; return ceesafe_atomic_add_u64(p, v); }
static inline uint32_t ceesafe_atomic_load_ord_u32(uint32_t *p, int32_t o) { (void)o; return ceesafe_atomic_load_u32(p); }
static inline void ceesafe_atomic_store_ord_u32(uint32_t *p, uint32_t v, int32_t o) { (void)o; ceesafe_atomic_store_u32(p, v); }
static inline uint32_t ceesafe_atomic_swap_ord_u32(uint32_t *p, uint32_t v, int32_t o) { (void)o; return ceesafe_atomic_swap_u32(p, v); }
static inline uint32_t ceesafe_atomic_cas_ord_u32(uint32_t *p, uint32_t e, uint32_t d, int32_t o) { (void)o; return ceesafe_atomic_cas_u32(p, e, d); }
static inline uint32_t ceesafe_atomic_add_ord_u32(uint32_t *p, uint32_t v, int32_t o) { (void)o; return ceesafe_atomic_add_u32(p, v); }
static inline uint64_t ceesafe_atomic_or_ord_u64(uint64_t *p, uint64_t v, int32_t o) { (void)o; return ceesafe_atomic_or_u64(p, v); }
static inline uint64_t ceesafe_atomic_and_ord_u64(uint64_t *p, uint64_t v, int32_t o) { (void)o; return ceesafe_atomic_and_u64(p, v); }
static inline uint32_t ceesafe_atomic_or_ord_u32(uint32_t *p, uint32_t v, int32_t o) { (void)o; return ceesafe_atomic_or_u32(p, v); }
static inline uint32_t ceesafe_atomic_and_ord_u32(uint32_t *p, uint32_t v, int32_t o) { (void)o; return ceesafe_atomic_and_u32(p, v); }
/* AtomicU8, for a byte member C reads and writes atomically (ADR 0080 §3.5). */
static inline uint8_t ceesafe_atomic_load_u8(uint8_t *p) { return (uint8_t)_InterlockedCompareExchange8((volatile char *)p, 0, 0); }
static inline void ceesafe_atomic_store_u8(uint8_t *p, uint8_t v) { (void)_InterlockedExchange8((volatile char *)p, (char)v); }
static inline uint8_t ceesafe_atomic_swap_u8(uint8_t *p, uint8_t v) { return (uint8_t)_InterlockedExchange8((volatile char *)p, (char)v); }
static inline uint8_t ceesafe_atomic_cas_u8(uint8_t *p, uint8_t expected, uint8_t desired) {
    return (uint8_t)_InterlockedCompareExchange8((volatile char *)p, (char)desired, (char)expected);
}
static inline uint8_t ceesafe_atomic_load_ord_u8(uint8_t *p, int32_t o) { (void)o; return ceesafe_atomic_load_u8(p); }
static inline void ceesafe_atomic_store_ord_u8(uint8_t *p, uint8_t v, int32_t o) { (void)o; ceesafe_atomic_store_u8(p, v); }
#else
static inline uint64_t ceesafe_atomic_load_u64(uint64_t *p) { return __atomic_load_n(p, __ATOMIC_SEQ_CST); }
static inline void ceesafe_atomic_store_u64(uint64_t *p, uint64_t v) { __atomic_store_n(p, v, __ATOMIC_SEQ_CST); }
static inline uint64_t ceesafe_atomic_swap_u64(uint64_t *p, uint64_t v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline uint64_t ceesafe_atomic_cas_u64(uint64_t *p, uint64_t expected, uint64_t desired) {
    (void)__atomic_compare_exchange_n(p, &expected, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected; /* the previous value: equal to the argument exactly when the exchange happened */
}
static inline uint64_t ceesafe_atomic_add_u64(uint64_t *p, uint64_t v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
static inline uint32_t ceesafe_atomic_load_u32(uint32_t *p) { return __atomic_load_n(p, __ATOMIC_SEQ_CST); }
static inline void ceesafe_atomic_store_u32(uint32_t *p, uint32_t v) { __atomic_store_n(p, v, __ATOMIC_SEQ_CST); }
static inline uint32_t ceesafe_atomic_swap_u32(uint32_t *p, uint32_t v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline uint32_t ceesafe_atomic_cas_u32(uint32_t *p, uint32_t expected, uint32_t desired) {
    (void)__atomic_compare_exchange_n(p, &expected, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
static inline uint32_t ceesafe_atomic_add_u32(uint32_t *p, uint32_t v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
/* AtomicU8, for a byte member C reads and writes atomically (ADR 0080 §3.5). */
static inline uint8_t ceesafe_atomic_load_u8(uint8_t *p) { return __atomic_load_n(p, __ATOMIC_SEQ_CST); }
static inline void ceesafe_atomic_store_u8(uint8_t *p, uint8_t v) { __atomic_store_n(p, v, __ATOMIC_SEQ_CST); }
static inline uint8_t ceesafe_atomic_swap_u8(uint8_t *p, uint8_t v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline uint8_t ceesafe_atomic_cas_u8(uint8_t *p, uint8_t expected, uint8_t desired) {
    (void)__atomic_compare_exchange_n(p, &expected, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
/* fetchOr and fetchAnd (ADR 0041). */
static inline uint64_t ceesafe_atomic_or_u64(uint64_t *p, uint64_t v) { return __atomic_fetch_or(p, v, __ATOMIC_SEQ_CST); }
static inline uint64_t ceesafe_atomic_and_u64(uint64_t *p, uint64_t v) { return __atomic_fetch_and(p, v, __ATOMIC_SEQ_CST); }
static inline uint32_t ceesafe_atomic_or_u32(uint32_t *p, uint32_t v) { return __atomic_fetch_or(p, v, __ATOMIC_SEQ_CST); }
static inline uint32_t ceesafe_atomic_and_u32(uint32_t *p, uint32_t v) { return __atomic_fetch_and(p, v, __ATOMIC_SEQ_CST); }

/* A builtin's ordering must be a constant for the compiler to choose its instructions (a variable one is treated as
 * sequentially consistent), so each entry point switches. A compare-exchange fails with the ordering C11 allows for
 * its success ordering: acquire for acquire-release, relaxed for release. */
#define CEE_LOAD_ORD(T, W)                                                                                            \
    static inline T ceesafe_atomic_load_ord_##W(T *p, int32_t o) {                                                                    \
        switch (o) {                                                                                                 \
        case 0: return __atomic_load_n(p, __ATOMIC_RELAXED);                                                         \
        case 1: return __atomic_load_n(p, __ATOMIC_ACQUIRE);                                                         \
        default: return __atomic_load_n(p, __ATOMIC_SEQ_CST);                                                        \
        }                                                                                                            \
    }
#define CEE_STORE_ORD(T, W)                                                                                           \
    static inline void ceesafe_atomic_store_ord_##W(T *p, T v, int32_t o) {                                                           \
        switch (o) {                                                                                                 \
        case 0: __atomic_store_n(p, v, __ATOMIC_RELAXED); break;                                                     \
        case 2: __atomic_store_n(p, v, __ATOMIC_RELEASE); break;                                                     \
        default: __atomic_store_n(p, v, __ATOMIC_SEQ_CST); break;                                                    \
        }                                                                                                            \
    }
#define CEE_RMW_ORD(T, W, NAME, CALL)                                                                                 \
    static inline T ceesafe_atomic_##NAME##_ord_##W(T *p, T v, int32_t o) {                                                           \
        switch (o) {                                                                                                 \
        case 0: return CALL(p, v, __ATOMIC_RELAXED);                                                                 \
        case 1: return CALL(p, v, __ATOMIC_ACQUIRE);                                                                 \
        case 2: return CALL(p, v, __ATOMIC_RELEASE);                                                                 \
        case 3: return CALL(p, v, __ATOMIC_ACQ_REL);                                                                 \
        default: return CALL(p, v, __ATOMIC_SEQ_CST);                                                                \
        }                                                                                                            \
    }
#define CEE_CAS_ORD(T, W)                                                                                             \
    static inline T ceesafe_atomic_cas_ord_##W(T *p, T e, T d, int32_t o) {                                                           \
        switch (o) {                                                                                                 \
        case 0: (void)__atomic_compare_exchange_n(p, &e, d, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED); break;       \
        case 1: (void)__atomic_compare_exchange_n(p, &e, d, false, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE); break;       \
        case 2: (void)__atomic_compare_exchange_n(p, &e, d, false, __ATOMIC_RELEASE, __ATOMIC_RELAXED); break;       \
        case 3: (void)__atomic_compare_exchange_n(p, &e, d, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); break;       \
        default: (void)__atomic_compare_exchange_n(p, &e, d, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); break;      \
        }                                                                                                            \
        return e;                                                                                                    \
    }
CEE_LOAD_ORD(uint64_t, u64)
CEE_STORE_ORD(uint64_t, u64)
CEE_RMW_ORD(uint64_t, u64, swap, __atomic_exchange_n)
CEE_RMW_ORD(uint64_t, u64, add, __atomic_fetch_add)
CEE_RMW_ORD(uint64_t, u64, or, __atomic_fetch_or)
CEE_RMW_ORD(uint64_t, u64, and, __atomic_fetch_and)
CEE_CAS_ORD(uint64_t, u64)
CEE_LOAD_ORD(uint32_t, u32)
CEE_STORE_ORD(uint32_t, u32)
CEE_RMW_ORD(uint32_t, u32, swap, __atomic_exchange_n)
CEE_RMW_ORD(uint32_t, u32, add, __atomic_fetch_add)
CEE_RMW_ORD(uint32_t, u32, or, __atomic_fetch_or)
CEE_RMW_ORD(uint32_t, u32, and, __atomic_fetch_and)
CEE_CAS_ORD(uint32_t, u32)
CEE_LOAD_ORD(uint8_t, u8)
CEE_STORE_ORD(uint8_t, u8)
#undef CEE_LOAD_ORD
#undef CEE_STORE_ORD
#undef CEE_RMW_ORD
#undef CEE_CAS_ORD
#endif

/* ---- Vectors and strings (type-system.md §23; runtime/core/ceesafe_rt_core.c) ---------------- */

/*
 * The buffer address of every empty vector: valid and aligned for any element type (elements are
 * at most max_align_t-aligned, asserted by the generated helpers), and never dereferenced.
 */
extern cee_max_align_t ceesafe_vec_empty;

/*
 * Room for `extra` more elements of `size` bytes after the `len` in use. Returns the buffer to use:
 * `ptr` itself if it has room; otherwise a new one (capacity doubled, at least 4 and at least
 * len + extra) holding the old bytes, after the old one (if any) is freed, with *cap updated.
 * NULL, with nothing changed, if the size overflows or the allocation fails.
 */
void *ceesafe_vec_grow(void *ptr, uint64_t len, cee_usize *cap, uint64_t extra, uint64_t size, uint32_t allocator);
void *ceesafe_vec_zeroed(cee_usize *cap, uint64_t count, uint64_t size, uint32_t allocator);

/* ---- Stable vectors and slot maps (type-system.md §24) ------------------------------------ */

/* A StableVector's 32 chunks hold 8, 16, 32, ... elements: element i is in chunk log2(i + 8) - 3. */
#define CEE_SVEC_CHUNKS 32u

/* Leading zero bits of a nonzero value: the builtin where GCC or clang has it, else a loop (MSVC, c-backend.md §1.1). */
static inline unsigned cee_clz64(uint64_t x) {
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned)__builtin_clzll(x);
#else
    unsigned n = 0;
    while ((x & ((uint64_t)1 << 63)) == 0) {
        x <<= 1;
        n++;
    }
    return n;
#endif
}

/* The address of element `i` (i < length) of a stable vector with elements of `size` bytes. */
static inline void *ceesafe_svec_at(void *const *chunks, uint64_t i, uint64_t size) {
    uint64_t j = i + 8u;
    unsigned k = 60u - cee_clz64(j);
    return (uint8_t *)chunks[k] + (j - ((uint64_t)8u << k)) * size;
}

/* The slot for element `len`, allocating its chunk if it is the chunk's first; NULL if full or out of memory. */
void *ceesafe_svec_slot(void **chunks, uint64_t len, uint64_t size, uint32_t allocator);

/* Destroys nothing: frees every chunk of a stable vector. */
void ceesafe_svec_free(void **chunks, uint32_t allocator);

/* `Handle<T>`: a slot index and the generation it was given (odd: a live value). */
typedef struct cee_handle { uint32_t index; uint32_t gen; } cee_handle;

static inline bool ceesafe_handle_eq(cee_handle a, cee_handle b) { return a.index == b.index && a.gen == b.gen; }
/* ---- Arena (type-system.md §19.2; runtime/core/ceesafe_rt_core.c) ---------------------------- */

/*
 * A bump allocator over a list of chunks from a free-standing allocator. Layout fixed by CeeSafe's
 * TypeTable (five 8-byte fields: 40 bytes, alignment 8 on LP64).
 */
typedef struct cee_arena {
    void *chunks;         /* most recent chunk; each chunk starts with the previous chunk's address */
    uint8_t *cur;         /* next free byte in the current chunk */
    uint8_t *end;         /* end of the current chunk */
    uint64_t chunk_size;  /* bytes per chunk (larger allocations get their own) */
    uint64_t allocator;   /* CEE_ALLOC_* */
} cee_arena;
#if UINTPTR_MAX == UINT64_MAX
_Static_assert(sizeof(cee_arena) == 40 && _Alignof(cee_arena) == 8, "ceesafe/rt.h: cee_arena layout");
#endif

cee_arena ceesafe_arena_create(uint32_t allocator, uint64_t chunk_size);
/* `size` bytes aligned to `align` (a power of two ≤ 16); NULL if no chunk can be obtained. */
void *ceesafe_arena_alloc(cee_arena *a, uint64_t size, uint64_t align);
/* Releases every chunk; the arena stays usable. Drop = reset. */
void ceesafe_arena_reset(cee_arena *a);
void ceesafe_arena_drop(cee_arena *a);

/* ---- Fixed-buffer allocator and scratch frames (type-system.md §19.4-19.5) ---------------- */

/* Allocation from caller-provided bytes; nothing is freed. 24 bytes on LP64. */
typedef struct cee_fba {
    uint8_t *base;
    uint64_t capacity;
    uint64_t used;
} cee_fba;

/*
 * A scratch frame: the scratch stack's state when the frame was entered, which its drop restores.
 * The scratch stack itself (runtime-owned heap chunks) is per thread (type-system.md §19.5). 32 bytes.
 */
typedef struct cee_scratch {
    void *chunk;
    uint8_t *cur;
    uint8_t *end;
    uint64_t depth;
} cee_scratch;
#if UINTPTR_MAX == UINT64_MAX
_Static_assert(sizeof(cee_fba) == 24 && _Alignof(cee_fba) == 8, "ceesafe/rt.h: cee_fba layout");
_Static_assert(sizeof(cee_scratch) == 32 && _Alignof(cee_scratch) == 8, "ceesafe/rt.h: cee_scratch layout");
#endif

cee_fba ceesafe_fba_over(uint8_t *base, uint64_t capacity);
/* Panics if a scratch frame is already active: nested frames come from ceesafe_scratch_enter_child. */
cee_scratch ceesafe_scratch_enter_root(cee_loc loc);
cee_scratch ceesafe_scratch_enter_child(cee_scratch *parent);
void ceesafe_scratch_drop(cee_scratch *frame);
/* Runs body(arg) here with an empty scratch stack, as a new thread would (a thread's body run on the calling thread). */
void *ceesafe_scratch_aside(void *(*body)(void *), void *arg);

/* ---- Pools (type-system.md §19.6) ------------------------------------------------------- */

/* Up to `capacity` slots of one size, allocated at the first take. 48 bytes on LP64. */
typedef struct cee_pool {
    uint8_t *slots;
    void *free;           /* free list through the slots; NULL with `used < capacity` means untouched slots */
    uint64_t capacity;
    uint64_t used;        /* slots handed out at least once */
    uint64_t slot_size;
    uint64_t allocator;
} cee_pool;
#if UINTPTR_MAX == UINT64_MAX
_Static_assert(sizeof(cee_pool) == 48 && _Alignof(cee_pool) == 8, "ceesafe/rt.h: cee_pool layout");
#endif

cee_pool ceesafe_pool_create(uint32_t allocator, uint64_t capacity);
/* A free slot of `size` bytes (the same for every call on a pool), aligned to 16; NULL if none. */
void *ceesafe_pool_take(cee_pool *p, uint64_t size);
void ceesafe_pool_release(cee_pool *p, void *slot);
void ceesafe_pool_drop(cee_pool *p);

/* Allocation from any region (the generated helpers' single entry point); NULL on failure. */
#define CEE_REGION_ARENA 0u
#define CEE_REGION_FBA 1u
#define CEE_REGION_SCRATCH 2u
void *ceesafe_region_alloc(void *region, uint32_t kind, uint64_t size, uint64_t align);

/*
 * What the generated helpers call: an arena's bump within its current chunk inline (the same test and result as
 * ceesafe_arena_alloc's fast path), everything else, a new chunk included, through ceesafe_region_alloc. The helpers
 * pass `kind` as a constant once inlined, so the test folds away for the other regions.
 */
static inline void *ceesafe_region_alloc_fast(void *region, uint32_t kind, uint64_t size, uint64_t align) {
    if (kind == CEE_REGION_ARENA) {
        cee_arena *a = (cee_arena *)region;
        uintptr_t cur = (uintptr_t)a->cur;
        uintptr_t aligned = (cur + (uintptr_t)(align - 1u)) & ~(uintptr_t)(align - 1u);
        if (a->cur != NULL && aligned >= cur && size <= (uint64_t)((uintptr_t)a->end - aligned)) {
            a->cur = (uint8_t *)(aligned + (uintptr_t)size);
            return (void *)aligned;
        }
    }
    return ceesafe_region_alloc(region, kind, size, align);
}

/* The generated `main` starts the runtime with ceesafe_init and ends it with ceesafe_shutdown (ceesafe/embed.h,
   ADR 0088 §2.2); nothing else starts it. */

/* ---- Output and process control (runtime/core/ceesafe_rt_core.c) --------------------------- */

void ceesafe_write_i64(int64_t value);
void ceesafe_write_u64(uint64_t value);
void ceesafe_write_bool(bool value);
void ceesafe_write_str(const char *text, size_t length);
void ceesafe_write_view(cee_str text);
/* Console.writeBytes: raw bytes to standard output, in order with the other writes. */
void ceesafe_write_bytes(const uint8_t *bytes, uint64_t length);
/* Console.writeError: text to standard error (standard output is flushed first). */
void ceesafe_write_error(cee_str text);

/* ---- Program arguments, files and sockets (type-system.md §26; runtime/hosted/ceesafe_rt_io.c) ---- */

/* The outcome of an I/O call: `error` is 0 on success (then `value` is the result), else the C library's errno. */
typedef struct cee_io_result { int64_t value; int32_t error; } cee_io_result;

/* IoError's variants, in declaration order (the checker declares the enum in this order). */
#define CEE_IO_NOT_FOUND 0u
#define CEE_IO_PERMISSION_DENIED 1u
#define CEE_IO_ALREADY_EXISTS 2u
#define CEE_IO_IS_DIRECTORY 3u
#define CEE_IO_NOT_DIRECTORY 4u
#define CEE_IO_INVALID_INPUT 5u
#define CEE_IO_BROKEN_PIPE 6u
#define CEE_IO_CONNECTION_REFUSED 7u
#define CEE_IO_ADDRESS_IN_USE 8u
#define CEE_IO_OUT_OF_MEMORY 9u
#define CEE_IO_OTHER 10u
/* ADR 0044: appended after Other, so the kinds above keep their numbers. */
#define CEE_IO_CONNECTION_RESET 11u
#define CEE_IO_CONNECTION_ABORTED 12u
#define CEE_IO_NOT_CONNECTED 13u
#define CEE_IO_TIMED_OUT 14u
#define CEE_IO_HOST_UNREACHABLE 15u
#define CEE_IO_NETWORK_UNREACHABLE 16u
#define CEE_IO_ADDRESS_NOT_AVAILABLE 17u
#define CEE_IO_UNSUPPORTED 18u
/* ADR 0060: after Unsupported. The resolver's "no such host" is the runtime-only error number below, which no
   system's errno uses; ceesafe_io_kind maps it to CEE_IO_HOST_NOT_FOUND. */
#define CEE_IO_HOST_NOT_FOUND 19u
#define CEE_ERROR_HOST_NOT_FOUND 65536
/* ADR 0077: after HostNotFound. ENOSPC, and EDQUOT where the system has it; Windows' ERROR_DISK_FULL. */
#define CEE_IO_STORAGE_FULL 20u
/* ADR 0104: after StorageFull. EMFILE and ENFILE; Windows' ERROR_TOO_MANY_OPEN_FILES, which the runtime maps to
   EMFILE. */
#define CEE_IO_TOO_MANY_OPEN_FILES 21u
/* ADR 0221 §2.2: after TooManyOpenFiles. EBADF: a read of a file opened only for writing, a write of one opened only
   for reading; Windows' ERROR_INVALID_HANDLE, which the runtime maps to EBADF. */
#define CEE_IO_BAD_DESCRIPTOR 22u
/* ADR 0299 §2.3: after BadDescriptor. ELOOP: a symbolic link refused (O_NOFOLLOW, O_NOFOLLOW_ANY, RESOLVE_NO_SYMLINKS)
   or too many on the way. */
#define CEE_IO_SYMBOLIC_LINK 23u

/* The IoError variant for an errno value (hosted), and its message (core: static text). */
uint32_t ceesafe_io_kind(int32_t error);
cee_str ceesafe_io_message(uint32_t kind);

/* Called by ceesafe_init (ADR 0088 §2.2): argv for Process.argument, already copied, kept for the process's life. */
void ceesafe_args_set(int32_t count, const uint8_t *const *arguments);
uint64_t ceesafe_arg_count(void);
/* Argument `index` as a view; false if out of range or not valid UTF-8. */
bool ceesafe_arg(uint64_t index, cee_str *out);
bool ceesafe_utf8_valid(const uint8_t *bytes, uint64_t length);
/* Host services (type-system.md §26.7-§26.10, ADR 0028; lib/std/host.cee): a value >= 0, or a negated errno. The types
 * are written as ceesafec writes lib/std's extern declarations, which repeat them. */
int64_t ceesafe_host_env(uint8_t const *name, uint64_t length, uint8_t const **value, uint64_t *value_length);
/* ADR 0367: set, remove and list variables. A name is 1 to 4,095 bytes without NUL or "=", a value has no NUL
 * (EINVAL). Nothing a reader may hold is freed or rewritten: each text set is kept for the process's life. The list
 * gives each variable once (the first of two with one name, as getenv finds it), and returns how many there are; it
 * fills the arrays only when they all fit in `capacity`. EOPNOTSUPP where the system has no environment (CosmoOS). */
int64_t ceesafe_host_env_set(uint8_t const *name, uint64_t name_length, uint8_t const *value, uint64_t value_length);
int64_t ceesafe_host_env_remove(uint8_t const *name, uint64_t name_length);
int64_t ceesafe_host_env_list(uint8_t const **names, uint64_t *name_lengths, uint8_t const **values,
                              uint64_t *value_lengths, uint64_t capacity);
int64_t ceesafe_host_path_kind(uint8_t const *path, uint64_t length);
int64_t ceesafe_host_dir_create(uint8_t const *path, uint64_t length);
int64_t ceesafe_host_dir_remove(uint8_t const *path, uint64_t length);
void *ceesafe_host_dir_open(uint8_t const *path, uint64_t length, int32_t *error);
int64_t ceesafe_host_dir_next(void *dir, uint8_t const **name, uint64_t *length);
void ceesafe_host_dir_close(void *dir);
int64_t ceesafe_host_temporary(uint8_t *buffer, uint64_t capacity);
int64_t ceesafe_host_app_data(const uint8_t *name, uint64_t name_length, uint8_t *buffer, uint64_t capacity);
int64_t ceesafe_host_current(uint8_t *buffer, uint64_t capacity);
/* The child's environment (ADR 0258): `changes` changes, each two texts of `environment` (name, value: cee_str) and one
 * kind of `environment_kinds` (0 set, 1 remove), applied to this process's environment, or to an empty one if `clear`. */
int64_t ceesafe_host_spawn(void const *arguments, uint64_t count, uint8_t const *input, uint64_t input_length,
                        uint8_t const *output, uint64_t output_length, uint8_t const *errors, uint64_t errors_length,
                        void const *environment, uint8_t const *environment_kinds, uint64_t changes, uint32_t clear);
/* Process.argumentOs (ADR 0257): argument `index`'s bytes, UTF-8 or not; 1, or 0 past the end. */
int64_t ceesafe_host_argument(uint64_t index, uint8_t const **value, uint64_t *length);
/* Child processes that run beside their parent (ADR 0169; runtime/hosted/ceesafe_rt_io.c says what each returns). */
int64_t ceesafe_host_child_start(void const *arguments, uint64_t count, uint32_t streams, uint64_t *handle);
int64_t ceesafe_host_child_poll(uint64_t handle, uint32_t wait);
/* ceesafe_host_child_poll(handle, 1) under a name of its own: the one of the two that blocks (ADR 0173 §8). */
int64_t ceesafe_host_child_wait(uint64_t handle);
int64_t ceesafe_host_child_signal(uint64_t handle, uint32_t kill_it);
void ceesafe_host_child_forget(uint64_t handle, uint32_t ended);
int64_t ceesafe_host_pid(void);
int64_t ceesafe_host_executable(uint8_t *buffer, uint64_t capacity);
/* The machine's host name (ADR 0347): its UTF-8 bytes written, the count, or a negated errno. */
int64_t ceesafe_host_name(uint8_t *buffer, uint64_t capacity);
/* Named shared memory (ADR 0172; lib/std's SharedMemory; runtime/hosted/ceesafe_rt_io.c says what each does). */
/* What a child is handed (ADR 0173; runtime/hosted/ceesafe_rt_io.c says what each does). */
int64_t ceesafe_host_child_start_with(void const *arguments, uint64_t count, uint32_t streams, const uint64_t *handles,
                                    const uint8_t *kinds, uint32_t handed, void const *environment,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint64_t *handle, uint64_t *pipes);
/* A child's piped streams (ADR 0280; runtime/hosted/ceesafe_rt_io.c says what each returns). */
int64_t ceesafe_host_pipe_read(uint64_t end, uint8_t *buffer, uint64_t capacity);
int64_t ceesafe_host_pipe_write(uint64_t end, uint8_t const *bytes, uint64_t length);
void ceesafe_host_pipe_close(uint64_t end);
int64_t ceesafe_host_handover_hold(uint32_t kind, uint64_t handle);
void ceesafe_host_handover_release(uint32_t kind, uint64_t held);
int64_t ceesafe_host_handover_shutdown(uint64_t held);
/* ADR 0289 (runtime/hosted/ceesafe_rt_async.c says what each returns): an owner closes the descriptor of a stream a
   crashed isolated unit held, and the executor forgets what of it waited. */
uint32_t ceesafe_host_closer_epoch(int32_t fd);
int64_t ceesafe_host_closer_close_crashed(uint64_t held, int32_t fd, uint32_t epoch);
bool ceesafe_async_fd_forget_dead(int32_t fd);
int64_t ceesafe_host_inherited(uint8_t *kinds, uint64_t capacity);
int64_t ceesafe_host_inherited_take(uint32_t place, uint32_t kind, uint64_t *out);
int64_t ceesafe_host_shared_map(const uint8_t *name, uint64_t name_length, uint64_t bytes, uint32_t create, uint64_t *out);
void ceesafe_host_shared_unmap(uint64_t address, uint64_t length, uint64_t handle);
int64_t ceesafe_host_shared_remove(const uint8_t *name, uint64_t name_length);

/* Files: `mode` 0 opens for reading, 1 creates or truncates for writing; 2 opens for reading and writing, 3 also
   creates a missing file, 4 creates a new one (ADR 0075 §2.1); `value` is the descriptor. */
cee_io_result ceesafe_file_open(cee_str path, uint32_t mode);
/* File.openFlags (ADR 0299 §2.3): flags 1 read, 2 write, 4 append, 8 truncate, 16 create, 32 exclusive, 64 no link as
 * the last name, 128 no link anywhere, 256 only a directory; `permissions` for a created file. */
cee_io_result ceesafe_file_open_with(cee_str path, uint32_t flags, uint32_t permissions);
/* File status, symbolic links, owners, times, directories and volumes (ADR 0299; ceesafe_rt_io.c's comment says the
 * layouts). `follow` 1 follows a link as the last name; `links` 1 refuses a link anywhere (ELOOP). Negated errnos. */
int64_t ceesafe_host_fs_status(uint8_t const *path, uint64_t length, uint32_t follow, uint32_t links, uint8_t *out);
int64_t ceesafe_host_file_status(void const *file, uint8_t *out);
int64_t ceesafe_host_fs_symlink(uint8_t const *target, uint64_t targetLength, uint8_t const *path, uint64_t length,
                                uint32_t links);
int64_t ceesafe_host_fs_readlink(uint8_t const *path, uint64_t length, uint32_t links, uint8_t *into, uint64_t capacity);
int64_t ceesafe_host_fs_chown(uint8_t const *path, uint64_t length, int64_t user, int64_t group, uint32_t follow,
                              uint32_t links);
int64_t ceesafe_host_fs_utimes(uint8_t const *path, uint64_t length, uint32_t accessedHow, int64_t accessedSeconds,
                               uint32_t accessedNanoseconds, uint32_t modifiedHow, int64_t modifiedSeconds,
                               uint32_t modifiedNanoseconds, uint32_t follow, uint32_t links);
int64_t ceesafe_host_file_utimes(void const *file, uint32_t accessedHow, int64_t accessedSeconds,
                                 uint32_t accessedNanoseconds, uint32_t modifiedHow, int64_t modifiedSeconds,
                                 uint32_t modifiedNanoseconds);
int64_t ceesafe_host_fs_chmod(uint8_t const *path, uint64_t length, uint32_t mode, uint32_t follow, uint32_t links);
int64_t ceesafe_host_fs_unlink(uint8_t const *path, uint64_t length, uint32_t directory, uint32_t links);
int64_t ceesafe_host_fs_mkdir(uint8_t const *path, uint64_t length, uint32_t mode, uint32_t links);
int64_t ceesafe_host_fs_rename(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength,
                               uint32_t links);
int64_t ceesafe_host_fs_link(uint8_t const *existing, uint64_t existingLength, uint8_t const *made, uint64_t madeLength,
                             uint32_t links);
int64_t ceesafe_host_fs_entries(uint8_t const *path, uint64_t length, uint32_t links, uint8_t *into, uint64_t capacity);
int64_t ceesafe_host_fs_volume(uint8_t const *path, uint64_t length, uint8_t *out);
cee_io_result ceesafe_file_remove(cee_str path);
/* Reads up to `length` bytes (0 at the end); retries interrupted calls. Descriptor 0 is standard input: what
   `Console.readLine` left in its buffer comes first, and standard output is flushed before the read (ADR 0106). */
cee_io_result ceesafe_fd_read(int32_t fd, uint8_t *buffer, uint64_t length);
/* Writes all `length` bytes, or fails. */
cee_io_result ceesafe_fd_write(int32_t fd, const uint8_t *bytes, uint64_t length);
/* Positional I/O, syncs, length (ADR 0075 §2.1); `all` 1 syncs all metadata. */
cee_io_result ceesafe_fd_read_at(int32_t fd, uint8_t *buffer, uint64_t length, uint64_t offset);
cee_io_result ceesafe_fd_write_at(int32_t fd, const uint8_t *bytes, uint64_t length, uint64_t offset);
/* ADR 0313: `f.punchHole(offset, length)`: the range reads as zeros afterwards, its blocks freed where the system can,
 * zeros written where it cannot; the length unchanged. */
cee_io_result ceesafe_fd_punch_hole(int32_t fd, uint64_t offset, uint64_t length);
/* `all`: 0 syncData, 1 syncAll, 2 syncDataOrdered (ADR 0323: F_BARRIERFSYNC on Apple systems, 0 elsewhere). */
cee_io_result ceesafe_fd_sync(int32_t fd, uint32_t all);
cee_io_result ceesafe_fd_length(int32_t fd);
cee_io_result ceesafe_fd_set_length(int32_t fd, uint64_t length);
uint64_t ceesafe_clock_monotonic(void);
int64_t ceesafe_host_rename(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength);
/* ADR 0255: `File.link(existing, new)`, a second name for a file (link; CreateHardLinkW on Windows); never replaces
   `new`. 0, or a negated errno: EISDIR when `existing` is a directory, EOPNOTSUPP where the file system has no hard
   links. */
int64_t ceesafe_host_link(uint8_t const *existing, uint64_t existingLength, uint8_t const *made, uint64_t madeLength);
/* ADR 0303: File.clone and File.copy. */
int64_t ceesafe_host_fs_clone(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength);
int64_t ceesafe_host_fs_copy(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength,
                             uint64_t *copied);
int64_t ceesafe_host_dir_sync(uint8_t const *path, uint64_t length);
int64_t ceesafe_host_space(uint8_t const *path, uint64_t length, uint64_t *total, uint64_t *free, uint64_t *available);
/* ADR 0104: the open-file limit (soft and hard; UINT64_MAX when unlimited), and raising the soft one. */
int64_t ceesafe_host_open_files(uint64_t *current, uint64_t *maximum);
int64_t ceesafe_host_raise_open_files(uint64_t to, uint64_t *now);
/* ADR 0284: opts the process out of transparent huge pages (Linux PR_SET_THP_DISABLE); 1 done, 0 nothing to do. */
int64_t ceesafe_host_disable_huge_pages(void);
int64_t ceesafe_host_modified(uint8_t const *path, uint64_t length, int64_t *seconds, uint32_t *nanoseconds);
/* ADR 0078 §3: an open File's (its first field is the descriptor) modification time, and kind (1 regular file,
   2 directory, 3 other), from fstat; negated errno on failure. */
int64_t ceesafe_host_file_modified(void const *file, int64_t *seconds, uint32_t *nanoseconds);
int64_t ceesafe_host_file_kind(void const *file);
/* ADR 0220: an advisory lock on bytes start .. start + length - 1 of an open File (its first field is the descriptor):
   kind 0 unlocks, 1 is shared, 2 exclusive; wait 1 waits for a conflicting lock to go. Open-file-description locks
   (F_OFD_SETLK) where the kernel has them, else process-associated fcntl locks; LockFileEx on Windows. 0 when done,
   1 when a lock that does not wait met a conflict, or a negated errno. lib/std checks the range first. Under
   CEESAFE_LOCK_RULES (ADR 0256), also 3 when the portable rules refuse the call (a lock over the File's own, an
   unlock of a range not locked as given) and 4 when the variable's value is unknown. */
int64_t ceesafe_host_file_lock(void const *file, uint32_t kind, uint32_t wait, uint64_t start, uint64_t length);
/* ADR 0234: whether another holder's lock conflicts with a `kind` (1 shared, 2 exclusive) lock on the range: 0 none,
   1 a shared lock does, 2 an exclusive one, or a negated errno. F_OFD_GETLK, else F_GETLK, which take nothing;
   Windows tries the lock without waiting and releases it at once. lib/std checks the range first. Under
   CEESAFE_LOCK_RULES (ADR 0256), 3 for a test over the File's own lock and 4 for an unknown value. */
int64_t ceesafe_host_file_test_lock(void const *file, uint32_t kind, uint64_t start, uint64_t length);
/* ADR 0221 §2.3: 1 if standard input (0), output (1) or error (2) is a terminal (isatty; GetConsoleMode on
   Windows), else 0. */
int64_t ceesafe_host_is_terminal(uint32_t stream);
/* ADR 0468 §2.1: the size of the terminal that standard input (0), output (1) or error (2) is, as columns << 32 |
   rows (TIOCGWINSZ; the window of GetConsoleScreenBufferInfo on Windows), or 0 when the stream is no terminal or the
   terminal tells no size. */
int64_t ceesafe_host_terminal_size(uint32_t stream);
/* ADR 0232: a shared mapping of bytes offset .. offset + length - 1 of an open File (its first field is the
   descriptor), for reading and writing; the file is first extended to cover them, never shortened. out[0] the
   address of byte `offset`, out[1] and out[2] what was mapped (from a page or granule boundary), out[3] the Windows
   mapping handle. 0 or a negated errno (EBADF for a file not open for reading and writing). lib/std checks the range
   first. The accessors take the address and the mapping's byte `at` apart; lib/std checks bounds and alignment. */
int64_t ceesafe_host_map_file(void const *file, uint64_t offset, uint64_t length, uint64_t *out);
/* ADR 0235: the same for reading only (PROT_READ; PAGE_READONLY), from a File open for reading; the file is never
   extended, so a range past its end is EINVAL. */
int64_t ceesafe_host_map_file_read_only(void const *file, uint64_t offset, uint64_t length, uint64_t *out);
void ceesafe_host_map_unmap(uint64_t base, uint64_t length, uint64_t handle);
int64_t ceesafe_host_map_sync(uint64_t base, uint64_t length);
void ceesafe_host_map_read(uint64_t address, uint64_t at, uint8_t *into, uint64_t length);
void ceesafe_host_map_write(uint64_t address, uint64_t at, uint8_t const *bytes, uint64_t length);
uint16_t ceesafe_host_map_load16(uint64_t address, uint64_t at, int32_t order);
void ceesafe_host_map_store16(uint64_t address, uint64_t at, uint16_t value, int32_t order);
uint16_t ceesafe_host_map_cas16(uint64_t address, uint64_t at, uint16_t expected, uint16_t desired, int32_t order);
uint16_t ceesafe_host_map_add16(uint64_t address, uint64_t at, uint16_t value, int32_t order);
uint32_t ceesafe_host_map_load32(uint64_t address, uint64_t at, int32_t order);
void ceesafe_host_map_store32(uint64_t address, uint64_t at, uint32_t value, int32_t order);
uint32_t ceesafe_host_map_cas32(uint64_t address, uint64_t at, uint32_t expected, uint32_t desired, int32_t order);
uint32_t ceesafe_host_map_add32(uint64_t address, uint64_t at, uint32_t value, int32_t order);
uint64_t ceesafe_host_map_load64(uint64_t address, uint64_t at, int32_t order);
void ceesafe_host_map_store64(uint64_t address, uint64_t at, uint64_t value, int32_t order);
uint64_t ceesafe_host_map_cas64(uint64_t address, uint64_t at, uint64_t expected, uint64_t desired, int32_t order);
uint64_t ceesafe_host_map_add64(uint64_t address, uint64_t at, uint64_t value, int32_t order);
void ceesafe_host_map_fence(void);
#if defined(_WIN32)
/* realpath(3) and the descriptor calls ceesafec's `embed` makes (ADR 0087 §2.8), which Windows lacks; C code that
 * declares them, as an `extern "C"` block does, calls these, which take UTF-8 paths (the wide calls underneath):
 * - realpath: the final path of the file or directory at `path` (every symbolic link and junction resolved,
 *   GetFinalPathNameByHandleW), as `C:\dir\name` or `\\server\share\name`, into `resolved`, which holds at least
 *   4,096 bytes; NULL if it cannot be opened or the result does not fit;
 * - uname: writes only the system's name, "Windows";
 * - openat: opens the absolute `path` for reading, and only a regular file on a disk;
 * - fcntl: only macOS's F_GETPATH (50), the descriptor's final path into a buffer of 4,096 bytes;
 * - readlink: fails (ENOSYS); pread: reads at an offset;
 * - getpid: the process's id (GetCurrentProcessId), which ceesafec's `--emit lib` puts in its temporary name;
 * - fstat, pwrite, renameat, unlinkat and syscall, which ceesafec's interface-record cache calls only where it can
 *   read owners and modes (ADR 0082 §2.7), and syscall on macOS only: each fails (ENOSYS). */
#define realpath ceesafe_win_realpath
#define uname ceesafe_win_uname
#define openat ceesafe_win_openat
#define fcntl ceesafe_win_fcntl
#define readlink ceesafe_win_readlink
#define pread ceesafe_win_pread
#define fstat ceesafe_win_fstat
#define pwrite ceesafe_win_pwrite
#define renameat ceesafe_win_renameat
#define unlinkat ceesafe_win_unlinkat
#define syscall ceesafe_win_syscall
#define getpid ceesafe_win_getpid
char *ceesafe_win_realpath(const char *path, char *resolved);
int32_t ceesafe_win_uname(uint8_t *name);
int32_t ceesafe_win_openat(int32_t directory, char const *path, int32_t flags, ...);
int32_t ceesafe_win_fcntl(int32_t fd, int32_t command, ...);
ptrdiff_t ceesafe_win_readlink(char const *path, char *buffer, size_t size);
ptrdiff_t ceesafe_win_pread(int32_t fd, uint8_t *buffer, size_t size, int64_t offset);
int32_t ceesafe_win_getpid(void);
int32_t ceesafe_win_fstat(int32_t fd, uint8_t *buffer);
ptrdiff_t ceesafe_win_pwrite(int32_t fd, uint8_t const *buffer, size_t size, int64_t offset);
int32_t ceesafe_win_renameat(int32_t from_directory, char const *from, int32_t to_directory, char const *to);
int32_t ceesafe_win_unlinkat(int32_t directory, char const *path, int32_t flags);
int32_t ceesafe_win_syscall(int32_t number, ...);
#endif
int64_t ceesafe_host_set_permissions(uint8_t const *path, uint64_t length, uint32_t mode);
int64_t ceesafe_host_console_flush(void);
/* `Console.error()`'s write (ADR 0349 §2.3): `length` bytes to standard error as they are, after flushing standard
   output, as Console.writeError does. It reads the bytes during the call only. */
void ceesafe_host_write_error_bytes(uint8_t const *bytes, uint64_t length);
/* `Console.readLine`'s step (ADR 0106): bytes of standard input, up to and including a line feed or `capacity`
   bytes; the count, 0 at the end of the input, or a negated errno. */
int64_t ceesafe_host_console_read_line(uint8_t *out, uint64_t capacity);
/* The drop glue of File, TcpListener and TcpStream: closes the descriptor, ignoring errors. */
void ceesafe_fd_drop(int32_t *fd);

/* TCP over IPv4: `address` is dotted text ("127.0.0.1"); `port` 0 binds any free port. */
cee_io_result ceesafe_tcp_listen(cee_str address, uint16_t port);
cee_io_result ceesafe_tcp_port(int32_t fd);
cee_io_result ceesafe_tcp_accept(int32_t fd);
cee_io_result ceesafe_tcp_connect(cee_str address, uint16_t port);
cee_io_result ceesafe_tcp_shutdown_write(int32_t fd);
/* ADR 0044: the blocking stream's options (CEE_SOCKET_OPTION_*, below) and its read side's shutdown. */
cee_io_result ceesafe_tcp_option(int32_t fd, uint32_t option, int64_t value);
cee_io_result ceesafe_tcp_shutdown_read(int32_t fd);
/* `listener.shutdown()` (ADR 0126): the listener's `accept`, in any thread now or later, returns ECONNABORTED. The
 * socket stays open until the listener's drop. EOPNOTSUPP where a listener cannot wait for two things (CosmoOS). */
cee_io_result ceesafe_tcp_listener_shutdown(int32_t fd);

/* Process.run: starts `program` (searched on PATH) with `arguments`, waits, and returns its exit status
   (128 + the signal number if a signal ended it). Standard output is flushed first. */
cee_io_result ceesafe_process_run(cee_str program, const cee_str *arguments, uint64_t count);
void ceesafe_write_newline(void);
_Noreturn void ceesafe_exit(int32_t code);

/* Async tasks (type-system.md §40; runtime/hosted/ceesafe_rt_async.c, c-backend.md §3a). ceesafe_async_run runs the
 * root task and the children its scopes spawn until the root returns, waiting while no task can run for what the parked
 * tasks registered: a deadline on the monotonic clock (milliseconds) or a descriptor becoming writable. ceesafe_async_write writes at most PIPE_BUF bytes
 * if `fd` is writable now: a count, 0 if it is not, or a negated errno. */
/* What a debugger shows of an async fn's task (c-backend.md §3a): its name, file, and the source line of each resume
 * state (lines[0] the fn's own line; lines[k] suspension point k's). ceesafe_async_tasks describes the current thread's
 * tasks, one line each: the task's own async fn at the line it last suspended at, children indented under the task
 * whose scope they are in. The text is in a static buffer, for a debugger to read; ceesafe_async_dump prints it to
 * standard error. */
typedef struct ceesafe_frame_info {
    const char *name;
    const char *file;
    const uint32_t *lines;
    uint32_t count;
} ceesafe_frame_info;
void ceesafe_async_run(void *frame, bool (*resume)(void *), const ceesafe_frame_info *info);
const char *ceesafe_async_tasks(void);
void ceesafe_async_dump(void);
/* A scope (type-system.md §40.5), the first member of the generated struct in the awaiting task's frame that also holds
 * its first error. Zero is an empty scope. ceesafe_async_spawn allocates a child task with a frame of `frame_size`
 * bytes and queues it, returning the frame for the caller to initialise before the child first runs; NULL if it cannot
 * be allocated, which sets `oom`. `resume` runs the child and, once it returns, records its result in the scope.
 * ceesafe_async_scope_done is true once every child has returned; otherwise the current task waits for the last. */
typedef struct ceesafe_scope {
    uint32_t live;
    uint32_t cancelled; /* a child failed or could not start: the others are cancelled (§40.7); read atomically */
    bool failed;
    bool oom;
    bool shared;        /* it has spawnSend children, which other workers may run: its state changes under the run's
                           lock (ADR 0038) */
    bool set;           /* a task set's (ADR 0053): a child's error cancels no sibling, a failed allocation stops
                           nothing */
    bool listed;        /* on its owner's list of scopes (ADR 0062): from its first child until it is done */
    void *waiter;
    void *owner;        /* the task whose scope it is */
    void *children;     /* its live children that run on this worker, linked by their siblings (ADR 0062) */
    void *outer;        /* the next scope on its owner's list (ADR 0062) */
} ceesafe_scope;
/* `allocate` and `release` (both NULL: the system heap) are Async.scopeIn's allocator's (c-backend.md §3a). */
void *ceesafe_async_spawn(ceesafe_scope *scope, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                          void *(*allocate)(size_t size, size_t align), void (*release)(void *p, size_t size, size_t align),
                          const ceesafe_frame_info *info);
bool ceesafe_async_scope_done(ceesafe_scope *scope);
/* Work stealing (ADR 0038). ceesafe_async_spawn_send is ceesafe_async_spawn for `s.spawnSend(child)`: with more than
 * one worker, the child is queued for any worker of the run once ceesafe_async_publish(frame) says its frame is
 * initialised (with one worker it is spawn, and publish does nothing). ceesafe_async_claim_failure is true for the
 * first child of a scope to fail, which records its error. ceesafe_async_workers(n) gives the next ceesafe_async_run
 * on this thread n workers, the caller among them (Async.runWorkers). */
void *ceesafe_async_spawn_send(ceesafe_scope *scope, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                               void *(*allocate)(size_t size, size_t align),
                               void (*release)(void *p, size_t size, size_t align), const ceesafe_frame_info *info);
void ceesafe_async_publish(void *frame);
bool ceesafe_async_claim_failure(ceesafe_scope *scope);
void ceesafe_async_workers(uint32_t n);
/* Task sets (ADR 0053): a scope whose children are started while it runs, at most `limit` live at once, from the task
 * that owns it only (a child cannot capture the set's handle), so one task at most waits for room. The record is in
 * the frame of lib/core's AsyncTasks.run. ceesafe_async_set_init empties it, with the slot where a child's first error
 * is copied (a Result<void, E>). ceesafe_async_set_admit is 0 when a child may start, 2 once the set or its task is
 * cancelled, and 1 when `limit` children run: then, with `wait`, the task is registered to be woken when one returns
 * (it parks, and asks again). ceesafe_async_set_spawn starts a child as ceesafe_async_spawn does, its frame from the
 * set's allocator (ceesafe_async_set_allocator; NULL: the system heap); NULL if it cannot be allocated, which
 * ceesafe_async_set_oom then reports. A child's thunk copies its error to ceesafe_async_set_error(scope) if
 * ceesafe_async_claim_failure says it is the first. ceesafe_async_set_done is ceesafe_async_scope_done for the set,
 * and ceesafe_async_set_cancel cancels its children (the body's error, §3.3). */
typedef struct ceesafe_task_set {
    ceesafe_scope scope;
    uint32_t limit;
    bool oom;
    void *error;
    void *room_waiter;
    void *(*allocate)(size_t size, size_t align);
    void (*release)(void *p, size_t size, size_t align);
    void *isolation;    /* what the set keeps for its isolated children (ADR 0175), from the first; else NULL */
    void *locals;       /* its owner's task-local values when it began, which its children have (ADR 0366); hosted */
} ceesafe_task_set;
/* Isolated tasks (ADR 0175; runtime/hosted/ceesafe_rt_async.c says what each does). Hosted only. */
void ceesafe_async_isolate_next(void *set, const void *crashed, uint64_t size);
uint64_t ceesafe_async_isolated_last(void);
/* A bound on running without waiting (ADR 0186): Async.runBound's (mode 0 RunBound.Count, 1 RunBound.Panic; false in
 * a build without CEE_POLLS, which has no polls to see it), the next isolated start's own bound, and
 * Async.overruns(). Hosted only. */
bool ceesafe_async_run_bound(uint64_t ms, uint32_t mode);
void ceesafe_async_isolate_bound(uint64_t ms);
uint64_t ceesafe_async_overruns(void);
/* Slices (ADR 0189): Async.runSlice's slice in ms (false, and nothing recorded, in a build without CEE_POLLS or on a
 * target without stack switching), and Async.pauses(). Hosted only. */
bool ceesafe_async_run_slice(uint64_t ms);
uint64_t ceesafe_async_pauses(void);
uint64_t ceesafe_async_set_crashes(void *set);
uint64_t ceesafe_async_set_missed(void *set);
/* `set.cancel(task)` (ADR 0319): cancels the set's isolated child numbered `task` and the tasks under it; false if it
 * is not a live isolated child of this set on this thread. False in a freestanding build. */
bool ceesafe_async_set_cancel_one(void *set, uint64_t task);
bool ceesafe_async_set_watch(void *set, void *channel);
void ceesafe_async_set_end(void *set);
void *ceesafe_async_critical_enter(void);
void ceesafe_async_critical_leave(void *unit);
void ceesafe_async_lock_held(uint32_t kind, void *lock, uint32_t *flag);
void ceesafe_async_lock_released(void *lock);
void ceesafe_async_isolation_report(uint64_t *out);
void ceesafe_async_isolation_given(uint64_t task, uint64_t bytes); /* ADR 0290 */
/* lib/std's Mutex.lock and AsyncMutex.lock, for a poisoned lock: the panic of kind CEE_PANIC_POISONED. */
_Noreturn void ceesafe_panic_poisoned(void);
/* A panic of `kind` with the runtime's own text and the program's place (ADR 0186's overrun), which ends an isolated
 * task alone as a trap of that kind would. */
CEE_COLD _Noreturn void ceesafe_panic_with(cee_panic_kind kind, const uint8_t *message, size_t length, cee_loc loc);
void ceesafe_async_set_init(void *set, uint32_t limit, void *error);
uint32_t ceesafe_async_set_admit(void *set, bool wait);
void *ceesafe_async_set_spawn(void *set, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                              const ceesafe_frame_info *info);
/* `set.spawnSend(child)` (ADR 0053 §3.2, ADR 0038): as ceesafe_async_spawn_send, the child published once its frame is
 * initialised; with a user allocator (tasksIn) it runs on this worker, since its frame is freed where it returns. */
void *ceesafe_async_set_spawn_send(void *set, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                                   const ceesafe_frame_info *info);
void *ceesafe_async_set_error(ceesafe_scope *scope);
bool ceesafe_async_set_done(void *set);
void ceesafe_async_set_cancel(void *set);
bool ceesafe_async_set_oom(void *set);
void ceesafe_async_set_allocator(void *set, void *(*allocate)(size_t size, size_t align),
                                 void (*release)(void *p, size_t size, size_t align));
/* AsyncSignal (ADR 0039), four words of lib/core's struct: raised, the waiting task, its executor, and a raise in
 * progress. ceesafe_async_signal_raise may be called from anywhere, an interrupt handler included: it marks the record
 * raised and wakes the task waiting on it. ceesafe_async_signal_take, in the waiting task, lowers a raised record and
 * is true, or registers the task and is false (it parks). ceesafe_async_signal_forget takes the task out (cancelled);
 * a raise it races with stays raised. */
bool ceesafe_async_signal_take(void *signal);
/* The freestanding executor's environment (ADR 0039; profiles.md §4.2), defined by it as ceesafe_panic is (declared
 * in every profile, so the environment's own C sees the prototypes):
 * - ceesafe_env_now_ms: a monotonic clock in milliseconds;
 * - ceesafe_env_idle: block the calling thread until `deadline_ms` (UINT64_MAX: none) or ceesafe_env_wake(executor);
 * - ceesafe_env_wake: end that idling, from any thread or an interrupt handler; a wake before the idle is not lost;
 * - ceesafe_env_slot: the calling thread's slot for its executor (a pointer it keeps, NULL at first), since the
 *   profile has no thread-local storage. Async.run stores its executor there and restores the old value. */
uint64_t ceesafe_env_now_ms(void);
void ceesafe_env_idle(void *executor, uint64_t deadline_ms);
void ceesafe_env_wake(void *executor);
void **ceesafe_env_slot(void);
void ceesafe_async_signal_forget(void *signal);
void ceesafe_async_signal_raise(void *signal);
/* Async.race and Async.all (type-system.md §40.4): a child whose task and frame are the caller's storage, in its frame,
 * so nothing is allocated; it is started like a spawned child and never freed. ceesafe_async_cancel cancels a scope's
 * children and wakes those waiting. */
typedef struct ceesafe_task_slot {
    _Alignas(16) unsigned char bytes[208];
} ceesafe_task_slot;
void ceesafe_async_start(ceesafe_scope *scope, ceesafe_task_slot *slot, void *frame,
                         bool (*resume)(void *frame, ceesafe_scope *scope), const ceesafe_frame_info *info);
void ceesafe_async_cancel(ceesafe_scope *scope);
/* A task's frame stack (ADR 0056): an await on a cycle of the await graph (recursion through `await`, directly or
 * through `dyn`) takes its callee's frame from the current task's stack, `size` bytes aligned to `align`, and gives it
 * back when the call has returned. Frames are pushed and popped last in, first out, in 16 KiB chunks (or one of the
 * frame's size) kept by the executor for the next tasks, up to 64. If no chunk can be had, the program panics
 * (CEE_PANIC_FRAME_STACK). Hosted only. */
void *ceesafe_async_stack_push(size_t size, size_t align);
void ceesafe_async_stack_pop(void *frame);
/* Async.blocking (type-system.md §40.4): `body(arg)` runs on a worker thread of the run's pool (ADR 0094: an idle one,
 * or a new one; a worker idle for 10 s ends), which calls ceesafe_async_blocking_finish when it is done;
 * ceesafe_async_blocking_ready is true once the worker no longer touches the record (`done` 2), and otherwise parks the
 * task until the worker wakes it through its executor (any thread may wake a task: a flag and the executor's wake
 * pipe). If no worker can be had, the body runs at once on this thread: the result is the same. A blocking body is not
 * cancelled. `thread` is unused since ADR 0094. */
typedef struct ceesafe_blocking {
    void *thread;
    void *task;
    void *executor;
    uint32_t done; /* written with ceesafe_atomic_* */
} ceesafe_blocking;
void ceesafe_async_blocking_start(ceesafe_blocking *b, void *(*body)(void *), void *arg);
bool ceesafe_async_blocking_ready(ceesafe_blocking *b);
void ceesafe_async_blocking_finish(ceesafe_blocking *b);
/* Task-local values (ADR 0366; lib/std's TaskLocal): the running task's list of bindings, records lib/std keeps in the
 * frames of its TaskLocal.scope calls, innermost first (outside a task, the thread's), and its replacement. A task is
 * made with its maker's list, a task set's child with the one its set's owner had when the set began, the root of
 * Async.run with its caller's; an Async.blocking body runs with its task's. The runtime never reads a record. Hosted
 * only. */
void *ceesafe_task_locals(void);
void ceesafe_task_locals_set(void *head);
/* Channels (ADR 0032; lib/std/channel.cee): a reference-counted bounded ring of `capacity` values of `size` bytes, under
 * a spin lock whose critical sections are constant steps. lib/std moves each value in or out between begin and end
 * (begin returns the slot and keeps the lock; status 0 a slot, 1 full or empty, 2 closed), and drops values after end.
 * Every change advances an epoch: a blocked thread waits on a condition variable for the epoch to move (wait has
 * `sleep`); a task registers a wait node in its frame (park; false if it should retry at once) and is woken by the
 * next change, from any thread, then unregisters it (unpark). */
typedef struct ceesafe_chan_node {
    void *words[6];
} ceesafe_chan_node;
void *ceesafe_chan_create(uint64_t capacity, uint64_t size, uint64_t align);
void ceesafe_chan_retain(void *c);
bool ceesafe_chan_release(void *c);
void ceesafe_chan_free(void *c);
void *ceesafe_chan_begin_send(void *c, uint32_t *status, uint64_t *epoch);
void ceesafe_chan_end_send(void *c);
void *ceesafe_chan_begin_recv(void *c, uint32_t *status, uint64_t *epoch);
void ceesafe_chan_end_recv(void *c);
void ceesafe_chan_close(void *c);
/* Whether ceesafe_chan_close has been called (ADR 0060), read under the lock. */
bool ceesafe_chan_closed(void *c);
void ceesafe_chan_wait(void *c, uint64_t epoch);
/* ADR 0222 §2.2: as ceesafe_chan_wait, but returns once ceesafe_async_now() reaches `deadline` (milliseconds on the
   monotonic clock) even if the channel did not change. It may return early: the caller looks again. */
void ceesafe_chan_wait_until(void *c, uint64_t epoch, uint64_t deadline);
bool ceesafe_chan_park(void *c, void *node, uint64_t epoch);
void ceesafe_chan_unpark(void *c, void *node);
/* Cancellation (type-system.md §40.7): 0 if the current task runs on, 1 if it is cancelled, 2 if its shield's time is
 * up. Async.shield brackets its body with enter and leave; inside, cancellation is not reported. */
uint32_t ceesafe_async_status(void);
void ceesafe_async_shield_enter(uint64_t ms);
void ceesafe_async_shield_leave(void);
uint64_t ceesafe_async_now(void);
/* `ms` milliseconds from now, never early (one past now + ms, as now truncates); 0 is now. */
uint64_t ceesafe_async_deadline(uint64_t ms);
void ceesafe_async_wait_until(uint64_t deadline);
void ceesafe_async_wait_writable(int32_t fd);
void ceesafe_async_wait_readable(int32_t fd);
/* lib/std's AsyncFd (ADR 0183): whether descriptors are waited for, and a program's own close of one. */
int32_t ceesafe_async_fd_waits(void);
#if defined(CEE_COSMOOS)
#include <cosmo/syscall.h>
/* ADR 0353: whether the CosmoOS kernel has SYS_poll (120; ENOSYS from an older one), so that sockets may be
   non-blocking and the executor waits on readiness (ceesafe_rt_async.c); false on an older CosmoOS, which keeps ADR
   0040's executor. Asked once per file that uses it, with an empty poll that does not wait: here, inline, since a
   program without async links ceesafe_rt_io.c alone. Threads that race to ask get the same answer. */
static inline bool ceesafe_cosmoos_polls(void) {
    static int known = -1;
    if (known < 0) {
        known = cosmo_syscall3(120, 0, 0, 0) >= 0 ? 1 : 0;
    }
    return known == 1;
}
#endif
void ceesafe_async_fd_closing(int32_t fd);
/* Async sockets (runtime/hosted/ceesafe_rt_io.c): non-blocking descriptors; a value >= 0, CEE_ASYNC_WOULD_BLOCK, or a
 * negated errno. Windows: L1 A4. */
#define CEE_ASYNC_WOULD_BLOCK INT64_MIN
/* Operations (ADR 0035): a socket operation is steps over a record in the awaiting task's frame, lib/std's AsyncOp.
 * Each step returns the result (a value >= 0 or a negated errno) once the operation is complete, or
 * CEE_ASYNC_PENDING when the task must park and step again. On a readiness backend a step is an attempt that
 * registers the wait if it would block; on a completion backend (IOCP, io_uring) the first step submits the
 * operation, which the kernel completes into the caller's buffer. ceesafe_async_op_cancel abandons the operation:
 * it cancels one in flight in the kernel and returns true while it still is (the task then waits, uncancellable,
 * stepping until the completion), else releases what the record holds (a connecting socket) and returns false. The
 * record is lib/std's AsyncOp's first field, passed as `void *` (as the channels' wait nodes are). */
#define CEE_ASYNC_PENDING (INT64_MIN + 1)
typedef struct ceesafe_async_op {
    uint64_t words[24];
} ceesafe_async_op;
int64_t ceesafe_async_op_read(void *op, int32_t fd, uint8_t *buffer, uint64_t length);
/* ADR 0344: a peek that waits: the count copied (0 at the peer's end), nothing taken; pending while nothing is there. */
int64_t ceesafe_async_op_peek(void *op, int32_t fd, uint8_t *buffer, uint64_t length);
int64_t ceesafe_async_op_send(void *op, int32_t fd, const uint8_t *bytes, uint64_t length);
int64_t ceesafe_async_op_accept(void *op, int32_t fd);
int64_t ceesafe_async_op_connect(void *op, const uint8_t *address, uint64_t length, uint16_t port);
bool ceesafe_async_op_cancel(void *op);
/* DNS (ADR 0048; lib/std's AsyncDns): a lookup runs getaddrinfo (GetAddrInfoW on Windows) on one of at most
 * CEE_DNS_THREADS resolver threads, the rest queued first come first served. Its record and the threads are the
 * runtime's own (platform memory, detached threads), not the program's. ceesafe_dns_start copies the name and queues
 * the lookup (NULL: out of memory). ceesafe_dns_poll is 1 once it is done, a negated errno if it failed, else 0 after
 * registering the current task to be woken (cancellably, as a channel's wait). ceesafe_dns_count and
 * ceesafe_dns_address read a done lookup's addresses (family 4 or 6, the address bytes, an IPv6 scope).
 * ceesafe_dns_end ends it: a done or queued one is freed; a running one is abandoned, and its thread frees it when the
 * resolver returns, without waking anyone. CosmoOS userland has no resolver: every lookup is EOPNOTSUPP. */
#define CEE_DNS_THREADS 4u
/* HashMap's per-process key (ADR 0052): 128 bits from the system's random source (getrandom, arc4random_buf, rand_s,
 * CosmoOS's getrandom), read once and the same for every map; a fixed key where the source fails. */
void ceesafe_random_key(uint64_t *key);
/* Random.fill (ADR 0060): `length` bytes from the system's cryptographic source (getrandom or /dev/urandom,
 * arc4random_buf, BCryptGenRandom, CosmoOS's getrandom: ADR 0343); 0, or a negated errno. */
int64_t ceesafe_random_fill(uint8_t *out, uint64_t length);
int64_t ceesafe_net_addresses(uint8_t *out, uint64_t capacity); /* ADR 0276 */
/* Crc32c (ADR 0089): 1 when the CPU has a CRC-32C instruction (SSE4.2, AArch64's CRC extension), else 0, asked once;
 * and the reflected register after `length` bytes, by that instruction. Call the second only after a 1. */
uint32_t ceesafe_crc32c_available(void);
uint32_t ceesafe_crc32c_update(uint32_t crc, const uint8_t *bytes, uint64_t length);
/* Crc32 (ADR 0194 §2.3): how many bytes at a time the CPU path takes, asked once: 1 with AArch64's CRC extension, 64
 * with x86-64's PCLMULQDQ and SSE4.1, else 0; and the reflected register (0xEDB88320) after `length` bytes. The
 * second is fast for a multiple of that answer, and called only after a nonzero one. */
uint32_t ceesafe_crc32_available(void);
uint32_t ceesafe_crc32_update(uint32_t crc, const uint8_t *bytes, uint64_t length);
/* Sha256 (ADR 0337): 1 when the CPU has the SHA-256 instructions (x86-64's SHA extensions, AArch64's SHA2), else 0,
 * asked once; and the eight words of `state` after compressing the `count` 64-byte blocks at `blocks`, by those
 * instructions. Call the second only after a 1. */
uint32_t ceesafe_sha256_available(void);
void ceesafe_sha256_compress(uint32_t *state, const uint8_t *blocks, uint64_t count);
/* ChaCha20-Poly1305 (ADR 0339): whether the runtime has its eight-block code here (AVX2 on x86-64, NEON on
 * AArch64), and RFC 8439's AEAD with it, in place, the key 32 bytes, the nonce 12 and the tag 16. lib/std's
 * ChaCha20Poly1305 calls the second and third only where the first said 1. */
uint32_t ceesafe_chacha20poly1305_available(void);
void ceesafe_chacha20poly1305_seal(const uint8_t *key, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, uint8_t *tag);
uint32_t ceesafe_chacha20poly1305_open(const uint8_t *key, const uint8_t *nonce, const uint8_t *aad,
    uint64_t aadLength, uint8_t *data, uint64_t length, const uint8_t *tag);
/* Montgomery multiplication (ADR 0340): whether the runtime has its kernels here (MULX and ADX on x86-64, columns on
 * AArch64), and out = a·b·R⁻¹ mod m and out = a²·R⁻¹ mod m on n limbs (1 to 128), least significant first. lib/std's
 * Montgomery calls the second and third only where the first said 1, with lengths it has checked. */
uint32_t ceesafe_montgomery_available(void);
void ceesafe_montgomery_multiply(
    uint64_t *out, const uint64_t *a, const uint64_t *b, const uint64_t *m, uint64_t m0, uint64_t n);
void ceesafe_montgomery_square(uint64_t *out, const uint64_t *a, const uint64_t *m, uint64_t m0, uint64_t n);

/* A wipe the C compiler keeps (ADR 0197 §2.1): `n` bytes at `p` set to zero, then a barrier that takes `p`, so the
 * stores are not removed as dead, with or without LTO. On every target, with no C library needed. */
void ceesafe_wipe(uint8_t *p, uint64_t n);
/* The freed-block scan (ADR 0197 §4.3; `ceesafec test --scan-freed`, CEESAFE_SCAN_FREED=1): while it is on, a freed
   block of every CeeSafe allocator is kept as it was at its free and never reused, and growth allocates, copies and
   frees for every allocator. ceesafe_freed_holds is 1 if a kept block holds the `n` bytes at `p`, else 0 (also while
   the scan is off). Hosted only; the freestanding runtime has no scan and answers 0. */
uint32_t ceesafe_freed_holds(const uint8_t *p, uint64_t n);
/* Turns the scan on from here (the test harness, for `ceesafec test --scan-freed`); a run that counts allocations. */
void ceesafe_scan_begin(void);

/* AES-256-GCM on the CPU's instructions (ADR 0135), for lib/std's Aes256Gcm. `available` is 1 when the CPU has AES
 * and carry-less multiply instructions; the other three are called only then. `schedule` is 304 bytes that `expand`
 * fills from a 32-byte key; `nonce` is 12 bytes and `tag` 16. Each reads and writes only the lengths it is given,
 * during the call, and keeps no pointer. `open` answers 1 with the plaintext in place, or 0 with `data` zeroed. */
uint32_t ceesafe_aes256gcm_available(void);
void ceesafe_aes256gcm_expand(const uint8_t *key, uint8_t *schedule);
void ceesafe_aes256gcm_seal(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, uint8_t *tag);
uint32_t ceesafe_aes256gcm_open(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, const uint8_t *tag);
/* AES-128-GCM (ADR 0305), for lib/std's Aes128Gcm: the same four, from a 16-byte key, with a schedule of 240 bytes
 * (the 11 round keys, then the GHASH key and three powers of it). */
uint32_t ceesafe_aes128gcm_available(void);
void ceesafe_aes128gcm_expand(const uint8_t *key, uint8_t *schedule);
void ceesafe_aes128gcm_seal(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, uint8_t *tag);
uint32_t ceesafe_aes128gcm_open(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, const uint8_t *tag);
void ceesafe_aes_encrypt_block(const uint8_t *schedule, uint32_t rounds, uint8_t *block);
void ceesafe_aes_ctr(const uint8_t *schedule, uint32_t rounds, const uint8_t *counter, uint8_t *data,
    uint64_t length);
void ceesafe_aes_cbc_encrypt(const uint8_t *schedule, uint32_t rounds, uint8_t *iv, uint8_t *data, uint64_t length);
void ceesafe_aes_cbc_decrypt(const uint8_t *schedule, uint32_t rounds, uint8_t *iv, uint8_t *data, uint64_t length);
void *ceesafe_dns_start(const uint8_t *host, uint64_t length, uint16_t port);
int32_t ceesafe_dns_poll(void *lookup);
uint32_t ceesafe_dns_count(void *lookup);
void ceesafe_dns_address(void *lookup, uint32_t index, uint8_t *bytes, uint32_t *family, uint32_t *scope);
void ceesafe_dns_end(void *lookup);
#if defined(_WIN32)
bool ceesafe_winsock_ready(void); /* Winsock started for the process (ceesafe_rt_io.c), for the resolver */
#endif
/* Sending a file (ADR 0051): a step of ceesafe_async_op_sendfile sends from `file` (a File: its int32_t descriptor), at
 * `offset`, at most `length` bytes, to `socket`: the count sent (0 at the file's end), a negated errno,
 * CEE_ASYNC_PENDING, or CEE_ASYNC_NO_SENDFILE where the system cannot (lib/std then copies through a buffer). The file's
 * own position is not used. ceesafe_file_read_at reads at most `length` bytes at `offset` (pread): the count, 0 at the
 * end, or a negated errno. */
#define CEE_ASYNC_NO_SENDFILE (INT64_MIN + 2)
int64_t ceesafe_async_op_sendfile(void *op, int32_t socket, const void *file, uint64_t offset, uint64_t length);
int64_t ceesafe_file_read_at(const void *file, uint8_t *buffer, uint64_t length, uint64_t offset);
/* Wall-clock time (ADR 0055): the system's real time, seconds since 1970-01-01T00:00:00Z (POSIX time) and the
 * nanoseconds (0 to 999999999) after them; 1970 itself if the system has no real-time clock. */
void ceesafe_clock_realtime(int64_t *seconds, uint32_t *nanoseconds);
/* Sets the system's real time (ADR 0311), to the POSIX time `seconds` and `nanoseconds` (0 to 999999999): 0, or a
 * negated errno (EPERM without the privilege, EINVAL for a time the system refuses, EOPNOTSUPP where it cannot). */
int64_t ceesafe_clock_set(int64_t seconds, uint32_t nanoseconds);
/* The local time zone's offset at `seconds` (ADR 0153): the seconds east of UTC, daylight saving included; 0 where the
 * system has no zone or cannot convert the time. */
int32_t ceesafe_clock_local_offset(int64_t seconds);
/* The local time zone's abbreviation at `seconds` (ADR 0351): `localtime_r`'s tm_zone written to `out`, its byte count
 * returned, when it is 1 to `room` bytes of printable ASCII; else 0, and lib/std writes the offset's numeric form.
 * Always 0 on Windows (no abbreviations); `UTC` in CosmoOS userland (no time zone, offset 0). */
uint32_t ceesafe_clock_local_zone_name(int64_t seconds, uint8_t *out, uint32_t room);
/* Message operations (ADR 0045): vectored sends now, datagram messages later (U6). Their record is larger than an
 * operation's and starts with the same header, so ceesafe_async_op_cancel takes either; it is lib/std's AsyncMsgOp's
 * first field. Before the first step, ceesafe_async_msg_part puts part `index` (< CEE_MSG_PARTS) in the record; the
 * runtime reads the pointer and length only during that call, and the kernel reads the bytes until the operation
 * completes. A step of ceesafe_async_op_sendv sends from the first `count` parts: a count >= 0 (it may stop inside any
 * part), a negated errno, or CEE_ASYNC_PENDING. */
#define CEE_MSG_PARTS 8u
typedef struct ceesafe_async_msg_op {
    uint64_t words[64];
} ceesafe_async_msg_op;
void ceesafe_async_msg_part(void *op, uint32_t index, const uint8_t *bytes, uint64_t length);
int64_t ceesafe_async_op_sendv(void *op, int32_t fd, uint32_t count);
/* More than CEE_MSG_PARTS parts (ADR 0314): before the first part, ceesafe_async_msg_list gives a stream send's record
 * `array`, room for `capacity` buffers of ceesafe_async_msg_buffer_size() bytes each (an iovec or a WSABUF), which the
 * caller owns and keeps until the operation is complete. ceesafe_async_msg_part then puts part `index` (< capacity)
 * there, and ceesafe_async_op_sendv sends from it. A step gives the kernel at most the system's IOV_MAX parts (1024 on
 * Windows), a partial send past that. Not for datagrams: the array's address is kept in their control area. */
void ceesafe_async_msg_list(void *op, void *array, uint32_t capacity);
uint32_t ceesafe_async_msg_buffer_size(void);
/* UDP (ADR 0050). ceesafe_async_udp_bind makes a nonblocking datagram socket bound to the address, with the CEE_UDP_*
 * flags and the buffer sizes (0: the system's): its descriptor, or a negated errno (EOPNOTSUPP for an option the
 * platform lacks; CosmoOS userland has no UDP). On Windows the port-unreachable reports on receive are off
 * (SIO_UDP_CONNRESET).
 * A datagram send uses a message record: its parts (ceesafe_async_msg_part), then ceesafe_async_msg_send_to with the
 * destination, the socket's family (an IPv4 destination of an IPv6 socket is sent IPv4-mapped), an optional source
 * address (`from_family` 0: the system's choice), the ECN bits (0: not set) and a segment size (0: one datagram), then
 * steps of ceesafe_async_op_sendmsg: the bytes sent (the whole datagram, or every segment), a negated errno (EMSGSIZE as
 * EINVAL), CEE_ASYNC_PENDING, or CEE_ASYNC_NO_SEGMENTS where the system cannot send segments in one call (lib/std then
 * sends them one by one).
 * A receive: steps of ceesafe_async_op_recvmsg into `buffer`, the datagram's length in it; then
 * ceesafe_async_msg_address gives the peer (`which` 0) or the local address it arrived at (1, with
 * CEE_UDP_RECEIVE_LOCAL; its port 0): (family << 16) | port with the 16 bytes and the scope written, or -1 if there is
 * none; and ceesafe_async_msg_flags gives bit 0 for a truncated datagram and the ECN bits in bits 8-9.
 * ceesafe_async_udp_send and ceesafe_async_udp_recv are the same without a record or a wait, one call each: a count,
 * CEE_ASYNC_WOULD_BLOCK or a negated errno; the receive writes the peer's bytes and scope and, in `info`, the family,
 * the port and the truncation bit ((family << 24) | (truncated << 16) | port). For code that runs its own wait loop,
 * as the interpreter does. */
#define CEE_UDP_REUSE_ADDRESS 1u
#define CEE_UDP_REUSE_PORT 2u
#define CEE_UDP_V6_ONLY 4u
#define CEE_UDP_RECEIVE_ECN 8u
#define CEE_UDP_RECEIVE_LOCAL 16u
#define CEE_ASYNC_NO_SEGMENTS (INT64_MIN + 3)
int64_t ceesafe_async_udp_bind(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope, uint32_t flags,
                               uint32_t send_buffer, uint32_t receive_buffer);
void ceesafe_async_msg_send_to(void *op, uint32_t socket_family, uint32_t family, const uint8_t *bytes, uint16_t port,
                               uint32_t scope, uint32_t from_family, const uint8_t *from_bytes, uint32_t ecn,
                               uint32_t segment);
int64_t ceesafe_async_op_sendmsg(void *op, int32_t fd, uint32_t count);
int64_t ceesafe_async_op_recvmsg(void *op, int32_t fd, uint8_t *buffer, uint64_t length);
/* ICMP echo (ADR 0301). ceesafe_async_ping_open makes a nonblocking ICMP (family 4) or ICMPv6 (6) datagram socket, the
   kind a normal user may open on macOS and Linux (within net.ipv4.ping_group_range): echo requests are sent on it with
   ceesafe_async_msg_send_to and ceesafe_async_op_sendmsg, and its echo replies received with
   ceesafe_async_op_recvmsg, as UDP's datagrams are. -EOPNOTSUPP where the system has no such socket (the BSDs,
   Windows for now, CosmoOS); -EACCES where it refuses this user. */
int64_t ceesafe_async_ping_open(uint32_t family);
int64_t ceesafe_async_msg_address(void *op, uint32_t which, uint8_t *bytes, uint32_t *scope);
uint32_t ceesafe_async_msg_flags(void *op);
int64_t ceesafe_async_udp_send(int32_t fd, const uint8_t *data, uint64_t length, uint32_t socket_family, uint32_t family,
                               const uint8_t *bytes, uint16_t port, uint32_t scope);
int64_t ceesafe_async_udp_recv(int32_t fd, uint8_t *buffer, uint64_t length, uint8_t *bytes, uint32_t *scope,
                               uint32_t *info);
#if defined(_WIN32)
/* Windows sockets (L1 A4a): a descriptor from CEE_SOCKET_BASE up names a SOCKET in ceesafe_rt_io.c's table, so
 * lib/std's i32 descriptors never hold a truncated handle; below it, a C runtime file descriptor.
 * ceesafe_socket_handle gives the SOCKET, or INVALID_SOCKET (~0) for an id that names none. */
#define CEE_SOCKET_BASE 0x40000000
uintptr_t ceesafe_socket_handle(int32_t id);
/* The executor's readiness (L1 A4b): ceesafe_socket_select has the socket signal `event` for every network event
 * (WSAEventSelect; a call only when that changes), and ceesafe_socket_unselect detaches every socket that signals
 * `event`, before the executor closes it. */
void ceesafe_socket_select(int32_t id, void *event);
void ceesafe_socket_unselect(void *event);
/* IOCP (ADR 0035): ceesafe_socket_associate ties the socket to `port` once, for life: 1 if it is (now or before),
 * 0 if it is another port's (it is then used by readiness), -1 on failure. ceesafe_socket_adopt gives a new SOCKET
 * an id (closing it if the table cannot grow: -1), recording `port` if it is already tied to one (else NULL);
 * ceesafe_socket_errno is a Winsock error as an errno. */
int32_t ceesafe_socket_associate(int32_t id, void *port);
int32_t ceesafe_socket_adopt(uintptr_t s, void *port);
int32_t ceesafe_socket_errno(int error);
/* ADR 0289: how many times an id was closed, and its close only if that count has not moved since (1 closed, 0 left). */
uint32_t ceesafe_socket_closes(int32_t id);
int64_t ceesafe_socket_close_unmoved(int32_t id, uint32_t closes);
#endif
/* Dotted IPv4 text to its four bytes; false if malformed (the TCP calls' own check, for completion-based connects). */
bool ceesafe_ipv4_address(cee_str text, uint8_t out[4]);
/* ADR 0044: a socket address as the runtime passes it between its files: family 4 or 6, the port, an IPv6 scope id,
 * and the address bytes in network order (4 or 16 of them). lib/std's SocketAddress crosses as these fields. */
typedef struct ceesafe_endpoint {
    uint32_t family;
    uint16_t port;
    uint32_t scope;
    uint8_t bytes[16];
} ceesafe_endpoint;
/* An IPv4 or IPv6 address's text (no port, no zone) and a port as an endpoint; false if malformed. */
bool ceesafe_endpoint_parse(cee_str text, uint16_t port, ceesafe_endpoint *out);
/* The fields as an endpoint; false unless the family is 4 or 6. */
bool ceesafe_endpoint_make(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope, ceesafe_endpoint *out);
/* The endpoint as the platform's sockaddr in `out` (`room` bytes: a sockaddr_in6 fits): its length, 0 if it does not
 * fit or the platform has no such family. */
uint32_t ceesafe_endpoint_sockaddr(const ceesafe_endpoint *e, void *out, uint32_t room);
/* A sockaddr (IPv4 or IPv6) as an endpoint, an IPv4-mapped address as IPv4; false for another family. And an endpoint
 * as the sockaddr of a socket of `socket_family`: an IPv4 endpoint IPv4-mapped for an IPv6 socket. */
bool ceesafe_endpoint_from_sockaddr(const void *address, ceesafe_endpoint *out);
uint32_t ceesafe_endpoint_sockaddr_for(const ceesafe_endpoint *e, uint32_t socket_family, void *out, uint32_t room);
/* A new socket of the endpoint's family for TCP (macOS: SO_NOSIGPIPE), or a negated errno. POSIX only; Windows makes
 * its overlapped sockets itself. */
int64_t ceesafe_tcp_socket_for(const ceesafe_endpoint *e);
/* Listen options (ListenOptions): the flags' bits; a backlog of 0 is SOMAXCONN. */
#define CEE_LISTEN_REUSE_ADDRESS 1u
#define CEE_LISTEN_REUSE_PORT 2u
#define CEE_LISTEN_V6_ONLY 4u
/* Stream options (AsyncTcpStream's setters): the value is 0/1 for NO_DELAY, the idle seconds or -1 (off) for
 * KEEP_ALIVE (0: on, the system's idle time), the size for the buffers, and the seconds or -1 (the default) for LINGER. */
#define CEE_SOCKET_OPTION_NO_DELAY 1u
#define CEE_SOCKET_OPTION_KEEP_ALIVE 2u
#define CEE_SOCKET_OPTION_SEND_BUFFER 3u
#define CEE_SOCKET_OPTION_RECEIVE_BUFFER 4u
#define CEE_SOCKET_OPTION_LINGER 5u
int64_t ceesafe_async_tcp_listen_at(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope,
                                    uint32_t backlog, uint32_t flags);
int64_t ceesafe_async_tcp_connect_at(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope);
int64_t ceesafe_async_tcp_connect_endpoint(const ceesafe_endpoint *e);
int64_t ceesafe_async_op_connect_at(void *op, uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope);
/* Virtio sockets (ADR 0292, Linux; EAFNOSUPPORT elsewhere): a listening socket, a connection started (connected once
 * writable and ceesafe_async_tcp_connected is 0), a task's connect step, and a socket's own or peer's CID and port. */
int64_t ceesafe_async_vsock_listen(uint32_t cid, uint32_t port, uint32_t backlog);
int64_t ceesafe_async_vsock_connect(uint32_t cid, uint32_t port);
int64_t ceesafe_async_op_vsock_connect(void *op, uint32_t cid, uint32_t port);
int64_t ceesafe_async_vsock_name(int32_t fd, uint32_t peer, uint32_t *cid, uint32_t *port);
/* Unix domain sockets (ADR 0298, POSIX; EAFNOSUPPORT on Windows and CosmoOS): a socket listening on a path, a
 * connection started (connected once writable and ceesafe_async_tcp_connected is 0), a task's connect step, the peer's
 * effective user id, and the removal of a listener's file. A path is `length` bytes without a terminator. */
int64_t ceesafe_async_unix_listen(const uint8_t *path, uint64_t length, uint32_t backlog);
int64_t ceesafe_async_unix_connect(const uint8_t *path, uint64_t length);
/* Unix datagram sockets (ADR 0347): make (bound to a path when its length > 0), connect, send to a path, receive. */
int64_t ceesafe_async_unix_datagram(const uint8_t *path, uint64_t length);
int64_t ceesafe_async_unix_datagram_connect(int32_t fd, const uint8_t *path, uint64_t length);
int64_t ceesafe_async_unix_send_to(int32_t fd, const uint8_t *bytes, uint64_t length, const uint8_t *path,
                                   uint64_t path_length);
int64_t ceesafe_async_unix_recv(int32_t fd, uint8_t *buffer, uint64_t length, uint32_t *truncated);
int64_t ceesafe_async_op_unix_send_to(void *op, int32_t fd, const uint8_t *bytes, uint64_t length,
                                      const uint8_t *path, uint64_t path_length);
int64_t ceesafe_async_op_unix_recv(void *op, int32_t fd, uint8_t *buffer, uint64_t length, uint32_t *truncated);
int64_t ceesafe_async_op_unix_connect(void *op, const uint8_t *path, uint64_t length);
int64_t ceesafe_async_unix_peer_user(int32_t fd, uint32_t *user);
int64_t ceesafe_async_unix_unlink(const uint8_t *path, uint64_t length);
/* Virtual network interfaces (ADR 0300, ceesafe_rt_vnet.c; macOS's vmnet, -EOPNOTSUPP elsewhere). start: mode 1000
 * shared, 1001 host-only, 1002 bridged; flags 1 isolated, 2 the program's own MAC (`mac`, 6 bytes); `text` is the
 * bridged interface's name or "START END MASK" (may be empty); writes 24 bytes of `info` (MAC, 2 zero, MTU u32, largest
 * packet u32, the host's address, the mask) and returns a handle. read: one frame into `into`, its length, 0 when none
 * waits. wait: 1 when packets became available since the last wait, 0 after `timeout_ms`. bridgeable: the interface
 * names, each ended by a zero byte, and the length they need. Errors are negated errnos (EACCES: refused). */
int64_t ceesafe_vnet_start(uint32_t mode, uint32_t flags, const uint8_t *text, uint64_t text_length, const uint8_t *mac,
                           uint8_t *info);
int64_t ceesafe_vnet_read(int64_t handle, uint8_t *into, uint64_t capacity);
int64_t ceesafe_vnet_write(int64_t handle, const uint8_t *frame, uint64_t length);
int64_t ceesafe_vnet_wait(int64_t handle, uint32_t timeout_ms);
void ceesafe_vnet_stop(int64_t handle);
int64_t ceesafe_vnet_bridgeable(uint8_t *into, uint64_t capacity);
/* macOS virtual machines (ADR 0309, ceesafe_rt_vz.c; Virtualization.framework on Apple silicon, -EOPNOTSUPP
 * elsewhere). Errors are negated errnos (EACCES: no com.apple.security.virtualization; EINVAL: refused by the
 * framework), the framework's text left as the calling thread's message (ceesafe_vz_message: its length, the bytes
 * when they fit). image_load (a file) and image_latest (the newest this Mac supports, fetched without the image) write
 * `info`: flags (u32, 1: requirements present), the least CPUs (u32), the least memory in MiB (u64), the lengths
 * (u32) of the URL or path, the version text and the hardware model, 4 zero, then those bytes; the result is the
 * length it needs. platform_create makes the auxiliary storage file and writes the identity (the runtime's layout),
 * its length the result. create takes a configuration as macvm.cee encodes it and returns a handle. control: 1
 * start, 2 request stop, 3 stop, 4 pause, 5 resume, 6 save to `path`, 7 restore from it. state: VZVirtualMachineState.
 * wait (UINT32_MAX: no limit) and run (window 1: a window of `title`; 0: none; the main thread) give the stop: 0 none
 * yet, 1 the guest shut down, 2 stopped, 3 an error (its text the message). install_poll: the progress in millionths
 * while it runs, 1000001 once it has ended well. close stops the machine and waits. */
int64_t ceesafe_vz_image_load(const uint8_t *path, uint64_t length, uint8_t *info, uint64_t capacity);
int64_t ceesafe_vz_image_latest(uint8_t *info, uint64_t capacity);
int64_t ceesafe_vz_platform_create(const uint8_t *aux, uint64_t aux_length, const uint8_t *model, uint64_t model_length,
                                   uint8_t *identity, uint64_t capacity);
int64_t ceesafe_vz_create(const uint8_t *bytes, uint64_t length);
int64_t ceesafe_vz_install_begin(int64_t handle, const uint8_t *ipsw, uint64_t length);
int64_t ceesafe_vz_install_poll(int64_t handle, uint32_t timeout_ms);
int64_t ceesafe_vz_control(int64_t handle, uint32_t what, const uint8_t *path, uint64_t length);
int64_t ceesafe_vz_state(int64_t handle);
int64_t ceesafe_vz_wait(int64_t handle, uint32_t timeout_ms);
int64_t ceesafe_vz_run(int64_t handle, uint32_t window, const uint8_t *title, uint64_t length, uint32_t width,
                       uint32_t height);
void ceesafe_vz_close(int64_t handle);
int64_t ceesafe_vz_message(uint8_t *into, uint64_t capacity);
/* ADR 0310: the machine's screen and input, while it is in run (a window, or one off screen). screenshot: the guest's
 * display as RGBA rows from the top into `pixels` when `capacity` holds width * height * 4 bytes (else nothing is
 * written); the result (width << 32) | height. input: 1 a key (a its macOS virtual key code, b MacModifiers' bits, c 1
 * down or 0 up), 2 the pointer to (a, b) in the display's pixels, 3 a button (a: 0 left, 1 right, 2 middle; b 1
 * down), 4 a scroll of (a, b) lines (b < 0 down; -EOPNOTSUPP: the view takes none); 0 or a negated errno. */
int64_t ceesafe_vz_screenshot(int64_t handle, uint8_t *pixels, uint64_t capacity);
int64_t ceesafe_vz_input(int64_t handle, uint32_t kind, int64_t a, int64_t b, int64_t c);
/* ADR 0318: drops on and drags out of the machine's window, any thread. next_drop: the next drop's paths, each
 * followed by a zero byte, into `buffer`: their length, 0 for none, a length over `capacity` leaving it queued.
 * offer_drag: the items the next drag out holds (kind 0 paths, 1 promises; ADR 0315's encoding), count 0 for none.
 * next_promise: a promise's path (no zero byte) and fields id, drag, index, folder, as next_drop's. keep_promise: the
 * target told. next_drag_end: 1 dropped, 0 not, -1 none, the drag's number at *drag. */
int64_t ceesafe_vz_next_drop(int64_t handle, uint8_t *buffer, uint64_t capacity);
int64_t ceesafe_vz_offer_drag(int64_t handle, int32_t kind, const uint8_t *items, uint64_t length, uint32_t count);
int64_t ceesafe_vz_next_promise(int64_t handle, uint64_t *fields, uint8_t *buffer, uint64_t capacity);
int64_t ceesafe_vz_keep_promise(int64_t handle, uint64_t id, int32_t written);
int64_t ceesafe_vz_next_drag_end(int64_t handle, uint64_t *drag);
/* ADR 0312: a machine's console ports, by name. port_read: what the guest wrote, at most `capacity` bytes, waiting up
 * to timeout_ms (0 when none came); port_write: bytes for the guest, buffered (up to 1 MiB, -ENOSPC); port_open: 1
 * when a program in the guest holds the port, else 0. -ENOENT for a name that is not a port. */
int64_t ceesafe_vz_port_read(int64_t handle, const uint8_t *name, uint64_t length, uint8_t *into, uint64_t capacity,
                             uint32_t timeout_ms);
int64_t ceesafe_vz_port_write(int64_t handle, const uint8_t *name, uint64_t length, const uint8_t *bytes,
                              uint64_t count);
int64_t ceesafe_vz_port_open(int64_t handle, const uint8_t *name, uint64_t length);
/* The host's USB devices (ADR 0322, ceesafe_rt_usb.c; IOKit on macOS, -EOPNOTSUPP elsewhere). list: per device its
 * location (u64), vendor, product, release (u16 each), class, speed, claimed (u8 each), then its name, maker and serial
 * each ended by a zero byte, little-endian; the length it needs, written when it fits. open (capture 1: taken from its
 * system drivers, root) and claim give handles; descriptor: index -1 the device's, else a configuration's whole, its
 * length; control: an 8-byte setup packet; transfer: by endpoint address (bit 7 in), bulk or interrupt. Errors are
 * negated errnos: EACCES a driver has it, EPERM capture refused, ENOTCONN unplugged, EPIPE stalled, ETIMEDOUT. */
int64_t ceesafe_usb_list(uint8_t *buffer, uint64_t capacity);
int64_t ceesafe_usb_open(uint64_t location, int32_t capture);
int64_t ceesafe_usb_descriptor(int64_t handle, int32_t index, uint8_t *buffer, uint64_t capacity);
int64_t ceesafe_usb_set_configuration(int64_t handle, uint32_t value);
int64_t ceesafe_usb_control(int64_t handle, const uint8_t *setup, uint8_t *data, uint64_t length, uint32_t timeout_ms);
int64_t ceesafe_usb_reset(int64_t handle);
int64_t ceesafe_usb_claim(int64_t handle, uint32_t number, uint32_t alternate);
int64_t ceesafe_usb_transfer(int64_t handle, uint32_t endpoint, uint8_t *data, uint64_t length, uint32_t timeout_ms);
int64_t ceesafe_usb_clear_stall(int64_t handle, uint32_t endpoint);
void ceesafe_usb_release(int64_t handle);
void ceesafe_usb_close(int64_t handle);
/* A socket's own (peer 0) or its peer's (peer 1) address: its 16 bytes and scope written, the result
 * (family << 16) | port, or a negated errno. IPv4-mapped IPv6 addresses are reported as IPv4. */
int64_t ceesafe_async_socket_name(int32_t fd, uint32_t peer, uint8_t *bytes, uint32_t *scope);
int64_t ceesafe_async_socket_option(int32_t fd, uint32_t option, int64_t value);
int64_t ceesafe_async_shutdown_read(int32_t fd);
/* An interface's index by name (an IPv6 zone), 0 if there is none or the platform cannot say. */
uint32_t ceesafe_interface_index(const uint8_t *name, uint64_t length);
int64_t ceesafe_async_tcp_listen(const uint8_t *address, uint64_t length, uint16_t port);
int64_t ceesafe_async_tcp_port(int32_t fd);
int64_t ceesafe_async_tcp_accept(int32_t fd);
int64_t ceesafe_async_tcp_connect(const uint8_t *address, uint64_t length, uint16_t port);
int64_t ceesafe_async_tcp_connected(int32_t fd);
int64_t ceesafe_async_read(int32_t fd, uint8_t *buffer, uint64_t length);
/* ADR 0287: what has arrived, copied without taking it and without waiting (MSG_PEEK | MSG_DONTWAIT): the count
   (0: the peer has ended its writing), CEE_ASYNC_WOULD_BLOCK when nothing has, or a negated errno. */
int64_t ceesafe_async_peek(int32_t fd, uint8_t *buffer, uint64_t length);
/* POSIX: closes `fd` after bumping its close epoch, which the edge-triggered reactor checks (c-backend.md §6); every
   close in the runtime goes through it. ceesafe_fd_closing bumps the epoch alone. */
int ceesafe_fd_close(int32_t fd);
void ceesafe_fd_closing(int32_t fd);
uint32_t ceesafe_fd_epoch(int32_t fd);
int64_t ceesafe_async_send(int32_t fd, const uint8_t *bytes, uint64_t length);
int64_t ceesafe_async_shutdown_write(int32_t fd);
void ceesafe_async_close(int32_t fd);
/* ADR 0297: `AsyncTcpListener.stopAccepting`. The listener's socket is closed under its number, which points at the
   process's placeholder (ceesafe_listener_placeholder: the read end of a pipe whose writer is closed) until the
   listener's drop; this executor's tasks waiting on the number, and its run's other workers', run again. 0, or a
   negated errno (-EOPNOTSUPP on Windows, CosmoOS and freestanding). POSIX only: the placeholder and the dup2. */
int64_t ceesafe_async_listener_stop(int32_t fd);
int32_t ceesafe_listener_placeholder(void);
int64_t ceesafe_async_listener_retire(int32_t fd, int32_t placeholder);
/* Waits up to `timeout` ms (-1: no limit) for any of `count` descriptors: `events` 1 readable, 2 writable; `ready`
 * receives each one's readiness the same way. The count ready, 0 on timeout, or a negated errno. For the interpreter,
 * which has no executor of its own descriptors (src/host). */
int64_t ceesafe_async_poll(const int32_t *fds, const uint32_t *events, uint32_t *ready, uint64_t count, int64_t timeout);
int64_t ceesafe_async_write(int32_t fd, const uint8_t *bytes, uint64_t length);

#endif /* CEESAFE_RT_H */

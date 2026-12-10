/* ADR 0340 §7's experiment: a 1024-bit Montgomery exponentiation with four row kernels (portable with n at run time,
 * portable with n = 16, MULX/ADCX/ADOX assembly, columns in three registers) against OpenSSL's
 * BN_mod_exp_mont_consttime; every result is checked against OpenSSL's BN_mod_exp. Not part of the build.
 *   cc -O2 -I<openssl>/include montgomery_bench.c -L<openssl>/lib -lcrypto && ./a.out 300
 * The assembly kernel is x86-64 only (BMI2, ADX); elsewhere remove it, as §7's M1 run did. */
// Montgomery exponentiation, 1024 bits (16 limbs), CIOS with rows t[i..i+17] += x * y, four row kernels:
//   dyn   portable __int128, n known only at run time (ceetls's shape)
//   fix   portable __int128, n = 16 at compile time (unrollable)
//   adx   MULX + ADCX/ADOX inline assembly, 16 limbs unrolled
//   ossl  OpenSSL's BN_mod_exp_mont_consttime, for reference
#define _GNU_SOURCE
#include <openssl/bn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define N 16
typedef unsigned __int128 u128;

static void row_dyn(uint64_t *t, const uint64_t *x, uint64_t y, size_t n) {
    uint64_t c = 0;
    for (size_t j = 0; j < n; j++) {
        u128 p = (u128)x[j] * y + t[j] + c;
        t[j] = (uint64_t)p;
        c = (uint64_t)(p >> 64);
    }
    u128 s = (u128)t[n] + c;
    t[n] = (uint64_t)s;
    t[n + 1] += (uint64_t)(s >> 64);
}

static inline void row_fix(uint64_t *t, const uint64_t *x, uint64_t y) {
    uint64_t c = 0;
    for (size_t j = 0; j < N; j++) {
        u128 p = (u128)x[j] * y + t[j] + c;
        t[j] = (uint64_t)p;
        c = (uint64_t)(p >> 64);
    }
    u128 s = (u128)t[N] + c;
    t[N] = (uint64_t)s;
    t[N + 1] += (uint64_t)(s >> 64);
}

#define STEP(j) \
    "mulx " #j "*8(%[x]), %%r9, %%r10\n\t" \
    "mov " #j "*8(%[t]), %%r11\n\t" \
    "adcx %%r9, %%r11\n\t" \
    "adox %%r8, %%r11\n\t" \
    "mov %%r11, " #j "*8(%[t])\n\t" \
    "mov %%r10, %%r8\n\t"

__attribute__((target("bmi2,adx"))) static inline void row_adx(uint64_t *t, const uint64_t *x, uint64_t y) {
    __asm__ volatile(
        "xor %%r8d, %%r8d\n\t"
        STEP(0) STEP(1) STEP(2) STEP(3) STEP(4) STEP(5) STEP(6) STEP(7)
        STEP(8) STEP(9) STEP(10) STEP(11) STEP(12) STEP(13) STEP(14) STEP(15)
        "mov $0, %%r9\n\t"
        "mov 128(%[t]), %%r11\n\t"
        "adcx %%r9, %%r11\n\t"
        "adox %%r8, %%r11\n\t"
        "mov %%r11, 128(%[t])\n\t"
        "mov 136(%[t]), %%r11\n\t"
        "adcx %%r9, %%r11\n\t"
        "adox %%r9, %%r11\n\t"
        "mov %%r11, 136(%[t])\n\t"
        :
        : [t] "r"(t), [x] "r"(x), "d"(y)
        : "r8", "r9", "r10", "r11", "cc", "memory");
}

typedef struct { uint64_t m[N], m0; } Mod;

static void final_sub(uint64_t *out, const uint64_t *t, const Mod *M) {
    // t[0..N] (t[N] 0 or 1) minus m if t >= m, in constant time.
    uint64_t d[N], borrow = 0;
    for (int j = 0; j < N; j++) {
        u128 s = (u128)t[j] - M->m[j] - borrow;
        d[j] = (uint64_t)s;
        borrow = (uint64_t)(s >> 64) & 1;
    }
    uint64_t keep = (uint64_t)0 - (uint64_t)((t[N] == 0) & (borrow == 1)); // all ones: t < m
    for (int j = 0; j < N; j++) out[j] = (t[j] & keep) | (d[j] & ~keep);
}

#define MONTMUL(NAME, ROW)                                                       \
    static void NAME(uint64_t *out, const uint64_t *a, const uint64_t *b, const Mod *M) { \
        uint64_t t[2 * N + 2];                                                    \
        memset(t, 0, sizeof t);                                                   \
        for (int i = 0; i < N; i++) {                                             \
            ROW(t + i, a, b[i]);                                                  \
            uint64_t q = t[i] * M->m0;                                            \
            ROW(t + i, M->m, q);                                                  \
        }                                                                         \
        final_sub(out, t + N, M);                                                 \
    }
#define ROW_DYN(t, x, y) row_dyn(t, x, y, n_runtime)
static volatile size_t n_vol = N;
static size_t n_runtime;
MONTMUL(mm_dyn, ROW_DYN)
MONTMUL(mm_fix, row_fix)
__attribute__((target("bmi2,adx"))) MONTMUL(mm_adx, row_adx)


// Product scanning (FIPS Montgomery): columns accumulated in three registers, no row traffic through memory.
#define MAC3(x, y) do { u128 p_ = (u128)(x) * (y); u128 s_ = (u128)c0 + (uint64_t)p_; c0 = (uint64_t)s_; \
    s_ = (u128)c1 + (uint64_t)(p_ >> 64) + (uint64_t)(s_ >> 64); c1 = (uint64_t)s_; c2 += (uint64_t)(s_ >> 64); } while (0)
static void mm_comba(uint64_t *out, const uint64_t *a, const uint64_t *b, const Mod *M) {
    uint64_t q[N], t[N + 1];
    uint64_t c0 = 0, c1 = 0, c2 = 0;
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < i; j++) { MAC3(a[j], b[i - j]); MAC3(q[j], M->m[i - j]); }
        MAC3(a[i], b[0]);
        q[i] = c0 * M->m0;
        MAC3(q[i], M->m[0]);
        c0 = c1; c1 = c2; c2 = 0;
    }
    for (int i = N; i < 2 * N - 1; i++) {
        for (int j = i - N + 1; j < N; j++) { MAC3(a[j], b[i - j]); MAC3(q[j], M->m[i - j]); }
        t[i - N] = c0;
        c0 = c1; c1 = c2; c2 = 0;
    }
    t[N - 1] = c0; t[N] = c1;
    final_sub(out, t, M);
}

typedef void (*MM)(uint64_t *, const uint64_t *, const uint64_t *, const Mod *);

// base^e mod m, base and result in Montgomery form, 5-bit fixed window, constant-time table select.
static void power(MM mm, uint64_t *out, const uint64_t *base, const uint64_t *e, const uint64_t *oneM, const Mod *M) {
    static uint64_t table[32][N];
    memcpy(table[0], oneM, sizeof table[0]);
    memcpy(table[1], base, sizeof table[1]);
    for (int i = 2; i < 32; i++) mm(table[i], table[i - 1], base, M);
    uint64_t acc[N], tmp[N], chosen[N];
    memcpy(acc, oneM, sizeof acc);
    int bits = 64 * N;
    for (int w = (bits + 4) / 5 - 1; w >= 0; w--) {
        for (int k = 0; k < 5; k++) { mm(tmp, acc, acc, M); memcpy(acc, tmp, sizeof acc); }
        uint64_t digit = 0;
        for (int k = 0; k < 5; k++) {
            int at = 5 * w + k;
            if (at < bits) digit |= ((e[at / 64] >> (at % 64)) & 1) << k;
        }
        memset(chosen, 0, sizeof chosen);
        for (uint64_t i = 0; i < 32; i++) {
            uint64_t mask = (uint64_t)0 - (uint64_t)((digit ^ i) == 0);
            for (int j = 0; j < N; j++) chosen[j] |= table[i][j] & mask;
        }
        mm(tmp, acc, chosen, M);
        memcpy(acc, tmp, sizeof acc);
    }
    memcpy(out, acc, sizeof acc);
}

static uint64_t rnd64(void) { return ((uint64_t)rand() << 42) ^ ((uint64_t)rand() << 21) ^ (uint64_t)rand(); }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void tobn(BIGNUM *b, const uint64_t *x) {
    unsigned char be[8 * N];
    for (int i = 0; i < N; i++) for (int k = 0; k < 8; k++) be[8 * N - 1 - (8 * i + k)] = (unsigned char)(x[i] >> (8 * k));
    BN_bin2bn(be, sizeof be, b);
}
static void frombn(uint64_t *x, const BIGNUM *b) {
    unsigned char be[8 * N];
    BN_bn2binpad(b, be, sizeof be);
    for (int i = 0; i < N; i++) { x[i] = 0; for (int k = 0; k < 8; k++) x[i] |= (uint64_t)be[8 * N - 1 - (8 * i + k)] << (8 * k); }
}

int main(int argc, char **argv) {
    n_runtime = n_vol;
    int rounds = argc > 1 ? atoi(argv[1]) : 400;
    srand(7);
    BN_CTX *ctx = BN_CTX_new();
    BIGNUM *bm = BN_new(), *bb = BN_new(), *be = BN_new(), *br = BN_new(), *bR = BN_new(), *tmp = BN_new();
    Mod M;
    for (int i = 0; i < N; i++) M.m[i] = rnd64();
    M.m[N - 1] |= 1ull << 63; M.m[0] |= 1;
    uint64_t inv = 1; for (int k = 0; k < 6; k++) inv *= 2 - M.m[0] * inv; M.m0 = (uint64_t)0 - inv;
    tobn(bm, M.m);
    BN_one(bR); BN_lshift(bR, bR, 64 * N);
    uint64_t base[N], e[N], baseM[N], oneM[N], R2[N];
    for (int i = 0; i < N; i++) { base[i] = rnd64(); e[i] = rnd64(); }
    base[N - 1] >>= 1;
    tobn(bb, base); tobn(be, e);
    BN_mod_mul(tmp, bR, bR, bm, ctx); frombn(R2, tmp);           // R^2 mod m
    BN_mod(tmp, bR, bm, ctx); frombn(oneM, tmp);                 // R mod m
    BN_mod_exp(br, bb, be, bm, ctx);                             // expected
    uint64_t expect[N]; frombn(expect, br);
    MM kinds[4] = {mm_dyn, mm_fix, mm_adx, mm_comba};
    const char *names[4] = {"dyn (runtime n, portable)", "fix (n = 16, portable)", "adx (MULX/ADCX/ADOX asm)", "comba (columns, portable)"};
    double ms[5];
    for (int k = 0; k < 4; k++) {
        uint64_t r[N], one[N] = {1};
        kinds[k](baseM, base, R2, &M);
        power(kinds[k], r, baseM, e, oneM, &M);
        uint64_t plain[N]; kinds[k](plain, r, one, &M);
        if (memcmp(plain, expect, sizeof plain)) { printf("%s: WRONG RESULT\n", names[k]); return 1; }
        double best = 1e9;
        for (int rep = 0; rep < 5; rep++) {
            double t0 = now();
            for (int i = 0; i < rounds; i++) power(kinds[k], r, baseM, e, oneM, &M);
            double t = (now() - t0) / rounds * 1e3; if (t < best) best = t;
        }
        ms[k] = best;
    }
    BN_MONT_CTX *mont = BN_MONT_CTX_new(); BN_MONT_CTX_set(mont, bm, ctx);
    BN_set_flags(be, BN_FLG_CONSTTIME);
    BN_mod_exp_mont_consttime(tmp, bb, be, bm, ctx, mont);
    if (BN_cmp(tmp, br)) { printf("ossl: WRONG\n"); return 1; }
    double best = 1e9;
    for (int rep = 0; rep < 5; rep++) {
        double t0 = now();
        for (int i = 0; i < rounds; i++) BN_mod_exp_mont_consttime(tmp, bb, be, bm, ctx, mont);
        double t = (now() - t0) / rounds * 1e3; if (t < best) best = t;
    }
    ms[4] = best;
    printf("all results match; ms per 1024-bit exponentiation (best of 5):\n");
    for (int k = 0; k < 4; k++) printf("  %-28s %.4f  (x%.2f over dyn)\n", names[k], ms[k], ms[0] / ms[k]);
    printf("  %-28s %.4f  (x%.2f over dyn)\n", "OpenSSL consttime", ms[4], ms[0] / ms[4]);
    return 0;
}

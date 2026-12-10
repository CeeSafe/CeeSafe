/* ADR 0340 §7: a Montgomery row from _mulx_u64 and two _addcarryx_u64 chains, to see what the C compilers make of
 * it: `cc -O2 -S -o - intrinsics_row.c | grep -E "adcx|adox|adc"`. gcc 12 and clang 14 give no ADCX and no ADOX. */
#include <immintrin.h>
#include <stdint.h>
// t[0..16] += x[0..16] * y, with the intrinsics: two chains written out (lo through c1, hi through c2).
__attribute__((target("bmi2,adx"))) void row_intr(uint64_t *t, const uint64_t *x, uint64_t y) {
    unsigned char c1 = 0, c2 = 0;
    unsigned long long prev = 0, lo, hi, r;
    for (int j = 0; j < 16; j++) {
        lo = _mulx_u64(x[j], y, &hi);
        c1 = _addcarryx_u64(c1, t[j], lo, &r);
        c2 = _addcarryx_u64(c2, r, prev, &r);
        t[j] = r;
        prev = hi;
    }
    c1 = _addcarryx_u64(c1, t[16], 0, &r);
    c2 = _addcarryx_u64(c2, r, prev, &r);
    t[16] = r;
    t[17] += (uint64_t)c1 + c2;
}

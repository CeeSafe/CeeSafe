/* What vectors.h declares, for the program tools/cbind_check.py builds over its binding (ADR 0304). */
#include "vectors.h"

static struct vx_regs regs;

int32_t vx_set(int32_t reg, vx_uchar16_t value) {
    if (reg < 0 || reg >= 2) {
        return -1;
    }
    regs.q[reg] = value;
    regs.last = value;
    regs.count += 1;
    return 0;
}

int32_t vx_get(int32_t reg, vx_uchar16_t *value) {
    if (reg < 0 || reg >= 2) {
        return -1;
    }
    *value = regs.q[reg];
    return 0;
}

vx_bytes16_t vx_swap(vx_bytes16_t value, const vx_bytes16_t *other) {
    vx_bytes16_t out;
    for (int i = 0; i < 16; i++) {
        out[i] = i % 2 == 0 ? value[i] : (*other)[i];
    }
    return out;
}

vx_again_t vx_again(vx_again_t value) { return value; }

struct vx_regs *vx_file(void) { return &regs; }

vx_floats_t vx_floats(vx_floats_t value) { return value; }

vx_bytes8_t vx_half(vx_bytes8_t value) { return value; }

#if defined(__aarch64__) || defined(__arm64__)
uint8x16_t vx_neon(uint8x16_t value) { return value; }
float32x4_t vx_neon_floats(float32x4_t value) { return value; }
#endif

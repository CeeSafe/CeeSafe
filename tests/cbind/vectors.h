/* C vector types for tools/cbind_check.py (ADR 0304): a vector of 16 bytes is CU8x16, however it is spelled (clang's
   ext_vector_type, GCC's vector_size, NEON's uint8x16_t, through typedefs); every other vector is left out. */
#ifndef CBIND_VECTORS_H
#define CBIND_VECTORS_H

#include <stdint.h>
#if defined(__aarch64__) || defined(__arm64__)
#include <arm_neon.h>
#endif

typedef __attribute__((ext_vector_type(16))) uint8_t vx_uchar16_t; /* Hypervisor.framework's hv_simd_fp_uchar16_t */
typedef unsigned char vx_bytes16_t __attribute__((vector_size(16)));
typedef vx_uchar16_t vx_again_t;
typedef float vx_floats_t __attribute__((vector_size(16)));
typedef uint8_t vx_bytes8_t __attribute__((vector_size(8)));

struct vx_regs {
    uint32_t count;
    vx_uchar16_t q[2];
    vx_bytes16_t last;
};

int32_t vx_set(int32_t reg, vx_uchar16_t value);
int32_t vx_get(int32_t reg, vx_uchar16_t *value);
vx_bytes16_t vx_swap(vx_bytes16_t value, const vx_bytes16_t *other);
vx_again_t vx_again(vx_again_t value);
struct vx_regs *vx_file(void);
vx_floats_t vx_floats(vx_floats_t value);
vx_bytes8_t vx_half(vx_bytes8_t value);
#if defined(__aarch64__) || defined(__arm64__)
uint8x16_t vx_neon(uint8x16_t value);
float32x4_t vx_neon_floats(float32x4_t value);
#endif

#endif

/* The C types and functions ffi/adr0304-u8x16.cee uses (ADR 0304): 16-byte vectors of bytes, spelled as clang's
   `ext_vector_type` (Hypervisor.framework's hv_simd_fp_uchar16_t) and as GCC's `vector_size`, by value and through a
   pointer, and as a member of an imported struct. */
#ifndef ADR0304_U8X16_TYPES_H
#define ADR0304_U8X16_TYPES_H

#include <stdint.h>

#if defined(__clang__)
typedef __attribute__((ext_vector_type(16))) uint8_t cv_uchar16_t;
#else
typedef uint8_t cv_uchar16_t __attribute__((vector_size(16)));
#endif
typedef unsigned char cv_bytes16_t __attribute__((vector_size(16)));

/* A register file of four vectors, as a hypervisor keeps a vCPU's Q registers. */
struct cv_file {
    uint32_t count;
    cv_uchar16_t q[4];
    cv_uchar16_t last;
};

/* The setter takes the vector by value (in v0 on AArch64), the getter writes through a pointer. */
int32_t cv_set(int32_t reg, cv_uchar16_t value);
int32_t cv_get(int32_t reg, cv_uchar16_t *value);
/* Lanes reversed, by value both ways. */
cv_bytes16_t cv_reverse(cv_bytes16_t value);
/* Lane i times (i + 1), summed: lane order shows. */
uint32_t cv_weigh(const cv_bytes16_t *value);
/* The register file, with the last vector set copied into `last`. */
struct cv_file *cv_registers(void);

int32_t c_main(void);

#endif

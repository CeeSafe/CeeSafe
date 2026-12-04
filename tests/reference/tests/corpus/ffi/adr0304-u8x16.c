/* The C half of ffi/adr0304-u8x16.cee: keeps a file of 16-byte vectors, takes and gives them by value and through
   pointers, and calls CeeSafe's exports with vectors and a @repr(C) struct that holds one. */
#include <stddef.h>
#include <stdio.h>

#include "ceesafe_exports.h"

static struct cv_file file;

int32_t cv_set(int32_t reg, cv_uchar16_t value) {
    if (reg < 0 || reg >= 4) {
        return -1;
    }
    file.q[reg] = value;
    file.last = value;
    file.count += 1;
    return 0;
}

int32_t cv_get(int32_t reg, cv_uchar16_t *value) {
    if (reg < 0 || reg >= 4) {
        return -1;
    }
    *value = file.q[reg];
    return 0;
}

cv_bytes16_t cv_reverse(cv_bytes16_t value) {
    cv_bytes16_t out;
    for (int i = 0; i < 16; i++) {
        out[i] = value[15 - i];
    }
    return out;
}

uint32_t cv_weigh(const cv_bytes16_t *value) {
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) {
        sum += (uint32_t)(*value)[i] * (uint32_t)(i + 1);
    }
    return sum;
}

struct cv_file *cv_registers(void) { return &file; }

int32_t c_main(void) {
    /* The @repr(C) struct's layout, as C lays it out: the vector at a 16-byte aligned offset. */
    printf("%u %u %u %u\n", (unsigned)offsetof(struct cv_saved, q), (unsigned)offsetof(struct cv_saved, tail),
           (unsigned)sizeof(struct cv_saved), (unsigned)_Alignof(struct cv_saved));
    ceesafe_u8x16 v;
    for (int i = 0; i < 16; i++) {
        v[i] = (uint8_t)(100 + i);
    }
    ceesafe_u8x16 doubled = cv_double(v);
    printf("%u %u %u\n", (unsigned)doubled[0], (unsigned)doubled[1], (unsigned)doubled[15]);
    struct cv_saved saved;
    saved.tag = 7;
    saved.q = v;
    saved.tail = 0xA5u;
    printf("%u\n", (unsigned)cv_saved_sum(&saved));
    return 0;
}

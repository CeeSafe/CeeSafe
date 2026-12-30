/* The C half of ffi/adr0461-configured-items.cee. */
#include "adr0461-configured-items.types.h"

int32_t on_wait(struct on_event *out, int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        out[i].events = (uint32_t)(i + 1);
        out[i].data = 10u * (uint64_t)(i + 1);
    }
    return count;
}

int32_t on_sum(const on_pair_t *pair) {
    return pair->a + pair->b;
}

enum on_op on_next(enum on_op op) {
    return op == ON_ADD ? ON_DEL : ON_ADD;
}

int32_t pick(unsigned long n) {
    return (int32_t)(n * 2ul);
}

static struct _RESERVED_TAG reserved = { .x = 5 };

struct _RESERVED_TAG *the_reserved(void) {
    return &reserved;
}

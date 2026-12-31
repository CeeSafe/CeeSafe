/* The C half of ffi/cfg-systems-exclude.cee. */
#include "cfg-systems-exclude.types.h"

int32_t not_windows(int32_t x) {
    return x;
}

int32_t not_unix(int32_t x) {
    return x;
}

int32_t not_arm64(int32_t x) {
    return x;
}

int32_t not_x86_64(int32_t x) {
    return x;
}

static const struct unix_pair pair = {4, 6};

const struct unix_pair *the_pair(void) {
    return &pair;
}

int32_t pair_sum(const struct unix_pair *of) {
    return of->a + of->b;
}

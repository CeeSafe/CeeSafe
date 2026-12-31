/* ffi/cfg-systems-exclude.cee's C: every build has these, so that each system's build can be read here; the
 * conditions are on the CeeSafe side, as a package has them that one system's header lacks a function in. */
#ifndef CFG_SYSTEMS_EXCLUDE_TYPES_H
#define CFG_SYSTEMS_EXCLUDE_TYPES_H

#include <stdint.h>

struct unix_pair {
    int32_t a;
    int32_t b;
};

int32_t not_windows(int32_t x);
int32_t not_unix(int32_t x);
int32_t not_arm64(int32_t x);
int32_t not_x86_64(int32_t x);
const struct unix_pair *the_pair(void);
int32_t pair_sum(const struct unix_pair *pair);

#endif

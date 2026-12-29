/* The C half of ffi/cfg-target-field.cee. */
#include "cfg-target-field.types.h"

static struct modes modes = { .flags = 10 };

struct modes *the_modes(void) {
    return &modes;
}

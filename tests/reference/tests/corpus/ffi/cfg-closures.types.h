/* ffi/cfg-closures.cee's configuration: what CLO_ON guards exists in this build and what CLO_OFF guards does not,
 * as a Linux header's names do not on macOS. */
#ifndef CFG_CLOSURES_TYPES_H
#define CFG_CLOSURES_TYPES_H

#include <stdint.h>

#define CLO_ON 1
#define CLO_OFF 0

#if CLO_ON
#define ON_STEP 7

struct on_counter {
    int32_t count;
};

int32_t on_twice(int32_t n);
#endif

#if CLO_OFF
#define OFF_STEP 9

struct off_counter {
    int32_t count;
};

int32_t off_twice(int32_t n);
#endif

#endif

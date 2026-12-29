/* ffi/cfg-target-field.cee's struct: members that only some systems' struct has, as `struct termios` has `c_line` on
 * Linux alone (type-system.md §28.4, ADR 0179). The tests are the ones ceesafec writes for the target conditions. */
#ifndef CFG_TARGET_FIELD_TYPES_H
#define CFG_TARGET_FIELD_TYPES_H

#include <stdint.h>

struct modes {
    uint32_t flags;
#if defined(__unix__) || defined(__APPLE__)
    uint32_t unix_only;
#endif
#if defined(_WIN32)
    uint32_t windows_only;
#endif
#if !defined(_WIN32)
    uint8_t not_windows;
#endif
};

struct modes *the_modes(void);

#endif

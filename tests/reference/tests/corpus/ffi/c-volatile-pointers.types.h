/* The C types ffi/c-volatile-pointers.cee imports (ADR 0345): members that point to volatile memory, a volatile
   member and a volatile pointer, as CosmoOS's fbcon.h has `volatile void *base`. */
#ifndef C_VOLATILE_POINTERS_TYPES_H
#define C_VOLATILE_POINTERS_TYPES_H

#include <stdint.h>

struct cv_device {
    volatile void *base;             /* *mut void */
    volatile uint32_t *regs;         /* *mut u32 */
    const volatile uint8_t *status;  /* *u8 */
    volatile uint32_t counter;       /* u32: every access is C's, volatile */
    uint32_t *volatile cursor;       /* *mut u32: a volatile pointer */
    uint32_t pitch;
};

struct cv_device *cv_the_device(void); /* in c-volatile-pointers.c */
uint32_t cv_reg(uint32_t index);

#endif

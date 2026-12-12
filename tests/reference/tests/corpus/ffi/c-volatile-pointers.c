/* The C half of ffi/c-volatile-pointers.cee: a device whose registers the struct's members point to. */
#include "c-volatile-pointers.types.h"

static uint32_t registers[4] = {10, 20, 30, 40};
static struct cv_device device = {registers, registers + 1, (const volatile uint8_t *)registers, 5, registers + 3, 640};

struct cv_device *cv_the_device(void) { return &device; }

uint32_t cv_reg(uint32_t index) { return registers[index]; }

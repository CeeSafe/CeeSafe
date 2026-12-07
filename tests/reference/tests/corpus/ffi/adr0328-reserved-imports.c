/* The C half of ffi/adr0328-reserved-imports.cee: defines what a linker script or a C implementation would, under
   reserved names (ADR 0328). */
#include "adr0328-reserved-imports.types.h"

const uint32_t __rsv_table_start[4] = { 3, 5, 7, 11 };
uint32_t __rsv_flag = 42;

uint32_t __rsv_sum(uint32_t a, uint32_t b) { return a + b; }

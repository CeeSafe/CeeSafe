/* The C half's declarations for ffi/adr0328-reserved-imports.cee: data and a function under names the C standard
   reserves, as a linker script or a C implementation defines them (ADR 0328). */
#include <stdint.h>

extern const uint32_t __rsv_table_start[4];
extern uint32_t __rsv_flag;
uint32_t __rsv_sum(uint32_t a, uint32_t b);

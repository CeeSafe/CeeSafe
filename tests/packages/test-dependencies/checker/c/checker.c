/* A test dependency's C (ADR 0342): in `test`'s build, never in `build`'s. */
#include <stdint.h>

int32_t checker_tripled(int32_t x) { return 3 * x; }

/* ffi/adr0461-configured-items.cee's configuration (ADR 0461), as two systems' headers would differ: what CFG_ON
 * guards exists in this build and what CFG_OFF guards does not, as a Linux header's names do not on macOS. */
#ifndef ADR0461_CONFIGURED_ITEMS_TYPES_H
#define ADR0461_CONFIGURED_ITEMS_TYPES_H

#include <stdint.h>

#define CFG_ON 1
#define CFG_OFF 0

#define COMMON 3

#if CFG_ON
#define ON_LIMIT 7
#define ON_FLAG 0x40

struct on_event {
    uint32_t events;
    uint64_t data;
};

typedef struct {
    int32_t a;
    int32_t b;
} on_pair_t;

enum on_op { ON_ADD = 1, ON_DEL = 2 };

int32_t on_wait(struct on_event *out, int32_t count);
int32_t on_sum(const on_pair_t *pair);
enum on_op on_next(enum on_op op);

/* One name, another parameter type in each build (poll's count is unsigned long on Linux and unsigned int on macOS). */
int32_t pick(unsigned long n);
#endif

#if CFG_OFF
#define OFF_LIMIT 9
#define OFF_FLAG 0x80

struct off_event {
    uint64_t events;
};

int32_t off_wait(struct off_event *out);
int32_t pick(int32_t n);
#endif

/* A tag C reserves, as Windows' headers have (struct _STARTUPINFOW). */
struct _RESERVED_TAG {
    int32_t x;
};

struct _RESERVED_TAG *the_reserved(void);

#endif

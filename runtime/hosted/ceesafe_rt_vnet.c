/* Virtual network interfaces (ADR 0300): macOS's vmnet.framework, behind lib/std's VirtualNetwork (vnet.cee).
 *
 * vmnet is loaded with dlopen at the first start, as AppKit is (ceesafe_rt_window.c), so no program links it. Its
 * API answers through blocks on dispatch queues; the blocks here are constants without captures (BLOCK_IS_GLOBAL,
 * as ceesafe_rt_notify.c makes them), and what they learn goes into this file's state:
 *   - the start handler (status, the interface's parameters) into `cee_vnet_started`, one start at a time;
 *   - the packets-available callback into its interface's slot, found by its dispatch queue's label
 *     ("ceesafe.vnet.N"): each interface has a queue of its own;
 *   - the stop handler into the slot too.
 * A handle is (generation << 8) | slot, so a handle kept after its interface stopped is refused (EBADF), never
 * another interface's.
 *
 * Contract (rt.h): every function returns a negated errno on failure: EOPNOTSUPP off macOS or without vmnet; EACCES
 * when the system refuses the interface (a program without com.apple.security.virtualization, ADR 0300 §1); EINVAL,
 * ENOMEM, EBUSY, EMSGSIZE, ENOBUFS for vmnet's other answers; EBADF for a stale handle. */

#include "ceesafe/rt.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>

#if defined(__APPLE__)
#include <TargetConditionals.h> /* TARGET_OS_OSX: vmnet is macOS's */
#endif

#if defined(__APPLE__) && defined(TARGET_OS_OSX) && TARGET_OS_OSX

#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/uio.h>
#include <time.h>

#define CEE_VNET_SLOTS 64
#define CEE_VMNET_SUCCESS 1000u
#define CEE_VMNET_PACKETS_AVAILABLE 1u

typedef void *cee_xpc;
typedef void *cee_queue;
typedef void *cee_iface;

/* vmnet's packet descriptor (vmnet.h). */
struct cee_vmpktdesc {
    size_t vm_pkt_size;
    struct iovec *vm_pkt_iov;
    uint32_t vm_pkt_iovcnt;
    uint32_t vm_flags;
};

struct cee_vnet_block_descriptor {
    unsigned long reserved, size;
};
struct cee_vnet_block {
    void *isa;
    int flags, reserved;
    void *invoke;
    const struct cee_vnet_block_descriptor *descriptor;
};
static const struct cee_vnet_block_descriptor cee_vnet_descriptor = {0ul, sizeof(struct cee_vnet_block)};

static struct {
    int loaded; /* 1 loaded, -1 failed */
    cee_iface (*start)(cee_xpc, cee_queue, void *);
    uint32_t (*stop)(cee_iface, cee_queue, void *);
    uint32_t (*read)(cee_iface, struct cee_vmpktdesc *, int *);
    uint32_t (*write)(cee_iface, struct cee_vmpktdesc *, int *);
    uint32_t (*set_event)(cee_iface, uint32_t, cee_queue, void *);
    cee_xpc (*bridgeable)(void);
    cee_xpc (*dict_create)(const char *const *, const cee_xpc *, size_t);
    void (*set_u64)(cee_xpc, const char *, uint64_t);
    void (*set_string)(cee_xpc, const char *, const char *);
    void (*set_bool)(cee_xpc, const char *, _Bool);
    uint64_t (*get_u64)(cee_xpc, const char *);
    const char *(*get_string)(cee_xpc, const char *);
    size_t (*array_count)(cee_xpc);
    const char *(*array_string)(cee_xpc, size_t);
    void (*release)(cee_xpc);
    cee_queue (*queue_create)(const char *, void *);
    const char *(*queue_label)(cee_queue);
    void (*dispatch_release)(void *);
    const char *key_mode, *key_interface, *key_isolation, *key_allocate_mac, *key_mac, *key_mtu, *key_max_packet,
        *key_start, *key_end, *key_mask;
    void *global_block;
} cee_vmnet;

static pthread_mutex_t cee_vnet_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cee_vnet_changed = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t cee_vnet_start_lock = PTHREAD_MUTEX_INITIALIZER; /* one start at a time */

static struct cee_vnet_slot {
    int used;
    uint32_t generation;
    cee_iface iface;
    cee_queue queue;
    int pending; /* packets became available since the last wait took the news */
    int stopped; /* the stop handler ran */
} cee_vnet_slots[CEE_VNET_SLOTS];

static struct {
    int answered;
    uint32_t status;
    uint8_t mac[6];
    int has_mac;
    uint32_t mtu, max_packet;
    char start[64], mask[64];
} cee_vnet_started;

static struct cee_vnet_block cee_vnet_start_block, cee_vnet_event_block, cee_vnet_stop_block;

static int64_t cee_vnet_errno(uint32_t status) {
    switch (status) {
    case 1002u: return -ENOMEM;     /* VMNET_MEM_FAILURE */
    case 1003u: return -EINVAL;     /* VMNET_INVALID_ARGUMENT */
    case 1004u: return -EAGAIN;     /* VMNET_SETUP_INCOMPLETE */
    case 1006u: return -EMSGSIZE;   /* VMNET_PACKET_TOO_BIG */
    case 1007u:                     /* VMNET_BUFFER_EXHAUSTED */
    case 1008u: return -ENOBUFS;    /* VMNET_TOO_MANY_PACKETS */
    case 1009u: return -EBUSY;      /* VMNET_SHARING_SERVICE_BUSY */
    default: return -EACCES;        /* VMNET_FAILURE (a start refused: no entitlement), INVALID_ACCESS, NOT_AUTHORIZED */
    }
}

static int cee_vnet_parse_mac(const char *text, uint8_t out[6]) {
    unsigned int b[6];
    if (text == NULL || sscanf(text, "%x:%x:%x:%x:%x:%x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) {
        return 0;
    }
    for (int i = 0; i < 6; i++) {
        out[i] = (uint8_t)b[i];
    }
    return 1;
}

static void cee_vnet_copy(char *into, size_t capacity, const char *text) {
    into[0] = 0;
    if (text != NULL) {
        strncpy(into, text, capacity - 1);
        into[capacity - 1] = 0;
    }
}

/* vmnet_start_interface's handler: (vmnet_return_t status, xpc_object_t interface_param). The parameters are read
   here: they are valid during the call only. */
static void cee_vnet_on_start(void *block, uint32_t status, cee_xpc params) {
    (void)block;
    pthread_mutex_lock(&cee_vnet_lock);
    cee_vnet_started.status = status;
    cee_vnet_started.has_mac = 0;
    cee_vnet_started.mtu = 1500;
    cee_vnet_started.max_packet = 1518;
    cee_vnet_started.start[0] = 0;
    cee_vnet_started.mask[0] = 0;
    if (status == CEE_VMNET_SUCCESS && params != NULL) {
        cee_vnet_started.has_mac = cee_vnet_parse_mac(cee_vmnet.get_string(params, cee_vmnet.key_mac), cee_vnet_started.mac);
        uint64_t mtu = cee_vmnet.get_u64(params, cee_vmnet.key_mtu);
        uint64_t max = cee_vmnet.get_u64(params, cee_vmnet.key_max_packet);
        if (mtu > 0 && mtu < 65536) cee_vnet_started.mtu = (uint32_t)mtu;
        if (max > 0 && max < 65536) cee_vnet_started.max_packet = (uint32_t)max;
        cee_vnet_copy(cee_vnet_started.start, sizeof cee_vnet_started.start,
                      cee_vmnet.get_string(params, cee_vmnet.key_start));
        cee_vnet_copy(cee_vnet_started.mask, sizeof cee_vnet_started.mask,
                      cee_vmnet.get_string(params, cee_vmnet.key_mask));
    }
    cee_vnet_started.answered = 1;
    pthread_cond_broadcast(&cee_vnet_changed);
    pthread_mutex_unlock(&cee_vnet_lock);
}

/* The slot whose queue runs this block: its label is "ceesafe.vnet.N". */
static int cee_vnet_current_slot(void) {
    const char *label = cee_vmnet.queue_label(NULL); /* DISPATCH_CURRENT_QUEUE_LABEL */
    if (label == NULL || strncmp(label, "ceesafe.vnet.", 13) != 0) {
        return -1;
    }
    int slot = atoi(label + 13);
    return slot >= 0 && slot < CEE_VNET_SLOTS ? slot : -1;
}

/* vmnet_interface_set_event_callback's: (interface_event_t event_mask, xpc_object_t event). */
static void cee_vnet_on_event(void *block, uint32_t mask, cee_xpc event) {
    (void)block;
    (void)event;
    int slot = cee_vnet_current_slot();
    if (slot < 0 || (mask & CEE_VMNET_PACKETS_AVAILABLE) == 0) {
        return;
    }
    pthread_mutex_lock(&cee_vnet_lock);
    cee_vnet_slots[slot].pending = 1;
    pthread_cond_broadcast(&cee_vnet_changed);
    pthread_mutex_unlock(&cee_vnet_lock);
}

/* vmnet_stop_interface's: (vmnet_return_t status). */
static void cee_vnet_on_stop(void *block, uint32_t status) {
    (void)block;
    (void)status;
    int slot = cee_vnet_current_slot();
    if (slot < 0) {
        return;
    }
    pthread_mutex_lock(&cee_vnet_lock);
    cee_vnet_slots[slot].stopped = 1;
    pthread_cond_broadcast(&cee_vnet_changed);
    pthread_mutex_unlock(&cee_vnet_lock);
}

static void cee_vnet_block_init(struct cee_vnet_block *b) {
    b->isa = cee_vmnet.global_block;
    b->flags = 1 << 28; /* BLOCK_IS_GLOBAL */
    b->reserved = 0;
    b->descriptor = &cee_vnet_descriptor;
}

static const char *cee_vnet_key(void *framework, const char *name) {
    const char *const *key = (const char *const *)dlsym(framework, name);
    return key != NULL ? *key : NULL;
}

static int cee_vnet_load(void) {
    pthread_mutex_lock(&cee_vnet_lock);
    if (cee_vmnet.loaded == 0) {
        cee_vmnet.loaded = -1;
        void *vmnet = dlopen("/System/Library/Frameworks/vmnet.framework/vmnet", RTLD_NOW | RTLD_GLOBAL);
        if (vmnet != NULL) {
            /* ISO C has no object-to-function pointer conversion: the pointers' bytes are copied. */
#define CEE_VNET_SYM(field, lib, name)                         \
    do {                                                       \
        void *p = dlsym(lib, name);                            \
        memcpy(&cee_vmnet.field, &p, sizeof cee_vmnet.field);  \
    } while (0)
            CEE_VNET_SYM(start, vmnet, "vmnet_start_interface");
            CEE_VNET_SYM(stop, vmnet, "vmnet_stop_interface");
            CEE_VNET_SYM(read, vmnet, "vmnet_read");
            CEE_VNET_SYM(write, vmnet, "vmnet_write");
            CEE_VNET_SYM(set_event, vmnet, "vmnet_interface_set_event_callback");
            CEE_VNET_SYM(bridgeable, vmnet, "vmnet_copy_shared_interface_list");
            CEE_VNET_SYM(dict_create, RTLD_DEFAULT, "xpc_dictionary_create");
            CEE_VNET_SYM(set_u64, RTLD_DEFAULT, "xpc_dictionary_set_uint64");
            CEE_VNET_SYM(set_string, RTLD_DEFAULT, "xpc_dictionary_set_string");
            CEE_VNET_SYM(set_bool, RTLD_DEFAULT, "xpc_dictionary_set_bool");
            CEE_VNET_SYM(get_u64, RTLD_DEFAULT, "xpc_dictionary_get_uint64");
            CEE_VNET_SYM(get_string, RTLD_DEFAULT, "xpc_dictionary_get_string");
            CEE_VNET_SYM(array_count, RTLD_DEFAULT, "xpc_array_get_count");
            CEE_VNET_SYM(array_string, RTLD_DEFAULT, "xpc_array_get_string");
            CEE_VNET_SYM(release, RTLD_DEFAULT, "xpc_release");
            CEE_VNET_SYM(queue_create, RTLD_DEFAULT, "dispatch_queue_create");
            CEE_VNET_SYM(queue_label, RTLD_DEFAULT, "dispatch_queue_get_label");
            CEE_VNET_SYM(dispatch_release, RTLD_DEFAULT, "dispatch_release");
#undef CEE_VNET_SYM
            cee_vmnet.key_mode = cee_vnet_key(vmnet, "vmnet_operation_mode_key");
            cee_vmnet.key_interface = cee_vnet_key(vmnet, "vmnet_shared_interface_name_key");
            cee_vmnet.key_isolation = cee_vnet_key(vmnet, "vmnet_enable_isolation_key");
            cee_vmnet.key_allocate_mac = cee_vnet_key(vmnet, "vmnet_allocate_mac_address_key");
            cee_vmnet.key_mac = cee_vnet_key(vmnet, "vmnet_mac_address_key");
            cee_vmnet.key_mtu = cee_vnet_key(vmnet, "vmnet_mtu_key");
            cee_vmnet.key_max_packet = cee_vnet_key(vmnet, "vmnet_max_packet_size_key");
            cee_vmnet.key_start = cee_vnet_key(vmnet, "vmnet_start_address_key");
            cee_vmnet.key_end = cee_vnet_key(vmnet, "vmnet_end_address_key");
            cee_vmnet.key_mask = cee_vnet_key(vmnet, "vmnet_subnet_mask_key");
            cee_vmnet.global_block = dlsym(RTLD_DEFAULT, "_NSConcreteGlobalBlock");
            if (cee_vmnet.start != NULL && cee_vmnet.stop != NULL && cee_vmnet.read != NULL &&
                cee_vmnet.write != NULL && cee_vmnet.set_event != NULL && cee_vmnet.dict_create != NULL &&
                cee_vmnet.set_u64 != NULL && cee_vmnet.set_string != NULL && cee_vmnet.set_bool != NULL &&
                cee_vmnet.get_u64 != NULL && cee_vmnet.get_string != NULL && cee_vmnet.release != NULL &&
                cee_vmnet.queue_create != NULL && cee_vmnet.queue_label != NULL &&
                cee_vmnet.dispatch_release != NULL && cee_vmnet.key_mode != NULL && cee_vmnet.key_mac != NULL &&
                cee_vmnet.key_mtu != NULL && cee_vmnet.key_max_packet != NULL && cee_vmnet.global_block != NULL) {
                void (*on_start)(void *, uint32_t, cee_xpc) = cee_vnet_on_start;
                void (*on_event)(void *, uint32_t, cee_xpc) = cee_vnet_on_event;
                void (*on_stop)(void *, uint32_t) = cee_vnet_on_stop;
                cee_vnet_block_init(&cee_vnet_start_block);
                cee_vnet_block_init(&cee_vnet_event_block);
                cee_vnet_block_init(&cee_vnet_stop_block);
                memcpy(&cee_vnet_start_block.invoke, &on_start, sizeof on_start);
                memcpy(&cee_vnet_event_block.invoke, &on_event, sizeof on_event);
                memcpy(&cee_vnet_stop_block.invoke, &on_stop, sizeof on_stop);
                cee_vmnet.loaded = 1;
            }
        }
    }
    int loaded = cee_vmnet.loaded == 1;
    pthread_mutex_unlock(&cee_vnet_lock);
    return loaded;
}

static void cee_vnet_deadline(struct timespec *at, uint32_t ms) {
    clock_gettime(CLOCK_REALTIME, at);
    at->tv_sec += (time_t)(ms / 1000u);
    at->tv_nsec += (long)(ms % 1000u) * 1000000L;
    if (at->tv_nsec >= 1000000000L) {
        at->tv_sec += 1;
        at->tv_nsec -= 1000000000L;
    }
}

/* The slot of a handle still in use, or -1. Called with the lock held. */
static int cee_vnet_slot_of(int64_t handle) {
    if (handle < 0) {
        return -1;
    }
    int slot = (int)(handle & 0xFF);
    uint32_t generation = (uint32_t)(handle >> 8);
    if (slot >= CEE_VNET_SLOTS || !cee_vnet_slots[slot].used || cee_vnet_slots[slot].generation != generation) {
        return -1;
    }
    return slot;
}

/* Text of `length` bytes as a C string in `into` (at most capacity - 1 bytes), or 0 when it holds a zero byte. */
static int cee_vnet_text(char *into, size_t capacity, const uint8_t *text, uint64_t length) {
    if (length >= capacity || (length > 0 && memchr(text, 0, (size_t)length) != NULL)) {
        return 0;
    }
    if (length > 0) {
        memcpy(into, text, (size_t)length);
    }
    into[length] = 0;
    return 1;
}

int64_t ceesafe_vnet_start(uint32_t mode, uint32_t flags, const uint8_t *text, uint64_t text_length,
                           const uint8_t *mac, uint8_t *info) {
    if (mode < 1000u || mode > 1002u) {
        return -EINVAL;
    }
    if (!cee_vnet_load()) {
        return -EOPNOTSUPP;
    }
    char words[256];
    if (!cee_vnet_text(words, sizeof words, text, text_length)) {
        return -EINVAL;
    }
    pthread_mutex_lock(&cee_vnet_lock);
    int slot = -1;
    for (int i = 0; i < CEE_VNET_SLOTS; i++) {
        if (!cee_vnet_slots[i].used) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        pthread_mutex_unlock(&cee_vnet_lock);
        return -EMFILE;
    }
    cee_vnet_slots[slot].used = 1; /* reserved; filled in once started */
    cee_vnet_slots[slot].generation += 1;
    cee_vnet_slots[slot].iface = NULL;
    cee_vnet_slots[slot].pending = 0;
    cee_vnet_slots[slot].stopped = 0;
    uint32_t generation = cee_vnet_slots[slot].generation;
    pthread_mutex_unlock(&cee_vnet_lock);

    char label[32];
    snprintf(label, sizeof label, "ceesafe.vnet.%d", slot);
    cee_queue queue = cee_vmnet.queue_create(label, NULL);
    cee_xpc desc = cee_vmnet.dict_create(NULL, NULL, 0);
    if (queue == NULL || desc == NULL) {
        if (desc != NULL) cee_vmnet.release(desc);
        if (queue != NULL) cee_vmnet.dispatch_release(queue);
        pthread_mutex_lock(&cee_vnet_lock);
        cee_vnet_slots[slot].used = 0;
        pthread_mutex_unlock(&cee_vnet_lock);
        return -ENOMEM;
    }
    cee_vmnet.set_u64(desc, cee_vmnet.key_mode, mode);
    if (mode == 1002u && cee_vmnet.key_interface != NULL) { /* bridged: the interface's name */
        cee_vmnet.set_string(desc, cee_vmnet.key_interface, words);
    } else if (words[0] != 0 && cee_vmnet.key_start != NULL && cee_vmnet.key_end != NULL && cee_vmnet.key_mask != NULL) {
        /* "START END MASK" for shared and host-only */
        char start[64], end[64], mask[64];
        if (sscanf(words, "%63s %63s %63s", start, end, mask) == 3) {
            cee_vmnet.set_string(desc, cee_vmnet.key_start, start);
            cee_vmnet.set_string(desc, cee_vmnet.key_end, end);
            cee_vmnet.set_string(desc, cee_vmnet.key_mask, mask);
        }
    }
    if ((flags & 1u) && cee_vmnet.key_isolation != NULL) {
        cee_vmnet.set_bool(desc, cee_vmnet.key_isolation, 1);
    }
    if ((flags & 2u) && mac != NULL && cee_vmnet.key_allocate_mac != NULL) {
        /* The program's own MAC address: vmnet allocates none (the frames carry the program's). */
        cee_vmnet.set_bool(desc, cee_vmnet.key_allocate_mac, 0);
    }

    pthread_mutex_lock(&cee_vnet_start_lock);
    pthread_mutex_lock(&cee_vnet_lock);
    cee_vnet_started.answered = 0;
    pthread_mutex_unlock(&cee_vnet_lock);
    cee_iface iface = cee_vmnet.start(desc, queue, &cee_vnet_start_block);
    cee_vmnet.release(desc);
    uint32_t status = 1001u;
    pthread_mutex_lock(&cee_vnet_lock);
    if (iface != NULL) {
        struct timespec at;
        cee_vnet_deadline(&at, 30000u);
        while (!cee_vnet_started.answered) {
            if (pthread_cond_timedwait(&cee_vnet_changed, &cee_vnet_lock, &at) == ETIMEDOUT) {
                break;
            }
        }
        if (cee_vnet_started.answered) {
            status = cee_vnet_started.status;
        }
    }
    if (status != CEE_VMNET_SUCCESS) {
        cee_vnet_slots[slot].used = 0;
        pthread_mutex_unlock(&cee_vnet_lock);
        pthread_mutex_unlock(&cee_vnet_start_lock);
        cee_vmnet.dispatch_release(queue);
        return cee_vnet_errno(status);
    }
    /* info: MAC (6 bytes), 2 zero, MTU (u32), largest packet (u32), the Mac's address (4), the mask (4). */
    memset(info, 0, 24);
    if ((flags & 2u) && mac != NULL) {
        memcpy(info, mac, 6);
    } else if (cee_vnet_started.has_mac) {
        memcpy(info, cee_vnet_started.mac, 6);
    }
    memcpy(info + 8, &cee_vnet_started.mtu, 4);
    memcpy(info + 12, &cee_vnet_started.max_packet, 4);
    unsigned int a[4], m[4];
    if (sscanf(cee_vnet_started.start, "%u.%u.%u.%u", &a[0], &a[1], &a[2], &a[3]) == 4) {
        for (int i = 0; i < 4; i++) info[16 + i] = (uint8_t)a[i];
    }
    if (sscanf(cee_vnet_started.mask, "%u.%u.%u.%u", &m[0], &m[1], &m[2], &m[3]) == 4) {
        for (int i = 0; i < 4; i++) info[20 + i] = (uint8_t)m[i];
    }
    cee_vnet_slots[slot].iface = iface;
    cee_vnet_slots[slot].queue = queue;
    pthread_mutex_unlock(&cee_vnet_lock);
    pthread_mutex_unlock(&cee_vnet_start_lock);
    cee_vmnet.set_event(iface, CEE_VMNET_PACKETS_AVAILABLE, queue, &cee_vnet_event_block);
    return ((int64_t)generation << 8) | slot;
}

/* The interface of a live handle (or NULL), read under the lock. */
static cee_iface cee_vnet_iface(int64_t handle) {
    pthread_mutex_lock(&cee_vnet_lock);
    int slot = cee_vnet_slot_of(handle);
    cee_iface iface = slot >= 0 ? cee_vnet_slots[slot].iface : NULL;
    pthread_mutex_unlock(&cee_vnet_lock);
    return iface;
}

int64_t ceesafe_vnet_read(int64_t handle, uint8_t *into, uint64_t capacity) {
    cee_iface iface = cee_vnet_iface(handle);
    if (iface == NULL) {
        return -EBADF;
    }
    struct iovec iov = {into, (size_t)capacity};
    struct cee_vmpktdesc packet = {(size_t)capacity, &iov, 1u, 0u};
    int count = 1;
    uint32_t status = cee_vmnet.read(iface, &packet, &count);
    if (status != CEE_VMNET_SUCCESS) {
        return cee_vnet_errno(status);
    }
    return count > 0 ? (int64_t)packet.vm_pkt_size : 0;
}

int64_t ceesafe_vnet_write(int64_t handle, const uint8_t *frame, uint64_t length) {
    cee_iface iface = cee_vnet_iface(handle);
    if (iface == NULL) {
        return -EBADF;
    }
    void *base; /* vmnet's iovec is not const; vmnet_write only reads it */
    memcpy(&base, &frame, sizeof base);
    struct iovec iov = {base, (size_t)length};
    struct cee_vmpktdesc packet = {(size_t)length, &iov, 1u, 0u};
    int count = 1;
    uint32_t status = cee_vmnet.write(iface, &packet, &count);
    if (status != CEE_VMNET_SUCCESS) {
        return cee_vnet_errno(status);
    }
    return count == 1 ? 0 : -ENOBUFS;
}

int64_t ceesafe_vnet_wait(int64_t handle, uint32_t timeout_ms) {
    pthread_mutex_lock(&cee_vnet_lock);
    int slot = cee_vnet_slot_of(handle);
    if (slot < 0) {
        pthread_mutex_unlock(&cee_vnet_lock);
        return -EBADF;
    }
    struct timespec at;
    cee_vnet_deadline(&at, timeout_ms);
    while (!cee_vnet_slots[slot].pending) {
        if (pthread_cond_timedwait(&cee_vnet_changed, &cee_vnet_lock, &at) == ETIMEDOUT) {
            break;
        }
        if (cee_vnet_slot_of(handle) != slot) {
            pthread_mutex_unlock(&cee_vnet_lock);
            return -EBADF;
        }
    }
    int pending = cee_vnet_slots[slot].pending;
    cee_vnet_slots[slot].pending = 0; /* the caller reads until none is left; a later packet sets it again */
    pthread_mutex_unlock(&cee_vnet_lock);
    return pending ? 1 : 0;
}

void ceesafe_vnet_stop(int64_t handle) {
    pthread_mutex_lock(&cee_vnet_lock);
    int slot = cee_vnet_slot_of(handle);
    if (slot < 0) {
        pthread_mutex_unlock(&cee_vnet_lock);
        return;
    }
    cee_iface iface = cee_vnet_slots[slot].iface;
    cee_queue queue = cee_vnet_slots[slot].queue;
    cee_vnet_slots[slot].iface = NULL; /* reads and writes from now on are EBADF */
    pthread_mutex_unlock(&cee_vnet_lock);
    if (cee_vmnet.stop(iface, queue, &cee_vnet_stop_block) == CEE_VMNET_SUCCESS) {
        pthread_mutex_lock(&cee_vnet_lock);
        struct timespec at;
        cee_vnet_deadline(&at, 5000u);
        while (!cee_vnet_slots[slot].stopped) {
            if (pthread_cond_timedwait(&cee_vnet_changed, &cee_vnet_lock, &at) == ETIMEDOUT) {
                break;
            }
        }
        pthread_mutex_unlock(&cee_vnet_lock);
    }
    pthread_mutex_lock(&cee_vnet_lock);
    cee_vnet_slots[slot].used = 0;
    pthread_cond_broadcast(&cee_vnet_changed);
    pthread_mutex_unlock(&cee_vnet_lock);
    cee_vmnet.dispatch_release(queue);
}

int64_t ceesafe_vnet_bridgeable(uint8_t *into, uint64_t capacity) {
    if (!cee_vnet_load() || cee_vmnet.bridgeable == NULL || cee_vmnet.array_count == NULL ||
        cee_vmnet.array_string == NULL) {
        return -EOPNOTSUPP;
    }
    cee_xpc list = cee_vmnet.bridgeable();
    if (list == NULL) {
        return 0;
    }
    uint64_t needed = 0;
    size_t n = cee_vmnet.array_count(list);
    for (size_t i = 0; i < n; i++) {
        const char *name = cee_vmnet.array_string(list, i);
        if (name == NULL) {
            continue;
        }
        size_t length = strlen(name) + 1; /* each name ended by a zero byte */
        if (needed + length <= capacity) {
            memcpy(into + needed, name, length);
        }
        needed += length;
    }
    cee_vmnet.release(list);
    return (int64_t)needed;
}

#else /* not macOS: no vmnet */

int64_t ceesafe_vnet_start(uint32_t mode, uint32_t flags, const uint8_t *text, uint64_t text_length,
                           const uint8_t *mac, uint8_t *info) {
    (void)mode; (void)flags; (void)text; (void)text_length; (void)mac; (void)info;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vnet_read(int64_t handle, uint8_t *into, uint64_t capacity) {
    (void)handle; (void)into; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vnet_write(int64_t handle, const uint8_t *frame, uint64_t length) {
    (void)handle; (void)frame; (void)length;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vnet_wait(int64_t handle, uint32_t timeout_ms) {
    (void)handle; (void)timeout_ms;
    return -EOPNOTSUPP;
}
void ceesafe_vnet_stop(int64_t handle) {
    (void)handle;
}
int64_t ceesafe_vnet_bridgeable(uint8_t *into, uint64_t capacity) {
    (void)into; (void)capacity;
    return -EOPNOTSUPP;
}

#endif

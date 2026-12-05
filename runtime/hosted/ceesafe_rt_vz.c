/* macOS virtual machines (ADR 0309): Apple's Virtualization.framework, behind lib/std's MacVirtualMachine (macvm.cee).
 *
 * Virtualization.framework, Foundation, CoreFoundation, Security and the Objective-C runtime are loaded with dlopen at
 * the first call, as AppKit is (ceesafe_rt_window.c) and vmnet is (ceesafe_rt_vnet.c), so only a program that uses
 * macvm.cee carries this file, and none links a framework. Every method is sent through objc_msgSend cast to its exact
 * C type (Apple silicon only: no _stret sends). AppKit is loaded by runWindow alone.
 *
 * The framework answers through completion blocks. Each call that waits for one makes an operation (`cee_vz_op`)
 * whose first member is the block, without captures, whose function finds its operation from the block's own address.
 * Unlike the constant blocks of ceesafe_rt_notify.c (BLOCK_IS_GLOBAL, never freed), an operation is a heap block of
 * the Block ABI with a reference count (cee_vz_op_new): its waiter gives up its reference once the block has run, and
 * the memory goes when the framework has given up its own.
 *
 * Threads. A machine lives on the main queue (a VZVirtualMachineView needs it): it is made, driven and dropped there.
 * A call on the main thread runs at once, and its waits run the main run loop, which serves the main queue (the
 * machine's answers, its delegate). A call on another thread runs its part with dispatch_sync_f on the main queue,
 * and waits on a condition variable: the main thread must then be serving the main queue, in runWindow or
 * runHeadless (or in a call of this file). runWindow and runHeadless run on the main thread only.
 *
 * Contract (rt.h): every function returns a negated errno on failure, and leaves the framework's text (or the
 * runtime's reason) as this thread's message (ceesafe_vz_message):
 *   EOPNOTSUPP: not macOS 12 or later on Apple silicon, or no Virtualization.framework, or the call needs macOS 14;
 *   EACCES: the program lacks com.apple.security.virtualization (ADR 0309 §1), or the framework refused access;
 *   EINVAL: a configuration, an image, a hardware model or identity, or a state the framework refuses;
 *   ENOENT: a file that is not there; EEXIST: an auxiliary storage file that already is; ENOSPC: a full disk;
 *   EBADF: a stale handle; EBUSY: an install already running; ENOMEM; EIO for the framework's other errors.
 * A handle is (generation << 8) | slot, so a handle kept after its machine was dropped is refused, never another's. */

#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE /* pthread_main_np, sysctlbyname */
#endif

#include "ceesafe/rt.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>

#if defined(__APPLE__)
#include <TargetConditionals.h> /* TARGET_OS_OSX: Virtualization.framework's macOS guests are macOS's */
#endif

#if defined(__APPLE__) && defined(TARGET_OS_OSX) && TARGET_OS_OSX && defined(__aarch64__)

#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>

#define CEE_VZ_SLOTS 32
#define CEE_VZ_TEXT 1024
#define CEE_VZ_PATH 4096
#define CEE_VZ_DONE 1000001 /* ceesafe_vz_install_poll: the install has ended well */

typedef void *cee_id;
typedef void *cee_sel;
typedef void (*cee_fn)(void);

/* NSRect, an aggregate of four doubles (passed in d0-d3 on arm64). */
typedef struct {
    double x, y, width, height;
} cee_vz_rect;

/* NSOperatingSystemVersion. */
typedef struct {
    long major, minor, patch;
} cee_vz_version;

/* This thread's last failure, in words (ceesafe_vz_message). */
static _Thread_local char cee_vz_said[CEE_VZ_TEXT];

#define CEE_VZ_DROPS 64u
#define CEE_VZ_PROMISES 64u
#define CEE_VZ_PROMISE_SECONDS 600.0

static pthread_mutex_t cee_vz_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cee_vz_changed = PTHREAD_COND_INITIALIZER;

static struct {
    int loaded; /* 1 loaded, -1 failed */
    cee_id (*get_class)(const char *);
    cee_sel (*sel)(const char *);
    cee_fn send;
    cee_id (*allocate_class)(cee_id, const char *, size_t);
    signed char (*add_method)(cee_id, cee_sel, cee_fn, const char *);
    void (*register_class)(cee_id);
    void *(*get_protocol)(const char *);
    signed char (*add_protocol)(cee_id, void *);
    void *(*pool_push)(void);
    void (*pool_pop)(void *);
    void (*sync_f)(void *, void *, void (*)(void *));
    void *main_queue; /* &_dispatch_main_q: dispatch_get_main_queue() */
    int32_t (*run_in_mode)(const void *, double, unsigned char);
    const void *const *default_mode; /* kCFRunLoopDefaultMode, which is NSDefaultRunLoopMode */
    void *(*main_loop)(void);
    void (*wake)(void *);
    void (*cf_release)(const void *);
    void *(*task_create)(const void *);
    const void *(*task_value)(void *, const void *, void *);
    const void *const *cf_true;
    void *malloc_block;            /* _NSConcreteMallocBlock: an operation's block is a heap block */
    void (*block_release)(const void *);
    void *(*block_copy)(const void *); /* _Block_copy: a promise's completion handler kept (ADR 0318) */
    cee_id container_class;           /* CeeSafeVmContainer: the window's content, a drop target and drag source */
    cee_id promise_delegate;          /* the one CeeSafeVmPromiseDelegate the promises' providers share */
    cee_id delegate; /* the machines' and the windows' delegate: one object of CeeSafeVZDelegate */
} cee_vz;

static struct cee_vz_slot {
    int used;
    uint32_t generation;
    cee_id vm;                      /* the VZVirtualMachine (main thread only) */
    cee_id installer;               /* a VZMacOSInstaller while one is running (main thread only) */
    struct cee_vz_op *install;      /* its operation */
    int stop_kind;                  /* 0 running or paused; 1 the guest shut down; 2 stopped; 3 stopped with an error */
    char stop_text[CEE_VZ_TEXT];    /* the error's text */
    cee_id window;                  /* runWindow's NSWindow (main thread only) */
    int closed;                     /* its window was closed */
    cee_id view;                    /* the machine's view while it runs, in a window or off screen (main thread only) */
    uint32_t display_width;         /* its first display's size in pixels, as configured (0: none) */
    uint32_t display_height;
    double pointer_x, pointer_y;    /* the pointer, in the view's points (ADR 0310; main thread only) */
    unsigned buttons;               /* the buttons held: 1 left, 2 right, 4 middle (main thread only) */
    uint32_t ports;                 /* console ports (ADR 0312), under cee_vz_lock */
    struct cee_vz_port {
        char name[64];
        int from_guest;             /* the pipe's read end: what the guest wrote */
        int to_guest;               /* the other pipe's write end (non-blocking): for the guest */
        int open;                   /* a program in the guest holds it (the console's delegate) */
        uint8_t *pending;           /* bytes for the guest the pipe has not taken yet */
        size_t pending_length;
    } port[4];
    /* Drops and drags (ADR 0318), under cee_vz_lock unless said: the drops not taken (each its paths, every one
       followed by a zero byte); the offer (ADR 0315's encoding: kind 0 paths, 1 promises each a '0' or '1' and a
       name, every one followed by a zero byte); the drag under way and the last drag's number; the promises asked for
       and not taken, and those taken and not kept (their completion handlers); the drags' ends not taken; the mouse
       event a drag would start from (main thread only). */
    struct cee_vz_drop {
        char *paths;
        size_t length;
    } drops[CEE_VZ_DROPS];
    unsigned drop_head, drop_count;
    uint8_t *offer;
    size_t offer_length;
    uint32_t offer_count;
    int offer_kind;
    uint64_t dragging, drag_number, promise_number;
    struct cee_vz_promise {
        uint64_t id, drag;
        uint32_t index;
        int folder;
        char *path;
        size_t length;
    } promises[CEE_VZ_PROMISES];
    unsigned promise_head, promise_count;
    struct cee_vz_kept {
        uint64_t id;
        void *handler;
        double asked;
    } kept[CEE_VZ_PROMISES];
    unsigned kept_count;
    struct cee_vz_end {
        uint64_t drag;
        int dropped;
    } ends[16];
    unsigned end_head, end_count;
    cee_id mouse;
} cee_vz_slots[CEE_VZ_SLOTS];

/* ---- Messages --------------------------------------------------------------------------------------------------- */

static cee_sel cee_vz_sel(const char *name) { return cee_vz.sel(name); }
static cee_id cee_vz_cls(const char *name) { return cee_vz.get_class(name); }
static cee_id cee_vz_msg(cee_id o, const char *s) { return ((cee_id(*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s)); }
static cee_id cee_vz_msg_id(cee_id o, const char *s, cee_id a) {
    return ((cee_id(*)(cee_id, cee_sel, cee_id))cee_vz.send)(o, cee_vz_sel(s), a);
}
static cee_id cee_vz_msg_id_id(cee_id o, const char *s, cee_id a, cee_id b) {
    return ((cee_id(*)(cee_id, cee_sel, cee_id, cee_id))cee_vz.send)(o, cee_vz_sel(s), a, b);
}
static void cee_vz_msg_v(cee_id o, const char *s) { ((void (*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s)); }
static void cee_vz_msg_v_id(cee_id o, const char *s, cee_id a) {
    ((void (*)(cee_id, cee_sel, cee_id))cee_vz.send)(o, cee_vz_sel(s), a);
}
static void cee_vz_msg_v_ulong(cee_id o, const char *s, unsigned long a) {
    ((void (*)(cee_id, cee_sel, unsigned long))cee_vz.send)(o, cee_vz_sel(s), a);
}
static void cee_vz_msg_v_u64(cee_id o, const char *s, uint64_t a) {
    ((void (*)(cee_id, cee_sel, uint64_t))cee_vz.send)(o, cee_vz_sel(s), a);
}
static void cee_vz_msg_v_bool(cee_id o, const char *s, signed char a) {
    ((void (*)(cee_id, cee_sel, signed char))cee_vz.send)(o, cee_vz_sel(s), a);
}
static signed char cee_vz_msg_bool(cee_id o, const char *s) {
    return ((signed char (*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s));
}
static signed char cee_vz_msg_bool_long(cee_id o, const char *s, long a) {
    return ((signed char (*)(cee_id, cee_sel, long))cee_vz.send)(o, cee_vz_sel(s), a);
}
static signed char cee_vz_responds(cee_id o, const char *s) {
    return ((signed char (*)(cee_id, cee_sel, cee_sel))cee_vz.send)(o, cee_vz_sel("respondsToSelector:"), cee_vz_sel(s));
}
static unsigned long cee_vz_msg_ulong(cee_id o, const char *s) {
    return ((unsigned long (*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s));
}
static long cee_vz_msg_long(cee_id o, const char *s) { return ((long (*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s)); }
static uint64_t cee_vz_msg_u64(cee_id o, const char *s) {
    return ((uint64_t(*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s));
}
static double cee_vz_msg_double(cee_id o, const char *s) {
    return ((double (*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s));
}
static const char *cee_vz_msg_cstr(cee_id o, const char *s) {
    return ((const char *(*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s));
}
static const void *cee_vz_msg_ptr(cee_id o, const char *s) {
    return ((const void *(*)(cee_id, cee_sel))cee_vz.send)(o, cee_vz_sel(s));
}
/* -validateWithError:, -requestStopWithError: */
static signed char cee_vz_msg_bool_error(cee_id o, const char *s, cee_id *error) {
    return ((signed char (*)(cee_id, cee_sel, cee_id *))cee_vz.send)(o, cee_vz_sel(s), error);
}
/* A method whose only argument is a completion block. */
static void cee_vz_msg_v_block(cee_id o, const char *s, void *block) {
    ((void (*)(cee_id, cee_sel, void *))cee_vz.send)(o, cee_vz_sel(s), block);
}
/* A method of a URL and a completion block. */
static void cee_vz_msg_v_id_block(cee_id o, const char *s, cee_id a, void *block) {
    ((void (*)(cee_id, cee_sel, cee_id, void *))cee_vz.send)(o, cee_vz_sel(s), a, block);
}

/* An autoreleased NSString of UTF-8 text. */
static cee_id cee_vz_string(const char *text) {
    cee_id s = cee_vz_msg(cee_vz_cls("NSString"), "alloc");
    s = ((cee_id(*)(cee_id, cee_sel, const void *, unsigned long, unsigned long))cee_vz.send)(
        s, cee_vz_sel("initWithBytes:length:encoding:"), text, (unsigned long)strlen(text), 4ul /* UTF-8 */);
    return s != NULL ? cee_vz_msg(s, "autorelease") : NULL;
}

/* An autoreleased file NSURL. */
static cee_id cee_vz_file_url(const char *path) {
    return cee_vz_msg_id(cee_vz_cls("NSURL"), "fileURLWithPath:", cee_vz_string(path));
}

/* An autoreleased NSData of the bytes. */
static cee_id cee_vz_data(const uint8_t *bytes, uint64_t length) {
    return ((cee_id(*)(cee_id, cee_sel, const void *, unsigned long))cee_vz.send)(
        cee_vz_cls("NSData"), cee_vz_sel("dataWithBytes:length:"), length > 0 ? (const void *)bytes : (const void *)"",
        (unsigned long)length);
}

/* An autoreleased NSArray of `count` objects. */
static cee_id cee_vz_array(cee_id *objects, unsigned long count) {
    return ((cee_id(*)(cee_id, cee_sel, cee_id *, unsigned long))cee_vz.send)(
        cee_vz_cls("NSArray"), cee_vz_sel("arrayWithObjects:count:"), objects, count);
}

/* A new object of a class with its plain `init` (+1), or NULL when the class is not there. */
static cee_id cee_vz_new(const char *name) {
    cee_id c = cee_vz_cls(name);
    return c != NULL ? cee_vz_msg(cee_vz_msg(c, "alloc"), "init") : NULL;
}

static void cee_vz_release(cee_id o) {
    if (o != NULL) {
        cee_vz_msg_v(o, "release");
    }
}

/* ---- Words ------------------------------------------------------------------------------------------------------ */

static void cee_vz_copy(char *into, size_t capacity, const char *text) {
    into[0] = 0;
    if (text != NULL) {
        strncpy(into, text, capacity - 1);
        into[capacity - 1] = 0;
    }
}

/* Leaves `text` as this thread's message and gives back `code`. */
static int64_t cee_vz_fail(int64_t code, const char *text) {
    cee_vz_copy(cee_vz_said, sizeof cee_vz_said, text);
    return code;
}

/* An NSError's errno, its text (its description, its domain and code) into `text`. */
static int64_t cee_vz_error(cee_id error, char *text, size_t capacity) {
    if (error == NULL) {
        cee_vz_copy(text, capacity, "Virtualization.framework failed without saying why");
        return -EIO;
    }
    const char *domain = cee_vz_msg_cstr(cee_vz_msg(error, "domain"), "UTF8String");
    long code = cee_vz_msg_long(error, "code");
    cee_id described = cee_vz_msg(error, "localizedDescription");
    const char *words = described != NULL ? cee_vz_msg_cstr(described, "UTF8String") : NULL;
    snprintf(text, capacity, "%s (%s %ld)", words != NULL ? words : "an error", domain != NULL ? domain : "?", code);
    if (words != NULL && strstr(words, "com.apple.security.virtualization") != NULL) {
        return -EACCES; /* the entitlement is missing */
    }
    if (domain == NULL) {
        return -EIO;
    }
    if (strcmp(domain, "VZErrorDomain") == 0) {
        switch (code) {
        case 2:     /* VZErrorInvalidVirtualMachineConfiguration */
        case 3:     /* VZErrorInvalidVirtualMachineState */
        case 4:     /* VZErrorInvalidVirtualMachineStateTransition */
        case 5:     /* VZErrorInvalidDiskImage */
        case 10002: /* VZErrorInvalidRestoreImageCatalog */
        case 10004: /* VZErrorRestoreImageLoadFailed: a file that is not an install image */
        case 10005: /* VZErrorInvalidRestoreImage */
            return -EINVAL;
        case 8: return -ENOSPC;      /* VZErrorOutOfDiskSpace */
        case 10: return -EOPNOTSUPP; /* VZErrorNotSupported */
        default: return -EIO;
        }
    }
    if (strcmp(domain, "NSCocoaErrorDomain") == 0) {
        switch (code) {
        case 4: case 260: return -ENOENT;   /* NSFileNoSuchFileError, NSFileReadNoSuchFileError */
        case 257: case 513: return -EACCES; /* NSFileReadNoPermissionError, NSFileWriteNoPermissionError */
        case 516: return -EEXIST;           /* NSFileWriteFileExistsError */
        case 640: return -ENOSPC;           /* NSFileWriteOutOfSpaceError */
        default: return -EIO;
        }
    }
    if (strcmp(domain, "NSPOSIXErrorDomain") == 0 && code > 0 && code < 256) {
        return -(int64_t)code;
    }
    if (strcmp(domain, "NSURLErrorDomain") == 0) {
        switch (code) {
        case -1001: return -ETIMEDOUT;   /* NSURLErrorTimedOut */
        case -1009: return -ENETUNREACH; /* NSURLErrorNotConnectedToInternet */
        default: return -EIO;
        }
    }
    return -EIO;
}

/* ---- Loading ---------------------------------------------------------------------------------------------------- */

static cee_fn cee_vz_symbol(void *library, const char *name) {
    void *p = dlsym(library, name);
    cee_fn f;
    memcpy(&f, &p, sizeof f); /* ISO C has no object-to-function pointer conversion; POSIX guarantees this one */
    return f;
}

static void cee_vz_guest_stopped(cee_id self, cee_sel cmd, cee_id vm);
static void cee_vz_stopped_with_error(cee_id self, cee_sel cmd, cee_id vm, cee_id error);
static void cee_vz_did_open_port(cee_id self, cee_sel cmd, cee_id device, cee_id port);
static void cee_vz_did_close_port(cee_id self, cee_sel cmd, cee_id device, cee_id port);
struct cee_vz_slot;
static void cee_vz_ports_close(struct cee_vz_slot *s);
static void cee_vz_window_closing(cee_id self, cee_sel cmd, cee_id note);

/* The delegate's class: the machine's two stops (VZVirtualMachineDelegate) and its window's close
   (NSWindowDelegate). */
static void cee_vz_make_delegate(void) {
    cee_id object = cee_vz_cls("NSObject");
    cee_id c = cee_vz.allocate_class(object, "CeeSafeVZDelegate", 0);
    if (c != NULL) {
        void (*stopped)(cee_id, cee_sel, cee_id) = cee_vz_guest_stopped;
        void (*failed)(cee_id, cee_sel, cee_id, cee_id) = cee_vz_stopped_with_error;
        void (*closing)(cee_id, cee_sel, cee_id) = cee_vz_window_closing;
        cee_fn f;
        memcpy(&f, &stopped, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("guestDidStopVirtualMachine:"), f, "v@:@");
        memcpy(&f, &failed, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("virtualMachine:didStopWithError:"), f, "v@:@@");
        memcpy(&f, &closing, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("windowWillClose:"), f, "v@:@");
        void (*opened)(cee_id, cee_sel, cee_id, cee_id) = cee_vz_did_open_port;
        void (*closed)(cee_id, cee_sel, cee_id, cee_id) = cee_vz_did_close_port;
        memcpy(&f, &opened, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("consoleDevice:didOpenPort:"), f, "v@:@@");
        memcpy(&f, &closed, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("consoleDevice:didClosePort:"), f, "v@:@@");
        void *console_protocol = cee_vz.get_protocol("VZVirtioConsoleDeviceDelegate");
        if (console_protocol != NULL) {
            cee_vz.add_protocol(c, console_protocol);
        }
        void *protocol = cee_vz.get_protocol("VZVirtualMachineDelegate");
        if (protocol != NULL) {
            cee_vz.add_protocol(c, protocol);
        }
        cee_vz.register_class(c);
    } else {
        c = cee_vz_cls("CeeSafeVZDelegate");
    }
    cee_vz.delegate = c != NULL ? cee_vz_msg(cee_vz_msg(c, "alloc"), "init") : NULL;
}

static int cee_vz_load(void) {
    pthread_mutex_lock(&cee_vz_lock);
    if (cee_vz.loaded == 0) {
        cee_vz.loaded = -1;
        void *objc = dlopen("/usr/lib/libobjc.A.dylib", RTLD_NOW | RTLD_GLOBAL);
        void *foundation = dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", RTLD_NOW | RTLD_GLOBAL);
        void *core = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW | RTLD_GLOBAL);
        void *security = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_NOW | RTLD_GLOBAL);
        void *vz = dlopen("/System/Library/Frameworks/Virtualization.framework/Virtualization", RTLD_NOW | RTLD_GLOBAL);
        if (objc != NULL && foundation != NULL && core != NULL && security != NULL && vz != NULL) {
            cee_vz.get_class = (cee_id(*)(const char *))cee_vz_symbol(objc, "objc_getClass");
            cee_vz.sel = (cee_sel(*)(const char *))cee_vz_symbol(objc, "sel_registerName");
            cee_vz.send = cee_vz_symbol(objc, "objc_msgSend");
            cee_vz.allocate_class = (cee_id(*)(cee_id, const char *, size_t))cee_vz_symbol(objc, "objc_allocateClassPair");
            cee_vz.add_method = (signed char (*)(cee_id, cee_sel, cee_fn, const char *))cee_vz_symbol(objc, "class_addMethod");
            cee_vz.register_class = (void (*)(cee_id))cee_vz_symbol(objc, "objc_registerClassPair");
            cee_vz.get_protocol = (void *(*)(const char *))cee_vz_symbol(objc, "objc_getProtocol");
            cee_vz.add_protocol = (signed char (*)(cee_id, void *))cee_vz_symbol(objc, "class_addProtocol");
            cee_vz.pool_push = (void *(*)(void))cee_vz_symbol(objc, "objc_autoreleasePoolPush");
            cee_vz.pool_pop = (void (*)(void *))cee_vz_symbol(objc, "objc_autoreleasePoolPop");
            cee_vz.sync_f = (void (*)(void *, void *, void (*)(void *)))cee_vz_symbol(RTLD_DEFAULT, "dispatch_sync_f");
            cee_vz.main_queue = dlsym(RTLD_DEFAULT, "_dispatch_main_q");
            cee_vz.run_in_mode = (int32_t(*)(const void *, double, unsigned char))cee_vz_symbol(core, "CFRunLoopRunInMode");
            cee_vz.default_mode = (const void *const *)dlsym(core, "kCFRunLoopDefaultMode");
            cee_vz.main_loop = (void *(*)(void))cee_vz_symbol(core, "CFRunLoopGetMain");
            cee_vz.wake = (void (*)(void *))cee_vz_symbol(core, "CFRunLoopWakeUp");
            cee_vz.cf_release = (void (*)(const void *))cee_vz_symbol(core, "CFRelease");
            cee_vz.cf_true = (const void *const *)dlsym(core, "kCFBooleanTrue");
            cee_vz.task_create = (void *(*)(const void *))cee_vz_symbol(security, "SecTaskCreateFromSelf");
            cee_vz.task_value =
                (const void *(*)(void *, const void *, void *))cee_vz_symbol(security, "SecTaskCopyValueForEntitlement");
            cee_vz.malloc_block = dlsym(RTLD_DEFAULT, "_NSConcreteMallocBlock");
            cee_vz.block_release = (void (*)(const void *))cee_vz_symbol(RTLD_DEFAULT, "_Block_release");
            cee_vz.block_copy = (void *(*)(const void *))cee_vz_symbol(RTLD_DEFAULT, "_Block_copy");
            if (cee_vz.get_class != NULL && cee_vz.sel != NULL && cee_vz.send != NULL && cee_vz.allocate_class != NULL &&
                cee_vz.add_method != NULL && cee_vz.register_class != NULL && cee_vz.get_protocol != NULL &&
                cee_vz.add_protocol != NULL && cee_vz.pool_push != NULL && cee_vz.pool_pop != NULL &&
                cee_vz.sync_f != NULL && cee_vz.main_queue != NULL && cee_vz.run_in_mode != NULL &&
                cee_vz.default_mode != NULL && cee_vz.main_loop != NULL && cee_vz.wake != NULL &&
                cee_vz.cf_release != NULL && cee_vz.cf_true != NULL && cee_vz.task_create != NULL &&
                cee_vz.task_value != NULL && cee_vz.malloc_block != NULL &&
                cee_vz.block_release != NULL &&
                cee_vz.get_class("VZMacPlatformConfiguration") != NULL /* macOS 12 */) {
                void *pool = cee_vz.pool_push();
                if (cee_vz_msg_bool(cee_vz_cls("VZVirtualMachine"), "isSupported")) {
                    cee_vz_make_delegate();
                    if (cee_vz.delegate != NULL) {
                        cee_vz.loaded = 1;
                    }
                }
                cee_vz.pool_pop(pool);
            }
        }
    }
    int loaded = cee_vz.loaded == 1;
    pthread_mutex_unlock(&cee_vz_lock);
    if (!loaded) {
        cee_vz_fail(0, "macOS virtual machines need macOS 12 or later on Apple silicon, with virtualization");
    }
    return loaded;
}

/* ---- Threads and waits ------------------------------------------------------------------------------------------ */

/* Runs `work` on the main queue: at once on the main thread, else with dispatch_sync_f. */
static void cee_vz_on_main(void (*work)(void *), void *context) {
    if (pthread_main_np()) {
        work(context);
    } else {
        cee_vz.sync_f(cee_vz.main_queue, context, work);
    }
}

/* The main thread: runs its run loop for at most `seconds` (it serves the main queue). */
static void cee_vz_spin(double seconds) {
    void *pool = cee_vz.pool_push();
    int32_t why = cee_vz.run_in_mode(*cee_vz.default_mode, seconds, 1);
    cee_vz.pool_pop(pool);
    if (why == 1) { /* kCFRunLoopRunFinished: nothing to serve here (inside a main-queue block); do not spin hot */
        usleep(10000);
    }
}

static void cee_vz_deadline(struct timespec *at, uint32_t ms) {
    clock_gettime(CLOCK_REALTIME, at);
    at->tv_sec += (time_t)(ms / 1000u);
    at->tv_nsec += (long)(ms % 1000u) * 1000000L;
    if (at->tv_nsec >= 1000000000L) {
        at->tv_sec += 1;
        at->tv_nsec -= 1000000000L;
    }
}

/* The seconds left until `at`, or 0. */
static double cee_vz_left(const struct timespec *at) {
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    double left = (double)(at->tv_sec - now.tv_sec) + (double)(at->tv_nsec - now.tv_nsec) / 1e9;
    return left > 0 ? left : 0;
}

/* Tells a waiter, on whichever thread, that something changed. Called with the lock held. */
static void cee_vz_tell(void) {
    pthread_cond_broadcast(&cee_vz_changed);
    cee_vz.wake(cee_vz.main_loop());
}

/* Waits until `*flag` is not zero, or `timeout_ms` has passed (UINT32_MAX: no limit); its value then. */
static int cee_vz_wait_for(const int *flag, uint32_t timeout_ms) {
    struct timespec at;
    cee_vz_deadline(&at, timeout_ms == UINT32_MAX ? 0u : timeout_ms);
    if (pthread_main_np()) {
        for (;;) {
            pthread_mutex_lock(&cee_vz_lock);
            int value = *flag;
            pthread_mutex_unlock(&cee_vz_lock);
            if (value != 0) {
                return value;
            }
            double left = timeout_ms == UINT32_MAX ? 0.25 : cee_vz_left(&at);
            if (left <= 0) {
                return 0;
            }
            cee_vz_spin(left < 0.25 ? left : 0.25);
        }
    }
    pthread_mutex_lock(&cee_vz_lock);
    while (*flag == 0) {
        if (timeout_ms == UINT32_MAX) {
            pthread_cond_wait(&cee_vz_changed, &cee_vz_lock);
        } else if (pthread_cond_timedwait(&cee_vz_changed, &cee_vz_lock, &at) == ETIMEDOUT) {
            break;
        }
    }
    int value = *flag;
    pthread_mutex_unlock(&cee_vz_lock);
    return value;
}

/* ---- Operations: a completion block and what it learns ---------------------------------------------------------- */

struct cee_vz_block_descriptor {
    unsigned long reserved, size;
};

enum { CEE_VZ_PLAIN, CEE_VZ_STARTED, CEE_VZ_STOPPED, CEE_VZ_RESTORED };

struct cee_vz_op {
    /* The block: its layout is the Block ABI's literal. */
    void *isa;
    int flags, reserved;
    void *invoke;
    const struct cee_vz_block_descriptor *descriptor;
    /* What it learns. */
    int done;
    int64_t result;
    cee_id object; /* a restore image (+1) */
    int slot;      /* the machine's slot, or -1 */
    int kind;      /* what success changes in the slot */
    char text[CEE_VZ_TEXT];
};

static const struct cee_vz_block_descriptor cee_vz_op_descriptor = {0ul, 5 * sizeof(void *)};

/* A completion of (NSError *). */
static void cee_vz_on_done(struct cee_vz_op *op, cee_id error) {
    char text[CEE_VZ_TEXT];
    int64_t result = error != NULL ? cee_vz_error(error, text, sizeof text) : 0;
    pthread_mutex_lock(&cee_vz_lock);
    op->result = result;
    if (result < 0) {
        cee_vz_copy(op->text, sizeof op->text, text);
    } else if (op->slot >= 0) {
        struct cee_vz_slot *s = &cee_vz_slots[op->slot];
        if (op->kind == CEE_VZ_STARTED || op->kind == CEE_VZ_RESTORED) {
            s->stop_kind = 0;
        } else if (op->kind == CEE_VZ_STOPPED && s->stop_kind == 0) {
            s->stop_kind = 2;
            s->stop_text[0] = 0;
        }
    }
    op->done = 1;
    cee_vz_tell();
    pthread_mutex_unlock(&cee_vz_lock);
}

/* A completion of (VZMacOSRestoreImage *, NSError *). */
static void cee_vz_on_image(struct cee_vz_op *op, cee_id image, cee_id error) {
    char text[CEE_VZ_TEXT];
    int64_t result = image == NULL ? cee_vz_error(error, text, sizeof text) : 0;
    if (image != NULL) {
        cee_vz_msg(image, "retain");
    }
    pthread_mutex_lock(&cee_vz_lock);
    op->result = result;
    op->object = image;
    if (result < 0) {
        cee_vz_copy(op->text, sizeof op->text, text);
    }
    op->done = 1;
    cee_vz_tell();
    pthread_mutex_unlock(&cee_vz_lock);
}

/* A new operation whose block calls `invoke` (cee_vz_on_done or cee_vz_on_image), or NULL. The block is a heap block
   of the Block ABI holding one reference, the runtime's (BLOCK_NEEDS_FREE, a count of 1): the framework's copies take
   their own, and the runtime gives its up with cee_vz_op_drop once it has read what the block learnt; libBlocks frees
   the memory (with free: it was calloc'd) when the last is given up. The framework keeps blocks that wrap this one
   until after it has run, and releases them then: memory freed while they hold it, as a "global" block freed by the
   runtime was, is read by that release (a crash in _Block_release, or heap corruption that surfaced later in
   -[VZMacPlatformConfiguration validate]; seen twice in CeeVM's installs, 2026-12-04 and 05). */
static struct cee_vz_op *cee_vz_op_new(int slot, int kind, int image) {
    struct cee_vz_op *op = (struct cee_vz_op *)calloc(1, sizeof *op);
    if (op == NULL) {
        return NULL;
    }
    op->isa = cee_vz.malloc_block;
    op->flags = (1 << 24) | 2; /* BLOCK_NEEDS_FREE; a reference count of 1 (counted in twos) */
    op->descriptor = &cee_vz_op_descriptor;
    if (image) {
        void (*f)(struct cee_vz_op *, cee_id, cee_id) = cee_vz_on_image;
        memcpy(&op->invoke, &f, sizeof f);
    } else {
        void (*f)(struct cee_vz_op *, cee_id) = cee_vz_on_done;
        memcpy(&op->invoke, &f, sizeof f);
    }
    op->slot = slot;
    op->kind = kind;
    return op;
}

/* Gives up the runtime's reference to an operation's block (not used after). */
static void cee_vz_op_drop(struct cee_vz_op *op) {
    cee_vz.block_release(op);
}

/* Waits for an operation's block, then drops it: its result, its text left as this thread's message. */
static int64_t cee_vz_op_finish(struct cee_vz_op *op) {
    cee_vz_wait_for(&op->done, UINT32_MAX);
    int64_t result = op->result;
    if (result < 0) {
        cee_vz_fail(0, op->text);
    }
    cee_vz_op_drop(op);
    return result;
}

/* ---- Handles ---------------------------------------------------------------------------------------------------- */

/* The slot of a handle in use, or -1. Called with the lock held. */
static int cee_vz_slot_of(int64_t handle) {
    if (handle < 0) {
        return -1;
    }
    int slot = (int)(handle & 0xFF);
    uint32_t generation = (uint32_t)(handle >> 8);
    if (slot >= CEE_VZ_SLOTS || !cee_vz_slots[slot].used || cee_vz_slots[slot].generation != generation) {
        return -1;
    }
    return slot;
}

static int cee_vz_slot(int64_t handle) {
    pthread_mutex_lock(&cee_vz_lock);
    int slot = cee_vz_slot_of(handle);
    pthread_mutex_unlock(&cee_vz_lock);
    if (slot < 0) {
        cee_vz_fail(0, "the virtual machine is no longer there");
    }
    return slot;
}

/* The main thread: the slot of a machine, or -1. */
static int cee_vz_slot_of_vm(cee_id vm) {
    for (int i = 0; i < CEE_VZ_SLOTS; i++) {
        if (cee_vz_slots[i].used && cee_vz_slots[i].vm == vm && vm != NULL) {
            return i;
        }
    }
    return -1;
}

static void cee_vz_guest_stopped(cee_id self, cee_sel cmd, cee_id vm) {
    (void)self;
    (void)cmd;
    int slot = cee_vz_slot_of_vm(vm);
    if (slot >= 0) {
        pthread_mutex_lock(&cee_vz_lock);
        cee_vz_slots[slot].stop_kind = 1;
        cee_vz_slots[slot].stop_text[0] = 0;
        cee_vz_tell();
        pthread_mutex_unlock(&cee_vz_lock);
    }
}

static void cee_vz_stopped_with_error(cee_id self, cee_sel cmd, cee_id vm, cee_id error) {
    (void)self;
    (void)cmd;
    int slot = cee_vz_slot_of_vm(vm);
    if (slot >= 0) {
        char text[CEE_VZ_TEXT];
        cee_vz_error(error, text, sizeof text);
        pthread_mutex_lock(&cee_vz_lock);
        cee_vz_slots[slot].stop_kind = 3;
        cee_vz_copy(cee_vz_slots[slot].stop_text, sizeof cee_vz_slots[slot].stop_text, text);
        cee_vz_tell();
        pthread_mutex_unlock(&cee_vz_lock);
    }
}

static void cee_vz_window_closing(cee_id self, cee_sel cmd, cee_id note) {
    (void)self;
    (void)cmd;
    cee_id window = cee_vz_msg(note, "object");
    for (int i = 0; i < CEE_VZ_SLOTS; i++) {
        if (cee_vz_slots[i].used && cee_vz_slots[i].window == window && window != NULL) {
            pthread_mutex_lock(&cee_vz_lock);
            cee_vz_slots[i].closed = 1;
            cee_vz_tell();
            pthread_mutex_unlock(&cee_vz_lock);
        }
    }
}

/* ---- Paths and texts -------------------------------------------------------------------------------------------- */

/* A path from the program as a C string in `into`, a leading "~" the home folder; 0 when it is empty, too long or
   holds a zero byte. */
static int cee_vz_path(char *into, size_t capacity, const uint8_t *text, uint64_t length) {
    if (length == 0 || length >= capacity || memchr(text, 0, (size_t)length) != NULL) {
        return 0;
    }
    size_t at = 0;
    if (text[0] == '~' && (length == 1 || text[1] == '/')) {
        const char *home = getenv("HOME");
        if (home == NULL || strlen(home) + length >= capacity) {
            return 0;
        }
        at = strlen(home);
        memcpy(into, home, at);
        text += 1;
        length -= 1;
    }
    memcpy(into + at, text, (size_t)length);
    into[at + length] = 0;
    return 1;
}

static int cee_vz_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

/* ENOENT, with the path in this thread's message, when it is not there; else 0. */
static int64_t cee_vz_need_file(const char *what, const char *path) {
    if (cee_vz_exists(path)) {
        return 0;
    }
    char text[CEE_VZ_TEXT];
    snprintf(text, sizeof text, "%s: no such file: %s", what, path);
    return cee_vz_fail(-ENOENT, text);
}

static void cee_vz_put_u32(uint8_t *at, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        at[i] = (uint8_t)(v >> (8 * i));
    }
}
static uint32_t cee_vz_get_u32(const uint8_t *at) {
    return (uint32_t)at[0] | ((uint32_t)at[1] << 8) | ((uint32_t)at[2] << 16) | ((uint32_t)at[3] << 24);
}

/* ---- Restore images --------------------------------------------------------------------------------------------- */

/* An image's description into `info` (rt.h); the length it needs. */
static uint64_t cee_vz_describe(cee_id image, uint8_t *info, uint64_t capacity) {
    cee_id url = cee_vz_msg(image, "URL");
    cee_id absolute = url != NULL ? cee_vz_msg(url, "absoluteString") : NULL;
    const char *url_text = absolute != NULL ? cee_vz_msg_cstr(absolute, "UTF8String") : NULL;
    if (url != NULL && cee_vz_msg_bool(url, "isFileURL")) {
        cee_id path = cee_vz_msg(url, "path");
        url_text = path != NULL ? cee_vz_msg_cstr(path, "UTF8String") : url_text;
    }
    cee_id build = cee_vz_msg(image, "buildVersion");
    const char *build_text = build != NULL ? cee_vz_msg_cstr(build, "UTF8String") : NULL;
    cee_vz_version v = ((cee_vz_version(*)(cee_id, cee_sel))cee_vz.send)(image, cee_vz_sel("operatingSystemVersion"));
    char version[128];
    if (v.patch != 0) {
        snprintf(version, sizeof version, "%ld.%ld.%ld (%s)", v.major, v.minor, v.patch, build_text ? build_text : "");
    } else {
        snprintf(version, sizeof version, "%ld.%ld (%s)", v.major, v.minor, build_text ? build_text : "");
    }
    cee_id needs = cee_vz_msg(image, "mostFeaturefulSupportedConfiguration");
    cee_id model = needs != NULL ? cee_vz_msg(needs, "hardwareModel") : NULL;
    cee_id model_data = model != NULL ? cee_vz_msg(model, "dataRepresentation") : NULL;
    uint64_t url_length = url_text != NULL ? strlen(url_text) : 0;
    uint64_t version_length = strlen(version);
    uint64_t model_length = model_data != NULL ? cee_vz_msg_ulong(model_data, "length") : 0;
    uint64_t needed = 32 + url_length + version_length + model_length;
    if (needed > capacity) {
        return needed;
    }
    memset(info, 0, 32);
    if (model_data != NULL && cee_vz_msg_bool(model, "isSupported")) {
        cee_vz_put_u32(info, 1u);
        unsigned long cpus = cee_vz_msg_ulong(needs, "minimumSupportedCPUCount");
        uint64_t bytes = cee_vz_msg_u64(needs, "minimumSupportedMemorySize");
        uint64_t mib = (bytes + 1048575u) / 1048576u;
        cee_vz_put_u32(info + 4, cpus > 0xFFFFFFFFul ? 0xFFFFFFFFu : (uint32_t)cpus);
        cee_vz_put_u32(info + 8, (uint32_t)mib);
        cee_vz_put_u32(info + 12, (uint32_t)(mib >> 32));
    } else {
        model_length = 0;
        needed = 32 + url_length + version_length;
    }
    cee_vz_put_u32(info + 16, (uint32_t)url_length);
    cee_vz_put_u32(info + 20, (uint32_t)version_length);
    cee_vz_put_u32(info + 24, (uint32_t)model_length);
    uint8_t *at = info + 32;
    if (url_length > 0) {
        memcpy(at, url_text, (size_t)url_length);
    }
    at += url_length;
    memcpy(at, version, (size_t)version_length);
    at += version_length;
    if (model_length > 0) {
        memcpy(at, cee_vz_msg_ptr(model_data, "bytes"), (size_t)model_length);
    }
    return needed;
}

static int cee_vz_entitled(void);

/* A failure of the framework's, as PermissionDenied when the program lacks the entitlement (the framework then fails
   with errors of its own: "Installation service returned an unexpected error"). */
static int64_t cee_vz_refused(int64_t result, char *text, size_t capacity) {
    if (result < 0 && result != -ENOENT && !cee_vz_entitled()) {
        size_t n = strlen(text);
        snprintf(text + n, capacity - n, "; the program lacks the com.apple.security.virtualization entitlement");
        return -EACCES;
    }
    return result;
}

/* Loads an image file (`path`), or fetches the newest this Mac supports (NULL), and describes it. */
static int64_t cee_vz_image(const char *path, uint8_t *info, uint64_t capacity) {
    struct cee_vz_op *op = cee_vz_op_new(-1, CEE_VZ_PLAIN, 1);
    if (op == NULL) {
        return cee_vz_fail(-ENOMEM, "out of memory");
    }
    void *pool = cee_vz.pool_push();
    cee_id images = cee_vz_cls("VZMacOSRestoreImage");
    if (path != NULL) {
        cee_vz_msg_v_id_block(images, "loadFileURL:completionHandler:", cee_vz_file_url(path), op);
    } else {
        cee_vz_msg_v_block(images, "fetchLatestSupportedWithCompletionHandler:", op);
    }
    cee_vz.pool_pop(pool);
    cee_vz_wait_for(&op->done, UINT32_MAX);
    int64_t result = cee_vz_refused(op->result, op->text, sizeof op->text);
    cee_id image = op->object;
    if (result < 0) {
        cee_vz_fail(0, op->text);
    }
    cee_vz_op_drop(op);
    if (result < 0) {
        return result;
    }
    pool = cee_vz.pool_push();
    uint64_t needed = cee_vz_describe(image, info, capacity);
    cee_vz.pool_pop(pool);
    cee_vz_release(image);
    return (int64_t)needed;
}

int64_t ceesafe_vz_image_load(const uint8_t *path, uint64_t length, uint8_t *info, uint64_t capacity) {
    char file[CEE_VZ_PATH];
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    if (!cee_vz_path(file, sizeof file, path, length)) {
        return cee_vz_fail(-EINVAL, "the image's path is empty, too long or holds a zero byte");
    }
    int64_t missing = cee_vz_need_file("the restore image", file);
    return missing < 0 ? missing : cee_vz_image(file, info, capacity);
}

int64_t ceesafe_vz_image_latest(uint8_t *info, uint64_t capacity) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    return cee_vz_image(NULL, info, capacity);
}

/* ---- Platforms -------------------------------------------------------------------------------------------------- */

/* The identity's layout: "CVZ1", the hardware model's length (u32) and bytes, the machine identifier's length (u32)
   and bytes, little-endian. */
#define CEE_VZ_IDENTITY_MAGIC "CVZ1"

int64_t ceesafe_vz_platform_create(const uint8_t *aux, uint64_t aux_length, const uint8_t *model, uint64_t model_length,
                                   uint8_t *identity, uint64_t capacity) {
    char file[CEE_VZ_PATH];
    char text[CEE_VZ_TEXT];
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    if (!cee_vz_path(file, sizeof file, aux, aux_length)) {
        return cee_vz_fail(-EINVAL, "the auxiliary storage's path is empty, too long or holds a zero byte");
    }
    if (cee_vz_exists(file)) {
        snprintf(text, sizeof text, "the auxiliary storage file is already there: %s", file);
        return cee_vz_fail(-EEXIST, text);
    }
    int64_t result = 0;
    void *pool = cee_vz.pool_push();
    cee_id hardware = model_length > 0 && model_length < 0x100000u
                          ? cee_vz_msg_id(cee_vz_msg(cee_vz_cls("VZMacHardwareModel"), "alloc"),
                                          "initWithDataRepresentation:", cee_vz_data(model, model_length))
                          : NULL;
    cee_id identifier = NULL;
    if (hardware == NULL) {
        result = cee_vz_fail(-EINVAL, "not a hardware model (a restore image's requirements give one)");
    } else if (!cee_vz_msg_bool(hardware, "isSupported")) {
        result = cee_vz_fail(-EOPNOTSUPP, "this Mac cannot run a virtual machine of this hardware model");
    } else {
        identifier = cee_vz_new("VZMacMachineIdentifier");
        cee_id data = identifier != NULL ? cee_vz_msg(identifier, "dataRepresentation") : NULL;
        uint64_t id_length = data != NULL ? cee_vz_msg_ulong(data, "length") : 0;
        uint64_t needed = 12 + model_length + id_length;
        if (data == NULL) {
            result = cee_vz_fail(-EIO, "no machine identifier was made");
        } else if (needed > capacity) {
            result = cee_vz_fail(-ENOBUFS, "the identity is longer than the runtime's buffer");
        } else {
            cee_id error = NULL;
            cee_id storage = ((cee_id(*)(cee_id, cee_sel, cee_id, cee_id, unsigned long, cee_id *))cee_vz.send)(
                cee_vz_msg(cee_vz_cls("VZMacAuxiliaryStorage"), "alloc"),
                cee_vz_sel("initCreatingStorageAtURL:hardwareModel:options:error:"), cee_vz_file_url(file), hardware,
                0ul, &error);
            if (storage == NULL) {
                result = cee_vz_error(error, text, sizeof text);
                result = cee_vz_refused(result, text, sizeof text);
                cee_vz_fail(0, text);
            } else {
                cee_vz_release(storage);
                memcpy(identity, CEE_VZ_IDENTITY_MAGIC, 4);
                cee_vz_put_u32(identity + 4, (uint32_t)model_length);
                memcpy(identity + 8, model, (size_t)model_length);
                cee_vz_put_u32(identity + 8 + model_length, (uint32_t)id_length);
                memcpy(identity + 12 + model_length, cee_vz_msg_ptr(data, "bytes"), (size_t)id_length);
                result = (int64_t)needed;
            }
        }
    }
    cee_vz_release(identifier);
    cee_vz_release(hardware);
    cee_vz.pool_pop(pool);
    return result;
}

/* ---- Configurations --------------------------------------------------------------------------------------------- */

#define CEE_VZ_DISKS 16
#define CEE_VZ_DISPLAYS 4
#define CEE_VZ_SHARES 64
#define CEE_VZ_PORTS 4         /* console ports (ADR 0312) */
#define CEE_VZ_PORT_NAME 64

/* A configuration as lib/std encodes it (macvm.cee, MacVmConfig.encode): little-endian, each text a u32 length and
   its bytes. 1 (u32), CPUs (u32), memory in MiB (u64), flags (u32: 1 the Mac keyboard and trackpad, 2 sound output,
   4 sound input, 8 a NAT network), the MAC (6 bytes, 2 zero), the auxiliary storage's path (text), the identity
   (text); disks (u32 count; each read-only u32, path text); displays (u32 count; each width, height, pixels per inch,
   u32); shares (u32 count; each read-only u32, tag text, folder text). */
struct cee_vz_config {
    uint32_t cpus, flags;
    uint64_t memory_mib;
    uint8_t mac[6];
    char aux[CEE_VZ_PATH];
    const uint8_t *identity;
    uint32_t identity_length;
    uint32_t disks, displays, shares;
    char *disk[CEE_VZ_DISKS];
    uint32_t disk_read_only[CEE_VZ_DISKS];
    uint32_t display[CEE_VZ_DISPLAYS][3];
    char *share_tag[CEE_VZ_SHARES];
    char *share_folder[CEE_VZ_SHARES];
    uint32_t share_read_only[CEE_VZ_SHARES];
    uint32_t ports;
    char *port_name[CEE_VZ_PORTS];
};

struct cee_vz_reader {
    const uint8_t *at;
    uint64_t left;
    int bad;
};

static uint32_t cee_vz_read_u32(struct cee_vz_reader *r) {
    if (r->left < 4) {
        r->bad = 1;
        return 0;
    }
    uint32_t v = cee_vz_get_u32(r->at);
    r->at += 4;
    r->left -= 4;
    return v;
}

static const uint8_t *cee_vz_read_bytes(struct cee_vz_reader *r, uint32_t *length) {
    *length = cee_vz_read_u32(r);
    if (r->bad || r->left < *length) {
        r->bad = 1;
        return NULL;
    }
    const uint8_t *bytes = r->at;
    r->at += *length;
    r->left -= *length;
    return bytes;
}

/* A path text, its "~" expanded, in a block of its own (the caller frees it); NULL when it is not one. */
static char *cee_vz_read_path(struct cee_vz_reader *r) {
    uint32_t length;
    const uint8_t *bytes = cee_vz_read_bytes(r, &length);
    char *path = bytes != NULL ? (char *)malloc(CEE_VZ_PATH) : NULL;
    if (path != NULL && !cee_vz_path(path, CEE_VZ_PATH, bytes, length)) {
        free(path);
        path = NULL;
    }
    if (path == NULL) {
        r->bad = 1;
    }
    return path;
}

/* A plain text (not a path) in a block of its own. */
static char *cee_vz_read_text(struct cee_vz_reader *r) {
    uint32_t length;
    const uint8_t *bytes = cee_vz_read_bytes(r, &length);
    char *text = NULL;
    if (bytes != NULL && length > 0 && length < 256 && memchr(bytes, 0, length) == NULL) {
        text = (char *)malloc((size_t)length + 1);
        if (text != NULL) {
            memcpy(text, bytes, length);
            text[length] = 0;
        }
    }
    if (text == NULL) {
        r->bad = 1;
    }
    return text;
}

static void cee_vz_config_free(struct cee_vz_config *c) {
    for (uint32_t i = 0; i < CEE_VZ_DISKS; i++) {
        free(c->disk[i]);
    }
    for (uint32_t i = 0; i < CEE_VZ_SHARES; i++) {
        free(c->share_tag[i]);
        free(c->share_folder[i]);
    }
    for (uint32_t i = 0; i < CEE_VZ_PORTS; i++) {
        free(c->port_name[i]);
    }
}

static int64_t cee_vz_config_read(struct cee_vz_config *c, const uint8_t *bytes, uint64_t length) {
    struct cee_vz_reader r = {bytes, length, 0};
    if (cee_vz_read_u32(&r) != 1u) {
        return cee_vz_fail(-EINVAL, "not a configuration of this runtime");
    }
    c->cpus = cee_vz_read_u32(&r);
    uint32_t low = cee_vz_read_u32(&r);
    c->memory_mib = (uint64_t)low | ((uint64_t)cee_vz_read_u32(&r) << 32);
    c->flags = cee_vz_read_u32(&r);
    if (r.left < 8) {
        return cee_vz_fail(-EINVAL, "not a configuration of this runtime");
    }
    memcpy(c->mac, r.at, 6);
    r.at += 8;
    r.left -= 8;
    uint32_t aux_length;
    const uint8_t *aux = cee_vz_read_bytes(&r, &aux_length);
    if (aux == NULL || !cee_vz_path(c->aux, sizeof c->aux, aux, aux_length)) {
        return cee_vz_fail(-EINVAL, "the auxiliary storage's path is empty, too long or holds a zero byte");
    }
    c->identity = cee_vz_read_bytes(&r, &c->identity_length);
    c->disks = cee_vz_read_u32(&r);
    if (r.bad || c->disks > CEE_VZ_DISKS) {
        return cee_vz_fail(-EINVAL, "more than 16 disks");
    }
    for (uint32_t i = 0; i < c->disks; i++) {
        c->disk_read_only[i] = cee_vz_read_u32(&r);
        c->disk[i] = cee_vz_read_path(&r);
    }
    c->displays = cee_vz_read_u32(&r);
    if (r.bad || c->displays > CEE_VZ_DISPLAYS) {
        return cee_vz_fail(-EINVAL, "a disk's path is empty, too long or holds a zero byte, or more than 4 displays");
    }
    for (uint32_t i = 0; i < c->displays; i++) {
        for (int k = 0; k < 3; k++) {
            c->display[i][k] = cee_vz_read_u32(&r);
        }
    }
    c->shares = cee_vz_read_u32(&r);
    if (r.bad || c->shares > CEE_VZ_SHARES) {
        return cee_vz_fail(-EINVAL, "more than 64 shared folders");
    }
    for (uint32_t i = 0; i < c->shares; i++) {
        c->share_read_only[i] = cee_vz_read_u32(&r);
        c->share_tag[i] = cee_vz_read_text(&r);
        c->share_folder[i] = cee_vz_read_path(&r);
    }
    if (r.bad) {
        return cee_vz_fail(-EINVAL, "a shared folder's tag (1 to 255 bytes) or path is not one");
    }
    /* ADR 0312: the console ports' names (an encoding of before it ends here: none). */
    c->ports = r.left > 0 ? cee_vz_read_u32(&r) : 0;
    if (r.bad || c->ports > CEE_VZ_PORTS) {
        return cee_vz_fail(-EINVAL, "more than 4 console ports");
    }
    for (uint32_t i = 0; i < c->ports; i++) {
        c->port_name[i] = cee_vz_read_text(&r);
        size_t n = c->port_name[i] != NULL ? strlen(c->port_name[i]) : 0;
        int printable = n > 0 && n < CEE_VZ_PORT_NAME;
        for (size_t k = 0; printable && k < n; k++) {
            printable = c->port_name[i][k] > 0x20 && c->port_name[i][k] < 0x7F;
        }
        if (!printable) {
            return cee_vz_fail(-EINVAL, "a console port's name is not 1 to 63 bytes of printable ASCII");
        }
    }
    if (r.bad || r.left != 0) {
        return cee_vz_fail(-EINVAL, "not a configuration of this runtime");
    }
    return 0;
}

/* The program's com.apple.security.virtualization entitlement (1), or none (0). */
static int cee_vz_entitled(void) {
    void *task = cee_vz.task_create(NULL);
    if (task == NULL) {
        return 1; /* the system cannot say: the framework will */
    }
    void *pool = cee_vz.pool_push();
    const void *value = cee_vz.task_value(task, cee_vz_string("com.apple.security.virtualization"), NULL);
    cee_vz.pool_pop(pool);
    int yes = value != NULL && value == *cee_vz.cf_true;
    if (value != NULL) {
        cee_vz.cf_release(value);
    }
    cee_vz.cf_release(task);
    return yes;
}

struct cee_vz_make {
    struct cee_vz_config *config;
    int slot;
    int64_t result;
    char text[CEE_VZ_TEXT];
};

/* Appends an object (+1, released here) to a C array of at most `limit`; 0 when it is NULL. */
static int cee_vz_add(cee_id *list, unsigned long *count, cee_id object) {
    if (object == NULL) {
        return 0;
    }
    cee_vz_msg(object, "autorelease");
    list[(*count)++] = object;
    return 1;
}

/* The main queue: the configuration's objects, validated, and the machine. */
/* ---- Console ports (ADR 0312) ------------------------------------------------------------------------------------ */

/* A slot's ports' pipes closed and their pending bytes freed. Called with cee_vz_lock held (or before the slot is
   shared). */
static void cee_vz_ports_close(struct cee_vz_slot *s) {
    for (uint32_t i = 0; i < s->ports && i < CEE_VZ_PORTS; i++) {
        if (s->port[i].from_guest >= 0) close(s->port[i].from_guest);
        if (s->port[i].to_guest >= 0) close(s->port[i].to_guest);
        s->port[i].from_guest = -1;
        s->port[i].to_guest = -1;
        free(s->port[i].pending);
        s->port[i].pending = NULL;
        s->port[i].pending_length = 0;
    }
    s->ports = 0;
}

/* The main thread, making the machine: a virtio console of the configuration's ports, each joined to two pipes (the
   guest's side's ends in the attachment, which closes them with it; this side's kept in the slot). */
static int64_t cee_vz_add_ports(struct cee_vz_config *c, int slot, cee_id config, char *text, size_t capacity) {
    if (c->ports == 0) {
        return 0;
    }
    if (cee_vz_cls("VZVirtioConsoleDeviceConfiguration") == NULL || cee_vz_cls("VZVirtioConsolePortConfiguration") == NULL) {
        cee_vz_copy(text, capacity, "console ports need macOS 13 or later");
        return -EOPNOTSUPP;
    }
    cee_id console = cee_vz_new("VZVirtioConsoleDeviceConfiguration");
    cee_id ports = cee_vz_msg(console, "ports");
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    for (uint32_t i = 0; i < c->ports; i++) {
        int from_guest[2], to_guest[2];
        if (pipe(from_guest) != 0) {
            cee_vz_release(console);
            cee_vz_copy(text, capacity, "no pipe for a console port");
            return -EMFILE;
        }
        if (pipe(to_guest) != 0) {
            close(from_guest[0]);
            close(from_guest[1]);
            cee_vz_release(console);
            cee_vz_copy(text, capacity, "no pipe for a console port");
            return -EMFILE;
        }
        for (int k = 0; k < 2; k++) {
            (void)fcntl(from_guest[k], F_SETFD, FD_CLOEXEC);
            (void)fcntl(to_guest[k], F_SETFD, FD_CLOEXEC);
        }
        (void)fcntl(to_guest[1], F_SETFL, fcntl(to_guest[1], F_GETFL) | O_NONBLOCK);
        cee_id reading = ((cee_id(*)(cee_id, cee_sel, int, signed char))cee_vz.send)(
            cee_vz_msg(cee_vz_cls("NSFileHandle"), "alloc"), cee_vz_sel("initWithFileDescriptor:closeOnDealloc:"),
            to_guest[0], 1);
        cee_id writing = ((cee_id(*)(cee_id, cee_sel, int, signed char))cee_vz.send)(
            cee_vz_msg(cee_vz_cls("NSFileHandle"), "alloc"), cee_vz_sel("initWithFileDescriptor:closeOnDealloc:"),
            from_guest[1], 1);
        cee_id attachment = cee_vz_msg_id_id(cee_vz_msg(cee_vz_cls("VZFileHandleSerialPortAttachment"), "alloc"),
                                             "initWithFileHandleForReading:fileHandleForWriting:", reading, writing);
        cee_vz_release(reading);
        cee_vz_release(writing);
        cee_id port = cee_vz_new("VZVirtioConsolePortConfiguration");
        cee_vz_msg_v_id(port, "setName:", cee_vz_string(c->port_name[i]));
        cee_vz_msg_v_bool(port, "setIsConsole:", 0);
        cee_vz_msg_v_id(port, "setAttachment:", attachment);
        cee_vz_release(attachment);
        ((void (*)(cee_id, cee_sel, cee_id, unsigned long))cee_vz.send)(ports, cee_vz_sel("setObject:atIndexedSubscript:"),
                                                                       port, (unsigned long)i);
        cee_vz_release(port);
        pthread_mutex_lock(&cee_vz_lock);
        cee_vz_copy(s->port[i].name, sizeof s->port[i].name, c->port_name[i]);
        s->port[i].from_guest = from_guest[0];
        s->port[i].to_guest = to_guest[1];
        s->port[i].open = 0;
        s->port[i].pending = NULL;
        s->port[i].pending_length = 0;
        s->ports = i + 1;
        pthread_mutex_unlock(&cee_vz_lock);
    }
    cee_id devices[1] = {console};
    cee_vz_msg_v_id(config, "setConsoleDevices:", cee_vz_array(devices, 1));
    cee_vz_release(console);
    return 0;
}

/* The console's delegate: a program in the guest opened (1) or closed (0) a port. The main queue. */
static void cee_vz_port_opened(cee_id device, cee_id port, int open) {
    const char *name = cee_vz_msg_cstr(port, "name");
    if (name == NULL) {
        return;
    }
    pthread_mutex_lock(&cee_vz_lock);
    for (int i = 0; i < CEE_VZ_SLOTS; i++) {
        struct cee_vz_slot *s = &cee_vz_slots[i];
        if (!s->used || s->vm == NULL || s->ports == 0) {
            continue;
        }
        cee_id consoles = cee_vz_msg(s->vm, "consoleDevices");
        cee_id first = consoles != NULL && cee_vz_msg_ulong(consoles, "count") > 0
                           ? ((cee_id(*)(cee_id, cee_sel, unsigned long))cee_vz.send)(consoles, cee_vz_sel("objectAtIndex:"), 0ul)
                           : NULL;
        if (first != device) {
            continue;
        }
        for (uint32_t k = 0; k < s->ports; k++) {
            if (strcmp(s->port[k].name, name) == 0) {
                s->port[k].open = open;
            }
        }
    }
    cee_vz_tell();
    pthread_mutex_unlock(&cee_vz_lock);
}

static void cee_vz_did_open_port(cee_id self, cee_sel cmd, cee_id device, cee_id port) {
    (void)self; (void)cmd;
    cee_vz_port_opened(device, port, 1);
}

static void cee_vz_did_close_port(cee_id self, cee_sel cmd, cee_id device, cee_id port) {
    (void)self; (void)cmd;
    cee_vz_port_opened(device, port, 0);
}

static void cee_vz_make_work(void *context) {
    struct cee_vz_make *m = (struct cee_vz_make *)context;
    struct cee_vz_config *c = m->config;
    void *pool = cee_vz.pool_push();
    cee_id error = NULL;
    m->result = 0;

    /* The platform: the identity's hardware model and machine identifier, and the auxiliary storage. */
    cee_id hardware = NULL, identifier = NULL;
    if (c->identity_length >= 12 && memcmp(c->identity, CEE_VZ_IDENTITY_MAGIC, 4) == 0) {
        uint32_t model_length = cee_vz_get_u32(c->identity + 4);
        if (model_length <= c->identity_length - 12) {
            uint32_t id_length = cee_vz_get_u32(c->identity + 8 + model_length);
            if (id_length == c->identity_length - 12 - model_length) {
                hardware = cee_vz_msg_id(cee_vz_msg(cee_vz_cls("VZMacHardwareModel"), "alloc"),
                                         "initWithDataRepresentation:", cee_vz_data(c->identity + 8, model_length));
                identifier = cee_vz_msg_id(cee_vz_msg(cee_vz_cls("VZMacMachineIdentifier"), "alloc"),
                                           "initWithDataRepresentation:",
                                           cee_vz_data(c->identity + 12 + model_length, id_length));
            }
        }
    }
    if (hardware == NULL || identifier == NULL) {
        cee_vz_release(hardware);
        cee_vz_release(identifier);
        m->result = -EINVAL;
        cee_vz_copy(m->text, sizeof m->text, "not a platform's identity (MacPlatform.identity() gives one)");
        cee_vz.pool_pop(pool);
        return;
    }
    if (!cee_vz_msg_bool(hardware, "isSupported")) {
        cee_vz_release(hardware);
        cee_vz_release(identifier);
        m->result = -EOPNOTSUPP;
        cee_vz_copy(m->text, sizeof m->text, "this Mac cannot run a virtual machine of this hardware model");
        cee_vz.pool_pop(pool);
        return;
    }
    cee_id storages = cee_vz_cls("VZMacAuxiliaryStorage");
    cee_id storage = cee_vz_msg(storages, "alloc");
    storage = cee_vz_responds(storage, "initWithURL:") ? cee_vz_msg_id(storage, "initWithURL:", cee_vz_file_url(c->aux))
                                                        : cee_vz_msg_id(storage, "initWithContentsOfURL:",
                                                                        cee_vz_file_url(c->aux)); /* macOS 12 */
    cee_id platform = cee_vz_new("VZMacPlatformConfiguration");
    cee_vz_msg_v_id(platform, "setHardwareModel:", hardware);
    cee_vz_msg_v_id(platform, "setMachineIdentifier:", identifier);
    cee_vz_msg_v_id(platform, "setAuxiliaryStorage:", storage);
    cee_vz_release(hardware);
    cee_vz_release(identifier);
    cee_vz_release(storage);

    cee_id config = cee_vz_new("VZVirtualMachineConfiguration");
    cee_vz_msg_v_id(config, "setPlatform:", platform);
    cee_vz_release(platform);
    cee_id boot = cee_vz_new("VZMacOSBootLoader");
    cee_vz_msg_v_id(config, "setBootLoader:", boot);
    cee_vz_release(boot);
    cee_vz_msg_v_ulong(config, "setCPUCount:", (unsigned long)c->cpus);
    cee_vz_msg_v_u64(config, "setMemorySize:", c->memory_mib * 1048576u);

    cee_id list[CEE_VZ_SHARES];
    unsigned long count = 0;

    /* Disks: virtio block devices over raw images, the first the boot disk. */
    for (uint32_t i = 0; i < c->disks && m->result == 0; i++) {
        error = NULL;
        cee_id attachment = ((cee_id(*)(cee_id, cee_sel, cee_id, signed char, cee_id *))cee_vz.send)(
            cee_vz_msg(cee_vz_cls("VZDiskImageStorageDeviceAttachment"), "alloc"),
            cee_vz_sel("initWithURL:readOnly:error:"), cee_vz_file_url(c->disk[i]), c->disk_read_only[i] ? 1 : 0,
            &error);
        if (attachment == NULL) {
            m->result = cee_vz_error(error, m->text, sizeof m->text);
            break;
        }
        cee_vz_add(list, &count,
                   cee_vz_msg_id(cee_vz_msg(cee_vz_cls("VZVirtioBlockDeviceConfiguration"), "alloc"),
                                 "initWithAttachment:", attachment));
        cee_vz_release(attachment);
    }
    cee_vz_msg_v_id(config, "setStorageDevices:", cee_vz_array(list, count));

    /* The network: NAT through the Mac, with the program's MAC address. */
    count = 0;
    if (c->flags & 8u) {
        cee_id network = cee_vz_new("VZVirtioNetworkDeviceConfiguration");
        cee_id nat = cee_vz_new("VZNATNetworkDeviceAttachment");
        cee_vz_msg_v_id(network, "setAttachment:", nat);
        cee_vz_release(nat);
        char words[32];
        snprintf(words, sizeof words, "%02x:%02x:%02x:%02x:%02x:%02x", c->mac[0], c->mac[1], c->mac[2], c->mac[3],
                 c->mac[4], c->mac[5]);
        cee_id mac = cee_vz_msg_id(cee_vz_msg(cee_vz_cls("VZMACAddress"), "alloc"), "initWithString:",
                                   cee_vz_string(words));
        if (mac == NULL || !cee_vz_msg_bool(mac, "isUnicastAddress")) {
            m->result = -EINVAL;
            cee_vz_copy(m->text, sizeof m->text, "the network's MAC address is not a unicast address");
        } else {
            cee_vz_msg_v_id(network, "setMACAddress:", mac);
        }
        cee_vz_release(mac);
        cee_vz_add(list, &count, network);
    }
    cee_vz_msg_v_id(config, "setNetworkDevices:", cee_vz_array(list, count));

    /* Graphics: Mac displays of the given sizes. */
    count = 0;
    if (c->displays > 0) {
        cee_id displays[CEE_VZ_DISPLAYS];
        unsigned long shown = 0;
        for (uint32_t i = 0; i < c->displays; i++) {
            cee_vz_add(displays, &shown,
                       ((cee_id(*)(cee_id, cee_sel, long, long, long))cee_vz.send)(
                           cee_vz_msg(cee_vz_cls("VZMacGraphicsDisplayConfiguration"), "alloc"),
                           cee_vz_sel("initWithWidthInPixels:heightInPixels:pixelsPerInch:"), (long)c->display[i][0],
                           (long)c->display[i][1], (long)c->display[i][2]));
        }
        cee_id graphics = cee_vz_new("VZMacGraphicsDeviceConfiguration");
        cee_vz_msg_v_id(graphics, "setDisplays:", cee_vz_array(displays, shown));
        cee_vz_add(list, &count, graphics);
    }
    cee_vz_msg_v_id(config, "setGraphicsDevices:", cee_vz_array(list, count));

    /* The keyboard and pointer: the Mac's (macOS 14 and 13), else USB ones. */
    count = 0;
    if ((c->flags & 1u) && !cee_vz_add(list, &count, cee_vz_new("VZMacKeyboardConfiguration"))) {
        cee_vz_add(list, &count, cee_vz_new("VZUSBKeyboardConfiguration"));
    }
    cee_vz_msg_v_id(config, "setKeyboards:", cee_vz_array(list, count));
    count = 0;
    if ((c->flags & 1u) && !cee_vz_add(list, &count, cee_vz_new("VZMacTrackpadConfiguration"))) {
        cee_vz_add(list, &count, cee_vz_new("VZUSBScreenCoordinatePointingDeviceConfiguration"));
    }
    cee_vz_msg_v_id(config, "setPointingDevices:", cee_vz_array(list, count));

    /* Sound: virtio, to the Mac's output and from its input. */
    count = 0;
    if (c->flags & 6u) {
        cee_id streams[2];
        unsigned long n = 0;
        if (c->flags & 2u) {
            cee_id out = cee_vz_new("VZVirtioSoundDeviceOutputStreamConfiguration");
            cee_id sink = cee_vz_new("VZHostAudioOutputStreamSink");
            cee_vz_msg_v_id(out, "setSink:", sink);
            cee_vz_release(sink);
            cee_vz_add(streams, &n, out);
        }
        if (c->flags & 4u) {
            cee_id in = cee_vz_new("VZVirtioSoundDeviceInputStreamConfiguration");
            cee_id source = cee_vz_new("VZHostAudioInputStreamSource");
            cee_vz_msg_v_id(in, "setSource:", source);
            cee_vz_release(source);
            cee_vz_add(streams, &n, in);
        }
        cee_id sound = cee_vz_new("VZVirtioSoundDeviceConfiguration");
        cee_vz_msg_v_id(sound, "setStreams:", cee_vz_array(streams, n));
        cee_vz_add(list, &count, sound);
    }
    cee_vz_msg_v_id(config, "setAudioDevices:", cee_vz_array(list, count));

    /* Shared folders: one virtio file system under the automount tag, each folder by its name. */
    count = 0;
    if (c->shares > 0 && m->result == 0) {
        cee_id names[CEE_VZ_SHARES], folders[CEE_VZ_SHARES];
        unsigned long n = 0;
        for (uint32_t i = 0; i < c->shares; i++) {
            names[n] = cee_vz_string(c->share_tag[i]);
            cee_vz_add(folders, &n,
                       ((cee_id(*)(cee_id, cee_sel, cee_id, signed char))cee_vz.send)(
                           cee_vz_msg(cee_vz_cls("VZSharedDirectory"), "alloc"), cee_vz_sel("initWithURL:readOnly:"),
                           cee_vz_file_url(c->share_folder[i]), c->share_read_only[i] ? 1 : 0));
        }
        cee_id directories = ((cee_id(*)(cee_id, cee_sel, cee_id *, cee_id *, unsigned long))cee_vz.send)(
            cee_vz_cls("NSDictionary"), cee_vz_sel("dictionaryWithObjects:forKeys:count:"), folders, names, n);
        cee_id share = cee_vz_msg_id(cee_vz_msg(cee_vz_cls("VZMultipleDirectoryShare"), "alloc"),
                                     "initWithDirectories:", directories);
        cee_id filesystems = cee_vz_cls("VZVirtioFileSystemDeviceConfiguration");
        cee_id tag = cee_vz_responds(filesystems, "macOSGuestAutomountTag")
                         ? cee_vz_msg(filesystems, "macOSGuestAutomountTag")
                         : cee_vz_string("com.apple.virtio-fs.automount"); /* its value, before macOS 13 */
        cee_id device = cee_vz_msg_id(cee_vz_msg(filesystems, "alloc"), "initWithTag:", tag);
        cee_vz_msg_v_id(device, "setShare:", share);
        cee_vz_release(share);
        cee_vz_add(list, &count, device);
    }
    cee_vz_msg_v_id(config, "setDirectorySharingDevices:", cee_vz_array(list, count));

    /* Console ports (ADR 0312). */
    if (m->result == 0) {
        int64_t made = cee_vz_add_ports(c, m->slot, config, m->text, sizeof m->text);
        if (made < 0) {
            m->result = made;
        }
    }

    /* Always: entropy and a memory balloon. */
    count = 0;
    cee_vz_add(list, &count, cee_vz_new("VZVirtioEntropyDeviceConfiguration"));
    cee_vz_msg_v_id(config, "setEntropyDevices:", cee_vz_array(list, count));
    count = 0;
    cee_vz_add(list, &count, cee_vz_new("VZVirtioTraditionalMemoryBalloonDeviceConfiguration"));
    cee_vz_msg_v_id(config, "setMemoryBalloonDevices:", cee_vz_array(list, count));

    if (m->result == 0) {
        error = NULL;
        if (!cee_vz_msg_bool_error(config, "validateWithError:", &error)) {
            m->result = cee_vz_error(error, m->text, sizeof m->text);
        }
    }
    if (m->result == 0) {
        cee_id vm = ((cee_id(*)(cee_id, cee_sel, cee_id, void *))cee_vz.send)(
            cee_vz_msg(cee_vz_cls("VZVirtualMachine"), "alloc"), cee_vz_sel("initWithConfiguration:queue:"), config,
            cee_vz.main_queue);
        if (vm == NULL) {
            m->result = -EIO;
            cee_vz_copy(m->text, sizeof m->text, "the framework made no virtual machine of the configuration");
        } else {
            cee_vz_msg_v_id(vm, "setDelegate:", cee_vz.delegate);
            cee_vz_slots[m->slot].vm = vm;
            if (c->ports > 0) {
                cee_id consoles = cee_vz_msg(vm, "consoleDevices");
                if (consoles != NULL && cee_vz_msg_ulong(consoles, "count") > 0) {
                    cee_id device = ((cee_id(*)(cee_id, cee_sel, unsigned long))cee_vz.send)(
                        consoles, cee_vz_sel("objectAtIndex:"), 0ul);
                    if (device != NULL && cee_vz_responds(device, "setDelegate:")) {
                        cee_vz_msg_v_id(device, "setDelegate:", cee_vz.delegate);
                    }
                }
            }
            cee_vz_slots[m->slot].display_width = c->displays > 0 ? c->display[0][0] : 0;
            cee_vz_slots[m->slot].display_height = c->displays > 0 ? c->display[0][1] : 0;
            cee_vz_slots[m->slot].view = NULL;
            cee_vz_slots[m->slot].buttons = 0;
        }
    }
    cee_vz_release(config);
    cee_vz.pool_pop(pool);
}

int64_t ceesafe_vz_create(const uint8_t *bytes, uint64_t length) {
    char text[CEE_VZ_TEXT];
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    struct cee_vz_config *c = (struct cee_vz_config *)calloc(1, sizeof *c);
    if (c == NULL) {
        return cee_vz_fail(-ENOMEM, "out of memory");
    }
    int64_t result = cee_vz_config_read(c, bytes, length);
    /* Sizes first, before anything else is looked at: a machine of no CPUs, or of more memory than this Mac has. */
    if (result == 0) {
        void *pool = cee_vz.pool_push();
        cee_id configs = cee_vz_cls("VZVirtualMachineConfiguration");
        unsigned long least_cpus = cee_vz_msg_ulong(configs, "minimumAllowedCPUCount");
        unsigned long most_cpus = cee_vz_msg_ulong(configs, "maximumAllowedCPUCount");
        uint64_t least_memory = cee_vz_msg_u64(configs, "minimumAllowedMemorySize");
        uint64_t most_memory = cee_vz_msg_u64(configs, "maximumAllowedMemorySize");
        cee_vz.pool_pop(pool);
        uint64_t physical = 0;
        size_t size = sizeof physical;
        if (sysctlbyname("hw.memsize", &physical, &size, NULL, 0) == 0 && physical > 0 && physical < most_memory) {
            most_memory = physical;
        }
        if (c->cpus < least_cpus || c->cpus > most_cpus) {
            snprintf(text, sizeof text, "%u CPUs: a virtual machine on this Mac has %lu to %lu", c->cpus, least_cpus,
                     most_cpus);
            result = cee_vz_fail(-EINVAL, text);
        } else if (c->memory_mib > most_memory / 1048576u || c->memory_mib * 1048576u < least_memory) {
            snprintf(text, sizeof text, "%llu MiB of memory: a virtual machine on this Mac has %llu to %llu MiB",
                     (unsigned long long)c->memory_mib, (unsigned long long)((least_memory + 1048575u) / 1048576u),
                     (unsigned long long)(most_memory / 1048576u));
            result = cee_vz_fail(-EINVAL, text);
        }
    }
    if (result == 0 && !cee_vz_entitled()) {
        result = cee_vz_fail(-EACCES, "the program lacks the com.apple.security.virtualization entitlement "
                                      "([target.macos] entitlements, ADR 0295)");
    }
    if (result == 0) {
        result = cee_vz_need_file("the auxiliary storage", c->aux);
    }
    for (uint32_t i = 0; i < c->disks && result == 0; i++) {
        result = cee_vz_need_file("a disk image", c->disk[i]);
    }
    for (uint32_t i = 0; i < c->shares && result == 0; i++) {
        result = cee_vz_need_file("a shared folder", c->share_folder[i]);
    }
    int slot = -1;
    uint32_t generation = 0;
    if (result == 0) {
        pthread_mutex_lock(&cee_vz_lock);
        for (int i = 0; i < CEE_VZ_SLOTS; i++) {
            if (!cee_vz_slots[i].used) {
                slot = i;
                break;
            }
        }
        if (slot >= 0) {
            struct cee_vz_slot *s = &cee_vz_slots[slot];
            s->used = 1; /* reserved; its machine is set on the main queue */
            s->generation += 1;
            s->vm = NULL;
            s->installer = NULL;
            s->install = NULL;
            s->stop_kind = 2; /* not started */
            s->stop_text[0] = 0;
            s->window = NULL;
            s->closed = 0;
            s->ports = 0;
            generation = s->generation;
        }
        pthread_mutex_unlock(&cee_vz_lock);
        if (slot < 0) {
            result = cee_vz_fail(-EMFILE, "more than 32 virtual machines at once");
        }
    }
    if (result == 0) {
        struct cee_vz_make make;
        make.config = c;
        make.slot = slot;
        make.result = 0;
        make.text[0] = 0;
        cee_vz_on_main(cee_vz_make_work, &make);
        if (make.result < 0) {
            result = cee_vz_fail(make.result, make.text);
            pthread_mutex_lock(&cee_vz_lock);
            cee_vz_ports_close(&cee_vz_slots[slot]);
            cee_vz_slots[slot].used = 0;
            pthread_mutex_unlock(&cee_vz_lock);
        }
    }
    cee_vz_config_free(c);
    free(c);
    return result < 0 ? result : (((int64_t)generation << 8) | slot);
}

/* ---- Its life --------------------------------------------------------------------------------------------------- */

static const char *cee_vz_state_name(long state) {
    static const char *const names[] = {"stopped", "running", "paused",   "in error", "starting",
                                        "pausing", "resuming", "stopping", "saving",   "restoring"};
    return state >= 0 && state < 10 ? names[state] : "unknown";
}

struct cee_vz_call {
    int slot;
    uint32_t what; /* 1 start, 2 requestStop, 3 stop, 4 pause, 5 resume, 6 save, 7 restore; 8 stop if it can */
    const char *path;
    struct cee_vz_op *op; /* the operation whose block will answer, or NULL when the call has answered */
    int64_t result;
    char text[CEE_VZ_TEXT];
};

/* Refuses a call in the machine's state. */
static void cee_vz_refuse(struct cee_vz_call *c, cee_id vm, const char *what) {
    c->result = -EINVAL;
    snprintf(c->text, sizeof c->text, "the virtual machine cannot %s while it is %s", what,
             cee_vz_state_name(cee_vz_msg_long(vm, "state")));
}

static void cee_vz_control_work(void *context) {
    struct cee_vz_call *c = (struct cee_vz_call *)context;
    void *pool = cee_vz.pool_push();
    cee_id vm = cee_vz_slots[c->slot].vm;
    static const char *const names[] = {"", "start", "be asked to stop", "stop", "pause", "resume", "save its state",
                                        "restore a state"};
    static const char *const can[] = {"", "canStart", "canRequestStop", "canStop", "canPause", "canResume",
                                      NULL, NULL};
    static const char *const sends[] = {"", "startWithCompletionHandler:", NULL, "stopWithCompletionHandler:",
                                        "pauseWithCompletionHandler:", "resumeWithCompletionHandler:",
                                        "saveMachineStateToURL:completionHandler:",
                                        "restoreMachineStateFromURL:completionHandler:"};
    c->result = 0;
    c->op = NULL;
    uint32_t what = c->what == 8 ? 3u : c->what;
    if (vm == NULL) {
        c->result = -EBADF;
        cee_vz_copy(c->text, sizeof c->text, "the virtual machine is no longer there");
    } else if ((what == 6 || what == 7) && !cee_vz_responds(vm, sends[what])) {
        c->result = -EOPNOTSUPP;
        cee_vz_copy(c->text, sizeof c->text, "saving and restoring a virtual machine's state need macOS 14");
    } else if (what == 3 && !cee_vz_responds(vm, "canStop")) {
        c->result = -EOPNOTSUPP;
        cee_vz_copy(c->text, sizeof c->text, "stopping a virtual machine at once needs macOS 12");
    } else if (can[what] != NULL && !cee_vz_msg_bool(vm, can[what])) {
        if (c->what != 8) {
            cee_vz_refuse(c, vm, names[what]);
        }
    } else if (what == 2) {
        cee_id error = NULL;
        if (!cee_vz_msg_bool_error(vm, "requestStopWithError:", &error)) {
            c->result = cee_vz_error(error, c->text, sizeof c->text);
        }
    } else {
        int kind = what == 1 ? CEE_VZ_STARTED : what == 3 ? CEE_VZ_STOPPED : what == 7 ? CEE_VZ_RESTORED : CEE_VZ_PLAIN;
        c->op = cee_vz_op_new(c->slot, kind, 0);
        if (c->op == NULL) {
            c->result = -ENOMEM;
            cee_vz_copy(c->text, sizeof c->text, "out of memory");
        } else if (what == 6 || what == 7) {
            cee_vz_msg_v_id_block(vm, sends[what], cee_vz_file_url(c->path), c->op);
        } else {
            cee_vz_msg_v_block(vm, sends[what], c->op);
        }
    }
    cee_vz.pool_pop(pool);
}

/* Runs a control on the main queue and waits for its answer. */
static int64_t cee_vz_control(int slot, uint32_t what, const char *path) {
    struct cee_vz_call call;
    call.slot = slot;
    call.what = what;
    call.path = path;
    call.op = NULL;
    call.result = 0;
    call.text[0] = 0;
    cee_vz_on_main(cee_vz_control_work, &call);
    if (call.result < 0) {
        return cee_vz_fail(call.result, call.text);
    }
    return call.op != NULL ? cee_vz_op_finish(call.op) : 0;
}

int64_t ceesafe_vz_control(int64_t handle, uint32_t what, const uint8_t *path, uint64_t length) {
    char file[CEE_VZ_PATH];
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    if (what < 1 || what > 7) {
        return cee_vz_fail(-EINVAL, "not a control of a virtual machine");
    }
    if (what == 6 || what == 7) {
        if (!cee_vz_path(file, sizeof file, path, length)) {
            return cee_vz_fail(-EINVAL, "the state file's path is empty, too long or holds a zero byte");
        }
        if (what == 7) {
            int64_t missing = cee_vz_need_file("the saved state", file);
            if (missing < 0) {
                return missing;
            }
        }
    }
    return cee_vz_control(slot, what, what == 6 || what == 7 ? file : NULL);
}

struct cee_vz_ask {
    int slot;
    long state;
    double fraction;
};

static void cee_vz_state_work(void *context) {
    struct cee_vz_ask *a = (struct cee_vz_ask *)context;
    cee_id vm = cee_vz_slots[a->slot].vm;
    a->state = vm != NULL ? cee_vz_msg_long(vm, "state") : 3;
}

int64_t ceesafe_vz_state(int64_t handle) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    struct cee_vz_ask ask = {cee_vz_slot(handle), 0, 0};
    if (ask.slot < 0) {
        return -EBADF;
    }
    cee_vz_on_main(cee_vz_state_work, &ask);
    return ask.state >= 0 && ask.state < 10 ? (int64_t)ask.state : 3;
}

/* The stop's kind (0 none yet), its text left as this thread's message when it is an error. */
static int64_t cee_vz_stop_kind(int slot) {
    pthread_mutex_lock(&cee_vz_lock);
    int kind = cee_vz_slots[slot].stop_kind;
    if (kind == 3) {
        cee_vz_copy(cee_vz_said, sizeof cee_vz_said, cee_vz_slots[slot].stop_text);
    }
    pthread_mutex_unlock(&cee_vz_lock);
    return kind;
}

int64_t ceesafe_vz_wait(int64_t handle, uint32_t timeout_ms) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    cee_vz_wait_for(&cee_vz_slots[slot].stop_kind, timeout_ms); /* UINT32_MAX: no limit */
    return cee_vz_stop_kind(slot);
}

/* ---- Installing ------------------------------------------------------------------------------------------------- */

struct cee_vz_install {
    int slot;
    const char *ipsw;
    int64_t result;
    char text[CEE_VZ_TEXT];
};

static void cee_vz_install_work(void *context) {
    struct cee_vz_install *i = (struct cee_vz_install *)context;
    struct cee_vz_slot *s = &cee_vz_slots[i->slot];
    void *pool = cee_vz.pool_push();
    i->result = 0;
    if (s->vm == NULL) {
        i->result = -EBADF;
        cee_vz_copy(i->text, sizeof i->text, "the virtual machine is no longer there");
    } else if (s->installer != NULL) {
        i->result = -EBUSY;
        cee_vz_copy(i->text, sizeof i->text, "an install is already running on this virtual machine");
    } else if (cee_vz_msg_long(s->vm, "state") != 0) {
        i->result = -EINVAL;
        snprintf(i->text, sizeof i->text, "macOS is installed on a stopped virtual machine, not one %s",
                 cee_vz_state_name(cee_vz_msg_long(s->vm, "state")));
    } else {
        struct cee_vz_op *op = cee_vz_op_new(i->slot, CEE_VZ_PLAIN, 0);
        cee_id installer = op != NULL ? cee_vz_msg_id_id(cee_vz_msg(cee_vz_cls("VZMacOSInstaller"), "alloc"),
                                                         "initWithVirtualMachine:restoreImageURL:", s->vm,
                                                         cee_vz_file_url(i->ipsw))
                                      : NULL;
        if (installer == NULL) {
            if (op != NULL) {
                cee_vz_op_drop(op);
            }
            i->result = -ENOMEM;
            cee_vz_copy(i->text, sizeof i->text, "no installer was made");
        } else {
            pthread_mutex_lock(&cee_vz_lock);
            s->installer = installer;
            s->install = op;
            pthread_mutex_unlock(&cee_vz_lock);
            cee_vz_msg_v_block(installer, "installWithCompletionHandler:", op);
        }
    }
    cee_vz.pool_pop(pool);
}

int64_t ceesafe_vz_install_begin(int64_t handle, const uint8_t *ipsw, uint64_t length) {
    char file[CEE_VZ_PATH];
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    if (!cee_vz_path(file, sizeof file, ipsw, length)) {
        return cee_vz_fail(-EINVAL, "the image's path is empty, too long or holds a zero byte");
    }
    int64_t missing = cee_vz_need_file("the restore image", file);
    if (missing < 0) {
        return missing;
    }
    struct cee_vz_install install;
    install.slot = slot;
    install.ipsw = file;
    install.text[0] = 0;
    cee_vz_on_main(cee_vz_install_work, &install);
    return install.result < 0 ? cee_vz_fail(install.result, install.text) : 0;
}

static void cee_vz_progress_work(void *context) {
    struct cee_vz_ask *a = (struct cee_vz_ask *)context;
    cee_id installer = cee_vz_slots[a->slot].installer;
    cee_id progress = installer != NULL ? cee_vz_msg(installer, "progress") : NULL;
    a->fraction = progress != NULL ? cee_vz_msg_double(progress, "fractionCompleted") : 0;
}

static void cee_vz_cancel_work(void *context) {
    struct cee_vz_ask *a = (struct cee_vz_ask *)context;
    cee_id installer = cee_vz_slots[a->slot].installer;
    cee_id progress = installer != NULL ? cee_vz_msg(installer, "progress") : NULL;
    if (progress != NULL) {
        cee_vz_msg_v(progress, "cancel");
    }
}

static void cee_vz_installed_work(void *context) {
    struct cee_vz_ask *a = (struct cee_vz_ask *)context;
    cee_vz_release(cee_vz_slots[a->slot].installer);
    cee_vz_slots[a->slot].installer = NULL;
}

int64_t ceesafe_vz_install_poll(int64_t handle, uint32_t timeout_ms) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    struct cee_vz_ask ask = {cee_vz_slot(handle), 0, 0};
    if (ask.slot < 0) {
        return -EBADF;
    }
    pthread_mutex_lock(&cee_vz_lock);
    struct cee_vz_op *op = cee_vz_slots[ask.slot].install;
    pthread_mutex_unlock(&cee_vz_lock);
    if (op == NULL) {
        return cee_vz_fail(-EINVAL, "no install is running on this virtual machine");
    }
    if (cee_vz_wait_for(&op->done, timeout_ms)) {
        cee_vz_on_main(cee_vz_installed_work, &ask);
        pthread_mutex_lock(&cee_vz_lock);
        cee_vz_slots[ask.slot].install = NULL;
        pthread_mutex_unlock(&cee_vz_lock);
        int64_t result = cee_vz_op_finish(op);
        return result < 0 ? result : CEE_VZ_DONE;
    }
    cee_vz_on_main(cee_vz_progress_work, &ask);
    double f = ask.fraction < 0 ? 0 : ask.fraction > 1 ? 1 : ask.fraction;
    return (int64_t)(f * 1000000.0);
}

/* ---- Running: a window, or none --------------------------------------------------------------------------------- */

static void cee_vz_after_close(int slot) {
    /* The power button, then 20 s for the guest to shut down, then at once. */
    pthread_mutex_lock(&cee_vz_lock);
    int kind = cee_vz_slots[slot].stop_kind;
    pthread_mutex_unlock(&cee_vz_lock);
    if (kind != 0) {
        return;
    }
    if (cee_vz_control(slot, 2, NULL) == 0) {
        cee_vz_wait_for(&cee_vz_slots[slot].stop_kind, 20000u);
    }
    pthread_mutex_lock(&cee_vz_lock);
    kind = cee_vz_slots[slot].stop_kind;
    pthread_mutex_unlock(&cee_vz_lock);
    if (kind == 0) {
        cee_vz_control(slot, 8, NULL);
        pthread_mutex_lock(&cee_vz_lock);
        if (cee_vz_slots[slot].stop_kind == 0) {
            cee_vz_slots[slot].stop_kind = 2; /* stopped, whatever its state */
        }
        pthread_mutex_unlock(&cee_vz_lock);
    }
}

static int cee_vz_appkit(void) {
    static int state; /* the main thread only */
    if (state == 0) {
        state = dlopen("/System/Library/Frameworks/AppKit.framework/AppKit", RTLD_NOW | RTLD_GLOBAL) != NULL ? 1 : -1;
    }
    return state == 1;
}

/* ---- Drops on and drags out of the machine's window (ADR 0318) ------------------------------------------------------
   The window's content is a CeeSafeVmContainer holding the machine's view at its full size: it takes file drops (as
   ADR 0150's view does) and is the source of the drags the runtime starts from an offer (ADR 0315's promises, with a
   CeeSafeVmPromiseDelegate of its own). Queues are under cee_vz_lock: the program takes from them on any thread. */

/* A completion handler: its function takes the block and an NSError (nil when written). */
struct cee_vz_handler {
    void *isa;
    int flags, reserved;
    void (*invoke)(void *, cee_id);
};

/* The monotonic clock in seconds (a promise's age; any thread). */
static double cee_vz_clock(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static cee_id cee_vz_msg_id_ulong(cee_id o, const char *s, unsigned long a) {
    return ((cee_id(*)(cee_id, cee_sel, unsigned long))cee_vz.send)(o, cee_vz_sel(s), a);
}

/* The slot whose window `window` is, or -1 (main thread). */
static int cee_vz_window_slot(cee_id window) {
    for (int k = 0; k < CEE_VZ_SLOTS; k++) {
        if (cee_vz_slots[k].used && window != NULL && cee_vz_slots[k].window == window) {
            return k;
        }
    }
    return -1;
}

/* Calls a kept handler (not under the lock): written, or failed with an error the target shows. */
static void cee_vz_complete(void *handler, int written) {
    void *pool = cee_vz.pool_push();
    cee_id error = NULL;
    if (!written) {
        error = ((cee_id(*)(cee_id, cee_sel, cee_id, long, cee_id))cee_vz.send)(
            cee_vz_cls("NSError"), cee_vz_sel("errorWithDomain:code:userInfo:"), cee_vz_string("org.ceesafe.macvm"), 1l,
            NULL);
    }
    ((struct cee_vz_handler *)handler)->invoke(handler, error);
    cee_vz.block_release(handler);
    cee_vz.pool_pop(pool);
}

/* The handler of promise `id`, taken out of the slot (under the lock), or NULL. */
static void *cee_vz_take_kept(struct cee_vz_slot *s, uint64_t id) {
    for (unsigned k = 0; k < s->kept_count; k++) {
        if (s->kept[k].id == id) {
            void *handler = s->kept[k].handler;
            s->kept[k] = s->kept[s->kept_count - 1u];
            s->kept_count--;
            return handler;
        }
    }
    return NULL;
}

/* Promises not kept in time failed (`all`: every one, and the queues emptied: the machine's window is gone). */
static void cee_vz_expire(struct cee_vz_slot *s, int all) {
    double now = cee_vz_clock();
    for (;;) {
        void *handler = NULL;
        pthread_mutex_lock(&cee_vz_lock);
        for (unsigned k = 0; k < s->kept_count; k++) {
            if (all || now - s->kept[k].asked > CEE_VZ_PROMISE_SECONDS) {
                handler = cee_vz_take_kept(s, s->kept[k].id);
                break;
            }
        }
        if (handler == NULL && all) {
            while (s->drop_count > 0) {
                free(s->drops[s->drop_head].paths);
                s->drop_head = (s->drop_head + 1u) % CEE_VZ_DROPS;
                s->drop_count--;
            }
            while (s->promise_count > 0) {
                free(s->promises[s->promise_head].path);
                s->promise_head = (s->promise_head + 1u) % CEE_VZ_PROMISES;
                s->promise_count--;
            }
            free(s->offer);
            s->offer = NULL;
            s->offer_length = 0;
            s->dragging = 0;
        }
        pthread_mutex_unlock(&cee_vz_lock);
        if (handler == NULL) {
            return;
        }
        cee_vz_complete(handler, 0);
    }
}

/* The drag's file URLs, an autoreleased NSArray, or NULL. */
static cee_id cee_vz_drag_urls(cee_id info) {
    cee_id board = cee_vz_msg(info, "draggingPasteboard");
    if (board == NULL) {
        return NULL;
    }
    cee_id classes = cee_vz_msg_id(cee_vz_cls("NSArray"), "arrayWithObject:", cee_vz_cls("NSURL"));
    cee_id yes = ((cee_id(*)(cee_id, cee_sel, signed char))cee_vz.send)(cee_vz_cls("NSNumber"),
                                                                       cee_vz_sel("numberWithBool:"), 1);
    cee_id options = ((cee_id(*)(cee_id, cee_sel, cee_id, cee_id))cee_vz.send)(
        cee_vz_cls("NSDictionary"), cee_vz_sel("dictionaryWithObject:forKey:"), yes,
        cee_vz_string("NSPasteboardURLReadingFileURLsOnlyKey"));
    return cee_vz_msg_id_id(board, "readObjectsForClasses:options:", classes, options);
}

/* draggingEntered: and draggingUpdated:: copy for a drag of files, where the source allows it (else generic, link). */
static unsigned long cee_vz_dragging(cee_id self, cee_sel cmd, cee_id info) {
    (void)self;
    (void)cmd;
    void *pool = cee_vz.pool_push();
    cee_id urls = cee_vz_drag_urls(info);
    unsigned long count = urls != NULL ? cee_vz_msg_ulong(urls, "count") : 0ul;
    unsigned long mask = cee_vz_msg_ulong(info, "draggingSourceOperationMask");
    cee_vz.pool_pop(pool);
    if (count == 0) {
        return 0ul;
    }
    return (mask & 1ul) ? 1ul : (mask & 4ul) ? 4ul : (mask & 2ul) ? 2ul : 0ul;
}

/* performDragOperation:: the paths queued for the program. */
static signed char cee_vz_perform_drag(cee_id self, cee_sel cmd, cee_id info) {
    (void)cmd;
    int slot = cee_vz_window_slot(cee_vz_msg(self, "window"));
    if (slot < 0) {
        return 0;
    }
    void *pool = cee_vz.pool_push();
    cee_id urls = cee_vz_drag_urls(info);
    unsigned long count = urls != NULL ? cee_vz_msg_ulong(urls, "count") : 0ul;
    char *text = NULL;
    size_t length = 0;
    for (unsigned long k = 0; k < count; k++) {
        cee_id url = cee_vz_msg(cee_vz_msg_id_ulong(urls, "objectAtIndex:", k), "filePathURL");
        cee_id path = url != NULL ? cee_vz_msg(url, "path") : NULL;
        const char *utf8 = path != NULL ? cee_vz_msg_cstr(path, "UTF8String") : NULL;
        if (utf8 == NULL) {
            continue;
        }
        size_t n = strlen(utf8);
        char *grown = (char *)realloc(text, length + n + 1u);
        if (grown == NULL) {
            break;
        }
        text = grown;
        memcpy(text + length, utf8, n + 1u);
        length += n + 1u;
    }
    cee_vz.pool_pop(pool);
    if (length == 0) {
        free(text);
        return 0;
    }
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    pthread_mutex_lock(&cee_vz_lock);
    if (s->drop_count < CEE_VZ_DROPS) {
        struct cee_vz_drop *d = &s->drops[(s->drop_head + s->drop_count) % CEE_VZ_DROPS];
        d->paths = text;
        d->length = length;
        s->drop_count++;
        text = NULL;
    }
    pthread_cond_broadcast(&cee_vz_changed);
    pthread_mutex_unlock(&cee_vz_lock);
    free(text);
    return 1;
}

static signed char cee_vz_prepare_drag(cee_id self, cee_sel cmd, cee_id info) {
    return cee_vz_dragging(self, cmd, info) != 0ul;
}

static signed char cee_vz_no_periodic(cee_id self, cee_sel cmd) {
    (void)self;
    (void)cmd;
    return 0;
}

/* draggingSession:sourceOperationMaskForDraggingContext:: copy. */
static unsigned long cee_vz_source_mask(cee_id self, cee_sel cmd, cee_id session, long context) {
    (void)self;
    (void)cmd;
    (void)session;
    (void)context;
    return 1ul;
}

/* draggingSession:endedAtPoint:operation:: the drag's end queued; the button is up. */
static void cee_vz_source_ended(cee_id self, cee_sel cmd, cee_id session, double x, double y, unsigned long operation) {
    (void)cmd;
    (void)session;
    (void)x;
    (void)y;
    int slot = cee_vz_window_slot(cee_vz_msg(self, "window"));
    if (slot < 0) {
        return;
    }
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    if (s->mouse != NULL) {
        cee_vz_release(s->mouse);
        s->mouse = NULL;
    }
    pthread_mutex_lock(&cee_vz_lock);
    if (s->dragging != 0 && s->end_count < 16u) {
        struct cee_vz_end *e = &s->ends[(s->end_head + s->end_count) % 16u];
        e->drag = s->dragging;
        e->dropped = operation != 0ul;
        s->end_count++;
    }
    s->dragging = 0;
    pthread_cond_broadcast(&cee_vz_changed);
    pthread_mutex_unlock(&cee_vz_lock);
}

/* A promise provider's userInfo, [drag, index, name, folder, slot]: the item k. */
static cee_id cee_vz_promise_info(cee_id provider, unsigned long k) {
    cee_id info = cee_vz_msg(provider, "userInfo");
    return info != NULL && cee_vz_msg_ulong(info, "count") > k ? cee_vz_msg_id_ulong(info, "objectAtIndex:", k) : NULL;
}

/* filePromiseProvider:fileNameForType:. */
static cee_id cee_vz_promise_name(cee_id self, cee_sel cmd, cee_id provider, cee_id type) {
    (void)self;
    (void)cmd;
    (void)type;
    cee_id name = cee_vz_promise_info(provider, 2);
    return name != NULL ? name : cee_vz_string("Untitled");
}

/* filePromiseProvider:writePromiseToURL:completionHandler:: queued for the program, the handler kept; failed at once
   when it cannot be. */
static void cee_vz_promise_write(cee_id self, cee_sel cmd, cee_id provider, cee_id url, void *handler) {
    (void)self;
    (void)cmd;
    if (handler == NULL) {
        return;
    }
    void *pool = cee_vz.pool_push();
    cee_id drag = cee_vz_promise_info(provider, 0), index = cee_vz_promise_info(provider, 1);
    cee_id folder = cee_vz_promise_info(provider, 3), slot_number = cee_vz_promise_info(provider, 4);
    cee_id path = url != NULL ? cee_vz_msg(url, "path") : NULL;
    const char *utf8 = path != NULL ? cee_vz_msg_cstr(path, "UTF8String") : NULL;
    void *copy = cee_vz.block_copy(handler);
    int queued = 0;
    long slot = slot_number != NULL ? cee_vz_msg_long(slot_number, "longValue") : -1;
    if (utf8 != NULL && drag != NULL && index != NULL && slot >= 0 && slot < CEE_VZ_SLOTS) {
        size_t n = strlen(utf8);
        char *kept_path = (char *)malloc(n + 1u);
        struct cee_vz_slot *s = &cee_vz_slots[slot];
        pthread_mutex_lock(&cee_vz_lock);
        if (kept_path != NULL && s->used && s->promise_count < CEE_VZ_PROMISES && s->kept_count < CEE_VZ_PROMISES) {
            memcpy(kept_path, utf8, n + 1u);
            struct cee_vz_promise *q = &s->promises[(s->promise_head + s->promise_count) % CEE_VZ_PROMISES];
            q->id = ++s->promise_number;
            q->drag = (uint64_t)cee_vz_msg_ulong(drag, "unsignedLongLongValue");
            q->index = (uint32_t)cee_vz_msg_ulong(index, "unsignedLongValue");
            q->folder = folder != NULL && cee_vz_msg_bool(folder, "boolValue");
            q->path = kept_path;
            q->length = n;
            s->promise_count++;
            s->kept[s->kept_count].id = q->id;
            s->kept[s->kept_count].handler = copy;
            s->kept[s->kept_count].asked = cee_vz_clock();
            s->kept_count++;
            queued = 1;
            kept_path = NULL;
            pthread_cond_broadcast(&cee_vz_changed);
        }
        pthread_mutex_unlock(&cee_vz_lock);
        free(kept_path);
    }
    if (!queued) {
        cee_vz_complete(copy, 0);
    }
    cee_vz.pool_pop(pool);
}

/* The container's and the promise delegate's classes, made once (main thread). */
static void cee_vz_make_drag_classes(void) {
    if (cee_vz.container_class != NULL) {
        return;
    }
    cee_fn f;
    cee_id c = cee_vz.allocate_class(cee_vz_cls("NSView"), "CeeSafeVmContainer", 0);
    if (c != NULL) {
        unsigned long (*dragging)(cee_id, cee_sel, cee_id) = cee_vz_dragging;
        signed char (*perform)(cee_id, cee_sel, cee_id) = cee_vz_perform_drag;
        signed char (*prepare)(cee_id, cee_sel, cee_id) = cee_vz_prepare_drag;
        signed char (*periodic)(cee_id, cee_sel) = cee_vz_no_periodic;
        unsigned long (*mask)(cee_id, cee_sel, cee_id, long) = cee_vz_source_mask;
        void (*ended)(cee_id, cee_sel, cee_id, double, double, unsigned long) = cee_vz_source_ended;
        memcpy(&f, &dragging, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("draggingEntered:"), f, "Q@:@");
        cee_vz.add_method(c, cee_vz_sel("draggingUpdated:"), f, "Q@:@");
        memcpy(&f, &prepare, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("prepareForDragOperation:"), f, "c@:@");
        memcpy(&f, &perform, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("performDragOperation:"), f, "c@:@");
        memcpy(&f, &periodic, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("wantsPeriodicDraggingUpdates"), f, "c@:");
        memcpy(&f, &mask, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("draggingSession:sourceOperationMaskForDraggingContext:"), f, "Q@:@q");
        memcpy(&f, &ended, sizeof f);
        cee_vz.add_method(c, cee_vz_sel("draggingSession:endedAtPoint:operation:"), f, "v@:@{CGPoint=dd}Q");
        void *source = cee_vz.get_protocol("NSDraggingSource");
        if (source != NULL) {
            cee_vz.add_protocol(c, source);
        }
        cee_vz.register_class(c);
    } else {
        c = cee_vz_cls("CeeSafeVmContainer");
    }
    cee_vz.container_class = c;
    if (cee_vz.block_copy != NULL && cee_vz.block_release != NULL && cee_vz_cls("NSFilePromiseProvider") != NULL) {
        cee_id d = cee_vz.allocate_class(cee_vz_cls("NSObject"), "CeeSafeVmPromiseDelegate", 0);
        if (d != NULL) {
            cee_id (*named)(cee_id, cee_sel, cee_id, cee_id) = cee_vz_promise_name;
            void (*write)(cee_id, cee_sel, cee_id, cee_id, void *) = cee_vz_promise_write;
            memcpy(&f, &named, sizeof f);
            cee_vz.add_method(d, cee_vz_sel("filePromiseProvider:fileNameForType:"), f, "@@:@@");
            memcpy(&f, &write, sizeof f);
            cee_vz.add_method(d, cee_vz_sel("filePromiseProvider:writePromiseToURL:completionHandler:"), f, "v@:@@@?");
            void *protocol = cee_vz.get_protocol("NSFilePromiseProviderDelegate");
            if (protocol != NULL) {
                cee_vz.add_protocol(d, protocol);
            }
            cee_vz.register_class(d);
        } else {
            d = cee_vz_cls("CeeSafeVmPromiseDelegate");
        }
        cee_vz.promise_delegate = d != NULL ? cee_vz_msg(cee_vz_msg(d, "alloc"), "init") : NULL;
    }
}

static cee_id cee_vz_u64(uint64_t v) {
    return ((cee_id(*)(cee_id, cee_sel, unsigned long long))cee_vz.send)(
        cee_vz_cls("NSNumber"), cee_vz_sel("numberWithUnsignedLongLong:"), (unsigned long long)v);
}

/* The offer's drag, started from the kept event (main thread, in the run loop); the offer consumed. */
static void cee_vz_start_drag(int slot, cee_id container) {
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    pthread_mutex_lock(&cee_vz_lock);
    uint8_t *items = s->offer;
    size_t length = s->offer_length;
    uint32_t count = s->offer_count;
    int kind = s->offer_kind;
    s->offer = NULL;
    s->offer_length = 0;
    uint64_t drag = s->drag_number + 1u;
    pthread_mutex_unlock(&cee_vz_lock);
    if (items == NULL) {
        return;
    }
    void *pool = cee_vz.pool_push();
    cee_id list = cee_vz_msg(cee_vz_cls("NSMutableArray"), "array");
    cee_id workspace = cee_vz_msg(cee_vz_cls("NSWorkspace"), "sharedWorkspace");
    typedef struct {
        double x, y;
    } cee_vz_point;
    cee_vz_point location = ((cee_vz_point(*)(cee_id, cee_sel))cee_vz.send)(s->mouse, cee_vz_sel("locationInWindow"));
    cee_vz_point at = ((cee_vz_point(*)(cee_id, cee_sel, cee_vz_point, cee_id))cee_vz.send)(
        container, cee_vz_sel("convertPoint:fromView:"), location, NULL);
    size_t offset = 0;
    for (uint32_t k = 0; k < count; k++) {
        int folder = 0;
        if (kind == 1) {
            if (offset >= length) {
                break;
            }
            folder = items[offset] == '1';
            offset++;
        }
        size_t end = offset;
        while (end < length && items[end] != 0) {
            end++;
        }
        if (end >= length) {
            break;
        }
        const char *text = (const char *)items + offset;
        offset = end + 1u;
        cee_id writer = NULL, icon = NULL;
        if (kind == 0) {
            writer = cee_vz_file_url(text);
            icon = cee_vz_msg_id(workspace, "iconForFile:", cee_vz_string(text));
        } else if (cee_vz.promise_delegate != NULL) {
            cee_id type = cee_vz_string(folder ? "public.folder" : "public.data");
            writer = cee_vz_msg(cee_vz_msg_id_id(cee_vz_msg(cee_vz_cls("NSFilePromiseProvider"), "alloc"),
                                                 "initWithFileType:delegate:", type, cee_vz.promise_delegate),
                                "autorelease");
            cee_id values[5] = {cee_vz_u64(drag), cee_vz_u64(k), cee_vz_string(text), cee_vz_u64(folder ? 1u : 0u),
                                cee_vz_u64((uint64_t)slot)};
            cee_id info = ((cee_id(*)(cee_id, cee_sel, cee_id *, unsigned long))cee_vz.send)(
                cee_vz_cls("NSArray"), cee_vz_sel("arrayWithObjects:count:"), values, 5ul);
            cee_vz_msg_v_id(writer, "setUserInfo:", info);
            icon = cee_vz_msg_id(workspace, "iconForFileType:", type);
        }
        if (writer == NULL) {
            continue;
        }
        cee_id item = cee_vz_msg(cee_vz_msg_id(cee_vz_msg(cee_vz_cls("NSDraggingItem"), "alloc"),
                                               "initWithPasteboardWriter:", writer),
                                 "autorelease");
        double shift = (double)(k < 8u ? k : 8u) * 6.0;
        cee_vz_rect frame = {at.x - 16.0 + shift, at.y - 16.0 - shift, 32.0, 32.0};
        ((void (*)(cee_id, cee_sel, cee_vz_rect, cee_id))cee_vz.send)(item, cee_vz_sel("setDraggingFrame:contents:"),
                                                                      frame, icon);
        cee_vz_msg_v_id(list, "addObject:", item);
    }
    free(items);
    if (cee_vz_msg_ulong(list, "count") > 0) {
        cee_id session = ((cee_id(*)(cee_id, cee_sel, cee_id, cee_id, cee_id))cee_vz.send)(
            container, cee_vz_sel("beginDraggingSessionWithItems:event:source:"), list, s->mouse, container);
        if (session != NULL) {
            cee_vz_msg_v_bool(session, "setAnimatesToStartingPositionsOnCancelOrFail:", 1);
            pthread_mutex_lock(&cee_vz_lock);
            s->drag_number = drag;
            s->dragging = drag;
            pthread_mutex_unlock(&cee_vz_lock);
        }
    }
    cee_vz.pool_pop(pool);
}

/* Each event of the window's run loop before AppKit's: the left button's press in the view kept, its drags following
   it (one outside the view, with an offer, starts the drag), its release dropping it. */
static void cee_vz_watch_mouse(int slot, cee_id event) {
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    unsigned long type = cee_vz_msg_ulong(event, "type");
    if (type != 1ul && type != 2ul && type != 6ul) {
        return;
    }
    if (cee_vz_msg(event, "window") != s->window || s->view == NULL) {
        return;
    }
    cee_id container = cee_vz_msg(s->view, "superview");
    if (type == 2ul) {
        if (s->mouse != NULL) {
            cee_vz_release(s->mouse);
            s->mouse = NULL;
        }
        return;
    }
    if (type == 1ul) {
        if (s->mouse != NULL) {
            cee_vz_release(s->mouse);
        }
        cee_vz_msg(event, "retain");
        s->mouse = event;
        return;
    }
    if (s->mouse == NULL) {
        return;
    }
    cee_vz_msg(event, "retain");
    cee_vz_release(s->mouse);
    s->mouse = event;
    typedef struct {
        double x, y;
    } cee_vz_point;
    cee_vz_point p = ((cee_vz_point(*)(cee_id, cee_sel))cee_vz.send)(event, cee_vz_sel("locationInWindow"));
    cee_vz_rect bounds = ((cee_vz_rect(*)(cee_id, cee_sel))cee_vz.send)(s->view, cee_vz_sel("frame"));
    int outside = p.x < bounds.x || p.y < bounds.y || p.x >= bounds.x + bounds.width || p.y >= bounds.y + bounds.height;
    pthread_mutex_lock(&cee_vz_lock);
    int ready = outside && s->offer != NULL && s->dragging == 0;
    pthread_mutex_unlock(&cee_vz_lock);
    if (ready && container != NULL) {
        cee_vz_start_drag(slot, container);
    }
}

/* ---- The program's side (any thread) ---- */

/* The next drop's paths (each followed by a zero byte) into `buffer`: their length, 0 for none; a length over
   `capacity` leaves the drop queued, for a call with room. */
int64_t ceesafe_vz_next_drop(int64_t handle, uint8_t *buffer, uint64_t capacity) {
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    pthread_mutex_lock(&cee_vz_lock);
    int64_t result = 0;
    if (s->drop_count > 0) {
        struct cee_vz_drop *d = &s->drops[s->drop_head];
        result = (int64_t)d->length;
        if (d->length <= capacity) {
            memcpy(buffer, d->paths, d->length);
            free(d->paths);
            s->drop_head = (s->drop_head + 1u) % CEE_VZ_DROPS;
            s->drop_count--;
        }
    }
    pthread_mutex_unlock(&cee_vz_lock);
    return result;
}

/* The offer for the next drag out (kind 0 files, 1 promises; ADR 0315's encoding), replacing any; or none. */
int64_t ceesafe_vz_offer_drag(int64_t handle, int32_t kind, const uint8_t *items, uint64_t length, uint32_t count) {
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    uint8_t *copy = NULL;
    if (count > 0) {
        if (count > 4096u || (kind != 0 && kind != 1) || length == 0) {
            return -EINVAL;
        }
        copy = (uint8_t *)malloc((size_t)length);
        if (copy == NULL) {
            return -ENOMEM;
        }
        memcpy(copy, items, (size_t)length);
    }
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    pthread_mutex_lock(&cee_vz_lock);
    free(s->offer);
    s->offer = copy;
    s->offer_length = copy != NULL ? (size_t)length : 0;
    s->offer_count = count;
    s->offer_kind = kind;
    pthread_mutex_unlock(&cee_vz_lock);
    return 0;
}

/* The next promise: its path's length (the path into `buffer`, no zero byte) and fields[0..3] = id, drag, index,
   folder; 0 for none; a length over `capacity` leaves it queued. */
int64_t ceesafe_vz_next_promise(int64_t handle, uint64_t *fields, uint8_t *buffer, uint64_t capacity) {
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    pthread_mutex_lock(&cee_vz_lock);
    int64_t result = 0;
    if (s->promise_count > 0) {
        struct cee_vz_promise *q = &s->promises[s->promise_head];
        result = q->length > 0 ? (int64_t)q->length : 0;
        if (q->length <= capacity) {
            memcpy(buffer, q->path, q->length);
            fields[0] = q->id;
            fields[1] = q->drag;
            fields[2] = q->index;
            fields[3] = (uint64_t)q->folder;
            free(q->path);
            s->promise_head = (s->promise_head + 1u) % CEE_VZ_PROMISES;
            s->promise_count--;
        }
    }
    pthread_mutex_unlock(&cee_vz_lock);
    return result;
}

/* Promise `id` kept: written, or failed. Also fails those past their time. */
int64_t ceesafe_vz_keep_promise(int64_t handle, uint64_t id, int32_t written) {
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    pthread_mutex_lock(&cee_vz_lock);
    void *handler = cee_vz_take_kept(s, id);
    pthread_mutex_unlock(&cee_vz_lock);
    if (handler != NULL) {
        cee_vz_complete(handler, written != 0);
    }
    cee_vz_expire(s, 0);
    return 0;
}

/* The next drag's end: 1 dropped, 0 not, -1 none; its number at *drag. */
int64_t ceesafe_vz_next_drag_end(int64_t handle, uint64_t *drag) {
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    pthread_mutex_lock(&cee_vz_lock);
    int64_t result = -1;
    if (s->end_count > 0) {
        struct cee_vz_end *e = &s->ends[s->end_head];
        *drag = e->drag;
        result = e->dropped ? 1 : 0;
        s->end_head = (s->end_head + 1u) % 16u;
        s->end_count--;
    }
    pthread_mutex_unlock(&cee_vz_lock);
    return result;
}

/* The main thread: the machine's window until it stops or the window is closed. With `shown` 0 (runHeadless, ADR
   0310) the window is borderless and off screen, never shown or activated, the application an accessory (no Dock
   icon, no menu bar): the machine's view draws in it all the same, for screenshots and input. */
static int64_t cee_vz_run_window(int slot, const char *title, uint32_t width, uint32_t height, int shown) {
    static int launched;
    if (!cee_vz_appkit()) {
        return cee_vz_fail(-EOPNOTSUPP, "AppKit did not load");
    }
    void *pool = cee_vz.pool_push();
    cee_id app = cee_vz_msg(cee_vz_cls("NSApplication"), "sharedApplication");
    /* NSApplicationActivationPolicyRegular, or Accessory */
    cee_vz_msg_bool_long(app, "setActivationPolicy:", shown ? 0 : 1);
    if (!launched) {
        launched = 1;
        cee_vz_msg_v(app, "finishLaunching");
    }
    cee_vz_rect frame = {shown ? 0 : -30000.0, shown ? 0 : -30000.0, (double)width, (double)height};
    cee_id window = ((cee_id(*)(cee_id, cee_sel, cee_vz_rect, unsigned long, unsigned long, signed char))cee_vz.send)(
        cee_vz_msg(cee_vz_cls("NSWindow"), "alloc"), cee_vz_sel("initWithContentRect:styleMask:backing:defer:"), frame,
        shown ? 1ul | 2ul | 4ul | 8ul /* titled, closable, miniaturizable, resizable */ : 0ul /* borderless */,
        2ul /* buffered */, 0);
    cee_id view = cee_vz_new("VZVirtualMachineView");
    if (window == NULL || view == NULL) {
        cee_vz_release(window);
        cee_vz_release(view);
        cee_vz.pool_pop(pool);
        return cee_vz_fail(-EIO, "no window was made");
    }
    cee_vz_msg_v_bool(window, "setReleasedWhenClosed:", 0);
    cee_vz_msg_v_id(window, "setTitle:", cee_vz_string(title));
    cee_vz_msg_v_id(view, "setVirtualMachine:", cee_vz_slots[slot].vm);
    cee_vz_msg_v_bool(view, "setCapturesSystemKeys:", 1);
    if (shown && cee_vz_responds(view, "setAutomaticallyReconfiguresDisplay:")) { /* macOS 14: the display follows */
        cee_vz_msg_v_bool(view, "setAutomaticallyReconfiguresDisplay:", 1);
    }
    if (shown) {
        /* ADR 0318: a container holds the view, takes file drops and is the source of drags out. */
        cee_vz_make_drag_classes();
    }
    cee_id container = shown && cee_vz.container_class != NULL ? cee_vz_msg(cee_vz.container_class, "alloc") : NULL;
    if (container != NULL) {
        cee_vz_rect inside = {0.0, 0.0, (double)width, (double)height};
        container = ((cee_id(*)(cee_id, cee_sel, cee_vz_rect))cee_vz.send)(container, cee_vz_sel("initWithFrame:"),
                                                                           inside);
    }
    if (container != NULL) {
        cee_vz_rect inside = {0.0, 0.0, (double)width, (double)height};
        ((void (*)(cee_id, cee_sel, cee_vz_rect))cee_vz.send)(view, cee_vz_sel("setFrame:"), inside);
        cee_vz_msg_v_ulong(view, "setAutoresizingMask:", 2ul | 16ul); /* width and height sizable */
        cee_vz_msg_v_id(container, "addSubview:", view);
        cee_id types = cee_vz_msg_id(cee_vz_cls("NSArray"), "arrayWithObject:", cee_vz_string("public.file-url"));
        cee_vz_msg_v_id(container, "registerForDraggedTypes:", types);
        cee_vz_msg_v_id(window, "setContentView:", container);
        cee_vz_release(container); /* the window holds it */
    } else {
        cee_vz_msg_v_id(window, "setContentView:", view);
    }
    cee_vz_msg_v_id(window, "setDelegate:", cee_vz.delegate);
    ((signed char (*)(cee_id, cee_sel, cee_id))cee_vz.send)(window, cee_vz_sel("makeFirstResponder:"), view);
    if (shown) {
        cee_vz_msg_v(window, "center");
    }
    pthread_mutex_lock(&cee_vz_lock);
    cee_vz_slots[slot].window = window;
    cee_vz_slots[slot].closed = 0;
    cee_vz_slots[slot].view = view;
    cee_vz_slots[slot].pointer_x = (double)width / 2;
    cee_vz_slots[slot].pointer_y = (double)height / 2;
    cee_vz_slots[slot].buttons = 0;
    pthread_mutex_unlock(&cee_vz_lock);
    if (shown) {
        /* As the window runtime shows its windows: in front even while another application is active (a program
           started by a launcher in the background), and the application activated outright, not by macOS 14's
           cooperative `activate`, which another application may decline. */
        cee_vz_msg_v_id(window, "makeKeyAndOrderFront:", NULL);
        cee_vz_msg_v(window, "orderFrontRegardless");
        cee_vz_msg_v_bool(app, "activateIgnoringOtherApps:", 1);
    } else {
        /* In the window list (so that it draws), off every screen, without taking the focus. */
        cee_vz_msg_v(window, "orderFrontRegardless");
    }
    cee_vz.pool_pop(pool);

    for (;;) {
        pthread_mutex_lock(&cee_vz_lock);
        int over = cee_vz_slots[slot].stop_kind != 0 || cee_vz_slots[slot].closed;
        pthread_mutex_unlock(&cee_vz_lock);
        if (over) {
            break;
        }
        pool = cee_vz.pool_push();
        cee_id until = ((cee_id(*)(cee_id, cee_sel, double))cee_vz.send)(
            cee_vz_cls("NSDate"), cee_vz_sel("dateWithTimeIntervalSinceNow:"), 0.25);
        cee_id event = ((cee_id(*)(cee_id, cee_sel, unsigned long long, cee_id, const void *, signed char))cee_vz.send)(
            app, cee_vz_sel("nextEventMatchingMask:untilDate:inMode:dequeue:"), ~0ull, until, *cee_vz.default_mode, 1);
        if (event != NULL) {
            if (shown) {
                cee_vz_watch_mouse(slot, event); /* ADR 0318 */
            }
            cee_vz_msg_v_id(app, "sendEvent:", event);
        }
        cee_vz.pool_pop(pool);
    }
    if (cee_vz_slots[slot].mouse != NULL) {
        cee_vz_release(cee_vz_slots[slot].mouse);
        cee_vz_slots[slot].mouse = NULL;
    }
    cee_vz_expire(&cee_vz_slots[slot], 1); /* the window is going: its promises fail, its queues empty */

    pool = cee_vz.pool_push();
    pthread_mutex_lock(&cee_vz_lock);
    int closed = cee_vz_slots[slot].closed;
    cee_vz_slots[slot].window = NULL;
    cee_vz_slots[slot].view = NULL;
    pthread_mutex_unlock(&cee_vz_lock);
    cee_vz_msg_v_id(window, "setDelegate:", NULL);
    if (!closed) {
        cee_vz_msg_v(window, "close");
    }
    cee_vz_msg_v_id(view, "setVirtualMachine:", NULL);
    cee_vz_release(view);
    cee_vz_release(window);
    cee_vz.pool_pop(pool);
    cee_vz_after_close(slot);
    return 0;
}

int64_t ceesafe_vz_run(int64_t handle, uint32_t window, const uint8_t *title, uint64_t length, uint32_t width,
                       uint32_t height) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    if (!pthread_main_np()) {
        return cee_vz_fail(-EINVAL, "runWindow and runHeadless run on the main thread (the program's first)");
    }
    if (window) {
        char words[256];
        size_t n = length < sizeof words ? (size_t)length : sizeof words - 1;
        memcpy(words, title, n);
        words[n] = 0;
        uint32_t w = width < 200u ? 200u : width > 16384u ? 16384u : width;
        uint32_t h = height < 150u ? 150u : height > 16384u ? 16384u : height;
        int64_t result = cee_vz_run_window(slot, words, w, h, 1);
        if (result < 0) {
            return result;
        }
    } else {
        /* Off screen, at the display's size in points (ADR 0310); with no AppKit, no view: a wait alone. */
        struct cee_vz_slot *s = &cee_vz_slots[slot];
        uint32_t w = s->display_width > 0 ? s->display_width : 1280u;
        uint32_t h = s->display_height > 0 ? s->display_height : 800u;
        if (cee_vz_run_window(slot, "", w, h, 0) < 0) {
            cee_vz_wait_for(&s->stop_kind, UINT32_MAX);
        }
    }
    return cee_vz_stop_kind(slot);
}

/* ---- The screen and input (ADR 0310) ---------------------------------------------------------------------------- */

/* NSPoint, two doubles (d0-d1 on arm64). */
typedef struct {
    double x, y;
} cee_vz_point;

/* IOSurface, loaded on the main thread at the first use. */
static struct {
    int loaded; /* 1 loaded, -1 failed */
    unsigned long (*cf_type)(const void *);
    unsigned long (*surface_type)(void);
    int32_t (*lock)(void *, uint32_t, uint32_t *);
    int32_t (*unlock)(void *, uint32_t, uint32_t *);
    void *(*base)(void *);
    size_t (*width)(void *);
    size_t (*height)(void *);
    size_t (*row)(void *);
    uint32_t (*format)(void *);
} cee_vz_screen;

static int cee_vz_screen_load(void) {
    if (cee_vz_screen.loaded == 0) {
        cee_vz_screen.loaded = -1;
        void *surface = dlopen("/System/Library/Frameworks/IOSurface.framework/IOSurface", RTLD_NOW | RTLD_GLOBAL);
        if (surface != NULL) {
            cee_vz_screen.cf_type = (unsigned long (*)(const void *))cee_vz_symbol(RTLD_DEFAULT, "CFGetTypeID");
            cee_vz_screen.surface_type = (unsigned long (*)(void))cee_vz_symbol(surface, "IOSurfaceGetTypeID");
            cee_vz_screen.lock = (int32_t(*)(void *, uint32_t, uint32_t *))cee_vz_symbol(surface, "IOSurfaceLock");
            cee_vz_screen.unlock = (int32_t(*)(void *, uint32_t, uint32_t *))cee_vz_symbol(surface, "IOSurfaceUnlock");
            cee_vz_screen.base = (void *(*)(void *))cee_vz_symbol(surface, "IOSurfaceGetBaseAddress");
            cee_vz_screen.width = (size_t(*)(void *))cee_vz_symbol(surface, "IOSurfaceGetWidth");
            cee_vz_screen.height = (size_t(*)(void *))cee_vz_symbol(surface, "IOSurfaceGetHeight");
            cee_vz_screen.row = (size_t(*)(void *))cee_vz_symbol(surface, "IOSurfaceGetBytesPerRow");
            cee_vz_screen.format = (uint32_t(*)(void *))cee_vz_symbol(surface, "IOSurfaceGetPixelFormat");
            if (cee_vz_screen.cf_type != NULL && cee_vz_screen.surface_type != NULL && cee_vz_screen.lock != NULL &&
                cee_vz_screen.unlock != NULL && cee_vz_screen.base != NULL && cee_vz_screen.width != NULL &&
                cee_vz_screen.height != NULL && cee_vz_screen.row != NULL && cee_vz_screen.format != NULL) {
                cee_vz_screen.loaded = 1;
            }
        }
    }
    return cee_vz_screen.loaded == 1;
}

/* The IOSurface the view's layers show (the guest's display, BGRA at its own size), or NULL: the framework's
   arrangement, looked for each time, a few levels deep. */
static void *cee_vz_surface_in(cee_id layer, int depth) {
    if (layer == NULL || depth > 6) {
        return NULL;
    }
    cee_id contents = cee_vz_msg(layer, "contents");
    if (contents != NULL && cee_vz_screen.cf_type(contents) == cee_vz_screen.surface_type()) {
        return contents;
    }
    cee_id sublayers = cee_vz_msg(layer, "sublayers");
    unsigned long count = sublayers != NULL ? cee_vz_msg_ulong(sublayers, "count") : 0;
    for (unsigned long i = 0; i < count; i++) {
        cee_id sub = ((cee_id(*)(cee_id, cee_sel, unsigned long))cee_vz.send)(sublayers, cee_vz_sel("objectAtIndex:"), i);
        void *found = cee_vz_surface_in(sub, depth + 1);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

#define CEE_VZ_BGRA 0x42475241u /* 'BGRA' */

/* The guest's display's size in pixels: its surface's, else as configured. */
static void cee_vz_display_size(struct cee_vz_slot *s, uint32_t *width, uint32_t *height) {
    void *surface = cee_vz_surface_in(cee_vz_msg(s->view, "layer"), 0);
    if (surface != NULL) {
        *width = (uint32_t)cee_vz_screen.width(surface);
        *height = (uint32_t)cee_vz_screen.height(surface);
    } else {
        *width = s->display_width;
        *height = s->display_height;
    }
}

struct cee_vz_shot {
    int slot;
    uint8_t *pixels;
    uint64_t capacity;
    int64_t result; /* (width << 32) | height, or a negated errno */
    char text[CEE_VZ_TEXT];
};

static void cee_vz_shot_work(void *context) {
    struct cee_vz_shot *a = (struct cee_vz_shot *)context;
    struct cee_vz_slot *s = &cee_vz_slots[a->slot];
    if (s->view == NULL) {
        a->result = -EINVAL;
        cee_vz_copy(a->text, sizeof a->text, "the machine has no view: it is not in runWindow or runHeadless");
        return;
    }
    if (!cee_vz_screen_load()) {
        a->result = -EOPNOTSUPP;
        cee_vz_copy(a->text, sizeof a->text, "IOSurface did not load");
        return;
    }
    void *pool = cee_vz.pool_push();
    a->result = -EINVAL;
    cee_vz_copy(a->text, sizeof a->text, "the machine has drawn nothing yet");
    void *surface = cee_vz_surface_in(cee_vz_msg(s->view, "layer"), 0);
    if (surface != NULL && cee_vz_screen.format(surface) == CEE_VZ_BGRA) {
        uint32_t w = (uint32_t)cee_vz_screen.width(surface), h = (uint32_t)cee_vz_screen.height(surface);
        if (w > 0 && h > 0) {
            a->result = ((int64_t)w << 32) | (int64_t)h;
            if (a->capacity >= (uint64_t)w * h * 4u && cee_vz_screen.lock(surface, 1u /* read only */, NULL) == 0) {
                const uint8_t *base = (const uint8_t *)cee_vz_screen.base(surface);
                size_t row = cee_vz_screen.row(surface);
                for (uint32_t y = 0; y < h; y++) {
                    const uint8_t *from = base + (size_t)y * row;
                    uint8_t *to = a->pixels + (size_t)y * w * 4u;
                    for (uint32_t x = 0; x < w; x++) {
                        to[4 * x] = from[4 * x + 2];
                        to[4 * x + 1] = from[4 * x + 1];
                        to[4 * x + 2] = from[4 * x];
                        to[4 * x + 3] = 255;
                    }
                }
                cee_vz_screen.unlock(surface, 1u, NULL);
            }
        }
    } else {
        /* No surface of the kind expected: AppKit's drawing of the view, sampled to the display's size. */
        cee_vz_rect bounds = ((cee_vz_rect(*)(cee_id, cee_sel))cee_vz.send)(s->view, cee_vz_sel("bounds"));
        cee_id rep = ((cee_id(*)(cee_id, cee_sel, cee_vz_rect))cee_vz.send)(
            s->view, cee_vz_sel("bitmapImageRepForCachingDisplayInRect:"), bounds);
        if (rep != NULL) {
            ((void (*)(cee_id, cee_sel, cee_vz_rect, cee_id))cee_vz.send)(
                s->view, cee_vz_sel("cacheDisplayInRect:toBitmapImageRep:"), bounds, rep);
        }
        const uint8_t *data = rep != NULL ? (const uint8_t *)cee_vz_msg_ptr(rep, "bitmapData") : NULL;
        long bits = rep != NULL ? cee_vz_msg_long(rep, "bitsPerPixel") : 0;
        long rw = rep != NULL ? cee_vz_msg_long(rep, "pixelsWide") : 0, rh = rep != NULL ? cee_vz_msg_long(rep, "pixelsHigh") : 0;
        long row = rep != NULL ? cee_vz_msg_long(rep, "bytesPerRow") : 0;
        uint32_t w = s->display_width > 0 ? s->display_width : (uint32_t)rw;
        uint32_t h = s->display_height > 0 ? s->display_height : (uint32_t)rh;
        if (data != NULL && bits == 32 && rw > 0 && rh > 0 && w > 0 && h > 0) {
            int lit = 0;
            a->result = ((int64_t)w << 32) | (int64_t)h;
            if (a->capacity >= (uint64_t)w * h * 4u) {
                for (uint32_t y = 0; y < h; y++) {
                    const uint8_t *from = data + (size_t)((uint64_t)y * (uint64_t)rh / h) * (size_t)row;
                    uint8_t *to = a->pixels + (size_t)y * w * 4u;
                    for (uint32_t x = 0; x < w; x++) {
                        const uint8_t *p = from + (size_t)((uint64_t)x * (uint64_t)rw / w) * 4u;
                        to[4 * x] = p[0];
                        to[4 * x + 1] = p[1];
                        to[4 * x + 2] = p[2];
                        to[4 * x + 3] = 255;
                        lit |= p[0] | p[1] | p[2];
                    }
                }
                if (!lit) { /* all black: nothing drawn yet */
                    a->result = -EINVAL;
                }
            }
        }
    }
    cee_vz.pool_pop(pool);
}

int64_t ceesafe_vz_screenshot(int64_t handle, uint8_t *pixels, uint64_t capacity) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    struct cee_vz_shot shot;
    shot.slot = cee_vz_slot(handle);
    if (shot.slot < 0) {
        return -EBADF;
    }
    shot.pixels = pixels;
    shot.capacity = pixels != NULL ? capacity : 0;
    shot.result = 0;
    shot.text[0] = 0;
    cee_vz_on_main(cee_vz_shot_work, &shot);
    return shot.result < 0 ? cee_vz_fail(shot.result, shot.text) : shot.result;
}

struct cee_vz_input {
    int slot;
    uint32_t kind; /* 1 key (a code, b modifiers, c down), 2 pointer (a x, b y), 3 button (a button, b down),
                      4 scroll (a dx, b dy) */
    int64_t a, b, c;
    int64_t result;
    char text[CEE_VZ_TEXT];
};

/* MacModifiers' bits (1 shift, 2 control, 4 option, 8 command, 16 caps lock, 32 fn) as NSEventModifierFlags, with
   the device-dependent bits a keyboard's events carry (IOKit's NX_DEVICEL*KEYMASK: the left key of each, and
   NX_NONCOALSESCEDMASK): the framework's view takes the guest's key from those, and ignored a Shift or Command held
   with the generic bits alone (CeeVM, 2026-12-05: "Terminal" typed as "terminal", Cmd-Space opened nothing). */
static unsigned long cee_vz_flags(int64_t modifiers) {
    unsigned long f = 0x100ul;
    if (modifiers & 1) f |= (1ul << 17) | 0x02ul;
    if (modifiers & 2) f |= (1ul << 18) | 0x01ul;
    if (modifiers & 4) f |= (1ul << 19) | 0x20ul;
    if (modifiers & 8) f |= (1ul << 20) | 0x08ul;
    if (modifiers & 16) f |= 1ul << 16;
    if (modifiers & 32) f |= 1ul << 23;
    return f;
}

/* The modifier bit a key code is (shift, control, option, command and their right-hand keys, caps lock, fn), or 0. */
static int64_t cee_vz_modifier_key(int64_t code) {
    switch (code) {
    case 0x38: case 0x3C: return 1;
    case 0x3B: case 0x3E: return 2;
    case 0x3A: case 0x3D: return 4;
    case 0x37: case 0x36: return 8;
    case 0x39: return 16;
    case 0x3F: return 32;
    default: return 0;
    }
}

static double cee_vz_now(void) {
    cee_id info = cee_vz_msg(cee_vz_cls("NSProcessInfo"), "processInfo");
    return ((double (*)(cee_id, cee_sel))cee_vz.send)(info, cee_vz_sel("systemUptime"));
}

/* An NSEvent of the mouse at the pointer, handed to the view's `method`. */
static void cee_vz_mouse(struct cee_vz_slot *s, long window_number, unsigned long type, const char *method) {
    cee_vz_point at = {s->pointer_x, s->pointer_y};
    cee_id event = ((cee_id(*)(cee_id, cee_sel, unsigned long, cee_vz_point, unsigned long, double, long, cee_id, long, long,
                               float))cee_vz.send)(
        cee_vz_cls("NSEvent"),
        cee_vz_sel("mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:clickCount:pressure:"),
        type, at, 0ul, cee_vz_now(), window_number, NULL, 0l, 1l, type == 1ul || type == 3ul || type == 25ul ? 1.0f : 0.0f);
    if (event != NULL) {
        cee_vz_msg_v_id(s->view, method, event);
    }
}

static void cee_vz_input_work(void *context) {
    struct cee_vz_input *a = (struct cee_vz_input *)context;
    struct cee_vz_slot *s = &cee_vz_slots[a->slot];
    if (s->view == NULL) {
        a->result = -EINVAL;
        cee_vz_copy(a->text, sizeof a->text, "the machine has no view: it is not in runWindow or runHeadless");
        return;
    }
    if (!cee_vz_screen_load()) {
        a->result = -EOPNOTSUPP;
        cee_vz_copy(a->text, sizeof a->text, "IOSurface did not load");
        return;
    }
    void *pool = cee_vz.pool_push();
    cee_id window = cee_vz_msg(s->view, "window");
    long number = window != NULL ? cee_vz_msg_long(window, "windowNumber") : 0;
    a->result = 0;
    switch (a->kind) {
    case 1: {
        int64_t own = cee_vz_modifier_key(a->a);
        int64_t held = own != 0 ? (a->c ? (a->b | own) : (a->b & ~own)) : a->b;
        unsigned long type = own != 0 ? 12ul /* flagsChanged */ : a->c ? 10ul /* keyDown */ : 11ul /* keyUp */;
        cee_vz_point nowhere = {0, 0};
        cee_id empty = cee_vz_string("");
        cee_id event = ((cee_id(*)(cee_id, cee_sel, unsigned long, cee_vz_point, unsigned long, double, long, cee_id, cee_id,
                                   cee_id, signed char, unsigned short))cee_vz.send)(
            cee_vz_cls("NSEvent"),
            cee_vz_sel("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:"
                       "charactersIgnoringModifiers:isARepeat:keyCode:"),
            type, nowhere, cee_vz_flags(held), cee_vz_now(), number, NULL, empty, empty, 0, (unsigned short)a->a);
        if (event == NULL) {
            a->result = -EINVAL;
            cee_vz_copy(a->text, sizeof a->text, "AppKit made no key event of that key");
        } else {
            cee_vz_msg_v_id(s->view, own != 0 ? "flagsChanged:" : a->c ? "keyDown:" : "keyUp:", event);
        }
        break;
    }
    case 2: {
        uint32_t dw, dh;
        cee_vz_display_size(s, &dw, &dh);
        if (dw == 0 || dh == 0 || a->a < 0 || a->b < 0 || a->a >= (int64_t)dw || a->b >= (int64_t)dh) {
            a->result = -EINVAL;
            cee_vz_copy(a->text, sizeof a->text, "the point is outside the guest's display");
            break;
        }
        cee_vz_rect bounds = ((cee_vz_rect(*)(cee_id, cee_sel))cee_vz.send)(s->view, cee_vz_sel("bounds"));
        /* The display's pixel centre, in the view's points from its bottom left. */
        s->pointer_x = ((double)a->a + 0.5) * bounds.width / (double)dw;
        s->pointer_y = bounds.height - ((double)a->b + 0.5) * bounds.height / (double)dh;
        if (s->buttons & 1) {
            cee_vz_mouse(s, number, 6ul, "mouseDragged:");
        } else if (s->buttons & 2) {
            cee_vz_mouse(s, number, 7ul, "rightMouseDragged:");
        } else if (s->buttons & 4) {
            cee_vz_mouse(s, number, 27ul, "otherMouseDragged:");
        } else {
            cee_vz_mouse(s, number, 5ul, "mouseMoved:");
        }
        break;
    }
    case 3: {
        unsigned bit = a->a == 1 ? 2u : a->a == 2 ? 4u : 1u;
        if (a->b) {
            s->buttons |= bit;
        } else {
            s->buttons &= ~bit;
        }
        if (bit == 1u) {
            cee_vz_mouse(s, number, a->b ? 1ul : 2ul, a->b ? "mouseDown:" : "mouseUp:");
        } else if (bit == 2u) {
            cee_vz_mouse(s, number, a->b ? 3ul : 4ul, a->b ? "rightMouseDown:" : "rightMouseUp:");
        } else {
            cee_vz_mouse(s, number, a->b ? 25ul : 26ul, a->b ? "otherMouseDown:" : "otherMouseUp:");
        }
        break;
    }
    case 4:
        /* The view takes no scroll a program makes: wheel events in lines and continuous ones in pixels with their
           phases, located in the view and handed to its scrollWheel: or to its window, changed nothing in the guest
           (probe, 2026-12-05, macOS 27). Refused rather than answered `ok` for nothing (ADR 0310 §3). */
        a->result = -EOPNOTSUPP;
        cee_vz_copy(a->text, sizeof a->text, "the framework's view takes no scroll made by a program");
        break;
    default:
        a->result = -EINVAL;
        cee_vz_copy(a->text, sizeof a->text, "not an input of a virtual machine");
        break;
    }
    cee_vz.pool_pop(pool);
}

int64_t ceesafe_vz_input(int64_t handle, uint32_t kind, int64_t a, int64_t b, int64_t c) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    struct cee_vz_input input;
    input.slot = cee_vz_slot(handle);
    if (input.slot < 0) {
        return -EBADF;
    }
    input.kind = kind;
    input.a = a;
    input.b = b;
    input.c = c;
    input.result = 0;
    input.text[0] = 0;
    cee_vz_on_main(cee_vz_input_work, &input);
    return input.result < 0 ? cee_vz_fail(input.result, input.text) : 0;
}

/* The port named `name` (its index), or -1. Called with cee_vz_lock held. */
static int cee_vz_port_index(struct cee_vz_slot *s, const uint8_t *name, uint64_t length) {
    for (uint32_t i = 0; i < s->ports; i++) {
        if (strlen(s->port[i].name) == length && memcmp(s->port[i].name, name, (size_t)length) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* What waits for the guest, written as far as the pipe takes it. Called with cee_vz_lock held. */
static void cee_vz_port_flush(struct cee_vz_port *p) {
    size_t done = 0;
    while (done < p->pending_length) {
        ssize_t n = write(p->to_guest, p->pending + done, p->pending_length - done);
        if (n <= 0) {
            break; /* full (EAGAIN): later */
        }
        done += (size_t)n;
    }
    if (done > 0) {
        memmove(p->pending, p->pending + done, p->pending_length - done);
        p->pending_length -= done;
    }
}

int64_t ceesafe_vz_port_read(int64_t handle, const uint8_t *name, uint64_t length, uint8_t *into, uint64_t capacity,
                             uint32_t timeout_ms) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    pthread_mutex_lock(&cee_vz_lock);
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    int k = cee_vz_port_index(s, name, length);
    int fd = k >= 0 ? s->port[k].from_guest : -1;
    if (k >= 0) {
        cee_vz_port_flush(&s->port[k]);
    }
    pthread_mutex_unlock(&cee_vz_lock);
    if (k < 0) {
        return cee_vz_fail(-ENOENT, "no console port of that name");
    }
    if (capacity == 0) {
        return 0;
    }
    struct pollfd p = {fd, POLLIN, 0};
    int ready;
    do {
        ready = poll(&p, 1, timeout_ms > 0x7FFFFFFFu ? -1 : (int)timeout_ms);
    } while (ready < 0 && errno == EINTR);
    if (ready <= 0) {
        return 0;
    }
    ssize_t n;
    do {
        n = read(fd, into, (size_t)capacity);
    } while (n < 0 && errno == EINTR);
    return n < 0 ? -(int64_t)errno : (int64_t)n;
}

int64_t ceesafe_vz_port_write(int64_t handle, const uint8_t *name, uint64_t length, const uint8_t *bytes,
                              uint64_t count) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    pthread_mutex_lock(&cee_vz_lock);
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    int k = cee_vz_port_index(s, name, length);
    int64_t result = 0;
    if (k < 0) {
        result = -ENOENT;
    } else {
        struct cee_vz_port *p = &s->port[k];
        if (p->pending_length + count > 1048576u) {
            result = -ENOSPC;
        } else if (count > 0) {
            uint8_t *grown = (uint8_t *)realloc(p->pending, p->pending_length + (size_t)count);
            if (grown == NULL) {
                result = -ENOMEM;
            } else {
                p->pending = grown;
                memcpy(p->pending + p->pending_length, bytes, (size_t)count);
                p->pending_length += (size_t)count;
                cee_vz_port_flush(p);
            }
        }
    }
    pthread_mutex_unlock(&cee_vz_lock);
    if (result == -ENOENT) {
        return cee_vz_fail(result, "no console port of that name");
    }
    return result < 0 ? cee_vz_fail(result, "the console port's buffer is full (1 MiB)") : 0;
}

int64_t ceesafe_vz_port_open(int64_t handle, const uint8_t *name, uint64_t length) {
    if (!cee_vz_load()) {
        return -EOPNOTSUPP;
    }
    int slot = cee_vz_slot(handle);
    if (slot < 0) {
        return -EBADF;
    }
    pthread_mutex_lock(&cee_vz_lock);
    struct cee_vz_slot *s = &cee_vz_slots[slot];
    int k = cee_vz_port_index(s, name, length);
    int64_t result = k < 0 ? -ENOENT : s->port[k].open;
    pthread_mutex_unlock(&cee_vz_lock);
    return result;
}

/* ---- The drop --------------------------------------------------------------------------------------------------- */

static void cee_vz_forget_work(void *context) {
    struct cee_vz_ask *a = (struct cee_vz_ask *)context;
    struct cee_vz_slot *s = &cee_vz_slots[a->slot];
    void *pool = cee_vz.pool_push();
    if (s->installer != NULL) {
        cee_vz_release(s->installer);
        s->installer = NULL;
    }
    if (s->vm != NULL) {
        cee_vz_msg_v_id(s->vm, "setDelegate:", NULL);
        cee_vz_release(s->vm);
        s->vm = NULL;
    }
    pthread_mutex_lock(&cee_vz_lock);
    cee_vz_ports_close(s);
    pthread_mutex_unlock(&cee_vz_lock);
    cee_vz.pool_pop(pool);
}

void ceesafe_vz_close(int64_t handle) {
    if (!cee_vz_load()) {
        return;
    }
    struct cee_vz_ask ask = {cee_vz_slot(handle), 0, 0};
    if (ask.slot < 0) {
        return;
    }
    pthread_mutex_lock(&cee_vz_lock);
    struct cee_vz_op *install = cee_vz_slots[ask.slot].install;
    cee_vz_slots[ask.slot].install = NULL;
    pthread_mutex_unlock(&cee_vz_lock);
    if (install != NULL) {
        /* An install still running: cancelled, and waited for a while; the runtime's reference is given up either way
           (the framework holds its own until the block has run). */
        cee_vz_on_main(cee_vz_cancel_work, &ask);
        cee_vz_wait_for(&install->done, 20000u);
        cee_vz_op_drop(install);
    }
    cee_vz_control(ask.slot, 8, NULL); /* stopped at once, if it can be */
    cee_vz_on_main(cee_vz_forget_work, &ask);
    pthread_mutex_lock(&cee_vz_lock);
    cee_vz_slots[ask.slot].used = 0;
    cee_vz_tell();
    pthread_mutex_unlock(&cee_vz_lock);
}

int64_t ceesafe_vz_message(uint8_t *into, uint64_t capacity) {
    uint64_t length = strlen(cee_vz_said);
    if (length <= capacity && length > 0) {
        memcpy(into, cee_vz_said, (size_t)length);
    }
    return (int64_t)length;
}

#else /* not macOS on Apple silicon: no Virtualization.framework for macOS guests */

int64_t ceesafe_vz_image_load(const uint8_t *path, uint64_t length, uint8_t *info, uint64_t capacity) {
    (void)path; (void)length; (void)info; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_image_latest(uint8_t *info, uint64_t capacity) {
    (void)info; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_platform_create(const uint8_t *aux, uint64_t aux_length, const uint8_t *model, uint64_t model_length,
                                   uint8_t *identity, uint64_t capacity) {
    (void)aux; (void)aux_length; (void)model; (void)model_length; (void)identity; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_create(const uint8_t *bytes, uint64_t length) {
    (void)bytes; (void)length;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_install_begin(int64_t handle, const uint8_t *ipsw, uint64_t length) {
    (void)handle; (void)ipsw; (void)length;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_install_poll(int64_t handle, uint32_t timeout_ms) {
    (void)handle; (void)timeout_ms;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_control(int64_t handle, uint32_t what, const uint8_t *path, uint64_t length) {
    (void)handle; (void)what; (void)path; (void)length;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_state(int64_t handle) {
    (void)handle;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_wait(int64_t handle, uint32_t timeout_ms) {
    (void)handle; (void)timeout_ms;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_run(int64_t handle, uint32_t window, const uint8_t *title, uint64_t length, uint32_t width,
                       uint32_t height) {
    (void)handle; (void)window; (void)title; (void)length; (void)width; (void)height;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_screenshot(int64_t handle, uint8_t *pixels, uint64_t capacity) {
    (void)handle; (void)pixels; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_port_read(int64_t handle, const uint8_t *name, uint64_t length, uint8_t *into, uint64_t capacity,
                             uint32_t timeout_ms) {
    (void)handle; (void)name; (void)length; (void)into; (void)capacity; (void)timeout_ms;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_port_write(int64_t handle, const uint8_t *name, uint64_t length, const uint8_t *bytes,
                              uint64_t count) {
    (void)handle; (void)name; (void)length; (void)bytes; (void)count;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_port_open(int64_t handle, const uint8_t *name, uint64_t length) {
    (void)handle; (void)name; (void)length;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_input(int64_t handle, uint32_t kind, int64_t a, int64_t b, int64_t c) {
    (void)handle; (void)kind; (void)a; (void)b; (void)c;
    return -EOPNOTSUPP;
}
void ceesafe_vz_close(int64_t handle) {
    (void)handle;
}
int64_t ceesafe_vz_message(uint8_t *into, uint64_t capacity) {
    (void)into; (void)capacity;
    return 0;
}
int64_t ceesafe_vz_next_drop(int64_t handle, uint8_t *buffer, uint64_t capacity) {
    (void)handle; (void)buffer; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_offer_drag(int64_t handle, int32_t kind, const uint8_t *items, uint64_t length, uint32_t count) {
    (void)handle; (void)kind; (void)items; (void)length; (void)count;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_next_promise(int64_t handle, uint64_t *fields, uint8_t *buffer, uint64_t capacity) {
    (void)handle; (void)fields; (void)buffer; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_keep_promise(int64_t handle, uint64_t id, int32_t written) {
    (void)handle; (void)id; (void)written;
    return -EOPNOTSUPP;
}
int64_t ceesafe_vz_next_drag_end(int64_t handle, uint64_t *drag) {
    (void)handle; (void)drag;
    return -EOPNOTSUPP;
}

#endif

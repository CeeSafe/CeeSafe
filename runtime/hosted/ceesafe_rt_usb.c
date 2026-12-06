/* The host's USB devices (ADR 0322): listing them, opening one (taking it from its system driver when asked), its
 * descriptors and configuration, and control, bulk and interrupt transfers. macOS: IOKit's user-space USB interface
 * (IOUSBLib, COM interfaces in C). IOKit's headers give the types; every IOKit and CoreFoundation function is called
 * through dlsym, as the other macOS runtimes call theirs, so no program needs a framework to link. Elsewhere every
 * call answers -EOPNOTSUPP (Unsupported).
 *
 * Handles are numbers into tables under a lock (as ceesafe_rt_vz.c's machines are): a device's or an interface's slot
 * and its generation, never reused while a program holds the old number. */

#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "ceesafe/rt.h"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_OSX

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/usb/IOUSBLib.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/* The headers' UUID macros and the default allocator call CoreFoundation by name: they call through dlsym instead. */
static struct {
    int loaded; /* 1 loaded, -1 failed */
    CFUUIDRef (*uuid_bytes)(CFAllocatorRef, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8,
                            UInt8, UInt8, UInt8, UInt8, UInt8);
    CFUUIDBytes (*uuid_get)(CFUUIDRef);
    CFMutableDictionaryRef (*matching)(const char *);
    kern_return_t (*services)(mach_port_t, CFDictionaryRef, io_iterator_t *);
    io_object_t (*next)(io_iterator_t);
    kern_return_t (*release)(io_object_t);
    CFTypeRef (*property)(io_registry_entry_t, CFStringRef, CFAllocatorRef, IOOptionBits);
    kern_return_t (*children)(io_registry_entry_t, const io_name_t, io_iterator_t *);
    kern_return_t (*plugin)(io_service_t, CFUUIDRef, CFUUIDRef, IOCFPlugInInterface ***, SInt32 *);
    CFStringRef (*string)(CFAllocatorRef, const char *, CFStringEncoding);
    Boolean (*string_get)(CFStringRef, char *, CFIndex, CFStringEncoding);
    Boolean (*number_get)(CFNumberRef, CFNumberType, void *);
    CFTypeID (*type_of)(CFTypeRef);
    CFTypeID (*string_type)(void);
    CFTypeID (*number_type)(void);
    void (*cf_release)(CFTypeRef);
    CFRunLoopRef (*loop_current)(void);
    void (*loop_add)(CFRunLoopRef, CFRunLoopSourceRef, CFStringRef);
    void (*loop_remove)(CFRunLoopRef, CFRunLoopSourceRef, CFStringRef);
    SInt32 (*loop_run)(CFStringRef, CFTimeInterval, Boolean);
    const CFStringRef *default_mode;
} cee_usb;

#undef CFUUIDGetConstantUUIDWithBytes
#define CFUUIDGetConstantUUIDWithBytes cee_usb.uuid_bytes
#undef kCFAllocatorSystemDefault
#define kCFAllocatorSystemDefault NULL

static pthread_mutex_t cee_usb_lock = PTHREAD_MUTEX_INITIALIZER;

static void *cee_usb_symbol(void *library, const char *name) { return library != NULL ? dlsym(library, name) : NULL; }

static int cee_usb_load(void) {
    pthread_mutex_lock(&cee_usb_lock);
    if (cee_usb.loaded == 0) {
        void *io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_NOW | RTLD_GLOBAL);
        void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW | RTLD_GLOBAL);
        void *p;
#define CEE_USB_FN(field, lib, name)                                                                                     \
    p = cee_usb_symbol(lib, name);                                                                                       \
    memcpy(&cee_usb.field, &p, sizeof p);
        CEE_USB_FN(uuid_bytes, cf, "CFUUIDGetConstantUUIDWithBytes")
        CEE_USB_FN(uuid_get, cf, "CFUUIDGetUUIDBytes")
        CEE_USB_FN(matching, io, "IOServiceMatching")
        CEE_USB_FN(services, io, "IOServiceGetMatchingServices")
        CEE_USB_FN(next, io, "IOIteratorNext")
        CEE_USB_FN(release, io, "IOObjectRelease")
        CEE_USB_FN(property, io, "IORegistryEntryCreateCFProperty")
        CEE_USB_FN(children, io, "IORegistryEntryGetChildIterator")
        CEE_USB_FN(plugin, io, "IOCreatePlugInInterfaceForService")
        CEE_USB_FN(string, cf, "CFStringCreateWithCString")
        CEE_USB_FN(string_get, cf, "CFStringGetCString")
        CEE_USB_FN(number_get, cf, "CFNumberGetValue")
        CEE_USB_FN(type_of, cf, "CFGetTypeID")
        CEE_USB_FN(string_type, cf, "CFStringGetTypeID")
        CEE_USB_FN(number_type, cf, "CFNumberGetTypeID")
        CEE_USB_FN(cf_release, cf, "CFRelease")
        CEE_USB_FN(loop_current, cf, "CFRunLoopGetCurrent")
        CEE_USB_FN(loop_add, cf, "CFRunLoopAddSource")
        CEE_USB_FN(loop_remove, cf, "CFRunLoopRemoveSource")
        CEE_USB_FN(loop_run, cf, "CFRunLoopRunInMode")
#undef CEE_USB_FN
        cee_usb.default_mode = (const CFStringRef *)cee_usb_symbol(cf, "kCFRunLoopDefaultMode");
        int ok = cee_usb.uuid_bytes != NULL && cee_usb.uuid_get != NULL && cee_usb.matching != NULL &&
                 cee_usb.services != NULL && cee_usb.next != NULL && cee_usb.release != NULL &&
                 cee_usb.property != NULL && cee_usb.children != NULL && cee_usb.plugin != NULL &&
                 cee_usb.string != NULL && cee_usb.string_get != NULL && cee_usb.number_get != NULL &&
                 cee_usb.type_of != NULL && cee_usb.string_type != NULL && cee_usb.number_type != NULL &&
                 cee_usb.cf_release != NULL && cee_usb.loop_current != NULL && cee_usb.loop_add != NULL &&
                 cee_usb.loop_remove != NULL && cee_usb.loop_run != NULL && cee_usb.default_mode != NULL;
        cee_usb.loaded = ok ? 1 : -1;
    }
    int loaded = cee_usb.loaded == 1;
    pthread_mutex_unlock(&cee_usb_lock);
    return loaded;
}

/* An IOReturn as a negated errno, as lib/std's HostServices.hostError reads it. */
static int64_t cee_usb_error(IOReturn r) {
    switch ((uint32_t)r) {
    case 0xe00002c1u: /* kIOReturnNotPrivileged */ return -EPERM;
    case 0xe00002c5u: /* kIOReturnExclusiveAccess: a driver has it */ return -EACCES;
    case 0xe00002c0u: /* kIOReturnNoDevice */
    case 0xe00002edu: /* kIOReturnNotResponding: unplugged */ return -ENOTCONN;
    case 0xe00002d6u: /* kIOReturnTimeout */
    case 0xe0004051u: /* kIOUSBTransactionTimeout */ return -ETIMEDOUT;
    case 0xe000404fu: /* kIOUSBPipeStalled */ return -EPIPE;
    case 0xe00002c2u: /* kIOReturnBadArgument */ return -EINVAL;
    case 0xe00002bcu: /* kIOReturnNoMemory */ return -ENOMEM;
    case 0xe00002d5u: /* kIOReturnNotFound */ return -ENOENT;
    case 0xe00002ebu: /* kIOReturnAborted */ return -ECANCELED;
    default: return -EIO;
    }
}

/* ---- Properties ---------------------------------------------------------------------------------------------------- */

static CFTypeRef cee_usb_prop(io_registry_entry_t entry, const char *name) {
    CFStringRef key = cee_usb.string(NULL, name, kCFStringEncodingUTF8);
    if (key == NULL) {
        return NULL;
    }
    CFTypeRef value = cee_usb.property(entry, key, NULL, 0);
    cee_usb.cf_release(key);
    return value;
}

static uint64_t cee_usb_number(io_registry_entry_t entry, const char *name) {
    CFTypeRef value = cee_usb_prop(entry, name);
    uint64_t n = 0;
    if (value != NULL) {
        if (cee_usb.type_of(value) == cee_usb.number_type()) {
            int64_t v = 0;
            cee_usb.number_get((CFNumberRef)value, kCFNumberSInt64Type, &v);
            n = (uint64_t)v;
        }
        cee_usb.cf_release(value);
    }
    return n;
}

/* A string property into `out` (UTF-8, up to `size`, zero-ended); "" when it has none. */
static void cee_usb_text(io_registry_entry_t entry, const char *name, char *out, size_t size) {
    out[0] = 0;
    CFTypeRef value = cee_usb_prop(entry, name);
    if (value != NULL) {
        if (cee_usb.type_of(value) == cee_usb.string_type()) {
            if (!cee_usb.string_get((CFStringRef)value, out, (CFIndex)size, kCFStringEncodingUTF8)) {
                out[0] = 0;
            }
        }
        cee_usb.cf_release(value);
    }
}

/* Whether a system driver has the device: one of its interfaces (its children) has a child of its own. */
static int cee_usb_claimed(io_registry_entry_t device) {
    io_iterator_t interfaces = 0;
    int claimed = 0;
    if (cee_usb.children(device, kIOServicePlane, &interfaces) == KERN_SUCCESS) {
        io_object_t interface;
        while ((interface = cee_usb.next(interfaces)) != 0) {
            io_iterator_t drivers = 0;
            if (cee_usb.children(interface, kIOServicePlane, &drivers) == KERN_SUCCESS) {
                io_object_t driver = cee_usb.next(drivers);
                if (driver != 0) {
                    claimed = 1;
                    cee_usb.release(driver);
                }
                cee_usb.release(drivers);
            }
            cee_usb.release(interface);
        }
        cee_usb.release(interfaces);
    }
    return claimed;
}

/* The devices plugged in: an iterator over IOUSBHostDevice services into *all (the caller releases it when not 0; 0
   when none is plugged in), and 0, or -1 when IOKit refused. */
static int cee_usb_devices(io_iterator_t *all) {
    CFMutableDictionaryRef match = cee_usb.matching("IOUSBHostDevice");
    *all = 0;
    if (match == NULL || cee_usb.services(0 /* the default main port */, match, all) != KERN_SUCCESS) {
        return -1; /* the matching dictionary is consumed */
    }
    return 0;
}

static void cee_usb_put(uint8_t *buffer, uint64_t capacity, uint64_t *at, const void *bytes, size_t length) {
    if (*at + length <= capacity) {
        memcpy(buffer + *at, bytes, length);
    }
    *at += length;
}

/* The devices, each as: location (8 bytes), vendor, product, release (2 each), class, speed, claimed (1 each), then its
   name, maker and serial, each followed by a zero byte; all little-endian. The length needed; written only when it
   fits `capacity` (a call with room takes it). */
int64_t ceesafe_usb_list(uint8_t *buffer, uint64_t capacity) {
    if (!cee_usb_load()) {
        return -EOPNOTSUPP;
    }
    io_iterator_t all = 0;
    if (cee_usb_devices(&all) != 0) {
        return -EIO;
    }
    if (all == 0) {
        return 0; /* nothing plugged in */
    }
    uint64_t at = 0;
    io_object_t device;
    while ((device = cee_usb.next(all)) != 0) {
        uint8_t fixed[17];
        uint64_t location = cee_usb_number(device, "locationID");
        uint16_t vendor = (uint16_t)cee_usb_number(device, "idVendor");
        uint16_t product = (uint16_t)cee_usb_number(device, "idProduct");
        uint16_t release = (uint16_t)cee_usb_number(device, "bcdDevice");
        for (int k = 0; k < 8; k++) {
            fixed[k] = (uint8_t)(location >> (8 * k));
        }
        fixed[8] = (uint8_t)vendor;
        fixed[9] = (uint8_t)(vendor >> 8);
        fixed[10] = (uint8_t)product;
        fixed[11] = (uint8_t)(product >> 8);
        fixed[12] = (uint8_t)release;
        fixed[13] = (uint8_t)(release >> 8);
        fixed[14] = (uint8_t)cee_usb_number(device, "bDeviceClass");
        fixed[15] = (uint8_t)cee_usb_number(device, "Device Speed"); /* 0 low, 1 full, 2 high, 3 super, 4 super+ */
        fixed[16] = (uint8_t)cee_usb_claimed(device);
        cee_usb_put(buffer, capacity, &at, fixed, sizeof fixed);
        char text[256];
        const char *names[3] = {"USB Product Name", "USB Vendor Name", "USB Serial Number"};
        for (int k = 0; k < 3; k++) {
            cee_usb_text(device, names[k], text, sizeof text);
            cee_usb_put(buffer, capacity, &at, text, strlen(text) + 1u);
        }
        cee_usb.release(device);
    }
    cee_usb.release(all);
    return (int64_t)at;
}

/* ---- Devices and interfaces ---------------------------------------------------------------------------------------- */

#define CEE_USB_DEVICES 16
#define CEE_USB_INTERFACES 32

static struct cee_usb_device {
    int used;
    uint32_t generation;
    IOUSBDeviceInterface650 **dev;
    uint64_t location;
    int captured;
    int open;
} cee_usb_device_slots[CEE_USB_DEVICES];

static struct cee_usb_interface {
    int used;
    uint32_t generation;
    IOUSBInterfaceInterface700 **intf;
    int device; /* its device's slot */
    uint8_t pipe_of[256]; /* endpoint address -> pipe reference (0: none) */
    uint8_t interrupt[256]; /* is that endpoint's pipe an interrupt pipe */
    CFRunLoopSourceRef source; /* for interrupt transfers, made at the first */
    pthread_mutex_t interrupt_lock;
} cee_usb_interface_slots[CEE_USB_INTERFACES];

static int64_t cee_usb_handle(int slot, uint32_t generation) { return ((int64_t)generation << 8) | (int64_t)(slot + 1); }

static int cee_usb_device_slot(int64_t handle) {
    int slot = (int)(handle & 0xff) - 1;
    if (slot < 0 || slot >= CEE_USB_DEVICES || !cee_usb_device_slots[slot].used ||
        cee_usb_device_slots[slot].generation != (uint32_t)(handle >> 8)) {
        return -1;
    }
    return slot;
}

static int cee_usb_interface_slot(int64_t handle) {
    int slot = (int)(handle & 0xff) - 1;
    if (slot < 0 || slot >= CEE_USB_INTERFACES || !cee_usb_interface_slots[slot].used ||
        cee_usb_interface_slots[slot].generation != (uint32_t)(handle >> 8)) {
        return -1;
    }
    return slot;
}

/* The service of the device at `location` (the caller releases it), or 0. */
static io_service_t cee_usb_find(uint64_t location) {
    io_iterator_t all = 0;
    if (cee_usb_devices(&all) != 0 || all == 0) {
        return 0;
    }
    io_service_t found = 0;
    io_object_t device;
    while ((device = cee_usb.next(all)) != 0) {
        if (found == 0 && cee_usb_number(device, "locationID") == location) {
            found = device;
        } else {
            cee_usb.release(device);
        }
    }
    cee_usb.release(all);
    return found;
}

/* The device interface of a service, or NULL. */
static IOUSBDeviceInterface650 **cee_usb_device_interface(io_service_t service) {
    IOCFPlugInInterface **plug = NULL;
    SInt32 score = 0;
    if (cee_usb.plugin(service, kIOUSBDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score) != KERN_SUCCESS ||
        plug == NULL) {
        return NULL;
    }
    IOUSBDeviceInterface650 **dev = NULL;
    (*plug)->QueryInterface(plug, cee_usb.uuid_get(kIOUSBDeviceInterfaceID650), (LPVOID *)&dev);
    (*plug)->Release(plug);
    return dev;
}

/* Opens the device at `location`; with `capture`, taken from its system drivers first (root, or the entitlement). The
   device's handle, or a negated errno: -EACCES a driver has it (open it with capture), -EPERM capture refused,
   -ENOENT no such device. */
int64_t ceesafe_usb_open(uint64_t location, int32_t capture) {
    if (!cee_usb_load()) {
        return -EOPNOTSUPP;
    }
    io_service_t service = cee_usb_find(location);
    if (service == 0) {
        return -ENOENT;
    }
    IOUSBDeviceInterface650 **dev = cee_usb_device_interface(service);
    cee_usb.release(service);
    if (dev == NULL) {
        return -EIO;
    }
    int captured = 0;
    if (capture) {
        /* Detach the drivers: the device is enumerated again, held for this process; then found again by its place. */
        IOReturn r = (*dev)->USBDeviceReEnumerate(dev, kUSBReEnumerateCaptureDeviceMask);
        (*dev)->Release(dev);
        dev = NULL;
        if (r != kIOReturnSuccess) {
            return cee_usb_error(r);
        }
        captured = 1;
        for (int tries = 0; tries < 50 && dev == NULL; tries++) {
            usleep(100000); /* the re-enumeration takes a moment */
            service = cee_usb_find(location);
            if (service != 0) {
                dev = cee_usb_device_interface(service);
                cee_usb.release(service);
            }
        }
        if (dev == NULL) {
            return -ENODEV;
        }
    }
    IOReturn r = (*dev)->USBDeviceOpen(dev);
    if (r != kIOReturnSuccess && capture) {
        r = (*dev)->USBDeviceOpenSeize(dev);
    }
    if (r != kIOReturnSuccess) {
        if (captured) {
            (*dev)->USBDeviceReEnumerate(dev, kUSBReEnumerateReleaseDeviceMask);
        }
        (*dev)->Release(dev);
        return cee_usb_error(r);
    }
    if (captured) {
        /* Without root (or the entitlement) macOS re-enumerates the device but its drivers take it again at once:
           the capture did not happen. */
        int still = 1;
        for (int tries = 0; tries < 20 && still; tries++) {
            service = cee_usb_find(location);
            still = service != 0 && cee_usb_claimed(service);
            if (service != 0) {
                cee_usb.release(service);
            }
            if (still) {
                usleep(100000);
            }
        }
        if (still) {
            (*dev)->USBDeviceClose(dev);
            (*dev)->Release(dev);
            return -EPERM;
        }
    }
    pthread_mutex_lock(&cee_usb_lock);
    int slot = -1;
    for (int k = 0; k < CEE_USB_DEVICES; k++) {
        if (!cee_usb_device_slots[k].used) {
            slot = k;
            break;
        }
    }
    if (slot < 0) {
        pthread_mutex_unlock(&cee_usb_lock);
        (*dev)->USBDeviceClose(dev);
        (*dev)->Release(dev);
        return -EMFILE;
    }
    struct cee_usb_device *d = &cee_usb_device_slots[slot];
    d->used = 1;
    d->generation++;
    d->dev = dev;
    d->location = location;
    d->captured = captured;
    d->open = 1;
    int64_t handle = cee_usb_handle(slot, d->generation);
    pthread_mutex_unlock(&cee_usb_lock);
    return handle;
}

static IOUSBDeviceInterface650 **cee_usb_dev(int64_t handle) {
    pthread_mutex_lock(&cee_usb_lock);
    int slot = cee_usb_device_slot(handle);
    IOUSBDeviceInterface650 **dev = slot >= 0 ? cee_usb_device_slots[slot].dev : NULL;
    pthread_mutex_unlock(&cee_usb_lock);
    return dev;
}

/* A descriptor: `index` -1 the device's (18 bytes), else configuration `index` whole. Its length; written when it fits. */
int64_t ceesafe_usb_descriptor(int64_t handle, int32_t index, uint8_t *buffer, uint64_t capacity) {
    IOUSBDeviceInterface650 **dev = cee_usb_dev(handle);
    if (dev == NULL) {
        return -EBADF;
    }
    if (index < 0) {
        uint8_t setup[18];
        IOUSBDevRequestTO request;
        memset(&request, 0, sizeof request);
        request.bmRequestType = 0x80;
        request.bRequest = 6; /* GET_DESCRIPTOR */
        request.wValue = 0x0100;
        request.wLength = sizeof setup;
        request.pData = setup;
        request.noDataTimeout = 1000;
        request.completionTimeout = 1000;
        IOReturn r = (*dev)->DeviceRequestTO(dev, &request);
        if (r != kIOReturnSuccess) {
            return cee_usb_error(r);
        }
        if (request.wLenDone <= capacity) {
            memcpy(buffer, setup, request.wLenDone);
        }
        return (int64_t)request.wLenDone;
    }
    IOUSBConfigurationDescriptorPtr config = NULL;
    IOReturn r = (*dev)->GetConfigurationDescriptorPtr(dev, (UInt8)index, &config);
    if (r != kIOReturnSuccess || config == NULL) {
        return r != kIOReturnSuccess ? cee_usb_error(r) : -ENOENT;
    }
    uint16_t total = (uint16_t)(((const uint8_t *)config)[2] | (((const uint8_t *)config)[3] << 8));
    if (total <= capacity) {
        memcpy(buffer, config, total);
    }
    return (int64_t)total;
}

int64_t ceesafe_usb_set_configuration(int64_t handle, uint32_t value) {
    IOUSBDeviceInterface650 **dev = cee_usb_dev(handle);
    if (dev == NULL) {
        return -EBADF;
    }
    IOReturn r = (*dev)->SetConfiguration(dev, (UInt8)value);
    return r == kIOReturnSuccess ? 0 : cee_usb_error(r);
}

/* A control transfer on the default pipe: `setup` the 8-byte setup packet (its wLength the data's length, at most
   `length`), the data read into or written from `data` by the direction bit. The bytes moved. */
int64_t ceesafe_usb_control(int64_t handle, const uint8_t *setup, uint8_t *data, uint64_t length, uint32_t timeout_ms) {
    IOUSBDeviceInterface650 **dev = cee_usb_dev(handle);
    if (dev == NULL) {
        return -EBADF;
    }
    IOUSBDevRequestTO request;
    memset(&request, 0, sizeof request);
    request.bmRequestType = setup[0];
    request.bRequest = setup[1];
    request.wValue = (UInt16)(setup[2] | (setup[3] << 8));
    request.wIndex = (UInt16)(setup[4] | (setup[5] << 8));
    uint16_t wanted = (uint16_t)(setup[6] | (setup[7] << 8));
    request.wLength = wanted <= length ? wanted : (UInt16)length;
    request.pData = data;
    request.noDataTimeout = timeout_ms;
    request.completionTimeout = timeout_ms;
    IOReturn r = (*dev)->DeviceRequestTO(dev, &request);
    if (r != kIOReturnSuccess) {
        return cee_usb_error(r);
    }
    return (int64_t)request.wLenDone;
}

int64_t ceesafe_usb_reset(int64_t handle) {
    IOUSBDeviceInterface650 **dev = cee_usb_dev(handle);
    if (dev == NULL) {
        return -EBADF;
    }
    IOReturn r = (*dev)->ResetDevice(dev);
    return r == kIOReturnSuccess ? 0 : cee_usb_error(r);
}

/* Claims interface `number` at `alternate`: its handle. */
int64_t ceesafe_usb_claim(int64_t handle, uint32_t number, uint32_t alternate) {
    IOUSBDeviceInterface650 **dev = cee_usb_dev(handle);
    if (dev == NULL) {
        return -EBADF;
    }
    IOUSBFindInterfaceRequest find;
    find.bInterfaceClass = kIOUSBFindInterfaceDontCare;
    find.bInterfaceSubClass = kIOUSBFindInterfaceDontCare;
    find.bInterfaceProtocol = kIOUSBFindInterfaceDontCare;
    find.bAlternateSetting = kIOUSBFindInterfaceDontCare;
    io_iterator_t all = 0;
    IOReturn r = (*dev)->CreateInterfaceIterator(dev, &find, &all);
    if (r != kIOReturnSuccess) {
        return cee_usb_error(r);
    }
    IOUSBInterfaceInterface700 **intf = NULL;
    io_service_t service;
    kern_return_t made = KERN_SUCCESS; /* the plug-in's creation, for an interface found but not reachable */
    int seen = 0;
    while ((service = cee_usb.next(all)) != 0) {
        uint64_t its = cee_usb_number(service, "bInterfaceNumber");
        seen++;
        if (intf == NULL && its == number) {
            IOCFPlugInInterface **plug = NULL;
            SInt32 score = 0;
            made = cee_usb.plugin(service, kIOUSBInterfaceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score);
            if (made == KERN_SUCCESS && plug != NULL) {
                HRESULT q = (*plug)->QueryInterface(plug, cee_usb.uuid_get(kIOUSBInterfaceInterfaceID700),
                                                    (LPVOID *)&intf);
                (*plug)->Release(plug);
                if (q != S_OK || intf == NULL) {
                    made = kIOReturnUnsupported;
                    intf = NULL;
                }
            }
        }
        cee_usb.release(service);
    }
    cee_usb.release(all);
    if (getenv("CEESAFE_USB_TRACE") != NULL) {
        fprintf(stderr, "ceesafe usb: claim %u: %d interfaces, plug-in 0x%x\n", number, seen, (unsigned)made);
    }
    if (intf == NULL) {
        return made != KERN_SUCCESS ? cee_usb_error(made) : -ENOENT;
    }
    r = (*intf)->USBInterfaceOpen(intf);
    if (r != kIOReturnSuccess) {
        (*intf)->Release(intf);
        return cee_usb_error(r);
    }
    if (alternate != 0) {
        r = (*intf)->SetAlternateInterface(intf, (UInt8)alternate);
        if (r != kIOReturnSuccess) {
            (*intf)->USBInterfaceClose(intf);
            (*intf)->Release(intf);
            return cee_usb_error(r);
        }
    }
    pthread_mutex_lock(&cee_usb_lock);
    int slot = -1;
    for (int k = 0; k < CEE_USB_INTERFACES; k++) {
        if (!cee_usb_interface_slots[k].used) {
            slot = k;
            break;
        }
    }
    if (slot < 0) {
        pthread_mutex_unlock(&cee_usb_lock);
        (*intf)->USBInterfaceClose(intf);
        (*intf)->Release(intf);
        return -EMFILE;
    }
    struct cee_usb_interface *i = &cee_usb_interface_slots[slot];
    i->used = 1;
    i->generation++;
    i->intf = intf;
    i->device = (int)(handle & 0xff) - 1;
    i->source = NULL;
    memset(i->pipe_of, 0, sizeof i->pipe_of);
    memset(i->interrupt, 0, sizeof i->interrupt);
    pthread_mutex_init(&i->interrupt_lock, NULL);
    /* Each pipe's endpoint address. */
    UInt8 pipes = 0;
    (*intf)->GetNumEndpoints(intf, &pipes);
    for (UInt8 ref = 1; ref <= pipes; ref++) {
        UInt8 direction = 0, number_ = 0, type = 0, interval = 0;
        UInt16 packet = 0;
        if ((*intf)->GetPipeProperties(intf, ref, &direction, &number_, &type, &packet, &interval) == kIOReturnSuccess) {
            uint8_t address = (uint8_t)((number_ & 0x0f) | (direction == kUSBIn ? 0x80 : 0x00));
            i->pipe_of[address] = ref;
            i->interrupt[address] = type == kUSBInterrupt;
        }
    }
    int64_t result = cee_usb_handle(slot, i->generation);
    pthread_mutex_unlock(&cee_usb_lock);
    return result;
}

static IOUSBInterfaceInterface700 **cee_usb_intf(int64_t handle, uint32_t endpoint, UInt8 *ref, int *interrupt,
                                                  struct cee_usb_interface **record) {
    pthread_mutex_lock(&cee_usb_lock);
    int slot = cee_usb_interface_slot(handle);
    IOUSBInterfaceInterface700 **intf = NULL;
    if (slot >= 0) {
        intf = cee_usb_interface_slots[slot].intf;
        *ref = cee_usb_interface_slots[slot].pipe_of[endpoint & 0xff];
        *interrupt = cee_usb_interface_slots[slot].interrupt[endpoint & 0xff];
        *record = &cee_usb_interface_slots[slot];
    }
    pthread_mutex_unlock(&cee_usb_lock);
    return intf;
}

/* An interrupt transfer's completion. */
struct cee_usb_wait {
    volatile int done;
    IOReturn result;
    uint32_t moved;
};

static void cee_usb_done(void *refcon, IOReturn result, void *arg0) {
    struct cee_usb_wait *wait = (struct cee_usb_wait *)refcon;
    wait->result = result;
    wait->moved = (uint32_t)(uintptr_t)arg0;
    wait->done = 1;
}

/* A transfer on endpoint `endpoint` (its address: bit 7 in): bulk with IOKit's timeouts; interrupt asynchronously,
   run on this thread's run loop until it completes or `timeout_ms` passes (then aborted). The bytes moved. */
int64_t ceesafe_usb_transfer(int64_t handle, uint32_t endpoint, uint8_t *data, uint64_t length, uint32_t timeout_ms) {
    UInt8 ref = 0;
    int interrupt = 0;
    struct cee_usb_interface *record = NULL;
    IOUSBInterfaceInterface700 **intf = cee_usb_intf(handle, endpoint, &ref, &interrupt, &record);
    if (intf == NULL) {
        return -EBADF;
    }
    if (ref == 0) {
        return -ENOENT; /* no such endpoint in this interface */
    }
    UInt32 size = length > 0xffffffffu ? 0xffffffffu : (UInt32)length;
    int in = (endpoint & 0x80) != 0;
    if (!interrupt) {
        IOReturn r = in ? (*intf)->ReadPipeTO(intf, ref, data, &size, timeout_ms, timeout_ms)
                        : (*intf)->WritePipeTO(intf, ref, data, size, timeout_ms, timeout_ms);
        if (r != kIOReturnSuccess) {
            if (r == (IOReturn)0xe0004051 /* kIOUSBTransactionTimeout */) {
                (*intf)->ClearPipeStallBothEnds(intf, ref); /* IOKit stops the pipe after a timeout */
            }
            return cee_usb_error(r);
        }
        return (int64_t)size;
    }
    pthread_mutex_lock(&record->interrupt_lock);
    if (record->source == NULL) {
        (*intf)->CreateInterfaceAsyncEventSource(intf, &record->source);
    }
    if (record->source == NULL) {
        pthread_mutex_unlock(&record->interrupt_lock);
        return -EIO;
    }
    CFRunLoopRef loop = cee_usb.loop_current();
    cee_usb.loop_add(loop, record->source, *cee_usb.default_mode);
    struct cee_usb_wait wait = {0, kIOReturnSuccess, 0};
    IOReturn r = in ? (*intf)->ReadPipeAsync(intf, ref, data, size, cee_usb_done, &wait)
                    : (*intf)->WritePipeAsync(intf, ref, data, size, cee_usb_done, &wait);
    if (r == kIOReturnSuccess) {
        double left = timeout_ms == 0 ? 1e9 : (double)timeout_ms / 1000.0;
        while (!wait.done && left > 0.0) {
            cee_usb.loop_run(*cee_usb.default_mode, left < 0.05 ? left : 0.05, 1);
            left -= 0.05;
        }
        if (!wait.done) {
            (*intf)->AbortPipe(intf, ref); /* its completion (aborted) still comes */
            for (int k = 0; k < 100 && !wait.done; k++) {
                cee_usb.loop_run(*cee_usb.default_mode, 0.01, 1);
            }
            wait.result = (IOReturn)0xe0004051; /* timed out */
        }
        r = wait.result;
    }
    cee_usb.loop_remove(loop, record->source, *cee_usb.default_mode);
    pthread_mutex_unlock(&record->interrupt_lock);
    if (r != kIOReturnSuccess) {
        return cee_usb_error(r);
    }
    return (int64_t)wait.moved;
}

int64_t ceesafe_usb_clear_stall(int64_t handle, uint32_t endpoint) {
    UInt8 ref = 0;
    int interrupt = 0;
    struct cee_usb_interface *record = NULL;
    IOUSBInterfaceInterface700 **intf = cee_usb_intf(handle, endpoint, &ref, &interrupt, &record);
    if (intf == NULL) {
        return -EBADF;
    }
    if (ref == 0) {
        return -ENOENT;
    }
    IOReturn r = (*intf)->ClearPipeStallBothEnds(intf, ref);
    return r == kIOReturnSuccess ? 0 : cee_usb_error(r);
}

/* The interface released. */
void ceesafe_usb_release(int64_t handle) {
    pthread_mutex_lock(&cee_usb_lock);
    int slot = cee_usb_interface_slot(handle);
    if (slot < 0) {
        pthread_mutex_unlock(&cee_usb_lock);
        return;
    }
    struct cee_usb_interface *i = &cee_usb_interface_slots[slot];
    IOUSBInterfaceInterface700 **intf = i->intf;
    i->used = 0;
    i->intf = NULL;
    pthread_mutex_unlock(&cee_usb_lock);
    (*intf)->USBInterfaceClose(intf);
    (*intf)->Release(intf);
    pthread_mutex_destroy(&i->interrupt_lock);
}

/* The device closed; captured, given back to its system drivers (enumerated again). */
void ceesafe_usb_close(int64_t handle) {
    pthread_mutex_lock(&cee_usb_lock);
    int slot = cee_usb_device_slot(handle);
    if (slot < 0) {
        pthread_mutex_unlock(&cee_usb_lock);
        return;
    }
    struct cee_usb_device *d = &cee_usb_device_slots[slot];
    IOUSBDeviceInterface650 **dev = d->dev;
    int captured = d->captured;
    d->used = 0;
    d->dev = NULL;
    pthread_mutex_unlock(&cee_usb_lock);
    if (captured) {
        (*dev)->USBDeviceReEnumerate(dev, kUSBReEnumerateReleaseDeviceMask);
    }
    (*dev)->USBDeviceClose(dev);
    (*dev)->Release(dev);
}

#else /* not macOS: Unsupported, until Linux's usbfs and Windows' WinUSB follow */

int64_t ceesafe_usb_list(uint8_t *buffer, uint64_t capacity) {
    (void)buffer; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_open(uint64_t location, int32_t capture) {
    (void)location; (void)capture;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_descriptor(int64_t handle, int32_t index, uint8_t *buffer, uint64_t capacity) {
    (void)handle; (void)index; (void)buffer; (void)capacity;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_set_configuration(int64_t handle, uint32_t value) {
    (void)handle; (void)value;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_control(int64_t handle, const uint8_t *setup, uint8_t *data, uint64_t length, uint32_t timeout_ms) {
    (void)handle; (void)setup; (void)data; (void)length; (void)timeout_ms;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_reset(int64_t handle) {
    (void)handle;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_claim(int64_t handle, uint32_t number, uint32_t alternate) {
    (void)handle; (void)number; (void)alternate;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_transfer(int64_t handle, uint32_t endpoint, uint8_t *data, uint64_t length, uint32_t timeout_ms) {
    (void)handle; (void)endpoint; (void)data; (void)length; (void)timeout_ms;
    return -EOPNOTSUPP;
}
int64_t ceesafe_usb_clear_stall(int64_t handle, uint32_t endpoint) {
    (void)handle; (void)endpoint;
    return -EOPNOTSUPP;
}
void ceesafe_usb_release(int64_t handle) { (void)handle; }
void ceesafe_usb_close(int64_t handle) { (void)handle; }

#endif

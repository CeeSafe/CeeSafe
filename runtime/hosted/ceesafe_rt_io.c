/* SPDX-License-Identifier: GPL-2.0-only WITH Classpath-exception-2.0 */
/*
 * CeeSafe runtime: program arguments, files and TCP sockets (type-system.md §26) for hosted C
 * environments (Linux, macOS) and CosmoOS userland. Only public C library functions (L1, OD-15).
 * Windows (MSVC, best effort; spec/c-backend.md §1.1): files and processes through its C runtime;
 * TCP through Winsock 2, its sockets behind a table of ids. Host services (type-system.md §26.7-§26.10, ADR 0028) work on all three.
 */
#if defined(__APPLE__) && !defined(__APPLE_USE_RFC_3542)
#define __APPLE_USE_RFC_3542 1 /* IPV6_RECVPKTINFO and IPV6_RECVTCLASS (ADR 0050) */
#endif
/* A 64-bit off_t on 32-bit Linux (glibc): file offsets past 2 GiB for pread, pwrite and ftruncate, and the 64-bit
   struct flock the kernel's open-file-description locks read (ADR 0220). Not on Android, whose 32-bit libc lacks
   some of the 64-bit calls before API level 24. */
#if defined(__linux__) && !defined(__ANDROID__) && !defined(_FILE_OFFSET_BITS)
#define _FILE_OFFSET_BITS 64
#endif
#if defined(__linux__) && !defined(_GNU_SOURCE)
/* pread, for a read at an offset (ADR 0051), under glibc's strict C11 headers, as ceesafe_rt_thread.c does. */
#define _GNU_SOURCE
#endif
#if defined(_WIN32) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif
#if defined(__ANDROID__) && !defined(__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__)
/* Calls newer than the app's floor are weak and asked for at run time (ADR 0188 §2.2): posix_spawn from API level 28. */
#define __ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__ 1
#endif
#if defined(_WIN32) && !defined(_CRT_RAND_S)
#define _CRT_RAND_S /* rand_s, for HashMap's key (ADR 0052) */
#endif
#include "ceesafe/rt.h"
#if defined(_WIN32)
/* rt.h names ceesafec's stand-in `fstat` (ceesafe_win_fstat); this file uses the C library's, which <sys/stat.h>
 * defines inline under that name. */
#undef fstat
#endif

#include <errno.h>
#include <stdarg.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <process.h>
#include <sys/stat.h>
#include <wchar.h>
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <windows.h>
#include <iphlpapi.h> /* GetAdaptersAddresses's types; the function is loaded at run time (ADR 0276) */
#if defined(_MSC_VER)
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "advapi32.lib") /* Clock.set's privilege (ADR 0311): OpenProcessToken, AdjustTokenPrivileges */
#endif
#else
#include <dirent.h>
#if !defined(CEE_COSMOOS) /* CosmoOS's libc has no statvfs: Unsupported there (ADR 0330 §2.2) */
#include <sys/statvfs.h>
#else
#include <cosmo/syscall.h> /* cosmo_getrandom, for Random.fill (ADR 0343) */
#endif
#if defined(__has_include)
#if __has_include(<sys/resource.h>)
#include <sys/resource.h> /* getrlimit, setrlimit (ADR 0104) */
#define CEE_HAVE_RLIMIT 1
#endif
#endif
#if defined(__APPLE__)
#include <limits.h>     /* OPEN_MAX */
#include <sys/sysctl.h> /* kern.maxfilesperproc */
#endif
#if defined(__linux__)
#include <sys/prctl.h> /* PR_SET_THP_DISABLE (ADR 0284) */
#endif
#include <netinet/in.h>
#include <spawn.h>
#include <sys/socket.h>
#if defined(__ANDROID__) && __ANDROID_API__ < 28
#include <errno.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
/* Android below API level 28 has no posix_spawn (ADR 0188 §2.2): these stand in for the calls the runtime makes, with
   the same meaning. From API level 28 they hand the work to posix_spawnp; below it the child is made with vfork, does
   the file actions, and runs execvpe; a failure of exec comes back through a close-on-exec pipe, as posix_spawn reports
   it. Only what the child may do after vfork is done there: open, dup2, close, write, exec, _exit. */
#define CEE_SPAWN_ACTIONS 16
typedef struct cee_spawn_action {
    int kind; /* 1 open, 2 dup2 */
    int fd;
    int from;
    const char *path;
    int flags;
    mode_t mode;
} cee_spawn_action;
typedef struct cee_spawn_actions {
    int count;
    cee_spawn_action a[CEE_SPAWN_ACTIONS];
} cee_spawn_actions;
typedef struct cee_spawn_attr {
    int unused;
} cee_spawn_attr;
static int cee_spawn_actions_init(cee_spawn_actions *s) { s->count = 0; return 0; }
static int cee_spawn_actions_destroy(cee_spawn_actions *s) { (void)s; return 0; }
static int cee_spawn_add(cee_spawn_actions *s, int kind, int fd, int from, const char *path, int flags, mode_t mode) {
    if (s->count >= CEE_SPAWN_ACTIONS) return ENOMEM;
    cee_spawn_action *x = &s->a[s->count++];
    x->kind = kind;
    x->fd = fd;
    x->from = from;
    x->path = path;
    x->flags = flags;
    x->mode = mode;
    return 0;
}
static int cee_spawn_addopen(cee_spawn_actions *s, int fd, const char *path, int flags, mode_t mode) {
    return cee_spawn_add(s, 1, fd, -1, path, flags, mode);
}
static int cee_spawn_adddup2(cee_spawn_actions *s, int from, int fd) { return cee_spawn_add(s, 2, fd, from, NULL, 0, 0); }
static int cee_spawnattr_init(cee_spawn_attr *a) { a->unused = 0; return 0; }
static int cee_spawnattr_destroy(cee_spawn_attr *a) { (void)a; return 0; }
static int cee_spawnp(pid_t *pid, const char *file, const cee_spawn_actions *s, const cee_spawn_attr *attr,
                      char *const argv[], char *const envp[]) {
    (void)attr;
    char *const *environment = envp != NULL ? envp : environ;
    if (__builtin_available(android 28, *)) {
        posix_spawn_file_actions_t real;
        int failed = posix_spawn_file_actions_init(&real);
        if (failed != 0) return failed;
        for (int i = 0; s != NULL && failed == 0 && i < s->count; i++) {
            const cee_spawn_action *x = &s->a[i];
            failed = x->kind == 1 ? posix_spawn_file_actions_addopen(&real, x->fd, x->path, x->flags, x->mode)
                                  : posix_spawn_file_actions_adddup2(&real, x->from, x->fd);
        }
        if (failed == 0) failed = posix_spawnp(pid, file, &real, NULL, argv, environment);
        (void)posix_spawn_file_actions_destroy(&real);
        return failed;
    }
    int report[2];
    if (pipe2(report, O_CLOEXEC) != 0) return errno;
    pid_t child = vfork();
    if (child < 0) {
        int failed = errno;
        (void)close(report[0]);
        (void)close(report[1]);
        return failed;
    }
    if (child == 0) {
        int failed = 0;
        for (int i = 0; s != NULL && failed == 0 && i < s->count; i++) {
            const cee_spawn_action *x = &s->a[i];
            if (x->kind == 1) {
                int fd = open(x->path, x->flags, x->mode);
                if (fd < 0) {
                    failed = errno;
                } else if (fd != x->fd) {
                    if (dup2(fd, x->fd) < 0) failed = errno;
                    (void)close(fd);
                }
            } else if (dup2(x->from, x->fd) < 0) {
                failed = errno;
            }
        }
        if (failed == 0) {
            (void)execvpe(file, argv, environment);
            failed = errno;
        }
        (void)write(report[1], &failed, sizeof failed);
        _exit(127);
    }
    (void)close(report[1]);
    int failed = 0;
    ssize_t got;
    do {
        got = read(report[0], &failed, sizeof failed);
    } while (got < 0 && errno == EINTR);
    (void)close(report[0]);
    if (got == (ssize_t)sizeof failed && failed != 0) {
        int status;
        while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
        }
        return failed;
    }
    *pid = child;
    return 0;
}
#define posix_spawn_file_actions_t cee_spawn_actions
#define posix_spawnattr_t cee_spawn_attr
#define posix_spawn_file_actions_init cee_spawn_actions_init
#define posix_spawn_file_actions_destroy cee_spawn_actions_destroy
#define posix_spawn_file_actions_addopen cee_spawn_addopen
#define posix_spawn_file_actions_adddup2 cee_spawn_adddup2
#define posix_spawnattr_init cee_spawnattr_init
#define posix_spawnattr_destroy cee_spawnattr_destroy
#define posix_spawnp cee_spawnp
#endif
#include <sys/stat.h>
#if !defined(CEE_COSMOOS) /* CosmoOS's libc has no sys/uio.h; its datagrams are received without iovecs */
#include <sys/uio.h> /* struct iovec, for a datagram's receive (ADR 0050) */
#endif
#include <sys/wait.h>
#include <unistd.h>
#if defined(CEE_COSMOOS)
/* What CosmoOS's libc lacks, by ADR 0330 §2.2: the same meaning by CosmoOS's own means, emulated where CeeSafe's
   guarantees make the emulation exact, or EOPNOTSUPP (IoError.Unsupported). Its S_IS* take the record's DT_* type. */
#define CEE_ST_FMT(st) ((st).st_type)
/* Every CosmoOS descriptor already is close-on-exec: spawn passes only the handles it is given (its spawn.h). */
#define O_CLOEXEC 0
#ifndef ENOTSUP
#define ENOTSUP EOPNOTSUPP
#endif
/* No pread or pwrite: seek, transfer, seek back. Exact, because File.readAt and writeAt borrow the File exclusively
   (ADR 0075 §2.1): nothing else in the program uses the descriptor meanwhile. */
static ssize_t cee_cosmo_pread(int fd, void *buffer, size_t length, off_t at) {
    off_t was = lseek(fd, 0, SEEK_CUR);
    if (was < 0 || lseek(fd, at, SEEK_SET) < 0) return -1;
    ssize_t n = read(fd, buffer, length);
    int error = errno;
    (void)lseek(fd, was, SEEK_SET);
    errno = error;
    return n;
}
static ssize_t cee_cosmo_pwrite(int fd, const void *bytes, size_t length, off_t at) {
    off_t was = lseek(fd, 0, SEEK_CUR);
    if (was < 0 || lseek(fd, at, SEEK_SET) < 0) return -1;
    ssize_t n = write(fd, bytes, length);
    int error = errno;
    (void)lseek(fd, was, SEEK_SET);
    errno = error;
    return n;
}
#define pread cee_cosmo_pread
#define pwrite cee_cosmo_pwrite
/* A file's length (ADR 0432 §2.6): CosmoOS's ftruncate where its headers have the call (SYS_ftruncate, 122), and
   EOPNOTSUPP on a kernel from before it, or built against headers from before it: there a file's length is set by
   writing it. */
static int cee_cosmo_ftruncate(int fd, off_t length) {
#if defined(SYS_ftruncate)
    int r = (ftruncate)(fd, length);
    if (r != 0 && errno == ENOSYS) errno = EOPNOTSUPP;
    return r;
#else
    (void)fd;
    (void)length;
    errno = EOPNOTSUPP;
    return -1;
#endif
}
#define ftruncate cee_cosmo_ftruncate
#else
#define CEE_ST_FMT(st) ((st).st_mode)
#endif
#if defined(__has_include)
#if __has_include(<netinet/tcp.h>)
#include <netinet/tcp.h>
#endif
#if __has_include(<net/if.h>)
#include <net/if.h>
#endif
#if __has_include(<ifaddrs.h>) && !defined(CEE_COSMOOS)
#include <ifaddrs.h> /* getifaddrs (ADR 0276) */
#define CEE_HAVE_IFADDRS 1
#endif
#endif
#endif

#if !defined(COSMO_AF_INET) && !defined(_WIN32)
extern char **environ;
#endif
#if !defined(_WIN32) && !defined(COSMO_AF_INET) && !defined(CEE_COSMOOS)
/* Defined with what a child is handed (ADR 0173), further down. */
static char **cee_child_environment(char *word, const cee_str *texts, const uint8_t *kinds, uint64_t changes,
                                    uint32_t clear, char ***owned_out, int *error);
static void cee_child_environment_free(char **made, char **owned);
static int cee_spawn_only(posix_spawn_file_actions_t *actions, posix_spawnattr_t *attributes, int keep);
static void cee_handover_read(void);
#endif
#if !defined(_WIN32)
/* Every descriptor the runtime opens is closed in a program this one starts (ADR 0169 §2.2, ADR 0173 §3.2): a
   child gets what it is handed and nothing else. Where the call that makes a descriptor cannot say so itself
   (socket, accept, pipe), this does, at once. */
static void cee_cloexec(int fd) {
#if defined(FD_CLOEXEC) && !defined(CEE_COSMOOS) && !defined(COSMO_AF_INET)
    if (fd >= 0) {
        int saved = errno;
        (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
        errno = saved;
    }
#else
    (void)fd;
#endif
}
#endif
#if !defined(_WIN32) && !defined(O_NOCTTY)
#define O_NOCTTY 0 /* a system without controlling terminals (ADR 0078's File.openRegular) */
#endif

/* ---- Program arguments ------------------------------------------------------------------ */

/* Set once, by ceesafe_init (ADR 0088 §2.2). The array is stored first and the count published after it, atomically:
   a thread that loads a count other than 0 sees the array, also a thread a C constructor started that reads
   Process.argument while the generated main's ceesafe_init runs (ADR 0088 §8; plain stores were a data race). */
static uint32_t ceesafe_argc;
static const uint8_t *const *ceesafe_argv;

#ifdef _WIN32
static bool cee_win_arguments(int32_t *count, const uint8_t *const **arguments);
#endif

void ceesafe_args_set(int32_t count, const uint8_t *const *arguments) {
#ifdef _WIN32
    /* ADR 0259 §2.1: the C runtime's argv is in the ANSI code page; the arguments are the command line's, split as
       CommandLineToArgvW splits it, in WTF-8. The C runtime's are kept only if the line cannot be read. */
    int32_t wide_count = 0;
    const uint8_t *const *wide_arguments = NULL;
    if (cee_win_arguments(&wide_count, &wide_arguments)) {
        count = wide_count;
        arguments = wide_arguments;
    }
#endif
    ceesafe_argv = arguments;
    ceesafe_atomic_store_u32(&ceesafe_argc, count > 0 ? (uint32_t)count : 0u);
}

/* Process.argumentOs (ADR 0257): argument `index`'s bytes, as the system gave them (WTF-8 on Windows), whether they are
   UTF-8 or not. 1, or 0 past the end. The bytes live as long as the process. */
int64_t ceesafe_host_argument(uint64_t index, const uint8_t **value, uint64_t *length) {
    if (index >= (uint64_t)ceesafe_atomic_load_u32(&ceesafe_argc)) return 0;
    const uint8_t *text = ceesafe_argv[index];
    uint64_t n = 0;
    while (text[n] != 0) n++;
    *value = text;
    *length = n;
    return 1;
}

uint64_t ceesafe_arg_count(void) {
    return (uint64_t)ceesafe_atomic_load_u32(&ceesafe_argc);
}

bool ceesafe_arg(uint64_t index, cee_str *out) {
    if (index >= ceesafe_arg_count()) return false;
    const uint8_t *text = ceesafe_argv[index];
    cee_usize length = 0; /* a C string in memory */
    while (text[length] != 0) length++;
    if (!ceesafe_utf8_valid(text, length)) return false;
    *out = (cee_str){ .ptr = text, .len = length };
    return true;
}

/* ---- Errors ----------------------------------------------------------------------------- */

uint32_t ceesafe_io_kind(int32_t error) {
    switch (error) {
    case ENOENT: return CEE_IO_NOT_FOUND;
    case EACCES: case EPERM: return CEE_IO_PERMISSION_DENIED;
    case EEXIST: return CEE_IO_ALREADY_EXISTS;
    case EISDIR: return CEE_IO_IS_DIRECTORY;
    case ENOTDIR: return CEE_IO_NOT_DIRECTORY;
    case EINVAL: case ENAMETOOLONG: case EMSGSIZE: return CEE_IO_INVALID_INPUT; /* EMSGSIZE: a datagram too long */
#ifdef EILSEQ
    case EILSEQ: return CEE_IO_INVALID_INPUT; /* a name the file system refuses: macOS's, not UTF-8 (ADR 0257) */
#endif
    case EPIPE: return CEE_IO_BROKEN_PIPE;
    case ECONNREFUSED: return CEE_IO_CONNECTION_REFUSED;
    case EADDRINUSE: return CEE_IO_ADDRESS_IN_USE;
    case ENOMEM: return CEE_IO_OUT_OF_MEMORY;
    case ECONNRESET: return CEE_IO_CONNECTION_RESET;
#ifdef ECONNABORTED
    case ECONNABORTED: return CEE_IO_CONNECTION_ABORTED;
#endif
    case ENOTCONN: return CEE_IO_NOT_CONNECTED;
    case ETIMEDOUT: return CEE_IO_TIMED_OUT;
    case EHOSTUNREACH: return CEE_IO_HOST_UNREACHABLE;
#ifdef ENETUNREACH
    case ENETUNREACH: return CEE_IO_NETWORK_UNREACHABLE;
#endif
    case EADDRNOTAVAIL: return CEE_IO_ADDRESS_NOT_AVAILABLE;
    case EOPNOTSUPP: case EAFNOSUPPORT: case EPROTONOSUPPORT: return CEE_IO_UNSUPPORTED;
#ifdef ENOPROTOOPT
    case ENOPROTOOPT: return CEE_IO_UNSUPPORTED;
#endif
#if defined(ENOTSUP) && ENOTSUP != EOPNOTSUPP
    case ENOTSUP: return CEE_IO_UNSUPPORTED;
#endif
    case CEE_ERROR_HOST_NOT_FOUND: return CEE_IO_HOST_NOT_FOUND; /* the resolver's, not an errno (ADR 0060) */
    case ENOSPC: return CEE_IO_STORAGE_FULL; /* ADR 0077 */
#ifdef EDQUOT
    case EDQUOT: return CEE_IO_STORAGE_FULL;
#endif
    case EMFILE: return CEE_IO_TOO_MANY_OPEN_FILES; /* ADR 0104 */
#ifdef ENFILE
    case ENFILE: return CEE_IO_TOO_MANY_OPEN_FILES;
#endif
    case EBADF: return CEE_IO_BAD_DESCRIPTOR; /* ADR 0221 §2.2 */
#ifdef ELOOP
    case ELOOP: return CEE_IO_SYMBOLIC_LINK; /* ADR 0299 §2.3 */
#endif
    default: return CEE_IO_OTHER;
    }
}

/* The child's PATH when the options set it (ADR 0259 §2.4): the value of the last change that names PATH, if that change
   sets it; NULL when none names it or the last one removes it, and the parent's PATH is searched. A cleared environment
   forgets earlier changes in lib/std, so the list holds only those after it. Names compare as bytes, or on Windows
   without ASCII case, as Windows compares "PATH". */
static CEE_UNUSED const cee_str *cee_child_path(const cee_str *texts, const uint8_t *kinds, uint64_t changes) {
    const cee_str *found = NULL;
    for (uint64_t c = 0; c < changes; c++) {
        cee_str name = texts[2u * c];
        int same = name.len == 4u;
        for (cee_usize i = 0; same && i < 4u; i++) {
#ifdef _WIN32
            same = (name.ptr[i] | 0x20u) == (uint8_t)"path"[i];
#else
            same = name.ptr[i] == (uint8_t)"PATH"[i];
#endif
        }
        if (same) found = kinds[c] == 0u ? &texts[2u * c + 1u] : NULL;
    }
    return found;
}

#if !defined(_WIN32) && !defined(COSMO_AF_INET)
/* A bare `name` on the child's PATH (ADR 0259 §2.4), as execvp searches a PATH: each entry in order, an empty one the
   working directory as POSIX defines it, the first that holds an executable regular file. 0 with `*found` its path
   (from the counted allocator; the caller frees it), or `*found` NULL when there is no child PATH or the name has a `/`,
   and posix_spawnp searches as before; ENOENT when nothing is found, ENOMEM. */
static CEE_UNUSED int cee_find_on_child_path(const char *name, const cee_str *path, char **found) {
    *found = NULL;
    if (path == NULL || strchr(name, '/') != NULL || name[0] == 0) return 0;
    size_t name_length = strlen(name);
    size_t capacity = (size_t)path->len + name_length + 3u;
    char *candidate = (char *)ceesafe_alloc(capacity, CEE_ALLOC_SYSTEM);
    if (candidate == NULL) return ENOMEM;
    cee_usize start = 0;
    for (;;) {
        cee_usize end = start;
        while (end < path->len && path->ptr[end] != ':') end++;
        size_t at = 0;
        if (end == start) {
            candidate[at++] = '.';
        } else {
            memcpy(candidate, path->ptr + start, (size_t)(end - start));
            at = (size_t)(end - start);
        }
        candidate[at++] = '/';
        memcpy(candidate + at, name, name_length + 1u);
        struct stat st;
        if (memchr(candidate, 0, at) == NULL && stat(candidate, &st) == 0 && S_ISREG(CEE_ST_FMT(st)) &&
            access(candidate, X_OK) == 0) {
            *found = candidate;
            return 0;
        }
        if (end >= path->len) break;
        start = end + 1u;
    }
    ceesafe_free(candidate, CEE_ALLOC_SYSTEM);
    return ENOENT;
}
#endif

static cee_io_result ceesafe_io_ok(int64_t value) { return (cee_io_result){ .value = value, .error = 0 }; }

static cee_io_result ceesafe_io_errno(void) {
    int32_t error = (int32_t)errno;
    return (cee_io_result){ .value = 0, .error = error != 0 ? error : EIO };
}

static cee_io_result ceesafe_io_fail(int32_t error) { return (cee_io_result){ .value = 0, .error = error }; }

/* ---- Files ------------------------------------------------------------------------------ */

/* A NUL-terminated copy of `path` in `buffer`; false if it contains a zero byte or is too long. */
static bool ceesafe_c_path(cee_str path, char buffer[4096]) {
    if (path.len >= 4096u) return false;
    for (uint64_t i = 0; i < path.len; i++) {
        if (path.ptr[i] == 0) return false;
        buffer[i] = (char)path.ptr[i];
    }
    buffer[path.len] = 0;
    return true;
}

/* An open descriptor's kind (ADR 0078 §3): 1 a regular file, 2 a directory, 3 anything else, or a negated errno. */
static int64_t cee_fd_kind(int fd) {
#ifdef _WIN32
    struct _stat64 st;
    if (_fstat64(fd, &st) != 0) return -(int64_t)errno;
    unsigned type = (unsigned)st.st_mode & _S_IFMT;
    return type == _S_IFDIR ? 2 : type == _S_IFREG ? 1 : 3;
#else
    struct stat st;
    if (fstat(fd, &st) != 0) return -(int64_t)errno;
#ifdef COSMO_AF_INET
    /* CosmoOS's S_ISDIR and S_ISREG test the record's DT_* type, st_type, not st_mode (its sys/stat.h). */
    return S_ISDIR(st.st_type) ? 2 : S_ISREG(st.st_type) ? 1 : 3;
#else
    return S_ISDIR(st.st_mode) ? 2 : S_ISREG(st.st_mode) ? 1 : 3;
#endif
#endif
}

#ifdef _WIN32
/* An errno for a Windows error code, by the C runtime's own table (its _dosmaperr, which _open and _read use), so a
   call made through the Windows API reports what the C runtime's would. Codes the table lacks are EINVAL. */
static int cee_win_errno(DWORD code) {
    switch (code) {
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: case ERROR_INVALID_DRIVE: case ERROR_NO_MORE_FILES:
    case ERROR_BAD_NETPATH: case ERROR_BAD_NET_NAME: case ERROR_BAD_PATHNAME: case ERROR_FILENAME_EXCED_RANGE:
        return ENOENT;
    case ERROR_TOO_MANY_OPEN_FILES: return EMFILE;
    case ERROR_ACCESS_DENIED: case ERROR_CURRENT_DIRECTORY: case ERROR_NETWORK_ACCESS_DENIED: case ERROR_CANNOT_MAKE:
    case ERROR_FAIL_I24: case ERROR_DRIVE_LOCKED: case ERROR_SEEK_ON_DEVICE: case ERROR_NOT_LOCKED:
    case ERROR_LOCK_FAILED:
        return EACCES;
    case ERROR_INVALID_HANDLE: case ERROR_INVALID_TARGET_HANDLE: case ERROR_DIRECT_ACCESS_HANDLE: return EBADF;
    case ERROR_ARENA_TRASHED: case ERROR_NOT_ENOUGH_MEMORY: case ERROR_INVALID_BLOCK: case ERROR_NOT_ENOUGH_QUOTA:
        return ENOMEM;
    case ERROR_BAD_ENVIRONMENT: return E2BIG;
    case ERROR_BAD_FORMAT: return ENOEXEC;
    case ERROR_NOT_SAME_DEVICE: return EXDEV;
    case ERROR_FILE_EXISTS: case ERROR_ALREADY_EXISTS: return EEXIST;
    case ERROR_NO_PROC_SLOTS: case ERROR_MAX_THRDS_REACHED: case ERROR_NESTING_NOT_ALLOWED: return EAGAIN;
    case ERROR_BROKEN_PIPE: return EPIPE;
    case ERROR_DISK_FULL: return ENOSPC;
    case ERROR_WAIT_NO_CHILDREN: case ERROR_CHILD_NOT_COMPLETE: return ECHILD;
    case ERROR_DIR_NOT_EMPTY: return ENOTEMPTY;
    default:
        /* The table's two ranges: ERROR_WRITE_PROTECT to ERROR_SHARING_BUFFER_EXCEEDED (sharing and lock violations
           among them), and the executable-format errors. */
        if (code >= ERROR_WRITE_PROTECT && code <= ERROR_SHARING_BUFFER_EXCEEDED) return EACCES;
        if (code >= ERROR_INVALID_STARTING_CODESEG && code <= ERROR_INFLOOP_IN_RELOC_CHAIN) return ENOEXEC;
        return EINVAL;
    }
}

/* WTF-8 `text`, ending in NUL, as UTF-16 into `wide` (`size` units, its NUL included); false if it is not well-formed
 * WTF-8 or does not fit (ADR 0257 §2.6). WTF-8 is UTF-8 that may also hold a surrogate's three bytes (ED A0 80 to
 * ED BF BF), which become that one unit, but not a lead surrogate's directly followed by a trail surrogate's: a pair
 * is its code point's four bytes. A name is an OS string, so every path, command line and environment variable goes
 * through the wide calls (CreateFileW, _wstat64, ...), never the ANSI code page's, and a name with an unpaired
 * surrogate survives. */
static bool cee_win_wide(const char *text, wchar_t *wide, int size) {
    const unsigned char *s = (const unsigned char *)text;
    int at = 0;
    int after_lead = 0;
    while (*s != 0) {
        uint32_t c = s[0], n, point;
        if (c < 0x80u) n = 1u;
        else if (c >= 0xC2u && c <= 0xDFu) n = 2u;
        else if (c >= 0xE0u && c <= 0xEFu) n = 3u;
        else if (c >= 0xF0u && c <= 0xF4u) n = 4u;
        else return false;
        for (uint32_t i = 1u; i < n; i++) {
            if ((s[i] & 0xC0u) != 0x80u) return false; /* a NUL ends the text, and is no continuation */
        }
        if (n == 1u) point = c;
        else if (n == 2u) point = ((c & 0x1Fu) << 6) | (s[1] & 0x3Fu);
        else if (n == 3u) point = ((c & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
        else point = ((c & 0x07u) << 18) | ((uint32_t)(s[1] & 0x3Fu) << 12) | ((uint32_t)(s[2] & 0x3Fu) << 6) | (s[3] & 0x3Fu);
        if ((n == 3u && point < 0x800u) || (n == 4u && (point < 0x10000u || point > 0x10FFFFu))) return false;
        int trail = point >= 0xDC00u && point <= 0xDFFFu;
        if (trail && after_lead) return false;
        after_lead = point >= 0xD800u && point <= 0xDBFFu;
        int units = point >= 0x10000u ? 2 : 1;
        if (at + units + 1 > size) return false;
        if (units == 2) {
            wide[at++] = (wchar_t)(0xD800u + ((point - 0x10000u) >> 10));
            wide[at++] = (wchar_t)(0xDC00u + ((point - 0x10000u) & 0x3FFu));
        } else {
            wide[at++] = (wchar_t)point;
        }
        s += n;
    }
    if (at + 1 > size) return false;
    wide[at] = 0;
    return true;
}

/* A path from ceesafe_c_path (at most 4,095 bytes, so at most 4,095 UTF-16 units) as UTF-16; false, with errno
 * EINVAL, if it is not UTF-8. */
static bool cee_win_path(const char *name, wchar_t wide[4096]) {
    if (cee_win_wide(name, wide, 4096)) return true;
    errno = EINVAL;
    return false;
}

/* UTF-16 `wide`, ending in NUL, as WTF-8 into `text` (`size` bytes, its NUL included): a pair is its code point's four
 * bytes, an unpaired surrogate the three UTF-8 would give it (ADR 0257 §2.6). False only if it does not fit: every
 * UTF-16 text has a WTF-8 form, so no name is lost. */
static bool cee_win_narrow(const wchar_t *wide, char *text, int size) {
    int at = 0;
    for (size_t i = 0; wide[i] != 0; i++) {
        uint32_t point = (uint32_t)(uint16_t)wide[i];
        if (point >= 0xD800u && point <= 0xDBFFu && (uint16_t)wide[i + 1u] >= 0xDC00u && (uint16_t)wide[i + 1u] <= 0xDFFFu) {
            point = 0x10000u + ((point - 0xD800u) << 10) + ((uint32_t)(uint16_t)wide[i + 1u] - 0xDC00u);
            i++;
        }
        int n = point < 0x80u ? 1 : point < 0x800u ? 2 : point < 0x10000u ? 3 : 4;
        if (at + n + 1 > size) return false;
        if (n == 1) {
            text[at++] = (char)point;
        } else if (n == 2) {
            text[at++] = (char)(0xC0u | (point >> 6));
            text[at++] = (char)(0x80u | (point & 0x3Fu));
        } else if (n == 3) {
            text[at++] = (char)(0xE0u | (point >> 12));
            text[at++] = (char)(0x80u | ((point >> 6) & 0x3Fu));
            text[at++] = (char)(0x80u | (point & 0x3Fu));
        } else {
            text[at++] = (char)(0xF0u | (point >> 18));
            text[at++] = (char)(0x80u | ((point >> 12) & 0x3Fu));
            text[at++] = (char)(0x80u | ((point >> 6) & 0x3Fu));
            text[at++] = (char)(0x80u | (point & 0x3Fu));
        }
    }
    if (at + 1 > size) return false;
    text[at] = 0;
    return true;
}

/* The program's arguments from its command line (ADR 0259 §2.1), split by CommandLineToArgvW's rules (Wine's
 * description of them, which tools/process_check.py checks against the system's): argument 0 is read without escapes,
 * to the closing quote or the first space or tab; after it, each argument starts at a character that is not a space or
 * tab. In one, `2n` backslashes before a quote are `n` and the quote opens or closes a quoted part, `2n + 1` are `n` and
 * a literal quote, other backslashes are themselves; of the quotes that follow one, every third is a literal quote, and
 * two leave the quoted part (so `""` inside quotes is a quote and ends the quoted part). A space or tab outside a quoted
 * part ends the argument. An empty line is one argument, the program's path. Each argument is WTF-8, in one block from
 * the system's heap that lives as long as the process (it is never freed: the arguments are views of static text). */
static bool cee_win_arguments(int32_t *count, const uint8_t *const **arguments) {
    const wchar_t *line = GetCommandLineW();
    wchar_t module[4096];
    if (line == NULL || line[0] == 0) {
        DWORD got = GetModuleFileNameW(NULL, module, 4096u);
        if (got == 0u || got >= 4096u) return false;
        line = NULL;
    }
    size_t length = line != NULL ? wcslen(line) : wcslen(module);
    /* The arguments, each ending in a NUL, are never longer than the line and a NUL per argument. */
    wchar_t *split = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (2u * length + 2u) * sizeof(wchar_t));
    if (split == NULL) return false;
    size_t made = 0, at = 0;
    if (line == NULL) {
        memcpy(split, module, (length + 1u) * sizeof(wchar_t));
        at = length + 1u;
        made = 1;
    } else {
        const wchar_t *s = line;
        if (*s == L'"') {
            s++;
            while (*s != 0 && *s != L'"') split[at++] = *s++;
            if (*s == L'"') s++;
        } else {
            while (*s != 0 && *s != L' ' && *s != L'\t') split[at++] = *s++;
        }
        split[at++] = 0;
        made = 1;
        while (*s == L' ' || *s == L'\t') s++;
        while (*s != 0) {
            size_t backslashes = 0;
            int quotes = 0;
            while (*s != 0 && !((*s == L' ' || *s == L'\t') && quotes == 0)) {
                if (*s == L'\\') {
                    split[at++] = *s++;
                    backslashes++;
                    continue;
                }
                if (*s == L'"') {
                    if ((backslashes & 1u) == 0u) {
                        at -= backslashes / 2u;
                        quotes++;
                    } else {
                        at -= backslashes / 2u + 1u;
                        split[at++] = L'"';
                    }
                    s++;
                    backslashes = 0;
                    while (*s == L'"') {
                        if (++quotes == 3) {
                            split[at++] = L'"';
                            quotes = 0;
                        }
                        s++;
                    }
                    if (quotes == 2) quotes = 0;
                    continue;
                }
                split[at++] = *s++;
                backslashes = 0;
            }
            split[at++] = 0;
            made++;
            while (*s == L' ' || *s == L'\t') s++;
        }
    }
    /* Each unit is at most three bytes of WTF-8 (a pair, two units, is four). */
    size_t bytes = 3u * at + 1u;
    uint8_t *block = (uint8_t *)HeapAlloc(GetProcessHeap(), 0, (made + 1u) * sizeof(uint8_t *) + bytes);
    if (block == NULL || made > 0x7FFFFFFFu) {
        (void)HeapFree(GetProcessHeap(), 0, split);
        return false;
    }
    const uint8_t **list = (const uint8_t **)(void *)block;
    char *text = (char *)(block + (made + 1u) * sizeof(uint8_t *));
    size_t used = 0, from = 0;
    for (size_t i = 0; i < made; i++) {
        if (!cee_win_narrow(split + from, text + used, (int)(bytes - used))) {
            (void)HeapFree(GetProcessHeap(), 0, split);
            (void)HeapFree(GetProcessHeap(), 0, block);
            return false;
        }
        list[i] = (const uint8_t *)(text + used);
        used += strlen(text + used) + 1u;
        from += wcslen(split + from) + 1u;
    }
    list[made] = NULL;
    (void)HeapFree(GetProcessHeap(), 0, split);
    *count = (int32_t)made;
    *arguments = list;
    return true;
}

/* This process's environment as Windows has it (UTF-16, names without case), read once (GetEnvironmentStringsW) and
 * kept for the process's life: each variable's name in UTF-16, and its entry ("NAME=VALUE") in WTF-8, so that
 * Environment.variable, variableOs and variables give views that stay valid (ADR 0257 §2.6, ADR 0367). The C runtime's
 * copy (getenv) is in the ANSI code page. Environment.setVariable and removeVariable change the table, under
 * cee_win_variables_lock, which every reader takes too; the texts a change replaces or removes are never freed. */
typedef struct cee_win_variable {
    const wchar_t *name; /* not NUL-terminated at the name's end */
    size_t name_length;
    const char *entry; /* WTF-8, NUL-terminated: the name, "=", the value */
    size_t entry_name_length;
    const char *value; /* in entry, after the "=" */
    size_t value_length;
} cee_win_variable;
static cee_win_variable *cee_win_variables;
static size_t cee_win_variable_count;
static size_t cee_win_variable_capacity;
static uint32_t cee_win_variables_state; /* 0 not read, 1 being read, 2 read */
static uint32_t cee_win_variables_lock;  /* a spin lock (ceesafe_atomic_*): a scan of the table, or a change of it */

static void cee_win_variables_enter(void) {
    while (ceesafe_atomic_cas_u32(&cee_win_variables_lock, 0u, 1u) != 0u) {
        SwitchToThread();
    }
}

static void cee_win_variables_leave(void) { ceesafe_atomic_store_u32(&cee_win_variables_lock, 0u); }

/* The length of the name of the variable `entry` ("NAME=VALUE"): to its first `=` after the first unit, since the
   hidden per-drive variables' names begin with one ("=C:=C:\dir"). */
static size_t cee_win_name_length(const wchar_t *entry) {
    size_t n = entry[0] != 0 ? 1u : 0u;
    while (entry[n] != 0 && entry[n] != L'=') n++;
    return n;
}

/* The same in a WTF-8 entry. */
static size_t cee_win_entry_name_length(const char *entry) {
    size_t n = entry[0] != 0 ? 1u : 0u;
    while (entry[n] != 0 && entry[n] != '=') n++;
    return n;
}

/* Fills `v` from its UTF-16 name and its WTF-8 entry. */
static void cee_win_set_variable(cee_win_variable *v, const wchar_t *name, size_t name_length, const char *entry) {
    v->name = name;
    v->name_length = name_length;
    v->entry = entry;
    v->entry_name_length = cee_win_entry_name_length(entry);
    v->value = entry[v->entry_name_length] == '=' ? entry + v->entry_name_length + 1u : entry + v->entry_name_length;
    v->value_length = strlen(v->value);
}

static void cee_win_read_variables(void) {
    if (ceesafe_atomic_cas_u32(&cee_win_variables_state, 0u, 1u) != 0u) {
        while (ceesafe_atomic_load_u32(&cee_win_variables_state) != 2u) {
            SwitchToThread();
        }
        return;
    }
    wchar_t *all = GetEnvironmentStringsW();
    if (all != NULL) {
        size_t count = 0, units = 0, bytes = 0;
        for (const wchar_t *p = all; *p != 0; p += wcslen(p) + 1u) {
            count++;
            units += wcslen(p) + 1u;
            bytes += 3u * wcslen(p) + 1u;
        }
        HANDLE heap = GetProcessHeap();
        cee_win_variable *list = (cee_win_variable *)HeapAlloc(heap, 0, (count + 1u) * sizeof(cee_win_variable));
        wchar_t *names = (wchar_t *)HeapAlloc(heap, 0, (units + 1u) * sizeof(wchar_t));
        char *entries = (char *)HeapAlloc(heap, 0, bytes + 1u);
        if (list != NULL && names != NULL && entries != NULL) {
            memcpy(names, all, units * sizeof(wchar_t));
            size_t made = 0, used = 0;
            for (wchar_t *p = names; made < count; p += wcslen(p) + 1u) {
                if (!cee_win_narrow(p, entries + used, (int)(bytes + 1u - used))) break;
                cee_win_set_variable(&list[made], p, cee_win_name_length(p), entries + used);
                used += strlen(entries + used) + 1u;
                made++;
            }
            cee_win_variables = list;
            cee_win_variable_count = made;
            cee_win_variable_capacity = count + 1u;
        }
        (void)FreeEnvironmentStringsW(all);
    }
    ceesafe_atomic_store_u32(&cee_win_variables_state, 2u);
}

/* Whether two names are one to Windows: equal without case (ordinal, as the system compares variables), by
   CompareStringOrdinal, looked up since MinGW declares it only for a newer _WIN32_WINNT than its default; without it
   (never on Windows 7 and later), ASCII letters only. */
static bool cee_win_same_name(const wchar_t *a, size_t a_length, const wchar_t *b, size_t b_length) {
    if (a_length > 0x7FFFFFFFu || b_length > 0x7FFFFFFFu) return false;
    typedef int(WINAPI * cee_compare_ordinal)(LPCWCH, int, LPCWCH, int, BOOL);
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    FARPROC found = kernel != NULL ? GetProcAddress(kernel, "CompareStringOrdinal") : NULL;
    cee_compare_ordinal compare = NULL;
    ceesafe_mem_copy(&compare, &found, sizeof compare); /* ISO C has no object-to-function pointer conversion */
    if (compare != NULL) return compare(a, (int)a_length, b, (int)b_length, TRUE) == 2; /* CSTR_EQUAL */
    return a_length == b_length && _wcsnicmp(a, b, a_length) == 0;
}

static bool cee_win_batch(const char *program); /* with the command lines, further down */
static char *ceesafe_c_string(cee_str text, int32_t *error); /* with the program runs, further down */

/* Whether `wide`, without its directory, has an extension: a `.` after the last `\` or `/`. */
static bool cee_win_has_extension(const wchar_t *wide) {
    const wchar_t *name = wide;
    for (const wchar_t *c = wide; *c != 0; c++) {
        if (*c == L'\\' || *c == L'/' || *c == L':') name = c + 1;
    }
    return wcschr(name, L'.') != NULL;
}

/* Whether a file (not a directory) is at `path`. */
static bool cee_win_is_file(const wchar_t *path) {
    DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u;
}

/* `directory`\`name` into `out` (`capacity` units) if a file is there; false otherwise. */
static bool cee_win_try_in(const wchar_t *directory, size_t directory_length, const wchar_t *name, wchar_t *out,
                           size_t capacity) {
    size_t name_length = wcslen(name);
    if (directory_length == 0u || directory_length + name_length + 2u > capacity) return false;
    memcpy(out, directory, directory_length * sizeof(wchar_t));
    size_t at = directory_length;
    if (out[at - 1u] != L'\\' && out[at - 1u] != L'/') out[at++] = L'\\';
    memcpy(out + at, name, (name_length + 1u) * sizeof(wchar_t));
    return cee_win_is_file(out);
}

/* The program to start (ADR 0259 §2.2), as CreateProcessW's application name, into `*found` (from the counted
 * allocator; the caller frees it). A name with a `\`, `/` or `:` is used as it is; a bare name is looked for in the
 * system directory, the Windows directory and each entry of PATH, in order (empty entries skipped, quotes removed),
 * never the working directory or the program's own. PATH is `child_path` when the options set the child's (ADR 0259
 * §2.4, WTF-8), else this process's. A name whose last component has no extension has `.exe` added. 0, or a negated
 * errno: ENOENT when nothing is found, EINVAL for text that is not WTF-8, a quote in it or a batch file, ENOMEM. */
static int64_t cee_win_find_program(cee_str program, const cee_str *child_path, wchar_t **found) {
    *found = NULL;
    char name[4096];
    if (!ceesafe_c_path(program, name)) return -(int64_t)EINVAL;
    size_t capacity = 32768u;
    wchar_t *wide = (wchar_t *)ceesafe_alloc(2u * capacity * sizeof(wchar_t), CEE_ALLOC_SYSTEM);
    if (wide == NULL) return -(int64_t)ENOMEM;
    wchar_t *path = wide + capacity;
    if (!cee_win_wide(name, wide, 4096) || wcschr(wide, L'"') != NULL) {
        ceesafe_free(wide, CEE_ALLOC_SYSTEM);
        return -(int64_t)EINVAL;
    }
    if (!cee_win_has_extension(wide)) {
        size_t n = wcslen(wide);
        if (n + 5u > 4096u) {
            ceesafe_free(wide, CEE_ALLOC_SYSTEM);
            return -(int64_t)ENAMETOOLONG;
        }
        memcpy(wide + n, L".exe", 5u * sizeof(wchar_t));
    }
    int64_t result = -(int64_t)ENOENT;
    bool bare = wcspbrk(wide, L"\\/:") == NULL;
    if (!bare) {
        size_t n = wcslen(wide);
        memcpy(path, wide, (n + 1u) * sizeof(wchar_t));
        result = 0;
    } else {
        wchar_t directory[MAX_PATH + 1];
        UINT got = GetSystemDirectoryW(directory, MAX_PATH + 1);
        if (got > 0u && got <= MAX_PATH && cee_win_try_in(directory, got, wide, path, capacity)) result = 0;
        if (result != 0) {
            got = GetWindowsDirectoryW(directory, MAX_PATH + 1);
            if (got > 0u && got <= MAX_PATH && cee_win_try_in(directory, got, wide, path, capacity)) result = 0;
        }
        if (result != 0) {
            /* PATH: entries split at `;`, a quoted part of one taken as it is (so it may hold a `;`), quotes removed. */
            wchar_t *list = (wchar_t *)ceesafe_alloc(capacity * sizeof(wchar_t), CEE_ALLOC_SYSTEM);
            DWORD length = 0u;
            if (list != NULL && child_path == NULL) {
                length = GetEnvironmentVariableW(L"PATH", list, (DWORD)capacity);
            } else if (list != NULL) {
                /* The child's PATH, from WTF-8; one that is not text Windows takes, or too long, finds nothing. */
                int32_t failed = 0;
                char *text = child_path->len < capacity ? ceesafe_c_string(*child_path, &failed) : NULL;
                if (text != NULL && cee_win_wide(text, list, (int)capacity)) length = (DWORD)wcslen(list);
                if (text != NULL) ceesafe_free(text, CEE_ALLOC_SYSTEM);
            }
            if (list == NULL) {
                result = -(int64_t)ENOMEM;
            } else if (length > 0u && length < capacity) {
                wchar_t *entry = (wchar_t *)ceesafe_alloc(capacity * sizeof(wchar_t), CEE_ALLOC_SYSTEM);
                if (entry == NULL) {
                    result = -(int64_t)ENOMEM;
                } else {
                    size_t at = 0;
                    const wchar_t *p = list;
                    for (;;) {
                        int quoted = 0;
                        at = 0;
                        while (*p != 0 && (quoted || *p != L';')) {
                            if (*p == L'"') quoted = !quoted;
                            else entry[at++] = *p;
                            p++;
                        }
                        if (at > 0u && cee_win_try_in(entry, at, wide, path, capacity)) {
                            result = 0;
                            break;
                        }
                        if (*p == 0) break;
                        p++;
                    }
                    ceesafe_free(entry, CEE_ALLOC_SYSTEM);
                }
            }
            if (list != NULL) ceesafe_free(list, CEE_ALLOC_SYSTEM);
        }
    }
    if (result == 0) {
        /* The name found is checked as the name given was: a batch file is refused (ADR 0245 §2.4). */
        char narrow[3u * 4096u];
        if (wcslen(path) >= 4096u || !cee_win_narrow(path, narrow, (int)sizeof narrow)) {
            result = -(int64_t)ENAMETOOLONG;
        } else if (cee_win_batch(narrow)) {
            result = -(int64_t)EINVAL;
        }
    }
    if (result == 0) {
        size_t n = wcslen(path);
        wchar_t *made = (wchar_t *)ceesafe_alloc((n + 1u) * sizeof(wchar_t), CEE_ALLOC_SYSTEM);
        if (made == NULL) {
            result = -(int64_t)ENOMEM;
        } else {
            memcpy(made, path, (n + 1u) * sizeof(wchar_t));
            *found = made;
        }
    }
    ceesafe_free(wide, CEE_ALLOC_SYSTEM);
    return result;
}

/* _open with the share mode POSIX gives every open file: _open's lacks FILE_SHARE_DELETE, so Windows would refuse to
   remove or rename a file while any descriptor holds it open, which File.remove and File.rename allow on every other
   system (type-system.md §26.3). The handle is not inherited, as O_CLOEXEC asks elsewhere. -1 with errno set on
   failure. */
static int cee_win_open(const char *name, int flags) {
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -1;
    int access_mode = flags & (_O_RDONLY | _O_WRONLY | _O_RDWR);
    DWORD access = access_mode == _O_WRONLY ? GENERIC_WRITE
                 : access_mode == _O_RDWR   ? GENERIC_READ | GENERIC_WRITE
                                            : GENERIC_READ;
    DWORD disposition = (flags & (_O_CREAT | _O_EXCL)) == (_O_CREAT | _O_EXCL) ? CREATE_NEW
                      : (flags & (_O_CREAT | _O_TRUNC)) == (_O_CREAT | _O_TRUNC) ? CREATE_ALWAYS
                      : (flags & _O_CREAT) != 0                                  ? OPEN_ALWAYS
                                                                                 : OPEN_EXISTING;
    HANDLE h = CreateFileW(wide, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, disposition,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        errno = cee_win_errno(GetLastError());
        return -1;
    }
    int fd = _open_osfhandle((intptr_t)h, (flags & _O_APPEND) | _O_BINARY);
    if (fd < 0) {
        int error = errno;
        (void)CloseHandle(h);
        errno = error;
    }
    return fd;
}
#endif

cee_io_result ceesafe_file_open(cee_str path, uint32_t mode) {
    char name[4096];
    if (!ceesafe_c_path(path, name)) return ceesafe_io_fail(EINVAL);
    int fd;
    do {
#ifdef _WIN32
        int flags = mode == 0u ? _O_RDONLY
                  : mode == 1u ? _O_WRONLY | _O_CREAT | _O_TRUNC
                  : mode == 2u ? _O_RDWR
                  : mode == 3u ? _O_RDWR | _O_CREAT
                  : mode == 5u ? _O_WRONLY | _O_CREAT | _O_APPEND
                  : mode == 6u ? _O_RDONLY /* ADR 0078: File.openRegular; opening never waits on Windows */
                  : mode == 7u ? _O_RDWR | _O_CREAT | _O_TRUNC
                               : _O_RDWR | _O_CREAT | _O_EXCL;
        fd = cee_win_open(name, flags);
#else
        /* Modes 2-4 (ADR 0075 §2.1): read and write; 3 creates a missing file; 4 creates and fails if one exists.
           A created file gets 0666 & ~umask. */
        int flags = mode == 0u ? O_RDONLY
                  : mode == 1u ? O_WRONLY | O_CREAT | O_TRUNC
                  : mode == 2u ? O_RDWR
                  : mode == 3u ? O_RDWR | O_CREAT
                  : mode == 5u ? O_WRONLY | O_CREAT | O_APPEND /* ADR 0077: File.openAppend */
                  /* ADR 0078: File.openRegular. O_NONBLOCK so that opening a FIFO never waits for a writer, O_NOCTTY
                     so that a terminal never becomes the controlling one; cleared below for a regular file. */
                  : mode == 6u ? O_RDONLY | O_NONBLOCK | O_NOCTTY
                  : mode == 7u ? O_RDWR | O_CREAT | O_TRUNC /* ADR 0221 §2.1: File.createReadWrite */
                               : O_RDWR | O_CREAT | O_EXCL;
        fd = open(name, flags | O_CLOEXEC, mode == 1u ? 0644 : 0666);
#endif
    } while (fd < 0 && errno == EINTR);
#ifdef _WIN32
    if (fd < 0 && mode == 6u && errno == EACCES) {
        /* Windows refuses to open a directory (EACCES); File.openRegular reports IsDirectory there, as elsewhere. No
           file is read, so asking the path after the failed open races with nothing. */
        struct _stat64 st;
        wchar_t wide[4096];
        if (cee_win_path(name, wide) && _wstat64(wide, &st) == 0 && ((unsigned)st.st_mode & _S_IFMT) == _S_IFDIR) {
            return ceesafe_io_fail(EISDIR);
        }
        errno = EACCES;
    }
#endif
    if (fd < 0) return ceesafe_io_errno();
    if (mode == 6u) {
        /* ADR 0078 §3: only a regular file is kept; the kind is the open file's (fstat), so nothing renamed into the
           path between a check and the open is ever read. A directory is IsDirectory, anything else InvalidInput. */
        int64_t kind = cee_fd_kind(fd);
        if (kind != 1) {
            int error = kind < 0 ? (int)-kind : kind == 2 ? EISDIR : EINVAL;
#ifdef _WIN32
            (void)_close(fd);
#else
            (void)ceesafe_fd_close(fd);
#endif
            return ceesafe_io_fail(error);
        }
#if !defined(_WIN32) && !defined(CEE_COSMOOS) /* CosmoOS: a regular file's read never waits; no fcntl to clear it */
        int status = fcntl(fd, F_GETFL);
        if (status < 0 || fcntl(fd, F_SETFL, status & ~O_NONBLOCK) < 0) {
            int error = errno;
            (void)ceesafe_fd_close(fd);
            return ceesafe_io_fail(error);
        }
#endif
    }
    return ceesafe_io_ok(fd);
}

cee_io_result ceesafe_file_remove(cee_str path) {
    char name[4096];
    if (!ceesafe_c_path(path, name)) return ceesafe_io_fail(EINVAL);
#ifdef _WIN32
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return ceesafe_io_fail(EINVAL);
    if (_wunlink(wide) == 0) return ceesafe_io_ok(0);
    /* As POSIX's unlink: a file's own read-only attribute does not keep it (git's objects have it, so a git
       checkout could not be removed). The attribute is cleared and the remove tried again; put back if it fails. */
    int error = errno;
    DWORD attributes = GetFileAttributesW(wide);
    /* The complement is of a DWORD: FILE_ATTRIBUTE_READONLY is an int, whose ~ is -2 (-Wsign-conversion). */
    DWORD writable = attributes & ~(DWORD)FILE_ATTRIBUTE_READONLY;
    if (error == EACCES && attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0 &&
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && SetFileAttributesW(wide, writable)) {
        if (_wunlink(wide) == 0) return ceesafe_io_ok(0);
        error = errno;
        (void)SetFileAttributesW(wide, attributes);
    }
    return ceesafe_io_fail(error);
#else
    return unlink(name) < 0 ? ceesafe_io_errno() : ceesafe_io_ok(0);
#endif
}

#ifdef _WIN32
static cee_io_result cee_socket_read(int32_t id, uint8_t *buffer, size_t chunk);
static cee_io_result cee_socket_write(int32_t id, const uint8_t *bytes, uint64_t length);
static void cee_socket_close(int32_t id);
#endif

#ifdef _WIN32
/* Standard input is bytes, as standard output is (ceesafe_rt_hosted.c; ADR 0245 §2.5): a pipe or a file is read in
   binary mode, so "\r\n" stays two bytes and 0x1A does not end it. A console keeps the text mode, in which Ctrl+Z
   ends the input, and a stream without a handle is left alone (_setmode on it is an invalid parameter). Switched
   once, before the first read; a thread that comes while another switches waits for it. */
static uint32_t cee_stdin_mode; /* 0 not switched, 1 being switched, 2 switched */
static void cee_stdin_binary(void) {
    if (ceesafe_atomic_load_u32(&cee_stdin_mode) == 2u) return;
    if (ceesafe_atomic_cas_u32(&cee_stdin_mode, 0u, 1u) == 0u) {
        intptr_t handle = _get_osfhandle(0);
        if (handle != -1 && handle != -2 && GetFileType((HANDLE)handle) != FILE_TYPE_CHAR) {
            (void)_setmode(0, _O_BINARY);
        }
        ceesafe_atomic_store_u32(&cee_stdin_mode, 2u);
    } else {
        while (ceesafe_atomic_load_u32(&cee_stdin_mode) != 2u) {
        }
    }
}
#endif

/* One read of a file descriptor (not a socket's id): the count, 0 at the end; interrupted calls are retried. */
static cee_io_result cee_fd_read_once(int32_t fd, uint8_t *buffer, size_t chunk) {
#ifdef _WIN32
    if (fd == 0) cee_stdin_binary();
    int n;
    do {
        n = _read(fd, buffer, (unsigned)chunk);
    } while (n < 0 && errno == EINTR);
#else
    ssize_t n;
    do {
        n = read(fd, buffer, chunk);
    } while (n < 0 && errno == EINTR);
#endif
    return n < 0 ? ceesafe_io_errno() : ceesafe_io_ok((int64_t)n);
}

/* ---- Standard input (ADR 0106): one buffer, shared by `Console.readLine` and `Console.read`. ----
 * `Console.readLine` fills the buffer with one read of descriptor 0 and takes a line's bytes from it; `Console.read`
 * takes what the buffer holds before it reads the descriptor, so a program that mixes the two loses no byte and
 * reads them in order. Standard output is flushed before each read of the descriptor, so a prompt is on the screen
 * before the program waits for its answer.
 * One thread uses the buffer at a time (cee_stdin_busy, by compare-and-swap; the holder may wait in its read). A
 * thread that finds it busy does not wait for it: it reads the descriptor itself, `Console.readLine` one byte at a
 * time, so that it takes nothing past its line's end. Which of two threads reading at once gets which bytes is not
 * defined, as it never was; no byte is lost or read twice. */
static uint8_t cee_stdin_bytes[4096];
static size_t cee_stdin_at;  /* the next byte to give */
static size_t cee_stdin_end; /* one past the last byte read */
static uint32_t cee_stdin_busy;

/* `Console.read`: what the buffer holds, else one read of standard input. */
static cee_io_result cee_stdin_read(uint8_t *buffer, size_t chunk) {
    if (chunk != 0u && ceesafe_atomic_cas_u32(&cee_stdin_busy, 0u, 1u) == 0u) {
        size_t held = cee_stdin_end - cee_stdin_at;
        if (held != 0u) {
            size_t take = held < chunk ? held : chunk;
            memcpy(buffer, cee_stdin_bytes + cee_stdin_at, take);
            cee_stdin_at += take;
            ceesafe_atomic_store_u32(&cee_stdin_busy, 0u);
            return ceesafe_io_ok((int64_t)take);
        }
        ceesafe_atomic_store_u32(&cee_stdin_busy, 0u);
    }
    (void)fflush(stdout);
    return cee_fd_read_once(0, buffer, chunk);
}

/* `Console.readLine`'s step (lib/std's HostServices.readLine): copies bytes of standard input to `out`, which has
 * room for `capacity` (at least 1), up to and including the first line feed, or `capacity` bytes if none comes
 * before. Returns how many it copied, 0 at the end of the input, or a negated errno with nothing copied. It writes
 * only `out[0..capacity]`, during the call; the bytes are as read, not checked to be UTF-8. */
int64_t ceesafe_host_console_read_line(uint8_t *out, uint64_t capacity) {
    if (capacity == 0u) return -(int64_t)EINVAL;
    if (ceesafe_atomic_cas_u32(&cee_stdin_busy, 0u, 1u) != 0u) {
        (void)fflush(stdout);
        cee_io_result one = cee_fd_read_once(0, out, 1u);
        return one.error != 0 ? -(int64_t)one.error : one.value;
    }
    if (cee_stdin_at == cee_stdin_end) {
        (void)fflush(stdout);
        cee_io_result filled = cee_fd_read_once(0, cee_stdin_bytes, sizeof cee_stdin_bytes);
        if (filled.error != 0 || filled.value == 0) {
            ceesafe_atomic_store_u32(&cee_stdin_busy, 0u);
            return filled.error != 0 ? -(int64_t)filled.error : 0;
        }
        cee_stdin_at = 0u;
        cee_stdin_end = (size_t)filled.value;
    }
    size_t held = cee_stdin_end - cee_stdin_at;
    size_t take = held < capacity ? held : (size_t)capacity;
    const uint8_t *feed = memchr(cee_stdin_bytes + cee_stdin_at, '\n', take);
    if (feed != NULL) take = (size_t)(feed - (cee_stdin_bytes + cee_stdin_at)) + 1u;
    memcpy(out, cee_stdin_bytes + cee_stdin_at, take);
    cee_stdin_at += take;
    ceesafe_atomic_store_u32(&cee_stdin_busy, 0u);
    return (int64_t)take;
}

cee_io_result ceesafe_fd_read(int32_t fd, uint8_t *buffer, uint64_t length) {
    size_t chunk = length > (1u << 30) ? (size_t)1u << 30 : (size_t)length;
    if (fd == 0) return cee_stdin_read(buffer, chunk);
#ifdef _WIN32
    if (fd >= CEE_SOCKET_BASE) return cee_socket_read(fd, buffer, chunk);
#endif
    return cee_fd_read_once(fd, buffer, chunk);
}

cee_io_result ceesafe_fd_write(int32_t fd, const uint8_t *bytes, uint64_t length) {
#ifdef _WIN32
    if (fd >= CEE_SOCKET_BASE) return cee_socket_write(fd, bytes, length);
#endif
    uint64_t done = 0;
    while (done < length) {
        uint64_t rest = length - done;
        size_t chunk = rest > (1u << 30) ? (size_t)1u << 30 : (size_t)rest;
#if defined(_WIN32)
        int n = _write(fd, bytes + done, (unsigned)chunk);
#elif defined(MSG_NOSIGNAL)
        /* A socket whose peer is gone reports EPIPE instead of raising SIGPIPE (Linux). */
        ssize_t n = send(fd, bytes + done, chunk, MSG_NOSIGNAL);
        if (n < 0 && errno == ENOTSOCK) n = write(fd, bytes + done, chunk);
#else
        ssize_t n = write(fd, bytes + done, chunk);
#endif
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return ceesafe_io_errno();
        if (n == 0) return ceesafe_io_fail(EIO);
        done += (uint64_t)n;
    }
    return ceesafe_io_ok(0);
}

/* ---- Durable files (ADR 0075 §2.1) ------------------------------------------------------- */

#ifdef _WIN32
/* Positional I/O on Windows. ReadFile and WriteFile at an OVERLAPPED offset leave a synchronous handle's file position
   after the bytes they transferred, where pread and pwrite leave it unchanged; saving the position and putting it
   back races with every other thread using the descriptor, which readAt allows (it borrows the File). So the transfer
   goes through a second handle, opened afresh on the same file by ReOpenFile: its file object, and so its position,
   is its own, and the descriptor's position is never touched. The descriptor's handle first transfers no bytes, which
   checks that it was opened for reading (or writing), as pread and pwrite check theirs, and moves nothing. The second
   handle is a fresh open, so it costs an open per call. `*error` gets an errno on failure. */
static HANDLE cee_win_positional(int32_t fd, bool write, int *error) {
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) {
        *error = EBADF;
        return INVALID_HANDLE_VALUE;
    }
    if (GetFileType(h) != FILE_TYPE_DISK) {
        *error = ESPIPE;
        return INVALID_HANDLE_VALUE;
    }
    uint8_t none = 0;
    DWORD n = 0;
    if (!(write ? WriteFile(h, &none, 0, &n, NULL) : ReadFile(h, &none, 0, &n, NULL))) {
        DWORD code = GetLastError();
        *error = code == ERROR_ACCESS_DENIED ? EBADF : cee_win_errno(code);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE second = ReOpenFile(h, write ? GENERIC_WRITE : GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0);
    if (second == INVALID_HANDLE_VALUE) *error = cee_win_errno(GetLastError());
    return second;
}
#endif

/* One read of up to `length` bytes at `offset`, not moving the file position; 0 at or past the end. */
cee_io_result ceesafe_fd_read_at(int32_t fd, uint8_t *buffer, uint64_t length, uint64_t offset) {
    size_t chunk = length > (1u << 30) ? (size_t)1u << 30 : (size_t)length;
#ifdef _WIN32
    int failure = 0;
    HANDLE h = cee_win_positional(fd, false, &failure);
    if (h == INVALID_HANDLE_VALUE) return ceesafe_io_fail(failure);
    OVERLAPPED at = { 0 };
    at.Offset = (DWORD)offset;
    at.OffsetHigh = (DWORD)(offset >> 32);
    DWORD n = 0;
    BOOL ok = ReadFile(h, buffer, (DWORD)chunk, &n, &at);
    DWORD error = ok ? 0 : GetLastError();
    (void)CloseHandle(h);
    if (!ok) {
        if (error == ERROR_HANDLE_EOF) return ceesafe_io_ok(0);
        return ceesafe_io_fail(error == ERROR_ACCESS_DENIED ? EACCES : EIO);
    }
    return ceesafe_io_ok((int64_t)n);
#else
    if (offset > (uint64_t)INT64_MAX) return ceesafe_io_fail(EINVAL);
    ssize_t n;
    do {
        n = pread(fd, buffer, chunk, (off_t)offset);
    } while (n < 0 && errno == EINTR);
    return n < 0 ? ceesafe_io_errno() : ceesafe_io_ok((int64_t)n);
#endif
}

/* Writes all `length` bytes at `offset`, not moving the file position, or fails. */
cee_io_result ceesafe_fd_write_at(int32_t fd, const uint8_t *bytes, uint64_t length, uint64_t offset) {
    if (offset > (uint64_t)INT64_MAX || length > (uint64_t)INT64_MAX - offset) return ceesafe_io_fail(EINVAL);
    uint64_t done = 0;
#ifdef _WIN32
    int failure = 0;
    HANDLE h = cee_win_positional(fd, true, &failure);
    if (h == INVALID_HANDLE_VALUE) return ceesafe_io_fail(failure);
#endif
    while (done < length) {
        uint64_t rest = length - done;
        size_t chunk = rest > (1u << 30) ? (size_t)1u << 30 : (size_t)rest;
        uint64_t at = offset + done;
#ifdef _WIN32
        OVERLAPPED where = { 0 };
        where.Offset = (DWORD)at;
        where.OffsetHigh = (DWORD)(at >> 32);
        DWORD n = 0;
        BOOL ok = WriteFile(h, bytes + done, (DWORD)chunk, &n, &where);
        DWORD error = ok ? 0 : GetLastError();
        if (!ok) {
            (void)CloseHandle(h);
            return ceesafe_io_fail(error == ERROR_DISK_FULL || error == ERROR_HANDLE_DISK_FULL ? ENOSPC
                               : error == ERROR_ACCESS_DENIED                              ? EACCES
                                                                                           : EIO);
        }
#else
        ssize_t n = pwrite(fd, bytes + done, chunk, (off_t)at);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return ceesafe_io_errno();
#endif
        if (n == 0) {
#ifdef _WIN32
            (void)CloseHandle(h);
#endif
            return ceesafe_io_fail(EIO);
        }
        done += (uint64_t)n;
    }
#ifdef _WIN32
    (void)CloseHandle(h);
#endif
    return ceesafe_io_ok(0);
}

/* `all` 0: the data and the metadata needed to read it back (fdatasync); 1: all metadata too (fsync); 2: the data,
   ordered against a power loss (ADR 0323: syncDataOrdered). Apple systems use F_FULLFSYNC for 0 and 1, because their
   fsync does not flush the drive's cache, and F_BARRIERFSYNC for 2 (fsync and a barrier: no later write reaches the
   medium before these), each falling back (F_FULLFSYNC, then fsync) only where the file system refuses it; elsewhere
   2 is 0. After a failure the file's durable contents are unknown (type-system.md §26.3). */
cee_io_result ceesafe_fd_sync(int32_t fd, uint32_t all) {
#ifdef _WIN32
    (void)all;
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) return ceesafe_io_fail(EBADF);
    return FlushFileBuffers(h) ? ceesafe_io_ok(0) : ceesafe_io_fail(EIO);
#elif defined(__APPLE__)
#ifdef F_BARRIERFSYNC
    if (all == 2u) {
        if (fcntl(fd, F_BARRIERFSYNC) == 0) return ceesafe_io_ok(0);
        if (errno != ENOTSUP && errno != EINVAL) return ceesafe_io_errno();
    }
#endif
    if (fcntl(fd, F_FULLFSYNC) == 0) return ceesafe_io_ok(0);
    if (errno != ENOTSUP && errno != EINVAL) return ceesafe_io_errno();
    int r;
    do {
        r = fsync(fd);
    } while (r < 0 && errno == EINTR);
    return r < 0 ? ceesafe_io_errno() : ceesafe_io_ok(0);
#else
    int r;
    do {
#if defined(__linux__)
        r = all == 1u ? fsync(fd) : fdatasync(fd);
#else
        (void)all;
        r = fsync(fd);
#endif
    } while (r < 0 && errno == EINTR);
    return r < 0 ? ceesafe_io_errno() : ceesafe_io_ok(0);
#endif
}

/* The file's size in bytes. */
cee_io_result ceesafe_fd_length(int32_t fd) {
#ifdef _WIN32
    struct _stat64 st;
    if (_fstat64(fd, &st) != 0) return ceesafe_io_errno();
#else
    struct stat st;
    if (fstat(fd, &st) != 0) return ceesafe_io_errno();
#endif
    return ceesafe_io_ok((int64_t)st.st_size);
}

/* Shrinks the file to `length` bytes, or extends it with zeros. */
cee_io_result ceesafe_fd_set_length(int32_t fd, uint64_t length) {
    if (length > (uint64_t)INT64_MAX) return ceesafe_io_fail(EINVAL);
#ifdef _WIN32
    errno_t r = _chsize_s(fd, (long long)length);
    return r != 0 ? ceesafe_io_fail(r) : ceesafe_io_ok(0);
#else
    int r;
    do {
        r = ftruncate(fd, (off_t)length);
    } while (r < 0 && errno == EINTR);
    return r < 0 ? ceesafe_io_errno() : ceesafe_io_ok(0);
#endif
}

#if defined(_WIN32)
#include <winioctl.h> /* FSCTL_SET_SPARSE, FSCTL_SET_ZERO_DATA (ADR 0313) */
#elif defined(__APPLE__)
#include <sys/mount.h> /* fstatfs: the file system's block size, for F_PUNCHHOLE (ADR 0313) */
#elif defined(__linux__) && defined(__has_include)
#if __has_include(<linux/falloc.h>)
#include <linux/falloc.h> /* FALLOC_FL_PUNCH_HOLE (ADR 0313) */
#endif
#endif
/* ---- Giving a file's blocks back (ADR 0313) ------------------------------------------------------------------------
 * `f.punchHole(offset, length)`: the range reads as zeros afterwards, the file's length unchanged (a range past the
 * end is cut there), its whole blocks freed where the system can (macOS F_PUNCHHOLE on whole blocks of the file
 * system, Linux fallocate PUNCH_HOLE, FreeBSD fspacectl, Windows FSCTL_SET_ZERO_DATA on a sparse file); the edges,
 * and the whole range where no call frees it, written as zeros. */
static cee_io_result cee_write_zeros(int32_t fd, uint64_t offset, uint64_t length) {
    /* Not const: a const array is stored in the binary, 64 KiB in every program; this one is only memory. */
    static uint8_t zeros[65536];
    while (length > 0) {
        uint64_t n = length < sizeof zeros ? length : (uint64_t)sizeof zeros;
        cee_io_result r = ceesafe_fd_write_at(fd, zeros, n, offset);
        if (r.error != 0) return r;
        offset += n;
        length -= n;
    }
    return ceesafe_io_ok(0);
}

cee_io_result ceesafe_fd_punch_hole(int32_t fd, uint64_t offset, uint64_t length) {
    if (length == 0) return ceesafe_io_ok(0);
    if (offset > (uint64_t)INT64_MAX || length > (uint64_t)INT64_MAX - offset) return ceesafe_io_fail(EINVAL);
    uint64_t size;
#ifdef _WIN32
    LARGE_INTEGER whole;
    HANDLE handle = (HANDLE)_get_osfhandle(fd);
    if (handle == INVALID_HANDLE_VALUE || !GetFileSizeEx(handle, &whole)) return ceesafe_io_fail(EBADF);
    size = (uint64_t)whole.QuadPart;
#else
    struct stat st;
    if (fstat(fd, &st) != 0) return ceesafe_io_errno();
    size = (uint64_t)st.st_size;
#endif
    if (offset >= size) return ceesafe_io_ok(0);
    if (length > size - offset) length = size - offset;
#if defined(__APPLE__) && defined(F_PUNCHHOLE)
    struct statfs fs;
    uint64_t block = fstatfs(fd, &fs) == 0 && fs.f_bsize > 0 ? (uint64_t)fs.f_bsize : 4096u;
    uint64_t start = (offset + block - 1) / block * block;
    uint64_t end = (offset + length) / block * block;
    if (end > start) {
        fpunchhole_t hole;
        memset(&hole, 0, sizeof hole);
        hole.fp_offset = (off_t)start;
        hole.fp_length = (off_t)(end - start);
        int r;
        do {
            r = fcntl(fd, F_PUNCHHOLE, &hole);
        } while (r < 0 && errno == EINTR);
        if (r == 0) {
            cee_io_result head = cee_write_zeros(fd, offset, start - offset);
            if (head.error != 0) return head;
            return cee_write_zeros(fd, end, offset + length - end);
        }
        if (errno != ENOTSUP && errno != EINVAL && errno != EOPNOTSUPP) return ceesafe_io_errno();
    }
    return cee_write_zeros(fd, offset, length);
#elif defined(__linux__) && defined(FALLOC_FL_PUNCH_HOLE)
    int r;
    do {
        r = fallocate(fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, (off_t)offset, (off_t)length);
    } while (r < 0 && errno == EINTR);
    if (r == 0) return ceesafe_io_ok(0);
    if (errno != EOPNOTSUPP && errno != ENOSYS) return ceesafe_io_errno();
    return cee_write_zeros(fd, offset, length);
#elif defined(__FreeBSD__) && defined(SPACECTL_DEALLOC)
    struct spacectl_range range = { (off_t)offset, (off_t)length };
    int r;
    do {
        r = fspacectl(fd, SPACECTL_DEALLOC, &range, 0, &range);
    } while (r < 0 && errno == EINTR);
    if (r == 0) return ceesafe_io_ok(0);
    if (errno != EOPNOTSUPP && errno != ENOSYS && errno != EINVAL) return ceesafe_io_errno();
    return cee_write_zeros(fd, offset, length);
#elif defined(_WIN32)
    DWORD bytes = 0;
    (void)DeviceIoControl(handle, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &bytes, NULL);
    FILE_ZERO_DATA_INFORMATION zero;
    zero.FileOffset.QuadPart = (LONGLONG)offset;
    zero.BeyondFinalZero.QuadPart = (LONGLONG)(offset + length);
    if (DeviceIoControl(handle, FSCTL_SET_ZERO_DATA, &zero, sizeof zero, NULL, 0, &bytes, NULL)) {
        return ceesafe_io_ok(0);
    }
    return cee_write_zeros(fd, offset, length);
#else
    return cee_write_zeros(fd, offset, length);
#endif
}

/* ---- Listeners that can be shut down (ADR 0126; type-system.md §26.4) --------------------
 * `listener.shutdown()` makes the `accept` another thread waits in, and every later one, return ECONNABORTED. Closing
 * the socket under a waiting thread would not do: its number may name another file by the time that thread uses it.
 * So a blocking listener never waits in accept(2). Its socket does not block, and `accept` waits for it and for the
 * listener's wake together: a pipe (POSIX: poll) or an event (Windows: WSAEventSelect and WaitForMultipleObjects).
 * `shutdown` writes the pipe, or sets the event, and nothing ever empties it. The wakes are kept here by descriptor,
 * from ceesafe_tcp_listen until ceesafe_fd_drop, which safe code reaches only when no thread borrows the listener.
 * CosmoOS has neither poll nor a descriptor that does not block: its listeners wait in accept as before, and
 * `shutdown` is EOPNOTSUPP there. */
#if defined(CEE_COSMOOS) || defined(COSMO_AF_INET)
#define CEE_NO_LISTENER_SHUTDOWN 1
#endif

#if !defined(CEE_NO_LISTENER_SHUTDOWN)
#ifdef _WIN32
typedef HANDLE cee_wake;
#else
#include <poll.h>
typedef int cee_wake;

static bool cee_listener_would_block(int error) {
#if defined(EWOULDBLOCK) && EWOULDBLOCK != EAGAIN
    if (error == EWOULDBLOCK) return true;
#endif
    return error == EAGAIN;
}
#endif

typedef struct {
    int32_t fd;
    cee_wake shut;  /* POSIX: the pipe's reading end. Windows: a manual-reset event, set by shutdown */
    cee_wake other; /* POSIX: the pipe's writing end. Windows: the event the socket signals for FD_ACCEPT */
} cee_listener;

static cee_listener *cee_listeners;
static uint32_t cee_listener_count; /* read with ceesafe_atomic_*, changed under the lock */
static uint32_t cee_listener_capacity;
static uint32_t cee_listener_lock; /* a spin lock (ceesafe_atomic_*): its sections are a short walk, no system call */

static void cee_listener_enter(void) {
    while (ceesafe_atomic_cas_u32(&cee_listener_lock, 0u, 1u) != 0u) {
    }
}

static void cee_listener_leave(void) { ceesafe_atomic_store_u32(&cee_listener_lock, 0u); }

/* Records `fd`'s wakes; false if the table could not grow. */
static bool cee_listener_add(int32_t fd, cee_wake shut, cee_wake other) {
    bool added = false;
    cee_listener_enter();
    if (cee_listener_count == cee_listener_capacity) {
        uint32_t capacity = cee_listener_capacity == 0u ? 4u : cee_listener_capacity * 2u;
        cee_listener *grown = (cee_listener *)ceesafe_platform_realloc(cee_listeners, (size_t)capacity * sizeof *grown);
        if (grown != NULL) {
            cee_listeners = grown;
            cee_listener_capacity = capacity;
        }
    }
    if (cee_listener_count < cee_listener_capacity) {
        cee_listeners[cee_listener_count] = (cee_listener){fd, shut, other};
        ceesafe_atomic_store_u32(&cee_listener_count, cee_listener_count + 1u);
        added = true;
    }
    cee_listener_leave();
    return added;
}

/* The wakes of `fd`, taken out of the table if `remove`; false if it has none. */
static bool cee_listener_find(int32_t fd, bool remove, cee_listener *out) {
    bool found = false;
    if (ceesafe_atomic_load_u32(&cee_listener_count) == 0u) return false;
    cee_listener_enter();
    for (uint32_t k = 0; k < cee_listener_count && !found; k++) {
        if (cee_listeners[k].fd == fd) {
            *out = cee_listeners[k];
            found = true;
            if (remove) {
                cee_listeners[k] = cee_listeners[cee_listener_count - 1u];
                ceesafe_atomic_store_u32(&cee_listener_count, cee_listener_count - 1u);
            }
        }
    }
    cee_listener_leave();
    return found;
}

static void cee_listener_close(const cee_listener *l) {
#ifdef _WIN32
    (void)CloseHandle(l->shut);
    (void)WSACloseEvent(l->other);
#else
    (void)ceesafe_fd_close(l->shut);
    (void)ceesafe_fd_close(l->other);
#endif
}

/* Forgets `fd`'s wakes, before it is closed and its number may be given out again. */
static void cee_listener_forget(int32_t fd) {
    cee_listener l = {0};
    if (cee_listener_find(fd, true, &l)) cee_listener_close(&l);
}
#endif /* !CEE_NO_LISTENER_SHUTDOWN */

static void cee_lock_rules_forget(int32_t fd); /* ADR 0256 */

void ceesafe_fd_drop(int32_t *fd) {
    if (*fd >= 0) cee_lock_rules_forget(*fd);
#if !defined(CEE_NO_LISTENER_SHUTDOWN)
    if (*fd >= 0) cee_listener_forget(*fd);
#endif
#ifdef _WIN32
    if (*fd >= CEE_SOCKET_BASE) cee_socket_close(*fd);
    else if (*fd >= 0) (void)_close(*fd);
#else
    if (*fd >= 0) (void)ceesafe_fd_close(*fd);
#endif
}

/* ---- TCP over IPv4 ---------------------------------------------------------------------- */

/* Dotted IPv4 text ("127.0.0.1") to its four bytes; false if malformed. */
static bool ceesafe_ipv4(cee_str text, uint8_t out[4]) {
    uint64_t i = 0;
    for (int part = 0; part < 4; part++) {
        if (part > 0) {
            if (i >= text.len || text.ptr[i] != '.') return false;
            i++;
        }
        uint32_t value = 0;
        uint64_t digits = 0;
        while (i < text.len && text.ptr[i] >= '0' && text.ptr[i] <= '9' && digits < 3) {
            value = value * 10u + (uint32_t)(text.ptr[i] - '0');
            i++;
            digits++;
        }
        if (digits == 0 || value > 255u) return false;
        out[part] = (uint8_t)value;
    }
    return i == text.len;
}

bool ceesafe_ipv4_address(cee_str text, uint8_t out[4]) { return ceesafe_ipv4(text, out); }

/* ---- Socket addresses (ADR 0044): IPv4 and IPv6 endpoints, in one form for every platform ------------------- */

static int cee_hex_value(uint8_t c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* IPv6 text (RFC 4291 §2.2: eight groups of up to four hex digits, at most one "::", an embedded dotted IPv4 last)
   to its sixteen bytes; false if malformed. No zone: lib/std's SocketAddress.parse reads those. */
static bool cee_ipv6(cee_str text, uint8_t out[16]) {
    uint16_t groups[8];
    int count = 0;
    int gap = -1; /* the group index "::" stands before */
    cee_usize i = 0;
    if (text.len >= 2u && text.ptr[0] == ':' && text.ptr[1] == ':') {
        gap = 0;
        i = 2;
    } else if (text.len == 0u || text.ptr[0] == ':') {
        return false;
    }
    while (i < text.len) {
        cee_usize start = i;
        uint32_t value = 0;
        int digits = 0;
        while (i < text.len && cee_hex_value(text.ptr[i]) >= 0 && digits < 5) {
            value = value * 16u + (uint32_t)cee_hex_value(text.ptr[i]);
            i++;
            digits++;
        }
        if (i < text.len && text.ptr[i] == '.') {
            /* The last 32 bits as dotted IPv4. */
            uint8_t v4[4];
            cee_str rest = {text.ptr + start, text.len - start};
            if (count > 6 || !ceesafe_ipv4(rest, v4)) return false;
            groups[count++] = (uint16_t)((v4[0] << 8) | v4[1]);
            groups[count++] = (uint16_t)((v4[2] << 8) | v4[3]);
            i = text.len;
            break;
        }
        if (digits == 0 || digits > 4 || count == 8) return false;
        groups[count++] = (uint16_t)value;
        if (i == text.len) break;
        if (text.ptr[i] != ':') return false;
        i++;
        if (i < text.len && text.ptr[i] == ':') {
            if (gap >= 0) return false;
            gap = count;
            i++;
        } else if (i == text.len) {
            return false; /* a single trailing colon */
        }
    }
    if (gap < 0 ? count != 8 : count > 7) return false;
    int at = 0;
    for (int k = 0; k < 8; k++) {
        uint16_t g = 0;
        if (gap < 0 || k < gap) {
            g = groups[at++];
        } else if (k >= gap + (8 - count)) {
            g = groups[at++];
        }
        out[2 * k] = (uint8_t)(g >> 8);
        out[2 * k + 1] = (uint8_t)g;
    }
    return true;
}

bool ceesafe_endpoint_make(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope, ceesafe_endpoint *out) {
    ceesafe_mem_set(out, 0, sizeof *out);
    if (family != 4u && family != 6u) return false;
    out->family = family;
    out->port = port;
    out->scope = family == 6u ? scope : 0u;
    for (uint32_t k = 0; k < (family == 6u ? 16u : 4u); k++) out->bytes[k] = bytes[k];
    return true;
}

bool ceesafe_endpoint_parse(cee_str text, uint16_t port, ceesafe_endpoint *out) {
    ceesafe_mem_set(out, 0, sizeof *out);
    out->port = port;
    if (ceesafe_ipv4(text, out->bytes)) {
        out->family = 4u;
        return true;
    }
    if (cee_ipv6(text, out->bytes)) {
        out->family = 6u;
        return true;
    }
    return false;
}

#ifdef _WIN32
/* ---- Windows: Winsock 2 behind a table of ids (L1 A4a; ceesafe/rt.h's CEE_SOCKET_BASE). The table holds the SOCKET
 * of each id that is open, INVALID_SOCKET in a free slot; a slim reader-writer lock guards it, since any thread may
 * open or close a socket. It comes from the platform's heap: the runtime's own bookkeeping, as the executor's. ---- */

static SRWLOCK cee_socket_lock = SRWLOCK_INIT;
static SOCKET *cee_sockets;
static HANDLE *cee_socket_events; /* by slot: the event the socket signals (ceesafe_socket_select), or NULL */
static HANDLE *cee_socket_ports;  /* by slot: the completion port it is tied to (ceesafe_socket_associate), or NULL */
/* by slot: how many times its id was closed, which a closer reads when it is made and an owner checks before it closes
   a crashed unit's id (ADR 0289): an id closed since, and maybe another socket's now, is left alone. */
static uint32_t *cee_socket_closes;
static int32_t cee_socket_add(SOCKET s);
static uint32_t cee_socket_count;
static uint32_t cee_socket_capacity;
static INIT_ONCE cee_wsa_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK cee_wsa_start(PINIT_ONCE once, PVOID parameter, PVOID *context) {
    WSADATA data;
    (void)once; (void)parameter; (void)context;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

static bool cee_wsa_ready(void) { return InitOnceExecuteOnce(&cee_wsa_once, cee_wsa_start, NULL, NULL) != 0; }

/* Winsock started once for the process, for ceesafe_rt_async.c's resolver (ADR 0048). */
bool ceesafe_winsock_ready(void) { return cee_wsa_ready(); }

/* A Winsock error as the C runtime's errno, so ceesafe_io_kind and messages read it as on POSIX. */
static int32_t cee_wsa_errno(int error) {
    switch (error) {
    case WSAEWOULDBLOCK: return EWOULDBLOCK;
    case WSAEINPROGRESS: return EINPROGRESS;
    case WSAEALREADY: return EALREADY;
    case WSAECONNREFUSED: return ECONNREFUSED;
    case WSAEADDRINUSE: return EADDRINUSE;
    case WSAEADDRNOTAVAIL: return EADDRNOTAVAIL;
    case WSAECONNRESET: return ECONNRESET;
    case WSAECONNABORTED: return ECONNABORTED;
    case WSAENOTCONN: return ENOTCONN;
    case WSAEISCONN: return EISCONN;
    case WSAESHUTDOWN: return EPIPE;
    case WSAETIMEDOUT: return ETIMEDOUT;
    case WSAENETUNREACH: return ENETUNREACH;
    case WSAEHOSTUNREACH: return EHOSTUNREACH;
    case WSAEOPNOTSUPP: return EOPNOTSUPP;
    case WSAENOPROTOOPT: return ENOPROTOOPT;
    case WSAEAFNOSUPPORT: return EAFNOSUPPORT;
    case WSAEPROTONOSUPPORT: return EPROTONOSUPPORT;
    case WSAEACCES: return EACCES;
    case WSAEINVAL: case WSAEFAULT: case WSAEMSGSIZE: return EINVAL;
    case WSAENOTSOCK: return ENOTSOCK;
    case WSAEMFILE: return EMFILE;
    case WSAENOBUFS: case WSA_NOT_ENOUGH_MEMORY: return ENOMEM;
    case WSAEINTR: return EINTR;
    default: return EIO;
    }
}

static cee_io_result cee_wsa_fail(void) { return ceesafe_io_fail(cee_wsa_errno(WSAGetLastError())); }

uintptr_t ceesafe_socket_handle(int32_t id) {
    SOCKET s = INVALID_SOCKET;
    AcquireSRWLockShared(&cee_socket_lock);
    if (id >= CEE_SOCKET_BASE && (uint32_t)(id - CEE_SOCKET_BASE) < cee_socket_count) {
        s = cee_sockets[id - CEE_SOCKET_BASE];
    }
    ReleaseSRWLockShared(&cee_socket_lock);
    return (uintptr_t)s;
}

void ceesafe_socket_select(int32_t id, void *event) {
    AcquireSRWLockExclusive(&cee_socket_lock);
    if (id >= CEE_SOCKET_BASE && (uint32_t)(id - CEE_SOCKET_BASE) < cee_socket_count) {
        uint32_t k = (uint32_t)(id - CEE_SOCKET_BASE);
        if (cee_sockets[k] != INVALID_SOCKET && cee_socket_events[k] != (HANDLE)event &&
            WSAEventSelect(cee_sockets[k], (HANDLE)event, FD_READ | FD_WRITE | FD_ACCEPT | FD_CONNECT | FD_CLOSE) == 0) {
            cee_socket_events[k] = (HANDLE)event;
        }
    }
    ReleaseSRWLockExclusive(&cee_socket_lock);
}

int32_t ceesafe_socket_associate(int32_t id, void *port) {
    int32_t status = -1;
    AcquireSRWLockExclusive(&cee_socket_lock);
    if (id >= CEE_SOCKET_BASE && (uint32_t)(id - CEE_SOCKET_BASE) < cee_socket_count) {
        uint32_t k = (uint32_t)(id - CEE_SOCKET_BASE);
        if (cee_sockets[k] == INVALID_SOCKET) {
            status = -1;
        } else if (cee_socket_ports[k] == (HANDLE)port) {
            status = 1;
        } else if (cee_socket_ports[k] != NULL) {
            status = 0; /* tied to another thread's port for life */
        } else if (CreateIoCompletionPort((HANDLE)cee_sockets[k], (HANDLE)port, 0, 0) != NULL) {
            cee_socket_ports[k] = (HANDLE)port;
            status = 1;
        }
    }
    ReleaseSRWLockExclusive(&cee_socket_lock);
    return status;
}

int32_t ceesafe_socket_adopt(uintptr_t s, void *port) {
    int32_t id = cee_socket_add((SOCKET)s);
    if (id >= 0 && port != NULL) {
        AcquireSRWLockExclusive(&cee_socket_lock);
        cee_socket_ports[id - CEE_SOCKET_BASE] = (HANDLE)port; /* tied already (ConnectEx's socket): never again */
        ReleaseSRWLockExclusive(&cee_socket_lock);
    }
    return id;
}

int32_t ceesafe_socket_errno(int error) { return cee_wsa_errno(error); }

void ceesafe_socket_unselect(void *event) {
    AcquireSRWLockExclusive(&cee_socket_lock);
    for (uint32_t k = 0; k < cee_socket_count; k++) {
        if (cee_sockets[k] != INVALID_SOCKET && cee_socket_events[k] == (HANDLE)event) {
            (void)WSAEventSelect(cee_sockets[k], NULL, 0); /* the socket stays nonblocking */
            cee_socket_events[k] = NULL;
        }
    }
    ReleaseSRWLockExclusive(&cee_socket_lock);
}

/* An id for `s`, or -1 if the table cannot grow (then `s` is closed). */
static int32_t cee_socket_add(SOCKET s) {
    int32_t id = -1;
    /* Winsock makes sockets inheritable: not a child's unless it is handed over (ADR 0173 §3.2). */
    (void)SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
    AcquireSRWLockExclusive(&cee_socket_lock);
    for (uint32_t k = 0; k < cee_socket_count && id < 0; k++) {
        if (cee_sockets[k] == INVALID_SOCKET) {
            cee_sockets[k] = s;
            cee_socket_events[k] = NULL;
            cee_socket_ports[k] = NULL;
            id = CEE_SOCKET_BASE + (int32_t)k;
        }
    }
    if (id < 0 && cee_socket_count < (uint32_t)(INT32_MAX - CEE_SOCKET_BASE)) {
        if (cee_socket_count == cee_socket_capacity) {
            uint32_t capacity = cee_socket_capacity == 0u ? 16u : cee_socket_capacity * 2u;
            SOCKET *grown = (SOCKET *)ceesafe_platform_realloc(cee_sockets, (size_t)capacity * sizeof *grown);
            if (grown != NULL) {
                cee_sockets = grown;
                HANDLE *events = (HANDLE *)ceesafe_platform_realloc(cee_socket_events, (size_t)capacity * sizeof *events);
                if (events != NULL) {
                    cee_socket_events = events;
                    HANDLE *ports = (HANDLE *)ceesafe_platform_realloc(cee_socket_ports, (size_t)capacity * sizeof *ports);
                    if (ports != NULL) {
                        cee_socket_ports = ports;
                        uint32_t *closes =
                            (uint32_t *)ceesafe_platform_realloc(cee_socket_closes, (size_t)capacity * sizeof *closes);
                        if (closes != NULL) {
                            cee_socket_closes = closes;
                            cee_socket_capacity = capacity;
                        }
                    }
                }
            }
        }
        if (cee_socket_count < cee_socket_capacity) {
            cee_sockets[cee_socket_count] = s;
            cee_socket_events[cee_socket_count] = NULL;
            cee_socket_ports[cee_socket_count] = NULL;
            cee_socket_closes[cee_socket_count] = 0u;
            id = CEE_SOCKET_BASE + (int32_t)cee_socket_count;
            cee_socket_count += 1u;
        }
    }
    ReleaseSRWLockExclusive(&cee_socket_lock);
    if (id < 0) {
        (void)closesocket(s);
    }
    return id;
}

static void cee_socket_close(int32_t id) {
    SOCKET s = INVALID_SOCKET;
    AcquireSRWLockExclusive(&cee_socket_lock);
    if (id >= CEE_SOCKET_BASE && (uint32_t)(id - CEE_SOCKET_BASE) < cee_socket_count) {
        s = cee_sockets[id - CEE_SOCKET_BASE];
        cee_sockets[id - CEE_SOCKET_BASE] = INVALID_SOCKET;
        cee_socket_events[id - CEE_SOCKET_BASE] = NULL;
        cee_socket_ports[id - CEE_SOCKET_BASE] = NULL;
        if (s != INVALID_SOCKET) {
            cee_socket_closes[id - CEE_SOCKET_BASE] += 1u;
        }
    }
    ReleaseSRWLockExclusive(&cee_socket_lock);
    if (s != INVALID_SOCKET) {
        (void)closesocket(s);
    }
}

/* ADR 0289: how many times the id `id` has been closed (0 for an id the table never had). */
uint32_t ceesafe_socket_closes(int32_t id) {
    uint32_t n = 0u;
    AcquireSRWLockShared(&cee_socket_lock);
    if (id >= CEE_SOCKET_BASE && (uint32_t)(id - CEE_SOCKET_BASE) < cee_socket_count) {
        n = cee_socket_closes[id - CEE_SOCKET_BASE];
    }
    ReleaseSRWLockShared(&cee_socket_lock);
    return n;
}

/* ADR 0289: closes the id `id` if it is open and has not been closed since its count was `closes`: 1 if it closed
   it, 0 if it left it (closed since, and maybe another socket's now). */
int64_t ceesafe_socket_close_unmoved(int32_t id, uint32_t closes) {
    SOCKET s = INVALID_SOCKET;
    AcquireSRWLockExclusive(&cee_socket_lock);
    if (id >= CEE_SOCKET_BASE && (uint32_t)(id - CEE_SOCKET_BASE) < cee_socket_count) {
        uint32_t k = (uint32_t)(id - CEE_SOCKET_BASE);
        if (cee_sockets[k] != INVALID_SOCKET && cee_socket_closes[k] == closes) {
            s = cee_sockets[k];
            cee_sockets[k] = INVALID_SOCKET;
            cee_socket_events[k] = NULL;
            cee_socket_ports[k] = NULL;
            cee_socket_closes[k] += 1u;
        }
    }
    ReleaseSRWLockExclusive(&cee_socket_lock);
    if (s == INVALID_SOCKET) {
        return 0;
    }
    (void)closesocket(s);
    return 1;
}

static cee_io_result cee_socket_read(int32_t id, uint8_t *buffer, size_t chunk) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(id);
    if (s == INVALID_SOCKET) return ceesafe_io_fail(EBADF);
    int n = recv(s, (char *)buffer, (int)chunk, 0);
    return n == SOCKET_ERROR ? cee_wsa_fail() : ceesafe_io_ok(n);
}

static cee_io_result cee_socket_write(int32_t id, const uint8_t *bytes, uint64_t length) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(id);
    if (s == INVALID_SOCKET) return ceesafe_io_fail(EBADF);
    uint64_t done = 0;
    while (done < length) {
        uint64_t rest = length - done;
        int chunk = rest > (1u << 30) ? 1 << 30 : (int)rest;
        int n = send(s, (const char *)(bytes + done), chunk, 0);
        if (n == SOCKET_ERROR) return cee_wsa_fail();
        if (n == 0) return ceesafe_io_fail(EIO);
        done += (uint64_t)n;
    }
    return ceesafe_io_ok(0);
}

typedef union {
    struct sockaddr sa;
    struct sockaddr_in v4;
    struct sockaddr_in6 v6;
} cee_sockaddr;

uint32_t ceesafe_endpoint_sockaddr(const ceesafe_endpoint *e, void *out, uint32_t room) {
    if (room < sizeof(cee_sockaddr)) return 0;
    cee_sockaddr *a = (cee_sockaddr *)out;
    ceesafe_mem_set(a, 0, sizeof *a);
    if (e->family == 4u) {
        a->v4.sin_family = AF_INET;
        a->v4.sin_port = htons(e->port);
        memcpy(&a->v4.sin_addr, e->bytes, 4);
        return (uint32_t)sizeof a->v4;
    }
    if (e->family == 6u) {
        a->v6.sin6_family = AF_INET6;
        a->v6.sin6_port = htons(e->port);
        a->v6.sin6_scope_id = e->scope;
        memcpy(&a->v6.sin6_addr, e->bytes, 16);
        return (uint32_t)sizeof a->v6;
    }
    return 0;
}

/* A sockaddr as an endpoint; an IPv4-mapped IPv6 address (::ffff:a.b.c.d) as IPv4 (ADR 0044 §3.2). */
static bool cee_endpoint_from(const cee_sockaddr *a, ceesafe_endpoint *e) {
    ceesafe_mem_set(e, 0, sizeof *e);
    if (a->sa.sa_family == AF_INET) {
        e->family = 4u;
        e->port = ntohs(a->v4.sin_port);
        memcpy(e->bytes, &a->v4.sin_addr, 4);
        return true;
    }
    if (a->sa.sa_family != AF_INET6) return false;
    const uint8_t *b = (const uint8_t *)&a->v6.sin6_addr;
    e->port = ntohs(a->v6.sin6_port);
    bool mapped = b[10] == 0xffu && b[11] == 0xffu;
    for (int k = 0; k < 10 && mapped; k++) mapped = b[k] == 0u;
    if (mapped) {
        e->family = 4u;
        memcpy(e->bytes, b + 12, 4);
        return true;
    }
    e->family = 6u;
    e->scope = (uint32_t)a->v6.sin6_scope_id;
    memcpy(e->bytes, b, 16);
    return true;
}

/* A new socket, bound and listening (with `backlog` and the CEE_LISTEN_* `flags`), or connected; nonblocking first
   if asked. Winsock's SO_REUSEADDR lets another socket take a bound port over, unlike POSIX's, so reuseAddress is
   not applied (ADR 0044 §3.2); SO_REUSEPORT does not exist: refused. */
static cee_io_result cee_socket_open(const ceesafe_endpoint *e, uint32_t backlog, uint32_t flags, bool listening,
                                     bool nonblocking) {
    cee_sockaddr a;
    int length = (int)ceesafe_endpoint_sockaddr(e, &a, (uint32_t)sizeof a);
    if (length == 0) return ceesafe_io_fail(EAFNOSUPPORT);
    if (listening && (flags & CEE_LISTEN_REUSE_PORT) != 0u) return ceesafe_io_fail(EOPNOTSUPP);
    if (!cee_wsa_ready()) return ceesafe_io_fail(ENOSYS);
    SOCKET s = socket(e->family == 6u ? AF_INET6 : AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return cee_wsa_fail();
    u_long on = 1;
    /* FIONBIO is an unsigned long expression and ioctlsocket takes a long: the cast keeps -Wsign-conversion quiet
       (CeeSafe.Web T3); the value is the SDK's own. */
    if (nonblocking && ioctlsocket(s, (long)FIONBIO, &on) != 0) {
        cee_io_result failed = cee_wsa_fail();
        (void)closesocket(s);
        return failed;
    }
    if (listening && e->family == 6u) {
        DWORD only = (flags & CEE_LISTEN_V6_ONLY) != 0u ? 1u : 0u;
        if (setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&only, (int)sizeof only) != 0) {
            cee_io_result failed = cee_wsa_fail();
            (void)closesocket(s);
            return failed;
        }
    }
    int status = listening ? bind(s, &a.sa, length) : connect(s, &a.sa, length);
    if (status == 0 && listening) status = listen(s, backlog == 0u || backlog > (uint32_t)INT32_MAX ? SOMAXCONN : (int)backlog);
    if (status != 0 && !(nonblocking && !listening && WSAGetLastError() == WSAEWOULDBLOCK)) {
        cee_io_result failed = cee_wsa_fail();
        (void)closesocket(s);
        return failed;
    }
    int32_t id = cee_socket_add(s);
    return id < 0 ? ceesafe_io_fail(ENOMEM) : ceesafe_io_ok(id);
}

static cee_io_result cee_socket_open_text(cee_str address, uint16_t port, bool listening, bool nonblocking) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_parse(address, port, &e)) return ceesafe_io_fail(EINVAL);
    return cee_socket_open(&e, 0u, CEE_LISTEN_REUSE_ADDRESS, listening, nonblocking);
}

/* A blocking listener (ADR 0126): its socket signals an event for FD_ACCEPT, which also makes it nonblocking, and
   `accept` waits for that event and the listener's shutdown event together. */
cee_io_result ceesafe_tcp_listen(cee_str address, uint16_t port) {
    cee_io_result made = cee_socket_open_text(address, port, true, false);
    if (made.error != 0) return made;
    int32_t id = (int32_t)made.value;
    SOCKET s = (SOCKET)ceesafe_socket_handle(id);
    HANDLE shut = CreateEventW(NULL, TRUE, FALSE, NULL);
    WSAEVENT ready = WSACreateEvent();
    int32_t failure = 0;
    if (shut == NULL || ready == WSA_INVALID_EVENT) {
        failure = ENOMEM;
    } else if (WSAEventSelect(s, ready, FD_ACCEPT) != 0) {
        failure = cee_wsa_errno(WSAGetLastError());
    } else if (!cee_listener_add(id, shut, ready)) {
        failure = ENOMEM;
    }
    if (failure != 0) {
        if (shut != NULL) (void)CloseHandle(shut);
        if (ready != WSA_INVALID_EVENT) (void)WSACloseEvent(ready);
        cee_socket_close(id);
        return ceesafe_io_fail(failure);
    }
    return made;
}

/* `listener.shutdown()` (ADR 0126): sets the listener's shutdown event, for good. */
cee_io_result ceesafe_tcp_listener_shutdown(int32_t fd) {
    cee_listener l = {0};
    if (!cee_listener_find(fd, false, &l)) return ceesafe_io_fail(EBADF);
    return SetEvent(l.shut) ? ceesafe_io_ok(0) : ceesafe_io_fail(EIO);
}

cee_io_result ceesafe_tcp_port(int32_t fd) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return ceesafe_io_fail(EBADF);
    cee_sockaddr a;
    int length = (int)sizeof a;
    ceesafe_endpoint e;
    if (getsockname(s, &a.sa, &length) != 0) return cee_wsa_fail();
    return cee_endpoint_from(&a, &e) ? ceesafe_io_ok(e.port) : ceesafe_io_fail(EAFNOSUPPORT);
}

static cee_io_result cee_socket_accept(int32_t fd, bool nonblocking) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return ceesafe_io_fail(EBADF);
    /* A blocking listener (ADR 0126) waits for a connection and for its shutdown together. The event is reset before
       each try, so a connection that comes after a try found none sets it again; one that was reset before it was
       accepted (WSAECONNRESET) is passed over, so ECONNABORTED means the shutdown alone. */
    cee_listener l = {0};
    bool watched = !nonblocking && cee_listener_find(fd, false, &l);
    SOCKET peer = INVALID_SOCKET;
    for (;;) {
        if (watched) {
            if (WaitForSingleObject(l.shut, 0) == WAIT_OBJECT_0) return ceesafe_io_fail(ECONNABORTED);
            (void)WSAResetEvent(l.other);
        }
        peer = accept(s, NULL, NULL);
        if (peer != INVALID_SOCKET) break;
        int error = WSAGetLastError();
        if (!watched || (error != WSAEWOULDBLOCK && error != WSAECONNRESET)) return ceesafe_io_fail(cee_wsa_errno(error));
        if (error == WSAEWOULDBLOCK) {
            HANDLE both[2] = {l.shut, l.other};
            if (WaitForMultipleObjects(2, both, FALSE, INFINITE) == WAIT_FAILED) return ceesafe_io_fail(EIO);
        }
    }
    /* An accepted socket has the listener's properties, including WSAEventSelect's (which makes it nonblocking):
       undo them for a blocking stream. */
    (void)WSAEventSelect(peer, NULL, 0);
    u_long mode = nonblocking ? 1u : 0u;
    if (ioctlsocket(peer, (long)FIONBIO, &mode) != 0) {
        cee_io_result failed = cee_wsa_fail();
        (void)closesocket(peer);
        return failed;
    }
    int32_t id = cee_socket_add(peer);
    return id < 0 ? ceesafe_io_fail(ENOMEM) : ceesafe_io_ok(id);
}

cee_io_result ceesafe_tcp_accept(int32_t fd) { return cee_socket_accept(fd, false); }

cee_io_result ceesafe_tcp_connect(cee_str address, uint16_t port) { return cee_socket_open_text(address, port, false, false); }

/* ADR 0044's options: setsockopt, and WSAIoctl for the keep-alive's idle time. */
static int32_t cee_option_set(SOCKET s, uint32_t option, int64_t value) {
    switch (option) {
    case CEE_SOCKET_OPTION_NO_DELAY: {
        BOOL on = value != 0;
        return setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, (int)sizeof on) != 0 ? cee_wsa_errno(WSAGetLastError()) : 0;
    }
    case CEE_SOCKET_OPTION_KEEP_ALIVE: {
        if (value > (int64_t)(UINT32_MAX / 1000u)) return EINVAL;
        BOOL on = value >= 0;
        if (setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char *)&on, (int)sizeof on) != 0) return cee_wsa_errno(WSAGetLastError());
        if (value > 0) {
            struct tcp_keepalive k = {1u, (ULONG)value * 1000u, 1000u};
            DWORD returned = 0;
            if (WSAIoctl(s, SIO_KEEPALIVE_VALS, &k, sizeof k, NULL, 0, &returned, NULL, NULL) != 0) {
                return cee_wsa_errno(WSAGetLastError());
            }
        }
        return 0;
    }
    case CEE_SOCKET_OPTION_SEND_BUFFER:
    case CEE_SOCKET_OPTION_RECEIVE_BUFFER: {
        if (value < 0 || value > INT32_MAX) return EINVAL;
        int size = (int)value;
        int name = option == CEE_SOCKET_OPTION_SEND_BUFFER ? SO_SNDBUF : SO_RCVBUF;
        return setsockopt(s, SOL_SOCKET, name, (const char *)&size, (int)sizeof size) != 0 ? cee_wsa_errno(WSAGetLastError()) : 0;
    }
    case CEE_SOCKET_OPTION_LINGER: {
        if (value > 65535) return EINVAL; /* Winsock's l_linger is a u_short */
        struct linger l;
        l.l_onoff = value >= 0 ? 1 : 0;
        l.l_linger = (u_short)(value >= 0 ? value : 0);
        return setsockopt(s, SOL_SOCKET, SO_LINGER, (const char *)&l, (int)sizeof l) != 0 ? cee_wsa_errno(WSAGetLastError()) : 0;
    }
    default:
        return EINVAL;
    }
}

cee_io_result ceesafe_tcp_option(int32_t fd, uint32_t option, int64_t value) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return ceesafe_io_fail(EBADF);
    int32_t error = cee_option_set(s, option, value);
    return error != 0 ? ceesafe_io_fail(error) : ceesafe_io_ok(0);
}

cee_io_result ceesafe_tcp_shutdown_read(int32_t fd) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return ceesafe_io_fail(EBADF);
    return shutdown(s, SD_RECEIVE) != 0 ? cee_wsa_fail() : ceesafe_io_ok(0);
}

cee_io_result ceesafe_tcp_shutdown_write(int32_t fd) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return ceesafe_io_fail(EBADF);
    return shutdown(s, SD_SEND) != 0 ? cee_wsa_fail() : ceesafe_io_ok(0);
}
#else
#ifdef COSMO_AF_INET
/* CosmoOS's own address layout: host-order port, address bytes in network order (sys/socket.h), 16 of them for
   AF_INET6. It has no getpeername, so the peer's address is EOPNOTSUPP there, and its libc no setsockopt: the options
   go to SYS_setsockopt (ADR 0358), below. */
typedef union {
    struct sockaddr sa;
} cee_sockaddr;

uint32_t ceesafe_endpoint_sockaddr(const ceesafe_endpoint *e, void *out, uint32_t room) {
    if (room < sizeof(cee_sockaddr) || (e->family != 4u && e->family != 6u)) return 0;
    cee_sockaddr *a = (cee_sockaddr *)out;
    ceesafe_mem_set(a, 0, sizeof *a);
    a->sa.sa_family = e->family == 6u ? AF_INET6 : AF_INET;
    a->sa.sa_port = e->port;
    memcpy(a->sa.sa_addr, e->bytes, e->family == 6u ? 16u : 4u);
    return (uint32_t)sizeof a->sa;
}

static bool cee_endpoint_from(const cee_sockaddr *a, ceesafe_endpoint *e) {
    ceesafe_mem_set(e, 0, sizeof *e);
    if (a->sa.sa_family != AF_INET && a->sa.sa_family != AF_INET6) return false;
    e->family = a->sa.sa_family == AF_INET6 ? 6u : 4u;
    e->port = a->sa.sa_port;
    memcpy(e->bytes, a->sa.sa_addr, e->family == 6u ? 16u : 4u);
    return true;
}
#if defined(CEE_COSMOOS)
/* ADR 0358: CosmoOS's SYS_setsockopt, called directly (its libc has none), with Linux's levels and options, named here
   so that older CosmoOS headers build the runtime. ENOSYS from a kernel without it is EOPNOTSUPP, as before. */
#define CEE_COSMO_SETOPT 121 /* SYS_setsockopt */
#define CEE_COSMO_SOL_SOCKET 1
#define CEE_COSMO_SO_REUSEADDR 2
#define CEE_COSMO_SO_SNDBUF 7
#define CEE_COSMO_SO_RCVBUF 8
#define CEE_COSMO_SO_KEEPALIVE 9
#define CEE_COSMO_SO_LINGER 13
#define CEE_COSMO_IPPROTO_TCP 6
#define CEE_COSMO_TCP_NODELAY 1
#define CEE_COSMO_TCP_KEEPIDLE 4
#define CEE_COSMO_IPPROTO_IPV6 41
#define CEE_COSMO_IPV6_V6ONLY 26

static int cee_cosmo_setopt(int fd, int level, int opt, const void *value, size_t length) {
    long rc = cosmo_syscall5(CEE_COSMO_SETOPT, fd, level, opt, value, length);
    if (rc == -(long)ENOSYS) return EOPNOTSUPP;
    return rc < 0 ? (int)-rc : 0;
}

static int cee_cosmo_setint(int fd, int level, int opt, int value) {
    int32_t v = (int32_t)value;
    return cee_cosmo_setopt(fd, level, opt, &v, sizeof v);
}
#else
#define CEE_NO_SETSOCKOPT 1
#endif
#ifndef SOMAXCONN
#define SOMAXCONN 128
#endif
#else
typedef union {
    struct sockaddr sa;
    struct sockaddr_in v4;
    struct sockaddr_in6 v6;
} cee_sockaddr;

uint32_t ceesafe_endpoint_sockaddr(const ceesafe_endpoint *e, void *out, uint32_t room) {
    if (room < sizeof(cee_sockaddr)) return 0;
    cee_sockaddr *a = (cee_sockaddr *)out;
    ceesafe_mem_set(a, 0, sizeof *a);
    if (e->family == 4u) {
#ifdef __APPLE__
        a->v4.sin_len = (uint8_t)sizeof a->v4;
#endif
        a->v4.sin_family = AF_INET;
        a->v4.sin_port = htons(e->port);
        memcpy(&a->v4.sin_addr, e->bytes, 4);
        return (uint32_t)sizeof a->v4;
    }
    if (e->family == 6u) {
#ifdef __APPLE__
        a->v6.sin6_len = (uint8_t)sizeof a->v6;
#endif
        a->v6.sin6_family = AF_INET6;
        a->v6.sin6_port = htons(e->port);
        a->v6.sin6_scope_id = e->scope;
        memcpy(&a->v6.sin6_addr, e->bytes, 16);
        return (uint32_t)sizeof a->v6;
    }
    return 0;
}

/* A sockaddr as an endpoint; an IPv4-mapped IPv6 address (::ffff:a.b.c.d) as IPv4 (ADR 0044 §3.2). */
static bool cee_endpoint_from(const cee_sockaddr *a, ceesafe_endpoint *e) {
    ceesafe_mem_set(e, 0, sizeof *e);
    if (a->sa.sa_family == AF_INET) {
        e->family = 4u;
        e->port = ntohs(a->v4.sin_port);
        memcpy(e->bytes, &a->v4.sin_addr, 4);
        return true;
    }
    if (a->sa.sa_family != AF_INET6) return false;
    const uint8_t *b = (const uint8_t *)&a->v6.sin6_addr;
    e->port = ntohs(a->v6.sin6_port);
    bool mapped = b[10] == 0xffu && b[11] == 0xffu;
    for (int k = 0; k < 10 && mapped; k++) mapped = b[k] == 0u;
    if (mapped) {
        e->family = 4u;
        memcpy(e->bytes, b + 12, 4);
        return true;
    }
    e->family = 6u;
    e->scope = (uint32_t)a->v6.sin6_scope_id;
    memcpy(e->bytes, b, 16);
    return true;
}
#endif

/* A new TCP socket of the endpoint's family; on macOS, writes to a closed peer report EPIPE instead of raising
   SIGPIPE. */
int64_t ceesafe_tcp_socket_for(const ceesafe_endpoint *e) {
    int fd = socket(e->family == 6u ? AF_INET6 : AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -(int64_t)errno;
    cee_cloexec(fd);
#ifdef SO_NOSIGPIPE
    int one = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    return fd;
}

static bool cee_nonblocking(int fd);

/* A socket bound to `e` and listening (`backlog`, 0: SOMAXCONN; the CEE_LISTEN_* `flags`), nonblocking if asked: the
   descriptor, or a negated errno. V6 sockets always get IPV6_V6ONLY set explicitly, so a program behaves alike where
   the system's default differs (ADR 0044 §3.2). */
static int64_t cee_listen_endpoint(const ceesafe_endpoint *e, uint32_t backlog, uint32_t flags, bool nonblocking) {
    cee_sockaddr a;
    uint32_t length = ceesafe_endpoint_sockaddr(e, &a, (uint32_t)sizeof a);
    if (length == 0) return -(int64_t)EAFNOSUPPORT;
#if defined(CEE_NO_SETSOCKOPT) || defined(CEE_COSMO_SETOPT) || !defined(SO_REUSEPORT)
    if ((flags & CEE_LISTEN_REUSE_PORT) != 0u) return -(int64_t)EOPNOTSUPP; /* CosmoOS: none yet (ADR 0358 §2.2) */
#endif
#if defined(CEE_NO_SETSOCKOPT) || (!defined(IPV6_V6ONLY) && !defined(CEE_COSMO_SETOPT))
    if (e->family == 6u && (flags & CEE_LISTEN_V6_ONLY) != 0u) return -(int64_t)EOPNOTSUPP;
#endif
    int64_t made = ceesafe_tcp_socket_for(e);
    if (made < 0) return made;
    int fd = (int)made;
    int failure = 0;
#if defined(CEE_COSMO_SETOPT)
    /* ADR 0358 §2.2: v6Only false sets nothing, since CosmoOS's IPv6 sockets never carry IPv4; the listener is
       IPv6-only either way (spec/profiles.md §2.2). */
    if ((flags & CEE_LISTEN_REUSE_ADDRESS) != 0u) (void)cee_cosmo_setint(fd, CEE_COSMO_SOL_SOCKET, CEE_COSMO_SO_REUSEADDR, 1);
    if (e->family == 6u && (flags & CEE_LISTEN_V6_ONLY) != 0u) {
        failure = cee_cosmo_setint(fd, CEE_COSMO_IPPROTO_IPV6, CEE_COSMO_IPV6_V6ONLY, 1);
    }
#elif !defined(CEE_NO_SETSOCKOPT)
    int one = 1;
    if ((flags & CEE_LISTEN_REUSE_ADDRESS) != 0u) (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#ifdef SO_REUSEPORT
    if ((flags & CEE_LISTEN_REUSE_PORT) != 0u && setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &one, sizeof one) < 0) failure = errno;
#endif
#ifdef IPV6_V6ONLY
    int only = (flags & CEE_LISTEN_V6_ONLY) != 0u ? 1 : 0;
    if (failure == 0 && e->family == 6u && setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &only, sizeof only) < 0) failure = errno;
#endif
#endif
    if (failure == 0 && nonblocking && !cee_nonblocking(fd)) failure = errno;
    int depth = backlog == 0u || backlog > (uint32_t)SOMAXCONN ? SOMAXCONN : (int)backlog;
    if (failure == 0 && (bind(fd, &a.sa, (socklen_t)length) < 0 || listen(fd, depth) < 0)) failure = errno;
    if (failure != 0) {
        (void)ceesafe_fd_close(fd);
        return -(int64_t)failure;
    }
    return fd;
}

/* A socket connecting to `e`: the descriptor once connected (blocking), or at once with the connection in progress
   (nonblocking; ceesafe_async_tcp_connected says when it is made); or a negated errno. */
static int64_t cee_connect_endpoint(const ceesafe_endpoint *e, bool nonblocking) {
    cee_sockaddr a;
    uint32_t length = ceesafe_endpoint_sockaddr(e, &a, (uint32_t)sizeof a);
    if (length == 0) return -(int64_t)EAFNOSUPPORT;
    int64_t made = ceesafe_tcp_socket_for(e);
    if (made < 0) return made;
    int fd = (int)made;
    if (nonblocking && !cee_nonblocking(fd)) {
        int64_t failed = -(int64_t)errno;
        (void)ceesafe_fd_close(fd);
        return failed;
    }
    if (connect(fd, &a.sa, (socklen_t)length) < 0 && !(nonblocking && (errno == EINPROGRESS || errno == EINTR))) {
        int64_t failed = -(int64_t)errno;
        (void)ceesafe_fd_close(fd);
        return failed;
    }
    return fd;
}

static cee_io_result cee_io_of(int64_t r) { return r < 0 ? ceesafe_io_fail((int32_t)-r) : ceesafe_io_ok(r); }

cee_io_result ceesafe_tcp_listen(cee_str address, uint16_t port) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_parse(address, port, &e)) return ceesafe_io_fail(EINVAL);
#if defined(CEE_NO_LISTENER_SHUTDOWN)
    return cee_io_of(cee_listen_endpoint(&e, 0u, CEE_LISTEN_REUSE_ADDRESS, false));
#else
    /* A blocking listener (ADR 0126): the socket does not block, and `accept` waits for it and for the wake pipe. */
    int64_t made = cee_listen_endpoint(&e, 0u, CEE_LISTEN_REUSE_ADDRESS, true);
    if (made < 0) return cee_io_of(made);
    int wake[2];
    if (pipe(wake) < 0) {
        int failure = errno;
        (void)ceesafe_fd_close((int)made);
        return ceesafe_io_fail(failure);
    }
    (void)fcntl(wake[0], F_SETFD, FD_CLOEXEC);
    (void)fcntl(wake[1], F_SETFD, FD_CLOEXEC);
    if (!cee_nonblocking(wake[1]) || !cee_listener_add((int32_t)made, wake[0], wake[1])) {
        (void)ceesafe_fd_close(wake[0]);
        (void)ceesafe_fd_close(wake[1]);
        (void)ceesafe_fd_close((int)made);
        return ceesafe_io_fail(ENOMEM);
    }
    return ceesafe_io_ok(made);
#endif
}

/* `listener.shutdown()` (ADR 0126): a byte in the listener's wake pipe, which nothing reads: every `accept`, waiting
   or later, sees it. A full pipe (EAGAIN) holds one already. */
cee_io_result ceesafe_tcp_listener_shutdown(int32_t fd) {
#if defined(CEE_NO_LISTENER_SHUTDOWN)
    (void)fd;
    return ceesafe_io_fail(EOPNOTSUPP);
#else
    cee_listener l = {0};
    if (!cee_listener_find(fd, false, &l)) return ceesafe_io_fail(EBADF);
    uint8_t byte = 0;
    ssize_t n;
    do {
        n = write(l.other, &byte, 1);
    } while (n < 0 && errno == EINTR);
    return n < 0 && !cee_listener_would_block(errno) ? ceesafe_io_errno() : ceesafe_io_ok(0);
#endif
}

cee_io_result ceesafe_tcp_port(int32_t fd) {
    cee_sockaddr a;
    socklen_t length = sizeof a;
    ceesafe_endpoint e;
    if (getsockname(fd, &a.sa, &length) < 0) return ceesafe_io_errno();
    return cee_endpoint_from(&a, &e) ? ceesafe_io_ok(e.port) : ceesafe_io_fail(EAFNOSUPPORT);
}

cee_io_result ceesafe_tcp_accept(int32_t fd) {
    int peer;
#if defined(CEE_NO_LISTENER_SHUTDOWN)
    do {
        peer = accept(fd, NULL, NULL);
    } while (peer < 0 && errno == EINTR);
    cee_cloexec(peer);
    if (peer < 0) return ceesafe_io_errno();
#else
    /* ADR 0126: wait for a connection and for the listener's shutdown together. A connection that was reset before
       it was accepted (ECONNABORTED), or that another thread took (EAGAIN), is passed over, so ECONNABORTED from here
       means the shutdown alone. */
    cee_listener l = {0};
    bool watched = cee_listener_find(fd, false, &l);
    for (;;) {
        if (watched) {
            struct pollfd waits[2] = {{fd, POLLIN, 0}, {l.shut, POLLIN, 0}};
            if (poll(waits, 2, -1) < 0) {
                if (errno == EINTR) continue;
                return ceesafe_io_errno();
            }
            if (waits[1].revents != 0) return ceesafe_io_fail(ECONNABORTED);
        }
        peer = accept(fd, NULL, NULL);
        cee_cloexec(peer);
        if (peer >= 0) break;
        if (errno == EINTR) continue;
        if (watched && (cee_listener_would_block(errno) || errno == ECONNABORTED)) continue;
        return ceesafe_io_errno();
    }
    /* The BSDs give the new socket the listener's O_NONBLOCK: a TcpStream blocks. */
    int flags = fcntl(peer, F_GETFL, 0);
    if (flags >= 0 && (flags & O_NONBLOCK) != 0) (void)fcntl(peer, F_SETFL, flags & ~O_NONBLOCK);
#endif
#ifdef SO_NOSIGPIPE
    int one = 1;
    (void)setsockopt(peer, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    return ceesafe_io_ok(peer);
}

cee_io_result ceesafe_tcp_connect(cee_str address, uint16_t port) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_parse(address, port, &e)) return ceesafe_io_fail(EINVAL);
    return cee_io_of(cee_connect_endpoint(&e, false));
}

cee_io_result ceesafe_tcp_shutdown_write(int32_t fd) {
    return shutdown(fd, SHUT_WR) < 0 ? ceesafe_io_errno() : ceesafe_io_ok(0);
}

cee_io_result ceesafe_tcp_shutdown_read(int32_t fd) {
    return shutdown(fd, SHUT_RD) < 0 ? ceesafe_io_errno() : ceesafe_io_ok(0);
}

/* ADR 0044's options: 0, or an errno. */
static int32_t cee_option_set(int fd, uint32_t option, int64_t value) {
#if defined(CEE_NO_SETSOCKOPT)
    (void)fd;
    (void)option;
    (void)value;
    return EOPNOTSUPP;
#elif defined(CEE_COSMO_SETOPT)
    /* ADR 0358 §2.1: as on Linux, through SYS_setsockopt; the errors are the kernel's. */
    switch (option) {
    case CEE_SOCKET_OPTION_NO_DELAY:
        return cee_cosmo_setint(fd, CEE_COSMO_IPPROTO_TCP, CEE_COSMO_TCP_NODELAY, value != 0 ? 1 : 0);
    case CEE_SOCKET_OPTION_KEEP_ALIVE: {
        if (value > INT32_MAX) return EINVAL;
        int failure = cee_cosmo_setint(fd, CEE_COSMO_SOL_SOCKET, CEE_COSMO_SO_KEEPALIVE, value >= 0 ? 1 : 0);
        if (failure == 0 && value > 0) failure = cee_cosmo_setint(fd, CEE_COSMO_IPPROTO_TCP, CEE_COSMO_TCP_KEEPIDLE, (int)value);
        return failure;
    }
    case CEE_SOCKET_OPTION_SEND_BUFFER:
    case CEE_SOCKET_OPTION_RECEIVE_BUFFER: {
        if (value < 0 || value > INT32_MAX) return EINVAL;
        int name = option == CEE_SOCKET_OPTION_SEND_BUFFER ? CEE_COSMO_SO_SNDBUF : CEE_COSMO_SO_RCVBUF;
        return cee_cosmo_setint(fd, CEE_COSMO_SOL_SOCKET, name, (int)value);
    }
    case CEE_SOCKET_OPTION_LINGER: {
        if (value > 0) return EOPNOTSUPP; /* no close that waits for the send buffer (ADR 0358 §2.1) */
        int32_t l[2] = { value == 0 ? 1 : 0, 0 }; /* struct cosmo_linger: onoff, seconds */
        return cee_cosmo_setopt(fd, CEE_COSMO_SOL_SOCKET, CEE_COSMO_SO_LINGER, l, sizeof l);
    }
    default:
        return EINVAL;
    }
#else
    switch (option) {
    case CEE_SOCKET_OPTION_NO_DELAY: {
#ifdef TCP_NODELAY
        int on = value != 0 ? 1 : 0;
        return setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on) < 0 ? errno : 0;
#else
        return EOPNOTSUPP;
#endif
    }
    case CEE_SOCKET_OPTION_KEEP_ALIVE: {
        if (value > INT32_MAX) return EINVAL;
        int on = value >= 0 ? 1 : 0;
        if (setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &on, sizeof on) < 0) return errno;
        if (value > 0) {
            int idle = (int)value;
#if defined(TCP_KEEPIDLE)
            if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof idle) < 0) return errno;
#elif defined(TCP_KEEPALIVE)
            if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPALIVE, &idle, sizeof idle) < 0) return errno; /* macOS: seconds */
#else
            (void)idle;
            return EOPNOTSUPP;
#endif
        }
        return 0;
    }
    case CEE_SOCKET_OPTION_SEND_BUFFER:
    case CEE_SOCKET_OPTION_RECEIVE_BUFFER: {
        if (value < 0 || value > INT32_MAX) return EINVAL;
        int size = (int)value;
        int name = option == CEE_SOCKET_OPTION_SEND_BUFFER ? SO_SNDBUF : SO_RCVBUF;
        return setsockopt(fd, SOL_SOCKET, name, &size, sizeof size) < 0 ? errno : 0;
    }
    case CEE_SOCKET_OPTION_LINGER: {
        if (value > INT32_MAX) return EINVAL;
        struct linger l;
        l.l_onoff = value >= 0 ? 1 : 0;
        l.l_linger = value >= 0 ? (int)value : 0;
#ifdef SO_LINGER_SEC
        int name = SO_LINGER_SEC; /* macOS: SO_LINGER counts clock ticks */
#else
        int name = SO_LINGER;
#endif
        return setsockopt(fd, SOL_SOCKET, name, &l, sizeof l) < 0 ? errno : 0;
    }
    default:
        return EINVAL;
    }
#endif
}

cee_io_result ceesafe_tcp_option(int32_t fd, uint32_t option, int64_t value) {
    int32_t error = cee_option_set(fd, option, value);
    return error != 0 ? ceesafe_io_fail(error) : ceesafe_io_ok(0);
}

/* ---- Async sockets (type-system.md §40.4; lib/std/async.cee): non-blocking descriptors. Each call is a value >= 0,
 * CEE_ASYNC_WOULD_BLOCK (the task waits for readiness, then calls again), or a negated errno.
 *
 * CosmoOS userland (CEE_COSMOOS) has no fcntl: a socket is made non-blocking by SYS_setnonblock, where the kernel has
 * SYS_poll for the executor to wait on (ADR 0353). On an older CosmoOS opening one for async use (listen, accept,
 * connect) is ENOSYS, which the library reports as AsyncError.Io (ADR 0040); everything else a program does, and
 * Async.run itself, works as elsewhere. ---- */

static int64_t cee_async_errno(void) {
#if defined(EWOULDBLOCK) && EWOULDBLOCK != EAGAIN
    if (errno == EWOULDBLOCK) return CEE_ASYNC_WOULD_BLOCK;
#endif
    return errno == EAGAIN || errno == EINPROGRESS ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)errno;
}

static bool cee_nonblocking(int fd) {
#if defined(CEE_COSMOOS)
    /* ADR 0353: SYS_setnonblock, where the kernel also has SYS_poll for the executor to wait on its readiness. */
    if (!ceesafe_cosmoos_polls()) {
        errno = ENOSYS;
        return false;
    }
    long rc = cosmo_setnonblock(fd, 1);
    if (rc < 0) {
        errno = (int)-rc;
        return false;
    }
    return true;
#else
    int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

int64_t ceesafe_async_tcp_listen(const uint8_t *address, uint64_t length, uint16_t port) {
    cee_str text = {address, (cee_usize)length}; /* a CeeSafe view's length: it fits */
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_parse(text, port, &e)) {
        return -(int64_t)EINVAL;
    }
    int64_t r = cee_listen_endpoint(&e, 0u, CEE_LISTEN_REUSE_ADDRESS, true);
    if (r >= 0) {
        (void)ceesafe_listener_placeholder(); /* ADR 0297: made now, so a stop never needs a descriptor */
    }
    return r;
}

int64_t ceesafe_async_tcp_listen_at(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope,
                                    uint32_t backlog, uint32_t flags) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) {
        return -(int64_t)EINVAL;
    }
    int64_t r = cee_listen_endpoint(&e, backlog, flags, true);
    if (r >= 0) {
        (void)ceesafe_listener_placeholder(); /* ADR 0297, as above */
    }
    return r;
}

int64_t ceesafe_async_tcp_port(int32_t fd) {
    cee_io_result r = ceesafe_tcp_port(fd);
    return r.error == 0 ? r.value : -(int64_t)r.error;
}

int64_t ceesafe_async_tcp_accept(int32_t fd) {
    int peer;
    do {
        peer = accept(fd, NULL, NULL);
    } while (peer < 0 && errno == EINTR);
    cee_cloexec(peer);
    if (peer < 0) {
        return cee_async_errno();
    }
#ifdef SO_NOSIGPIPE
    int one = 1;
    (void)setsockopt(peer, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    if (!cee_nonblocking(peer)) {
        int64_t failed = -(int64_t)errno;
        (void)ceesafe_fd_close(peer);
        return failed;
    }
    return peer;
}

/* Starts a connection: the descriptor, which is connected once it is writable and ceesafe_async_tcp_connected is 0. */
int64_t ceesafe_async_tcp_connect(const uint8_t *address, uint64_t length, uint16_t port) {
    cee_str text = {address, (cee_usize)length}; /* a CeeSafe view's length: it fits */
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_parse(text, port, &e)) {
        return -(int64_t)EINVAL;
    }
    return cee_connect_endpoint(&e, true);
}

int64_t ceesafe_async_tcp_connect_endpoint(const ceesafe_endpoint *e) { return cee_connect_endpoint(e, true); }

int64_t ceesafe_async_tcp_connect_at(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) {
        return -(int64_t)EINVAL;
    }
    return cee_connect_endpoint(&e, true);
}

int64_t ceesafe_async_tcp_connected(int32_t fd) {
#if defined(CEE_COSMOOS)
    /* ADR 0353: CosmoOS has no getpeername. A pending error ends the connect; otherwise it is done once the socket is
       writable, which a connecting one is not (its send and recv settle it as connected). */
    int error = 0;
    socklen_t size = sizeof error;
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) < 0) {
        return -(int64_t)errno;
    }
    if (error != 0) {
        return error == EINPROGRESS || error == EALREADY ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)error;
    }
    struct {
        int32_t handle;
        uint16_t events;
        uint16_t revents;
    } entry = {fd, 2u, 0u}; /* struct cosmo_pollfd, COSMO_IO_WRITABLE */
    long ready = cosmo_syscall3(120, &entry, 1, 0); /* SYS_poll, not waiting */
    if (ready < 0) {
        return (int64_t)ready;
    }
    return (entry.revents & 2u) != 0 ? 0 : CEE_ASYNC_WOULD_BLOCK;
#else
    int error = 0;
    socklen_t size = sizeof error;
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) < 0) {
        return -(int64_t)errno;
    }
    if (error != 0) {
        return error == EINPROGRESS || error == EALREADY ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)error;
    }
    /* No error yet: connected once it has a peer (SO_ERROR is also 0 while the connection is still in progress). */
    cee_sockaddr peer;
    socklen_t length = sizeof peer;
    if (getpeername(fd, &peer.sa, &length) == 0) {
        return 0;
    }
    return errno == ENOTCONN ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)errno;
#endif
}

/* Close epochs: every descriptor the runtime closes bumps its bucket first, so an executor that registered the number
   with epoll edge-triggered (ceesafe_rt_async.c) sees that it was closed, and maybe reused, since: epoll forgets a
   closed descriptor by itself. Numbers 4096 apart share a bucket; a bump for another number costs one registration
   again, never a missed one. Here, not in the executor's file, since every program that closes a descriptor links
   this one. */
static uint32_t cee_fd_epochs[4096];

void ceesafe_fd_closing(int32_t fd) {
    if (fd >= 0) {
        (void)ceesafe_atomic_add_u32(&cee_fd_epochs[(uint32_t)fd & 4095u], 1u);
    }
}

int ceesafe_fd_close(int32_t fd) {
    ceesafe_fd_closing(fd);
    return close(fd);
}

uint32_t ceesafe_fd_epoch(int32_t fd) { return ceesafe_atomic_load_u32(&cee_fd_epochs[(uint32_t)fd & 4095u]); }

int64_t ceesafe_async_read(int32_t fd, uint8_t *buffer, uint64_t length) {
    ssize_t n;
    do {
        n = read(fd, buffer, (size_t)length);
    } while (n < 0 && errno == EINTR);
    return n < 0 ? cee_async_errno() : (int64_t)n;
}

int64_t ceesafe_async_send(int32_t fd, const uint8_t *bytes, uint64_t length) {
    ssize_t n;
    do {
#ifdef MSG_NOSIGNAL
        n = send(fd, bytes, (size_t)length, MSG_NOSIGNAL);
#else
        n = send(fd, bytes, (size_t)length, 0);
#endif
    } while (n < 0 && errno == EINTR);
    return n < 0 ? cee_async_errno() : (int64_t)n;
}

int64_t ceesafe_async_shutdown_write(int32_t fd) {
    return shutdown(fd, SHUT_WR) < 0 ? -(int64_t)errno : 0;
}

int64_t ceesafe_async_shutdown_read(int32_t fd) {
    return shutdown(fd, SHUT_RD) < 0 ? -(int64_t)errno : 0;
}

/* `AsyncTcpStream.peekNow` (ADR 0287): one recv with MSG_PEEK | MSG_DONTWAIT, so nothing is taken and nothing waits,
   whatever the descriptor's own blocking mode: the count copied (0: the peer has ended its writing),
   CEE_ASYNC_WOULD_BLOCK when nothing has arrived, or a negated errno. */
int64_t ceesafe_async_peek(int32_t fd, uint8_t *buffer, uint64_t length) {
#if defined(CEE_COSMOOS) /* no MSG_PEEK; async sockets are ENOSYS there anyway (profiles.md §2.2; ADR 0330) */
    (void)fd;
    (void)buffer;
    (void)length;
    return -(int64_t)EOPNOTSUPP;
#else
    size_t chunk = length > (1u << 30) ? (size_t)1u << 30 : (size_t)length;
    if (chunk == 0) return -(int64_t)EINVAL; /* 0 would mean the end of the stream */
    for (;;) {
        ssize_t n = recv(fd, buffer, chunk, MSG_PEEK | MSG_DONTWAIT);
        if (n >= 0) return (int64_t)n;
        if (errno != EINTR) return cee_async_errno();
    }
#endif
}

int64_t ceesafe_async_socket_option(int32_t fd, uint32_t option, int64_t value) {
    int32_t error = cee_option_set(fd, option, value);
    return error != 0 ? -(int64_t)error : 0;
}

int64_t ceesafe_async_socket_name(int32_t fd, uint32_t peer, uint8_t *bytes, uint32_t *scope) {
    cee_sockaddr a;
    socklen_t length = sizeof a;
    ceesafe_mem_set(&a, 0, sizeof a);
#if defined(CEE_COSMOOS) || defined(COSMO_AF_INET)
    if (peer != 0u) {
        return -(int64_t)EOPNOTSUPP; /* CosmoOS has no getpeername */
    }
    if (getsockname(fd, &a.sa, &length) < 0) {
        return -(int64_t)errno;
    }
#else
    if ((peer != 0u ? getpeername(fd, &a.sa, &length) : getsockname(fd, &a.sa, &length)) < 0) {
        return -(int64_t)errno;
    }
#endif
    ceesafe_endpoint e;
    if (!cee_endpoint_from(&a, &e)) {
        return -(int64_t)EAFNOSUPPORT;
    }
    for (int k = 0; k < 16; k++) bytes[k] = e.bytes[k];
    *scope = e.scope;
    return ((int64_t)e.family << 16) | (int64_t)e.port;
}

uint32_t ceesafe_interface_index(const uint8_t *name, uint64_t length) {
#if defined(IF_NAMESIZE) && !defined(COSMO_AF_INET)
    char text[IF_NAMESIZE];
    if (length == 0u || length >= IF_NAMESIZE) return 0;
    for (uint64_t k = 0; k < length; k++) {
        if (name[k] == 0) return 0;
        text[k] = (char)name[k];
    }
    text[length] = 0;
    return (uint32_t)if_nametoindex(text);
#else
    (void)name;
    (void)length;
    return 0;
#endif
}

/* ADR 0297: what a stopped listener's number points at until the listener's drop closes it. The read end of a pipe
   whose write end is closed: kqueue, epoll and poll() report it ready (its end), and accept on it fails (ENOTSOCK).
   Made once, by the first listener bound or inherited (so a stop under a full descriptor table needs none), and kept
   for the process.
   The descriptor, or a negated errno if it could not be made (none on CosmoOS, which has no dup2). */
#if !defined(CEE_COSMOOS)
static uint32_t cee_listener_placeholder; /* 1 + the descriptor; 0 until made (ceesafe_atomic_*) */
#endif

int32_t ceesafe_listener_placeholder(void) {
#if defined(CEE_COSMOOS)
    return -(int32_t)EOPNOTSUPP;
#else
    uint32_t kept = ceesafe_atomic_load_u32(&cee_listener_placeholder);
    if (kept != 0u) {
        return (int32_t)(kept - 1u);
    }
    int ends[2];
#if defined(__linux__)
    if (pipe2(ends, O_CLOEXEC) < 0) { /* close-on-exec from the start: no fork between can inherit it */
        return -(int32_t)errno;
    }
#else
    if (pipe(ends) < 0) {
        return -(int32_t)errno;
    }
    (void)fcntl(ends[0], F_SETFD, FD_CLOEXEC);
#endif
    (void)ceesafe_fd_close(ends[1]);
    uint32_t previous = ceesafe_atomic_cas_u32(&cee_listener_placeholder, 0u, (uint32_t)ends[0] + 1u);
    if (previous != 0u) { /* another thread made one first */
        (void)ceesafe_fd_close(ends[0]);
        return (int32_t)(previous - 1u);
    }
    return ends[0];
#endif
}

/* ADR 0297: closes the listening socket under `fd` by pointing the number at `placeholder` (dup2, atomic): the socket
   is closed if no other descriptor holds it (a Handover's hold, a child's inherited copy), so the kernel refuses new
   connections and resets those in its backlog; the number stays allocated, close-on-exec, until the listener's drop
   closes it once. The close epoch moves first, as for any close (c-backend.md §6). 0, or a negated errno. */
int64_t ceesafe_async_listener_retire(int32_t fd, int32_t placeholder) {
#if defined(CEE_COSMOOS)
    (void)fd;
    (void)placeholder;
    return -(int64_t)EOPNOTSUPP;
#else
    if (fd < 0 || placeholder < 0 || fd == placeholder) {
        return -(int64_t)EBADF;
    }
    ceesafe_fd_closing(fd);
    int r;
#if defined(__linux__)
    do {
        r = dup3(placeholder, fd, O_CLOEXEC);
    } while (r < 0 && errno == EINTR);
#else
    do {
        r = dup2(placeholder, fd);
    } while (r < 0 && errno == EINTR);
    if (r >= 0) {
        (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
    }
#endif
    return r < 0 ? -(int64_t)errno : 0;
#endif
}

void ceesafe_async_close(int32_t fd) {
    (void)ceesafe_fd_close(fd);
}
#endif /* _WIN32 */

#ifdef _WIN32
/* Async sockets on Windows: the same calls over nonblocking Winsock sockets; the executor waits for them with
 * WSAEventSelect and WSAPoll (ceesafe_rt_async.c). */
static int64_t cee_async_result(cee_io_result r) {
    if (r.error == 0) return r.value;
    return r.error == EWOULDBLOCK || r.error == EINPROGRESS ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)r.error;
}

int64_t ceesafe_async_tcp_listen(const uint8_t *address, uint64_t length, uint16_t port) {
    cee_str text = {address, (cee_usize)length}; /* a CeeSafe view's length: it fits */
    return cee_async_result(cee_socket_open_text(text, port, true, true));
}

int64_t ceesafe_async_tcp_listen_at(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope,
                                    uint32_t backlog, uint32_t flags) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) return -(int64_t)EINVAL;
    return cee_async_result(cee_socket_open(&e, backlog, flags, true, true));
}

int64_t ceesafe_async_tcp_port(int32_t fd) { return cee_async_result(ceesafe_tcp_port(fd)); }

int64_t ceesafe_async_tcp_accept(int32_t fd) { return cee_async_result(cee_socket_accept(fd, true)); }

/* Starts a connection: the id, which is connected once it is writable and ceesafe_async_tcp_connected is 0. */
int64_t ceesafe_async_tcp_connect(const uint8_t *address, uint64_t length, uint16_t port) {
    cee_str text = {address, (cee_usize)length}; /* a CeeSafe view's length: it fits */
    return cee_async_result(cee_socket_open_text(text, port, false, true));
}

int64_t ceesafe_async_tcp_connect_endpoint(const ceesafe_endpoint *e) {
    return cee_async_result(cee_socket_open(e, 0u, 0u, false, true));
}

int64_t ceesafe_async_tcp_connect_at(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) return -(int64_t)EINVAL;
    return cee_async_result(cee_socket_open(&e, 0u, 0u, false, true));
}

int64_t ceesafe_async_tcp_connected(int32_t fd) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return -(int64_t)EBADF;
    int error = 0;
    int size = (int)sizeof error;
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&error, &size) != 0) return -(int64_t)cee_wsa_errno(WSAGetLastError());
    if (error != 0) {
        return error == WSAEINPROGRESS || error == WSAEALREADY || error == WSAEWOULDBLOCK ? CEE_ASYNC_WOULD_BLOCK
                                                                                         : -(int64_t)cee_wsa_errno(error);
    }
    cee_sockaddr peer;
    int length = (int)sizeof peer;
    if (getpeername(s, &peer.sa, &length) == 0) return 0;
    int failed = WSAGetLastError();
    return failed == WSAENOTCONN ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)cee_wsa_errno(failed);
}

int64_t ceesafe_async_read(int32_t fd, uint8_t *buffer, uint64_t length) {
    size_t chunk = length > (1u << 30) ? (size_t)1u << 30 : (size_t)length;
    if (fd < CEE_SOCKET_BASE) return cee_async_result(ceesafe_fd_read(fd, buffer, chunk));
    return cee_async_result(cee_socket_read(fd, buffer, chunk));
}

int64_t ceesafe_async_send(int32_t fd, const uint8_t *bytes, uint64_t length) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return -(int64_t)EBADF;
    int chunk = length > (1u << 30) ? 1 << 30 : (int)length;
    int n = send(s, (const char *)bytes, chunk, 0);
    return n == SOCKET_ERROR ? cee_async_result(cee_wsa_fail()) : (int64_t)n;
}

int64_t ceesafe_async_shutdown_write(int32_t fd) { return cee_async_result(ceesafe_tcp_shutdown_write(fd)); }

int64_t ceesafe_async_shutdown_read(int32_t fd) { return cee_async_result(ceesafe_tcp_shutdown_read(fd)); }

/* ADR 0287: Windows has no MSG_DONTWAIT; the async types' sockets are non-blocking (FIONBIO), so a plain MSG_PEEK
   returns WSAEWOULDBLOCK when nothing has arrived. */
int64_t ceesafe_async_peek(int32_t fd, uint8_t *buffer, uint64_t length) {
    if (fd < CEE_SOCKET_BASE) return -(int64_t)ENOTSOCK;
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return -(int64_t)EBADF;
    int chunk = length > (1u << 30) ? 1 << 30 : (int)length;
    if (chunk == 0) return -(int64_t)EINVAL;
    int n = recv(s, (char *)buffer, chunk, MSG_PEEK);
    return n == SOCKET_ERROR ? cee_async_result(cee_wsa_fail()) : (int64_t)n;
}

int64_t ceesafe_async_socket_option(int32_t fd, uint32_t option, int64_t value) {
    return cee_async_result(ceesafe_tcp_option(fd, option, value));
}

int64_t ceesafe_async_socket_name(int32_t fd, uint32_t peer, uint8_t *bytes, uint32_t *scope) {
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return -(int64_t)EBADF;
    cee_sockaddr a;
    int length = (int)sizeof a;
    ceesafe_mem_set(&a, 0, sizeof a);
    if ((peer != 0u ? getpeername(s, &a.sa, &length) : getsockname(s, &a.sa, &length)) != 0) {
        return -(int64_t)cee_wsa_errno(WSAGetLastError());
    }
    ceesafe_endpoint e;
    if (!cee_endpoint_from(&a, &e)) return -(int64_t)EAFNOSUPPORT;
    for (int k = 0; k < 16; k++) bytes[k] = e.bytes[k];
    *scope = e.scope;
    return ((int64_t)e.family << 16) | (int64_t)e.port;
}

/* Windows' zones are numbers in practice; a name would need iphlpapi, which no program links today (ADR 0044). */
uint32_t ceesafe_interface_index(const uint8_t *name, uint64_t length) {
    (void)name;
    (void)length;
    return 0;
}

void ceesafe_async_close(int32_t fd) {
    if (fd >= CEE_SOCKET_BASE) {
        cee_socket_close(fd);
    } else if (fd >= 0) {
        (void)_close(fd);
    }
}
#endif /* _WIN32 */

/* ---- Processes -------------------------------------------------------------------------- */

/* A NUL-terminated copy from the counted allocator; NULL if the text has a zero byte or memory runs out. */
static char *ceesafe_c_string(cee_str text, int32_t *error) {
    for (uint64_t i = 0; i < text.len; i++) {
        if (text.ptr[i] == 0) { *error = EINVAL; return NULL; }
    }
    char *copy = (char *)ceesafe_alloc((size_t)text.len + 1u, CEE_ALLOC_SYSTEM);
    if (copy == NULL) { *error = ENOMEM; return NULL; }
    for (uint64_t i = 0; i < text.len; i++) copy[i] = (char)text.ptr[i];
    copy[text.len] = 0;
    return copy;
}

#ifdef _WIN32
/* Windows command lines (type-system.md §26.5). A Windows program is given one line and splits it itself, by the C
 * runtime's rules (CommandLineToArgvW; the UCRT's parser agrees with it on every line written here, which never puts
 * `""` inside quotes). So `Process.run`, `capture`, `spawn` and `spawnWith` join the program and its arguments into a
 * line those rules split back into the same texts, and start it with CreateProcessW. */

/* Appends `argument`: as it is when it is not empty and has no space, tab or quote; else in quotes, in which a quote
 * is escaped (`\"`) and the backslashes before a quote, or before the closing quote, are doubled. Other backslashes
 * are literal. */
static size_t ceesafe_host_quote(char *line, size_t at, size_t capacity, const char *argument, int *ok) {
    int plain = argument[0] != 0;
    for (const char *c = argument; *c; c++) {
        if (*c == ' ' || *c == '\t' || *c == '"') plain = 0;
    }
#define CEESAFE_PUT(ch) do { if (at + 1u >= capacity) { *ok = 0; return at; } line[at++] = (ch); } while (0)
    if (plain) {
        for (const char *c = argument; *c; c++) CEESAFE_PUT(*c);
        return at;
    }
    CEESAFE_PUT('"');
    for (const char *c = argument;; c++) {
        size_t slashes = 0;
        while (*c == '\\') { slashes++; c++; }
        if (*c == 0) {
            for (size_t i = 0; i < slashes * 2u; i++) CEESAFE_PUT('\\');
            break;
        }
        if (*c == '"') {
            for (size_t i = 0; i < slashes * 2u + 1u; i++) CEESAFE_PUT('\\');
        } else {
            for (size_t i = 0; i < slashes; i++) CEESAFE_PUT('\\');
        }
        CEESAFE_PUT(*c);
    }
    CEESAFE_PUT('"');
    return at;
}

/* Appends the program, the line's first word. CreateProcessW and CommandLineToArgvW read it without escapes: to the
 * next quote if it starts with one, else to the first space or tab. So it is quoted, as it is, when it is empty or
 * has a space or tab; the caller has refused a quote, which no Windows file name has. */
static size_t ceesafe_host_quote_program(char *line, size_t at, size_t capacity, const char *program, int *ok) {
    int plain = program[0] != 0;
    for (const char *c = program; *c; c++) {
        if (*c == ' ' || *c == '\t') plain = 0;
    }
    if (!plain) CEESAFE_PUT('"');
    for (const char *c = program; *c; c++) CEESAFE_PUT(*c);
    if (!plain) CEESAFE_PUT('"');
    return at;
}
#undef CEESAFE_PUT

/* Whether `program` names a batch file. CreateProcessW runs a `.bat` or `.cmd` file through cmd.exe, which splits
 * the line by rules of its own and expands `%name%` in it, so no quoting by CommandLineToArgvW's rules is safe for
 * its arguments (BatBadBut, CVE-2024-24576): the runtime refuses such a program. The test is on the name's last
 * component: each part of it between colons (a drive, an alternate stream), without the dots and spaces Windows
 * drops from the end of a name, is checked for the two extensions, in any case. A name without an extension is no
 * batch file: CreateProcessW adds `.exe` to it, never `.bat`. */
static bool cee_win_batch(const char *program) {
    const char *name = program;
    for (const char *c = program; *c; c++) {
        if (*c == '\\' || *c == '/') name = c + 1;
    }
    for (const char *part = name;;) {
        size_t end = 0;
        while (part[end] != 0 && part[end] != ':') end++;
        size_t kept = end;
        while (kept > 0u && (part[kept - 1u] == '.' || part[kept - 1u] == ' ')) kept--;
        if (kept >= 4u && part[kept - 4u] == '.') {
            char a = (char)(part[kept - 3u] | 0x20), b = (char)(part[kept - 2u] | 0x20), c = (char)(part[kept - 1u] | 0x20);
            if ((a == 'b' && b == 'a' && c == 't') || (a == 'c' && b == 'm' && c == 'd')) return true;
        }
        if (part[end] == 0) return false;
        part += end + 1u;
    }
}

/* The command line for CreateProcessW: `program`, then `arguments`, as UTF-16 in `*made` (from the counted
 * allocator; the caller frees it). 0, or a negative errno: EINVAL for a zero byte, a quote in the program, a batch
 * file or text that is not UTF-8; E2BIG for a line longer than Windows takes (32,767 units); ENOMEM. */
static int64_t cee_win_command_line(cee_str program, const cee_str *arguments, uint64_t count, wchar_t **made) {
    *made = NULL;
    size_t capacity = 32768u;
    char *line = (char *)ceesafe_alloc(capacity, CEE_ALLOC_SYSTEM);
    wchar_t *wide = (wchar_t *)ceesafe_alloc(capacity * sizeof(wchar_t), CEE_ALLOC_SYSTEM);
    int ok = line != NULL && wide != NULL;
    int64_t result = ok ? 0 : -(int64_t)ENOMEM;
    size_t at = 0;
    for (uint64_t i = 0; ok && i <= count; i++) {
        int32_t error = 0;
        char *text = ceesafe_c_string(i == 0u ? program : arguments[i - 1u], &error);
        if (text == NULL) {
            ok = 0;
            result = -(int64_t)error;
            break;
        }
        if (i == 0u) {
            if (strchr(text, '"') != NULL || cee_win_batch(text)) {
                ok = 0;
                result = -(int64_t)EINVAL;
            } else {
                at = ceesafe_host_quote_program(line, at, capacity, text, &ok);
            }
        } else if (at + 1u >= capacity) {
            ok = 0;
        } else {
            line[at++] = ' ';
            at = ceesafe_host_quote(line, at, capacity, text, &ok);
        }
        ceesafe_free(text, CEE_ALLOC_SYSTEM);
        if (!ok && result == 0) result = -(int64_t)E2BIG;
    }
    if (ok) {
        line[at] = 0;
        if (!cee_win_wide(line, wide, (int)capacity)) result = -(int64_t)EINVAL;
    }
    if (line != NULL) ceesafe_free(line, CEE_ALLOC_SYSTEM);
    if (result == 0) {
        *made = wide;
    } else if (wide != NULL) {
        ceesafe_free(wide, CEE_ALLOC_SYSTEM);
    }
    return result;
}

/* CREATE_NO_WINDOW for a program without a console (a windowed one, ADR 0151), else nothing. Windows gives a console
 * program that such a program starts a console of its own, and shows it: a black window comes up for as long as the
 * child runs. With the flag that console has no window. A child of a program with a console shares it, as before. */
static DWORD cee_win_console_flag(void) {
    return GetConsoleCP() == 0u ? CREATE_NO_WINDOW : 0u;
}
#endif

cee_io_result ceesafe_process_run(cee_str program, const cee_str *arguments, uint64_t count) {
    if (count > 4096u) return ceesafe_io_fail(EINVAL);
    char **argv = (char **)ceesafe_alloc((size_t)(count + 2u) * sizeof(char *), CEE_ALLOC_SYSTEM);
    if (argv == NULL) return ceesafe_io_fail(ENOMEM);
    int32_t error = 0;
    uint64_t made = 0;
    argv[0] = ceesafe_c_string(program, &error);
    if (argv[0] != NULL) {
        made = 1;
        for (; made <= count; made++) {
            argv[made] = ceesafe_c_string(arguments[made - 1u], &error);
            if (argv[made] == NULL) break;
        }
    }
    cee_io_result result = ceesafe_io_ok(0);
    if (error != 0) {
        result = ceesafe_io_fail(error);
    } else {
        argv[count + 1u] = NULL;
        (void)fflush(stdout);
#ifdef _WIN32
        /* One command line, quoted as the child splits it (not _wspawnvp, which joins the arguments without quoting,
         * so an argument with a space became two), with this process's standard streams. */
        wchar_t *line = NULL;
        wchar_t *application = NULL;
        int64_t made_line = cee_win_command_line(program, arguments, count, &line);
        if (made_line == 0) made_line = cee_win_find_program(program, NULL, &application); /* ADR 0259 §2.2 */
        if (made_line < 0) {
            result = ceesafe_io_fail((int32_t)-made_line);
            if (line != NULL) ceesafe_free(line, CEE_ALLOC_SYSTEM);
        } else {
            STARTUPINFOW startup;
            PROCESS_INFORMATION process;
            memset(&startup, 0, sizeof startup);
            startup.cb = sizeof startup;
            startup.dwFlags = STARTF_USESTDHANDLES;
            startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
            startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
            startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
            if (!CreateProcessW(application, line, NULL, NULL, TRUE, cee_win_console_flag(), NULL, NULL, &startup,
                                &process)) {
                result = ceesafe_io_fail(cee_win_errno(GetLastError()));
            } else {
                DWORD code = 0;
                (void)WaitForSingleObject(process.hProcess, INFINITE);
                result = GetExitCodeProcess(process.hProcess, &code) ? ceesafe_io_ok((int64_t)code)
                                                                     : ceesafe_io_fail(cee_win_errno(GetLastError()));
                (void)CloseHandle(process.hThread);
                (void)CloseHandle(process.hProcess);
            }
            ceesafe_free(line, CEE_ALLOC_SYSTEM);
            ceesafe_free(application, CEE_ALLOC_SYSTEM);
        }
#else
        pid_t pid;
#ifdef COSMO_AF_INET
        pid = spawnvp(argv[0], (const char *const *)argv, NULL, 0);
        int started = pid < 0 ? errno : 0;
#else
        int started = posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ);
#endif
        if (started != 0) {
            result = ceesafe_io_fail(started);
        } else {
            int status = 0;
            pid_t waited;
            do {
                waited = waitpid(pid, &status, 0);
            } while (waited < 0 && errno == EINTR);
            if (waited < 0) {
                result = ceesafe_io_errno();
            } else if (WIFEXITED(status)) {
                result = ceesafe_io_ok(WEXITSTATUS(status));
            } else {
                result = ceesafe_io_ok(128 + WTERMSIG(status));
            }
        }
#endif
    }
    for (uint64_t i = 0; i < made; i++) ceesafe_free(argv[i], CEE_ALLOC_SYSTEM);
    ceesafe_free(argv, CEE_ALLOC_SYSTEM);
    return result;
}

/* ---- Host services (type-system.md §26.7-§26.10; ADR 0028), for lib/std/host.cee ------------------------
 * Each returns a value >= 0, or a negated errno. Paths follow ceesafe_c_path: no zero byte, at most 4,095 bytes. */

static cee_str ceesafe_host_text(uint8_t const *bytes, uint64_t length) { return (cee_str){ .ptr = bytes, .len = (cee_usize)length }; }

/* The variable's value as the system has it (bytes on POSIX, WTF-8 on Windows), UTF-8 or not: lib/std's
   Environment.variable checks that, and variableOs does not (ADR 0257 §2.5). 1, or 0 if it is not set. */
int64_t ceesafe_host_env(uint8_t const *name, uint64_t length, uint8_t const **value, uint64_t *value_length) {
    char key[4096];
    if (!ceesafe_c_path(ceesafe_host_text(name, length), key)) return -(int64_t)EINVAL;
#ifdef _WIN32
    wchar_t wide[4096];
    if (!cee_win_wide(key, wide, 4096)) return -(int64_t)EINVAL;
    cee_win_read_variables();
    size_t n = wcslen(wide);
    int64_t found = 0;
    cee_win_variables_enter();
    for (size_t i = 0; i < cee_win_variable_count; i++) {
        const cee_win_variable *v = &cee_win_variables[i];
        if (cee_win_same_name(v->name, v->name_length, wide, n)) {
            *value = (const uint8_t *)v->value;
            *value_length = (uint64_t)v->value_length;
            found = 1;
            break;
        }
    }
    cee_win_variables_leave();
    return found;
#else
    const char *found = getenv(key);
    if (found == NULL) return 0;
    *value = (const uint8_t *)found;
    *value_length = (uint64_t)strlen(found);
    return 1;
#endif
}

/* ---- Changing the environment (ADR 0367) ----------------------------------------------------------------------
 * Environment.variable gives a view of static text, and the C library's own reads (getenv, which tzset, the resolver
 * and locales call on any thread) take no lock of ours. So a change never frees or rewrites anything a reader may hold:
 * each variable set is a new "NAME=VALUE" text that is kept for the process's life, and on POSIX `environ` is an array
 * of the runtime's, replaced whole, never freed, by one atomic store when a variable is added beyond its room or
 * removed, and changed in place by one atomic store of an entry's pointer when a variable is set again. A thread that
 * reads `environ` meanwhile sees the old array or the new one, each complete. The changes themselves are made one at a
 * time, under cee_env_lock. What this cannot cover is C code that changes the environment itself (setenv, putenv) on
 * another thread, which no C library makes safe. What is kept stays reachable from the runtime's lists (POSIX), so a
 * leak check does not count it. */
#if !defined(CEE_COSMOOS) && !defined(COSMO_AF_INET) /* CosmoOS has no environment to change: nothing calls these */
#if !defined(_WIN32) /* Windows' own table has its own lock */
static uint32_t cee_env_lock; /* a spin lock (ceesafe_atomic_*): a change is a copy of the table at most */

static void cee_env_enter(void) {
    while (ceesafe_atomic_cas_u32(&cee_env_lock, 0u, 1u) != 0u) {
        cee_spin_hint();
    }
}

static void cee_env_leave(void) { ceesafe_atomic_store_u32(&cee_env_lock, 0u); }
#endif

/* A name a variable can be given: 1 to 4,095 bytes, no NUL, no "=". */
static bool cee_env_name_ok(uint8_t const *name, uint64_t length) {
    if (length == 0u || length > 4095u) return false;
    for (uint64_t i = 0; i < length; i++) {
        if (name[i] == 0u || name[i] == '=') return false;
    }
    return true;
}

/* A value a variable can be given: no NUL. */
static bool cee_env_value_ok(uint8_t const *value, uint64_t length) {
    for (uint64_t i = 0; i < length; i++) {
        if (value[i] == 0u) return false;
    }
    return true;
}
#endif

#if defined(_WIN32)
/* A new "NAME=VALUE" text, NUL-terminated, kept for the process's life; NULL if there is no memory. Not the program's
   allocator: it is never freed, and no leak check should count it. */
static char *cee_env_entry(uint8_t const *name, uint64_t name_length, uint8_t const *value, uint64_t value_length) {
    if (value_length > (uint64_t)SIZE_MAX - name_length - 2u) return NULL;
    char *entry = (char *)HeapAlloc(GetProcessHeap(), 0, (size_t)(name_length + value_length + 2u));
    if (entry == NULL) return NULL;
    memcpy(entry, name, (size_t)name_length);
    entry[name_length] = '=';
    if (value_length > 0u) memcpy(entry + name_length + 1u, value, (size_t)value_length);
    entry[name_length + 1u + value_length] = 0;
    return entry;
}

/* The UTF-16 form of WTF-8 `text` (`length` bytes, then a NUL), NUL-terminated, from the process heap; NULL if it is
   not well-formed WTF-8 or there is no memory. */
static wchar_t *cee_env_wide(const char *text, size_t length) {
    wchar_t *wide = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (length + 1u) * sizeof(wchar_t));
    if (wide == NULL) return NULL;
    if (!cee_win_wide(text, wide, (int)(length + 1u))) {
        (void)HeapFree(GetProcessHeap(), 0, wide);
        return NULL;
    }
    return wide;
}

int64_t ceesafe_host_env_set(uint8_t const *name, uint64_t name_length, uint8_t const *value, uint64_t value_length) {
    if (!cee_env_name_ok(name, name_length) || value_length > 0x7FFFFFF0u || !cee_env_value_ok(value, value_length)) {
        return -(int64_t)EINVAL;
    }
    char *entry = cee_env_entry(name, name_length, value, value_length);
    if (entry == NULL) return -(int64_t)ENOMEM;
    /* The UTF-16 name is kept with the entry, which the table compares by it; the value's the system copies. */
    entry[name_length] = 0;
    wchar_t *wide_name = cee_env_wide(entry, (size_t)name_length);
    entry[name_length] = '=';
    wchar_t *wide_value = wide_name == NULL ? NULL : cee_env_wide(entry + name_length + 1u, (size_t)value_length);
    if (wide_name == NULL || wide_value == NULL) {
        if (wide_name != NULL) (void)HeapFree(GetProcessHeap(), 0, wide_name);
        (void)HeapFree(GetProcessHeap(), 0, entry);
        return -(int64_t)EINVAL;
    }
    cee_win_read_variables();
    int64_t result = 0;
    cee_win_variables_enter();
    if (!SetEnvironmentVariableW(wide_name, wide_value)) {
        result = -(int64_t)EINVAL;
    } else {
        size_t n = wcslen(wide_name);
        size_t i = 0;
        while (i < cee_win_variable_count &&
               !cee_win_same_name(cee_win_variables[i].name, cee_win_variables[i].name_length, wide_name, n)) {
            i++;
        }
        if (i == cee_win_variable_count && cee_win_variable_count == cee_win_variable_capacity) {
            size_t capacity = cee_win_variable_capacity < 8u ? 16u : cee_win_variable_capacity * 2u;
            cee_win_variable *grown =
                cee_win_variables == NULL
                    ? (cee_win_variable *)HeapAlloc(GetProcessHeap(), 0, capacity * sizeof *grown)
                    : (cee_win_variable *)HeapReAlloc(GetProcessHeap(), 0, cee_win_variables, capacity * sizeof *grown);
            if (grown == NULL) {
                result = -(int64_t)ENOMEM; /* the program reads this table: the system's change is taken back */
                (void)SetEnvironmentVariableW(wide_name, NULL);
            } else {
                cee_win_variables = grown;
                cee_win_variable_capacity = capacity;
            }
        }
        if (result == 0) {
            cee_win_set_variable(&cee_win_variables[i], wide_name, n, entry);
            if (i == cee_win_variable_count) cee_win_variable_count++;
        }
    }
    cee_win_variables_leave();
    (void)HeapFree(GetProcessHeap(), 0, wide_value);
    if (result != 0) {
        (void)HeapFree(GetProcessHeap(), 0, wide_name);
        (void)HeapFree(GetProcessHeap(), 0, entry);
    }
    return result;
}

int64_t ceesafe_host_env_remove(uint8_t const *name, uint64_t name_length) {
    if (!cee_env_name_ok(name, name_length)) return -(int64_t)EINVAL;
    char key[4096];
    memcpy(key, name, (size_t)name_length);
    key[name_length] = 0;
    wchar_t wide[4096];
    if (!cee_win_wide(key, wide, 4096)) return -(int64_t)EINVAL;
    cee_win_read_variables();
    size_t n = wcslen(wide);
    int64_t result = 0;
    cee_win_variables_enter();
    if (!SetEnvironmentVariableW(wide, NULL) && GetLastError() != ERROR_ENVVAR_NOT_FOUND) {
        result = -(int64_t)EINVAL;
    } else {
        size_t kept = 0;
        for (size_t i = 0; i < cee_win_variable_count; i++) {
            const cee_win_variable *v = &cee_win_variables[i];
            if (!cee_win_same_name(v->name, v->name_length, wide, n)) cee_win_variables[kept++] = *v;
        }
        cee_win_variable_count = kept;
    }
    cee_win_variables_leave();
    return result;
}

int64_t ceesafe_host_env_list(uint8_t const **names, uint64_t *name_lengths, uint8_t const **values,
                              uint64_t *value_lengths, uint64_t capacity) {
    cee_win_read_variables();
    cee_win_variables_enter();
    uint64_t count = (uint64_t)cee_win_variable_count;
    if (count <= capacity) {
        for (size_t i = 0; i < cee_win_variable_count; i++) {
            const cee_win_variable *v = &cee_win_variables[i];
            names[i] = (const uint8_t *)v->entry;
            name_lengths[i] = (uint64_t)v->entry_name_length;
            values[i] = (const uint8_t *)v->value;
            value_lengths[i] = (uint64_t)v->value_length;
        }
    }
    cee_win_variables_leave();
    return (int64_t)count;
}
#elif defined(CEE_COSMOOS) || defined(COSMO_AF_INET)
/* CosmoOS has no process environment to change or list (ADR 0367 §2.5). */
int64_t ceesafe_host_env_set(uint8_t const *name, uint64_t name_length, uint8_t const *value, uint64_t value_length) {
    (void)name; (void)name_length; (void)value; (void)value_length;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_env_remove(uint8_t const *name, uint64_t name_length) {
    (void)name; (void)name_length;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_env_list(uint8_t const **names, uint64_t *name_lengths, uint8_t const **values,
                              uint64_t *value_lengths, uint64_t capacity) {
    (void)names; (void)name_lengths; (void)values; (void)value_lengths; (void)capacity;
    return -(int64_t)EOPNOTSUPP;
}
#else
static char **cee_env_table;    /* the runtime's array, once a change has made one; never freed */
static size_t cee_env_capacity; /* its slots, the NULL that ends it included */

/* Every array and every text the runtime has made, each linked to the one made before it, so that what is kept for
   the process's life stays reachable from here: a leak check (LeakSanitizer, Valgrind) finds them all in use. */
struct cee_env_array {
    struct cee_env_array *previous;
    char *slots[];
};
struct cee_env_text {
    struct cee_env_text *previous;
    char text[];
};
static struct cee_env_array *cee_env_arrays;
static struct cee_env_text *cee_env_texts;

/* The length of the name of `entry` ("NAME=VALUE"); the whole entry when it has no "=". */
static size_t cee_env_entry_name(const char *entry) {
    const char *equals = strchr(entry, '=');
    return equals != NULL ? (size_t)(equals - entry) : strlen(entry);
}

/* The index of the first entry of `table` named `name`, or -1. */
static ptrdiff_t cee_env_find(char **table, uint8_t const *name, uint64_t name_length) {
    for (ptrdiff_t i = 0; table != NULL && table[i] != NULL; i++) {
        if (cee_env_entry_name(table[i]) == name_length && memcmp(table[i], name, (size_t)name_length) == 0) return i;
    }
    return -1;
}

/* A new array of the runtime's with the entries of `table` that `keep` keeps, and room for `more` beyond them, put in
   `environ` by one atomic store; false if there is no memory. Under cee_env_lock. The array it replaces is not freed:
   a reader may be walking it. */
static bool cee_env_replace(char **table, uint8_t const *drop, uint64_t drop_length, size_t more) {
    size_t count = 0;
    while (table != NULL && table[count] != NULL) count++;
    size_t capacity = (count + more + 1u) * 2u;
    if (capacity < 32u) capacity = 32u;
    struct cee_env_array *array =
        (struct cee_env_array *)calloc(1u, sizeof(struct cee_env_array) + capacity * sizeof(char *));
    if (array == NULL) return false;
    array->previous = cee_env_arrays;
    cee_env_arrays = array;
    char **made = array->slots;
    size_t kept = 0;
    for (size_t i = 0; i < count; i++) {
        if (drop != NULL && cee_env_entry_name(table[i]) == drop_length &&
            memcmp(table[i], drop, (size_t)drop_length) == 0) {
            continue;
        }
        made[kept++] = table[i];
    }
    cee_env_table = made;
    cee_env_capacity = capacity;
    __atomic_store_n(&environ, made, __ATOMIC_RELEASE);
    return true;
}

int64_t ceesafe_host_env_set(uint8_t const *name, uint64_t name_length, uint8_t const *value, uint64_t value_length) {
    if (!cee_env_name_ok(name, name_length) || !cee_env_value_ok(value, value_length)) return -(int64_t)EINVAL;
    if (value_length > (uint64_t)SIZE_MAX - sizeof(struct cee_env_text) - name_length - 2u) return -(int64_t)ENOMEM;
    struct cee_env_text *kept =
        (struct cee_env_text *)malloc(sizeof(struct cee_env_text) + (size_t)(name_length + value_length + 2u));
    if (kept == NULL) return -(int64_t)ENOMEM;
    char *entry = kept->text;
    memcpy(entry, name, (size_t)name_length);
    entry[name_length] = '=';
    if (value_length > 0u) memcpy(entry + name_length + 1u, value, (size_t)value_length);
    entry[name_length + 1u + value_length] = 0;
    int64_t result = 0;
    cee_env_enter();
    char **table = __atomic_load_n(&environ, __ATOMIC_ACQUIRE);
    if (table != cee_env_table && !cee_env_replace(table, NULL, 0u, 1u)) {
        result = -(int64_t)ENOMEM; /* the first change copies the array the program started with */
    } else {
        table = cee_env_table;
        ptrdiff_t at = cee_env_find(table, name, name_length);
        if (at < 0) {
            size_t count = 0;
            while (table[count] != NULL) count++;
            if (count + 1u >= cee_env_capacity) {
                if (!cee_env_replace(table, NULL, 0u, 1u)) result = -(int64_t)ENOMEM;
                table = cee_env_table;
            }
            if (result == 0) {
                /* The slot after it is NULL already: the array is zeroed past its entries, and never shrinks in place. */
                __atomic_store_n(&table[count], entry, __ATOMIC_RELEASE);
            }
        } else {
            __atomic_store_n(&table[at], entry, __ATOMIC_RELEASE);
        }
    }
    if (result == 0) {
        kept->previous = cee_env_texts;
        cee_env_texts = kept;
    }
    cee_env_leave();
    if (result != 0) free(kept);
    return result;
}

int64_t ceesafe_host_env_remove(uint8_t const *name, uint64_t name_length) {
    if (!cee_env_name_ok(name, name_length)) return -(int64_t)EINVAL;
    int64_t result = 0;
    cee_env_enter();
    char **table = __atomic_load_n(&environ, __ATOMIC_ACQUIRE);
    if (cee_env_find(table, name, name_length) >= 0 && !cee_env_replace(table, name, name_length, 0u)) {
        result = -(int64_t)ENOMEM;
    }
    cee_env_leave();
    return result;
}

int64_t ceesafe_host_env_list(uint8_t const **names, uint64_t *name_lengths, uint8_t const **values,
                              uint64_t *value_lengths, uint64_t capacity) {
    cee_env_enter();
    char **table = __atomic_load_n(&environ, __ATOMIC_ACQUIRE);
    uint64_t count = 0;
    for (size_t i = 0; table != NULL && table[i] != NULL; i++) {
        const char *entry = table[i];
        size_t name = cee_env_entry_name(entry);
        if (entry[name] != '=') continue; /* no value: getenv never finds it either */
        bool earlier = false;             /* getenv finds the first of two with one name */
        for (size_t j = 0; j < i && !earlier; j++) {
            earlier = cee_env_entry_name(table[j]) == name && memcmp(table[j], entry, name) == 0;
        }
        if (earlier) continue;
        if (count < capacity) {
            names[count] = (const uint8_t *)entry;
            name_lengths[count] = (uint64_t)name;
            values[count] = (const uint8_t *)entry + name + 1u;
            value_lengths[count] = (uint64_t)strlen(entry + name + 1u);
        }
        count++;
    }
    cee_env_leave();
    return (int64_t)count;
}
#endif

/* 0: nothing there; 1: a file; 2: a directory; 3: something else. Symbolic links are followed. */
int64_t ceesafe_host_path_kind(uint8_t const *path, uint64_t length) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
#ifdef _WIN32
    struct _stat64 st;
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -(int64_t)EINVAL;
    if (_wstat64(wide, &st) != 0) return errno == ENOENT ? 0 : -(int64_t)errno;
    unsigned type = (unsigned)st.st_mode & _S_IFMT;
    return type == _S_IFDIR ? 2 : type == _S_IFREG ? 1 : 3;
#else
    struct stat st;
    if (stat(name, &st) != 0) return errno == ENOENT || errno == ENOTDIR ? 0 : -(int64_t)errno;
#ifdef COSMO_AF_INET
    /* CosmoOS's S_ISDIR and S_ISREG test the record's DT_* type, st_type, not st_mode (its sys/stat.h). */
    return S_ISDIR(st.st_type) ? 2 : S_ISREG(st.st_type) ? 1 : 3;
#else
    return S_ISDIR(st.st_mode) ? 2 : S_ISREG(st.st_mode) ? 1 : 3;
#endif
#endif
}

int64_t ceesafe_host_dir_create(uint8_t const *path, uint64_t length) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
#ifdef _WIN32
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -(int64_t)EINVAL;
    return _wmkdir(wide) == 0 ? 0 : -(int64_t)errno;
#else
    return mkdir(name, 0777) == 0 ? 0 : -(int64_t)errno;
#endif
}

#ifdef _WIN32
/* ceesafec's `embed` (ADR 0087 §2.8) on Windows: the POSIX calls its sources make, which rt.h names here. Paths are
 * UTF-8, as every CeeSafe string, so they go through the wide calls (CreateFileW, GetFinalPathNameByHandleW), never
 * the ANSI code page's. */

/* The final path of the open handle `h` (every symbolic link and junction resolved) as UTF-8 into `resolved`, which
 * holds 4,096 bytes: without the `\\?\` prefix the call adds, and `\\?\UNC\server\share` as `\\server\share`. NULL
 * if it does not fit or is not valid UTF-16. */
static char *cee_win_final_path(HANDLE h, char *resolved) {
    wchar_t final[4104];
    DWORD n = GetFinalPathNameByHandleW(h, final, 4104, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (n == 0 || n >= 4104) return NULL;
    const wchar_t *start = final;
    int prefix = 0;
    if (wcsncmp(final, L"\\\\?\\UNC\\", 8) == 0) {
        start = final + 8;
        resolved[0] = '\\';
        resolved[1] = '\\';
        prefix = 2;
    } else if (wcsncmp(final, L"\\\\?\\", 4) == 0) {
        start = final + 4;
    }
    int m = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, start, -1, resolved + prefix, 4096 - prefix, NULL, NULL);
    return m > 0 ? resolved : NULL;
}

/* realpath(3): the final path of the file or directory at `path` (FILE_FLAG_BACKUP_SEMANTICS opens a directory too,
 * and no access is asked), as `C:\dir\name` or `\\server\share\name`. */
char *ceesafe_win_realpath(const char *path, char *resolved) {
    wchar_t wide[4104];
    if (!cee_win_wide(path, wide, 4104)) return NULL;
    HANDLE h = CreateFileW(wide, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    char *result = cee_win_final_path(h, resolved);
    CloseHandle(h);
    return result;
}

/* uname(3): only the system's name, the first member of a struct utsname, which is "Windows". */
int32_t ceesafe_win_uname(uint8_t *name) {
    memcpy(name, "Windows", 8);
    return 0;
}

/* openat(2) of the absolute `path`, for reading: a descriptor only for a regular file on a disk (no directory, pipe,
 * console or device), so the caller need not ask what it opened. `directory` and `flags` are not used. */
int32_t ceesafe_win_openat(int32_t directory, char const *path, int32_t flags, ...) {
    (void)directory;
    (void)flags;
    wchar_t wide[4104];
    if (!cee_win_wide(path, wide, 4104)) {
        errno = EINVAL;
        return -1;
    }
    HANDLE h = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        errno = ENOENT;
        return -1;
    }
    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileType(h) != FILE_TYPE_DISK || !GetFileInformationByHandle(h, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        CloseHandle(h);
        errno = EINVAL;
        return -1;
    }
    int fd = _open_osfhandle((intptr_t)h, _O_RDONLY | _O_BINARY);
    if (fd < 0) {
        CloseHandle(h);
        return -1;
    }
    return fd;
}

/* fcntl(2) with F_GETPATH (50) only, as macOS has it: the descriptor's final path, as UTF-8, into the `char *`
 * argument, which holds 4,096 bytes. */
int32_t ceesafe_win_fcntl(int32_t fd, int32_t command, ...) {
    if (command != 50) {
        errno = EINVAL;
        return -1;
    }
    va_list arguments;
    va_start(arguments, command);
    char *buffer = va_arg(arguments, char *);
    va_end(arguments);
    intptr_t h = _get_osfhandle(fd);
    if (h == -1 || cee_win_final_path((HANDLE)h, buffer) == NULL) {
        errno = EBADF;
        return -1;
    }
    return 0;
}

/* readlink(2), which ceesafec calls on Linux only: Windows has no /proc. */
ptrdiff_t ceesafe_win_readlink(char const *path, char *buffer, size_t size) {
    (void)path;
    (void)buffer;
    (void)size;
    errno = ENOSYS;
    return -1;
}

/* pread(2): up to `size` bytes at `offset`, without moving the descriptor's position (through a second handle, as
 * ceesafe_fd_read_at). */
ptrdiff_t ceesafe_win_pread(int32_t fd, uint8_t *buffer, size_t size, int64_t offset) {
    int failure = 0;
    HANDLE second = cee_win_positional(fd, false, &failure);
    if (second == INVALID_HANDLE_VALUE) {
        errno = failure;
        return -1;
    }
    OVERLAPPED at;
    memset(&at, 0, sizeof at);
    at.Offset = (DWORD)((uint64_t)offset & 0xFFFFFFFFu);
    at.OffsetHigh = (DWORD)((uint64_t)offset >> 32);
    DWORD wanted = size > 0x40000000u ? 0x40000000u : (DWORD)size;
    DWORD got = 0;
    BOOL ok = ReadFile(second, buffer, wanted, &got, &at);
    DWORD error = ok ? 0 : GetLastError();
    (void)CloseHandle(second);
    if (!ok) {
        if (error == ERROR_HANDLE_EOF) return 0;
        errno = EIO;
        return -1;
    }
    return (ptrdiff_t)got;
}

/* getpid(2). */
int32_t ceesafe_win_getpid(void) {
    return (int32_t)GetCurrentProcessId();
}

/* The calls of ceesafec's interface-record cache (ADR 0082 §2.7), which reads and writes no record on Windows (it
 * cannot read owners and modes there): each fails (ENOSYS), and syscall, which ceesafec makes on macOS only, too. */
int32_t ceesafe_win_fstat(int32_t fd, uint8_t *buffer) {
    (void)fd;
    (void)buffer;
    errno = ENOSYS;
    return -1;
}

ptrdiff_t ceesafe_win_pwrite(int32_t fd, uint8_t const *buffer, size_t size, int64_t offset) {
    (void)fd;
    (void)buffer;
    (void)size;
    (void)offset;
    errno = ENOSYS;
    return -1;
}

int32_t ceesafe_win_renameat(int32_t from_directory, char const *from, int32_t to_directory, char const *to) {
    (void)from_directory;
    (void)from;
    (void)to_directory;
    (void)to;
    errno = ENOSYS;
    return -1;
}

int32_t ceesafe_win_unlinkat(int32_t directory, char const *path, int32_t flags) {
    (void)directory;
    (void)path;
    (void)flags;
    errno = ENOSYS;
    return -1;
}

int32_t ceesafe_win_syscall(int32_t number, ...) {
    (void)number;
    errno = ENOSYS;
    return -1;
}
#endif

/* `File.rename(from, to)` (ADR 0075 §2.1): replaces `to` atomically where the system can. */
int64_t ceesafe_host_rename(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength) {
    char source[4096];
    char target[4096];
    if (!ceesafe_c_path(ceesafe_host_text(from, fromLength), source)) return -(int64_t)EINVAL;
    if (!ceesafe_c_path(ceesafe_host_text(to, toLength), target)) return -(int64_t)EINVAL;
#ifdef _WIN32
    wchar_t wide_source[4096];
    wchar_t wide_target[4096];
    if (!cee_win_path(source, wide_source) || !cee_win_path(target, wide_target)) return -(int64_t)EINVAL;
    if (MoveFileExW(wide_source, wide_target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 0;
    DWORD error = GetLastError();
    return -(int64_t)(error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? ENOENT
                      : error == ERROR_ACCESS_DENIED                                   ? EACCES
                                                                                       : EIO);
#else
    return rename(source, target) == 0 ? 0 : -(int64_t)errno;
#endif
}

/* `File.link(existing, new)` (ADR 0255): `made` becomes a second name of the file `existing` names; an existing
   `made` is never replaced (EEXIST). A refusal for a directory is EISDIR on every host (POSIX says EPERM, Windows
   ERROR_ACCESS_DENIED), and a file system without hard links is EOPNOTSUPP. */
int64_t ceesafe_host_link(uint8_t const *existing, uint64_t existingLength, uint8_t const *made, uint64_t madeLength) {
    char source[4096];
    char target[4096];
    if (!ceesafe_c_path(ceesafe_host_text(existing, existingLength), source)) return -(int64_t)EINVAL;
    if (!ceesafe_c_path(ceesafe_host_text(made, madeLength), target)) return -(int64_t)EINVAL;
#ifdef _WIN32
    wchar_t wide_source[4096];
    wchar_t wide_target[4096];
    if (!cee_win_path(source, wide_source) || !cee_win_path(target, wide_target)) return -(int64_t)EINVAL;
    if (CreateHardLinkW(wide_target, wide_source, NULL)) return 0;
    DWORD error = GetLastError();
    if (error == ERROR_ACCESS_DENIED) {
        DWORD attributes = GetFileAttributesW(wide_source);
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return -(int64_t)EISDIR;
        }
    }
    if (error == ERROR_INVALID_FUNCTION || error == ERROR_NOT_SUPPORTED) return -(int64_t)EOPNOTSUPP;
    if (error == ERROR_TOO_MANY_LINKS) return -(int64_t)EMLINK;
    return -(int64_t)cee_win_errno(error);
#else
    if (link(source, target) == 0) return 0;
    int error = errno;
    if (error == EPERM || error == EACCES) {
        struct stat st;
        if (stat(source, &st) == 0 && S_ISDIR(CEE_ST_FMT(st))) return -(int64_t)EISDIR;
    }
    return -(int64_t)error;
#endif
}

/* `File.clone(from, to)` and `File.copy(from, to)` (ADR 0303). `to` must not exist (EEXIST); `from` must be a regular
   file, not followed if it is a symbolic link (EINVAL otherwise). A clone is copy-on-write: macOS `clonefile` (APFS),
   Linux `ioctl(FICLONE)` (btrfs, XFS, bcachefs); a file system that cannot, or `to` on another volume, is EOPNOTSUPP
   with nothing left at `to`. A copy clones where it can, else copies the data in the kernel (`fcopyfile`,
   `copy_file_range`), else by reading and writing; its permissions are a created file's (0666 less the umask) and on
   failure nothing is left at `to`; `*copied` is the file's length. Windows: EOPNOTSUPP for now (a later step). */
#if !defined(_WIN32)
#if defined(__APPLE__)
#include <copyfile.h>
#include <sys/clonefile.h>
#elif defined(__linux__)
#include <sys/ioctl.h>
#define CEE_FICLONE 0x40049409u /* _IOW(0x94, 9, int), linux/fs.h */
#endif

/* `from`'s status, refusing anything but a regular file (a symbolic link is not followed). */
static int64_t cee_clone_source(char const *source, struct stat *st) {
    if (lstat(source, st) != 0) return -(int64_t)errno;
    return S_ISREG(CEE_ST_FMT(*st)) ? 0 : -(int64_t)EINVAL;
}

#if defined(__linux__) || defined(__APPLE__)
static int64_t cee_clone_unsupported(int error) {
    return -(int64_t)(error == ENOTSUP || error == EOPNOTSUPP || error == EXDEV || error == ENOTTY ||
                              error == EINVAL || error == ENOSYS
                          ? EOPNOTSUPP
                          : error);
}
#endif

#if defined(__linux__)
/* `to`, open for writing, made a clone of `from`'s data: 0, or a negative errno. */
static int64_t cee_ficlone(int from, int to) {
    return ioctl(to, CEE_FICLONE, from) == 0 ? 0 : cee_clone_unsupported(errno);
}
#endif
#endif

int64_t ceesafe_host_fs_clone(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength) {
    char source[4096];
    char target[4096];
    if (!ceesafe_c_path(ceesafe_host_text(from, fromLength), source)) return -(int64_t)EINVAL;
    if (!ceesafe_c_path(ceesafe_host_text(to, toLength), target)) return -(int64_t)EINVAL;
#if defined(_WIN32)
    return -(int64_t)EOPNOTSUPP;
#else
    struct stat st;
    int64_t status = cee_clone_source(source, &st);
    if (status != 0) return status;
#if defined(__APPLE__)
    if (clonefile(source, target, CLONE_NOFOLLOW | CLONE_NOOWNERCOPY) == 0) return 0;
    return errno == EEXIST ? -(int64_t)EEXIST : cee_clone_unsupported(errno);
#elif defined(__linux__)
    int in = open(source, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (in < 0) return -(int64_t)errno;
    int out = open(target, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, st.st_mode & 07777);
    if (out < 0) {
        int error = errno;
        close(in);
        return -(int64_t)error;
    }
    status = cee_ficlone(in, out);
    close(in);
    if (close(out) != 0 && status == 0) status = -(int64_t)errno;
    if (status != 0) unlink(target);
    return status;
#else
    return -(int64_t)EOPNOTSUPP;
#endif
#endif
}

int64_t ceesafe_host_fs_copy(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength,
                             uint64_t *copied) {
    char source[4096];
    char target[4096];
    *copied = 0;
    if (!ceesafe_c_path(ceesafe_host_text(from, fromLength), source)) return -(int64_t)EINVAL;
    if (!ceesafe_c_path(ceesafe_host_text(to, toLength), target)) return -(int64_t)EINVAL;
#if defined(_WIN32)
    return -(int64_t)EOPNOTSUPP;
#else
    struct stat st;
    int64_t status = cee_clone_source(source, &st);
    if (status != 0) return status;
    int in = open(source, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (in < 0) return -(int64_t)errno;
    /* `to` created as File.create makes a file (0666 less the umask): its mode is what a clone gets too. */
    int out = open(target, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    if (out < 0) {
        int error = errno;
        close(in);
        return -(int64_t)error;
    }
    struct stat made;
    if (fstat(out, &made) != 0) made.st_mode = 0644;
    status = -(int64_t)EOPNOTSUPP;
#if defined(__APPLE__)
    close(out);
    unlink(target);
    if (clonefile(source, target, CLONE_NOFOLLOW | CLONE_NOOWNERCOPY) == 0) {
        status = chmod(target, made.st_mode & 07777) == 0 ? 0 : -(int64_t)errno;
        out = -1;
    } else {
        out = open(target, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (out < 0) {
            int error = errno;
            close(in);
            return -(int64_t)error;
        }
        status = fcopyfile(in, out, NULL, COPYFILE_DATA) == 0 ? 0 : -(int64_t)errno;
    }
#elif defined(__linux__)
    status = cee_ficlone(in, out);
    if (status != 0) {
        status = 0;
        int kernel = 1;
        char *block = NULL;
        for (;;) {
            ssize_t n = -1;
            if (kernel) {
                n = copy_file_range(in, NULL, out, NULL, 1u << 30, 0);
                if (n < 0 && (errno == ENOSYS || errno == EXDEV || errno == EINVAL || errno == EOPNOTSUPP) &&
                    lseek(out, 0, SEEK_CUR) == 0) {
                    kernel = 0;
                    continue;
                }
            } else {
                if (block == NULL && (block = (char *)malloc(1u << 20)) == NULL) {
                    status = -(int64_t)ENOMEM;
                    break;
                }
                n = read(in, block, 1u << 20);
                for (ssize_t done = 0; n > 0 && done < n;) {
                    ssize_t w = write(out, block + done, (size_t)(n - done));
                    if (w < 0) {
                        if (errno == EINTR) continue;
                        n = -1;
                        break;
                    }
                    done += w;
                }
            }
            if (n == 0) break;
            if (n < 0) {
                if (errno == EINTR) continue;
                status = -(int64_t)errno;
                break;
            }
        }
        free(block);
    }
#elif defined(CEE_COSMOOS)
    /* CosmoOS has no clone and no copy in its kernel (ADR 0437): read and written, a mebibyte at a time. */
    {
        char *block = (char *)malloc(1u << 20);
        status = block == NULL ? -(int64_t)ENOMEM : 0;
        while (status == 0) {
            ssize_t n = read(in, block, 1u << 20);
            if (n == 0) break;
            if (n < 0) {
                if (errno == EINTR) continue;
                status = -(int64_t)errno;
                break;
            }
            for (ssize_t done = 0; done < n;) {
                ssize_t w = write(out, block + done, (size_t)(n - done));
                if (w < 0 && errno == EINTR) continue;
                if (w <= 0) {
                    status = -(int64_t)(w < 0 ? errno : EIO);
                    break;
                }
                done += w;
            }
        }
        free(block);
    }
#endif
    close(in);
    if (out >= 0 && close(out) != 0 && status == 0) status = -(int64_t)errno;
    if (status != 0) {
        unlink(target);
        return status;
    }
    *copied = (uint64_t)st.st_size;
    return 0;
#endif
}

/* `Directory.space(path)` (ADR 0077): the bytes of the volume holding `path`: total, free, and available to an
   unprivileged process. */
int64_t ceesafe_host_space(uint8_t const *path, uint64_t length, uint64_t *total, uint64_t *free, uint64_t *available) {
    char name[4096];
    *total = 0;
    *free = 0;
    *available = 0;
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
#ifdef _WIN32
    ULARGE_INTEGER avail, size, unused;
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -(int64_t)EINVAL;
    DWORD attributes = GetFileAttributesW(wide);
    if (attributes == INVALID_FILE_ATTRIBUTES) return -(int64_t)ENOENT;
    if (!GetDiskFreeSpaceExW(wide, &avail, &size, &unused)) return -(int64_t)EIO;
    *total = size.QuadPart;
    *free = unused.QuadPart;
    *available = avail.QuadPart;
    return 0;
#elif defined(CEE_COSMOOS) /* no statvfs (ADR 0330 §2.2) */
    (void)name;
    *total = 0;
    *free = 0;
    *available = 0;
    return -(int64_t)EOPNOTSUPP;
#else
    struct statvfs st;
    int r;
    do {
        r = statvfs(name, &st);
    } while (r < 0 && errno == EINTR);
    if (r < 0) return -(int64_t)errno;
    uint64_t unit = st.f_frsize != 0 ? (uint64_t)st.f_frsize : (uint64_t)st.f_bsize;
    *total = (uint64_t)st.f_blocks * unit;
    *free = (uint64_t)st.f_bfree * unit;
    *available = (uint64_t)st.f_bavail * unit;
    return 0;
#endif
}

/* `ProcessLimits.openFiles()` (ADR 0104): the soft and hard limits on open descriptors, UINT64_MAX when unlimited.
   Windows' handles have no count limit. */
int64_t ceesafe_host_open_files(uint64_t *current, uint64_t *maximum) {
    *current = 0;
    *maximum = 0;
#ifdef _WIN32
    *current = UINT64_MAX;
    *maximum = UINT64_MAX;
    return 0;
#elif defined(CEE_HAVE_RLIMIT)
    struct rlimit limit;
    if (getrlimit(RLIMIT_NOFILE, &limit) != 0) return -(int64_t)errno;
    *current = limit.rlim_cur == RLIM_INFINITY ? UINT64_MAX : (uint64_t)limit.rlim_cur;
    *maximum = limit.rlim_max == RLIM_INFINITY ? UINT64_MAX : (uint64_t)limit.rlim_max;
    return 0;
#else
    return -(int64_t)EOPNOTSUPP;
#endif
}

/* `ProcessLimits.raiseOpenFiles(to)` (ADR 0104): raises the soft limit to `to`, at most the hard limit and, on Apple
   systems, `kern.maxfilesperproc` (older releases refuse more than OPEN_MAX: then that). Never lowers it. `now` is the
   soft limit afterwards. */
int64_t ceesafe_host_raise_open_files(uint64_t to, uint64_t *now) {
    *now = 0;
#ifdef _WIN32
    (void)to;
    *now = UINT64_MAX;
    return 0;
#elif defined(CEE_HAVE_RLIMIT)
    struct rlimit limit;
    if (getrlimit(RLIMIT_NOFILE, &limit) != 0) return -(int64_t)errno;
    uint64_t current = limit.rlim_cur == RLIM_INFINITY ? UINT64_MAX : (uint64_t)limit.rlim_cur;
    uint64_t maximum = limit.rlim_max == RLIM_INFINITY ? UINT64_MAX : (uint64_t)limit.rlim_max;
    *now = current;
    uint64_t target = to < maximum ? to : maximum;
#if defined(__APPLE__)
    int cap = 0;
    size_t size = sizeof cap;
    if (sysctlbyname("kern.maxfilesperproc", &cap, &size, NULL, 0) == 0 && cap > 0 && target > (uint64_t)cap) {
        target = (uint64_t)cap;
    }
#endif
    if (target <= current) return 0;
    limit.rlim_cur = (rlim_t)target;
    if (setrlimit(RLIMIT_NOFILE, &limit) != 0) {
        int error = errno;
#if defined(__APPLE__)
        if (error == EINVAL && target > (uint64_t)OPEN_MAX && current < (uint64_t)OPEN_MAX) {
            limit.rlim_cur = (rlim_t)OPEN_MAX;
            if (setrlimit(RLIMIT_NOFILE, &limit) == 0) {
                *now = (uint64_t)OPEN_MAX;
                return 0;
            }
        }
#endif
        return -(int64_t)error;
    }
    *now = target;
    return 0;
#else
    (void)to;
    return -(int64_t)EOPNOTSUPP;
#endif
}

/* `ProcessMemory.disableTransparentHugePages()` (ADR 0284): Linux `prctl(PR_SET_THP_DISABLE, 1)` (since 3.15), so
   neither khugepaged nor a page fault backs this process's anonymous memory with transparent huge pages; its threads
   share the setting and its children inherit it. 1 once the process is out; 0 where the system has no transparent
   huge pages to opt out of; negated errno on failure. */
int64_t ceesafe_host_disable_huge_pages(void) {
#if defined(__linux__)
#ifndef PR_SET_THP_DISABLE
#define PR_SET_THP_DISABLE 41
#endif
    if (prctl(PR_SET_THP_DISABLE, 1, 0, 0, 0) != 0) return -(int64_t)errno;
    return 1;
#else
    return 0;
#endif
}

/* `File.modified(path)` (ADR 0077): the last modification time, as seconds and nanoseconds since 1970. */
int64_t ceesafe_host_modified(uint8_t const *path, uint64_t length, int64_t *seconds, uint32_t *nanoseconds) {
    char name[4096];
    *seconds = 0;
    *nanoseconds = 0;
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
#ifdef _WIN32
    struct _stat64 st;
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -(int64_t)EINVAL;
    if (_wstat64(wide, &st) != 0) return -(int64_t)errno;
    *seconds = (int64_t)st.st_mtime;
#else
    struct stat st;
    if (stat(name, &st) != 0) return -(int64_t)errno;
#if defined(__APPLE__)
    *seconds = (int64_t)st.st_mtimespec.tv_sec;
    *nanoseconds = (uint32_t)st.st_mtimespec.tv_nsec;
#elif defined(CEE_COSMOOS)
    *seconds = (int64_t)(st.st_mtime_ns / 1000000000u);
    *nanoseconds = (uint32_t)(st.st_mtime_ns % 1000000000u);
#else
    *seconds = (int64_t)st.st_mtim.tv_sec;
    *nanoseconds = (uint32_t)st.st_mtim.tv_nsec;
#endif
#endif
    return 0;
}

/* `f.modified()` (ADR 0078 §3): the open file's last modification time (fstat), so it describes the file that is
   read, whatever the path names now. `file` is a File, whose first field is its descriptor. */
int64_t ceesafe_host_file_modified(void const *file, int64_t *seconds, uint32_t *nanoseconds) {
    int fd = *(const int32_t *)file;
    *seconds = 0;
    *nanoseconds = 0;
#ifdef _WIN32
    struct _stat64 st;
    if (_fstat64(fd, &st) != 0) return -(int64_t)errno;
    *seconds = (int64_t)st.st_mtime;
#else
    struct stat st;
    if (fstat(fd, &st) != 0) return -(int64_t)errno;
#if defined(__APPLE__)
    *seconds = (int64_t)st.st_mtimespec.tv_sec;
    *nanoseconds = (uint32_t)st.st_mtimespec.tv_nsec;
#elif defined(CEE_COSMOOS)
    *seconds = (int64_t)(st.st_mtime_ns / 1000000000u);
    *nanoseconds = (uint32_t)(st.st_mtime_ns % 1000000000u);
#else
    *seconds = (int64_t)st.st_mtim.tv_sec;
    *nanoseconds = (uint32_t)st.st_mtim.tv_nsec;
#endif
#endif
    return 0;
}

/* `f.kind()` (ADR 0078 §3): 1 a regular file, 2 a directory, 3 anything else, or a negated errno. */
int64_t ceesafe_host_file_kind(void const *file) {
    return cee_fd_kind(*(const int32_t *)file);
}

#if defined(CEE_COSMOOS)
/* ADR 0433: CosmoOS's SYS_file_lock(handle, op, start, length), called by its number so that older CosmoOS headers
   build the runtime. `op` is 0 to unlock, 1 for a shared lock, 2 for an exclusive one, as `kind` is here; with 4 the
   call waits, with 8 it only answers what kind of lock is in the way. */
#define CEE_COSMO_FILE_LOCK 123
#define CEE_COSMO_LOCK_WAIT 4u
#define CEE_COSMO_LOCK_TEST 8u
#endif

/* `f.lock`, `f.tryLock` and `f.unlock` (ADR 0220): an advisory lock on bytes start .. start + length - 1, which
   lib/std has checked (length > 0, the end within 2^63 - 1). 0 done, 1 a conflict met without waiting, or a negated
   errno. POSIX: an open-file-description lock where the kernel has one, so the lock is the File's and conflicts with
   the program's other Files; on EINVAL (a kernel without them) a process-associated fcntl lock, which is what other
   processes see either way (SQLite's own locks are of this kind). Windows: LockFileEx and UnlockFileEx on the
   descriptor's handle; a lock there never converts, and an unlock names exactly a range that was locked.
   CosmoOS: its own call, SYS_file_lock, whose locks are the open file's too (ADR 0433).
   CEESAFE_LOCK_RULES (ADR 0256) checks the call against the portable rules first: cee_lock_rules_begin below. */
static int64_t cee_host_lock(int fd, uint32_t kind, uint32_t wait, uint64_t start, uint64_t length) {
#ifdef _WIN32
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) return -(int64_t)EBADF;
    OVERLAPPED at;
    memset(&at, 0, sizeof at);
    at.Offset = (DWORD)(start & 0xFFFFFFFFu);
    at.OffsetHigh = (DWORD)(start >> 32);
    DWORD low = (DWORD)(length & 0xFFFFFFFFu);
    DWORD high = (DWORD)(length >> 32);
    if (kind == 0u) {
        if (UnlockFileEx(h, 0, low, high, &at)) return 0;
        DWORD code = GetLastError();
        return code == ERROR_NOT_LOCKED ? 0 : -(int64_t)cee_win_errno(code); /* as fcntl: nothing held is no error */
    }
    DWORD flags = (kind == 2u ? LOCKFILE_EXCLUSIVE_LOCK : 0u) | (wait ? 0u : LOCKFILE_FAIL_IMMEDIATELY);
    if (LockFileEx(h, flags, 0, low, high, &at)) return 0;
    DWORD code = GetLastError();
    if (!wait && (code == ERROR_LOCK_VIOLATION || code == ERROR_IO_PENDING)) return 1;
    return -(int64_t)cee_win_errno(code);
#elif defined(CEE_COSMOOS)
    /* ADR 0433: CosmoOS's SYS_file_lock, locks owned by the open file as F_OFD_SETLK's are. A kernel from before the
       call answers ENOSYS: Unsupported there, as before, since a lock that does not exclude would be worse than none
       (ADR 0330 §2.2). */
    long rc = cosmo_syscall4(CEE_COSMO_FILE_LOCK, fd, kind | (wait ? CEE_COSMO_LOCK_WAIT : 0u), start, length);
    if (rc == 0) return 0;
    if (!wait && rc == -(long)EAGAIN) return 1;
    return rc == -(long)ENOSYS ? -(int64_t)EOPNOTSUPP : (int64_t)rc;
#else
    struct flock lock;
    memset(&lock, 0, sizeof lock);
    lock.l_type = kind == 0u ? F_UNLCK : kind == 1u ? F_RDLCK : F_WRLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = (off_t)start;
    lock.l_len = (off_t)length;
    if (lock.l_start < 0 || (uint64_t)lock.l_start != start || lock.l_len <= 0 || (uint64_t)lock.l_len != length) {
        return -(int64_t)EINVAL; /* a 32-bit off_t (a 32-bit Linux without large-file offsets) cannot name the range */
    }
    int result;
#if defined(F_OFD_SETLK)
    /* A 32-bit off_t is refused by the kernel's open-file-description calls, which read a 64-bit struct flock. */
    if (sizeof(off_t) == 8) {
        lock.l_pid = 0; /* an open-file-description lock requires it */
        do {
            result = fcntl(fd, wait ? F_OFD_SETLKW : F_OFD_SETLK, &lock);
        } while (result < 0 && errno == EINTR);
        if (result == 0) return 0;
        if (errno != EINVAL) {
            return !wait && (errno == EAGAIN || errno == EACCES) ? 1 : -(int64_t)errno;
        }
    }
#endif
    do {
        result = fcntl(fd, wait ? F_SETLKW : F_SETLK, &lock);
    } while (result < 0 && errno == EINTR);
    if (result == 0) return 0;
    return !wait && (errno == EAGAIN || errno == EACCES) ? 1 : -(int64_t)errno;
#endif
}

/* ---- Portable lock rules (ADR 0256) -----------------------------------------------------------------------------
   With CEESAFE_LOCK_RULES set to `portable` or `strict`, the ranges each descriptor holds are kept here, and a call
   that breaks the portable contract (ADR 0220 §2.2) is answered 3 before the host is asked: a lock over the File's
   own (but, under `portable`, a conversion of exactly a held range), an unlock of a range not held as given, a test
   over the File's own. An unknown value answers 4. A shared lock on a File not open for reading, or an exclusive one
   on a File not open for writing, is EBADF, POSIX's answer, on Windows too. lib/std turns 3 and 4 into panics. */

typedef struct {
    uint64_t id;    /* this entry's number, which a call that reserved it names when it ends */
    uint64_t start; /* bytes start .. end - 1 */
    uint64_t end;
    int32_t fd;
    uint32_t kind;    /* 1 shared, 2 exclusive */
    uint32_t pending; /* reserved by a lock call that has not ended */
} cee_held_lock;

static cee_held_lock *cee_held;
static size_t cee_held_count;
static size_t cee_held_capacity;
static uint64_t cee_held_next = 1;
static int cee_lock_rules_value = -1; /* -1 not read yet; 0 off; 1 portable; 2 strict; 3 an unknown value */

#ifdef _WIN32
static SRWLOCK cee_held_guard = SRWLOCK_INIT;
static void cee_held_enter(void) { AcquireSRWLockExclusive(&cee_held_guard); }
static void cee_held_leave(void) { ReleaseSRWLockExclusive(&cee_held_guard); }
#else
/* A spin lock: what it guards is a scan of a short table, with no call that blocks. */
static char cee_held_guard;
static void cee_held_enter(void) {
    while (__atomic_test_and_set(&cee_held_guard, __ATOMIC_ACQUIRE)) {
    }
}
static void cee_held_leave(void) { __atomic_clear(&cee_held_guard, __ATOMIC_RELEASE); }
#endif

/* The rules, read from the environment at the first call; under cee_held_guard. */
static int cee_lock_rules_now(void) {
    if (cee_lock_rules_value < 0) {
        const char *text = getenv("CEESAFE_LOCK_RULES");
        cee_lock_rules_value = text == NULL || text[0] == 0      ? 0
                               : strcmp(text, "portable") == 0 ? 1
                               : strcmp(text, "strict") == 0   ? 2
                                                               : 3;
    }
    return cee_lock_rules_value;
}

static void cee_held_remove(size_t i) {
    cee_held[i] = cee_held[cee_held_count - 1];
    cee_held_count--;
}

/* Whether the descriptor may take a `kind` lock: 0, or -EBADF when its access does not allow it (POSIX's rule). A
   descriptor whose access cannot be asked is left to the host. */
#ifdef _WIN32
typedef LONG(WINAPI *cee_nt_query_file)(HANDLE, void *, void *, ULONG, int);
#endif
static int64_t cee_lock_access(int fd, uint32_t kind) {
#ifdef _WIN32
    static cee_nt_query_file query;
    if (query == NULL) {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        FARPROC found = ntdll != NULL ? GetProcAddress(ntdll, "NtQueryInformationFile") : NULL;
        if (found == NULL) return 0;
        memcpy(&query, &found, sizeof query);
    }
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) return -(int64_t)EBADF;
    struct {
        void *status;
        ULONG_PTR information;
    } io; /* IO_STATUS_BLOCK */
    ULONG access = 0;
    if (query(h, &io, &access, sizeof access, 8 /* FileAccessInformation */) != 0) return 0;
    if (kind == 1u && (access & 0x1u /* FILE_READ_DATA */) == 0) return -(int64_t)EBADF;
    if (kind == 2u && (access & 0x6u /* FILE_WRITE_DATA | FILE_APPEND_DATA */) == 0) return -(int64_t)EBADF;
    return 0;
#elif defined(F_GETFL) && defined(O_ACCMODE)
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0) return 0;
    int mode = flags & O_ACCMODE;
    if (kind == 1u && mode == O_WRONLY) return -(int64_t)EBADF;
    if (kind == 2u && mode == O_RDONLY) return -(int64_t)EBADF;
    return 0;
#else
    (void)fd;
    (void)kind;
    return 0;
#endif
}

/* Checks a lock (kind 1 or 2), unlock (0) or test (3 + kind) call against the rules. 0 go on: `*token` is 0 when the
   rules are off or for a test, else the entry a lock reserved or converts (to be ended by cee_lock_rules_end) or 0
   for an unlock, whose entry is gone; 3 refused; 4 an unknown value; or -EBADF (§2.2, 4). */
static int64_t cee_lock_rules_begin(int fd, uint32_t kind, uint64_t start, uint64_t length, uint64_t *token) {
    uint64_t end = start + length;
    *token = 0;
    cee_held_enter();
    int rules = cee_lock_rules_now();
    if (rules == 0 || rules == 3) {
        cee_held_leave();
        return rules == 0 ? 0 : 4;
    }
    if (kind == 0u) {
        for (size_t i = 0; i < cee_held_count; i++) {
            if (cee_held[i].fd == fd && cee_held[i].start == start && cee_held[i].end == end && !cee_held[i].pending) {
                cee_held_remove(i);
                cee_held_leave();
                return 0;
            }
        }
        cee_held_leave();
        return 3;
    }
    size_t same = SIZE_MAX;
    for (size_t i = 0; i < cee_held_count; i++) {
        if (cee_held[i].fd != fd || cee_held[i].end <= start || end <= cee_held[i].start) continue;
        if (kind <= 2u && rules == 1 && same == SIZE_MAX && cee_held[i].start == start && cee_held[i].end == end &&
            cee_held[i].kind != kind && !cee_held[i].pending) {
            same = i; /* a conversion, under `portable`, if nothing else overlaps */
            continue;
        }
        cee_held_leave();
        return 3;
    }
    if (kind > 2u) {
        cee_held_leave();
        return 0; /* a test that overlaps none of the File's own locks */
    }
    if (same != SIZE_MAX) {
        cee_held[same].pending = 1;
        *token = cee_held[same].id;
        cee_held_leave();
        int64_t access = cee_lock_access(fd, kind);
        if (access < 0) {
            cee_held_enter();
            for (size_t i = 0; i < cee_held_count; i++) {
                if (cee_held[i].id == *token) cee_held[i].pending = 0;
            }
            cee_held_leave();
        }
        return access;
    }
    if (cee_held_count == cee_held_capacity) {
        size_t capacity = cee_held_capacity == 0 ? 16 : cee_held_capacity * 2;
        cee_held_lock *grown = (cee_held_lock *)realloc(cee_held, capacity * sizeof *grown);
        if (grown == NULL) {
            cee_held_leave();
            return -(int64_t)ENOMEM;
        }
        cee_held = grown;
        cee_held_capacity = capacity;
    }
    uint64_t id = cee_held_next++;
    cee_held[cee_held_count++] = (cee_held_lock){ .id = id, .start = start, .end = end, .fd = fd, .kind = 0,
                                                  .pending = 1 };
    cee_held_leave();
    int64_t access = cee_lock_access(fd, kind);
    if (access < 0) {
        cee_held_enter();
        for (size_t i = 0; i < cee_held_count; i++) {
            if (cee_held[i].id == id) {
                cee_held_remove(i);
                break;
            }
        }
        cee_held_leave();
        return access;
    }
    *token = id;
    return 0;
}

/* Ends a lock call that cee_lock_rules_begin let through with `token`: the entry is held with `kind` if the host
   granted the lock, else a new entry is dropped and a converted one keeps its kind. */
static void cee_lock_rules_end(uint64_t token, uint32_t kind, int granted) {
    if (token == 0) return;
    cee_held_enter();
    for (size_t i = 0; i < cee_held_count; i++) {
        if (cee_held[i].id != token) continue;
        if (granted) {
            cee_held[i].kind = kind;
            cee_held[i].pending = 0;
        } else if (cee_held[i].kind == 0u) {
            cee_held_remove(i);
        } else {
            cee_held[i].pending = 0;
        }
        break;
    }
    cee_held_leave();
}

/* A File's drop: its descriptor's ranges go, so a later File given the same number starts with none. */
static void cee_lock_rules_forget(int32_t fd) {
    cee_held_enter();
    for (size_t i = 0; i < cee_held_count;) {
        if (cee_held[i].fd == fd) {
            cee_held_remove(i);
        } else {
            i++;
        }
    }
    cee_held_leave();
}

int64_t ceesafe_host_file_lock(void const *file, uint32_t kind, uint32_t wait, uint64_t start, uint64_t length) {
    int fd = *(const int32_t *)file;
    uint64_t token = 0;
    int64_t rules = cee_lock_rules_begin(fd, kind, start, length, &token);
    if (rules != 0) return rules;
    int64_t result = cee_host_lock(fd, kind, wait, start, length);
    if (kind != 0u) cee_lock_rules_end(token, kind, result == 0);
    return result;
}

/* `f.testLock(kind, start, length)` (ADR 0234): whether another holder's lock conflicts with a `kind` lock (1 shared,
   2 exclusive) on bytes start .. start + length - 1, which lib/std has checked. 0 none, 1 a shared lock conflicts, 2
   an exclusive one, or a negated errno. POSIX: F_OFD_GETLK where ceesafe_host_file_lock takes open-file-description
   locks (the File's own locks do not count, the program's other Files' do), falling back to F_GETLK on EINVAL as it
   does; nothing is taken. Windows has no such query: the lock is tried without waiting and, when taken, released at
   once (os_win.c's winCheckReservedLock), and for an exclusive request that fails a shared try tells a shared holder
   from an exclusive one; the File's own locks count there, since Windows never merges them. Under
   CEESAFE_LOCK_RULES (ADR 0256), a test over the File's own lock is 3. */
int64_t ceesafe_host_file_test_lock(void const *file, uint32_t kind, uint64_t start, uint64_t length) {
    int fd = *(const int32_t *)file;
    uint64_t token = 0;
    int64_t rules = cee_lock_rules_begin(fd, 3u + kind, start, length, &token);
    if (rules != 0) return rules;
#ifdef _WIN32
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) return -(int64_t)EBADF;
    OVERLAPPED at;
    DWORD low = (DWORD)(length & 0xFFFFFFFFu);
    DWORD high = (DWORD)(length >> 32);
    for (int pass = 0; pass < 2; pass++) {
        /* pass 0 tries the lock asked about; pass 1, after an exclusive try failed, a shared one */
        memset(&at, 0, sizeof at);
        at.Offset = (DWORD)(start & 0xFFFFFFFFu);
        at.OffsetHigh = (DWORD)(start >> 32);
        DWORD flags = LOCKFILE_FAIL_IMMEDIATELY | (pass == 0 && kind == 2u ? LOCKFILE_EXCLUSIVE_LOCK : 0u);
        if (LockFileEx(h, flags, 0, low, high, &at)) {
            memset(&at, 0, sizeof at);
            at.Offset = (DWORD)(start & 0xFFFFFFFFu);
            at.OffsetHigh = (DWORD)(start >> 32);
            (void)UnlockFileEx(h, 0, low, high, &at);
            return pass == 0 ? 0 : 1; /* pass 1 taken: the exclusive request met only shared locks */
        }
        DWORD code = GetLastError();
        if (code != ERROR_LOCK_VIOLATION && code != ERROR_IO_PENDING) return -(int64_t)cee_win_errno(code);
        if (pass == 1 || kind != 2u) return 2; /* a shared try failed: an exclusive lock is held */
    }
    return 2;
#elif defined(CEE_COSMOOS)
    /* ADR 0433: the kernel's answer is this function's: 0, or the kind of another open file's lock in the way. */
    long rc = cosmo_syscall4(CEE_COSMO_FILE_LOCK, fd, kind | CEE_COSMO_LOCK_TEST, start, length);
    return rc == -(long)ENOSYS ? -(int64_t)EOPNOTSUPP : (int64_t)rc;
#else
    struct flock lock;
    memset(&lock, 0, sizeof lock);
    lock.l_type = kind == 1u ? F_RDLCK : F_WRLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = (off_t)start;
    lock.l_len = (off_t)length;
    if (lock.l_start < 0 || (uint64_t)lock.l_start != start || lock.l_len <= 0 || (uint64_t)lock.l_len != length) {
        return -(int64_t)EINVAL; /* as ceesafe_host_file_lock: a 32-bit off_t cannot name the range */
    }
    int result = -1;
#if defined(F_OFD_SETLK) && defined(F_OFD_GETLK)
    if (sizeof(off_t) == 8) {
        struct flock ofd = lock;
        ofd.l_pid = 0; /* an open-file-description request requires it */
        result = fcntl(fd, F_OFD_GETLK, &ofd);
        if (result == 0) {
            return ofd.l_type == F_UNLCK ? 0 : ofd.l_type == F_RDLCK ? 1 : 2;
        }
        if (errno != EINVAL) return -(int64_t)errno;
    }
#endif
    result = fcntl(fd, F_GETLK, &lock);
    if (result != 0) return -(int64_t)errno;
    return lock.l_type == F_UNLCK ? 0 : lock.l_type == F_RDLCK ? 1 : 2;
#endif
}

/* `Console.isTerminal(stream)` (ADR 0221 §2.3): 1 if the stream is a terminal. On Windows only a console counts:
   GetConsoleMode fails for NUL, a pipe, a file and a serial port, which _isatty would call character devices. */
int64_t ceesafe_host_is_terminal(uint32_t stream) {
    if (stream > 2u) return 0;
#ifdef _WIN32
    DWORD which = stream == 0u ? STD_INPUT_HANDLE : stream == 1u ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE;
    HANDLE h = GetStdHandle(which);
    DWORD mode = 0;
    return h != NULL && h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode) ? 1 : 0;
#else
    return isatty((int)stream) ? 1 : 0;
#endif
}

/* `Console.terminalSize(stream)` (ADR 0468 §2.1): columns << 32 | rows of the terminal the stream is, or 0 when it is
   none or the terminal tells no size (0 by 0, as some pseudo-terminals give). Windows: the console's window, not its
   buffer, which may be longer. */
#if !defined(_WIN32) && !defined(CEE_COSMOOS)
#include <sys/ioctl.h>
#endif
int64_t ceesafe_host_terminal_size(uint32_t stream) {
    if (stream > 2u) return 0;
#if defined(CEE_COSMOOS)
    return 0;
#elif defined(_WIN32)
    DWORD which = stream == 0u ? STD_INPUT_HANDLE : stream == 1u ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE;
    HANDLE h = GetStdHandle(which);
    DWORD mode = 0;
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (h == NULL || h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &mode)) return 0;
    if (stream == 0u) {
        /* The input's handle has no screen: the console's active one is asked. */
        HANDLE screen = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                    OPEN_EXISTING, 0, NULL);
        if (screen == INVALID_HANDLE_VALUE) return 0;
        BOOL told = GetConsoleScreenBufferInfo(screen, &info);
        (void)CloseHandle(screen);
        if (!told) return 0;
    } else if (!GetConsoleScreenBufferInfo(h, &info)) {
        return 0;
    }
    if (info.srWindow.Right < info.srWindow.Left || info.srWindow.Bottom < info.srWindow.Top) return 0;
    return ((int64_t)(info.srWindow.Right - info.srWindow.Left + 1) << 32) |
           (int64_t)(info.srWindow.Bottom - info.srWindow.Top + 1);
#else
    struct winsize size;
    if (!isatty((int)stream) || ioctl((int)stream, TIOCGWINSZ, &size) != 0) return 0;
    if (size.ws_col == 0 || size.ws_row == 0) return 0;
    return ((int64_t)size.ws_col << 32) | (int64_t)size.ws_row;
#endif
}

/* `File.setPermissions(path, mode)` (ADR 0077): chmod. Windows has only the read-only attribute: it is set when the
   owner may not write (mode & 0200 clear). */
int64_t ceesafe_host_set_permissions(uint8_t const *path, uint64_t length, uint32_t mode) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
#ifdef _WIN32
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -(int64_t)EINVAL;
    return _wchmod(wide, (mode & 0200u) ? (_S_IREAD | _S_IWRITE) : _S_IREAD) == 0 ? 0 : -(int64_t)errno;
#else
    return chmod(name, (mode_t)(mode & 07777u)) == 0 ? 0 : -(int64_t)errno;
#endif
}

/* `Directory.sync(path)` (ADR 0075 §2.1): makes the directory's entries durable. Windows journals them, and a
   directory cannot be flushed there: 0 once the path is checked to be a directory. */
int64_t ceesafe_host_dir_sync(uint8_t const *path, uint64_t length) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
#ifdef _WIN32
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -(int64_t)EINVAL;
    DWORD attributes = GetFileAttributesW(wide);
    if (attributes == INVALID_FILE_ATTRIBUTES) return -(int64_t)ENOENT;
    return (attributes & FILE_ATTRIBUTE_DIRECTORY) ? 0 : -(int64_t)ENOTDIR;
#else
    int fd;
    do {
        fd = open(name, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) return -(int64_t)errno;
    cee_io_result r = ceesafe_fd_sync(fd, 1u);
    (void)ceesafe_fd_close(fd);
    return r.error != 0 ? -(int64_t)r.error : 0;
#endif
}

int64_t ceesafe_host_dir_remove(uint8_t const *path, uint64_t length) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
#ifdef _WIN32
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) return -(int64_t)EINVAL;
    return _wrmdir(wide) == 0 ? 0 : -(int64_t)errno;
#else
    return rmdir(name) == 0 ? 0 : -(int64_t)errno;
#endif
}

#ifdef _WIN32
/* A listing by _wfindfirst64: `name` holds the current entry's name as UTF-8 (260 UTF-16 units at most, so 780 bytes). */
typedef struct ceesafe_host_dir {
    intptr_t handle;
    struct _wfinddata64_t entry;
    int pending;
    char name[1024];
} ceesafe_host_dir;
#endif

/* An open directory listing, or NULL with *error set. Close it with ceesafe_host_dir_close. */
void *ceesafe_host_dir_open(uint8_t const *path, uint64_t length, int32_t *error) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) { *error = EINVAL; return NULL; }
#ifdef _WIN32
    size_t n = strlen(name);
    if (n + 3u > sizeof name) { *error = EINVAL; return NULL; }
    if (n > 0u && name[n - 1u] != '\\' && name[n - 1u] != '/') name[n++] = '\\';
    name[n++] = '*';
    name[n] = 0;
    wchar_t wide[4096];
    if (!cee_win_path(name, wide)) { *error = EINVAL; return NULL; }
    ceesafe_host_dir *d = (ceesafe_host_dir *)ceesafe_alloc(sizeof *d, CEE_ALLOC_SYSTEM);
    if (d == NULL) { *error = ENOMEM; return NULL; }
    d->handle = _wfindfirst64(wide, &d->entry);
    if (d->handle == -1) { *error = errno; ceesafe_free(d, CEE_ALLOC_SYSTEM); return NULL; }
    d->pending = 1;
    return d;
#else
    DIR *d = opendir(name);
    if (d == NULL) *error = errno;
    return d;
#endif
}

/* The next entry's name (valid until the next call), skipping "." and "..": 1, or 0 at the end. */
int64_t ceesafe_host_dir_next(void *dir, uint8_t const **name, uint64_t *length) {
    for (;;) {
        const char *entry;
#ifdef _WIN32
        ceesafe_host_dir *d = (ceesafe_host_dir *)dir;
        if (!d->pending) {
            if (_wfindnext64(d->handle, &d->entry) != 0) return errno == ENOENT ? 0 : -(int64_t)errno;
        }
        d->pending = 0;
        /* Every name has a WTF-8 form (ADR 0257 §2.6): one with an unpaired surrogate is given to lib/std, whose
           Directory.list refuses it (InvalidInput) and listOs keeps it. Before, it was skipped here without a word. */
        if (!cee_win_narrow(d->entry.name, d->name, (int)sizeof d->name)) return -(int64_t)ENAMETOOLONG;
        entry = d->name;
#else
        errno = 0;
        struct dirent *e = readdir((DIR *)dir);
        if (e == NULL) return errno == 0 ? 0 : -(int64_t)errno;
        entry = e->d_name;
#endif
        if (strcmp(entry, ".") == 0 || strcmp(entry, "..") == 0) continue;
        *name = (const uint8_t *)entry;
        *length = (uint64_t)strlen(entry);
        return 1;
    }
}

void ceesafe_host_dir_close(void *dir) {
#ifdef _WIN32
    ceesafe_host_dir *d = (ceesafe_host_dir *)dir;
    (void)_findclose(d->handle);
    ceesafe_free(d, CEE_ALLOC_SYSTEM);
#else
    (void)closedir((DIR *)dir);
#endif
}

/* Copies a C string into (buffer, capacity): its length, or -ERANGE if it does not fit. */
static int64_t ceesafe_host_copy_out(const char *text, uint8_t *buffer, uint64_t capacity) {
    uint64_t n = (uint64_t)strlen(text);
    if (n > capacity) return -(int64_t)ERANGE;
    for (uint64_t i = 0; i < n; i++) buffer[i] = (uint8_t)text[i];
    return (int64_t)n;
}

#if defined(__ANDROID__)
/* An Android app's own folder: "/data/data/<package>" then `leaf` ("/cache", "/files"), the package being the
   process's name (/proc/self/cmdline's first string) up to a ':', which names another process of the same app (a
   notification extension's ":push", ADR 0263). False for a process that is not an app's (a program run from a shell)
   or a path that does not fit. */
static bool cee_android_folder(const char *leaf, char *out, size_t capacity) {
    char package[256];
    int command = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
    ssize_t read_count = command >= 0 ? read(command, package, sizeof package - 1u) : -1;
    if (command >= 0) (void)close(command);
    if (read_count <= 0) return false;
    package[read_count] = 0; /* the first string ends at its own zero byte */
    char *colon = strchr(package, ':');
    if (colon != NULL) *colon = 0; /* another process of the app: its package */
    size_t length = strlen(package);
    if (length == 0u || 11u + length + strlen(leaf) + 1u > capacity) return false;
    for (size_t k = 0; k < length; k++) {
        char c = package[k];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_')) {
            return false;
        }
    }
    memcpy(out, "/data/data/", 11u);
    memcpy(out + 11u, package, length);
    memcpy(out + 11u + length, leaf, strlen(leaf) + 1u);
    return true;
}

/* The app's files folder, for ceesafe_rt_push.c (an App Group's folder on Android, ADR 0263 §2.5): its length, or -2
   for a process that is not an app's, -6 when it does not fit. */
int64_t ceesafe_host_android_files(uint8_t *out, uint64_t capacity);

int64_t ceesafe_host_android_files(uint8_t *out, uint64_t capacity) {
    char path[512];
    if (!cee_android_folder("/files", path, sizeof path)) return -2;
    int64_t n = ceesafe_host_copy_out(path, out, capacity);
    return n < 0 ? -6 : n;
}
#endif

/* Makes the directory at `path` and those above it that are missing (each for this user alone); 0, or an errno. */
static int cee_host_make_path(char *path) {
    size_t n = strlen(path);
    for (size_t k = 1; k <= n; k++) {
        if (k < n && path[k] != '/' && path[k] != '\\') continue;
        if (k < n && (path[k - 1u] == ':' || path[k - 1u] == '/' || path[k - 1u] == '\\')) continue; /* "C:\", "//" */
        char kept = path[k];
        path[k] = 0;
#ifdef _WIN32
        wchar_t wide[4096];
        int made = cee_win_path(path, wide) ? _wmkdir(wide) : -1;
#else
        int made = mkdir(path, 0700);
#endif
        int failed = made != 0 && errno != EEXIST ? errno : 0;
        path[k] = kept;
        /* A directory above that this user cannot make but that is there (EACCES or EROFS on "/Users") is passed. */
        if (failed != 0 && k == n) return failed;
    }
    return 0;
}

/* The folder for an app's own data, kept from one run to the next, made if it is missing (ADR 0159); its path goes
   to (buffer, capacity). `name` is the app's folder name: not empty, without a separator, not "." or "..". macOS and
   iOS: $HOME/Library/Application Support/<name> (on iOS HOME is the app's container). Windows: %APPDATA%\<name>.
   Android: the app's files folder, /data/data/<package>/files/<name>. Elsewhere: $XDG_DATA_HOME/<name>, or
   $HOME/.local/share/<name>. */
int64_t ceesafe_host_app_data(const uint8_t *name, uint64_t name_length, uint8_t *buffer, uint64_t capacity) {
    char path[4096];
    if (name_length == 0u || name_length > 255u) return -(int64_t)EINVAL;
    for (uint64_t k = 0; k < name_length; k++) {
        if (name[k] == '/' || name[k] == '\\' || name[k] == 0u) return -(int64_t)EINVAL;
    }
    if ((name_length == 1u && name[0] == '.') || (name_length == 2u && name[0] == '.' && name[1] == '.')) {
        return -(int64_t)EINVAL;
    }
#if defined(_WIN32)
    wchar_t wide_base[4096];
    DWORD got = GetEnvironmentVariableW(L"APPDATA", wide_base, 4096u);
    if (got == 0u) return -(int64_t)ENOENT;
    if (got >= 4096u || !cee_win_narrow(wide_base, path, (int)sizeof path - 300)) return -(int64_t)ENAMETOOLONG;
#elif defined(__ANDROID__)
    if (!cee_android_folder("/files", path, sizeof path - 300u)) return -(int64_t)ENOENT;
#else
    const char *home = getenv("HOME");
#if defined(__APPLE__)
    const char *base = NULL;
    const char *under = "/Library/Application Support";
#else
    const char *base = getenv("XDG_DATA_HOME");
    const char *under = "/.local/share";
#endif
    if (base != NULL && base[0] == '/') {
        under = "";
    } else {
        base = home;
    }
    if (base == NULL || base[0] == 0) return -(int64_t)ENOENT;
    if (strlen(base) + strlen(under) >= sizeof path - 300u) return -(int64_t)ENAMETOOLONG;
    (void)strcpy(path, base);
    (void)strcat(path, under);
#endif
    size_t n = strlen(path);
    while (n > 1u && (path[n - 1u] == '/' || path[n - 1u] == '\\')) n--;
#ifdef _WIN32
    path[n++] = '\\';
#else
    path[n++] = '/';
#endif
    memcpy(path + n, name, (size_t)name_length);
    path[n + (size_t)name_length] = 0;
    int failed = cee_host_make_path(path);
    if (failed != 0) return -(int64_t)failed;
    return ceesafe_host_copy_out(path, buffer, capacity);
}

/* A new, empty directory only this user can enter, under the platform's temporary directory; its path goes to
 * (buffer, capacity). A name is tried until mkdir creates it (mkdir fails on an existing name, so this is atomic
 * without mkdtemp, which CosmoOS's libc lacks). The counter is atomic: a split build's compiles call this from several
 * threads at once (ADR 0082 §2.5). */
int64_t ceesafe_host_temporary(uint8_t *buffer, uint64_t capacity) {
    static uint32_t counter;
    char base[4096];
#ifdef _WIN32
    wchar_t wide_base[4096];
    DWORD got = GetTempPathW(4096u, wide_base);
    if (got == 0u) return -(int64_t)ENOENT;
    if (got >= 4096u || !cee_win_narrow(wide_base, base, (int)sizeof base - 64)) return -(int64_t)ENAMETOOLONG;
    unsigned long id = (unsigned long)GetCurrentProcessId();
#else
    const char *tmp = getenv("TMPDIR");
#if defined(__ANDROID__)
    /* Android has no /tmp and sets no TMPDIR for an app: its temporary directory is the app's cache directory,
       /data/data/<package>/cache, the package being the process's name (/proc/self/cmdline's first string). A
       program run from a shell, which has no such directory, gets the shell's, /data/local/tmp. */
    char android_cache[512];
    if (tmp == NULL || tmp[0] == 0) {
        tmp = "/data/local/tmp";
        if (cee_android_folder("/cache", android_cache, sizeof android_cache) &&
            access(android_cache, W_OK | X_OK) == 0) {
            tmp = android_cache;
        }
    }
#else
    if (tmp == NULL || tmp[0] == 0) tmp = "/tmp";
#endif
    if (strlen(tmp) >= sizeof base - 64u) return -(int64_t)ENAMETOOLONG;
    (void)strcpy(base, tmp);
    unsigned long id = (unsigned long)getpid();
#endif
    size_t n = strlen(base);
    if (n > 0u && base[n - 1u] != '/' && base[n - 1u] != '\\') base[n++] = '/';
    base[n] = 0;
    for (uint32_t attempt = 0; attempt < 10000u; attempt++) {
        /* base, then "ceesafe-" (five of its bytes, "ceesa", until 0.60.0), the process id in decimal, '-' and 8 hex digits (built by hand: n < 4096 - 64). */
        char name[4096];
        uint32_t k = ceesafe_atomic_add_u32(&counter, 1u);
        uint64_t mix = ((uint64_t)id << 32) ^ ((uint64_t)k * 0x9E3779B97F4A7C15u) ^ (uint64_t)(uintptr_t)&counter;
        size_t at = n;
        memcpy(name, base, n);
        memcpy(name + at, "ceesafe-", 8u);
        at += 8u;
        char digits[24];
        size_t count = 0;
        unsigned long rest = id;
        do {
            digits[count++] = (char)('0' + rest % 10u);
            rest /= 10u;
        } while (rest != 0u && count < sizeof digits);
        while (count > 0u) name[at++] = digits[--count];
        name[at++] = '-';
        uint32_t tag = (uint32_t)(mix >> 24);
        for (int shift = 28; shift >= 0; shift -= 4) name[at++] = "0123456789abcdef"[(tag >> (unsigned)shift) & 0xFu];
        name[at] = 0;
#ifdef _WIN32
        wchar_t wide[4096];
        int made = cee_win_path(name, wide) ? _wmkdir(wide) : -1;
#else
        int made = mkdir(name, 0700);
#endif
        if (made == 0) return ceesafe_host_copy_out(name, buffer, capacity);
        if (errno != EEXIST) return -(int64_t)errno;
    }
    return -(int64_t)EEXIST;
}

int64_t ceesafe_host_current(uint8_t *buffer, uint64_t capacity) {
    char name[4096];
#ifdef _WIN32
    wchar_t wide[4096];
    if (_wgetcwd(wide, 4096) == NULL) return -(int64_t)errno;
    if (!cee_win_narrow(wide, name, (int)sizeof name)) return -(int64_t)ERANGE;
#else
    if (getcwd(name, sizeof name) == NULL) return -(int64_t)errno;
#endif
    return ceesafe_host_copy_out(name, buffer, capacity);
}

#ifdef _WIN32
static wchar_t *cee_child_environment(const wchar_t *word, const cee_str *texts, const uint8_t *kinds, uint64_t changes,
                                      uint32_t clear, int *error); /* with the child processes, further down */
#endif

/* Runs argv[0] (found on PATH) with arguments argv[1..count), its stdin read from the file at `input` and its stdout
 * and stderr written to the files at `output` and `errors` (created or truncated), and waits: the exit status, or
 * 128 plus the signal that ended it, as ceesafe_process_run reports it. Files rather than pipes, so a child that writes
 * much to both streams cannot block on one while the parent reads the other, without poll or threads (ADR 0028). The
 * child's environment is this process's with `changes` applied (ADR 0258; cee_child_environment). */
int64_t ceesafe_host_spawn(void const *arguments, uint64_t count, uint8_t const *input, uint64_t input_length,
                        uint8_t const *output, uint64_t output_length, uint8_t const *errors, uint64_t errors_length,
                        void const *environment_texts, uint8_t const *environment_kinds, uint64_t changes,
                        uint32_t clear) {
    const cee_str *texts = (const cee_str *)arguments;
    const cee_str *variables = (const cee_str *)environment_texts;
    char in_name[4096], out_name[4096], err_name[4096];
    if (count == 0u || count > 4097u || !ceesafe_c_path(ceesafe_host_text(input, input_length), in_name)
        || !ceesafe_c_path(ceesafe_host_text(output, output_length), out_name)
        || !ceesafe_c_path(ceesafe_host_text(errors, errors_length), err_name)) {
        return -(int64_t)EINVAL;
    }
    char **argv = (char **)ceesafe_alloc((size_t)(count + 1u) * sizeof(char *), CEE_ALLOC_SYSTEM);
    if (argv == NULL) return -(int64_t)ENOMEM;
    int32_t error = 0;
    uint64_t made = 0;
    for (; made < count; made++) {
        argv[made] = ceesafe_c_string(texts[made], &error);
        if (argv[made] == NULL) break;
    }
    int64_t result = 0;
    if (error != 0) {
        result = -(int64_t)error;
    } else {
        argv[count] = NULL;
        (void)fflush(stdout);
#ifdef _WIN32
        wchar_t *wide_line = NULL;
        wchar_t *application = NULL;
        wchar_t *block = NULL;
        int64_t made_line = cee_win_command_line(texts[0], texts + 1, count - 1u, &wide_line);
        if (made_line == 0) made_line = cee_win_find_program(texts[0], cee_child_path(variables, environment_kinds, changes), &application); /* ADR 0259 §2.2 */
        if (made_line == 0 && (changes != 0u || clear != 0u)) {
            int failed = 0;
            block = cee_child_environment(NULL, variables, environment_kinds, changes, clear, &failed);
            if (block == NULL) made_line = -(int64_t)failed;
        }
        if (made_line < 0) {
            result = made_line;
            if (wide_line != NULL) ceesafe_free(wide_line, CEE_ALLOC_SYSTEM);
            if (application != NULL) ceesafe_free(application, CEE_ALLOC_SYSTEM);
        } else {
            SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
            HANDLE in = INVALID_HANDLE_VALUE, out = INVALID_HANDLE_VALUE, err = INVALID_HANDLE_VALUE;
            /* The names are UTF-8: the wide calls take them, never the ANSI code page. The input file is opened to
             * read and shared with readers and writers (lib/std has closed it, but another may hold it open), and
             * the output files, which this call creates, are shared with readers. */
            wchar_t *wide = (wchar_t *)ceesafe_alloc(3u * 4096u * sizeof(wchar_t), CEE_ALLOC_SYSTEM);
            DWORD failure = ERROR_NOT_ENOUGH_MEMORY;
            if (wide != NULL && cee_win_wide(in_name, wide, 4096) && cee_win_wide(out_name, wide + 4096, 4096)
                && cee_win_wide(err_name, wide + 2u * 4096u, 4096)) {
                in = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL, NULL);
                if (in != INVALID_HANDLE_VALUE) {
                    out = CreateFileW(wide + 4096, GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, NULL);
                }
                if (out != INVALID_HANDLE_VALUE) {
                    err = CreateFileW(wide + 2u * 4096u, GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, NULL);
                }
                failure = GetLastError();
            } else if (wide != NULL) {
                failure = ERROR_INVALID_PARAMETER;
            }
            if (in == INVALID_HANDLE_VALUE || out == INVALID_HANDLE_VALUE || err == INVALID_HANDLE_VALUE) {
                result = -(int64_t)cee_win_errno(failure);
            } else {
                STARTUPINFOW startup;
                PROCESS_INFORMATION process;
                memset(&startup, 0, sizeof startup);
                startup.cb = sizeof startup;
                startup.dwFlags = STARTF_USESTDHANDLES;
                startup.hStdInput = in;
                startup.hStdOutput = out;
                startup.hStdError = err;
                if (!CreateProcessW(application, wide_line, NULL, NULL, TRUE,
                                    CREATE_UNICODE_ENVIRONMENT | cee_win_console_flag(), block, NULL, &startup,
                                    &process)) {
                    result = -(int64_t)cee_win_errno(GetLastError());
                } else {
                    DWORD code = 0;
                    (void)WaitForSingleObject(process.hProcess, INFINITE);
                    result = GetExitCodeProcess(process.hProcess, &code) ? (int64_t)code : -(int64_t)EINVAL;
                    (void)CloseHandle(process.hThread);
                    (void)CloseHandle(process.hProcess);
                }
            }
            if (in != INVALID_HANDLE_VALUE) (void)CloseHandle(in);
            if (out != INVALID_HANDLE_VALUE) (void)CloseHandle(out);
            if (err != INVALID_HANDLE_VALUE) (void)CloseHandle(err);
            if (wide != NULL) ceesafe_free(wide, CEE_ALLOC_SYSTEM);
            if (block != NULL) ceesafe_free(block, CEE_ALLOC_SYSTEM);
            ceesafe_free(wide_line, CEE_ALLOC_SYSTEM);
            ceesafe_free(application, CEE_ALLOC_SYSTEM);
        }
#else
        pid_t pid = -1;
        int started;
#ifdef COSMO_AF_INET
        (void)variables; (void)environment_kinds;
        int in = changes != 0u || clear != 0u ? -1 : open(in_name, O_RDONLY);
        int out = in < 0 ? -1 : open(out_name, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        int err = out < 0 ? -1 : open(err_name, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (changes != 0u || clear != 0u) {
            started = EOPNOTSUPP; /* spawnvp takes no environment (ADR 0258 §2.5) */
        } else if (in < 0 || out < 0 || err < 0) {
            started = errno;
        } else {
            /* The child receives exactly these handles (CosmoOS libc/include/spawn.h). */
            struct spawn_handle handles[3] = { { 0, in, 0u, 0u }, { 1, out, 0u, 0u }, { 2, err, 0u, 0u } };
            pid = spawnvp(argv[0], (const char *const *)argv, handles, 3);
            started = pid < 0 ? errno : 0;
        }
        if (in >= 0) (void)ceesafe_fd_close(in);
        if (out >= 0) (void)ceesafe_fd_close(out);
        if (err >= 0) (void)ceesafe_fd_close(err);
#else
        posix_spawn_file_actions_t actions;
        started = posix_spawn_file_actions_init(&actions);
        if (started == 0) {
            started = posix_spawn_file_actions_addopen(&actions, 0, in_name, O_RDONLY, 0);
            if (started == 0) started = posix_spawn_file_actions_addopen(&actions, 1, out_name, O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (started == 0) started = posix_spawn_file_actions_addopen(&actions, 2, err_name, O_WRONLY | O_CREAT | O_TRUNC, 0600);
            /* As a child that runs beside its parent (ADR 0173 §3.2): no descriptor of this process but the
               three, and no word of what this process was handed. */
            posix_spawnattr_t attributes;
            cee_handover_read();
            char **owned = NULL;
            int failed = 0;
            char **environment = cee_child_environment(NULL, variables, environment_kinds, changes, clear, &owned, &failed);
            if (started == 0 && environment == NULL) started = failed;
            if (started == 0) started = posix_spawnattr_init(&attributes);
            if (started == 0) {
                started = cee_spawn_only(&actions, &attributes, 3);
                /* ADR 0259 §2.4: a bare name on the child's PATH when the options set it. */
                char *found = NULL;
                if (started == 0) started = cee_find_on_child_path(argv[0], cee_child_path(variables, environment_kinds, changes), &found);
                if (started == 0) started = posix_spawnp(&pid, found != NULL ? found : argv[0], &actions, &attributes, argv, environment);
                if (found != NULL) ceesafe_free(found, CEE_ALLOC_SYSTEM);
                (void)posix_spawnattr_destroy(&attributes);
            }
            cee_child_environment_free(environment, owned);
            (void)posix_spawn_file_actions_destroy(&actions);
        }
#endif
        if (started != 0) {
            result = -(int64_t)started;
        } else {
            int status = 0;
            pid_t waited;
            do {
                waited = waitpid(pid, &status, 0);
            } while (waited < 0 && errno == EINTR);
            result = waited < 0 ? -(int64_t)errno : WIFEXITED(status) ? (int64_t)WEXITSTATUS(status) : (int64_t)(128 + WTERMSIG(status));
        }
#endif
    }
    for (uint64_t i = 0; i < made; i++) ceesafe_free(argv[i], CEE_ALLOC_SYSTEM);
    ceesafe_free(argv, CEE_ALLOC_SYSTEM);
    return result;
}

int64_t ceesafe_host_child_wait(uint64_t handle) { return ceesafe_host_child_poll(handle, 1u); }

/* ---- Named shared memory (ADR 0172; type-system.md §26.17; lib/std's SharedMemory) ----
 * ceesafe_host_shared_map maps the memory under `name` (1 to 30 bytes of letters, digits, '.', '_', '-': the caller
 * has checked) and writes out[0] its address, out[1] its length in bytes and out[2] what ceesafe_host_shared_unmap
 * needs: 0, or a negated errno. With `create` it makes the memory first, zeroed, of `bytes` rounded up to pages, and
 * fails with EEXIST if the name is taken; without, it maps all of what is there, ENOENT if nothing is. The object is
 * the user's (mode 0600; Windows: the session's, "Local\"). ceesafe_host_shared_remove takes the name away; the
 * memory lives while a process maps it. Windows has no name to take: the object goes with its last handle. */
#if defined(COSMO_AF_INET) || defined(CEE_COSMOOS) || defined(__ANDROID__)
int64_t ceesafe_host_shared_map(const uint8_t *name, uint64_t name_length, uint64_t bytes, uint32_t create, uint64_t *out) {
    (void)name; (void)name_length; (void)bytes; (void)create; (void)out;
    return -(int64_t)EOPNOTSUPP;
}
void ceesafe_host_shared_unmap(uint64_t address, uint64_t length, uint64_t handle) { (void)address; (void)length; (void)handle; }
int64_t ceesafe_host_shared_remove(const uint8_t *name, uint64_t name_length) {
    (void)name; (void)name_length;
    return -(int64_t)EOPNOTSUPP;
}
#elif defined(_WIN32)
int64_t ceesafe_host_shared_map(const uint8_t *name, uint64_t name_length, uint64_t bytes, uint32_t create, uint64_t *out) {
    wchar_t wide[40] = L"Local\\";
    if (create != 2u) {
        if (name_length == 0u || name_length > 30u) return -(int64_t)EINVAL;
        for (uint64_t i = 0u; i < name_length; i++) wide[6u + i] = (wchar_t)name[i];
        wide[6u + name_length] = L'\0';
    }
    HANDLE mapping;
    if (create != 0u) {
        /* create 2: no name (ADR 0173): a child reaches it by being handed it */
        SetLastError(0u); /* "it already existed" is read from it below, and success need not clear it */
        mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, (DWORD)(bytes >> 32), (DWORD)bytes,
                                     create == 2u ? NULL : wide);
        if (mapping != NULL && create != 2u && GetLastError() == ERROR_ALREADY_EXISTS) {
            (void)CloseHandle(mapping);
            return -(int64_t)EEXIST;
        }
    } else {
        mapping = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, wide);
    }
    if (mapping == NULL) return -(int64_t)cee_win_errno(GetLastError());
    void *view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0u, 0u, 0u);
    MEMORY_BASIC_INFORMATION info;
    if (view == NULL || VirtualQuery(view, &info, sizeof info) == 0u) {
        int error = cee_win_errno(GetLastError());
        if (view != NULL) (void)UnmapViewOfFile(view);
        (void)CloseHandle(mapping);
        return -(int64_t)error;
    }
    out[0] = (uint64_t)(uintptr_t)view;
    out[1] = (uint64_t)info.RegionSize;
    out[2] = (uint64_t)(uintptr_t)mapping;
    return 0;
}

void ceesafe_host_shared_unmap(uint64_t address, uint64_t length, uint64_t handle) {
    (void)length;
    (void)UnmapViewOfFile((void *)(uintptr_t)address);
    (void)CloseHandle((HANDLE)(uintptr_t)handle);
}

int64_t ceesafe_host_shared_remove(const uint8_t *name, uint64_t name_length) {
    (void)name; (void)name_length;
    return -(int64_t)ENOENT;
}
#else
#include <sys/mman.h>

static bool cee_shared_path(const uint8_t *name, uint64_t name_length, char *path) {
    if (name_length == 0u || name_length > 30u) return false;
    path[0] = '/';
    memcpy(path + 1, name, (size_t)name_length);
    path[1u + name_length] = '\0';
    return true;
}

static uint32_t cee_shared_unnamed; /* counts this process's unnamed memories, for their short-lived names */

/* Maps the shared object `fd`, which becomes the mapping's: out[2] is the descriptor plus one (0 says none), kept
   open while the memory is mapped so that it can be handed to a child (ADR 0173). `length` 0: all of it. */
static int64_t cee_shared_view(int fd, uint64_t length, uint64_t *out) {
    uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
    int error = 0;
    if (length == 0u) {
        struct stat st;
        if (fstat(fd, &st) != 0) error = errno;
        else if (st.st_size <= 0) error = EINVAL; /* made, and not yet given its size */
        else length = ((uint64_t)st.st_size + page - 1u) / page * page;
    }
    void *view = MAP_FAILED;
    if (error == 0) {
        view = mmap(NULL, (size_t)length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (view == MAP_FAILED) error = errno;
    }
    if (error != 0) {
        (void)close(fd);
        return -(int64_t)error;
    }
    cee_cloexec(fd);
    out[0] = (uint64_t)(uintptr_t)view;
    out[1] = length;
    out[2] = (uint64_t)fd + 1u;
    return 0;
}

int64_t ceesafe_host_shared_map(const uint8_t *name, uint64_t name_length, uint64_t bytes, uint32_t create, uint64_t *out) {
    char path[48];
    if (create == 2u) {
        /* No name: one of this process's own for the moment between the two calls (ADR 0173 §3.3). */
        (void)snprintf(path, sizeof path, "/cee-%lu-%lu", (unsigned long)getpid(),
                       (unsigned long)ceesafe_atomic_add_u32(&cee_shared_unnamed, 1u));
    } else if (!cee_shared_path(name, name_length, path)) {
        return -(int64_t)EINVAL;
    }
    uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
    int fd = create != 0u ? shm_open(path, O_CREAT | O_EXCL | O_RDWR, 0600) : shm_open(path, O_RDWR, 0);
    if (fd < 0 && create == 2u && errno == EEXIST) {
        /* left by a process of this id that was killed between the two calls */
        (void)shm_unlink(path);
        fd = shm_open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    }
    if (fd < 0) return -(int64_t)errno;
    uint64_t length = 0u;
    if (create != 0u) {
        int error = 0;
        length = bytes > UINT64_MAX - page ? 0u : (bytes + page - 1u) / page * page;
        if (length == 0u || length > (uint64_t)INT64_MAX) error = EINVAL;
        else if (ftruncate(fd, (off_t)length) != 0) error = errno;
        if (create == 2u) (void)shm_unlink(path);
        if (error != 0) {
            (void)close(fd);
            if (create == 1u) (void)shm_unlink(path);
            return -(int64_t)error;
        }
    }
    int64_t mapped = cee_shared_view(fd, length, out);
    if (mapped < 0 && create == 1u) (void)shm_unlink(path);
    return mapped;
}

void ceesafe_host_shared_unmap(uint64_t address, uint64_t length, uint64_t handle) {
    (void)munmap((void *)(uintptr_t)address, (size_t)length);
    if (handle != 0u) (void)close((int)(handle - 1u));
}

int64_t ceesafe_host_shared_remove(const uint8_t *name, uint64_t name_length) {
    char path[48];
    if (!cee_shared_path(name, name_length, path)) return -(int64_t)EINVAL;
    return shm_unlink(path) == 0 ? 0 : -(int64_t)errno;
}
#endif

/* ---- Shared mappings of a region of a file (ADR 0232; type-system.md §26.20; lib/std's SharedMapping) ----
 * ceesafe_host_map_file maps bytes offset .. offset + length - 1 of the open File `file` points at (its first field
 * is the descriptor) shared, for reading and writing. lib/std has checked length > 0 and offset + length <= 2^63 - 1.
 * A shorter file is first extended to cover the range, and never shortened (ADR 0232 §2.3): POSIX writes one zero
 * byte at the range's last byte, as SQLite does, which only lengthens a file another process grew meanwhile;
 * Windows' CreateFileMapping extends it. The mapping starts at the page (Windows: the allocation granule) at or
 * below `offset`. out[0] is the address of byte `offset`, out[1] and out[2] the start and length of what was
 * mapped, out[3] the Windows mapping handle (0 on POSIX). 0, or a negated errno; a file not open for reading and
 * writing is EBADF (mmap's and CreateFileMapping's EACCES).
 * The accessors take the address and the byte `at` apart, as lib/std passes them (the interpreter models them by
 * name); lib/std has checked that the bytes lie inside the mapping and that an atomic's are aligned to its size. */
#if defined(COSMO_AF_INET) || defined(CEE_COSMOOS)
int64_t ceesafe_host_map_file(void const *file, uint64_t offset, uint64_t length, uint64_t *out) {
    (void)file; (void)offset; (void)length; (void)out;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_map_file_read_only(void const *file, uint64_t offset, uint64_t length, uint64_t *out) {
    (void)file; (void)offset; (void)length; (void)out;
    return -(int64_t)EOPNOTSUPP;
}
void ceesafe_host_map_unmap(uint64_t base, uint64_t length, uint64_t handle) { (void)base; (void)length; (void)handle; }
int64_t ceesafe_host_map_sync(uint64_t base, uint64_t length) {
    (void)base; (void)length;
    return -(int64_t)EOPNOTSUPP;
}
#elif defined(_WIN32)
int64_t ceesafe_host_map_file(void const *file, uint64_t offset, uint64_t length, uint64_t *out) {
    int fd = *(const int32_t *)file;
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) return -(int64_t)EBADF;
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    uint64_t granule = info.dwAllocationGranularity != 0u ? (uint64_t)info.dwAllocationGranularity : 65536u;
    uint64_t start = offset - offset % granule;
    uint64_t end = offset + length; /* <= 2^63 - 1: checked */
    uint64_t span = end - start;
    if (span > (uint64_t)SIZE_MAX) return -(int64_t)ENOMEM;
    /* The mapping object's size is the range's end: a shorter file grows to it; a longer one is not shortened. */
    HANDLE mapping = CreateFileMappingW(h, NULL, PAGE_READWRITE, (DWORD)(end >> 32), (DWORD)(end & 0xFFFFFFFFu), NULL);
    if (mapping == NULL) {
        DWORD code = GetLastError();
        return code == ERROR_ACCESS_DENIED ? -(int64_t)EBADF : -(int64_t)cee_win_errno(code);
    }
    void *view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, (DWORD)(start >> 32), (DWORD)(start & 0xFFFFFFFFu),
                               (SIZE_T)span);
    if (view == NULL) {
        DWORD code = GetLastError();
        (void)CloseHandle(mapping);
        return code == ERROR_ACCESS_DENIED ? -(int64_t)EBADF : -(int64_t)cee_win_errno(code);
    }
    out[0] = (uint64_t)(uintptr_t)view + (offset - start);
    out[1] = (uint64_t)(uintptr_t)view;
    out[2] = span;
    out[3] = (uint64_t)(uintptr_t)mapping;
    return 0;
}

/* ADR 0235 §2.4: bytes the file already holds, mapped for reading only; never extended. */
int64_t ceesafe_host_map_file_read_only(void const *file, uint64_t offset, uint64_t length, uint64_t *out) {
    int fd = *(const int32_t *)file;
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) return -(int64_t)EBADF;
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    uint64_t granule = info.dwAllocationGranularity != 0u ? (uint64_t)info.dwAllocationGranularity : 65536u;
    uint64_t start = offset - offset % granule;
    uint64_t end = offset + length; /* <= 2^63 - 1: checked */
    uint64_t span = end - start;
    if (span > (uint64_t)SIZE_MAX) return -(int64_t)ENOMEM;
    if (GetFileType(h) != FILE_TYPE_DISK) return -(int64_t)EINVAL;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size)) return -(int64_t)cee_win_errno(GetLastError());
    if ((uint64_t)size.QuadPart < end) return -(int64_t)EINVAL; /* a read-only mapping never extends the file */
    HANDLE mapping = CreateFileMappingW(h, NULL, PAGE_READONLY, (DWORD)(end >> 32), (DWORD)(end & 0xFFFFFFFFu), NULL);
    if (mapping == NULL) {
        DWORD code = GetLastError();
        return code == ERROR_ACCESS_DENIED ? -(int64_t)EBADF : -(int64_t)cee_win_errno(code);
    }
    void *view = MapViewOfFile(mapping, FILE_MAP_READ, (DWORD)(start >> 32), (DWORD)(start & 0xFFFFFFFFu), (SIZE_T)span);
    if (view == NULL) {
        DWORD code = GetLastError();
        (void)CloseHandle(mapping);
        return code == ERROR_ACCESS_DENIED ? -(int64_t)EBADF : -(int64_t)cee_win_errno(code);
    }
    out[0] = (uint64_t)(uintptr_t)view + (offset - start);
    out[1] = (uint64_t)(uintptr_t)view;
    out[2] = span;
    out[3] = (uint64_t)(uintptr_t)mapping;
    return 0;
}

void ceesafe_host_map_unmap(uint64_t base, uint64_t length, uint64_t handle) {
    (void)length;
    (void)UnmapViewOfFile((void *)(uintptr_t)base);
    (void)CloseHandle((HANDLE)(uintptr_t)handle);
}

int64_t ceesafe_host_map_sync(uint64_t base, uint64_t length) {
    return FlushViewOfFile((void *)(uintptr_t)base, (SIZE_T)length) ? 0 : -(int64_t)cee_win_errno(GetLastError());
}
#else
#include <sys/mman.h>

int64_t ceesafe_host_map_file(void const *file, uint64_t offset, uint64_t length, uint64_t *out) {
    int fd = *(const int32_t *)file;
    uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
    if (page == 0u || page > (uint64_t)INT32_MAX) page = 4096u;
    uint64_t start = offset - offset % page;
    uint64_t end = offset + length; /* <= 2^63 - 1: checked */
    uint64_t span = end - start;
    if (span > (uint64_t)SIZE_MAX || (uint64_t)(off_t)start != start || (off_t)start < 0 ||
        (uint64_t)(off_t)(end - 1u) != end - 1u) {
        return -(int64_t)ENOMEM; /* the range does not fit this host's address space or off_t */
    }
    struct stat st;
    if (fstat(fd, &st) != 0) return -(int64_t)errno;
    if (!S_ISREG(CEE_ST_FMT(st))) return -(int64_t)EINVAL;
    if ((uint64_t)st.st_size < end) {
        /* Grow the file to cover the range; one byte at the end only ever lengthens it (ADR 0232 §2.3). */
        static const uint8_t zero = 0u;
        ssize_t wrote;
        do {
            wrote = pwrite(fd, &zero, 1u, (off_t)(end - 1u));
        } while (wrote < 0 && errno == EINTR);
        if (wrote < 0) return -(int64_t)errno;
        if (wrote != 1) return -(int64_t)EIO;
    }
    void *view = mmap(NULL, (size_t)span, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)start);
    if (view == MAP_FAILED) return -(int64_t)(errno == EACCES ? EBADF : errno);
    out[0] = (uint64_t)(uintptr_t)view + (offset - start);
    out[1] = (uint64_t)(uintptr_t)view;
    out[2] = span;
    out[3] = 0u;
    return 0;
}

/* ADR 0235 §2.4: bytes the file already holds, mapped PROT_READ; a range past its end is EINVAL, never an extension
   (which would need write access). A file open only for writing is EBADF (mmap's EACCES). */
int64_t ceesafe_host_map_file_read_only(void const *file, uint64_t offset, uint64_t length, uint64_t *out) {
    int fd = *(const int32_t *)file;
    uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
    if (page == 0u || page > (uint64_t)INT32_MAX) page = 4096u;
    uint64_t start = offset - offset % page;
    uint64_t end = offset + length; /* <= 2^63 - 1: checked */
    uint64_t span = end - start;
    if (span > (uint64_t)SIZE_MAX || (uint64_t)(off_t)start != start || (off_t)start < 0 ||
        (uint64_t)(off_t)(end - 1u) != end - 1u) {
        return -(int64_t)ENOMEM; /* the range does not fit this host's address space or off_t */
    }
    struct stat st;
    if (fstat(fd, &st) != 0) return -(int64_t)errno;
    if (!S_ISREG(CEE_ST_FMT(st))) return -(int64_t)EINVAL;
    if ((uint64_t)st.st_size < end) return -(int64_t)EINVAL;
    void *view = mmap(NULL, (size_t)span, PROT_READ, MAP_SHARED, fd, (off_t)start);
    if (view == MAP_FAILED) return -(int64_t)(errno == EACCES ? EBADF : errno);
    out[0] = (uint64_t)(uintptr_t)view + (offset - start);
    out[1] = (uint64_t)(uintptr_t)view;
    out[2] = span;
    out[3] = 0u;
    return 0;
}

void ceesafe_host_map_unmap(uint64_t base, uint64_t length, uint64_t handle) {
    (void)handle;
    (void)munmap((void *)(uintptr_t)base, (size_t)length);
}

int64_t ceesafe_host_map_sync(uint64_t base, uint64_t length) {
    int result;
    do {
        result = msync((void *)(uintptr_t)base, (size_t)length, MS_SYNC);
    } while (result != 0 && errno == EINTR);
    return result == 0 ? 0 : -(int64_t)errno;
}
#endif

#define CEE_MAPPED(T, address, at) ((T *)(uintptr_t)((address) + (at)))

void ceesafe_host_map_read(uint64_t address, uint64_t at, uint8_t *into, uint64_t length) {
    if (length != 0u) memcpy(into, CEE_MAPPED(const uint8_t, address, at), (size_t)length);
}

void ceesafe_host_map_write(uint64_t address, uint64_t at, uint8_t const *bytes, uint64_t length) {
    if (length != 0u) memcpy(CEE_MAPPED(uint8_t, address, at), bytes, (size_t)length);
}

/* A load from a mapping never writes, so it serves a read-only one too (ADR 0235 §2.2). GCC's and clang's
   __atomic_load_n on a 16- or 32-bit word is a plain or acquiring load; MSVC's rt.h load is a locked
   compare-exchange, a write, so with MSVC a load is an aligned volatile load, which the hardware makes atomic, with
   full barriers for the orderings that need them (stronger than asked, as rt.h's _Interlocked forms are). */
#if defined(_MSC_VER) && !defined(__clang__)
static uint32_t cee_map_load32(uint32_t const *p, int32_t order) {
    if (order == 4) MemoryBarrier();
    uint32_t value = (uint32_t)__iso_volatile_load32((const volatile __int32 *)p);
    if (order != 0) MemoryBarrier();
    return value;
}
static uint16_t cee_map_load16(uint16_t const *p, int32_t order) {
    if (order == 4) MemoryBarrier();
    uint16_t value = (uint16_t)__iso_volatile_load16((const volatile __int16 *)p);
    if (order != 0) MemoryBarrier();
    return value;
}
#else
static uint32_t cee_map_load32(uint32_t *p, int32_t order) { return ceesafe_atomic_load_ord_u32(p, order); }
static uint16_t cee_map_load16(uint16_t *p, int32_t order) {
    switch (order) {
    case 0: return __atomic_load_n(p, __ATOMIC_RELAXED);
    case 1: return __atomic_load_n(p, __ATOMIC_ACQUIRE);
    default: return __atomic_load_n(p, __ATOMIC_SEQ_CST);
    }
}
#endif

uint32_t ceesafe_host_map_load32(uint64_t address, uint64_t at, int32_t order) {
    return cee_map_load32(CEE_MAPPED(uint32_t, address, at), order);
}

void ceesafe_host_map_store32(uint64_t address, uint64_t at, uint32_t value, int32_t order) {
    ceesafe_atomic_store_ord_u32(CEE_MAPPED(uint32_t, address, at), value, order);
}

uint32_t ceesafe_host_map_cas32(uint64_t address, uint64_t at, uint32_t expected, uint32_t desired, int32_t order) {
    return ceesafe_atomic_cas_ord_u32(CEE_MAPPED(uint32_t, address, at), expected, desired, order);
}

uint32_t ceesafe_host_map_add32(uint64_t address, uint64_t at, uint32_t value, int32_t order) {
    return ceesafe_atomic_add_ord_u32(CEE_MAPPED(uint32_t, address, at), value, order);
}

/* 16-bit atomics (ADR 0235 §2.1): SQLite's wal-index hash slots. Lock-free on every host CeeSafe builds for; a host
   whose compiler says otherwise panics rather than share through a lock only this process sees. */
#if !defined(_MSC_VER) && defined(__GCC_ATOMIC_SHORT_LOCK_FREE) && __GCC_ATOMIC_SHORT_LOCK_FREE < 2
#define CEE_MAP_CHECK16()                                                                                            \
    ceesafe_panic_runtime(CEE_PANIC_EXPLICIT, "SharedMapping: this host's 16-bit atomics are not lock-free")
#else
#define CEE_MAP_CHECK16() ((void)0)
#endif

uint16_t ceesafe_host_map_load16(uint64_t address, uint64_t at, int32_t order) {
    CEE_MAP_CHECK16();
    return cee_map_load16(CEE_MAPPED(uint16_t, address, at), order);
}

#if defined(_MSC_VER) && !defined(__clang__)
/* Every _Interlocked intrinsic is a full barrier: a correct, stronger, implementation of each ordering. */
void ceesafe_host_map_store16(uint64_t address, uint64_t at, uint16_t value, int32_t order) {
    (void)order;
    (void)_InterlockedExchange16(CEE_MAPPED(volatile short, address, at), (short)value);
}

uint16_t ceesafe_host_map_cas16(uint64_t address, uint64_t at, uint16_t expected, uint16_t desired, int32_t order) {
    (void)order;
    return (uint16_t)_InterlockedCompareExchange16(CEE_MAPPED(volatile short, address, at), (short)desired,
                                                   (short)expected);
}

uint16_t ceesafe_host_map_add16(uint64_t address, uint64_t at, uint16_t value, int32_t order) {
    (void)order;
    return (uint16_t)_InterlockedExchangeAdd16(CEE_MAPPED(volatile short, address, at), (short)value);
}
#else
void ceesafe_host_map_store16(uint64_t address, uint64_t at, uint16_t value, int32_t order) {
    CEE_MAP_CHECK16();
    uint16_t *p = CEE_MAPPED(uint16_t, address, at);
    switch (order) {
    case 0: __atomic_store_n(p, value, __ATOMIC_RELAXED); break;
    case 2: __atomic_store_n(p, value, __ATOMIC_RELEASE); break;
    default: __atomic_store_n(p, value, __ATOMIC_SEQ_CST); break;
    }
}

/* The previous value: equal to `expected` exactly when the exchange happened. A failed exchange has the ordering C11
   allows for its success ordering, as rt.h's CEE_CAS_ORD. */
uint16_t ceesafe_host_map_cas16(uint64_t address, uint64_t at, uint16_t expected, uint16_t desired, int32_t order) {
    CEE_MAP_CHECK16();
    uint16_t *p = CEE_MAPPED(uint16_t, address, at);
    uint16_t e = expected;
    switch (order) {
    case 0: (void)__atomic_compare_exchange_n(p, &e, desired, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED); break;
    case 1: (void)__atomic_compare_exchange_n(p, &e, desired, false, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE); break;
    case 2: (void)__atomic_compare_exchange_n(p, &e, desired, false, __ATOMIC_RELEASE, __ATOMIC_RELAXED); break;
    case 3: (void)__atomic_compare_exchange_n(p, &e, desired, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); break;
    default: (void)__atomic_compare_exchange_n(p, &e, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); break;
    }
    return e;
}

uint16_t ceesafe_host_map_add16(uint64_t address, uint64_t at, uint16_t value, int32_t order) {
    CEE_MAP_CHECK16();
    uint16_t *p = CEE_MAPPED(uint16_t, address, at);
    switch (order) {
    case 0: return __atomic_fetch_add(p, value, __ATOMIC_RELAXED);
    case 1: return __atomic_fetch_add(p, value, __ATOMIC_ACQUIRE);
    case 2: return __atomic_fetch_add(p, value, __ATOMIC_RELEASE);
    case 3: return __atomic_fetch_add(p, value, __ATOMIC_ACQ_REL);
    default: return __atomic_fetch_add(p, value, __ATOMIC_SEQ_CST);
    }
}
#endif

/* 64-bit atomics on memory another process shares must be instructions, not a lock that only this process sees
   (libatomic's fallback). Every host CeeSafe builds for has them; another one panics rather than share wrongly. */
#if !defined(_MSC_VER) && defined(__GCC_ATOMIC_LLONG_LOCK_FREE) && __GCC_ATOMIC_LLONG_LOCK_FREE < 2
#define CEE_MAP_CHECK64()                                                                                            \
    ceesafe_panic_runtime(CEE_PANIC_EXPLICIT, "SharedMapping: this host's 64-bit atomics are not lock-free")
#else
#define CEE_MAP_CHECK64() ((void)0)
#endif

uint64_t ceesafe_host_map_load64(uint64_t address, uint64_t at, int32_t order) {
    CEE_MAP_CHECK64();
    return ceesafe_atomic_load_ord_u64(CEE_MAPPED(uint64_t, address, at), order);
}

void ceesafe_host_map_store64(uint64_t address, uint64_t at, uint64_t value, int32_t order) {
    CEE_MAP_CHECK64();
    ceesafe_atomic_store_ord_u64(CEE_MAPPED(uint64_t, address, at), value, order);
}

uint64_t ceesafe_host_map_cas64(uint64_t address, uint64_t at, uint64_t expected, uint64_t desired, int32_t order) {
    CEE_MAP_CHECK64();
    return ceesafe_atomic_cas_ord_u64(CEE_MAPPED(uint64_t, address, at), expected, desired, order);
}

uint64_t ceesafe_host_map_add64(uint64_t address, uint64_t at, uint64_t value, int32_t order) {
    CEE_MAP_CHECK64();
    return ceesafe_atomic_add_ord_u64(CEE_MAPPED(uint64_t, address, at), value, order);
}

/* SharedMapping.fence(): a sequentially consistent fence, SQLite's unixShmBarrier. */
void ceesafe_host_map_fence(void) {
#if defined(_MSC_VER) && !defined(__clang__)
    MemoryBarrier();
#else
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
}

/* ---- Child processes that run beside their parent (ADR 0169; type-system.md §26.16; lib/std's ChildProcess) ----
 * ceesafe_host_child_start starts argv[0] (found on PATH) and returns at once: the child's process id, or a negated
 * errno, with `*handle` what the other calls take (POSIX: the id again; Windows: the process's handle). `streams`
 * says what the child's standard input, output and error are, two bits each from bit 0: 0 the parent's, 1 nothing
 * (the null device), 2 a pipe to this process (ADR 0280), whose end is put in `pipes[0..3]` (its descriptor or
 * handle; UINT64_MAX for a stream that is not piped). The parent's ends are never inherited by a child.
 * ceesafe_host_pipe_read and _write move bytes through such an end, blocking: the bytes moved (0 from a read: the
 * child closed its end, or ended), or a negated errno (EPIPE from a write once the child's end is gone: no signal is
 * raised). ceesafe_host_pipe_close closes it.
 * ceesafe_host_child_poll: 0 while the child runs (never with `wait`, which blocks until it ends), else how it ended:
 * (1 << 32) | its exit status, or (2 << 32) | the signal that ended it; or a negated errno. An exit is reported once:
 * the caller keeps it.
 * ceesafe_host_child_signal asks the child to end (`kill` 0: SIGTERM; a console control event to its process group
 * on Windows) or ends it (`kill` 1: SIGKILL; TerminateProcess). The caller never signals a child whose exit it has.
 * ceesafe_host_child_forget ends the caller's hold: with `ended` 0 the child may still run, and POSIX keeps its id to
 * reap it at a later start or poll of any child, so it is no zombie for the parent's life; Windows closes the handle.
 * CosmoOS (ADR 0432): all but the handover and a child's own environment. */
#if !defined(_WIN32)
#include <signal.h>
/* The children whose ChildProcess was dropped while they ran: reaped when they have ended, at a later start or poll.
   A spin lock (ceesafe_atomic_*): the list is short and each hold is a few loads. More than it holds are left to the
   system, which takes a process's zombies when the process ends. */
#define CEE_FORGOTTEN_CHILDREN 256u
static uint32_t cee_forgotten_lock;
static pid_t cee_forgotten[CEE_FORGOTTEN_CHILDREN];
static uint32_t cee_forgotten_count;

static void cee_forgotten_reap(pid_t add) {
    while (ceesafe_atomic_cas_u32(&cee_forgotten_lock, 0u, 1u) != 0u) {
    }
    uint32_t kept = 0;
    for (uint32_t i = 0; i < cee_forgotten_count; i++) {
        int status = 0;
        pid_t waited = waitpid(cee_forgotten[i], &status, WNOHANG);
        if (waited == 0) cee_forgotten[kept++] = cee_forgotten[i]; /* it still runs */
    }
    cee_forgotten_count = kept;
    if (add > 0 && cee_forgotten_count < CEE_FORGOTTEN_CHILDREN) cee_forgotten[cee_forgotten_count++] = add;
    ceesafe_atomic_store_u32(&cee_forgotten_lock, 0u);
}

#endif

#if defined(COSMO_AF_INET) || defined(CEE_COSMOOS)
/* CosmoOS (ADR 0432). A child is given exactly the handles it is told of (its libc's spawn.h), so nothing of the
   parent's is inherited but the three streams: no close-on-exec is needed, and a pipe's other end is the parent's
   alone. Nothing is handed over (ADR 0173) and a child's environment is its parent's (spawnvp takes none, as
   Process.run there: ADR 0258 §2.5): EOPNOTSUPP for either. A write to a pipe nobody reads is EPIPE: the kernel
   raises no signal for it. */
int64_t ceesafe_host_child_start_with(void const *arguments, uint64_t count, uint32_t streams, const uint64_t *handles,
                                    const uint8_t *kinds, uint32_t handed, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint64_t *handle, uint64_t *pipes) {
    (void)handles; (void)kinds; (void)environment_texts; (void)environment_kinds;
    const cee_str *texts = (const cee_str *)arguments;
    if (count == 0u || count > 4097u || handle == NULL) return -(int64_t)EINVAL;
    if (handed != 0u || changes != 0u || clear != 0u) return -(int64_t)EOPNOTSUPP;
    cee_forgotten_reap(0);
    char **argv = (char **)ceesafe_alloc((size_t)(count + 1u) * sizeof(char *), CEE_ALLOC_SYSTEM);
    if (argv == NULL) return -(int64_t)ENOMEM;
    int32_t error = 0;
    uint64_t made = 0;
    for (; made < count; made++) {
        argv[made] = ceesafe_c_string(texts[made], &error);
        if (argv[made] == NULL) break;
    }
    /* For each stream: the child's handle (`given`), and the two this process closes or keeps. */
    int piped[3][2] = {{-1, -1}, {-1, -1}, {-1, -1}};
    int nothing[3] = {-1, -1, -1};
    struct spawn_handle map[3];
    for (int which = 0; error == 0 && which < 3; which++) {
        uint32_t kind = (streams >> (2 * which)) & 3u;
        int given = which;
        if (kind == 1u) {
            nothing[which] = open("/dev/null", which == 0 ? O_RDONLY : O_WRONLY);
            if (nothing[which] < 0) error = errno;
            given = nothing[which];
        } else if (kind == 2u) {
            if (pipes == NULL || pipe(piped[which]) != 0) error = pipes == NULL ? EINVAL : errno;
            given = which == 0 ? piped[0][0] : piped[which][1];
        } else if (kind != 0u) {
            error = EINVAL;
        }
        map[which].child = which;
        map[which].parent = given;
        map[which].rights = 0u;
        map[which].pad = 0u;
    }
    int64_t result;
    if (error != 0) {
        result = -(int64_t)error;
    } else {
        argv[count] = NULL;
        (void)fflush(stdout);
        pid_t pid = spawnvp(argv[0], (const char *const *)argv, map, 3);
        if (pid < 0) {
            result = -(int64_t)errno;
        } else {
            *handle = (uint64_t)pid;
            result = (int64_t)pid;
        }
    }
    /* The child has its ends now (or never will): this process keeps its own only when the child started. */
    for (int which = 0; which < 3; which++) {
        if (nothing[which] >= 0) (void)close(nothing[which]);
        if (piped[which][0] < 0) {
            if (pipes != NULL) pipes[which] = UINT64_MAX;
            continue;
        }
        int child_end = which == 0 ? piped[0][0] : piped[which][1];
        int parent_end = which == 0 ? piped[0][1] : piped[which][0];
        (void)close(child_end);
        if (result < 0) {
            (void)close(parent_end);
            pipes[which] = UINT64_MAX;
        } else {
            pipes[which] = (uint64_t)parent_end;
        }
    }
    for (uint64_t i = 0; i < made; i++) ceesafe_free(argv[i], CEE_ALLOC_SYSTEM);
    ceesafe_free(argv, CEE_ALLOC_SYSTEM);
    return result;
}
/* ADR 0470: CosmoOS has no pseudo-terminals. */
int64_t ceesafe_host_terminal_start(void const *arguments, uint64_t count, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint32_t columns, uint32_t rows, uint64_t *handle, uint64_t *ends) {
    (void)arguments; (void)count; (void)environment_texts; (void)environment_kinds; (void)changes; (void)clear;
    (void)columns; (void)rows; (void)handle; (void)ends;
    return -(int64_t)EOPNOTSUPP;
}

int64_t ceesafe_host_child_start(void const *arguments, uint64_t count, uint32_t streams, uint64_t *handle) {
    return ceesafe_host_child_start_with(arguments, count, streams, NULL, NULL, 0u, NULL, NULL, 0u, 0u, handle, NULL);
}
int64_t ceesafe_host_pipe_read(uint64_t end, uint8_t *buffer, uint64_t capacity) {
    size_t asked = capacity > (uint64_t)0x40000000u ? (size_t)0x40000000u : (size_t)capacity;
    ssize_t got;
    do {
        got = read((int)end, buffer, asked);
    } while (got < 0 && errno == EINTR);
    return got < 0 ? -(int64_t)errno : (int64_t)got;
}
int64_t ceesafe_host_pipe_write(uint64_t end, uint8_t const *bytes, uint64_t length) {
    size_t asked = length > (uint64_t)0x40000000u ? (size_t)0x40000000u : (size_t)length;
    ssize_t put;
    do {
        put = write((int)end, bytes, asked);
    } while (put < 0 && errno == EINTR);
    return put < 0 ? -(int64_t)errno : (int64_t)put;
}
void ceesafe_host_pipe_close(uint64_t end) { (void)close((int)end); }
int64_t ceesafe_host_handover_hold(uint32_t kind, uint64_t handle) { (void)kind; (void)handle; return -(int64_t)EOPNOTSUPP; }
void ceesafe_host_handover_release(uint32_t kind, uint64_t held) { (void)kind; (void)held; }
int64_t ceesafe_host_handover_shutdown(uint64_t held) { (void)held; return -(int64_t)EOPNOTSUPP; }
int64_t ceesafe_host_inherited(uint8_t *kinds, uint64_t capacity) { (void)kinds; (void)capacity; return 0; }
int64_t ceesafe_host_inherited_take(uint32_t place, uint32_t kind, uint64_t *out) {
    (void)place; (void)kind; (void)out;
    return -(int64_t)ENOENT;
}
/* An ended child's status is its exit status below 128, and 128 + the signal that ended it from there (CosmoOS's
   sys/wait.h): an exit status of 128 or more is not told from a signal. */
int64_t ceesafe_host_child_poll(uint64_t handle, uint32_t wait) {
    cee_forgotten_reap(0);
    int status = 0;
    pid_t waited;
    do {
        waited = waitpid((pid_t)handle, &status, wait != 0u ? 0 : WNOHANG);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) return -(int64_t)errno;
    if (waited == 0) return 0;
    if (WIFEXITED(status)) return (int64_t)(((uint64_t)1u << 32) | (uint64_t)(uint32_t)WEXITSTATUS(status));
    return (int64_t)(((uint64_t)2u << 32) | (uint64_t)(uint32_t)WTERMSIG(status));
}
int64_t ceesafe_host_child_signal(uint64_t handle, uint32_t kill_it) {
    return kill((pid_t)handle, kill_it != 0u ? SIGKILL : SIGTERM) == 0 ? 0 : -(int64_t)errno;
}
void ceesafe_host_child_forget(uint64_t handle, uint32_t ended) {
    if (ended == 0u) cee_forgotten_reap((pid_t)handle);
}
int64_t ceesafe_host_pid(void) { return (int64_t)getpid(); }

/* `text` into `buffer`: its length, or ENAMETOOLONG. */
static int64_t cee_cosmo_path_out(const char *text, uint8_t *buffer, uint64_t capacity) {
    uint64_t n = (uint64_t)strlen(text);
    if (n > capacity) return -(int64_t)ENAMETOOLONG;
    memcpy(buffer, text, (size_t)n);
    return (int64_t)n;
}
/* CosmoOS names no process's program (no /proc/self/exe): it is found as the system found it, from the first
   argument. A path is taken as it is, under the directory the process is in now when it is relative; a bare name is
   looked for on PATH. So the answer is right while the program has not changed its directory before asking with a
   relative first argument, and links in it are not followed (ADR 0432 §2.4). */
int64_t ceesafe_host_executable(uint8_t *buffer, uint64_t capacity) {
    if (ceesafe_atomic_load_u32(&ceesafe_argc) == 0u) return -(int64_t)ENOENT;
    const char *name = (const char *)ceesafe_argv[0];
    char found[4096];
    if (name[0] == '/') return cee_cosmo_path_out(name, buffer, capacity);
    if (name[0] == '\0') return -(int64_t)ENOENT;
    if (strchr(name, '/') != NULL) {
        if (getcwd(found, sizeof found) == NULL) return -(int64_t)errno;
        size_t at = strlen(found);
        if (at + 1u + strlen(name) + 1u > sizeof found) return -(int64_t)ENAMETOOLONG;
        if (at == 0u || found[at - 1u] != '/') found[at++] = '/';
        memcpy(found + at, name, strlen(name) + 1u);
        return cee_cosmo_path_out(found, buffer, capacity);
    }
    const char *path = getenv("PATH");
    if (path == NULL || path[0] == '\0') path = "/bin:/usr/bin";
    while (*path != '\0') {
        const char *end = strchr(path, ':');
        size_t length = end != NULL ? (size_t)(end - path) : strlen(path);
        if (length != 0u && length + 1u + strlen(name) + 1u <= sizeof found) {
            memcpy(found, path, length);
            found[length] = '/';
            memcpy(found + length + 1u, name, strlen(name) + 1u);
            if (access(found, X_OK) == 0) return cee_cosmo_path_out(found, buffer, capacity);
        }
        path += length;
        if (*path == ':') path++;
    }
    return -(int64_t)ENOENT;
}
int64_t ceesafe_host_name(uint8_t *buffer, uint64_t capacity) { (void)buffer; (void)capacity; return -(int64_t)EOPNOTSUPP; }
#elif defined(_WIN32)
/* ---- What a child is handed, Windows (ADR 0173; the POSIX half below says what each function does) ----
 * The child is created suspended. What is handed is then given to it by the system's own duplication: a mapping's
 * handle by DuplicateHandle into the child, a socket by WSADuplicateSocketW for the child's process id, whose
 * protocol information the child makes its socket from. Both go into a record, a small named section the child
 * finds through CEESAFE_HANDOVER in its environment; the child has a handle of the record too, so the name lasts as
 * long as it does. Then the child is resumed. No handle is inherited for this: the child's handles are those the
 * system gave it. */
#define CEE_HANDOVER_PLACES 16u
static const wchar_t cee_handover_name_w[] = L"CEESAFE_HANDOVER=";

typedef struct cee_handover_record {
    uint32_t count;
    uint8_t kinds[CEE_HANDOVER_PLACES];   /* 1 a TCP listener, 2 a UDP socket, 3 shared memory; 0 once taken */
    uint64_t handles[CEE_HANDOVER_PLACES]; /* memory: the mapping's handle in the child */
    WSAPROTOCOL_INFOW sockets[CEE_HANDOVER_PLACES];
} cee_handover_record;

static SRWLOCK cee_handover_lock = SRWLOCK_INIT;
static bool cee_handover_looked;
static cee_handover_record *cee_handover_mine; /* this process's record, or NULL */
static uint32_t cee_handover_made;             /* counts the records this process has made, for their names */

static void cee_handover_read(void) {
    AcquireSRWLockExclusive(&cee_handover_lock);
    if (!cee_handover_looked) {
        cee_handover_looked = true;
        wchar_t name[64];
        DWORD length = GetEnvironmentVariableW(L"CEESAFE_HANDOVER", name, 64u);
        if (length > 0u && length < 64u) {
            HANDLE section = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (section != NULL) {
                cee_handover_mine = (cee_handover_record *)MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0u, 0u,
                                                                        sizeof(cee_handover_record));
                (void)CloseHandle(section); /* the view, and the handle the parent gave, keep it */
                if (cee_handover_mine != NULL && cee_handover_mine->count > CEE_HANDOVER_PLACES) {
                    cee_handover_mine = NULL;
                }
            }
        }
    }
    ReleaseSRWLockExclusive(&cee_handover_lock);
}

int64_t ceesafe_host_handover_hold(uint32_t kind, uint64_t handle) {
    if (kind == 3u) {
        HANDLE held = NULL;
        if (!DuplicateHandle(GetCurrentProcess(), (HANDLE)(uintptr_t)handle, GetCurrentProcess(), &held, 0u, FALSE,
                             DUPLICATE_SAME_ACCESS)) {
            return -(int64_t)cee_win_errno(GetLastError());
        }
        return (int64_t)(uintptr_t)held;
    }
    if (kind != 1u && kind != 2u) return -(int64_t)EINVAL;
    /* A second socket handle on the same socket, so that the first may be closed. */
    SOCKET s = (SOCKET)ceesafe_socket_handle((int32_t)handle);
    WSAPROTOCOL_INFOW information;
    if (s == INVALID_SOCKET) return -(int64_t)EBADF;
    if (WSADuplicateSocketW(s, GetCurrentProcessId(), &information) != 0) return -(int64_t)cee_wsa_errno(WSAGetLastError());
    SOCKET held = WSASocketW(FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, &information, 0u,
                             WSA_FLAG_OVERLAPPED);
    if (held == INVALID_SOCKET) return -(int64_t)cee_wsa_errno(WSAGetLastError());
    (void)SetHandleInformation((HANDLE)held, HANDLE_FLAG_INHERIT, 0);
    return (int64_t)(uintptr_t)held;
}

void ceesafe_host_handover_release(uint32_t kind, uint64_t held) {
    if (kind == 3u) (void)CloseHandle((HANDLE)(uintptr_t)held);
    else (void)closesocket((SOCKET)(uintptr_t)held);
}

int64_t ceesafe_host_handover_shutdown(uint64_t held) {
    return shutdown((SOCKET)(uintptr_t)held, SD_BOTH) == 0 ? 0 : -(int64_t)cee_wsa_errno(WSAGetLastError());
}

int64_t ceesafe_host_inherited(uint8_t *kinds, uint64_t capacity) {
    cee_handover_read();
    if (cee_handover_mine == NULL) return 0;
    AcquireSRWLockExclusive(&cee_handover_lock);
    uint32_t count = cee_handover_mine->count;
    for (uint32_t i = 0; i < count && (uint64_t)i < capacity; i++) kinds[i] = cee_handover_mine->kinds[i];
    ReleaseSRWLockExclusive(&cee_handover_lock);
    return (int64_t)count;
}

int64_t ceesafe_host_inherited_take(uint32_t place, uint32_t kind, uint64_t *out) {
    cee_handover_read();
    if (cee_handover_mine == NULL) return -(int64_t)ENOENT;
    AcquireSRWLockExclusive(&cee_handover_lock);
    bool mine = place < cee_handover_mine->count && kind != 0u && cee_handover_mine->kinds[place] == kind;
    if (mine) cee_handover_mine->kinds[place] = 0u;
    ReleaseSRWLockExclusive(&cee_handover_lock);
    if (!mine) return -(int64_t)ENOENT;
    if (kind == 3u) {
        HANDLE mapping = (HANDLE)(uintptr_t)cee_handover_mine->handles[place];
        void *view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0u, 0u, 0u);
        MEMORY_BASIC_INFORMATION info;
        if (view == NULL || VirtualQuery(view, &info, sizeof info) == 0u) {
            int error = cee_win_errno(GetLastError());
            if (view != NULL) (void)UnmapViewOfFile(view);
            (void)CloseHandle(mapping);
            return -(int64_t)error;
        }
        out[0] = (uint64_t)(uintptr_t)view;
        out[1] = (uint64_t)info.RegionSize;
        out[2] = (uint64_t)(uintptr_t)mapping;
        return 0;
    }
    if (!cee_wsa_ready()) return -(int64_t)ENOSYS;
    SOCKET s = WSASocketW(FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, &cee_handover_mine->sockets[place],
                          0u, WSA_FLAG_OVERLAPPED);
    if (s == INVALID_SOCKET) return -(int64_t)cee_wsa_errno(WSAGetLastError());
    u_long on = 1;
    struct sockaddr_storage local;
    int length = (int)sizeof local;
    if (ioctlsocket(s, (long)FIONBIO, &on) != 0 || getsockname(s, (struct sockaddr *)&local, &length) != 0) {
        int error = cee_wsa_errno(WSAGetLastError());
        (void)closesocket(s);
        return -(int64_t)error;
    }
    int32_t id = cee_socket_add(s);
    if (id < 0) {
        (void)closesocket(s);
        return -(int64_t)ENOMEM;
    }
    out[0] = (uint64_t)id;
    out[1] = local.ss_family == AF_INET6 ? 6u : 4u;
    out[2] = local.ss_family == AF_INET6 ? (uint64_t)ntohs(((struct sockaddr_in6 *)&local)->sin6_port)
                                         : (uint64_t)ntohs(((struct sockaddr_in *)&local)->sin_port);
    return 0;
}

/* A change's "NAME=VALUE" in UTF-16, from the counted allocator; NULL with *error: EINVAL for an empty name, a name
   with `=`, a zero byte, text that is not WTF-8 or the runtime's CEESAFE_HANDOVER (ADR 0258 §2.1); ENOMEM. */
static wchar_t *cee_win_variable_text(cee_str name, cee_str value, int *error) {
    size_t prefix = sizeof cee_handover_name_w / sizeof cee_handover_name_w[0] - 1u;
    for (cee_usize i = 0; i < name.len; i++) {
        if (name.ptr[i] == '=') { *error = EINVAL; return NULL; }
    }
    if (name.len == 0u) { *error = EINVAL; return NULL; }
    int32_t failed = 0;
    char *a = ceesafe_c_string(name, &failed);
    char *b = a != NULL ? ceesafe_c_string(value, &failed) : NULL;
    size_t units = (size_t)name.len + (size_t)value.len + 2u;
    wchar_t *text = b != NULL ? (wchar_t *)ceesafe_alloc(units * sizeof(wchar_t), CEE_ALLOC_SYSTEM) : NULL;
    if (text == NULL) {
        *error = failed != 0 ? failed : ENOMEM;
    } else if (!cee_win_wide(a, text, (int)units)) {
        *error = EINVAL;
    } else {
        size_t at = wcslen(text);
        /* The runtime's own word to a child that is handed things: never the program's to set (ADR 0258 §2.1). */
        if (at == prefix - 1u && _wcsnicmp(text, cee_handover_name_w, prefix - 1u) == 0) {
            *error = EINVAL;
        } else {
            text[at++] = L'=';
            if (!cee_win_wide(b, text + at, (int)(units - at))) *error = EINVAL;
        }
    }
    if (a != NULL) ceesafe_free(a, CEE_ALLOC_SYSTEM);
    if (b != NULL) ceesafe_free(b, CEE_ALLOC_SYSTEM);
    if (*error != 0 && text != NULL) {
        ceesafe_free(text, CEE_ALLOC_SYSTEM);
        text = NULL;
    }
    return text;
}

/* The child's environment as a block for CreateProcessW (ADR 0258 §2.3): this process's (none, when `clear`) without
   CEESAFE_HANDOVER, with `changes` applied in order (each two texts of `texts`, name and value, and a kind, 0 set and 1
   remove; names compared without case, as Windows compares them), and `word` (or nothing, if NULL) added. The
   caller's to free; NULL with *error set: ENOMEM, or EINVAL for a change cee_win_variable_text refuses. */
static wchar_t *cee_child_environment(const wchar_t *word, const cee_str *texts, const uint8_t *kinds, uint64_t changes,
                                      uint32_t clear, int *error) {
    *error = 0;
    wchar_t *all = clear != 0u ? NULL : GetEnvironmentStringsW();
    if (clear == 0u && all == NULL) { *error = ENOMEM; return NULL; }
    size_t prefix = sizeof cee_handover_name_w / sizeof cee_handover_name_w[0] - 1u;
    size_t parents = 0;
    for (const wchar_t *p = all; p != NULL && *p != L'\0'; p += wcslen(p) + 1u) parents++;
    /* Each entry: a variable of the parent's (in `all`) or one a change made (owned, freed below). */
    size_t capacity = parents + (size_t)changes + 1u;
    const wchar_t **entries = (const wchar_t **)ceesafe_alloc(capacity * sizeof(wchar_t *), CEE_ALLOC_SYSTEM);
    wchar_t **owned = (wchar_t **)ceesafe_alloc(((size_t)changes + 1u) * sizeof(wchar_t *), CEE_ALLOC_SYSTEM);
    size_t count = 0, made_count = 0;
    wchar_t *made = NULL;
    if (entries == NULL || owned == NULL) {
        *error = ENOMEM;
    } else {
        for (const wchar_t *p = all; p != NULL && *p != L'\0'; p += wcslen(p) + 1u) {
            if (_wcsnicmp(p, cee_handover_name_w, prefix) == 0) continue;
            entries[count++] = p;
        }
        for (uint64_t c = 0; *error == 0 && c < changes; c++) {
            wchar_t *text = cee_win_variable_text(texts[2u * c], texts[2u * c + 1u], error);
            if (text == NULL) break;
            size_t name = cee_win_name_length(text);
            size_t kept = 0;
            for (size_t i = 0; i < count; i++) {
                if (!cee_win_same_name(entries[i], cee_win_name_length(entries[i]), text, name)) entries[kept++] = entries[i];
            }
            count = kept;
            owned[made_count++] = text;
            if (kinds[c] == 0u) entries[count++] = text;
        }
    }
    if (*error == 0) {
        size_t total = 0;
        for (size_t i = 0; i < count; i++) total += wcslen(entries[i]) + 1u;
        size_t extra = word != NULL ? wcslen(word) + 1u : 0u;
        made = (wchar_t *)ceesafe_alloc((total + extra + 2u) * sizeof(wchar_t), CEE_ALLOC_SYSTEM);
        if (made == NULL) {
            *error = ENOMEM;
        } else {
            size_t at = 0;
            for (size_t i = 0; i < count; i++) {
                size_t n = wcslen(entries[i]) + 1u;
                memcpy(made + at, entries[i], n * sizeof(wchar_t));
                at += n;
            }
            if (word != NULL) {
                memcpy(made + at, word, extra * sizeof(wchar_t));
                at += extra;
            }
            if (at == 0u) made[at++] = L'\0'; /* an empty block is two terminators */
            made[at] = L'\0';
        }
    }
    for (size_t i = 0; i < made_count; i++) ceesafe_free(owned[i], CEE_ALLOC_SYSTEM);
    if (owned != NULL) ceesafe_free(owned, CEE_ALLOC_SYSTEM);
    if (entries != NULL) ceesafe_free(entries, CEE_ALLOC_SYSTEM);
    if (all != NULL) (void)FreeEnvironmentStringsW(all);
    return made;
}

int64_t ceesafe_host_child_start_with(void const *arguments, uint64_t count, uint32_t streams, const uint64_t *handles,
                                    const uint8_t *kinds, uint32_t handed, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint64_t *handle, uint64_t *pipes) {
    const cee_str *texts = (const cee_str *)arguments;
    if (count == 0u || count > 4097u || handle == NULL || handed > CEE_HANDOVER_PLACES) return -(int64_t)EINVAL;
    cee_handover_read();
    wchar_t *wide = NULL;
    wchar_t *application = NULL;
    int64_t result = cee_win_command_line(texts[0], texts + 1, count - 1u, &wide);
    if (result == 0) result = cee_win_find_program(texts[0], cee_child_path((const cee_str *)environment_texts, environment_kinds, changes), &application); /* ADR 0259 §2.2 */
    if (result == 0) {
        (void)fflush(stdout);
        SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
        HANDLE nothing = INVALID_HANDLE_VALUE;
        if ((streams & 0x15u) != 0u) {
            nothing = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                                  OPEN_EXISTING, 0, NULL);
        }
        /* ADR 0280: a pipe for each piped stream, the child's end inheritable, this process's not. */
        HANDLE child_end[3] = {NULL, NULL, NULL};
        HANDLE parent_end[3] = {NULL, NULL, NULL};
        for (int which = 0; result == 0 && which < 3; which++) {
            if (((streams >> (2 * which)) & 3u) != 2u) continue;
            HANDLE readable = NULL, writable = NULL;
            if (pipes == NULL) {
                result = -(int64_t)EINVAL;
            } else if (!CreatePipe(&readable, &writable, &inherit, 0u)) {
                result = -(int64_t)cee_win_errno(GetLastError());
            } else {
                child_end[which] = which == 0 ? readable : writable;
                parent_end[which] = which == 0 ? writable : readable;
                if (!SetHandleInformation(parent_end[which], HANDLE_FLAG_INHERIT, 0)) {
                    result = -(int64_t)cee_win_errno(GetLastError());
                }
            }
        }
        STARTUPINFOW startup;
        PROCESS_INFORMATION process;
        memset(&startup, 0, sizeof startup);
        startup.cb = sizeof startup;
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = child_end[0] != NULL ? child_end[0]
                            : (streams & 3u) == 1u ? nothing : GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = child_end[1] != NULL ? child_end[1]
                             : ((streams >> 2) & 3u) == 1u ? nothing : GetStdHandle(STD_OUTPUT_HANDLE);
        startup.hStdError = child_end[2] != NULL ? child_end[2]
                            : ((streams >> 4) & 3u) == 1u ? nothing : GetStdHandle(STD_ERROR_HANDLE);
        /* The record of what is handed, under a name of this process's own, and the word that tells the child. */
        wchar_t word[64];
        wchar_t *environment = NULL;
        HANDLE section = NULL;
        cee_handover_record *record = NULL;
        if (handed != 0u) {
            (void)_snwprintf(word, 64u, L"%lsLocal\\cee-handover-%lu-%lu", cee_handover_name_w,
                             (unsigned long)GetCurrentProcessId(),
                             (unsigned long)ceesafe_atomic_add_u32(&cee_handover_made, 1u));
            word[63] = L'\0';
            size_t prefix = sizeof cee_handover_name_w / sizeof cee_handover_name_w[0] - 1u;
            section = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0u,
                                         (DWORD)sizeof(cee_handover_record), word + prefix);
            if (section != NULL) {
                record = (cee_handover_record *)MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0u, 0u,
                                                             sizeof(cee_handover_record));
            }
            if (record == NULL) result = -(int64_t)cee_win_errno(GetLastError());
        }
        if (result == 0) {
            int failed = 0;
            environment = cee_child_environment(handed != 0u ? word : NULL, (const cee_str *)environment_texts,
                                                environment_kinds, changes, clear, &failed);
            if (environment == NULL) result = -(int64_t)failed;
        }
        if (result != 0) {
            /* reported below */
        } else if ((streams & 0x15u) != 0u && nothing == INVALID_HANDLE_VALUE) {
            result = -(int64_t)cee_win_errno(GetLastError());
        } else if (!CreateProcessW(application, wide, NULL, NULL, TRUE,
                                   CREATE_NEW_PROCESS_GROUP | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED
                                       | cee_win_console_flag(),
                                   environment, NULL, &startup, &process)) {
            result = -(int64_t)cee_win_errno(GetLastError());
        } else {
            /* Suspended: it is given what it is handed, and a handle of the record, before its first instruction. */
            int failed = 0;
            for (uint32_t i = 0; failed == 0 && i < handed; i++) {
                record->kinds[i] = kinds[i];
                if (kinds[i] == 3u) {
                    HANDLE given = NULL;
                    if (!DuplicateHandle(GetCurrentProcess(), (HANDLE)(uintptr_t)handles[i], process.hProcess, &given, 0u,
                                         FALSE, DUPLICATE_SAME_ACCESS)) {
                        failed = cee_win_errno(GetLastError());
                    }
                    record->handles[i] = (uint64_t)(uintptr_t)given;
                } else if (kinds[i] == 1u || kinds[i] == 2u) {
                    if (WSADuplicateSocketW((SOCKET)(uintptr_t)handles[i], process.dwProcessId, &record->sockets[i]) != 0) {
                        failed = cee_wsa_errno(WSAGetLastError());
                    }
                } else {
                    failed = EINVAL;
                }
            }
            if (failed == 0 && handed != 0u) {
                HANDLE kept = NULL;
                record->count = handed;
                if (!DuplicateHandle(GetCurrentProcess(), section, process.hProcess, &kept, 0u, FALSE,
                                     DUPLICATE_SAME_ACCESS)) {
                    failed = cee_win_errno(GetLastError());
                }
            }
            if (failed != 0) {
                (void)TerminateProcess(process.hProcess, 1u);
                (void)CloseHandle(process.hThread);
                (void)CloseHandle(process.hProcess);
                result = -(int64_t)failed;
            } else {
                (void)ResumeThread(process.hThread);
                (void)CloseHandle(process.hThread);
                *handle = (uint64_t)(uintptr_t)process.hProcess;
                result = (int64_t)process.dwProcessId;
            }
        }
        if (record != NULL) (void)UnmapViewOfFile(record);
        if (section != NULL) (void)CloseHandle(section);
        if (environment != NULL) ceesafe_free(environment, CEE_ALLOC_SYSTEM);
        if (nothing != INVALID_HANDLE_VALUE) (void)CloseHandle(nothing);
        /* The child has its ends now (or never will): this process keeps its own only when the child started. */
        for (int which = 0; which < 3; which++) {
            if (child_end[which] != NULL) (void)CloseHandle(child_end[which]);
            if (parent_end[which] != NULL && result < 0) (void)CloseHandle(parent_end[which]);
            if (pipes != NULL) {
                pipes[which] = parent_end[which] != NULL && result >= 0 ? (uint64_t)(uintptr_t)parent_end[which]
                                                                        : UINT64_MAX;
            }
        }
    }
    if (wide != NULL) ceesafe_free(wide, CEE_ALLOC_SYSTEM);
    if (application != NULL) ceesafe_free(application, CEE_ALLOC_SYSTEM);
    return result;
}

/* ---- A child in a terminal of its own (ADR 0470; ceesafe/rt.h): a pseudo console -------------------------------
   Its calls are looked up: a Windows before 10 1809 has none, and MinGW declares them only for a newer _WIN32_WINNT
   than its default. The console reads what is typed from one pipe and writes what it shows to another; the child is
   started with the console as an attribute, and with no stream of this process's, which a redirected one would
   otherwise be for it. */
#ifndef PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
#define PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE 0x00020016
#endif
typedef HRESULT(WINAPI *cee_pseudo_console_create)(COORD, HANDLE, HANDLE, DWORD, void **);
typedef void(WINAPI *cee_pseudo_console_close)(void *);

int64_t ceesafe_host_terminal_start(void const *arguments, uint64_t count, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint32_t columns, uint32_t rows, uint64_t *handle, uint64_t *ends) {
    const cee_str *texts = (const cee_str *)arguments;
    if (count == 0u || count > 4097u || handle == NULL || ends == NULL) return -(int64_t)EINVAL;
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    cee_pseudo_console_create create =
        kernel != NULL ? (cee_pseudo_console_create)(void *)GetProcAddress(kernel, "CreatePseudoConsole") : NULL;
    cee_pseudo_console_close closer =
        kernel != NULL ? (cee_pseudo_console_close)(void *)GetProcAddress(kernel, "ClosePseudoConsole") : NULL;
    if (create == NULL || closer == NULL) return -(int64_t)EOPNOTSUPP;
    cee_handover_read();
    wchar_t *wide = NULL;
    wchar_t *application = NULL;
    int64_t result = cee_win_command_line(texts[0], texts + 1, count - 1u, &wide);
    if (result == 0) {
        result = cee_win_find_program(texts[0], cee_child_path((const cee_str *)environment_texts, environment_kinds, changes),
                                      &application);
    }
    HANDLE typed_read = NULL, typed_write = NULL, shown_read = NULL, shown_write = NULL;
    void *console = NULL;
    if (result == 0 && (!CreatePipe(&typed_read, &typed_write, NULL, 0u) || !CreatePipe(&shown_read, &shown_write, NULL, 0u))) {
        result = -(int64_t)cee_win_errno(GetLastError());
    }
    if (result == 0) {
        COORD size;
        size.X = (SHORT)(columns < 1u ? 1u : columns > 32767u ? 32767u : columns);
        size.Y = (SHORT)(rows < 1u ? 1u : rows > 32767u ? 32767u : rows);
        HRESULT made = create(size, typed_read, shown_write, 0u, &console);
        if (FAILED(made)) {
            console = NULL;
            result = -(int64_t)cee_win_errno((DWORD)HRESULT_CODE(made));
        }
    }
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = NULL;
    bool listed = false;
    if (result == 0) {
        SIZE_T room = 0;
        (void)InitializeProcThreadAttributeList(NULL, 1u, 0u, &room);
        attributes = (LPPROC_THREAD_ATTRIBUTE_LIST)ceesafe_alloc((size_t)room, CEE_ALLOC_SYSTEM);
        if (attributes == NULL) {
            result = -(int64_t)ENOMEM;
        } else if (!InitializeProcThreadAttributeList(attributes, 1u, 0u, &room)) {
            result = -(int64_t)cee_win_errno(GetLastError());
        } else {
            listed = true;
            if (!UpdateProcThreadAttribute(attributes, 0u, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, console, sizeof(void *),
                                           NULL, NULL)) {
                result = -(int64_t)cee_win_errno(GetLastError());
            }
        }
    }
    wchar_t *environment = NULL;
    if (result == 0) {
        int failed = 0;
        environment = cee_child_environment(NULL, (const cee_str *)environment_texts, environment_kinds, changes, clear,
                                            &failed);
        if (environment == NULL) result = -(int64_t)failed;
    }
    if (result == 0) {
        STARTUPINFOEXW startup;
        PROCESS_INFORMATION process;
        memset(&startup, 0, sizeof startup);
        startup.StartupInfo.cb = sizeof startup;
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = INVALID_HANDLE_VALUE;
        startup.StartupInfo.hStdOutput = INVALID_HANDLE_VALUE;
        startup.StartupInfo.hStdError = INVALID_HANDLE_VALUE;
        startup.lpAttributeList = attributes;
        (void)fflush(stdout);
        if (!CreateProcessW(application, wide, NULL, NULL, FALSE, EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
                            environment, NULL, &startup.StartupInfo, &process)) {
            result = -(int64_t)cee_win_errno(GetLastError());
        } else {
            /* A second handle of the process, for the wait that closes the console when the child has ended. */
            HANDLE watched = NULL;
            (void)CloseHandle(process.hThread);
            if (!DuplicateHandle(GetCurrentProcess(), process.hProcess, GetCurrentProcess(), &watched, 0u, FALSE,
                                 DUPLICATE_SAME_ACCESS)) {
                result = -(int64_t)cee_win_errno(GetLastError());
                (void)TerminateProcess(process.hProcess, 1u);
                (void)CloseHandle(process.hProcess);
            } else {
                *handle = (uint64_t)(uintptr_t)process.hProcess;
                ends[0] = (uint64_t)(uintptr_t)console;
                ends[1] = (uint64_t)(uintptr_t)typed_write;
                ends[2] = (uint64_t)(uintptr_t)shown_read;
                ends[3] = (uint64_t)(uintptr_t)watched;
                result = (int64_t)process.dwProcessId;
            }
        }
    }
    if (listed) DeleteProcThreadAttributeList(attributes);
    if (attributes != NULL) ceesafe_free(attributes, CEE_ALLOC_SYSTEM);
    if (environment != NULL) ceesafe_free(environment, CEE_ALLOC_SYSTEM);
    /* The console has its own handles of the ends it uses. */
    if (typed_read != NULL) (void)CloseHandle(typed_read);
    if (shown_write != NULL) (void)CloseHandle(shown_write);
    if (result < 0) {
        /* This process's ends first: a console that nobody reads from could not be closed. */
        if (typed_write != NULL) (void)CloseHandle(typed_write);
        if (shown_read != NULL) (void)CloseHandle(shown_read);
        if (console != NULL) closer(console);
    }
    if (wide != NULL) ceesafe_free(wide, CEE_ALLOC_SYSTEM);
    if (application != NULL) ceesafe_free(application, CEE_ALLOC_SYSTEM);
    return result;
}

int64_t ceesafe_host_child_start(void const *arguments, uint64_t count, uint32_t streams, uint64_t *handle) {
    return ceesafe_host_child_start_with(arguments, count, streams, NULL, NULL, 0u, NULL, NULL, 0u, 0u, handle, NULL);
}

/* ADR 0280: the parent's end of a child's pipe. A broken pipe is the end of the child's output, or EPIPE when
   writing to it. */
int64_t ceesafe_host_pipe_read(uint64_t end, uint8_t *buffer, uint64_t capacity) {
    DWORD got = 0;
    DWORD asked = capacity > 0x40000000u ? 0x40000000u : (DWORD)capacity;
    if (!ReadFile((HANDLE)(uintptr_t)end, buffer, asked, &got, NULL)) {
        DWORD failure = GetLastError();
        return failure == ERROR_BROKEN_PIPE ? 0 : -(int64_t)cee_win_errno(failure);
    }
    return (int64_t)got;
}
int64_t ceesafe_host_pipe_write(uint64_t end, uint8_t const *bytes, uint64_t length) {
    DWORD put = 0;
    DWORD asked = length > 0x40000000u ? 0x40000000u : (DWORD)length;
    if (!WriteFile((HANDLE)(uintptr_t)end, bytes, asked, &put, NULL)) {
        DWORD failure = GetLastError();
        return failure == ERROR_BROKEN_PIPE || failure == ERROR_NO_DATA ? -(int64_t)EPIPE
                                                                       : -(int64_t)cee_win_errno(failure);
    }
    return (int64_t)put;
}
void ceesafe_host_pipe_close(uint64_t end) { (void)CloseHandle((HANDLE)(uintptr_t)end); }
int64_t ceesafe_host_child_poll(uint64_t handle, uint32_t wait) {
    HANDLE process = (HANDLE)(uintptr_t)handle;
    DWORD waited = WaitForSingleObject(process, wait != 0u ? INFINITE : 0u);
    if (waited == WAIT_TIMEOUT) return 0;
    if (waited != WAIT_OBJECT_0) return -(int64_t)cee_win_errno(GetLastError());
    DWORD code = 0;
    if (!GetExitCodeProcess(process, &code)) return -(int64_t)cee_win_errno(GetLastError());
    return (int64_t)(((uint64_t)1u << 32) | (uint64_t)code);
}

int64_t ceesafe_host_child_signal(uint64_t handle, uint32_t kill_it) {
    HANDLE process = (HANDLE)(uintptr_t)handle;
    BOOL done = kill_it != 0u ? TerminateProcess(process, 1u)
                              : GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, GetProcessId(process));
    return done ? 0 : -(int64_t)cee_win_errno(GetLastError());
}

void ceesafe_host_child_forget(uint64_t handle, uint32_t ended) {
    (void)ended;
    (void)CloseHandle((HANDLE)(uintptr_t)handle);
}

int64_t ceesafe_host_pid(void) { return (int64_t)GetCurrentProcessId(); }

int64_t ceesafe_host_executable(uint8_t *buffer, uint64_t capacity) {
    wchar_t wide[4096];
    char text[4096];
    DWORD length = GetModuleFileNameW(NULL, wide, 4096u);
    if (length == 0u || length >= 4096u) return -(int64_t)(length == 0u ? cee_win_errno(GetLastError()) : ENAMETOOLONG);
    if (!cee_win_narrow(wide, text, (int)sizeof text)) return -(int64_t)EINVAL;
    uint64_t n = (uint64_t)strlen(text);
    if (n > capacity) return -(int64_t)ENAMETOOLONG;
    memcpy(buffer, text, (size_t)n);
    return (int64_t)n;
}

/* The DNS host name (GetComputerNameExW, ComputerNameDnsHostname), as Go's os.Hostname gives it. */
int64_t ceesafe_host_name(uint8_t *buffer, uint64_t capacity) {
    wchar_t wide[256];
    char text[1024];
    DWORD length = 256u;
    if (!GetComputerNameExW(ComputerNameDnsHostname, wide, &length)) return -(int64_t)cee_win_errno(GetLastError());
    if (!cee_win_narrow(wide, text, (int)sizeof text)) return -(int64_t)EINVAL;
    uint64_t n = (uint64_t)strlen(text);
    if (n > capacity) return -(int64_t)ENAMETOOLONG;
    memcpy(buffer, text, (size_t)n);
    return (int64_t)n;
}
#else
#include <sys/utsname.h> /* uname, for the host name (ADR 0347) */
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(__FreeBSD__)
#include <sys/sysctl.h>
#endif

/* ---- What a child is handed (ADR 0173; type-system.md §26.18) ----
 * The parent lists up to CEE_HANDOVER_PLACES descriptors, each with its kind (1 a TCP listener, 2 a UDP socket,
 * 3 shared memory). The child has them as descriptors 3, 4, ... in that order, and CEESAFE_HANDOVER in its environment
 * says their kinds, a letter each (L, D, M). Every other descriptor of the parent is closed in the child: by the
 * system where it can be asked to (macOS: POSIX_SPAWN_CLOEXEC_DEFAULT; glibc 2.34 and FreeBSD: closefrom as a file
 * action), and elsewhere because the runtime's descriptors are close-on-exec (cee_cloexec). */
#define CEE_HANDOVER_PLACES 16u
#define CEE_HANDOVER_NAME "CEESAFE_HANDOVER"

static uint32_t cee_handover_lock;                 /* guards the three below (ceesafe_atomic_*) */
static int cee_handover_count = -1;                /* -1: the environment has not been read yet */
static uint8_t cee_handover_kinds[CEE_HANDOVER_PLACES]; /* 0 once a place is taken */

/* Reads what this process was handed, once: the kinds, and each descriptor made close-on-exec, so that it is this
   process's alone. A program this one starts is told nothing: its environment is made without the name. */
static void cee_handover_read(void) {
    while (ceesafe_atomic_cas_u32(&cee_handover_lock, 0u, 1u) != 0u) {}
    if (cee_handover_count < 0) {
        int count = 0;
        const char *text = getenv(CEE_HANDOVER_NAME);
        for (; text != NULL && text[count] != '\0' && (uint32_t)count < CEE_HANDOVER_PLACES; count++) {
            char letter = text[count];
            uint8_t kind = letter == 'L' ? 1u : letter == 'D' ? 2u : letter == 'M' ? 3u : 0u;
            struct stat st;
            if (kind == 0u || fstat(3 + count, &st) != 0) break; /* not ours, or not what it says */
            cee_handover_kinds[count] = kind;
            cee_cloexec(3 + count);
        }
        cee_handover_count = count;
    }
    ceesafe_atomic_store_u32(&cee_handover_lock, 0u);
}

/* A hold of the handover's own on what `handle` names (a socket's descriptor; memory's as ceesafe_host_shared_map gave
   it): a duplicate at 64 or above, close-on-exec, or a negated errno. ceesafe_host_handover_release lets go of it. */
int64_t ceesafe_host_handover_hold(uint32_t kind, uint64_t handle) {
    int source = kind == 3u ? (int)handle - 1 : (int)handle;
    if (kind < 1u || kind > 3u || source < 0) return -(int64_t)EINVAL;
#if defined(F_DUPFD_CLOEXEC)
    int held = fcntl(source, F_DUPFD_CLOEXEC, 64);
#else
    int held = fcntl(source, F_DUPFD, 64);
    cee_cloexec(held);
#endif
    return held < 0 ? -(int64_t)errno : (int64_t)held;
}

void ceesafe_host_handover_release(uint32_t kind, uint64_t held) {
    (void)kind;
    (void)close((int)held);
}

/* Ends the connection of a socket held for `stream.closer()` (ADR 0175 §2.7), for both directions and for every
   holder of the socket: 0, or a negated errno. On macOS (and the BSDs) a socket whose peer has already sent its FIN
   refuses SHUT_RDWR with ENOTCONN and sends nothing, though it still takes SHUT_WR, which is what the peer must see:
   each direction is then shut on its own (ADR 0175 amendment 1). */
int64_t ceesafe_host_handover_shutdown(uint64_t held) {
    if (shutdown((int)held, SHUT_RDWR) == 0) return 0;
    int failed = errno;
    if (failed != ENOTCONN) return -(int64_t)failed;
    bool wrote = shutdown((int)held, SHUT_WR) == 0;
    bool read = shutdown((int)held, SHUT_RD) == 0;
    return wrote || read ? 0 : -(int64_t)ENOTCONN;
}

/* How many places this process was handed, with their kinds in `kinds` (0: taken). */
int64_t ceesafe_host_inherited(uint8_t *kinds, uint64_t capacity) {
    cee_handover_read();
    for (int i = 0; i < cee_handover_count && (uint64_t)i < capacity; i++) kinds[i] = cee_handover_kinds[i];
    return (int64_t)cee_handover_count;
}

/* Takes place `place`, which must be of `kind` and not yet taken (else ENOENT). A socket: out[0] its descriptor,
   out[1] its family (4 or 6), out[2] the port it is bound to. Memory: out as ceesafe_host_shared_map gives it. */
int64_t ceesafe_host_inherited_take(uint32_t place, uint32_t kind, uint64_t *out) {
    cee_handover_read();
    while (ceesafe_atomic_cas_u32(&cee_handover_lock, 0u, 1u) != 0u) {}
    bool mine = (int)place < cee_handover_count && kind != 0u && cee_handover_kinds[place] == kind;
    if (mine) cee_handover_kinds[place] = 0u;
    ceesafe_atomic_store_u32(&cee_handover_lock, 0u);
    if (!mine) return -(int64_t)ENOENT;
    int fd = 3 + (int)place;
#if defined(__ANDROID__)
    if (kind == 3u) return -(int64_t)EOPNOTSUPP; /* no shared memory by name there (ADR 0172) */
#else
    if (kind == 3u) return cee_shared_view(fd, 0u, out);
#endif
    struct sockaddr_storage local;
    socklen_t length = (socklen_t)sizeof local;
    if (getsockname(fd, (struct sockaddr *)&local, &length) != 0) {
        int error = errno;
        (void)close(fd);
        return -(int64_t)error;
    }
    if (kind == 1u) {
        (void)ceesafe_listener_placeholder(); /* ADR 0297: a successor's first stop needs no new descriptor either */
    }
    out[0] = (uint64_t)fd;
    out[1] = local.ss_family == AF_INET6 ? 6u : 4u;
    out[2] = local.ss_family == AF_INET6 ? (uint64_t)ntohs(((struct sockaddr_in6 *)&local)->sin6_port)
                                         : (uint64_t)ntohs(((struct sockaddr_in *)&local)->sin_port);
    return 0;
}

/* The length of the name of the variable `entry` ("NAME=VALUE"): to its first `=`. */
static size_t cee_variable_name_length(const char *entry) {
    size_t n = 0;
    while (entry[n] != 0 && entry[n] != '=') n++;
    return n;
}

/* The environment for a child (ADR 0258 §2.3): this process's (none, when `clear`) without CEESAFE_HANDOVER, with
   `changes` applied in order (each two texts of `texts`, name and value, and a kind, 0 set and 1 remove; names compared
   as bytes), and `word` (or nothing, if NULL) added. One block, freed by cee_child_environment_free with `*owned`: the
   list and its NULL, then (at `*owned`) the strings the changes made and a NULL. NULL with *error set: ENOMEM, or
   EINVAL for an empty name, a name with `=`, a zero byte, or CEESAFE_HANDOVER, the runtime's own. */
static char **cee_child_environment(char *word, const cee_str *texts, const uint8_t *kinds, uint64_t changes,
                                    uint32_t clear, char ***owned_out, int *error) {
    *error = 0;
    size_t count = 0;
    while (clear == 0u && environ != NULL && environ[count] != NULL) count++;
    size_t capacity = count + (size_t)changes + 2u;
    char **made = (char **)ceesafe_alloc((capacity + (size_t)changes + 1u) * sizeof(char *), CEE_ALLOC_SYSTEM);
    if (made == NULL) {
        *error = ENOMEM;
        return NULL;
    }
    char **owned = made + capacity;
    size_t made_count = 0;
    size_t kept = 0;
    size_t handover = strlen(CEE_HANDOVER_NAME);
    for (size_t i = 0; i < count; i++) {
        if (strncmp(environ[i], CEE_HANDOVER_NAME, handover) == 0 && environ[i][handover] == '=') continue;
        made[kept++] = environ[i];
    }
    for (uint64_t c = 0; *error == 0 && c < changes; c++) {
        cee_str name = texts[2u * c], value = texts[2u * c + 1u];
        int bad = name.len == 0u || (name.len == handover && memcmp(name.ptr, CEE_HANDOVER_NAME, handover) == 0);
        for (cee_usize i = 0; i < name.len; i++) bad = bad || name.ptr[i] == '=' || name.ptr[i] == 0;
        for (cee_usize i = 0; i < value.len; i++) bad = bad || value.ptr[i] == 0;
        if (bad) {
            *error = EINVAL;
            break;
        }
        char *text = (char *)ceesafe_alloc((size_t)name.len + (size_t)value.len + 2u, CEE_ALLOC_SYSTEM);
        if (text == NULL) {
            *error = ENOMEM;
            break;
        }
        memcpy(text, name.ptr, (size_t)name.len);
        text[name.len] = '=';
        if (value.len > 0u) memcpy(text + name.len + 1u, value.ptr, (size_t)value.len);
        text[name.len + 1u + value.len] = 0;
        owned[made_count++] = text;
        size_t remaining = 0;
        for (size_t i = 0; i < kept; i++) {
            if (!(cee_variable_name_length(made[i]) == (size_t)name.len && memcmp(made[i], name.ptr, (size_t)name.len) == 0)) {
                made[remaining++] = made[i];
            }
        }
        kept = remaining;
        if (kinds[c] == 0u) made[kept++] = text;
    }
    owned[made_count] = NULL;
    if (word != NULL) made[kept++] = word;
    made[kept] = NULL;
    if (*error != 0) {
        for (size_t i = 0; i < made_count; i++) ceesafe_free(owned[i], CEE_ALLOC_SYSTEM);
        ceesafe_free(made, CEE_ALLOC_SYSTEM);
        return NULL;
    }
    *owned_out = owned;
    return made;
}

/* Frees what cee_child_environment made. */
static void cee_child_environment_free(char **made, char **owned) {
    if (made == NULL) return;
    for (size_t i = 0; owned[i] != NULL; i++) ceesafe_free(owned[i], CEE_ALLOC_SYSTEM);
    ceesafe_free(made, CEE_ALLOC_SYSTEM);
}

/* Whether closing every descriptor from a number up can be a file action: glibc 2.34 and later, FreeBSD 14. The
   glibc test is nested: `__GLIBC_PREREQ(2, 34)` in the same condition as its `defined` is an error where the macro
   does not exist, since a condition is parsed whole before any of it is skipped (0.73.0 did not compile on FreeBSD
   for it). */
#if defined(__GLIBC__) && defined(__GLIBC_PREREQ)
#if __GLIBC_PREREQ(2, 34)
#define CEE_SPAWN_CLOSEFROM 1
#endif
#elif defined(__FreeBSD__)
#if __FreeBSD__ >= 14
#define CEE_SPAWN_CLOSEFROM 1
#endif
#endif

/* Has the child of `actions` and `attributes` keep descriptors 0 to `keep` - 1 and no other of this process's. */
static int cee_spawn_only(posix_spawn_file_actions_t *actions, posix_spawnattr_t *attributes, int keep) {
    int failed = 0;
#if defined(__APPLE__) && defined(POSIX_SPAWN_CLOEXEC_DEFAULT)
    failed = posix_spawnattr_setflags(attributes, POSIX_SPAWN_CLOEXEC_DEFAULT);
    for (int fd = 0; failed == 0 && fd < keep; fd++) failed = posix_spawn_file_actions_addinherit_np(actions, fd);
#elif defined(CEE_SPAWN_CLOSEFROM)
    (void)attributes;
    failed = posix_spawn_file_actions_addclosefrom_np(actions, keep);
#else
    (void)actions; (void)attributes; (void)keep; /* the runtime's descriptors are close-on-exec */
#endif
    return failed;
}

int64_t ceesafe_host_child_start_with(void const *arguments, uint64_t count, uint32_t streams, const uint64_t *handles,
                                    const uint8_t *kinds, uint32_t handed, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint64_t *handle, uint64_t *pipes) {
    const cee_str *texts = (const cee_str *)arguments;
    if (count == 0u || count > 4097u || handle == NULL || handed > CEE_HANDOVER_PLACES) return -(int64_t)EINVAL;
    cee_forgotten_reap(0);
    cee_handover_read(); /* what this process was handed is its own before it starts another */
    char **argv = (char **)ceesafe_alloc((size_t)(count + 1u) * sizeof(char *), CEE_ALLOC_SYSTEM);
    if (argv == NULL) return -(int64_t)ENOMEM;
    int32_t error = 0;
    uint64_t made = 0;
    for (; made < count; made++) {
        argv[made] = ceesafe_c_string(texts[made], &error);
        if (argv[made] == NULL) break;
    }
    /* What is handed is the handover's own holds (ceesafe_host_handover_hold): descriptors at 64 or above, so moving
       them to 3, 4, ... in the child overwrites none that is still to be moved, and close-on-exec, so the child has
       them only where they are moved to. */
    char word[sizeof(CEE_HANDOVER_NAME) + 1u + CEE_HANDOVER_PLACES + 1u];
    size_t written = (size_t)snprintf(word, sizeof word, "%s=", CEE_HANDOVER_NAME);
    for (uint32_t i = 0; error == 0 && i < handed; i++) {
        if (kinds[i] < 1u || kinds[i] > 3u || handles[i] < 64u) {
            error = EINVAL;
            break;
        }
        word[written++] = kinds[i] == 1u ? 'L' : kinds[i] == 2u ? 'D' : 'M';
    }
    word[written] = '\0';
    char **owned = NULL;
    int failed = 0;
    char **environment = error == 0 ? cee_child_environment(handed != 0u ? word : NULL, (const cee_str *)environment_texts,
                                                            environment_kinds, changes, clear, &owned, &failed)
                                    : NULL;
    if (error == 0 && environment == NULL) error = failed;
    /* ADR 0280: a pipe for each piped stream, both ends close-on-exec (the child's is moved onto its stream). */
    int piped[3][2] = {{-1, -1}, {-1, -1}, {-1, -1}};
    for (int which = 0; error == 0 && which < 3; which++) {
        if (((streams >> (2 * which)) & 3u) != 2u) continue;
        if (pipes == NULL || pipe(piped[which]) != 0) {
            error = pipes == NULL ? EINVAL : errno;
            break;
        }
        cee_cloexec(piped[which][0]);
        cee_cloexec(piped[which][1]);
#ifdef F_SETNOSIGPIPE
        if (which == 0) (void)fcntl(piped[0][1], F_SETNOSIGPIPE, 1); /* EPIPE, not SIGPIPE, when the child is gone */
#endif
    }
    int64_t result = 0;
    if (error != 0) {
        result = -(int64_t)error;
    } else {
        argv[count] = NULL;
        (void)fflush(stdout);
        pid_t pid = -1;
        posix_spawn_file_actions_t actions;
        posix_spawnattr_t attributes;
        int started = posix_spawn_file_actions_init(&actions);
        if (started == 0) {
            started = posix_spawnattr_init(&attributes);
            if (started == 0) {
                /* The pipes first, onto 0, 1 and 2: what is handed then moves onto 3, 4, ... over the ends left. */
                for (int which = 0; started == 0 && which < 3; which++) {
                    if (piped[which][0] >= 0) {
                        started = posix_spawn_file_actions_adddup2(&actions, which == 0 ? piped[0][0] : piped[which][1],
                                                                   which);
                    }
                }
                if (started == 0 && (streams & 3u) == 1u) {
                    started = posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
                }
                if (started == 0 && ((streams >> 2) & 3u) == 1u) {
                    started = posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0);
                }
                if (started == 0 && ((streams >> 4) & 3u) == 1u) {
                    started = posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0);
                }
                for (uint32_t i = 0; started == 0 && i < handed; i++) {
                    started = posix_spawn_file_actions_adddup2(&actions, (int)handles[i], 3 + (int)i);
                }
                if (started == 0) started = cee_spawn_only(&actions, &attributes, 3 + (int)handed);
                /* ADR 0259 §2.4: a bare name on the child's PATH when the options set it. */
                char *found = NULL;
                if (started == 0) {
                    started = cee_find_on_child_path(
                        argv[0], cee_child_path((const cee_str *)environment_texts, environment_kinds, changes), &found);
                }
                if (started == 0) started = posix_spawnp(&pid, found != NULL ? found : argv[0], &actions, &attributes, argv, environment);
                if (found != NULL) ceesafe_free(found, CEE_ALLOC_SYSTEM);
                (void)posix_spawnattr_destroy(&attributes);
            }
            (void)posix_spawn_file_actions_destroy(&actions);
        }
        if (started != 0) {
            result = -(int64_t)started;
        } else {
            *handle = (uint64_t)pid;
            result = (int64_t)pid;
        }
    }
    /* The child has its ends now (or never will): this process keeps its own only when the child started. */
    for (int which = 0; which < 3; which++) {
        if (piped[which][0] < 0) {
            if (pipes != NULL) pipes[which] = UINT64_MAX;
            continue;
        }
        int child_end = which == 0 ? piped[0][0] : piped[which][1];
        int parent_end = which == 0 ? piped[0][1] : piped[which][0];
        (void)close(child_end);
        if (result < 0) {
            (void)close(parent_end);
            pipes[which] = UINT64_MAX;
        } else {
            pipes[which] = (uint64_t)parent_end;
        }
    }
    cee_child_environment_free(environment, owned);
    for (uint64_t i = 0; i < made; i++) ceesafe_free(argv[i], CEE_ALLOC_SYSTEM);
    ceesafe_free(argv, CEE_ALLOC_SYSTEM);
    return result;
}

/* ---- A child in a terminal of its own (ADR 0470; ceesafe/rt.h): a pseudo-terminal --------------------------------
   fork and execve, not posix_spawn: the child has to lead a session of its own and take the terminal as that
   session's (setsid, TIOCSCTTY), which no file action does on every system. Between fork and execve the child calls
   only what a process with threads may call there; everything that allocates is made before. A pipe that closes on
   execve carries errno back when the start fails. */
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
int64_t ceesafe_host_terminal_start(void const *arguments, uint64_t count, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint32_t columns, uint32_t rows, uint64_t *handle, uint64_t *ends) {
    (void)arguments; (void)count; (void)environment_texts; (void)environment_kinds; (void)changes; (void)clear;
    (void)columns; (void)rows; (void)handle; (void)ends;
    return -(int64_t)EOPNOTSUPP;
}
#else
#include <sys/ioctl.h>
#include <termios.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif

/* The name of the other end of the pseudo-terminal `master`, copied under a lock: ptsname answers in one buffer for
   the whole process. 0, or an errno. */
static uint32_t cee_terminal_name_lock;
static int cee_terminal_name(int master, char *out, size_t room) {
    int failed = 0;
    while (ceesafe_atomic_cas_u32(&cee_terminal_name_lock, 0u, 1u) != 0u) {
    }
    const char *name = ptsname(master);
    if (name == NULL) {
        failed = errno != 0 ? errno : ENOTTY;
    } else if (strlen(name) + 1u > room) {
        failed = ENAMETOOLONG;
    } else {
        memcpy(out, name, strlen(name) + 1u);
    }
    ceesafe_atomic_store_u32(&cee_terminal_name_lock, 0u);
    return failed;
}

/* The child, from fork to execve: a session of its own with the terminal `name` as its controlling terminal and its
   three streams, the terminal given `size` (from its own end, which every system takes a size from), every signal
   as a new process has it, and no descriptor of the parent's but `report`, which closes on execve. Does not return:
   execve, or errno into `report` and _exit. */
static void cee_terminal_child(const char *name, const struct winsize *size, int report, const char *program,
                               char **argv, char **environment, int limit) {
    int slave = -1;
    /* The pipe's end out of the way of the three streams. */
    if (report < 3) report = fcntl(report, F_DUPFD, 3);
    if (report >= 0 && setsid() >= 0 && (slave = open(name, O_RDWR | O_NOCTTY)) >= 0
#ifdef TIOCSCTTY
        && ioctl(slave, TIOCSCTTY, 0) >= 0
#endif
        && ioctl(slave, TIOCSWINSZ, size) >= 0 && dup2(slave, 0) >= 0 && dup2(slave, 1) >= 0 && dup2(slave, 2) >= 0 &&
        (report == 3 || dup2(report, 3) >= 0)) {
        if (slave > 2 && slave != 3) (void)close(slave);
        report = 3;
        (void)fcntl(report, F_SETFD, FD_CLOEXEC);
        struct sigaction standard;
        memset(&standard, 0, sizeof standard);
        standard.sa_handler = SIG_DFL;
        (void)sigemptyset(&standard.sa_mask);
#ifdef NSIG
        for (int number = 1; number < NSIG; number++) (void)sigaction(number, &standard, NULL);
#else
        for (int number = 1; number < 32; number++) (void)sigaction(number, &standard, NULL);
#endif
        sigset_t none;
        (void)sigemptyset(&none);
        (void)sigprocmask(SIG_SETMASK, &none, NULL);
        /* What the program opened itself without close-on-exec (the runtime's own descriptors all close on exec):
           by one call where the system has one, else each number up to the limit on open files. */
#if defined(__FreeBSD__)
        (void)limit;
        closefrom(4);
#else
        int closed = -1;
#if defined(__linux__) && defined(SYS_close_range)
        closed = (int)syscall(SYS_close_range, 4u, ~0u, 0u); /* Linux 5.9 */
#endif
        if (closed != 0) {
            for (int fd = 4; fd < limit; fd++) (void)close(fd);
        }
#endif
        (void)execve(program, argv, environment);
    }
    int failure = errno;
    if (report >= 0) {
        ssize_t put;
        do {
            put = write(report, &failure, sizeof failure);
        } while (put < 0 && errno == EINTR);
    }
    _exit(127);
}

int64_t ceesafe_host_terminal_start(void const *arguments, uint64_t count, void const *environment_texts,
                                    uint8_t const *environment_kinds, uint64_t changes, uint32_t clear,
                                    uint32_t columns, uint32_t rows, uint64_t *handle, uint64_t *ends) {
    const cee_str *texts = (const cee_str *)arguments;
    if (count == 0u || count > 4097u || handle == NULL || ends == NULL) return -(int64_t)EINVAL;
    cee_forgotten_reap(0);
    cee_handover_read(); /* what this process was handed is its own before it starts another */
    char **argv = (char **)ceesafe_alloc((size_t)(count + 1u) * sizeof(char *), CEE_ALLOC_SYSTEM);
    if (argv == NULL) return -(int64_t)ENOMEM;
    int32_t error = 0;
    uint64_t made = 0;
    for (; made < count; made++) {
        argv[made] = ceesafe_c_string(texts[made], &error);
        if (argv[made] == NULL) break;
    }
    char **owned = NULL;
    int failed = 0;
    char **environment = error == 0 ? cee_child_environment(NULL, (const cee_str *)environment_texts, environment_kinds,
                                                            changes, clear, &owned, &failed)
                                    : NULL;
    if (error == 0 && environment == NULL) error = failed;
    /* execve searches no PATH: the child's when the options set it (ADR 0259 §2.4), else this process's, as
       posix_spawnp searches for Process.spawn. */
    char *found = NULL;
    if (error == 0) {
        const cee_str *path = cee_child_path((const cee_str *)environment_texts, environment_kinds, changes);
        cee_str own;
        if (path == NULL) {
            const char *text = getenv("PATH");
            if (text == NULL) text = "/usr/local/bin:/usr/bin:/bin";
            own.ptr = (const uint8_t *)text;
            own.len = (cee_usize)strlen(text);
            path = &own;
        }
        error = cee_find_on_child_path(argv[0], path, &found);
    }
    int master = -1;
    int report[2] = {-1, -1};
    char name[128];
    if (error == 0) {
        master = posix_openpt(O_RDWR | O_NOCTTY);
        if (master < 0) error = errno;
    }
    if (error == 0) {
        cee_cloexec(master);
        if (grantpt(master) < 0 || unlockpt(master) < 0) error = errno;
    }
    if (error == 0) error = cee_terminal_name(master, name, sizeof name);
    struct winsize size;
    memset(&size, 0, sizeof size);
    size.ws_col = (unsigned short)(columns < 1u ? 1u : columns > 32767u ? 32767u : columns);
    size.ws_row = (unsigned short)(rows < 1u ? 1u : rows > 32767u ? 32767u : rows);
    if (error == 0) {
        if (pipe(report) != 0) {
            error = errno;
        } else {
            cee_cloexec(report[0]);
            cee_cloexec(report[1]);
        }
    }
    int64_t result = 0;
    if (error != 0) {
        result = -(int64_t)error;
    } else {
        argv[count] = NULL;
        (void)fflush(stdout);
        long open_max = sysconf(_SC_OPEN_MAX);
        int limit = open_max < 0 || open_max > 1048576L ? 1048576 : (int)open_max;
        pid_t pid = fork();
        if (pid < 0) {
            result = -(int64_t)errno;
        } else if (pid == 0) {
            cee_terminal_child(name, &size, report[1], found != NULL ? found : argv[0], argv, environment, limit);
        } else {
            (void)close(report[1]);
            report[1] = -1;
            int failure = 0;
            ssize_t got;
            do {
                got = read(report[0], &failure, sizeof failure);
            } while (got < 0 && errno == EINTR);
            if (got > 0) {
                /* The child could not become the program: it has ended, and is taken here. */
                int status = 0;
                pid_t waited;
                do {
                    waited = waitpid(pid, &status, 0);
                } while (waited < 0 && errno == EINTR);
                result = -(int64_t)(failure != 0 ? failure : EIO);
            } else {
                *handle = (uint64_t)pid;
                ends[0] = (uint64_t)master;
                master = -1;
                result = (int64_t)pid;
            }
        }
    }
    if (report[0] >= 0) (void)close(report[0]);
    if (report[1] >= 0) (void)close(report[1]);
    if (master >= 0) (void)close(master);
    if (found != NULL) ceesafe_free(found, CEE_ALLOC_SYSTEM);
    cee_child_environment_free(environment, owned);
    for (uint64_t i = 0; i < made; i++) ceesafe_free(argv[i], CEE_ALLOC_SYSTEM);
    ceesafe_free(argv, CEE_ALLOC_SYSTEM);
    return result;
}
#endif

int64_t ceesafe_host_child_start(void const *arguments, uint64_t count, uint32_t streams, uint64_t *handle) {
    return ceesafe_host_child_start_with(arguments, count, streams, NULL, NULL, 0u, NULL, NULL, 0u, 0u, handle, NULL);
}

/* ADR 0280: the parent's end of a child's pipe. */
int64_t ceesafe_host_pipe_read(uint64_t end, uint8_t *buffer, uint64_t capacity) {
    size_t asked = capacity > (uint64_t)0x40000000u ? (size_t)0x40000000u : (size_t)capacity;
    ssize_t got;
    do {
        got = read((int)end, buffer, asked);
    } while (got < 0 && errno == EINTR);
    return got < 0 ? -(int64_t)errno : (int64_t)got;
}

int64_t ceesafe_host_pipe_write(uint64_t end, uint8_t const *bytes, uint64_t length) {
    size_t asked = length > (uint64_t)0x40000000u ? (size_t)0x40000000u : (size_t)length;
    ssize_t put;
#ifdef F_SETNOSIGPIPE
    do {
        put = write((int)end, bytes, asked);
    } while (put < 0 && errno == EINTR);
#else
    /* A pipe whose reader is gone raises SIGPIPE, which would end this program: blocked for the write, and taken
       back if the write raised it (and it was not already pending). What the write returned does not say whether it
       did: a write that waits on a full pipe and has moved a part when the reader goes returns that part and raises
       the signal too (Linux), and the write after it is EPIPE. */
    sigset_t only, before, pending;
    (void)sigemptyset(&only);
    (void)sigaddset(&only, SIGPIPE);
    (void)sigpending(&pending);
    int was_pending = sigismember(&pending, SIGPIPE) == 1;
    (void)pthread_sigmask(SIG_BLOCK, &only, &before);
    do {
        put = write((int)end, bytes, asked);
    } while (put < 0 && errno == EINTR);
    int failure = errno;
    if (!was_pending) {
        (void)sigpending(&pending);
        if (sigismember(&pending, SIGPIPE) == 1) {
            int taken = 0;
            (void)sigwait(&only, &taken);
        }
    }
    (void)pthread_sigmask(SIG_SETMASK, &before, NULL);
    errno = failure;
#endif
    return put < 0 ? -(int64_t)errno : (int64_t)put;
}

void ceesafe_host_pipe_close(uint64_t end) { (void)close((int)end); }

int64_t ceesafe_host_child_poll(uint64_t handle, uint32_t wait) {
    cee_forgotten_reap(0);
    int status = 0;
    pid_t waited;
    do {
        waited = waitpid((pid_t)handle, &status, wait != 0u ? 0 : WNOHANG);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) return -(int64_t)errno;
    if (waited == 0) return 0;
    if (WIFEXITED(status)) return (int64_t)(((uint64_t)1u << 32) | (uint64_t)(uint32_t)WEXITSTATUS(status));
    return (int64_t)(((uint64_t)2u << 32) | (uint64_t)(uint32_t)WTERMSIG(status));
}

int64_t ceesafe_host_child_signal(uint64_t handle, uint32_t kill_it) {
    return kill((pid_t)handle, kill_it != 0u ? SIGKILL : SIGTERM) == 0 ? 0 : -(int64_t)errno;
}

void ceesafe_host_child_forget(uint64_t handle, uint32_t ended) {
    if (ended == 0u) cee_forgotten_reap((pid_t)handle);
}

int64_t ceesafe_host_pid(void) { return (int64_t)getpid(); }

int64_t ceesafe_host_executable(uint8_t *buffer, uint64_t capacity) {
    char found[4096];
    char real[4096];
#if defined(__APPLE__)
    uint32_t size = (uint32_t)sizeof found;
    if (_NSGetExecutablePath(found, &size) != 0) return -(int64_t)ENAMETOOLONG;
#elif defined(__FreeBSD__)
    int name[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
    size_t size = sizeof found;
    if (sysctl(name, 4, found, &size, NULL, 0) != 0) return -(int64_t)errno;
#else
    ssize_t length = readlink("/proc/self/exe", found, sizeof found - 1u);
    if (length < 0) return -(int64_t)errno;
    found[length] = 0;
#endif
    if (realpath(found, real) == NULL) return -(int64_t)errno;
    uint64_t n = (uint64_t)strlen(real);
    if (n > capacity) return -(int64_t)ENAMETOOLONG;
    memcpy(buffer, real, (size_t)n);
    return (int64_t)n;
}

/* The host name, uname(2)'s nodename, as Go's os.Hostname gives it: always terminated there (unlike gethostname's
   buffer when the name is cut). */
int64_t ceesafe_host_name(uint8_t *buffer, uint64_t capacity) {
    struct utsname u;
    if (uname(&u) < 0) return -(int64_t)errno;
    uint64_t n = (uint64_t)strnlen(u.nodename, sizeof u.nodename);
    if (n > capacity) return -(int64_t)ENAMETOOLONG;
    memcpy(buffer, u.nodename, (size_t)n);
    return (int64_t)n;
}
#endif

/* ---- Random bytes (ADR 0060) and HashMap's per-process key (ADR 0052 §3.2), from the system's source. ---- */

#if !defined(_WIN32) && !defined(CEE_COSMOOS) && defined(__has_include)
#if __has_include(<sys/random.h>) && defined(__linux__)
#include <sys/random.h>
#define CEE_HAVE_GETRANDOM 1
#endif
#endif
#include <limits.h> /* SSIZE_MAX, ULONG_MAX */
#if defined(_WIN32)
#include <bcrypt.h>
#if defined(_MSC_VER)
#pragma comment(lib, "bcrypt.lib")
#endif
#endif

static uint64_t cee_random_words[2];
static uint32_t cee_random_state; /* 0 not read, 1 being read, 2 read (ceesafe_atomic_*) */

/* Fills `out` from the system's cryptographic random source: 0, or a negated errno with `out` partly written. */
int64_t ceesafe_random_fill(uint8_t *out, uint64_t length) {
#if defined(_WIN32)
    while (length > 0u) {
        ULONG piece = length > (uint64_t)ULONG_MAX ? ULONG_MAX : (ULONG)length;
        if (!BCRYPT_SUCCESS(BCryptGenRandom(NULL, out, piece, BCRYPT_USE_SYSTEM_PREFERRED_RNG))) {
            return -(int64_t)EIO;
        }
        out += piece;
        length -= piece;
    }
    return 0;
#elif defined(CEE_COSMOOS)
    /* CosmoOS's getrandom (ADR 0343): at most 256 bytes a call; it waits until the kernel's pool is seeded. */
    while (length > 0u) {
        size_t want = length > 256u ? 256u : (size_t)length;
        long n = cosmo_getrandom(out, want);
        if (n <= 0) {
            return n < 0 ? (int64_t)n : -(int64_t)EIO;
        }
        out += n;
        length -= (uint64_t)n;
    }
    return 0;
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__)
    arc4random_buf(out, (size_t)length);
    return 0;
#else
    uint64_t done = 0;
#if defined(CEE_HAVE_GETRANDOM)
#if defined(__ANDROID__) && __ANDROID_API__ < 28
    /* getrandom is Android's from API level 28 (weak below it, ADR 0188 §2.2): /dev/urandom on an older one. */
    if (__builtin_available(android 28, *)) {
#else
    {
#endif
        while (done < length) {
            size_t want = length - done > (uint64_t)SSIZE_MAX ? (size_t)SSIZE_MAX : (size_t)(length - done);
            ssize_t n = getrandom(out + done, want, 0);
            if (n < 0) {
                if (errno == EINTR) continue;
                if (errno == ENOSYS) break; /* before Linux 3.17: /dev/urandom below */
                return -(int64_t)errno;
            }
            done += (uint64_t)n;
        }
    }
#endif
    if (done < length) {
        int fd = open("/dev/urandom", O_RDONLY);
        if (fd < 0) {
            return -(int64_t)(errno != 0 ? errno : EIO);
        }
        while (done < length) {
            size_t want = length - done > (uint64_t)SSIZE_MAX ? (size_t)SSIZE_MAX : (size_t)(length - done);
            ssize_t n = read(fd, out + done, want);
            if (n <= 0) {
                if (n < 0 && errno == EINTR) continue;
                int error = n < 0 ? errno : EIO;
                (void)ceesafe_fd_close(fd);
                return -(int64_t)error;
            }
            done += (uint64_t)n;
        }
        (void)ceesafe_fd_close(fd);
    }
    return 0;
#endif
}

/* ---- The machine's network addresses (ADR 0276), for lib/std's NetworkInterfaces --------------------------------
 * Writes one record per address into out, while they fit:
 *   [family 4 or 6][flags: 1 up, 2 loopback][prefix length][name length][interface index, u32 little-endian]
 *   [the address, 4 or 16 bytes][the name]
 * and returns the bytes all records need (call again with that capacity if it is more), or a negated errno. */
#if defined(_WIN32) || (!defined(CEE_COSMOOS) && defined(CEE_HAVE_IFADDRS))
static uint64_t cee_netif_record(uint8_t *out, uint64_t capacity, uint64_t at, int v6, unsigned flags,
                                 unsigned prefix, uint32_t index, const uint8_t *address, const char *name) {
    size_t name_length = name != NULL ? strlen(name) : 0u;
    if (name_length > 255u) name_length = 255u;
    uint64_t size = 8u + (v6 ? 16u : 4u) + (uint64_t)name_length;
    if (at + size <= capacity) {
        uint8_t *p = out + at;
        p[0] = (uint8_t)(v6 ? 6 : 4);
        p[1] = (uint8_t)flags;
        p[2] = (uint8_t)prefix;
        p[3] = (uint8_t)name_length;
        p[4] = (uint8_t)index;
        p[5] = (uint8_t)(index >> 8);
        p[6] = (uint8_t)(index >> 16);
        p[7] = (uint8_t)(index >> 24);
        memcpy(p + 8, address, v6 ? 16u : 4u);
        if (name_length > 0u) memcpy(p + 8 + (v6 ? 16u : 4u), name, name_length);
    }
    return at + size;
}

static unsigned cee_netif_prefix(const uint8_t *mask, size_t length) {
    unsigned bits = 0;
    for (size_t k = 0; k < length; k++) {
        uint8_t b = mask[k];
        while (b & 0x80u) { bits++; b = (uint8_t)(b << 1); }
        if (mask[k] != 0xFFu) break;
    }
    return bits;
}
#endif

#if defined(_WIN32)
/* GetAdaptersAddresses is iphlpapi's, loaded the first time so no program needs another library to link. */
typedef ULONG(WINAPI *cee_get_adapters_fn)(ULONG, ULONG, PVOID, PVOID, PULONG);
#endif

int64_t ceesafe_net_addresses(uint8_t *out, uint64_t capacity) {
    uint64_t at = 0;
#if defined(_WIN32)
    static cee_get_adapters_fn get_adapters = NULL;
    if (get_adapters == NULL) {
        HMODULE library = LoadLibraryW(L"iphlpapi.dll");
        FARPROC found = library != NULL ? GetProcAddress(library, "GetAdaptersAddresses") : NULL;
        if (found == NULL) return -(int64_t)EOPNOTSUPP;
        memcpy(&get_adapters, &found, sizeof get_adapters);
    }
    ULONG size = 16384;
    uint8_t *buffer = NULL;
    ULONG status = ERROR_BUFFER_OVERFLOW;
    for (int tries = 0; tries < 4 && status == ERROR_BUFFER_OVERFLOW; tries++) {
        if (buffer != NULL) ceesafe_free(buffer, CEE_ALLOC_SYSTEM);
        buffer = (uint8_t *)ceesafe_alloc((size_t)size, CEE_ALLOC_SYSTEM);
        if (buffer == NULL) return -(int64_t)ENOMEM;
        status = get_adapters(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL,
                              buffer, &size);
    }
    if (status != 0) {
        if (buffer != NULL) ceesafe_free(buffer, CEE_ALLOC_SYSTEM);
        return status == 232 /* ERROR_NO_DATA */ ? 0 : -(int64_t)EIO;
    }
    for (IP_ADAPTER_ADDRESSES *a = (IP_ADAPTER_ADDRESSES *)buffer; a != NULL; a = a->Next) {
        unsigned flags = (a->OperStatus == IfOperStatusUp ? 1u : 0u)
                       | (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK ? 2u : 0u);
        for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u != NULL; u = u->Next) {
            struct sockaddr *sa = u->Address.lpSockaddr;
            if (sa == NULL) continue;
            if (sa->sa_family == AF_INET) {
                at = cee_netif_record(out, capacity, at, 0, flags, u->OnLinkPrefixLength, (uint32_t)a->IfIndex,
                                      (const uint8_t *)&((struct sockaddr_in *)sa)->sin_addr, a->AdapterName);
            } else if (sa->sa_family == AF_INET6) {
                at = cee_netif_record(out, capacity, at, 1, flags, u->OnLinkPrefixLength, (uint32_t)a->Ipv6IfIndex,
                                      (const uint8_t *)&((struct sockaddr_in6 *)sa)->sin6_addr, a->AdapterName);
            }
        }
    }
    ceesafe_free(buffer, CEE_ALLOC_SYSTEM);
    return (int64_t)at;
#elif defined(CEE_COSMOOS) || !defined(CEE_HAVE_IFADDRS)
    (void)out; (void)capacity; (void)at;
    return -(int64_t)EOPNOTSUPP;
#else
#if defined(__ANDROID__) && __ANDROID_API__ < 24
    if (!__builtin_available(android 24, *)) return -(int64_t)EOPNOTSUPP; /* getifaddrs: API level 24 */
#endif
    struct ifaddrs *list = NULL;
    if (getifaddrs(&list) != 0) return -(int64_t)errno;
    for (struct ifaddrs *i = list; i != NULL; i = i->ifa_next) {
        if (i->ifa_addr == NULL) continue;
        unsigned flags = ((i->ifa_flags & IFF_UP) && (i->ifa_flags & IFF_RUNNING) ? 1u : 0u)
                       | ((i->ifa_flags & IFF_LOOPBACK) ? 2u : 0u);
        uint32_t index = (uint32_t)if_nametoindex(i->ifa_name);
        if (i->ifa_addr->sa_family == AF_INET) {
            unsigned prefix = i->ifa_netmask != NULL
                ? cee_netif_prefix((const uint8_t *)&((struct sockaddr_in *)i->ifa_netmask)->sin_addr, 4) : 32u;
            at = cee_netif_record(out, capacity, at, 0, flags, prefix, index,
                                  (const uint8_t *)&((struct sockaddr_in *)i->ifa_addr)->sin_addr, i->ifa_name);
        } else if (i->ifa_addr->sa_family == AF_INET6) {
            unsigned prefix = i->ifa_netmask != NULL
                ? cee_netif_prefix((const uint8_t *)&((struct sockaddr_in6 *)i->ifa_netmask)->sin6_addr, 16) : 128u;
            at = cee_netif_record(out, capacity, at, 1, flags, prefix, index,
                                  (const uint8_t *)&((struct sockaddr_in6 *)i->ifa_addr)->sin6_addr, i->ifa_name);
        }
    }
    freeifaddrs(list);
    return (int64_t)at;
#endif
}

void ceesafe_random_key(uint64_t *key) {
    if (ceesafe_atomic_load_u32(&cee_random_state) != 2u) {
        if (ceesafe_atomic_cas_u32(&cee_random_state, 0u, 1u) == 0u) {
            uint8_t bytes[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
                                 0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c}; /* kept where there is no source */
            uint8_t fresh[16];
            if (ceesafe_random_fill(fresh, sizeof fresh) == 0) {
                ceesafe_mem_copy(bytes, fresh, sizeof bytes);
            }
            uint64_t a = 0, b = 0;
            for (unsigned k = 0; k < 8u; k++) {
                a |= (uint64_t)bytes[k] << (8u * k);
                b |= (uint64_t)bytes[8u + k] << (8u * k);
            }
            cee_random_words[0] = a;
            cee_random_words[1] = b;
            ceesafe_atomic_store_u32(&cee_random_state, 2u);
        } else {
            while (ceesafe_atomic_load_u32(&cee_random_state) != 2u) {
            }
        }
    }
    key[0] = cee_random_words[0];
    key[1] = cee_random_words[1];
}

/* ---- CRC-32C on the CPU's instruction (ADR 0089): SSE4.2 `crc32` on x86-64, the CRC extension's `crc32c` on
 * AArch64. lib/std's Crc32c asks ceesafe_crc32c_available at each update and keeps its tables where it says 0. The
 * instruction is reached by inline assembly (GCC, clang) or the compiler's intrinsics (MSVC), so no file needs a
 * target flag and no helper library is linked; whether the CPU has it is asked of the CPU or the system, once. ---- */
#if defined(__aarch64__) && defined(__APPLE__)
#include <sys/sysctl.h>
#elif defined(__aarch64__) && defined(__linux__) && !defined(CEE_COSMOOS) && defined(__has_include)
#if __has_include(<sys/auxv.h>)
#include <sys/auxv.h>
#define CEE_HAVE_GETAUXVAL 1
#endif
#endif
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

#if (defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))) || (defined(_MSC_VER) && defined(_M_X64))
#define CEE_CRC32C_X86 1
#elif (defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))) || (defined(_MSC_VER) && defined(_M_ARM64))
#define CEE_CRC32C_ARM 1
#endif

static uint32_t cee_crc32c_state; /* 0 not asked, 1 no instruction, 2 the instruction (ceesafe_atomic_*) */

static bool cee_crc32c_probe(void) {
#if defined(CEE_CRC32C_X86) && defined(_MSC_VER) && !defined(__clang__)
    int regs[4];
    __cpuid(regs, 1);
    return ((unsigned)regs[2] & (1u << 20)) != 0u; /* CPUID.1:ECX.SSE4_2 */
#elif defined(CEE_CRC32C_X86)
    uint32_t a = 1u, b, c = 0u, d;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    (void)a;
    (void)b;
    (void)d;
    return (c & (1u << 20)) != 0u; /* CPUID.1:ECX.SSE4_2 */
#elif defined(CEE_CRC32C_ARM) && defined(__ARM_FEATURE_CRC32)
    return true; /* the compiler's target has it (every Apple arm64 Mac, ARMv8.1 and later) */
#elif defined(CEE_CRC32C_ARM) && defined(__APPLE__)
    int has = 0;
    size_t size = sizeof has;
    return sysctlbyname("hw.optional.armv8_crc32", &has, &size, NULL, 0) == 0 && has != 0;
#elif defined(CEE_CRC32C_ARM) && defined(CEE_HAVE_GETAUXVAL)
    return (getauxval(AT_HWCAP) & (1ul << 7)) != 0u; /* HWCAP_CRC32 */
#elif defined(CEE_CRC32C_ARM) && defined(_MSC_VER) && !defined(__clang__)
    return IsProcessorFeaturePresent(PF_ARM_V8_CRC32_INSTRUCTIONS_AVAILABLE) != 0;
#else
    return false;
#endif
}

uint32_t ceesafe_crc32c_available(void) {
    uint32_t state = ceesafe_atomic_load_u32(&cee_crc32c_state);
    if (state == 0u) {
        state = cee_crc32c_probe() ? 2u : 1u;
        ceesafe_atomic_store_u32(&cee_crc32c_state, state); /* racing threads store the same answer */
    }
    return state == 2u ? 1u : 0u;
}

#if defined(CEE_CRC32C_X86) || defined(CEE_CRC32C_ARM)
static inline uint32_t cee_crc32c_u64(uint32_t crc, uint64_t v) {
#if defined(CEE_CRC32C_X86) && defined(_MSC_VER) && !defined(__clang__)
    return (uint32_t)_mm_crc32_u64(crc, v);
#elif defined(CEE_CRC32C_X86)
    uint64_t c = crc;
    __asm__("crc32q %1, %0" : "+r"(c) : "rm"(v));
    return (uint32_t)c;
#elif defined(_MSC_VER) && !defined(__clang__)
    return __crc32cd(crc, v);
#elif defined(__ARM_FEATURE_CRC32)
    __asm__("crc32cx %w0, %w0, %x1" : "+r"(crc) : "r"(v));
    return crc;
#else
    __asm__(".arch_extension crc\n\tcrc32cx %w0, %w0, %x1" : "+r"(crc) : "r"(v));
    return crc;
#endif
}

static inline uint32_t cee_crc32c_u8(uint32_t crc, uint8_t v) {
#if defined(CEE_CRC32C_X86) && defined(_MSC_VER) && !defined(__clang__)
    return _mm_crc32_u8(crc, v);
#elif defined(CEE_CRC32C_X86)
    __asm__("crc32b %1, %0" : "+r"(crc) : "rm"(v));
    return crc;
#elif defined(_MSC_VER) && !defined(__clang__)
    return __crc32cb(crc, v);
#elif defined(__ARM_FEATURE_CRC32)
    __asm__("crc32cb %w0, %w0, %w1" : "+r"(crc) : "r"((uint32_t)v));
    return crc;
#else
    __asm__(".arch_extension crc\n\tcrc32cb %w0, %w0, %w1" : "+r"(crc) : "r"((uint32_t)v));
    return crc;
#endif
}
#endif

/* The register `crc` (reflected, before the final XOR, as Crc32c keeps it) after `length` bytes. Called only after
 * ceesafe_crc32c_available() said 1; on a target without the instruction it returns `crc` unchanged. */
uint32_t ceesafe_crc32c_update(uint32_t crc, const uint8_t *bytes, uint64_t length) {
#if defined(CEE_CRC32C_X86) || defined(CEE_CRC32C_ARM)
    while (length >= 8u) {
        uint64_t word;
        ceesafe_mem_copy(&word, bytes, sizeof word); /* little-endian on both, as the reflected CRC wants */
        crc = cee_crc32c_u64(crc, word);
        bytes += 8;
        length -= 8u;
    }
    while (length > 0u) {
        crc = cee_crc32c_u8(crc, *bytes);
        bytes++;
        length--;
    }
#else
    (void)bytes;
    (void)length;
#endif
    return crc;
}

/* ---- CRC-32 (IEEE: polynomial 0x04C11DB7, reflected 0xEDB88320) on the CPU (ADR 0194 §2.3): the CRC extension's
 * `crc32x` and `crc32b` on AArch64, with Crc32c's probe and the same one chain; on x86-64, whose `crc32` is CRC-32C
 * only, carry-less multiply folding (PCLMULQDQ, SSE4.1; Gopal et al., Intel, "Fast CRC Computation for Generic
 * Polynomials Using PCLMULQDQ", 2009). lib/std's Crc32 asks ceesafe_crc32_available at each update how many bytes the
 * path takes at a time (1, 64, or 0 for none) and runs its tables on the rest. The x86-64 path is reached by the
 * compiler's intrinsics under a target attribute on the functions that use them, as AES-GCM's below, so no file
 * needs a target flag; whether the CPU has it is asked of the CPU or the system, once. ---- */
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define CEE_CRC32_X86 1
#define CEE_CRC32_TARGET __attribute__((target("pclmul,sse4.1")))
#elif defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#include <immintrin.h>
#define CEE_CRC32_X86 1
#define CEE_CRC32_TARGET
#endif

static uint32_t cee_crc32_state; /* 0 not asked, 1 no instructions, 2 the instructions (ceesafe_atomic_*) */

static bool cee_crc32_probe(void) {
#if defined(CEE_CRC32_X86) && defined(_MSC_VER) && !defined(__clang__)
    int regs[4];
    __cpuid(regs, 1);
    return ((unsigned)regs[2] & 0x00080002u) == 0x00080002u; /* CPUID.1:ECX: PCLMULQDQ (1), SSE4.1 (19) */
#elif defined(CEE_CRC32_X86)
    uint32_t a = 1u, b, c = 0u, d;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    (void)a;
    (void)b;
    (void)d;
    return (c & 0x00080002u) == 0x00080002u; /* CPUID.1:ECX: PCLMULQDQ (1), SSE4.1 (19) */
#elif defined(CEE_CRC32C_ARM)
    return cee_crc32c_probe(); /* the CRC extension has both polynomials */
#else
    return false;
#endif
}

uint32_t ceesafe_crc32_available(void) {
    uint32_t state = ceesafe_atomic_load_u32(&cee_crc32_state);
    if (state == 0u) {
        state = cee_crc32_probe() ? 2u : 1u;
        ceesafe_atomic_store_u32(&cee_crc32_state, state); /* racing threads store the same answer */
    }
#if defined(CEE_CRC32_X86)
    return state == 2u ? 64u : 0u;
#else
    return state == 2u ? 1u : 0u;
#endif
}

/* The register after `length` bytes, a bit at a time: only for the bytes past the fast path's multiple, which
 * lib/std's Crc32 never passes. */
static uint32_t cee_crc32_bits(uint32_t crc, const uint8_t *bytes, uint64_t length) {
    while (length > 0u) {
        uint32_t bit;
        crc ^= *bytes;
        for (bit = 0u; bit < 8u; bit++) {
            crc = (crc & 1u) != 0u ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
        bytes++;
        length--;
    }
    return crc;
}

#if defined(CEE_CRC32C_ARM)
static inline uint32_t cee_crc32_u64(uint32_t crc, uint64_t v) {
#if defined(_MSC_VER) && !defined(__clang__)
    return __crc32d(crc, v);
#elif defined(__ARM_FEATURE_CRC32)
    __asm__("crc32x %w0, %w0, %x1" : "+r"(crc) : "r"(v));
    return crc;
#else
    __asm__(".arch_extension crc\n\tcrc32x %w0, %w0, %x1" : "+r"(crc) : "r"(v));
    return crc;
#endif
}

static inline uint32_t cee_crc32_u8(uint32_t crc, uint8_t v) {
#if defined(_MSC_VER) && !defined(__clang__)
    return __crc32b(crc, v);
#elif defined(__ARM_FEATURE_CRC32)
    __asm__("crc32b %w0, %w0, %w1" : "+r"(crc) : "r"((uint32_t)v));
    return crc;
#else
    __asm__(".arch_extension crc\n\tcrc32b %w0, %w0, %w1" : "+r"(crc) : "r"((uint32_t)v));
    return crc;
#endif
}
#endif

#if defined(CEE_CRC32_X86)
/* The folding constants of the reflected CRC-32, each x^d mod P bit-reflected and shifted left one (33 bits), as the
 * paper's reflected form wants them: K1, K2 fold a 128-bit lane over 512 bits (d = 4·128 + 32, 4·128 − 32), K3, K4
 * over 128 (d = 128 + 32, 128 − 32), K5 is d = 64; MU is floor(x^64 / P) and POLY P, both reflected. They are
 * computed and checked against these lines by tools/oracles/crc_model.py. */
#define CEE_CRC32_K1 0x154442BD4LL
#define CEE_CRC32_K2 0x1C6E41596LL
#define CEE_CRC32_K3 0x1751997D0LL
#define CEE_CRC32_K4 0x0CCAA009ELL
#define CEE_CRC32_K5 0x163CD6124LL
#define CEE_CRC32_MU 0x1F7011641LL
#define CEE_CRC32_POLY 0x1DB710641LL

CEE_CRC32_TARGET static inline __m128i cee_crc32_load(const uint8_t *p) {
    return _mm_loadu_si128((const __m128i *)(const void *)p);
}

/* `x` carried forward over the distance whose constants are `k`'s halves, plus `next`. */
CEE_CRC32_TARGET static inline __m128i cee_crc32_fold(__m128i x, __m128i k, __m128i next) {
    return _mm_xor_si128(_mm_xor_si128(_mm_clmulepi64_si128(x, k, 0x00), _mm_clmulepi64_si128(x, k, 0x11)), next);
}

/* The register after `length` bytes, a nonzero multiple of 64: four lanes folded 64 bytes a step, then into one, then
 * to 64 bits and reduced to 32 by Barrett's method (the paper's §4 and its Figure 12, in the reflected form). */
CEE_CRC32_TARGET static uint32_t cee_crc32_fold64(uint32_t crc, const uint8_t *bytes, uint64_t length) {
    const __m128i k12 = _mm_set_epi64x(CEE_CRC32_K2, CEE_CRC32_K1);
    const __m128i k34 = _mm_set_epi64x(CEE_CRC32_K4, CEE_CRC32_K3);
    const __m128i k5 = _mm_set_epi64x(0, CEE_CRC32_K5);
    const __m128i barrett = _mm_set_epi64x(CEE_CRC32_MU, CEE_CRC32_POLY);
    const __m128i low32 = _mm_set_epi32(0, 0, 0, -1);
    __m128i x0 = _mm_xor_si128(cee_crc32_load(bytes), _mm_cvtsi32_si128((int)crc));
    __m128i x1 = cee_crc32_load(bytes + 16);
    __m128i x2 = cee_crc32_load(bytes + 32);
    __m128i x3 = cee_crc32_load(bytes + 48);
    __m128i t;
    bytes += 64;
    length -= 64u;
    while (length >= 64u) {
        x0 = cee_crc32_fold(x0, k12, cee_crc32_load(bytes));
        x1 = cee_crc32_fold(x1, k12, cee_crc32_load(bytes + 16));
        x2 = cee_crc32_fold(x2, k12, cee_crc32_load(bytes + 32));
        x3 = cee_crc32_fold(x3, k12, cee_crc32_load(bytes + 48));
        bytes += 64;
        length -= 64u;
    }
    x0 = cee_crc32_fold(x0, k34, x1);
    x0 = cee_crc32_fold(x0, k34, x2);
    x0 = cee_crc32_fold(x0, k34, x3);
    /* 128 bits to 64, appending the 32 zero bits a CRC's register is multiplied by */
    x0 = _mm_xor_si128(_mm_clmulepi64_si128(x0, k34, 0x10), _mm_srli_si128(x0, 8));
    t = _mm_srli_si128(x0, 4);
    x0 = _mm_xor_si128(_mm_clmulepi64_si128(_mm_and_si128(x0, low32), k5, 0x00), t);
    /* Barrett: the quotient by MU, then the product of it and P taken off */
    t = x0;
    x0 = _mm_clmulepi64_si128(_mm_and_si128(x0, low32), barrett, 0x10);
    x0 = _mm_clmulepi64_si128(_mm_and_si128(x0, low32), barrett, 0x00);
    x0 = _mm_xor_si128(x0, t);
    return (uint32_t)_mm_extract_epi32(x0, 1);
}
#endif

/* The register `crc` (reflected, before the final XOR, as Crc32 keeps it) after `length` bytes. Fast for a multiple
 * of what ceesafe_crc32_available() answered, and called only after it answered nonzero; any bytes past that
 * multiple, and every byte on a target without the path, are taken a bit at a time. */
uint32_t ceesafe_crc32_update(uint32_t crc, const uint8_t *bytes, uint64_t length) {
#if defined(CEE_CRC32_X86)
    if (length >= 64u && ceesafe_crc32_available() == 64u) {
        uint64_t whole = length - length % 64u;
        crc = cee_crc32_fold64(crc, bytes, whole);
        bytes += whole;
        length -= whole;
    }
#elif defined(CEE_CRC32C_ARM)
    if (ceesafe_crc32_available() == 1u) {
        while (length >= 8u) {
            uint64_t word;
            ceesafe_mem_copy(&word, bytes, sizeof word); /* little-endian, as the reflected CRC wants */
            crc = cee_crc32_u64(crc, word);
            bytes += 8;
            length -= 8u;
        }
        while (length > 0u) {
            crc = cee_crc32_u8(crc, *bytes);
            bytes++;
            length--;
        }
    }
#endif
    return cee_crc32_bits(crc, bytes, length);
}

/* ---- AES-256-GCM and AES-128-GCM on the CPU's instructions (ADRs 0135 and 0305): AES-NI and PCLMULQDQ on x86-64,
 * the AES extension (AESE, AESMC, PMULL) on AArch64. lib/std's Aes256Gcm and Aes128Gcm ask
 * ceesafe_aes256gcm_available or ceesafe_aes128gcm_available when a key is made and keep their own constant-time
 * code where it says 0. The two share everything but the key schedule's length and the number of rounds. The instructions are reached by the compiler's intrinsics under a target
 * attribute on the functions that use them, so no file needs a target flag; whether the CPU has them is asked of
 * the CPU or the system, once. Nothing here branches on, or indexes memory by, a key, a nonce or the data. ---- */
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define CEE_AESGCM_X86 1
#define CEE_AESGCM_TARGET __attribute__((target("aes,pclmul,ssse3")))
#elif defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#include <immintrin.h>
#define CEE_AESGCM_X86 1
#define CEE_AESGCM_TARGET
#elif defined(__aarch64__) && !defined(CEE_COSMOOS) && \
    (defined(__ARM_FEATURE_AES) || (defined(__clang__) && __clang_major__ >= 16) || \
     (defined(__GNUC__) && !defined(__clang__)))
/* clang before 16 declares AESE and PMULL only when the whole file is compiled for them (`-march=…+aes`), not for a
 * function with a target attribute: there, without that flag, lib/std's own code runs. */
#include <arm_neon.h>
#define CEE_AESGCM_ARM 1
#if defined(__ARM_FEATURE_AES)
#define CEE_AESGCM_TARGET
#elif defined(__clang__)
#define CEE_AESGCM_TARGET __attribute__((target("aes")))
#else
/* GCC to 12 declares AESE and PMULL under "+crypto" (later ones under "+aes", which "+crypto" includes). */
#define CEE_AESGCM_TARGET __attribute__((target("+crypto")))
#endif
#elif defined(_MSC_VER) && defined(_M_ARM64) && !defined(__clang__)
#include <arm64_neon.h>
#define CEE_AESGCM_ARM 1
#define CEE_AESGCM_TARGET
#endif

static uint32_t cee_aesgcm_state; /* 0 not asked, 1 no instructions, 2 the instructions (ceesafe_atomic_*) */

static bool cee_aesgcm_probe(void) {
#if defined(CEE_AESGCM_X86) && defined(_MSC_VER) && !defined(__clang__)
    int regs[4];
    __cpuid(regs, 1);
    /* CPUID.1:ECX: PCLMULQDQ (1), SSSE3 (9), AES (25) */
    return ((unsigned)regs[2] & 0x02000202u) == 0x02000202u;
#elif defined(CEE_AESGCM_X86)
    uint32_t a = 1u, b, c = 0u, d;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    (void)a;
    (void)b;
    (void)d;
    return (c & 0x02000202u) == 0x02000202u; /* CPUID.1:ECX: PCLMULQDQ (1), SSSE3 (9), AES (25) */
#elif defined(CEE_AESGCM_ARM) && defined(__ARM_FEATURE_AES)
    return true; /* the compiler's target has them (every Apple arm64 Mac) */
#elif defined(CEE_AESGCM_ARM) && defined(__APPLE__)
    int aes = 0, pmull = 0;
    size_t size = sizeof aes;
    if (sysctlbyname("hw.optional.arm.FEAT_AES", &aes, &size, NULL, 0) != 0) { return false; }
    size = sizeof pmull;
    return sysctlbyname("hw.optional.arm.FEAT_PMULL", &pmull, &size, NULL, 0) == 0 && aes != 0 && pmull != 0;
#elif defined(CEE_AESGCM_ARM) && defined(CEE_HAVE_GETAUXVAL)
    return (getauxval(AT_HWCAP) & 0x18ul) == 0x18ul; /* HWCAP_AES (3) and HWCAP_PMULL (4) */
#elif defined(CEE_AESGCM_ARM) && defined(_MSC_VER) && !defined(__clang__)
    return IsProcessorFeaturePresent(PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE) != 0;
#else
    return false;
#endif
}

uint32_t ceesafe_aes256gcm_available(void) {
    uint32_t state = ceesafe_atomic_load_u32(&cee_aesgcm_state);
    if (state == 0u) {
        state = cee_aesgcm_probe() ? 2u : 1u;
        ceesafe_atomic_store_u32(&cee_aesgcm_state, state); /* racing threads store the same answer */
    }
    return state == 2u ? 1u : 0u;
}

/* AES-128's (ADR 0305): the same instructions, so the same answer, asked by its own name so that each cipher's
 * dispatch stands alone. */
uint32_t ceesafe_aes128gcm_available(void) {
    return ceesafe_aes256gcm_available();
}

#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
#if defined(CEE_AESGCM_X86)
typedef __m128i cee_v128;
#else
typedef uint8x16_t cee_v128;
/* The product of two vectors' low halves: PMULL takes two 64-bit polynomials, which MSVC passes as vectors of one. */
#if defined(_MSC_VER) && !defined(__clang__)
#define CEE_PMULL_LOW(a, b) vmull_p64(vget_low_p64(a), vget_low_p64(b))
#else
#define CEE_PMULL_LOW(a, b) vmull_p64(vgetq_lane_p64(a, 0), vgetq_lane_p64(b, 0))
#endif
#endif

CEE_AESGCM_TARGET static inline cee_v128 cee_v_load(const uint8_t *p) {
#if defined(CEE_AESGCM_X86)
    return _mm_loadu_si128((const __m128i *)(const void *)p);
#else
    return vld1q_u8(p);
#endif
}

CEE_AESGCM_TARGET static inline void cee_v_store(uint8_t *p, cee_v128 v) {
#if defined(CEE_AESGCM_X86)
    _mm_storeu_si128((__m128i *)(void *)p, v);
#else
    vst1q_u8(p, v);
#endif
}

CEE_AESGCM_TARGET static inline cee_v128 cee_v_xor(cee_v128 a, cee_v128 b) {
#if defined(CEE_AESGCM_X86)
    return _mm_xor_si128(a, b);
#else
    return veorq_u8(a, b);
#endif
}

/* SubWord of the key schedule, by the instruction: no table, so no access that depends on the key. */
CEE_AESGCM_TARGET static inline uint32_t cee_aes_subword(uint32_t w) {
#if defined(CEE_AESGCM_X86)
    /* AESKEYGENASSIST with round constant 0: its low word is SubWord of the source's second word. */
    return (uint32_t)_mm_cvtsi128_si32(_mm_aeskeygenassist_si128(_mm_set1_epi32((int)w), 0));
#else
    /* AESE with a zero key is SubBytes then ShiftRows; with the word in every column ShiftRows changes nothing. */
    uint8x16_t v = vaeseq_u8(vreinterpretq_u8_u32(vdupq_n_u32(w)), vdupq_n_u8(0));
    return vgetq_lane_u32(vreinterpretq_u32_u8(v), 0);
#endif
}

/* One block through `nr` rounds: 14 for AES-256, 10 for AES-128 (ADR 0305), with nr + 1 round keys. */
CEE_AESGCM_TARGET static inline cee_v128 cee_aes_block(const cee_v128 *rk, uint32_t nr, cee_v128 b) {
    uint32_t r;
#if defined(CEE_AESGCM_X86)
    b = _mm_xor_si128(b, rk[0]);
    for (r = 1u; r < nr; r++) { b = _mm_aesenc_si128(b, rk[r]); }
    return _mm_aesenclast_si128(b, rk[nr]);
#else
    for (r = 0u; r + 1u < nr; r++) { b = vaesmcq_u8(vaeseq_u8(b, rk[r])); }
    return veorq_u8(vaeseq_u8(b, rk[nr - 1u]), rk[nr]);
#endif
}

/* Eight blocks through `nr` rounds at once, in place: the rounds of the eight run side by side, which is what the
 * instruction's latency leaves room for. The eight are named, not an array in a loop: GCC at -O2 does not unroll
 * such a loop, and the blocks then go through memory one after another (half the speed, measured). */
#define CEE_AES8(STEP, KEY) \
    b0 = STEP(b0, KEY); b1 = STEP(b1, KEY); b2 = STEP(b2, KEY); b3 = STEP(b3, KEY); \
    b4 = STEP(b4, KEY); b5 = STEP(b5, KEY); b6 = STEP(b6, KEY); b7 = STEP(b7, KEY);
#define CEE_AES_ARM_ROUND(BLOCK, KEY) vaesmcq_u8(vaeseq_u8(BLOCK, KEY))
CEE_AESGCM_TARGET static inline void cee_aes_block8(const cee_v128 *rk, uint32_t nr, cee_v128 *b) {
    cee_v128 b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3], b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    uint32_t r;
#if defined(CEE_AESGCM_X86)
    CEE_AES8(_mm_xor_si128, rk[0])
    for (r = 1u; r < nr; r++) { CEE_AES8(_mm_aesenc_si128, rk[r]) }
    CEE_AES8(_mm_aesenclast_si128, rk[nr])
#else
    for (r = 0u; r + 1u < nr; r++) { CEE_AES8(CEE_AES_ARM_ROUND, rk[r]) }
    CEE_AES8(vaeseq_u8, rk[nr - 1u])
    CEE_AES8(veorq_u8, rk[nr])
#endif
    b[0] = b0; b[1] = b1; b[2] = b2; b[3] = b3; b[4] = b4; b[5] = b5; b[6] = b6; b[7] = b7;
}
#undef CEE_AES8
#undef CEE_AES_ARM_ROUND

/* GHASH works on a block with its bits in the field's order: byte-swapped on x86-64 (the multiply then shifts the
 * product one bit, as Intel's carry-less multiplication paper has it), bit-reversed in each byte on AArch64 (the
 * product is then the plain polynomial one, low coefficient in the low bit). */
CEE_AESGCM_TARGET static inline cee_v128 cee_gh_load(const uint8_t *p) {
#if defined(CEE_AESGCM_X86)
    return _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(const void *)p),
        _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15));
#else
    return vrbitq_u8(vld1q_u8(p));
#endif
}

CEE_AESGCM_TARGET static inline void cee_gh_store(uint8_t *p, cee_v128 v) {
#if defined(CEE_AESGCM_X86)
    _mm_storeu_si128((__m128i *)(void *)p,
        _mm_shuffle_epi8(v, _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)));
#else
    vst1q_u8(p, vrbitq_u8(v));
#endif
}

/* A 256-bit carry-less product in three parts, low, middle (to be added 64 bits up) and high, each XORed into its
 * sum: several products are added before one reduction. */
CEE_AESGCM_TARGET static inline void cee_gh_wide(cee_v128 a, cee_v128 b, cee_v128 *lo, cee_v128 *mid, cee_v128 *hi) {
#if defined(CEE_AESGCM_X86)
    *lo = _mm_xor_si128(*lo, _mm_clmulepi64_si128(a, b, 0x00));
    *mid = _mm_xor_si128(*mid, _mm_xor_si128(_mm_clmulepi64_si128(a, b, 0x10), _mm_clmulepi64_si128(a, b, 0x01)));
    *hi = _mm_xor_si128(*hi, _mm_clmulepi64_si128(a, b, 0x11));
#else
    poly64x2_t pa = vreinterpretq_p64_u8(a);
    poly64x2_t pb = vreinterpretq_p64_u8(b);
    poly64x2_t swapped = vextq_p64(pb, pb, 1); /* b's halves the other way round */
    *lo = veorq_u8(*lo, vreinterpretq_u8_p128(CEE_PMULL_LOW(pa, pb)));
    *hi = veorq_u8(*hi, vreinterpretq_u8_p128(vmull_high_p64(pa, pb)));
    *mid = veorq_u8(*mid, veorq_u8(vreinterpretq_u8_p128(CEE_PMULL_LOW(pa, swapped)),
        vreinterpretq_u8_p128(vmull_high_p64(pa, swapped))));
#endif
}

/* The sum of products, reduced by x^128 + x^7 + x^2 + x + 1. */
CEE_AESGCM_TARGET static inline cee_v128 cee_gh_reduce(cee_v128 lo, cee_v128 mid, cee_v128 hi) {
#if defined(CEE_AESGCM_X86)
    __m128i t2, t3, t4, t5, t6, t7, t8, t9;
    t5 = _mm_slli_si128(mid, 8);
    t4 = _mm_srli_si128(mid, 8);
    t3 = _mm_xor_si128(lo, t5);
    t6 = _mm_xor_si128(hi, t4);
    /* the 256-bit sum one bit to the left: the operands' bits are reflected */
    t7 = _mm_srli_epi32(t3, 31);
    t8 = _mm_srli_epi32(t6, 31);
    t3 = _mm_slli_epi32(t3, 1);
    t6 = _mm_slli_epi32(t6, 1);
    t9 = _mm_srli_si128(t7, 12);
    t8 = _mm_slli_si128(t8, 4);
    t7 = _mm_slli_si128(t7, 4);
    t3 = _mm_or_si128(t3, t7);
    t6 = _mm_or_si128(t6, t8);
    t6 = _mm_or_si128(t6, t9);
    /* the reduction, in two halves */
    t7 = _mm_slli_epi32(t3, 31);
    t8 = _mm_slli_epi32(t3, 30);
    t9 = _mm_slli_epi32(t3, 25);
    t7 = _mm_xor_si128(t7, t8);
    t7 = _mm_xor_si128(t7, t9);
    t8 = _mm_srli_si128(t7, 4);
    t7 = _mm_slli_si128(t7, 12);
    t3 = _mm_xor_si128(t3, t7);
    t2 = _mm_srli_epi32(t3, 1);
    t4 = _mm_srli_epi32(t3, 2);
    t5 = _mm_srli_epi32(t3, 7);
    t2 = _mm_xor_si128(t2, t4);
    t2 = _mm_xor_si128(t2, t5);
    t2 = _mm_xor_si128(t2, t8);
    t3 = _mm_xor_si128(t3, t2);
    return _mm_xor_si128(t6, t3);
#else
    uint8x16_t zero = vdupq_n_u8(0);
    poly64x2_t fold = vdupq_n_p64(0x87u);
    poly64x2_t ph;
    uint8x16_t t;
    lo = veorq_u8(lo, vextq_u8(zero, mid, 8)); /* mid << 64 */
    hi = veorq_u8(hi, vextq_u8(mid, zero, 8)); /* mid >> 64 */
    /* x^128 = x^7 + x^2 + x + 1: the high half's top word folds into the middle, then its low word into the low
     * half. */
    t = vreinterpretq_u8_p128(vmull_high_p64(vreinterpretq_p64_u8(hi), fold));
    lo = veorq_u8(lo, vextq_u8(zero, t, 8));
    hi = veorq_u8(hi, vextq_u8(t, zero, 8));
    ph = vreinterpretq_p64_u8(hi);
    return veorq_u8(lo, vreinterpretq_u8_p128(CEE_PMULL_LOW(ph, fold)));
#endif
}

/* The product of two field elements. */
CEE_AESGCM_TARGET static inline cee_v128 cee_gh_mul(cee_v128 a, cee_v128 b) {
    cee_v128 lo = cee_v_xor(a, a);
    cee_v128 mid = lo;
    cee_v128 hi = lo;
    cee_gh_wide(a, b, &lo, &mid, &hi);
    return cee_gh_reduce(lo, mid, hi);
}

/* `v` with its two 64-bit halves the other way round. */
CEE_AESGCM_TARGET static inline cee_v128 cee_v_swap(cee_v128 v) {
#if defined(CEE_AESGCM_X86)
    return _mm_shuffle_epi32(v, 0x4e);
#else
    return vextq_u8(v, v, 8);
#endif
}

/* As cee_gh_wide, by Karatsuba (ADR 0338): three products, not four. `bk` is b's halves XORed (cee_gh_keys makes
 * it), in its low half; the middle sum is finished, by XORing in low and high, once before the reduction. */
CEE_AESGCM_TARGET static inline void cee_gh_kara(cee_v128 a, cee_v128 b, cee_v128 bk, cee_v128 *lo, cee_v128 *mid,
    cee_v128 *hi) {
    cee_v128 ak = cee_v_xor(a, cee_v_swap(a));
#if defined(CEE_AESGCM_X86)
    *lo = _mm_xor_si128(*lo, _mm_clmulepi64_si128(a, b, 0x00));
    *hi = _mm_xor_si128(*hi, _mm_clmulepi64_si128(a, b, 0x11));
    *mid = _mm_xor_si128(*mid, _mm_clmulepi64_si128(ak, bk, 0x00));
#else
    poly64x2_t pa = vreinterpretq_p64_u8(a);
    poly64x2_t pb = vreinterpretq_p64_u8(b);
    *lo = veorq_u8(*lo, vreinterpretq_u8_p128(CEE_PMULL_LOW(pa, pb)));
    *hi = veorq_u8(*hi, vreinterpretq_u8_p128(vmull_high_p64(pa, pb)));
    *mid = veorq_u8(*mid, vreinterpretq_u8_p128(CEE_PMULL_LOW(vreinterpretq_p64_u8(ak), vreinterpretq_p64_u8(bk))));
#endif
}

/* The GHASH key's powers H^1..H^8 from the schedule (after its `nr + 1` round keys) into `h`, and each one's halves
 * XORed, for Karatsuba, into `hk`. */
CEE_AESGCM_TARGET static inline void cee_gh_keys(const uint8_t *schedule, uint32_t nr, cee_v128 *h, cee_v128 *hk) {
    uint32_t i;
    for (i = 0u; i < 8u; i++) {
        h[i] = cee_v_load(schedule + 16u * (nr + 1u) + 16u * i);
        hk[i] = cee_v_xor(h[i], cee_v_swap(h[i]));
    }
}

/* Eight blocks at `p` into `y`, with one reduction: the first by H^8, the last by H^1 (ADR 0338). */
CEE_AESGCM_TARGET static inline cee_v128 cee_gh_fold8(cee_v128 y, const cee_v128 *h, const cee_v128 *hk,
    const uint8_t *p) {
    cee_v128 lo = cee_v_xor(y, y);
    cee_v128 mid = lo;
    cee_v128 hi = lo;
    cee_gh_kara(cee_v_xor(y, cee_gh_load(p)), h[7], hk[7], &lo, &mid, &hi);
    cee_gh_kara(cee_gh_load(p + 16), h[6], hk[6], &lo, &mid, &hi);
    cee_gh_kara(cee_gh_load(p + 32), h[5], hk[5], &lo, &mid, &hi);
    cee_gh_kara(cee_gh_load(p + 48), h[4], hk[4], &lo, &mid, &hi);
    cee_gh_kara(cee_gh_load(p + 64), h[3], hk[3], &lo, &mid, &hi);
    cee_gh_kara(cee_gh_load(p + 80), h[2], hk[2], &lo, &mid, &hi);
    cee_gh_kara(cee_gh_load(p + 96), h[1], hk[1], &lo, &mid, &hi);
    cee_gh_kara(cee_gh_load(p + 112), h[0], hk[0], &lo, &mid, &hi);
    mid = cee_v_xor(mid, cee_v_xor(lo, hi));
    return cee_gh_reduce(lo, mid, hi);
}

/* GHASH over `length` bytes, the last block padded with zeros: `y` before, `y` after. `h` holds the key's powers
 * H^1..H^8 and `hk` their Karatsuba halves: eight blocks are hashed with one reduction, then four, then one. */
CEE_AESGCM_TARGET static inline cee_v128 cee_gh_update(cee_v128 y, const cee_v128 *h, const cee_v128 *hk,
    const uint8_t *bytes, uint64_t length) {
    uint8_t last[16];
    while (length >= 128u) {
        y = cee_gh_fold8(y, h, hk, bytes);
        bytes += 128;
        length -= 128u;
    }
    while (length >= 64u) {
        cee_v128 lo = cee_v_xor(y, y);
        cee_v128 mid = lo;
        cee_v128 hi = lo;
        cee_gh_wide(cee_v_xor(y, cee_gh_load(bytes)), h[3], &lo, &mid, &hi);
        cee_gh_wide(cee_gh_load(bytes + 16), h[2], &lo, &mid, &hi);
        cee_gh_wide(cee_gh_load(bytes + 32), h[1], &lo, &mid, &hi);
        cee_gh_wide(cee_gh_load(bytes + 48), h[0], &lo, &mid, &hi);
        y = cee_gh_reduce(lo, mid, hi);
        bytes += 64;
        length -= 64u;
    }
    while (length >= 16u) {
        y = cee_gh_mul(cee_v_xor(y, cee_gh_load(bytes)), h[0]);
        bytes += 16;
        length -= 16u;
    }
    if (length > 0u) {
        ceesafe_mem_set(last, 0, sizeof last);
        ceesafe_mem_copy(last, bytes, (size_t)length);
        y = cee_gh_mul(cee_v_xor(y, cee_gh_load(last)), h[0]);
    }
    return y;
}

/* The 12-byte nonce and a zero counter, as one vector: each counter block is made from it in a register. A block
 * written a byte at a time and read back as one 16-byte load waits for its stores to reach the cache (the store
 * cannot be forwarded): through 0.95.72 that was about half of the CTR pass's time on x86-64. */
CEE_AESGCM_TARGET static inline cee_v128 cee_aesgcm_nonce(const uint8_t *nonce) {
    uint8_t block[16];
    ceesafe_mem_copy(block, nonce, 12u);
    ceesafe_mem_set(block + 12, 0, 4u);
    return cee_v_load(block);
}

/* The counter block: `base` (cee_aesgcm_nonce's) with the counter in its last four bytes, big-endian. */
CEE_AESGCM_TARGET static inline cee_v128 cee_aesgcm_counter(cee_v128 base, uint32_t counter) {
    uint32_t big = (counter >> 24) | ((counter >> 8) & 0xFF00u) | ((counter << 8) & 0xFF0000u) | (counter << 24);
#if defined(CEE_AESGCM_X86)
    return _mm_or_si128(base, _mm_slli_si128(_mm_cvtsi32_si128((int)big), 12));
#elif defined(__ARM_BIG_ENDIAN)
    uint8_t block[16];
    cee_v_store(block, base);
    block[12] = (uint8_t)(counter >> 24);
    block[13] = (uint8_t)(counter >> 16);
    block[14] = (uint8_t)(counter >> 8);
    block[15] = (uint8_t)counter;
    return cee_v_load(block);
#else
    return vreinterpretq_u8_u32(vsetq_lane_u32(big, vreinterpretq_u32_u8(base), 3));
#endif
}

/* CTR mode from `counter` on, in place, `base` being cee_aesgcm_nonce's: eight blocks at a time, then one at a
 * time. */
CEE_AESGCM_TARGET static inline void cee_aesgcm_ctr_from(const cee_v128 *rk, uint32_t nr, cee_v128 base,
    uint32_t counter, uint8_t *data, uint64_t length) {
    uint8_t stream[16];
    cee_v128 b[8];
    uint32_t i;
    while (length >= 128u) {
        for (i = 0u; i < 8u; i++) { b[i] = cee_aesgcm_counter(base, counter + i); }
        cee_aes_block8(rk, nr, b);
        for (i = 0u; i < 8u; i++) { cee_v_store(data + 16u * i, cee_v_xor(cee_v_load(data + 16u * i), b[i])); }
        counter += 8u;
        data += 128;
        length -= 128u;
    }
    while (length >= 16u) {
        cee_v_store(data, cee_v_xor(cee_v_load(data), cee_aes_block(rk, nr, cee_aesgcm_counter(base, counter))));
        counter += 1u;
        data += 16;
        length -= 16u;
    }
    if (length > 0u) {
        cee_v_store(stream, cee_aes_block(rk, nr, cee_aesgcm_counter(base, counter)));
        for (i = 0u; i < (uint32_t)length; i++) { data[i] ^= stream[i]; }
    }
}

/* The tag from `y`, the GHASH of the additional data and the ciphertext: the lengths' block hashed in, then the
 * encrypted first counter block added, into `tag`. */
CEE_AESGCM_TARGET static inline void cee_aesgcm_finish(const cee_v128 *rk, uint32_t nr, const cee_v128 *h,
    const uint8_t *nonce, cee_v128 y, uint64_t aadLength, uint64_t length, uint8_t *tag) {
    uint8_t block[16];
    uint64_t aadBits = aadLength * 8u;
    uint64_t dataBits = length * 8u;
    uint32_t i;
    for (i = 0u; i < 8u; i++) {
        block[i] = (uint8_t)(aadBits >> (56u - 8u * i));
        block[8u + i] = (uint8_t)(dataBits >> (56u - 8u * i));
    }
    y = cee_gh_mul(cee_v_xor(y, cee_gh_load(block)), h[0]);
    cee_gh_store(tag, y);
    cee_v128 first = cee_aesgcm_counter(cee_aesgcm_nonce(nonce), 1u);
    cee_v_store(tag, cee_v_xor(cee_v_load(tag), cee_aes_block(rk, nr, first)));
}

/* GHASH's start: zero, then the additional data. */
CEE_AESGCM_TARGET static inline cee_v128 cee_aesgcm_aad(const cee_v128 *h, const cee_v128 *hk, const uint8_t *aad,
    uint64_t aadLength) {
    uint8_t zero[16];
    ceesafe_mem_set(zero, 0, sizeof zero);
    return cee_gh_update(cee_gh_load(zero), h, hk, aad, aadLength);
}

/* The key schedule of a key of `nk` words (8 for AES-256, 4 for AES-128), nk + 6 rounds: the nk + 7 round keys
 * into `schedule`, then the GHASH key and its powers after them. */
CEE_AESGCM_TARGET static inline void cee_aesgcm_expand(const uint8_t *key, uint32_t nk, uint8_t *schedule) {
    static const uint8_t rcon[10] = {0x01u, 0x02u, 0x04u, 0x08u, 0x10u, 0x20u, 0x40u, 0x80u, 0x1bu, 0x36u};
    uint32_t w[60];
    uint8_t zero[16];
    cee_v128 rk[15];
    cee_v128 h;
    cee_v128 power;
    uint32_t nr = nk + 6u;
    uint32_t words = 4u * (nr + 1u);
    uint32_t keys = 16u * (nr + 1u); /* 240 for AES-256, 176 for AES-128: where the GHASH key goes */
    uint32_t i, t;
    ceesafe_mem_copy(w, key, 4u * nk); /* little-endian on both: a word's first byte is its low one */
    for (i = nk; i < words; i++) {
        t = w[i - 1u];
        if (i % nk == 0u) {
            t = cee_aes_subword((t >> 8) | (t << 24)) ^ (uint32_t)rcon[i / nk - 1u];
        } else if (nk > 6u && i % nk == 4u) {
            t = cee_aes_subword(t);
        }
        w[i] = w[i - nk] ^ t;
    }
    ceesafe_mem_copy(schedule, w, keys);
    for (i = 0u; i <= nr; i++) { rk[i] = cee_v_load(schedule + 16u * i); }
    ceesafe_mem_set(zero, 0, sizeof zero);
    h = cee_aes_block(rk, nr, cee_v_load(zero));
    /* The GHASH key, the zero block encrypted, and its powers to the eighth, as cee_gh_load reads a block: 128 bytes
     * after the round keys (ADR 0338). */
    cee_v_store(schedule + keys, h);
    h = cee_gh_load(schedule + keys);
    power = h;
    cee_v_store(schedule + keys, power);
    for (i = 1u; i < 8u; i++) {
        power = cee_gh_mul(power, h);
        cee_v_store(schedule + keys + 16u * i, power);
    }
    ceesafe_mem_set(w, 0, sizeof w);
}

/* Seal and open. On AArch64 in one pass (ADR 0338): each eight blocks' AES runs beside the GHASH of eight blocks
 * of ciphertext, the previous ones when sealing, the same ones, before they are overwritten, when opening; open
 * checks the tag after the pass and clears the buffer when it is wrong. On x86-64 in two passes, CTR and then GHASH
 * (or GHASH and then CTR, which then runs only on a good tag): in C one pass there was no faster (ADR 0338 §7). */
CEE_AESGCM_TARGET static inline void cee_aesgcm_seal(const uint8_t *schedule, uint32_t nr, const uint8_t *nonce,
    const uint8_t *aad, uint64_t aadLength, uint8_t *data, uint64_t length, uint8_t *tag) {
    cee_v128 rk[15];
    cee_v128 h[8];
    cee_v128 hk[8];
    cee_v128 base = cee_aesgcm_nonce(nonce);
    cee_v128 y;
    uint32_t i;
    for (i = 0u; i <= nr; i++) { rk[i] = cee_v_load(schedule + 16u * i); }
    cee_gh_keys(schedule, nr, h, hk);
    y = cee_aesgcm_aad(h, hk, aad, aadLength);
#if defined(CEE_AESGCM_ARM)
    {
        cee_v128 b[8];
        uint32_t counter = 2u;
        uint8_t *p = data;
        uint64_t n = length;
        while (n >= 128u) {
            for (i = 0u; i < 8u; i++) { b[i] = cee_aesgcm_counter(base, counter + i); }
            cee_aes_block8(rk, nr, b);
            if (p != data) { y = cee_gh_fold8(y, h, hk, p - 128); }
            for (i = 0u; i < 8u; i++) { cee_v_store(p + 16u * i, cee_v_xor(cee_v_load(p + 16u * i), b[i])); }
            counter += 8u;
            p += 128;
            n -= 128u;
        }
        if (p != data) { y = cee_gh_fold8(y, h, hk, p - 128); }
        cee_aesgcm_ctr_from(rk, nr, base, counter, p, n);
        y = cee_gh_update(y, h, hk, p, n);
    }
#else
    cee_aesgcm_ctr_from(rk, nr, base, 2u, data, length);
    y = cee_gh_update(y, h, hk, data, length);
#endif
    cee_aesgcm_finish(rk, nr, h, nonce, y, aadLength, length, tag);
}

CEE_AESGCM_TARGET static inline uint32_t cee_aesgcm_open(const uint8_t *schedule, uint32_t nr, const uint8_t *nonce,
    const uint8_t *aad, uint64_t aadLength, uint8_t *data, uint64_t length, const uint8_t *tag) {
    cee_v128 rk[15];
    cee_v128 h[8];
    cee_v128 hk[8];
    cee_v128 base = cee_aesgcm_nonce(nonce);
    cee_v128 y;
    uint8_t expected[16];
    uint32_t i, diff = 0u;
    for (i = 0u; i <= nr; i++) { rk[i] = cee_v_load(schedule + 16u * i); }
    cee_gh_keys(schedule, nr, h, hk);
    y = cee_aesgcm_aad(h, hk, aad, aadLength);
#if defined(CEE_AESGCM_ARM)
    {
        cee_v128 b[8];
        uint32_t counter = 2u;
        uint8_t *p = data;
        uint64_t n = length;
        while (n >= 128u) {
            for (i = 0u; i < 8u; i++) { b[i] = cee_aesgcm_counter(base, counter + i); }
            y = cee_gh_fold8(y, h, hk, p);
            cee_aes_block8(rk, nr, b);
            for (i = 0u; i < 8u; i++) { cee_v_store(p + 16u * i, cee_v_xor(cee_v_load(p + 16u * i), b[i])); }
            counter += 8u;
            p += 128;
            n -= 128u;
        }
        y = cee_gh_update(y, h, hk, p, n);
        cee_aesgcm_ctr_from(rk, nr, base, counter, p, n);
    }
#else
    y = cee_gh_update(y, h, hk, data, length);
#endif
    cee_aesgcm_finish(rk, nr, h, nonce, y, aadLength, length, expected);
    for (i = 0u; i < 16u; i++) { diff |= (uint32_t)(expected[i] ^ tag[i]); }
    if (diff != 0u) {
        ceesafe_mem_set(data, 0, (size_t)length); /* nothing of an unauthenticated text is given back */
        return 0u;
    }
#if !defined(CEE_AESGCM_ARM)
    cee_aesgcm_ctr_from(rk, nr, base, 2u, data, length);
#endif
    return 1u;
}

/* Each cipher's own copies, with its number of rounds a constant: inlined, the loops over the rounds are fixed. */
CEE_AESGCM_TARGET static void cee_aes256gcm_expand(const uint8_t *key, uint8_t *schedule) {
    cee_aesgcm_expand(key, 8u, schedule);
}

CEE_AESGCM_TARGET static void cee_aes256gcm_seal(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad,
    uint64_t aadLength, uint8_t *data, uint64_t length, uint8_t *tag) {
    cee_aesgcm_seal(schedule, 14u, nonce, aad, aadLength, data, length, tag);
}

CEE_AESGCM_TARGET static uint32_t cee_aes256gcm_open(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad,
    uint64_t aadLength, uint8_t *data, uint64_t length, const uint8_t *tag) {
    return cee_aesgcm_open(schedule, 14u, nonce, aad, aadLength, data, length, tag);
}

CEE_AESGCM_TARGET static void cee_aes128gcm_expand(const uint8_t *key, uint8_t *schedule) {
    cee_aesgcm_expand(key, 4u, schedule);
}

CEE_AESGCM_TARGET static void cee_aes128gcm_seal(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad,
    uint64_t aadLength, uint8_t *data, uint64_t length, uint8_t *tag) {
    cee_aesgcm_seal(schedule, 10u, nonce, aad, aadLength, data, length, tag);
}

CEE_AESGCM_TARGET static uint32_t cee_aes128gcm_open(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad,
    uint64_t aadLength, uint8_t *data, uint64_t length, const uint8_t *tag) {
    return cee_aesgcm_open(schedule, 10u, nonce, aad, aadLength, data, length, tag);
}

/* One block encrypted in place under the round keys at the start of a GCM schedule (ADR 0329). */
CEE_AESGCM_TARGET static void cee_aes_encrypt_one(const uint8_t *schedule, uint32_t nr, uint8_t *block) {
    cee_v128 rk[15];
    uint32_t i;
    for (i = 0u; i <= nr; i++) { rk[i] = cee_v_load(schedule + 16u * i); }
    cee_v_store(block, cee_aes_block(rk, nr, cee_v_load(block)));
}

/* AES decryption and CBC (ADR 0354). The decryption round keys are the equivalent inverse cipher's (FIPS 197 §5.3.5):
 * round keys 1 to nr - 1 through InvMixColumns, used from the last round key back. */
CEE_AESGCM_TARGET static inline cee_v128 cee_aes_imc(cee_v128 k) {
#if defined(CEE_AESGCM_X86)
    return _mm_aesimc_si128(k);
#else
    return vaesimcq_u8(k);
#endif
}

/* One block back through `nr` rounds, with `rk` the round keys and `dk[r]` round key r through InvMixColumns. On
 * AArch64 AESD is AddRoundKey, InvShiftRows and InvSubBytes, and InvMixColumns of the state before the next AESD
 * is InvMixColumns of the round key's XOR, so the keys between are `dk`'s there too. */
CEE_AESGCM_TARGET static inline cee_v128 cee_aes_unblock(const cee_v128 *rk, const cee_v128 *dk, uint32_t nr,
    cee_v128 b) {
    uint32_t r;
#if defined(CEE_AESGCM_X86)
    b = _mm_xor_si128(b, rk[nr]);
    for (r = nr - 1u; r >= 1u; r--) { b = _mm_aesdec_si128(b, dk[r]); }
    return _mm_aesdeclast_si128(b, rk[0]);
#else
    b = vaesdq_u8(b, rk[nr]);
    for (r = nr - 1u; r >= 1u; r--) { b = vaesdq_u8(vaesimcq_u8(b), dk[r]); }
    return veorq_u8(b, rk[0]);
#endif
}

/* Eight blocks back at once, in place: named, as cee_aes_block8's are, so that their rounds run side by side. */
#define CEE_AES8D(STEP, KEY) \
    b0 = STEP(b0, KEY); b1 = STEP(b1, KEY); b2 = STEP(b2, KEY); b3 = STEP(b3, KEY); \
    b4 = STEP(b4, KEY); b5 = STEP(b5, KEY); b6 = STEP(b6, KEY); b7 = STEP(b7, KEY);
#define CEE_AES_ARM_UNROUND(BLOCK, KEY) vaesdq_u8(vaesimcq_u8(BLOCK), KEY)
CEE_AESGCM_TARGET static inline void cee_aes_unblock8(const cee_v128 *rk, const cee_v128 *dk, uint32_t nr,
    cee_v128 *b) {
    cee_v128 b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3], b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    uint32_t r;
#if defined(CEE_AESGCM_X86)
    CEE_AES8D(_mm_xor_si128, rk[nr])
    for (r = nr - 1u; r >= 1u; r--) { CEE_AES8D(_mm_aesdec_si128, dk[r]) }
    CEE_AES8D(_mm_aesdeclast_si128, rk[0])
#else
    CEE_AES8D(vaesdq_u8, rk[nr])
    for (r = nr - 1u; r >= 1u; r--) { CEE_AES8D(CEE_AES_ARM_UNROUND, dk[r]) }
    CEE_AES8D(veorq_u8, rk[0])
#endif
    b[0] = b0; b[1] = b1; b[2] = b2; b[3] = b3; b[4] = b4; b[5] = b5; b[6] = b6; b[7] = b7;
}
#undef CEE_AES8D
#undef CEE_AES_ARM_UNROUND

/* CBC encryption in place from the chaining value at `iv`, which is left as the last ciphertext block: one block
 * after another, since each is XORed with the one before. `length` is a multiple of 16 (lib/std checks it). */
CEE_AESGCM_TARGET static void cee_aes_cbc_encrypt(const uint8_t *schedule, uint32_t nr, uint8_t *iv, uint8_t *data,
    uint64_t length) {
    cee_v128 rk[15];
    cee_v128 chain = cee_v_load(iv);
    uint32_t i;
    for (i = 0u; i <= nr; i++) { rk[i] = cee_v_load(schedule + 16u * i); }
    while (length >= 16u) {
        chain = cee_aes_block(rk, nr, cee_v_xor(cee_v_load(data), chain));
        cee_v_store(data, chain);
        data += 16;
        length -= 16u;
    }
    cee_v_store(iv, chain);
}

/* CBC decryption in place from the chaining value at `iv`, which is left as the last ciphertext block: eight blocks
 * at a time, then one. The decryption round keys are made here and wiped before returning. */
CEE_AESGCM_TARGET static void cee_aes_cbc_decrypt(const uint8_t *schedule, uint32_t nr, uint8_t *iv, uint8_t *data,
    uint64_t length) {
    cee_v128 rk[15];
    cee_v128 dk[15];
    cee_v128 b[8];
    cee_v128 c[8];
    cee_v128 chain = cee_v_load(iv);
    uint32_t i;
    for (i = 0u; i <= nr; i++) { rk[i] = cee_v_load(schedule + 16u * i); }
    dk[0] = rk[0];
    dk[nr] = rk[nr];
    for (i = 1u; i < nr; i++) { dk[i] = cee_aes_imc(rk[i]); }
    while (length >= 128u) {
        for (i = 0u; i < 8u; i++) {
            c[i] = cee_v_load(data + 16u * i);
            b[i] = c[i];
        }
        cee_aes_unblock8(rk, dk, nr, b);
        cee_v_store(data, cee_v_xor(b[0], chain));
        for (i = 1u; i < 8u; i++) { cee_v_store(data + 16u * i, cee_v_xor(b[i], c[i - 1u])); }
        chain = c[7];
        data += 128;
        length -= 128u;
    }
    while (length >= 16u) {
        cee_v128 cipher = cee_v_load(data);
        cee_v_store(data, cee_v_xor(cee_aes_unblock(rk, dk, nr, cipher), chain));
        chain = cipher;
        data += 16;
        length -= 16u;
    }
    cee_v_store(iv, chain);
    ceesafe_wipe((uint8_t *)(void *)dk, (uint64_t)sizeof dk);
    ceesafe_wipe((uint8_t *)(void *)b, (uint64_t)sizeof b);
}

/* A 64-bit word's bytes reversed; compilers make this one instruction. */
static inline uint64_t cee_aes_ctr_swap(uint64_t x) {
    x = ((x & 0x00FF00FF00FF00FFull) << 8) | ((x >> 8) & 0x00FF00FF00FF00FFull);
    x = ((x & 0x0000FFFF0000FFFFull) << 16) | ((x >> 16) & 0x0000FFFF0000FFFFull);
    return (x << 32) | (x >> 32);
}

/* The counter block `hi`:`lo`, big-endian (ADR 0341), made in a register. */
CEE_AESGCM_TARGET static inline cee_v128 cee_aes_ctr_block(uint64_t hi, uint64_t lo) {
#if defined(CEE_AESGCM_X86)
    return _mm_set_epi64x((long long)cee_aes_ctr_swap(lo), (long long)cee_aes_ctr_swap(hi));
#elif defined(__ARM_BIG_ENDIAN)
    uint8_t block[16];
    uint32_t i;
    for (i = 0u; i < 8u; i++) {
        block[i] = (uint8_t)(hi >> (56u - 8u * i));
        block[8u + i] = (uint8_t)(lo >> (56u - 8u * i));
    }
    return cee_v_load(block);
#else
    return vreinterpretq_u8_u64(vcombine_u64(vcreate_u64(cee_aes_ctr_swap(hi)), vcreate_u64(cee_aes_ctr_swap(lo))));
#endif
}

/* AES counter mode (ADR 0341): `data` XORed in place with E(counter), E(counter + 1), ..., the counter being the 16
 * bytes as one big-endian number, wrapping mod 2^128. Eight blocks at a time, then one, then a part of one. The
 * counter is public: its carry is not secret. */
CEE_AESGCM_TARGET static void cee_aes_ctr(const uint8_t *schedule, uint32_t nr, const uint8_t *counter, uint8_t *data,
    uint64_t length) {
    cee_v128 rk[15];
    cee_v128 b[8];
    uint8_t block[16];
    uint64_t hi = 0u;
    uint64_t lo = 0u;
    uint32_t i;
    for (i = 0u; i <= nr; i++) { rk[i] = cee_v_load(schedule + 16u * i); }
    for (i = 0u; i < 8u; i++) {
        hi = (hi << 8) | counter[i];
        lo = (lo << 8) | counter[8u + i];
    }
    while (length >= 128u) {
        for (i = 0u; i < 8u; i++) {
            b[i] = cee_aes_ctr_block(hi, lo);
            lo += 1u;
            if (lo == 0u) { hi += 1u; }
        }
        cee_aes_block8(rk, nr, b);
        for (i = 0u; i < 8u; i++) { cee_v_store(data + 16u * i, cee_v_xor(cee_v_load(data + 16u * i), b[i])); }
        data += 128;
        length -= 128u;
    }
    while (length > 0u) {
        uint64_t n = length < 16u ? length : 16u;
        cee_v_store(block, cee_aes_block(rk, nr, cee_aes_ctr_block(hi, lo)));
        for (i = 0u; i < (uint32_t)n; i++) { data[i] ^= block[i]; }
        lo += 1u;
        if (lo == 0u) { hi += 1u; }
        data += n;
        length -= n;
    }
}
#endif

/* Expands a 32-byte key into `schedule` (368 bytes: the 15 round keys, then the GHASH key and its powers to the eighth). Called, as the two
 * below, only after ceesafe_aes256gcm_available() said 1; elsewhere they do nothing, and open answers 0. */
void ceesafe_aes256gcm_expand(const uint8_t *key, uint8_t *schedule) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes256gcm_expand(key, schedule);
#else
    (void)key;
    (void)schedule;
#endif
}

/* Encrypts `data[0..length)` in place under the schedule and the 12-byte `nonce`, and writes the 16-byte tag of
 * `aad[0..aadLength)` and the ciphertext to `tag`. */
void ceesafe_aes256gcm_seal(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, uint8_t *tag) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes256gcm_seal(schedule, nonce, aad, aadLength, data, length, tag);
#else
    (void)schedule;
    (void)nonce;
    (void)aad;
    (void)aadLength;
    (void)data;
    (void)length;
    (void)tag;
#endif
}

/* Checks `tag` against `aad` and the ciphertext `data[0..length)`, in constant time; 1 and the plaintext in place
 * when it is theirs, 0 and `data` zeroed when it is not. */
uint32_t ceesafe_aes256gcm_open(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, const uint8_t *tag) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    return cee_aes256gcm_open(schedule, nonce, aad, aadLength, data, length, tag);
#else
    (void)schedule;
    (void)nonce;
    (void)aad;
    (void)aadLength;
    (void)data;
    (void)length;
    (void)tag;
    return 0u;
#endif
}

/* AES-128-GCM (ADR 0305): as the three above, from a 16-byte key, with a schedule of 304 bytes (the 11 round keys,
 * then the GHASH key and its powers to the eighth). Called only after ceesafe_aes128gcm_available() said 1. */
void ceesafe_aes128gcm_expand(const uint8_t *key, uint8_t *schedule) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes128gcm_expand(key, schedule);
#else
    (void)key;
    (void)schedule;
#endif
}

void ceesafe_aes128gcm_seal(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, uint8_t *tag) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes128gcm_seal(schedule, nonce, aad, aadLength, data, length, tag);
#else
    (void)schedule;
    (void)nonce;
    (void)aad;
    (void)aadLength;
    (void)data;
    (void)length;
    (void)tag;
#endif
}

uint32_t ceesafe_aes128gcm_open(const uint8_t *schedule, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, const uint8_t *tag) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    return cee_aes128gcm_open(schedule, nonce, aad, aadLength, data, length, tag);
#else
    (void)schedule;
    (void)nonce;
    (void)aad;
    (void)aadLength;
    (void)data;
    (void)length;
    (void)tag;
    return 0u;
#endif
}

/* The AES block cipher (ADR 0329): encrypts the 16 bytes at `block` in place under the round keys that
 * ceesafe_aes256gcm_expand (`rounds` 14) or ceesafe_aes128gcm_expand (`rounds` 10) wrote at the start of `schedule`.
 * Called only after ceesafe_aes256gcm_available() said 1; elsewhere it does nothing. */
void ceesafe_aes_encrypt_block(const uint8_t *schedule, uint32_t rounds, uint8_t *block) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes_encrypt_one(schedule, rounds == 14u ? 14u : 10u, block);
#else
    (void)schedule;
    (void)rounds;
    (void)block;
#endif
}

/* AES counter mode (ADR 0341): XORs `length` bytes at `data` in place with the key stream from the 16-byte `counter`,
 * under the round keys that ceesafe_aes256gcm_expand (`rounds` 14) or ceesafe_aes128gcm_expand (`rounds` 10) wrote.
 * Called only after ceesafe_aes256gcm_available() said 1; elsewhere it does nothing. */
void ceesafe_aes_ctr(const uint8_t *schedule, uint32_t rounds, const uint8_t *counter, uint8_t *data,
    uint64_t length) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes_ctr(schedule, rounds == 14u ? 14u : 10u, counter, data, length);
#else
    (void)schedule;
    (void)rounds;
    (void)counter;
    (void)data;
    (void)length;
#endif
}

/* AES-CBC (ADR 0354): `length` bytes at `data`, a multiple of 16, encrypted or decrypted in place from the 16-byte
 * chaining value at `iv`, which each leaves as the last ciphertext block, under the round keys that
 * ceesafe_aes256gcm_expand (`rounds` 14) or ceesafe_aes128gcm_expand (`rounds` 10) wrote. Called only after
 * ceesafe_aes256gcm_available() said 1; elsewhere they do nothing. */
void ceesafe_aes_cbc_encrypt(const uint8_t *schedule, uint32_t rounds, uint8_t *iv, uint8_t *data, uint64_t length) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes_cbc_encrypt(schedule, rounds == 14u ? 14u : 10u, iv, data, length);
#else
    (void)schedule;
    (void)rounds;
    (void)iv;
    (void)data;
    (void)length;
#endif
}

void ceesafe_aes_cbc_decrypt(const uint8_t *schedule, uint32_t rounds, uint8_t *iv, uint8_t *data, uint64_t length) {
#if defined(CEE_AESGCM_X86) || defined(CEE_AESGCM_ARM)
    cee_aes_cbc_decrypt(schedule, rounds == 14u ? 14u : 10u, iv, data, length);
#else
    (void)schedule;
    (void)rounds;
    (void)iv;
    (void)data;
    (void)length;
#endif
}

/* ---- SHA-256 on the CPU's instructions (ADR 0337): the SHA extensions (SHA256RNDS2, SHA256MSG1, SHA256MSG2) on
 * x86-64, the SHA2 extension (SHA256H, SHA256H2, SHA256SU0, SHA256SU1) on AArch64. lib/std's Sha256 asks
 * ceesafe_sha256_available at each update and keeps its own code where it says 0. As for AES-GCM, the instructions
 * are reached by the compiler's intrinsics under a target attribute on the one function that uses them, so no file
 * needs a target flag; whether the CPU has them is asked of the CPU or the system, once. Nothing here branches on,
 * or indexes memory by, the data. ---- */
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#define CEE_SHA256_X86 1
#define CEE_SHA256_TARGET __attribute__((target("sha,ssse3,sse4.1")))
#elif defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#define CEE_SHA256_X86 1
#define CEE_SHA256_TARGET
#elif defined(CEE_AESGCM_ARM)
/* arm_neon.h is the AES section's, under the same compilers: clang 16 and later, GCC, MSVC. */
#define CEE_SHA256_ARM 1
#if defined(__ARM_FEATURE_SHA2) || (defined(_MSC_VER) && !defined(__clang__))
#define CEE_SHA256_TARGET
#elif defined(__clang__)
#define CEE_SHA256_TARGET __attribute__((target("sha2")))
#else
/* GCC to 12 declares the SHA-256 intrinsics under "+crypto" (later ones under "+sha2", which "+crypto" includes). */
#define CEE_SHA256_TARGET __attribute__((target("+crypto")))
#endif
#endif

static uint32_t cee_sha256_state; /* 0 not asked, 1 no instructions, 2 the instructions (ceesafe_atomic_*) */

static bool cee_sha256_probe(void) {
#if defined(CEE_SHA256_X86) && defined(_MSC_VER) && !defined(__clang__)
    int regs[4];
    __cpuid(regs, 0);
    if (regs[0] < 7) { return false; }
    __cpuid(regs, 1);
    if (((unsigned)regs[2] & 0x00080200u) != 0x00080200u) { return false; } /* CPUID.1:ECX: SSSE3 (9), SSE4.1 (19) */
    __cpuidex(regs, 7, 0);
    return ((unsigned)regs[1] & (1u << 29)) != 0u; /* CPUID.(7,0):EBX.SHA */
#elif defined(CEE_SHA256_X86)
    uint32_t a = 0u, b, c = 0u, d;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    if (a < 7u) { return false; }
    a = 1u;
    c = 0u;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    if ((c & 0x00080200u) != 0x00080200u) { return false; } /* CPUID.1:ECX: SSSE3 (9), SSE4.1 (19) */
    a = 7u;
    c = 0u;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    (void)d;
    return (b & (1u << 29)) != 0u; /* CPUID.(7,0):EBX.SHA */
#elif defined(CEE_SHA256_ARM) && defined(__ARM_FEATURE_SHA2)
    return true; /* the compiler's target has them (every Apple arm64 Mac) */
#elif defined(CEE_SHA256_ARM) && defined(__APPLE__)
    int has = 0;
    size_t size = sizeof has;
    return sysctlbyname("hw.optional.arm.FEAT_SHA256", &has, &size, NULL, 0) == 0 && has != 0;
#elif defined(CEE_SHA256_ARM) && defined(CEE_HAVE_GETAUXVAL)
    return (getauxval(AT_HWCAP) & (1ul << 6)) != 0u; /* HWCAP_SHA2 */
#elif defined(CEE_SHA256_ARM) && defined(_MSC_VER) && !defined(__clang__)
    return IsProcessorFeaturePresent(PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE) != 0;
#else
    return false;
#endif
}

uint32_t ceesafe_sha256_available(void) {
    uint32_t state = ceesafe_atomic_load_u32(&cee_sha256_state);
    if (state == 0u) {
        state = cee_sha256_probe() ? 2u : 1u;
        ceesafe_atomic_store_u32(&cee_sha256_state, state); /* racing threads store the same answer */
    }
    return state == 2u ? 1u : 0u;
}

#if defined(CEE_SHA256_X86) || defined(CEE_SHA256_ARM)
/* FIPS 180-4 §4.2.2's round constants. */
static const uint32_t cee_sha256_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
#endif

#if defined(CEE_SHA256_X86)
/* The state is kept as two vectors, ABEF and CDGH, the order SHA256RNDS2 takes; each step of four rounds adds four
 * schedule words to four constants and runs two SHA256RNDS2. The schedule's next four words are made from the last
 * sixteen with SHA256MSG1, an ALIGNR and SHA256MSG2, in four registers used in turn. */
CEE_SHA256_TARGET static void cee_sha256_blocks(uint32_t *state, const uint8_t *blocks, uint64_t count) {
    const __m128i order = _mm_set_epi64x(0x0c0d0e0f08090a0bLL, 0x0405060700010203LL); /* big-endian words */
    __m128i t = _mm_loadu_si128((const __m128i *)(const void *)&state[0]);           /* DCBA */
    __m128i s1 = _mm_loadu_si128((const __m128i *)(const void *)&state[4]);          /* HGFE */
    t = _mm_shuffle_epi32(t, 0xB1);                                                    /* CDAB */
    s1 = _mm_shuffle_epi32(s1, 0x1B);                                                  /* EFGH */
    __m128i s0 = _mm_alignr_epi8(t, s1, 8);                                            /* ABEF */
    s1 = _mm_blend_epi16(s1, t, 0xF0);                                                 /* CDGH */
    for (uint64_t n = 0; n < count; n++) {
        const uint8_t *p = blocks + 64u * n;
        __m128i abef = s0, cdgh = s1;
        __m128i m[4];
        for (unsigned i = 0; i < 4u; i++) {
            m[i] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(const void *)(p + 16u * i)), order);
        }
        for (unsigned r = 0; r < 16u; r++) {
            __m128i wk = _mm_add_epi32(m[r & 3u], _mm_loadu_si128((const __m128i *)(const void *)&cee_sha256_k[4u * r]));
            s1 = _mm_sha256rnds2_epu32(s1, s0, wk);
            if (r < 12u) {
                __m128i next = _mm_sha256msg1_epu32(m[r & 3u], m[(r + 1u) & 3u]);
                next = _mm_add_epi32(next, _mm_alignr_epi8(m[(r + 3u) & 3u], m[(r + 2u) & 3u], 4));
                m[r & 3u] = _mm_sha256msg2_epu32(next, m[(r + 3u) & 3u]);
            }
            s0 = _mm_sha256rnds2_epu32(s0, s1, _mm_shuffle_epi32(wk, 0x0E));
        }
        s0 = _mm_add_epi32(s0, abef);
        s1 = _mm_add_epi32(s1, cdgh);
    }
    t = _mm_shuffle_epi32(s0, 0x1B);        /* FEBA */
    s1 = _mm_shuffle_epi32(s1, 0xB1);       /* DCHG */
    s0 = _mm_blend_epi16(t, s1, 0xF0);      /* DCBA */
    s1 = _mm_alignr_epi8(s1, t, 8);         /* HGFE */
    _mm_storeu_si128((__m128i *)(void *)&state[0], s0);
    _mm_storeu_si128((__m128i *)(void *)&state[4], s1);
}
#elif defined(CEE_SHA256_ARM)
/* The state is kept as ABCD and EFGH; each step of four rounds adds four schedule words to four constants and runs
 * SHA256H and SHA256H2. The schedule's next four words are made with SHA256SU0 and SHA256SU1. */
CEE_SHA256_TARGET static void cee_sha256_blocks(uint32_t *state, const uint8_t *blocks, uint64_t count) {
    uint32x4_t s0 = vld1q_u32(&state[0]);
    uint32x4_t s1 = vld1q_u32(&state[4]);
    for (uint64_t n = 0; n < count; n++) {
        const uint8_t *p = blocks + 64u * n;
        uint32x4_t abcd = s0, efgh = s1;
        uint32x4_t m[4];
        for (unsigned i = 0; i < 4u; i++) {
            m[i] = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + 16u * i)));
        }
        for (unsigned r = 0; r < 16u; r++) {
            uint32x4_t wk = vaddq_u32(m[r & 3u], vld1q_u32(&cee_sha256_k[4u * r]));
            if (r < 12u) {
                m[r & 3u] = vsha256su1q_u32(vsha256su0q_u32(m[r & 3u], m[(r + 1u) & 3u]), m[(r + 2u) & 3u],
                    m[(r + 3u) & 3u]);
            }
            uint32x4_t before = s0;
            s0 = vsha256hq_u32(s0, s1, wk);
            s1 = vsha256h2q_u32(s1, before, wk);
        }
        s0 = vaddq_u32(s0, abcd);
        s1 = vaddq_u32(s1, efgh);
    }
    vst1q_u32(&state[0], s0);
    vst1q_u32(&state[4], s1);
}
#endif

/* Sha256 (ADR 0337): compresses the `count` 64-byte blocks at `blocks` into the eight words of `state`, in order.
 * Called only after ceesafe_sha256_available() said 1; elsewhere it does nothing. */
void ceesafe_sha256_compress(uint32_t *state, const uint8_t *blocks, uint64_t count) {
#if defined(CEE_SHA256_X86) || defined(CEE_SHA256_ARM)
    cee_sha256_blocks(state, blocks, count);
#else
    (void)state;
    (void)blocks;
    (void)count;
#endif
}

/* ---- ChaCha20-Poly1305 (ADR 0339): ChaCha20 eight blocks at a time, block l of a batch in lane l, and Poly1305 on
 * 64-bit limbs. On x86-64 in AVX2's 256-bit registers, where the CPU has AVX2 and the system saves its registers, by
 * intrinsics under a target attribute, so no file needs a target flag. On little-endian AArch64 with GCC or clang in
 * the compiler's 256-bit vector type, which it splits into pairs of NEON registers: NEON is in every AArch64 CPU,
 * and this is 1.7 times lib/std's U32x4 code on an M1 (ADR 0339 §6.3). lib/std's ChaCha20Poly1305 asks
 * ceesafe_chacha20poly1305_available when a cipher is made and keeps its own code where it says 0. Nothing here
 * branches on, or indexes memory by, the key, the nonce or the data. ---- */
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#define CEE_CHACHA_X86 1
#define CEE_CHACHA_TARGET __attribute__((target("avx2")))
#elif defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#define CEE_CHACHA_X86 1
#define CEE_CHACHA_TARGET
#elif defined(__aarch64__) && !defined(__ARM_BIG_ENDIAN) && !defined(CEE_COSMOOS) && \
    (defined(__GNUC__) || defined(__clang__))
#define CEE_CHACHA_VEC 1
#define CEE_CHACHA_TARGET
#endif

static uint32_t cee_chacha_state; /* 0 not asked, 1 no AVX2, 2 AVX2 (ceesafe_atomic_*) */

static bool cee_chacha_probe(void) {
#if defined(CEE_CHACHA_X86) && defined(_MSC_VER) && !defined(__clang__)
    int regs[4];
    __cpuid(regs, 0);
    if (regs[0] < 7) { return false; }
    __cpuid(regs, 1);
    if (((unsigned)regs[2] & 0x18000000u) != 0x18000000u) { return false; } /* CPUID.1:ECX: OSXSAVE (27), AVX (28) */
    if ((_xgetbv(0) & 6u) != 6u) { return false; } /* XCR0: the system saves XMM and YMM state */
    __cpuidex(regs, 7, 0);
    return ((unsigned)regs[1] & (1u << 5)) != 0u; /* CPUID.(7,0):EBX.AVX2 */
#elif defined(CEE_CHACHA_X86)
    uint32_t a = 0u, b, c = 0u, d, lo, hi;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    if (a < 7u) { return false; }
    a = 1u;
    c = 0u;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    if ((c & 0x18000000u) != 0x18000000u) { return false; } /* CPUID.1:ECX: OSXSAVE (27), AVX (28) */
    __asm__ __volatile__("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0u));
    (void)hi;
    if ((lo & 6u) != 6u) { return false; } /* XCR0: the system saves XMM and YMM state */
    a = 7u;
    c = 0u;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    (void)d;
    return (b & (1u << 5)) != 0u; /* CPUID.(7,0):EBX.AVX2 */
#elif defined(CEE_CHACHA_VEC)
    return true; /* NEON is part of every AArch64 CPU */
#else
    return false;
#endif
}

uint32_t ceesafe_chacha20poly1305_available(void) {
    uint32_t state = ceesafe_atomic_load_u32(&cee_chacha_state);
    if (state == 0u) {
        state = cee_chacha_probe() ? 2u : 1u;
        ceesafe_atomic_store_u32(&cee_chacha_state, state); /* racing threads store the same answer */
    }
    return state == 2u ? 1u : 0u;
}

#if defined(CEE_CHACHA_X86) || defined(CEE_CHACHA_VEC)
static inline uint32_t cee_chacha_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint64_t cee_chacha_le64(const uint8_t *p) {
    return (uint64_t)cee_chacha_le32(p) | ((uint64_t)cee_chacha_le32(p + 4) << 32);
}

static inline void cee_chacha_put64(uint8_t *p, uint64_t v) {
    uint32_t i;
    for (i = 0u; i < 8u; i++) { p[i] = (uint8_t)(v >> (8u * i)); }
}

/* The sixteen words of RFC 8439 §2.3's state for block 0: the constants, the key, a zero counter, the nonce. */
static void cee_chacha_initial(const uint8_t *key, const uint8_t *nonce, uint32_t *s) {
    uint32_t i;
    s[0] = 0x61707865u;
    s[1] = 0x3320646eu;
    s[2] = 0x79622d32u;
    s[3] = 0x6b206574u;
    for (i = 0u; i < 8u; i++) { s[4u + i] = cee_chacha_le32(key + 4u * i); }
    s[12] = 0u;
    for (i = 0u; i < 3u; i++) { s[13u + i] = cee_chacha_le32(nonce + 4u * i); }
}

#define CEE_ROTL32(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
#define CEE_QR(a, b, c, d) \
    a += b; d ^= a; d = CEE_ROTL32(d, 16); c += d; b ^= c; b = CEE_ROTL32(b, 12); \
    a += b; d ^= a; d = CEE_ROTL32(d, 8); c += d; b ^= c; b = CEE_ROTL32(b, 7);

/* One 64-byte block of key stream for `counter`, a word at a time: block 0, whose first 32 bytes are the one-time
 * Poly1305 key (RFC 8439 §2.6). */
static void cee_chacha_block(const uint32_t *initial, uint32_t counter, uint8_t *out) {
    uint32_t x[16];
    uint32_t i, r;
    for (i = 0u; i < 16u; i++) { x[i] = initial[i]; }
    x[12] = counter;
    for (r = 0u; r < 10u; r++) {
        CEE_QR(x[0], x[4], x[8], x[12]) CEE_QR(x[1], x[5], x[9], x[13])
        CEE_QR(x[2], x[6], x[10], x[14]) CEE_QR(x[3], x[7], x[11], x[15])
        CEE_QR(x[0], x[5], x[10], x[15]) CEE_QR(x[1], x[6], x[11], x[12])
        CEE_QR(x[2], x[7], x[8], x[13]) CEE_QR(x[3], x[4], x[9], x[14])
    }
    for (i = 0u; i < 16u; i++) {
        uint32_t w = x[i] + (i == 12u ? counter : initial[i]);
        out[4u * i] = (uint8_t)w;
        out[4u * i + 1u] = (uint8_t)(w >> 8);
        out[4u * i + 2u] = (uint8_t)(w >> 16);
        out[4u * i + 3u] = (uint8_t)(w >> 24);
    }
    ceesafe_mem_set(x, 0, sizeof x);
}
#undef CEE_QR

#if defined(CEE_CHACHA_X86)
/* Rotations of each 32-bit lane: by 16 and 8 as byte shuffles, by 12 and 7 as two shifts. */
#define CEE_ROT16(v) _mm256_shuffle_epi8(v, rot16)
#define CEE_ROT8(v) _mm256_shuffle_epi8(v, rot8)
#define CEE_ROTN(v, n) _mm256_or_si256(_mm256_slli_epi32(v, n), _mm256_srli_epi32(v, 32 - (n)))
#define CEE_QR8(a, b, c, d) \
    a = _mm256_add_epi32(a, b); d = CEE_ROT16(_mm256_xor_si256(d, a)); \
    c = _mm256_add_epi32(c, d); b = CEE_ROTN(_mm256_xor_si256(b, c), 12); \
    a = _mm256_add_epi32(a, b); d = CEE_ROT8(_mm256_xor_si256(d, a)); \
    c = _mm256_add_epi32(c, d); b = CEE_ROTN(_mm256_xor_si256(b, c), 7);

/* Eight vectors, word k of blocks 0..7 in vector k, turned into each block's eight words: `out` gets block l's
 * words at 64·l, as 32 bytes, XORed with `in` at the same place. */
CEE_CHACHA_TARGET static inline void cee_chacha_out8(__m256i x0, __m256i x1, __m256i x2, __m256i x3, __m256i x4,
    __m256i x5, __m256i x6, __m256i x7, const uint8_t *in, uint8_t *out) {
    __m256i t0 = _mm256_unpacklo_epi32(x0, x1), t1 = _mm256_unpackhi_epi32(x0, x1);
    __m256i t2 = _mm256_unpacklo_epi32(x2, x3), t3 = _mm256_unpackhi_epi32(x2, x3);
    __m256i t4 = _mm256_unpacklo_epi32(x4, x5), t5 = _mm256_unpackhi_epi32(x4, x5);
    __m256i t6 = _mm256_unpacklo_epi32(x6, x7), t7 = _mm256_unpackhi_epi32(x6, x7);
    __m256i u0 = _mm256_unpacklo_epi64(t0, t2), u1 = _mm256_unpackhi_epi64(t0, t2);
    __m256i u2 = _mm256_unpacklo_epi64(t1, t3), u3 = _mm256_unpackhi_epi64(t1, t3);
    __m256i u4 = _mm256_unpacklo_epi64(t4, t6), u5 = _mm256_unpackhi_epi64(t4, t6);
    __m256i u6 = _mm256_unpacklo_epi64(t5, t7), u7 = _mm256_unpackhi_epi64(t5, t7);
    __m256i b[8];
    uint32_t l;
    b[0] = _mm256_permute2x128_si256(u0, u4, 0x20);
    b[4] = _mm256_permute2x128_si256(u0, u4, 0x31);
    b[1] = _mm256_permute2x128_si256(u1, u5, 0x20);
    b[5] = _mm256_permute2x128_si256(u1, u5, 0x31);
    b[2] = _mm256_permute2x128_si256(u2, u6, 0x20);
    b[6] = _mm256_permute2x128_si256(u2, u6, 0x31);
    b[3] = _mm256_permute2x128_si256(u3, u7, 0x20);
    b[7] = _mm256_permute2x128_si256(u3, u7, 0x31);
    for (l = 0u; l < 8u; l++) {
        __m256i d = _mm256_loadu_si256((const __m256i *)(const void *)(in + 64u * l));
        _mm256_storeu_si256((__m256i *)(void *)(out + 64u * l), _mm256_xor_si256(d, b[l]));
    }
}

/* Eight blocks of key stream from `counter`, XORed from `in` into `out` (512 bytes; they may be the same). */
CEE_CHACHA_TARGET static void cee_chacha_xor8(const uint32_t *initial, uint32_t counter, const uint8_t *in,
    uint8_t *out) {
    const __m256i rot16 = _mm256_set_epi8(13, 12, 15, 14, 9, 8, 11, 10, 5, 4, 7, 6, 1, 0, 3, 2,
        13, 12, 15, 14, 9, 8, 11, 10, 5, 4, 7, 6, 1, 0, 3, 2);
    const __m256i rot8 = _mm256_set_epi8(14, 13, 12, 15, 10, 9, 8, 11, 6, 5, 4, 7, 2, 1, 0, 3,
        14, 13, 12, 15, 10, 9, 8, 11, 6, 5, 4, 7, 2, 1, 0, 3);
    __m256i s[16];
    __m256i x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15;
    uint32_t i, r;
    for (i = 0u; i < 16u; i++) { s[i] = _mm256_set1_epi32((int)initial[i]); }
    s[12] = _mm256_add_epi32(_mm256_set1_epi32((int)counter), _mm256_set_epi32(7, 6, 5, 4, 3, 2, 1, 0));
    x0 = s[0]; x1 = s[1]; x2 = s[2]; x3 = s[3]; x4 = s[4]; x5 = s[5]; x6 = s[6]; x7 = s[7];
    x8 = s[8]; x9 = s[9]; x10 = s[10]; x11 = s[11]; x12 = s[12]; x13 = s[13]; x14 = s[14]; x15 = s[15];
    for (r = 0u; r < 10u; r++) {
        CEE_QR8(x0, x4, x8, x12) CEE_QR8(x1, x5, x9, x13) CEE_QR8(x2, x6, x10, x14) CEE_QR8(x3, x7, x11, x15)
        CEE_QR8(x0, x5, x10, x15) CEE_QR8(x1, x6, x11, x12) CEE_QR8(x2, x7, x8, x13) CEE_QR8(x3, x4, x9, x14)
    }
    x0 = _mm256_add_epi32(x0, s[0]); x1 = _mm256_add_epi32(x1, s[1]); x2 = _mm256_add_epi32(x2, s[2]);
    x3 = _mm256_add_epi32(x3, s[3]); x4 = _mm256_add_epi32(x4, s[4]); x5 = _mm256_add_epi32(x5, s[5]);
    x6 = _mm256_add_epi32(x6, s[6]); x7 = _mm256_add_epi32(x7, s[7]); x8 = _mm256_add_epi32(x8, s[8]);
    x9 = _mm256_add_epi32(x9, s[9]); x10 = _mm256_add_epi32(x10, s[10]); x11 = _mm256_add_epi32(x11, s[11]);
    x12 = _mm256_add_epi32(x12, s[12]); x13 = _mm256_add_epi32(x13, s[13]); x14 = _mm256_add_epi32(x14, s[14]);
    x15 = _mm256_add_epi32(x15, s[15]);
    cee_chacha_out8(x0, x1, x2, x3, x4, x5, x6, x7, in, out);
    cee_chacha_out8(x8, x9, x10, x11, x12, x13, x14, x15, in + 32, out + 32);
}
#undef CEE_ROT16
#undef CEE_ROT8
#undef CEE_ROTN
#undef CEE_QR8
#else
/* Eight 32-bit lanes in the compiler's vector type: on AArch64, two NEON registers for each. */
typedef uint32_t cee_chacha_v8 __attribute__((vector_size(32)));
#define CEE_QRV(a, b, c, d) \
    a += b; d ^= a; d = CEE_ROTL32(d, 16); c += d; b ^= c; b = CEE_ROTL32(b, 12); \
    a += b; d ^= a; d = CEE_ROTL32(d, 8); c += d; b ^= c; b = CEE_ROTL32(b, 7);

/* Eight blocks of key stream from `counter`, XORed from `in` into `out` (512 bytes; they may be the same). */
static void cee_chacha_xor8(const uint32_t *initial, uint32_t counter, const uint8_t *in, uint8_t *out) {
    cee_chacha_v8 s[16];
    cee_chacha_v8 x[16];
    uint32_t w[16][8];
    uint32_t i, l, r, d;
    for (i = 0u; i < 16u; i++) {
        for (l = 0u; l < 8u; l++) { s[i][l] = initial[i]; }
    }
    for (l = 0u; l < 8u; l++) { s[12][l] = counter + l; }
    for (i = 0u; i < 16u; i++) { x[i] = s[i]; }
    for (r = 0u; r < 10u; r++) {
        CEE_QRV(x[0], x[4], x[8], x[12]) CEE_QRV(x[1], x[5], x[9], x[13])
        CEE_QRV(x[2], x[6], x[10], x[14]) CEE_QRV(x[3], x[7], x[11], x[15])
        CEE_QRV(x[0], x[5], x[10], x[15]) CEE_QRV(x[1], x[6], x[11], x[12])
        CEE_QRV(x[2], x[7], x[8], x[13]) CEE_QRV(x[3], x[4], x[9], x[14])
    }
    for (i = 0u; i < 16u; i++) {
        cee_chacha_v8 t = x[i] + s[i];
        ceesafe_mem_copy(w[i], &t, sizeof w[i]);
    }
    /* little-endian: a word's bytes in memory are its own */
    for (l = 0u; l < 8u; l++) {
        for (i = 0u; i < 16u; i++) {
            ceesafe_mem_copy(&d, in + 64u * l + 4u * i, 4u);
            d ^= w[i][l];
            ceesafe_mem_copy(out + 64u * l + 4u * i, &d, 4u);
        }
    }
    ceesafe_mem_set(w, 0, sizeof w);
}
#undef CEE_QRV
#endif

/* ChaCha20 from block 1 on over `data`, in place: 512 bytes at a time, then the rest through a stack buffer. */
CEE_CHACHA_TARGET static void cee_chacha_xor(const uint32_t *initial, uint8_t *data, uint64_t length) {
    uint8_t stream[512];
    uint32_t counter = 1u;
    while (length >= 512u) {
        cee_chacha_xor8(initial, counter, data, data);
        counter += 8u;
        data += 512;
        length -= 512u;
    }
    if (length > 0u) {
        ceesafe_mem_set(stream, 0, sizeof stream);
        ceesafe_mem_copy(stream, data, (size_t)length);
        cee_chacha_xor8(initial, counter, stream, stream);
        ceesafe_mem_copy(data, stream, (size_t)length);
        ceesafe_mem_set(stream, 0, sizeof stream);
    }
}

/* The 128-bit product of two 64-bit words. */
static inline void cee_mul64(uint64_t a, uint64_t b, uint64_t *lo, uint64_t *hi) {
#if defined(_MSC_VER) && !defined(__clang__)
    *lo = _umul128(a, b, hi);
#else
    cee_u128 p = (cee_u128)a * b;
    *lo = (uint64_t)p;
    *hi = (uint64_t)(p >> 64);
#endif
}

/* (lo, hi) += (a, b), the carry out of the low word into the high one. */
static inline void cee_add128(uint64_t *lo, uint64_t *hi, uint64_t a, uint64_t b) {
    uint64_t s = *lo + a;
    *hi += b + (uint64_t)(s < a);
    *lo = s;
}

/* Poly1305's accumulator h (three words, below 2^130 + a little) and its key r (two words, clamped); s1 is
 * r1 + r1 / 4, since r1's low two bits are 0 and 2^130 ≡ 5. */
typedef struct {
    uint64_t h0, h1, h2, r0, r1, s1;
} cee_poly;

/* h = (h + m + padbit·2^128) · r, partly reduced modulo 2^130 - 5 (lib/std's polyBlock, word for word). */
static inline void cee_poly_block(cee_poly *p, uint64_t m0, uint64_t m1, uint64_t padbit) {
    uint64_t a0 = p->h0 + m0;
    uint64_t c0 = (uint64_t)(a0 < m0);
    uint64_t a1 = p->h1 + m1;
    uint64_t c1 = (uint64_t)(a1 < m1);
    uint64_t a2, lo, hi, d0, d0h, d1, d1h, d2, c, h0, h1;
    a1 += c0;
    c1 += (uint64_t)(a1 < c0);
    a2 = p->h2 + c1 + padbit;
    /* d0 = a0·r0 + a1·s1 */
    cee_mul64(a0, p->r0, &d0, &d0h);
    cee_mul64(a1, p->s1, &lo, &hi);
    cee_add128(&d0, &d0h, lo, hi);
    /* d1 = a0·r1 + a1·r0 + a2·s1 + d0's high word */
    cee_mul64(a0, p->r1, &d1, &d1h);
    cee_mul64(a1, p->r0, &lo, &hi);
    cee_add128(&d1, &d1h, lo, hi);
    cee_add128(&d1, &d1h, a2 * p->s1, 0u);
    cee_add128(&d1, &d1h, d0h, 0u);
    /* d2 = a2·r0 + d1's high word */
    d2 = a2 * p->r0 + d1h;
    /* the bits from 2^130 on, times 5, folded back */
    c = (d2 >> 2) + (d2 & ~(uint64_t)3u);
    h0 = d0 + c;
    c = (uint64_t)(h0 < c);
    h1 = d1 + c;
    c = (uint64_t)(h1 < c);
    p->h0 = h0;
    p->h1 = h1;
    p->h2 = (d2 & 3u) + c;
}

/* `bytes` as RFC 8439 §2.8 pads them: whole blocks, then the rest with zeros to 16 bytes. */
static void cee_poly_padded(cee_poly *p, const uint8_t *bytes, uint64_t length) {
    uint8_t last[16];
    while (length >= 16u) {
        cee_poly_block(p, cee_chacha_le64(bytes), cee_chacha_le64(bytes + 8), 1u);
        bytes += 16;
        length -= 16u;
    }
    if (length > 0u) {
        ceesafe_mem_set(last, 0, sizeof last);
        ceesafe_mem_copy(last, bytes, (size_t)length);
        cee_poly_block(p, cee_chacha_le64(last), cee_chacha_le64(last + 8), 1u);
        ceesafe_mem_set(last, 0, sizeof last);
    }
}

/* The tag of `aad` and the ciphertext under the one-time key `otk` (32 bytes), into `tag`. */
static void cee_chacha_tag(const uint8_t *otk, const uint8_t *aad, uint64_t aadLength, const uint8_t *data,
    uint64_t length, uint8_t *tag) {
    cee_poly p;
    uint64_t g0, g1, g2, k, mask, t0, t1, s0;
    p.h0 = 0u;
    p.h1 = 0u;
    p.h2 = 0u;
    p.r0 = cee_chacha_le64(otk) & 0x0FFFFFFC0FFFFFFFull;
    p.r1 = cee_chacha_le64(otk + 8) & 0x0FFFFFFC0FFFFFFCull;
    p.s1 = p.r1 + (p.r1 >> 2);
    cee_poly_padded(&p, aad, aadLength);
    cee_poly_padded(&p, data, length);
    cee_poly_block(&p, aadLength, length, 1u);
    /* h mod 2^130 - 5: g = h + 5; where g reaches 2^130, h ≥ p and g - 2^130 is the remainder, chosen by a mask */
    g0 = p.h0 + 5u;
    k = (uint64_t)(g0 < 5u);
    g1 = p.h1 + k;
    k = (uint64_t)(g1 < k);
    g2 = p.h2 + k;
    mask = (uint64_t)0u - (g2 >> 2);
    g0 = (p.h0 & ~mask) | (g0 & mask);
    g1 = (p.h1 & ~mask) | (g1 & mask);
    /* + s, modulo 2^128 */
    s0 = cee_chacha_le64(otk + 16);
    t0 = g0 + s0;
    t1 = g1 + cee_chacha_le64(otk + 24) + (uint64_t)(t0 < s0);
    cee_chacha_put64(tag, t0);
    cee_chacha_put64(tag + 8, t1);
    ceesafe_mem_set(&p, 0, sizeof p);
}
#endif

/* Encrypts `data[0..length)` in place under the 32-byte `key` and the 12-byte `nonce`, and writes the 16-byte tag of
 * `aad[0..aadLength)` and the ciphertext to `tag`. Called only after ceesafe_chacha20poly1305_available() said 1;
 * elsewhere it does nothing. */
void ceesafe_chacha20poly1305_seal(const uint8_t *key, const uint8_t *nonce, const uint8_t *aad, uint64_t aadLength,
    uint8_t *data, uint64_t length, uint8_t *tag) {
#if defined(CEE_CHACHA_X86) || defined(CEE_CHACHA_VEC)
    uint32_t initial[16];
    uint8_t otk[64];
    cee_chacha_initial(key, nonce, initial);
    cee_chacha_block(initial, 0u, otk);
    cee_chacha_xor(initial, data, length);
    cee_chacha_tag(otk, aad, aadLength, data, length, tag);
    ceesafe_mem_set(otk, 0, sizeof otk);
    ceesafe_mem_set(initial, 0, sizeof initial);
#else
    (void)key;
    (void)nonce;
    (void)aad;
    (void)aadLength;
    (void)data;
    (void)length;
    (void)tag;
#endif
}

/* Checks `tag` against `aad` and the ciphertext `data[0..length)`, in constant time; 1 and the plaintext in place
 * when it is theirs, 0 and `data` zeroed when it is not. */
uint32_t ceesafe_chacha20poly1305_open(const uint8_t *key, const uint8_t *nonce, const uint8_t *aad,
    uint64_t aadLength, uint8_t *data, uint64_t length, const uint8_t *tag) {
#if defined(CEE_CHACHA_X86) || defined(CEE_CHACHA_VEC)
    uint32_t initial[16];
    uint8_t otk[64];
    uint8_t expected[16];
    uint32_t i, diff = 0u;
    cee_chacha_initial(key, nonce, initial);
    cee_chacha_block(initial, 0u, otk);
    cee_chacha_tag(otk, aad, aadLength, data, length, expected);
    ceesafe_mem_set(otk, 0, sizeof otk);
    for (i = 0u; i < 16u; i++) { diff |= (uint32_t)(expected[i] ^ tag[i]); }
    if (diff != 0u) {
        ceesafe_mem_set(data, 0, (size_t)length); /* nothing of an unauthenticated text is given back */
        ceesafe_mem_set(initial, 0, sizeof initial);
        return 0u;
    }
    cee_chacha_xor(initial, data, length);
    ceesafe_mem_set(initial, 0, sizeof initial);
    return 1u;
#else
    (void)key;
    (void)nonce;
    (void)aad;
    (void)aadLength;
    (void)data;
    (void)length;
    (void)tag;
    return 0u;
#endif
}

/* ---- Montgomery multiplication (ADR 0340): out = a·b·R⁻¹ mod m and out = a²·R⁻¹ mod m, R = 2^(64·n), for n from 1
 * to 128 limbs, least significant first. On x86-64 with BMI2 and ADX, by GCC or clang: rows of products in assembly,
 * MULX for each product and two carry chains through the row, ADCX on the carry flag for the low halves and ADOX
 * on the overflow flag for the high ones, which C cannot express (ADR 0340 §7). On little-endian AArch64 with GCC
 * or clang: products summed a column at a time in three registers (product scanning), which keeps the running sum
 * out of memory. lib/std's Montgomery asks ceesafe_montgomery_available on each call and runs its own code where
 * it says 0 (MSVC, which has no inline assembly on x64, other CPUs, the interpreter). The loops run over n only:
 * nothing branches on, or indexes memory by, the operands or the modulus. ---- */
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(CEE_COSMOOS)
#define CEE_MONT_X86 1
#elif defined(__aarch64__) && !defined(__ARM_BIG_ENDIAN) && (defined(__GNUC__) || defined(__clang__))
#define CEE_MONT_COLUMNS 1
#endif

#define CEE_MONT_MOST 128u

static uint32_t cee_mont_state; /* 0 not asked yet, 1 no, 2 yes */

static bool cee_mont_probe(void) {
#if defined(CEE_MONT_X86)
    uint32_t a = 0u, b, c = 0u, d;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    if (a < 7u) { return false; }
    a = 7u;
    c = 0u;
    __asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    (void)d;
    return (b & ((1u << 8) | (1u << 19))) == ((1u << 8) | (1u << 19)); /* CPUID.(7,0):EBX: BMI2 (8), ADX (19) */
#elif defined(CEE_MONT_COLUMNS)
    return true;
#else
    return false;
#endif
}

uint32_t ceesafe_montgomery_available(void) {
    uint32_t state = ceesafe_atomic_load_u32(&cee_mont_state);
    if (state == 0u) {
        state = cee_mont_probe() ? 2u : 1u;
        ceesafe_atomic_store_u32(&cee_mont_state, state); /* racing threads store the same answer */
    }
    return state == 2u ? 1u : 0u;
}

#if defined(CEE_MONT_X86) || defined(CEE_MONT_COLUMNS)
/* out = t − m if t ≥ m, else t, where t is n limbs and `top` (0 or 1) the limb above them; t < 2m. In constant time:
 * the subtraction is always made and the result chosen by a mask. */
static void cee_mont_final(uint64_t *out, const uint64_t *t, uint64_t top, const uint64_t *m, uint32_t n) {
    uint64_t borrow = 0u, keep;
    uint32_t j;
    for (j = 0u; j < n; j++) {
        uint64_t x = t[j], y = m[j];
        uint64_t d = x - y;
        uint64_t b1 = (uint64_t)(x < y);
        uint64_t d2 = d - borrow;
        uint64_t b2 = (uint64_t)(d < borrow);
        out[j] = d2;
        borrow = b1 | b2;
    }
    /* t < m exactly when the subtraction borrowed past the top limb: top − borrow < 0. */
    keep = (uint64_t)0u - (borrow & (top ^ 1u));
    for (j = 0u; j < n; j++) { out[j] = (t[j] & keep) | (out[j] & ~keep); }
}
#endif

#if defined(CEE_MONT_X86)
/* One product into the row: t[k] += lo(x[k]·y) on the carry chain and += the previous product's high half on the
 * overflow chain; r8 holds that high half from one product to the next. */
#define CEE_MONT_STEP_AT(o) \
    "mulx " o "(%[x]), %%r9, %%r10\n\t" \
    "mov " o "(%[t]), %%r11\n\t" \
    "adcx %%r9, %%r11\n\t" \
    "adox %%r8, %%r11\n\t" \
    "mov %%r11, " o "(%[t])\n\t" \
    "mov %%r10, %%r8\n\t"
#define CEE_MONT_STEP(o) CEE_MONT_STEP_AT(#o)

/* t[0..len] += x[0..len)·y + carryIn, where t[len] is a whole limb: returns what carries out of t[len] (0 to 2). The
 * products go 4, 2 and 1 at a time as len's low bits say, then eight at a time. Only MOV, LEA, JRCXZ and JMP come
 * between the products, and they leave both flags as they are, so the two chains run through the whole row. JRCXZ
 * reaches 127 bytes, so it jumps to a JMP on to the end of a block longer than that. len ≥ 1. */
__attribute__((target("bmi2,adx"))) static inline uint64_t cee_mont_row(
    uint64_t *t, const uint64_t *x, uint64_t y, uint64_t len, uint64_t carryIn) {
    uint64_t four = len & 4u, two = len & 2u, one = len & 1u, groups = len >> 3, out;
    __asm__ __volatile__(
        "xor %%r8d, %%r8d\n\t" /* clears CF and OF; no high half yet */
        "mov %[one], %%rcx\n\t"
        "jrcxz 1f\n\t"
        CEE_MONT_STEP(0)
        "lea 8(%[x]), %[x]\n\t"
        "lea 8(%[t]), %[t]\n\t"
        "1:\n\t"
        "mov %[two], %%rcx\n\t"
        "jrcxz 2f\n\t"
        CEE_MONT_STEP(0) CEE_MONT_STEP(8)
        "lea 16(%[x]), %[x]\n\t"
        "lea 16(%[t]), %[t]\n\t"
        "2:\n\t"
        "mov %[four], %%rcx\n\t"
        "jrcxz 7f\n\t"
        "jmp 8f\n\t"
        "7:\n\t"
        "jmp 3f\n\t"
        "8:\n\t"
        CEE_MONT_STEP(0) CEE_MONT_STEP(8) CEE_MONT_STEP(16) CEE_MONT_STEP(24)
        "lea 32(%[x]), %[x]\n\t"
        "lea 32(%[t]), %[t]\n\t"
        "3:\n\t"
        "mov %[groups], %%rcx\n\t"
        "4:\n\t"
        "jrcxz 5f\n\t"
        "jmp 6f\n\t"
        "5:\n\t"
        "jmp 9f\n\t"
        "6:\n\t"
        CEE_MONT_STEP(0) CEE_MONT_STEP(8) CEE_MONT_STEP(16) CEE_MONT_STEP(24)
        CEE_MONT_STEP(32) CEE_MONT_STEP(40) CEE_MONT_STEP(48) CEE_MONT_STEP(56)
        "lea 64(%[x]), %[x]\n\t"
        "lea 64(%[t]), %[t]\n\t"
        "lea -1(%%rcx), %%rcx\n\t"
        "jmp 4b\n\t"
        "9:\n\t"
        "mov (%[t]), %%r11\n\t"
        "adcx %[cin], %%r11\n\t" /* the carry chain's carry and the caller's */
        "adox %%r8, %%r11\n\t"   /* the last high half and the overflow chain's carry */
        "mov %%r11, (%[t])\n\t"
        "mov $0, %%r9\n\t"
        "mov $0, %[out]\n\t"
        "adcx %%r9, %[out]\n\t"
        "adox %%r9, %[out]\n\t"
        : [t] "+r"(t), [x] "+r"(x), [out] "=&r"(out)
        : "d"(y), [one] "r"(one), [two] "r"(two), [four] "r"(four), [groups] "r"(groups), [cin] "r"(carryIn)
        : "rcx", "r8", "r9", "r10", "r11", "cc", "memory");
    return out;
}

/* The same row unrolled for one length, the products at fixed offsets from t and x and no branch: for the five sizes
 * of RSA-2048 to RSA-4096 (CRT halves of 16, 24 and 32 limbs; moduli of 32, 48 and 64), where the general row's
 * branches cost a fifth of its time (ADR 0340 §8). The assembler repeats the step for each offset (.irp), since a string
 * of them all is longer than C11 promises to take (4,095 characters, §5.2.4.1). */
#define CEE_MONT_FIXED_ROW(name, offsets, top) \
    __attribute__((target("bmi2,adx"))) static inline uint64_t name( \
        uint64_t *t, const uint64_t *x, uint64_t y, uint64_t carryIn) { \
        uint64_t out; \
        __asm__ __volatile__( \
            "xor %%r8d, %%r8d\n\t" \
            ".irp o," offsets "\n\t" CEE_MONT_STEP_AT("\\o") ".endr\n\t" \
            "mov " #top "(%[t]), %%r11\n\t" \
            "adcx %[cin], %%r11\n\t" \
            "adox %%r8, %%r11\n\t" \
            "mov %%r11, " #top "(%[t])\n\t" \
            "mov $0, %%r9\n\t" \
            "mov $0, %[out]\n\t" \
            "adcx %%r9, %[out]\n\t" \
            "adox %%r9, %[out]\n\t" \
            : [out] "=&r"(out) \
            : [t] "r"(t), [x] "r"(x), "d"(y), [cin] "r"(carryIn) \
            : "r8", "r9", "r10", "r11", "cc", "memory"); \
        return out; \
    }
#define CEE_MONT_OFFSETS_16 "0,8,16,24,32,40,48,56,64,72,80,88,96,104,112,120"
#define CEE_MONT_OFFSETS_24 CEE_MONT_OFFSETS_16 ",128,136,144,152,160,168,176,184"
#define CEE_MONT_OFFSETS_32 CEE_MONT_OFFSETS_24 ",192,200,208,216,224,232,240,248"
#define CEE_MONT_OFFSETS_48 CEE_MONT_OFFSETS_32 \
    ",256,264,272,280,288,296,304,312,320,328,336,344,352,360,368,376"
#define CEE_MONT_OFFSETS_64 CEE_MONT_OFFSETS_48 \
    ",384,392,400,408,416,424,432,440,448,456,464,472,480,488,496,504"
CEE_MONT_FIXED_ROW(cee_mont_row16, CEE_MONT_OFFSETS_16, 128)
CEE_MONT_FIXED_ROW(cee_mont_row24, CEE_MONT_OFFSETS_24, 192)
CEE_MONT_FIXED_ROW(cee_mont_row32, CEE_MONT_OFFSETS_32, 256)
CEE_MONT_FIXED_ROW(cee_mont_row48, CEE_MONT_OFFSETS_48, 384)
CEE_MONT_FIXED_ROW(cee_mont_row64, CEE_MONT_OFFSETS_64, 512)
#undef CEE_MONT_OFFSETS_16
#undef CEE_MONT_OFFSETS_24
#undef CEE_MONT_OFFSETS_32
#undef CEE_MONT_OFFSETS_48
#undef CEE_MONT_OFFSETS_64
#undef CEE_MONT_FIXED_ROW
#undef CEE_MONT_STEP
#undef CEE_MONT_STEP_AT

/* a·b·R⁻¹ mod m (CIOS): row i adds a·b[i] and q·m at t + i, so the low limbs that reduction empties are left behind
 * rather than moved. t[i + n + 1] is 0 before row i, and takes the row's carries. */
#define CEE_MONT_CIOS(ROW) \
    for (i = 0u; i < n; i++) { \
        uint64_t q; \
        t[i + n + 1u] = ROW(t + i, a, b[i]); \
        q = t[i] * m0; \
        t[i + n + 1u] += ROW(t + i, m, q); \
    }
#define CEE_MONT_ANY(t_, x_, y_) cee_mont_row(t_, x_, y_, n, 0u)
#define CEE_MONT_16(t_, x_, y_) cee_mont_row16(t_, x_, y_, 0u)
#define CEE_MONT_24(t_, x_, y_) cee_mont_row24(t_, x_, y_, 0u)
#define CEE_MONT_32(t_, x_, y_) cee_mont_row32(t_, x_, y_, 0u)
#define CEE_MONT_48(t_, x_, y_) cee_mont_row48(t_, x_, y_, 0u)
#define CEE_MONT_64(t_, x_, y_) cee_mont_row64(t_, x_, y_, 0u)
__attribute__((target("bmi2,adx"))) static void cee_mont_mul_x86(
    uint64_t *out, const uint64_t *a, const uint64_t *b, const uint64_t *m, uint64_t m0, uint32_t n) {
    uint64_t t[2u * CEE_MONT_MOST + 2u];
    uint32_t i;
    for (i = 0u; i < 2u * n + 2u; i++) { t[i] = 0u; }
    switch (n) { /* n is public */
    case 16u: CEE_MONT_CIOS(CEE_MONT_16) break;
    case 24u: CEE_MONT_CIOS(CEE_MONT_24) break;
    case 32u: CEE_MONT_CIOS(CEE_MONT_32) break;
    case 48u: CEE_MONT_CIOS(CEE_MONT_48) break;
    case 64u: CEE_MONT_CIOS(CEE_MONT_64) break;
    default: CEE_MONT_CIOS(CEE_MONT_ANY) break;
    }
    cee_mont_final(out, t + n, t[2u * n], m, n);
    ceesafe_wipe((uint8_t *)t, (uint64_t)(2u * n + 2u) * 8u);
}
#undef CEE_MONT_CIOS
#undef CEE_MONT_ANY
#undef CEE_MONT_16
#undef CEE_MONT_24
#undef CEE_MONT_32
#undef CEE_MONT_48
#undef CEE_MONT_64
#endif

#if defined(CEE_MONT_COLUMNS)
/* c2:c1:c0 += x·y */
#define CEE_MONT_MAC3(x, y) \
    do { \
        cee_u128 p_ = (cee_u128)(x) * (y); \
        cee_u128 s_ = (cee_u128)c0 + (uint64_t)p_; \
        c0 = (uint64_t)s_; \
        s_ = (cee_u128)c1 + (uint64_t)(p_ >> 64) + (uint64_t)(s_ >> 64); \
        c1 = (uint64_t)s_; \
        c2 += (uint64_t)(s_ >> 64); \
    } while (0)

/* a·b·R⁻¹ mod m by columns (FIPS): column k sums a[j]·b[k−j] and q[j]·m[k−j], where q[k] is chosen to empty column k
 * for k < n; the columns from n up are the result. */
static void cee_mont_mul_columns(
    uint64_t *out, const uint64_t *a, const uint64_t *b, const uint64_t *m, uint64_t m0, uint32_t n) {
    uint64_t q[CEE_MONT_MOST], t[CEE_MONT_MOST];
    uint64_t c0 = 0u, c1 = 0u, c2 = 0u;
    uint32_t i, j;
    for (i = 0u; i < n; i++) {
        for (j = 0u; j < i; j++) {
            CEE_MONT_MAC3(a[j], b[i - j]);
            CEE_MONT_MAC3(q[j], m[i - j]);
        }
        CEE_MONT_MAC3(a[i], b[0]);
        q[i] = c0 * m0;
        CEE_MONT_MAC3(q[i], m[0]);
        c0 = c1;
        c1 = c2;
        c2 = 0u;
    }
    for (i = n; i < 2u * n - 1u; i++) {
        for (j = i - n + 1u; j < n; j++) {
            CEE_MONT_MAC3(a[j], b[i - j]);
            CEE_MONT_MAC3(q[j], m[i - j]);
        }
        t[i - n] = c0;
        c0 = c1;
        c1 = c2;
        c2 = 0u;
    }
    t[n - 1u] = c0;
    cee_mont_final(out, t, c1, m, n);
    ceesafe_wipe((uint8_t *)q, (uint64_t)n * 8u);
    ceesafe_wipe((uint8_t *)t, (uint64_t)n * 8u);
}

/* a²·R⁻¹ mod m by columns: as multiplication, with a column's cross products a[j]·a[k−j], j < k − j, summed once
 * apart and doubled into it. */
static void cee_mont_sqr_columns(uint64_t *out, const uint64_t *a, const uint64_t *m, uint64_t m0, uint32_t n) {
    uint64_t q[CEE_MONT_MOST], t[CEE_MONT_MOST];
    uint64_t c0 = 0u, c1 = 0u, c2 = 0u;
    uint32_t k, j;
    for (k = 0u; k < 2u * n - 1u; k++) {
        uint32_t low = k < n ? 0u : k - n + 1u;
        uint64_t d0 = c0, d1 = c1, d2 = c2;
        /* the cross products, then doubled: c = 2·cross + carried-in */
        c0 = 0u;
        c1 = 0u;
        c2 = 0u;
        for (j = low; 2u * j < k; j++) { CEE_MONT_MAC3(a[j], a[k - j]); }
        c2 = (c2 << 1) | (c1 >> 63);
        c1 = (c1 << 1) | (c0 >> 63);
        c0 <<= 1;
        {
            cee_u128 s = (cee_u128)c0 + d0;
            c0 = (uint64_t)s;
            s = (cee_u128)c1 + d1 + (uint64_t)(s >> 64);
            c1 = (uint64_t)s;
            c2 += d2 + (uint64_t)(s >> 64);
        }
        if ((k & 1u) == 0u) { CEE_MONT_MAC3(a[k / 2u], a[k / 2u]); } /* k is public */
        for (j = low; j < (k < n ? k : n); j++) { CEE_MONT_MAC3(q[j], m[k - j]); }
        if (k < n) {
            q[k] = c0 * m0;
            CEE_MONT_MAC3(q[k], m[0]);
        } else {
            t[k - n] = c0;
        }
        c0 = c1;
        c1 = c2;
        c2 = 0u;
    }
    t[n - 1u] = c0;
    cee_mont_final(out, t, c1, m, n);
    ceesafe_wipe((uint8_t *)q, (uint64_t)n * 8u);
    ceesafe_wipe((uint8_t *)t, (uint64_t)n * 8u);
}
#undef CEE_MONT_MAC3
#endif

void ceesafe_montgomery_multiply(
    uint64_t *out, const uint64_t *a, const uint64_t *b, const uint64_t *m, uint64_t m0, uint64_t n) {
#if defined(CEE_MONT_X86)
    if (n >= 1u && n <= CEE_MONT_MOST) { cee_mont_mul_x86(out, a, b, m, m0, (uint32_t)n); }
#elif defined(CEE_MONT_COLUMNS)
    if (n >= 1u && n <= CEE_MONT_MOST) { cee_mont_mul_columns(out, a, b, m, m0, (uint32_t)n); }
#else
    (void)out; (void)a; (void)b; (void)m; (void)m0; (void)n;
#endif
}

void ceesafe_montgomery_square(uint64_t *out, const uint64_t *a, const uint64_t *m, uint64_t m0, uint64_t n) {
#if defined(CEE_MONT_X86)
    /* On x86-64 a square is the product a·a: with MULX and ADX, squaring's saved products cost more in its doubling
     * and its shorter rows than they save (ADR 0340 §8). */
    if (n >= 1u && n <= CEE_MONT_MOST) { cee_mont_mul_x86(out, a, a, m, m0, (uint32_t)n); }
#elif defined(CEE_MONT_COLUMNS)
    if (n >= 1u && n <= CEE_MONT_MOST) { cee_mont_sqr_columns(out, a, m, m0, (uint32_t)n); }
#else
    (void)out; (void)a; (void)m; (void)m0; (void)n;
#endif
}
#undef CEE_MONT_MOST

/* ---- Wall-clock time (ADR 0055). The monotonic clock, for waits, is ceesafe_async_now. ---- */
#if !defined(_WIN32)
#include <time.h>
#endif

/* `Clock.monotonicNanos()` (ADR 0075 §2.6): nanoseconds from an arbitrary start, never decreasing in a process. */
uint64_t ceesafe_clock_monotonic(void) {
#if defined(_WIN32)
    /* The counter's frequency, fixed at boot: read once and kept, atomically, since every thread may ask the time. */
    static uint64_t frequency;
    uint64_t per = ceesafe_atomic_load_u64(&frequency);
    if (per == 0u) {
        LARGE_INTEGER read;
        (void)QueryPerformanceFrequency(&read);
        per = (uint64_t)read.QuadPart;
        ceesafe_atomic_store_u64(&frequency, per);
    }
    LARGE_INTEGER now;
    (void)QueryPerformanceCounter(&now);
    uint64_t ticks = (uint64_t)now.QuadPart;
    return (ticks / per) * UINT64_C(1000000000) + (ticks % per) * UINT64_C(1000000000) / per;
#elif defined(__APPLE__)
    /* Counting a sleep, as Timer.now's CLOCK_MONOTONIC does here (ADR 0417). */
    return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
#elif defined(__linux__)
    /* Counting a suspend, as Timer.now does (ADR 0417). */
    struct timespec now;
    if (clock_gettime(CLOCK_BOOTTIME, &now) != 0) return 0;
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
#endif
}

void ceesafe_clock_realtime(int64_t *seconds, uint32_t *nanoseconds) {
    *seconds = 0;
    *nanoseconds = 0;
#if defined(_WIN32)
    FILETIME now;
    GetSystemTimePreciseAsFileTime(&now);
    /* 100-nanosecond steps since 1601-01-01, which is 11644473600 seconds before 1970. */
    uint64_t steps = ((uint64_t)now.dwHighDateTime << 32) | (uint64_t)now.dwLowDateTime;
    const uint64_t epoch = UINT64_C(116444736000000000);
    if (steps >= epoch) {
        uint64_t since = steps - epoch;
        *seconds = (int64_t)(since / 10000000u);
        *nanoseconds = (uint32_t)(since % 10000000u) * 100u;
    }
#elif defined(CEE_COSMOOS) && !defined(CLOCK_REALTIME)
    /* no real-time clock in this userland: 1970 (ADR 0055 §3) */
#else
    struct timespec now;
    if (clock_gettime(CLOCK_REALTIME, &now) == 0) {
        *seconds = (int64_t)now.tv_sec;
        *nanoseconds = (uint32_t)now.tv_nsec;
    }
#endif
}

/* Sets the system's real time (ADR 0311): 0, or a negated errno (EPERM without the privilege, EINVAL for a time the
   system refuses, EOPNOTSUPP where there is no such call). The hardware clock is not written. */
int64_t ceesafe_clock_set(int64_t seconds, uint32_t nanoseconds) {
    if (nanoseconds > 999999999u) return -(int64_t)EINVAL;
#if defined(_WIN32)
    /* SetSystemTime takes UTC to the millisecond, from 1601 on; the caller needs SeSystemtimePrivilege enabled. */
    const int64_t before = INT64_C(11644473600);
    if (seconds < -before || seconds > INT64_C(900000000000)) return -(int64_t)EINVAL;
    uint64_t steps = (uint64_t)(seconds + before) * UINT64_C(10000000) + nanoseconds / 100u;
    FILETIME file;
    file.dwLowDateTime = (DWORD)steps;
    file.dwHighDateTime = (DWORD)(steps >> 32);
    SYSTEMTIME at;
    if (!FileTimeToSystemTime(&file, &at)) return -(int64_t)EINVAL;
    HANDLE token = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        return -(int64_t)cee_win_errno(GetLastError());
    }
    TOKEN_PRIVILEGES wanted;
    TOKEN_PRIVILEGES before_state;
    DWORD size = 0;
    wanted.PrivilegeCount = 1;
    wanted.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (!LookupPrivilegeValueW(NULL, L"SeSystemtimePrivilege", &wanted.Privileges[0].Luid)) {
        CloseHandle(token);
        return -(int64_t)EPERM;
    }
    /* AdjustTokenPrivileges succeeds without enabling a privilege the token lacks: ERROR_NOT_ALL_ASSIGNED says so. */
    BOOL adjusted = AdjustTokenPrivileges(token, FALSE, &wanted, sizeof before_state, &before_state, &size);
    DWORD adjust_error = GetLastError();
    int64_t result = 0;
    if (!adjusted || adjust_error == ERROR_NOT_ALL_ASSIGNED) {
        result = -(int64_t)EPERM;
    } else {
        if (!SetSystemTime(&at)) {
            DWORD error = GetLastError();
            result = -(int64_t)(error == ERROR_PRIVILEGE_NOT_HELD ? EPERM : cee_win_errno(error));
        }
        (void)AdjustTokenPrivileges(token, FALSE, &before_state, 0, NULL, NULL); /* as it was */
    }
    CloseHandle(token);
    return result;
#elif defined(__APPLE__) && TARGET_OS_IPHONE
    (void)seconds;
    return -(int64_t)EOPNOTSUPP; /* no app sets an iPhone's clock */
#elif defined(CEE_COSMOOS) /* no clock_settime (ADR 0330 §2.2) */
    (void)seconds;
    (void)nanoseconds;
    return -(int64_t)EOPNOTSUPP;
#elif defined(__APPLE__)
    struct timeval at;
    at.tv_sec = (time_t)seconds;
    at.tv_usec = (suseconds_t)(nanoseconds / 1000u);
    return settimeofday(&at, NULL) == 0 ? 0 : -(int64_t)errno;
#else
    struct timespec at;
    at.tv_sec = (time_t)seconds;
    at.tv_nsec = (long)nanoseconds;
    if ((int64_t)at.tv_sec != seconds) return -(int64_t)EINVAL; /* past a 32-bit time_t */
    return clock_settime(CLOCK_REALTIME, &at) == 0 ? 0 : -(int64_t)errno;
#endif
}

/* The local time zone's offset at `seconds` (ADR 0153), seconds east of UTC. */
int32_t ceesafe_clock_local_offset(int64_t seconds) {
#if defined(_WIN32)
    /* FILETIME counts 100-nanosecond steps since 1601-01-01, 11644473600 seconds before 1970. */
    const int64_t before = INT64_C(11644473600);
    if (seconds < -before || seconds > INT64_C(900000000000)) {
        return 0;
    }
    uint64_t steps = (uint64_t)(seconds + before) * UINT64_C(10000000);
    FILETIME utc = {(DWORD)(steps & 0xffffffffu), (DWORD)(steps >> 32)};
    SYSTEMTIME universal, local;
    FILETIME converted;
    if (!FileTimeToSystemTime(&utc, &universal)) {
        return 0;
    }
    /* SystemTimeToTzSpecificLocalTimeEx (Windows 8) applies the zone's rules for `at`'s year; it is looked up, since
       MinGW declares it only for a newer _WIN32_WINNT than its default. Without it, the current year's rules. */
    typedef BOOL(WINAPI * cee_tz_convert)(const DYNAMIC_TIME_ZONE_INFORMATION *, const SYSTEMTIME *, LPSYSTEMTIME);
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    FARPROC found = kernel != NULL ? GetProcAddress(kernel, "SystemTimeToTzSpecificLocalTimeEx") : NULL;
    cee_tz_convert convert = NULL;
    ceesafe_mem_copy(&convert, &found, sizeof convert); /* ISO C has no object-to-function pointer conversion */
    DYNAMIC_TIME_ZONE_INFORMATION zone;
    BOOL ok = convert != NULL && GetDynamicTimeZoneInformation(&zone) != TIME_ZONE_ID_INVALID
                  ? convert(&zone, &universal, &local)
                  : SystemTimeToTzSpecificLocalTime(NULL, &universal, &local);
    if (!ok || !SystemTimeToFileTime(&local, &converted)) {
        return 0;
    }
    uint64_t back = ((uint64_t)converted.dwHighDateTime << 32) | (uint64_t)converted.dwLowDateTime;
    return (int32_t)(((int64_t)back - (int64_t)steps) / INT64_C(10000000));
#elif defined(CEE_COSMOOS)
    (void)seconds;
    return 0; /* no time zone in this userland (ADR 0153) */
#else
    time_t t = (time_t)seconds;
    if ((int64_t)t != seconds) {
        return 0;
    }
    struct tm parts;
    if (localtime_r(&t, &parts) == NULL) {
        return 0;
    }
    return (int32_t)parts.tm_gmtoff;
#endif
}

uint32_t ceesafe_clock_local_zone_name(int64_t seconds, uint8_t *out, uint32_t room) {
#if defined(_WIN32)
    (void)seconds;
    (void)out;
    (void)room;
    return 0; /* Windows has long names only: lib/std writes the numeric form (ADR 0351) */
#elif defined(CEE_COSMOOS)
    (void)seconds;
    if (room < 3u) {
        return 0;
    }
    out[0] = 'U'; /* no time zone in this userland: UTC, as localOffset's 0 (ADR 0351) */
    out[1] = 'T';
    out[2] = 'C';
    return 3;
#else
    time_t t = (time_t)seconds;
    if ((int64_t)t != seconds) {
        return 0;
    }
    struct tm parts;
    if (localtime_r(&t, &parts) == NULL || parts.tm_zone == NULL) {
        return 0;
    }
    uint32_t n = 0;
    while (parts.tm_zone[n] != '\0') {
        unsigned char c = (unsigned char)parts.tm_zone[n];
        if (n == room || c < 0x21u || c > 0x7eu) {
            return 0; /* too long, or not printable ASCII: not a name lib/std shows */
        }
        out[n] = c;
        n++;
    }
    return n;
#endif
}

/* ---- UDP (ADR 0050): binding with the options, and one nonblocking send or receive for code that runs its own wait
 * loop (the interpreter). The operations of tasks are ceesafe_rt_async.c's. ---- */

bool ceesafe_endpoint_from_sockaddr(const void *address, ceesafe_endpoint *out) {
    return cee_endpoint_from((const cee_sockaddr *)address, out);
}

uint32_t ceesafe_endpoint_sockaddr_for(const ceesafe_endpoint *e, uint32_t socket_family, void *out, uint32_t room) {
    if (e->family == 4u && socket_family == 6u) {
        ceesafe_endpoint mapped = *e; /* ::ffff:a.b.c.d */
        mapped.family = 6u;
        mapped.scope = 0u;
        ceesafe_mem_set(mapped.bytes, 0, sizeof mapped.bytes);
        mapped.bytes[10] = 0xffu;
        mapped.bytes[11] = 0xffu;
        memcpy(mapped.bytes + 12, e->bytes, 4);
        return ceesafe_endpoint_sockaddr(&mapped, out, room);
    }
    return ceesafe_endpoint_sockaddr(e, out, room);
}

#if defined(CEE_COSMOOS) || defined(COSMO_AF_INET)
/* CosmoOS (ADR 0371): its datagram sockets through its libc's sendto and recvfrom. It has no datagram socket options, so
   a buffer's size, a shared port, the local address and ECN are EOPNOTSUPP; an IPv6 socket never carries IPv4. */
int64_t ceesafe_async_udp_bind(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope, uint32_t flags,
                               uint32_t send_buffer, uint32_t receive_buffer) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) return -(int64_t)EINVAL;
    cee_sockaddr a;
    uint32_t length = ceesafe_endpoint_sockaddr(&e, &a, (uint32_t)sizeof a);
    if (length == 0) return -(int64_t)EAFNOSUPPORT;
    if ((flags & (CEE_UDP_REUSE_PORT | CEE_UDP_RECEIVE_LOCAL | CEE_UDP_RECEIVE_ECN)) != 0u || send_buffer > 0u ||
        receive_buffer > 0u) {
        return -(int64_t)EOPNOTSUPP;
    }
    int s = socket(e.family == 6u ? AF_INET6 : AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -(int64_t)errno;
    if (!cee_nonblocking(s) || bind(s, &a.sa, (socklen_t)length) != 0) {
        int failure = errno;
        (void)ceesafe_fd_close(s);
        return -(int64_t)failure;
    }
    return (int64_t)s;
}

int64_t ceesafe_async_udp_send(int32_t fd, const uint8_t *data, uint64_t length, uint32_t socket_family, uint32_t family,
                               const uint8_t *bytes, uint16_t port, uint32_t scope) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) return -(int64_t)EINVAL;
    cee_sockaddr a;
    uint32_t to = ceesafe_endpoint_sockaddr_for(&e, socket_family, &a, (uint32_t)sizeof a);
    if (to == 0) return -(int64_t)EAFNOSUPPORT;
    if (length > 65535u) return -(int64_t)EINVAL;
    ssize_t n = sendto(fd, data, (size_t)length, 0, &a.sa, (socklen_t)to);
    if (n < 0) return errno == EAGAIN ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)errno;
    return (int64_t)n;
}

/* The kernel does not say that a datagram was longer than the buffer: the rest is lost without the flag. */
int64_t ceesafe_async_udp_recv(int32_t fd, uint8_t *buffer, uint64_t length, uint8_t *bytes, uint32_t *scope,
                               uint32_t *info) {
    cee_sockaddr a;
    ceesafe_mem_set(&a, 0, sizeof a);
    socklen_t from = (socklen_t)sizeof a;
    uint64_t room = length > 65536u ? 65536u : length;
    ssize_t n = recvfrom(fd, buffer, (size_t)room, 0, &a.sa, &from);
    if (n < 0) return errno == EAGAIN ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)errno;
    ceesafe_endpoint e;
    if (!cee_endpoint_from(&a, &e)) return -(int64_t)EAFNOSUPPORT;
    for (int k = 0; k < 16; k++) bytes[k] = e.bytes[k];
    *scope = e.scope;
    *info = (e.family << 24) | (uint32_t)e.port;
    return (int64_t)n;
}

int64_t ceesafe_async_ping_open(uint32_t family) {
    (void)family;
    return -(int64_t)EOPNOTSUPP; /* no ICMP sockets in CosmoOS userland (ADR 0301) */
}
#else
#if defined(_WIN32)
typedef SOCKET cee_udp_socket;
#define CEE_UDP_INVALID INVALID_SOCKET
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
static int cee_udp_error(void) { return cee_wsa_errno(WSAGetLastError()); }
static void cee_udp_close(SOCKET s) { (void)closesocket(s); }
#else
typedef int cee_udp_socket;
#define CEE_UDP_INVALID (-1)
static int cee_udp_error(void) { return errno; }
static void cee_udp_close(int s) { (void)ceesafe_fd_close(s); }
#endif

static int cee_udp_flag(cee_udp_socket s, int level, int name, int value) {
    return setsockopt(s, level, name, (const char *)&value, (int)sizeof value) != 0 ? cee_udp_error() : 0;
}

/* The local address of each datagram (IP_PKTINFO and its kin). On an IPv6 socket the IPv4 option is best effort: it
   covers the IPv4-mapped traffic of a dual-stack socket where the system takes it. */
static int cee_udp_receive_local(cee_udp_socket s, bool v6) {
    int failure = 0;
    if (v6) {
#if defined(IPV6_RECVPKTINFO)
        failure = cee_udp_flag(s, IPPROTO_IPV6, IPV6_RECVPKTINFO, 1);
#elif defined(IPV6_PKTINFO)
        failure = cee_udp_flag(s, IPPROTO_IPV6, IPV6_PKTINFO, 1); /* Windows */
#else
        failure = EOPNOTSUPP;
#endif
    }
#if defined(IP_RECVPKTINFO)
    int v4 = cee_udp_flag(s, IPPROTO_IP, IP_RECVPKTINFO, 1); /* macOS */
#elif defined(IP_PKTINFO)
    int v4 = cee_udp_flag(s, IPPROTO_IP, IP_PKTINFO, 1);
#elif defined(IP_RECVDSTADDR)
    int v4 = cee_udp_flag(s, IPPROTO_IP, IP_RECVDSTADDR, 1);
#else
    int v4 = EOPNOTSUPP;
#endif
    return v6 ? failure : v4;
}

/* The ECN bits of each datagram: the traffic class's or the type of service's low two bits. */
static int cee_udp_receive_ecn(cee_udp_socket s, bool v6) {
    int failure = 0;
#if defined(_WIN32)
#if defined(IP_RECVECN) && defined(IPV6_RECVECN)
    if (v6) failure = cee_udp_flag(s, IPPROTO_IPV6, IPV6_RECVECN, 1);
    int v4 = cee_udp_flag(s, IPPROTO_IP, IP_RECVECN, 1);
#else
    (void)s; /* a Windows SDK without the ECN options (MinGW's): nothing to set */
    if (v6) failure = EOPNOTSUPP;
    int v4 = EOPNOTSUPP;
#endif
#else
#if defined(IPV6_RECVTCLASS)
    if (v6) failure = cee_udp_flag(s, IPPROTO_IPV6, IPV6_RECVTCLASS, 1);
#else
    if (v6) failure = EOPNOTSUPP;
#endif
#if defined(IP_RECVTOS)
    int v4 = cee_udp_flag(s, IPPROTO_IP, IP_RECVTOS, 1);
#else
    int v4 = EOPNOTSUPP;
#endif
#endif
    return v6 ? failure : v4;
}

int64_t ceesafe_async_udp_bind(uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope, uint32_t flags,
                               uint32_t send_buffer, uint32_t receive_buffer) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) return -(int64_t)EINVAL;
    cee_sockaddr a;
    uint32_t length = ceesafe_endpoint_sockaddr(&e, &a, (uint32_t)sizeof a);
    if (length == 0) return -(int64_t)EAFNOSUPPORT;
#if defined(_WIN32)
    if ((flags & CEE_UDP_REUSE_PORT) != 0u) return -(int64_t)EOPNOTSUPP;
    if (!cee_wsa_ready()) return -(int64_t)ENOSYS;
#elif !defined(SO_REUSEPORT)
    if ((flags & CEE_UDP_REUSE_PORT) != 0u) return -(int64_t)EOPNOTSUPP;
#endif
    bool v6 = e.family == 6u;
    cee_udp_socket s = socket(v6 ? AF_INET6 : AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == CEE_UDP_INVALID) return -(int64_t)cee_udp_error();
#if !defined(_WIN32)
    cee_cloexec(s);
#endif
    int failure = 0;
#if !defined(_WIN32)
    if ((flags & CEE_UDP_REUSE_ADDRESS) != 0u) failure = cee_udp_flag(s, SOL_SOCKET, SO_REUSEADDR, 1);
#if defined(SO_REUSEPORT)
    if (failure == 0 && (flags & CEE_UDP_REUSE_PORT) != 0u) failure = cee_udp_flag(s, SOL_SOCKET, SO_REUSEPORT, 1);
#endif
#endif
    if (failure == 0 && v6) failure = cee_udp_flag(s, IPPROTO_IPV6, IPV6_V6ONLY, (flags & CEE_UDP_V6_ONLY) != 0u ? 1 : 0);
    if (failure == 0 && send_buffer > 0u) {
        failure = cee_udp_flag(s, SOL_SOCKET, SO_SNDBUF, send_buffer > (uint32_t)INT32_MAX ? INT32_MAX : (int)send_buffer);
    }
    if (failure == 0 && receive_buffer > 0u) {
        int size = receive_buffer > (uint32_t)INT32_MAX ? INT32_MAX : (int)receive_buffer;
        failure = cee_udp_flag(s, SOL_SOCKET, SO_RCVBUF, size);
    }
    if (failure == 0 && (flags & CEE_UDP_RECEIVE_LOCAL) != 0u) failure = cee_udp_receive_local(s, v6);
    if (failure == 0 && (flags & CEE_UDP_RECEIVE_ECN) != 0u) failure = cee_udp_receive_ecn(s, v6);
#if defined(_WIN32)
    if (failure == 0) {
        /* A port unreachable would otherwise fail a later receive with WSAECONNRESET (ADR 0050 §3.1). */
        BOOL report = FALSE;
        DWORD returned = 0;
        (void)WSAIoctl(s, SIO_UDP_CONNRESET, &report, (DWORD)sizeof report, NULL, 0, &returned, NULL, NULL);
    }
    u_long on = 1;
    if (failure == 0 && ioctlsocket(s, (long)FIONBIO, &on) != 0) failure = cee_udp_error();
    if (failure == 0 && bind(s, &a.sa, (int)length) != 0) failure = cee_udp_error();
#else
    if (failure == 0 && !cee_nonblocking(s)) failure = errno;
    if (failure == 0 && bind(s, &a.sa, (socklen_t)length) != 0) failure = errno;
#endif
    if (failure != 0) {
        cee_udp_close(s);
        return -(int64_t)failure;
    }
#if defined(_WIN32)
    int32_t id = cee_socket_add(s);
    return id < 0 ? -(int64_t)ENOMEM : (int64_t)id;
#else
    return (int64_t)s;
#endif
}

int64_t ceesafe_async_udp_send(int32_t fd, const uint8_t *data, uint64_t length, uint32_t socket_family, uint32_t family,
                               const uint8_t *bytes, uint16_t port, uint32_t scope) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) return -(int64_t)EINVAL;
    cee_sockaddr a;
    uint32_t to = ceesafe_endpoint_sockaddr_for(&e, socket_family, &a, (uint32_t)sizeof a);
    if (to == 0) return -(int64_t)EAFNOSUPPORT;
    if (length > 65535u) return -(int64_t)EINVAL;
#if defined(_WIN32)
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return -(int64_t)EBADF;
    int n = sendto(s, (const char *)data, (int)length, 0, &a.sa, (int)to);
    if (n == SOCKET_ERROR) {
        int failed = WSAGetLastError();
        return failed == WSAEWOULDBLOCK ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)cee_wsa_errno(failed);
    }
    return (int64_t)n;
#else
    ssize_t n;
    do {
        n = sendto(fd, data, (size_t)length, 0, &a.sa, (socklen_t)to);
    } while (n < 0 && errno == EINTR);
    if (n < 0) return errno == EAGAIN || errno == EWOULDBLOCK ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)errno;
    return (int64_t)n;
#endif
}

/* ICMP echo for tasks (ADR 0301): the unprivileged ICMP datagram socket of macOS and Linux. */
int64_t ceesafe_async_ping_open(uint32_t family) {
    if (family != 4u && family != 6u) return -(int64_t)EINVAL;
#if defined(_WIN32) || !(defined(__APPLE__) || defined(__linux__))
    return -(int64_t)EOPNOTSUPP; /* Windows: IcmpSendEcho2, a later step (ADR 0301 §2.2); the BSDs: raw sockets only */
#else
    int s = socket(family == 6u ? AF_INET6 : AF_INET, SOCK_DGRAM, family == 6u ? IPPROTO_ICMPV6 : IPPROTO_ICMP);
    if (s < 0) {
        int failure = errno;
        if (failure == EPROTONOSUPPORT || failure == ESOCKTNOSUPPORT || failure == EPROTOTYPE) failure = EOPNOTSUPP;
        return -(int64_t)failure;
    }
    cee_cloexec(s);
    if (!cee_nonblocking(s)) {
        int failure = errno;
        cee_udp_close(s);
        return -(int64_t)failure;
    }
    return (int64_t)s;
#endif
}

int64_t ceesafe_async_udp_recv(int32_t fd, uint8_t *buffer, uint64_t length, uint8_t *bytes, uint32_t *scope,
                               uint32_t *info) {
    cee_sockaddr a;
    ceesafe_mem_set(&a, 0, sizeof a);
    uint64_t room = length > 65536u ? 65536u : length; /* a datagram is at most 65507 bytes */
    bool truncated = false;
#if defined(_WIN32)
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) return -(int64_t)EBADF;
    int from = (int)sizeof a;
    int n = recvfrom(s, (char *)buffer, (int)room, 0, &a.sa, &from);
    if (n == SOCKET_ERROR) {
        int failed = WSAGetLastError();
        if (failed != WSAEMSGSIZE) {
            return failed == WSAEWOULDBLOCK ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)cee_wsa_errno(failed);
        }
        truncated = true; /* the buffer is full, the rest is gone */
        n = (int)room;
    }
#else
    struct iovec part;
    part.iov_base = buffer;
    part.iov_len = (size_t)room;
    struct msghdr m;
    ceesafe_mem_set(&m, 0, sizeof m);
    m.msg_name = &a;
    m.msg_namelen = (socklen_t)sizeof a;
    m.msg_iov = &part;
    m.msg_iovlen = 1;
    ssize_t n;
    do {
        n = recvmsg(fd, &m, 0);
    } while (n < 0 && errno == EINTR);
    if (n < 0) return errno == EAGAIN || errno == EWOULDBLOCK ? CEE_ASYNC_WOULD_BLOCK : -(int64_t)errno;
    truncated = (m.msg_flags & MSG_TRUNC) != 0;
#endif
    ceesafe_endpoint e;
    if (!cee_endpoint_from(&a, &e)) return -(int64_t)EAFNOSUPPORT;
    for (int k = 0; k < 16; k++) bytes[k] = e.bytes[k];
    *scope = e.scope;
    *info = (e.family << 24) | (truncated ? 1u << 16 : 0u) | (uint32_t)e.port;
    return (int64_t)n;
}
#endif

/* ---- A read at an offset, the file's position untouched (ADR 0051's copy where sendfile cannot). ---- */
int64_t ceesafe_file_read_at(const void *file, uint8_t *buffer, uint64_t length, uint64_t offset) {
    int32_t fd = *(const int32_t *)file;
    uint64_t count = length > ((uint64_t)1 << 30) ? ((uint64_t)1 << 30) : length;
#if defined(_WIN32)
    HANDLE base = (HANDLE)(intptr_t)_get_osfhandle(fd);
    if (base == INVALID_HANDLE_VALUE) {
        return -(int64_t)EBADF;
    }
    /* A ReadFile at an offset still moves a synchronous handle's file pointer: read through a handle of its own. */
    HANDLE h = ReOpenFile(base, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0);
    if (h == INVALID_HANDLE_VALUE) {
        return -(int64_t)EIO;
    }
    OVERLAPPED at;
    ceesafe_mem_set(&at, 0, sizeof at);
    at.Offset = (DWORD)(offset & 0xFFFFFFFFu);
    at.OffsetHigh = (DWORD)(offset >> 32);
    DWORD got = 0;
    BOOL ok = ReadFile(h, buffer, (DWORD)count, &got, &at);
    DWORD error = ok ? 0 : GetLastError();
    (void)CloseHandle(h);
    if (!ok) {
        return error == ERROR_HANDLE_EOF ? 0 : -(int64_t)EIO;
    }
    return (int64_t)got;
#elif defined(CEE_COSMOOS)
    (void)fd; (void)buffer; (void)count; (void)offset;
    return -(int64_t)EOPNOTSUPP;
#else
    ssize_t n;
    do {
        n = pread(fd, buffer, (size_t)count, (off_t)offset);
    } while (n < 0 && errno == EINTR);
    return n < 0 ? -(int64_t)errno : (int64_t)n;
#endif
}

/* ---- Virtio sockets (ADR 0292): AF_VSOCK stream sockets for tasks, between a virtual machine and its host. Linux
   only; elsewhere every call fails with EAFNOSUPPORT (IoError.Unsupported). Accept, read, write, shutdown, close and
   the connection check are TCP's own calls on the descriptor, which never look at its family. ---- */
#if defined(__linux__) && !defined(CEE_COSMOOS) && !defined(COSMO_AF_INET)
#if (defined(__has_include) && !__has_include(<linux/vm_sockets.h>)) || defined(CEE_NO_VM_SOCKETS_HEADER)
/* A C library installed without the kernel's headers beside it (musl in a sysroot of its own) has no
   <linux/vm_sockets.h>. The address is then declared here as the kernel's ABI fixes it (include/uapi/linux/
   vm_sockets.h): the family, two reserved bytes, the port, the CID, and zeros up to struct sockaddr's size.
   CEE_NO_VM_SOCKETS_HEADER takes this way where the header is there, for the tests. */
struct sockaddr_vm {
    sa_family_t svm_family;
    unsigned short svm_reserved1;
    unsigned int svm_port;
    unsigned int svm_cid;
    unsigned char svm_zero[sizeof(struct sockaddr) - sizeof(sa_family_t) - sizeof(unsigned short) -
                           2 * sizeof(unsigned int)];
};
_Static_assert(sizeof(struct sockaddr_vm) == sizeof(struct sockaddr), "sockaddr_vm is the kernel's 16 bytes");
#ifndef AF_VSOCK
#define AF_VSOCK 40
#endif
#else
#include <linux/vm_sockets.h>
#endif

/* A failure's negated errno; a machine with no vsock transport (no virtio socket device: ENODEV) reads as
   unsupported, not as an unknown error. */
static int64_t cee_vsock_failure(int error) { return -(int64_t)(error == ENODEV ? EAFNOSUPPORT : error); }

static void cee_vsock_address(struct sockaddr_vm *a, uint32_t cid, uint32_t port) {
    memset(a, 0, sizeof *a);
    a->svm_family = AF_VSOCK;
    a->svm_cid = cid;
    a->svm_port = port;
}

/* A non-blocking, close-on-exec AF_VSOCK stream socket bound to (cid, port) and listening (`backlog`, 0: SOMAXCONN):
   the descriptor, or a negated errno. */
int64_t ceesafe_async_vsock_listen(uint32_t cid, uint32_t port, uint32_t backlog) {
    int fd = socket(AF_VSOCK, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) return cee_vsock_failure(errno);
    struct sockaddr_vm a;
    cee_vsock_address(&a, cid, port);
    int depth = backlog == 0u || backlog > (uint32_t)SOMAXCONN ? SOMAXCONN : (int)backlog;
    if (bind(fd, (struct sockaddr *)&a, (socklen_t)sizeof a) < 0 || listen(fd, depth) < 0) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        return cee_vsock_failure(failed);
    }
    return fd;
}

/* A non-blocking, close-on-exec AF_VSOCK stream socket with its connection to (cid, port) started: the descriptor,
   connected once it is writable and ceesafe_async_tcp_connected is 0; or a negated errno. */
int64_t ceesafe_async_vsock_connect(uint32_t cid, uint32_t port) {
    int fd = socket(AF_VSOCK, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) return cee_vsock_failure(errno);
    struct sockaddr_vm a;
    cee_vsock_address(&a, cid, port);
    if (connect(fd, (struct sockaddr *)&a, (socklen_t)sizeof a) < 0 && errno != EINPROGRESS && errno != EINTR) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        return cee_vsock_failure(failed);
    }
    return fd;
}

/* A vsock socket's own (peer 0) or its peer's (peer 1) CID and port, written to `cid` and `port`: 0, or a negated
   errno (EAFNOSUPPORT if the descriptor is not a vsock socket). */
int64_t ceesafe_async_vsock_name(int32_t fd, uint32_t peer, uint32_t *cid, uint32_t *port) {
    struct sockaddr_vm a;
    socklen_t length = (socklen_t)sizeof a;
    memset(&a, 0, sizeof a);
    int r = peer != 0u ? getpeername(fd, (struct sockaddr *)&a, &length)
                       : getsockname(fd, (struct sockaddr *)&a, &length);
    if (r < 0) return -(int64_t)errno;
    if (a.svm_family != AF_VSOCK) return -(int64_t)EAFNOSUPPORT;
    *cid = a.svm_cid;
    *port = a.svm_port;
    return 0;
}
#else
int64_t ceesafe_async_vsock_listen(uint32_t cid, uint32_t port, uint32_t backlog) {
    (void)cid;
    (void)port;
    (void)backlog;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_vsock_connect(uint32_t cid, uint32_t port) {
    (void)cid;
    (void)port;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_vsock_name(int32_t fd, uint32_t peer, uint32_t *cid, uint32_t *port) {
    (void)fd;
    (void)peer;
    (void)cid;
    (void)port;
    return -(int64_t)EAFNOSUPPORT;
}
#endif

/* ---- Unix domain sockets (ADR 0298): AF_UNIX stream sockets for tasks, named by a path. POSIX, and CosmoOS
   for the stream sockets (ADR 0432: the datagram sockets are EAFNOSUPPORT there); on Windows
   every call fails with EAFNOSUPPORT (IoError.Unsupported) for now (ADR 0298 §6). Accept, read, write,
   shutdown, close and the connection check are TCP's own calls on the descriptor, which never look at its family. ---- */
#if !defined(_WIN32)
#include <sys/un.h>

/* `path` (`length` bytes, no terminator) as a sockaddr_un, its size in `size`: 0, or EINVAL for an empty path, one
   with a zero byte, or one too long for sun_path with its terminator. */
static int cee_unix_address(struct sockaddr_un *a, const uint8_t *path, uint64_t length, socklen_t *size) {
    memset(a, 0, sizeof *a);
    if (length == 0u || length >= (uint64_t)sizeof a->sun_path || memchr(path, 0, (size_t)length) != NULL) {
        return EINVAL;
    }
    a->sun_family = AF_UNIX;
    memcpy(a->sun_path, path, (size_t)length);
    *size = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + (size_t)length + 1u);
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__DragonFly__)
    a->sun_len = (unsigned char)*size;
#endif
    return 0;
}

/* A new AF_UNIX stream socket, non-blocking and close-on-exec, which never raises SIGPIPE where the system offers
   SO_NOSIGPIPE (sends use MSG_NOSIGNAL elsewhere): the descriptor, or -1 with errno set. */
static int cee_unix_socket(void) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
#if defined(CEE_COSMOOS) /* no fcntl; a child has only the handles it is given; no SIGPIPE is raised */
    if (!cee_nonblocking(fd)) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        errno = failed;
        return -1;
    }
    return fd;
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) != 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) != 0) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        errno = failed;
        return -1;
    }
#ifdef SO_NOSIGPIPE
    int one = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    return fd;
#endif
}

/* A socket bound to `path` and listening (`backlog`, 0: SOMAXCONN): the descriptor, or a negated errno (EADDRINUSE
   when the path exists, a stale socket file among others). */
int64_t ceesafe_async_unix_listen(const uint8_t *path, uint64_t length, uint32_t backlog) {
    struct sockaddr_un a;
    socklen_t size = 0;
    int bad = cee_unix_address(&a, path, length, &size);
    if (bad != 0) return -(int64_t)bad;
    int fd = cee_unix_socket();
    if (fd < 0) return -(int64_t)errno;
    int depth = backlog == 0u || backlog > (uint32_t)SOMAXCONN ? SOMAXCONN : (int)backlog;
    if (bind(fd, (struct sockaddr *)&a, size) < 0) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        return -(int64_t)failed;
    }
    if (listen(fd, depth) < 0) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        (void)unlink(a.sun_path); /* the file bind made */
        return -(int64_t)failed;
    }
    return fd;
}

/* A socket with its connection to `path` started: the descriptor, connected once it is writable and
   ceesafe_async_tcp_connected is 0; or a negated errno (ECONNREFUSED when nothing listens, ENOENT when there is no
   such file). */
int64_t ceesafe_async_unix_connect(const uint8_t *path, uint64_t length) {
    struct sockaddr_un a;
    socklen_t size = 0;
    int bad = cee_unix_address(&a, path, length, &size);
    if (bad != 0) return -(int64_t)bad;
    int fd = cee_unix_socket();
    if (fd < 0) return -(int64_t)errno;
    if (connect(fd, (struct sockaddr *)&a, size) < 0 && errno != EINPROGRESS && errno != EINTR && errno != EAGAIN) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        return -(int64_t)failed;
    }
    return fd;
}

/* The effective user id of the process at the other end of `fd`, when it connected: 0 with `*user` written, or a
   negated errno. */
int64_t ceesafe_async_unix_peer_user(int32_t fd, uint32_t *user) {
#if defined(__linux__) || defined(CEE_COSMOOS) /* CosmoOS has Linux's SO_PEERCRED and ucred */
    struct ucred c;
    socklen_t size = (socklen_t)sizeof c;
    if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &c, &size) < 0) return -(int64_t)errno;
    *user = (uint32_t)c.uid;
    return 0;
#else
    uid_t u = 0;
    gid_t g = 0;
    if (getpeereid(fd, &u, &g) < 0) return -(int64_t)errno;
    *user = (uint32_t)u;
    return 0;
#endif
}

/* Removes the file at `path` (a listener's, at its drop): 0, also when it is already gone; or a negated errno. */
int64_t ceesafe_async_unix_unlink(const uint8_t *path, uint64_t length) {
    struct sockaddr_un a;
    socklen_t size = 0;
    int bad = cee_unix_address(&a, path, length, &size);
    if (bad != 0) return -(int64_t)bad;
    if (unlink(a.sun_path) < 0 && errno != ENOENT) return -(int64_t)errno;
    return 0;
}

#if !defined(CEE_COSMOOS)
/* ---- Unix datagram sockets (ADR 0347): AF_UNIX SOCK_DGRAM, a datagram sent whole or not at all. Sending on a
   connected one is ceesafe_async_send's call; these make, connect, send to a path and receive. ---- */

/* A new AF_UNIX datagram socket, non-blocking and close-on-exec, bound to `path` when `length` > 0: the descriptor, or
   a negated errno (EADDRINUSE when the path exists). */
int64_t ceesafe_async_unix_datagram(const uint8_t *path, uint64_t length) {
    struct sockaddr_un a;
    socklen_t size = 0;
    if (length > 0u) {
        int bad = cee_unix_address(&a, path, length, &size);
        if (bad != 0) return -(int64_t)bad;
    }
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd < 0) return -(int64_t)errno;
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) != 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) != 0 ||
        (length > 0u && bind(fd, (struct sockaddr *)&a, size) < 0)) {
        int failed = errno;
        (void)ceesafe_fd_close(fd);
        return -(int64_t)failed;
    }
    return fd;
}

/* Connects the datagram socket `fd` to `path`, at once (a datagram connect does not wait): 0, or a negated errno
   (ENOENT with no file, ECONNREFUSED with nothing bound to it, EPROTOTYPE when it is a stream socket's). */
int64_t ceesafe_async_unix_datagram_connect(int32_t fd, const uint8_t *path, uint64_t length) {
    struct sockaddr_un a;
    socklen_t size = 0;
    int bad = cee_unix_address(&a, path, length, &size);
    if (bad != 0) return -(int64_t)bad;
    int r;
    do {
        r = connect(fd, (struct sockaddr *)&a, size);
    } while (r < 0 && errno == EINTR);
    return r < 0 ? -(int64_t)errno : 0;
}

/* One datagram of `bytes` to the socket at `path`: the bytes sent (all of them), CEE_ASYNC_WOULD_BLOCK when the
   receiver's queue is full, or a negated errno (EMSGSIZE for one too long). */
int64_t ceesafe_async_unix_send_to(int32_t fd, const uint8_t *bytes, uint64_t length, const uint8_t *path,
                                   uint64_t path_length) {
    struct sockaddr_un a;
    socklen_t size = 0;
    int bad = cee_unix_address(&a, path, path_length, &size);
    if (bad != 0) return -(int64_t)bad;
    ssize_t n;
    do {
#ifdef MSG_NOSIGNAL
        n = sendto(fd, bytes, (size_t)length, MSG_NOSIGNAL, (struct sockaddr *)&a, size);
#else
        n = sendto(fd, bytes, (size_t)length, 0, (struct sockaddr *)&a, size);
#endif
    } while (n < 0 && errno == EINTR);
    return n < 0 ? cee_async_errno() : (int64_t)n;
}

/* One datagram into `buffer`: its bytes copied, with `*truncated` 1 when it was longer than the buffer (the rest is
   gone); CEE_ASYNC_WOULD_BLOCK when none has arrived; or a negated errno. */
int64_t ceesafe_async_unix_recv(int32_t fd, uint8_t *buffer, uint64_t length, uint32_t *truncated) {
    struct iovec part = { .iov_base = buffer, .iov_len = (size_t)length };
    struct msghdr m;
    memset(&m, 0, sizeof m);
    m.msg_iov = &part;
    m.msg_iovlen = 1;
    ssize_t n;
    do {
        n = recvmsg(fd, &m, 0);
    } while (n < 0 && errno == EINTR);
    if (n < 0) return cee_async_errno();
    *truncated = (m.msg_flags & MSG_TRUNC) != 0 ? 1u : 0u;
    return (int64_t)n;
}
#else
int64_t ceesafe_async_unix_datagram(const uint8_t *path, uint64_t length) {
    (void)path;
    (void)length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_datagram_connect(int32_t fd, const uint8_t *path, uint64_t length) {
    (void)fd;
    (void)path;
    (void)length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_send_to(int32_t fd, const uint8_t *bytes, uint64_t length, const uint8_t *path,
                                   uint64_t path_length) {
    (void)fd;
    (void)bytes;
    (void)length;
    (void)path;
    (void)path_length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_recv(int32_t fd, uint8_t *buffer, uint64_t length, uint32_t *truncated) {
    (void)fd;
    (void)buffer;
    (void)length;
    *truncated = 0u;
    return -(int64_t)EAFNOSUPPORT;
}
#endif
#else
int64_t ceesafe_async_unix_listen(const uint8_t *path, uint64_t length, uint32_t backlog) {
    (void)path;
    (void)length;
    (void)backlog;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_connect(const uint8_t *path, uint64_t length) {
    (void)path;
    (void)length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_peer_user(int32_t fd, uint32_t *user) {
    (void)fd;
    (void)user;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_unlink(const uint8_t *path, uint64_t length) {
    (void)path;
    (void)length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_datagram(const uint8_t *path, uint64_t length) {
    (void)path;
    (void)length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_datagram_connect(int32_t fd, const uint8_t *path, uint64_t length) {
    (void)fd;
    (void)path;
    (void)length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_send_to(int32_t fd, const uint8_t *bytes, uint64_t length, const uint8_t *path,
                                   uint64_t path_length) {
    (void)fd;
    (void)bytes;
    (void)length;
    (void)path;
    (void)path_length;
    return -(int64_t)EAFNOSUPPORT;
}

int64_t ceesafe_async_unix_recv(int32_t fd, uint8_t *buffer, uint64_t length, uint32_t *truncated) {
    (void)fd;
    (void)buffer;
    (void)length;
    *truncated = 0u;
    return -(int64_t)EAFNOSUPPORT;
}
#endif

/* ---- File status, symbolic links, owners, times, open options, directory entries, volumes (ADR 0299) ----------------
 *
 * Every function takes a path as (bytes, length) and returns 0 (or a length) or a negated errno. `links` 1 asks that no
 * symbolic link anywhere in the path be followed (ADR 0299 §2.4): the path's parent is opened refusing links on the way
 * (macOS O_NOFOLLOW_ANY; Linux openat2's RESOLVE_NO_SYMLINKS; FreeBSD, the other POSIX systems and a Linux without
 * openat2 one name at a time with openat(O_NOFOLLOW), cee_fs_walk_dir) and the last name is acted on relative to it without following it
 * (AT_SYMLINK_NOFOLLOW, O_NOFOLLOW); a link on the way is ELOOP (IoError.SymbolicLink), never a silent follow. Windows: every function here is EOPNOTSUPP for now (ADR 0299 §2.6). CosmoOS too (ADR 0330 §2.2):
 * its libc has no openat, so it cannot promise a walk that follows no link, and does not pretend to. */

#if !defined(_WIN32) && !defined(CEE_COSMOOS)

#include <dirent.h>
#include <sys/statvfs.h>
#if defined(__linux__)
#include <sys/syscall.h>
#if defined(__has_include)
#if __has_include(<linux/openat2.h>)
#include <linux/openat2.h>
#if defined(SYS_openat2)
#define CEE_HAVE_OPENAT2 1
#endif
#endif
#endif
#endif

#if defined(__APPLE__) && !defined(O_NOFOLLOW_ANY)
#define O_NOFOLLOW_ANY 0x20000000
#endif

#if !defined(__APPLE__)
/* The folders on the way are only passed through; one whose entries are read is opened again for reading. */
#if defined(O_SEARCH)
#define CEE_FS_WALK_ACCESS O_SEARCH
#elif defined(O_PATH)
#define CEE_FS_WALK_ACCESS O_PATH
#else
#define CEE_FS_WALK_ACCESS O_RDONLY
#endif

/* `name` in `dir` opened with `flags | O_NOFOLLOW`, or -errno, a symbolic link being -ELOOP whatever the system says
   for it (FreeBSD's open says EMLINK, and a link opened for a directory may be ENOTDIR). */
static int cee_fs_walk_open(int dir, const char *name, int flags, mode_t mode) {
    int fd;
    do {
        fd = openat(dir, name, flags | O_NOFOLLOW | O_CLOEXEC, mode);
    } while (fd < 0 && errno == EINTR);
    if (fd >= 0) return fd;
    int error = errno;
    if (error == EMLINK || error == ENOTDIR || error == ELOOP) {
        struct stat st;
        if (fstatat(dir, name, &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISLNK(st.st_mode)) return -ELOOP;
    }
    return -error;
}

/* The directory `path` names, opened to be passed through, or for its entries to be read when `entries`, walked one name at a time from "/" (or the working directory) with O_NOFOLLOW, so that
   no symbolic link anywhere in it is followed: what macOS's O_NOFOLLOW_ANY and Linux's RESOLVE_NO_SYMLINKS do in one
   call, for the systems with neither (FreeBSD, the other BSDs, a Linux built without openat2's header or with a kernel
   before 5.6). */
static int cee_fs_walk_dir(const char *path, int entries) {
    int dir = AT_FDCWD;
    const char *p = path;
    if (*p == '/') {
        int fd;
        do {
            fd = open("/", CEE_FS_WALK_ACCESS | O_DIRECTORY | O_CLOEXEC);
        } while (fd < 0 && errno == EINTR);
        if (fd < 0) return -errno;
        dir = fd;
    }
    for (;;) {
        while (*p == '/') p++;
        if (*p == 0) break;
        const char *end = p;
        while (*end != 0 && *end != '/') end++;
        size_t n = (size_t)(end - p);
        if (n >= 256) {
            if (dir != AT_FDCWD) (void)close(dir);
            return -ENAMETOOLONG;
        }
        char name[256];
        memcpy(name, p, n);
        name[n] = 0;
        p = end;
        if (n == 1 && name[0] == '.') continue;
        int fd = cee_fs_walk_open(dir, name, CEE_FS_WALK_ACCESS | O_DIRECTORY, 0);
        if (dir != AT_FDCWD) (void)close(dir);
        if (fd < 0) return fd;
        dir = fd;
    }
    if (dir == AT_FDCWD || entries) {
        /* "." is the folder reached and never a link. A descriptor opened with O_PATH or O_SEARCH reads no entries. */
        int fd;
        do {
            fd = openat(dir, ".", (entries ? O_RDONLY : CEE_FS_WALK_ACCESS) | O_DIRECTORY | O_CLOEXEC);
        } while (fd < 0 && errno == EINTR);
        int error = errno;
        if (dir != AT_FDCWD) (void)close(dir);
        return fd < 0 ? -error : fd;
    }
    return dir;
}
#endif

#if defined(CEE_HAVE_OPENAT2)
/* openat2 refusing symbolic links anywhere in `path`: a descriptor or -errno, -ENOSYS on a kernel without it. */
static int cee_fs_openat2(const char *path, int flags, mode_t mode) {
    struct open_how how;
    memset(&how, 0, sizeof how);
    how.flags = (unsigned)flags;
    how.mode = mode;
    how.resolve = RESOLVE_NO_SYMLINKS;
    long fd;
    do {
        fd = syscall(SYS_openat2, AT_FDCWD, path, &how, sizeof how);
    } while (fd < 0 && errno == EINTR);
    return fd < 0 ? -errno : (int)fd;
}
#endif

/* A directory opened refusing symbolic links anywhere in `path`, for its entries to be read when `entries`, or -errno. */
static int cee_fs_open_dir_nolinks(const char *path, int entries) {
#if defined(__APPLE__)
    (void)entries;
    int fd;
    do {
        fd = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW_ANY);
    } while (fd < 0 && errno == EINTR);
    return fd < 0 ? -errno : fd;
#else
#if defined(CEE_HAVE_OPENAT2)
    int fd = cee_fs_openat2(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    if (fd != -ENOSYS) return fd;
#endif
    return cee_fs_walk_dir(path, entries);
#endif
}

/* Where a path's last name is: a directory descriptor (AT_FDCWD, or one opened refusing links when `links`) and the
   name in it. `name` is a copy of the last name ("." for "/"). Returns 0 or -errno; `*dir` is to be given to
   cee_fs_close_at. */
static int cee_fs_at(const char *path, int links, int *dir, char name[4096]) {
    *dir = AT_FDCWD;
    if (!links) {
        strcpy(name, path);
        return 0;
    }
    char parent[4096];
    strcpy(parent, path);
    size_t n = strlen(parent);
    while (n > 1 && parent[n - 1] == '/') {
        parent[--n] = 0;
    }
    char *slash = strrchr(parent, '/');
    if (slash == NULL) {
        strcpy(name, parent);
        strcpy(parent, ".");
    } else if (slash == parent) {
        strcpy(name, slash[1] != 0 ? slash + 1 : ".");
        strcpy(parent, "/");
    } else {
        strcpy(name, slash + 1);
        *slash = 0;
    }
    int fd = cee_fs_open_dir_nolinks(parent, 0);
    if (fd < 0) {
        return fd;
    }
    *dir = fd;
    return 0;
}

static void cee_fs_close_at(int dir) {
    if (dir != AT_FDCWD) {
        (void)close(dir);
    }
}

static uint32_t cee_fs_kind(mode_t mode) {
    switch (mode & S_IFMT) {
    case S_IFREG: return 0;
    case S_IFDIR: return 1;
    case S_IFLNK: return 2;
    case S_IFIFO: return 3;
    case S_IFSOCK: return 4;
    case S_IFCHR: return 5;
    case S_IFBLK: return 6;
    default: return 7;
    }
}

static void cee_fs_put64(uint8_t *out, size_t at, uint64_t v) { memcpy(out + at, &v, 8); }
static void cee_fs_put32(uint8_t *out, size_t at, uint32_t v) { memcpy(out + at, &v, 4); }

/* The 136 bytes lib/std's FileStatus is read from (little-endian, as the host's): 0 kind, 4 permissions, 8 size,
   16 allocated, 24 links, 32 user, 36 group, 40 inode, 48 device, 56 special device, 64 block size, 68 1 when the
   birth time is known, then (seconds i64, nanoseconds u32, 4 zero) for access 72, modification 88, change 104,
   birth 120. */
static void cee_fs_fill(const struct stat *st, uint8_t *out) {
    memset(out, 0, 136);
    cee_fs_put32(out, 0, cee_fs_kind(st->st_mode));
    cee_fs_put32(out, 4, (uint32_t)(st->st_mode & 07777));
    cee_fs_put64(out, 8, (uint64_t)st->st_size);
    cee_fs_put64(out, 16, (uint64_t)st->st_blocks * 512u);
    cee_fs_put64(out, 24, (uint64_t)st->st_nlink);
    cee_fs_put32(out, 32, (uint32_t)st->st_uid);
    cee_fs_put32(out, 36, (uint32_t)st->st_gid);
    cee_fs_put64(out, 40, (uint64_t)st->st_ino);
    cee_fs_put64(out, 48, (uint64_t)st->st_dev);
    cee_fs_put64(out, 56, (uint64_t)st->st_rdev);
    cee_fs_put32(out, 64, (uint32_t)st->st_blksize);
#if defined(__APPLE__)
    struct timespec a = st->st_atimespec, m = st->st_mtimespec, c = st->st_ctimespec, b = st->st_birthtimespec;
    cee_fs_put32(out, 68, 1u);
#else
    struct timespec a = st->st_atim, m = st->st_mtim, c = st->st_ctim, b = {0, 0};
#endif
    cee_fs_put64(out, 72, (uint64_t)(int64_t)a.tv_sec);
    cee_fs_put32(out, 80, (uint32_t)a.tv_nsec);
    cee_fs_put64(out, 88, (uint64_t)(int64_t)m.tv_sec);
    cee_fs_put32(out, 96, (uint32_t)m.tv_nsec);
    cee_fs_put64(out, 104, (uint64_t)(int64_t)c.tv_sec);
    cee_fs_put32(out, 112, (uint32_t)c.tv_nsec);
    cee_fs_put64(out, 120, (uint64_t)(int64_t)b.tv_sec);
    cee_fs_put32(out, 128, (uint32_t)b.tv_nsec);
}

int64_t ceesafe_host_fs_status(uint8_t const *path, uint64_t length, uint32_t follow, uint32_t links, uint8_t *out) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    if (links && follow) return -(int64_t)EINVAL; /* refusing links and following the last: no such request */
    int dir;
    char last[4096];
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    struct stat st;
    r = fstatat(dir, last, &st, follow ? 0 : AT_SYMLINK_NOFOLLOW);
    int error = errno;
    cee_fs_close_at(dir);
    if (r != 0) return -(int64_t)error;
    cee_fs_fill(&st, out);
    return 0;
}

int64_t ceesafe_host_file_status(void const *file, uint8_t *out) {
    struct stat st;
    if (fstat(*(const int32_t *)file, &st) != 0) return -(int64_t)errno;
    cee_fs_fill(&st, out);
    return 0;
}

int64_t ceesafe_host_fs_symlink(uint8_t const *target, uint64_t targetLength, uint8_t const *path, uint64_t length,
                                uint32_t links) {
    char to[4096], name[4096], last[4096];
    if (!ceesafe_c_path(ceesafe_host_text(target, targetLength), to)) return -(int64_t)EINVAL;
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    int dir;
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    r = symlinkat(to, dir, last);
    int error = errno;
    cee_fs_close_at(dir);
    return r == 0 ? 0 : -(int64_t)error;
}

/* The link's target into `into` (its bytes as stored); the length it has, which may exceed `capacity`. */
int64_t ceesafe_host_fs_readlink(uint8_t const *path, uint64_t length, uint32_t links, uint8_t *into, uint64_t capacity) {
    char name[4096], last[4096], target[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    int dir;
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    ssize_t n = readlinkat(dir, last, target, sizeof target);
    int error = errno;
    cee_fs_close_at(dir);
    if (n < 0) return -(int64_t)error;
    if ((uint64_t)n <= capacity) memcpy(into, target, (size_t)n);
    return (int64_t)n;
}

int64_t ceesafe_host_fs_chown(uint8_t const *path, uint64_t length, int64_t user, int64_t group, uint32_t follow,
                              uint32_t links) {
    char name[4096], last[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    if (links && follow) return -(int64_t)EINVAL;
    int dir;
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    r = fchownat(dir, last, user < 0 ? (uid_t)-1 : (uid_t)user, group < 0 ? (gid_t)-1 : (gid_t)group,
                 follow ? 0 : AT_SYMLINK_NOFOLLOW);
    int error = errno;
    cee_fs_close_at(dir);
    return r == 0 ? 0 : -(int64_t)error;
}

/* `how`: 0 keep (UTIME_OMIT), 1 now (UTIME_NOW), 2 the time given. */
static struct timespec cee_fs_time(uint32_t how, int64_t seconds, uint32_t nanoseconds) {
    struct timespec t;
    t.tv_sec = (time_t)seconds;
    t.tv_nsec = how == 0 ? UTIME_OMIT : how == 1 ? UTIME_NOW : (long)nanoseconds;
    return t;
}

int64_t ceesafe_host_fs_utimes(uint8_t const *path, uint64_t length, uint32_t accessedHow, int64_t accessedSeconds,
                               uint32_t accessedNanoseconds, uint32_t modifiedHow, int64_t modifiedSeconds,
                               uint32_t modifiedNanoseconds, uint32_t follow, uint32_t links) {
    char name[4096], last[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    if (links && follow) return -(int64_t)EINVAL;
    struct timespec times[2] = {cee_fs_time(accessedHow, accessedSeconds, accessedNanoseconds),
                                cee_fs_time(modifiedHow, modifiedSeconds, modifiedNanoseconds)};
    int dir;
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    r = utimensat(dir, last, times, follow ? 0 : AT_SYMLINK_NOFOLLOW);
    int error = errno;
    cee_fs_close_at(dir);
    return r == 0 ? 0 : -(int64_t)error;
}

int64_t ceesafe_host_file_utimes(void const *file, uint32_t accessedHow, int64_t accessedSeconds,
                                 uint32_t accessedNanoseconds, uint32_t modifiedHow, int64_t modifiedSeconds,
                                 uint32_t modifiedNanoseconds) {
    struct timespec times[2] = {cee_fs_time(accessedHow, accessedSeconds, accessedNanoseconds),
                                cee_fs_time(modifiedHow, modifiedSeconds, modifiedNanoseconds)};
    return futimens(*(const int32_t *)file, times) == 0 ? 0 : -(int64_t)errno;
}

int64_t ceesafe_host_fs_chmod(uint8_t const *path, uint64_t length, uint32_t mode, uint32_t follow, uint32_t links) {
    char name[4096], last[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    if (links && follow) return -(int64_t)EINVAL;
    int dir;
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    r = fchmodat(dir, last, (mode_t)(mode & 07777), follow ? 0 : AT_SYMLINK_NOFOLLOW);
    int error = errno;
    cee_fs_close_at(dir);
#if defined(__linux__)
    if (r != 0 && !follow && error == ENOTSUP) error = EOPNOTSUPP; /* Linux changes no link's own mode */
#endif
    return r == 0 ? 0 : -(int64_t)error;
}

/* `directory` 1: rmdir. */
int64_t ceesafe_host_fs_unlink(uint8_t const *path, uint64_t length, uint32_t directory, uint32_t links) {
    char name[4096], last[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    int dir;
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    r = unlinkat(dir, last, directory ? AT_REMOVEDIR : 0);
    int error = errno;
    cee_fs_close_at(dir);
    return r == 0 ? 0 : -(int64_t)error;
}

int64_t ceesafe_host_fs_mkdir(uint8_t const *path, uint64_t length, uint32_t mode, uint32_t links) {
    char name[4096], last[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    int dir;
    int r = cee_fs_at(name, (int)links, &dir, last);
    if (r < 0) return r;
    r = mkdirat(dir, last, (mode_t)(mode & 07777));
    int error = errno;
    cee_fs_close_at(dir);
    return r == 0 ? 0 : -(int64_t)error;
}

int64_t ceesafe_host_fs_rename(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength,
                               uint32_t links) {
    char a[4096], b[4096], lastA[4096], lastB[4096];
    if (!ceesafe_c_path(ceesafe_host_text(from, fromLength), a)) return -(int64_t)EINVAL;
    if (!ceesafe_c_path(ceesafe_host_text(to, toLength), b)) return -(int64_t)EINVAL;
    int dirA, dirB;
    int r = cee_fs_at(a, (int)links, &dirA, lastA);
    if (r < 0) return r;
    r = cee_fs_at(b, (int)links, &dirB, lastB);
    if (r < 0) {
        cee_fs_close_at(dirA);
        return r;
    }
    r = renameat(dirA, lastA, dirB, lastB);
    int error = errno;
    cee_fs_close_at(dirA);
    cee_fs_close_at(dirB);
    return r == 0 ? 0 : -(int64_t)error;
}

int64_t ceesafe_host_fs_link(uint8_t const *existing, uint64_t existingLength, uint8_t const *made, uint64_t madeLength,
                             uint32_t links) {
    char a[4096], b[4096], lastA[4096], lastB[4096];
    if (!ceesafe_c_path(ceesafe_host_text(existing, existingLength), a)) return -(int64_t)EINVAL;
    if (!ceesafe_c_path(ceesafe_host_text(made, madeLength), b)) return -(int64_t)EINVAL;
    int dirA, dirB;
    int r = cee_fs_at(a, (int)links, &dirA, lastA);
    if (r < 0) return r;
    r = cee_fs_at(b, (int)links, &dirB, lastB);
    if (r < 0) {
        cee_fs_close_at(dirA);
        return r;
    }
    r = linkat(dirA, lastA, dirB, lastB, 0); /* 0: a link named `existing` is linked itself, not its target */
    int error = errno;
    cee_fs_close_at(dirA);
    cee_fs_close_at(dirB);
    return r == 0 ? 0 : -(int64_t)error;
}

/* A directory's entries into `into`, each: inode (8 bytes), kind (1: cee_fs_kind's, 7 when the system does not say),
   the name's length (2), the name; "." and ".." left out. The length they need, which may exceed `capacity`. */
int64_t ceesafe_host_fs_entries(uint8_t const *path, uint64_t length, uint32_t links, uint8_t *into, uint64_t capacity) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    int fd;
    if (links) {
        fd = cee_fs_open_dir_nolinks(name, 1);
        if (fd < 0) return fd;
    } else {
        do {
            fd = open(name, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        } while (fd < 0 && errno == EINTR);
        if (fd < 0) return -(int64_t)errno;
    }
    DIR *d = fdopendir(fd);
    if (d == NULL) {
        int error = errno;
        (void)close(fd);
        return -(int64_t)error;
    }
    uint64_t needed = 0;
    for (;;) {
        errno = 0;
        struct dirent *e = readdir(d);
        if (e == NULL) {
            if (errno != 0) {
                int error = errno;
                (void)closedir(d);
                return -(int64_t)error;
            }
            break;
        }
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        size_t n = strlen(e->d_name);
        uint8_t kind = 7;
#ifdef DT_REG
        switch (e->d_type) {
        case DT_REG: kind = 0; break;
        case DT_DIR: kind = 1; break;
        case DT_LNK: kind = 2; break;
        case DT_FIFO: kind = 3; break;
        case DT_SOCK: kind = 4; break;
        case DT_CHR: kind = 5; break;
        case DT_BLK: kind = 6; break;
        default: kind = 7; break;
        }
#endif
        if (needed + 11 + n <= capacity) {
            uint64_t inode = (uint64_t)e->d_ino;
            uint16_t nameLength = (uint16_t)n;
            memcpy(into + needed, &inode, 8);
            into[needed + 8] = kind;
            memcpy(into + needed + 9, &nameLength, 2);
            memcpy(into + needed + 11, e->d_name, n);
        }
        needed += 11 + n;
    }
    (void)closedir(d);
    return (int64_t)needed;
}

/* statvfs into 64 bytes: block size, fragment size, blocks, free blocks, available blocks, files, free files,
   longest name (each 8). */
int64_t ceesafe_host_fs_volume(uint8_t const *path, uint64_t length, uint8_t *out) {
    char name[4096];
    if (!ceesafe_c_path(ceesafe_host_text(path, length), name)) return -(int64_t)EINVAL;
    struct statvfs v;
    if (statvfs(name, &v) != 0) return -(int64_t)errno;
    cee_fs_put64(out, 0, (uint64_t)v.f_bsize);
    cee_fs_put64(out, 8, (uint64_t)v.f_frsize);
    cee_fs_put64(out, 16, (uint64_t)v.f_blocks);
    cee_fs_put64(out, 24, (uint64_t)v.f_bfree);
    cee_fs_put64(out, 32, (uint64_t)v.f_bavail);
    cee_fs_put64(out, 40, (uint64_t)v.f_files);
    cee_fs_put64(out, 48, (uint64_t)v.f_ffree);
    cee_fs_put64(out, 56, (uint64_t)v.f_namemax);
    return 0;
}

#else /* _WIN32: a later step (ADR 0299 §2.6); CosmoOS: no openat (ADR 0330 §2.2) */

int64_t ceesafe_host_fs_status(uint8_t const *path, uint64_t length, uint32_t follow, uint32_t links, uint8_t *out) {
    (void)path; (void)length; (void)follow; (void)links; (void)out;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_file_status(void const *file, uint8_t *out) {
    (void)file; (void)out;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_symlink(uint8_t const *target, uint64_t targetLength, uint8_t const *path, uint64_t length,
                                uint32_t links) {
    (void)target; (void)targetLength; (void)path; (void)length; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_readlink(uint8_t const *path, uint64_t length, uint32_t links, uint8_t *into, uint64_t capacity) {
    (void)path; (void)length; (void)links; (void)into; (void)capacity;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_chown(uint8_t const *path, uint64_t length, int64_t user, int64_t group, uint32_t follow,
                              uint32_t links) {
    (void)path; (void)length; (void)user; (void)group; (void)follow; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_utimes(uint8_t const *path, uint64_t length, uint32_t accessedHow, int64_t accessedSeconds,
                               uint32_t accessedNanoseconds, uint32_t modifiedHow, int64_t modifiedSeconds,
                               uint32_t modifiedNanoseconds, uint32_t follow, uint32_t links) {
    (void)path; (void)length; (void)accessedHow; (void)accessedSeconds; (void)accessedNanoseconds; (void)modifiedHow;
    (void)modifiedSeconds; (void)modifiedNanoseconds; (void)follow; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_file_utimes(void const *file, uint32_t accessedHow, int64_t accessedSeconds,
                                 uint32_t accessedNanoseconds, uint32_t modifiedHow, int64_t modifiedSeconds,
                                 uint32_t modifiedNanoseconds) {
    (void)file; (void)accessedHow; (void)accessedSeconds; (void)accessedNanoseconds; (void)modifiedHow;
    (void)modifiedSeconds; (void)modifiedNanoseconds;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_chmod(uint8_t const *path, uint64_t length, uint32_t mode, uint32_t follow, uint32_t links) {
    (void)path; (void)length; (void)mode; (void)follow; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_unlink(uint8_t const *path, uint64_t length, uint32_t directory, uint32_t links) {
    (void)path; (void)length; (void)directory; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_mkdir(uint8_t const *path, uint64_t length, uint32_t mode, uint32_t links) {
    (void)path; (void)length; (void)mode; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_rename(uint8_t const *from, uint64_t fromLength, uint8_t const *to, uint64_t toLength,
                               uint32_t links) {
    (void)from; (void)fromLength; (void)to; (void)toLength; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_link(uint8_t const *existing, uint64_t existingLength, uint8_t const *made, uint64_t madeLength,
                             uint32_t links) {
    (void)existing; (void)existingLength; (void)made; (void)madeLength; (void)links;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_entries(uint8_t const *path, uint64_t length, uint32_t links, uint8_t *into, uint64_t capacity) {
    (void)path; (void)length; (void)links; (void)into; (void)capacity;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_host_fs_volume(uint8_t const *path, uint64_t length, uint8_t *out) {
    (void)path; (void)length; (void)out;
    return -(int64_t)EOPNOTSUPP;
}

#endif

/* File.openWith (ADR 0299 §2.3), through lib/std's OpenOptions: `flags` 1 read, 2 write, 4 append, 8 truncate,
   16 create, 32 exclusive, 64 no link as the last name, 128 no link anywhere, 256 only a directory; `permissions`
   for a created file (the umask applies). */
cee_io_result ceesafe_file_open_with(cee_str path, uint32_t flags, uint32_t permissions) {
    char name[4096];
    if (!ceesafe_c_path(path, name)) return ceesafe_io_fail(EINVAL);
    int write = (flags & (2u | 4u)) != 0;
    int fd;
#ifdef _WIN32
    if (flags & (64u | 128u | 256u)) return ceesafe_io_fail(EOPNOTSUPP); /* a later step (ADR 0299 §2.6) */
    int o = (write && (flags & 1u)) ? _O_RDWR : write ? _O_WRONLY : _O_RDONLY;
    if (flags & 4u) o |= _O_APPEND;
    if (flags & 8u) o |= _O_TRUNC;
    if (flags & 16u) o |= _O_CREAT;
    if (flags & 32u) o |= _O_EXCL;
    (void)permissions;
    fd = cee_win_open(name, o);
#else
    int o = (write && (flags & 1u)) ? O_RDWR : write ? O_WRONLY : O_RDONLY;
    if (flags & 4u) o |= O_APPEND;
    if (flags & 8u) o |= O_TRUNC;
    if (flags & 16u) o |= O_CREAT;
    if (flags & 32u) o |= O_EXCL;
    if (flags & 64u) o |= O_NOFOLLOW;
    if (flags & 256u) o |= O_DIRECTORY;
    o |= O_CLOEXEC;
    if (flags & 128u) {
#if defined(__APPLE__)
        o |= O_NOFOLLOW_ANY;
        do {
            fd = open(name, o, (mode_t)(permissions & 07777));
        } while (fd < 0 && errno == EINTR);
#elif defined(CEE_COSMOOS) /* no openat: a path with no link anywhere cannot be promised (ADR 0330 §2.2) */
        return ceesafe_io_fail(EOPNOTSUPP);
#else
        fd = -ENOSYS;
#if defined(CEE_HAVE_OPENAT2)
        fd = cee_fs_openat2(name, o, (flags & 16u) ? (mode_t)(permissions & 07777) : 0);
#endif
        if (fd == -ENOSYS) {
            int dir;
            char last[4096];
            int r = cee_fs_at(name, 1, &dir, last);
            if (r < 0) return ceesafe_io_fail(-r);
            fd = cee_fs_walk_open(dir, last, o, (mode_t)(permissions & 07777));
            cee_fs_close_at(dir);
        }
        if (fd < 0) return ceesafe_io_fail(-fd);
#endif
    } else {
        do {
            fd = open(name, o, (mode_t)(permissions & 07777));
        } while (fd < 0 && errno == EINTR);
#if !defined(CEE_COSMOOS)
        struct stat st;
        if (fd < 0 && errno == EMLINK && (flags & 64u) && lstat(name, &st) == 0 && S_ISLNK(st.st_mode)) {
            return ceesafe_io_fail(ELOOP); /* FreeBSD's O_NOFOLLOW on a link: EMLINK; IoError.SymbolicLink everywhere */
        }
#endif
    }
#endif
    if (fd < 0) return ceesafe_io_errno();
    return ceesafe_io_ok(fd);
}

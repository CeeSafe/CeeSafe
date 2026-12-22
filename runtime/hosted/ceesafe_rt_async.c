/* SPDX-License-Identifier: GPL-2.0-only WITH Classpath-exception-2.0 */
/*
 * Async tasks for the hosted profile (type-system.md §40, ADR 0031; c-backend.md §3a and §6). One executor per thread:
 * Async.run's root task and the children its scopes spawn, run in turn from a queue. A task that parks has registered
 * what wakes it: a deadline (lib/std's Timer), a descriptor becoming writable (its console output), or its scope's last
 * child. While no task can run, the executor waits in poll() for the earliest deadline or descriptor. Child tasks and
 * their frames come from ceesafe_alloc, so the fault-injection sweep reaches them. Linked only into programs that call
 * ceesafe_async_* (c-backend.md §6).
 */
#if defined(CEE_FREESTANDING)
/* The freestanding executor (ADR 0039): only the portable part below, over the environment's ceesafe_env_* hooks. */
#include "ceesafe/rt.h"
#else
#if defined(__APPLE__) && !defined(__APPLE_USE_RFC_3542)
#define __APPLE_USE_RFC_3542 1 /* IPV6_PKTINFO and IPV6_TCLASS as control messages (ADR 0050) */
#endif
#if defined(__linux__) && !defined(_GNU_SOURCE)
/* ceesafec compiles with -std=c11, under which glibc hides POSIX's clock_gettime and CLOCK_MONOTONIC, and syscall(),
   which io_uring needs (ADR 0035). (Not on macOS, where such a macro would hide the BSD interfaces instead.) */
#define _GNU_SOURCE
#endif
#include "ceesafe/rt.h"

#include <errno.h>
#if defined(CEE_COSMOOS)
/* ADR 0330 §2.3: CosmoOS's libc has no setjmp. Isolation never jumps there: cee_isolate_panic returns at once, so a
   trap in an isolated task ends the process as a trap anywhere else does. These stand-ins keep the executor one code:
   a setjmp that is never jumped back to returns 0, as the real one does. */
typedef struct cee_no_jump {
    int unused;
} jmp_buf[1];
#define setjmp(env) ((void)(env), 0)
#else
#include <setjmp.h> /* an isolated task that traps leaves through the executor (ADR 0175) */
#endif
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
/* Built with AddressSanitizer, what a crashed unit leaves is told to LeakSanitizer (ADR 0175 amendment 3). Not on
   Windows, which has no LeakSanitizer. */
#if defined(_WIN32)
#elif defined(__SANITIZE_ADDRESS__)
#define CEE_LSAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CEE_LSAN 1
#endif
#endif
#if defined(CEE_LSAN) && defined(__has_include)
#if __has_include(<sanitizer/lsan_interface.h>)
#include <sanitizer/lsan_interface.h>
#else
#undef CEE_LSAN
#endif
#elif defined(CEE_LSAN)
#undef CEE_LSAN
#endif

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h> /* WSAPoll, WSAEventSelect, and POLLIN/POLLOUT for fd_events */
#include <ws2tcpip.h> /* sockaddr_in6 (ADR 0044) */
#include <windows.h>
#if defined(_MSC_VER)
#pragma comment(lib, "ws2_32.lib")
#endif
#elif defined(CEE_COSMOOS)
/* CosmoOS userland (ADR 0040): no poll.h, pthreads, sched_yield or fcntl, so none of the POSIX reactor. Where the
   kernel has SYS_poll (ADR 0353) the executor waits on its parked tasks' descriptors and a wake pipe through it
   (cee_wait_cosmoos); on an older CosmoOS descriptors count as ready and it waits on its own condition variable. */
#include <cosmo/syscall.h>
#include <cosmo/thread.h>
#include <unistd.h>
#define CEE_NO_REACTOR 1
#if !defined(SYS_poll)
#define SYS_poll 120 /* CosmoOS PR #583; ENOSYS from an older kernel */
#endif
/* SYS_poll's entry, struct cosmo_pollfd, named here too so that older CosmoOS headers build the runtime. */
typedef struct {
    int32_t handle;
    uint16_t events;
    uint16_t revents;
} cee_cosmo_pollfd;
#define CEE_COSMO_READABLE 1u
#define CEE_COSMO_WRITABLE 2u
#define CEE_COSMO_ERROR 8u
#define CEE_COSMO_POLL_MAX 1024u /* SYS_poll's limit, the wake pipe's entry among them */
#define POLLIN 0x001 /* fd_events' two directions, numbered as poll.h numbers them */
#define POLLOUT 0x004
#else
#include <poll.h>
#include <pthread.h>
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__)
#define CEE_KQUEUE 1
#include <sys/event.h>
#elif defined(__linux__)
#define CEE_EPOLL 1
#include <sys/epoll.h>
#if defined(__has_include)
#if __has_include(<linux/io_uring.h>)
#define CEE_URING 1
#include <linux/io_uring.h>
#include <netinet/in.h>
#include <sys/eventfd.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#endif
#endif
#endif
#include <fcntl.h>
#include <sched.h>
#include <netinet/in.h> /* in_pktinfo, in6_pktinfo (ADR 0050) */
#include <sys/socket.h> /* sendmsg (ADR 0045) */
#include <sys/uio.h>    /* struct iovec, writev */
#if defined(__linux__)
#include <netinet/udp.h> /* UDP_SEGMENT (ADR 0050) */
#if !defined(UDP_SEGMENT)
#define UDP_SEGMENT 103
#endif
#if !defined(SOL_UDP)
#define SOL_UDP 17
#endif
#endif
#if defined(__linux__)
#include <signal.h>       /* pthread_sigmask, sigtimedwait: sendfile's SIGPIPE (ADR 0078 §2) */
#include <sys/sendfile.h> /* sendfile (ADR 0051) */
#include <sys/stat.h>     /* fstat: a crashed unit's socket is still the closer's (ADR 0289) */
#endif
#include <unistd.h>
/* Empties a wake pipe, or reads an eventfd's counter, whose value nothing needs: how many bytes, and a failure
   (EAGAIN: already empty), change nothing. glibc declares read warn_unused_result under _FORTIFY_SOURCE, which
   Ubuntu's gcc defines at -O2, and gcc does not take a (void) cast as using a result: the result is kept, then
   dropped, so -Werror builds pass there too. */
static inline void cee_drain(int fd, void *buffer, size_t length) {
    ssize_t got = read(fd, buffer, length);
    (void)got;
}
#endif

#ifndef PIPE_BUF
#define PIPE_BUF 512 /* POSIX's minimum (_POSIX_PIPE_BUF) */
#endif
#endif /* CEE_FREESTANDING */

typedef struct cee_task {
    /* Aligned to 16, so a child's frame after it (CEE_TASK_HEAD) is too, where max_align_t's alignment is 8 (macOS
       arm64): the frames' structs may require 16. */
    _Alignas(16) void *frame;
    union {
        bool (*root)(void *);
        bool (*child)(void *, ceesafe_scope *);
    } resume;              /* root when scope is NULL, else child */
    ceesafe_scope *scope;  /* the child's scope; NULL for the root */
    struct cee_task *next; /* the ready queue, or the parked list */
    struct cee_task *prev; /* the parked list */
    struct cee_task *link_next; /* the tasks waiting on its descriptor in its direction, or waiting to be woken */
    struct cee_task *link_prev;
    void (*release)(void *p, size_t size, size_t align); /* Async.scopeIn's allocator; NULL: the system heap */
    const ceesafe_frame_info *info; /* for ceesafe_async_tasks */
    size_t block_size;
    uint64_t deadline;     /* UINT64_MAX for none */
    uint64_t shield_deadline;
    uint64_t woken;        /* 0, or the wake's sequence number, set by any thread (ceesafe_atomic_*): readied in that order */
    int32_t fd;            /* -1 for none */
    uint32_t shields;      /* Async.shield depth (type-system.md §40.7) */
    uint32_t heap_index;   /* 1 + its place in the timer heap; 0 if it is not there */
    short fd_events;       /* POLLIN or POLLOUT */
    void *home;            /* the executor that runs it (ADR 0038: a spawnSend child's is the worker that took it) */
    uint32_t cancelled;    /* cancelled itself (the sweep's root), read atomically; see cee_cancelled */
    bool on_scope;         /* parked until its scope's last child returns */
    bool unpublished;      /* a spawnSend child whose frame is not yet initialised (ADR 0038) */
    bool embedded;         /* in its caller's frame (Async.race, Async.all): never freed */
    bool on_wake;          /* parked until another thread wakes it (Async.blocking, channels) */
    bool channel_wait;     /* on_wake for a channel: a cancellation wakes it too (type-system.md §40.7) */
    bool parked;           /* on the parked list */
    bool on_op;            /* waiting for an IOCP completion (ADR 0035): readied by it, cancellable while channel_wait */
    bool listed;           /* on its scope's list of children (ADR 0062): a child that runs on its scope's worker */
    struct cee_chunk *stack; /* the chunk at the top of its frame stack (ADR 0056), or NULL */
    struct cee_task *sibling_next; /* its scope's children (ADR 0062) */
    struct cee_task *sibling_prev;
    ceesafe_scope *owned;  /* the scopes it owns that have children or wait for them, innermost first (ADR 0062) */
    void *budget;          /* its allocation budget (ADR 0170): its maker's when it was made, then its own; hosted */
    struct cee_unit *unit; /* the isolation unit it belongs to (ADR 0175): its maker's, or its own if it is the root
                              of one; NULL for none; hosted */
    void *locals;          /* its task-local bindings (ADR 0366): lib/std's TaskLocal records, innermost first; its
                              maker's when it was made (a task set's child: the set's); hosted */
} cee_task;

_Static_assert(sizeof(cee_task) <= sizeof(ceesafe_task_slot), "ceesafe_task_slot holds a task");
_Static_assert(sizeof(cee_task) % 16u == 0u, "a child's frame after its task is 16-aligned");

/* A child's task and frame are one block: the frame starts at the first max_align_t boundary after the task (its
   alignment, not its size: x86-64's max_align_t is 32 bytes aligned to 16, and a kernel heap gives 16). */
#define CEE_TASK_HEAD ((sizeof(cee_task) + _Alignof(cee_max_align_t) - 1u) / _Alignof(cee_max_align_t) * _Alignof(cee_max_align_t))

/* The tasks waiting on one descriptor (POSIX): readers and writers, each in the order they parked. */
typedef struct {
    cee_task *head[2]; /* [0] reading, [1] writing */
    cee_task *tail[2];
    uint32_t active;   /* 1 + its place in active_fds; 0 if no task waits on it */
    uint8_t armed;     /* the directions the reactor is armed for (bit 0 reading, bit 1 writing) */
    bool added;        /* epoll: the descriptor was added (it may still be, disabled, after a one-shot event) */
    /* epoll, edge-triggered (the default; c-backend.md §6, the reactor): kept from the first park until the
       descriptor is closed, so a park costs no system call. */
    uint8_t registered; /* the directions registered (reading always, writing once a writer has waited) */
    uint8_t ready;      /* the directions not known to block: set by an event, cleared by a park or a short read */
    bool stream;        /* a stream socket: a short read took everything there was */
    bool eof;           /* the peer shut down or the descriptor failed (EPOLLRDHUP, EPOLLHUP, EPOLLERR): never blocks */
    uint32_t epoch;     /* the descriptor's close epoch when it was registered (cee_fd_epoch) */
} cee_fd_slot;

/* An executor (L1 A4b): the ready queue; the parked list, which only cancellation and the debugger walk; and what
 * wakes parked tasks, each reached without walking the parked list: a heap of deadlines, a table of descriptor
 * waiters, and the tasks waiting to be woken. Descriptors wait in kqueue, armed one-shot at each park; in epoll,
 * registered edge-triggered once (ADR 0136; one-shot with CEESAFE_REACTOR_ONESHOT=1); or in poll()
 * (CEESAFE_REACTOR_POLL=1, or a host with neither). Its arrays are the runtime's own bookkeeping, from the
 * platform's heap. */
#define CEE_POLL_EVERY 61u /* a busy executor reads the clock every this many resumes, and collects a millisecond on (ADR 0191) */

typedef struct {
    cee_task *ready_head;
    cee_task *ready_tail;
    cee_task *paused_head;     /* tasks paused past their slice, in the order they paused (ADR 0191 §2.2) */
    cee_task *paused_tail;
    uint64_t paused_ran;       /* when the last resume of a paused task ended, in ms (ADR 0191 §2.2) */
    cee_task *parked;
    cee_task *current;
    int wake_pipe[2];    /* another thread's wake: a byte written here ends the wait (-1 until first needed) */
#if defined(CEE_COSMOOS)
    cosmo_mutex_t wake_lock; /* CosmoOS (ADR 0040): what replaces the wake pipe. A wake sets wake_pending and */
    cosmo_cond_t wake_cond;  /* signals wake_cond under wake_lock, so one that comes before the wait is kept */
    uint32_t wake_pending;
#endif
#if defined(_WIN32) && !defined(CEE_FREESTANDING) /* a freestanding build has no <windows.h>, whatever its target */
    HANDLE wake_event;   /* Windows: the same, an auto-reset event cee_wait waits on (NULL until first needed) */
    HANDLE port;         /* Windows: the thread's completion port (IOCP, ADR 0035), or NULL with CEESAFE_REACTOR_POLL */
    HANDLE timer;        /* Windows: a high-resolution waitable timer for deadlines (ADR 0148), or NULL */
    PTP_WAIT timer_wait; /* Windows: the thread pool's wait on it, which posts to `port`, or NULL */
    bool timer_tried;    /* Windows: whether `timer` was asked for (it is not asked again when it failed) */
#endif
    uint32_t wake_count; /* tasks parked on_wake */
    uint32_t fd_count;   /* tasks parked on a descriptor */
    uint32_t file_count; /* Windows: those on a console or file descriptor, which count as ready */
    uint32_t op_count;   /* tasks waiting for an operation's completion (IOCP) */
    cee_task *wake_list; /* the tasks parked on_wake, linked by link_next */
    cee_task **heap;     /* the parked tasks with a deadline: a binary min-heap on cee_task_key */
    uint32_t heap_count;
    uint32_t heap_capacity;
    cee_fd_slot *slots;  /* by descriptor (POSIX) */
    uint32_t slot_count;
    int32_t *active_fds; /* the descriptors some task waits on */
    uint32_t active_count;
    uint32_t active_capacity;
    int reactor;         /* the kqueue or epoll descriptor; -1 until first needed */
    bool use_poll;       /* poll() for descriptors */
    bool pipe_watched;   /* the wake pipe is registered with the reactor */
#if defined(CEE_EPOLL)
    bool edge;           /* epoll edge-triggered, registered once (the default); one-shot with CEESAFE_REACTOR_ONESHOT=1 */
#endif
#if defined(CEE_KQUEUE)
    struct kevent changes[64]; /* kqueue: arming and disarming not yet sent, sent with the next wait */
    int change_count;
    bool pipe_drained;   /* a full change queue's early send drained the wake pipe: the next wait must not block (B16) */
    bool early_ready;    /* a full change queue's early send readied a task: the next wait must not block either */
#endif
#if defined(CEE_URING)
    struct cee_uring *uring;   /* io_uring for socket operations (CEESAFE_REACTOR_URING=1, ADR 0035), or NULL */
    bool want_uring;           /* asked for, not yet set up */
#endif
    struct cee_run *run;       /* the run it is a worker of when it has more than one (ADR 0038), else NULL */
    struct cee_bpool *pool;     /* the run's Async.blocking threads (ADR 0094); NULL when freestanding */
    struct cee_task *root;     /* freestanding: the run's root (the hosted runtime's cee_cancel_root) */
    uint64_t wake_sequence;    /* freestanding: the hosted runtime's global cee_wake_sequence */
    uint64_t cancel_seen;      /* the run's cancel_epoch when this executor last rechecked its parked tasks */
    uint64_t stop_seen;        /* the run's stop_epoch when this executor last readied its readers (ADR 0297) */
    struct cee_chunk *chunks;  /* frame-stack chunks no task uses, for the next (ADR 0056) */
    uint32_t chunk_count;
    struct cee_woken *woken;   /* the woken tasks one wait readies, sorted by wake (ADR 0062 §7); grown on need */
    uint32_t woken_capacity;
    uint32_t resumes;          /* tasks resumed since the clock was last read for a collection (ADR 0191 §2.1) */
    uint64_t collected_at;     /* when events were last collected without blocking, in ms (ADR 0191 §2.1) */
    uint64_t clock_tick;       /* the monitor's tick when clock_ms was read (ADR 0306 §2.1) */
    uint64_t clock_ms;         /* the clock as last read for a sliced resume's since, in ms (ADR 0306 §2.1) */
    uint64_t wakes;            /* ceesafe_atomic_*: wakes since the last look at the wake list, from any thread; a wait
                                  with none skips the walk, which costs every task waiting to be woken */
#if !defined(CEE_FREESTANDING)
    jmp_buf *jump;             /* where a trap in the isolated task being resumed leaves to (ADR 0175); else NULL */
    int32_t jump_depth;        /* the thread's count of entries from C when that task was resumed */
    uint32_t crash_kind;       /* the kind of the panic that jumped */
#endif
} cee_executor;

#if defined(CEE_FREESTANDING)
/* No thread-local storage or mutable globals (profiles.md §4.4): the environment keeps each thread's executor. */
#define cee_exec (*(cee_executor *)*ceesafe_env_slot())
#else
static _Thread_local cee_executor cee_exec;
#endif

#if !defined(CEE_FREESTANDING)
/* Isolated tasks (ADR 0175), defined with the task sets below. */
struct cee_unit;
struct cee_task;
static bool cee_unit_dead(const struct cee_unit *u);
static void cee_unit_begin(struct cee_task *t, void *crashed, size_t crashed_size, uint64_t bound);
static void cee_unit_crash(struct cee_task *t);
static void cee_unit_end(struct cee_unit *u);
static void cee_child_gone(struct cee_task *t, bool keep);
/* What `set.spawnIsolated` left for the start that follows it on this thread, and the unit that start made. */
static _Thread_local struct {
    bool on;
    void *crashed; /* a copy of the Result<void, E>, the pending start's to keep or free */
    size_t size;
    uint64_t bound; /* `set.spawnIsolatedBound`: the unit's own bound in ms (ADR 0186), or 0 */
} cee_isolate_pending;
static _Thread_local uint64_t cee_isolate_last;
#endif

/* ---- Work stealing (ADR 0038) ----
 * Async.runWorkers(n, task) runs with n workers, the caller among them: each is an executor as above, on its own
 * thread. The run shares a queue of spawnSend children that have not started; a worker with nothing ready takes the
 * oldest. A started task stays on its worker, so frames, deadlines and descriptors never cross threads. A scope with
 * such children is shared: its count, its first error, its cancellation and its waiter change under the run's lock,
 * a cancellation is announced to every worker (cancel_epoch), and its last child wakes the waiting parent through the
 * parent's executor. Each worker counts the run as one more reason to wait for a wake, so its wake pipe is watched. */
#define CEE_MAX_WORKERS 64u

typedef struct cee_run {
    void *lock;               /* a ceesafe mutex: the queue, the executor list and every shared scope's state */
    cee_task *queue_head;     /* spawnSend children not yet started, oldest first, linked by next */
    cee_task *queue_tail;
    uint32_t queued;          /* their number, read atomically without the lock */
    uint32_t done;            /* atomic: the root has returned, so the workers stop */
    uint64_t cancel_epoch;    /* atomic: incremented when a shared scope is cancelled */
    uint64_t stop_epoch;      /* atomic: incremented when a listener is stopped (ADR 0297) */
    cee_executor *executors[CEE_MAX_WORKERS]; /* the workers' executors, for wakes */
    uint32_t executor_count;
    uint32_t workers;         /* asked for, the caller included */
} cee_run;

#if !defined(CEE_FREESTANDING)
static _Thread_local uint32_t cee_next_workers; /* Async.runWorkers: the next run's workers, read and reset by it */

void ceesafe_async_workers(uint32_t n) { cee_next_workers = n; }
#endif

/* Ends another executor's wait, from any thread (its wake pipe, event or port). */
static void cee_poke(cee_executor *exec);

/* Pokes every other worker of the run: new work, a cancellation, or the run's end. */
static void cee_run_poke(cee_run *run) {
#if defined(CEE_FREESTANDING)
    (void)run; /* one worker */
    return;
#else
    ceesafe_mutex_lock(run->lock);
    for (uint32_t k = 0; k < run->executor_count; k++) {
        if (run->executors[k] != &cee_exec) {
            cee_poke(run->executors[k]);
        }
    }
    ceesafe_mutex_unlock(run->lock);
#endif
}

static void cee_scope_lock(ceesafe_scope *scope) {
#if !defined(CEE_FREESTANDING)
    if (scope->shared) {
        ceesafe_mutex_lock(cee_exec.run->lock);
    }
#else
    (void)scope;
#endif
}

static void cee_scope_unlock(ceesafe_scope *scope) {
#if !defined(CEE_FREESTANDING)
    if (scope->shared) {
        ceesafe_mutex_unlock(cee_exec.run->lock);
    }
#else
    (void)scope;
#endif
}

/* Cancels a scope's children (type-system.md §40.5): every worker rechecks its parked tasks if the scope is shared. */
static void cee_wake_waiters(void);

static void cee_cancel_visit(ceesafe_scope *scope);

static void cee_cancel_scope(ceesafe_scope *scope) {
    ceesafe_atomic_store_u32(&scope->cancelled, 1u);
    cee_cancel_visit(scope); /* its own tasks, not every parked one (ADR 0062) */
    if (scope->shared && cee_exec.run != NULL) {
        (void)ceesafe_atomic_add_u64(&cee_exec.run->cancel_epoch, 1u);
        cee_run_poke(cee_exec.run);
    }
}

/* Cancels, from this worker, a shared scope whose owner is another's: `cancelled` is set already, under the run's lock.
   The scope is not touched: its last child may have ended it since. Nor are its listed children, which are on the
   owner's worker, parked on its lists and in its heap: that worker wakes them when it sees the epoch. */
static void cee_cancel_away(void) {
    cee_wake_waiters();
    (void)ceesafe_atomic_add_u64(&cee_exec.run->cancel_epoch, 1u);
    cee_run_poke(cee_exec.run);
}

/* The oldest unstarted spawnSend child, taken by this worker; NULL if there is none. */
static cee_task *cee_steal(void) {
#if defined(CEE_FREESTANDING)
    return NULL;
#else
    cee_run *run = cee_exec.run;
    if (run == NULL || ceesafe_atomic_load_u32(&run->queued) == 0u) {
        return NULL;
    }
    ceesafe_mutex_lock(run->lock);
    cee_task *t = run->queue_head;
    if (t != NULL) {
        run->queue_head = t->next;
        if (run->queue_head == NULL) {
            run->queue_tail = NULL;
        }
        (void)ceesafe_atomic_add_u32(&run->queued, UINT32_MAX); /* minus one */
        t->next = NULL;
    }
    ceesafe_mutex_unlock(run->lock);
    return t;
#endif
}

/* The cancellation sweep (testing.md §1): CEESAFE_CANCEL_AT=k cancels the running Async.run's root task at the
 * program's k-th suspension; CEESAFE_CANCEL_REPORT=1 prints the count after each Async.run. */
#if defined(CEE_FREESTANDING)
#define cee_cancel_root (cee_exec.root)
#else
static uint64_t cee_suspensions; /* every thread's executor counts here (ceesafe_atomic_*) */
/* Whether to count them: only for the cancellation sweep or its report. One counter every worker's every park
   increments is a cache line the workers pass around (cee-proxy's F24). Set before the run's workers start. */
static uint32_t cee_counting; /* ceesafe_atomic_* */
static _Thread_local cee_task *cee_cancel_root; /* the running Async.run's root, which the sweep cancels */
static uint64_t cee_cancel_woken; /* tasks cancellations woke, every thread's (ceesafe_atomic_*): CEESAFE_CANCEL_REPORT */
static uint64_t cee_cancel_visited; /* tasks cancellations looked at (ADR 0062), every thread's: CEESAFE_CANCEL_REPORT */
#endif

/* Whether a task is cancelled: itself, or its scope (a sibling failed), or the task that owns its scope. */
static bool cee_cancelled(cee_task *t) {
    while (t != NULL) {
        if (ceesafe_atomic_load_u32(&t->cancelled) != 0u) {
            return true;
        }
        if (t->scope == NULL) {
            return false;
        }
        if (ceesafe_atomic_load_u32(&t->scope->cancelled) != 0u) {
            return true;
        }
        t = (cee_task *)t->scope->owner;
    }
    return false;
}

/* After a cancellation: every task parked on a deadline or a descriptor runs again, to see it (its waits retry). */
static void cee_wake_waiters(void);

static void cee_ready(cee_task *t) {
    t->next = NULL;
    if (cee_exec.ready_tail != NULL) {
        cee_exec.ready_tail->next = t;
    } else {
        cee_exec.ready_head = t;
    }
    cee_exec.ready_tail = t;
}

static cee_task *cee_take_ready(void) {
    cee_task *t = cee_exec.ready_head;
    if (t != NULL) {
        cee_exec.ready_head = t->next;
        if (cee_exec.ready_head == NULL) {
            cee_exec.ready_tail = NULL;
        }
        t->next = NULL;
    }
    return t;
}

static _Noreturn void cee_out_of_memory(void) {
#if defined(CEE_FREESTANDING)
    ceesafe_panic(CEE_PANIC_ASYNC, CEE_LOC("ceesafe_rt_async.c", 0u, 0u));
#else
    ceesafe_panic_runtime(CEE_PANIC_ASYNC, "out of memory for the executor's own bookkeeping");
#endif
}

/* ---- The timer heap: the earliest deadline first, a shield's end counting as one (type-system.md §40.7). ---- */

static uint64_t cee_task_key(const cee_task *t) {
    uint64_t at = t->deadline;
    if (t->shields > 0u && !t->on_scope && t->shield_deadline < at) {
        at = t->shield_deadline; /* a shield's end wakes its task, to see TimedOut */
    }
    return at;
}

#if !defined(CEE_FREESTANDING)
static void cee_heap_set(uint32_t k, cee_task *t) {
    cee_exec.heap[k] = t;
    t->heap_index = k + 1u;
}

static void cee_heap_up(uint32_t k) {
    cee_task *t = cee_exec.heap[k];
    uint64_t key = cee_task_key(t);
    while (k > 0u) {
        uint32_t parent = (k - 1u) / 2u;
        if (cee_task_key(cee_exec.heap[parent]) <= key) {
            break;
        }
        cee_heap_set(k, cee_exec.heap[parent]);
        k = parent;
    }
    cee_heap_set(k, t);
}

static void cee_heap_down(uint32_t k) {
    cee_task *t = cee_exec.heap[k];
    uint64_t key = cee_task_key(t);
    for (;;) {
        uint32_t left = 2u * k + 1u;
        if (left >= cee_exec.heap_count) {
            break;
        }
        uint32_t child = left;
        if (left + 1u < cee_exec.heap_count && cee_task_key(cee_exec.heap[left + 1u]) < cee_task_key(cee_exec.heap[left])) {
            child = left + 1u;
        }
        if (cee_task_key(cee_exec.heap[child]) >= key) {
            break;
        }
        cee_heap_set(k, cee_exec.heap[child]);
        k = child;
    }
    cee_heap_set(k, t);
}

static void cee_heap_push(cee_task *t) {
    if (cee_exec.heap_count == cee_exec.heap_capacity) {
        uint32_t capacity = cee_exec.heap_capacity == 0u ? 64u : cee_exec.heap_capacity * 2u;
        cee_task **grown = (cee_task **)ceesafe_platform_realloc(cee_exec.heap, (size_t)capacity * sizeof *grown);
        if (grown == NULL) {
            cee_out_of_memory();
        }
        cee_exec.heap = grown;
        cee_exec.heap_capacity = capacity;
    }
    cee_heap_set(cee_exec.heap_count, t);
    cee_exec.heap_count += 1u;
    cee_heap_up(cee_exec.heap_count - 1u);
}

static void cee_heap_remove(cee_task *t) {
    uint32_t k = t->heap_index - 1u;
    t->heap_index = 0u;
    cee_exec.heap_count -= 1u;
    if (k < cee_exec.heap_count) {
        cee_task *moved = cee_exec.heap[cee_exec.heap_count]; /* the last entry fills the hole, then settles */
        cee_heap_set(k, moved);
        cee_heap_up(k);
        cee_heap_down(moved->heap_index - 1u);
    }
}
#else
/* Freestanding: no heap for the executor's arrays, so the deadlines are found by walking the parked tasks, which a
   kernel's handful of tasks keeps short (ADR 0039). */
static void cee_heap_push(cee_task *t) { (void)t; }
static void cee_heap_remove(cee_task *t) { (void)t; }
#endif

static void cee_unpark(cee_task *t);
static void cee_open_wake_pipe(void);
#if !defined(CEE_FREESTANDING)
static bool cee_listener_readers_ready(void); /* ADR 0297 */
#endif
#if defined(CEE_URING)
static void cee_uring_close(void);
static int cee_uring_eventfd(void);
static bool cee_uring_drain(void);
#endif
#if defined(_WIN32) && !defined(CEE_FREESTANDING)
static HANDLE cee_iocp_port(void);
#endif

#if defined(CEE_EPOLL)
/* The close epoch of `fd` (ceesafe_fd_epoch, ceesafe_rt_io.c): it moves whenever the runtime closes the number. */
static inline uint32_t cee_fd_epoch(int32_t fd) { return ceesafe_fd_epoch(fd); }
#endif

#if !defined(_WIN32) && !defined(CEE_FREESTANDING) && !defined(CEE_NO_REACTOR)
/* ---- Descriptor waiters (POSIX) and the reactor. ---- */

static unsigned cee_direction(const cee_task *t) { return t->fd_events == POLLOUT ? 1u : 0u; }

/* Every task waiting on `fd` in `direction` runs again: it retries, and sees an error if there was one. */
static void cee_fd_ready(int32_t fd, unsigned direction) {
    while ((uint32_t)fd < cee_exec.slot_count && cee_exec.slots[fd].head[direction] != NULL) {
        cee_unpark(cee_exec.slots[fd].head[direction]);
    }
}

static bool cee_reactor_open(void) {
    if (cee_exec.reactor >= 0 || cee_exec.use_poll) {
        return !cee_exec.use_poll;
    }
#if defined(CEE_KQUEUE)
    cee_exec.reactor = kqueue();
    if (cee_exec.reactor >= 0) {
        (void)fcntl(cee_exec.reactor, F_SETFD, FD_CLOEXEC);
    }
#elif defined(CEE_EPOLL)
    cee_exec.reactor = epoll_create1(EPOLL_CLOEXEC);
#endif
    if (cee_exec.reactor < 0) {
        cee_exec.use_poll = true; /* no kqueue or epoll: poll() */
#if defined(CEE_EPOLL)
        cee_exec.edge = false;
#endif
    }
    return !cee_exec.use_poll;
}

#if defined(CEE_KQUEUE)
/* Sends the queued changes and takes the events kqueue has, waiting at most `limit` (NULL: until one comes). A change
   that failed comes back as an EV_ERROR event, which readies its direction's tasks: their retry sees the error (a
   failed EV_DELETE readies none, or retries one at worst). True if a task was readied. */
static bool cee_kqueue_call(const struct timespec *limit) {
    struct kevent events[64];
    int n = kevent(cee_exec.reactor, cee_exec.changes, cee_exec.change_count, events, 64, limit);
    cee_exec.change_count = 0;
    bool any = false;
    for (int k = 0; k < n; k++) {
        int32_t fd = (int32_t)events[k].ident;
        if (fd == cee_exec.wake_pipe[0] && (events[k].flags & EV_ERROR) == 0) {
            unsigned char drained[64];
            cee_drain(fd, drained, sizeof drained);
            cee_exec.pipe_drained = true; /* a wake came: cee_wait looks for woken tasks before it blocks again */
            continue;
        }
        unsigned d = events[k].filter == EVFILT_WRITE ? 1u : 0u;
        if ((uint32_t)fd < cee_exec.slot_count) {
            cee_exec.slots[fd].armed &= (uint8_t)~(1u << d); /* one-shot, or failed: no longer armed */
            any = any || cee_exec.slots[fd].head[d] != NULL;
            cee_fd_ready(fd, d);
        }
    }
    return any;
}

static void cee_kqueue_change(int32_t fd, int16_t filter, uint16_t flags) {
    if (cee_exec.change_count == 64) {
        static const struct timespec now = {0, 0};
        /* Full: send them, taking what is ready. The tasks that readies are on the ready list, and the events that
           readied them are consumed: a wait that follows without running them (the wake pipe's own registration, in
           cee_wait_reactor, is the 65th change of 64 connects) must not block for events that will not come again. */
        if (cee_kqueue_call(&now)) {
            cee_exec.early_ready = true;
        }
    }
    EV_SET(&cee_exec.changes[cee_exec.change_count], (uintptr_t)fd, filter, flags, 0, 0, NULL);
    cee_exec.change_count += 1;
}
#endif

#if defined(CEE_EPOLL)
/* Edge-triggered: `fd` stays registered from its first park until it is closed (its epoch moves), so a park needs no
   system call. A task parks only after an attempt that would block, so the directions it waits in are not ready until
   an event says so; an event with no task waiting sets `ready`, which the next attempt reads. Registration (ADD, or
   MOD to add writing) polls the descriptor, so readiness from before it is reported. A failure readies the tasks. */
static void cee_edge_register(int32_t fd, cee_fd_slot *slot, uint8_t wanted) {
    uint32_t epoch = cee_fd_epoch(fd);
    if (slot->registered != 0u && slot->epoch != epoch) {
        slot->registered = 0u; /* closed since, maybe reopened under the number: epoll has forgotten it */
    }
    slot->ready &= (uint8_t)~wanted;
    uint8_t need = (uint8_t)(slot->registered | wanted | 1u);
    if (slot->registered == need) {
        return;
    }
    struct epoll_event change;
    ceesafe_mem_set(&change, 0, sizeof change);
    change.events = (uint32_t)(EPOLLIN | EPOLLRDHUP | EPOLLET) | ((need & 2u) != 0u ? (uint32_t)EPOLLOUT : 0u);
    change.data.fd = fd;
    bool fresh = slot->registered == 0u;
    int status = epoll_ctl(cee_exec.reactor, fresh ? EPOLL_CTL_ADD : EPOLL_CTL_MOD, fd, &change);
    if (status < 0 && errno == EEXIST) {
        status = epoll_ctl(cee_exec.reactor, EPOLL_CTL_MOD, fd, &change); /* a duplicate of it is still registered */
    } else if (status < 0 && errno == ENOENT) {
        status = epoll_ctl(cee_exec.reactor, EPOLL_CTL_ADD, fd, &change);
        fresh = true;
    }
    if (status < 0) {
        /* EPERM: a regular file, always ready; anything else, the retry sees it. */
        slot->registered = 0u;
        cee_fd_ready(fd, 0u);
        cee_fd_ready(fd, 1u);
        return;
    }
    if (fresh) {
        int type = 0;
        socklen_t size = sizeof type;
        slot->epoch = epoch;
        slot->stream = getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &size) == 0 && type == SOCK_STREAM;
        slot->eof = false;
        slot->ready = (uint8_t)(3u & ~wanted);
    }
    slot->registered = need;
}
#endif

/* Arms the reactor for the directions `fd`'s tasks wait in: edge-triggered once with epoll (cee_edge_register),
   otherwise one-shot at each park. A failure readies them: their retry sees it. */
static void cee_reactor_arm(int32_t fd) {
    cee_fd_slot *slot = &cee_exec.slots[fd];
    uint8_t wanted = (uint8_t)((slot->head[0] != NULL ? 1u : 0u) | (slot->head[1] != NULL ? 2u : 0u));
#if defined(CEE_EPOLL)
    if (cee_exec.edge && wanted != 0u && cee_reactor_open() && cee_exec.edge) {
        cee_edge_register(fd, slot, wanted);
        return;
    }
#endif
    if (wanted == slot->armed || !cee_reactor_open()) {
        return;
    }
#if defined(CEE_KQUEUE)
    for (unsigned d = 0; d < 2u; d++) {
        uint8_t bit = (uint8_t)(1u << d);
        if ((wanted & bit) != 0u && (slot->armed & bit) == 0u) {
            cee_kqueue_change(fd, d == 1u ? EVFILT_WRITE : EVFILT_READ, EV_ADD | EV_ONESHOT);
            slot->armed |= bit;
        }
    }
#elif defined(CEE_EPOLL)
    struct epoll_event change;
    ceesafe_mem_set(&change, 0, sizeof change);
    change.events = ((wanted & 1u) != 0u ? (uint32_t)EPOLLIN : 0u) | ((wanted & 2u) != 0u ? (uint32_t)EPOLLOUT : 0u) |
                    (uint32_t)EPOLLONESHOT;
    change.data.fd = fd;
    int status = epoll_ctl(cee_exec.reactor, slot->added ? EPOLL_CTL_MOD : EPOLL_CTL_ADD, fd, &change);
    if (status < 0 && errno == ENOENT) {
        status = epoll_ctl(cee_exec.reactor, EPOLL_CTL_ADD, fd, &change); /* closed and reopened since */
    } else if (status < 0 && errno == EEXIST) {
        status = epoll_ctl(cee_exec.reactor, EPOLL_CTL_MOD, fd, &change);
    }
    if (status < 0) {
        /* EPERM: a regular file, always ready; anything else, the retry sees it. */
        slot->added = false;
        slot->armed = 0u;
        cee_fd_ready(fd, 0u);
        cee_fd_ready(fd, 1u);
        return;
    }
    slot->added = true;
    slot->armed = wanted;
#endif
}

/* Takes back what the reactor is armed for and no task waits for any more (a task left early: cancelled, or due). */
static void cee_reactor_disarm(int32_t fd) {
#if defined(CEE_EPOLL)
    if (cee_exec.edge) {
        return; /* stays registered: an event with no task waiting only sets `ready` */
    }
#endif
    cee_fd_slot *slot = &cee_exec.slots[fd];
    uint8_t wanted = (uint8_t)((slot->head[0] != NULL ? 1u : 0u) | (slot->head[1] != NULL ? 2u : 0u));
    if ((slot->armed & ~wanted) == 0u || cee_exec.reactor < 0) {
        return;
    }
#if defined(CEE_KQUEUE)
    for (unsigned d = 0; d < 2u; d++) {
        uint8_t bit = (uint8_t)(1u << d);
        if ((slot->armed & bit) != 0u && (wanted & bit) == 0u) {
            cee_kqueue_change(fd, d == 1u ? EVFILT_WRITE : EVFILT_READ, EV_DELETE);
            slot->armed &= (uint8_t)~bit;
        }
    }
#elif defined(CEE_EPOLL)
    if (wanted == 0u) {
        (void)epoll_ctl(cee_exec.reactor, EPOLL_CTL_DEL, fd, NULL);
        slot->added = false;
        slot->armed = 0u;
    } else {
        slot->armed = 0u; /* re-armed for what is still wanted */
        cee_reactor_arm(fd);
    }
#endif
}

static void cee_fd_attach(cee_task *t) {
    int32_t fd = t->fd;
    if ((uint32_t)fd >= cee_exec.slot_count) {
        uint32_t count = cee_exec.slot_count == 0u ? 64u : cee_exec.slot_count;
        while (count <= (uint32_t)fd) {
            count *= 2u;
        }
        cee_fd_slot *grown = (cee_fd_slot *)ceesafe_platform_realloc(cee_exec.slots, (size_t)count * sizeof *grown);
        if (grown == NULL) {
            cee_out_of_memory();
        }
        ceesafe_mem_set(grown + cee_exec.slot_count, 0, (size_t)(count - cee_exec.slot_count) * sizeof *grown);
        cee_exec.slots = grown;
        cee_exec.slot_count = count;
    }
    cee_fd_slot *slot = &cee_exec.slots[fd];
    unsigned d = cee_direction(t);
    t->link_next = NULL;
    t->link_prev = slot->tail[d];
    if (slot->tail[d] != NULL) {
        slot->tail[d]->link_next = t;
    } else {
        slot->head[d] = t;
    }
    slot->tail[d] = t;
    if (slot->active == 0u) {
        if (cee_exec.active_count == cee_exec.active_capacity) {
            uint32_t capacity = cee_exec.active_capacity == 0u ? 64u : cee_exec.active_capacity * 2u;
            int32_t *grown = (int32_t *)ceesafe_platform_realloc(cee_exec.active_fds, (size_t)capacity * sizeof *grown);
            if (grown == NULL) {
                cee_out_of_memory();
            }
            cee_exec.active_fds = grown;
            cee_exec.active_capacity = capacity;
        }
        cee_exec.active_fds[cee_exec.active_count] = fd;
        cee_exec.active_count += 1u;
        slot->active = cee_exec.active_count;
    }
    if (!cee_exec.use_poll) {
        cee_reactor_arm(fd); /* last: a failure unparks the task */
    }
}

static void cee_fd_detach(cee_task *t) {
    int32_t fd = t->fd;
    cee_fd_slot *slot = &cee_exec.slots[fd];
    unsigned d = cee_direction(t);
    if (t->link_prev != NULL) {
        t->link_prev->link_next = t->link_next;
    } else {
        slot->head[d] = t->link_next;
    }
    if (t->link_next != NULL) {
        t->link_next->link_prev = t->link_prev;
    } else {
        slot->tail[d] = t->link_prev;
    }
    t->link_next = NULL;
    t->link_prev = NULL;
    if (slot->head[0] == NULL && slot->head[1] == NULL && slot->active != 0u) {
        uint32_t k = slot->active - 1u;
        int32_t last = cee_exec.active_fds[cee_exec.active_count - 1u];
        cee_exec.active_fds[k] = last;
        cee_exec.slots[last].active = k + 1u;
        cee_exec.active_count -= 1u;
        slot->active = 0u;
    }
    cee_reactor_disarm(fd);
}
#endif

/* Parks the task that just suspended: on the parked list, and with what wakes it. */
static void cee_park(cee_task *t) {
    t->parked = true;
    t->prev = NULL;
    t->next = cee_exec.parked;
    if (cee_exec.parked != NULL) {
        cee_exec.parked->prev = t;
    }
    cee_exec.parked = t;
    if (cee_task_key(t) != UINT64_MAX) {
        cee_heap_push(t);
    }
    if (t->on_wake) {
#if !defined(CEE_FREESTANDING)
        if (t->fd >= 0) {
            ceesafe_panic_runtime(CEE_PANIC_ASYNC, "a task waits on a descriptor and a wake at once");
        }
#endif
        t->link_prev = NULL;
        t->link_next = cee_exec.wake_list;
        if (cee_exec.wake_list != NULL) {
            cee_exec.wake_list->link_prev = t;
        }
        cee_exec.wake_list = t;
    }
    if (t->fd >= 0) {
        cee_exec.fd_count += 1u;
#if defined(_WIN32) && !defined(CEE_FREESTANDING)
        if (t->fd >= CEE_SOCKET_BASE) {
            cee_open_wake_pipe();
            if (cee_exec.wake_event != NULL) {
                ceesafe_socket_select(t->fd, cee_exec.wake_event); /* every direction: another task may wait on it too */
            }
        } else {
            cee_exec.file_count += 1u; /* no readiness for consoles and files: readied by the next wait */
        }
#elif !defined(CEE_FREESTANDING) && !defined(CEE_NO_REACTOR)
        cee_fd_attach(t); /* last: it may ready the task at once */
#endif
    }
}

/* Wakes a task of this or another thread's executor: safe from any thread while the task waits (it cannot end before
 * it is woken). */
#if !defined(CEE_FREESTANDING)
static uint64_t cee_wake_sequence; /* ceesafe_atomic_*: orders wakes, so woken tasks run first come, first served */
#endif

static void cee_wake_task(cee_executor *exec, cee_task *t) {
#if !defined(CEE_FREESTANDING)
    /* A wake from the task's own thread, while it is parked waiting for one: readied at once, as cee_child_done readies
       a waiter of its own executor. Marking it instead left it for cee_ready_woken's walk of every task waiting to be
       woken, so each wait with a wake cost O(waiters): with a task per HTTP/2 stream waiting on its reset channel, 11 %
       of a proxy's time (cee-proxy's F24). Only this thread changes its executor's lists, and no walk of them wakes. */
    if (exec == &cee_exec && t != cee_exec.current && t->parked && t->on_wake) {
        ceesafe_atomic_store_u64(&t->woken, 0u);
        cee_unpark(t);
        return;
    }
    /* From its own thread, to a task that is neither running nor waiting for a wake: it is ready already (a
       cancellation readied it, say, while its waiter is still on a channel's list until it runs), and it retries
       what it was doing when it runs. The wake is stale. Marking it counted a wake, so the next wait walked every
       task waiting to be woken, and found none: with HTTP/2 streams in isolated tasks, ~4,000 tasks a walk and
       about 3 % of a proxy's time (cee-proxy's F29). A running task (current) is still marked: it may be between
       its check and its park. */
    if (exec == &cee_exec && t != cee_exec.current && !t->parked && !t->on_wake) {
        return;
    }
#endif
#if defined(CEE_FREESTANDING)
    uint64_t sequence = ceesafe_atomic_add_u64(&exec->wake_sequence, 1u) + 1u;
#else
    uint64_t sequence = ceesafe_atomic_add_u64(&cee_wake_sequence, 1u) + 1u;
#endif
    uint64_t none = 0u;
    if (ceesafe_atomic_cas_u64(&t->woken, none, sequence) == none) { /* the previous value: marked now */
        (void)ceesafe_atomic_add_u64(&exec->wakes, 1u); /* after the mark: an executor that sees it sees the mark */
    }
    cee_poke(exec);
}

static void cee_poke(cee_executor *exec) {
#if defined(CEE_FREESTANDING)
    ceesafe_env_wake(exec);
#elif defined(CEE_COSMOOS)
    cosmo_mutex_lock(&exec->wake_lock);
    exec->wake_pending = 1u;
    cosmo_cond_signal(&exec->wake_cond);
    if (exec->wake_pipe[1] >= 0) { /* ADR 0353: the executor may be in SYS_poll; a full pipe is a wake already */
        unsigned char byte = 1u;
        (void)cosmo_write(exec->wake_pipe[1], &byte, 1u);
    }
    cosmo_mutex_unlock(&exec->wake_lock);
#elif defined(_WIN32)
    if (exec->port != NULL) {
        (void)PostQueuedCompletionStatus(exec->port, 0, 0, NULL); /* ends its wait in the port */
    } else if (exec->wake_event != NULL) {
        (void)SetEvent(exec->wake_event);
    }
#else
    if (exec->wake_pipe[1] >= 0) {
        unsigned char byte = 1u;
        ssize_t written;
        do {
            written = write(exec->wake_pipe[1], &byte, 1u);
        } while (written < 0 && errno == EINTR); /* EAGAIN: the pipe is full, so a wake is already pending */
    }
#endif
}

static void cee_unpark(cee_task *t) {
    if (t->parked) {
        t->parked = false;
        if (t->prev != NULL) {
            t->prev->next = t->next;
        } else {
            cee_exec.parked = t->next;
        }
        if (t->next != NULL) {
            t->next->prev = t->prev;
        }
        t->prev = NULL;
        if (t->heap_index != 0u) {
            cee_heap_remove(t);
        }
        if (t->fd >= 0) {
            cee_exec.fd_count -= 1u;
#if defined(_WIN32)
            if (t->fd < CEE_SOCKET_BASE) {
                cee_exec.file_count -= 1u; /* a socket stays selected until the run ends: another task may wait on it */
            }
#elif !defined(CEE_FREESTANDING) && !defined(CEE_NO_REACTOR)
#if defined(CEE_EPOLL)
            /* Edge-triggered: an event already set `ready`. A wait that ends otherwise (cancelled, or due) leaves
               the descriptor known to block, and an event since is still in epoll: the next wait in epoll
               collects it, at most CEE_POLL_EVERY resumes away however busy the executor is (ADR 0191 §2.1,
               cee_exec_tasks), and it sets `ready` or readies the task that waits again. Setting `ready` here
               instead (0.78.0) made every read that loses a race, as an HTTP/2 connection's read loses to its
               streams' work, cost a failed system call at its next attempt (cee-proxy's F28). */
#endif
            cee_fd_detach(t);
#endif
        }
        if (t->on_wake) {
            if (t->link_prev != NULL) {
                t->link_prev->link_next = t->link_next;
            } else {
                cee_exec.wake_list = t->link_next;
            }
            if (t->link_next != NULL) {
                t->link_next->link_prev = t->link_prev;
            }
            t->link_next = NULL;
            t->link_prev = NULL;
        }
    }
    t->deadline = UINT64_MAX;
    t->fd = -1;
    t->on_scope = false;
    if (t->on_op) {
        t->on_op = false;
        t->channel_wait = false;
        cee_exec.op_count -= 1u;
    }
    if (t->on_wake) {
        t->on_wake = false;
        t->channel_wait = false;
        cee_exec.wake_count -= 1u;
    }
    cee_ready(t);
}

uint64_t ceesafe_async_now(void) {
#if defined(CEE_FREESTANDING)
    return ceesafe_env_now_ms();
#elif defined(_WIN32)
    /* The performance counter, in ms: GetTickCount64 moves once a system tick, about 15.6 ms (ADR 0148). */
    /* The counter's frequency is fixed at boot (QueryPerformanceFrequency's documentation): read once (ADR 0306
       §2.2). A race between threads writes the same value. */
    static uint64_t frequency;
    uint64_t f = ceesafe_atomic_load_ord_u64(&frequency, 0);
    if (f == 0u) {
        LARGE_INTEGER q;
        (void)QueryPerformanceFrequency(&q);
        f = (uint64_t)q.QuadPart;
        ceesafe_atomic_store_ord_u64(&frequency, f, 0);
    }
    LARGE_INTEGER counter;
    (void)QueryPerformanceCounter(&counter);
    uint64_t c = (uint64_t)counter.QuadPart;
    return c / f * 1000u + c % f * 1000u / f;
#elif defined(__linux__)
    /* CLOCK_BOOTTIME: it counts the time the system was suspended, which CLOCK_MONOTONIC does not: an idle limit or a
       timeout across a phone's sleep is the time that passed (ADR 0417). */
    struct timespec now;
    (void)clock_gettime(CLOCK_BOOTTIME, &now);
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
#else
    struct timespec now;
    (void)clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
#endif
}

/* The deadline `ms` milliseconds from now, for Timer.sleep, Async.timeout and Channel.recvTimeout: never early.
   ceesafe_async_now truncates to whole milliseconds, so the true now may be up to 1 ms past it, and the deadline is
   one further than now + ms (a wait that ends at a millisecond's boundary would otherwise end up to 1 ms early when
   another wake came just before it). 0 is now; saturated. The interpreter's virtual clock is exact: it adds nothing. */
uint64_t ceesafe_async_deadline(uint64_t ms) {
    uint64_t now = ceesafe_async_now();
    if (ms == 0u) {
        return now;
    }
    return ms >= UINT64_MAX - now ? UINT64_MAX : now + ms + 1u;
}

void ceesafe_async_wait_until(uint64_t deadline) {
    cee_task *t = cee_exec.current;
    if (t != NULL && deadline < t->deadline) {
        t->deadline = deadline;
    }
}

#if !defined(CEE_FREESTANDING)
void ceesafe_async_wait_writable(int32_t fd) {
    if (cee_exec.current != NULL) {
        cee_exec.current->fd = fd;
        cee_exec.current->fd_events = POLLOUT;
    }
}

void ceesafe_async_wait_readable(int32_t fd) {
    if (cee_exec.current != NULL) {
        cee_exec.current->fd = fd;
        cee_exec.current->fd_events = POLLIN;
    }
}

/* lib/std's AsyncFd (ADR 0183): 1 where the executor waits for any descriptor's readiness (a POSIX reactor: kqueue,
   epoll or poll), 0 where descriptors count as ready (Windows, which waits for sockets only; CosmoOS). */
int32_t ceesafe_async_fd_waits(void) {
#if !defined(_WIN32) && !defined(CEE_NO_REACTOR)
    return 1;
#elif defined(CEE_COSMOOS)
    return ceesafe_cosmoos_polls() ? 1 : 0; /* ADR 0353 */
#else
    return 0;
#endif
}

/* A descriptor the program closes itself, about to be closed (ADR 0183): its close epoch moves, so the edge-triggered
   reactor registers the number again if it is reused (c-backend.md §6). Nothing where there is no reactor. */
void ceesafe_async_fd_closing(int32_t fd) {
#if !defined(_WIN32) && !defined(CEE_NO_REACTOR)
    ceesafe_fd_closing(fd);
#else
    (void)fd;
#endif
}

/* ADR 0289: what this executor knows of `fd`, before an owner closes the number a crashed unit held. True if no task
   of a live unit waits on it: the dead unit's tasks parked on it are readied, and are dropped when taken to run, as
   any task of a dead unit is (ADR 0175 §2.2); the reactor forgets the number (epoll's registration, which a duplicate
   of the socket would otherwise keep alive under the old number; kqueue's changes not yet sent), so its next owner
   starts from an empty slot. False, and nothing changed, if a task of a live unit waits on it, or where there is no
   reactor (freestanding). On Windows the executor keeps no slot: a task parked on a socket id is found on the parked
   list, and once the id is closed cee_poll_sockets readies it ("closed while it waited"), so only a live waiter is
   looked for. */
bool ceesafe_async_fd_forget_dead(int32_t fd) {
#if defined(CEE_FREESTANDING) || (defined(CEE_NO_REACTOR) && !defined(_WIN32))
    (void)fd;
    return false;
#elif defined(_WIN32)
    if (fd < CEE_SOCKET_BASE) {
        return false;
    }
    for (cee_task *t = cee_exec.parked; t != NULL; t = t->next) {
        if (t->fd == fd && (t->unit == NULL || !cee_unit_dead(t->unit))) {
            return false;
        }
    }
    return true;
#else
    if (fd < 0) {
        return false;
    }
    if ((uint32_t)fd < cee_exec.slot_count) {
        cee_fd_slot *slot = &cee_exec.slots[fd];
        for (unsigned d = 0; d < 2u; d++) {
            for (cee_task *t = slot->head[d]; t != NULL; t = t->link_next) {
                if (t->unit == NULL || !cee_unit_dead(t->unit)) {
                    return false;
                }
            }
        }
        for (unsigned d = 0; d < 2u; d++) {
            while (slot->head[d] != NULL) {
                cee_unpark(slot->head[d]);
            }
        }
#if defined(CEE_EPOLL)
        if (slot->added && cee_exec.reactor >= 0) {
            (void)epoll_ctl(cee_exec.reactor, EPOLL_CTL_DEL, fd, NULL);
        }
#endif
        slot->added = false;
        slot->armed = 0u;
        slot->registered = 0u;
        slot->ready = 0u;
        slot->stream = false;
        slot->eof = false;
    }
#if defined(CEE_KQUEUE)
    /* Changes for the number not yet sent would reach whatever socket has it next. */
    int kept = 0;
    for (int k = 0; k < cee_exec.change_count; k++) {
        if (cee_exec.changes[k].ident != (uintptr_t)fd) {
            cee_exec.changes[kept++] = cee_exec.changes[k];
        }
    }
    cee_exec.change_count = kept;
#endif
    return true;
#endif
}

/* ADR 0289: the close epoch of `fd` when a closer of its stream is made (ceesafe_fd_epoch; on Windows, how many times
   the socket id was closed, ceesafe_socket_closes); 0 where there is none (freestanding), where
   ceesafe_host_closer_close_crashed never closes. */
uint32_t ceesafe_host_closer_epoch(int32_t fd) {
#if defined(CEE_FREESTANDING) || (defined(CEE_NO_REACTOR) && !defined(_WIN32))
    (void)fd;
    return 0u;
#elif defined(_WIN32)
    return fd < CEE_SOCKET_BASE ? 0u : ceesafe_socket_closes(fd);
#else
    return fd < 0 ? 0u : ceesafe_fd_epoch(fd);
#endif
}

/* ADR 0289: closes `fd`, the descriptor of a stream an isolated unit held when it crashed, whose closer holds `held`
   (a duplicate, ceesafe_host_handover_hold) and recorded `epoch` (the number's close epoch when the closer was made).
   1 if it was closed; 0 if it was left open: the number's epoch moved since (it was closed, and may be another
   socket's now), on Linux its inode is not the duplicate's, a task of a live unit waits on it, or the platform has
   no such check (freestanding); a negated errno if the duplicate cannot be read. On Windows the epoch is the id's
   count of closes in the socket table, checked again under the table's lock as the id is closed. The caller's
   `unsafe` guarantees the stream never left the dead unit (lib/std's StreamCloser.closeCrashed). */
int64_t ceesafe_host_closer_close_crashed(uint64_t held, int32_t fd, uint32_t epoch) {
#if defined(CEE_FREESTANDING) || (defined(CEE_NO_REACTOR) && !defined(_WIN32))
    (void)held;
    (void)fd;
    (void)epoch;
    return 0;
#elif defined(_WIN32)
    (void)held;
    if (fd < CEE_SOCKET_BASE) {
        return -(int64_t)EINVAL;
    }
    if (ceesafe_socket_closes(fd) != epoch || !ceesafe_async_fd_forget_dead(fd)) {
        return 0;
    }
    return ceesafe_socket_close_unmoved(fd, epoch);
#else
    if (fd < 0) {
        return -(int64_t)EINVAL;
    }
    if (ceesafe_fd_epoch(fd) != epoch) {
        return 0;
    }
#if defined(__linux__)
    struct stat mine;
    struct stat theirs;
    if (fstat((int)held, &theirs) != 0) {
        return -(int64_t)errno;
    }
    if (fstat(fd, &mine) != 0 || mine.st_dev != theirs.st_dev || mine.st_ino != theirs.st_ino) {
        return 0;
    }
#else
    (void)held; /* sockets report no inode here (macOS, the BSDs): the epoch is the check */
#endif
    if (!ceesafe_async_fd_forget_dead(fd)) {
        return 0;
    }
    (void)ceesafe_fd_close(fd); /* the epoch moves first; a close that fails (EINTR on Linux) still frees the number */
    return 1;
#endif
}

int64_t ceesafe_async_poll(const int32_t *fds, const uint32_t *events, uint32_t *ready, uint64_t count, int64_t timeout) {
#if defined(_WIN32)
    /* Sockets through WSAPoll; any other descriptor counts as ready (as the executor's). */
    WSAPOLLFD list[64];
    ULONG polled = 0;
    uint64_t index[64];
    int64_t others = 0;
    if (count > 64u) {
        count = 64u;
    }
    for (uint64_t k = 0; k < count; k++) {
        ready[k] = 0u;
        SOCKET s = fds[k] >= CEE_SOCKET_BASE ? (SOCKET)ceesafe_socket_handle(fds[k]) : INVALID_SOCKET;
        if (s == INVALID_SOCKET) {
            ready[k] = events[k] & 3u;
            others += ready[k] != 0u;
            continue;
        }
        list[polled].fd = s;
        list[polled].events = (SHORT)(((events[k] & 1u) != 0u ? POLLRDNORM : 0) | ((events[k] & 2u) != 0u ? POLLWRNORM : 0));
        list[polled].revents = 0;
        index[polled] = k;
        polled += 1u;
    }
    int n = 0;
    if (polled > 0u) {
        n = WSAPoll(list, polled, others > 0 ? 0 : (timeout < 0 ? -1 : (timeout > INT_MAX ? INT_MAX : (int)timeout)));
        for (ULONG j = 0; n > 0 && j < polled; j++) {
            SHORT r = list[j].revents;
            ready[index[j]] = ((r & (POLLRDNORM | POLLHUP | POLLERR | POLLNVAL)) != 0 ? 1u : 0u) |
                              ((r & (POLLWRNORM | POLLHUP | POLLERR | POLLNVAL)) != 0 ? 2u : 0u);
        }
    } else if (others == 0 && timeout > 0) {
        Sleep(timeout > INT_MAX ? INT_MAX : (DWORD)timeout);
    }
    return n < 0 ? -(int64_t)EIO : (int64_t)(n + others);
#elif defined(CEE_COSMOOS)
    /* No readiness on CosmoOS (ADR 0040): every descriptor is ready in the directions asked; with none, the timeout
       is slept. */
    (void)fds;
    int64_t n = 0;
    for (uint64_t k = 0; k < count; k++) {
        ready[k] = events[k] & 3u;
        n += ready[k] != 0u;
    }
    if (n == 0 && timeout > 0) {
        struct timespec pause = {(time_t)(timeout / 1000), (long)(timeout % 1000) * 1000000L};
        (void)nanosleep(&pause, NULL);
    }
    return n;
#else
    struct pollfd list[64];
    if (count > 64u) {
        count = 64u;
    }
    for (uint64_t k = 0; k < count; k++) {
        list[k].fd = fds[k];
        list[k].events = (short)(((events[k] & 1u) != 0u ? POLLIN : 0) | ((events[k] & 2u) != 0u ? POLLOUT : 0));
        list[k].revents = 0;
    }
    int n;
    do {
        n = poll(list, (nfds_t)count, timeout < 0 ? -1 : (timeout > INT_MAX ? INT_MAX : (int)timeout));
    } while (n < 0 && errno == EINTR);
    for (uint64_t k = 0; k < count; k++) {
        /* POLLNVAL (a descriptor closed meanwhile) is ready too, as on Windows above: the operation then fails at
           once, where a count with nothing ready would make the caller poll again for ever. */
        ready[k] = (list[k].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) != 0 ? 1u : 0u;
        ready[k] |= (list[k].revents & (POLLOUT | POLLHUP | POLLERR | POLLNVAL)) != 0 ? 2u : 0u;
    }
    return n < 0 ? -(int64_t)errno : (int64_t)n;
#endif
}

/* Writes at most PIPE_BUF bytes to `fd` if it is writable now: a count, 0 if it is not, or a negated errno.
 * A write of at most PIPE_BUF bytes to a descriptor poll reports writable does not block (POSIX write()), so this
 * honours lib/std's @effects(). Standard output is flushed first, so the output stays in order with Console's. */
int64_t ceesafe_async_write(int32_t fd, const uint8_t *bytes, uint64_t length) {
    if (fd == 1) {
        (void)fflush(stdout);
    } else if (fd == 2) {
        (void)fflush(stderr);
    }
#if defined(_WIN32)
    /* No readiness for console handles: the write is a step of at most PIPE_BUF bytes. */
    uint64_t step = length < PIPE_BUF ? length : PIPE_BUF;
    FILE *stream = fd == 2 ? stderr : stdout;
    size_t written = fwrite(bytes, 1u, (size_t)step, stream);
    (void)fflush(stream);
    return written == step ? (int64_t)step : -(int64_t)EIO;
#elif defined(CEE_COSMOOS)
    /* No readiness on CosmoOS (ADR 0040): the write is a step of at most PIPE_BUF bytes, which may block a moment. */
    uint64_t step = length < PIPE_BUF ? length : PIPE_BUF;
    ssize_t written;
    do {
        written = write(fd, bytes, (size_t)step);
    } while (written < 0 && errno == EINTR);
    return written < 0 ? -(int64_t)errno : (int64_t)written;
#else
    struct pollfd p = {fd, POLLOUT, 0};
    int ready;
    do {
        ready = poll(&p, 1, 0);
    } while (ready < 0 && errno == EINTR);
    if (ready < 0) {
        return -(int64_t)errno;
    }
    /* macOS's poll cannot wait on a character device such as /dev/null: it reports POLLNVAL for a descriptor that is
       open (F_GETFD succeeds). A write to such a device does not wait for readiness, so it is a step as on CosmoOS;
       a descriptor that is closed is still EPIPE. */
    bool unpollable = (p.revents & POLLNVAL) != 0 && fcntl(fd, F_GETFD) != -1;
    if (!unpollable && (ready == 0 || (p.revents & POLLOUT) == 0)) {
        if ((p.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
            return -(int64_t)EPIPE;
        }
        return 0;
    }
    uint64_t step = length < PIPE_BUF ? length : PIPE_BUF;
    ssize_t written;
    do {
        written = write(fd, bytes, (size_t)step);
    } while (written < 0 && errno == EINTR);
    return written < 0 ? -(int64_t)errno : (int64_t)written;
#endif
}
#endif /* the console and descriptors */

#if !defined(CEE_FREESTANDING)
/* ---- Task-local values (ADR 0366; lib/std's TaskLocal) ----
 * A list of bindings, each a TaskLocal.scope's record in the frame that runs the scope, innermost first. The running
 * task's is its own (`locals`); outside a task, the thread's below, which an Async.blocking body is given for the call
 * (its task's list, which outlives the call: the task waits for it). Only lib/std reads and writes the records. */
static _Thread_local void *cee_locals_outside;

static void *cee_locals_now(void) { return cee_exec.current != NULL ? cee_exec.current->locals : cee_locals_outside; }

void *ceesafe_task_locals(void) { return cee_locals_now(); }

void ceesafe_task_locals_set(void *head) {
    if (cee_exec.current != NULL) {
        cee_exec.current->locals = head;
    } else {
        cee_locals_outside = head;
    }
}
#endif

static void cee_task_init(cee_task *t, void *frame, ceesafe_scope *scope, const ceesafe_frame_info *info) {
    ceesafe_mem_set(t, 0, sizeof *t);
    t->frame = frame;
    t->scope = scope;
    t->deadline = UINT64_MAX;
    t->shield_deadline = UINT64_MAX;
    t->fd = -1;
    t->info = info;
#if !defined(CEE_FREESTANDING)
    t->budget = ceesafe_budget_retain(); /* a task is made under its maker's budget (ADR 0170) */
    t->unit = cee_exec.current != NULL ? cee_exec.current->unit : NULL; /* and in its unit (ADR 0175) */
    t->locals = cee_locals_now(); /* and with its maker's task-local values (ADR 0366) */
#endif
}

/* ---- What a cancellation visits (ADR 0062): each scope's children that run on its worker, and each task's scopes. ----
 * Kept by the scope's owner, on its worker: a child joins when it is started and leaves when it returns; a scope joins
 * its owner's list with its first child and leaves when it is done. A spawnSend child, which may run elsewhere, is
 * not listed: a visit that meets a shared scope walks every parked task instead (§3.3). */
static void cee_scope_own(ceesafe_scope *scope) {
    cee_task *owner = (cee_task *)scope->owner;
    if (!scope->listed && owner != NULL) {
        scope->listed = true;
        scope->outer = owner->owned;
        owner->owned = scope;
    }
}

static void cee_scope_disown(ceesafe_scope *scope) {
    if (!scope->listed) {
        return;
    }
    cee_task *owner = (cee_task *)scope->owner;
    ceesafe_scope **at = &owner->owned;
    while (*at != NULL && *at != scope) {
        at = (ceesafe_scope **)&(*at)->outer;
    }
    if (*at == scope) {
        *at = (ceesafe_scope *)scope->outer;
    }
    scope->listed = false;
    scope->outer = NULL;
}

static void cee_child_link(ceesafe_scope *scope, cee_task *t) {
    cee_task *first = (cee_task *)scope->children;
    t->listed = true;
    t->sibling_prev = NULL;
    t->sibling_next = first;
    if (first != NULL) {
        first->sibling_prev = t;
    }
    scope->children = t;
}

static void cee_child_unlink(cee_task *t) {
    if (!t->listed) {
        return;
    }
    if (t->sibling_prev != NULL) {
        t->sibling_prev->sibling_next = t->sibling_next;
    } else {
        t->scope->children = t->sibling_next;
    }
    if (t->sibling_next != NULL) {
        t->sibling_next->sibling_prev = t->sibling_prev;
    }
    t->sibling_next = NULL;
    t->sibling_prev = NULL;
    t->listed = false;
}

static void *cee_spawn(ceesafe_scope *scope, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                       void *(*allocate)(size_t size, size_t align), void (*release)(void *p, size_t size, size_t align),
                       const ceesafe_frame_info *info, bool send) {
    /* A task set's owner is fixed when it starts (ADR 0053 §3.3): the task that awaits it. A function the set was
       passed to may spawn from another task (a child of a race in the body); cancelling that task does not reach
       the set's children. */
#if !defined(CEE_FREESTANDING)
    bool isolated = cee_isolate_pending.on; /* `set.spawnIsolated` asked for it just before (ADR 0175) */
    void *crashed = cee_isolate_pending.crashed;
    size_t crashed_size = cee_isolate_pending.size;
    uint64_t bound = cee_isolate_pending.bound; /* `set.spawnIsolatedBound` (ADR 0186) */
    cee_isolate_pending.on = false;
    cee_isolate_pending.crashed = NULL;
    cee_isolate_pending.bound = 0u;
    cee_isolate_last = 0u;
    if (cee_exec.current != NULL && cee_exec.current->unit != NULL) {
        send = false; /* a unit's tasks stay on its worker: a trap ends them where they are (ADR 0175 §3) */
    }
#endif
    if (!scope->set && scope->owner != cee_exec.current) {
        cee_scope_disown(scope); /* listed under the task that owned it until now (ADR 0062) */
        scope->owner = cee_exec.current; /* before its first child, which other workers may read it from */
    }
    if (scope->oom && !scope->set) {
#if !defined(CEE_FREESTANDING)
        if (crashed != NULL) ceesafe_platform_free(crashed);
#endif
        return NULL; /* the scope already failed to start a child: it starts no more */
    }
    size_t block_size = CEE_TASK_HEAD + frame_size;
#if defined(CEE_FREESTANDING)
    if (allocate == NULL) {
        cee_out_of_memory(); /* no system heap: the checker allows only Async.scopeIn here (ADR 0039) */
    }
    unsigned char *block = (unsigned char *)allocate(block_size, _Alignof(cee_max_align_t));
#else
    unsigned char *block = allocate != NULL ? (unsigned char *)allocate(block_size, _Alignof(cee_max_align_t))
                                            : (unsigned char *)ceesafe_alloc(block_size, CEE_ALLOC_SYSTEM);
#endif
    if (block == NULL) {
#if !defined(CEE_FREESTANDING)
        if (crashed != NULL) ceesafe_platform_free(crashed);
#endif
        if (scope->set) {
            ((ceesafe_task_set *)(void *)scope)->oom = true; /* the set goes on (ADR 0053 §3.2) */
            return NULL;
        }
        scope->oom = true;
        cee_cancel_scope(scope); /* the children already started stop (type-system.md §40.5) */
        return NULL;
    }
    cee_task *t = (cee_task *)(void *)block;
    cee_task_init(t, block + CEE_TASK_HEAD, scope, info);
    t->resume.child = resume;
    t->release = release;
    t->block_size = block_size;
#if !defined(CEE_FREESTANDING)
    if (scope->set) {
        /* A set's child may outlive the TaskLocal scope it was spawned in, never the set: it has the values the set's
           owner had when the set began (ADR 0366 §2.3). */
        t->locals = ((ceesafe_task_set *)(void *)scope)->locals;
    }
    if (isolated && scope->set) {
        cee_unit_begin(t, crashed, crashed_size, bound); /* without memory for it, the child is an ordinary one */
    } else if (crashed != NULL) {
        ceesafe_platform_free(crashed);
    }
#endif
    if (send && !scope->shared) {
        scope->shared = true; /* before its first child can run elsewhere: its state changes under the lock from now */
    }
    cee_scope_lock(scope);
    scope->live += 1u;
    cee_scope_unlock(scope);
    cee_scope_own(scope);
    if (send) {
        t->unpublished = true; /* queued by ceesafe_async_publish once its frame is initialised */
    } else {
        cee_child_link(scope, t); /* it runs on this worker (ADR 0062) */
        cee_ready(t);
    }
    return t->frame;
}

void *ceesafe_async_spawn(ceesafe_scope *scope, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                          void *(*allocate)(size_t size, size_t align), void (*release)(void *p, size_t size, size_t align),
                          const ceesafe_frame_info *info) {
    return cee_spawn(scope, frame_size, resume, allocate, release, info, false);
}

#if !defined(CEE_FREESTANDING)
void *ceesafe_async_spawn_send(ceesafe_scope *scope, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                               void *(*allocate)(size_t size, size_t align),
                               void (*release)(void *p, size_t size, size_t align), const ceesafe_frame_info *info) {
    bool workers = cee_exec.run != NULL && cee_exec.run->workers > 1u;
    return cee_spawn(scope, frame_size, resume, allocate, release, info, workers); /* one worker: spawn */
}

void ceesafe_async_publish(void *frame) {
    cee_task *t = (cee_task *)(void *)((unsigned char *)frame - CEE_TASK_HEAD);
    if (!t->unpublished) {
        return; /* spawned on this worker: already ready */
    }
    t->unpublished = false;
    cee_run *run = cee_exec.run;
    ceesafe_mutex_lock(run->lock);
    t->next = NULL;
    if (run->queue_tail != NULL) {
        run->queue_tail->next = t;
    } else {
        run->queue_head = t;
    }
    run->queue_tail = t;
    (void)ceesafe_atomic_add_u32(&run->queued, 1u);
    ceesafe_mutex_unlock(run->lock);
    cee_run_poke(run); /* an idle worker takes it; this one does too, when it has nothing ready */
}
#endif /* work stealing */

/* ---- AsyncSignal (ADR 0039): raised from anywhere, waited on by one task. ----
 * raise sets `raised`, then takes the waiting task (swapping `task` to 0) and wakes it, `busy` while it does, so
 * that a task which lost the race to take itself back waits until the raise no longer touches it before it returns
 * (its frame, and the task, may end once it does). */
typedef struct {
    uint64_t raised;
    uint64_t task;
    uint64_t executor;
    uint64_t busy;
} cee_signal;

/* Waits until no raise is waking this task: a few instructions, on another processor or in an interrupt. */
static void cee_signal_settle(cee_signal *s) {
    while (ceesafe_atomic_load_u64(&s->busy) != 0u) {
    }
}

bool ceesafe_async_signal_take(void *signal) {
    cee_signal *s = (cee_signal *)signal;
    if (ceesafe_atomic_swap_u64(&s->raised, 0u) != 0u) {
        return true;
    }
    cee_task *t = cee_exec.current;
    uint64_t me = (uint64_t)(uintptr_t)t;
    cee_open_wake_pipe(); /* a raise only pokes: it never touches the queues, as it may be an interrupt's */
    ceesafe_atomic_store_u64(&s->executor, (uint64_t)(uintptr_t)&cee_exec);
    ceesafe_atomic_store_u64(&s->task, me);
    if (ceesafe_atomic_swap_u64(&s->raised, 0u) != 0u) {
        if (ceesafe_atomic_swap_u64(&s->task, 0u) == me) {
            return true; /* raised meanwhile, and no raise holds this task */
        }
        cee_signal_settle(s); /* a raise holds it and wakes it: run again, then take */
        ceesafe_atomic_store_u64(&s->raised, 1u); /* the raise this took, for that take */
    }
    if (!t->on_wake) {
        t->on_wake = true;
        t->channel_wait = true; /* a cancellation wakes it too (type-system.md §40.7) */
        cee_exec.wake_count += 1u;
    }
    return false;
}

void ceesafe_async_signal_forget(void *signal) {
    cee_signal *s = (cee_signal *)signal;
    uint64_t me = (uint64_t)(uintptr_t)cee_exec.current;
    if (ceesafe_atomic_cas_u64(&s->task, me, 0u) != me) {
        cee_signal_settle(s); /* a raise took it (and stays raised), or it was not waiting */
    }
}

void ceesafe_async_signal_raise(void *signal) {
    cee_signal *s = (cee_signal *)signal;
    ceesafe_atomic_store_u64(&s->busy, 1u);
    ceesafe_atomic_store_u64(&s->raised, 1u);
    cee_task *t = (cee_task *)(uintptr_t)ceesafe_atomic_swap_u64(&s->task, 0u);
    if (t != NULL) {
        cee_wake_task((cee_executor *)(uintptr_t)ceesafe_atomic_load_u64(&s->executor), t);
    }
    ceesafe_atomic_store_u64(&s->busy, 0u);
}

bool ceesafe_async_claim_failure(ceesafe_scope *scope) {
    cee_scope_lock(scope);
    bool first = !scope->failed;
    scope->failed = true;
    cee_scope_unlock(scope);
    return first;
}

void ceesafe_async_start(ceesafe_scope *scope, ceesafe_task_slot *slot, void *frame,
                         bool (*resume)(void *frame, ceesafe_scope *scope), const ceesafe_frame_info *info) {
    cee_task *t = (cee_task *)(void *)slot;
    scope->owner = cee_exec.current;
    cee_task_init(t, frame, scope, info);
    t->resume.child = resume;
    t->embedded = true;
    scope->live += 1u;
    cee_scope_own(scope);
    cee_child_link(scope, t);
    cee_ready(t);
}

void ceesafe_async_cancel(ceesafe_scope *scope) {
    if (ceesafe_atomic_load_u32(&scope->cancelled) == 0u) {
        cee_cancel_scope(scope);
    }
}

/* 0 if the current task runs on, 1 if it is cancelled, 2 if its shield's time is up (type-system.md §40.7). */
uint32_t ceesafe_async_status(void) {
    cee_task *t = cee_exec.current;
    if (t == NULL) {
        return 0u;
    }
    if (t->shields > 0u) {
        return ceesafe_async_now() >= t->shield_deadline ? 2u : 0u;
    }
    return cee_cancelled(t) ? 1u : 0u;
}

/* Async.shield(ms, …): cancellation is ignored inside, for at most `ms` milliseconds (type-system.md §40.7). */
void ceesafe_async_shield_enter(uint64_t ms) {
    cee_task *t = cee_exec.current;
    if (t->shields == 0u) {
        uint64_t now = ceesafe_async_now();
        t->shield_deadline = ms > UINT64_MAX - now ? UINT64_MAX : now + ms;
    }
    t->shields += 1u;
}

void ceesafe_async_shield_leave(void) {
    cee_task *t = cee_exec.current;
    t->shields -= 1u;
    if (t->shields == 0u) {
        t->shield_deadline = UINT64_MAX;
    }
}

static void cee_wake_waiters(void) {
    cee_task *t = cee_exec.parked;
    while (t != NULL) {
        cee_task *next = t->next;
#if !defined(CEE_FREESTANDING)
        (void)ceesafe_atomic_add_ord_u64(&cee_cancel_visited, 1u, 0);
#endif
        bool cancellable = t->on_op ? t->channel_wait : (!t->on_wake || t->channel_wait);
        /* Only a task the cancellation reaches (bug B5): any other would retry its wait and park again, a system call
           and a reactor change each, for every cancellation, so a server with n idle connections paid O(n) per race. */
        if (!t->on_scope && cancellable && cee_cancelled(t)) { /* a worker's wait, an operation being cancelled, not */
#if !defined(CEE_FREESTANDING)
            (void)ceesafe_atomic_add_ord_u64(&cee_cancel_woken, 1u, 0);
#endif
            cee_unpark(t);
            /* Unparking can ready others: kqueue's change queue, when full, is flushed and readies what is ready
               (bug B4). If that took `next` off the parked list, its links are the ready list's now: start again
               from the head. Every restart follows an unpark, and nothing parks during the walk, so it ends. */
            if (next != NULL && !next->parked) {
                next = cee_exec.parked;
            }
        }
        t = next;
    }
}

/* A parked task that a cancellation reaches runs again, to see it: as cee_wake_waiters decides, for one task. */
static void cee_unpark_cancelled(cee_task *t) {
#if !defined(CEE_FREESTANDING)
    (void)ceesafe_atomic_add_ord_u64(&cee_cancel_visited, 1u, 0);
#endif
    if (!t->parked || t->on_scope) {
        return; /* running or ready: it sees the cancellation at its next check; waiting for its scope: its children */
    }
    bool cancellable = t->on_op ? t->channel_wait : (!t->on_wake || t->channel_wait);
    if (cancellable && cee_cancelled(t)) {
#if !defined(CEE_FREESTANDING)
        (void)ceesafe_atomic_add_ord_u64(&cee_cancel_woken, 1u, 0);
#endif
        cee_unpark(t);
    }
}

/* ADR 0062 §3.2: a cancelled scope's children, and the scopes they own, depth first, without recursion in C. A
   scope's children and a task's scopes change only when tasks run, and none runs during the visit; unparking moves a
   task between the executor's lists, never between these. A shared scope's children may be parked unlisted, here or
   on other workers: meeting one, the visit ends with today's walk (§3.3). */
static void cee_cancel_visit(ceesafe_scope *root) {
    bool shared = root->shared;
    ceesafe_scope *s = root;
    cee_task *t = (cee_task *)s->children;
    for (;;) {
        if (t != NULL) {
            cee_unpark_cancelled(t);
            if (t->owned != NULL) {
                s = t->owned; /* down: the task's innermost scope */
                shared = shared || s->shared;
                t = (cee_task *)s->children;
            } else {
                t = t->sibling_next;
            }
            continue;
        }
        if (s == root) {
            break;
        }
        if (s->outer != NULL) {
            s = (ceesafe_scope *)s->outer; /* across: the owner's next scope */
            shared = shared || s->shared;
            t = (cee_task *)s->children;
            continue;
        }
        cee_task *owner = (cee_task *)s->owner; /* up: the owner's scopes are done; on to its next sibling */
        s = owner->scope;
        t = owner->sibling_next;
    }
    if (shared) {
        cee_wake_waiters();
    }
}

static void cee_open_wake_pipe(void) {
#if defined(CEE_FREESTANDING)
    /* the environment's ceesafe_env_wake needs nothing opened */
#elif defined(CEE_COSMOOS)
    /* the executor's wake_lock and wake_cond are ready from cee_exec_begin */
#elif defined(_WIN32)
    if (cee_exec.wake_event == NULL) {
        cee_exec.wake_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    }
#else
    if (cee_exec.wake_pipe[0] < 0) {
        int fds[2];
        if (pipe(fds) == 0) {
            /* Non-blocking: a full pipe already says "wake up", and a busy worker drains it only when it waits. */
            (void)fcntl(fds[0], F_SETFL, fcntl(fds[0], F_GETFL) | O_NONBLOCK);
            (void)fcntl(fds[1], F_SETFL, fcntl(fds[1], F_GETFL) | O_NONBLOCK);
            (void)fcntl(fds[0], F_SETFD, FD_CLOEXEC); /* not a child's (ADR 0173 §3.2) */
            (void)fcntl(fds[1], F_SETFD, FD_CLOEXEC);
            cee_exec.wake_pipe[0] = fds[0];
            cee_exec.wake_pipe[1] = fds[1];
        }
    }
#endif
}

#if !defined(CEE_FREESTANDING)
/* ---- Async.blocking's threads (ADR 0094) ----
 * Each Async.run has a pool of worker threads for its blocking calls, shared by its workers (ADR 0038). A call takes an
 * idle worker, or starts one; there is no bound on calls at once, since a bound could deadlock bodies that wait on each
 * other. A worker idle for CEE_POOL_IDLE_MS ends, and its record goes on `retired`, which the next call's start or the
 * run's end joins and frees. The pool lives in ceesafe_async_run's frame and ends with it: every blocking call has
 * finished by then (a wait is not cancelled, type-system.md §40.4), so its end waits only for idle workers to leave. */
#ifndef CEE_POOL_IDLE_MS
#define CEE_POOL_IDLE_MS 10000u
#endif

#if defined(_WIN32)
typedef SRWLOCK cee_bpool_lock;
typedef CONDITION_VARIABLE cee_bpool_cond;
#elif defined(CEE_COSMOOS)
typedef cosmo_mutex_t cee_bpool_lock;
typedef cosmo_cond_t cee_bpool_cond;
#else
typedef pthread_mutex_t cee_bpool_lock;
typedef pthread_cond_t cee_bpool_cond;
#endif

typedef struct cee_bpool_worker {
    struct cee_bpool *pool;
    cee_thread *thread;            /* set under the pool's lock, read by whoever joins it */
    void *(*body)(void *);         /* the call it runs, or NULL while idle */
    void *arg;
    void *locals;                   /* the calling task's task-local values, for the call (ADR 0366 §2.4) */
    struct cee_bpool_worker *next;  /* on `idle` or `retired` */
    cee_bpool_cond cv;              /* signalled when it is given a call, or the pool stops */
} cee_bpool_worker;

typedef struct cee_bpool {
    cee_bpool_lock lock;
    cee_bpool_cond ended;           /* a worker left while the pool was stopping */
    cee_bpool_worker *idle;         /* waiting for a call, the last parked first */
    cee_bpool_worker *retired;      /* left: to join and free */
    uint32_t live;                 /* started and not yet left */
    bool stop;
    uint64_t idle_ms;
} cee_bpool;

static void cee_bpool_lock_init(cee_bpool_lock *m) {
#if defined(_WIN32)
    InitializeSRWLock(m);
#elif defined(CEE_COSMOOS)
    *m = (cosmo_mutex_t)COSMO_MUTEX_INIT;
#else
    (void)pthread_mutex_init(m, NULL);
#endif
}

static void cee_bpool_cond_init(cee_bpool_cond *c) {
#if defined(_WIN32)
    InitializeConditionVariable(c);
#elif defined(CEE_COSMOOS)
    *c = (cosmo_cond_t)COSMO_COND_INIT;
#else
    (void)pthread_cond_init(c, NULL);
#endif
}

static void cee_bpool_cond_destroy(cee_bpool_cond *c) {
#if !defined(_WIN32) && !defined(CEE_COSMOOS)
    (void)pthread_cond_destroy(c);
#else
    (void)c;
#endif
}

static void cee_bpool_acquire(cee_bpool *p) {
#if defined(_WIN32)
    AcquireSRWLockExclusive(&p->lock);
#elif defined(CEE_COSMOOS)
    cosmo_mutex_lock(&p->lock);
#else
    (void)pthread_mutex_lock(&p->lock);
#endif
}

static void cee_bpool_release(cee_bpool *p) {
#if defined(_WIN32)
    ReleaseSRWLockExclusive(&p->lock);
#elif defined(CEE_COSMOOS)
    cosmo_mutex_unlock(&p->lock);
#else
    (void)pthread_mutex_unlock(&p->lock);
#endif
}

static void cee_bpool_signal(cee_bpool_cond *c) {
#if defined(_WIN32)
    WakeConditionVariable(c);
#elif defined(CEE_COSMOOS)
    cosmo_cond_signal(c);
#else
    (void)pthread_cond_signal(c);
#endif
}

/* Waits on `c` under the pool's lock, at most `ms` milliseconds (0: no limit). It may return early: callers recheck. */
static void cee_bpool_wait(cee_bpool *p, cee_bpool_cond *c, uint64_t ms) {
#if defined(_WIN32)
    (void)SleepConditionVariableSRW(c, &p->lock, ms == 0u ? INFINITE : (DWORD)ms, 0);
#elif defined(CEE_COSMOOS)
    if (ms == 0u) {
        cosmo_cond_wait(c, &p->lock);
    } else {
        (void)cosmo_cond_timedwait(c, &p->lock, (unsigned long long)ms * 1000000ull);
    }
#else
    if (ms == 0u) {
        (void)pthread_cond_wait(c, &p->lock);
    } else {
        /* pthread_cond_timedwait counts on the realtime clock: a jump of it only moves when an idle worker ends, which
           the caller decides on the monotonic clock. */
        struct timespec until;
        (void)clock_gettime(CLOCK_REALTIME, &until);
        until.tv_sec += (time_t)(ms / 1000u);
        until.tv_nsec += (long)(ms % 1000u) * 1000000L;
        if (until.tv_nsec >= 1000000000L) {
            until.tv_sec += 1;
            until.tv_nsec -= 1000000000L;
        }
        (void)pthread_cond_timedwait(c, &p->lock, &until);
    }
#endif
}

static void cee_bpool_init(cee_bpool *p) {
    cee_bpool_lock_init(&p->lock);
    cee_bpool_cond_init(&p->ended);
    p->idle = NULL;
    p->retired = NULL;
    p->live = 0u;
    p->stop = false;
    uint64_t ms = ceesafe_platform_config("CEESAFE_BLOCKING_IDLE_MS"); /* tests shorten it */
    p->idle_ms = ms != 0u ? ms : (uint64_t)CEE_POOL_IDLE_MS;
}

/* A worker: runs the calls it is given; leaves when it has been idle for idle_ms, or the pool stops. */
static void *cee_bpool_main(void *arg) {
    cee_bpool_worker *w = (cee_bpool_worker *)arg;
    cee_bpool *p = w->pool;
    cee_bpool_acquire(p);
    for (;;) {
        uint64_t since = ceesafe_async_now();
        while (w->body == NULL && !p->stop) {
            uint64_t idle = ceesafe_async_now() - since;
            if (idle >= p->idle_ms) {
                break;
            }
            cee_bpool_wait(p, &w->cv, p->idle_ms - idle);
        }
        if (w->body == NULL) {
            /* Idle too long, or the pool stops: off the idle list, onto the retired one. */
            cee_bpool_worker **at = &p->idle;
            while (*at != NULL && *at != w) {
                at = &(*at)->next;
            }
            if (*at == w) {
                *at = w->next;
            }
            w->next = p->retired;
            p->retired = w;
            p->live -= 1u;
            if (p->stop) {
                cee_bpool_signal(&p->ended);
            }
            cee_bpool_release(p);
            return NULL;
        }
        void *(*body)(void *) = w->body;
        void *body_arg = w->arg;
        cee_locals_outside = w->locals; /* the task waits for the call, so its values outlive it (ADR 0366 §2.4) */
        cee_bpool_release(p);
        cee_next_workers = 0u; /* as a thread of its own: no Async.runWorkers left over from an earlier body */
        (void)body(body_arg);  /* ends with ceesafe_async_blocking_finish */
        cee_locals_outside = NULL;
        cee_bpool_acquire(p);
        w->body = NULL;
        w->arg = NULL;
        w->next = p->idle;
        p->idle = w;
    }
}

/* Joins and frees the workers that have left; the list was taken from the pool under its lock. */
static void cee_bpool_join(cee_bpool_worker *w) {
    while (w != NULL) {
        cee_bpool_worker *next = w->next;
        ceesafe_thread_join(w->thread);
        cee_bpool_cond_destroy(&w->cv);
        ceesafe_free(w, CEE_ALLOC_SYSTEM);
        w = next;
    }
}

/* Gives body(arg) to an idle worker, or to a new one; false if neither can be had. */
static bool cee_bpool_give(cee_bpool *p, void *(*body)(void *), void *arg, void *locals) {
    cee_bpool_acquire(p);
    cee_bpool_worker *left = p->retired;
    p->retired = NULL;
    cee_bpool_worker *w = p->idle;
    if (w != NULL) {
        p->idle = w->next;
        w->next = NULL;
        w->body = body;
        w->arg = arg;
        w->locals = locals;
        cee_bpool_signal(&w->cv);
        cee_bpool_release(p);
        cee_bpool_join(left);
        return true;
    }
    cee_bpool_release(p);
    cee_bpool_join(left);
    w = (cee_bpool_worker *)ceesafe_alloc(sizeof *w, CEE_ALLOC_SYSTEM);
    if (w == NULL) {
        return false;
    }
    w->pool = p;
    w->thread = NULL;
    w->body = body;
    w->arg = arg;
    w->locals = locals;
    w->next = NULL;
    cee_bpool_cond_init(&w->cv);
    /* Under the lock: the worker takes it first thing, so it runs only once its record is complete. */
    cee_bpool_acquire(p);
    cee_thread *t = ceesafe_thread_start(cee_bpool_main, w);
    if (t == NULL) {
        cee_bpool_release(p);
        cee_bpool_cond_destroy(&w->cv);
        ceesafe_free(w, CEE_ALLOC_SYSTEM);
        return false;
    }
    w->thread = t;
    p->live += 1u;
    cee_bpool_release(p);
    return true;
}

/* The run's end: every call has finished; the idle workers are told to leave, and all are joined and freed. */
static void cee_bpool_end(cee_bpool *p) {
    cee_bpool_acquire(p);
    p->stop = true;
    for (cee_bpool_worker *w = p->idle; w != NULL; w = w->next) {
        cee_bpool_signal(&w->cv);
    }
    while (p->live > 0u) {
        cee_bpool_wait(p, &p->ended, 0u);
    }
    cee_bpool_worker *left = p->retired;
    p->retired = NULL;
    cee_bpool_release(p);
    cee_bpool_join(left);
    cee_bpool_cond_destroy(&p->ended);
#if !defined(_WIN32) && !defined(CEE_COSMOOS)
    (void)pthread_mutex_destroy(&p->lock);
#endif
}

void ceesafe_async_blocking_start(ceesafe_blocking *b, void *(*body)(void *), void *arg) {
    cee_open_wake_pipe();
    b->task = cee_exec.current;
    b->executor = &cee_exec;
    b->thread = NULL; /* unused since ADR 0094: workers belong to the run's pool */
    ceesafe_atomic_store_u32(&b->done, 0u);
    if (cee_exec.pool != NULL && cee_bpool_give(cee_exec.pool, body, arg, cee_locals_now())) {
        return;
    }
    /* No worker: at once, here (as Thread.both, type-system.md §38.6), with a scratch stack of its own. */
    (void)ceesafe_scratch_aside(body, arg);
}

/* `done`: 0 running; 1 the result is written and the worker is waking the task; 2 the worker no longer touches `b`.
 * Without a join (ADR 0094 §2.3), 2 is what keeps the task's frame, which holds `b`, alive until the worker is out. */
void ceesafe_async_blocking_finish(ceesafe_blocking *b) {
    cee_executor *executor = (cee_executor *)b->executor;
    cee_task *task = (cee_task *)b->task;
    ceesafe_atomic_store_u32(&b->done, 1u);
    cee_wake_task(executor, task);
    ceesafe_atomic_store_u32(&b->done, 2u);
}

bool ceesafe_async_blocking_ready(ceesafe_blocking *b) {
    uint32_t done = ceesafe_atomic_load_u32(&b->done);
    if (done != 0u) {
        /* At 1 the wake has happened and the worker is leaving cee_wake_task: the wait a join made before. */
        while (done != 2u) {
#if defined(_WIN32)
            (void)SwitchToThread();
#elif !defined(CEE_COSMOOS)
            (void)sched_yield(); /* CosmoOS has none in its libc: the loop retries (ADR 0040) */
#endif
            done = ceesafe_atomic_load_u32(&b->done);
        }
        return true;
    }
    cee_task *t = cee_exec.current;
    if (!t->on_wake) {
        t->on_wake = true;
        cee_exec.wake_count += 1u;
    }
    return false;
}
#endif /* Async.blocking */

/* ---- Frame stacks (ADR 0056): the frames of awaits on a cycle, last in, first out, per task. ---- */

#define CEE_CHUNK_SIZE ((size_t)16384u)
#define CEE_CHUNK_POOL 64u

typedef struct cee_chunk {
    struct cee_chunk *below; /* the chunk under it in its task's stack, or the next in the executor's pool */
    size_t size;             /* the bytes after the header */
    size_t used;             /* the bytes in use, from the first after the header */
} cee_chunk;

#define CEE_CHUNK_HEAD ((sizeof(cee_chunk) + _Alignof(cee_max_align_t) - 1u) / _Alignof(cee_max_align_t) * _Alignof(cee_max_align_t))

#if !defined(CEE_FREESTANDING)
static unsigned char *cee_chunk_data(cee_chunk *chunk) { return (unsigned char *)chunk + CEE_CHUNK_HEAD; }

/* A chunk of at least `size` bytes: the executor's, or new; NULL if none can be had. */
static cee_chunk *cee_take_chunk(size_t size) {
    cee_chunk **link = &cee_exec.chunks;
    while (*link != NULL) {
        cee_chunk *chunk = *link;
        if (chunk->size >= size) {
            *link = chunk->below;
            cee_exec.chunk_count -= 1u;
            chunk->used = 0;
            return chunk;
        }
        link = &chunk->below;
    }
    size_t bytes = size > CEE_CHUNK_SIZE ? size : CEE_CHUNK_SIZE;
    cee_chunk *chunk = (cee_chunk *)ceesafe_alloc(CEE_CHUNK_HEAD + bytes, CEE_ALLOC_SYSTEM);
    if (chunk == NULL) {
        return NULL;
    }
    chunk->size = bytes;
    chunk->used = 0;
    return chunk;
}

/* A chunk no task uses: kept for the next, or freed past the pool's size. */
static void cee_give_chunk(cee_chunk *chunk) {
    if (cee_exec.chunk_count >= CEE_CHUNK_POOL) {
        ceesafe_free(chunk, CEE_ALLOC_SYSTEM);
        return;
    }
    chunk->below = cee_exec.chunks;
    cee_exec.chunks = chunk;
    cee_exec.chunk_count += 1u;
}

void *ceesafe_async_stack_push(size_t size, size_t align) {
    cee_task *t = cee_exec.current;
    if (align == 0u) {
        align = 1u;
    }
    cee_chunk *top = t->stack;
    if (top != NULL) {
        size_t at = (top->used + align - 1u) / align * align;
        if (at + size <= top->size) {
            top->used = at + size;
            return cee_chunk_data(top) + at;
        }
    }
    /* The data starts max_align_t-aligned, which every frame's alignment fits. */
    cee_chunk *chunk = cee_take_chunk(size);
    if (chunk == NULL) {
        ceesafe_panic(CEE_PANIC_FRAME_STACK, CEE_LOC("ceesafe_rt_async.c", 0u, 0u));
    }
    chunk->below = top;
    chunk->used = size;
    t->stack = chunk;
    return cee_chunk_data(chunk);
}

void ceesafe_async_stack_pop(void *frame) {
    cee_task *t = cee_exec.current;
    cee_chunk *top = t->stack;
    top->used = (size_t)((unsigned char *)frame - cee_chunk_data(top));
    if (top->used == 0u) {
        t->stack = top->below; /* its first frame: the chunk goes back to the executor */
        cee_give_chunk(top);
    }
}

static void cee_free_chunks(void) {
    while (cee_exec.chunks != NULL) {
        cee_chunk *chunk = cee_exec.chunks;
        cee_exec.chunks = chunk->below;
        ceesafe_free(chunk, CEE_ALLOC_SYSTEM);
    }
    cee_exec.chunk_count = 0;
}
#endif

/* ---- Task sets (ADR 0053): a scope with a limit, spawned into while it runs by the task that owns it. ---- */

_Static_assert(sizeof(ceesafe_task_set) <= 104, "lib/core's TaskSetRecord holds a task set");

void ceesafe_async_set_init(void *set, uint32_t limit, void *error) {
    ceesafe_task_set *s = (ceesafe_task_set *)set;
    ceesafe_mem_set(s, 0, sizeof *s);
    s->scope.set = true;
    s->scope.owner = cee_exec.current; /* the task that awaits the set, which the body runs in */
    s->limit = limit == 0u ? 1u : limit;
    s->error = error;
#if !defined(CEE_FREESTANDING)
    s->locals = cee_locals_now(); /* what its children have (ADR 0366 §2.3) */
#endif
}

#if !defined(CEE_FREESTANDING)
/* ---- Isolated tasks (ADR 0175; type-system.md §40.10) ----
 * A unit is an isolated child of a task set and every task made under it. A trap in one of its tasks, with nothing
 * of C's on the stack above the executor and outside a critical section, ends the unit: its tasks never run again,
 * what it held is leaked and counted, the locks it held are poisoned and released, and its set is told. */
typedef struct cee_unit_lock {
    uint32_t kind;  /* 1 a Mutex's platform lock, 2 an AsyncMutex's token channel */
    void *lock;
    uint32_t *flag; /* its poison mark (ceesafe_atomic_*) */
} cee_unit_lock;

typedef struct cee_unit {
    uint64_t id;
    struct cee_unit *outer; /* the unit its root was made in, or NULL */
    cee_task *root;
    bool dead;
    uint32_t critical;      /* Critical guards held by its tasks: a trap then ends the process */
    void *budget;           /* what it holds: its own record, or its maker's where a block's size cannot be told */
    bool counted;           /* budget is its own */
    void *crashed;          /* the Result<void, E> its set is given, copied when it was started */
    size_t crashed_size;
    cee_unit_lock *locks;   /* held by its tasks and by those of the units inside it */
    uint32_t lock_count;
    uint32_t lock_capacity;
    uint64_t bound_ms;      /* `spawnIsolatedBound`: how long one resume of its tasks may run (ADR 0186), or 0 */
    uint64_t bound_in_force; /* bound_ms, or the nearest outer unit's, or 0: kept so a resume walks nothing (ADR 0304 §2.3) */
    struct cee_stack *paused; /* the stacks of its tasks that are paused (ADR 0189 §2.3), linked by `next` */
} cee_unit;

/* A set's isolated children: how many trapped, and where each is reported. */
typedef struct cee_set_isolation {
    uint64_t crashes;
    uint64_t missed;
    void *watch; /* a Channel<TaskCrash>, one count of it held; or NULL */
} cee_set_isolation;

/* lib/core's TaskCrash. */
typedef struct cee_task_crash {
    uint64_t task;
    uint64_t leaked;
    uint32_t kind;
} cee_task_crash;

static uint64_t cee_unit_ids;     /* ceesafe_atomic_* */
static uint32_t cee_isolate_installed; /* ceesafe_atomic_*: 0, 1 while ceesafe_panic_isolate is written, 2 once it is */
static uint64_t cee_crashes;      /* the process's, ceesafe_atomic_* */
static uint64_t cee_leaked;

/* ADR 0290: this thread's live units by id, for Isolation.given, which a maker calls after its child may already have
   run (spawnIsolated waits for room). A unit's tasks stay on the thread that began it (ADR 0175 §10), where it also
   ends or crashes. Open addressing with linear probing, at most half full; a unit that finds no room is not indexed,
   and `given` then leaves it as it is. */
static _Thread_local cee_unit **cee_units;
static _Thread_local uint32_t cee_units_capacity; /* 0, or a power of two */
static _Thread_local uint32_t cee_units_count;

static uint32_t cee_units_home(uint64_t id, uint32_t capacity) {
    return (uint32_t)((id * 0x9E3779B97F4A7C15ull) >> 32) & (capacity - 1u);
}

static void cee_units_put(cee_unit *u) {
    if ((cee_units_count + 1u) * 2u > cee_units_capacity) {
        uint32_t capacity = cee_units_capacity == 0u ? 64u : cee_units_capacity * 2u;
        cee_unit **grown = (cee_unit **)ceesafe_platform_alloc_zeroed((size_t)capacity * sizeof *grown);
        if (grown == NULL) {
            return;
        }
        for (uint32_t k = 0; k < cee_units_capacity; k++) {
            if (cee_units[k] != NULL) {
                uint32_t j = cee_units_home(cee_units[k]->id, capacity);
                while (grown[j] != NULL) {
                    j = (j + 1u) & (capacity - 1u);
                }
                grown[j] = cee_units[k];
            }
        }
        if (cee_units != NULL) {
            ceesafe_platform_free(cee_units);
        }
        cee_units = grown;
        cee_units_capacity = capacity;
    }
    uint32_t k = cee_units_home(u->id, cee_units_capacity);
    while (cee_units[k] != NULL) {
        k = (k + 1u) & (cee_units_capacity - 1u);
    }
    cee_units[k] = u;
    cee_units_count += 1u;
}

/* The place of unit `id` in the index, or UINT32_MAX. */
static uint32_t cee_units_at(uint64_t id) {
    if (cee_units_capacity == 0u) {
        return UINT32_MAX;
    }
    uint32_t k = cee_units_home(id, cee_units_capacity);
    while (cee_units[k] != NULL) {
        if (cee_units[k]->id == id) {
            return k;
        }
        k = (k + 1u) & (cee_units_capacity - 1u);
    }
    return UINT32_MAX;
}

static cee_unit *cee_units_find(uint64_t id) {
    uint32_t k = cee_units_at(id);
    return k == UINT32_MAX ? NULL : cee_units[k];
}

/* Takes unit `id` out, shifting back the entries after it that its place had pushed on. */
static void cee_units_remove(uint64_t id) {
    uint32_t hole = cee_units_at(id);
    if (hole == UINT32_MAX) {
        return;
    }
    uint32_t mask = cee_units_capacity - 1u;
    cee_units[hole] = NULL;
    cee_units_count -= 1u;
    if (cee_units_count == 0u) {
        /* A thread with no live units holds no index: a worker of Async.runWorkers ends with none, and its
           thread-local table would otherwise be lost with it. */
        ceesafe_platform_free(cee_units);
        cee_units = NULL;
        cee_units_capacity = 0u;
        return;
    }
    for (uint32_t j = (hole + 1u) & mask; cee_units[j] != NULL; j = (j + 1u) & mask) {
        uint32_t home = cee_units_home(cee_units[j]->id, cee_units_capacity);
        if (((j - home) & mask) >= ((j - hole) & mask)) {
            cee_units[hole] = cee_units[j];
            cee_units[j] = NULL;
            hole = j;
        }
    }
}

static bool cee_unit_dead(const cee_unit *u) {
    for (; u != NULL; u = u->outer) {
        if (u->dead) {
            return true;
        }
    }
    return false;
}

static void cee_isolate_panic(const ceesafe_panic_info *info) {
#if defined(CEE_COSMOOS) /* no longjmp (ADR 0330 §2.3): the trap goes on to end the process */
    (void)info;
#else
    cee_task *t = cee_exec.current;
    if (cee_exec.jump == NULL || t == NULL || t->unit == NULL) {
        return; /* not a task of a unit, or not on the thread that runs it */
    }
    if (t->unit->critical != 0u || ceesafe_entry_depth() != cee_exec.jump_depth) {
        return; /* in a critical section, or with C's frames between the executor and here (§2.3) */
    }
    ceesafe_panic_info told = *info;
    told.isolated_task = t->unit->id;
    cee_exec.crash_kind = info->kind;
    ceesafe_panic_notify(&told);
    longjmp(*cee_exec.jump, 1);
#endif
}

/* Makes `t`, a set's new child, the root of a unit of its own, whose tasks may run `bound` ms between waits (ADR 0186;
   0: the program's bound). */
static void cee_unit_begin(cee_task *t, void *crashed, size_t crashed_size, uint64_t bound) {
    cee_unit *u = (cee_unit *)ceesafe_platform_alloc_zeroed(sizeof *u);
    if (u == NULL) {
        if (crashed != NULL) ceesafe_platform_free(crashed);
        return;
    }
    void *copy = crashed; /* the unit's from now */
    u->id = ceesafe_atomic_add_u64(&cee_unit_ids, 1u) + 1u;
    u->outer = t->unit;
    u->root = t;
    u->crashed = copy;
    u->crashed_size = crashed_size;
    u->bound_ms = bound;
    u->bound_in_force = bound != 0u ? bound : (u->outer != NULL ? u->outer->bound_in_force : 0u);
    void *own = ceesafe_budget_make(UINT64_MAX); /* inside its maker's, with no bound of its own */
    if (own != NULL) {
        ceesafe_budget_release(t->budget);
        t->budget = own;
        u->counted = true;
    }
    u->budget = t->budget;
    if (u->counted) {
        /* Its root's block (its task and frame, its captures in it) was allocated before its budget was: the unit's
           now, counted if it crashes (ADR 0290 §2.1). */
        ceesafe_budget_note(own, (uint64_t)t->block_size);
    }
    t->unit = u;
    cee_units_put(u);
    /* The panic path's hook, written once: units begun on two workers at once would race on it otherwise (a
       ThreadSanitizer report with ADR 0189's check under Async.runWorkers). The first writes it; the others wait
       until it is written, so every thread with a unit sees it. */
    if (ceesafe_atomic_cas_u32(&cee_isolate_installed, 0u, 1u) == 0u) {
        ceesafe_panic_isolate = cee_isolate_panic;
        ceesafe_atomic_store_u32(&cee_isolate_installed, 2u);
    } else {
        while (ceesafe_atomic_load_u32(&cee_isolate_installed) != 2u) {
        }
    }
    (void)ceesafe_atomic_add_u32(&ceesafe_units_live, 1u);
    cee_isolate_last = u->id;
}

static void cee_unit_forget_lock(cee_unit *u, void *lock) {
    for (uint32_t i = u->lock_count; i > 0u; i--) {
        if (u->locks[i - 1u].lock == lock) {
            u->locks[i - 1u] = u->locks[u->lock_count - 1u];
            u->lock_count -= 1u;
            return;
        }
    }
}

/* A unit whose root returned: nothing of it is left. */
static void cee_unit_end(cee_unit *u) {
    cee_units_remove(u->id);
    if (u->locks != NULL) ceesafe_platform_free(u->locks);
    if (u->crashed != NULL) ceesafe_platform_free(u->crashed);
    ceesafe_platform_free(u);
    (void)ceesafe_atomic_add_u32(&ceesafe_units_live, UINT32_MAX); /* minus one */
}

/* The unit of `t`, which trapped: dead from now, its locks poisoned and released, its set told. Its record, like
   everything it held, stays. */
static void cee_unit_crash(cee_task *t) {
    cee_unit *u = t->unit;
    u->dead = true;
    cee_units_remove(u->id); /* its record stays, but nothing is given to it any more (ADR 0290) */
    uint64_t leaked = u->counted ? ceesafe_budget_held_of(u->budget) : 0u;
    /* What the unit reaches stays live, and is counted at the end (ADR 0175 amendment 2): from its root's block,
       and from the task that trapped, which may be under it. */
    ceesafe_alloc_dead_root(u->root);
    if (t != u->root) {
        ceesafe_alloc_dead_root(t);
    }
#if defined(CEE_LSAN)
    /* The same roots, for LeakSanitizer: an ignored block is one of its roots, so what the unit reaches is not
       reported at exit, and every other leak still is (amendment 3). */
    __lsan_ignore_object(u->root);
    if (t != u->root) {
        __lsan_ignore_object(t);
    }
#endif
    (void)ceesafe_atomic_add_u64(&cee_crashes, 1u);
    (void)ceesafe_atomic_add_u64(&cee_leaked, leaked);
    for (uint32_t i = 0; i < u->lock_count; i++) {
        cee_unit_lock held = u->locks[i];
        for (cee_unit *outer = u->outer; outer != NULL; outer = outer->outer) {
            cee_unit_forget_lock(outer, held.lock); /* released here, once */
        }
        ceesafe_atomic_store_u32(held.flag, 1u);
        if (held.kind == 1u) {
            ceesafe_mutex_unlock(held.lock);
        } else {
            uint32_t status = 0;
            uint64_t epoch = 0;
            uint8_t *slot = (uint8_t *)ceesafe_chan_begin_send(held.lock, &status, &epoch);
            if (status == 0u) {
                *slot = 0u;
                ceesafe_chan_end_send(held.lock); /* the token back: whoever waits for the lock finds it poisoned */
            }
        }
    }
    u->lock_count = 0u;
    /* Its set, which is outside the unit: the root counts as returned with the error it was started with. */
    cee_task *root = u->root;
    ceesafe_scope *scope = root->scope;
    ceesafe_task_set *set = (ceesafe_task_set *)(void *)scope;
    if (u->crashed != NULL && ceesafe_async_claim_failure(scope)) {
        memcpy(set->error, u->crashed, u->crashed_size);
    }
    cee_set_isolation *told = (cee_set_isolation *)set->isolation;
    if (told != NULL) {
        told->crashes += 1u;
        if (told->watch != NULL) {
            uint32_t status = 0;
            uint64_t epoch = 0;
            cee_task_crash *slot = (cee_task_crash *)ceesafe_chan_begin_send(told->watch, &status, &epoch);
            if (status == 0u) {
                slot->task = u->id;
                slot->leaked = leaked;
                slot->kind = cee_exec.crash_kind;
                ceesafe_chan_end_send(told->watch);
            } else {
                told->missed += 1u; /* full, or closed: never waited for */
            }
        }
    }
    cee_child_gone(root, true);
}

static cee_set_isolation *cee_set_isolating(ceesafe_task_set *s) {
    if (s->isolation == NULL) {
        s->isolation = ceesafe_platform_alloc_zeroed(sizeof(cee_set_isolation));
    }
    return (cee_set_isolation *)s->isolation;
}

/* `set.spawnIsolated` (lib/core): the start that follows on this thread, with no await between, makes its child the
   root of a unit, whose set is given the `size` bytes at `crashed` (a Result<void, E>) if it traps.
   ceesafe_async_isolated_last is that unit's id, or 0 if the start made none. */
void ceesafe_async_isolate_next(void *set, const void *crashed, uint64_t size) {
    (void)cee_set_isolating((ceesafe_task_set *)set);
    if (cee_isolate_pending.crashed != NULL) {
        ceesafe_platform_free(cee_isolate_pending.crashed); /* a start that never came */
    }
    void *copy = size != 0u ? ceesafe_platform_alloc((size_t)size) : NULL;
    if (copy != NULL) {
        memcpy(copy, crashed, (size_t)size);
    }
    cee_isolate_pending.on = size == 0u || copy != NULL; /* without the copy, the child is an ordinary one */
    cee_isolate_pending.crashed = copy;
    cee_isolate_pending.size = (size_t)size;
}

uint64_t ceesafe_async_isolated_last(void) { return cee_isolate_last; }

/* ---- A bound on running without waiting (ADR 0186; type-system.md §40.11) ----
 * A build with -DCEE_POLLS=1 has polls (ceesafe/rt.h's CEE_POLL) at its loop headers and at the entry of the
 * functions that may recurse. Each thread that runs an executor's loop is in the registry below, with a slot the
 * monitor thread reads: the epoch of the resume it runs, raised at each, and that resume's bound. A monitor that
 * sees the same epoch for longer than the bound sets the thread's poll word to it; the next poll ends the task, if it
 * is an isolated unit's, or counts it. The slot is the thread's own, apart from the executor, which a nested
 * Async.run saves and restores by value. Without CEE_POLLS only the bounds are recorded: Async.runBound answers
 * false, and nothing is started. */
static uint64_t cee_run_bound_ms;   /* atomic: Async.runBound's bound, 0 for none */
static uint32_t cee_run_bound_mode; /* atomic: 0 RunBound.Count, 1 RunBound.Panic */
static uint64_t cee_overruns;       /* atomic: Async.overruns() */

uint64_t ceesafe_async_overruns(void) { return ceesafe_atomic_load_u64(&cee_overruns); }

/* Slices (ADR 0189; type-system.md §40.11): Async.runSlice's slice, and Async.pauses(). */
static uint64_t cee_run_slice_ms;   /* atomic: 0 for none */
static uint64_t cee_pauses;         /* atomic */

uint64_t ceesafe_async_pauses(void) { return ceesafe_atomic_load_u64(&cee_pauses); }

#if defined(CEE_POLLS)
#if defined(CEE_COSMOOS)
#error "CEE_POLLS: CosmoOS has no monitor thread (ADR 0186 §3)"
#endif
typedef struct cee_bound_slot {
    /* atomic: the resume running and its bound, in one word so that the monitor never pairs one resume's epoch with
       another's bound and a resume is one store (ADR 0304 §2.3): CEE_STAMP_EPOCH, never 0 once one has run, and
       CEE_STAMP_BOUND in ms, 0 while no bounded task runs. */
    uint64_t stamp;
    uint32_t excused;       /* atomic: the epoch whose overrun was counted and let go on (RunBound.Count) */
    uint64_t overdue_since; /* atomic: when the monitor first saw that resume, written with the word */
    uint32_t seen_epoch;    /* the monitor's, under cee_bound_lock: the epoch it saw last, and when */
    uint64_t seen_at;
    uint32_t depth;         /* this thread's own: its executor loops running (a nested Async.run is one more) */
    uint64_t slice;         /* this thread's own: the slice of the resume it runs (ADR 0189), 0 for none */
    uint32_t *word;         /* this thread's ceesafe_poll_word, which the monitor sets */
    uint32_t io_reactor;    /* atomic: the reactor of the sliced resume running, for the monitor's poll (ADR 0203) */
    uint32_t io_epoch;      /* atomic: that resume's epoch, 0 while no sliced resume runs */
    uint32_t io_flagged;    /* the monitor's, under cee_bound_lock: the epoch it last ended for readiness */
    uint32_t io_seen;       /* the monitor's, under cee_bound_lock: the sliced epoch it saw on its last look */
    struct cee_bound_slot *next; /* the registry, under cee_bound_lock */
} cee_bound_slot;

static _Thread_local cee_bound_slot cee_bound;

/* A bound past 2^32 - 1 ms (about 49 days) is kept as that, which no resume reaches. */
static inline uint64_t cee_stamp(uint32_t epoch, uint64_t bound) {
    return (uint64_t)epoch | ((bound > 0xFFFFFFFFu ? (uint64_t)0xFFFFFFFFu : bound) << 32);
}
#define CEE_STAMP_EPOCH(stamp) ((uint32_t)((stamp) & 0xFFFFFFFFu))
#define CEE_STAMP_BOUND(stamp) ((stamp) >> 32)
static cee_bound_slot *cee_bound_slots;
static uint64_t cee_bound_min;      /* atomic: the smallest bound in force, which paces the monitor */
static uint64_t cee_bound_tick;     /* atomic: one more each time the monitor wakes (ADR 0306 §2.1) */
static uint32_t cee_bound_started;  /* atomic: the monitor thread runs */
#if defined(_WIN32)
static SRWLOCK cee_bound_lock = SRWLOCK_INIT;
static void cee_bound_lock_take(void) { AcquireSRWLockExclusive(&cee_bound_lock); }
static void cee_bound_lock_give(void) { ReleaseSRWLockExclusive(&cee_bound_lock); }
#else
static pthread_mutex_t cee_bound_lock = PTHREAD_MUTEX_INITIALIZER;
static void cee_bound_lock_take(void) { (void)pthread_mutex_lock(&cee_bound_lock); }
static void cee_bound_lock_give(void) { (void)pthread_mutex_unlock(&cee_bound_lock); }
#endif

/* ---- Slices: a resume of an isolated task on a stack of its own, paused past its slice (ADR 0189) ----
 * With Async.runSlice in force, the executor's outermost loop runs each resume of a task of an isolated unit on a stack
 * from its pool: the stack's own loop (cee_slice_main) resumes the task over the jump point a trap returns to, on that
 * stack, and switches back with the result. A poll past the slice that may pause (cee_bound_poll_slow) switches back
 * with the task's frames left where they are; the task is put at the back of the ready queue and, when its turn comes,
 * the executor switches to its stack again and the poll returns. The switch is a routine per architecture below, or
 * Windows' fibers. A target with neither has no slice: Async.runSlice answers false. */
#if defined(_WIN64)
#define CEE_SLICE_FIBERS 1
#elif !defined(_WIN32) && (defined(__aarch64__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
#define CEE_SLICE_SWITCH 1
#endif

#if defined(CEE_SLICE_FIBERS) || defined(CEE_SLICE_SWITCH)
#define CEE_SLICES 1
static int cee_resume_isolated(cee_task *t);
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CEE_SLICE_ASAN 1
#endif
#if __has_feature(thread_sanitizer)
#define CEE_SLICE_TSAN 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) && !defined(CEE_SLICE_ASAN)
#define CEE_SLICE_ASAN 1
#endif
#if defined(__SANITIZE_THREAD__) && !defined(CEE_SLICE_TSAN)
#define CEE_SLICE_TSAN 1
#endif
#if defined(CEE_SLICE_ASAN)
/* AddressSanitizer is told of each switch, or it takes the other stack's frames for errors (ADR 0189 §2.6). */
void __sanitizer_start_switch_fiber(void **fake_stack_save, const void *bottom, size_t size);
void __sanitizer_finish_switch_fiber(void *fake_stack_save, const void **bottom_old, size_t *size_old);
void __asan_unpoison_memory_region(void const volatile *addr, size_t size);
#endif
#if defined(CEE_SLICE_TSAN)
/* ThreadSanitizer is too, or a switch looks like a race with itself. */
void *__tsan_get_current_fiber(void);
void *__tsan_create_fiber(unsigned flags);
void __tsan_destroy_fiber(void *fiber);
void __tsan_switch_to_fiber(void *fiber, unsigned flags);
#endif
#if defined(CEE_SLICE_SWITCH)
#include <sys/mman.h>
#if defined(__linux__) && defined(__x86_64__)
#include <sys/syscall.h>
#endif
#endif

#define CEE_SLICE_STACK ((size_t)8u << 20) /* each stack's address space, as the C backend's thread stack (§2.5) */
#define CEE_SLICE_KEPT 16u                 /* free stacks an executor keeps */
#define CEE_STACK_RESUME 0u                /* runs one task's resumes, switching back after each (ADR 0189 §2.2) */
#define CEE_STACK_LOOP 1u                  /* runs the executor's loop itself (ADR 0304 §2.1) */

typedef struct cee_stack {
    struct cee_stack *next; /* the executor's free stacks, or its unit's paused ones */
    cee_task *task;         /* the task whose resume it runs */
    uint8_t mode;           /* what it runs from its start: CEE_STACK_RESUME, or CEE_STACK_LOOP (ADR 0304 §2.1) */
    bool dirty;             /* left with frames on it: started again (cee_slice_reset) before it is used */
    int result;             /* that resume's end: 1 returned, 0 waits, -1 trapped, 2 paused */
    uint32_t slices;        /* the slices this resume has used (§2.3, step 2) */
    uint64_t ran;           /* the ms this resume has run over its slices, measured at each pause (ADR 0193) */
    uint64_t since;         /* when its current slice began: the clock read as it was resumed */
#if defined(CEE_SLICE_FIBERS)
    void *fiber;
#else
    void *sp;               /* its saved stack pointer while it does not run */
    unsigned char *map;     /* its mapping: a guard page below the stack */
    size_t map_size;
#endif
    const void *bottom;     /* the stack's lowest usable address and its size, for AddressSanitizer */
    size_t size;
#if defined(CEE_SLICE_ASAN)
    void *fake;             /* ASan's fake frames of this side while it does not run */
#endif
#if defined(CEE_SLICE_TSAN)
    void *tsan;
#endif
} cee_stack;

/* The executor's side, for its outermost loop on this thread (a nested Async.run never slices: §2.3). */
static _Thread_local struct {
    cee_stack *free;        /* stacks no task holds */
    uint32_t free_count;
    cee_stack *running;     /* the stack the running resume is on, or NULL */
    /* ADR 0304 §2.1: the stack the outermost loop runs on while a slice is in force, NULL while it runs on the thread's
       own; what a new loop instance starts with; and what passes from one stack to the loop that switched to it. */
    cee_stack *loop;
    cee_task *root;         /* cee_exec_tasks' arguments, for each loop instance */
    uint64_t cancel_at;
    cee_task *pending;      /* a task that paused on the loop's stack, which the new loop requeues first */
    void *outer_budget;     /* the loop's state around the resume running on its stack, for that requeue */
    jmp_buf *outer_jump;
    int32_t outer_depth;
    int handed;             /* a continued resume's end, handed to the loop that continued it */
    cee_stack *ended;       /* the stack the run ended on */
    bool from_home;         /* the next arrival on a loop's stack comes from the thread's own */
    bool no_loop;           /* no stack could be had for the loop: it stays on the thread's own until the run ends */
#if defined(CEE_SLICE_FIBERS)
    void *fiber;            /* the executor's own fiber */
    bool converted;         /* made a fiber by the runtime, which makes it a thread again when its loop ends */
#else
    void *sp;               /* the executor's saved stack pointer while a stack runs */
    void *left;             /* where a dying side's is put; nothing reads it */
#endif
#if defined(CEE_SLICE_ASAN)
    void *fake;
    const void *bottom;     /* the executor's own stack, learnt at the first switch */
    size_t size;
#endif
#if defined(CEE_SLICE_TSAN)
    void *tsan;
#endif
} cee_slice;

#if defined(CEE_SLICE_SWITCH)
/* The switch (§2.6): saves the callee-saved registers on the current stack, stores its stack pointer through `save`,
 * loads `load` and restores the registers saved there. A new stack starts with a frame of the same shape whose return
 * goes to cee_slice_boot, which calls cee_slice_main with the stack's record, kept in a callee-saved register. */
void cee_slice_switch(void **save, void *load);
void cee_slice_boot(void);
__attribute__((visibility("hidden"), used)) void cee_slice_main(cee_stack *s);
#if defined(__APPLE__)
#define CEE_SLICE_SYM(name) "_" #name
#define CEE_SLICE_HIDE(name) ".private_extern _" #name "\n"
#define CEE_SLICE_TYPE(name) ""
#else
#define CEE_SLICE_SYM(name) #name
#define CEE_SLICE_HIDE(name) ".hidden " #name "\n"
#define CEE_SLICE_TYPE(name) ".type " #name ", %function\n"
#endif
#if defined(__aarch64__)
/* x19-x28, x29 (fp), x30 (lr), d8-d15: AAPCS64's callee-saved registers; on Apple x18 is the platform's, untouched. */
__asm__(".text\n"
        ".p2align 2\n"
        ".globl " CEE_SLICE_SYM(cee_slice_switch) "\n" CEE_SLICE_HIDE(cee_slice_switch) CEE_SLICE_TYPE(cee_slice_switch)
        CEE_SLICE_SYM(cee_slice_switch) ":\n"
        "    sub sp, sp, #176\n"
        "    stp x19, x20, [sp, #0]\n"
        "    stp x21, x22, [sp, #16]\n"
        "    stp x23, x24, [sp, #32]\n"
        "    stp x25, x26, [sp, #48]\n"
        "    stp x27, x28, [sp, #64]\n"
        "    stp x29, x30, [sp, #80]\n"
        "    stp d8, d9, [sp, #96]\n"
        "    stp d10, d11, [sp, #112]\n"
        "    stp d12, d13, [sp, #128]\n"
        "    stp d14, d15, [sp, #144]\n"
        "    mov x9, sp\n"
        "    str x9, [x0]\n"
        "    mov sp, x1\n"
        "    ldp x19, x20, [sp, #0]\n"
        "    ldp x21, x22, [sp, #16]\n"
        "    ldp x23, x24, [sp, #32]\n"
        "    ldp x25, x26, [sp, #48]\n"
        "    ldp x27, x28, [sp, #64]\n"
        "    ldp x29, x30, [sp, #80]\n"
        "    ldp d8, d9, [sp, #96]\n"
        "    ldp d10, d11, [sp, #112]\n"
        "    ldp d12, d13, [sp, #128]\n"
        "    ldp d14, d15, [sp, #144]\n"
        "    add sp, sp, #176\n"
        "    ret\n"
        ".p2align 2\n"
        ".globl " CEE_SLICE_SYM(cee_slice_boot) "\n" CEE_SLICE_HIDE(cee_slice_boot) CEE_SLICE_TYPE(cee_slice_boot)
        CEE_SLICE_SYM(cee_slice_boot) ":\n"
        "    mov x0, x19\n"
        "    bl " CEE_SLICE_SYM(cee_slice_main) "\n"
        "    brk #0\n");
#define CEE_SLICE_FRAME 176u
#else
/* rbx, rbp, r12-r15, and the SSE and x87 control words: System V's callee-saved state. */
__asm__(".text\n"
        ".p2align 4\n"
        ".globl " CEE_SLICE_SYM(cee_slice_switch) "\n" CEE_SLICE_HIDE(cee_slice_switch) CEE_SLICE_TYPE(cee_slice_switch)
        CEE_SLICE_SYM(cee_slice_switch) ":\n"
        "    pushq %rbp\n"
        "    pushq %rbx\n"
        "    pushq %r12\n"
        "    pushq %r13\n"
        "    pushq %r14\n"
        "    pushq %r15\n"
        "    subq $8, %rsp\n"
        "    stmxcsr (%rsp)\n"
        "    fnstcw 4(%rsp)\n"
        "    movq %rsp, (%rdi)\n"
        "    movq %rsi, %rsp\n"
        "    ldmxcsr (%rsp)\n"
        "    fldcw 4(%rsp)\n"
        "    addq $8, %rsp\n"
        "    popq %r15\n"
        "    popq %r14\n"
        "    popq %r13\n"
        "    popq %r12\n"
        "    popq %rbx\n"
        "    popq %rbp\n"
        "    ret\n"
        ".p2align 4\n"
        ".globl " CEE_SLICE_SYM(cee_slice_boot) "\n" CEE_SLICE_HIDE(cee_slice_boot) CEE_SLICE_TYPE(cee_slice_boot)
        CEE_SLICE_SYM(cee_slice_boot) ":\n"
        "    movq %rbx, %rdi\n"
        "    call " CEE_SLICE_SYM(cee_slice_main) "\n"
        "    ud2\n");
#define CEE_SLICE_FRAME 64u
#endif
#endif

/* Whether this thread can switch stacks. Linux on x86-64 with Intel's shadow stack on cannot: the switch keeps no
   shadow stack (§2.6). */
static bool cee_slice_possible(void) {
#if defined(CEE_SLICE_SWITCH) && defined(__linux__) && defined(__x86_64__)
    unsigned long features = 0;
    if (syscall(SYS_arch_prctl, 0x5005 /* ARCH_SHSTK_STATUS */, &features) == 0 && (features & 1u) != 0u) {
        return false;
    }
#endif
    return true;
}

static void cee_slice_main_loop(cee_stack *s);
static void cee_slice_loop_main(cee_stack *s);

/* A stack's start: the loop its mode names. */
static void cee_slice_start(cee_stack *s) {
    if (s->mode == CEE_STACK_LOOP) {
        cee_slice_loop_main(s);
    } else {
        cee_slice_main_loop(s);
    }
}

#if defined(CEE_SLICE_FIBERS)
static VOID CALLBACK cee_slice_fiber(LPVOID record) { cee_slice_start((cee_stack *)record); }
#else
void cee_slice_main(cee_stack *s) { cee_slice_start(s); }
#endif

#if defined(CEE_SLICE_SWITCH)
/* The frame a stack starts from: the switch's saved registers, returning to cee_slice_boot with the stack's record. */
static void cee_slice_frame(cee_stack *s) {
    uintptr_t top = ((uintptr_t)s->map + s->map_size) & ~(uintptr_t)15u;
    uint64_t *frame = (uint64_t *)(top - CEE_SLICE_FRAME);
    ceesafe_mem_set(frame, 0, CEE_SLICE_FRAME);
#if defined(__aarch64__)
    frame[0] = (uint64_t)(uintptr_t)s;                     /* x19 */
    frame[11] = (uint64_t)(uintptr_t)&cee_slice_boot;      /* x30: the switch returns there */
#else
    ((uint32_t *)(void *)frame)[0] = 0x1F80u;              /* MXCSR: every exception masked, round to nearest */
    ((uint16_t *)(void *)frame)[2] = 0x037Fu;              /* the x87 control word's default */
    frame[5] = (uint64_t)(uintptr_t)s;                     /* rbx */
    frame[7] = (uint64_t)(uintptr_t)&cee_slice_boot;       /* the switch's return */
#endif
    s->sp = frame;
}
#endif

/* A new stack that runs `mode` from its start, or NULL if none can be had (a resume then runs on the executor's stack
   and is never paused; a loop runs on the thread's own stack, ADR 0189's way). */
static cee_stack *cee_slice_make(uint8_t mode) {
    cee_stack *s = (cee_stack *)ceesafe_platform_alloc_zeroed(sizeof *s);
    if (s == NULL) {
        return NULL;
    }
    s->mode = mode;
#if defined(CEE_SLICE_FIBERS)
    if (cee_slice.fiber == NULL) {
        if (IsThreadAFiber()) {
            cee_slice.fiber = GetCurrentFiber();
        } else {
            cee_slice.fiber = ConvertThreadToFiberEx(NULL, FIBER_FLAG_FLOAT_SWITCH);
            cee_slice.converted = cee_slice.fiber != NULL;
        }
        if (cee_slice.fiber == NULL) {
            ceesafe_platform_free(s);
            return NULL;
        }
    }
    s->fiber = CreateFiberEx(64u * 1024u, CEE_SLICE_STACK, FIBER_FLAG_FLOAT_SWITCH, cee_slice_fiber, s);
    if (s->fiber == NULL) {
        ceesafe_platform_free(s);
        return NULL;
    }
    s->bottom = NULL; /* fibers: AddressSanitizer on Windows is not run */
    s->size = 0u;
#else
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    if (page == 0u || page > 65536u) {
        page = 65536u;
    }
    int flags = MAP_PRIVATE | MAP_ANON;
#if defined(MAP_NORESERVE)
    flags |= MAP_NORESERVE;
#endif
    void *map = mmap(NULL, CEE_SLICE_STACK + page, PROT_READ | PROT_WRITE, flags, -1, 0);
    if (map == MAP_FAILED) {
        ceesafe_platform_free(s);
        return NULL;
    }
    if (mprotect(map, page, PROT_NONE) != 0) { /* the guard: an overflow ends the process, as on the thread's stack */
        (void)munmap(map, CEE_SLICE_STACK + page);
        ceesafe_platform_free(s);
        return NULL;
    }
    s->map = (unsigned char *)map;
    s->map_size = CEE_SLICE_STACK + page;
    s->bottom = s->map + page;
    s->size = CEE_SLICE_STACK;
    cee_slice_frame(s);
#endif
#if defined(CEE_SLICE_TSAN)
    if (cee_slice.tsan == NULL) {
        cee_slice.tsan = __tsan_get_current_fiber();
    }
    s->tsan = __tsan_create_fiber(0u);
#endif
    return s;
}

static void cee_slice_destroy(cee_stack *s) {
#if defined(CEE_SLICE_TSAN)
    __tsan_destroy_fiber(s->tsan);
#endif
#if defined(CEE_SLICE_FIBERS)
    if (s->fiber != NULL) {
        DeleteFiber(s->fiber);
    }
#else
    (void)munmap(s->map, s->map_size);
#endif
    ceesafe_platform_free(s);
}

/* Starts stack `s` again from nothing, to run `mode`: the frames left on it, if any, are dropped (ADR 0304 §2.1).
   Nothing outside them points into them: a stack is left with frames only by a loop that handed its resume's end
   over, or by the run's end. False if it cannot be (no new fiber): the caller destroys it. */
static bool cee_slice_reset(cee_stack *s, uint8_t mode) {
    s->mode = mode;
    s->dirty = false;
    s->task = NULL;
    s->next = NULL;
#if defined(CEE_SLICE_FIBERS)
    DeleteFiber(s->fiber);
    s->fiber = CreateFiberEx(64u * 1024u, CEE_SLICE_STACK, FIBER_FLAG_FLOAT_SWITCH, cee_slice_fiber, s);
    if (s->fiber == NULL) {
        return false;
    }
#else
#if defined(CEE_SLICE_ASAN)
    __asan_unpoison_memory_region(s->bottom, s->size); /* the dropped frames' redzones */
#endif
    cee_slice_frame(s);
#endif
#if defined(CEE_SLICE_TSAN)
    __tsan_destroy_fiber(s->tsan);
    s->tsan = __tsan_create_fiber(0u);
#endif
    return true;
}

/* From the executor to stack `s`, until it switches back. */
static void cee_slice_go(cee_stack *s) {
    cee_slice.running = s;
#if defined(CEE_SLICE_ASAN)
    __sanitizer_start_switch_fiber(&cee_slice.fake, s->bottom, s->size);
#endif
#if defined(CEE_SLICE_TSAN)
    __tsan_switch_to_fiber(s->tsan, 0u);
#endif
#if defined(CEE_SLICE_FIBERS)
    SwitchToFiber(s->fiber);
#else
    cee_slice_switch(&cee_slice.sp, s->sp);
#endif
#if defined(CEE_SLICE_ASAN)
    __sanitizer_finish_switch_fiber(cee_slice.fake, NULL, NULL);
#endif
    cee_slice.running = NULL;
}

/* From stack `s` back to the executor; it returns when the executor switches to `s` again. */
static void cee_slice_back(cee_stack *s) {
#if defined(CEE_SLICE_ASAN)
    __sanitizer_start_switch_fiber(&s->fake, cee_slice.bottom, cee_slice.size);
#endif
#if defined(CEE_SLICE_TSAN)
    __tsan_switch_to_fiber(cee_slice.tsan, 0u);
#endif
#if defined(CEE_SLICE_FIBERS)
    SwitchToFiber(cee_slice.fiber);
#else
    cee_slice_switch(&s->sp, cee_slice.sp);
#endif
#if defined(CEE_SLICE_ASAN)
    __sanitizer_finish_switch_fiber(s->fake, &cee_slice.bottom, &cee_slice.size);
#endif
}

/* A stack's own loop: each time the executor switches to it, it resumes its task over a jump point on this stack, so
   that a trap's jump never leaves it (§2.2), and switches back with the result. */
static void cee_slice_main_loop(cee_stack *s) {
#if defined(CEE_SLICE_ASAN)
    __sanitizer_finish_switch_fiber(NULL, &cee_slice.bottom, &cee_slice.size); /* the first arrival */
#endif
    for (;;) {
        s->result = cee_resume_isolated(s->task);
        cee_slice_back(s);
    }
}

/* A free stack that runs `mode` from its start, or that goes on in a stack's loop (a CEE_STACK_RESUME stack given back
   after a resume): from the pool, started again if it must be, else a new one; NULL if none can be had. */
static cee_stack *cee_slice_take(uint8_t mode) {
    while (cee_slice.free != NULL) {
        cee_stack *s = cee_slice.free;
        cee_slice.free = s->next;
        cee_slice.free_count -= 1u;
        s->next = NULL;
        if ((s->dirty || s->mode != mode || mode == CEE_STACK_LOOP) && !cee_slice_reset(s, mode)) {
            cee_slice_destroy(s);
            continue;
        }
        return s;
    }
    return cee_slice_make(mode);
}

/* A stack whose frames are left behind (a loop's, after it handed over or after the run's end) goes back to the pool,
   to be started again when it is taken. */
static void cee_slice_recycle(cee_stack *s) {
    s->task = NULL;
    s->dirty = true;
    if (cee_slice.free_count >= CEE_SLICE_KEPT) {
        cee_slice_destroy(s);
        return;
    }
    s->next = cee_slice.free;
    cee_slice.free = s;
    cee_slice.free_count += 1u;
}

/* From `from` to `to` (NULL for the thread's own stack): it returns when something switches back to `from`. A
   `dying` side is never switched back to: its frames are left, and the stack is started again before it runs. */
static void cee_slice_hop(cee_stack *from, cee_stack *to, bool dying) {
#if defined(CEE_SLICE_ASAN)
    __sanitizer_start_switch_fiber(dying ? NULL : (from != NULL ? &from->fake : &cee_slice.fake),
                                   to != NULL ? to->bottom : cee_slice.bottom, to != NULL ? to->size : cee_slice.size);
#endif
#if defined(CEE_SLICE_TSAN)
    __tsan_switch_to_fiber(to != NULL ? to->tsan : cee_slice.tsan, 0u);
#endif
#if defined(CEE_SLICE_FIBERS)
    (void)dying;
    SwitchToFiber(to != NULL ? to->fiber : cee_slice.fiber);
#else
    /* Not a local for a dying side: ASan has freed its fake frames, the locals' places, just above. */
    cee_slice_switch(dying ? &cee_slice.left : (from != NULL ? &from->sp : &cee_slice.sp),
                     to != NULL ? to->sp : cee_slice.sp);
#endif
#if defined(CEE_SLICE_ASAN)
    __sanitizer_finish_switch_fiber(from != NULL ? from->fake : cee_slice.fake, NULL, NULL);
#endif
}

/* Stack `s` is paused in its task `t`'s poll: back to the executor, which puts the task at the back of its queue. The
   jump point is this stack's own, set again when the task goes on, since other tasks have set theirs meanwhile.
   - With the loop on the thread's own stack (ADR 0189), `s` switches back to it with the result 2.
   - With the loop on a stack (ADR 0304 §2.1), a task the loop went on with on its own stack switches back to the loop
     the same way; a task running on the loop's own stack keeps that stack, with the loop's frames under it, and a new
     instance of the loop starts on another, requeueing it first (cee_slice_loop_main). False if no stack can be had
     for it: the task is then not paused. */
static bool cee_slice_pause(cee_stack *s, cee_task *t) {
    jmp_buf *jump = cee_exec.jump;
    int32_t depth = cee_exec.jump_depth;
    if (cee_slice.loop == NULL) {
        s->result = 2;
        cee_slice_back(s);
    } else if (s != cee_slice.loop) {
        cee_slice.handed = 2;
        cee_slice_hop(s, cee_slice.loop, false);
    } else {
        cee_stack *next = cee_slice_take(CEE_STACK_LOOP);
        if (next == NULL) {
            return false;
        }
        s->next = t->unit->paused;
        t->unit->paused = s;
        cee_slice.pending = t;
        cee_slice.loop = next;
        cee_slice.running = NULL;
        cee_slice_hop(s, next, false); /* back here when a loop goes on with the task */
    }
    cee_exec.jump = jump;
    cee_exec.jump_depth = depth;
    return true;
}

/* The stack `t`, a task of a unit, is resumed on: its own if it is paused, else one from the pool while a slice is in
   force in the executor's outermost loop; NULL to resume it on the executor's stack. */
static cee_stack *cee_slice_stack_for(cee_task *t) {
    for (cee_stack **at = &t->unit->paused; *at != NULL; at = &(*at)->next) {
        if ((*at)->task == t) {
            cee_stack *s = *at;
            *at = s->next;
            s->next = NULL;
            return s;
        }
    }
    if (ceesafe_atomic_load_ord_u64(&cee_run_slice_ms, 0) == 0u || cee_bound.depth != 1u) {
        return NULL;
    }
    cee_stack *s = cee_slice_take(CEE_STACK_RESUME);
    if (s == NULL) {
        return NULL;
    }
    s->task = t;
    s->slices = 0u;
    s->ran = 0u;
    return s;
}

static void cee_slice_give(cee_stack *s) {
    s->task = NULL;
    if (cee_slice.free_count >= CEE_SLICE_KEPT) {
        cee_slice_destroy(s);
        return;
    }
    s->next = cee_slice.free;
    cee_slice.free = s;
    cee_slice.free_count += 1u;
}

/* When a sliced resume begins, for its `since` (ADR 0306 §2.1): the clock as this executor last read it, read again
   once the monitor's tick has moved. The reading is never after the resume began, and no more than a monitor period
   and its lateness before: a resume is never counted less than it ran (ADR 0193), and at most that much more. Without
   the monitor the tick never moves, so the clock is read each time. */
static inline uint64_t cee_slice_clock(void) {
    uint64_t tick = ceesafe_atomic_load_ord_u64(&cee_bound_tick, 0);
    if (tick != cee_exec.clock_tick || cee_exec.clock_ms == 0u || ceesafe_atomic_load_ord_u32(&cee_bound_started, 0) == 0u) {
        cee_exec.clock_tick = tick;
        cee_exec.clock_ms = ceesafe_async_now();
    }
    return cee_exec.clock_ms;
}

/* Resumes `t` on `s`: 1 returned, 0 waits, -1 trapped, 2 paused (its stack kept with its unit). */
static int cee_slice_resume(cee_task *t, cee_stack *s) {
    s->since = cee_slice_clock(); /* a slice's time is what it ran, not the slice it was given (ADR 0193, 0306) */
    cee_slice_go(s);
    int result = s->result;
    if (result == 2) {
        s->next = t->unit->paused;
        t->unit->paused = s;
    } else {
        cee_slice_give(s);
    }
    return result;
}

/* A task of a dead unit is dropped: a stack it was paused on goes, since nothing outside the task points into its
   frames (§6). */
static void cee_slice_drop(cee_task *t) {
    for (cee_stack **at = &t->unit->paused; *at != NULL; at = &(*at)->next) {
        if ((*at)->task == t) {
            cee_stack *s = *at;
            *at = s->next;
            cee_slice_destroy(s);
            return;
        }
    }
}

/* The outermost loop on this thread ends: its free stacks go. */
static void cee_slice_end(void) {
    cee_slice.no_loop = false;
    while (cee_slice.free != NULL) {
        cee_stack *s = cee_slice.free;
        cee_slice.free = s->next;
        cee_slice_destroy(s);
    }
    cee_slice.free_count = 0u;
#if defined(CEE_SLICE_FIBERS)
    if (cee_slice.converted) {
        (void)ConvertFiberToThread();
    }
    cee_slice.fiber = NULL;
    cee_slice.converted = false;
#endif
}
#endif

/* The monitor (ADR 0186 §2.2, step 3): a platform thread of the runtime's own, as `ceesafec test`'s watchdog is, so the
   allocation report does not count it. It wakes every quarter of the smallest bound in force and compares each
   registered slot's epoch with the one it saw: a resume it has seen for longer than its bound has its thread's word
   set. It can only be late, never early: the time is counted from the wake that first saw the resume. */
static void cee_bound_sleep(uint64_t ms) {
#if defined(_WIN32)
    /* Sleep rounds up to the system's tick, 15.6 ms by default, which would make every slice (ADR 0189) and the bound's
       lateness that long: a high-resolution waitable timer (Windows 10 1803 on), as the executor's own waits use, is
       signalled within a millisecond. Sleep where there is none. Only the monitor thread sleeps here. */
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
    static HANDLE timer;
    static bool tried;
    if (!tried) {
        tried = true;
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    }
    LARGE_INTEGER due;
    due.QuadPart = -(LONGLONG)(ms * 10000u); /* relative, in 100 ns */
    if (timer != NULL && SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) {
        (void)WaitForSingleObject(timer, INFINITE);
    } else {
        Sleep((DWORD)ms);
    }
#else
    struct timespec t = {(time_t)(ms / 1000u), (long)(ms % 1000u) * 1000000L};
    while (nanosleep(&t, &t) != 0) {
    }
#endif
}

#if !defined(_WIN32) && !defined(CEE_NO_REACTOR) && !defined(CEE_FREESTANDING)
#define CEE_IO_SLICE 1
#define CEE_IO_WATCH 64u /* the threads whose sliced resumes one wait watches; more wait for the time alone */

/* Readiness ends a slice (ADR 0203): instead of sleeping, the monitor waits on the reactors of the threads whose sliced
   resume has run since its last look, with poll, which takes no event from them, and a reactor that has events gets
   its thread's word set for that resume, once: the task pauses at its next poll that may pause, and the executor
   serves what came. A resume is watched only from the monitor's second look at it, CEE_IO_NAP_NS or more after it
   began: most resumes (a request read, answered and waiting again) end sooner, and are never paused for readiness,
   which under load is almost always there. While some resume has lately run past a look (a task that computes), the
   monitor looks every CEE_IO_NAP_NS; otherwise, idle or serving only short resumes, it sleeps its period, as before.
   The executor's thread only stores the resume's reactor and epoch. */
#define CEE_IO_NAP_NS 200000 /* how often a resume just begun is looked at again */
#define CEE_IO_RECENT 50u    /* ms: how long after a resume last ran past a look the monitor keeps looking so often */

static void cee_bound_wait_io(uint64_t ms) {
    static uint64_t active_at; /* the monitor's own: when a resume last ran past one of its looks */
    struct pollfd fds[CEE_IO_WATCH];
    const cee_bound_slot *who[CEE_IO_WATCH];
    uint32_t epochs[CEE_IO_WATCH];
    nfds_t n = 0;
    bool begun = false;
    cee_bound_lock_take();
    for (cee_bound_slot *s = cee_bound_slots; s != NULL; s = s->next) {
        uint32_t epoch = ceesafe_atomic_load_ord_u32(&s->io_epoch, 0);
        if (epoch == 0u) {
            continue;
        }
        if (epoch != s->io_seen) {
            s->io_seen = epoch; /* begun since the last look: watched from the next, if it still runs */
            begun = true;
        } else if (epoch != s->io_flagged && n < CEE_IO_WATCH) {
            fds[n].fd = (int)ceesafe_atomic_load_ord_u32(&s->io_reactor, 0);
            fds[n].events = POLLIN;
            fds[n].revents = 0;
            who[n] = s;
            epochs[n] = epoch;
            n += 1;
        }
    }
    cee_bound_lock_give();
    uint64_t now = ceesafe_async_now();
    if (n > 0u) {
        active_at = now;
    }
    bool active = active_at != 0u && now - active_at < CEE_IO_RECENT;
    if (n == 0u) {
        if (active) {
            struct timespec nap = {0, CEE_IO_NAP_NS};
            (void)nanosleep(&nap, NULL);
        } else {
            cee_bound_sleep(ms);
        }
        return;
    }
    /* A resume watched: up to the period, or one nap while others begin, which are looked at again after it. */
    int wait = begun ? 0 : (int)(ms > 1000u ? 1000u : ms);
    int r;
    if (wait == 0) {
        struct timespec nap = {0, CEE_IO_NAP_NS};
        r = poll(fds, n, 0);
        if (r == 0) {
            (void)nanosleep(&nap, NULL);
            r = poll(fds, n, 0);
        }
    } else {
        r = poll(fds, n, wait);
    }
    if (r <= 0) {
        return;
    }
    bool readable = false;
    for (nfds_t k = 0; k < n; k++) {
        readable = readable || (fds[k].revents & POLLIN) != 0;
    }
    if (!readable) {
        cee_bound_sleep(ms); /* POLLNVAL or POLLERR alone (a reactor closed meanwhile): no faster than the time */
        return;
    }
    cee_bound_lock_take();
    for (cee_bound_slot *s = cee_bound_slots; s != NULL; s = s->next) {
        for (nfds_t k = 0; k < n; k++) {
            /* Still registered (a slot leaves under the lock), still in that resume, and its reactor has events. */
            if (who[k] == s && (fds[k].revents & POLLIN) != 0 && ceesafe_atomic_load_ord_u32(&s->io_epoch, 0) == epochs[k]) {
                s->io_flagged = epochs[k];
                ceesafe_poll_set(s->word, epochs[k]);
            }
        }
    }
    cee_bound_lock_give();
}
#endif

static void cee_bound_watch(void) {
    for (;;) {
        uint64_t period = ceesafe_atomic_load_u64(&cee_bound_min) / 4u;
#if defined(CEE_IO_SLICE)
        cee_bound_wait_io(period == 0u ? 1u : period);
#else
        cee_bound_sleep(period == 0u ? 1u : period);
#endif
        uint64_t now = ceesafe_async_now();
        (void)ceesafe_atomic_add_u64(&cee_bound_tick, 1u); /* executors read the clock again (ADR 0306 §2.1) */
        cee_bound_lock_take();
        for (cee_bound_slot *s = cee_bound_slots; s != NULL; s = s->next) {
            uint64_t stamp = ceesafe_atomic_load_ord_u64(&s->stamp, 0);
            uint32_t epoch = CEE_STAMP_EPOCH(stamp);
            uint64_t bound = CEE_STAMP_BOUND(stamp);
            if (epoch != s->seen_epoch || bound == 0u) {
                s->seen_epoch = epoch;
                s->seen_at = now; /* a new resume, or none bounded: counted from here */
                continue;
            }
            if (ceesafe_atomic_load_ord_u32(&s->excused, 0) != epoch && now - s->seen_at >= bound) {
                ceesafe_atomic_store_ord_u64(&s->overdue_since, s->seen_at, 0);
                ceesafe_poll_set(s->word, epoch);
            }
        }
        cee_bound_lock_give();
    }
}

#if defined(_WIN32)
static DWORD WINAPI cee_bound_monitor(LPVOID unused) {
    (void)unused;
    cee_bound_watch();
    return 0;
}
#else
static void *cee_bound_monitor(void *unused) {
    (void)unused;
    cee_bound_watch();
    return NULL;
}
#endif

static void cee_bound_poll_slow(const cee_loc *loc, bool may_pause);

/* A bound of `ms` is in force: the monitor's pace follows the smallest, and the monitor starts with the first, after
   the slow path is installed: no word is set before it is. */
static void cee_bound_note(uint64_t ms) {
    if (ms == 0u) {
        return;
    }
    for (;;) {
        uint64_t old = ceesafe_atomic_load_u64(&cee_bound_min);
        if ((old != 0u && old <= ms) || ceesafe_atomic_cas_u64(&cee_bound_min, old, ms) == old) {
            break;
        }
    }
    if (ceesafe_atomic_cas_u32(&cee_bound_started, 0u, 1u) == 0u) {
        ceesafe_poll_hook = cee_bound_poll_slow;
#if defined(_WIN32)
        HANDLE h = CreateThread(NULL, 0, cee_bound_monitor, NULL, 0, NULL);
        if (h != NULL) {
            (void)CloseHandle(h);
        } else {
            ceesafe_atomic_store_u32(&cee_bound_started, 0u);
        }
#else
        pthread_t thread;
        if (pthread_create(&thread, NULL, cee_bound_monitor, NULL) == 0) {
            (void)pthread_detach(thread);
        } else {
            ceesafe_atomic_store_u32(&cee_bound_started, 0u);
        }
#endif
    }
}

/* The bound of a resume of `t`: its innermost unit's own, else the program's (ADR 0186 §2.1). */
static uint64_t cee_bound_of(const cee_task *t) {
    /* A unit's bound is fixed when it is made, and so is its outer units' (ADR 0304 §2.3): only the run's can change. */
    if (t->unit != NULL && t->unit->bound_in_force != 0u) {
        return t->unit->bound_in_force;
    }
    return ceesafe_atomic_load_ord_u64(&cee_run_bound_ms, 0);
}

/* ceesafe_poll_clear for the executor's own resumes, which almost always find the word clear: the test here, the core
   runtime's call only when it is set (ADR 0304 §2.3). */
static inline void cee_poll_clear_mine(void) {
    if (ceesafe_atomic_load_ord_u32(&ceesafe_poll_word, 0) != 0u) {
        ceesafe_poll_clear();
    }
}

/* A new epoch on this thread, never 0, with its bound; and the word cleared, so that one set for the resume before
   does not end this one (§2.2, step 5). */
static void cee_bound_begin(uint64_t bound) {
    uint32_t epoch = CEE_STAMP_EPOCH(cee_bound.stamp) + 1u; /* only this thread writes it */
    if (epoch == 0u) {
        epoch = 1u;
    }
    cee_poll_clear_mine();
    ceesafe_atomic_store_ord_u64(&cee_bound.stamp, cee_stamp(epoch, bound), 0);
}

/* What the monitor watches a resume of `t` for: its slice when it runs on a stack of its own (ADR 0189 §2.3), else, or
   if the bound is nearer, its bound. */
static uint64_t cee_bound_threshold(uint64_t slice, uint64_t bound) {
    return slice != 0u && (bound == 0u || slice < bound) ? slice : bound;
}

static void cee_bound_resume(const cee_task *t, uint64_t slice) {
    cee_bound.slice = slice;
    cee_bound_begin(cee_bound_threshold(slice, cee_bound_of(t)));
#if defined(CEE_IO_SLICE)
    /* A sliced resume runs on a stack of its own, so a word set early only pauses it (ADR 0203): its reactor and
       epoch for the monitor's poll. */
    if (slice != 0u && cee_exec.reactor >= 0) {
        ceesafe_atomic_store_ord_u32(&cee_bound.io_reactor, (uint32_t)cee_exec.reactor, 0);
        ceesafe_atomic_store_ord_u32(&cee_bound.io_epoch, CEE_STAMP_EPOCH(cee_bound.stamp), 0);
    } else if (cee_bound.io_epoch != 0u) {
        ceesafe_atomic_store_ord_u32(&cee_bound.io_epoch, 0u, 0);
    }
#endif
}

static void cee_bound_waited(void) {
    ceesafe_atomic_store_ord_u64(&cee_bound.stamp, cee_stamp(CEE_STAMP_EPOCH(cee_bound.stamp), 0u), 0);
#if defined(CEE_IO_SLICE)
    if (cee_bound.io_epoch != 0u) {
        ceesafe_atomic_store_ord_u32(&cee_bound.io_epoch, 0u, 0);
    }
#endif
    cee_poll_clear_mine();
}

/* An executor loop starts on this thread: the thread joins the registry with its first. Returns the bound of the
   resume it runs inside, which goes on when this loop ends (a nested Async.run). */
static uint64_t cee_bound_enter(uint64_t *outer_slice) {
    uint64_t outer = CEE_STAMP_BOUND(cee_bound.stamp);
    *outer_slice = cee_bound.slice;
    cee_bound.slice = 0u;
    if (cee_bound.depth++ == 0u) {
        cee_bound.word = &ceesafe_poll_word;
        cee_bound_lock_take();
        cee_bound.next = cee_bound_slots;
        cee_bound_slots = &cee_bound;
        cee_bound_lock_give();
    }
    return outer;
}

static void cee_bound_leave(uint64_t outer, uint64_t outer_slice) {
    cee_bound.slice = outer_slice;
    if (--cee_bound.depth == 0u) {
        cee_bound_waited();
#if defined(CEE_SLICES)
        cee_slice_end();
#endif
        cee_bound_lock_take();
        for (cee_bound_slot **at = &cee_bound_slots; *at != NULL; at = &(*at)->next) {
            if (*at == &cee_bound) {
                *at = cee_bound.next;
                break;
            }
        }
        cee_bound_lock_give();
    } else {
        cee_bound_begin(outer); /* the outer resume goes on, as a new one */
    }
}

/* The message of an overrun: how long the resume ran and its bound. */
static int cee_bound_text(char *text, size_t size, uint64_t ran, uint64_t bound) {
    int length = snprintf(text, size, "a task ran %llu ms without waiting, past its bound of %llu ms",
                          (unsigned long long)ran, (unsigned long long)bound);
    if (length < 0) {
        length = 0;
    } else if ((size_t)length >= size) {
        length = (int)size - 1;
    }
    return length;
}

#if defined(CEE_SLICES)
/* Whether the unit holds a Mutex, a blocking lock: a task paused with one would block the thread's next task that asks
   for it, on the thread that would resume the holder (ADR 0189 §2.3). */
static bool cee_unit_holds_mutex(const cee_unit *u) {
    for (uint32_t i = 0u; i < u->lock_count; i++) {
        if (u->locks[i].kind == 1u) {
            return true;
        }
    }
    return false;
}

/* A task of a unit past its slice (ADR 0189 §2.3): paused where it may be, ended past its bound, or let go on for one
   more slice. Returns whether it acted; false leaves the poll to ADR 0186's rule. */
static bool cee_slice_poll(cee_task *t, const cee_loc *loc, bool may_pause) {
    uint64_t slice = cee_bound.slice;
    cee_stack *s = cee_slice.running;
    if (slice == 0u || s == NULL || s->task != t) {
        return false; /* not a resume on a stack of its own */
    }
    if (t->unit->critical != 0u || cee_exec.jump == NULL || ceesafe_entry_depth() != cee_exec.jump_depth) {
        return true; /* in a Critical, or under C's frames: the word stays, and a later poll outside both acts */
    }
    uint64_t bound = cee_bound_of(t);
    char text[160];
    /* The time this resume has run: its slices as each was measured, and this one so far (ADR 0193). The monitor sees
       a slice late, by up to its period and more on a loaded machine, so slices times the slice would undercount. */
    uint64_t now = ceesafe_async_now();
    uint64_t ran = s->ran + (now > s->since ? now - s->since : 0u);
    if (may_pause && cee_bound.depth == 1u && !cee_unit_holds_mutex(t->unit)) {
        s->slices += 1u;
        s->ran = ran;
        if (bound != 0u && ran >= bound) {
            ceesafe_poll_clear();
            (void)ceesafe_atomic_add_u64(&cee_overruns, 1u);
            int length = cee_bound_text(text, sizeof text, ran, bound);
            ceesafe_panic_with(CEE_PANIC_OVERRAN, (const uint8_t *)text, (size_t)length, *loc);
        }
        ceesafe_poll_clear();
        (void)ceesafe_atomic_add_u64(&cee_pauses, 1u);
        if (cee_slice_pause(s, t)) { /* the executor runs the others; this returns when the task's turn comes again */
            return true;
        }
        (void)ceesafe_atomic_add_u64(&cee_pauses, UINT64_MAX); /* no stack for a new loop: not paused after all */
        s->since = now;
        cee_bound_begin(cee_bound_threshold(slice, bound));
        return true;
    }
    /* A poll that may only end the task (it calls C, it holds a Mutex): ended past its bound, else watched again for
       one more slice, which counts as used. */
    if (bound != 0u && ran >= bound) {
        ceesafe_poll_clear();
        (void)ceesafe_atomic_add_u64(&cee_overruns, 1u);
        int length = cee_bound_text(text, sizeof text, ran, bound);
        ceesafe_panic_with(CEE_PANIC_OVERRAN, (const uint8_t *)text, (size_t)length, *loc);
    }
    s->slices += 1u;
    s->ran = ran;
    s->since = now;
    cee_bound_begin(cee_bound_threshold(slice, bound)); /* a new epoch: the word cleared, the monitor counts anew */
    return true;
}
#endif

/* What every poll that finds its word set calls, through ceesafe_poll_slow (ADR 0186 §2.2, step 4), and
   ceesafe_poll_slow_end for a poll whose task may not be paused (ADR 0189 §2.3). */
static void cee_bound_poll_slow(const cee_loc *loc, bool may_pause) {
    uint32_t word = ceesafe_atomic_load_ord_u32(&ceesafe_poll_word, 0);
    cee_task *t = cee_exec.current;
    uint64_t stamp = ceesafe_atomic_load_ord_u64(&cee_bound.stamp, 0);
    uint32_t epoch = CEE_STAMP_EPOCH(stamp);
    if (word == 0u) {
        return;
    }
    if (t == NULL || word != epoch || cee_bound.depth == 0u) {
        ceesafe_poll_clear(); /* set for a resume that has ended */
        return;
    }
#if defined(CEE_SLICES)
    if (t->unit != NULL && cee_slice_poll(t, loc, may_pause)) {
        return;
    }
#else
    (void)may_pause;
#endif
    uint64_t bound = CEE_STAMP_BOUND(stamp);
    uint64_t since = ceesafe_atomic_load_ord_u64(&cee_bound.overdue_since, 0);
    uint64_t now = ceesafe_async_now();
    char text[160];
    int length = cee_bound_text(text, sizeof text, now > since ? now - since : 0u, bound);
    if (t->unit != NULL) {
        if (t->unit->critical != 0u || cee_exec.jump == NULL || ceesafe_entry_depth() != cee_exec.jump_depth) {
            return; /* in a Critical, or under C's frames: the word stays, and a poll outside both ends the unit */
        }
        ceesafe_poll_clear();
        (void)ceesafe_atomic_add_u64(&cee_overruns, 1u);
        ceesafe_panic_with(CEE_PANIC_OVERRAN, (const uint8_t *)text, (size_t)length, *loc); /* ADR 0175 ends it */
    }
    /* A task in no unit (§2.4): counted and reported once for this resume, or, with RunBound.Panic, the end. */
    ceesafe_atomic_store_ord_u32(&cee_bound.excused, epoch, 0);
    ceesafe_poll_clear();
    (void)ceesafe_atomic_add_u64(&cee_overruns, 1u);
    if (ceesafe_atomic_load_ord_u32(&cee_run_bound_mode, 0) == 1u) {
        ceesafe_panic_with(CEE_PANIC_OVERRAN, (const uint8_t *)text, (size_t)length, *loc);
    }
    char line[512];
    int written = snprintf(line, sizeof line, "ceesafe overrun: %.*s, at %s:%u:%u; counted, not ended (a task in no "
                                              "isolated unit, RunBound.Count)\n",
                           length, text, loc->file != NULL ? loc->file : "?", (unsigned)loc->line,
                           (unsigned)loc->column);
    if (written > 0) {
        ceesafe_platform_write_stderr((const uint8_t *)line,
                                      (size_t)written < sizeof line ? (size_t)written : sizeof line - 1u);
    }
}
#endif

bool ceesafe_async_run_bound(uint64_t ms, uint32_t mode) {
    ceesafe_atomic_store_u64(&cee_run_bound_ms, ms);
    ceesafe_atomic_store_u32(&cee_run_bound_mode, mode == 1u ? 1u : 0u);
#if defined(CEE_POLLS)
    cee_bound_note(ms);
    return true;
#else
    return false; /* no polls in this build: nothing would see the bound (ADR 0186 §2.1) */
#endif
}

/* Async.runSlice (ADR 0189 §2.1): the slice of a resume of an isolated unit's task, 0 for none. */
bool ceesafe_async_run_slice(uint64_t ms) {
#if defined(CEE_POLLS) && defined(CEE_SLICES)
    if (ms != 0u && !cee_slice_possible()) {
        return false;
    }
    ceesafe_atomic_store_u64(&cee_run_slice_ms, ms);
    cee_bound_note(ms);
    return true;
#else
    (void)ms;
    (void)cee_run_slice_ms;
    return false; /* no polls in this build, or no stack switching on this target (§2.6) */
#endif
}

void ceesafe_async_isolate_bound(uint64_t ms) {
    cee_isolate_pending.bound = ms;
#if defined(CEE_POLLS)
    cee_bound_note(ms);
#endif
}

uint64_t ceesafe_async_set_crashes(void *set) {
    cee_set_isolation *told = (cee_set_isolation *)((ceesafe_task_set *)set)->isolation;
    return told == NULL ? 0u : told->crashes;
}

uint64_t ceesafe_async_set_missed(void *set) {
    cee_set_isolation *told = (cee_set_isolation *)((ceesafe_task_set *)set)->isolation;
    return told == NULL ? 0u : told->missed;
}

/* Each crash of the set's isolated children is put in `channel` (a Channel<TaskCrash>) from now, without waiting. */
bool ceesafe_async_set_watch(void *set, void *channel) {
    cee_set_isolation *told = cee_set_isolating((ceesafe_task_set *)set);
    if (told == NULL) {
        return false;
    }
    ceesafe_chan_retain(channel);
    if (told->watch != NULL && ceesafe_chan_release(told->watch)) {
        ceesafe_chan_free(told->watch); /* its values are plain */
    }
    told->watch = channel;
    return true;
}

/* The set has ended: what it kept for its isolated children goes. */
void ceesafe_async_set_end(void *set) {
    ceesafe_task_set *s = (ceesafe_task_set *)set;
    cee_set_isolation *told = (cee_set_isolation *)s->isolation;
    if (told != NULL) {
        if (told->watch != NULL && ceesafe_chan_release(told->watch)) {
            ceesafe_chan_free(told->watch);
        }
        ceesafe_platform_free(told);
        s->isolation = NULL;
    }
}

/* `Critical.enter()` (lib/core): the unit whose tasks are in one critical section more, or NULL outside any unit;
   ceesafe_async_critical_leave ends it. */
void *ceesafe_async_critical_enter(void) {
    cee_task *t = cee_exec.current;
    if (t == NULL || t->unit == NULL) {
        return NULL;
    }
    t->unit->critical += 1u;
    return t->unit;
}

void ceesafe_async_critical_leave(void *unit) {
    cee_unit *u = (cee_unit *)unit;
    if (u != NULL && u->critical != 0u) {
        u->critical -= 1u;
    }
}

/* A lock the running task took (lib/std's Mutex and AsyncMutex), so that a trap can poison and release it: kept by
   the task's unit and the units that one is inside. Outside a unit, nothing. */
void ceesafe_async_lock_held(uint32_t kind, void *lock, uint32_t *flag) {
    cee_task *t = cee_exec.current;
    for (cee_unit *u = t != NULL ? t->unit : NULL; u != NULL; u = u->outer) {
        if (u->lock_count == u->lock_capacity) {
            uint32_t capacity = u->lock_capacity == 0u ? 4u : u->lock_capacity * 2u;
            cee_unit_lock *grown = (cee_unit_lock *)ceesafe_platform_realloc(u->locks, (size_t)capacity * sizeof *grown);
            if (grown == NULL) {
                ceesafe_panic_runtime(CEE_PANIC_ASYNC, "no memory to record a lock an isolated task holds");
            }
            u->locks = grown;
            u->lock_capacity = capacity;
        }
        u->locks[u->lock_count].kind = kind;
        u->locks[u->lock_count].lock = lock;
        u->locks[u->lock_count].flag = flag;
        u->lock_count += 1u;
    }
}

void ceesafe_async_lock_released(void *lock) {
    cee_task *t = cee_exec.current;
    for (cee_unit *u = t != NULL ? t->unit : NULL; u != NULL; u = u->outer) {
        cee_unit_forget_lock(u, lock);
    }
}

/* lib/std's Isolation.report: out[0] the isolated tasks that have trapped in this process, out[1] the bytes they
   held. */
void ceesafe_async_isolation_report(uint64_t *out) {
    out[0] = ceesafe_atomic_load_u64(&cee_crashes);
    out[1] = ceesafe_atomic_load_u64(&cee_leaked);
}

/* `set.cancel(task)` (ADR 0319): cancels the set's isolated child `task`, the root of the live unit with that id on
   this thread, and every task under it, as the set's own cancellation would (cee_cancel_scope), but alone: its own
   flag, which cee_cancelled reads before its scope's, then the visit of the scopes it owns. False if there is no such
   live unit (it ended, trapped, was never isolated, or is another thread's), or if its root is not this set's child. */
bool ceesafe_async_set_cancel_one(void *set, uint64_t task) {
    ceesafe_task_set *s = (ceesafe_task_set *)set;
    cee_unit *u = task == 0u ? NULL : cee_units_find(task);
    if (u == NULL || u->dead || u->root == NULL || u->root->scope != &s->scope) {
        return false;
    }
    cee_task *t = u->root;
    ceesafe_atomic_store_u32(&t->cancelled, 1u);
    cee_unpark_cancelled(t);
    for (ceesafe_scope *owned = t->owned; owned != NULL; owned = (ceesafe_scope *)owned->outer) {
        cee_cancel_visit(owned); /* its children and theirs; wakes every waiter if one is shared */
    }
    return true;
}

/* lib/std's Isolation.given (ADR 0290): the live unit `task` (what spawnIsolated returned) holds `bytes` more that its
   maker allocated and gave it. A unit that has ended or crashed, one of another thread, or one with no budget of its
   own is left as it is. */
void ceesafe_async_isolation_given(uint64_t task, uint64_t bytes) {
    cee_unit *u = cee_units_find(task);
    if (u != NULL && !u->dead && u->counted) {
        ceesafe_budget_note(u->budget, bytes);
    }
}
#else
/* Freestanding: no isolated tasks (ADR 0175 is the hosted runtime's). lib/core names these, so they exist. */
void ceesafe_async_isolate_next(void *set, const void *crashed, uint64_t size) { (void)set; (void)crashed; (void)size; }
uint64_t ceesafe_async_isolated_last(void) { return 0u; }
uint64_t ceesafe_async_set_crashes(void *set) { (void)set; return 0u; }
uint64_t ceesafe_async_set_missed(void *set) { (void)set; return 0u; }
bool ceesafe_async_set_watch(void *set, void *channel) { (void)set; (void)channel; return false; }
void ceesafe_async_set_end(void *set) { (void)set; }
void *ceesafe_async_critical_enter(void) { return NULL; }
void ceesafe_async_critical_leave(void *unit) { (void)unit; }
void ceesafe_async_lock_held(uint32_t kind, void *lock, uint32_t *flag) { (void)kind; (void)lock; (void)flag; }
void ceesafe_async_lock_released(void *lock) { (void)lock; }
void ceesafe_async_isolation_report(uint64_t *out) { out[0] = 0u; out[1] = 0u; }
void ceesafe_async_isolation_given(uint64_t task, uint64_t bytes) { (void)task; (void)bytes; }
bool ceesafe_async_set_cancel_one(void *set, uint64_t task) { (void)set; (void)task; return false; }
#endif

uint32_t ceesafe_async_set_admit(void *set, bool wait) {
    ceesafe_task_set *s = (ceesafe_task_set *)set;
    if (ceesafe_atomic_load_u32(&s->scope.cancelled) != 0u || ceesafe_async_status() == 1u) {
        return 2u;
    }
#if !defined(CEE_FREESTANDING)
    if (s->scope.shared) {
        /* spawnSend children return on other workers, under the run's lock (ADR 0038): wait as scope_done does. */
        ceesafe_mutex_lock(cee_exec.run->lock);
        bool room = s->scope.live < s->limit;
        if (!room && wait) {
            s->room_waiter = cee_exec.current;
            cee_exec.current->on_wake = true; /* not cancellable: on_wake without channel_wait */
            cee_exec.wake_count += 1u;
        }
        ceesafe_mutex_unlock(cee_exec.run->lock);
        return room ? 0u : 1u;
    }
#endif
    if (s->scope.live < s->limit) {
        return 0u;
    }
    if (wait) {
        s->room_waiter = cee_exec.current; /* woken by the next child to return (cee_child_done) */
        cee_exec.current->on_scope = true;
    }
    return 1u;
}

void *ceesafe_async_set_spawn(void *set, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                              const ceesafe_frame_info *info) {
    ceesafe_task_set *s = (ceesafe_task_set *)set;
    return cee_spawn(&s->scope, frame_size, resume, s->allocate, s->release, info, false);
}

void *ceesafe_async_set_spawn_send(void *set, size_t frame_size, bool (*resume)(void *frame, ceesafe_scope *scope),
                                   const ceesafe_frame_info *info) {
    ceesafe_task_set *s = (ceesafe_task_set *)set;
#if defined(CEE_FREESTANDING)
    return cee_spawn(&s->scope, frame_size, resume, s->allocate, s->release, info, false);
#else
    bool workers = cee_exec.run != NULL && cee_exec.run->workers > 1u && s->allocate == NULL;
    return cee_spawn(&s->scope, frame_size, resume, s->allocate, s->release, info, workers);
#endif
}

void *ceesafe_async_set_error(ceesafe_scope *scope) { return ((ceesafe_task_set *)(void *)scope)->error; }

bool ceesafe_async_set_done(void *set) { return ceesafe_async_scope_done(&((ceesafe_task_set *)set)->scope); }

void ceesafe_async_set_cancel(void *set) { ceesafe_async_cancel(&((ceesafe_task_set *)set)->scope); }

bool ceesafe_async_set_oom(void *set) { return ((ceesafe_task_set *)set)->oom; }

void ceesafe_async_set_allocator(void *set, void *(*allocate)(size_t size, size_t align),
                                 void (*release)(void *p, size_t size, size_t align)) {
    ceesafe_task_set *s = (ceesafe_task_set *)set;
    s->allocate = allocate;
    s->release = release;
}

bool ceesafe_async_scope_done(ceesafe_scope *scope) {
#if !defined(CEE_FREESTANDING)
    if (scope->shared) {
        /* Its last child may return on another worker, which wakes this task through its executor (ADR 0038). */
        ceesafe_mutex_lock(cee_exec.run->lock);
        bool done = scope->live == 0u;
        if (!done) {
            scope->waiter = cee_exec.current;
            cee_exec.current->on_wake = true; /* not cancellable: on_wake without channel_wait */
            cee_exec.wake_count += 1u;
        }
        ceesafe_mutex_unlock(cee_exec.run->lock);
        if (done) {
            cee_scope_disown(scope);
        }
        return done;
    }
#endif
    if (scope->live == 0u) {
        cee_scope_disown(scope);
        return true;
    }
    scope->waiter = cee_exec.current;
    cee_exec.current->on_scope = true;
    return false;
}

static _Noreturn void cee_stuck(void) {
#if defined(CEE_FREESTANDING)
    ceesafe_panic(CEE_PANIC_ASYNC, CEE_LOC("ceesafe_rt_async.c", 0u, 0u));
#else
    ceesafe_panic_runtime(CEE_PANIC_ASYNC, "every task is parked with nothing to wake it");
#endif
}

#if !defined(CEE_FREESTANDING)
#if defined(_WIN32)
/* The parked tasks whose sockets are ready now (WSAPoll, no wait), unparked: how many. A socket that is closed, or
   in error, counts as ready, so its task retries and sees the error. */
static unsigned cee_poll_sockets(void) {
    WSAPOLLFD small[64];
    cee_task *small_owners[64];
    WSAPOLLFD *list = small;
    cee_task **owners = small_owners;
    size_t capacity = 64u;
    size_t waiting = 0;
    for (cee_task *t = cee_exec.parked; t != NULL; t = t->next) {
        waiting += t->fd >= CEE_SOCKET_BASE;
    }
    if (waiting > capacity) {
        WSAPOLLFD *big = (WSAPOLLFD *)ceesafe_platform_alloc(waiting * sizeof *big);
        cee_task **big_owners = (cee_task **)ceesafe_platform_alloc(waiting * sizeof *big_owners);
        if (big != NULL && big_owners != NULL) {
            list = big;
            owners = big_owners;
            capacity = waiting;
        } else {
            ceesafe_platform_free(big);
            ceesafe_platform_free(big_owners);
        }
    }
    ULONG count = 0;
    unsigned readied = 0;
    for (cee_task *t = cee_exec.parked; t != NULL && count < capacity; t = t->next) {
        if (t->fd < CEE_SOCKET_BASE) {
            continue;
        }
        SOCKET s = (SOCKET)ceesafe_socket_handle(t->fd);
        if (s == INVALID_SOCKET) {
            continue; /* closed while it waited: readied below */
        }
        list[count].fd = s;
        list[count].events = t->fd_events == POLLOUT ? POLLWRNORM : POLLRDNORM;
        list[count].revents = 0;
        owners[count] = t;
        count += 1u;
    }
    int n = count > 0u ? WSAPoll(list, count, 0) : 0;
    for (ULONG k = 0; k < count; k++) {
        if (n == SOCKET_ERROR || list[k].revents != 0) {
            cee_unpark(owners[k]);
            readied += 1u;
        }
    }
    for (cee_task *t = cee_exec.parked, *next = NULL; t != NULL; t = next) {
        next = t->next;
        if (t->fd >= CEE_SOCKET_BASE && (SOCKET)ceesafe_socket_handle(t->fd) == INVALID_SOCKET) {
            cee_unpark(t);
            readied += 1u;
        }
    }
    if (list != small) {
        ceesafe_platform_free(list);
        ceesafe_platform_free(owners);
    }
    return readied;
}
#endif

#if defined(_WIN32)
/* ---- Waits that end on time (ADR 0148) ----
   A wait's own timeout (GetQueuedCompletionStatusEx, WaitForSingleObject, Sleep) ends at a system tick, about
   15.6 ms. A high-resolution waitable timer (CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, Windows 10 1803 on) is signalled
   within about a millisecond, so a wait on it, with the executor's event or alone, ends on time. A completion port
   cannot be waited on with it, and such a timer takes no completion routine, so for the port the thread pool waits on
   the timer, and its callback posts an empty completion to the port, which ends the wait as another thread's wake
   does. The timer and the pool's wait are the executor's, made at its first deadline and closed when it ends. Where
   they cannot be made, waits keep the tick. */
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

/* The thread pool's callback for an executor's port (`context`): the timer was signalled. A post that comes after the
   wait ended for another reason is read by a later wait as a wake, and the executor recomputes its deadline, as after
   any early return. The port is the thread's for the life of the thread, so the post never names a closed one. */
static VOID CALLBACK cee_timer_posted(PTP_CALLBACK_INSTANCE instance, PVOID context, PTP_WAIT wait,
                                      TP_WAIT_RESULT result) {
    (void)instance;
    (void)wait;
    (void)result;
    (void)PostQueuedCompletionStatus((HANDLE)context, 0, 0, NULL);
}

/* Sets the executor's timer to be signalled in `timeout` ms, before a wait: true if it was set (then cee_timer_disarm
   after the wait). False for no deadline (`timeout` < 0), for one already due, and without the timer. With `port`,
   the thread pool waits on it for the executor's completion port. */
static bool cee_timer_arm(int timeout, bool port) {
    if (timeout <= 0) {
        return false;
    }
    if (!cee_exec.timer_tried) {
        cee_exec.timer_tried = true;
        cee_exec.timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    }
    if (cee_exec.timer == NULL) {
        return false;
    }
    if (port && cee_exec.timer_wait == NULL) {
        cee_exec.timer_wait = CreateThreadpoolWait(cee_timer_posted, cee_exec.port, NULL);
        if (cee_exec.timer_wait == NULL) {
            return false;
        }
    }
    LARGE_INTEGER due;
    due.QuadPart = -(LONGLONG)timeout * 10000; /* relative, in 100 ns units */
    if (!SetWaitableTimer(cee_exec.timer, &due, 0, NULL, NULL, FALSE)) {
        return false;
    }
    if (port) {
        SetThreadpoolWait(cee_exec.timer_wait, cee_exec.timer, NULL);
    }
    return true;
}

static void cee_timer_disarm(bool armed, bool port) {
    if (armed) {
        (void)CancelWaitableTimer(cee_exec.timer);
        if (port) {
            SetThreadpoolWait(cee_exec.timer_wait, NULL, NULL); /* no new callback; one running may still post */
        }
    }
}

/* Waits up to `timeout` ms (none when negative) for the executor's event, and with a deadline for its timer too. */
static void cee_wait_event(int timeout) {
    bool armed = cee_timer_arm(timeout, false);
    if (armed) {
        HANDLE both[2] = {cee_exec.wake_event, cee_exec.timer};
        (void)WaitForMultipleObjects(2, both, FALSE, (DWORD)timeout);
    } else {
        (void)WaitForSingleObject(cee_exec.wake_event, timeout < 0 ? INFINITE : (DWORD)timeout);
    }
    cee_timer_disarm(armed, false);
}

/* Windows: consoles and files count as ready; sockets signal the executor's event (WSAEventSelect), and WSAPoll
   says which are ready. True if a task was readied. */
static bool cee_iocp_drain(int timeout);

static bool cee_wait_windows(int timeout) {
    bool any = false;
    if (cee_exec.port != NULL) {
        /* IOCP (ADR 0035): completions and other threads' wakes come to the thread's port. Consoles and files count
           as ready; a socket tied to another thread's port waits by readiness, polled between slices of 1 ms. */
        if (cee_exec.file_count > 0u) {
            for (cee_task *t = cee_exec.parked, *next = NULL; t != NULL; t = next) {
                next = t->next;
                if (t->fd >= 0 && t->fd < CEE_SOCKET_BASE) {
                    cee_unpark(t);
                    any = true;
                }
            }
        }
        bool sockets = cee_exec.fd_count > cee_exec.file_count;
        if (sockets && cee_poll_sockets() > 0) {
            any = true;
        }
        int slice = any ? 0 : timeout;
        if (sockets && (slice < 0 || slice > 1)) {
            slice = 1;
        }
        /* The timer is set for the deadline, not the slice: the slices between socket polls keep the tick, so a
           deadline ends the wait on time without polling a thousand times a second. */
        bool armed = slice != 0 && cee_timer_arm(timeout, true);
        if (cee_iocp_drain(slice)) {
            any = true;
        }
        cee_timer_disarm(armed, true);
        if (sockets && cee_poll_sockets() > 0) {
            any = true;
        }
        return any;
    }
    /* A console or file descriptor has no readiness here: its task retries at once (see ceesafe_async_write). */
    if (cee_exec.file_count > 0u) {
        for (cee_task *t = cee_exec.parked, *next = NULL; t != NULL; t = next) {
            next = t->next;
            if (t->fd >= 0 && t->fd < CEE_SOCKET_BASE) {
                cee_unpark(t);
                any = true;
            }
        }
    }
    bool sockets = cee_exec.fd_count > cee_exec.file_count;
    if (sockets && cee_exec.wake_event != NULL) {
        /* Each socket was selected for the executor's event when its task parked; WSAPoll says which are ready. A
           socket that becomes ready between the poll and the wait signals the event, so no readiness is lost. */
        if (!any && cee_poll_sockets() == 0) {
            cee_wait_event(timeout);
            any = cee_poll_sockets() > 0;
        } else {
            any = true;
        }
    } else if (any) {
        /* retry the unparked tasks at once */
    } else if (cee_exec.wake_count > 0u && cee_exec.wake_event != NULL) {
        cee_wait_event(timeout); /* or a wake */
    } else if (timeout > 0) {
        bool armed = cee_timer_arm(timeout, false);
        if (armed) {
            (void)WaitForSingleObject(cee_exec.timer, (DWORD)timeout);
        } else {
            Sleep((DWORD)timeout);
        }
        cee_timer_disarm(armed, false);
    }
    return any;
}
#elif defined(CEE_COSMOOS)
/* SYS_poll on the parked tasks' descriptors and the wake pipe, until one is ready, the earliest deadline (`timeout`
   ms, -1 for none) or a wake (ADR 0353 §2.1). A task readied by its descriptor calls again: data, EAGAIN, or the error.
   Beyond SYS_poll's limit a task counts as ready, as on an older CosmoOS. */
static bool cee_wait_cosmoos_poll(int timeout) {
    cosmo_mutex_lock(&cee_exec.wake_lock);
    if (cee_exec.wake_pipe[0] < 0) {
        int fds[2];
        if (pipe(fds) == 0) {
            (void)cosmo_setnonblock(fds[0], 1); /* a full pipe already says "wake up" */
            (void)cosmo_setnonblock(fds[1], 1);
            cee_exec.wake_pipe[0] = fds[0];
            cee_exec.wake_pipe[1] = fds[1]; /* under wake_lock, which cee_poke reads it under */
        }
    }
    if (cee_exec.wake_pending != 0u) {
        timeout = 0; /* a wake came before this wait: look at the descriptors, but do not sleep */
    }
    cee_exec.wake_pending = 0u;
    cosmo_mutex_unlock(&cee_exec.wake_lock);
    cee_cosmo_pollfd small[65];
    cee_cosmo_pollfd *fds = small;
    size_t needed = (size_t)cee_exec.fd_count + 1u;
    if (needed > CEE_COSMO_POLL_MAX) {
        needed = CEE_COSMO_POLL_MAX;
    }
    if (needed > sizeof small / sizeof small[0]) {
        fds = (cee_cosmo_pollfd *)ceesafe_platform_alloc(needed * sizeof *fds);
        if (fds == NULL) {
            cee_out_of_memory();
        }
    }
    bool any = false;
    size_t count = 0;
    if (cee_exec.wake_pipe[0] >= 0) {
        fds[0].handle = cee_exec.wake_pipe[0];
        fds[0].events = (uint16_t)CEE_COSMO_READABLE;
        fds[0].revents = 0;
        count = 1u;
    }
    size_t first = count;
    for (cee_task *t = cee_exec.parked, *next = NULL; t != NULL; t = next) {
        next = t->next;
        if (t->fd < 0) {
            continue;
        }
        if (count == needed) {
            cee_unpark(t); /* past the limit: ready now, to call again */
            any = true;
            timeout = 0;
            continue;
        }
        fds[count].handle = t->fd;
        fds[count].events = (uint16_t)(t->fd_events == POLLOUT ? CEE_COSMO_WRITABLE : CEE_COSMO_READABLE);
        fds[count].revents = 0;
        count += 1u;
    }
    unsigned long long ns = timeout < 0 ? ~0ull : (unsigned long long)timeout * 1000000ull;
    long ready = cosmo_syscall3(SYS_poll, count > 0u ? fds : NULL, count, ns);
    if (ready > 0) {
        if (first == 1u && fds[0].revents != 0) {
            unsigned char drained[64];
            while (cosmo_read(cee_exec.wake_pipe[0], drained, sizeof drained) > 0) {
            }
        }
        /* The parked list in the order the entries were made: a task is readied by its own entry. */
        size_t k = first;
        for (cee_task *t = cee_exec.parked, *next = NULL; t != NULL && k < count; t = next) {
            next = t->next;
            if (t->fd < 0) {
                continue;
            }
            uint16_t r = fds[k].revents;
            k += 1u;
            if ((r & (fds[k - 1u].events | CEE_COSMO_ERROR)) != 0) {
                cee_unpark(t);
                any = true;
            }
        }
    }
    if (fds != small) {
        ceesafe_platform_free(fds);
    }
    return any;
}

/* CosmoOS userland (ADR 0040): without SYS_poll descriptors have no readiness, so a task parked on one is ready now,
   as consoles and files are on Windows; with none, the executor waits on its condition variable until the earliest
   deadline (`timeout` ms, -1 for none) or a wake. With SYS_poll it waits on readiness (ADR 0353). The woken tasks
   and the due deadlines are cee_wait's to ready. */
static bool cee_wait_cosmoos(int timeout) {
    bool any = false;
    if (cee_exec.fd_count > 0u) {
        if (ceesafe_cosmoos_polls()) {
            return cee_wait_cosmoos_poll(timeout);
        }
        for (cee_task *t = cee_exec.parked, *next = NULL; t != NULL; t = next) {
            next = t->next;
            if (t->fd >= 0) {
                cee_unpark(t);
                any = true;
            }
        }
        return any;
    }
    cosmo_mutex_lock(&cee_exec.wake_lock);
    if (cee_exec.wake_pending == 0u && timeout != 0) {
        if (timeout < 0) {
            cosmo_cond_wait(&cee_exec.wake_cond, &cee_exec.wake_lock);
        } else {
            (void)cosmo_cond_timedwait(&cee_exec.wake_cond, &cee_exec.wake_lock, (unsigned long long)timeout * 1000000ull);
        }
    }
    cee_exec.wake_pending = 0u;
    cosmo_mutex_unlock(&cee_exec.wake_lock);
    return any;
}
#else
/* poll(): one entry per descriptor a task waits on, plus the wake pipe while a task waits to be woken. */
static bool cee_wait_poll(int timeout) {
    struct pollfd small[65];
    struct pollfd *fds = small;
    size_t needed = (size_t)cee_exec.active_count + 1u;
    if (needed > sizeof small / sizeof small[0]) {
        fds = (struct pollfd *)ceesafe_platform_alloc(needed * sizeof *fds);
        if (fds == NULL) {
            cee_out_of_memory();
        }
    }
    nfds_t count = 0;
    bool pipe = cee_exec.wake_count > 0u && cee_exec.wake_pipe[0] >= 0;
    if (pipe) {
        fds[0].fd = cee_exec.wake_pipe[0]; /* another thread's wake */
        fds[0].events = POLLIN;
        fds[0].revents = 0;
        count = 1u;
    }
    for (uint32_t k = 0; k < cee_exec.active_count; k++) {
        int32_t fd = cee_exec.active_fds[k];
        const cee_fd_slot *slot = &cee_exec.slots[fd];
        fds[count].fd = fd;
        fds[count].events = (short)((slot->head[0] != NULL ? POLLIN : 0) | (slot->head[1] != NULL ? POLLOUT : 0));
        fds[count].revents = 0;
        count += 1u;
    }
    int ready = poll(count > 0u ? fds : NULL, count, timeout);
    bool any = false;
    for (nfds_t k = 0; ready > 0 && k < count; k++) {
        short r = fds[k].revents;
        if (r == 0) {
            continue;
        }
        if (pipe && k == 0u) {
            unsigned char drained[64];
            cee_drain(cee_exec.wake_pipe[0], drained, sizeof drained);
            continue;
        }
        if ((r & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) != 0 && cee_exec.slots[fds[k].fd].head[0] != NULL) {
            cee_fd_ready(fds[k].fd, 0u);
            any = true;
        }
        if ((r & (POLLOUT | POLLHUP | POLLERR | POLLNVAL)) != 0 && cee_exec.slots[fds[k].fd].head[1] != NULL) {
            cee_fd_ready(fds[k].fd, 1u);
            any = true;
        }
    }
    if (fds != small) {
        ceesafe_platform_free(fds);
    }
    return any;
}

/* kqueue or epoll: the descriptors were armed when their tasks parked, and the wake pipe stays registered. */
static bool cee_wait_reactor(int timeout) {
    if (cee_exec.wake_pipe[0] >= 0 && !cee_exec.pipe_watched) {
#if defined(CEE_KQUEUE)
        cee_kqueue_change(cee_exec.wake_pipe[0], EVFILT_READ, EV_ADD); /* level-triggered, kept */
        cee_exec.pipe_watched = true;
#elif defined(CEE_EPOLL)
        struct epoll_event change;
        ceesafe_mem_set(&change, 0, sizeof change);
        change.events = EPOLLIN;
        change.data.fd = cee_exec.wake_pipe[0];
        cee_exec.pipe_watched = epoll_ctl(cee_exec.reactor, EPOLL_CTL_ADD, cee_exec.wake_pipe[0], &change) == 0;
#endif
    }
    bool any = false;
#if defined(CEE_KQUEUE)
    struct timespec limit = {timeout / 1000, (long)(timeout % 1000) * 1000000L};
    /* An early send (cee_kqueue_change, above or while a task parked) took events already: their tasks are ready, or
       a wake's byte is drained (B16). Either way this call only collects what else there is. */
    bool early = cee_exec.early_ready || cee_exec.pipe_drained;
    cee_exec.early_ready = false;
    if (early) {
        limit.tv_sec = 0;
        limit.tv_nsec = 0;
    }
    any = cee_kqueue_call(timeout < 0 && !early ? NULL : &limit) || early;
#elif defined(CEE_EPOLL)
    struct epoll_event events[64];
    int n = epoll_wait(cee_exec.reactor, events, 64, timeout);
    if (n >= 0 && n < 64) {
        cee_exec.resumes = 0u; /* every event collected (ADR 0191 §2.1) */
    }
    for (int k = 0; k < n; k++) {
        int32_t fd = events[k].data.fd;
        if (fd == cee_exec.wake_pipe[0]) {
            unsigned char drained[64];
            cee_drain(fd, drained, sizeof drained);
            continue;
        }
#if defined(CEE_URING)
        if (cee_exec.uring != NULL && fd == cee_uring_eventfd()) {
            if (cee_uring_drain()) {
                any = true; /* completions: their tasks are readied */
            }
            continue;
        }
#endif
        if ((uint32_t)fd >= cee_exec.slot_count) {
            continue;
        }
        uint32_t r = events[k].events;
        if (cee_exec.edge) {
            cee_fd_slot *slot = &cee_exec.slots[fd];
            uint8_t fired = (uint8_t)(((r & (uint32_t)(EPOLLIN | EPOLLRDHUP | EPOLLHUP | EPOLLERR)) != 0u ? 1u : 0u) |
                                      ((r & (uint32_t)(EPOLLOUT | EPOLLHUP | EPOLLERR)) != 0u ? 2u : 0u));
            if ((r & (uint32_t)(EPOLLRDHUP | EPOLLHUP | EPOLLERR)) != 0u) {
                slot->eof = true; /* a short read no longer means it would block */
            }
            slot->ready |= fired;
            if ((fired & 1u) != 0u && slot->head[0] != NULL) {
                cee_fd_ready(fd, 0u);
                any = true;
            }
            if ((fired & 2u) != 0u && cee_exec.slots[fd].head[1] != NULL) {
                cee_fd_ready(fd, 1u);
                any = true;
            }
            continue;
        }
        cee_exec.slots[fd].armed = 0u; /* one-shot: the descriptor is disabled until armed again */
        if ((r & (uint32_t)(EPOLLIN | EPOLLHUP | EPOLLERR)) != 0u && cee_exec.slots[fd].head[0] != NULL) {
            cee_fd_ready(fd, 0u);
            any = true;
        }
        if ((r & (uint32_t)(EPOLLOUT | EPOLLHUP | EPOLLERR)) != 0u && cee_exec.slots[fd].head[1] != NULL) {
            cee_fd_ready(fd, 1u);
            any = true;
        }
        if (cee_exec.slots[fd].head[0] != NULL || cee_exec.slots[fd].head[1] != NULL) {
            cee_reactor_arm(fd); /* the direction that did not fire still waits */
        }
    }
#else
    (void)timeout;
#endif
    return any;
}
#endif
#endif /* the platforms' waits */

/* While no task can run: waits for the earliest deadline, a descriptor or a wake, then readies what is due. Nothing
   here walks the parked list: deadlines are a heap, descriptors a table, wakes a list. */
#if defined(CEE_FREESTANDING)
/* Freestanding (ADR 0039): the earliest deadline among the parked tasks, then the environment's idle until it or a
   wake; then woken tasks, earliest wake first, and those whose time has come. */
static void cee_wait(void) {
    for (;;) {
        uint64_t deadline = UINT64_MAX;
        for (cee_task *t = cee_exec.parked; t != NULL; t = t->next) {
            uint64_t key = cee_task_key(t);
            if (key < deadline) {
                deadline = key;
            }
        }
        if (deadline == UINT64_MAX && cee_exec.wake_count == 0u) {
            cee_stuck();
        }
        bool any = false;
        for (;;) {
            cee_task *first = NULL;
            uint64_t first_at = UINT64_MAX;
            for (cee_task *w = cee_exec.wake_list; w != NULL; w = w->link_next) {
                uint64_t at = ceesafe_atomic_load_u64(&w->woken);
                if (at != 0u && at < first_at) {
                    first = w;
                    first_at = at;
                }
            }
            if (first == NULL) {
                break;
            }
            ceesafe_atomic_store_u64(&first->woken, 0u);
            cee_unpark(first);
            any = true;
        }
        uint64_t now = ceesafe_async_now();
        for (cee_task *t = cee_exec.parked, *next = NULL; t != NULL; t = next) {
            next = t->next;
            if (cee_task_key(t) <= now) {
                cee_unpark(t);
                any = true;
            }
        }
        if (any) {
            return;
        }
        ceesafe_env_idle(&cee_exec, deadline);
    }
}
#else
/* ADR 0062 §7: one pass over the wake list takes the woken tasks, which then run in the order of their wakes. Walking
   the list once per woken task, as before, cost the woken times the waiting: quadratic for a server whose every
   connection and stream waits on a channel. Without room to sort, that walk is what remains. */
typedef struct cee_woken {
    uint64_t at;
    cee_task *task;
} cee_woken;

/* Heapsort by `at`, ascending: no allocation, and no C library beyond the runtime's (CosmoOS among the hosts). */
static void cee_woken_sift(cee_woken *a, uint32_t root, uint32_t count) {
    for (;;) {
        uint32_t child = 2u * root + 1u;
        if (child >= count) {
            return;
        }
        if (child + 1u < count && a[child + 1u].at > a[child].at) {
            child += 1u;
        }
        if (a[root].at >= a[child].at) {
            return;
        }
        cee_woken swap = a[root];
        a[root] = a[child];
        a[child] = swap;
        root = child;
    }
}

static void cee_woken_sort(cee_woken *a, uint32_t count) {
    for (uint32_t k = count / 2u; k > 0u; k--) {
        cee_woken_sift(a, k - 1u, count);
    }
    for (uint32_t end = count; end > 1u; end--) {
        cee_woken swap = a[0];
        a[0] = a[end - 1u];
        a[end - 1u] = swap;
        cee_woken_sift(a, 0u, end - 1u);
    }
}

static bool cee_ready_woken(void) {
    /* No wake since the last look: nothing on the list is woken, so the walk is skipped (cee-proxy's F9: idle tasks
       waiting on a drain made every wait cost O(waiters)). A wake after the swap counts again for the next look. */
    if (ceesafe_atomic_swap_u64(&cee_exec.wakes, 0u) == 0u) {
        return false;
    }
    uint32_t count = 0u;
    bool room = true;
    for (cee_task *w = cee_exec.wake_list; w != NULL; w = w->link_next) {
        uint64_t at = ceesafe_atomic_load_u64(&w->woken);
        if (at == 0u) {
            continue;
        }
        if (count == cee_exec.woken_capacity) {
            uint32_t capacity = cee_exec.woken_capacity == 0u ? 64u : cee_exec.woken_capacity * 2u;
            cee_woken *grown =
                (cee_woken *)ceesafe_platform_realloc(cee_exec.woken, (size_t)capacity * sizeof *grown);
            if (grown == NULL) {
                room = false;
                break;
            }
            cee_exec.woken = grown;
            cee_exec.woken_capacity = capacity;
        }
        cee_exec.woken[count].at = at;
        cee_exec.woken[count].task = w;
        count += 1u;
    }
    bool any = false;
    if (room) {
        cee_woken_sort(cee_exec.woken, count);
        for (uint32_t k = 0; k < count; k++) {
            cee_task *t = cee_exec.woken[k].task;
            ceesafe_atomic_store_u64(&t->woken, 0u);
            cee_unpark(t);
            any = true;
        }
        return any;
    }
    for (;;) {
        cee_task *first = NULL;
        uint64_t first_at = UINT64_MAX;
        for (cee_task *w = cee_exec.wake_list; w != NULL; w = w->link_next) {
            uint64_t at = ceesafe_atomic_load_u64(&w->woken);
            if (at != 0u && at < first_at) {
                first = w;
                first_at = at;
            }
        }
        if (first == NULL) {
            return any;
        }
        ceesafe_atomic_store_u64(&first->woken, 0u);
        cee_unpark(first);
        any = true;
    }
}

static void cee_wait(void) {
    for (;;) {
        if (cee_exec.heap_count == 0u && cee_exec.fd_count == 0u && cee_exec.wake_count == 0u && cee_exec.op_count == 0u) {
            cee_stuck();
        }
        uint64_t now = ceesafe_async_now();
        int timeout = -1;
        if (cee_exec.heap_count > 0u) {
            uint64_t deadline = cee_task_key(cee_exec.heap[0]);
            timeout = now >= deadline ? 0 : (deadline - now > (uint64_t)INT_MAX ? INT_MAX : (int)(deadline - now));
        }
        bool any = false;
#if defined(_WIN32)
        any = cee_wait_windows(timeout);
#elif defined(CEE_COSMOOS)
        any = cee_wait_cosmoos(timeout);
#else
#if defined(CEE_KQUEUE)
        /* A wake whose byte a full change queue's early send drained (cee_kqueue_change) is in no pipe now: blocking
           would leave its task on the wake list until the next deadline or descriptor (bug B16). Not blocking lets
           the scan below find it. */
        if (cee_exec.pipe_drained) {
            timeout = 0;
        }
#endif
        if (cee_exec.wake_count > 0u || cee_exec.fd_count > 0u || cee_exec.op_count > 0u || timeout != 0) {
            any = cee_reactor_open() ? cee_wait_reactor(timeout) : cee_wait_poll(timeout);
        }
#if defined(CEE_KQUEUE)
        cee_exec.pipe_drained = false; /* the scan below sees every wake so far */
#endif
#endif
        /* Woken tasks, earliest wake first. */
        if (cee_ready_woken()) {
            any = true;
        }
        /* The tasks whose time has come run earliest deadline first, however late the executor woke. */
        now = ceesafe_async_now();
        while (cee_exec.heap_count > 0u && cee_task_key(cee_exec.heap[0]) <= now) {
            cee_unpark(cee_exec.heap[0]);
            any = true;
        }
        if (cee_exec.run != NULL) {
            /* The run's events (ADR 0038): a shared scope cancelled, work to take, or the run's end. */
            uint64_t epoch = ceesafe_atomic_load_u64(&cee_exec.run->cancel_epoch);
            if (epoch != cee_exec.cancel_seen) {
                cee_exec.cancel_seen = epoch;
                cee_wake_waiters();
                any = true;
            }
            /* A listener stopped on another worker (ADR 0297): its number's events went with its socket, so every
               task here waiting to read runs again; a task that waited to accept on it sees the stop, any other
               retries and waits again. Rare (a server's drain), so the walk is not narrowed to the number. */
            uint64_t stops = ceesafe_atomic_load_u64(&cee_exec.run->stop_epoch);
            if (stops != cee_exec.stop_seen) {
                cee_exec.stop_seen = stops;
                if (cee_listener_readers_ready()) {
                    any = true;
                }
            }
            if (ceesafe_atomic_load_u32(&cee_exec.run->queued) > 0u || ceesafe_atomic_load_u32(&cee_exec.run->done) != 0u) {
                return;
            }
        }
        if (any) {
            return;
        }
    }
}
#endif

#if defined(CEE_FREESTANDING)
static void cee_exec_begin(cee_run *run) {
    (void)run; /* one worker */
    ceesafe_mem_set(&cee_exec, 0, sizeof cee_exec);
    cee_exec.wake_pipe[0] = -1;
    cee_exec.wake_pipe[1] = -1;
    cee_exec.reactor = -1;
}

static void cee_exec_end(void) {
}
#else
/* A fresh executor for this thread, a worker of `run` (NULL for a run with one worker). */
static void cee_exec_begin(cee_run *run) {
    cee_exec.ready_head = NULL;
    cee_exec.ready_tail = NULL;
    cee_exec.paused_head = NULL;
    cee_exec.paused_tail = NULL;
    cee_exec.paused_ran = 0u;
    cee_exec.collected_at = 0u;
    cee_exec.parked = NULL;
    cee_exec.current = NULL;
    cee_exec.wake_pipe[0] = -1;
    cee_exec.wake_pipe[1] = -1;
#if defined(_WIN32)
    cee_exec.wake_event = NULL;
    cee_exec.port = NULL;
    cee_exec.timer = NULL;
    cee_exec.timer_wait = NULL;
    cee_exec.timer_tried = false;
#endif
#if defined(CEE_COSMOOS)
    cee_exec.wake_lock = (cosmo_mutex_t)COSMO_MUTEX_INIT;
    cee_exec.wake_cond = (cosmo_cond_t)COSMO_COND_INIT;
    cee_exec.wake_pending = 0u;
#endif
    cee_exec.wake_count = 0u;
    cee_exec.fd_count = 0u;
    cee_exec.file_count = 0u;
    cee_exec.op_count = 0u;
    cee_exec.wake_list = NULL;
    cee_exec.heap = NULL;
    cee_exec.heap_count = 0u;
    cee_exec.heap_capacity = 0u;
    cee_exec.slots = NULL;
    cee_exec.slot_count = 0u;
    cee_exec.active_fds = NULL;
    cee_exec.woken = NULL;
    cee_exec.woken_capacity = 0u;
    cee_exec.wakes = 0u;
    cee_exec.active_count = 0u;
    cee_exec.active_capacity = 0u;
    cee_exec.reactor = -1;
    cee_exec.use_poll = ceesafe_platform_config("CEESAFE_REACTOR_POLL") != 0u;
#if defined(CEE_EPOLL)
    cee_exec.edge = !cee_exec.use_poll && ceesafe_platform_config("CEESAFE_REACTOR_ONESHOT") == 0u;
#endif
#if defined(_WIN32)
    if (!cee_exec.use_poll) {
        cee_exec.port = cee_iocp_port(); /* IOCP by default on Windows (ADR 0035) */
    }
#endif
    cee_exec.pipe_watched = false;
#if defined(CEE_KQUEUE)
    cee_exec.change_count = 0;
    cee_exec.pipe_drained = false;
    cee_exec.early_ready = false;
#endif
#if defined(CEE_URING)
    cee_exec.uring = NULL;
    cee_exec.want_uring = !cee_exec.use_poll && ceesafe_platform_config("CEESAFE_REACTOR_URING") != 0u;
#endif
    cee_exec.run = run;
    cee_exec.pool = NULL; /* set by ceesafe_async_run and cee_worker after this (ADR 0094) */
    cee_exec.cancel_seen = 0u;
    cee_exec.stop_seen = 0u;
    if (run != NULL) {
        cee_open_wake_pipe();
        cee_exec.wake_count += 1u; /* the run's own wakes: new work, a cancellation, its end */
        cee_exec.cancel_seen = ceesafe_atomic_load_u64(&run->cancel_epoch);
        cee_exec.stop_seen = ceesafe_atomic_load_u64(&run->stop_epoch);
        ceesafe_mutex_lock(run->lock);
        run->executors[run->executor_count] = &cee_exec;
        run->executor_count += 1u;
        ceesafe_mutex_unlock(run->lock);
    }
}

static void cee_exec_end(void) {
    if (cee_exec.run != NULL) {
        cee_run *run = cee_exec.run;
        ceesafe_mutex_lock(run->lock); /* before its wake pipe closes: no worker pokes it after this */
        for (uint32_t k = 0; k < run->executor_count; k++) {
            if (run->executors[k] == &cee_exec) {
                run->executors[k] = run->executors[run->executor_count - 1u];
                run->executor_count -= 1u;
                break;
            }
        }
        ceesafe_mutex_unlock(run->lock);
    }
#if defined(_WIN32)
    if (cee_exec.timer_wait != NULL) {
        SetThreadpoolWait(cee_exec.timer_wait, NULL, NULL);
        WaitForThreadpoolWaitCallbacks(cee_exec.timer_wait, TRUE); /* none still running when it is closed */
        CloseThreadpoolWait(cee_exec.timer_wait);
        cee_exec.timer_wait = NULL;
    }
    if (cee_exec.timer != NULL) {
        (void)CloseHandle(cee_exec.timer);
        cee_exec.timer = NULL;
    }
    if (cee_exec.wake_event != NULL) {
        ceesafe_socket_unselect(cee_exec.wake_event); /* before the handle can name anything else */
        (void)CloseHandle(cee_exec.wake_event);
    }
#else
    if (cee_exec.wake_pipe[0] >= 0) {
        (void)ceesafe_fd_close(cee_exec.wake_pipe[0]);
        (void)ceesafe_fd_close(cee_exec.wake_pipe[1]);
    }
#if defined(CEE_URING)
    cee_uring_close();
#endif
    if (cee_exec.reactor >= 0) {
        (void)ceesafe_fd_close(cee_exec.reactor);
    }
#endif
    ceesafe_platform_free(cee_exec.heap);
    ceesafe_platform_free(cee_exec.slots);
    ceesafe_platform_free(cee_exec.active_fds);
    ceesafe_platform_free(cee_exec.woken);
    cee_free_chunks();
}
#endif

/* A child that returned: its block freed, its scope told; the scope's first error cancels its siblings, and its last
   child wakes the task waiting for it, on whichever worker that task runs (ADR 0038). */
static void cee_child_gone(cee_task *t, bool keep);

static void cee_child_done(cee_task *t) { cee_child_gone(t, false); }

/* A child has returned, or (`keep`) is the root of an isolation unit that trapped: its scope is told either way, and
   the second keeps its block, which is never freed (ADR 0175 §2.4). */
static void cee_child_gone(cee_task *t, bool keep) {
    ceesafe_scope *scope = t->scope;
    cee_child_unlink(t); /* before its block is released (ADR 0062) */
    if (!t->embedded && !keep) {
        if (t->release != NULL) {
            t->release(t, t->block_size, _Alignof(cee_max_align_t));
        } else {
#if !defined(CEE_FREESTANDING)
            ceesafe_free(t, CEE_ALLOC_SYSTEM); /* freestanding: every child is from Async.scopeIn's allocator */
#endif
        }
    }
    cee_scope_lock(scope);
    scope->live -= 1u;
    /* A task set's child error cancels no sibling (ADR 0053 §3.3). */
    bool cancel = scope->failed && !scope->set && ceesafe_atomic_load_u32(&scope->cancelled) == 0u;
    cee_task *waiter = NULL;
    if (scope->live == 0u && scope->waiter != NULL) {
        waiter = (cee_task *)scope->waiter;
        scope->waiter = NULL;
    }
    if (waiter == NULL && scope->set) {
        ceesafe_task_set *set = (ceesafe_task_set *)(void *)scope;
        if (set->room_waiter != NULL && scope->live < set->limit) {
            waiter = (cee_task *)set->room_waiter; /* the task waiting to start a child */
            set->room_waiter = NULL;
        }
    }
    /* A spawnSend child may return on another worker than its scope's owner: that worker's tasks are not for this one
       to wake, and from the unlock on the scope itself may end, when another worker's child is its last. */
    bool away = cancel && scope->shared && ((cee_task *)scope->owner)->home != (void *)&cee_exec;
    if (away) {
        ceesafe_atomic_store_u32(&scope->cancelled, 1u);
    }
    cee_scope_unlock(scope);
    if (away) {
        cee_cancel_away();
    } else if (cancel) {
        cee_cancel_scope(scope); /* the first error cancels the other children (type-system.md §40.5) */
    }
    if (waiter != NULL) {
        if (waiter->home == (void *)&cee_exec) {
            cee_unpark(waiter);
        } else {
            cee_wake_task((cee_executor *)waiter->home, waiter);
        }
    }
}

#if !defined(CEE_FREESTANDING)
/* What has come while tasks ran: descriptors, wakes and due timers, collected without blocking and readied behind the
   tasks already ready. After a task paused past its slice (ADR 0189 §2.3, step 3), when a paused task is about to
   run because nothing else is ready (ADR 0191 §2.2), and every CEE_POLL_EVERY resumes of a busy executor (§2.1):
   otherwise it looks only when nothing is ready, and tasks that keep its queue full (an HTTP/2 connection's
   streams, two tasks that compute) would leave a socket's data, a wake or a timer unseen, a heartbeat's among them. */
static void cee_collect(void) {
#if defined(_WIN32)
    (void)cee_wait_windows(0);
#elif defined(CEE_COSMOOS)
    (void)cee_wait_cosmoos(0);
#else
    if (cee_exec.wake_count > 0u || cee_exec.fd_count > 0u || cee_exec.op_count > 0u) {
        (void)(cee_reactor_open() ? cee_wait_reactor(0) : cee_wait_poll(0));
    }
#if defined(CEE_KQUEUE)
    cee_exec.pipe_drained = false; /* the scan below sees every wake so far */
#endif
#endif
    (void)cee_ready_woken();
    if (cee_exec.run != NULL) {
        /* A shared scope cancelled on another worker: a busy worker's parked tasks see it here, an idle one's in its wait. */
        uint64_t epoch = ceesafe_atomic_load_u64(&cee_exec.run->cancel_epoch);
        if (epoch != cee_exec.cancel_seen) {
            cee_exec.cancel_seen = epoch;
            cee_wake_waiters();
        }
    }
    uint64_t now = ceesafe_async_now();
    cee_exec.collected_at = now;
    while (cee_exec.heap_count > 0u && cee_task_key(cee_exec.heap[0]) <= now) {
        cee_unpark(cee_exec.heap[0]);
    }
}
#endif

/* Resumes `t`: whether it returned. */
static bool cee_resume(cee_task *t) {
    return t->scope == NULL ? t->resume.root(t->frame) : t->resume.child(t->frame, t->scope);
}

#if !defined(CEE_FREESTANDING)
/* Resumes `t`, a task of an isolation unit, over a jump point: 1 if it returned, 0 if it waits, -1 if it trapped and
   the panic path jumped back here (ADR 0175 §2.3). The jump point is this function's own, so that the loop that calls
   it keeps no local across a setjmp (gcc's -Wclobbered named two), and nothing here is read after the jump. gcc and
   clang never inline a function that calls setjmp. cee_exec.jump points at `crash` only until the loop restores it,
   right after the return, with no CeeSafe code between. */
static int cee_resume_isolated(cee_task *t) {
    jmp_buf crash;
    cee_exec.jump = &crash;
    cee_exec.jump_depth = ceesafe_entry_depth();
    if (setjmp(crash) != 0) {
        return -1;
    }
    return cee_resume(t) ? 1 : 0;
}
#endif

#if defined(CEE_SLICES)
/* A task paused past its slice: at the back of the paused tasks' queue, on this thread (ADR 0189 §2.3, ADR 0191
   §2.2), with the loop's state as it was around the resume. It registered no wait, so a wake that comes meanwhile is
   stale and is dropped as one. */
static void cee_exec_requeue_paused(cee_task *t, void *outer, jmp_buf *outer_jump, int32_t outer_depth) {
    cee_exec.current = NULL;
    cee_exec.jump = outer_jump;
    cee_exec.jump_depth = outer_depth;
    t->budget = ceesafe_budget_swap(outer);
    cee_collect();
    t->next = NULL;
    if (cee_exec.paused_tail != NULL) {
        cee_exec.paused_tail->next = t;
    } else {
        cee_exec.paused_head = t;
    }
    cee_exec.paused_tail = t;
    cee_exec.paused_ran = ceesafe_async_now();
}

/* ---- The outermost loop on a stack of its own while a slice is in force (ADR 0304 §2.1) ----
 * The loop starts on a pooled stack (cee_slice_loop_run) and resumes a unit's task there with a plain call, over a
 * jump point, as it resumes any other task. Only a pause takes another stack: the paused task keeps the loop's stack,
 * with the loop's frames under it, and a new instance of the loop starts on another (cee_slice_pause), requeueing it
 * first. When a loop goes on with a paused task it switches to that task's stack; the resume ends there, in the old
 * loop's frames, which hand its end over and switch back (cee_slice_run_here), and the stack is started again when it
 * is next taken. The run ends on whichever stack its loop is on, which switches back to the thread's own. */
static void cee_exec_tasks(cee_task *root, uint64_t cancel_at);

/* The stack `t`, a task of a unit, was paused on, taken from its unit; NULL if it was not paused. */
static cee_stack *cee_slice_paused_of(cee_task *t) {
    for (cee_stack **at = &t->unit->paused; *at != NULL; at = &(*at)->next) {
        if ((*at)->task == t) {
            cee_stack *s = *at;
            *at = s->next;
            s->next = NULL;
            return s;
        }
    }
    return NULL;
}

/* Resumes `t` on the loop's own stack. If it paused there and its resume ended later, under a loop that went on with
   it from another stack, this loop instance is an old one: it hands the end over to the live loop and is left. */
static int cee_slice_run_here(cee_task *t, void *outer, jmp_buf *outer_jump, int32_t outer_depth) {
    cee_stack *here = cee_slice.loop;
    here->task = t;
    here->slices = 0u;
    here->ran = 0u;
    here->since = cee_slice_clock(); /* ADR 0193: what a resume has run, measured at each pause; ADR 0306 */
    cee_slice.outer_budget = outer;
    cee_slice.outer_jump = outer_jump;
    cee_slice.outer_depth = outer_depth;
    cee_slice.running = here;
    int resumed = cee_resume_isolated(t);
    if (cee_slice.loop != here) {
        cee_slice.handed = resumed;
        cee_slice_hop(here, cee_slice.loop, true); /* never back: the live loop starts this stack again */
    }
    cee_slice.running = NULL;
    here->task = NULL;
    return resumed;
}

/* Goes on with `t`, paused on stack `s`: 1 returned, 0 waits, -1 trapped, 2 paused again (`s` kept with its unit). */
static int cee_slice_continue(cee_task *t, cee_stack *s) {
    s->since = ceesafe_async_now();
    cee_slice.running = s;
    cee_slice_hop(cee_slice.loop, s, false);
    cee_slice.running = NULL;
    int resumed = cee_slice.handed;
    if (resumed == 2) {
        s->next = t->unit->paused;
        t->unit->paused = s;
    } else {
        cee_slice_recycle(s); /* its frames are an old loop's, left */
    }
    return resumed;
}

/* A loop instance's start on stack `s`: the task whose pause started it requeued, then the loop until the run ends,
   then back to the thread's own stack for good. */
static void cee_slice_loop_main(cee_stack *s) {
#if defined(CEE_SLICE_ASAN)
    const void *bottom = NULL;
    size_t size = 0u;
    __sanitizer_finish_switch_fiber(NULL, &bottom, &size); /* the first arrival */
    if (cee_slice.from_home) {
        cee_slice.bottom = bottom;
        cee_slice.size = size;
    }
#endif
    cee_slice.from_home = false;
    cee_task *t = cee_slice.pending;
    if (t != NULL) {
        cee_slice.pending = NULL;
        cee_bound_waited();
        cee_exec_requeue_paused(t, cee_slice.outer_budget, cee_slice.outer_jump, cee_slice.outer_depth);
    }
    cee_exec_tasks(cee_slice.root, cee_slice.cancel_at);
    cee_slice.ended = s;
    cee_slice_hop(s, NULL, true);
    abort(); /* never switched back to */
}

/* The outermost loop of this thread, run on a stack of its own (§2.1): false if none can be had, and the loop then
   runs on the thread's own stack. */
static bool cee_slice_loop_run(cee_task *root, uint64_t cancel_at) {
    if (cee_bound.depth != 1u || ceesafe_atomic_load_ord_u64(&cee_run_slice_ms, 0) == 0u) {
        return false;
    }
    cee_stack *s = cee_slice_take(CEE_STACK_LOOP);
    if (s == NULL) {
        cee_slice.no_loop = true;
        return false;
    }
    cee_slice.root = root;
    cee_slice.cancel_at = cancel_at;
    cee_slice.loop = s;
    cee_slice.from_home = true;
    cee_slice_hop(NULL, s, false);
    cee_slice.loop = NULL;
    cee_slice_recycle(cee_slice.ended);
    cee_slice.ended = NULL;
    return true;
}
#endif

/* Runs tasks until `root` returns, or, for a worker (root NULL), until the run is done. */
static void cee_exec_tasks(cee_task *root, uint64_t cancel_at) {
    for (;;) {
#if defined(CEE_SLICES)
        /* A slice set while the outermost loop runs on the thread's own stack (Async.runSlice in the program's own
           async code, as httpserver's App.run does): between two resumes, the loop goes on on a stack of its own, and
           this instance only waits for the run's end (ADR 0304 §2.1). */
        if (cee_slice.loop == NULL && !cee_slice.no_loop && cee_bound.depth == 1u &&
            ceesafe_atomic_load_ord_u64(&cee_run_slice_ms, 0) != 0u) {
            if (cee_slice_loop_run(root, cancel_at)) {
                return;
            }
            cee_slice.no_loop = true; /* no stack: ADR 0189's way for this run */
        }
#endif
#if !defined(CEE_FREESTANDING)
        /* A busy executor, which never runs out of ready tasks and so never waits, collects what has come without
           blocking once a millisecond has passed since it last did, reading the clock every CEE_POLL_EVERY
           resumes (ADR 0191 §2.1): descriptors, wakes and due timers. A collection every CEE_POLL_EVERY resumes
           cost h2c 15 % of its rate, a system call every few requests. Otherwise a
           queue kept full, by an HTTP/2 connection's streams or by tasks that compute, leaves them unseen for as
           long as it stays full: a worker's heartbeat timer never fired under h2c load, and its supervisor killed
           it. Under epoll it also finds what an edge-triggered wait that ended without its event (cancelled, or
           due) left in epoll: a read raced against a deadline already passed, again and again, as a loop running
           behind does, would otherwise never see what came (ClayWind's browser host lost its input). */
        if (cee_exec.ready_head != NULL || cee_exec.paused_head != NULL) {
            cee_exec.resumes += 1u;
            if (cee_exec.resumes >= CEE_POLL_EVERY) {
                cee_exec.resumes = 0u;
                if (ceesafe_async_now() - cee_exec.collected_at >= 1u) {
                    cee_collect();
                }
            }
        }
#endif
        cee_task *t = NULL;
#if defined(CEE_SLICES)
        /* A task paused past its slice waits in a queue of its own (ADR 0191 §2.2): it runs when no other task is
           ready, once what has come is collected, or when a slice has passed since a paused task last ran, so that
           the others have at least every other slice and it is never starved. Put back in the one queue, it went
           behind the tasks ready at its pause but before every task they woke, and a request that hands work from
           task to task (a connection and its isolated request) waited a whole slice at each hand-off. */
        if (cee_exec.paused_head != NULL) {
            if (cee_exec.ready_head == NULL) {
                cee_collect();
            }
            if (cee_exec.ready_head == NULL ||
                ceesafe_async_now() - cee_exec.paused_ran >= ceesafe_atomic_load_ord_u64(&cee_run_slice_ms, 0)) {
                t = cee_exec.paused_head;
                cee_exec.paused_head = t->next;
                if (cee_exec.paused_head == NULL) {
                    cee_exec.paused_tail = NULL;
                }
                t->next = NULL;
            }
        }
        if (t == NULL) {
            t = cee_take_ready();
        }
#else
        t = cee_take_ready();
#endif
        if (t == NULL) {
            t = cee_steal();
        }
        if (t == NULL) {
            if (root == NULL && ceesafe_atomic_load_u32(&cee_exec.run->done) != 0u && cee_exec.parked == NULL) {
                break; /* the root returned, so every child has: nothing is left here */
            }
            cee_wait();
            continue;
        }
#if !defined(CEE_FREESTANDING)
        if (t->unit != NULL && cee_unit_dead(t->unit)) {
#if defined(CEE_SLICES)
            if (t->unit->paused != NULL) {
                cee_slice_drop(t); /* paused when its unit died: its stack goes (ADR 0189 §2.3) */
            }
#endif
            continue; /* a task of a unit that trapped never runs again, whatever woke it (ADR 0175 §2.2) */
        }
#endif
        t->home = &cee_exec;
        cee_exec.current = t;
#if !defined(CEE_FREESTANDING)
        /* The task's budget is the thread's while the task runs (ADR 0170), and what the task left current is the
           task's when it parks. */
        void *outer = ceesafe_budget_swap(t->budget);
        /* A task of an isolation unit is resumed over a jump point (cee_resume_isolated): a trap in it comes back
           as -1 (ADR 0175 §2.3). */
        jmp_buf *outer_jump = cee_exec.jump;
        int32_t outer_depth = cee_exec.jump_depth;
        int resumed;
#if defined(CEE_SLICES)
        /* A task of a unit, under a slice, runs on a stack of its own, or goes on on the one it was paused on (ADR
           0189 §2.2). With the outermost loop itself on a stack (ADR 0304 §2.1), it runs on the loop's stack unless
           it was paused. */
        cee_stack *stack = NULL;
        uint64_t slice = 0u;
        bool on_loop = false;
        if (t->unit != NULL) {
            if (cee_slice.loop != NULL && cee_bound.depth == 1u) {
                slice = ceesafe_atomic_load_ord_u64(&cee_run_slice_ms, 0);
                stack = cee_slice_paused_of(t);
                on_loop = stack == NULL && slice != 0u;
            } else {
                stack = cee_slice_stack_for(t);
                slice = stack != NULL ? ceesafe_atomic_load_ord_u64(&cee_run_slice_ms, 0) : 0u;
            }
        }
        cee_bound_resume(t, stack != NULL || on_loop ? slice : 0u);
#elif defined(CEE_POLLS)
        cee_bound_resume(t, 0u); /* a new epoch for the monitor, with this task's bound (ADR 0186 §2.2) */
#endif
        if (t->unit != NULL) {
#if defined(CEE_SLICES)
            if (on_loop) {
                resumed = cee_slice_run_here(t, outer, outer_jump, outer_depth);
            } else if (stack != NULL) {
                resumed = cee_slice.loop != NULL && cee_bound.depth == 1u ? cee_slice_continue(t, stack)
                                                                            : cee_slice_resume(t, stack);
            } else {
                resumed = cee_resume_isolated(t);
            }
#else
            resumed = cee_resume_isolated(t);
#endif
        } else {
            cee_exec.jump = NULL; /* a trap in a task of no unit ends the process, also under an outer executor's unit */
            resumed = cee_resume(t) ? 1 : 0;
        }
#if defined(CEE_POLLS)
        cee_bound_waited(); /* it waits, returned or trapped: its word is cleared (§2.2, step 5) */
#endif
        if (resumed < 0) {
            cee_exec.jump = outer_jump;
            cee_exec.jump_depth = outer_depth;
            cee_exec.current = NULL;
            (void)ceesafe_budget_swap(outer); /* what the task had current is its unit's, and stays held */
            cee_unit_crash(t);
            /* It is never resumed. If this resume registered a wait, the task is parked as if it had returned to
               wait, so that whatever wakes it finds it where a waiting task is; it is then dropped above. */
            if (t->deadline != UINT64_MAX || t->fd >= 0 || t->on_scope || t->on_wake || t->on_op) {
                cee_park(t);
            }
            continue;
        }
#if defined(CEE_SLICES)
        if (resumed == 2) {
            cee_exec_requeue_paused(t, outer, outer_jump, outer_depth);
            continue;
        }
#endif
        bool done = resumed > 0;
#else
        bool done = cee_resume(t);
#endif
        cee_exec.current = NULL;
#if !defined(CEE_FREESTANDING)
        cee_exec.jump = outer_jump;
        cee_exec.jump_depth = outer_depth;
        if (!done) {
            t->budget = ceesafe_budget_swap(outer);
        }
#endif
        if (!done) {
            /* A wake counts only when this resume registered a wait on one. Any other is stale: aimed at a wait the
               task already left (Async.blocking's thread sets `done` before it wakes, so a task that sees `done`
               first is woken afterwards). Readying it here would leave its real registrations in place: its scope's
               `waiter` (a returning child then readies it twice, and the ready queue loops), or its `fd` (a later
               wait on a wake then aborts: "a task waits on a descriptor and a wake at once"). */
            if (ceesafe_atomic_swap_u64(&t->woken, 0u) != 0u && t->on_wake) {
                t->on_wake = false;
                t->channel_wait = false;
                cee_exec.wake_count -= 1u;
                t->deadline = UINT64_MAX;
                t->fd = -1;
                cee_ready(t); /* woken between its check and its park */
                continue;
            }
            if (t->deadline == UINT64_MAX && t->fd < 0 && !t->on_scope && !t->on_wake && !t->on_op && !(t->shields > 0u)) {
                cee_stuck(); /* parked without registering anything: nothing can wake it */
            }
            cee_park(t);
#if defined(CEE_FREESTANDING)
            (void)cancel_at; /* the cancellation sweep is the hosted runtime's (testing.md §1) */
#else
            if (ceesafe_atomic_load_u32(&cee_counting) != 0u && ceesafe_atomic_add_ord_u64(&cee_suspensions, 1u, 0) + 1u == cancel_at &&
                cee_cancel_root != NULL) {
                ceesafe_atomic_store_u32(&cee_cancel_root->cancelled, 1u); /* the sweep's cancellation (testing.md §1) */
                cee_wake_waiters();
                if (cee_exec.run != NULL) {
                    (void)ceesafe_atomic_add_u64(&cee_exec.run->cancel_epoch, 1u);
                    cee_run_poke(cee_exec.run);
                }
            }
#endif
            continue;
        }
#if !defined(CEE_FREESTANDING)
        /* A task that returned: its block is freed under its budget, which then loses the task's name for it. */
        if (t == root) {
            ceesafe_budget_release(ceesafe_budget_swap(outer));
            break;
        }
        cee_unit *finished = t->unit != NULL && t->unit->root == t ? t->unit : NULL;
        cee_child_done(t);
        ceesafe_budget_release(ceesafe_budget_swap(outer));
        if (finished != NULL) {
            cee_unit_end(finished); /* its root returned, so every task under it has */
        }
#else
        if (t == root) {
            break; /* its scopes have ended, so every child has returned */
        }
        cee_child_done(t);
#endif
    }
}

/* The executor's loop on this thread, in the monitor's registry while it runs (ADR 0186 §2.2, step 3). */
static void cee_exec_loop(cee_task *root, uint64_t cancel_at) {
#if defined(CEE_POLLS)
    uint64_t outer_slice;
    uint64_t outer = cee_bound_enter(&outer_slice);
#if defined(CEE_SLICES)
    if (!cee_slice_loop_run(root, cancel_at)) {
        cee_exec_tasks(root, cancel_at);
    }
#else
    cee_exec_tasks(root, cancel_at);
#endif
    cee_bound_leave(outer, outer_slice);
#else
    cee_exec_tasks(root, cancel_at);
#endif
}

#if defined(CEE_FREESTANDING)
/* Freestanding (ADR 0039): one worker; the executor lives in this frame, named by the environment's slot. */
void ceesafe_async_run(void *frame, bool (*resume)(void *), const ceesafe_frame_info *info) {
    cee_executor executor;
    void **slot = ceesafe_env_slot();
    void *saved = *slot;
    *slot = &executor;
    cee_exec_begin(NULL);
    cee_task root;
    cee_task_init(&root, frame, NULL, info);
    root.resume.root = resume;
    cee_exec.root = &root;
    cee_ready(&root);
    cee_exec_loop(&root, 0u);
    cee_exec_end();
    *slot = saved;
}
#else
typedef struct {
    cee_run *run;
    cee_task *root;
    uint64_t cancel_at;
    cee_bpool *pool;
} cee_worker_start;

static void *cee_worker(void *arg) {
    cee_worker_start *start = (cee_worker_start *)arg;
    cee_executor saved = cee_exec;
    cee_task *saved_root = cee_cancel_root;
    cee_cancel_root = start->root; /* the sweep may count its point on any worker */
    cee_exec_begin(start->run);
    cee_exec.pool = start->pool;
    cee_exec_loop(NULL, start->cancel_at);
    cee_exec_end();
    cee_cancel_root = saved_root;
    cee_exec = saved;
    return NULL;
}

void ceesafe_async_run(void *frame, bool (*resume)(void *), const ceesafe_frame_info *info) {
    void *locals = cee_locals_now(); /* the root has the caller's task-local values (ADR 0366 §2.3) */
    uint32_t workers = cee_next_workers;
    cee_next_workers = 0u;
    if (workers > CEE_MAX_WORKERS) {
        workers = CEE_MAX_WORKERS;
    }
    cee_executor saved = cee_exec;
    cee_task *saved_root = cee_cancel_root;
    cee_run run;
    cee_run *shared = NULL;
    if (workers > 1u) {
        ceesafe_mem_set(&run, 0, sizeof run);
        run.lock = ceesafe_mutex_create();
        run.workers = workers;
        if (run.lock != NULL) {
            shared = &run; /* without a lock, one worker: the result is the same (ADR 0038 §3.3) */
        }
    }
    cee_exec_begin(shared);
    cee_bpool pool; /* Async.blocking's threads, shared by the run's workers (ADR 0094) */
    cee_bpool_init(&pool);
    cee_exec.pool = &pool;
    uint64_t cancel_at = ceesafe_test_reports ? ceesafe_test_cancel_at : ceesafe_platform_config("CEESAFE_CANCEL_AT");
    bool cancel_report = ceesafe_test_reports || ceesafe_platform_config("CEESAFE_CANCEL_REPORT") != 0u;
    if (cancel_report || cancel_at != 0u) {
        ceesafe_atomic_store_u32(&cee_counting, 1u); /* stays on once any run sweeps or reports: a later run's count goes on from there */
    }
    cee_task root;
    cee_task_init(&root, frame, NULL, info);
    root.locals = locals;
    root.resume.root = resume;
    cee_cancel_root = &root;
    cee_thread *threads[CEE_MAX_WORKERS];
    cee_worker_start start = {shared, &root, cancel_at, &pool};
    uint32_t started = 0u;
    if (shared != NULL) {
        for (uint32_t k = 1u; k < workers; k++) {
            threads[started] = ceesafe_thread_start(cee_worker, &start);
            if (threads[started] != NULL) {
                started += 1u; /* a worker that cannot start leaves fewer: the result is the same */
            }
        }
    }
    cee_ready(&root);
    cee_exec_loop(&root, cancel_at);
    if (shared != NULL) {
        ceesafe_atomic_store_u32(&run.done, 1u);
        cee_run_poke(&run);
        for (uint32_t k = 0; k < started; k++) {
            ceesafe_thread_join(threads[k]);
        }
    }
    cee_bpool_end(&pool); /* every blocking call has finished: its idle threads leave and are joined */
    cee_exec_end();
    if (shared != NULL) {
        ceesafe_mutex_destroy(run.lock);
    }
    if (cancel_report) {
        char line[128];
        int length = snprintf(line, sizeof line, "ceesafe cancel: points=%llu woken=%llu visited=%llu\n",
                              (unsigned long long)ceesafe_atomic_load_ord_u64(&cee_suspensions, 0),
                              (unsigned long long)ceesafe_atomic_load_ord_u64(&cee_cancel_woken, 0),
                              (unsigned long long)ceesafe_atomic_load_ord_u64(&cee_cancel_visited, 0));
        ceesafe_platform_write_stderr((const uint8_t *)line, (size_t)length);
    }
    cee_cancel_root = saved_root;
    cee_exec = saved;
}
#endif

#if !defined(CEE_FREESTANDING)
/* ---- Channels (ADR 0032) ---- */

typedef struct cee_chan_node {
    struct cee_chan_node *next;
    struct cee_chan_node *prev;
    cee_task *task;
    cee_executor *executor;
    uint64_t queued;
} cee_chan_node;

_Static_assert(sizeof(cee_chan_node) <= sizeof(ceesafe_chan_node), "ceesafe_chan_node holds a wait node");

typedef struct cee_chan {
    uint32_t lock;
    uint64_t refs;     /* ceesafe_atomic_* */
    uint64_t epoch;    /* ceesafe_atomic_*: advances on every send, receive and close */
    uint64_t capacity;
    uint64_t stride;
    uint64_t head;
    uint64_t count;
    bool closed;
    uint32_t blocked;  /* threads waiting in ceesafe_chan_wait (ceesafe_atomic_*) */
    cee_chan_node *waiters;
#if defined(_WIN32)
    SRWLOCK m;
    CONDITION_VARIABLE cv;
#elif defined(CEE_COSMOOS)
    cosmo_mutex_t m; /* ADR 0040 */
    cosmo_cond_t cv;
#else
    pthread_mutex_t m;
    pthread_cond_t cv;
#endif
    unsigned char *data;
} cee_chan;

static void cee_chan_lock(cee_chan *c) {
    while (ceesafe_atomic_swap_ord_u32(&c->lock, 1u, 1) != 0u) {
        while (ceesafe_atomic_load_ord_u32(&c->lock, 0) != 0u) {
#if !defined(_WIN32) && !defined(CEE_COSMOOS)
            sched_yield(); /* CosmoOS has none in its libc: the loop retries (ADR 0040) */
#endif
        }
    }
}

static void cee_chan_unlock(cee_chan *c) {
    ceesafe_atomic_store_ord_u32(&c->lock, 0u, 2);
}

void *ceesafe_chan_create(uint64_t capacity, uint64_t size, uint64_t align) {
    uint64_t stride = size == 0u ? 1u : (size + align - 1u) / align * align;
    uint64_t head = (sizeof(cee_chan) + 15u) / 16u * 16u;
    if (capacity > (UINT64_MAX - head) / stride) {
        return NULL;
    }
    unsigned char *block = (unsigned char *)ceesafe_alloc((size_t)(head + capacity * stride), CEE_ALLOC_SYSTEM);
    if (block == NULL) {
        return NULL;
    }
    cee_chan *c = (cee_chan *)(void *)block;
    c->lock = 0u;
    c->refs = 1u;
    c->epoch = 0u;
    c->capacity = capacity;
    c->stride = stride;
    c->head = 0u;
    c->count = 0u;
    c->closed = false;
    c->blocked = 0u;
    c->waiters = NULL;
#if defined(_WIN32)
    InitializeSRWLock(&c->m);
    InitializeConditionVariable(&c->cv);
#elif defined(CEE_COSMOOS)
    c->m = (cosmo_mutex_t)COSMO_MUTEX_INIT;
    c->cv = (cosmo_cond_t)COSMO_COND_INIT;
#else
    (void)pthread_mutex_init(&c->m, NULL);
    (void)pthread_cond_init(&c->cv, NULL);
#endif
    c->data = block + head;
    return c;
}

void ceesafe_chan_retain(void *channel) {
    (void)ceesafe_atomic_add_ord_u64(&((cee_chan *)channel)->refs, 1u, 0);
}

bool ceesafe_chan_release(void *channel) {
    return ceesafe_atomic_add_ord_u64(&((cee_chan *)channel)->refs, UINT64_MAX, 3) == 1u;
}

void ceesafe_chan_free(void *channel) {
    cee_chan *c = (cee_chan *)channel;
#if !defined(_WIN32) && !defined(CEE_COSMOOS)
    (void)pthread_cond_destroy(&c->cv);
    (void)pthread_mutex_destroy(&c->m);
#endif
    ceesafe_free(c, CEE_ALLOC_SYSTEM);
}

/* After a change, under the lock: the epoch moves, every waiting task is woken (each retries), and blocked threads are
 * signalled. Waking everyone keeps the waits simple; FIFO order among waiters is kept by their order of retrying. */
static void cee_chan_changed(cee_chan *c) {
    (void)ceesafe_atomic_add_u64(&c->epoch, 1u);
    /* New waiters are at the head: wake from the tail, the oldest first (ADR 0032 §3.4). */
    cee_chan_node *last = c->waiters;
    while (last != NULL && last->next != NULL) {
        last = last->next;
    }
    for (cee_chan_node *w = last; w != NULL; w = w->prev) {
        w->queued = 0u;
        cee_wake_task(w->executor, w->task);
    }
    c->waiters = NULL;
}

static void cee_chan_signal(cee_chan *c) {
    if (ceesafe_atomic_load_u32(&c->blocked) != 0u) {
#if defined(_WIN32)
        AcquireSRWLockExclusive(&c->m);
        WakeAllConditionVariable(&c->cv);
        ReleaseSRWLockExclusive(&c->m);
#elif defined(CEE_COSMOOS)
        cosmo_mutex_lock(&c->m);
        cosmo_cond_broadcast(&c->cv);
        cosmo_mutex_unlock(&c->m);
#else
        (void)pthread_mutex_lock(&c->m);
        (void)pthread_cond_broadcast(&c->cv);
        (void)pthread_mutex_unlock(&c->m);
#endif
    }
}

void *ceesafe_chan_begin_send(void *channel, uint32_t *status, uint64_t *epoch) {
    cee_chan *c = (cee_chan *)channel;
    cee_chan_lock(c);
    *epoch = ceesafe_atomic_load_u64(&c->epoch);
    if (c->closed) {
        *status = 2u;
    } else if (c->count == c->capacity) {
        *status = 1u;
    } else {
        *status = 0u;
        return c->data + ((c->head + c->count) % c->capacity) * c->stride; /* the lock is kept until end */
    }
    cee_chan_unlock(c);
    return NULL;
}

void ceesafe_chan_end_send(void *channel) {
    cee_chan *c = (cee_chan *)channel;
    c->count += 1u;
    cee_chan_changed(c);
    cee_chan_unlock(c);
    cee_chan_signal(c);
}

void *ceesafe_chan_begin_recv(void *channel, uint32_t *status, uint64_t *epoch) {
    cee_chan *c = (cee_chan *)channel;
    cee_chan_lock(c);
    *epoch = ceesafe_atomic_load_u64(&c->epoch);
    if (c->count > 0u) {
        *status = 0u;
        return c->data + c->head * c->stride; /* the lock is kept until end */
    }
    *status = c->closed ? 2u : 1u;
    cee_chan_unlock(c);
    return NULL;
}

void ceesafe_chan_end_recv(void *channel) {
    cee_chan *c = (cee_chan *)channel;
    c->head = (c->head + 1u) % c->capacity;
    c->count -= 1u;
    cee_chan_changed(c);
    cee_chan_unlock(c);
    cee_chan_signal(c);
}

bool ceesafe_chan_closed(void *channel) {
    cee_chan *c = (cee_chan *)channel;
    cee_chan_lock(c);
    bool closed = c->closed;
    cee_chan_unlock(c);
    return closed;
}

void ceesafe_chan_close(void *channel) {
    cee_chan *c = (cee_chan *)channel;
    cee_chan_lock(c);
    c->closed = true;
    cee_chan_changed(c);
    cee_chan_unlock(c);
    cee_chan_signal(c);
}

/* A thread's wait (send and recv, `sleep`): until the epoch moves from the one its begin saw. */
void ceesafe_chan_wait(void *channel, uint64_t epoch) {
    cee_chan *c = (cee_chan *)channel;
    (void)ceesafe_atomic_add_u32(&c->blocked, 1u);
#if defined(_WIN32)
    AcquireSRWLockExclusive(&c->m);
    while (ceesafe_atomic_load_u64(&c->epoch) == epoch) {
        (void)SleepConditionVariableSRW(&c->cv, &c->m, INFINITE, 0);
    }
    ReleaseSRWLockExclusive(&c->m);
#elif defined(CEE_COSMOOS)
    cosmo_mutex_lock(&c->m);
    while (ceesafe_atomic_load_u64(&c->epoch) == epoch) {
        cosmo_cond_wait(&c->cv, &c->m);
    }
    cosmo_mutex_unlock(&c->m);
#else
    (void)pthread_mutex_lock(&c->m);
    while (ceesafe_atomic_load_u64(&c->epoch) == epoch) {
        (void)pthread_cond_wait(&c->cv, &c->m);
    }
    (void)pthread_mutex_unlock(&c->m);
#endif
    (void)ceesafe_atomic_add_u32(&c->blocked, UINT32_MAX);
}

/* `recvTimeout` (ADR 0222 §2.2): as ceesafe_chan_wait, until the epoch moves or ceesafe_async_now() reaches `deadline`.
 * The time left is measured on the monotonic clock before each wait; POSIX's wait counts on the realtime clock, so a
 * jump of it ends one wait early or late by the jump, and the caller's own check of the deadline decides. */
void ceesafe_chan_wait_until(void *channel, uint64_t epoch, uint64_t deadline) {
    cee_chan *c = (cee_chan *)channel;
    (void)ceesafe_atomic_add_u32(&c->blocked, 1u);
#if defined(_WIN32)
    AcquireSRWLockExclusive(&c->m);
#elif defined(CEE_COSMOOS)
    cosmo_mutex_lock(&c->m);
#else
    (void)pthread_mutex_lock(&c->m);
#endif
    for (;;) {
        uint64_t now = ceesafe_async_now();
        if (ceesafe_atomic_load_u64(&c->epoch) != epoch || now >= deadline) {
            break;
        }
        uint64_t ms = deadline - now;
        if (ms > 1000u) {
            ms = 1000u; /* a second at most per wait, so a clock's jump costs at most that */
        }
#if defined(_WIN32)
        (void)SleepConditionVariableSRW(&c->cv, &c->m, (DWORD)ms, 0);
#elif defined(CEE_COSMOOS)
        (void)cosmo_cond_timedwait(&c->cv, &c->m, (unsigned long long)ms * 1000000ull);
#else
        struct timespec until;
        (void)clock_gettime(CLOCK_REALTIME, &until);
        until.tv_sec += (time_t)(ms / 1000u);
        until.tv_nsec += (long)(ms % 1000u) * 1000000L;
        if (until.tv_nsec >= 1000000000L) {
            until.tv_sec += 1;
            until.tv_nsec -= 1000000000L;
        }
        (void)pthread_cond_timedwait(&c->cv, &c->m, &until);
#endif
    }
#if defined(_WIN32)
    ReleaseSRWLockExclusive(&c->m);
#elif defined(CEE_COSMOOS)
    cosmo_mutex_unlock(&c->m);
#else
    (void)pthread_mutex_unlock(&c->m);
#endif
    (void)ceesafe_atomic_add_u32(&c->blocked, UINT32_MAX);
}

/* A task's wait: false if the epoch already moved (retry at once); else its node is queued and the task waits to be
 * woken (or cancelled: a channel's wait is cancellable, type-system.md §40.7). */
bool ceesafe_chan_park(void *channel, void *wait, uint64_t epoch) {
    cee_chan *c = (cee_chan *)channel;
    cee_chan_node *node = (cee_chan_node *)(void *)wait;
    cee_open_wake_pipe();
    cee_chan_lock(c);
    if (ceesafe_atomic_load_u64(&c->epoch) != epoch) {
        cee_chan_unlock(c);
        return false;
    }
    node->task = cee_exec.current;
    node->executor = &cee_exec;
    node->queued = 1u;
    node->prev = NULL;
    node->next = c->waiters;
    if (c->waiters != NULL) {
        c->waiters->prev = node;
    }
    c->waiters = node;
    cee_task *t = cee_exec.current;
    if (!t->on_wake) {
        t->on_wake = true;
        t->channel_wait = true;
        cee_exec.wake_count += 1u;
    }
    cee_chan_unlock(c);
    return true;
}

void ceesafe_chan_unpark(void *channel, void *wait) {
    cee_chan *c = (cee_chan *)channel;
    cee_chan_node *node = (cee_chan_node *)(void *)wait;
    cee_chan_lock(c);
    if (node->queued != 0u) {
        if (node->prev != NULL) {
            node->prev->next = node->next;
        } else {
            c->waiters = node->next;
        }
        if (node->next != NULL) {
            node->next->prev = node->prev;
        }
        node->queued = 0u;
    }
    cee_chan_unlock(c);
}

/* ---- Process signals (ADRs 0125, 0140 and 0326; type-system.md §26.15; lib/std's ProcessSignals) ----
 * One subscription for the process at a time. While it lasts, the requests to end the process (CEE_SIGNAL_INTERRUPT:
 * SIGINT, Ctrl+C, Ctrl+Break; CEE_SIGNAL_TERMINATE: SIGTERM, the console's close, logoff and shutdown) and POSIX's
 * SIGHUP (CEE_SIGNAL_HANGUP, ADR 0140), SIGUSR1 and SIGUSR2 (CEE_SIGNAL_USER1 and CEE_SIGNAL_USER2, ADR 0326) do not
 * end it:
 * each is sent as a u32 into the subscription's channel (ADR 0032), which threads and tasks receive from as from any
 * channel. A full channel already holds requests nobody has taken, and the new one is dropped. No code of the
 * program, and nothing that locks or allocates, runs in a signal handler:
 * - POSIX: the handler sets a bit (atomically) and writes a byte to a pipe; a thread of the runtime, started by the
 *   subscription and joined at its end, waits on the pipe and sends what the bits say. The pipe is made once and kept
 *   for the process's life, so a handler that is still running when a subscription ends writes to the same pipe.
 * - Windows: the console calls the handler on a thread of its own, which sends at once. For the console's close,
 *   logoff and shutdown the system ends the process when the handler returns, so it does not: the program has until
 *   it returns from main, or the system's own limit (5 s for a close).
 * Ending the subscription restores what was there before: the next request ends the process, as before any.
 * A process made by fork() has no subscription, whatever its parent had: the thread that sends is the parent's alone,
 * so the child gets back what the signals did before (a request ends it), a pipe of its own when it subscribes, and
 * may subscribe for itself. The parent's ProcessSignals value, copied into the child with the rest, is dead there:
 * unsubscribing names the channel, so dropping it in the child ends nothing.
 * CosmoOS (ADR 0432) is as POSIX, with what it lacks left out: no process is made by fork there, and a pipe's end
 * cannot be made non-blocking, so the thread reads the pipe a byte at a time and a handler writes only when it set the
 * first bit since the thread last took them: the pipe never fills. Hosted only. */
#if !defined(CEE_FREESTANDING)
#define CEE_SIGNAL_INTERRUPT 1u
#define CEE_SIGNAL_TERMINATE 2u
#define CEE_SIGNAL_HANGUP 3u     /* the value sent; its bit in cee_signal_pending is CEE_SIGNAL_HANGUP_BIT */
#define CEE_SIGNAL_HANGUP_BIT 4u
#define CEE_SIGNAL_USER1 4u      /* SIGUSR1 (ADR 0326): the value sent; its bit is CEE_SIGNAL_USER1_BIT */
#define CEE_SIGNAL_USER1_BIT 8u
#define CEE_SIGNAL_USER2 5u      /* SIGUSR2 */
#define CEE_SIGNAL_USER2_BIT 16u

static uint32_t cee_signal_lock; /* a spin lock (ceesafe_atomic_*): the subscription's start and end, and a send */
static void *cee_signal_channel; /* the subscription's channel, with a count of its own; NULL when there is none */

static void cee_signal_enter(void) {
    while (ceesafe_atomic_cas_u32(&cee_signal_lock, 0u, 1u) != 0u) {
    }
}

static void cee_signal_leave(void) { ceesafe_atomic_store_u32(&cee_signal_lock, 0u); }

/* Channel.trySend, from C: the value is a u32, so nothing is dropped when the channel is full. */
static void cee_signal_send(void *channel, uint32_t which) {
    uint32_t status = 0;
    uint64_t epoch = 0;
    uint32_t *slot = (uint32_t *)ceesafe_chan_begin_send(channel, &status, &epoch);
    if (status == 0u) {
        *slot = which;
        ceesafe_chan_end_send(channel);
    }
}

#if defined(_WIN32)
static BOOL WINAPI cee_signal_handler(DWORD kind) {
    /* Ctrl+Break is a request to terminate (ADR 0173 §9): it is the one event a process can send to another's
       group, so it is what ChildProcess.terminate sends, and what stands for SIGTERM on Windows. */
    uint32_t which = kind == CTRL_C_EVENT ? CEE_SIGNAL_INTERRUPT : CEE_SIGNAL_TERMINATE;
    cee_signal_enter();
    void *channel = cee_signal_channel;
    if (channel != NULL) cee_signal_send(channel, which);
    cee_signal_leave();
    if (channel == NULL) return FALSE; /* no subscription: the next handler, or the system's default */
    /* A close, logoff or shutdown ends the process when this returns, so it does not return: the program ends
       itself. Ctrl+Break ends nothing by itself, and its handler returns. */
    if (which == CEE_SIGNAL_TERMINATE && kind != CTRL_BREAK_EVENT) Sleep(INFINITE);
    return TRUE;
}

int64_t ceesafe_signal_subscribe(void *channel) {
    cee_signal_enter();
    if (cee_signal_channel != NULL) {
        cee_signal_leave();
        return -(int64_t)EEXIST;
    }
    ceesafe_chan_retain(channel);
    cee_signal_channel = channel;
    cee_signal_leave();
    if (!SetConsoleCtrlHandler(cee_signal_handler, TRUE)) {
        ceesafe_signal_unsubscribe(channel);
        return -(int64_t)EOPNOTSUPP;
    }
    return 0;
}

void ceesafe_signal_unsubscribe(void *channel) {
    cee_signal_enter();
    if (cee_signal_channel != channel || channel == NULL) {
        cee_signal_leave();
        return; /* not the process's subscription */
    }
    cee_signal_channel = NULL;
    cee_signal_leave();
    (void)SetConsoleCtrlHandler(cee_signal_handler, FALSE);
    if (ceesafe_chan_release(channel)) ceesafe_chan_free(channel);
}
#else
#include <signal.h>

static int cee_signal_pipe[2] = {-1, -1}; /* made by the first subscription, never closed */
static uint32_t cee_signal_pending;       /* the CEE_SIGNAL_* bits the handler set (ceesafe_atomic_*) */
static uint32_t cee_signal_stop;          /* the watching thread ends (ceesafe_atomic_*) */
static cee_thread *cee_signal_thread;
/* The signals a subscription takes, and what each did before it (cee_signal_before[i] for cee_signal_numbers[i]). */
static const int cee_signal_numbers[5] = {SIGINT, SIGTERM, SIGHUP, SIGUSR1, SIGUSR2};
static struct sigaction cee_signal_before[5];
#if !defined(CEE_COSMOOS)
static bool cee_signal_fork_watched;          /* cee_signal_forked is registered (once, under the lock) */

/* In the child of a fork (pthread_atfork), on its one thread. The subscription's thread did not come with it, and
   the pipe is the parent's too: a signal sent to the child would wake the parent's thread and reach nobody. So the
   child has no subscription: the signals do what they did before it, the pipe's ends are closed (the next
   subscription makes its own), and the lock, which another thread of the parent may have held, is free. The
   runtime's count of the channel is left: the copy of the parent's value still holds the memory. Only
   async-signal-safe calls: sigaction and close. */
static void cee_signal_forked(void) {
    if (cee_signal_channel != NULL) {
        for (int i = 0; i < 5; i++) (void)sigaction(cee_signal_numbers[i], &cee_signal_before[i], NULL);
        cee_signal_channel = NULL;
        cee_signal_thread = NULL;
    }
    if (cee_signal_pipe[0] >= 0) {
        (void)close(cee_signal_pipe[0]);
        (void)close(cee_signal_pipe[1]);
        cee_signal_pipe[0] = -1;
        cee_signal_pipe[1] = -1;
    }
    ceesafe_atomic_store_u32(&cee_signal_pending, 0u);
    ceesafe_atomic_store_u32(&cee_signal_lock, 0u);
}
#endif

/* Async-signal-safe: an atomic or, and write(2), with errno kept. */
static void cee_signal_handler(int number) {
    int saved = errno;
    uint8_t byte = 0;
    uint32_t bit = number == SIGINT    ? CEE_SIGNAL_INTERRUPT
                   : number == SIGHUP  ? CEE_SIGNAL_HANGUP_BIT
                   : number == SIGUSR1 ? CEE_SIGNAL_USER1_BIT
                   : number == SIGUSR2 ? CEE_SIGNAL_USER2_BIT
                                       : CEE_SIGNAL_TERMINATE;
#if defined(CEE_COSMOOS)
    /* The write blocks when the pipe is full: only the first bit since the thread took them wakes it. */
    if (ceesafe_atomic_or_u32(&cee_signal_pending, bit) == 0u && write(cee_signal_pipe[1], &byte, 1) < 0) {
        /* the pipe is gone with the process */
    }
#else
    (void)ceesafe_atomic_or_u32(&cee_signal_pending, bit);
    if (write(cee_signal_pipe[1], &byte, 1) < 0) {
        /* a full pipe holds a wake already */
    }
#endif
    errno = saved;
}

#if !defined(CEE_COSMOOS)
/* Empties the pipe (its reading end does not block). */
static void cee_signal_drain(void) {
    uint8_t bytes[64];
    while (read(cee_signal_pipe[0], bytes, sizeof bytes) > 0) {
    }
}
#endif

static void *cee_signal_watch(void *arg) {
    void *channel = arg;
    for (;;) {
#if defined(CEE_COSMOOS)
        /* One byte for each wake; a byte whose bits an earlier turn took wakes for nothing. */
        uint8_t byte = 0;
        ssize_t got = read(cee_signal_pipe[0], &byte, 1);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
#else
        struct pollfd wait = {cee_signal_pipe[0], POLLIN, 0};
        if (poll(&wait, 1, -1) < 0 && errno != EINTR) break;
        cee_signal_drain();
#endif
        /* The bits are taken after the pipe is emptied: a handler sets its bit before it writes, so every byte
           read here has its bit taken here, and a later one wakes the next wait. */
        uint32_t bits = ceesafe_atomic_swap_u32(&cee_signal_pending, 0u);
        if ((bits & CEE_SIGNAL_INTERRUPT) != 0u) cee_signal_send(channel, CEE_SIGNAL_INTERRUPT);
        if ((bits & CEE_SIGNAL_TERMINATE) != 0u) cee_signal_send(channel, CEE_SIGNAL_TERMINATE);
        if ((bits & CEE_SIGNAL_HANGUP_BIT) != 0u) cee_signal_send(channel, CEE_SIGNAL_HANGUP);
        if ((bits & CEE_SIGNAL_USER1_BIT) != 0u) cee_signal_send(channel, CEE_SIGNAL_USER1);
        if ((bits & CEE_SIGNAL_USER2_BIT) != 0u) cee_signal_send(channel, CEE_SIGNAL_USER2);
        if (ceesafe_atomic_load_u32(&cee_signal_stop) != 0u) break;
    }
    return NULL;
}

int64_t ceesafe_signal_subscribe(void *channel) {
    cee_signal_enter();
    if (cee_signal_channel != NULL) {
        cee_signal_leave();
        return -(int64_t)EEXIST;
    }
#if !defined(CEE_COSMOOS)
    if (!cee_signal_fork_watched) {
        /* If it cannot be registered, a forked child keeps the handlers and never hears: as before this was here. */
        cee_signal_fork_watched = pthread_atfork(NULL, NULL, cee_signal_forked) == 0;
    }
#endif
    if (cee_signal_pipe[0] < 0) {
        int made[2];
        if (pipe(made) < 0) {
            int64_t failed = -(int64_t)errno;
            cee_signal_leave();
            return failed;
        }
#if !defined(CEE_COSMOOS) /* CosmoOS: a child has only the handles it is given, and the ends block */
        (void)fcntl(made[0], F_SETFD, FD_CLOEXEC);
        (void)fcntl(made[1], F_SETFD, FD_CLOEXEC);
        if (fcntl(made[0], F_SETFL, O_NONBLOCK) < 0 || fcntl(made[1], F_SETFL, O_NONBLOCK) < 0) {
            int64_t failed = -(int64_t)errno;
            (void)ceesafe_fd_close(made[0]);
            (void)ceesafe_fd_close(made[1]);
            cee_signal_leave();
            return failed;
        }
#endif
        cee_signal_pipe[0] = made[0];
        cee_signal_pipe[1] = made[1];
    }
    /* What an earlier subscription's last handler may have left. */
#if !defined(CEE_COSMOOS)
    cee_signal_drain();
#endif
    ceesafe_atomic_store_u32(&cee_signal_pending, 0u);
    ceesafe_atomic_store_u32(&cee_signal_stop, 0u);
    cee_signal_thread = ceesafe_thread_start(cee_signal_watch, channel);
    if (cee_signal_thread == NULL) {
        cee_signal_leave();
        return -(int64_t)ENOMEM; /* no memory for the thread, or no thread to be had */
    }
    ceesafe_chan_retain(channel);
    cee_signal_channel = channel;
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = cee_signal_handler;
    action.sa_flags = SA_RESTART;
    (void)sigemptyset(&action.sa_mask);
    for (int i = 0; i < 5; i++) (void)sigaction(cee_signal_numbers[i], &action, &cee_signal_before[i]);
    cee_signal_leave();
    return 0;
}

void ceesafe_signal_unsubscribe(void *channel) {
    cee_signal_enter();
    if (cee_signal_channel != channel || channel == NULL) {
        cee_signal_leave();
        return; /* not the process's subscription: none, or a parent's value dropped in a forked child */
    }
    for (int i = 0; i < 5; i++) (void)sigaction(cee_signal_numbers[i], &cee_signal_before[i], NULL);
    ceesafe_atomic_store_u32(&cee_signal_stop, 1u);
    uint8_t byte = 0;
    if (write(cee_signal_pipe[1], &byte, 1) < 0) {
        /* a full pipe wakes the thread too */
    }
    ceesafe_thread_join(cee_signal_thread);
    cee_signal_thread = NULL;
    cee_signal_channel = NULL;
    cee_signal_leave();
    if (ceesafe_chan_release(channel)) ceesafe_chan_free(channel);
}
#endif
#endif /* process signals */

/* ---- ceesafe_async_tasks: the current thread's tasks, for a debugger (editors/debug, `ceesafe-tasks`) ---- */

static char cee_tasks_text[8192];

#define CEE_TASKS_SHOWN 256u

typedef struct {
    const cee_task *task;
    const char *how;
} cee_shown_task;

static size_t cee_tasks_line(size_t used, const cee_shown_task *shown, unsigned depth) {
    const cee_task *t = shown->task;
    const ceesafe_frame_info *info = t->info;
    uint32_t state = t->frame != NULL ? *(const uint32_t *)t->frame : 0u; /* every frame starts with cee_state */
    uint32_t at = info != NULL && state < info->count ? info->lines[state] : 0u;
    size_t room = sizeof cee_tasks_text - used;
    int n = snprintf(cee_tasks_text + used, room, "%*s%s at %s:%u (%s)\n", (int)(2u * depth), "",
                     info != NULL ? info->name : "?", info != NULL ? info->file : "?", (unsigned)at, shown->how);
    return n < 0 ? used : (size_t)n < room ? used + (size_t)n : sizeof cee_tasks_text - 1u;
}

/* Task k, then the tasks whose scope it owns, depth first. */
static size_t cee_tasks_tree(size_t used, const cee_shown_task *shown, size_t count, size_t k, unsigned depth) {
    used = cee_tasks_line(used, &shown[k], depth);
    for (size_t j = 0; j < count && depth < 64u; j++) {
        const ceesafe_scope *scope = shown[j].task->scope;
        if (scope != NULL && scope->owner == (const void *)shown[k].task) {
            used = cee_tasks_tree(used, shown, count, j, depth + 1u);
        }
    }
    return used;
}

const char *ceesafe_async_tasks(void) {
    cee_shown_task shown[CEE_TASKS_SHOWN];
    size_t count = 0;
    if (cee_exec.current != NULL) {
        shown[count++] = (cee_shown_task){cee_exec.current, "running"};
    }
    for (const cee_task *t = cee_exec.ready_head; t != NULL && count < CEE_TASKS_SHOWN; t = t->next) {
        shown[count++] = (cee_shown_task){t, "ready"};
    }
    for (const cee_task *t = cee_exec.paused_head; t != NULL && count < CEE_TASKS_SHOWN; t = t->next) {
        shown[count++] = (cee_shown_task){t, "paused past its slice"};
    }
    for (const cee_task *t = cee_exec.parked; t != NULL && count < CEE_TASKS_SHOWN; t = t->next) {
        shown[count++] = (cee_shown_task){t, t->on_scope ? "waiting for its scope" : t->on_op ? "waiting for an operation" : t->on_wake ? "waiting to be woken" :
                                                 t->fd >= 0 ? "waiting on a descriptor" : "waiting for a deadline"};
    }
    size_t used = 0;
    cee_tasks_text[0] = '\0';
    for (size_t k = 0; k < count; k++) {
        /* A root: no scope, or a scope whose owner is not among the shown tasks. */
        bool root = true;
        const ceesafe_scope *scope = shown[k].task->scope;
        for (size_t j = 0; j < count && scope != NULL; j++) {
            if (scope->owner == (const void *)shown[j].task) {
                root = false;
            }
        }
        if (root) {
            used = cee_tasks_tree(used, shown, count, k, 0u);
        }
    }
    return cee_tasks_text;
}

void ceesafe_async_dump(void) {
    const char *text = ceesafe_async_tasks();
    size_t length = 0;
    while (text[length] != '\0') {
        length += 1u;
    }
    ceesafe_platform_write_stderr((const uint8_t *)text, length);
}

/* ---- Operations (ADR 0035): lib/std's AsyncOp record, and the steps of each backend. ---- */

/* The record. On a readiness backend it holds only a connecting socket between a connect's steps; on IOCP, the
   operation in flight, with the OVERLAPPED the kernel completes. */
typedef struct {
    uint32_t backend;    /* 0: holds nothing; 1: a readiness connect in progress (fd); 2: an IOCP operation */
    uint32_t state;      /* IOCP: 0 idle, 1 in flight, 2 complete (result) */
    int32_t fd;          /* a readiness connect's socket */
    uint32_t cancelling; /* IOCP: CancelIoEx was asked; the task waits uncancellable for the completion */
    int64_t result;
    cee_task *task;      /* IOCP: the task waiting for the completion */
#if defined(_WIN32)
    uint32_t kind;       /* 1 read, 2 send, 3 accept, 4 connect, 5 vectored send (ADR 0045), 6 file (ADR 0051) */
    SOCKET socket;       /* the socket the operation is on */
    SOCKET accepted;     /* AcceptEx's and ConnectEx's new socket, until it has an id */
    SOCKET listener;
    OVERLAPPED overlapped;
    union {
        struct {
            WSABUF buffer; /* a read's or a send's */
            DWORD flags;
        } io;
        uint8_t addresses[2 * (sizeof(struct sockaddr_in6) + 16)]; /* AcceptEx's, for either family (ADR 0044) */
        HANDLE file; /* TransmitFile's own handle to the file (ADR 0051), closed at the completion */
    } u;
#endif
} cee_op;

_Static_assert(sizeof(cee_op) <= sizeof(ceesafe_async_op), "ceesafe_async_op holds an operation");

#if defined(_WIN32) || defined(CEE_URING)
/* The current task waits for `o`'s completion (IOCP, io_uring): readied by it, not by a wake, and cancellable until
   it asks the kernel to cancel. */
static void cee_op_wait(cee_op *o) {
    cee_task *t = cee_exec.current;
    o->task = t;
    if (t != NULL) {
        if (!t->on_op) {
            t->on_op = true;
            cee_exec.op_count += 1u;
        }
        t->channel_wait = o->cancelling == 0u;
    }
}

/* A step of a submitted operation: its result once complete, else still pending. */
static int64_t cee_op_poll(cee_op *o) {
    if (o->state == 2u) {
        o->state = 0u;
        o->backend = 0u;
        o->cancelling = 0u;
        return o->result;
    }
    cee_op_wait(o);
    return CEE_ASYNC_PENDING;
}

/* A completion: the operation's result, and its task readied. */
static void cee_op_done(cee_op *o, int64_t result) {
    o->result = result;
    o->state = 2u;
    if (o->task != NULL && o->task->parked) {
        cee_unpark(o->task);
    }
}
#endif

#if defined(CEE_EPOLL) && !defined(CEE_NO_REACTOR)
/* Edge-triggered: whether an attempt in `direction` on `fd` would block for certain. Its task parked after one that
   would have, and no event has come since, so it waits again without the system call (c-backend.md §6). */
static bool cee_known_blocked(int32_t fd, unsigned direction) {
    if (!cee_exec.edge || (uint32_t)fd >= cee_exec.slot_count) {
        return false;
    }
    const cee_fd_slot *slot = &cee_exec.slots[fd];
    uint8_t bit = (uint8_t)(1u << direction);
    return (slot->registered & bit) != 0u && (slot->ready & bit) == 0u && slot->epoch == cee_fd_epoch(fd);
}

/* A read of `r` bytes into `length`: on a stream socket, fewer than asked took everything there was, so the next read
   would block until an event, unless the peer has shut down (its end of stream is still to be read). */
static void cee_read_taken(int32_t fd, int64_t r, uint64_t length) {
    if (r > 0 && (uint64_t)r < length && cee_exec.edge && (uint32_t)fd < cee_exec.slot_count) {
        cee_fd_slot *slot = &cee_exec.slots[fd];
        if (slot->stream && !slot->eof && (slot->registered & 1u) != 0u && slot->epoch == cee_fd_epoch(fd)) {
            slot->ready &= (uint8_t)~1u;
        }
    }
}
#else
static inline bool cee_known_blocked(int32_t fd, unsigned direction) {
    (void)fd;
    (void)direction;
    return false;
}

static inline void cee_read_taken(int32_t fd, int64_t r, uint64_t length) {
    (void)fd;
    (void)r;
    (void)length;
}
#endif

static int64_t cee_ready_read(int32_t fd, uint8_t *buffer, uint64_t length) {
    if (cee_known_blocked(fd, 0u)) {
        ceesafe_async_wait_readable(fd);
        return CEE_ASYNC_PENDING;
    }
    int64_t r = ceesafe_async_read(fd, buffer, length);
    if (r == CEE_ASYNC_WOULD_BLOCK) {
        ceesafe_async_wait_readable(fd);
        return CEE_ASYNC_PENDING;
    }
    cee_read_taken(fd, r, length);
    return r;
}

static int64_t cee_ready_send(int32_t fd, const uint8_t *bytes, uint64_t length) {
    if (cee_known_blocked(fd, 1u)) {
        ceesafe_async_wait_writable(fd);
        return CEE_ASYNC_PENDING;
    }
    int64_t r = ceesafe_async_send(fd, bytes, length);
    if (r == CEE_ASYNC_WOULD_BLOCK) {
        ceesafe_async_wait_writable(fd);
        return CEE_ASYNC_PENDING;
    }
    return r;
}

static int64_t cee_ready_accept(int32_t fd) {
    if (cee_known_blocked(fd, 0u)) {
        ceesafe_async_wait_readable(fd);
        return CEE_ASYNC_PENDING;
    }
    int64_t r = ceesafe_async_tcp_accept(fd);
    if (r == CEE_ASYNC_WOULD_BLOCK) {
        ceesafe_async_wait_readable(fd);
        return CEE_ASYNC_PENDING;
    }
    return r;
}

/* A readiness connect's step once its socket is open (o->backend 1, o->fd): pending until it is writable, then the
   stream's descriptor or the failure (the socket closed). The connection check is family-free (ADR 0292). */
static int64_t cee_ready_connected(cee_op *o) {
    int64_t done = ceesafe_async_tcp_connected(o->fd);
    if (done == CEE_ASYNC_WOULD_BLOCK) {
        ceesafe_async_wait_writable(o->fd);
        return CEE_ASYNC_PENDING;
    }
    int32_t fd = o->fd;
    o->backend = 0u;
    if (done != 0) {
        ceesafe_async_close(fd);
        return done;
    }
    return fd; /* the stream's from now on */
}

static int64_t cee_ready_connect(cee_op *o, const ceesafe_endpoint *e) {
    if (o->backend != 1u) {
        int64_t fd = ceesafe_async_tcp_connect_endpoint(e);
        if (fd < 0) {
            return fd;
        }
        o->backend = 1u;
        o->fd = (int32_t)fd;
    }
    return cee_ready_connected(o);
}

#if defined(_WIN32)
#include <mswsock.h>
#include <io.h> /* _get_osfhandle, for TransmitFile (ADR 0051) */

/* The thread's completion port, for the life of the thread: a socket is tied to one port for ever. */
static _Thread_local HANDLE cee_thread_port;

static HANDLE cee_iocp_port(void) {
    if (cee_thread_port == NULL) {
        cee_thread_port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);
    }
    return cee_thread_port;
}

/* The socket of id `fd`, tied to the executor's port, or INVALID_SOCKET (then readiness steps are used). */
static SOCKET cee_iocp_socket(int32_t fd) {
    if (cee_exec.port == NULL || fd < CEE_SOCKET_BASE || ceesafe_socket_associate(fd, cee_exec.port) != 1) {
        return INVALID_SOCKET;
    }
    return (SOCKET)ceesafe_socket_handle(fd);
}

static int64_t cee_wsa_failure(void) { return -(int64_t)ceesafe_socket_errno(WSAGetLastError()); }

/* After an operation was submitted: in flight (the kernel completes it to the port), or failed at once. */
static int64_t cee_iocp_submitted(cee_op *o, int status, bool failed) {
    if (failed && WSAGetLastError() != WSA_IO_PENDING) {
        (void)status;
        int64_t r = cee_wsa_failure();
        if (o->accepted != INVALID_SOCKET) {
            (void)closesocket(o->accepted);
            o->accepted = INVALID_SOCKET;
        }
        o->backend = 0u;
        return r;
    }
    o->state = 1u;
    cee_op_wait(o);
    return CEE_ASYNC_PENDING;
}

static void cee_iocp_begin(cee_op *o, uint32_t kind, SOCKET s) {
    ceesafe_mem_set(&o->overlapped, 0, sizeof o->overlapped);
    o->backend = 2u;
    o->state = 0u;
    o->cancelling = 0u;
    o->kind = kind;
    o->socket = s;
    o->accepted = INVALID_SOCKET;
    o->u.io.flags = 0;
}

/* WSA extension functions, found on the first socket that asks and kept for the process. Async.runWorkers's workers
   may ask at once, so a slot is read and written only with Interlocked*Pointer (each finds the same function). */
static void *volatile cee_accept_ex;
static void *volatile cee_connect_ex;

static void *cee_extension(SOCKET s, GUID id) {
    void *function = NULL;
    DWORD bytes = 0;
    if (WSAIoctl(s, SIO_GET_EXTENSION_FUNCTION_POINTER, &id, sizeof id, &function, sizeof function, &bytes, NULL,
                 NULL) != 0) {
        return NULL;
    }
    return function;
}

/* Stores an extension's function pointer, kept as an object pointer, in *function (size bytes): copied, as ISO C has no
   conversion between the two (gcc's -Wpedantic under MinGW), the way the window runtime takes imm32's functions. */
static void cee_function_from(void *function, size_t size, void *object) {
    memcpy(function, &object, size);
}

static void *cee_extension_kept(void *volatile *slot, SOCKET s, GUID id) {
    void *function = InterlockedCompareExchangePointer(slot, NULL, NULL);
    if (function == NULL) {
        function = cee_extension(s, id);
        if (function != NULL) {
            (void)InterlockedExchangePointer(slot, function);
        }
    }
    return function;
}

/* A completion from the port: the operation's result, and its task readied. */
static void cee_msg_received(cee_op *o, DWORD flags, bool truncated);

static void cee_iocp_complete(cee_op *o) {
    DWORD bytes = 0;
    DWORD flags = 0;
    if (o->kind == 7u) {
        /* A datagram's receive (ADR 0050): one longer than the buffer completes with WSAEMSGSIZE, the buffer full. */
        BOOL done = WSAGetOverlappedResult(o->socket, &o->overlapped, &bytes, FALSE, &flags);
        bool truncated = !done && WSAGetLastError() == WSAEMSGSIZE;
        o->result = done || truncated ? (int64_t)bytes : cee_wsa_failure();
        cee_msg_received(o, flags, truncated);
        cee_op_done(o, o->result);
        return;
    }
    if (!WSAGetOverlappedResult(o->socket, &o->overlapped, &bytes, FALSE, &flags)) {
        o->result = cee_wsa_failure();
        if (o->accepted != INVALID_SOCKET) {
            (void)closesocket(o->accepted);
            o->accepted = INVALID_SOCKET;
        }
    } else if (o->kind == 3u || o->kind == 4u) {
        SOCKET made = o->accepted;
        o->accepted = INVALID_SOCKET;
        if (o->kind == 3u) {
            (void)setsockopt(made, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT, (const char *)&o->listener, sizeof o->listener);
        } else {
            (void)setsockopt(made, SOL_SOCKET, SO_UPDATE_CONNECT_CONTEXT, NULL, 0);
        }
        u_long on = 1;
        (void)ioctlsocket(made, (long)FIONBIO, &on);
        /* ConnectEx's socket was tied to the port before it connected; AcceptEx's is not tied yet. */
        int32_t id = ceesafe_socket_adopt((uintptr_t)made, o->kind == 4u ? cee_exec.port : NULL);
        o->result = id < 0 ? -(int64_t)ENOMEM : (int64_t)id;
    } else {
        o->result = (int64_t)bytes;
    }
    if (o->kind == 6u) {
        (void)CloseHandle(o->u.file);
    }
    cee_op_done(o, o->result);
}

/* Waits up to `timeout` ms for completions and takes every one there is. True if a task was readied. The
   executor's timer, when set (cee_timer_arm), ends the wait with an empty completion. */
static bool cee_iocp_drain(int timeout) {
    OVERLAPPED_ENTRY entries[64];
    ULONG removed = 0;
    bool any = false;
    DWORD limit = timeout < 0 ? INFINITE : (DWORD)timeout;
    while (GetQueuedCompletionStatusEx(cee_exec.port, entries, 64, &removed, limit, FALSE) && removed > 0u) {
        for (ULONG k = 0; k < removed; k++) {
            if (entries[k].lpOverlapped == NULL) {
                continue; /* another thread's wake: the woken tasks are found by their flag */
            }
            cee_op *o = (cee_op *)(void *)((char *)entries[k].lpOverlapped - offsetof(cee_op, overlapped));
            cee_iocp_complete(o);
            any = true;
        }
        limit = 0; /* then whatever else is already there */
    }
    return any;
}
#endif

#if defined(CEE_URING)
/* ---- io_uring (ADR 0035; opt-in, CEESAFE_REACTOR_URING=1): socket operations submitted to a ring set up with the raw
   system calls (no liburing). Completions signal an eventfd in the epoll set, so the executor waits in epoll as
   always and drains the ring when it fires. Deadlines, consoles and the wake pipe stay epoll's. ---- */

struct cee_uring {
    int fd;
    int event;          /* the eventfd the ring signals */
    unsigned *sq_head;
    unsigned *sq_tail;
    unsigned *sq_mask;
    unsigned *sq_array;
    unsigned *sq_flags; /* IORING_SQ_CQ_OVERFLOW: completions wait in the kernel until an enter flushes them */
    struct io_uring_sqe *sqes;
    unsigned *cq_head;
    unsigned *cq_tail;
    unsigned *cq_mask;
    struct io_uring_cqe *cqes;
    void *sq_ring;
    void *cq_ring;
    size_t sq_size;
    size_t cq_size;
    size_t sqes_size;
    unsigned entries;
};

#define CEE_URING_CANCEL_TAG 1u /* the user data of a cancellation's own completion: an op's address | 1 */

static void cee_uring_close(void) {
    struct cee_uring *u = cee_exec.uring;
    if (u == NULL) {
        return;
    }
    if (u->sqes != NULL) {
        (void)munmap(u->sqes, u->sqes_size);
    }
    if (u->cq_ring != NULL && u->cq_ring != u->sq_ring) {
        (void)munmap(u->cq_ring, u->cq_size);
    }
    if (u->sq_ring != NULL) {
        (void)munmap(u->sq_ring, u->sq_size);
    }
    if (u->event >= 0) {
        (void)ceesafe_fd_close(u->event);
    }
    (void)ceesafe_fd_close(u->fd);
    ceesafe_platform_free(u);
    cee_exec.uring = NULL;
}

static int cee_uring_eventfd(void) { return cee_exec.uring != NULL ? cee_exec.uring->event : -1; }

/* Sets the ring up at the first operation; false (and epoll stays) if the kernel refuses it. */
static bool cee_uring_open(void) {
    if (cee_exec.uring != NULL) {
        return true;
    }
    if (!cee_exec.want_uring || !cee_reactor_open()) {
        return false;
    }
    cee_exec.want_uring = false; /* one try */
    struct io_uring_params p;
    ceesafe_mem_set(&p, 0, sizeof p);
    p.flags = IORING_SETUP_CQSIZE;
    p.cq_entries = 16384u; /* room for every waiting operation's completion, and a cancellation's of each */
    int fd = (int)syscall(__NR_io_uring_setup, 256u, &p);
    if (fd < 0) {
        return false;
    }
    struct cee_uring *u = (struct cee_uring *)ceesafe_platform_alloc(sizeof *u);
    if (u == NULL) {
        (void)ceesafe_fd_close(fd);
        return false;
    }
    ceesafe_mem_set(u, 0, sizeof *u);
    u->fd = fd;
    u->event = -1;
    u->entries = p.sq_entries;
    u->sq_size = p.sq_off.array + p.sq_entries * sizeof(unsigned);
    u->cq_size = p.cq_off.cqes + p.cq_entries * sizeof(struct io_uring_cqe);
    bool single = (p.features & IORING_FEAT_SINGLE_MMAP) != 0u;
    if (single && u->cq_size > u->sq_size) {
        u->sq_size = u->cq_size;
    }
    u->sq_ring = mmap(NULL, u->sq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd, IORING_OFF_SQ_RING);
    u->cq_ring = single ? u->sq_ring
                        : mmap(NULL, u->cq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd, IORING_OFF_CQ_RING);
    u->sqes_size = p.sq_entries * sizeof(struct io_uring_sqe);
    void *sqes = mmap(NULL, u->sqes_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd, IORING_OFF_SQES);
    cee_exec.uring = u;
    if (u->sq_ring == MAP_FAILED || u->cq_ring == MAP_FAILED || sqes == MAP_FAILED) {
        if (u->sq_ring == MAP_FAILED) u->sq_ring = NULL;
        if (u->cq_ring == MAP_FAILED) u->cq_ring = NULL;
        u->sqes = sqes == MAP_FAILED ? NULL : (struct io_uring_sqe *)sqes;
        cee_uring_close();
        return false;
    }
    u->sqes = (struct io_uring_sqe *)sqes;
    char *sq = (char *)u->sq_ring;
    char *cq = (char *)u->cq_ring;
    u->sq_head = (unsigned *)(void *)(sq + p.sq_off.head);
    u->sq_tail = (unsigned *)(void *)(sq + p.sq_off.tail);
    u->sq_mask = (unsigned *)(void *)(sq + p.sq_off.ring_mask);
    u->sq_array = (unsigned *)(void *)(sq + p.sq_off.array);
    u->sq_flags = (unsigned *)(void *)(sq + p.sq_off.flags);
    u->cq_head = (unsigned *)(void *)(cq + p.cq_off.head);
    u->cq_tail = (unsigned *)(void *)(cq + p.cq_off.tail);
    u->cq_mask = (unsigned *)(void *)(cq + p.cq_off.ring_mask);
    u->cqes = (struct io_uring_cqe *)(void *)(cq + p.cq_off.cqes);
    u->event = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    struct epoll_event change;
    ceesafe_mem_set(&change, 0, sizeof change);
    change.events = EPOLLIN;
    change.data.fd = u->event;
    if (u->event < 0 || syscall(__NR_io_uring_register, fd, IORING_REGISTER_EVENTFD, &u->event, 1) < 0 ||
        epoll_ctl(cee_exec.reactor, EPOLL_CTL_ADD, u->event, &change) < 0) {
        cee_uring_close();
        return false;
    }
    return true;
}

/* A submission entry, zeroed; submitted (with every one before it) by cee_uring_submit. NULL if the ring is full. */
static struct io_uring_sqe *cee_uring_entry(void) {
    struct cee_uring *u = cee_exec.uring;
    unsigned tail = *u->sq_tail;
    unsigned head = __atomic_load_n(u->sq_head, __ATOMIC_ACQUIRE);
    if (tail - head >= u->entries) {
        return NULL;
    }
    unsigned index = tail & *u->sq_mask;
    struct io_uring_sqe *e = &u->sqes[index];
    ceesafe_mem_set(e, 0, sizeof *e);
    u->sq_array[index] = index;
    __atomic_store_n(u->sq_tail, tail + 1u, __ATOMIC_RELEASE);
    return e;
}

static bool cee_uring_drain(void);

/* Submits the entry just made. EBUSY means completions overflowed in the kernel: they are taken (flushed by the
   drain), then the submission is tried again, so a cancellation is never dropped. */
static bool cee_uring_submit(void) {
    for (int attempt = 0; attempt < 64; attempt++) {
        long r = syscall(__NR_io_uring_enter, cee_exec.uring->fd, 1u, 0u, 0u, NULL, 0);
        if (r >= 0) {
            return true;
        }
        if (errno != EBUSY && errno != EINTR) {
            return false;
        }
        (void)cee_uring_drain();
    }
    return false;
}

/* Takes every completion there is. True if a task was readied. */
static bool cee_uring_drain(void) {
    struct cee_uring *u = cee_exec.uring;
    uint64_t counter = 0;
    cee_drain(u->event, &counter, sizeof counter);
    bool any = false;
    unsigned head = *u->cq_head;
    for (;;) {
        unsigned tail = __atomic_load_n(u->cq_tail, __ATOMIC_ACQUIRE);
        if (head == tail) {
            break;
        }
        struct io_uring_cqe *e = &u->cqes[head & *u->cq_mask];
        uintptr_t data = (uintptr_t)e->user_data;
        int32_t res = e->res;
        head += 1u;
        if ((data & CEE_URING_CANCEL_TAG) != 0u) {
            continue; /* a cancellation's own completion: the operation's comes by itself */
        }
        cee_op *o = (cee_op *)data;
        int64_t result = res;
        if (o->fd >= 0 && o->state == 1u && o->backend == 3u && o->result == 4) {
            /* a connect: its socket is the stream's once connected */
            if (res == 0) {
                result = o->fd;
            } else {
                (void)ceesafe_fd_close(o->fd);
            }
            o->fd = -1;
        }
        cee_op_done(o, result);
        any = true;
        if (head == __atomic_load_n(u->cq_tail, __ATOMIC_ACQUIRE)) {
            __atomic_store_n(u->cq_head, head, __ATOMIC_RELEASE);
            if ((__atomic_load_n(u->sq_flags, __ATOMIC_ACQUIRE) & IORING_SQ_CQ_OVERFLOW) != 0u) {
                /* the kernel kept completions back: an enter with GETEVENTS moves them into the ring */
                (void)syscall(__NR_io_uring_enter, u->fd, 0u, 0u, IORING_ENTER_GETEVENTS, NULL, 0);
            }
        }
    }
    __atomic_store_n(u->cq_head, head, __ATOMIC_RELEASE);
    return any;
}

/* Submits `e` for `o` (kind: 1 read, 2 send, 3 accept, 4 connect); pending, or the error if it could not be. */
static int64_t cee_uring_go(cee_op *o, struct io_uring_sqe *e) {
    e->user_data = (uint64_t)(uintptr_t)o;
    o->state = 1u;
    if (!cee_uring_submit()) {
        o->state = 0u;
        o->backend = 0u;
        return -(int64_t)errno;
    }
    cee_op_wait(o);
    return CEE_ASYNC_PENDING;
}

static void cee_uring_begin(cee_op *o, uint32_t kind) {
    o->backend = 3u;
    o->state = 0u;
    o->cancelling = 0u;
    o->result = kind; /* the kind, until the completion (cee_uring_drain reads it for a connect) */
    o->fd = -1;
}

static int64_t cee_uring_read(cee_op *o, int32_t fd, uint8_t *buffer, uint64_t length) {
    struct io_uring_sqe *e = cee_uring_entry();
    if (e == NULL) {
        return CEE_ASYNC_WOULD_BLOCK; /* the ring is full: a readiness step instead */
    }
    cee_uring_begin(o, 1u);
    e->opcode = IORING_OP_RECV;
    e->fd = fd;
    e->addr = (uint64_t)(uintptr_t)buffer;
    e->len = length > (1u << 30) ? 1u << 30 : (unsigned)length;
    return cee_uring_go(o, e);
}

static int64_t cee_uring_send(cee_op *o, int32_t fd, const uint8_t *bytes, uint64_t length) {
    struct io_uring_sqe *e = cee_uring_entry();
    if (e == NULL) {
        return CEE_ASYNC_WOULD_BLOCK;
    }
    cee_uring_begin(o, 2u);
    e->opcode = IORING_OP_SEND;
    e->fd = fd;
    e->addr = (uint64_t)(uintptr_t)bytes;
    e->len = length > (1u << 30) ? 1u << 30 : (unsigned)length;
    e->msg_flags = MSG_NOSIGNAL;
    return cee_uring_go(o, e);
}

static int64_t cee_uring_accept(cee_op *o, int32_t fd) {
    struct io_uring_sqe *e = cee_uring_entry();
    if (e == NULL) {
        return CEE_ASYNC_WOULD_BLOCK;
    }
    cee_uring_begin(o, 3u);
    e->opcode = IORING_OP_ACCEPT;
    e->fd = fd;
    e->accept_flags = SOCK_NONBLOCK | SOCK_CLOEXEC;
    return cee_uring_go(o, e);
}

/* The connect's address, in the record after its fields (the kernel reads it while the operation is in flight). */
typedef struct {
    cee_op op;
    union {
        struct sockaddr_in v4;
        struct sockaddr_in6 v6;
    } address;
} cee_uring_connect_op;

_Static_assert(sizeof(cee_uring_connect_op) <= sizeof(ceesafe_async_op), "ceesafe_async_op holds a connect");

static int64_t cee_uring_connect(cee_op *o, const ceesafe_endpoint *endpoint) {
    cee_uring_connect_op *c = (cee_uring_connect_op *)(void *)o;
    uint32_t length = ceesafe_endpoint_sockaddr(endpoint, &c->address, (uint32_t)sizeof c->address);
    if (length == 0) {
        return -(int64_t)EAFNOSUPPORT;
    }
    int fd = socket(endpoint->family == 6u ? AF_INET6 : AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -(int64_t)errno;
    }
    struct io_uring_sqe *e = cee_uring_entry();
    if (e == NULL) {
        (void)ceesafe_fd_close(fd);
        return CEE_ASYNC_WOULD_BLOCK;
    }
    cee_uring_begin(o, 4u);
    o->fd = fd;
    e->opcode = IORING_OP_CONNECT;
    e->fd = fd;
    e->addr = (uint64_t)(uintptr_t)&c->address;
    e->off = length;
    return cee_uring_go(o, e);
}

static void cee_uring_cancel(cee_op *o) {
    struct io_uring_sqe *e = cee_uring_entry();
    if (e == NULL) {
        return; /* the ring is full: the operation completes by itself (it waits for its socket) */
    }
    e->opcode = IORING_OP_ASYNC_CANCEL;
    e->addr = (uint64_t)(uintptr_t)o;
    e->user_data = (uint64_t)(uintptr_t)o | CEE_URING_CANCEL_TAG;
    (void)cee_uring_submit();
}

/* ADR 0297: cancels every operation of this ring on the socket `fd` names now (Linux 5.19's IORING_ASYNC_CANCEL_FD),
   before a stop points the number elsewhere: an accept in flight holds the socket, which would otherwise stay open
   and listening. Each completes with -ECANCELED; the cancellation's own completion is skipped by its tag. Where the
   kernel or its headers lack it, nothing: the accept completes when a connection comes. */
static void cee_uring_cancel_fd(int32_t fd) {
#if defined(IORING_ASYNC_CANCEL_FD) && defined(IORING_ASYNC_CANCEL_ALL)
    struct io_uring_sqe *e = cee_uring_entry();
    if (e == NULL) {
        /* The submission queue is full: nothing is cancelled. As without IORING_ASYNC_CANCEL_FD, an accept in flight
           holds the socket, listening, until a connection completes it (ADR 0297 §2.3). */
        return;
    }
    e->opcode = IORING_OP_ASYNC_CANCEL;
    e->fd = fd;
    e->cancel_flags = IORING_ASYNC_CANCEL_FD | IORING_ASYNC_CANCEL_ALL;
    e->user_data = (uint64_t)CEE_URING_CANCEL_TAG;
    (void)cee_uring_submit();
#else
    (void)fd;
#endif
}
#endif

#if !defined(_WIN32) && !defined(CEE_FREESTANDING) && !defined(CEE_NO_REACTOR)
/* ADR 0297: readies every task of this executor waiting to read on any descriptor. True if one was. From the end of
   the active list: a slot left empty is replaced by the last, which was already seen. */
static bool cee_listener_readers_ready(void) {
    bool any = false;
    uint32_t k = cee_exec.active_count;
    while (k > 0u) {
        k -= 1u;
        if (k >= cee_exec.active_count) {
            continue;
        }
        int32_t fd = cee_exec.active_fds[k];
        if (cee_exec.slots[fd].head[0] != NULL) {
            cee_fd_ready(fd, 0u);
            any = true;
        }
    }
    return any;
}
#else
static bool cee_listener_readers_ready(void) { return false; }
#endif

/* ADR 0297: `AsyncTcpListener.stopAccepting`, on POSIX. This executor forgets the number first, while it still names
   the socket: io_uring's operations on it are cancelled, epoll's registration is deleted, kqueue's unsent changes for
   it are dropped, and its tasks waiting on it run again (an accept sees the stop: lib/std's flag). Then the socket is
   closed under the number (ceesafe_async_listener_retire), and the run's other workers are told (stop_epoch), since
   their reactors forget the socket silently when it closes. The number stays the listener's until its drop, so it is
   never closed twice and never names another descriptor while a task may still use it. 0, or a negated errno: the
   placeholder could not be made, or the dup2 failed (the socket is then left listening, and the tasks readied wait
   again); -EOPNOTSUPP on Windows, CosmoOS and freestanding, which have no such stop. */
int64_t ceesafe_async_listener_stop(int32_t fd) {
#if defined(_WIN32) || defined(CEE_FREESTANDING) || defined(CEE_NO_REACTOR)
    (void)fd;
    return -(int64_t)EOPNOTSUPP;
#else
    if (fd < 0) {
        return -(int64_t)EBADF;
    }
    int32_t placeholder = ceesafe_listener_placeholder();
    if (placeholder < 0) {
        return (int64_t)placeholder;
    }
#if defined(CEE_URING)
    if (cee_exec.uring != NULL) {
        cee_uring_cancel_fd(fd);
    }
#endif
    if ((uint32_t)fd < cee_exec.slot_count) {
        cee_fd_slot *slot = &cee_exec.slots[fd];
#if defined(CEE_EPOLL)
        if ((slot->added || slot->registered != 0u) && cee_exec.reactor >= 0) {
            (void)epoll_ctl(cee_exec.reactor, EPOLL_CTL_DEL, fd, NULL);
        }
#endif
        /* Cleared before the tasks leave, so leaving disarms nothing (no EV_DELETE for a number about to close). */
        slot->added = false;
        slot->armed = 0u;
        slot->registered = 0u;
        slot->ready = 0u;
        slot->stream = false;
        slot->eof = false;
        for (unsigned d = 0; d < 2u; d++) {
            while (slot->head[d] != NULL) {
                cee_unpark(slot->head[d]);
            }
        }
    }
#if defined(CEE_KQUEUE)
    int kept = 0;
    for (int k = 0; k < cee_exec.change_count; k++) {
        if (cee_exec.changes[k].ident != (uintptr_t)fd) {
            cee_exec.changes[kept++] = cee_exec.changes[k];
        }
    }
    cee_exec.change_count = kept;
#endif
    int64_t r = ceesafe_async_listener_retire(fd, placeholder);
    if (r < 0) {
        return r;
    }
    if (cee_exec.run != NULL) {
        (void)ceesafe_atomic_add_u64(&cee_exec.run->stop_epoch, 1u);
        cee_run_poke(cee_exec.run);
    }
    return 0;
#endif
}

int64_t ceesafe_async_op_read(void *op, int32_t fd, uint8_t *buffer, uint64_t length) {
    cee_op *o = (cee_op *)op;
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
    SOCKET s = cee_iocp_socket(fd);
    if (s != INVALID_SOCKET) {
        cee_iocp_begin(o, 1u, s);
        o->u.io.buffer.buf = (char *)buffer;
        o->u.io.buffer.len = length > (1u << 30) ? (ULONG)1u << 30 : (ULONG)length;
        int status = WSARecv(s, &o->u.io.buffer, 1, NULL, &o->u.io.flags, &o->overlapped, NULL);
        return cee_iocp_submitted(o, status, status != 0);
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u) {
        return cee_op_poll(o);
    }
    if (cee_uring_open()) {
        int64_t r = cee_uring_read(o, fd, buffer, length);
        if (r != CEE_ASYNC_WOULD_BLOCK) {
            return r;
        }
    }
#endif
    (void)o;
    return cee_ready_read(fd, buffer, length);
}

/* `AsyncTcpStream.peek` (ADR 0344): a step of a wait for something to peek. Each step peeks (ceesafe_async_peek:
   MSG_PEEK, nothing taken); while nothing has arrived the task parks until the socket is readable, and steps again.
   The count copied (0: the peer has ended its writing), or a negated errno (CosmoOS: peekNow's EOPNOTSUPP).
   - A readiness backend (kqueue, epoll, poll; and io_uring's Linux, whose reactor waits for descriptors too): the
     task waits for POLLIN after a peek that would have blocked, so an edge-triggered reactor sees the next arrival.
   - Windows' IOCP: a zero-byte overlapped WSARecv, which completes when data or the peer's end arrives and takes
     nothing; then the peek. Its record is in flight as a read's is, so a cancelled task waits for the completion. A
     socket on another thread's port waits by readiness (cee_wait_windows's WSAPoll). */
int64_t ceesafe_async_op_peek(void *op, int32_t fd, uint8_t *buffer, uint64_t length) {
    cee_op *o = (cee_op *)op;
#if defined(_WIN32)
    bool abandoned = false;
    if (o->backend == 2u) {
        abandoned = o->cancelling != 0u;
        int64_t done = cee_op_poll(o);
        if (done == CEE_ASYNC_PENDING || done < 0) {
            return done;
        }
    }
    int64_t r = ceesafe_async_peek(fd, buffer, length);
    if (r != CEE_ASYNC_WOULD_BLOCK) {
        return r;
    }
    if (abandoned) {
        return -(int64_t)ECANCELED; /* the task is leaving: lib/std's AsyncOp gives its own reason */
    }
    SOCKET s = cee_iocp_socket(fd);
    if (s != INVALID_SOCKET) {
        static char none[1];
        cee_iocp_begin(o, 1u, s);
        o->u.io.buffer.buf = none;
        o->u.io.buffer.len = 0;
        int status = WSARecv(s, &o->u.io.buffer, 1, NULL, &o->u.io.flags, &o->overlapped, NULL);
        return cee_iocp_submitted(o, status, status != 0);
    }
    ceesafe_async_wait_readable(fd);
    return CEE_ASYNC_PENDING;
#else
    (void)o;
    int64_t r = ceesafe_async_peek(fd, buffer, length);
    if (r == CEE_ASYNC_WOULD_BLOCK) {
        ceesafe_async_wait_readable(fd);
        return CEE_ASYNC_PENDING;
    }
    return r;
#endif
}

/* AsyncUnixDatagram.sendTo (ADR 0347): one datagram to a path. Readiness on every backend (no completion form): the
   send is tried, and if the receiver's queue is full the task waits for the socket to be writable. */
int64_t ceesafe_async_op_unix_send_to(void *op, int32_t fd, const uint8_t *bytes, uint64_t length,
                                      const uint8_t *path, uint64_t path_length) {
    (void)op;
    int64_t r = ceesafe_async_unix_send_to(fd, bytes, length, path, path_length);
    if (r == CEE_ASYNC_WOULD_BLOCK) {
        ceesafe_async_wait_writable(fd);
        return CEE_ASYNC_PENDING;
    }
    return r;
}

/* AsyncUnixDatagram.recv (ADR 0347): one datagram, `*truncated` 1 when it was cut. Readiness on every backend. */
int64_t ceesafe_async_op_unix_recv(void *op, int32_t fd, uint8_t *buffer, uint64_t length, uint32_t *truncated) {
    (void)op;
    int64_t r = ceesafe_async_unix_recv(fd, buffer, length, truncated);
    if (r == CEE_ASYNC_WOULD_BLOCK) {
        ceesafe_async_wait_readable(fd);
        return CEE_ASYNC_PENDING;
    }
    return r;
}

int64_t ceesafe_async_op_send(void *op, int32_t fd, const uint8_t *bytes, uint64_t length) {
    cee_op *o = (cee_op *)op;
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
    SOCKET s = cee_iocp_socket(fd);
    if (s != INVALID_SOCKET) {
        cee_iocp_begin(o, 2u, s);
        o->u.io.buffer.buf = (char *)(uintptr_t)bytes;
        o->u.io.buffer.len = length > (1u << 30) ? (ULONG)1u << 30 : (ULONG)length;
        int status = WSASend(s, &o->u.io.buffer, 1, NULL, 0, &o->overlapped, NULL);
        return cee_iocp_submitted(o, status, status != 0);
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u) {
        return cee_op_poll(o);
    }
    if (cee_uring_open()) {
        int64_t r = cee_uring_send(o, fd, bytes, length);
        if (r != CEE_ASYNC_WOULD_BLOCK) {
            return r;
        }
    }
#endif
    (void)o;
    return cee_ready_send(fd, bytes, length);
}

int64_t ceesafe_async_op_accept(void *op, int32_t fd) {
    cee_op *o = (cee_op *)op;
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
    SOCKET s = cee_iocp_socket(fd);
    if (s != INVALID_SOCKET) {
        GUID id = WSAID_ACCEPTEX;
        LPFN_ACCEPTEX accept_ex;
        cee_function_from(&accept_ex, sizeof accept_ex, cee_extension_kept(&cee_accept_ex, s, id));
        if (accept_ex != NULL) {
            cee_iocp_begin(o, 3u, s);
            o->listener = s;
            /* The new socket has the listener's family (ADR 0044). */
            struct sockaddr_in6 own;
            int ownLength = (int)sizeof own;
            int family = getsockname(s, (struct sockaddr *)&own, &ownLength) == 0 ? own.sin6_family : AF_INET;
            o->accepted = WSASocketW(family, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
            if (o->accepted == INVALID_SOCKET) {
                o->backend = 0u;
                return cee_wsa_failure();
            }
            DWORD received = 0;
            BOOL done = accept_ex(s, o->accepted, o->u.addresses, 0, sizeof(struct sockaddr_in6) + 16,
                                      sizeof(struct sockaddr_in6) + 16, &received, &o->overlapped);
            return cee_iocp_submitted(o, 0, !done);
        }
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u) {
        return cee_op_poll(o);
    }
    if (cee_uring_open()) {
        int64_t r = cee_uring_accept(o, fd);
        if (r != CEE_ASYNC_WOULD_BLOCK) {
            return r;
        }
    }
#endif
    (void)o;
    return cee_ready_accept(fd);
}

/* A connect's step to `e` on the backend in use: ConnectEx (IOCP), IORING_OP_CONNECT, or readiness. Every step gets
   the same endpoint; only the first uses it. */
static int64_t cee_op_connect(cee_op *o, const ceesafe_endpoint *endpoint) {
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
    if (o->backend == 0u && cee_exec.port != NULL) {
        /* ConnectEx: a new overlapped socket of the endpoint's family, bound to its any-address, tied to the port,
           then connected. */
        union {
            struct sockaddr sa;
            struct sockaddr_in v4;
            struct sockaddr_in6 v6;
        } remote, local;
        int remoteLength = (int)ceesafe_endpoint_sockaddr(endpoint, &remote, (uint32_t)sizeof remote);
        if (remoteLength == 0) {
            return -(int64_t)EAFNOSUPPORT;
        }
        int family = endpoint->family == 6u ? AF_INET6 : AF_INET;
        /* Winsock is started on first use (ceesafe_rt_io.c). A program whose first socket is this connect, a client
           that never listens or resolves first, would otherwise fail with WSANOTINITIALISED (ClayWind's N4). */
        if (!ceesafe_winsock_ready()) {
            return -(int64_t)ENOSYS;
        }
        SOCKET s = WSASocketW(family, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
        if (s == INVALID_SOCKET) {
            return cee_wsa_failure();
        }
        ceesafe_mem_set(&local, 0, sizeof local);
        local.sa.sa_family = (ADDRESS_FAMILY)family; /* the any-address of its family, any port */
        int localLength = family == AF_INET6 ? (int)sizeof local.v6 : (int)sizeof local.v4;
        GUID id = WSAID_CONNECTEX;
        LPFN_CONNECTEX connect_ex;
        cee_function_from(&connect_ex, sizeof connect_ex, cee_extension_kept(&cee_connect_ex, s, id));
        if (connect_ex == NULL || bind(s, &local.sa, localLength) != 0 ||
            CreateIoCompletionPort((HANDLE)s, cee_exec.port, 0, 0) == NULL) {
            int64_t failed = cee_wsa_failure();
            (void)closesocket(s);
            return failed;
        }
        cee_iocp_begin(o, 4u, s);
        o->accepted = s; /* the new socket, given an id when it connects */
        BOOL done = connect_ex(s, &remote.sa, remoteLength, NULL, 0, NULL, &o->overlapped);
        return cee_iocp_submitted(o, 0, !done);
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u) {
        return cee_op_poll(o);
    }
    if (o->backend == 0u && cee_uring_open()) {
        int64_t r = cee_uring_connect(o, endpoint);
        if (r != CEE_ASYNC_WOULD_BLOCK) {
            return r;
        }
    }
#endif
    return cee_ready_connect(o, endpoint);
}

int64_t ceesafe_async_op_connect(void *op, const uint8_t *address, uint64_t length, uint16_t port) {
    cee_str text = {address, length};
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_parse(text, port, &e)) {
        return -(int64_t)EINVAL;
    }
    return cee_op_connect((cee_op *)op, &e);
}

int64_t ceesafe_async_op_connect_at(void *op, uint32_t family, const uint8_t *bytes, uint16_t port, uint32_t scope) {
    ceesafe_endpoint e;
    if (!ceesafe_endpoint_make(family, bytes, port, scope, &e)) {
        return -(int64_t)EINVAL;
    }
    return cee_op_connect((cee_op *)op, &e);
}

/* A task's connect step to a vsock (cid, port) (ADR 0292): the readiness path only (a vsock connection is made once
   per agent); a cancel closes the half-made socket as for TCP (backend 1). */
int64_t ceesafe_async_op_vsock_connect(void *op, uint32_t cid, uint32_t port) {
    cee_op *o = (cee_op *)op;
    if (o->backend != 1u) {
        int64_t fd = ceesafe_async_vsock_connect(cid, port);
        if (fd < 0) {
            return fd;
        }
        o->backend = 1u;
        o->fd = (int32_t)fd;
    }
    return cee_ready_connected(o);
}

/* A task's connect step to a Unix domain socket's path (ADR 0298): the readiness path, as vsock's; a cancel closes the
   half-made socket as for TCP (backend 1). */
int64_t ceesafe_async_op_unix_connect(void *op, const uint8_t *path, uint64_t length) {
    cee_op *o = (cee_op *)op;
    if (o->backend != 1u) {
        int64_t fd = ceesafe_async_unix_connect(path, length);
        if (fd < 0) {
            return fd;
        }
        o->backend = 1u;
        o->fd = (int32_t)fd;
    }
    return cee_ready_connected(o);
}

bool ceesafe_async_op_cancel(void *op) {
    cee_op *o = (cee_op *)op;
#if defined(_WIN32) || defined(CEE_URING)
    if ((o->backend == 2u || o->backend == 3u) && o->state == 2u) {
        /* Complete, its result not yet taken: a busy executor collects completions between resumes (ADR 0191 §2.1), so
           an operation can be done before its task, cancelled meanwhile (a race's loser), steps again. The task steps on
           and takes the result as for one done while in flight: a value is kept, not lost (type-system.md §40.7). Without
           this a datagram received as its receive was cancelled was dropped on Windows' IOCP reactor. */
        return true;
    }
#endif
#if defined(_WIN32)
    if (o->backend == 2u && o->state == 1u) {
        /* In flight: the kernel stops it, and its completion (aborted, or done meanwhile) still comes. Until then the
           task waits uncancellable, so its frame and the buffer outlive the kernel's use (type-system.md §40.7). */
        o->cancelling = 1u;
        (void)CancelIoEx((HANDLE)o->socket, &o->overlapped);
        if (cee_exec.current != NULL) {
            cee_exec.current->channel_wait = false;
        }
        return true;
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u && o->state == 1u) {
        o->cancelling = 1u; /* as IOCP's: the completion still comes, and the task waits for it */
        cee_uring_cancel(o);
        if (cee_exec.current != NULL) {
            cee_exec.current->channel_wait = false;
        }
        return true;
    }
#endif
    if (o->backend == 1u) {
        ceesafe_async_close(o->fd); /* a connection abandoned half made */
        o->backend = 0u;
    }
    return false;
}

/* ---- Message operations (ADR 0045): lib/std's AsyncMsgOp record, a vectored send's steps. ---- */

/* A part as the kernel reads it. */
#if defined(CEE_COSMOOS)
typedef struct {
    const uint8_t *base;
    uint64_t len;
} cee_msg_buffer;
#elif defined(_WIN32)
typedef WSABUF cee_msg_buffer;
#else
typedef struct iovec cee_msg_buffer;
#endif

/* Room for a datagram's ancillary data (U6): packet info, traffic class and segment size on every platform. */
#if defined(_WIN32)
#define CEE_MSG_CONTROL 72u /* a packet info and an ECN value: the record's room after the datagram fields */
#else
#define CEE_MSG_CONTROL 128u
#endif

/* The record: an operation's header (so the cancel and completion paths take it), the parts, the message header,
   and, for U6's datagrams, a peer address and the control buffer. The kernel reads the parts, and on io_uring the
   message header, while the operation is in flight, so they are here, in the task's frame. */
typedef struct {
    cee_op op;
    uint32_t count;
    cee_msg_buffer parts[CEE_MSG_PARTS];
#if defined(_WIN32)
    WSAMSG msg;
#elif !defined(CEE_COSMOOS)
    struct msghdr msg;
#endif
    uint32_t name[8]; /* a sockaddr_in6 or sockaddr_in (28 bytes at most) */
    uint64_t control[CEE_MSG_CONTROL / 8u];
    struct {
        uint32_t socket_family; /* a datagram send's (ADR 0050) */
        uint32_t ecn;
        uint32_t segment;
        uint32_t name_length;
        uint32_t control_length;
    } datagram;
    /* A stream send of more than CEE_MSG_PARTS parts (ADR 0314): the capacity of the caller's array, whose address is
       in `control` (which only datagrams use otherwise); 0 for the record's own parts. In the datagram fields'
       padding, so the record keeps its size. */
    uint32_t list_capacity;
} cee_msg_op;

_Static_assert(sizeof(cee_msg_op) <= sizeof(ceesafe_async_msg_op), "ceesafe_async_msg_op holds a message operation");
_Static_assert(sizeof(void *) <= sizeof(uint64_t), "a list's address fits a control word");

/* The parts a send reads (ADR 0314): the caller's array when one was given, else the record's own. */
static cee_msg_buffer *cee_msg_buffers(cee_msg_op *m, uint32_t *capacity) {
    if (m->list_capacity == 0u) {
        *capacity = CEE_MSG_PARTS;
        return m->parts;
    }
    *capacity = m->list_capacity;
    return (cee_msg_buffer *)(uintptr_t)m->control[0];
}

void ceesafe_async_msg_list(void *op, void *array, uint32_t capacity) {
    cee_msg_op *m = (cee_msg_op *)op;
    if (array == NULL || capacity == 0u) {
        m->list_capacity = 0u;
        return;
    }
    m->control[0] = (uint64_t)(uintptr_t)array;
    m->list_capacity = capacity;
}

uint32_t ceesafe_async_msg_buffer_size(void) {
    return (uint32_t)sizeof(cee_msg_buffer);
}

/* The most parts one step gives the kernel (ADR 0314 §3.3): IOV_MAX, read once at run time where the system says,
   1024 on Windows, whose WSASend documents no limit, and _XOPEN_IOV_MAX's 16 where nothing is known. */
static uint32_t cee_iov_max(void) {
#if defined(_WIN32)
    return 1024u;
#elif defined(CEE_COSMOOS)
    return 1u;
#else
    static uint32_t known; /* a race only writes the same value */
    if (known == 0u) {
        uint32_t n = 0u;
#if defined(_SC_IOV_MAX)
        long r = sysconf(_SC_IOV_MAX);
        if (r > 0) {
            n = r > 65536 ? 65536u : (uint32_t)r;
        }
#endif
#if defined(IOV_MAX)
        if (n == 0u) {
            n = (uint32_t)IOV_MAX;
        }
#endif
        known = n == 0u ? 16u : n;
    }
    return known;
#endif
}

void ceesafe_async_msg_part(void *op, uint32_t index, const uint8_t *bytes, uint64_t length) {
    cee_msg_op *m = (cee_msg_op *)op;
    uint32_t capacity;
    cee_msg_buffer *parts = cee_msg_buffers(m, &capacity);
    if (index >= capacity) {
        return;
    }
    uint64_t n = length > (1u << 30) ? (uint64_t)1u << 30 : length; /* as a send's chunk: a partial count is normal */
#if defined(CEE_COSMOOS)
    parts[index].base = bytes;
    parts[index].len = n;
#elif defined(_WIN32)
    parts[index].buf = (char *)(uintptr_t)bytes;
    parts[index].len = (ULONG)n;
#else
    parts[index].iov_base = (void *)(uintptr_t)bytes;
    parts[index].iov_len = (size_t)n;
#endif
}

/* A readiness step: one vectored send, or the wait for writability. */
static int64_t cee_ready_sendv(cee_msg_op *m, cee_msg_buffer *parts, int32_t fd, uint32_t count) {
    (void)m; /* the message header, on POSIX only */
#if defined(CEE_COSMOOS)
    /* One buffer per call there: the first non-empty part, a legal partial send. */
    for (uint32_t k = 0; k < count; k++) {
        if (parts[k].len > 0u) {
            return cee_ready_send(fd, parts[k].base, parts[k].len);
        }
    }
    return 0;
#elif defined(_WIN32)
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) {
        return -(int64_t)EBADF;
    }
    DWORD sent = 0;
    if (WSASend(s, parts, (DWORD)count, &sent, 0, NULL, NULL) != 0) {
        if (WSAGetLastError() == WSAEWOULDBLOCK) {
            ceesafe_async_wait_writable(fd);
            return CEE_ASYNC_PENDING;
        }
        return cee_wsa_failure();
    }
    return (int64_t)sent;
#else
    ssize_t n;
    do {
#if defined(MSG_NOSIGNAL)
        ceesafe_mem_set(&m->msg, 0, sizeof m->msg);
        m->msg.msg_iov = parts;
        m->msg.msg_iovlen = (__typeof__(m->msg.msg_iovlen))count; /* int on macOS, size_t on Linux */
        n = sendmsg(fd, &m->msg, MSG_NOSIGNAL);
#else
        n = writev(fd, parts, (int)count); /* the socket has SO_NOSIGPIPE */
#endif
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            ceesafe_async_wait_writable(fd);
            return CEE_ASYNC_PENDING;
        }
        return -(int64_t)errno;
    }
    return (int64_t)n;
#endif
}

int64_t ceesafe_async_op_sendv(void *op, int32_t fd, uint32_t count) {
    cee_msg_op *m = (cee_msg_op *)op;
    cee_op *o = &m->op;
    uint32_t capacity;
    cee_msg_buffer *parts = cee_msg_buffers(m, &capacity);
    if (count > capacity) {
        count = capacity;
    }
    uint32_t most = cee_iov_max(); /* past it, a partial send (ADR 0314 §3.3) */
    if (count > most) {
        count = most;
    }
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
    SOCKET s = cee_iocp_socket(fd);
    if (s != INVALID_SOCKET) {
        cee_iocp_begin(o, 5u, s);
        int status = WSASend(s, parts, (DWORD)count, NULL, 0, &o->overlapped, NULL);
        return cee_iocp_submitted(o, status, status != 0);
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u) {
        return cee_op_poll(o);
    }
    if (cee_uring_open()) {
        struct io_uring_sqe *e = cee_uring_entry();
        if (e != NULL) {
            ceesafe_mem_set(&m->msg, 0, sizeof m->msg);
            m->msg.msg_iov = parts;
            m->msg.msg_iovlen = (__typeof__(m->msg.msg_iovlen))count; /* int on macOS, size_t on Linux */
            cee_uring_begin(o, 5u);
            e->opcode = IORING_OP_SENDMSG;
            e->fd = fd;
            e->addr = (uint64_t)(uintptr_t)&m->msg;
            e->len = 1u;
            e->msg_flags = MSG_NOSIGNAL;
            return cee_uring_go(o, e);
        }
    }
#endif
    (void)o;
    return cee_ready_sendv(m, parts, fd, count);
}

/* ---- Datagrams (ADR 0050): a send with its destination and control messages, a receive with the peer's address and
 * the control messages it brought, on the message record. ---- */

#if defined(_WIN32)
/* ws2def.h's control-message macros, whose TYPE_ALIGNMENT defines a type inside offsetof, which clang warns about:
   headers and data aligned to 8, a pointer's size on the 64-bit targets Windows builds for. */
#define CEE_WSA_ALIGN(n) (((size_t)(n) + 7u) & ~(size_t)7u)
#define CEE_WSA_DATA(c) ((unsigned char *)(c) + CEE_WSA_ALIGN(sizeof(WSACMSGHDR)))
#define CEE_WSA_LEN(n) (CEE_WSA_ALIGN(sizeof(WSACMSGHDR)) + (size_t)(n))
#define CEE_WSA_SPACE(n) (CEE_WSA_ALIGN(sizeof(WSACMSGHDR)) + CEE_WSA_ALIGN(n))

static WSACMSGHDR *cee_wsa_first(WSAMSG *msg) {
    return msg->Control.len >= sizeof(WSACMSGHDR) ? (WSACMSGHDR *)(void *)msg->Control.buf : NULL;
}

static WSACMSGHDR *cee_wsa_next(WSAMSG *msg, WSACMSGHDR *c) {
    unsigned char *next = (unsigned char *)c + CEE_WSA_ALIGN(c->cmsg_len);
    unsigned char *end = (unsigned char *)msg->Control.buf + msg->Control.len;
    return c->cmsg_len < sizeof(WSACMSGHDR) || next + sizeof(WSACMSGHDR) > end ? NULL : (WSACMSGHDR *)(void *)next;
}

static void *volatile cee_wsa_recvmsg; /* LPFN_WSARECVMSG, kept as the extensions above */

/* The WSARecvMsg extension, found once on the first socket that asks; NULL if there is none. */
static LPFN_WSARECVMSG cee_recvmsg_of(SOCKET s) {
    GUID id = WSAID_WSARECVMSG;
    LPFN_WSARECVMSG receive_msg;
    cee_function_from(&receive_msg, sizeof receive_msg, cee_extension_kept(&cee_wsa_recvmsg, s, id));
    return receive_msg;
}

static void cee_msg_received(cee_op *o, DWORD flags, bool truncated) {
    cee_msg_op *m = (cee_msg_op *)o;
    m->msg.dwFlags = flags | (truncated ? (DWORD)MSG_TRUNC : 0u);
}
#endif

#if !defined(CEE_COSMOOS)
/* Appends one control message to the record's control buffer; false if it does not fit. */
static bool cee_control_add(cee_msg_op *m, uint32_t *used, int level, int type, const void *data, uint32_t size) {
#if defined(_WIN32)
    uint32_t space = (uint32_t)CEE_WSA_SPACE(size);
    if (*used + space > (uint32_t)sizeof m->control) return false;
    WSACMSGHDR *c = (WSACMSGHDR *)(void *)((uint8_t *)m->control + *used);
    ceesafe_mem_set(c, 0, space);
    c->cmsg_len = CEE_WSA_LEN(size);
    c->cmsg_level = level;
    c->cmsg_type = type;
    memcpy(CEE_WSA_DATA(c), data, size);
#else
    uint32_t space = (uint32_t)CMSG_SPACE(size);
    if (*used + space > (uint32_t)sizeof m->control) return false;
    struct cmsghdr *c = (struct cmsghdr *)(void *)((uint8_t *)m->control + *used);
    ceesafe_mem_set(c, 0, space);
    c->cmsg_len = (__typeof__(c->cmsg_len))CMSG_LEN(size); /* socklen_t on macOS, size_t on Linux */
    c->cmsg_level = level;
    c->cmsg_type = type;
    memcpy(CMSG_DATA(c), data, size);
#endif
    *used += space;
    return true;
}
#endif

void ceesafe_async_msg_send_to(void *op, uint32_t socket_family, uint32_t family, const uint8_t *bytes, uint16_t port,
                               uint32_t scope, uint32_t from_family, const uint8_t *from_bytes, uint32_t ecn,
                               uint32_t segment) {
    cee_msg_op *m = (cee_msg_op *)op;
    m->datagram.socket_family = socket_family;
    m->datagram.ecn = ecn & 3u;
    m->datagram.segment = segment;
    m->datagram.name_length = 0;
    m->datagram.control_length = 0;
    ceesafe_endpoint e;
    if (ceesafe_endpoint_make(family, bytes, port, scope, &e)) {
        m->datagram.name_length = ceesafe_endpoint_sockaddr_for(&e, socket_family, m->name, (uint32_t)sizeof m->name);
    }
#if defined(CEE_COSMOOS)
    /* SYS_sendto takes no control messages: one asked for makes cee_ready_sendmsg refuse the datagram (ADR 0371). */
    (void)from_bytes;
    m->datagram.control_length = from_family != 0u || m->datagram.ecn != 0u ? 1u : 0u;
#else
    uint32_t used = 0;
    bool v6 = socket_family == 6u;
    if (from_family != 0u && v6) {
        struct in6_pktinfo info;
        ceesafe_mem_set(&info, 0, sizeof info);
        uint8_t *to = (uint8_t *)&info.ipi6_addr;
        if (from_family == 4u) {
            to[10] = 0xffu;
            to[11] = 0xffu;
            memcpy(to + 12, from_bytes, 4);
        } else {
            memcpy(to, from_bytes, 16);
        }
        (void)cee_control_add(m, &used, IPPROTO_IPV6, IPV6_PKTINFO, &info, (uint32_t)sizeof info);
    } else if (from_family == 4u) {
#if !defined(IP_PKTINFO) && defined(IP_SENDSRCADDR)
        /* FreeBSD: no IP_PKTINFO; the source address is an in_addr under IP_SENDSRCADDR (ip(4); ADR 0149). */
        struct in_addr source;
        memcpy(&source, from_bytes, 4);
        (void)cee_control_add(m, &used, IPPROTO_IP, IP_SENDSRCADDR, &source, (uint32_t)sizeof source);
#else
        struct in_pktinfo info;
        ceesafe_mem_set(&info, 0, sizeof info);
#if defined(_WIN32)
        memcpy(&info.ipi_addr, from_bytes, 4);
#else
        memcpy(&info.ipi_spec_dst, from_bytes, 4); /* the source address to use */
#endif
        (void)cee_control_add(m, &used, IPPROTO_IP, IP_PKTINFO, &info, (uint32_t)sizeof info);
#endif
    }
#if defined(__linux__)
    if (m->datagram.ecn != 0u) {
        int value = (int)m->datagram.ecn;
        (void)cee_control_add(m, &used, v6 ? IPPROTO_IPV6 : IPPROTO_IP, v6 ? IPV6_TCLASS : IP_TOS, &value,
                              (uint32_t)sizeof value);
    }
    if (segment > 0u) {
        uint16_t size = (uint16_t)segment;
        (void)cee_control_add(m, &used, SOL_UDP, UDP_SEGMENT, &size, (uint32_t)sizeof size);
    }
#elif defined(_WIN32) && defined(IP_ECN) && defined(IPV6_ECN)
    if (m->datagram.ecn != 0u) {
        INT value = (INT)m->datagram.ecn;
        (void)cee_control_add(m, &used, v6 ? IPPROTO_IPV6 : IPPROTO_IP, v6 ? IPV6_ECN : IP_ECN, &value,
                              (uint32_t)sizeof value);
    }
#endif
    m->datagram.control_length = used;
#endif
}

/* The datagram's length: its parts' total. */
static uint64_t cee_msg_total(const cee_msg_op *m, uint32_t count) {
    uint64_t total = 0;
    for (uint32_t k = 0; k < count; k++) {
#if defined(CEE_COSMOOS)
        total += m->parts[k].len;
#elif defined(_WIN32)
        total += m->parts[k].len;
#else
        total += m->parts[k].iov_len;
#endif
    }
    return total;
}

#if !defined(CEE_COSMOOS)
/* The record's message header for a send, or for a receive into the first part. */
static void cee_msg_header(cee_msg_op *m, uint32_t count, bool receiving) {
    ceesafe_mem_set(&m->msg, 0, sizeof m->msg);
#if defined(_WIN32)
    m->msg.name = (LPSOCKADDR)(void *)m->name;
    m->msg.namelen = receiving ? (INT)sizeof m->name : (INT)m->datagram.name_length;
    m->msg.lpBuffers = m->parts;
    m->msg.dwBufferCount = count;
    uint32_t control = receiving ? (uint32_t)sizeof m->control : m->datagram.control_length;
    if (control > 0u) {
        m->msg.Control.buf = (CHAR *)(void *)m->control;
        m->msg.Control.len = control;
    }
#else
    m->msg.msg_name = m->name;
    m->msg.msg_namelen = receiving ? (socklen_t)sizeof m->name : (socklen_t)m->datagram.name_length;
    m->msg.msg_iov = m->parts;
    m->msg.msg_iovlen = (__typeof__(m->msg.msg_iovlen))count; /* int on macOS, size_t on Linux */
    uint32_t control = receiving ? (uint32_t)sizeof m->control : m->datagram.control_length;
    if (control > 0u) {
        m->msg.msg_control = m->control;
        m->msg.msg_controllen = (__typeof__(m->msg.msg_controllen))control;
    }
#endif
}
#endif

/* A readiness step of a datagram send: one sendmsg, or the wait for writability. */
static int64_t cee_ready_sendmsg(cee_msg_op *m, int32_t fd, uint32_t count) {
#if defined(CEE_COSMOOS)
    if (m->datagram.control_length != 0u) {
        return -(int64_t)EOPNOTSUPP; /* a source address or ECN bits, which would be left out */
    }
    /* ADR 0371: SYS_sendto takes one buffer, so a datagram of several parts is joined first. */
    uint64_t total = cee_msg_total(m, count);
    if (total > 65535u) {
        return -(int64_t)EMSGSIZE;
    }
    const uint8_t *data = m->parts[0].base;
    uint8_t *joined = NULL;
    if (count > 1u) {
        joined = (uint8_t *)ceesafe_platform_alloc(total > 0u ? (size_t)total : 1u);
        if (joined == NULL) {
            return -(int64_t)ENOMEM;
        }
        uint64_t at = 0;
        for (uint32_t k = 0; k < count; k++) {
            if (m->parts[k].len > 0u) {
                memcpy(joined + at, m->parts[k].base, (size_t)m->parts[k].len);
            }
            at += m->parts[k].len;
        }
        data = joined;
    }
    long n = cosmo_syscall5(SYS_sendto, fd, data, (size_t)total, m->name, m->datagram.name_length);
    if (joined != NULL) {
        ceesafe_platform_free(joined);
    }
    if (n == -(long)EAGAIN) {
        ceesafe_async_wait_writable(fd);
        return CEE_ASYNC_PENDING;
    }
    return (int64_t)n;
#elif defined(_WIN32)
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) {
        return -(int64_t)EBADF;
    }
    cee_msg_header(m, count, false);
    DWORD sent = 0;
    if (WSASendMsg(s, &m->msg, 0, &sent, NULL, NULL) != 0) {
        if (WSAGetLastError() == WSAEWOULDBLOCK) {
            ceesafe_async_wait_writable(fd);
            return CEE_ASYNC_PENDING;
        }
        return cee_wsa_failure();
    }
    return (int64_t)sent;
#else
    cee_msg_header(m, count, false);
    bool v6 = m->datagram.socket_family == 6u;
#if !defined(__linux__)
    /* No ECN control message here: the socket's own value, set for this send and cleared after it (ADR 0050 §3.2). */
    if (m->datagram.ecn != 0u) {
        int value = (int)m->datagram.ecn;
        (void)setsockopt(fd, v6 ? IPPROTO_IPV6 : IPPROTO_IP, v6 ? IPV6_TCLASS : IP_TOS, &value, sizeof value);
    }
#endif
    ssize_t n;
    do {
        n = sendmsg(fd, &m->msg, 0);
    } while (n < 0 && errno == EINTR);
    int failed = errno;
#if !defined(__linux__)
    if (m->datagram.ecn != 0u) {
        int zero = 0;
        (void)setsockopt(fd, v6 ? IPPROTO_IPV6 : IPPROTO_IP, v6 ? IPV6_TCLASS : IP_TOS, &zero, sizeof zero);
    }
#else
    (void)v6;
#endif
    if (n < 0) {
        if (failed == EAGAIN || failed == EWOULDBLOCK) {
            ceesafe_async_wait_writable(fd);
            return CEE_ASYNC_PENDING;
        }
        return -(int64_t)failed;
    }
    return (int64_t)n;
#endif
}

int64_t ceesafe_async_op_sendmsg(void *op, int32_t fd, uint32_t count) {
    cee_msg_op *m = (cee_msg_op *)op;
    cee_op *o = &m->op;
    if (count > CEE_MSG_PARTS) {
        count = CEE_MSG_PARTS;
    }
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u) {
        return cee_op_poll(o);
    }
#endif
    if (m->datagram.name_length == 0u) {
        return -(int64_t)EINVAL;
    }
    if (count == 0u) {
        /* An empty datagram: one empty part, since macOS refuses a message without any. */
        ceesafe_async_msg_part(op, 0u, (const uint8_t *)m->name, 0u);
        count = 1u;
    }
    if (m->datagram.segment > 0u && cee_msg_total(m, count) > m->datagram.segment) {
#if defined(__linux__)
        /* UDP_SEGMENT: at most 64 segments a call, and the datagram's own limit */
        if ((cee_msg_total(m, count) + m->datagram.segment - 1u) / m->datagram.segment > 64u ||
            cee_msg_total(m, count) > 65000u) {
            return CEE_ASYNC_NO_SEGMENTS;
        }
#else
        return CEE_ASYNC_NO_SEGMENTS; /* lib/std sends the segments one by one */
#endif
    }
#if defined(_WIN32)
    SOCKET s = cee_iocp_socket(fd);
    if (s != INVALID_SOCKET) {
        cee_msg_header(m, count, false);
        cee_iocp_begin(o, 8u, s);
        int status = WSASendMsg(s, &m->msg, 0, NULL, &o->overlapped, NULL);
        return cee_iocp_submitted(o, status, status != 0);
    }
#endif
#if defined(CEE_URING)
    if (cee_uring_open()) {
        struct io_uring_sqe *e = cee_uring_entry();
        if (e != NULL) {
            cee_msg_header(m, count, false);
            cee_uring_begin(o, 8u);
            e->opcode = IORING_OP_SENDMSG;
            e->fd = fd;
            e->addr = (uint64_t)(uintptr_t)&m->msg;
            e->len = 1u;
            return cee_uring_go(o, e);
        }
    }
#endif
    (void)o;
    return cee_ready_sendmsg(m, fd, count);
}

/* A readiness step of a receive: one recvmsg, or the wait for readability. */
static int64_t cee_ready_recvmsg(cee_msg_op *m, int32_t fd) {
#if defined(CEE_COSMOOS)
    size_t from = sizeof m->name;
    long n = cosmo_syscall5(SYS_recvfrom, fd, m->parts[0].base, (size_t)m->parts[0].len, m->name, &from);
    if (n == -(long)EAGAIN) {
        ceesafe_async_wait_readable(fd);
        return CEE_ASYNC_PENDING;
    }
    return (int64_t)n;
#elif defined(_WIN32)
    SOCKET s = (SOCKET)ceesafe_socket_handle(fd);
    if (s == INVALID_SOCKET) {
        return -(int64_t)EBADF;
    }
    LPFN_WSARECVMSG receive_message = cee_recvmsg_of(s);
    if (receive_message == NULL) {
        return -(int64_t)EOPNOTSUPP;
    }
    cee_msg_header(m, 1u, true);
    DWORD got = 0;
    if (receive_message(s, &m->msg, &got, NULL, NULL) != 0) {
        int failed = WSAGetLastError();
        if (failed == WSAEWOULDBLOCK) {
            ceesafe_async_wait_readable(fd);
            return CEE_ASYNC_PENDING;
        }
        if (failed != WSAEMSGSIZE) {
            return -(int64_t)ceesafe_socket_errno(failed);
        }
        m->msg.dwFlags |= (DWORD)MSG_TRUNC;
        got = m->parts[0].len; /* the buffer is full, the rest is gone */
    }
    return (int64_t)got;
#else
    cee_msg_header(m, 1u, true);
    ssize_t n;
    do {
        n = recvmsg(fd, &m->msg, 0);
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            ceesafe_async_wait_readable(fd);
            return CEE_ASYNC_PENDING;
        }
        return -(int64_t)errno;
    }
    return (int64_t)n;
#endif
}

int64_t ceesafe_async_op_recvmsg(void *op, int32_t fd, uint8_t *buffer, uint64_t length) {
    cee_msg_op *m = (cee_msg_op *)op;
    cee_op *o = &m->op;
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
#endif
#if defined(CEE_URING)
    if (o->backend == 3u) {
        return cee_op_poll(o);
    }
#endif
    uint64_t room = length > 65536u ? 65536u : length; /* a datagram is at most 65507 bytes */
    ceesafe_async_msg_part(op, 0u, buffer, room);
#if defined(_WIN32)
    SOCKET s = cee_iocp_socket(fd);
    LPFN_WSARECVMSG receive_message = s != INVALID_SOCKET ? cee_recvmsg_of(s) : NULL;
    if (receive_message != NULL) {
        cee_msg_header(m, 1u, true);
        cee_iocp_begin(o, 7u, s);
        int status = receive_message(s, &m->msg, NULL, &o->overlapped, NULL);
        if (status != 0 && WSAGetLastError() == WSAEMSGSIZE) {
            status = 0; /* completed at once, truncated: the completion still comes to the port */
        }
        return cee_iocp_submitted(o, status, status != 0);
    }
#endif
#if defined(CEE_URING)
    if (cee_uring_open()) {
        struct io_uring_sqe *e = cee_uring_entry();
        if (e != NULL) {
            cee_msg_header(m, 1u, true);
            cee_uring_begin(o, 7u);
            e->opcode = IORING_OP_RECVMSG;
            e->fd = fd;
            e->addr = (uint64_t)(uintptr_t)&m->msg;
            e->len = 1u;
            return cee_uring_go(o, e);
        }
    }
#endif
    (void)o;
    return cee_ready_recvmsg(m, fd);
}

#if !defined(CEE_COSMOOS)
/* The local address an IPv6 packet info names: IPv4-mapped as IPv4; a link-local address with its interface. */
static int64_t cee_local_v6(const uint8_t *address, uint32_t index, uint8_t *bytes, uint32_t *scope) {
    bool mapped = address[10] == 0xffu && address[11] == 0xffu;
    for (int k = 0; k < 10 && mapped; k++) {
        mapped = address[k] == 0u;
    }
    ceesafe_mem_set(bytes, 0, 16);
    if (mapped) {
        memcpy(bytes, address + 12, 4);
        *scope = 0;
        return (int64_t)4 << 16;
    }
    memcpy(bytes, address, 16);
    *scope = address[0] == 0xfeu && (address[1] & 0xc0u) == 0x80u ? index : 0u;
    return (int64_t)6 << 16;
}
#endif

int64_t ceesafe_async_msg_address(void *op, uint32_t which, uint8_t *bytes, uint32_t *scope) {
    cee_msg_op *m = (cee_msg_op *)op;
    if (which == 0u) {
        ceesafe_endpoint e;
        if (!ceesafe_endpoint_from_sockaddr(m->name, &e)) {
            return -1;
        }
        memcpy(bytes, e.bytes, 16);
        *scope = e.scope;
        return ((int64_t)e.family << 16) | (int64_t)e.port;
    }
#if defined(CEE_COSMOOS)
    (void)bytes;
    (void)scope;
    return -1;
#elif defined(_WIN32)
    if (m->msg.Control.buf == NULL) {
        return -1;
    }
    for (WSACMSGHDR *c = cee_wsa_first(&m->msg); c != NULL; c = cee_wsa_next(&m->msg, c)) {
        if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_PKTINFO) {
            IN_PKTINFO info;
            memcpy(&info, CEE_WSA_DATA(c), sizeof info);
            ceesafe_mem_set(bytes, 0, 16);
            memcpy(bytes, &info.ipi_addr, 4);
            *scope = 0;
            return (int64_t)4 << 16;
        }
        if (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_PKTINFO) {
            IN6_PKTINFO info;
            memcpy(&info, CEE_WSA_DATA(c), sizeof info);
            return cee_local_v6((const uint8_t *)&info.ipi6_addr, (uint32_t)info.ipi6_ifindex, bytes, scope);
        }
    }
    return -1;
#else
    if (m->msg.msg_control == NULL) {
        return -1;
    }
    for (struct cmsghdr *c = CMSG_FIRSTHDR(&m->msg); c != NULL; c = CMSG_NXTHDR(&m->msg, c)) {
#if defined(IP_PKTINFO)
        if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_PKTINFO) {
            struct in_pktinfo info;
            memcpy(&info, CMSG_DATA(c), sizeof info);
            ceesafe_mem_set(bytes, 0, 16);
            memcpy(bytes, &info.ipi_addr, 4); /* the datagram's destination */
            *scope = 0;
            return (int64_t)4 << 16;
        }
#endif
#if defined(IP_RECVDSTADDR)
        if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_RECVDSTADDR) {
            ceesafe_mem_set(bytes, 0, 16);
            memcpy(bytes, CMSG_DATA(c), 4);
            *scope = 0;
            return (int64_t)4 << 16;
        }
#endif
        if (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_PKTINFO) {
            struct in6_pktinfo info;
            memcpy(&info, CMSG_DATA(c), sizeof info);
            return cee_local_v6((const uint8_t *)&info.ipi6_addr, (uint32_t)info.ipi6_ifindex, bytes, scope);
        }
    }
    return -1;
#endif
}

uint32_t ceesafe_async_msg_flags(void *op) {
    cee_msg_op *m = (cee_msg_op *)op;
#if defined(CEE_COSMOOS)
    (void)m;
    return 0;
#elif defined(_WIN32)
    uint32_t flags = (m->msg.dwFlags & (DWORD)MSG_TRUNC) != 0u ? 1u : 0u;
    if (m->msg.Control.buf != NULL) {
        for (WSACMSGHDR *c = cee_wsa_first(&m->msg); c != NULL; c = cee_wsa_next(&m->msg, c)) {
#if defined(IP_ECN) && defined(IPV6_ECN)
            if ((c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_ECN) ||
                (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_ECN)) {
                INT value = 0;
                memcpy(&value, CEE_WSA_DATA(c), sizeof value);
                flags |= ((uint32_t)value & 3u) << 8;
            }
#endif
        }
    }
    return flags;
#else
    uint32_t flags = (m->msg.msg_flags & MSG_TRUNC) != 0 ? 1u : 0u;
    if (m->msg.msg_control != NULL) {
        for (struct cmsghdr *c = CMSG_FIRSTHDR(&m->msg); c != NULL; c = CMSG_NXTHDR(&m->msg, c)) {
            bool tos = c->cmsg_level == IPPROTO_IP && (c->cmsg_type == IP_TOS
#if defined(IP_RECVTOS)
                                                      || c->cmsg_type == IP_RECVTOS
#endif
                                                      );
            if (tos) {
                flags |= ((uint32_t)CMSG_DATA(c)[0] & 3u) << 8; /* one byte */
            }
            if (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_TCLASS) {
                int value = 0;
                memcpy(&value, CMSG_DATA(c), sizeof value);
                flags |= ((uint32_t)value & 3u) << 8;
            }
        }
    }
    return flags;
#endif
}

/* ---- Sending a file (ADR 0051): sendfile, or TransmitFile on IOCP; CEE_ASYNC_NO_SENDFILE where neither applies. ---- */

#if !defined(_WIN32) && !defined(CEE_COSMOOS)
#if defined(__linux__)
/* One sendfile that never raises SIGPIPE (ADR 0078 §2). sendfile(2) has no MSG_NOSIGNAL, so a send to a connection the
   peer has reset (Linux reports the reset once, to whichever call comes first, then EPIPE) would end the process. The
   signal can come with a partial count too: sendfile moves the file in pieces, and a piece after the reset raises
   SIGPIPE while the call returns the bytes of the pieces before it. SIGPIPE from a send is directed at the calling
   thread, so it is blocked on this thread for the call; if one became pending during the call, whatever the call
   returned, it is taken with a zero-timeout sigtimedwait, and the thread's mask is restored. The process's disposition
   of SIGPIPE is never changed. A thread that already blocks SIGPIPE keeps whatever the call leaves pending, as it
   would after any write of its own. */
static ssize_t cee_sendfile_quiet(int socket, int file, off_t *at, size_t count) {
    sigset_t pipe, old, pending;
    (void)sigemptyset(&pipe);
    (void)sigaddset(&pipe, SIGPIPE);
    if (pthread_sigmask(SIG_BLOCK, &pipe, &old) != 0) {
        return sendfile(socket, file, at, count);
    }
    int blocked = sigismember(&old, SIGPIPE) == 1;
    int before = sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE) == 1;
    ssize_t n = sendfile(socket, file, at, count);
    int error = errno;
    if (!blocked && !before && sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE) == 1) {
        struct timespec zero = { 0, 0 };
        while (sigtimedwait(&pipe, NULL, &zero) < 0 && errno == EINTR) {
        }
    }
    (void)pthread_sigmask(SIG_SETMASK, &old, NULL);
    errno = error;
    return n;
}
#endif

/* A readiness step: one sendfile, or the wait for writability. */
static int64_t cee_ready_sendfile(int32_t socket, int32_t file, uint64_t offset, uint64_t length) {
#if defined(__linux__)
    size_t count = length > 0x7FFFF000u ? (size_t)0x7FFFF000u : (size_t)length; /* Linux's limit for one call */
    off_t at = (off_t)offset;
    ssize_t n;
    do {
        n = cee_sendfile_quiet(socket, file, &at, count);
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            ceesafe_async_wait_writable(socket);
            return CEE_ASYNC_PENDING;
        }
        if (errno == EINVAL || errno == ENOSYS) {
            return CEE_ASYNC_NO_SENDFILE; /* not a regular file, or no sendfile for it */
        }
        return -(int64_t)errno;
    }
    return (int64_t)n;
#elif defined(__APPLE__)
    off_t sent = (off_t)(length > ((uint64_t)1 << 40) ? ((uint64_t)1 << 40) : length);
    int r = sendfile(file, socket, (off_t)offset, &sent, NULL, 0);
    if (r < 0) {
        if ((errno == EAGAIN || errno == EINTR) && sent > 0) {
            return (int64_t)sent; /* a partial send: the count is the step's */
        }
        if (errno == EAGAIN || errno == EINTR) {
            ceesafe_async_wait_writable(socket);
            return CEE_ASYNC_PENDING;
        }
        if (errno == ENOTSUP || errno == ENOTSOCK || errno == EINVAL || errno == EOPNOTSUPP) {
            return CEE_ASYNC_NO_SENDFILE;
        }
        return -(int64_t)errno;
    }
    return (int64_t)sent;
#else
    (void)socket; (void)file; (void)offset; (void)length;
    return CEE_ASYNC_NO_SENDFILE;
#endif
}
#endif

#if defined(_WIN32)
static void *volatile cee_transmit_file; /* LPFN_TRANSMITFILE, kept as the extensions above */
#endif

int64_t ceesafe_async_op_sendfile(void *op, int32_t socket, const void *file, uint64_t offset, uint64_t length) {
    cee_op *o = (cee_op *)op;
    int32_t fd = *(const int32_t *)file;
#if defined(_WIN32)
    if (o->backend == 2u) {
        return cee_op_poll(o);
    }
    SOCKET s = cee_iocp_socket(socket);
    if (s == INVALID_SOCKET) {
        return CEE_ASYNC_NO_SENDFILE; /* WSAPoll: lib/std copies */
    }
    HANDLE base = (HANDLE)(intptr_t)_get_osfhandle(fd);
    if (base == INVALID_HANDLE_VALUE) {
        return -(int64_t)EBADF;
    }
    /* TransmitFile refuses a count past the file's end, so the step stops there; 0 at the end, as sendfile's. */
    LARGE_INTEGER size;
    if (!GetFileSizeEx(base, &size)) {
        return CEE_ASYNC_NO_SENDFILE;
    }
    if (offset >= (uint64_t)size.QuadPart) {
        return 0;
    }
    if (length > (uint64_t)size.QuadPart - offset) {
        length = (uint64_t)size.QuadPart - offset;
    }
    GUID id = WSAID_TRANSMITFILE;
    LPFN_TRANSMITFILE transmit_file;
    cee_function_from(&transmit_file, sizeof transmit_file, cee_extension_kept(&cee_transmit_file, s, id));
    if (transmit_file == NULL) {
        return CEE_ASYNC_NO_SENDFILE;
    }
    DWORD count = length > 0x7FFFFFFEu ? (DWORD)0x7FFFFFFEu : (DWORD)length; /* TransmitFile's limit for one call */
    /* A handle of the operation's own: on a synchronous handle TransmitFile moves the file pointer, which the File's
       position must not see, and other streams may send the same file at once. */
    HANDLE h = ReOpenFile(base, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0);
    if (h == INVALID_HANDLE_VALUE) {
        return CEE_ASYNC_NO_SENDFILE;
    }
    cee_iocp_begin(o, 6u, s);
    o->u.file = h;
    o->overlapped.Offset = (DWORD)(offset & 0xFFFFFFFFu);
    o->overlapped.OffsetHigh = (DWORD)(offset >> 32);
    BOOL done = transmit_file(s, h, count, 0, &o->overlapped, NULL, 0);
    if (!done && WSAGetLastError() != WSA_IO_PENDING) {
        (void)CloseHandle(h); /* failed at once: no completion will come */
    }
    return cee_iocp_submitted(o, 0, !done);
#elif defined(CEE_COSMOOS)
    (void)o; (void)socket; (void)fd; (void)offset; (void)length;
    return CEE_ASYNC_NO_SENDFILE;
#else
    (void)o; /* io_uring too: the readiness path's sendfile (ADR 0051 §2) */
    return cee_ready_sendfile(socket, fd, offset, length);
#endif
}
#endif /* !CEE_FREESTANDING: channels, the debugger's tasks, operations */

#if !defined(CEE_FREESTANDING)
#if !defined(CEE_COSMOOS)
/* The current task, marked as waiting to be woken, cancellably (as a channel's wait), and its executor: a lookup's
   waiter, which its resolver thread wakes (ADR 0048). */
static void *cee_dns_wait_task(void **executor) {
    cee_open_wake_pipe();
    cee_task *t = cee_exec.current;
    *executor = &cee_exec;
    if (t != NULL && !t->on_wake) {
        t->on_wake = true;
        t->channel_wait = true;
        cee_exec.wake_count += 1u;
    }
    return t;
}
#endif

/* ---- DNS (ADR 0048): lookups on at most CEE_DNS_THREADS detached resolver threads, the rest queued. A lookup's record
   is platform memory, so an abandoned one its thread still holds is not the program's. Its state, its waiter and the
   queue are under one lock: a thread wakes a task only while it is registered, and ceesafe_dns_end unregisters it. */

#if defined(CEE_COSMOOS)
void *ceesafe_dns_start(const uint8_t *host, uint64_t length, uint16_t port) {
    (void)host; (void)length; (void)port;
    return ceesafe_platform_alloc_zeroed(1u); /* a token: every poll is EOPNOTSUPP */
}
int32_t ceesafe_dns_poll(void *lookup) { (void)lookup; return -(int32_t)EOPNOTSUPP; }
uint32_t ceesafe_dns_count(void *lookup) { (void)lookup; return 0u; }
void ceesafe_dns_address(void *lookup, uint32_t index, uint8_t *bytes, uint32_t *family, uint32_t *scope) {
    (void)lookup; (void)index; (void)bytes; *family = 0u; *scope = 0u;
}
void ceesafe_dns_end(void *lookup) { ceesafe_platform_free(lookup); }
#else
#include <stdlib.h> /* getenv (POSIX), strtoul: the test hook */
#if !defined(_WIN32)
#include <netdb.h>
#endif

typedef struct cee_dns {
    struct cee_dns *next; /* the queue */
    uint32_t state;       /* 0 queued, 1 running, 2 done */
    uint32_t abandoned;   /* running, and its task has left: the thread frees it */
    void *task;           /* the registered waiter, or NULL */
    void *executor;
    int32_t error;        /* 0, or a negated errno */
    uint32_t count;
    ceesafe_endpoint *addresses;
    uint16_t port;
    char host[];          /* NUL-terminated */
} cee_dns;

static cee_dns *cee_dns_head;
static cee_dns *cee_dns_tail;
static uint32_t cee_dns_threads; /* running resolver threads */
#if defined(_WIN32)
static SRWLOCK cee_dns_lock_word = SRWLOCK_INIT;
static void cee_dns_lock(void) { AcquireSRWLockExclusive(&cee_dns_lock_word); }
static void cee_dns_unlock(void) { ReleaseSRWLockExclusive(&cee_dns_lock_word); }
#else
static pthread_mutex_t cee_dns_lock_word = PTHREAD_MUTEX_INITIALIZER;
static void cee_dns_lock(void) { (void)pthread_mutex_lock(&cee_dns_lock_word); }
static void cee_dns_unlock(void) { (void)pthread_mutex_unlock(&cee_dns_lock_word); }
#endif

static void cee_dns_free(cee_dns *d) {
    ceesafe_platform_free(d->addresses);
    ceesafe_platform_free(d);
}

/* The test hook CEESAFE_DNS_DELAY_MS: each lookup waits that long first, so a test can cancel one while it runs. */
static void cee_dns_delay(void) {
#if defined(_WIN32)
    char buffer[32];
    DWORD got = GetEnvironmentVariableA("CEESAFE_DNS_DELAY_MS", buffer, (DWORD)sizeof buffer);
    if (got == 0u || got >= sizeof buffer) {
        return;
    }
    const char *text = buffer;
#else
    const char *text = getenv("CEESAFE_DNS_DELAY_MS");
    if (text == NULL) {
        return;
    }
#endif
    unsigned long ms = strtoul(text, NULL, 10);
#if defined(_WIN32)
    Sleep((DWORD)ms);
#else
    struct timespec t = {(time_t)(ms / 1000u), (long)(ms % 1000u) * 1000000L};
    while (nanosleep(&t, &t) != 0 && errno == EINTR) {
    }
#endif
}

/* One address of the resolver's into `out`; false for another family. */
static bool cee_dns_endpoint(const struct sockaddr *a, uint16_t port, ceesafe_endpoint *out) {
    ceesafe_mem_set(out, 0, sizeof *out);
    out->port = port;
    if (a->sa_family == AF_INET) {
        const struct sockaddr_in *v4 = (const struct sockaddr_in *)(const void *)a;
        out->family = 4u;
        ceesafe_mem_copy(out->bytes, &v4->sin_addr, 4u);
        return true;
    }
    if (a->sa_family == AF_INET6) {
        const struct sockaddr_in6 *v6 = (const struct sockaddr_in6 *)(const void *)a;
        out->family = 6u;
        ceesafe_mem_copy(out->bytes, &v6->sin6_addr, 16u);
        out->scope = (uint32_t)v6->sin6_scope_id;
        return true;
    }
    return false;
}

/* Adds `e` unless an equal address is there already. */
static void cee_dns_add(cee_dns *d, const ceesafe_endpoint *e, uint32_t room) {
    for (uint32_t k = 0; k < d->count; k++) {
        const ceesafe_endpoint *x = &d->addresses[k];
        if (x->family == e->family && x->scope == e->scope && memcmp(x->bytes, e->bytes, 16u) == 0) {
            return;
        }
    }
    if (d->count < room) {
        d->addresses[d->count++] = *e;
    }
}

/* The resolver's answer for `d`: its addresses, or a negated errno (ADR 0048 §3.1's table). */
static int32_t cee_dns_resolve(cee_dns *d) {
#if defined(_WIN32)
    if (!ceesafe_winsock_ready()) {
        return -(int32_t)EIO;
    }
    int wide = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, d->host, -1, NULL, 0);
    if (wide <= 0) {
        return -(int32_t)EINVAL;
    }
    wchar_t *name = (wchar_t *)ceesafe_platform_alloc((size_t)wide * sizeof(wchar_t));
    if (name == NULL) {
        return -(int32_t)ENOMEM;
    }
    (void)MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, d->host, -1, name, wide);
    ADDRINFOW hints;
    ceesafe_mem_set(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    ADDRINFOW *list = NULL;
    int r = GetAddrInfoW(name, NULL, &hints, &list);
    ceesafe_platform_free(name);
    if (r != 0) {
        switch (r) {
        case WSAHOST_NOT_FOUND: case WSANO_DATA: return -(int32_t)CEE_ERROR_HOST_NOT_FOUND; /* ADR 0060 */
        case WSATRY_AGAIN: return -(int32_t)ETIMEDOUT;
        case WSA_NOT_ENOUGH_MEMORY: return -(int32_t)ENOMEM;
        case WSAEINVAL: case WSAEAFNOSUPPORT: case WSATYPE_NOT_FOUND: return -(int32_t)EINVAL;
        default: return -(int32_t)EIO;
        }
    }
    uint32_t room = 0;
    for (ADDRINFOW *a = list; a != NULL; a = a->ai_next) room++;
    d->addresses = (ceesafe_endpoint *)ceesafe_platform_alloc((room > 0u ? room : 1u) * sizeof(ceesafe_endpoint));
    if (d->addresses == NULL) {
        FreeAddrInfoW(list);
        return -(int32_t)ENOMEM;
    }
    for (ADDRINFOW *a = list; a != NULL; a = a->ai_next) {
        ceesafe_endpoint e;
        if (a->ai_addr != NULL && cee_dns_endpoint(a->ai_addr, d->port, &e)) cee_dns_add(d, &e, room);
    }
    FreeAddrInfoW(list);
#else
    struct addrinfo hints;
    ceesafe_mem_set(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *list = NULL;
    int r = getaddrinfo(d->host, NULL, &hints, &list);
    if (r != 0) {
        switch (r) {
        case EAI_NONAME:
#if defined(EAI_NODATA) && EAI_NODATA != EAI_NONAME
        case EAI_NODATA:
#endif
#if defined(EAI_ADDRFAMILY)
        case EAI_ADDRFAMILY:
#endif
            return -(int32_t)CEE_ERROR_HOST_NOT_FOUND; /* IoError.HostNotFound (ADR 0060) */
        case EAI_AGAIN: return -(int32_t)ETIMEDOUT;
        case EAI_MEMORY: return -(int32_t)ENOMEM;
        case EAI_FAMILY: case EAI_SERVICE: case EAI_BADFLAGS: return -(int32_t)EINVAL;
#if defined(EAI_SYSTEM)
        case EAI_SYSTEM: return -(int32_t)(errno != 0 ? errno : EIO);
#endif
        default: return -(int32_t)EIO;
        }
    }
    uint32_t room = 0;
    for (struct addrinfo *a = list; a != NULL; a = a->ai_next) room++;
    d->addresses = (ceesafe_endpoint *)ceesafe_platform_alloc((room > 0u ? room : 1u) * sizeof(ceesafe_endpoint));
    if (d->addresses == NULL) {
        freeaddrinfo(list);
        return -(int32_t)ENOMEM;
    }
    for (struct addrinfo *a = list; a != NULL; a = a->ai_next) {
        ceesafe_endpoint e;
        if (a->ai_addr != NULL && cee_dns_endpoint(a->ai_addr, d->port, &e)) cee_dns_add(d, &e, room);
    }
    freeaddrinfo(list);
#endif
    return d->count == 0u ? -(int32_t)CEE_ERROR_HOST_NOT_FOUND : 0;
}

/* A resolver thread: lookups from the queue until it is empty, then it ends. */
#if defined(_WIN32)
static DWORD WINAPI cee_dns_thread(LPVOID unused)
#else
static void *cee_dns_thread(void *unused)
#endif
{
    (void)unused;
    for (;;) {
        cee_dns_lock();
        cee_dns *d = cee_dns_head;
        if (d == NULL) {
            cee_dns_threads -= 1u;
            cee_dns_unlock();
            break;
        }
        cee_dns_head = d->next;
        if (cee_dns_head == NULL) {
            cee_dns_tail = NULL;
        }
        d->next = NULL;
        d->state = 1u;
        cee_dns_unlock();
        cee_dns_delay();
        int32_t error = cee_dns_resolve(d);
        cee_dns_lock();
        if (d->abandoned != 0u) {
            cee_dns_unlock();
            cee_dns_free(d);
            continue;
        }
        d->error = error;
        d->state = 2u;
        if (d->task != NULL) {
            cee_wake_task((cee_executor *)d->executor, (cee_task *)d->task);
            d->task = NULL;
        }
        cee_dns_unlock();
    }
#if defined(_WIN32)
    return 0;
#else
    return NULL;
#endif
}

/* Starts a resolver thread, detached; false if none could start. */
static bool cee_dns_spawn(void) {
#if defined(_WIN32)
    HANDLE h = CreateThread(NULL, 0, cee_dns_thread, NULL, 0, NULL);
    if (h == NULL) {
        return false;
    }
    CloseHandle(h);
    return true;
#else
    pthread_t t;
    if (pthread_create(&t, NULL, cee_dns_thread, NULL) != 0) {
        return false;
    }
    (void)pthread_detach(t);
    return true;
#endif
}

void *ceesafe_dns_start(const uint8_t *host, uint64_t length, uint16_t port) {
    cee_dns *d = (cee_dns *)ceesafe_platform_alloc_zeroed(sizeof(cee_dns) + (size_t)length + 1u);
    if (d == NULL) {
        return NULL;
    }
    ceesafe_mem_copy(d->host, host, (size_t)length);
    d->host[length] = '\0';
    d->port = port;
    cee_dns_lock();
    if (cee_dns_tail != NULL) {
        cee_dns_tail->next = d;
    } else {
        cee_dns_head = d;
    }
    cee_dns_tail = d;
    bool spawn = cee_dns_threads < CEE_DNS_THREADS;
    if (spawn) {
        cee_dns_threads += 1u;
    }
    cee_dns_unlock();
    if (spawn && !cee_dns_spawn()) {
        /* No thread: resolve here, at once (as Async.blocking does), unless another thread already took it. */
        cee_dns_lock();
        cee_dns_threads -= 1u;
        bool mine = d->state == 0u;
        if (mine) {
            cee_dns *prev = NULL;
            for (cee_dns *x = cee_dns_head; x != NULL; prev = x, x = x->next) {
                if (x == d) {
                    if (prev != NULL) prev->next = d->next; else cee_dns_head = d->next;
                    if (cee_dns_tail == d) cee_dns_tail = prev;
                    break;
                }
            }
            d->state = 1u;
        }
        cee_dns_unlock();
        if (mine) {
            d->error = cee_dns_resolve(d);
            d->state = 2u;
        }
    }
    return d;
}

int32_t ceesafe_dns_poll(void *lookup) {
    cee_dns *d = (cee_dns *)lookup;
    cee_dns_lock();
    int32_t r = 0;
    if (d->state == 2u) {
        d->task = NULL;
        r = d->error != 0 ? d->error : 1;
    } else {
        d->task = cee_dns_wait_task(&d->executor);
    }
    cee_dns_unlock();
    return r;
}

uint32_t ceesafe_dns_count(void *lookup) { return ((cee_dns *)lookup)->count; }

void ceesafe_dns_address(void *lookup, uint32_t index, uint8_t *bytes, uint32_t *family, uint32_t *scope) {
    const ceesafe_endpoint *e = &((cee_dns *)lookup)->addresses[index];
    ceesafe_mem_copy(bytes, e->bytes, 16u);
    *family = e->family;
    *scope = e->scope;
}

void ceesafe_dns_end(void *lookup) {
    cee_dns *d = (cee_dns *)lookup;
    cee_dns_lock();
    d->task = NULL;
    bool free_now = true;
    if (d->state == 0u) {
        cee_dns *prev = NULL;
        for (cee_dns *x = cee_dns_head; x != NULL; prev = x, x = x->next) {
            if (x == d) {
                if (prev != NULL) prev->next = d->next; else cee_dns_head = d->next;
                if (cee_dns_tail == d) cee_dns_tail = prev;
                break;
            }
        }
    } else if (d->state == 1u) {
        d->abandoned = 1u; /* its thread frees it */
        free_now = false;
    }
    cee_dns_unlock();
    if (free_now) {
        cee_dns_free(d);
    }
}
#endif
#endif /* !CEE_FREESTANDING: DNS */


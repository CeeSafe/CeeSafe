/* The terminal a program runs in, while keys come as they are typed (ADR 0468; lib/std's RawTerminal, type-system.md
 * §26.35). open keeps the terminal's settings and changes them: no echo, no line editing, no signals from keys, and
 * nothing done to what is written. A thread of the runtime, which exists only while the terminal is open, then sends
 * into the channel lib/std made (a Channel<u32>): each byte that was typed as its value, 0x100 when the terminal was
 * given a size, 0x101 at the end of its input. Unlike a signal's, a value is never dropped: the thread waits for room.
 * close puts the settings back and ends the thread. So does ceesafe_exit_hook, which the hosted runtime calls before
 * the process ends by Process.exit or by a panic.
 *
 * POSIX: termios on descriptor 0. A SIGWINCH handler writes one byte to a pipe, which the thread waits on together
 * with descriptor 0 (the handler does nothing else: async-signal-safe, as the signal subscription's, ADR 0125).
 * Windows: the console's modes. Keys arrive as the escape sequences a Unix terminal sends
 * (ENABLE_VIRTUAL_TERMINAL_INPUT) and a new size as a record among them (ENABLE_WINDOW_INPUT); the thread waits on
 * the console's input and on an event of its own, and turns the records' UTF-16 into UTF-8.
 * CosmoOS: -EOPNOTSUPP (Unsupported).
 *
 * The file's second part is the other end of a terminal that a child was started in (ADR 0470; lib/std's
 * ChildTerminal, type-system.md §26.36), with a comment of its own. */

#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "ceesafe/rt.h"

#define CEE_TERMINAL_RESIZED 0x100u
#define CEE_TERMINAL_CLOSED 0x101u

#if defined(CEE_COSMOOS)

int64_t ceesafe_terminal_open(void *channel) {
    (void)channel;
    return -(int64_t)EOPNOTSUPP;
}

void ceesafe_terminal_close(void *channel) { (void)channel; }

void ceesafe_terminal_resize_taken(void) {}

#else

#ifdef _WIN32
#include <windows.h>
#else
#include <poll.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#endif

static uint32_t cee_terminal_lock;    /* held by open and close, for a few steps each */
static void *cee_terminal_channel;    /* the open terminal's channel, with the runtime's count of it; else NULL */
static cee_thread *cee_terminal_thread;
static uint32_t cee_terminal_stop;    /* 1: the thread is to end */
static uint32_t cee_terminal_resized; /* 1: a 0x100 is in the channel that lib/std has not taken */
static uint32_t cee_terminal_changed; /* 1: the settings are not the terminal's own, and cee_terminal_before is theirs */

/* The compare-exchange gives the value before: 0 when this thread took the lock. */
static void cee_terminal_enter(void) {
    while (ceesafe_atomic_cas_u32(&cee_terminal_lock, 0u, 1u) != 0u) {
    }
}

static void cee_terminal_leave(void) { ceesafe_atomic_store_u32(&cee_terminal_lock, 0u); }

/* Sends one value, waiting for room. False once the channel is closed, which is how close ends a thread that waits
   here. */
static bool cee_terminal_send(void *channel, uint32_t value) {
    for (;;) {
        uint32_t status = 0;
        uint64_t epoch = 0;
        uint32_t *slot = (uint32_t *)ceesafe_chan_begin_send(channel, &status, &epoch);
        if (status == 0u) {
            *slot = value;
            ceesafe_chan_end_send(channel);
            return true;
        }
        if (status == 2u) return false;
        ceesafe_chan_wait(channel, epoch);
    }
}

/* One word of a new size for all the changes lib/std has not taken yet. */
static bool cee_terminal_send_resized(void *channel) {
    if (ceesafe_atomic_swap_u32(&cee_terminal_resized, 1u) != 0u) return true;
    return cee_terminal_send(channel, CEE_TERMINAL_RESIZED);
}

void ceesafe_terminal_resize_taken(void) { ceesafe_atomic_store_u32(&cee_terminal_resized, 0u); }

#ifdef _WIN32

static DWORD cee_terminal_before[2]; /* the input's mode, the output's */
static bool cee_terminal_output;     /* standard output is a console, and its mode was changed */
static HANDLE cee_terminal_event;    /* set by close: the thread ends */

/* Puts the console's modes back. Only SetConsoleMode: it may run on the way out of the process. */
static void cee_terminal_restore(void) {
    if (ceesafe_atomic_swap_u32(&cee_terminal_changed, 0u) == 0u) return;
    (void)SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), cee_terminal_before[0]);
    if (cee_terminal_output) (void)SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), cee_terminal_before[1]);
}

/* One UTF-16 unit of what was typed, as UTF-8 into the channel. `*high` keeps the first half of a pair until its
   second comes; a half without its other half is dropped. */
static bool cee_terminal_send_unit(void *channel, uint32_t unit, uint32_t *high) {
    uint32_t c = unit;
    if ((unit & 0xFC00u) == 0xD800u) {
        *high = unit;
        return true;
    }
    if ((unit & 0xFC00u) == 0xDC00u) {
        if (*high == 0u) return true;
        c = 0x10000u + ((*high & 0x3FFu) << 10) + (unit & 0x3FFu);
    }
    *high = 0u;
    if (c < 0x80u) return cee_terminal_send(channel, c);
    if (c < 0x800u) {
        return cee_terminal_send(channel, 0xC0u | (c >> 6)) && cee_terminal_send(channel, 0x80u | (c & 0x3Fu));
    }
    if (c < 0x10000u) {
        return cee_terminal_send(channel, 0xE0u | (c >> 12)) && cee_terminal_send(channel, 0x80u | ((c >> 6) & 0x3Fu)) &&
               cee_terminal_send(channel, 0x80u | (c & 0x3Fu));
    }
    return cee_terminal_send(channel, 0xF0u | (c >> 18)) && cee_terminal_send(channel, 0x80u | ((c >> 12) & 0x3Fu)) &&
           cee_terminal_send(channel, 0x80u | ((c >> 6) & 0x3Fu)) && cee_terminal_send(channel, 0x80u | (c & 0x3Fu));
}

static void *cee_terminal_watch(void *arg) {
    void *channel = arg;
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE waits[2] = {cee_terminal_event, input};
    uint32_t high = 0;
    bool open = true;
    for (;;) {
        /* Once the console is gone only the event is waited for. */
        DWORD woke = WaitForMultipleObjects(open ? 2u : 1u, waits, FALSE, INFINITE);
        if (woke == WAIT_OBJECT_0 || ceesafe_atomic_load_u32(&cee_terminal_stop) != 0u) break;
        INPUT_RECORD records[64];
        DWORD count = 0;
        if (woke != WAIT_OBJECT_0 + 1u || !ReadConsoleInputW(input, records, 64, &count)) {
            open = false;
            if (!cee_terminal_send(channel, CEE_TERMINAL_CLOSED)) break;
            continue;
        }
        bool sent = true;
        for (DWORD i = 0; i < count && sent; i++) {
            if (records[i].EventType == WINDOW_BUFFER_SIZE_EVENT) {
                sent = cee_terminal_send_resized(channel);
            } else if (records[i].EventType == KEY_EVENT) {
                const KEY_EVENT_RECORD *key = &records[i].Event.KeyEvent;
                uint32_t unit = (uint32_t)(uint16_t)key->uChar.UnicodeChar;
                /* A character comes with a key's press; one typed by its number with Alt held, with Alt's release. */
                if (!key->bKeyDown && (unit == 0u || key->wVirtualKeyCode != VK_MENU)) continue;
                /* A record without a character is a key that has none (Shift alone, a lock key), but for the
                   character NUL, which Ctrl+Space and Ctrl+2 (Ctrl+@) type: a terminal sends the byte 0 for them. */
                if (unit == 0u &&
                    !((key->dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0u &&
                      (key->wVirtualKeyCode == VK_SPACE || key->wVirtualKeyCode == 0x32))) {
                    continue;
                }
                for (WORD n = 0; n < (key->wRepeatCount == 0 ? 1 : key->wRepeatCount) && sent; n++) {
                    sent = unit == 0u ? cee_terminal_send(channel, 0u) : cee_terminal_send_unit(channel, unit, &high);
                }
            }
        }
        if (!sent) break; /* the channel was closed: close is waiting for this thread */
    }
    return NULL;
}

int64_t ceesafe_terminal_open(void *channel) {
    cee_terminal_enter();
    if (cee_terminal_channel != NULL) {
        cee_terminal_leave();
        return -(int64_t)EEXIST;
    }
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (input == NULL || input == INVALID_HANDLE_VALUE || !GetConsoleMode(input, &cee_terminal_before[0])) {
        cee_terminal_leave();
        return -(int64_t)EOPNOTSUPP; /* standard input is no console */
    }
    if (cee_terminal_event == NULL) {
        cee_terminal_event = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (cee_terminal_event == NULL) {
            cee_terminal_leave();
            return -(int64_t)ENOMEM;
        }
    }
    (void)ResetEvent(cee_terminal_event);
    cee_terminal_output = output != NULL && output != INVALID_HANDLE_VALUE && GetConsoleMode(output, &mode);
    cee_terminal_before[1] = mode;
    /* What is written keeps its meaning (ENABLE_PROCESSED_OUTPUT), heeds escape sequences
       (ENABLE_VIRTUAL_TERMINAL_PROCESSING) and a line feed does not return the carriage
       (DISABLE_NEWLINE_AUTO_RETURN). */
    if (cee_terminal_output && !SetConsoleMode(output, mode | 0x0001u | 0x0004u | 0x0008u)) {
        cee_terminal_leave();
        return -(int64_t)EOPNOTSUPP; /* a console older than these modes */
    }
    /* ENABLE_VIRTUAL_TERMINAL_INPUT and ENABLE_WINDOW_INPUT, and nothing else: no line, no echo, Ctrl+C a byte. */
    if (!SetConsoleMode(input, 0x0200u | 0x0008u)) {
        if (cee_terminal_output) (void)SetConsoleMode(output, mode);
        cee_terminal_leave();
        return -(int64_t)EOPNOTSUPP;
    }
    ceesafe_atomic_store_u32(&cee_terminal_changed, 1u);
    ceesafe_atomic_store_u32(&cee_terminal_stop, 0u);
    ceesafe_atomic_store_u32(&cee_terminal_resized, 0u);
    cee_terminal_thread = ceesafe_thread_start(cee_terminal_watch, channel);
    if (cee_terminal_thread == NULL) {
        cee_terminal_restore();
        cee_terminal_leave();
        return -(int64_t)ENOMEM;
    }
    ceesafe_chan_retain(channel);
    cee_terminal_channel = channel;
    ceesafe_atomic_store_u64(&ceesafe_exit_hook, (uint64_t)(uintptr_t)cee_terminal_restore);
    cee_terminal_leave();
    return 0;
}

void ceesafe_terminal_close(void *channel) {
    cee_terminal_enter();
    if (cee_terminal_channel != channel || channel == NULL) {
        cee_terminal_leave();
        return;
    }
    ceesafe_atomic_store_u64(&ceesafe_exit_hook, 0u);
    cee_terminal_restore();
    ceesafe_atomic_store_u32(&cee_terminal_stop, 1u);
    ceesafe_chan_close(channel); /* a thread that waits for room in the channel ends */
    (void)SetEvent(cee_terminal_event);
    ceesafe_thread_join(cee_terminal_thread);
    cee_terminal_thread = NULL;
    cee_terminal_channel = NULL;
    if (ceesafe_chan_release(channel)) ceesafe_chan_free(channel);
    cee_terminal_leave();
}

#else /* POSIX */

static struct termios cee_terminal_before;
static struct sigaction cee_terminal_action_before;
static int cee_terminal_pipe[2] = {-1, -1}; /* made by the first open and never closed, as the signal subscription's */

/* Puts the terminal's settings back. Only tcsetattr, which is async-signal-safe: it may run on the way out of the
   process. */
static void cee_terminal_restore(void) {
    if (ceesafe_atomic_swap_u32(&cee_terminal_changed, 0u) == 0u) return;
    while (tcsetattr(0, TCSADRAIN, &cee_terminal_before) < 0 && errno == EINTR) {
    }
}

/* Async-signal-safe: write(2), with errno kept. A full pipe has woken the thread already. */
static void cee_terminal_handler(int number) {
    int saved = errno;
    uint8_t byte = 0;
    (void)number;
    if (write(cee_terminal_pipe[1], &byte, 1) < 0) {
    }
    errno = saved;
}

/* Empties the pipe; whether it held anything. */
static bool cee_terminal_drain(void) {
    uint8_t bytes[64];
    bool any = false;
    while (read(cee_terminal_pipe[0], bytes, sizeof bytes) > 0) any = true;
    return any;
}

static void *cee_terminal_watch(void *arg) {
    void *channel = arg;
    bool open = true;
    for (;;) {
        /* Once the terminal is gone only the pipe is waited for. */
        struct pollfd waits[2] = {{cee_terminal_pipe[0], POLLIN, 0}, {0, POLLIN, 0}};
        if (poll(waits, open ? 2u : 1u, -1) < 0) {
            if (errno == EINTR) continue;
            break;
        }
        bool resized = cee_terminal_drain();
        if (ceesafe_atomic_load_u32(&cee_terminal_stop) != 0u) break;
        if (resized && !cee_terminal_send_resized(channel)) break;
        if (!open || waits[1].revents == 0) continue;
        uint8_t bytes[1024];
        ssize_t count = read(0, bytes, sizeof bytes);
        if (count < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (count <= 0) {
            /* The end of the input, or the terminal is gone (EIO). */
            open = false;
            if (!cee_terminal_send(channel, CEE_TERMINAL_CLOSED)) break;
            continue;
        }
        bool sent = true;
        for (ssize_t i = 0; i < count && sent; i++) sent = cee_terminal_send(channel, bytes[i]);
        if (!sent) break; /* the channel was closed: close is waiting for this thread */
    }
    return NULL;
}

int64_t ceesafe_terminal_open(void *channel) {
    cee_terminal_enter();
    if (cee_terminal_channel != NULL) {
        cee_terminal_leave();
        return -(int64_t)EEXIST;
    }
    if (!isatty(0) || tcgetattr(0, &cee_terminal_before) < 0) {
        cee_terminal_leave();
        return -(int64_t)EOPNOTSUPP; /* standard input is no terminal */
    }
    if (cee_terminal_pipe[0] < 0) {
        int made[2];
        if (pipe(made) < 0) {
            int64_t failed = -(int64_t)errno;
            cee_terminal_leave();
            return failed;
        }
        (void)fcntl(made[0], F_SETFD, FD_CLOEXEC);
        (void)fcntl(made[1], F_SETFD, FD_CLOEXEC);
        if (fcntl(made[0], F_SETFL, O_NONBLOCK) < 0 || fcntl(made[1], F_SETFL, O_NONBLOCK) < 0) {
            int64_t failed = -(int64_t)errno;
            (void)close(made[0]);
            (void)close(made[1]);
            cee_terminal_leave();
            return failed;
        }
        cee_terminal_pipe[0] = made[0];
        cee_terminal_pipe[1] = made[1];
    }
    (void)cee_terminal_drain(); /* what an earlier terminal's last handler may have left */
    /* What cfmakeraw does, which not every C library has: no echo, no line, no signals from keys, no flow control,
       eight bits, nothing done to what is written, and a read that gives each byte as it comes. */
    struct termios raw = cee_terminal_before;
    raw.c_iflag &= (tcflag_t) ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
    raw.c_oflag &= (tcflag_t)~OPOST;
    raw.c_lflag &= (tcflag_t) ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    raw.c_cflag &= (tcflag_t) ~(CSIZE | PARENB);
    raw.c_cflag |= CS8;
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(0, TCSADRAIN, &raw) < 0) {
        int64_t failed = -(int64_t)errno;
        cee_terminal_leave();
        return failed;
    }
    ceesafe_atomic_store_u32(&cee_terminal_changed, 1u);
    ceesafe_atomic_store_u32(&cee_terminal_stop, 0u);
    ceesafe_atomic_store_u32(&cee_terminal_resized, 0u);
    cee_terminal_thread = ceesafe_thread_start(cee_terminal_watch, channel);
    if (cee_terminal_thread == NULL) {
        cee_terminal_restore();
        cee_terminal_leave();
        return -(int64_t)ENOMEM; /* no memory for the thread, or no thread to be had */
    }
    ceesafe_chan_retain(channel);
    cee_terminal_channel = channel;
    ceesafe_atomic_store_u64(&ceesafe_exit_hook, (uint64_t)(uintptr_t)cee_terminal_restore);
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = cee_terminal_handler;
    action.sa_flags = SA_RESTART;
    (void)sigemptyset(&action.sa_mask);
    (void)sigaction(SIGWINCH, &action, &cee_terminal_action_before);
    cee_terminal_leave();
    return 0;
}

void ceesafe_terminal_close(void *channel) {
    cee_terminal_enter();
    if (cee_terminal_channel != channel || channel == NULL) {
        cee_terminal_leave();
        return; /* not the open terminal's channel: nothing to put back */
    }
    (void)sigaction(SIGWINCH, &cee_terminal_action_before, NULL);
    ceesafe_atomic_store_u64(&ceesafe_exit_hook, 0u);
    cee_terminal_restore();
    ceesafe_atomic_store_u32(&cee_terminal_stop, 1u);
    ceesafe_chan_close(channel); /* a thread that waits for room in the channel ends */
    uint8_t byte = 0;
    if (write(cee_terminal_pipe[1], &byte, 1) < 0) {
        /* a full pipe wakes the thread too */
    }
    ceesafe_thread_join(cee_terminal_thread);
    cee_terminal_thread = NULL;
    cee_terminal_channel = NULL;
    if (ceesafe_chan_release(channel)) ceesafe_chan_free(channel);
    cee_terminal_leave();
}

#endif /* POSIX */

#endif /* !CEE_COSMOOS */

/* ---- A child in a terminal of its own (ADR 0470; lib/std's ChildTerminal, type-system.md §26.36; ceesafe/rt.h) ----
 * ceesafe_host_terminal_start (ceesafe_rt_io.c) made the terminal and started the child; this is the terminal's other
 * end. A thread for each terminal reads what the child prints and sends it into the channel lib/std made (a
 * Channel<u64>): one to seven bytes to a word, their count in the top byte, and CEE_PTY_ENDED when the terminal has
 * ended. It waits for room, so nothing is dropped, and a program that does not read holds the child's output back,
 * as a full pipe does.
 *
 * Notices (ChildTerminal.notify): `told` is 1 from the notice that words were sent until lib/std finds the channel
 * empty (ceesafe_terminal_child_idle), so a terminal that prints much sends one notice, not one for each read. lib/std
 * clears it and then looks at the channel once more: words sent before the clearing are seen by that look, and words
 * sent after it are told of.
 *
 * POSIX: the pseudo-terminal's master. The thread waits on it and on a pipe of its own, which close and notify write
 * to. The end is a read of 0 bytes, or EIO on Linux: every process that had the terminal has closed it.
 * Windows: a pseudo console, whose output is a pipe that ends only when the console is closed. So a wait on the child
 * closes the console when the child has ended: there the terminal ends with its program. */

#define CEE_PTY_ENDED ((uint64_t)0xFFu << 56)

#if defined(CEE_COSMOOS)

int64_t ceesafe_terminal_child_open(const uint64_t *ends, void *channel, uint64_t *terminal) {
    (void)ends; (void)channel; (void)terminal;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_terminal_child_write(uint64_t terminal, uint8_t const *bytes, uint64_t length) {
    (void)terminal; (void)bytes; (void)length;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_terminal_child_resize(uint64_t terminal, uint32_t columns, uint32_t rows) {
    (void)terminal; (void)columns; (void)rows;
    return -(int64_t)EOPNOTSUPP;
}
int64_t ceesafe_terminal_child_signal(uint64_t terminal, uint64_t child, uint32_t kill_it) {
    (void)terminal; (void)child; (void)kill_it;
    return -(int64_t)EOPNOTSUPP;
}
void ceesafe_terminal_child_notify(uint64_t terminal, void *notices, uint64_t tag) { (void)terminal; (void)notices; (void)tag; }
void ceesafe_terminal_child_idle(uint64_t terminal) { (void)terminal; }
void ceesafe_terminal_child_close(uint64_t terminal, uint64_t child) { (void)terminal; (void)child; }

#else

typedef struct cee_pty {
    void *channel;      /* lib/std's, with the runtime's count of it */
    cee_thread *thread;
    uint32_t stop;      /* 1: close is waiting for the thread */
    uint32_t told;      /* 1: a notice is out that lib/std has not answered by finding the channel empty */
    uint32_t owed;      /* 1: notify could not send its notice at once, and the thread sends it */
    uint32_t lock;      /* held for a few loads and stores of the three below, and of `console` */
    void *notices;      /* the channel notices go to, with the runtime's count of it; NULL if none */
    uint64_t tag;
#ifdef _WIN32
    void *console;      /* the pseudo console; NULL once it was closed */
    HANDLE typed;       /* what is written here is typed */
    HANDLE shown;       /* what the console shows is read here */
    HANDLE watched;     /* the child's process, for `waiter` */
    HANDLE waiter;      /* the registered wait that closes the console when the child has ended */
    HANDLE hang;        /* an event: set by hangUp and kill */
    HANDLE hanger;      /* the registered wait on it that closes the console */
    HANDLE wake;        /* an event: set by notify when it owes a notice */
    HANDLE teller;      /* the registered wait on it that sends the notice */
#else
    int master;
    int wake[2];        /* a pipe: written by close and notify */
#endif
} cee_pty;

static void cee_pty_enter(cee_pty *p) {
    while (ceesafe_atomic_cas_u32(&p->lock, 0u, 1u) != 0u) {
    }
}

static void cee_pty_leave(cee_pty *p) { ceesafe_atomic_store_u32(&p->lock, 0u); }

/* Sends one word into the terminal's channel, waiting for room. False once the channel is closed, which is how close
   ends a thread that waits here. */
static bool cee_pty_send(cee_pty *p, uint64_t word) {
    for (;;) {
        uint32_t status = 0;
        uint64_t epoch = 0;
        uint64_t *slot = (uint64_t *)ceesafe_chan_begin_send(p->channel, &status, &epoch);
        if (status == 0u) {
            *slot = word;
            ceesafe_chan_end_send(p->channel);
            return true;
        }
        if (status == 2u) return false;
        ceesafe_chan_wait(p->channel, epoch);
    }
}

/* Sends `count` bytes as words. False once the channel is closed. */
static bool cee_pty_send_bytes(cee_pty *p, const uint8_t *bytes, size_t count) {
    size_t at = 0;
    while (at < count) {
        size_t n = count - at < 7u ? count - at : 7u;
        uint64_t word = (uint64_t)n << 56;
        for (size_t i = 0; i < n; i++) word |= (uint64_t)bytes[at + i] << (8u * i);
        if (!cee_pty_send(p, word)) return false;
        at += n;
    }
    return true;
}

/* The channel notices go to, with a count of it for the caller to give back; NULL if there is none. */
static void *cee_pty_notices(cee_pty *p, uint64_t *tag) {
    cee_pty_enter(p);
    void *notices = p->notices;
    *tag = p->tag;
    if (notices != NULL) ceesafe_chan_retain(notices);
    cee_pty_leave(p);
    return notices;
}

/* Sends the terminal's tag to its notices, if it has any. With `wait` it waits for room, looking every 50 ms whether
   close wants the thread (it cannot close a channel that is the program's). False if the notice was not sent for
   want of room (without `wait`) or because the terminal is being closed; true also when there is nobody to tell, or
   the program has closed the channel. */
static bool cee_pty_tell(cee_pty *p, bool wait) {
    uint64_t tag = 0;
    void *notices = cee_pty_notices(p, &tag);
    if (notices == NULL) return true;
    bool sent = true;
    for (;;) {
        uint32_t status = 0;
        uint64_t epoch = 0;
        uint64_t *slot = (uint64_t *)ceesafe_chan_begin_send(notices, &status, &epoch);
        if (status == 0u) {
            *slot = tag;
            ceesafe_chan_end_send(notices);
            break;
        }
        if (status == 2u) break;
        if (!wait || ceesafe_atomic_load_u32(&p->stop) != 0u) {
            sent = false;
            break;
        }
        ceesafe_chan_wait_until(notices, epoch, ceesafe_async_now() + 50u);
    }
    if (ceesafe_chan_release(notices)) ceesafe_chan_free(notices);
    return sent;
}

/* What the thread does after it sent words: a notice, unless one is out. False if the terminal is being closed. */
static bool cee_pty_sent(cee_pty *p) {
    if (ceesafe_atomic_swap_u32(&p->told, 1u) != 0u) return true;
    return cee_pty_tell(p, true);
}

static void cee_pty_wake(cee_pty *p);

void ceesafe_terminal_child_idle(uint64_t terminal) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    if (p != NULL) ceesafe_atomic_store_u32(&p->told, 0u);
}

void ceesafe_terminal_child_notify(uint64_t terminal, void *notices, uint64_t tag) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    if (p == NULL || notices == NULL) return;
    ceesafe_chan_retain(notices);
    cee_pty_enter(p);
    void *before = p->notices;
    p->notices = notices;
    p->tag = tag;
    cee_pty_leave(p);
    if (before != NULL && ceesafe_chan_release(before)) ceesafe_chan_free(before);
    /* The first notice now, from this thread: what the terminal had to read before anybody was to be told. */
    ceesafe_atomic_store_u32(&p->told, 1u);
    if (!cee_pty_tell(p, false)) {
        ceesafe_atomic_store_u32(&p->owed, 1u);
        cee_pty_wake(p);
    }
}

#ifdef _WIN32

typedef void(WINAPI *cee_pty_console_close)(void *);
typedef HRESULT(WINAPI *cee_pty_console_resize)(void *, COORD);

static FARPROC cee_pty_call(const char *name) {
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    return kernel != NULL ? GetProcAddress(kernel, name) : NULL;
}

/* Closes the console, once: what is attached to it is told to end, and the pipe the thread reads ends when the
   console has written what it had. Before Windows 11 24H2 ClosePseudoConsole returns only when that was read. The
   thread reads it, but it may be waiting for room in the channel, and only the terminal's owner makes room there.
   So the owner does not call this while the terminal is open: hangUp and kill set `hang`, and the system's pool
   closes the console (cee_pty_ended). close calls it, after it closed the channel: the thread then drops what it
   reads. */
static void cee_pty_hang_up(cee_pty *p) {
    cee_pty_enter(p);
    void *console = p->console;
    p->console = NULL;
    cee_pty_leave(p);
    if (console == NULL) return;
    cee_pty_console_close closer = (cee_pty_console_close)(void *)cee_pty_call("ClosePseudoConsole");
    if (closer != NULL) closer(console);
}

/* The child has ended, or hangUp or kill asked: the terminal ends. Run by a thread of the system's pool. */
static VOID CALLBACK cee_pty_ended(PVOID arg, BOOLEAN timed_out) {
    (void)timed_out;
    cee_pty_hang_up((cee_pty *)arg);
}

/* A notice that notify could not send for want of room is sent here, waiting for room. Run by a thread of the
   system's pool: the terminal's thread is in ReadFile, which hears of nothing but the console. */
static VOID CALLBACK cee_pty_owed(PVOID arg, BOOLEAN timed_out) {
    cee_pty *p = (cee_pty *)arg;
    (void)timed_out;
    if (ceesafe_atomic_swap_u32(&p->owed, 0u) != 0u) (void)cee_pty_tell(p, true);
}

static void cee_pty_wake(cee_pty *p) { (void)SetEvent(p->wake); }

static void *cee_pty_watch(void *arg) {
    cee_pty *p = (cee_pty *)arg;
    bool kept = true; /* false once the channel is closed: what is read from then on is dropped */
    for (;;) {
        uint8_t bytes[4096];
        DWORD count = 0;
        if (!ReadFile(p->shown, bytes, (DWORD)sizeof bytes, &count, NULL)) break; /* the console is closed */
        if (count == 0u) continue;
        if (kept) kept = cee_pty_send_bytes(p, bytes, (size_t)count) && cee_pty_sent(p);
    }
    if (kept && cee_pty_send(p, CEE_PTY_ENDED)) (void)cee_pty_tell(p, true);
    return NULL;
}

int64_t ceesafe_terminal_child_open(const uint64_t *ends, void *channel, uint64_t *terminal) {
    void *console = (void *)(uintptr_t)ends[0];
    HANDLE typed = (HANDLE)(uintptr_t)ends[1];
    HANDLE shown = (HANDLE)(uintptr_t)ends[2];
    HANDLE watched = (HANDLE)(uintptr_t)ends[3];
    int64_t failed = 0;
    cee_pty *p = (cee_pty *)ceesafe_alloc(sizeof(cee_pty), CEE_ALLOC_SYSTEM);
    if (p == NULL) {
        failed = -(int64_t)ENOMEM;
    } else {
        memset(p, 0, sizeof *p);
        p->channel = channel;
        p->console = console;
        p->typed = typed;
        p->shown = shown;
        p->watched = watched;
        p->wake = CreateEventW(NULL, FALSE, FALSE, NULL);
        p->hang = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (p->wake == NULL || p->hang == NULL) failed = -(int64_t)ENOMEM;
    }
    /* Both before the thread: neither needs it, and without either the terminal is not opened. */
    if (failed == 0 && !RegisterWaitForSingleObject(&p->teller, p->wake, cee_pty_owed, p, INFINITE,
                                                    WT_EXECUTELONGFUNCTION)) {
        p->teller = NULL;
        failed = -(int64_t)ENOMEM;
    }
    if (failed == 0 && !RegisterWaitForSingleObject(&p->hanger, p->hang, cee_pty_ended, p, INFINITE,
                                                    WT_EXECUTEONLYONCE | WT_EXECUTELONGFUNCTION)) {
        p->hanger = NULL;
        failed = -(int64_t)ENOMEM;
    }
    if (failed == 0) {
        ceesafe_chan_retain(channel);
        p->thread = ceesafe_thread_start(cee_pty_watch, p);
        if (p->thread == NULL) {
            (void)ceesafe_chan_release(channel); /* lib/std's count remains */
            failed = -(int64_t)ENOMEM;
        }
    }
    if (failed != 0) {
        /* Nothing has set either event, so neither wait is running. */
        if (p != NULL && p->teller != NULL) (void)UnregisterWaitEx(p->teller, INVALID_HANDLE_VALUE);
        if (p != NULL && p->hanger != NULL) (void)UnregisterWaitEx(p->hanger, INVALID_HANDLE_VALUE);
        /* This process's ends first: a console that nobody reads from could not be closed. */
        (void)CloseHandle(typed);
        (void)CloseHandle(shown);
        (void)CloseHandle(watched);
        cee_pty_console_close closer = (cee_pty_console_close)(void *)cee_pty_call("ClosePseudoConsole");
        if (closer != NULL) closer(console);
        if (p != NULL) {
            if (p->wake != NULL) (void)CloseHandle(p->wake);
            if (p->hang != NULL) (void)CloseHandle(p->hang);
            ceesafe_free(p, CEE_ALLOC_SYSTEM);
        }
        return failed;
    }
    /* Without the wait the terminal would end only when it is closed; a program still learns of the child's end by
       ChildTerminal.exited. */
    if (!RegisterWaitForSingleObject(&p->waiter, watched, cee_pty_ended, p, INFINITE,
                                     WT_EXECUTEONLYONCE | WT_EXECUTELONGFUNCTION)) {
        p->waiter = NULL;
    }
    *terminal = (uint64_t)(uintptr_t)p;
    return 0;
}

int64_t ceesafe_terminal_child_write(uint64_t terminal, uint8_t const *bytes, uint64_t length) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    DWORD put = 0;
    DWORD asked = length > 0x40000000u ? 0x40000000u : (DWORD)length;
    if (!WriteFile(p->typed, bytes, asked, &put, NULL)) {
        DWORD failure = GetLastError();
        return failure == ERROR_BROKEN_PIPE || failure == ERROR_NO_DATA ? -(int64_t)EPIPE : -(int64_t)EIO;
    }
    return (int64_t)put;
}

int64_t ceesafe_terminal_child_resize(uint64_t terminal, uint32_t columns, uint32_t rows) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    cee_pty_console_resize resize = (cee_pty_console_resize)(void *)cee_pty_call("ResizePseudoConsole");
    if (resize == NULL) return -(int64_t)EOPNOTSUPP;
    COORD size;
    size.X = (SHORT)(columns < 1u ? 1u : columns > 32767u ? 32767u : columns);
    size.Y = (SHORT)(rows < 1u ? 1u : rows > 32767u ? 32767u : rows);
    /* Under the lock: the console is not closed while it is given a size. */
    cee_pty_enter(p);
    int64_t result = p->console == NULL ? -(int64_t)EIO : FAILED(resize(p->console, size)) ? -(int64_t)EINVAL : 0;
    cee_pty_leave(p);
    return result;
}

int64_t ceesafe_terminal_child_signal(uint64_t terminal, uint64_t child, uint32_t kill_it) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    if (kill_it != 0u && child != 0u) (void)TerminateProcess((HANDLE)(uintptr_t)child, 1u);
    (void)SetEvent(p->hang); /* the pool closes the console, not this thread: see cee_pty_hang_up */
    return 0;
}

void ceesafe_terminal_child_close(uint64_t terminal, uint64_t child) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    (void)child;
    if (p == NULL) return;
    ceesafe_atomic_store_u32(&p->stop, 1u);
    ceesafe_chan_close(p->channel); /* a thread that waits for room in the channel goes on, dropping what it reads */
    /* Each waits for a running one: one that closes the console returns since the thread reads again, and one that
       waits for room in the notices sees `stop` within 50 ms. */
    if (p->waiter != NULL) (void)UnregisterWaitEx(p->waiter, INVALID_HANDLE_VALUE);
    (void)UnregisterWaitEx(p->hanger, INVALID_HANDLE_VALUE);
    (void)UnregisterWaitEx(p->teller, INVALID_HANDLE_VALUE);
    cee_pty_hang_up(p);
    ceesafe_thread_join(p->thread);
    (void)CloseHandle(p->typed);
    (void)CloseHandle(p->shown);
    (void)CloseHandle(p->watched);
    (void)CloseHandle(p->wake);
    (void)CloseHandle(p->hang);
    if (p->notices != NULL && ceesafe_chan_release(p->notices)) ceesafe_chan_free(p->notices);
    if (ceesafe_chan_release(p->channel)) ceesafe_chan_free(p->channel);
    ceesafe_free(p, CEE_ALLOC_SYSTEM);
}

#else /* POSIX */

#include <sys/ioctl.h>

static void cee_pty_wake(cee_pty *p) {
    uint8_t byte = 0;
    if (write(p->wake[1], &byte, 1) < 0) {
        /* a full pipe wakes the thread too */
    }
}

static void *cee_pty_watch(void *arg) {
    cee_pty *p = (cee_pty *)arg;
    bool open = true;
    for (;;) {
        /* Once the terminal has ended only the pipe is waited for. */
        struct pollfd waits[2] = {{p->wake[0], POLLIN, 0}, {p->master, POLLIN, 0}};
        if (poll(waits, open ? 2u : 1u, -1) < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (waits[0].revents != 0) {
            uint8_t drained[64];
            while (read(p->wake[0], drained, sizeof drained) > 0) {
            }
        }
        if (ceesafe_atomic_load_u32(&p->stop) != 0u) break;
        if (ceesafe_atomic_swap_u32(&p->owed, 0u) != 0u && !cee_pty_tell(p, true)) break;
        if (!open || waits[1].revents == 0) continue;
        uint8_t bytes[4096];
        ssize_t count = read(p->master, bytes, sizeof bytes);
        if (count < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (count <= 0) {
            /* Every process that had the terminal has closed it: 0 bytes, or EIO on Linux. */
            open = false;
            if (!cee_pty_send(p, CEE_PTY_ENDED) || !cee_pty_tell(p, true)) break;
            continue;
        }
        if (!cee_pty_send_bytes(p, bytes, (size_t)count) || !cee_pty_sent(p)) break;
    }
    return NULL;
}

int64_t ceesafe_terminal_child_open(const uint64_t *ends, void *channel, uint64_t *terminal) {
    int master = (int)ends[0];
    int64_t failed = 0;
    cee_pty *p = (cee_pty *)ceesafe_alloc(sizeof(cee_pty), CEE_ALLOC_SYSTEM);
    if (p == NULL) {
        failed = -(int64_t)ENOMEM;
    } else {
        memset(p, 0, sizeof *p);
        p->channel = channel;
        p->master = master;
        p->wake[0] = -1;
        p->wake[1] = -1;
        if (pipe(p->wake) < 0) {
            failed = -(int64_t)errno;
        } else {
            (void)fcntl(p->wake[0], F_SETFD, FD_CLOEXEC);
            (void)fcntl(p->wake[1], F_SETFD, FD_CLOEXEC);
            if (fcntl(p->wake[0], F_SETFL, O_NONBLOCK) < 0 || fcntl(p->wake[1], F_SETFL, O_NONBLOCK) < 0) {
                failed = -(int64_t)errno;
            }
        }
    }
    if (failed == 0) {
        ceesafe_chan_retain(channel);
        p->thread = ceesafe_thread_start(cee_pty_watch, p);
        if (p->thread == NULL) {
            (void)ceesafe_chan_release(channel); /* lib/std's count remains */
            failed = -(int64_t)ENOMEM; /* no memory for the thread, or no thread to be had */
        }
    }
    if (failed != 0) {
        (void)close(master); /* the child's terminal is gone: it is hung up */
        if (p != NULL) {
            if (p->wake[0] >= 0) (void)close(p->wake[0]);
            if (p->wake[1] >= 0) (void)close(p->wake[1]);
            ceesafe_free(p, CEE_ALLOC_SYSTEM);
        }
        return failed;
    }
    *terminal = (uint64_t)(uintptr_t)p;
    return 0;
}

int64_t ceesafe_terminal_child_write(uint64_t terminal, uint8_t const *bytes, uint64_t length) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    size_t asked = length > (uint64_t)0x40000000u ? (size_t)0x40000000u : (size_t)length;
    ssize_t put;
    do {
        put = write(p->master, bytes, asked);
    } while (put < 0 && errno == EINTR);
    return put < 0 ? -(int64_t)errno : (int64_t)put;
}

int64_t ceesafe_terminal_child_resize(uint64_t terminal, uint32_t columns, uint32_t rows) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    struct winsize size;
    memset(&size, 0, sizeof size);
    size.ws_col = (unsigned short)(columns < 1u ? 1u : columns > 32767u ? 32767u : columns);
    size.ws_row = (unsigned short)(rows < 1u ? 1u : rows > 32767u ? 32767u : rows);
    return ioctl(p->master, TIOCSWINSZ, &size) < 0 ? -(int64_t)errno : 0;
}

/* The signal to the child's process group, which it leads, and to the group in front of the terminal if that is
   another. A group that is gone is no error: there is nobody left to tell. */
int64_t ceesafe_terminal_child_signal(uint64_t terminal, uint64_t child, uint32_t kill_it) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    int number = kill_it != 0u ? SIGKILL : SIGHUP;
    int64_t result = 0;
    if (child != 0u && kill(-(pid_t)child, number) < 0 && errno != ESRCH) result = -(int64_t)errno;
    pid_t front = tcgetpgrp(p->master);
    if (front > 1 && (uint64_t)front != child) (void)kill(-front, number);
    return result;
}

void ceesafe_terminal_child_close(uint64_t terminal, uint64_t child) {
    cee_pty *p = (cee_pty *)(uintptr_t)terminal;
    if (p == NULL) return;
    ceesafe_atomic_store_u32(&p->stop, 1u);
    ceesafe_chan_close(p->channel); /* a thread that waits for room in the channel ends */
    cee_pty_wake(p);
    ceesafe_thread_join(p->thread);
    (void)ceesafe_terminal_child_signal(terminal, child, 0u);
    (void)close(p->master); /* the system hangs up what still has the terminal */
    (void)close(p->wake[0]);
    (void)close(p->wake[1]);
    if (p->notices != NULL && ceesafe_chan_release(p->notices)) ceesafe_chan_free(p->notices);
    if (ceesafe_chan_release(p->channel)) ceesafe_chan_free(p->channel);
    ceesafe_free(p, CEE_ALLOC_SYSTEM);
}

#endif /* POSIX */

#endif /* !CEE_COSMOOS */

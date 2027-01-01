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
 * CosmoOS: -EOPNOTSUPP (Unsupported). */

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

static void cee_terminal_enter(void) {
    while (!ceesafe_atomic_cas_u32(&cee_terminal_lock, 0u, 1u)) {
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

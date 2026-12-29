// Single controlling terminal. Blood borrows the fd for read/write; this
// adapter owns the fd, terminal mode and process-wide signal dispositions.
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>

static int tty = -1;
static struct termios saved;
static int raw;
static const int signals[] = {SIGTERM, SIGHUP, SIGQUIT, SIGINT};
static struct sigaction previous[sizeof(signals) / sizeof(signals[0])];
static unsigned installed;
static volatile sig_atomic_t cancelled;

static void cancel(int sig) {
    cancelled = sig;
}

void try_tty_close(void) {
    if (tty < 0) return;
    int error = errno;
    if (raw) {
        while (tcsetattr(tty, TCSANOW, &saved) < 0 && errno == EINTR) {}
        raw = 0;
    }
    close(tty);
    tty = -1;
    while (installed) {
        --installed;
        sigaction(signals[installed], &previous[installed], NULL);
    }
    errno = error;
}

int try_tty_open(void) {
    if (tty >= 0) {
        errno = EBUSY;
        return -1;
    }
    // Cosmopolitan also maps /dev/tty to the Windows console.
    tty = open("/dev/tty", O_RDWR | O_CLOEXEC);
    if (tty < 0) return -1;
    if (tcgetattr(tty, &saved) < 0) goto fail;

    cancelled = 0;
    struct sigaction action = {.sa_handler = cancel};
    sigemptyset(&action.sa_mask);
    for (; installed < sizeof(signals) / sizeof(signals[0]); ++installed) {
        if (sigaction(signals[installed], &action, &previous[installed]) < 0)
            goto fail;
    }
    struct termios mode = saved;
    cfmakeraw(&mode);
    mode.c_cc[VMIN] = 1;
    mode.c_cc[VTIME] = 0;
    if (tcsetattr(tty, TCSAFLUSH, &mode) < 0) goto fail;
    raw = 1;
    return tty;

fail:
    try_tty_close();
    return -1;
}

int try_tty_size(void) {
    struct winsize size;
    if (tcgetwinsize(tty, &size) < 0) return -1;
    return (int)(((unsigned)size.ws_row << 16) | size.ws_col);
}

int try_tty_wait(int milliseconds) {
    struct pollfd p = {.fd = tty, .events = POLLIN};
    // Bound the delay if a signal arrives just before entering poll, even
    // for an infinite wait or if the runtime delivered it on another thread.
    while (tty >= 0 && !cancelled) {
        int slice = milliseconds < 0 || milliseconds > 200 ? 200 : milliseconds;
        int ready = poll(&p, 1, slice);
        if (ready < 0 || cancelled || (p.revents & (POLLERR | POLLHUP | POLLNVAL)))
            return -1;
        if (p.revents & POLLIN) return 1;
        if (milliseconds == slice) return 0;
        if (milliseconds > 0) milliseconds -= slice;
    }
    return -1;
}

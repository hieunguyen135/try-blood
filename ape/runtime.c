#include <errno.h>
#include <libc/cosmo.h>
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <time.h>

// Only the two untimed private futex calls emitted by Blood 0.0.23.
long blood_syscall(long nr, cosmo_futex_t *p, int op, int value, ...) {
    int rc;
    if (nr != 202 && nr != 98) return errno = ENOSYS, -1;
    if (op == 128)
        rc = cosmo_futex_wait(p, value, PTHREAD_PROCESS_PRIVATE, CLOCK_MONOTONIC, 0);
    else if (op == 129)
        rc = cosmo_futex_wake(p, value, PTHREAD_PROCESS_PRIVATE);
    else return errno = ENOSYS, -1;
    if (rc < 0) return errno = -rc, -1;
    return rc;
}

void *blood_mmap(void *p, size_t len, int prot, int flags, int fd, long off) {
    int f = flags & ~(32 | 16384);
    if (flags & 32) f |= MAP_ANONYMOUS;
    if (flags & 16384) f |= MAP_NORESERVE;
    return mmap(p, len, prot, f, fd, off);
}

int blood_clock_gettime(int id, struct timespec *ts) {
    switch (id) {
        case 0: return clock_gettime(CLOCK_REALTIME, ts);
        case 1: return clock_gettime(CLOCK_MONOTONIC, ts);
        case 2: return clock_gettime(CLOCK_PROCESS_CPUTIME_ID, ts);
        case 3: return clock_gettime(CLOCK_THREAD_CPUTIME_ID, ts);
        default: return errno = EINVAL, -1;
    }
}

// Linux ABI crash handler installed by Blood 0.0.23.
struct blood_action { sigaction_f handler; unsigned long mask[16]; unsigned flags; void (*restorer)(void); };
int blood_sigaction(int sig, const struct blood_action *in, struct blood_action *out) {
    if (!in || out || in->flags != 0x88000004u) return errno = EINVAL, -1;
    struct sigaction a = {.sa_sigaction = in->handler, .sa_mask = in->mask[0],
                          .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND};
    return sigaction(sig, &a, 0);
}
int blood_sigprocmask(int how, const sigset_t *set, sigset_t *old) {
    return sigprocmask(how == 1 ? SIG_UNBLOCK : how == 2 ? SIG_SETMASK : SIG_BLOCK, set, old);
}
int blood_sigaltstack(const stack_t *in, stack_t *out) {
    if (in && in->ss_flags == 2) {
        stack_t ss = {.ss_flags = SS_DISABLE};
        return sigaltstack(&ss, out);
    }
    return sigaltstack(in, out);
}

#include <stddef.h>
#include <ucontext.h>
#ifdef __aarch64__
_Static_assert(offsetof(ucontext_t, uc_mcontext.pc) == 440, "Blood ARM64 crash PC");
#else
_Static_assert(offsetof(ucontext_t, uc_mcontext.rip) == 168, "Blood x86-64 crash PC");
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Cosmo's embedded zoneinfo covers only a subset of IANA. Prefer the
// host database for named zones if present, without changing Git's TZ.
struct tm *blood_localtime_r(const time_t *stamp, struct tm *result) {
    const char *zone = getenv("TZ");
    char path[512];
    if (zone && *zone != ':' && *zone != '/' && strchr(zone, '/') && !strstr(zone, "..") &&
        snprintf(path, sizeof(path), ":/usr/share/zoneinfo/%s", zone) < (int)sizeof(path) &&
        access(path + 1, R_OK) == 0) {
        char *saved = strdup(zone);
        if (saved && setenv("TZ", path, 1) == 0) {
            tzset();
            struct tm *local = localtime_r(stamp, result);
            setenv("TZ", saved, 1);
            free(saved);
            return local;
        }
        free(saved);
    }
    return localtime_r(stamp, result);
}

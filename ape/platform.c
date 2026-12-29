#define _COSMO_SOURCE
// ABI boundary only: do not expose host struct layouts to generated Blood IR.
#include <cosmo.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <libc/x/x.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int copy_string(const char *src, char *buf, size_t cap) {
    if (!src) return -ENOENT;
    size_t n = strlen(src);
    if (n > cap) return -ENAMETOOLONG;
    memcpy(buf, src, n);
    return n;
}

int try_exe(char *buf, size_t cap) {
    // /proc/self/exe can name the APE loader rather than our program.
    return copy_string(GetProgramExecutableName(), buf, cap);
}

DIR *try_opendir(const char *path) { return opendir(path); }
int try_readdir(DIR *d, char *buf, size_t cap) {
    errno = 0;
    struct dirent *e = readdir(d);
    return e ? copy_string(e->d_name, buf, cap) : -errno;
}
void try_closedir(DIR *d) { closedir(d); }

struct Info { int64_t modified; int32_t kind; };
int try_info(const char *path, int follow, struct Info *info) {
    struct stat s;
    if ((follow ? stat(path, &s) : lstat(path, &s)) < 0) return -errno;
    info->modified = s.st_mtim.tv_sec;
    info->kind = S_ISDIR(s.st_mode) ? 1 : S_ISLNK(s.st_mode) ? 2 : 0;
    return 0;
}

int try_makedirs(const char *path) { return makedirs(path, 0700) ? -errno : 0; }
int try_mkdir(const char *path) { return mkdir(path, 0700) ? -errno : 0; }
int try_unlink(const char *path) { return unlink(path) ? -errno : 0; }
int try_rmrf(const char *path) { return rmrf(path) ? -errno : 0; }
int try_touch(const char *path) { return utimensat(AT_FDCWD, path, NULL, 0) ? -errno : 0; }
int try_rename(const char *src, const char *dst) { return rename(src, dst) ? -errno : 0; }

// The argument vector arrives as counted NUL-delimited bytes, not shell code.
int try_spawn(char *buf, size_t size) {
    char *argv[32];
    size_t argc = 0;
    if (!size || buf[size-1]) return -EINVAL;
    for (size_t pos = 0; pos < size; pos += strlen(buf + pos) + 1) {
        if (argc == 31) return -E2BIG;
        argv[argc++] = buf + pos;
    }
    argv[argc] = NULL;
    int pid, status;
    int rc = posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ);
    if (rc) return -rc;
    while (waitpid(pid, &status, 0) < 0) if (errno != EINTR) return -errno;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

#define _COSMO_SOURCE
// ABI boundary only: do not expose host struct layouts to generated Blood IR.
#include <cosmo.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>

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

/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, LGPLv2
 */
/* libm ********************************************************************* */

#include <stdint.h>

/* Minimal definition of the structure required by glibc on x86_64 */
struct cpu_features {
    uint32_t cpuid_features[4];
    uint32_t family;
    uint32_t model;
/* There are other fields, but the above are enough
   because resolvers only read the first few offsets. */
    uint64_t __padding_to_256_bit;
} __attribute__((packed)) __attribute__((aligned(32)));

/* Export the missing symbol, and use `weak` to avoid conflicts */
__attribute__((weak)) struct cpu_features _dl_x86_cpu_features;

/* glibc ******************************************************************** */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <syslog.h>
#include <sys/syscall.h>
#include <errno.h>

/*
 * Export wrappers: `weak` to avoid conflicts and inline for optimisation
 *
 * WARNING !!! WARNING
 *
 * The keyword 'inline' is a suggestion for the compiler and **when** used the
 * "weak" symbol isn't passed anymore to the linker but wired in. This could
 * creates arbitrary mixing which "always_inline" prevents. However, this .o
 * could be absent during compilation and available only at linking time but
 * the linking stage could be LTO enabled. The "static" avoid LTO pollution.
 */
#if 0
#define weakinline static inline __attribute__((always_inline))
#else
#define weakinline __attribute__((weak))
#endif

weakinline
int __fprintf_chk(FILE *fp, int flag,
  const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vfprintf(fp, format, ap);
    va_end(ap);
    return ret;
}

weakinline
int __vfprintf_chk(FILE *fp, int flag,
  const char *format, va_list ap) {
    return vfprintf(fp, format, ap);
}

weakinline
int __snprintf_chk(char *s, size_t maxlen, int flag, size_t slen,
  const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(s, maxlen, format, ap);
    va_end(ap);
    return ret;
}

weakinline
int __vsprintf_chk(char *s, int flag, size_t slen,
  const char *format, va_list ap) {
    return vsprintf(s, format, ap);
}

weakinline
int __sprintf_chk(char *s, int flag, size_t slen,
  const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vsprintf(s, format, ap);
    va_end(ap);
    return ret;
}

weakinline
void *__memcpy_chk(void *dest, const void *src, size_t len, size_t destlen) {
    return memcpy(dest, src, len);
}

weakinline
void *__memmove_chk(void *dest, const void *src, size_t len, size_t destlen) {
    return memmove(dest, src, len);
}

weakinline
void *__memset_chk(void *dest, int c, size_t len, size_t destlen) {
    return memset(dest, c, len);
}

char *__strcpy_chk(char *dest, const char *src, size_t destlen) {
    return strcpy(dest, src);
}

weakinline
int close_range(unsigned int first, unsigned int last, unsigned int flags) {
#ifdef __NR_close_range
    return syscall(__NR_close_range, first, last, flags);
#else
    errno = ENOSYS;
    return -1;
#endif
}

weakinline
unsigned long long strtoull_l(const char *nptr, char **endptr, int base,
  void *loc __attribute__((unused)) ) {
    return strtoull(nptr, endptr, base);
}

weakinline
void __stack_chk_fail(void) {  /* Fallback for the stack protector, if needed */
    static const char *msg = "*** stack smashing detected ***: terminated\n";
    write(2, msg, strlen(msg));
    abort();
}

weakinline
int __printf_chk(int flag, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vprintf(format, ap);
    va_end(ap);
    return ret;
}

weakinline
int __vasprintf_chk(char **ptr, int flag, const char *format, va_list ap) {
    return vasprintf(ptr, format, ap);
}

weakinline
long long strtoll_l(const char *nptr, char **endptr, int base, locale_t loc) {
    return strtoll(nptr, endptr, base);
}

weakinline
int __vsnprintf_chk(char *s, size_t maxlen, int flag,
  size_t slen, const char *format, va_list ap) {
    return vsnprintf(s, maxlen, format, ap);
}

/* Fortify checks mapping to standard functions */
size_t __read_chk(int fd, void *buf, size_t nbytes, size_t buflen) {
    if (nbytes > buflen) abort();
    return read(fd, buf, nbytes);
}

char *__getcwd_chk(char *buf, size_t size, size_t buflen) {
    if (size > buflen) abort();
    return getcwd(buf, size);
}

char *__strncpy_chk(char *dest, const char *src, size_t n, size_t destlen) {
    if (n > destlen) abort();
    return strncpy(dest, src, n);
}

void __syslog_chk(int priority, int flag, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    vsyslog(priority, format, ap);
    va_end(ap);
}

int ftruncate64(int fd, off_t length) {
    return ftruncate(fd, length);
}

/* C23 compatibility aliases pointing to standard functions */
long __isoc23_strtol(const char *nptr, char **endptr, int base) {
    return strtol(nptr, endptr, base);
}

unsigned long __isoc23_strtoul(const char *nptr, char **endptr, int base) {
    return strtoul(nptr, endptr, base);
}

long long __isoc23_strtoll_l(const char *nptr, char **endptr, int base, void *loc) {
    return strtoll(nptr, endptr, base);
}

unsigned long long __isoc23_strtoull_l(const char *nptr, char **endptr, int base, void *loc) {
    return strtoull(nptr, endptr, base);
}

int __isoc23_fscanf(FILE *stream, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vfscanf(stream, format, ap);
    va_end(ap);
    return ret;
}

#define _XOPEN_SOURCE 500
#include <ftw.h>

#ifndef __nftw_func_t
typedef int (*__nftw_func_t)(const char *, const struct stat *, int, struct FTW *);
#endif

int nftw64(const char *dirpath, __nftw_func_t fn, int nopenfd, int flags) {
    return nftw(dirpath, fn, nopenfd, flags);
}

#define _GNU_SOURCE
#include <poll.h>
#include <signal.h>
#include <time.h>

weakinline
int __ppoll_chk(struct pollfd *fds, nfds_t nfds, const struct timespec *tmo_p, const sigset_t *sigmask, size_t fdslen) {
    return ppoll(fds, nfds, tmo_p, sigmask);
}

#define _GNU_SOURCE
#include <unistd.h>
#include <sys/syscall.h>
#include <spawn.h>

int posix_spawn_file_actions_addclosefrom_np(posix_spawn_file_actions_t *actions, int lowfd) {
    return syscall(SYS_close_range, lowfd, ~0U, 0);
}

#if 0

#include <unistd.h>
#include <sys/syscall.h>
#include <errno.h>

/* Define flag if missing from older headers */
#ifndef CLOSE_RANGE_CLOEXEC
#define CLOSE_RANGE_CLOEXEC (1U << 0)
#endif

/* close_range wrapper */
#ifdef SYS_close_range
static inline int close_range(unsigned int first, unsigned int last, unsigned int flags) {
    return (int)syscall(SYS_close_range, first, last, flags);
}
//#define close_range(first, last, flags) safe_close_range(first, last, flags)
#else
static inline int close_range(unsigned int first, unsigned int last, unsigned int flags) {
    (void)first; (void)last; (void)flags;
    errno = ENOSYS;
    return -1;
}
//#define close_range(first, last, flags) safe_close_range(first, last, flags)
#endif

/* closefrom wrapper */
#ifdef SYS_close_range
static inline int closefrom(unsigned int fd) {
    return (int)syscall(SYS_close_range, fd, ~0U, 0);
}
//#define closefrom(fd) safe_close_from(fd)
#else
#include <limits.h>
static inline int closefrom(int fd) {
    /* Basic fallback looping through open file descriptors if syscall is unavailable */
    int max_fd = (int)sysconf(_SC_OPEN_MAX);
    if (max_fd < 0) max_fd = 1024;
    for (int i = fd; i < max_fd; i++) {
        close(i);
    }
    return 0;
}
//#define closefrom(fd) safe_close_from(fd)
#endif

#endif /* COMPAT_CLOSE_RANGE_H */


/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 */

#ifndef _UCHAOS_LIB_H
#define _UCHAOS_LIB_H

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Platform register/word-width selection (8 bytes on 64-bit, 4 bytes on 32-bit) */
#if   defined(__LP64__)   || defined(_LP64) \
   || defined(__x86_64__) || defined(__aarch64__) \
   || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8)
# define PLATFORM_64BIT 1
# define ALGNED    __attribute__((aligned(8)))
#elif defined(__ILP32__)  || defined(_ILP32) \
   || defined(__i386__)   || defined(__arm__) \
   || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
# define PLATFORM_64BIT 0
# define ALGNED    __attribute__((aligned(4)))
#else
# error "Unsupported platform word width: expected 32-bit or 64-bit"
#endif

#ifndef BUF_SIZE
# ifdef MAX_INPUT_SIZE
#  define BUF_SIZE MAX_INPUT_SIZE
# else
#  define BUF_SIZE 4096 // a memory page standard size
# endif
#endif

#define BLK_SIZE 512 // a I/O disk block standard size

#define ALGNED16 __attribute__((aligned(16)))

#define ALWAYS_INLINE __attribute__((always_inline)) inline

#ifdef  _LOCAL_INLINE
#define STATIC_FUNC_H static inline
#else
#define STATIC_FUNC_H
#endif

/* ************************************************************************** */

STATIC_FUNC_H
ssize_t read_full(int fd, void *buf, size_t max, size_t min)
{
  uint8_t *p = buf;
  size_t rem = max;

  while (rem > 0) {
    ssize_t n = read(fd, p, rem);
    if (n > 0) {
      p   += (size_t)n;
      rem -= (size_t)n;
      if (min && (size_t)n > min)
        goto end_read;
    } else
    if (n == 0) {
      if (rem != max)
        errno = EPIPE;
      goto end_read;
    } else
    if (errno != EINTR) {
      return -1;
    }
  }

end_read:
  return max-rem;
}

STATIC_FUNC_H
ssize_t write_full(int fd, const void *buf, size_t len)
{
  const uint8_t *p = buf;
  size_t rem = len;

  while (rem > 0) {
    ssize_t n = write(fd, p, rem);
    if (n > 0) {
      p   += (size_t)n;
      rem -= (size_t)n;
    } else
    if (n == 0) {
      errno = EIO;
      return -1;
    } else
    if (errno != EINTR) {
      return -1;
    }
  }
  return 0;
}

STATIC_FUNC_H
void secure_wipe(void *v, size_t n)
{
  volatile uint8_t *p = (volatile uint8_t *)v;
  while (n--) *p++ = 0;
}

/* ************************************************************************** */

#ifndef COPY_SZE
#define HEAD_SZE 128
#else
#define HEAD_SZE COPY_SZE
#endif

_Static_assert(sizeof(ucks_head) == HEAD_SZE
            || sizeof(ucks_head) == HEAD_SZE + 4,
  "ucks_head[] size should be equal to COPY_SZE (128)");

STATIC_FUNC_H
size_t headprt_n_getsize(int argc, char **argv, uint8_t nmax)
{
  size_t argn = (nmax == (uint8_t)-1) ? 0 :
    write(2, ucks_head, sizeof(ucks_head));

  # define bits_size_t ((uint8_t)(sizeof(size_t) * 8))
  if (!nmax || nmax > bits_size_t-1)
    nmax = bits_size_t-1;
  if(argc & 2) {
    argn = atol(argv[1]);
    if(argn < 4) argn = 4;
    if(argn < 64) {
      if(argn > nmax) {
        argn  = 1ULL << nmax;
      } else {
        argn  = 1ULL << argn;
      }
    }
  } else argn = 0;
  # undef bits_size_t

  return argn;
}

/* ************************************************************************** */

#define _v32p(_b,_n) (*(uint32_t *)&((_b)[_n]))
#define _secure_wipe_b(_b) secure_wipe(_b, sizeof(_b))
#define _secure_wipe_v(_v) secure_wipe((void *)&_v, sizeof(_v))

#endif //_UCHAOS_LIB_H

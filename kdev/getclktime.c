/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 */

#include <stdint.h>
#include <sys/syscall.h>
#include <time.h>

#if defined(__x86_64__)
  #ifndef __NR_clock_gettime
    #define __NR_clock_gettime 228
  #endif

  static int raw_clock_gettime(clockid_t clk_id, struct timespec *ts) {
      long ret;
      __asm__ volatile (
          "syscall"
          : "=a" (ret)
          : "a" (__NR_clock_gettime), "D" (clk_id), "S" (ts)
          : "rcx", "r11", "memory"
      );
      return (int)ret;
  }

#elif defined(__i386__)
  #ifndef __NR_clock_gettime
    #define __NR_clock_gettime 265
  #endif

  struct raw_timespec32 {
      int32_t tv_sec;
      int32_t tv_nsec;
  };

  static int raw_clock_gettime32(clockid_t clk_id, struct raw_timespec32 *ts) {
      int ret;
      __asm__ volatile (
          "int $0x80"
          : "=a" (ret)
          : "a" (__NR_clock_gettime), "b" (clk_id), "c" (ts)
          : "memory"
      );
      return ret;
  }

  static int raw_clock_gettime(clockid_t clk_id, struct timespec *ts) {
      struct raw_timespec32 tmp;
      int ret = raw_clock_gettime32(clk_id, &tmp);
      if (ret == 0 && ts) {
          ts->tv_sec = (time_t)tmp.tv_sec;
          ts->tv_nsec = (long)tmp.tv_nsec;
      }
      return ret;
  }

#else
  /* Default fallback when architecture is not i386 or x86_64 */
  static int raw_clock_gettime(clockid_t clk_id, struct timespec *ts) {
      return clock_gettime(clk_id, ts);
  }
#endif

/* ************************************************************************** */

// requires -march=i586 or superior

#include <stdint.h>

#if defined(__x86_64__)
  static inline uint64_t raw_rdtsc(void) {
      uint32_t lo, hi;
      __asm__ volatile (
          "rdtsc"
          : "=a" (lo), "=d" (hi)
          :
          : "memory"
      );
      return ((uint64_t)hi << 32) | lo;
  }

#elif defined(__i386__)
  static inline uint64_t raw_rdtsc(void) {
      uint64_t val;
      __asm__ volatile (
          "rdtsc"
          : "=A" (val)
          :
          : "memory"
      );
      return val;
  }

#else
  /* Fallback when not compiling for x86_64 or i386 */
  static inline uint64_t raw_rdtsc(void) {
      return 0;
  }
#endif


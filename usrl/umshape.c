// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Pooya Parsa <pooya@pi0.io>
/*
 * https://github.com/espetro/unkernel/blob/
 *  /850e8aecb576c44ef74f7f887d7f0c591e147b37/
 *    /test/guest/sched-yield.c
 */

#define _POSIX_C_SOURCE 200809L

#include <aio.h>
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <limits.h>
#include <sched.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>

//RAF: imported from uChaoSys
static int write_full(int fd, const void *buf, size_t len)
{
    const uint8_t *p = buf;
    size_t rem = len;

    while (rem > 0) {
        ssize_t n = write(fd, p, rem);
        if (n > 0) {
            p += (size_t)n;
            rem -= (size_t)n;
        } else if (n == 0) {
            errno = EIO;
            return -1;
        } else if (errno != EINTR) {
            return -1;
        }
    }
    return 0;
}
#define write_all write_full

//RAF: MurmurHash3 64-bit
static inline uint64_t murmur3(register uint64_t k)
{
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ULL;
    k ^= k >> 33;
    return k;
}

/* A small independent workload shaped like umkaos' output loop: one
 * clock_gettime() per 32-bit output word, then one 512-byte write and one
 * sched_yield(). It is not umkaos code; it preserves the syscall/transport
 * shape so host-wall measurements can separate compute from stdout cost.
 */
static int umshape(unsigned long n, int nullout, unsigned long *out)
{
	uint32_t block[128];
	struct timespec ts;
	uint32_t y = 0x9e3779b9u;
	int fd = 1;
	if (nullout && (fd = open("/dev/null", O_WRONLY)) < 0)
		return 1;
	for (unsigned long i = 0; i < n; i++) {
	  #define __idx__ (i & 127)
		if (clock_gettime(CLOCK_MONOTONIC, &ts))
			goto fail;
  	//RAF: ^ ((uint32_t)i << 24)
  	#if 1
		y ^= (uint32_t)ts.tv_nsec ^ ((uint32_t)i << 24); 
  	#else
		y ^= (uint32_t)ts.tv_nsec + (uint32_t)i; 
		#endif
		y = y * 5020501u + 102030u;
		block[__idx__] = y;
		if(i & 1) {
		  #define __blk__ *(uint64_t *)(&block[__idx__-1])
		  __blk__ = murmur3( __blk__ );
		}
		if ((__idx__) == 127) {
			if (write_all(fd, block, sizeof(block)) < 0)
				goto fail;
			sched_yield();
		}
	}
	if (n & 127 && write_all(fd, block, (n & 127) * sizeof(block[0])) < 0)
		goto fail;
	if (nullout)
		close(fd);
	*out += y;
	return 0;
fail:
	if (nullout)
		close(fd);
	return 1;
}

//RAF: run forever
int main(void)
{
    unsigned long sink = 0;
    int nullout = 0; /* set to 1 to write to /dev/null instead of stdout */

    for (;;) {
        if (umshape(ULONG_MAX, nullout, &sink) != 0) {
            perror("umshape");
            return 1;
        }
    }

    return 0;
}

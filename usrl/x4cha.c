/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 * gcc -O3 -march=native -std=c11 -Wall -Wextra -Wpedantic x4cha.c -o x4cha
 *     -DSEED_BYTES=1..[16]..64 expansion ratio 1:64 ... 1:1, default 1:4
 *     -DSEED_BYTES=128..4096 compression ratio 2:1 ... 64:1             
 *
 * usage: dd if=/dev/urandom count=1 | x2cha  
 *
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Override at compilation: -DSEED_BYTES=16, 32, etc. */
#ifndef SEED_BYTES
#define SEED_BYTES  16
#endif
#define BLOCK_BYTES 64

_Static_assert(SEED_BYTES >= 1 && SEED_BYTES <= 2048,
               "SEED_BYTES must be between 1 and 1024");
_Static_assert((SEED_BYTES & (SEED_BYTES - 1)) == 0,
               "SEED_BYTES must be a power of two");
_Static_assert(BLOCK_BYTES > SEED_BYTES && BLOCK_BYTES % SEED_BYTES == 0,
               "BLOCK_BYTES must be a N x SEED_BYTES");

/* Read exactly len bytes, handling short reads and EINTR. */
static int read_full(int fd, void *buf, size_t len)
{
    uint8_t *p = buf;
    ssize_t nr = len;

    while (len) {
        ssize_t n = read(fd, p, len);

        if (n > 0) {
            p += (size_t)n;
            len -= (size_t)n;
        } else if (n == 0) { //EOF
            errno = EPIPE;
            return  1;
        } else if (errno != EINTR) {
            return -1;
        }
    }

    return nr-len;
}

/* Write exactly len bytes, handling short writes and EINTR. */
static int write_full(int fd, const void *buf, size_t len)
{
    const uint8_t *p = buf;

    while (len) {
        ssize_t n = write(fd, p, len);

        if (n > 0) {
            p += (size_t)n;
            len -= (size_t)n;
        } else if (n == 0) {
            errno = EIO;
            return -1;
        } else if (errno != EINTR) {
            return -1;
        }
    }

    return 0;
}

static inline uint32_t load32_le(const uint8_t *p)
{
    return (uint32_t)p[0]       |
          ((uint32_t)p[1] <<  8)|
          ((uint32_t)p[2] << 16)|
          ((uint32_t)p[3] << 24);
}

static inline void store32_le(uint8_t *p, uint32_t x)
{
    p[0] = (uint8_t)(x      );
    p[1] = (uint8_t)(x >>  8);
    p[2] = (uint8_t)(x >> 16);
    p[3] = (uint8_t)(x >> 24);
}

static inline uint32_t rotl32(uint32_t x, unsigned n)
{
    return (x << n) | (x >> (32 - n));
}

/* ChaCha quarter-round. */
#define QR(a, b, c, d) do { \
    x[a] += x[b];           \
    x[d] ^= x[a];           \
    x[d] = rotl32(x[d], 16);\
    x[c] += x[d];           \
    x[b] ^= x[c];           \
    x[b] = rotl32(x[b], 12);\
    x[a] += x[b];           \
    x[d] ^= x[a];           \
    x[d] = rotl32(x[d], 8); \
    x[c] += x[d];           \
    x[b] ^= x[c];           \
    x[b] = rotl32(x[b], 7); \
} while (0)

/*
 * Original ChaCha20 block:
 *   256-bit key
 *    64-bit counter
 *    64-bit nonce (zero)
 *   512-bit output
 */
static void chacha20_block(const uint8_t key[32],
                           uint64_t counter,
                           uint8_t out[64])
{
    static const uint32_t sigma[4] = {
        0x61707865, 0x3320646e,
        0x79622d32, 0x6b206574
    };

    uint32_t initial[16], x[16];

    initial[0] = sigma[0];
    initial[1] = sigma[1];
    initial[2] = sigma[2];
    initial[3] = sigma[3];

    for (unsigned i = 0; i < 8; ++i)
        initial[4 + i] = load32_le(key + 4 * i);

    initial[12] = (uint32_t)counter;
    initial[13] = (uint32_t)(counter >> 32);

    /* Zero 64-bit nonce. */
    initial[14] = 0;
    initial[15] = 0;

    memcpy(x, initial, sizeof(x));

    /* 20 rounds = 10 column/diagonal double rounds. */
    for (unsigned i = 0; i < 10; ++i) {
        /* Column rounds. */
        QR(0, 4,  8, 12);
        QR(1, 5,  9, 13);
        QR(2, 6, 10, 14);
        QR(3, 7, 11, 15);

        /* Diagonal rounds. */
        QR(0, 5, 10, 15);
        QR(1, 6, 11, 12);
        QR(2, 7,  8, 13);
        QR(3, 4,  9, 14);
    }

    /* Feed-forward addition. */
    for (unsigned i = 0; i < 16; ++i)
        store32_le(out + 4 * i, x[i] + initial[i]);
}

#undef QR

int main(void)
{
    size_t r;
    uint8_t *p;
    uint8_t key[32] = {0};
    uint8_t seed[SEED_BYTES];
    uint8_t block[BLOCK_BYTES];

    static const uint32_t ratio = BLOCK_BYTES / SEED_BYTES;

    while(1) {
        /* Acquire the input seed. */
        int ret = read_full(STDIN_FILENO, seed, SEED_BYTES);
        if (ret == SEED_BYTES) {
            ;
        } else if (ret == 0) { // EOF
            return EXIT_SUCCESS;
        } else if (ret < 0) {
            perror("read stdin");
            return EXIT_FAILURE;
        } else
        if(ret < SEED_BYTES) {
            perror("read stdin");
            return EXIT_FAILURE;
        }

        /*
         * Encode the seed into a 256-bit ChaCha20 key.
         * Remaining bytes are zero-padded.
         */
        memcpy(key, seed, sizeof(seed));

        /* Generate one 64-byte ChaCha20 block. */
        chacha20_block(key, 0, block);

        p = block;
        r = ratio;
        for(int k = BLOCK_BYTES/2; r && k; k /= 2) {
            for(int j = 0; j < k; j++)
                p[j] ^= p[j+k];
            r--;
        }

        r = BLOCK_BYTES / (ratio ? ratio : 1);
        if (write_full(STDOUT_FILENO, block, r) < 0) {
            perror("write stdout");
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}


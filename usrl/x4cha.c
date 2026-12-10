/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 * The current version (#8) apparently can run with 1 byte as seed per cycle
 * when it is feeded by umkaos, working as a CSPRNG 8-bit to 512-bit output.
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

#ifndef BUF_SIZE
#define BUF_SIZE    4096
#endif
#ifndef SEED_BYTES
#define SEED_BYTES    16
#endif
#define BLOCK_BYTES   64

#define MAX_SIZE(a, b) (((a) > (b)) ? (a) : (b))

_Static_assert(SEED_BYTES >= 1 && SEED_BYTES <= 65536,
               "SEED_BYTES out of supported range");
_Static_assert((SEED_BYTES & (SEED_BYTES - 1)) == 0,
               "SEED_BYTES must be a power of two");
_Static_assert(BUF_SIZE >= 1 && BUF_SIZE <= 65536,
               "BUF_SIZE out of supported range");
_Static_assert(
    (BUF_SIZE >= SEED_BYTES) ||
    (SEED_BYTES % BUF_SIZE == 0 &&
     ((SEED_BYTES / BUF_SIZE) & ((SEED_BYTES / BUF_SIZE) - 1)) == 0),
    "For contraction, SEED_BYTES must be a power-of-two multiple of BUF_SIZE");

static ssize_t read_full(int fd, void *buf, size_t len)
{
    uint8_t *p = buf;
    size_t rem = len;

    while (rem > 0) {
        ssize_t n = read(fd, p, rem);
        if (n > BLOCK_BYTES)
            return n;
        if (n > 0) {
            p += (size_t)n;
            rem -= (size_t)n;
        } else if (n == 0) {
            if (rem != len)
                errno = EPIPE;
            return len-rem;
        } else if (errno != EINTR) {
            return -1;
        }
    }

    return len-rem;
}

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

static void secure_wipe(void *v, size_t n)
{
    volatile uint8_t *p = (volatile uint8_t *)v;
    while (n--)
        *p++ = 0;
}

static inline uint32_t load32_le(const uint8_t *p)
{
    return (uint32_t)p[0]        |
          ((uint32_t)p[1] <<  8) |
          ((uint32_t)p[2] << 16) |
          ((uint32_t)p[3] << 24);
}

static inline void store32_le(uint8_t *p, uint32_t x)
{
    p[0] = (uint8_t)(x      );
    p[1] = (uint8_t)(x >>  8);
    p[2] = (uint8_t)(x >> 16);
    p[3] = (uint8_t)(x >> 24);
}

static inline uint64_t load64_le(const uint8_t *p)
{
    return ((uint64_t)load32_le(p + 4) << 32) | (uint64_t)load32_le(p);
}

static inline void store64_le(uint8_t *p, uint64_t x)
{
    store32_le(p,     (uint32_t)x);
    store32_le(p + 4, (uint32_t)(x >> 32));
}

static inline uint32_t rotl32(uint32_t x, unsigned n)
{
    return (x << n) | (x >> (32 - n));
}

static inline uint64_t rotl64(uint64_t x, unsigned n)
{
    return (x << n) | (x >> (64 - n));
}

/* MurmurHash3 64-bit finalizer (fmix64) */
static inline uint64_t murmur3_fmix64(uint64_t k)
{
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ULL;
    k ^= k >> 33;
    return k;
}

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
    initial[14] = 0;
    initial[15] = 0;

    memcpy(x, initial, sizeof(x));

    for (unsigned i = 0; i < 10; ++i) {
        QR(0, 4,  8, 12);
        QR(1, 5,  9, 13);
        QR(2, 6, 10, 14);
        QR(3, 7, 11, 15);

        QR(0, 5, 10, 15);
        QR(1, 6, 11, 12);
        QR(2, 7,  8, 13);
        QR(3, 4,  9, 14);
    }

    for (unsigned i = 0; i < 16; ++i)
        store32_le(out + 4 * i, x[i] + initial[i]);
}

#undef QR

static void xor_fold(uint8_t *out, size_t out_len, const uint8_t *in, size_t in_len)
{
    memcpy(out, in, out_len);
    for (size_t off = out_len; off < in_len; off += out_len) {
        for (size_t j = 0; j < out_len; ++j)
            out[j] ^= in[off + j];
    }
}

#define xoring_initkey_b1(_buf) do { \
  for (size_t i = 0; i < MAX_SIZE(sizeof(_buf), 32); i++) \
      key[i & 31] ^= _buf[i & (sizeof(_buf) - 1)]; \
} while(0)

#define xoring_initkey_b4(_buf) do { \
  for (size_t i = 0; i+3 < MAX_SIZE(sizeof(_buf) >> 2, 32/4); i+=4) \
      *(uint32_t *)&key[i & 31] \
          ^= rotl32(*(uint32_t *)&_buf[i & (sizeof(_buf) - 1)], 5); \
} while(0)

#define xoring_initkey_b8(_buf) do { \
  for (size_t i = 0; i+7 < MAX_SIZE(sizeof(_buf) >> 3, 32/8); i+=8) \
      *(uint64_t *)&key[i & 31] \
          ^= rotl64(*(uint64_t *)&_buf[i & (sizeof(_buf) - 1)], 17); \
} while(0)

#define xoring_initkey(_buf) do { \
  if(sizeof(_buf) >= 8)           \
  xoring_initkey_b8(_buf);        \
  else                            \
  if(sizeof(_buf) >= 4)           \
  xoring_initkey_b8(_buf);        \
  else                            \
  xoring_initkey_b8(_buf);        \
} while(0)

#define ALGN8 __attribute__((aligned(8)))

int main(void)
{
    size_t  count = 0;
    uint8_t ALGN8 key[32] = {0};
    uint8_t ALGN8 ks[BLOCK_BYTES];
    uint8_t ALGN8 seed[SEED_BYTES];
    uint8_t ALGN8 out[BUF_SIZE];
    uint8_t ALGN8 buf[BUF_SIZE];
    uint8_t * pbuf = NULL;

    for (;;)
    {
        if(count <= 0) {
            ssize_t ret = read_full(STDIN_FILENO, buf, BUF_SIZE);
            if (ret == 0) {
                perror("EOF> read stdin");
                secure_wipe(key, sizeof(key));
                secure_wipe(ks, sizeof(ks));
                return EXIT_SUCCESS;
            }
            if (ret < 0) {
                perror("ERR> read stdin");
                secure_wipe(key, sizeof(key));
                secure_wipe(ks, sizeof(ks));
                return EXIT_FAILURE;
            }
            count = ret;
            pbuf = buf;
        }
        // RAF, TODO: for a few bytes a for() is faster
        #if 0
        if(SEED_BYTES >= 8) {
            memcpy(seed, pbuf, SEED_BYTES);
            pbuf += SEED_BYTES;
        } else {
            for(size_t i = 0; i < SEED_BYTES; i++)
                seed[i] = *pbuf++;
        }
        count -= SEED_BYTES;
        #else
        memcpy(seed, pbuf, SEED_BYTES);
        count -= SEED_BYTES;
        pbuf += SEED_BYTES;
        #endif

        if (BUF_SIZE > SEED_BYTES)
        {
            size_t written = 0;
            uint64_t counter = 0;

            /* Load seed safely into 32-byte key (fold excess bytes if SEED_BYTES > 32). */
            xoring_initkey(seed);

            /* Initial key-whitening / fast key reset when seed is shorter than 256 bits. */
            // RAF: no matter what, below 8 bytes as seed lenght over 32, it fails
            #if 0
            if (SEED_BYTES < 32) {
                chacha20_block(key, counter++, ks);
                memcpy(key, ks + 32, 32);
            }
            #endif
            #if 0
            if (SEED_BYTES < 32) {
                for (size_t off = 0; off < 32; off += 4) {
                    uint64_t w = load64_le(key + (off & 24));
                    w ^= (uint64_t)off * 0x9e3779b97f4a7c15ULL + (uint64_t)SEED_BYTES;
                    w = murmur3_fmix64(w);
                    store64_le(key + (off & 24), w);
                }
            }
            #endif
            do {
                size_t chunk = BUF_SIZE - written;
                if (chunk > BLOCK_BYTES)
                    chunk = BLOCK_BYTES;

                chacha20_block(key, counter++, ks);
                // RAF, TODO: for a few bytes a for() is faster
                #if 0
                if(chunk >= 8) {
                    memcpy(out + written, ks, chunk);
                } else {
                    uint8_t *p = out + written;
                    for(size_t i = 0; i < chunk; i++)
                        seed[i] = *p++;
                }
                #else
                memcpy(out + written, ks, chunk);
                #endif
                written += chunk;

                /* RAF: this apparently, against PractRand, it works better than
                 * everything else tried before, and it is the only one that keeps
                 * running above 512MB with 4 bytes of seeding per cycle from umkaos
                 */
                if(BUF_SIZE > 64 || written >= BUF_SIZE)
                    xoring_initkey(ks);
            } while (written < BUF_SIZE);
        } else {
            xor_fold(out, BUF_SIZE, seed, SEED_BYTES);
        }

        if (write_full(STDOUT_FILENO, out, BUF_SIZE) < 0) {
            perror("write stdout");
            secure_wipe(key, sizeof(key));
            secure_wipe(ks, sizeof(ks));
            return EXIT_FAILURE;
        }
    }
}

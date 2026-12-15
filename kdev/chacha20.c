/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 * usage: #include "chacha20.c"
 */

#ifndef _CHACHA20_C
#define _CHACHA20_C

#define  SEED_BYTES    8 // RAF: fixed
#define   KEY_BYTES   32 // RAF: fixed
#define BLOCK_BYTES   64 // RAF: fixed

_Static_assert(SEED_BYTES >= 4 && SEED_BYTES <= 32,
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

static ALWAYS_INLINE
uint32_t load32_le(const uint8_t *p)
{
    return (uint32_t)p[0]        |
          ((uint32_t)p[1] <<  8) |
          ((uint32_t)p[2] << 16) |
          ((uint32_t)p[3] << 24);
}

static ALWAYS_INLINE
void store32_le(uint8_t *p, uint32_t x)
{
        p[0] = (uint8_t)(x      );
        p[1] = (uint8_t)(x >>  8);
        p[2] = (uint8_t)(x >> 16);
        p[3] = (uint8_t)(x >> 24);
}

static ALWAYS_INLINE
uint64_t load64_le(const uint8_t *p)
{
    return ((uint64_t)load32_le(p + 4) << 32)
           |(uint64_t)load32_le(p);
}

static ALWAYS_INLINE
void store64_le(uint8_t *p, uint64_t x)
{
        store32_le(p,     (uint32_t)x);
        store32_le(p + 4, (uint32_t)(x >> 32));
}

#define __rl32(_x,_n) ((_x << _n) | (_x >> (32u - _n)))

#define QR(a, b, c, d) do { \
    x[a] += x[b];           \
    x[d] ^= x[a];           \
    x[d] = __rl32(x[d], 16);\
    x[c] += x[d];           \
    x[b] ^= x[c];           \
    x[b] = __rl32(x[b], 12);\
    x[a] += x[b];           \
    x[d] ^= x[a];           \
    x[d] = __rl32(x[d], 8); \
    x[c] += x[d];           \
    x[b] ^= x[c];           \
    x[b] = __rl32(x[b], 7); \
} while (0)

void chacha20_block(const uint8_t key[32], uint8_t out[64],
    uint64_t cntr, uint64_t noob)
{
    static const uint32_t ALGNED16 sigma[4] = {
        0x61707865, 0x3320646e,
        0x79622d32, 0x6b206574
    };

    uint32_t ALGNED16 v[16];
    uint32_t ALGNED16 x[16];

    v[ 0] = sigma[0];
    v[ 1] = sigma[1];
    v[ 2] = sigma[2];
    v[ 3] = sigma[3];

    for (unsigned i = 0; i < 8; ++i)
        v[4 + i] = load32_le(key + 4 * i);

    v[12] = (uint32_t)(cntr      );
    v[13] = (uint32_t)(cntr >> 32);
    v[14] = (uint32_t)(noob >> 32);
    v[15] = (uint32_t)(noob      );

    __builtin_memcpy(x, v, sizeof(x));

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
        store32_le(out + 4 * i, x[i] + v[i]);
}

#undef QR

uint64_t chacha20_hash64(const void *data, size_t len, uint64_t seed)
{
    const uint8_t *p = (const uint8_t *)data;
    uint8_t key[32] = {0};
    uint8_t block[64];
    uint64_t cntr = 0;
    uint64_t noob = seed;
    
    if (len == 0) return 0;

    /* Mix seed into initial 32-byte key */
    store64_le(key +  0, seed ^ 0x243f6a8885a308d3ULL);
    store64_le(key +  8, seed + 0x13198a2e03707344ULL);
    store64_le(key + 16, seed ^ 0xa4093822299f31d0ULL);
    store64_le(key + 24, seed + 0x082efa98ec4e6c89ULL);

    /* Absorb full 64-byte chunks */
    while (len >= 64) {
        chacha20_block(key, block, cntr++, noob);
        for (size_t i = 0; i < 64; i++) {
            block[i] ^= p[i];
        }
        /* Feed first 32 bytes of mixed block into next key, next 8 into noob */
        __builtin_memcpy(key, block, 32);
        noob ^= load64_le(block + 32);
        p += 64;
        len -= 64;
    }

    /* Absorb remaining tail bytes + length domain separation */
    if (len > 0) {
        uint8_t tail[64];
        __builtin_memcpy(tail, p, len);
        tail[len] = 0x80; /* unambiguous padding marker */
        chacha20_block(key, block, cntr, noob ^ (uint64_t)len);
        for (size_t i = 0; i < 64; i++) {
            block[i] ^= tail[i];
        }
    }

    /* Final permutation and 64-bit squeeze */
    __builtin_memcpy(key, block, 32);
    chacha20_block(key, block, cntr + 1, load64_le(block + 32) ^ (uint64_t)len);

    return load64_le(block) ^ load64_le(block + 56);
}

#endif //_CHACHA20_C

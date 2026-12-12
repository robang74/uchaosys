/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 * The current version (#8) apparently can run with 1 byte as seed per cycle
 * when it is feeded by umkaos, working as a CSPRNG 64-bit to 512-bit output.
 *
 * RATIONALE
 *
 * The aim is not to defend against a 0-ring or root-like antagonist on the
 * local machine, but to maintain sovereignty and application independence
 * over a fast, high-quality randomness availability, whilst reducing the
 * static and dynamic recognisability of the engine and increasing the
 * practical cost of selective observation or interception.
 *
 * However, in this specific case the use of ChaCha20 induces a specifically
 * recognisable executioning pattern that can be isolated and attacked,
 * potentially in real-time (before the execution terminates or identifies
 * the application). While some others uChaos TRNGs that adopt the MTBL
 * approach are able to mutate in code execution and encoded data structures
 * without losing performance and by a quick re-compilation (when written in
 * a language that requires such pre-processing). Combined with the uzpexec or
 * uzpack ability to compress into a 5Kb self-extracting memory-only executable
 * or gzcmd.sh (the same but as a shell script), the random generation by the
 * on-demand and once-time paradigm, starts to be practically feasible on a
 * large scale (a server for distributing random vs RNGs) and self-serving apps.
 *
 * *****************************************************************************
 *
 * COMPILE & USE
 *
    CFLAGS="-s -g0 -O2 -MD -falign-functions=32 -fstack-protector"
    CFLAGS="$CFLAGS -mavx2 -std=c11 -flto -I../usrl"
    cc $CFLAGS -Wall -Wextra -Wpedantic x4cha8t.c -o x4cha8t
 *
 * TESTING SPEED (scalability)
 *
    ./x4cha8t | dd of=/dev/null bs=1M
    //> Executing uChaoSys::x4cha8t v0.4.3
    ^C 2031624192 bytes (2.0 GB, 1.9 GiB) copied, 6.40541 s, 317 MB/s
 
    ( for i in $(seq 1 4); do ./x4cha8t & done ) | dd of=/dev/null bs=1M
    ^C 8128843776 bytes (8.1 GB, 7.6 GiB) copied, 7.49394 s, 1.1 GB/s
 *
 * COMPARING SPEED (/dev/random)
 *
    krnd4k() { dd bs=4k if=/dev/random status=none; }

    krnd4k | dd of=/dev/null bs=1M
    ^C 1186119680 bytes (1.2 GB, 1.1 GiB) copied, 3.08741 s, 384 MB/s

    ( for i in $(seq 1 4); do krnd4k & done; ) | dd of=/dev/null bs=1M
    ^C 5182148608 bytes (5.2 GB, 4.8 GiB) copied, 4.05115 s, 1.3 GB/s
 *
 * TESTING RNG (single stream/proc)
 *
    ./.x4cha8t | RNG_test stdin64 -multithreaded -tlshow 256M
    ...
    RNG_test using PractRand version 0.96
    RNG = RNG_stdin64, seed = unknown
    test set = core, folding = standard (64 bit)
    ...
    length= 256 megabytes (2^28 bytes), time= 1.6 seconds
      no anomalies in 199 test result(s)
    ...
    length= 512 gigabytes (2^39 bytes), time= 4120 seconds
    no anomalies in 343 test result(s)
 *
 * TESTING RNG (interleaved streams)
 *
    ( for i in $(seq 1 4); do ./x4cha8t & done ) |\
      RNG_test stdin64 -multithreaded -tlshow 256M
    ...
    rng=RNG_stdin64, seed=unknown
    length= 16 gigabytes (2^34 bytes), time= 111 seconds
      no anomalies in 283 test result(s)
 *
 */
#define _POSIX_C_SOURCE 200809L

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

#define  SEED_BYTES    8 // RAF: fixed
#define   KEY_BYTES   32 // RAF: fixed
#define BLOCK_BYTES   64 // RAF: fixed

#define MAX_SIZE(a, b) (((a) > (b)) ? (a) : (b))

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

/* ************************************************************************** */

#define USE_EXTRN_SEED 1
static uint64_t __djb2_seed = 14695981039346656037ULL,
    *__init4_djb2tum_extern_pseed = &__djb2_seed;

#undef  _USE_MM4W
#define _USE_FNCS
#include <sys/mman.h>
#ifndef MAP_ANONYMOUS // RAF: TODO
# define _SKIP_TSMEM_SEED
#endif
#include "uchaos_dev.h"
# undef  VERSION
#include "uchaos_seq.c"
#define collect_entropy() urnd_eclt()

/* ************************************************************************** */

static ssize_t read_full(int fd, void *buf, size_t len)
{
    uint8_t *p = buf;
    size_t rem = len;

    while (rem > 0) {
        ssize_t n = read(fd, p, rem);
        if (n > (KEY_BYTES * 4))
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
    while (n--) *p++ = 0;
}
#define _secure_wipe(_b) secure_wipe(_b, sizeof(_b))

/* MurmurHash3 64-bit finalizer (fmix64) */
static inline uint64_t murmur3_fmix64(register uint64_t k)
{
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ULL;
    k ^= k >> 33;
    return k;
}

static inline void xor_fold(uint8_t *out, size_t out_len,
    const uint8_t *in, size_t in_len)
{
    memcpy(out, in, out_len);
    for (size_t off = out_len; off < in_len; off += out_len) {
        for (size_t j = 0; j < out_len; ++j)
            out[j] ^= in[off + j];
    }
}

/* ChaCha20 *******************************************************************/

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
    return ((uint64_t)load32_le(p + 4) << 32)
           |(uint64_t)load32_le(p);
}

static inline void store64_le(uint8_t *p, uint64_t x)
{
        store32_le(p,     (uint32_t)x);
        store32_le(p + 4, (uint32_t)(x >> 32));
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

static inline void chacha20_block(const uint8_t key[32], uint8_t out[64],
    uint64_t cntr, uint64_t noob)
{
    static const uint32_t ALGNED sigma[4] = {
        0x61707865, 0x3320646e,
        0x79622d32, 0x6b206574
    };

    uint32_t ALGNED v[16];
    uint32_t ALGNED x[16];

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

    memcpy(x, v, sizeof(x));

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
/* ************************************************************************** */

#if 0 //RAF: sha1sum test during make
#ifndef _CMDNAME
#define _CMDNAME "uchaos"
#endif
#define  CMDNAME XSTR(_CMDNAME)
#else
#define  CMDNAME "x4cha8t"
#endif

static const
uint8_t ucks_head[] = {
  "\n/*\n * (C) 2026, github::@robang74, GPLv2\n */"
  "\n//> Executing uChaoSys::" CMDNAME " " VERSION
  "\n//> Use RNG w/arg for N or 2^n bytes.\n"
  "\n \0\0\0"
};

#if 0 //RAF
#define _rotl32(_w, _n) (_w)
#define _rotl64(_w, _n) (_w)
#else
#define _rotl32 rotl32
#define _rotl64 rotl64
#endif

#define xoring_maxi(_b,_t) MAX_SIZE(sizeof(_b)/sizeof(_t), KEY_BYTES/sizeof(_t))

#define xoring_initkey_b1(_buf) do { \
  for (register size_t i = 0; i < xoring_maxi(_buf,uint8_t); i++) \
      key[i & 31] ^= ~(uint8_t)_buf[i & (sizeof(_buf) - 1)]; \
} while(0)

#define xoring_initkey_b4(_buf) do { \
  for (register size_t i = 0; i < xoring_maxi(_buf,uint32_t); i++) \
      *(uint32_t *)&key[i & 31] \
          ^= ~_rotl32(*(uint32_t *)&_buf[i & (sizeof(_buf) - 1)], 5); \
} while(0)

#define xoring_initkey_b8(_buf) do { \
  for (register size_t i = 0; i < xoring_maxi(_buf,uint64_t); i++) \
      *(uint64_t *)&key[i & 31] \
          ^= ~_rotl64(*(uint64_t *)&_buf[i & (sizeof(_buf) - 1)], 17); \
} while(0)

#define xoring_initkey(_buf) do { \
  if(sizeof(_buf ) >= 8           \
  && sizeof(void*) >= 8)          \
  xoring_initkey_b8(_buf);        \
  else                            \
  if(sizeof(_buf) >= 4)           \
  xoring_initkey_b4(_buf);        \
  else                            \
  xoring_initkey_b1(_buf);        \
} while(0)

#define v32p(_b,_n) (*(uint32_t *)&((_b)[_n]))

#define KS_RANGE_NOOB (noob % (BLOCK_BYTES-sizeof(noob)))
#define __ks_rand_p64__ (*(uint64_t *)&ks[KS_RANGE_NOOB])

int main(void)
{
    /*
    * RAF: the ChaCha20 CSPRNG is kept feeded of entropy by uChaos functions.
    *      Under this PoV, uChaos conduits entropy within the ChaCha20 engine
    *      while it provides a constant 64-to-512 bitflow of randomness, which
    *      by its own intrinsic properties, doesn't require whitening.
    */
    int status = 0;
    uint64_t ALGNED noob = 0;
    uint8_t  ALGNED out[BUF_SIZE];
    uint8_t  ALGNED key[KEY_BYTES]  = {0};
    uint8_t  ALGNED ks[BLOCK_BYTES] = {0};

    //RAF: init the entropy collector system, just calling the nS time reading
    collect_entropy();                                                          // init

    noob = write(2, ucks_head, sizeof(ucks_head));

    //RAF: provide a stochastic CPU/RAM jittering initial state for PRNG engine
    #define NENTS 4
    _Static_assert(sizeof(key) >= sizeof(archul_t) * NENTS,
           "sizeof(key) should be sizeof(archul_t) * NENTS minimum");
    __djb2_seed ^= _get_30ns2_time();
    __init4_djb2tum((archul_t *)key, NENTS); // key init
    noob = __djb2_seed;                      // noob init

    //RAF: the first call init, the second observes the delay between the twos
    collect_entropy();                                                          // +ent

    while (true)
    {
        size_t towrite;
        _Static_assert(BUF_SIZE % BLOCK_BYTES == 0,
               "BUF_SIZE should be exactly N times BLOCK_BYTES");
        for(towrite = 0; towrite < BUF_SIZE; towrite += BLOCK_BYTES)
        {
            uint64_t ALGNED t_ns = 0;

    //RAF: use the last nS timestamp as ChaCha20 counter, while {ks,noob} is set
            t_ns = _get_30ns2_time();
    //RAF: here ChaCha20 works as a (CS)PRNG engine, providing a stream of data
            chacha20_block(key, ks, t_ns, noob);
    //RAF: data are copied to be towrite in output, no whitening is necessary
            __builtin_memcpy(out + towrite, ks, BLOCK_BYTES);

    //RAF: the noob is updated with data taken from the internal ks state buffer
            noob ^= __ks_rand_p64__;
    //RAF: entropy injection happens in the hot cycle, it is slow but consistent
    #if 0 //_USE_FNCS
            __ks_rand_p64__ ^= urnd_emix();                                     // injt
    #else
            _mr_e = nano2rnd(_mr_e, ~t_ns);
            __ks_rand_p64__ ^= _mr_e;                                           // injt
    #endif
            _secure_wipe(&t_ns);
    //RAF: the ChaCha20 key is generated by XORing the entropy added ks buffer
            xoring_initkey(ks);
    /*
    * RAF: since the XORing is deterministic in ks (almost in output), using a
    *      scrambler based on the jittering already collected is suggested here.
    *      The MTBL hashing with nS varying multiplicative constants can help.
    */
        }
    //RAF: side channeling can leak the writing pause, not the entropy injection
        if (write_full(STDOUT_FILENO, out, towrite) < 0) {                      // outp
            perror("ERR> write stdout");
            status = EXIT_FAILURE;
            goto ending;
        }
    }

ending:
    // RAF: internal state are zeroed before exit(), prevents leaking secrets
    _secure_wipe(ks);
    _secure_wipe(key);
    _secure_wipe(&noob);
    _secure_wipe(out);

   return status;
}

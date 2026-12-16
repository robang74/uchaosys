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
    ^C 1030189056 bytes (1.0 GB, 982 MiB) copied, 2.70898 s, 380 MB/s

    ( for i in $(seq 1 4); do ./x4cha8t & done ) | dd of=/dev/null bs=1M
    ^C 4918472704 bytes (4.9 GB, 4.6 GiB) copied, 3.71507 s, 1.3 GB/s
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
    length= 256 megabytes (2^28 bytes), time= 1.2 seconds
      no anomalies in 199 test result(s)
    ...
    rng=RNG_stdin64, seed=unknown
    length= 256 gigabytes (2^38 bytes), time= 1776 seconds
      no anomalies in 332 test result(s)
 *
 */
/* ************************************************************************** */

#define _USE_FNCS
#undef  _USE_MM4W
#include <sys/mman.h>

/* RAF: TODO
#ifndef MAP_ANONYMOUS
# define _SKIP_TSMEM_SEED
#endif
*/

#define _USE_EXTRN_SEED
#include "uchaos_dev.h"
# undef  VERSION

#include "uchaos_seq.c"
#define collect_entropy() urnd_eclt()
#undef _USE_FNCS // RAF: comment this for quality, or leave it for speed

#if 0 //RAF: sha1sum test during make
#ifndef _CMDNAME
#define _CMDNAME "uchaos"
#endif
#define  CMDNAME XSTR(_CMDNAME)
#else
#define  CMDNAME "x4cha8t"
#endif

static const
uint8_t msg_header[] = {
  "\n/*\n * (C) 2026, github::@robang74, GPLv2\n */"
  "\n//> Executing uChaoSys::" CMDNAME " " VERSION
  "\n//> Use RNG w/arg for N or 2^n bytes.\n"
  "\n\0\0\0"
};

#define MSG_HEADER msg_header
#include "uchaos_lib.h"
#include "chacha20.c"

_Static_assert(BUF_SIZE % BLOCK_BYTES == 0,
       "BUF_SIZE should be exactly N times BLOCK_BYTES");
_Static_assert((KEY_BYTES & 7) == 0 && (BLOCK_BYTES & 7) == 0,
       "KEY_BYTES and BLOCK_BYTES sizes should be N times 8");
_Static_assert(BLOCK_BYTES >= KEY_BYTES * 2,
       "BLOCK_BYTES should be greater or equal to 2*KEY_BYTES");
_Static_assert((KEY_BYTES & (KEY_BYTES - 1)) == 0,
       "KEY_BYTES must be a power of two");
_Static_assert((BLOCK_BYTES & (BLOCK_BYTES - 1)) == 0,
       "BLOCK_BYTES must be a power of two");

/* ************************************************************************** */

#if 0 //RAF
#define _rotl32(_w, _n) (_w)
#define _rotl64(_w, _n) (_w)
#define KS_RANGE_MR_E (_mr_e % (BLOCK_BYTES-sizeof(_mr_e)))
#define __ks_rand_p64__ (*(volatile uint64_t *)&ks[KS_RANGE_MR_E])
#else
#define _rotl32 rotl32
#define _rotl64 rotl64
#endif

#ifdef _DO_QUICK
# define _USE_MCPY
# ifndef BY_SHIFT
# define BY_SHIFT 8
# endif
#endif

#ifndef  BY_SHIFT
# define BY_SHIFT 5
#endif

#if ( BY_SHIFT & 0x03 )
# pragma message "voluntary unaligned memory access"
#endif

_Static_assert((BY_SHIFT >= 0 && BY_SHIFT <= 8),
       "BY_SHIFT must be set between 0 and 8");

static ALWAYS_INLINE __attribute__((hot))
void xoring_initkey(uint8_t *ks, uint8_t *key)
{
    /*
    * RAF: since the XORing is deterministic in ks (almost in output), using a
    *      scrambler based on the jittering already collected is suggested here.
    *      The MTBL hashing with nS varying multiplicative constants can help.
    */
    //RAF: voluntary unaligned memory access, when the platform support it
    #define KEY_MSK(_i) (_i & (KEY_BYTES-1))
    #define BLK_MSK(_j) (_j & (BLOCK_BYTES-1))
    #define vpr64_t(_k) (*(volatile uint64_t *)(_k))
    register size_t j = 0, i = 0;
    if (BY_SHIFT) vpr64_t(&key[KEY_BYTES]) = vpr64_t(key); // tail set
#ifdef _USE_MCPY
    //RAF: more conservative and faster approach for updating the ChaCha20's key
    static const size_t   s = 0;
    __builtin_memcpy(key, ks, KEY_BYTES);
    for (                 i = KEY_BYTES ;
#else
    static const size_t   s = BY_SHIFT  ;
    for (                               ;
#endif
         i < BLOCK_BYTES; i += sizeof(uint64_t)
    ) {
        vpr64_t( &key[KEY_MSK(i) + s] ) ^=
          ~_rotl64( vpr64_t( &ks[BLK_MSK(i)] ),
            _mr_e & (1ULL << BLK_MSK(j++)) ? 17 : 7 );
    //RAF: conditional rotation on entropy internal states bits creates branches
    }
#ifdef _USE_MCPY
    if (BY_SHIFT) vpr64_t(key) ^= vpr64_t(&key[KEY_BYTES]); // head restore
#else
    if (BY_SHIFT) vpr64_t(key)  = vpr64_t(&key[KEY_BYTES]); // head restore
#endif
}

/* ************************************************************************** */

int main(int argc, char *argv[])
{
    /*
    * RAF: the ChaCha20 CSPRNG is kept feeded of entropy by uChaos functions.
    *      Under this PoV, uChaos conduits entropy within the ChaCha20 engine
    *      while it provides a constant 64-to-512 bitflow of randomness, which
    *      by its own intrinsic properties, doesn't require whitening.
    */
    int status = 0;
    uint64_t ALGNED t_ns = 0;
    uint64_t ALGNED noob = 0;
    uint8_t  ALGNED out[BUF_SIZE];
    uint8_t  ALGNED ks[BLOCK_BYTES]  = {0};
    //RAF: +n for unaligned access, and 8 for a whole word exchange head<->tail
    uint8_t  ALGNED key[KEY_BYTES + 8] = {0};

    _Static_assert(sizeof(key) >= sizeof(archul_t) * EBUF_ITEMS,
           "sizeof(key) should be sizeof(archul_t) * EBUF_ITEMS minimum");

    //RAF: init the entropy collector system, just calling the nS time reading
    collect_entropy();                                                          // init

    len64_t x = headprt_n_getsize(argc, argv, 0);
    uint32_t argn = x.v.argn ? x.v.argn : x.u64 ;
    if(!argn) return 0;

    //RAF: multiplication for murmul2 added to 1E-3 decouple interleaved streams
    __djb2_seed ^= (uint64_t)murmul2 * _get_30ns2_time();                       // note
    //RAF: provide a stochastic CPU/RAM jittering initial state for PRNG engine
    __init4_djb2tum((archul_t *)key, EBUF_ITEMS);  // key init
    noob = __djb2_seed;                           // noob init

    //RAF: the first call init, the second observes the delay between the twos
    collect_entropy();                                                          // +ent

    while(x.v.ncyl--) {
      for (uint32_t n = argn; n;) {
        uint32_t towrite = 0;
        for(; towrite < BUF_SIZE; towrite += BLOCK_BYTES)
        {
    //RAF: use the last nS timestamp as ChaCha20 counter, while {ks,noob} is set
            t_ns = _get_30ns2_time();
    //RAF: here ChaCha20 works as a (CS)PRNG engine, providing a stream of data
            chacha20_block(key, ks, t_ns, noob);
    //RAF: data are copied to be towrite in output, no whitening is necessary
            __builtin_memcpy(out + towrite, ks, BLOCK_BYTES);
    //RAF: entropy injection, within the hot cycle, updates noob by XOR mixing
    #ifdef _USE_FNCS
            noob ^= urnd_emix();                                                // injt
    #else
            _mr_e = nano2rnd(_mr_e, ~t_ns);
            noob ^= _mr_e;                                                      // injt
    #endif
    //RAF: the ChaCha20 key is generated by XORing the entropy added ks buffer
            xoring_initkey(ks, key);
    //RAF: close the hot cycle resetting t_ns and call for an isolation barrier
            _secure_wipe_v(t_ns);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
        }
    //RAF: side channeling can leak the writing pause, not the entropy injection
        towrite = min_t(uint32_t, argn, towrite);
        if (write_full(STDOUT_FILENO, out, towrite) < 0)                        // outp
        {
            perror("ERR> write stdout");
            status = EXIT_FAILURE;
            goto ending;
        }
        n -= towrite;
      }
    }

ending:
    // RAF: internal state are zeroed before exit(), prevents leaking secrets
    _secure_wipe_v(_get_30ns2_ts);
    _secure_wipe_v(_urnd_entr);
    _secure_wipe_v(noob);
    _secure_wipe_b(key);
    _secure_wipe_b(out);
    _secure_wipe_b(ks);

   return status;
}

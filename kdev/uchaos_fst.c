/*
 * uchaos_seq.c - Character sequencer for uchaos-based jitter hashing
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 # define VERSION "v0.4.4" // version definition moved in uchaos_fst.h
 *
 * Compile with:
 *   CFLAGS="-s -g0 -O1 -Wno-format-extra-args -I../usrl"
 *   CFLAGS="$CFLAGS -mavx2 -flto -falign-functions=32"
 *   cc $CFLAGS -D_USE_FNCS     umkaos.c -o umkaos && ./umkaos
 *   cc $CFLAGS -D_USE_MTBL     umkaos.c -o umkaos && ./umkaos
 *   cc $CFLAGS -D_USE_MLTP     umkaos.c -o umkaos && ./umkaos
 *   cc $CFLAGS -DMLTP_SZE=128  umkaos.c -o umkaos && ./umkaos
 *   ./umkaos > uchaos_tbl.h
 *
 *   CFLAGS32="-static -m32 -march=i486 -mtune=generic -mno-avx2 -mno-sse3"
 *   CFLAGS32="-mno-sse2 -mno-sse -mno-avx -D_USE_FNCS uchaos_seq.c $CFLAGS32"
 *   cc $CFLAGS -D_USE_MLTP $CFLAGS32   umkaos.c -o umkaos32 && ./umkaos32
 *
 * Functions tests:
 *  px() { echo "px n:$1" >&2; eval parallel -uj$1 "'$2'" ::: {1..$1}; }
 *  px 4 "./umkaos 20 2>&-" | ent
 *  px 8 "./umkaos 25 2>&-" | dd bs=1M of=/dev/null
 *  px 4 "./umkaos 34 2>&-" | ../prnd/RNG_test stdin64
 *
 *******************************************************************************
 * TESTING
 *
 * px() { echo "px n:$1" >&2; eval parallel -uj$1 "'$2'" ::: {1..$1}; }
 * gx() { px $1 "./ucseq 30" & px $1 "./uckaos $((1<<19))"; }
 *
 * Speed test:
 *   px 8 "./umkaos 26" | dd bs=1M of=/dev/null
 *
 * Random test:
 *   px 4 "./umkaos 34" | ../prnd/RNG_test stdin64
 *
 * Mixed test:
 *   gx 4 | ../prnd/RNG_test stdin64
 *
 *******************************************************************************
 * RESULTS (on v0.2.0, w -O3)
 *
 * px 8 "./umkaos $((1<<30))" | dd bs=1M of=/dev/null
 * px n:8
 * ^C
 * 3806811648 bytes (3.8 GB, 3.5 GiB) copied, 4.57474 s, 832 MB/s !! 4/3 bc wo/m
 *
 * px 8 "./umkaos 26" | dd bs=1M of=/dev/null
 * px n:8
 * 2147483648 bytes (2.1 GB, 2.0 GiB) copied, 3.51551 s, 611 MB/s !! 4/4 cpu w/m
 *
 * px 4 "./umkaos 34" | ../prnd/RNG_test stdin64
 * px n:4
 * RNG_test using PractRand version 0.96
 * RNG = RNG_stdin64, seed = unknown
 * test set = core, folding = standard (64 bit)
 *
 * length= 512 megabytes (2^29 bytes), time= 6.2 seconds
 *   Test Name                         Raw       Processed     Evaluation
 *   [Low16/64]BCFN(2+2,13-3U)         R=  +9.0  p =  4.5e-4   unusual
 *   ...and 212 test result(s) without anomalies
 *
 * length= 128 gigabytes (2^37 bytes), time= 2037 seconds
 *   no anomalies in 320 test result(s)
 *
 * length= 256 gigabytes (2^38 bytes), time= 3935 seconds
 *   no anomalies in 332 test result(s)
 *
 * px 4 "./umkaos 20" | ent
 * px n:4
 * Entropy = 7.999989 bits per byte.
 *
 * Chi square distribution for 16777216 samples is 256.94, and randomly
 * would exceed this value 45.41 percent of the times.
 *
 * Arithmetic mean value of data bytes is 127.5339 (127.5 = random).
 * Monte Carlo value for Pi is 3.140727315 (error 0.03 percent).
 * Serial correlation coefficient is -0.000024 (totally uncorrelated = 0.0).
 *
 *******************************************************************************
 *
 * CHANGES (in v0.2.6, w -O3)
 *
 * Speed from 610 MB/s to 550 MB/s which is a -10% because endogenous robustness
 * px 4 "./umkaos 34" | ../prnd/RNG_test stdin64: passed 256 GB with no warnings
 * px 4 "./umkaos 20" | ent: 7.999989, 257.42, 44.58%, 127.492, 0.03%, -0.000071
 *
 * CHANGES (in v0.2.7, w -O3)
 *
 * nano0rnd() introduced for code maintenance (1pt), it regains.  590 MB/s (-4%)
 *
 * CHANGES (in v0.4.0, w -O3)
 *
 * get_30ns2() fills the gap, adds scramble and mem::barrier.     576 MB/s (-6%)
 *
 * CHANGES (in v0.3.3 w/ -D_USE_MTBL -O3)
 *
 * It uses a 64 bytes table, speed from return at full throttle   605 MB/s (-1%)
 * px 4 "./umkaos 20" | ent: 7.999990, 221.20, 93.80%, 127.512, 0.01%, -0.000031
 *
 * CHANGES (in v0.3.4 w/ -D_USE_MLTP -O3)
 *
 * It uses a 128 combs table, speed from return at full throttle  602 MB/s (-1%)
 * px 4 "./umkaos 20" | ent: 7.999990, 256.92, 45.44%, 127.506, 0.00%, -0.000173
 *
 * CHANGES (in v0.4.0 w/ -D_USE_MLTP -O3)
 *
 * It uses a 64 combs table, speed from return at full throttle   642 MB/s (+5%)
 * px 4 "./umkaos 20" | ent: 7.999990, 231.51, 85.18%, 127.520, 0.02%, -0.000294
 *
 **************************************************************************** */

#ifndef UCHAOS_SEQ_C
#define UCHAOS_SEQ_C

#include "uchaos_seq.h"

/* RAF: a fence here, before delivery the hashed word, coupled with the
 * barrier at the end of the time counter (raw reading) allows some
 * degree of instructions reordering but prevents arbitrary reordering
 * across these two boundaries. Hence, also the raw read can jitter.
 */

#if defined (_USE_MM4W) || defined (_USE_MM3W)
# undef  VERSION
# include "uchaos_dev.h"
# pragma message "Using murmux3() as whitening hash"
# define white_hash(x)  murmux3(M_({ asm volatile("" : "+g"(x)); x; }), 0)
# define _comb32make(x) comb32make(x)
#else
# define _comb32make(x) comb32make(x)
# define white_hash(x)          M_({ asm volatile("" : "+g"(x)); x; })
#endif
# define archul_t uintptr_t

#ifdef _USE_RAW_CLOCK
# ifdef CLOCK_MONOTONIC_RAW
//RAF: raw clock source, no adjtimex
# define _CLOCK_MONO CLOCK_MONOTONIC_RAW
# else
# warning ("CLOCK_MONOTONIC_RAW undefined, fallback")
# endif
#endif

#ifndef _CLOCK_MONO
//RAF: previous setting, or fallback
#define _CLOCK_MONO CLOCK_MONOTONIC
#endif

#ifdef _B_ERRVRB
# define ERROR 1
#else
# define ERROR 0
#endif

/* ************************************************************************** */

ALWAYS_INLINE static
uint32_t comb32make(
  register uint32_t r) {
#if USE_MLTP
  register uint32_t n =
                MLTP_SZE;
  register uint8_t *p =
        (uint8_t *) mltp;
  r ^= (r >> 7)^(r >>14);
  r ^= (r >>21)^(r >>28);
  p +=  r & (n - 1)     ;
  return *(uint32_t *)p ;
#else
  register uint32_t n, m;
  n = TABLESZE; m=0; do {
    register uint32_t i ;
    r  = rotl5(r)       ;
    i  = r & 0x0f       ;
    n -= TABLESZE >>2   ;
    i  = table[n + i]   ;
    m |= i << (n >>1)   ;
  } while(n)            ;
  return  m             ;
#endif
}
//RAF: 3bit, 4bit, 5bit, 4bit
// m0:    0     5    10    15 -->  +0
// m1:   20    25    30    35 -->  20  25  30  +3
// m2:   40    45    50    55 -->  +8
// m3:   60    65    70    75 -->      +1  +6
// m4:   80    85    90    95 -->          -4  -1
// m5:  100   105   110   115 -->  +4  +9
// m6:  120   125   130   135 -->  -8  -3  +2  +7
// m7:  140   145   150   155 --> +12
//   :  160                   -->  +0  repetition
uint32_t urnd_comb(
  register uint32_t r) {
  return comb32make(r) ;
}

# define _getns2_ts ts
static __thread struct timespec _getns2_ts;
#define ONEBLN 1000000000ULL
static ALWAYS_INLINE
uint64_t _getns2_time(void) {
  return (uint64_t)ts.tv_nsec
       | (uint64_t)ts.tv_sec * ONEBLN;
}

// RAF: this function is used only here, and its prototype
// consistency isn't relevant: returns 64 for the caller.
__attribute__((hot))
static ALWAYS_INLINE
uint64_t   getns2(void)    {
  static __thread
           uint32_t  t = 0 ;
  register uint32_t ct, dt ;
  // RAF: systems with clock counters than nS but same API
  // will make this code fail. However, it is better than
  // it fails rather than trying to address unknown cases.
  // Especially because nS or uS or mS do not matter apart
  // from a right shift, as long as there is some entropy
  // leaking by the LSB timings. Otherwise, deterministic.
  if(clock_gettime(_CLOCK_MONO, &ts)) {
    if(ERROR) perror("clock_gettime() failure");
    exit(-4);
  }
  // RAF: 2^30 -1BLN = 74M, but +2 bits & setdata()
  // cannot influence the nanornd() 0-init anymore.
  ct = ( (ts.tv_sec & 3) << 30 ) | ts.tv_nsec  ;
  dt =  ct - t            ; // this dif can skew (1)
   t =  ct                ; // save the previous (2)
 #if 0
  dt = (dt & 0xffff) << 10; // it closes the gap
  ct += dt                ; // sum always < 2^30 (a)
                            // and scrambles LSB
  ct ^= dt << 4           ; // 2^(16+14)-1 = 67M (b)
 #else
  dt = (dt & 0xffff) << 14; // it closes the gap
  ct = (dt ^ ct) + dt     ; // and adds scramble (c)
 #endif
  // when using time as multiplier, it is nice to
  // fill-up the range uncovered by 2^30 and 1BLN.
  // LSB drive stochastics, who can control them?
  // a) static __thread t: memory write poisoning
  // b) LSB from clock_gettime(): easy to tamper!
  // both leave unchanged the two MSB at 2^30 31.
  // c) same concept but it avoids MSB poisoning.
  // 1: a feature than a bug; 2: jitters need dt.
  return ct;
}
# undef ts
# define _get_30ns2_ts   _getns2_ts
# define _get_30ns2_time  getns2

/* RAF: barrier here prevents caching skew and potentially
 * pathological concentration by arbitrary cache reordering.
 * However, these phenomena aren't systematic but random.
 * Hence, they constitute welcoming deviations from triviality.
 * While pathological issues can easily skip using a variable
 * defined volatile which is involved in the hot-loop, like
 * urnd_mr_t, the union typedef defined in the .h -- However,
 * from the PoV of those are in need to review the code and
 * certify its functioning. These "deviations" are an "issue"
 * to justify rather than a feature like a stochastic Easter
 * egg surprise. Finally, it is worth noting that simplicity
 * is not trivial, it is the ultimate sophistication, instead.
 */

#if defined(__i386__)
  static inline uint64_t raw_rdtsc(void) {
      register  uint32_t lo, hi;
      asm volatile (
          "rdtsc"
          : "=a" (lo), "=d" (hi)
          :
          : "memory"
      );
      asm volatile("" : "+g"(lo));
      return ((uint64_t)hi <<32) | lo;
  }
#elif defined(__x86_64__)
  static inline uint64_t raw_rdtsc(void) {
      register uint64_t      wd;
      asm volatile (
          "rdtsc"
          : "=A"            (wd)
          :
          : "memory"
      );
      asm volatile("" : "+g"(wd)) ;
      return                 wd   ;
  }
#elif defined(__aarch64__)
  static inline uint64_t raw_rdtsc(void) {
      register uint64_t      wd;
      asm volatile("isb; mrs %0, cntvct_el0"
                      : "=r"(wd) :: "memory");
      return                 wd   ;
  }
#else
# define raw_rdtsc() ( e = rotl64(e, 7))
#endif

// RAF: since the CPU jittering already shown its validity
// and its performance, keeping it out the generation makes
// sense in the quest of challenging the RAM access jitters.
#define tns2 raw_rdtsc   // redefinition can include vvv
#define sched_yield_ns() M_({ register uint32_t _t = getns2(); \
        sched_yield();  asm volatile("" : "+g"(_t)); getns2(); })

// RAF: each time sched_yield() returns a high-resolution
// timestamp (nS, potentially when HW support it) is taken
// and the difference is made from the previous one, but
// the best choice is after the introduction of TSC read,
// which removed previous HT readings, is to evaluate the
// delay introduced by the scheduler and make a difference
// among delay in such a way we can have the jitters again.

static ALWAYS_INLINE
uint64_t nano0rnd(
register uint64_t e,
register uint64_t t)  {
  e = (e&2) ? e : ~e  ; // >1 w/ endogenous bi-furcation
  return t ^ (e * ~t) ; // et robustness by t-complement
}

static ALWAYS_INLINE
uint64_t nano1rnd(
register uint64_t e)  { // used during "e" warming phase
  register uint64_t t ;
  t = sched_yield_ns(); // jt
  return nano0rnd(e,t);
}

/*
 * RAF, 2026-12-29 about using registry access instead of nanoseconds
 *
 * Currently it does 128 __rdtsc(), 1 clock_gettime() and 1 sched_yield()
 * for each 512 bytes output cycle, with a throughput of 160 MB/s (circa):
 * (2^27 + 2^25) / 2^9 = 2^18 + 2^16 @1GHz --> 2^(30-18) = 2^12 (3K circa).
 * Each 512B cycle counts for an average of 3K clock beats, which are about
 * 24 beats for each __rdtsc() cycle. Only the least significant 5 bits are
 * changing between two __rdtsc() calls and 12 bits in the whole 512B cycle.
 * Under this assumption, in t = (m<<N) ^ tns2() the N >= 4 and N <= 12, for
 * which N=8 seems a good choice and, considering XOR, N=4 the conservative.
 *
 */
// RAF: here m is a "comb" 32bit multiplier constant made
// of bytes with 3 to 5 bits of the same kind and a good
// bit alternation, in which "111" or "000" are forbidden.
static ALWAYS_INLINE
uint64_t nano2rnd(
register uint64_t e,
         uint64_t m)  { // used during gen/consume cycle
  register uint64_t t ;
  t = (m << 4) ^tns2(); // mt (raw timestamp reading)
  return nano0rnd(e,t);
}

static ALWAYS_INLINE
uint64_t nano3rnd(
register uint64_t e,
         uint32_t *m,
         uint32_t *r) {
  register uint64_t x ;
  *r = x = e^(e >> 32);
   e = (~e) ^ rotl5(x);
  *m =  _comb32make(x);
   e = nano2rnd(e, *m);
  return white_hash(e);
}

////////////////////////////////////////////////////////////////////////////////
#ifdef _USE_FNCS

__thread urnd_mr_t _urnd_entr;

__attribute__((hot))
static ALWAYS_INLINE
uint64_t nano4rnd(
register uint64_t e)  {
  register uint64_t x ;
  x =   e  ^ (e >> 32);
  e = (~e) ^  rotl5(x);
  x =   _comb32make(x);
  e =   nano2rnd(e, x);
  return white_hash(e);
}

__attribute__((hot))
void urnd_eclt(void) { _mr_e = nano1rnd(_mr_e); }

__attribute__((hot))
uint64_t urnd_emix(void) {
  _mr_e = nano4rnd(_mr_e);
     // RAF: single 64 bit var design is for x86_64
    // and it should be challenged on big-endian or
   // 32bit architectures against be right and faster
  return white_hash(_mr_e);
}

#endif
/* /////////////////////////////////////////////////////////////////////////////
 *
 * The stuff that was here, has been moved in umkaos.c
 *
 * /////////////////////////////////////////////////////////////////////////////
 */

#endif // UCHAOS_SEQ_C

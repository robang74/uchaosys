/*
 * uchaos_dev.h - Character device for uchaos-based jitter hashing
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 */

#ifndef UCHAOS_DEV_H
#define UCHAOS_DEV_H
/*
#undef M_
#undef abs_t
#undef min_t
#undef max_t
#undef align_t

#define M_(x) __extension__ (x)
*/
#define DRIVER_VERSION "0.7.2"

#include "uchaos_lib.h"

/* RAF: barrier here prevents caching skew and potentially
 * pathological concentration by arbitrary cache reordering.
 * However, these phenomena aren't systematic but random.
 * Hence, they constitute welcoming stochastic deviations.
 * While pathological issues can easily skip using a variable
 * defined volatile which is involved in the hot-loop, like
 * the indexes i,j that we can find in djb2tum() -- However,
 * from the PoV of those are in need to review the code and
 * certify its functioning. These "deviations" are an "issue"
 * to justify rather than a wishful feature.
 */
#ifdef __KERNEL__ //////////////////////////////////////////////////////////////

  #if defined(_USE_RAW_CYCLES) || !defined(MODULE)
    /*
     * Fencing isn't optional here, otherwise unreliable values displaying
     */
    #if defined(CONFIG_ARM64)
      #define USE_RAW_CYCLES 1
	    #include <asm/sysreg.h>
	    #define __early_raw_cycles ({ u64 val; \
		    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(val)); val; })
    #elif defined(CONFIG_X86_64)
      #define USE_RAW_CYCLES 1
		/*
		 * Ignoring rdtscp is fine, supposing uchaos seeds the crng only
		 */
	    #define __early_raw_cycles ({ u64 val; \
		    asm volatile("lfence; rdtsc; shl $32, %%rdx; or %%rdx, %%rax" \
			    : "=a"(val) : : "rdx"); val; })
    #elif defined(CONFIG_RISCV_TIMER)
      #define USE_RAW_CYCLES 1
	    #define __early_raw_cycles ({ u64 val; \
		    asm volatile("fence; rdtime %0" : "=r"(val)); val; })
    #endif
  #endif
  #ifndef USE_RAW_CYCLES
    #define USE_RAW_CYCLES 0
    #define get_time_ns() ({ u64 _t=ktime_get_ns(); \
      asm volatile("" : "+g"(_t)); _t; })
  #else
    #define get_time_ns() __early_raw_cycles
  #endif
  #define __THREAD

#else  // USER LAND ////////////////////////////////////////////////////////////

  #include <time.h>
  #include <stdint.h>
  #include <stdbool.h>
  #include <sys/mman.h>
  #include <unistd.h>
  #include <sched.h>
  #include <stdio.h>
  #include <stdlib.h>
  #include <string.h>

  # include "getnanos.h"
  #define get_time_ns get_nanos

  #define u8  uint8_t
  #define u16 uint16_t
  #define u32 uint32_t
  #define u64 uint64_t
  #define atomic_t bool
  #define ATOMIC_INIT(a) (a)
  #define VERSION DRIVER_VERSION
  #define printk(fmt, ...) fprintf(stderr, fmt, ##__VA_ARGS__)
  #define get_time_ns get_nanos
  #define cpu_relax sched_yield
  #define signal_pending(a) (a)
  #define prtkinfo printk
  #define current false
  #define GFP_KERNEL 0
  #define USE_RAW_CYCLES 0 // Always undefined in userland
  #define kfree free

  static int32_t min_delta = 3;
  static int32_t init_runs = 7;
  static int32_t loop_mult = 1;

  extern char __executable_start;
  #define _printk (&__executable_start)
  #define PAGE_SIZE sysconf(_SC_PAGESIZE)

  static inline unsigned get_order(uint32_t len) {
    unsigned i = 0;
    uint64_t n = (len + PAGE_SIZE - 1) / PAGE_SIZE;
    if (n > 1) for(n--; n > 0; n >>= 1) i++;
    return i;
  }

  static inline void *zmalloc(size_t len) {
    void *p = malloc(len);
    if(p) __builtin_memset(p, 0, len);
    return p;
  }
  #define kzalloc(a,b) zmalloc(a)

  #define __get_free_pages(a,b) mmap(NULL, (size_t)PAGE_SIZE << b, \
              PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0)
  #define __THREAD __thread

#endif /////////////////////////////////////////////////////////////////////////

#define AB  (4 + (sizeof(void *) >> 2))
#define ABL (AB-3)         //  2 or  3
#define ABN (1<<AB)        // 32 or 64
#define ABX (ABN-1)        // 31 or 63
#define ABx ((ABN>>1)-1)   // 15 or 31
#define ABy ((ABN>>2)-1)   //  7 or 15
#define ABz ((ABN>>3)-1)   //  3 or  7

#define HASHSIZE (ABN >> 3)
#define MAX_INPUT_SIZE (4096 << 1)
#define KBUFSIZE (MAX_INPUT_SIZE + HASHSIZE)
#define EBUF_ITEMS  4
#define rot1       47ULL
#define rot2       17ULL
#define rot3       13ULL
#define rot4        5ULL

#ifdef _USE_MTBL
  #pragma message  ("USE_MTBL active w/ table size MLTP_SZE elements")
  #define USE_MTBL 1
  #ifndef MLTP_SZE
    #include "uchaos_tbl.h"
  #endif
  #define USE_FIX_MLTPLR 0
  #define MLTP_MSK   (MLTP_SZE-1)
  #define MLTP64(n)  (*(u64 *)(((u8 *)mltp) + ((n) & MLTP_MSK)))
  #define HASHSEED   ( (rot4<<24) | (rot3<<16) | (rot2<<8) | rot1 )
  #define murmul1    MLTP64(z ^ rot1)
  #define murmul2    MLTP64(0 ^ rot2) // RAF: perculiar one, fixed at 17
  #define murmul3    MLTP64(w ^ rot3)
  #define murmul4    MLTP64(t ^ rot4)
#else
  #define USE_MTBL 0
  #define HASHSEED 14695981039346656037ULL // FNV-1a
  //                 0xCBF29CE484222325ULL // FNV-1a
  #define murmul1    0xff51afd7ed558ccdULL
  #define murmul2    0xc4ceb9fe1a85ec53ULL
  #define murmul3    0x9E3779B9045d9f3bULL
  #define murmul4    HASHSEED
#endif

#define dtskew(x) (!x || (x)>>28) // 2^29 is the biggest 2^n before 1E9
#define ONESEC msecs_to_jiffies(1 << 10)
#define getprmx16(w) (rot4 + (((w) & ABy) << 1))

/*
#define   abs_t(t, x   ) M_({ t _x = (x);             (t)((_x <  0) ?-_x:_x); })
#define   min_t(t, x, y) M_({ t _x = (x); t _y = (y); (t)((_x < _y) ? _x:_y); })
#define   max_t(t, x, y) M_({ t _x = (x); t _y = (y); (t)((_x > _y) ? _x:_y); })
#define align_t(t, x   ) M_({ uintptr_t _m = sizeof(t) -1; \
                                    (typeof(x))(((uintptr_t)(x) + _m) & ~_m); })
*/
/* RAF: memory alignment everywhere!
 *
 * Memory alignment prevents jittering in accessing it. Which is good for
 * a common application but WHY preventing jittering by a code that is aiming
 * collecting it to conduit entropy in output? Exactly for this very reason!
 *
 * The aim of uChaos, which is based on its paradigm shift, is based on let
 * the hardware CPU/RAM flow and mix into the output stream to randomise it.
 * While the process or the final hashing is in charge of whitening it, to
 * provide just flat noise.
 *
 * Under this perspective, its functioning should run as smooth as possible
 * and the un-aligned readings are made on purpose, not by chance because
 * a compiler or another, an optimisation or another, has been chosen.
 *
 * In fact, uChaos TRNG is expected to work as a deterministic mechanisms
 * and its output gently degraded to a PRNG (aka deterministic chaos) when
 * the CPU/RAM hardware ceased to be a source of stochastic entropy.
 *
 * In short: uChaos don't create chaos, it delivers it.
 *
 * uChaos implementation avoid in any manner to mess up things rather than
 * applying a deterministic operations on data in which entropy from the HW
 * jittering which has been on purpose observed, mixing it in whatever junk
 * that iterations do, and whitening the whole by a non-cryptographic hash.
 *
 *                            +---------+
 *     In(d0..dn, t0..tn) --> | CPU/RAM | --> Out(d'0..d'n, t'0-->t'n)
 *                            +---------+
 *
 * Modern CPU/RAM hardware is deterministic in Input / Output but they aren't
 * totally deterministic in terms of time of deliver (t'a-ta) is not constant
 * the average time ΔT is the latency (or processing time) and the variations
 * are spread into a range (jittering) for which (t'a-ta) = <ΔT> ± δt. Hence,
 * removing the average <AT> on the same operation, it remains δt-jittering.
 *
 * Under this PoV, more stable is the <AT>, more reliable and fined grained
 * can be observable the δt-jittering. Combined with a high-resolution timer
 * which usually is available on modern system (monotonic nS time) the amount
 * of entropy that can be injected into a PRNG datastream is relevant.
 *
 * How much relevant? Consider that removing the first XOR and zeroing the
 * least 29 significative bits (about half of entropy due to the initial non
 * uniformity of time difference, by construction) the remaining is enough
 * to allow the whitening hash to provide a enough stochastics in output.
 *
 * The last is THE claim, because we have no clue about how to separate what
 * is stochastics randomness from a deterministic PRNG for which we do not
 * know the initial seeding. uChaos resolves providing a clear transparent
 * view about its internals and "secrets seeding" (none). In principle, and
 * in practice the dilemma is about "cutting off" the entropy contribute.
 */

typedef u64 __attribute__((aligned(HASHSIZE))) archul_t;

#define ABL_ALIGN(x) align_t(archul_t, x)

static __THREAD archul_t *kbuf = NULL; // Stack allocation, one char device only
static __THREAD archul_t *kbufptr = NULL;

/*
 * ABOUT CODE INVARIABILITY: among different optimisation levels than the current:
 *
 * objdump -d kdev/uchaos_dev.ko | grep -E "rotlbit|knuthmx|murmux3"
 * 0000000000000000 <knuthmx>:
 *
 * with -O2 (current) only knuthmx remains a function, while others two are inlined.
 * Forcing the always_inline attribute the code porting is more robust and uniform.
 * After this change .ko size shrunk: 17752 --> 17648, .ko.gz: 5382 --> 5350 bytes.
 */

__attribute__((always_inline))
static inline archul_t rotlbit(register archul_t n, u8 c) {
    c &= ABX; return (n << c) | (n >> ((-c) & ABX));
}

/* xxhash.com - Extremely fast non-cryptographic hash algorithm
 *
 * uChaos is designed to be compiled with -O1 not -O3 like XXH3 should. With it,
 * the uChaos increase of performance is relatively small for the low contention
 * scenario in which uChaos is used to work. Moreover the Murmur3 is a quality
 * 10/10 hashing function like xxhash, while xxhash adds much more complication.
 * In short terms: murmur3() is fine, and xxhash makes it shiny by comparison.
 *
 * In fact, xxhash is 10% faster in the best case but 2% in uChaos ideal case.
 * Overall performance isn't 1:1 related with the hashing raw speed but it is
 * the only metric that makes an impact here, thus the only one that matters.
 *
 * Test              Hash None    Hash Mur3     Hash XXH3
 * P1 (One proc)     24.9 MB/s    23.5 MB/s     24.1 MB/s
 * P4 (Parallel 4)   67.8 MB/s    61.2 MB/s     63.4 MB/s
 * P8 (Parallel 8)   64.5 MB/s    58.8 MB/s     60.1 MB/s
 *
 * Compiling the source branch _USE_HASH_NONE we can observe that the hashing
 * generates an overload that might vary between 3% and 11%. This explains
 * why a 8x times faster hash has so little overall impact on performance.
 */
#if   defined( _USE_HASH_NONE )
  #define knuthmx(iw)    ({ archul_t _a=iw; ~_a; })
  #define murmux3(ks, p) ({ archul_t _a=ks; _a^(p); })
#elif defined( _USE_HASH_XXH3 )
  #define XXH_STATIC_LINKING_ONLY
  #define XXH_IMPLEMENTATION
  #define XXH_INLINE_ALL
  #define XXH_NO_STREAM
  #include "xxhash.h"
  #define murmux3(ks, p) ({ archul_t _a=ks; \
      (archul_t)XXH3_##ABN##bits_withSeed((const void *)&_a, HASHSIZE, p); })
  #define knuthmx(ks) ({ archul_t _a=ks; \
      (archul_t)XXH3_##ABN##bbits((const void *)&_a, HASHSIZE); })
#else
  /* NOTE!
   *
   * It is important to note that the generation throughput depends on the last
   * hash which is the bottle-neck of the funnelling the output. In fact, in the
   * middle of the process the almost all of the time is spent in sched-yield().
   *
   * So, far knuthmx() shouldn't be fast, but at the opposite generating some
   * unaligned memory accesses for fostering the chaos. In particular, USE_MTBL
   * implies to read the `murmul3` from a very different index for each call.
   *
   * While maths can evaluate the impact of using tables in hashing instead of
   * magic constant values, the aspect of running specific tailored code on a
   * modern complex CPU/RAM system, is just a practical leverage which can be
   * assessed only by empirical benchmarking, despite the concept is general.
   */
  __attribute__((always_inline))
  static inline archul_t knuthmx(register archul_t iw) {
      register archul_t w = iw, m = murmul3 ;
      w ^= rotlbit(w,  getprmx16(w)) + rot3 ;
      w *= rotlbit(m,  w ^ rot4)     ;
      w ^= rotlbit(w, (w & 2) ? rot1 : rot2);
      return w;
  }
  #if USE_MTBL //RAF: this part remains to investigate deeper (novelty)
  # pragma message  ("USE_MTBL enforces murmul1<=>mul2 anti-collision")
  /*
   * Potentially, murmul1 and murmul2 can collide w/ f = 1/MTBL_SZE (1/64)
   * and the complementing it, isn't necessarly better than do a rotlbit()
   */
  # define murmul1_ M_({ archul_t _m = murmul1; murmul1 != murmul2 ? _m : ~_m; })
  #else
  # define murmul1_   ((archul_t)murmul1)
  #endif
  #ifndef _USE_MM4W
  __attribute__((always_inline))
  static inline archul_t murmux3(register archul_t z, register archul_t p) {
      #if USE_MTBL
      # pragma message  ("USE_MTBL enforces murmul2 oddity by ~complement")
      # define murmul2_ M({ archul_t _m = murmul2; _m & 1 ? _m : ~_m; })
      #else
      # define murmul2_   ((archul_t)murmul2)
      #endif
      z =  p ^ ((z >> (ABx-2)) * murmul1);
      z = (z ^ ( z <<  ABx  )) * murmul2_;
      z =  z ^ ( z >> (ABx+2));
      return z;
  }
  #else
  #pragma message("Using the newer Murmur4 candidate hash")
  /* RAF: from the conservation of the oddity to the parity invariance
   *
   * The 'murmul2' constant should be odd, to preserve the oddity of the factor.
   * When USE_MTBL is set, there is a reasonable chance that 'murmul2' would be
   *
   * even, and this introduces a severe bias on the least significant bits.
   * The most straightforward approach is to read 'murmul2' from the table, check
   * its parity and enforce oddity by logical complement when even. Granted.
   *
   * This will reduce the effectiveness of using tables which already includes
   * complemented pairs. To avoid this shortcoming, it is enough to note that
   * preserve the oddity ((2N) + 1) * A = (2N)A + A is adding A one more time.
   *
   * However, adding A after the multiplication is equivalent to enforcing oddity
   * adding an unit (+1) to the comb-number we should preserve as a factor. So,
   * whatever passing by the complement or the addition, halving the table stays.
   *
   * Also subtraction (2N)-1, is nothing else than a way to enforce oddity, but
   * fortunately XOR is a different story despite providing at bit-level the
   * very same mechanism: (2b) ^ b = (b << 1) ^ b, for each b of the bits-comb.
   *
   * The other pleasant aspects are that it works (where others algebraic and
   * logic operation fail) and when 'murmul2' is a global static odd-constant
   * the GCC optimises the code in a way of ignoring an always false if-else.
   *
   * Once a cyclic ring of constants (Abstract::Whitening in top README.md)
   * has been identified, and the oddity limitation has been worked around,
   * the door is open to prove meaningful statements about avalanche and
   * uniformity for the Murmur3 hash extended and generalised on that ring.
   */
  __attribute__((always_inline))
  static inline archul_t murmux3
    (register archul_t z,
     register archul_t p) {
  /* NEWS:                             TEST:
   *     The running code changed,     - Bad news: wrong code, it drops 29 bits.
   *   and this new (fixed) version    + Good news: it works, despite the loss.
   *  is doing a promising good job.   = Correction: self-XOR in its 1st row.
   */
      z ^= (z << (ABx-2)); //--------> ^ Breaking bad:  z  = (z >> (ABx-2)); #T
      p ^=  z *  murmul1_; //           Original does:  x  = (z >> (ABx-2)); #1
      p ^= (p >> (ABx  )); //<------------------------- p ^=  x *  murmul1 ; #2
      z  =   murmul2 *  p; //          !     Conflating these two oprations,
      z ^= 1&murmul2 ?0:p; //          !     elides x as temporary variable,
      z ^= (z << (ABx+2)); //          !     and changes the way of hashing.
      return z;            //          !     Joke (z >> 29) drops ½ entropy.
  /* AGAIN:
   *  The same very issue can be resolved for 'murmul1' allowing it to be even
   *   by inverting all the bit-shift directions, which grants the 50% oddity.
   *                                    ORIG:
   *  p ^=  z *  murmul1 ; //                           p ^=  z *  murmul1 ; #A
   *  p ^= (p << (ABx  )); //                           p ^= (p >> (ABx  )); #B
   *
   * NOTE:
   *    The "least significant bits" (LSB) are carrying more entropy, usually.
   *   In this case, by leveraging the jitter with a relatively weakly-simple
   *  knuthmx() hash in the middle of the elaboration, it is particularly true.
   */
  }
  #endif /* _USE_MM4H */
#endif

#ifdef _USE_EXTRN_SEED
# define _SKIP_TSMEM_SEED
#endif

#ifdef _SKIP_TSMEM_SEED
# define USE_TSMEM_SEED 0
# define ts_kbufptr     kbufptr
#else
# define USE_TSMEM_SEED 1
# define ts_kbufptr kts.kbufptr
# include "uchaos_mem.h"
#endif

/*
 * ATOMICITY ON A 1CPU vs SMP SYSTEM: the 'loop_failure' flag is read in many
 * places, but wrote in one only: 'volatile' was fine, 'atomic_t' is the way.
 * However also failure_jiff requires multi-thread protection, by 'uchaos_lock'.
 * Because 'uchaos_lock' protects writes, reading a 'volatile bool' is safe.
 * The 'volatile' isn't a SMP memory barrier as we expect but each CPU core
 * cache therefore for the most general implementation 'atomic_t' is the way.
 */
#ifdef _CHK_LOOP_FAIL
static atomic_t loop_failure = ATOMIC_INIT(0);
#endif

/*
 * Every static inline function called in djb2tum will be
 * forced into inlining, regardless of its own attributes.
 */
__attribute__((flatten))
static archul_t djb2tum(archul_t seed, int num)
{
    static __THREAD archul_t dmx = 0, dmn = -1, mavg = 0, ohs = HASHSEED;
#ifdef _PROVIDE_STATS
    static __THREAD u64 nexp = 0, evnt = 0, ncl = 0, tcyl = 0, nhsh = 0;
    static __THREAD archul_t avg = 0, jmn = -1, jmx = 0, javg = 0;
#endif
#ifdef _CHK_LOOP_FAIL
    static __THREAD unsigned long failure_jiff = 0;
#endif
    volatile int i, j = 0; // volatile as current CPU memory barrier in the loop
    register archul_t ent = 0, hsh = ohs; // these two in particular need accel.
    archul_t tns, dlt, dff, ons = 0;
    u8 b0, b1, excp = 0;

#ifdef _CHK_LOOP_FAIL
/*
 * RATIONALE: also flooding the system of printks isn't a good idea, after all.
 * There is not an easy way to fall in this "SYSBUG" but also not an easy way to
 * deal with it because it is not within the coding/logic of this driver's scope.
 */
    if( atomic_read( &loop_failure ) ) {
        if ( time_after(jiffies, failure_jiff + ONESEC) ) {
            failure_jiff = 0;
            atomic_set(&loop_failure, 0);
        } else goto enforcedquit;
    }
#endif

    if( seed ) hsh ^= seed;
    else { ons = ent = 0; } // useless and gcc ignores, unless ons/ent defined static

    if( !ons ) {
        ons = get_time_ns();
        hsh = knuthmx(hsh ^ ons);
    }

    for (i = 0; i < num; i++) {
        if( ent && hsh ) ent ^= rotlbit(ent, getprmx16(hsh));
/* -----------------------------------------------------------------------------
 * WARNING:
 * it might loop forever, because of a BUG rather than falling in a corner case
 * -------------------------------------------------------------------------- */
reschedule:
#ifdef _CHK_LOOP_FAIL
/*
 * RATIONALE: we cannot ignore that in some extreme conditions this code can
 * create a livelock rescheduling for an unlimited number of times. Something
 * exotic like get_time_ns() function pointer was corrupted in a way that it
 * returns always the same value. The expectation is 3-12 range of reschedules
 * for each function cold-call. When 1% might require 100x more, performance
 * is halved and it is a degradation of the service but never a lock. Hopefully,
 * we never see this kind of failure in a production system. In critical systems
 * a lock/hack by get_time_ns() can cost a disaster, not just low-quality entropy
 * or scarcity. Anyway, when get_time_ns() systematically fails much probably
 * other parts of the kernel would create DoS or SysFail in such a way that
 * uChaos will be the least of the issues. Not being a critical one, is enough.
 */
        // 2^10 is a large arbitrary value, don't overlook 'arbitrary' when coding
        if( (++j) >> 10 ) {
            failure_jiff = jiffies;
            #define UCWRN MODULE_NAME ": EMERGENCY ABORT - "
            printk(KERN_ALERT UCWRN "potential infinite reschedule loop!\n");
            if(verbosity)
            prtkinfo("Abort w/ loops=%d,%d kbuf_offset=0x%02lx, jiffies=%lu\n",
                i, j, (unsigned long)kbuf & 255, jiffies);
            atomic_set(&loop_failure, 1);
            // A more drastic way would be unregistering the char device
            goto enforcedquit;
        }
#endif
        /*
         * Immediately after the infinite loop check,
         * hashing stuff is starting with a CPU nap!
         */
        cpu_relax();
#ifdef _PROVIDE_STATS
        nexp++;
#endif
        do {
            tns = get_time_ns();
            dlt = tns - ons;
            if( !dlt ) {                                      goto reschedule; }
            else ons = tns;
        } while( dtskew(dlt) );

        if(dmn == (archul_t)-1) { dmn = dlt;                  goto reschedule; }

        if( dlt < dmn ) {
            dff = dmn - dlt; dmn = dlt;
            ent ^= -dff ^ dmn;
#ifdef _PROVIDE_STATS
            evnt++;
#endif
        } else
        if( dlt > dmx ) {
            dff = dlt - dmn; dmx = dlt;
            ent ^= dff ^ -dmx;
#ifdef _PROVIDE_STATS
            evnt++;
#endif
        } else {
            dff = dlt - dmn;
            ent ^= ~dff ^ dmx;
        }
        if( !dff ) { hsh = knuthmx(hsh);                      goto reschedule; }

        // dff is jittering for the exeption manager activation
        if( dff < (archul_t)min_delta + excp ) {
            excp += 4;                     // excp is accounting vs dff
#ifdef _PROVIDE_STATS
            nexp++;
#endif
        } else {
            // Knuth, based on gold section seeded by 1E-3 ~ 1E-4 event idx
            if( excp ) { hsh = murmux3(hsh, ons); }
            excp = 0;
#ifdef _PROVIDE_STATS
            if( jmn == (archul_t)-1 ) jmn = dff;
            else
            if( dff < jmn ) jmn = dff;
            if( dff > jmx ) jmx = dff;
            avg += dlt; javg += dff;
            ncl++;
#endif
        }

        // Half of the values above and below expected but few around creates
        // uncertanty which affects how ent is calculated but not on average
        // Instead, a trigger by "uncommon" events spawn a ca.10-12bit branch
        // and this detour apports unpredicatbility not just flat-white noise.
        #define MAVG(x) (( tns > (archul_t)min_delta ) ? (x) : ~(x))

        tns  = (u32)(dlt > (archul_t)mavg) ?
		              (archul_t)dlt - mavg :
					  (archul_t)mavg - dlt ;
        ent ^= MAVG(dlt)  <<      ABz      ;     // 1st derivative of time
        ent ^= MAVG(ons)  <<     rot3      ;    // current monotonic time
        ent  = knuthmx(ent ^ MAVG(dff))    ;   // 2nd derivative of time

        b0 = ent & 0x01; b1 = ent & 0x02;
        hsh = ( hsh << (4 + (b0 ? b1 : 1)) ) + (b1 ? -hsh : hsh);
        hsh ^= rotlbit( hsh ^ MAVG(tns), getprmx16(ent >> 2) );

        // Moving average, where (mavg * 255) = (mavg + 256 - mavg) but faster
        mavg = ((mavg << 8) - mavg + dlt) >> 8;
    }
#ifdef _PROVIDE_STATS
    nexp -= num;
    tcyl += num;
#endif

/*
 * RATIONALE: if 'goto enforcedquit' is enforced, the system is probably done
 * and near an imminent collapse but this wouldn't allow to creates a DoS here
 * rather than a soft-degradation of the service quality like doing LCG as RNG.
 */
#ifdef _CHK_LOOP_FAIL
enforcedquit:
#endif
    ent = hsh;                             // forget the entropy mixed in hash
    hsh = murmux3(hsh, ohs);               // whitening the hash before deliver
    ohs = ent;                             // keep the hashing internal state

/*
 * RATIONALE: preserving ohs and some other static variable is necessary while
 * in general the variables values is better to reset them for avoid leaks.
 * A more robust solution is using the -ftrivial-auto-var-init=zero by gcc.
 */
    ons = ent = tns = b0 = b1 = 0;         // zeroing for safety before return
    dlt = dff = excp = i =  j = 0;         // i,j as volatile do memory barrier
                                           // unfortunately compiler can skip.

#ifdef _PROVIDE_STATS
    nhsh++;
#endif
    return hsh; // to clean this value after return, a pointer should be used
}

static inline ssize_t _unprotected_interuptible_kbuf_fill(size_t len) {
    archul_t *p = __builtin_assume_aligned(kbuf, 8);
    size_t sent;

    if ( !len ) return 0;

    len = (size_t)ABL_ALIGN( len );
    len = min_t(size_t, len, MAX_INPUT_SIZE);

    // Continuous loop to fill the user-requested buffer size
    for (sent = 0; sent < len; sent += HASHSIZE) {
        // Check for signals to remain non-blocking/interruptible
        if (signal_pending(current))
            break;
        *p++ = djb2tum(HASHSEED, loop_mult);
    }

    return sent;
}

/* mur3sum engine for deterministic non-cryptographic hashing
 *
 * Notice that replacing get_time_ns() with a 64bit read from a file, and
 * disabling the USE_TSMEM_SEED initialisation, it works as a mur3sum, an
 * applet that given a file provides a non cryptographic hash like md5sum
 * but faster. The shortcoming is having just 64 or 32 bit in output which
 * requires to port it in 128, 256 or 512 advanced ASM registry operations
 * or for back compatibility with older/tinier CPUs wrap it around a logic
 * that splits the input in a way the predetermined hash size is granted.
 * Both the strategies can be engaged at the same time starting N light
 * threads to elaborate a file long enough to make the multithreading
 * setup O(1) negligible compared with the elaboration time O(size/N).
 */
#ifdef  _USE_EXTRN_SEED //RAF, TODO: this part should be simplified!!!
static /* __thread */
#define  __djb2_seed_set(_x) do { __djb2_seed = _x; } while(0)
uint64_t __djb2_seed = 14695981039346656037ULL,
  *__init4_djb2tum_extern_pseed = &__djb2_seed;
#endif
static inline int __init4_djb2tum(archul_t *ebuf, int nents) {
#ifdef _USE_EXTRN_SEED
    archul_t *pseed = __init4_djb2tum_extern_pseed;
    #define _djb2_seed *pseed
#else
    archul_t _djb2_seed = ((uint64_t)murmul2 * get_time_ns()) ^ HASHSEED;       //x4cha8t
    #if USE_TSMEM_SEED
    kbuf = kts_mempages_zalloc();
    _djb2_seed = (!kbuf)  ? knuthmx(_djb2_seed) : kbufptr_mseed(get_time_ns());
    #else
    kbuf = NULL;
    _djb2_seed =            knuthmx(_djb2_seed) ;
    #endif
#endif
    // RAF: !overflow, 7*63 max
    _djb2_seed = djb2tum(_djb2_seed,  loop_mult * init_runs);
    if(!kbuf) {
      // static *ptr allocation at init means: go or not-go, there is not try
      kbufptr = kzalloc(KBUFSIZE, GFP_KERNEL);
      kbuf = (archul_t *)ABL_ALIGN( kbufptr );
    }
    if(!ebuf || nents < 4) return 0 ;

    ebuf[0] = _djb2_seed;
    // by default settings, the previous call with init_runs brings in variance
    _djb2_seed = murmux3(get_time_ns(), _djb2_seed);
    ebuf[1] = djb2tum(_djb2_seed,  loop_mult);
    // by default settings, further calls with loop_mult have a smaller variance
    ebuf[2] = djb2tum(0,           loop_mult);
    ebuf[3] = djb2tum(0,           loop_mult);
    return 4;
}

#endif /* UCHAOS_DEV_H */

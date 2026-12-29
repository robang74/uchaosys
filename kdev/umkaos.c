/*
 * uchaos_seq.c - Character sequencer for uchaos-based jitter hashing
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 *******************************************************************************

 # Compile and run with (check uchaos_seq.c for all the cases):
    CFLAGS="-s -g0 -O1 -falign-functions=32 -I../usrl"
    CFLAGS="$CFLAGS -mavx2 -flto -Wno-format-extra-args"
    cc $CFLAGS                         umkaos.c -o umkaos && ./umkaos   #1
    ./umkaos > uchaos_tbl.h
    cc $CFLAGS -D_USE_MLTP -D_USE_FNCS umkaos.c -o umkaos               #2
    ./umkaos; size umkaos; echo;strings umkaos|sed -ne "s/.\{6\}/&/p"
    ./umkaos > uchaos_tbl.h
    cc $CFLAGS -D_RNG_ONLY -D_USE_FNCS -D_USE_MLTP umkaos.c -o umkaos   #3
    ./umkaos; size umkaos; echo;strings umkaos|sed -ne "s/.\{6\}/&/p"

 # Recursive compiling test:
    cmpl() { cc $CFLAGS -D_USE_FNCS -D_USE_MLTP umkaos.c -o umkaos; }
    for i in $(seq 10); do cmpl && ./umkaos | tee uchaos_tbl.h; done

 # Functioning as RNG tests:
    px() { echo "px n:$1" >&2; eval parallel -uj$1 "'$2'" ::: {1..$1}; }
    px 4 "./umkaos 20 2>&-" | ent                                        #A
    px 8 "./umkaos 25 2>&-" | dd bs=1M of=/dev/null                      #B
    px 4 "./umkaos 34 2>&-" | ../prnd/RNG_test stdin64                   #C

 *******************************************************************************
 *
 * Results (on v0.4.2, w -O1, code refactorying, p.4)
 *
 *   1073741824 bytes (1.1 GB, 1.0 GiB) copied, 1.6236 s, 661 MB/s (+8%) #C3
 *   1073741824 bytes (1.1 GB, 1.0 GiB) copied, 2.3889 s, 449 MB/s (68%) #32-bit
 *
 *******************************************************************************

 # Check the ID codes (both) over 2^20 tables (5.9E138) with no duplicates found

    for k in $(seq 1 128); do ( for n in $(seq 1 8); do for i in $(seq 1 1024);
      do ./umkaosh | grep _CHK | tr '\n' ' '; echo; done | sort | uniq | wc -l &
    done | tr '\n' ' '; echo; ) 2>/dev/null; done

 # By grep MTBL_CHK or MLTP_CHK, the allowed tables are 5.3E104, each of them
 # A full 128 chars (32 words) table contains 466.2 bit of information, itself
 # While the hash that identify it, has just 64 bit, so it collides much before

 **************************************************************************** */

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "uchaos_seq.c"
#if USE_FNCS
  #pragma message "Using uchaos_seq functions"
  #define collect_entropy() urnd_eclt()
#else
  __attribute__((aligned(8)))
  static volatile uint64_t e;
  #define collect_entropy() (void)(e = nano1rnd(e))
#endif

#include <sys/syscall.h>
#ifndef _MAKE_TBL
  #define RNG_ONLY 1
  #define prterr(...)
  #define HEAD_SIZE 124
  #undef  write
  #define write(a,b,c) syscall(SYS_write,a,b,c);
  #define _fprintf fprintf
#else
  #define RNG_ONLY 0
  #include "getnanos.h"
  #include <inttypes.h>
  #define prterr(...) fprintf(stderr, __VA_ARGS__)
  #define HEAD_SIZE 84 // should be mod4
  static char  _buf[BUF_SIZE] = {0};
  static char *_ptr = _buf;
  #undef write
  #define _write(a,b,c) syscall(SYS_write,a,b,c);
  ssize_t write(int fd, const void *data, size_t len) {
      if (!data) { _ptr = _buf; return 0; }
      if (fd > 1) return _write(fd, data, len);
      if (_ptr + len > _buf + BUF_SIZE) exit(-1);
      __builtin_memcpy(_ptr, data, len);
      _ptr += len;
      return  len;
  }
  #define _buflen (_ptr - _buf)
  #define _avalen (BUF_SIZE - _buflen)
  #define _fprintf(f,...) MM_( _ptr += snprintf(_ptr, _avalen, __VA_ARGS__) )
  #define _buf_write() _write(1, _buf, _buflen)
  //#define _buf_write() buf_write(_buf, _buflen, mc)
  static inline void vote(void *buf, register uint64_t cm)
  {
     uint64_t *p = buf;
  /* https://github.com/davepl/pdpsrc/blob/403fa682/bsd/mnist/mnist.c#L23
   * A gradient votes for the four surrounding cells. Centers are four
   * pixels apart. The integer interpolation weights sum to 16.
   */
  #if 0
      register uint64_t u = p[0], v = p[1];

      p[0] += cm * (4-u) * (4-v);
      p[1] += cm * u * (4-v);
      p[2] += cm * (4-u) * v;
      p[3] += cm * u * v;
  #else
  /* Three products do for four cells; the rest are differences.
   * https://github.com/davepl/pdpsrc/issues/37  
   */
     register uint64_t lt, rt;

     rt    =  cm * p[0];
     lt    = (cm << 2) - rt;

     cm    = lt * p[1];
     p[0] += (lt << 2) - cm;
     p[1] += cm;

     cm    = rt * p[1];
     p[2] += (rt << 2) - cm;
     p[3] += cm;
  #endif
  }
#endif

#define MTBL_STRN "MTBL"
#define MTBL_VARN "mtbl"

#define MLTP_STRN "MLTP"
#define MLTP_VARN "mltp"

#define COPY_STRN "COPY"
#define COPY_VARN "copy"

#ifdef _DO_DEBUG
# define ERROR 1
# define DEBUG 1
#else
# define DEBUG 0
#endif
#ifdef _B_ERRVRB
# define ERROR 1
#else
# define ERROR 0
#endif

#define dbgnln(   ) if(DEBUG) {  dbgprt("\n"); fflush(stderr);  }
#define dbgprt(...) if(DEBUG) {  fprintf(stderr, __VA_ARGS__);  }
#define errprt(...) if(ERROR) {  fprintf(stderr, __VA_ARGS__);  }
#define outprt(...) if(!argn) { _fprintf(stdout, __VA_ARGS__);  }
#define outnln(   ) if(!argn) {  outprt("\n"); fflush(stdout);  }
#define write4(_x_) if( argn) {  size_t w = write(1, &_x_, 4);  }

#define _cntbits(_x) ({ uint8_t x = (_x); \
  ( bit(0, x) + bit(1, x) + bit(2, x) + bit(3, x) +  \
  + bit(4, x) + bit(5, x) + bit(6, x) + bit(7, x) ); })
#define  cntbits(_x) M_(_cntbits(_x))

#define UNUSED __attribute__((__unused__))

/* ************************************************************************** */

/* RAF: exit(!0) at each attempt with collisions
  echo; for i in $(seq 1 1000); do while ./umkaosh >/dev/null;
    do printf .; done; echo; done 2>&- | tr -dc .'\n' | tee -a dots.txt
  echo " over"
  cat dots.txt | tr -dc . | wc -c; cat dots.txt | wc -l
*/
/* RAF: 334/10334 = 3% of attempts have collisions
  { for i in $(seq 1 10000); do
  ./umkaosh 2>&1 >/dev/null || break;
  done; echo $i >&2; }| wc -l
*/
static inline
int find_collision(const void *buf, size_t size, const char *name)
{
  const uint8_t *p = (const uint8_t *)buf;

  for (size_t i = 0; i < size; i++) {
    uint32_t a = *(const uint32_t *)(p + i);

    for (size_t j = i + 1; j < size; j++) {
      uint32_t b = *(const uint32_t *)(p + j);

      if (a == b || a == ~b) {
        fprintf(stderr,
          "%s: %03zu:0x%08x <--> %03zu:"
          "{ 0x%08x, 0x%08x }\n",
          name, i, a, j, b, ~b);
        return 1;
      }
    }
  }

  return 0;
}

////////////////////////////////////////////////////////////////////////////////

typedef const uint32_t cu32_t;

#define  STR(s) "#s"
#define XSTR(s) STR(s)

#if 0 //RAF: sha1sum test during make
#ifndef _CMDNAME
#define _CMDNAME "uchaos"
#endif
#define  CMDNAME XSTR(_CMDNAME)
#else
#define  CMDNAME "uchaos"
#endif

#ifdef COPY_SZE
# pragma message "Using copy buf as msg_header"
# define msg_header copy
#else
static const
uint8_t msg_header[] = {
  "\n/*\n * (C) 2026, github::@robang74, GPLv2\n */"
  "\n//> Executing uChaoSys::" CMDNAME " " VERSION
  "\n//> Use RNG w/arg for N or 2^n bytes.\n"
  "\n\0\0\0\0"
};
# define COPY_SZE 128
#endif
/*
 * RAF: when the header is masked, it never appears in RAM
 * because its printout is made a single char at time but
 * this doesn't imply that the whole string isn't cached
 * by something in the between. Anyway, in best effort.
 */
#define MSG_HEADER msg_header
#include "uchaos_lib.h"

/*
 * RAF: removing the string solves the fingerprint mark
 * completely but whatever it violates the GPLv2 or not
 * the main point remains about HOW hiding the binary
 * once the constants have been compacted and suffled.
 */
static inline
int prtxcpy(int fd) {
  cu32_t *q = (cu32_t *)msg_header;
  uint32_t wn = COPY_SZE >> 2;
  uint32_t n = HEAD_SIZE >> 2;
  uint32_t x, c = q[wn-1];

  dbgprt(
    "\n// hsize: %d / %d, xchar: 0x%08x\n",
      HEAD_SIZE, (unsigned)wn << 2, c);

  if(!c) {
    wn = write(fd, q, HEAD_SIZE);
  } else {
    while(n-- && (x = c ^ *q++))
      wn = write(fd, &x, 4);
  }

  return n;
}

static inline
void cpyxcpy(void *vp, register uint32_t m) {
  cu32_t *q = (cu32_t *)msg_header;
  uint32_t *p = vp, wn = COPY_SZE >> 2;

  m ^= q[wn-1];
  dbgprt(
    "\n// hsize: %d / %d, xchar: 0x%08x\n",
      HEAD_SIZE, (unsigned)wn << 2, m);

  if(m) {
    while(wn-- && *q)
      *p++ = m ^ *q++;
    *p++ = m;
  } else {
    __builtin_memcpy(vp, q, COPY_SZE);
  }
  *(uint32_t *)((uint8_t *)vp + COPY_SZE) = 0UL;
}

static inline
__attribute__((always_inline))
uint8_t chkbits(uint8_t x, uint8_t z) {
  int i = 1, n = z; // RAF: n=0 too many xxx
  uint8_t a, b = bit(0, x);
  for( ; i < 8; i++) {
    if(b != (a = bit(i, x))) {
      n = z; b = a; // RAF: n=1 too few goods
    } else if(++n == 3) {
      return 0;
    }
  }
  return 1;
}

static inline
__attribute__((always_inline))
void _scramtbl(uint32_t r) {
  uint8_t *p = (uint8_t *)table;
  for (int i = 0; i < 4; i++) {
    uint8_t a, b, n;
    n  = r >> (i<<3);
    a  = n & 0x0f;
    b  = n >> 4;
    b  = (b-a) ? b : (~a) & 0x0f;
    a += i << 4;
    b += i << 4;
    n    = p[a];
    p[a] = p[b];
    p[b] =    n;
  }
}

static inline
__attribute__((always_inline))
void scramtbl(register uint32_t r) {
  for (int i = 0; i < 6; i++) {
    _scramtbl(r);
    r = rotl5(r);
  }
}

#define prt08x(s,m) _fprintf(stdout, "%s 0x%08x,", s, m)
static inline
void prntbl(const void *vp, uint32_t sze) {
  int i = 0;
  for (cu32_t *tb = vp; sze--; tb++)
    prt08x((i++ & 3)?"":"\n ", *tb);
}

static inline
uint64_t chktbl(const void *vp) {
  uint64_t y;
  uint32_t i, m, s, w;
  cu32_t *tb = vp;
#if 0
//RAF: position dependant, but it is not the aim to have it
  #define lrot(m,s,i) { uint32 _i=i&31, _m=m; _i=_i?_i:1; \
                        m = (m >> _i) | ( s << (32-_i)) ; \
                        s = (s >> _i) | (_m << (32-_i)) ; }
#else
  #define lrot(m,s,i) {}
#endif
  for (i = s = w = 0, m = 1; *tb; i++, tb++) {
    w ^= *tb; m *= *tb; s += *tb; lrot(m,s,i);
  }
  #undef lrot
  if(!m) {
    prterr("\n>>> ERROR: Check(!!m) failed!!\n");
  }
  w ^= s + m;
  y  = (uint64_t)  w * m;
  y ^= (y >> 32) + s + m;
  return y;
}

static inline
int chktbl_match(const void *vp, uint64_t tochk, const char UNUSED *str) {
  uint64_t chk = chktbl(vp);
  if (tochk != chk) {
    prterr("\n>>> MISMATCH %s: 0x%016" PRIx64 ", \n", str, chk);
  }
  return (tochk != chk);
}

static inline
__attribute__((always_inline))
unsigned _strlen(uint8_t *str) {
  unsigned n = 0;
  if(str) while(*str++) n++;
  return n;
}

// RAF: printf() %b isn't supported by early gcc/libc and by musl.
// This "least effort" funtion displays differntly on big-endian,
// but it can be a "feature" rather than a bug see the enconding.
static const volatile char *
bit64str (register uint64_t v,
          const uint32_t    n) {
  static __thread char b[65]   ;
  for (uint32_t i = 0; i < n; i++)
    b[i] = '0' + bit(n-i-1, v) ;
  return M_({ b[n] = 0; b; })  ;
}

typedef struct {
  uint8_t unos;
  uint8_t trns;
  uint8_t bval;
  uint8_t good;
} __attribute__((aligned(4))) good_byte_t;

int main(int argc, char *argv[]) {
#if RNG_ONLY
#else
  uint64_t t = get_nanos(); // init the timer, first of all
#endif
  ssize_t wn = COPY_SZE;
  uint32_t n;

  len64_t x = headprt_n_getsize(argc, argv, -1);
  uint32_t argn = x.v.argn ? x.v.argn : x.u64 ;
  uint32_t ncyl = x.v.ncyl;
  argn >>= 2;

  collect_entropy(); // entc: 1,1,1 for [none],[mtbl],[mltp]

  if(msg_header[0]) {
    if (!argn) {
      prtxcpy(1);
#if RNG_ONLY
      return 0;
#endif
    }
  }

#if USE_MLTP | USE_MTBL ////////////////////////////////////////////////// #1 //

  if( (TABLESZE != 64 && TABLESZE != 128)
  #if USE_MTBL
   || (MTBL_SZE != 64 && MTBL_SZE != 128)
  #endif
  #if USE_MLTP
   || (MLTP_SZE != 64 && MLTP_SZE != 128)
  #endif
  ) {
    goto tabl_err;
  }
  #if USE_MLTP
  if(chktbl_match(mltp, MLTP_CHK, MLTP_STRN))
    goto tabl_err;
  #endif
  #if USE_MTBL
  if(chktbl_match(mtbl, MTBL_CHK, MTBL_STRN))
    goto tabl_err;
  #endif
  urnd_init();

  if (0) {
tabl_err:
    errprt("\n>>> ERROR: invalid table\n");
    return 1;
  }

#else //////////////////////////////////////////////////////////////////// #2 //

  do {
    // byte WR pointer to the table
    uint8_t *q = (uint8_t *)table;
    good_byte_t gb[256];
    uint8_t nb[7], c;
    uint32_t i, r;

    // select & count the good ones
    *(uint32_t *)nb = 0;
    for (i = 0; i < 256; i++)     {
      good_byte_t *pg = &gb[i]    ;
      pg->unos  =   cntbits(i)    ;
      pg->bval  =           i     ;
      pg->good  =   chkbits(i,1)  ;
      pg->good &= (pg->unos > 2)  ;
      pg->good &= (pg->unos < 6)  ;
      pg->good ?  nb[pg->unos-3]++:0;
//    changed due to ASan/AI allergy,
//    by construction is [{3,4,5}-3]
//    nb[pg->unos-3] += !!pg->good;
//    when pg is good, also unos.
    }

    collect_entropy(); // entc: 3,-,-

    // fill the goods array, p.1-3
    for (n = 0, r = 0; n < 3; n++) {
      for (i = 0; i < 256; i++) {
        if(gb[i].good
        && gb[i].unos == 3+n) {
          q[r++] = gb[i].bval;
          if( !(r%16) ) break;
        }
      }
    }

    collect_entropy(); // entc: 4,-,-

    // fill the goods array, p.4
    for (i = 255; i; i--) {
      if(gb[i].good
      && gb[i].unos == 4) {
        q[r++] = gb[i].bval;
        if( !(r%16) ) break;
      }
    }

    // check their counting
    dbgnln();
    dbgprt("goods[]:\n");
    n = nb[0] + nb[1] + nb[2];
    dbgprt("  tot: %3d/66\n", n    );
    dbgprt("   3b: %3d/66\n", nb[0]);
    dbgprt("   4b: %3d/66\n", nb[1]);
    dbgprt("   5b: %3d/66\n", nb[2]);
    if(n != 66) return 1;

    // print the good ones
    dbgnln();
    dbgprt("goods[]:\n");
    for (i = 0; i < 4; i++)
      dbgprt("  idx:  hex, bits%3s| ","");
    dbgnln();
    for (i = 0; i < TABLESZE; ) {
      c = table[i];
      dbgprt("  %03d: 0x%02x, %s%2d%-4s| ",
           i, c,
        gb[c].unos ? " " : "(",
        gb[c].unos,
              c    ? " " : ")");
      if(!(++i & 3)) dbgnln();
    }
  } while(0);
#endif /////////////////////////////////////////////////////////////////// #3 //

  #define NWORDS 4
  #define TRIES 33
  uint8_t try = TRIES;
  goto try_gain;
try_gain:
  try--;

  do ///////////////////////////////////////////////////////////////////// #4 //
  {
    uint32_t max = (argn ? argn:NWORDS);
    uint32_t rndr[NWORDS], rndm[NWORDS];

    uint8_t mpage[WRITESZE];
    uint32_t *p = (uint32_t *)mpage;

    collect_entropy(); // entc: 5,3,3 (+1)

    // RAF: the generative hot-loop is optimised for 32bit \\\\\\\\\\\\\\/
    for(uint32_t k = 0; k < ncyl; k++) {
      for(n = 0; n < max; n++) {
        #if USE_FNCS
        #define r urnd_e32r()
        #define m urnd_e32m()
          urnd_emix();
        #else
          // RAF: main variable r overload
          __attribute__((aligned(4)))
                  uint32_t m,  r ;
          e = nano3rnd(e, &m, &r);
        #endif
        if(argn) {
          *p++ = r;
          if((uint8_t *)p == mpage + WRITESZE) {
            wn = write(1, mpage, WRITESZE);
            collect_entropy();
            p = (uint32_t *)mpage;
          }
        } else {
          rndr[n] = r;
          rndm[n] = m;

          dbgnln();
          dbgprt("   entr. pool: 0x%08x --> b#%s\n",
               rndr[n], bit64str(rndr[n], 32));
          dbgprt("  const. n.%02d: 0x%08x --> b#%s\n",
            n, rndm[n], bit64str(rndm[n], 32));
        }
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
      }
    }
    #if USE_FNCS
      #undef m
      #undef r
    #endif
    dbgnln();

    if(argn) {
      #if RNG_ONLY
      # if USE_MTBL || USE_MLTP
        // RAF: random lenght code with random bss size to include here
        // code that writes and reads mpage to randomize text/bss lenghts
        // because these number below can be used to create a fingerprint.
        // refactoring p.7.1
        // text	   data	    bss	    dec	    hex	filename
        // 3223	    960	     88	   4271	   10af	umkaos
        // refactoring p.8.1
        // text	   data	    bss	    dec	    hex	filename
        // 3195	    928	     88	   4211	   1073	umkaos
      # endif
      #endif
      wn = (uintptr_t)p - (uintptr_t)mpage;
      if(wn > 0 && wn < WRITESZE)
        wn = write(1, mpage, wn);
    } else {
#if RNG_ONLY // ||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
#else
      uint32_t tb[MLTP_SZE + 2], m, i, r;
      uint8_t *w = (uint8_t *)tb;

      // scramble the table by sectors
      n = NWORDS;
      while (n--) {
        r = rndr[n];
        m = rndm[n];
        scramtbl(r);
        for(i = 1; i & 7; i++) {
          r = rotl32(r, 17) ^ m;
          m = urnd_comb(~r) ^ r; //RAF: untrusting m before tbl is made
          scramtbl(r);
        }
      }

      #define ATTR_WEAK "\n__attribute__((weak))"
      #define ATTR_ALGN "\n__attribute__((aligned(4)))"
      #define ARRY_TYPE "\nstatic __thread const uint32_t "
      #define STAT_TYPE "\nstatic"
      #define ARRY_OPEN "[] = {"
      #define ARRY_CLSE "\n};"
      #define DEFN_STRN "\n#define "

      n = COPY_SZE >> 2;
      if(/* msg_header &&*/ 1) {
        cpyxcpy(mpage, m);
        outprt(ARRY_TYPE COPY_VARN ARRY_OPEN);
        prntbl(mpage, 1 + n);
        outprt(ARRY_CLSE DEFN_STRN COPY_STRN "_SZE %d", n << 2);
        outnln();
      }
      if(DEBUG) prtxcpy(2);

      //RAF: 32bit x 4 x 8 = 128byte, but also 128 words:
      //r32:   0|        8|       16|       24|       32|
      //1\0:    |  3bit   |  4bit   |  5bit   |  4bit   |
      //1by:    | 3,4,5,4 | 4,5,4,3 | 5,4,3,4 | 4,5,4,3 |
      n = MLTP_SZE >> 2;
      // RAF: mltp is not aligned at 32-bit on purpose
      outprt(ARRY_TYPE MLTP_VARN ARRY_OPEN);
      for(i = 0; i < (TABLESZE >> 2); i++) {
        const uint8_t *q = &table[i];
        *w++ =  q[ 0 + i];
        *w++ =  q[16 + i];
        *w++ =  q[32 + i];
        *w++ =  q[48 + i];
      }
      #if MLTP_SZE > 64
      for(i = 0; i < (TABLESZE >> 2); i++) {
        const uint8_t *q = &table[i];
        *w++ = ~q[32 + i]; // ~5  -->  3  bits
        *w++ =  q[48 + i]; // 2nd --> 4th byte
        *w++ = ~q[ 0 + i]; // ~3  -->  5  bits
        *w++ =  q[16 + i]; // 2nd --> 4th byte
      }
      #endif
      for(i = 0; i < 4; i++) {
        table[TABLESZE+i] = 0;
        tb[n++] = tb[i];
      }
      tb[n++] = 0;

/* RAF: even checking against combined 256-byte table, just 3.6% discard ratio

      for k in $(seq 1 8); do for i in $(seq 1 12800);
        do ./umkaosh >/dev/null; done & done 2>&1 | grep -n TALL
      3597:TALL: 206:0x53499ada <--> 212:{ 0xacb66525, 0x53499ada }
*/
/* RAF: max. tries' number seen: 4 (479ms), ext. probiliy is (0.036)³ = 47 ppm

      echo; for k in $(seq 128); do ( for i in $(seq 1 64); do
        while (./umkaosh 2>/dev/null) >1.txt; do true; done ;
        cat 1.txt | grep tries & done ); done;  echo
*/
      #define MSIZE (COPY_SZE + TABLESZE + MLTP_SZE)
      uint8_t  b[MSIZE + 4] =    {0};
      __builtin_memcpy (&b[       0],            mpage, COPY_SZE    );
      __builtin_memcpy (&b[COPY_SZE],            table, TABLESZE    );
      __builtin_memcpy (&b[COPY_SZE + TABLESZE], tb   , MLTP_SZE + 4);
      if (find_collision(b, MSIZE, "TALL")) {
        (void)!write(1, NULL, 0);
        if(try) goto try_gain;
        return -1;
      }

      prntbl(tb, n);
      outprt(ARRY_CLSE
        DEFN_STRN MLTP_STRN "_SZE %d"
        DEFN_STRN MLTP_STRN "_CHK 0x%016" PRIx64,
          MLTP_SZE, chktbl(tb) );
      outnln();

      outprt(ATTR_ALGN ARRY_TYPE MTBL_VARN ARRY_OPEN);
      prntbl(table, 1 + (TABLESZE >> 2));
      outprt(ARRY_CLSE
        DEFN_STRN MTBL_STRN "_SZE %d"
        DEFN_STRN MTBL_STRN "_CHK 0x%016" PRIx64,
          TABLESZE, chktbl(table) );
      outnln();

      t = get_nanos(); // collecting the running time
      outprt(
        "\n//> Run time: %7.0f nS --> %.03lf mS, tries: %u\n",
          (float)t, (double)t/1E6, TRIES-try);
      outnln();

      _buf_write();

#endif // ||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||||
    }
  } while(0); //////////////////////////////////////////////////////////// #4 //

  return 0;
}


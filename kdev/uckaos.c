/*
 * uchaos_dev.h - Character device for uchaos-based jitter hashing
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 * RATIONALE
 *
 * The aim of this application is to bring in userland the same stuff
 * that it is doing uchaos_dev in kernel space as a module. For granting
 * as much as possible that the two are the same stuff, a common .h is
 * used in kernel space and userland, both. That .h shares the same code.
 *
 * Compile with: musl-gcc uckaos.c -O3 -o uckaos -I../usrl -s -static
 */

/* RAF: userland counterparts moved in uchaos_dev.h */

#include "uchaos_dev.h"

#if 0 //RAF: sha1sum test during make
#ifndef _CMDNAME
#define _CMDNAME "uchaos"
#endif
#define  CMDNAME XSTR(_CMDNAME)
#else
#define  CMDNAME "uckaos"
#endif

static const
uint8_t ucks_head[] = {
  "\n/*\n * (C) 2026, github::@robang74, GPLv2\n */"
  "\n//> Executing uChaoSys::" CMDNAME " v" VERSION
  "\n//> Use RNG w/arg for N or 2^n bytes.\n"
  "\n \0\0\0"
};

int main(int argc, char *argv[]) {
  archul_t ebuf[EBUF_ITEMS];
  size_t n, argn, len = sizeof(ebuf);

  n = write(2, ucks_head, sizeof(ucks_head));
  // for-loop is optimised for 32bit
  if(argc & 2) {
    argn = atol(argv[1]);
    if(argn < 4) argn = 4;
    if(argn < 64) {
      if(argn > 31) {
        argn  = 1ULL << 31;
      } else {
        argn  = 1ULL << argn;
      }
    }
  } else return 0;

  __init4_djb2tum(ebuf, EBUF_ITEMS);
  n = write(2, "\n", 1);
  if(!kbuf || !argn) {
    n = write(fileno(stdout), (u8 *)ebuf, len);
    return argn ? -1 : 0;
  }

  while(argn > 0) {
    #define MIN(a,b) ((a > b) ? b : a)
    len   = _unprotected_interuptible_kbuf_fill(MAX_INPUT_SIZE);
    argn -= write(fileno(stdout), (u8 *)kbuf, MIN(argn, len));
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
  }
  return (n&0); // exit() does free() et al.
}

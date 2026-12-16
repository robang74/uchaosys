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
uint8_t msg_header[] = {
  "\n/*\n * (C) 2026, github::@robang74, GPLv2\n */"
  "\n//> Executing uChaoSys::" CMDNAME " v" VERSION
  "\n//> Use RNG w/arg for N or 2^n bytes.\n"
  "\n\0\0\0\0"
};

#define MSG_HEADER msg_header
#include "uchaos_lib.h"

int main(int argc, char *argv[]) {
  archul_t ebuf[EBUF_ITEMS];
  uint32_t len = sizeof(ebuf);

  len64_t x = headprt_n_getsize(argc, argv, 0);
  uint32_t argn = x.v.argn ? x.v.argn : x.u64 ;

  if(!argn) return 0;

  __init4_djb2tum(ebuf, EBUF_ITEMS);
  if(!kbuf || !argn) {
    len = write(fileno(stdout), (u8 *)ebuf, len);
    return -(!!argn);
  }

  if (0) fprintf(stderr, ">>> argn: %lu\n", x.u64);

  while(x.v.ncyl--) {
    for (uint32_t n = argn; n;) {
      len  = _unprotected_interuptible_kbuf_fill(BUF_SIZE);
      len  = min_t(uint32_t, n, len);
      n   -= write(fileno(stdout), (u8 *)kbuf, len);
      __atomic_thread_fence(__ATOMIC_SEQ_CST);
    }
  }

  return 0; // exit() does free() et al.
}

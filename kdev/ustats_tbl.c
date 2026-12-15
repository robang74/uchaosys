/*
 * (C) 2026, github::@robang74, GPLv2
 *
 * deleted C code recovered from ELF64
 *
 * usage:

    for i in $(seq 1 1024); do ./umkaosh > uchaos_tbl.h && \
    gcc ustats_tbl.c -g0 -s -O2 -o stbl && ./stbl $(sha1sum ustats_tbl.h);
    done | grep Collisions >>list.txt
    wc -l list.txt && sort list.txt | uniq | wc -l

 * multi:
 
    dots() { for i in $(seq 1 128); do ../umkaosh > uchaos_tbl.h && \
      gcc stbl.c -g0 -s -O2 -o stbl && ./stbl; done | grep Col >>l.txt; }
 
    for i in $(seq 1 8); do mkdir -p t$i; cp ustats_tbl.c t$i/stbl.c; \
      cp chacha20.c t$i; (cd t$i && dots) & done; time wait;
    sort -u t?/l.txt | tee list.txt | wc -l; uniq list.txt | wc -l
    grep some list.txt || echo "Collisions: none"

 */

#include <stdint.h>
#include <stdio.h>

#include "chacha20.c"
#include "uchaos_tbl.h"

struct stats_entry {
    uint32_t idx;
    uint32_t val;
    uint32_t cln;
    uint32_t ccl;
    uint32_t tot;
};

#define TBL_NAME copy     // copy     mltp     mtbl
#define TBL_SIZE COPY_SZE // COPY_SZE MLTP_SZE MTBL_SZE

int main(int argc, char *argv[])
{
    uint32_t matches = 0;
    uint64_t txor = 2166136261ULL;
    const uint8_t *p = (const uint8_t *)TBL_NAME;
    struct stats_entry tbl[TBL_SIZE] = {0};

#if 0
    for (uint32_t i = 0; i < TBL_SIZE; i+=4) {
       uint64_t v = *(const uint32_t *)(p + i);
       txor = (txor ^ v) * 2654435761ULL;
    }
#else
    txor = chacha20_hash64(copy, TBL_SIZE, txor);
#endif

    for (uint32_t i = 0; i < TBL_SIZE; i++) {
        tbl[i].idx = i;
        tbl[i].val = *(const uint32_t *)(p + i);
        for (uint32_t j = i + 1; j < TBL_SIZE; j++) {
            uint32_t other = *(const uint32_t *)(p + j);
            uint8_t found = 0;
            if (tbl[i].val == other) {
                tbl[i].cln++;
                matches++;
                found = 1;
            }
            if (tbl[i].val == ~other) {
                tbl[i].ccl++;
                matches++;
                found = 1;
            }
            if (found)
              fprintf(stderr,
                "\t %03u:0x%08x <--> %03u:{ 0x%08x, 0x%08x }\n",
                  i, tbl[i].val, j, other, ~other);
        }
        tbl[i].tot = tbl[i].cln + tbl[i].ccl;
    }

    fprintf(stdout, "\nCollisions: %3u (%s), xor: 0x%016lx, ref: %s\n",
      matches, matches ? "some" : "none", txor, argc > 1 ? argv[1] : "(none)");
    for (uint32_t k = 0; k < TBL_SIZE; k++) {
        if (tbl[k].tot != 0) {
          fprintf(stdout, "\t%3u: %3u + %3u = %3u, val: 0x%08x\n",
            tbl[k].idx, tbl[k].cln, tbl[k].ccl, tbl[k].tot, tbl[k].val);
        }
    }
    fprintf(stdout, "\n");
    return !!matches;
}

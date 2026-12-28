/* zstd_stub.c - dummy implementations for the symbols required by libelf */

#include <stddef.h>   /* size_t */

/* Opaque types – we never touch the real objects */
typedef struct ZSTD_CCtx_s ZSTD_CCtx;

typedef struct {
    void *dst;
    size_t size;
    size_t pos;
} ZSTD_outBuffer;

typedef struct {
    const void *src;
    size_t size;
    size_t pos;
} ZSTD_inBuffer;

typedef enum {
    ZSTD_e_continue = 0,
    ZSTD_e_flush    = 1,
    ZSTD_e_end      = 2
} ZSTD_EndDirective;

/* Common error code used by the real library (any non-zero value works for isError) */
#define ZSTD_error_GENERIC  ((size_t)-1)

unsigned ZSTD_isError(size_t code)
{
    /* Treat any non-zero value as an error */
    return code != 0;
}

size_t ZSTD_decompress(void *dst, size_t dstCapacity,
                       const void *src, size_t compressedSize)
{
    (void)dst;
    (void)dstCapacity;
    (void)src;
    (void)compressedSize;
    return ZSTD_error_GENERIC;          /* always fail */
}

ZSTD_CCtx *ZSTD_createCCtx(void)
{
    return NULL;                        /* allocation failed */
}

size_t ZSTD_freeCCtx(ZSTD_CCtx *cctx)
{
    (void)cctx;
    return 0;                           /* success (nothing to free) */
}

size_t ZSTD_compressStream2(ZSTD_CCtx *cctx,
                            ZSTD_outBuffer *output,
                            ZSTD_inBuffer *input,
                            ZSTD_EndDirective endOp)
{
    (void)cctx;
    (void)output;
    (void)input;
    (void)endOp;
    return ZSTD_error_GENERIC;          /* always fail */
}

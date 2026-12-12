/*
 * (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, GPLv2
 *
 * x4cha8t.h: potentially useful 32/64 bit functions, currently not used.
 */

static inline uint32_t load32_native(const uint8_t *p)
{
    uint32_t v;
    __builtin_memcpy(&v, p, sizeof(v));
    return v;
}

static inline void store32_native(uint8_t *p, uint32_t v)
{
    __builtin_memcpy(p, &v, sizeof(v));
}

#if PLATFORM_64BIT /////////////////////////////////////////////////////////////

static inline uint64_t load64_native(const uint8_t *p)
{
    uint64_t v;
    __builtin_memcpy(&v, p, sizeof(v));
    return v;
}

static inline void store64_native(uint8_t *p, uint64_t v)
{
    __builtin_memcpy(p, &v, sizeof(v));
}

static inline void mix_key_from_ks(uint8_t key[KEY_BYTES],
    const uint8_t ks[BLOCK_BYTES])
{
    for (size_t i = 0; i < KEY_BYTES; i += 8u) {
        size_t ks_off = i & (BLOCK_BYTES - 8u);
        uint64_t k = load64_native(key + i);
        uint64_t s = load64_native(ks + ks_off);
        k ^= ~rotl64(s, 17u);
        store64_native(key + i, k);
    }
}

static inline uint64_t ks_word_at(const uint8_t ks[BLOCK_BYTES],
    uint64_t noob)
{
    size_t off = (size_t)(noob % (BLOCK_BYTES - sizeof(uint64_t)));
    return load64_native(ks + off);
}

static inline void ks_xor_word_at(uint8_t ks[BLOCK_BYTES],
    uint64_t noob, uint64_t delta)
{
    size_t off = (size_t)(noob % (BLOCK_BYTES - sizeof(uint64_t)));
    uint64_t v = load64_native(ks + off) ^ delta;
    store64_native(ks + off, v);
}

#else /* 32-bit register-native path */ ////////////////////////////////////////

static inline void mix_key_from_ks(uint8_t key[KEY_BYTES],
    const uint8_t ks[BLOCK_BYTES])
{
    for (size_t i = 0; i < KEY_BYTES; i += 4u) {
        size_t ks_off = i & (BLOCK_BYTES - 4u);
        uint32_t k = load32_native(key + i);
        uint32_t s = load32_native(ks + ks_off);
        k ^= ~rotl32(s, 5u);
        store32_native(key + i, k);
    }
}

static inline uint32_t ks_word32_at(const uint8_t ks[BLOCK_BYTES],
    uint64_t noob)
{
    size_t off = (size_t)(noob % (BLOCK_BYTES - sizeof(uint32_t)));
    return load32_native(ks + off);
}

static inline void ks_xor_word32_at(uint8_t ks[BLOCK_BYTES],
    uint64_t noob, uint32_t delta)
{
    size_t off = (size_t)(noob % (BLOCK_BYTES - sizeof(uint32_t)));
    uint32_t v = load32_native(ks + off) ^ delta;
    store32_native(ks + off, v);
}

#endif /////////////////////////////////////////////////////////////////////////

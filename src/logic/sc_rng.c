#include "sc_rng.h"

static u32 sc_rng_state = 0x1234ABCDUL;

void sc_rng_seed(u32 seed)
{
    sc_rng_state = (seed & 0xFFFFFFFFUL) ? (seed & 0xFFFFFFFFUL) : 0x1234ABCDUL;
}

u32 sc_rng_u32(void)
{
    u32 x = sc_rng_state;
    x ^= (x << 13) & 0xFFFFFFFFUL;
    x ^= x >> 17;
    x ^= (x << 5) & 0xFFFFFFFFUL;
    sc_rng_state = x;
    return x;
}

u8 sc_rng_u8(void)
{
    return (u8)(sc_rng_u32() >> 24);
}

u8 sc_rng_n(u8 n)
{
    u32 r = (sc_rng_u32() >> 24) & 0x7F;
    return (u8)((r * (u32)n) >> 7);
}

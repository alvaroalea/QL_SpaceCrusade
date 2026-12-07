/* sc_rng.h - PRNG propio (decision D6: sustituye al registro R del Z80).
 * xorshift32, solo desplazamientos y XOR (sin multiplicar: barato en 68008). */
#ifndef SC_RNG_H
#define SC_RNG_H
#include "types.h"

void sc_rng_seed(u32 seed);       /* seed 0 se cambia por una constante */
u32  sc_rng_u32(void);
u8   sc_rng_u8(void);             /* 0..255 */
/* Equivale a rand(n) del original (95C5): ((rnd & 0x7F) * n) >> 7, n <= 255.
 * Devuelve 0..n-1 (n=0 -> 0). */
u8   sc_rng_n(u8 n);

#endif

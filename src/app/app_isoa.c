/* app_isoa.c - referencias en C del dibujo isometrico rapido (ver app_isoa.h). El ensamblador es src/asm/iso_asm.asm. */
#include <string.h>
#include "app_isoa.h"

static int nib(int n)                 /* mascara de byte de 4 puntos para un nibble de mascara (bit 3 = el punto de la izquierda) */
{
    int p, m = 0;
    for (p = 0; p < 4; p++)
        if (n & (8 >> p)) m |= 3 << (6 - 2 * p);
    return m;
}

void iso_mlut_init(u32 *lut)
{
    int b;
    for (b = 0; b < 256; b++)
        lut[b] = ((u32)(nib(b >> 4) * 257) << 16) | (u32)(nib(b & 15) * 257);
}

void iso_blit_c(u8 *d, const u8 *img, long istride, const u8 *mask, long mstride, long h, long w8, const u32 *lut)
{
    long r, c;
    (void)lut;
    for (r = 0; r < h; r++, d += 128, img += istride, mask = mask ? mask + mstride : mask) {
        for (c = 0; c < w8; c++) {
            u8 *q = d + 4 * c;
            const u8 *s = img + 4 * c;
            if (!mask) { q[0] = s[0]; q[1] = s[1]; q[2] = s[2]; q[3] = s[3]; }
            else {
                int m0 = nib(mask[c] >> 4), m1 = nib(mask[c] & 15);
                q[0] ^= (u8)((q[0] ^ s[0]) & m0); q[1] ^= (u8)((q[1] ^ s[1]) & m0);
                q[2] ^= (u8)((q[2] ^ s[2]) & m1); q[3] ^= (u8)((q[3] ^ s[3]) & m1);
            }
        }
    }
}

void iso_floor_c(u8 *dst, const u8 *src, long rows)
{
    long r;
    for (r = 0; r < rows; r++) memcpy(dst + (r << 7), src + r * 72, 72);
}

long iso_diff_c(const u32 *a, const u32 *b, long k0, long k1)
{
    long k, lo = -1, hi = 0;
    for (k = k0; k < k1; k++) if (a[k] != b[k]) { lo = k; break; }
    if (lo < 0) return -1;
    for (k = k1 - 1; k >= lo; k--) if (a[k] != b[k]) { hi = k + 1; break; }
    return (lo << 2) | (hi << 18);
}

void iso_cpy2_c(const u8 *src, u8 *d1, u8 *d2, long n)
{
    memcpy(d1, src, (size_t)n);
    memcpy(d2, src, (size_t)n);
}

void iso_rowmov_c(u8 *d, const u8 *o, long n)
{
    if (n > 0) memmove(d, o, (size_t)n);
}

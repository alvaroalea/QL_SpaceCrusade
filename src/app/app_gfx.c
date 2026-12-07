/* app_gfx.c - referencias en C de los iconos y la nieve del radar (ver app_gfx.h). El ensamblador es src/asm/game_asm.asm. */
#include "app_gfx.h"

static int px_color(const u8 *d, int p)         /* color del punto p (0..3) de la palabra (d[0], d[1]) */
{
    int s = 2 * (3 - p);
    return 4 * ((d[0] >> (s + 1)) & 1) + 2 * ((d[1] >> (s + 1)) & 1) + ((d[1] >> s) & 1);
}

void ico_mask_c(const u8 *src, u8 *eq, long bgold)
{
    int r, j, w, p;
    for (r = 0; r < 32; r++)
        for (j = 0; j < 2; j++) {
            const u8 *s = src + r * 64 + j * 4;
            u8 *e = eq + r * 8 + j * 4;
            for (w = 0; w < 2; w++) {
                u8 m = 0;
                for (p = 0; p < 4; p++)
                    if (px_color(s + 2 * w, p) == (int)bgold) m |= (u8)(0x80 >> (2 * p));
                e[2 * w] = 0; e[2 * w + 1] = m;
            }
        }
}

void ico_paint_c(u8 *dst, const u8 *eq, long bgnew, long inknew)
{
    int r, j, w, p, c;
    for (r = 0; r < 32; r++)
        for (j = 0; j < 2; j++) {
            const u8 *e = eq + r * 8 + j * 4;
            u8 *d = dst + (long)r * 128 + j * 4;
            for (w = 0; w < 2; w++) {
                u8 g = 0, rb = 0;
                for (p = 0; p < 4; p++) {
                    int s = 2 * (3 - p);
                    c = ((e[2 * w + 1] >> (s + 1)) & 1) ? (int)bgnew : (int)inknew;
                    g |= (u8)(((c >> 2) & 1) << (s + 1));
                    rb |= (u8)((((c >> 1) & 1) << (s + 1)) | ((c & 1) << s));
                }
                d[2 * w] = g; d[2 * w + 1] = rb;
            }
        }
}

void snow_tab_init(u8 *tab)
{
    static const u8 t[16] = { 0x00, 0x02, 0x08, 0x0A, 0x20, 0x22, 0x28, 0x2A, 0x80, 0x82, 0x88, 0x8A, 0xA0, 0xA2, 0xA8, 0xAA };
    int b;
    for (b = 0; b < 256; b++) {
        u8 h = t[b >> 4], l = t[b & 15];                /* punto blanco = verde, rojo y azul a 1 */
        tab[4 * b] = h; tab[4 * b + 1] = (u8)(h | (h >> 1)); tab[4 * b + 2] = l; tab[4 * b + 3] = (u8)(l | (l >> 1));
    }
}

void snow_c(u8 *dst, const u8 *nz, long c, const u8 *tab)
{
    int n, j, k;
    for (n = 0; n < SNOW_LINES; n++)
        if (((SNOW_LINES - 1 - n) & 15) < c)
            for (j = 0; j < 10; j++) {
                const u8 *t = tab + 4 * nz[10 * n + j];
                u8 *d = dst + (long)n * 128 + 4 * j;
                for (k = 0; k < 4; k++) d[k] = t[k];
            }
}

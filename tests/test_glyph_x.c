/* test_glyph_x.c - hal_glyph_h en cualquier x contra modelo por pixel; x no multiplo de 4 en rect/blit devuelve -1 sin dibujar;
 * hal_text con la fuente real (assets/build/fuente.bin) contra la mascara del QLA1. PC. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hal.h"
#include "qla1.h"
static int rnd(int n) { return (int)(((unsigned)rand() >> 3) % (unsigned)n); }
static int getpx(const u8 *b, int x, int y)
{
    const u8 *w = b + y * 128 + (x >> 2) * 2; int s = 2 * (3 - (x & 3));
    return (((w[0] >> (s + 1)) & 1) << 2) | (((w[1] >> (s + 1)) & 1) << 1) | ((w[1] >> s) & 1);
}
static void setpx(u8 *b, int x, int y, int c)
{
    u8 *w = b + y * 128 + (x >> 2) * 2; int s = 2 * (3 - (x & 3));
    w[0] = (u8)((w[0] & ~(3 << s)) | (((c >> 2) & 1) << (s + 1)));
    w[1] = (u8)((w[1] & ~(3 << s)) | (((c >> 1) & 1) << (s + 1)) | ((c & 1) << s));
}
int main(void)
{
    static u8 ref[32768], buf[40000];
    int i, k, r, xx, fails = 0;
    FILE *f;
    long n;
    hal_init(0); srand(7);
    for (i = 0; i < 4000 && !fails; i++) {
        u8 g[11]; int h = 1 + rnd(11), x = rnd(280) - 12, y = rnd(280) - 12, fg = rnd(8), bg = rnd(9) - 1;
        for (k = 0; k < 32768; k += 2) { hal_fb()[k] = (u8)(rnd(256) & 0xAA); hal_fb()[k + 1] = (u8)rnd(256); }
        memcpy(ref, hal_fb(), 32768);
        for (r = 0; r < 11; r++) g[r] = (u8)rnd(256);
        hal_glyph_h(x, y, g, h, fg, bg);
        for (r = 0; r < h; r++) for (xx = 0; xx < 8; xx++) {
            int X = x + xx, Y = y + r, on = (g[r] >> (7 - xx)) & 1;
            if (X < 0 || X >= 256 || Y < 0 || Y >= 256) continue;
            if (on) setpx(ref, X, Y, fg); else if (bg >= 0) setpx(ref, X, Y, bg);
        }
        if (memcmp(ref, hal_fb(), 32768)) { printf("FALLA glyph_h caso %d x=%d y=%d h=%d\n", i, x, y, h); fails++; }
    }
    hal_clear(0);
    memcpy(ref, hal_fb(), 32768);
    if (hal_rect(2, 0, 8, 8, 7) != -1 || hal_rect(0, 0, 6, 8, 7) != -1 || hal_blit(1, 0, 16, 4, buf, 8, 0, 0) != -1 ||
        hal_tile(3, 0, buf) != -1 || hal_rect(4, 0, 8, 8, 7) != 0) { printf("FALLA codigos de retorno x no multiplo de 4\n"); fails++; }
    hal_clear(0);
    hal_rect(4, 0, 8, 8, 0);
    if (memcmp(ref, hal_fb(), 32768)) { printf("FALLA: x no multiplo de 4 dibujo algo\n"); fails++; }
    /* fuente real */
    f = fopen("assets/build/fuente.bin", "rb");
    if (!f) { printf("sin fuente.bin\n"); return 2; }
    n = (long)fread(buf, 1, sizeof buf, f); fclose(f);
    if (hal_font_load(buf) != 0) { printf("FALLA hal_font_load\n"); return 1; }
    {
        const u8 *p; QlaImg im; int c;
        qla_bundle_find(buf, n, 0, &p); qla_parse(p, n, &im);
        for (c = 0; c < 256; c++) {
            char s[2]; int x0 = 1 + rnd(200);
            s[0] = (char)c; s[1] = 0;
            hal_clear(0);
            if (c == 0) continue;           /* cadena vacia */
            hal_text(x0, 5, s, 6, HAL_TRANSP);
            for (r = 0; r < 11; r++) for (xx = 0; xx < 8; xx++) {
                int m = (im.mask[(long)((c >> 4) * 11 + r) * im.mstride + (c & 15)] >> (7 - xx)) & 1;
                if (getpx(hal_fb(), x0 + xx, 5 + r) != (m ? 6 : 0)) { printf("FALLA texto car %d\n", c); fails++; r = 99; break; }
            }
        }
    }
    printf(fails ? "TEST_GLYPH_X FALLA\n" : "TEST_GLYPH_X OK (4000 glifos x cualquiera, retornos, 255 caracteres de la fuente)\n");
    return fails != 0;
}

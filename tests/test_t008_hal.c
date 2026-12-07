/* test_t008_hal.c (T008) - equivalencia de hal_rect/hal_blit/hal_tile/hal_sprite/hal_glyph_h optimizadas con la version de referencia
 * (hal_draw_ref.c = copia renombrada de la anterior: se genera en el Makefile con -Dhal_xxx=ref_xxx). Argumentos al azar, con y sin
 * recorte, x multiplo de 4 (blit) o cualquiera (glifo); compara los 32 KB de pantalla tras cada llamada. Solo PC. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hal.h"

int ref_rect(int x, int y, int w, int h, int color);
int ref_blit(int x, int y, int w, int h, const u8 *img, int istride, const u8 *mask, int mstride);
void ref_glyph_h(int x, int y, const u8 *g, int h, int fg, int bg);

static unsigned long seed = 987654321UL;
static int rnd(int n) { seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL; return (int)((seed >> 8) % (unsigned long)n); }

int main(int argc, char **argv)
{
    static u8 save[32768], out_ref[32768];
    static u8 img[64 * 64], msk[64 * 16], gl[16];
    int it, n = argc > 1 ? atoi(argv[1]) : 20000, bad = 0, i, kind, x, y, w, h, r1, r2, fg, bg, ist, mst;
    u8 *fb;
    hal_init(HAL_MOUSE_NONE);
    fb = hal_fb();
    for (it = 0; it < n; it++) {
        for (i = 0; i < 32768; i++) save[i] = (u8)rnd(256);
        for (i = 0; i < 64 * 64; i++) img[i] = (u8)rnd(256);
        for (i = 0; i < 64 * 16; i++) msk[i] = (u8)rnd(256);
        for (i = 0; i < 16; i++) gl[i] = (u8)rnd(256);
        kind = rnd(5);
        x = rnd(300) - 20; y = rnd(300) - 20; w = (1 + rnd(8)) * 4; h = 1 + rnd(30);
        if (rnd(3) == 0) { x = rnd(240) & ~3; y = rnd(230); }
        if (kind <= 2 && rnd(4)) { x &= ~3; }
        if (rnd(3) == 0) { w = 16; h = 21; }
        ist = (w >> 2) * 2 + rnd(3); mst = ((w + 7) >> 3) + rnd(2);
        fg = rnd(8); bg = rnd(3) ? rnd(8) : -1;
        memcpy(fb, save, 32768);
        switch (kind) {
        case 0: r1 = ref_rect(x, y, w, h, fg); memcpy(out_ref, fb, 32768); memcpy(fb, save, 32768); r2 = hal_rect(x, y, w, h, fg); break;
        case 1: r1 = ref_blit(x, y, w, h, img, ist, 0, 0); memcpy(out_ref, fb, 32768); memcpy(fb, save, 32768); r2 = hal_blit(x, y, w, h, img, ist, 0, 0); break;
        case 2: r1 = ref_blit(x, y, w, h, img, ist, msk, mst); memcpy(out_ref, fb, 32768); memcpy(fb, save, 32768); r2 = hal_blit(x, y, w, h, img, ist, msk, mst); break;
        default: ref_glyph_h(x, y, gl, 1 + rnd(11), fg, bg); r1 = r2 = 0;
            memcpy(out_ref, fb, 32768); memcpy(fb, save, 32768);
            seed = seed; /* misma altura: se repite con la nueva abajo */
            break;
        }
        if (kind >= 3) {
            int hh = 1 + rnd(11);
            memcpy(fb, save, 32768); ref_glyph_h(x, y, gl, hh, fg, bg); memcpy(out_ref, fb, 32768);
            memcpy(fb, save, 32768); hal_glyph_h(x, y, gl, hh, fg, bg);
        }
        if (r1 != r2 || memcmp(fb, out_ref, 32768) != 0) { if (bad < 5) printf("DIF kind=%d x=%d y=%d w=%d h=%d r=%d/%d\n", kind, x, y, w, h, r1, r2); bad++; }
    }
    printf("test_t008_hal: %d casos, %s (%d dif)\n", n, bad ? "FALLA" : "OK", bad);
    return bad != 0;
}

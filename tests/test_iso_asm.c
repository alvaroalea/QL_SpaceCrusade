/* test_iso_asm.c - equivalencia C <-> ensamblador del dibujo isometrico (src/app/app_isoa.c, src/asm/iso_asm.asm).
 * QL:  tests/iso_asm_sqlux.sh      PC (solo la referencia C, comprueba que compila y que las propiedades basicas se cumplen):  gcc -std=c89 -DPLAT_PC -Isrc/app -Isrc/logic tests/test_iso_asm.c src/app/app_isoa.c
 * Cada caso ejecuta la referencia (_c) y la version rapida (_a) sobre el mismo estado y compara TODO el buffer (zona + guardas). */
#include <stdio.h>
#include <string.h>
#include "app_isoa.h"

#ifndef FX_ASM
#define iso_blit_a iso_blit_c
#define iso_floor_a iso_floor_c
#define iso_diff_a iso_diff_c
#define iso_cpy2_a iso_cpy2_c
#define iso_rowmov_a iso_rowmov_c
#endif
#ifndef N
#define N 300
#endif
#define BUF (128 * 48 + 64)

static u32 rs = 987654UL;
static u32 rnd(void) { rs = rs * 1664525UL + 1013904223UL; return (rs >> 8) & 0xFFFFFFUL; }
static u32 lut[256];
static u8 sc_[8192], sa_[8192], ma[2048], da[BUF + 8], db[BUF + 8], ra[200], rb[200], fa[72 * 40 + 8];
static u8 *p(u8 *b) { return (u8 *)(((long)b + 1) & ~1L); }      /* direccion par */
static int fallos = 0;
static FILE *fo;
static void bad(const char *q, int c) { if (fallos++ < 12) fprintf(fo, "FALLO %s caso %d\n", q, c); }

int main(void)
{
    int c, i;
    long r1, r2;
    fo = fopen("iso_asm_txt", "w");
    if (!fo) fo = stdout;
    iso_mlut_init(lut);
    for (c = 0; c < N; c++) {                                  /* sprites (con y sin mascara), anchos 1..6 grupos de 8, alturas 1..40 */
        int w8 = 1 + (int)(rnd() % 6), h = 1 + (int)(rnd() % 40), ist = 4 * w8 + 2 * (int)(rnd() % 4), ms = w8 + (int)(rnd() % 3), usem = (int)(rnd() % 4) != 0;
        u8 *s = p(sc_), *d1 = p(da), *d2 = p(db);
        for (i = 0; i < 8000; i++) sc_[i] = (u8)rnd();
        for (i = 0; i < 2000; i++) ma[i] = (u8)(rnd() % 5 == 0 ? 0 : rnd() % 5 == 1 ? 255 : rnd());
        for (i = 0; i < BUF; i++) da[i] = db[i] = (u8)rnd();
        memcpy(d2, d1, BUF - 2);
        iso_blit_c(d1 + 128, s, ist, usem ? ma : (const u8 *)0, ms, h, w8, lut);
        iso_blit_a(d2 + 128, s, ist, usem ? ma : (const u8 *)0, ms, h, w8, lut);
        if (memcmp(d1, d2, BUF - 2)) bad("blit", c);
        (void)sa_;
    }
    for (c = 0; c < N / 3; c++) {                              /* suelo */
        int rows = 1 + (int)(rnd() % 40);
        u8 *d1 = p(da), *d2 = p(db), *s = p(fa);
        for (i = 0; i < 72 * 40; i++) fa[i] = (u8)rnd();
        for (i = 0; i < BUF; i++) da[i] = (u8)rnd();
        memcpy(d2, d1, BUF - 2);
        iso_floor_c(d1 + 16, s, rows); iso_floor_a(d2 + 16, s, rows);
        if (memcmp(d1, d2, BUF - 2)) bad("floor", c);
    }
    for (c = 0; c < N * 3; c++) {                              /* diferencias */
        u32 *a = (u32 *)p(ra), *b = (u32 *)p(rb);
        int k0 = (int)(rnd() % 18), k1 = k0 + (int)(rnd() % (19 - k0)), nd = (int)(rnd() % 4);
        for (i = 0; i < 18; i++) a[i] = b[i] = rnd() * 3UL;
        for (i = 0; i < nd; i++) b[rnd() % 18] ^= 1UL << (rnd() % 32);
        r1 = iso_diff_c(a, b, k0, k1); r2 = iso_diff_a(a, b, k0, k1);
        if (r1 != r2) { bad("diff", c); if (fallos < 12) fprintf(fo, "  ref %ld asm %ld k0 %d k1 %d\n", r1, r2, k0, k1); }
    }
    for (c = 0; c < N; c++) {                                  /* copia doble y memmove */
        int n = 4 * (1 + (int)(rnd() % 18)), off = 2 * (int)(rnd() % 20);
        u8 *s = p(sc_), *d1 = p(da), *d2 = p(db), *e1 = p(ra), *e2 = p(rb);
        for (i = 0; i < 200; i++) ra[i] = rb[i] = (u8)rnd();
        for (i = 0; i < 100; i++) sc_[i] = (u8)rnd();
        for (i = 0; i < 128; i++) da[i] = db[i] = (u8)rnd();
        {
            u8 *x1 = p(da) + 0, *x2 = p(db) + 0, *y1 = p(da) + 64, *y2 = p(db) + 64;
            u8 ta[200], tb[200];
            u8 *t1 = p(ta), *t2 = p(tb);
            iso_cpy2_c(s, x1, y1, n); iso_cpy2_a(s, x2, y2, n);
            if (memcmp(d1, d2, 128)) bad("cpy2", c);
            for (i = 0; i < 100; i++) ta[i] = tb[i] = (u8)rnd();
            iso_rowmov_c(t1 + off, t1, n); iso_rowmov_a(t2 + off, t2, n);
            if (memcmp(t1, t2, 100)) bad("rowmov >", c);
            iso_rowmov_c(t1, t1 + off, n); iso_rowmov_a(t2, t2 + off, n);
            if (memcmp(t1, t2, 100)) bad("rowmov <", c);
            iso_rowmov_a(t2, t2 + 4, 0);
        }
        (void)e1; (void)e2;
    }
    fprintf(fo, fallos ? "FALLA %d\n" : "OK\n", fallos);
    if (fo != stdout) fclose(fo);
    return fallos != 0;
}

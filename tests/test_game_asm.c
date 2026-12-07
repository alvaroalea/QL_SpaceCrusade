/* test_game_asm.c - equivalencia C <-> ensamblador de ico_mask / ico_paint / snow (src/app/app_gfx.c, src/asm/game_asm.asm) y medida de tiempo.
 * QL:  qcc -DPLAT_QL -DFX_ASM ... tests/test_game_asm.c src/app/app_gfx.c src/asm/game_asm.asm src/hal/hal_ql_sys.asm   (tests/game_asm_sqlux.sh)
 * PC:  gcc -std=c89 -DPLAT_PC tests/test_game_asm.c src/app/app_gfx.c   (solo C: CRC golden que debe coincidir con el de QL)
 * Cada caso ejecuta la referencia (_c) y la version rapida (_a) sobre el mismo estado y compara TODO el buffer (zona + guardas). */
#include <stdio.h>
#include <string.h>
#include "app_gfx.h"

#ifndef FX_ASM
#define ico_mask_a ico_mask_c
#define ico_paint_a ico_paint_c
#define snow_a snow_c
#endif
#ifndef TDIV
#define TDIV 1
#endif
#define G 8                                   /* longs de guarda antes y despues */
#define SRCL (32 * 16)                        /* tira de iconos: 32 filas x 64 bytes */
#define EQL 64                                /* 32 filas x 2 longs */
#define DSTL (32 * 32)                        /* 32 filas x 128 bytes */
#define SNL (80 * 32)                         /* radar: 80 filas x 128 bytes */

static u32 rs = 424242UL;
static u32 rnd(void) { rs = rs * 1664525UL + 1013904223UL; return (rs >> 8) & 0xFFFFFFUL; }
static u32 rnd32(void) { u32 a = rnd(), b = rnd(); return (a << 8) ^ b; }      /* orden fijo: gcc y c68 evaluan los operandos en distinto orden */

static void put32(u32 *p, u32 v) { u8 *b = (u8 *)p; b[0] = (u8)(v >> 24); b[1] = (u8)(v >> 16); b[2] = (u8)(v >> 8); b[3] = (u8)v; }
static u32 get32(const u32 *p) { const u8 *b = (const u8 *)p; return ((u32)b[0] << 24) | ((u32)b[1] << 16) | ((u32)b[2] << 8) | b[3]; }

static u32 src[SRCL + 2 * G], eq_c[EQL + 2 * G], eq_a[EQL + 2 * G], d_c[DSTL + 2 * G], d_a[DSTL + 2 * G];
static u32 s_c[SNL + 2 * G], s_a[SNL + 2 * G], nz[260], tab[256];
static FILE *fo;
static int fallos = 0;
static u32 crc = 0;
static void mix(u32 v) { crc = (crc << 5) ^ (crc >> 27) ^ v; crc = crc * 31UL + 7UL; }

static void rellena(u32 *p, int n, int modo)
{
    int i;
    for (i = 0; i < n; i++) {
        u32 v = rnd32(), w = rnd32();
        switch (modo) {
        case 0: break;
        case 1: v &= w; break;
        case 2: v |= w; break;
        case 3: v = 0UL; break;
        default: v = 0xFFFFFFFFUL; break;
        }
        put32(p + i, v);
    }
}

static void compara(const char *que, int caso, const u32 *x, const u32 *y, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (x[i] != y[i]) {
            if (fallos < 12) fprintf(fo, "FALLO %s caso %d: long %d (ref %08lX, asm %08lX)\n", que, caso, i, (unsigned long)x[i], (unsigned long)y[i]);
            fallos++;
            return;
        }
}

/* tira de iconos "realista": pocos colores (el buscado aparece mucho) con y sin bit de flash */
static void tira(int bg)
{
    int i, p;
    for (i = 0; i < SRCL + 2 * G; i++) put32(src + i, 0UL);
    for (i = 0; i < SRCL; i++) {
        u8 b[4] = { 0, 0, 0, 0 };
        for (p = 0; p < 8; p++) {
            int c = (rnd() & 3) ? bg : (int)(rnd() & 7), s = 2 * (3 - (p & 3)), o = (p >> 2) * 2;
            b[o] |= (u8)(((c >> 2) & 1) << (s + 1)); b[o + 1] |= (u8)((((c >> 1) & 1) << (s + 1)) | ((c & 1) << s));
        }
        if (rnd() & 1) { b[0] |= (u8)(rnd() & 0x55); b[2] |= (u8)(rnd() & 0x55); }          /* flash: se ignora */
        put32(src + G + i, ((u32)b[0] << 24) | ((u32)b[1] << 16) | ((u32)b[2] << 8) | b[3]);
    }
}

static void caso_mask(int k)
{
    int bg = k & 7, i;
    if ((k & 8) == 0) tira(bg); else rellena(src, SRCL + 2 * G, (int)(rnd() % 5));
    rellena(eq_c, EQL + 2 * G, 0);
    memcpy(eq_a, eq_c, sizeof eq_c);
    ico_mask_c((const u8 *)(src + G), (u8 *)(eq_c + G), bg);
    ico_mask_a((const u8 *)(src + G), (u8 *)(eq_a + G), bg);
    compara("mask", k, eq_c, eq_a, EQL + 2 * G);
    for (i = 0; i < EQL; i++) mix(get32(eq_c + G + i));
}

static void caso_paint(int k)
{
    int bg = (k >> 3) & 7, ink = k & 7, i;
    rellena(eq_c, EQL + 2 * G, (k < 64) ? 1 : (int)(rnd() % 5));       /* eq con basura fuera de las posiciones validas: debe ignorarse */
    rellena(d_c, DSTL + 2 * G, (int)(rnd() % 5));
    memcpy(d_a, d_c, sizeof d_c);
    ico_paint_c((u8 *)(d_c + G), (const u8 *)(eq_c + G), bg, ink);
    ico_paint_a((u8 *)(d_a + G), (const u8 *)(eq_c + G), bg, ink);
    compara("paint", k, d_c, d_a, DSTL + 2 * G);
    for (i = 0; i < DSTL; i += 5) mix(get32(d_c + G + i));
}

static void caso_snow(int k)
{
    int c = k % 19, i;
    rellena(nz, 260, (int)(rnd() % 3));
    rellena(s_c, SNL + 2 * G, (int)(rnd() % 5));
    memcpy(s_a, s_c, sizeof s_c);
    snow_c((u8 *)(s_c + G), (const u8 *)nz, c, (const u8 *)tab);
    snow_a((u8 *)(s_a + G), (const u8 *)nz, c, (const u8 *)tab);
    compara("snow", k, s_c, s_a, SNL + 2 * G);
    for (i = 0; i < SNL; i += 7) mix(get32(s_c + G + i));
}

#ifdef PLAT_QL
extern void ql_tick_on(void);
extern long ql_ticks(void);
#endif

int main(void)
{
    int k, n_m = 512 / TDIV, n_p = 512 / TDIV, n_s = 400 / TDIV;
#ifdef PLAT_QL
    fo = fopen("flp2_gm_prog_txt", "w");
    if (!fo) return 1;
#else
    fo = stdout;
#endif
#ifdef FX_ASM
    fprintf(fo, "modo: ASM vs C\n");
#else
    fprintf(fo, "modo: solo C (golden)\n");
#endif
    snow_tab_init((u8 *)tab);
    for (k = 0; k < n_m; k++) caso_mask(k);
    fprintf(fo, "mask hecho crc=%08lX\n", (unsigned long)crc); fflush(fo);
    for (k = 0; k < n_p; k++) caso_paint(k);
    fprintf(fo, "paint hecho crc=%08lX\n", (unsigned long)crc); fflush(fo);
    for (k = 0; k < n_s; k++) caso_snow(k);
#ifdef PLAT_QL
    {   /* medida (SPEED=1.0): sobre la pantalla real ($20000, con contencion). 8 iconos = un repintado completo de la tira */
        long t0, tc, ta;
        int n, i;
        u8 *scr = (u8 *)0x20000L + 210L * 128 + 4;
        u8 *sn = (u8 *)0x20000L + 119L * 128 + 84;
        ql_tick_on();
        rellena(src, SRCL + 2 * G, 0); rellena(eq_c, EQL + 2 * G, 0); rellena(nz, 260, 0);
        t0 = ql_ticks(); for (n = 0; n < 3; n++) for (i = 0; i < 8; i++) ico_mask_c((const u8 *)(src + G) + i * 8, (u8 *)(eq_c + G), 3); tc = ql_ticks() - t0;
        t0 = ql_ticks(); for (n = 0; n < 20; n++) for (i = 0; i < 8; i++) ico_mask_a((const u8 *)(src + G) + i * 8, (u8 *)(eq_c + G), 3); ta = ql_ticks() - t0;
        fprintf(fo, "t_mask 8 iconos: C %ld ticks/3 = %ld ms; ASM %ld ticks/20 = %ld ms\n", tc, tc * 20L / 3L, ta, ta * 20L / 20L);
        t0 = ql_ticks(); for (n = 0; n < 3; n++) for (i = 0; i < 8; i++) ico_paint_c(scr + i * 8, (const u8 *)(eq_c + G), 1, 6); tc = ql_ticks() - t0;
        t0 = ql_ticks(); for (n = 0; n < 20; n++) for (i = 0; i < 8; i++) ico_paint_a(scr + i * 8, (const u8 *)(eq_c + G), 1, 6); ta = ql_ticks() - t0;
        fprintf(fo, "t_paint 8 iconos en pantalla: C %ld ticks/3 = %ld ms; ASM %ld ticks/20 = %ld ms\n", tc, tc * 20L / 3L, ta, ta * 20L / 20L);
        t0 = ql_ticks(); for (n = 0; n < 3; n++) snow_c(sn, (const u8 *)nz, 16, (const u8 *)tab); tc = ql_ticks() - t0;
        t0 = ql_ticks(); for (n = 0; n < 20; n++) snow_a(sn, (const u8 *)nz, 16, (const u8 *)tab); ta = ql_ticks() - t0;
        fprintf(fo, "t_snow c=16 en pantalla: C %ld ticks/3 = %ld ms; ASM %ld ticks/20 = %ld ms\n", tc, tc * 20L / 3L, ta, ta * 20L / 20L);
    }
#endif
    fflush(fo);
    if (fo != stdout) { fclose(fo); fo = fopen("flp2_gm_txt", "w"); if (!fo) return 1; }
    fprintf(fo, "mask %d + paint %d + snow %d casos\n", n_m, n_p, n_s);
    fprintf(fo, "crc_ref=%08lX\n", (unsigned long)crc);
    fprintf(fo, "fallos=%d\n", fallos);
    fprintf(fo, "%s\n", fallos ? "FALLA" : "OK");
    fprintf(fo, "fin\n");
    if (fo != stdout) fclose(fo);
    return fallos ? 1 : 0;
}

/* test_asm.c (T012) - equivalencia C <-> ensamblador de sc_alcance, sc_vision_r, hal_rect, hal_blit y hal_glyph_h.
 * QL:  qcc -DPLAT_QL -DSC_ASM ... src/asm/sc_asm.asm   (tests/asm_sqlux.sh); resultado en flp2_asm_txt.
 * PC:  gcc -std=c89 -DPLAT_PC (sin SC_ASM: las dos versiones son la misma C; solo sirve para comparar el CRC de las salidas de la
 *      referencia con el de QL: mismas entradas deterministas, mismas salidas en c68 y en gcc).
 * Cada caso ejecuta la referencia (*_c) y la version rapida sobre el mismo estado y compara todo lo que pueden tocar
 * (dist/vis completos y valor devuelto; filas alrededor del dibujo y, cada 64 casos y al final, los 32 KB y las guardas). */
#include <stdio.h>
#include <string.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_juego.h"
#include "sc_mapa.h"
#include "hal.h"

#ifndef SC_ASM
#define sc_alcance_c sc_alcance
#define sc_vision_r_c sc_vision_r
#define hal_rect_c hal_rect
#define hal_blit_c hal_blit
#define hal_glyph_h_c hal_glyph_h
#else
extern int sc_alcance_c(int x0, int y0, int rango, int rampa);
extern int sc_vision_r_c(int ox, int oy, int rmax);
extern int hal_rect_c(int x, int y, int w, int h, int color);
extern int hal_blit_c(int x, int y, int w, int h, const u8 *img, int istride, const u8 *mask, int mstride);
extern void hal_glyph_h_c(int x, int y, const u8 *g, int h, int fg, int bg);
#endif

#ifndef TDIV
#define TDIV 1          /* divisor del numero de casos (pruebas rapidas) */
#endif
static u32 rs = 12345;
static u32 rnd(void) { rs = rs * 1664525UL + 1013904223UL; return rs >> 8; }
static int rn(int n) { return (int)(rnd() % (u32)n); }

static FILE *fo;
static int fallos = 0;
static u32 crc = 0;
static void mix(u32 v) { crc = (crc << 5) ^ (crc >> 27) ^ v; crc = crc * 31UL + 7UL; }
static char msg[200];
#define FAIL(args) do { if (fallos < 12) { sprintf args; fprintf(fo, "FALLO %s\n", msg); } fallos++; } while (0)

/* ------------------------------------------------------------ logica */
static u8 save_dist[SC_MAPA_N], save_vis[SC_MAPA_N];
static const int RANGOS[] = { 0, 1, 2, 3, 5, 8, 12, 20, 40, 99, 254, 255, 256, 300, 1000, -1, -5 };
#define NR (int)(sizeof(RANGOS) / sizeof(RANGOS[0]))
static const int RMAX[] = { -3, -1, 0, 1, 2, 3, 4, 6, 10, 20, 38, 39, 40, 99, 1000 };
#define NRM (int)(sizeof(RMAX) / sizeof(RMAX[0]))

static void estado_aleatorio(int modo)
{
    int i, pocc = 1 + rn(3) * 5, pram = 1 + rn(40);
    sc_occ_limpiar();
    if (modo & 1) for (i = 0; i < SC_MAPA_N; i++) {
        if (rn(32) < pocc) sc_occ[i] = (u8)(1 + rn(0x50));
        if (rn(64) < pram) sc_rampa[i] = 1;
    }
}

static void mapa_aleatorio(void)
{
    int i, d = 2 + rn(14);          /* densidad de obstaculos */
    for (i = 0; i < SC_MAPA_N; i++) {
        int r = rn(100);
        if (r < 100 - d * 4) { int a = rn(4), b = rn(0x10), c = rn(2); sc_mapa.celdas[i] = (u8)(a ? 0x03 : (b | (c << 7))); }
        else { int b = rn(0x70), c = rn(2); sc_mapa.celdas[i] = (u8)(0x10 + b + (c << 7)); }
    }
}

static void caso_alcance(void)
{
    int x = rn(40), y = rn(40), r = RANGOS[rn(NR)], ra = rn(2), n1, n2;
    if (rn(4) == 0) { x = rn(2) ? 0 : 39; }
    if (rn(4) == 0) { y = rn(2) ? 0 : 39; }
    memset(sc_dist, 0xFF, SC_MAPA_N);
    n1 = sc_alcance_c(x, y, r, ra);
    memcpy(save_dist, sc_dist, SC_MAPA_N);
    memset(sc_dist, 0xFF, SC_MAPA_N);
    n2 = sc_alcance(x, y, r, ra);
    mix((u32)n1); mix((u32)save_dist[rn(SC_MAPA_N)]);
    { int i; for (i = 0; i < SC_MAPA_N; i += 7) mix(save_dist[i]); }
    if (n1 != n2 || memcmp(save_dist, sc_dist, SC_MAPA_N))
        FAIL((msg, "alcance x=%d y=%d rango=%d rampa=%d n_c=%d n_a=%d", x, y, r, ra, n1, n2));
}

static void caso_vision(void)
{
    int x = rn(40), y = rn(40), r = RMAX[rn(NRM)], n1, n2;
    if (rn(4) == 0) { x = rn(2) ? 0 : 39; }
    if (rn(4) == 0) { y = rn(2) ? 0 : 39; }
    n1 = sc_vision_r_c(x, y, r);
    memcpy(save_vis, sc_vis, SC_MAPA_N);
    n2 = sc_vision_r(x, y, r);
    mix((u32)n1);
    { int i; for (i = 0; i < SC_MAPA_N; i += 5) mix(save_vis[i]); }
    if (n1 != n2 || memcmp(save_vis, sc_vis, SC_MAPA_N))
        FAIL((msg, "vision x=%d y=%d rmax=%d n_c=%d n_a=%d", x, y, r, n1, n2));
}

/* ------------------------------------------------------------ HAL */
#define FB 32768L
static u8 mem_a[FB + 256], mem_b[FB + 256];
static u8 *cur_fb;
u8 *hal_fb(void) { return cur_fb; }
static u8 *fa, *fb_;
static u8 img[1024], msk[256], gl[64];

static void rellena(u8 *m, long n) { long i; for (i = 0; i < n; i++) m[i] = (u8)rnd(); }

static int comparar(int y0, int y1, const char *que, int a, int b)
{
    long r0, r1;
    int cmp;
    if (y0 < 0) y0 = 0;
    if (y1 > HAL_H) y1 = HAL_H;
    r0 = (long)y0 << 7; r1 = (long)y1 << 7;
    cmp = (r1 > r0) ? memcmp(fa + r0, fb_ + r0, (size_t)(r1 - r0)) : 0;
    if (cmp) FAIL((msg, "%s: filas %d..%d distintas (params %d %d)", que, y0, y1, a, b));
    return cmp;
}

static void full(const char *que)
{
    if (memcmp(mem_a, mem_b, (size_t)(FB + 256))) { FAIL((msg, "%s: memoria completa (o guardas) distinta", que)); memcpy(mem_b, mem_a, (size_t)(FB + 256)); }
}

static void pon(int rama)   /* elige el framebuffer: casi siempre par; a veces impar (debe caer en la referencia) */
{
    long p = (long)mem_a;
    p = (p + 64 + 1) & ~1L;
    fa = (u8 *)p + (rama ? 1 : 0);
    fb_ = mem_b + (fa - mem_a);
}

static int g_x, g_y, g_w, g_h, g_is, g_ms, g_bg, g_fg;
static const u8 *g_img, *g_mask;

static void caso_rect(int k)
{
    int r1, r2, c;
    pon(rn(20) == 0);
    g_x = (rn(10) == 0 ? rn(300) - 20 : (rn(70) - 8) * 4); g_w = (rn(8) == 0 ? rn(70) : rn(20) * 4);
    g_y = rn(280) - 12; g_h = rn(40) - 2; c = rn(8);
    if (rn(30) == 0) { g_x = 0; g_w = HAL_W; g_y = 0; g_h = HAL_H; }
    cur_fb = fa; r1 = hal_rect_c(g_x, g_y, g_w, g_h, c);
    cur_fb = fb_; r2 = hal_rect(g_x, g_y, g_w, g_h, c);
    mix((u32)r1); mix((u32)fa[(rn(FB))]);
    if (r1 != r2) FAIL((msg, "rect ret %d/%d x=%d y=%d w=%d h=%d c=%d", r1, r2, g_x, g_y, g_w, g_h, c));
    comparar(g_y - 2, g_y + g_h + 2, "rect", g_x, g_w);
    if ((k & 63) == 0) full("rect");
}

static void caso_blit(int k)
{
    int r1, r2, par, maskn;
    pon(rn(20) == 0);
    g_x = (rn(12) == 0 ? rn(300) - 20 : (rn(70) - 8) * 4);
    if (rn(40) == 0) g_x += 1 + rn(3);
    if (rn(10) < 7) g_w = 16; else { int a = rn(4), b = rn(4); g_w = (a * 4 + 4) * (1 + b / 3); }
    if (rn(40) == 0) g_w = rn(30);
    g_y = rn(290) - 16; g_h = rn(5) == 0 ? rn(30) : (rn(2) ? 21 : 16);
    par = rn(12) == 0 ? 1 : 0;
    g_img = img + par + 2 * rn(8);
    g_is = rn(10) < 7 ? 8 : (rn(10) == 0 ? 7 : 2 * rn(9) + 4);
    maskn = rn(5) < 2;
    g_ms = rn(10) < 7 ? 2 : (rn(8) == 0 ? 3 : 2 * rn(4) + 2);
    { int a = rn(14) == 0, b = rn(8); g_mask = maskn ? (const u8 *)0 : msk + a + 2 * b; }
    cur_fb = fa; r1 = hal_blit_c(g_x, g_y, g_w, g_h, g_img, g_is, g_mask, g_ms);
    cur_fb = fb_; r2 = hal_blit(g_x, g_y, g_w, g_h, g_img, g_is, g_mask, g_ms);
    mix((u32)r1); mix((u32)fa[rn(FB)]);
    if (r1 != r2) FAIL((msg, "blit ret %d/%d x=%d y=%d w=%d h=%d is=%d ms=%d mask=%d", r1, r2, g_x, g_y, g_w, g_h, g_is, g_ms, maskn ? 0 : 1));
    comparar(g_y - 2, g_y + g_h + 2, "blit", g_x, g_y);
    if ((k & 63) == 0) full("blit");
}

static void caso_glyph(int k)
{
    int i;
    pon(rn(25) == 0);
    g_x = rn(HAL_W + 24) - 12; g_y = rn(HAL_H + 12) - 6; g_h = rn(8) == 0 ? rn(14) : (rn(2) ? 11 : 8);
    g_fg = rn(8); g_bg = rn(3) == 0 ? HAL_TRANSP : rn(8);
    if (rn(30) == 0) g_fg = g_bg;
    for (i = 0; i < 64; i++) gl[i] = (u8)(rn(4) == 0 ? 0 : (rn(10) == 0 ? 0xFF : rnd()));
    cur_fb = fa; hal_glyph_h_c(g_x, g_y, gl, g_h, g_fg, g_bg);
    cur_fb = fb_; hal_glyph_h(g_x, g_y, gl, g_h, g_fg, g_bg);
    mix((u32)fa[rn(FB)]);
    comparar(g_y - 2, g_y + g_h + 2, "glyph", g_x, g_y);
    if ((k & 63) == 0) full("glyph");
}

int main(void)
{
    int k, m;
    int n_a = 0, n_v = 0, n_r = 0, n_b = 0, n_g = 0;
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
#ifdef PLAT_QL
    fo = fopen("flp2_asm_prog_txt", "w");     /* progreso (run_sqlux.sh da la prueba por terminada cuando flp2_asm_txt deja de crecer) */
    if (!fo) return 1;
#else
    fo = stdout;
#endif
#ifdef SC_ASM
    fprintf(fo, "modo: ASM vs C\n");
#else
    fprintf(fo, "modo: solo C (golden)\n");
#endif
    /* --- logica: las 12 misiones reales (con y sin ocupantes) + mapas aleatorios --- */
    for (m = 0; m < 12; m++) {
        sc_mapa_cargar(m);
        for (k = 0; k < 130 / TDIV; k++) { estado_aleatorio(k & 1); caso_alcance(); n_a++; }
        for (k = 0; k < 130 / TDIV; k++) { estado_aleatorio(k & 1); caso_vision(); n_v++; }
    }
    for (m = 0; m < 70 / TDIV + 1; m++) {
        sc_mapa_cargar(m % 12);
        mapa_aleatorio();
        for (k = 0; k < 20; k++) { estado_aleatorio(k & 1); caso_alcance(); n_a++; }
        for (k = 0; k < 45; k++) { estado_aleatorio(k & 1); caso_vision(); n_v++; }
    }
    fflush(fo);
    fprintf(fo, "logica: alcance %d casos, vision %d casos\n", n_a, n_v);
    /* --- HAL --- */
    rs ^= 0x5A5A5A5AUL;
    fflush(fo);
    rellena(mem_a, FB + 256); memcpy(mem_b, mem_a, (size_t)(FB + 256));
    rellena(img, sizeof(img)); rellena(msk, sizeof(msk));
    for (k = 1; k <= 1500 / TDIV; k++) { if ((k & 255) == 0) { rellena(img, sizeof(img)); rellena(msk, sizeof(msk)); } caso_rect(k); n_r++; }
    fprintf(fo, "rect hecho\n"); fflush(fo);
    for (k = 1; k <= 3000 / TDIV; k++) { if ((k & 255) == 0) { rellena(img, sizeof(img)); rellena(msk, sizeof(msk)); } caso_blit(k); n_b++; }
    fprintf(fo, "blit hecho\n"); fflush(fo);
    for (k = 1; k <= 3000 / TDIV; k++) { caso_glyph(k); n_g++; }
    full("final");
    fprintf(fo, "hal: rect %d, blit %d, glyph %d casos\n", n_r, n_b, n_g);
    if (fo != stdout) { fclose(fo); fo = fopen("flp2_asm_txt", "w"); if (!fo) return 1; }
    fprintf(fo, "logica %d+%d, hal %d+%d+%d casos\n", n_a, n_v, n_r, n_b, n_g);
    fprintf(fo, "crc_ref=%08lX\n", (unsigned long)crc);
    fprintf(fo, "fallos=%d\n", fallos);
    fprintf(fo, "%s\n", fallos ? "FALLA" : "OK");
    fprintf(fo, "fin\n");
    if (fo != stdout) fclose(fo);
    return fallos ? 1 : 0;
}

/* test_fx.c - equivalencia C <-> ensamblador del fuego del titulo (src/app/app_fx.c, src/asm/fx_asm.asm) y medida de tiempo.
 * QL:  qcc -DPLAT_QL -DFX_ASM ... tests/test_fx.c src/app/app_fx.c src/asm/fx_asm.asm src/hal/hal_ql_sys.asm   (tests/fx_sqlux.sh)
 * PC:  gcc -std=c89 -DPLAT_PC tests/test_fx.c src/app/app_fx.c   (solo C: sirve para el CRC golden, que debe coincidir con el de QL)
 * Cada caso ejecuta la referencia (_c) y la version rapida (_a) sobre el mismo estado y compara TODO el buffer (pantalla + guardas). */
#include <stdio.h>
#include <string.h>
#include "app_fx.h"

#ifndef FX_ASM
#define fx_scan_a fx_scan_c
#define fx_pass_a(fb, ix, nz, u) fx_pass_c(fb, ix, nz, (int)(u))
#endif
#ifndef TDIV
#define TDIV 1
#endif
#define G 8                                  /* longs de guarda antes y despues */
#define FBL (FX_ROWS * 32)                   /* longs de las 63 filas */
#define NZL ((int)(FX_NZLEN / 4) + 2)
#define IXL ((int)(FX_IXLEN / 4))

static u32 rs = 987654321UL;
static u32 rnd(void) { rs = rs * 1664525UL + 1013904223UL; return (rs >> 8) & 0xFFFFFFUL; }
static u32 rnd32(void) { u32 a = rnd(), b = rnd(); return (a << 8) ^ b; }      /* orden fijo: gcc y c68 evaluan los operandos en distinto orden */

static u32 fb_c[FBL + 2 * G], fb_a[FBL + 2 * G], nz[NZL + G], ix[IXL + 2 * G], ix_c[IXL + 2 * G], ix_a[IXL + 2 * G];
/* los buffers se leen como bytes (C) y como longs (asm): los longs se guardan en big-endian, como en el QL, para que PC y QL vean los mismos bytes */
static void put32(u32 *p, u32 v) { u8 *b = (u8 *)p; b[0] = (u8)(v >> 24); b[1] = (u8)(v >> 16); b[2] = (u8)(v >> 8); b[3] = (u8)v; }
static u32 get32(const u32 *p) { const u8 *b = (const u8 *)p; return ((u32)b[0] << 24) | ((u32)b[1] << 16) | ((u32)b[2] << 8) | b[3]; }
static FILE *fo;
static int fallos = 0;
static u32 crc = 0;
static void mix(u32 v) { crc = (crc << 5) ^ (crc >> 27) ^ v; crc = crc * 31UL + 7UL; }

/* relleno con distintas densidades de bits (y patron "solo rojos": bytes pares a 0 y bits impares, como el estado real) */
static void rellena(u32 *p, int n, int modo)
{
    int i;
    for (i = 0; i < n; i++) {
        u32 v = rnd32(), w = rnd32();
        switch (modo) {
        case 0: break;                                  /* denso */
        case 1: v &= w; break;                          /* ~25 % */
        case 2: v &= w & rnd32(); break;                /* ~12 % */
        case 3: v |= w; break;                          /* ~75 % */
        case 4: v = 0x00AA00AAUL & w; break;            /* estado del fuego */
        case 5: v = 0x00AA00AAUL; break;
        case 6: v = 0UL; break;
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

static void caso_pass(int k)
{
    int modo_fb = (k < 8) ? (k % 8) : (rnd() % 8 < 5 ? 4 : (int)(rnd() % 8));
    int use = (int)(rnd() & 1), i;
    const u8 *nzp = (const u8 *)nz;
    rellena(fb_c, FBL + 2 * G, modo_fb);
    if (rnd() & 3) for (i = 0; i < FBL + 2 * G; i++) if (i < G || i >= G + FBL) put32(fb_c + i, rnd32());   /* guardas aleatorias */
    memcpy(fb_a, fb_c, sizeof fb_c);
    rellena(nz, NZL + G, (int)(rnd() % 4));
    rellena(ix, IXL + 2 * G, (int)(rnd() % 8 == 0 ? 4 : rnd() % 4));
    fx_pass_c((u8 *)(fb_c + G), (const u8 *)(ix + G), nzp, use);
    fx_pass_a((u8 *)(fb_a + G), (const u8 *)(ix + G), nzp, use);
    compara("pass", k, fb_c, fb_a, FBL + 2 * G);
    for (i = 0; i < FBL; i += 5) mix(get32(fb_c + G + i));
}

static void caso_scan(int k)
{
    int i;
    rellena(ix_c, IXL + 2 * G, 0);
    memcpy(ix_a, ix_c, sizeof ix_c);
    rellena(fb_c, FBL + 2 * G, (k < 8) ? 7 - (k & 7) : (int)(rnd() % 8));        /* 42 filas leidas de la pantalla (u32 aleatorios) */
    fx_scan_c((const u8 *)(fb_c + G), (u8 *)(ix_c + G));
    fx_scan_a((const u8 *)(fb_c + G), (u8 *)(ix_a + G));
    compara("scan", k, ix_c, ix_a, IXL + 2 * G);
    for (i = 0; i < IXL; i += 3) mix(get32(ix_c + G + i));
}

#ifdef PLAT_QL
extern void ql_tick_on(void);
extern long ql_ticks(void);
#endif

int main(void)
{
    int k, n_p = 1200 / TDIV, n_s = 600 / TDIV;
#ifdef PLAT_QL
    fo = fopen("flp2_fx_prog_txt", "w");
    if (!fo) return 1;
#else
    fo = stdout;
#endif
#ifdef FX_ASM
    fprintf(fo, "modo: ASM vs C\n");
#else
    fprintf(fo, "modo: solo C (golden)\n");
#endif
    fflush(fo);
    for (k = 0; k < n_s; k++) caso_scan(k);
    fprintf(fo, "scan hecho rs=%08lX crc=%08lX\n", (unsigned long)rs, (unsigned long)crc); fflush(fo);
    for (k = 0; k < n_p; k++) { caso_pass(k); if ((k & 127) == 127) { fprintf(fo, "pass %d\n", k + 1); fflush(fo); } }
#ifdef PLAT_QL
    {   /* medida (usar SPEED=1.0: el contador de 50 Hz va en tiempo real). Sobre la pantalla real ($20000, con contencion) y sobre RAM */
        long t0, tc, ta;
        int n;
        u8 *scr = (u8 *)0x20000L;
        ql_tick_on();
        rellena(fb_c, FBL + 2 * G, 4); rellena(nz, NZL + G, 0); rellena(ix, IXL + 2 * G, 4);
        t0 = ql_ticks(); for (n = 0; n < 5; n++) fx_pass_c(scr, (const u8 *)(ix + G), (const u8 *)nz, 1); tc = ql_ticks() - t0;
        t0 = ql_ticks(); for (n = 0; n < 20; n++) fx_pass_a(scr, (const u8 *)(ix + G), (const u8 *)nz, 1); ta = ql_ticks() - t0;
        fprintf(fo, "t_pass pantalla: C %ld ticks/5 pasadas = %ld ms/pasada; ASM %ld ticks/20 pasadas = %ld ms/pasada\n", tc, tc * 20L / 5L, ta, ta * 20L / 20L);
        t0 = ql_ticks(); for (n = 0; n < 5; n++) fx_pass_c((u8 *)(fb_c + G), (const u8 *)(ix + G), (const u8 *)nz, 1); tc = ql_ticks() - t0;
        t0 = ql_ticks(); for (n = 0; n < 20; n++) fx_pass_a((u8 *)(fb_c + G), (const u8 *)(ix + G), (const u8 *)nz, 1); ta = ql_ticks() - t0;
        fprintf(fo, "t_pass RAM:      C %ld ticks/5 pasadas = %ld ms/pasada; ASM %ld ticks/20 pasadas = %ld ms/pasada\n", tc, tc * 20L / 5L, ta, ta * 20L / 20L);
        t0 = ql_ticks(); for (n = 0; n < 5; n++) fx_scan_c(scr, (u8 *)(ix_c + G)); tc = ql_ticks() - t0;
        t0 = ql_ticks(); for (n = 0; n < 20; n++) fx_scan_a(scr, (u8 *)(ix_c + G)); ta = ql_ticks() - t0;
        fprintf(fo, "t_scan pantalla: C %ld ticks/5 = %ld ms; ASM %ld ticks/20 = %ld ms\n", tc, tc * 20L / 5L, ta, ta * 20L / 20L);
    }
#endif
    fflush(fo);
    if (fo != stdout) { fclose(fo); fo = fopen("flp2_fx_txt", "w"); if (!fo) return 1; }
    fprintf(fo, "scan %d + pass %d casos\n", n_s, n_p);
    fprintf(fo, "crc_ref=%08lX\n", (unsigned long)crc);
    fprintf(fo, "fallos=%d\n", fallos);
    fprintf(fo, "%s\n", fallos ? "FALLA" : "OK");
    fprintf(fo, "fin\n");
    if (fo != stdout) fclose(fo);
    return fallos ? 1 : 0;
}

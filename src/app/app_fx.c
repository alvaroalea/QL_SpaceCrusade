/* app_fx.c - referencia en C del fuego del logotipo (la version rapida es src/asm/fx_asm.asm). Sin dependencias: compila en PC y en c68.
 * Diferencias respecto al primer port (fx_pass/fx_draw con buffer de 1 bit por punto, 63 x 32 bytes):
 *   - no hay buffer intermedio ni fx_draw: el estado vive en la propia pantalla, en formato Mode 8 (ver app_fx.h);
 *   - la fila 0 no se calcula: el original la escribe (k = 0) y la pasada siguiente de la fila 1 la sobrescribe, sin leerla nunca;
 *   - el ruido se lee por longs consecutivos (n0 = long q, n1 = long q+1) en vez de bytes solapados; en el QL sale de la ROM. */
#include "app_fx.h"

static const u8 fx_tab[16] = { 0x00, 0x02, 0x08, 0x0A, 0x20, 0x22, 0x28, 0x2A, 0x80, 0x82, 0x88, 0x8A, 0xA0, 0xA2, 0xA8, 0xAA };

void fx_scan_c(const u8 *fb, u8 *ix)
{
    long n;
    int w;
    for (n = 0; n < FX_IXROWS * 32L; n++, fb += 4, ix += 4)
        for (w = 0; w < 2; w++) {
            u8 g = fb[2 * w], rb = fb[2 * w + 1];       /* g = verde (bits impares), rb = rojo (impares) y azul (pares) */
            ix[2 * w] = 0;
            ix[2 * w + 1] = (u8)(g & rb & ((rb & 0x55) << 1) & 0xAA);
        }
}

void fx_pass_c(u8 *fb, const u8 *ix, const u8 *nz, int use_ix)
{
    int k, i, b;
    u8 a[4];
    for (k = 1; k < FX_ROWS; k++) {
        const u8 *ixr = (use_ix && ix && k >= FX_SHIFT && k < FX_SHIFT + FX_IXROWS) ? ix + (long)(k - FX_SHIFT) * 128 : 0;
        u8 *s = fb + (long)k * 128, *d = s - 128;
        a[0] = 0; a[1] = fx_tab[k >> 4]; a[2] = 0; a[3] = fx_tab[k & 15];      /* a = numero de fila */
        for (i = 0; i < 32; i++, s += 4, d += 4, nz += 4) {
            for (b = 0; b < 4; b++) {
                u8 v = (u8)((((a[b] ^ nz[b]) | nz[4 + b]) & s[b]) | (ixr ? ixr[4 * i + b] : 0));
                a[b] = v; d[b] = v;
            }
        }
    }
}

#ifdef PLAT_QL
#define FX_ROM 0x1000L                                 /* ROM del QL: 12 KB desde $1000 (codigo; densidad de bits ~0,39 en JS y Minerva) */
const u8 *fx_noise(long off) { return (const u8 *)(FX_ROM + off); }
#else
static u8 fx_nz_pc[FX_NZMARGEN + FX_NZLEN + 8];
static int fx_nz_ok = 0;
const u8 *fx_noise(long off)
{
    if (!fx_nz_ok) {
        long i;
        u32 r = 0x1234567UL;
        for (i = 0; i < FX_NZMARGEN + FX_NZLEN + 8; i++) { r = r * 1103515245UL + 12345UL; fx_nz_pc[i] = (u8)((r >> 16) & 0xFF); }
        fx_nz_ok = 1;
    }
    return fx_nz_pc + off;
}
#endif

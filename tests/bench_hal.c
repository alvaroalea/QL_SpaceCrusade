/* bench_hal.c (T008) - coste en ciclos de las primitivas de dibujo sobre la pantalla real ($20000, con contencion) y sobre un buffer en RAM.
 * Solo QL (sQLux con SQLUX_PROF: MARK n = inicio, n+1 = fin; las diferencias dan los ciclos de 20 repeticiones). Ver tests/bench_hal.sh */
#include <stdio.h>
#include "hal.h"
#define PF_MARK(n) (*(volatile unsigned char *)4 = (unsigned char)(n))
static u8 buf[32768L];
static int to_ram = 0;
u8 *hal_fb(void) { return to_ram ? buf : (u8 *)0x20000L; }
static u8 img[21 * 8 + 64], msk[42 + 8], glyph[11] = { 0x18, 0x3C, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x00, 0x18, 0x3C, 0x00 };
int main(void)
{
    int i, k, m = 0;
    for (i = 0; i < 21 * 8; i++) img[i] = (u8)(i * 7);
    for (i = 0; i < 42; i++) msk[i] = (u8)(0x5A + i);
    for (k = 0; k < 2; k++) {
        to_ram = k;
        PF_MARK(m); for (i = 0; i < 20; i++) hal_rect(16, 16, 16, 21, HAL_AZUL); PF_MARK(m + 1); m += 2;       /* 336 B */
        PF_MARK(m); for (i = 0; i < 20; i++) hal_tile(16, 16, img); PF_MARK(m + 1); m += 2;                    /* 168 B */
        PF_MARK(m); for (i = 0; i < 20; i++) hal_sprite(16, 16, img, msk); PF_MARK(m + 1); m += 2;             /* RMW */
        PF_MARK(m); for (i = 0; i < 20; i++) hal_glyph_h(16, 16, glyph, 11, HAL_BLANCO, HAL_NEGRO); PF_MARK(m + 1); m += 2;   /* 44 B */
        PF_MARK(m); for (i = 0; i < 20; i++) hal_glyph_h(16, 16, glyph, 11, HAL_BLANCO, HAL_TRANSP); PF_MARK(m + 1); m += 2;
        PF_MARK(m); for (i = 0; i < 20; i++) hal_glyph_h(18, 16, glyph, 11, HAL_BLANCO, HAL_TRANSP); PF_MARK(m + 1); m += 2;   /* x no multiplo de 4 */
    }
    printf("fin\n");
    return 0;
}

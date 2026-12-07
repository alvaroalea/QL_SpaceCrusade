/* app_gfx.h - rutinas graficas de la pantalla de partida con referencia en C (app_gfx.c) y version en ensamblador (src/asm/game_asm.asm,
 * -DFX_ASM). Sin dependencias: compilan en PC y en c68. Contrato y medidas: doc/asm/game_asm.md. Formato: Mode 8, 128 bytes por fila,
 * cada palabra = 4 puntos (byte par = verde/flash, byte impar = rojo/azul), color = 4*verde + 2*rojo + azul. */
#ifndef APP_GFX_H
#define APP_GFX_H
#include "types.h"

/* ---- iconos de accion (16 x 32 puntos): se recolorean sin leer la pantalla ---- */
/* Mascara de fondo de un icono: src = tira original (paso 64 bytes, direccion par), eq = 32 filas x 2 longs = 256 bytes (par).
 * Cada long [0][b1][0][b3]: bits 7,5,3,1 de b1/b3 = 1 si el punto (4 por byte) tiene el color bgold (se ignora el flash). */
void ico_mask_c(const u8 *src, u8 *eq, long bgold);
/* Pinta el icono en pantalla (dst, paso 128, par) a partir de la mascara: fondo -> bgnew, resto -> inknew (colores 0..7; el flash queda a 0). */
void ico_paint_c(u8 *dst, const u8 *eq, long bgnew, long inknew);

/* ---- nieve del radar (cambio de equipo, original bank0:82D2) ---- */
#define SNOW_LINES 80                       /* 80 lineas x 10 bytes de ruido = 800 bytes de nz por cuadro */
/* tab: 256 longs (1 KB, direccion par) que construye snow_tab_init: byte de ruido -> 8 puntos blancos/negros (2 palabras). */
void snow_tab_init(u8 *tab);
/* Cuadro de nieve en dst (esquina del radar, par, paso 128): la linea n (0..79) se rellena con nz[10n..10n+9] expandidos (80 puntos = 40 bytes)
 * si ((79 - n) & 15) < c (c = 0 ninguna .. 16 todas); las demas no se tocan. */
void snow_c(u8 *dst, const u8 *nz, long c, const u8 *tab);

#ifdef FX_ASM
void ico_mask_a(const u8 *src, u8 *eq, long bgold);
void ico_paint_a(u8 *dst, const u8 *eq, long bgnew, long inknew);
void snow_a(u8 *dst, const u8 *nz, long c, const u8 *tab);
#define ICO_MASK(src, eq, bg)          ico_mask_a(src, eq, (long)(bg))
#define ICO_PAINT(dst, eq, bg, ink)    ico_paint_a(dst, eq, (long)(bg), (long)(ink))
#define SNOW(dst, nz, c, tab)          snow_a(dst, nz, (long)(c), tab)
#else
#define ICO_MASK(src, eq, bg)          ico_mask_c(src, eq, (long)(bg))
#define ICO_PAINT(dst, eq, bg, ink)    ico_paint_c(dst, eq, (long)(bg), (long)(ink))
#define SNOW(dst, nz, c, tab)          snow_c(dst, nz, (long)(c), tab)
#endif
#endif

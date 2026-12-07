/* app_fx.h - motor del fuego del logotipo del titulo (referencia en C + ensamblador). Ver app_fx.c y doc/asm/fx_asm.md.
 * Trabaja DIRECTAMENTE sobre la pantalla (Mode 8, 128 bytes por fila): el estado del fuego son los puntos rojos de las filas 0..FX_ROWS-1.
 * Formato de un punto rojo: byte impar de la palabra (d1) con el bit "rojo" de cada pixel en las posiciones 7, 5, 3, 1; los bytes pares (d0)
 * quedan a 0. Cada 4 bytes de pantalla = un byte del original (8 puntos): byte 1 = puntos 0..3, byte 3 = puntos 4..7. */
#ifndef APP_FX_H
#define APP_FX_H
#include "types.h"

#define FX_ROWS    63                 /* filas de pantalla que ocupa el fuego */
#define FX_SHIFT   10                 /* el logotipo se superpone 10 filas mas abajo (8 lineas ZX) */
#define FX_IXROWS  42                 /* filas del logotipo (32 lineas ZX): son las filas FX_SHIFT..FX_SHIFT+41 de la copia */
#define FX_IXLEN   (FX_IXROWS * 128L) /* bytes de la copia del logotipo (formato de pantalla) */
#define FX_NZLEN   7940L              /* bytes de ruido que consume una pasada: 62 filas x 32 longs + 1 long */

/* Escaneo: logotipo de 8 colores (filas 0..FX_IXROWS-1 de fb) -> copia en formato de fuego: los puntos BLANCOS (verde, rojo y azul) quedan
 * como puntos rojos; el resto, 0. ix: FX_IXLEN bytes, direccion par. */
void fx_scan_c(const u8 *fb, u8 *ix);

/* Una pasada del fuego (algoritmo del original bank0:DA1F), en el sitio, sobre las filas 0..FX_ROWS-1 de fb:
 *   para k = 1..FX_ROWS-1:  fila k-1 := ((a ^ n0) | n1) & fila k | ix       (a = valor anterior de la fila; al empezar la fila, k)
 * con n0, n1 = dos longs consecutivos del ruido nz (se avanza un long por cada long de fila; la fila 0 no consume: se sobrescribe siempre).
 * ix = copia del logotipo (FX_IXLEN bytes, filas FX_SHIFT.. FX_SHIFT+FX_IXROWS-1) o 0 = sin logotipo (disolucion).
 * fb y nz con direccion par (el ensamblador accede por longs). nz: FX_NZLEN bytes. */
void fx_pass_c(u8 *fb, const u8 *ix, const u8 *nz, int use_ix);

/* Ruido para el fuego y la nieve del radar: en el QL, la ROM ($1000..$3FFF, como el original lee la ROM del Spectrum); en PC, una tabla fija.
 * off = desplazamiento multiplo de 4 en 0..FX_NZMARGEN-1; la ventana util es FX_NZLEN bytes desde ahi. */
#define FX_NZMARGEN 4096L
const u8 *fx_noise(long off);

#ifdef FX_ASM
void fx_scan_a(const u8 *fb, u8 *ix);
void fx_pass_a(u8 *fb, const u8 *ix, const u8 *nz, long use_ix);
#define FX_SCAN(fb, ix)            fx_scan_a(fb, ix)
#define FX_PASS(fb, ix, nz, use)   fx_pass_a(fb, ix, nz, (long)(use))
#else
#define FX_SCAN(fb, ix)            fx_scan_c(fb, ix)
#define FX_PASS(fb, ix, nz, use)   fx_pass_c(fb, ix, nz, use)
#endif
#endif

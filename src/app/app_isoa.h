/* app_isoa.h - rutinas del dibujo isometrico con referencia en C (app_isoa.c) y version en ensamblador (src/asm/iso_asm.asm, -DFX_ASM).
 * Sin dependencias: compilan en PC y en c68. Contrato y medidas: doc/asm/iso_asm.md. Formato: Mode 8, 128 bytes por fila, cada palabra = 4 puntos. */
#ifndef APP_ISOA_H
#define APP_ISOA_H
#include "types.h"

/* tabla de mascaras: byte de mascara de 8 puntos (bit 7 = el de la izquierda) -> long de 2 palabras (cada una con la mascara de byte de 4 puntos repetida) */
void iso_mlut_init(u32 *lut /* 256 longs */);

/* Mezcla un sprite de 8*w8 puntos de ancho y h filas en d (paso 128): d ^= (d ^ s) & m por long (8 puntos = 4 bytes). img paso istride, mask paso mstride
 * (1 bit por punto; mask = NULL: copia). d, img e istride PARES; w8 >= 1, h >= 1. lut = iso_mlut_init. */
void iso_blit_c(u8 *d, const u8 *img, long istride, const u8 *mask, long mstride, long h, long w8, const u32 *lut);

/* Copia rows filas de 72 bytes (18 longs) de src (contiguas) a dst (paso 128). dst y src pares. */
void iso_floor_c(u8 *dst, const u8 *src, long rows);

/* Primera y ultima diferencia entre a[k0..k1-1] y b[k0..k1-1] (longs, pares): -1 = iguales; si no, (primera << 2) | ((ultima + 1) << 18) (en bytes). */
long iso_diff_c(const u32 *a, const u32 *b, long k0, long k1);

/* Copia n bytes (n multiplo de 4, >= 4, direcciones pares) de src a d1 y a d2 a la vez. */
void iso_cpy2_c(const u8 *src, u8 *d1, u8 *d2, long n);

/* memmove de n bytes (n multiplo de 4, >= 0, direcciones pares). */
void iso_rowmov_c(u8 *d, const u8 *o, long n);

#ifdef FX_ASM
void iso_blit_a(u8 *d, const u8 *img, long istride, const u8 *mask, long mstride, long h, long w8, const u32 *lut);
void iso_floor_a(u8 *dst, const u8 *src, long rows);
long iso_diff_a(const u32 *a, const u32 *b, long k0, long k1);
void iso_cpy2_a(const u8 *src, u8 *d1, u8 *d2, long n);
void iso_rowmov_a(u8 *d, const u8 *o, long n);
#define ISO_BLIT(d, img, is, m, ms, h, w8, lut)  iso_blit_a(d, img, (long)(is), m, (long)(ms), (long)(h), (long)(w8), lut)
#define ISO_FLOOR(dst, src, rows)                iso_floor_a(dst, src, (long)(rows))
#define ISO_DIFF(a, b, k0, k1)                   iso_diff_a(a, b, (long)(k0), (long)(k1))
#define ISO_CPY2(src, d1, d2, n)                 iso_cpy2_a(src, d1, d2, (long)(n))
#define ISO_ROWMOV(d, o, n)                      iso_rowmov_a(d, o, (long)(n))
#else
#define ISO_BLIT(d, img, is, m, ms, h, w8, lut)  iso_blit_c(d, img, (long)(is), m, (long)(ms), (long)(h), (long)(w8), lut)
#define ISO_FLOOR(dst, src, rows)                iso_floor_c(dst, src, (long)(rows))
#define ISO_DIFF(a, b, k0, k1)                   iso_diff_c(a, b, (long)(k0), (long)(k1))
#define ISO_CPY2(src, d1, d2, n)                 iso_cpy2_c(src, d1, d2, (long)(n))
#define ISO_ROWMOV(d, o, n)                      iso_rowmov_c(d, o, (long)(n))
#endif
#endif

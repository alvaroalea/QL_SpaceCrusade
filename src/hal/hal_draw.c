/* hal_draw.c - primitivas de dibujo en Mode 8 sobre hal_fb(), comunes a PC y QL (C89, version de referencia).
 * Solo accesos por bytes/pares de bytes: sin problemas de alineacion ni de orden de bytes.
 * Pensada para convertirse en ensamblador (MOVEM.L) solo si el perfil lo pide; aqui prima la claridad. */
#include "hal.h"
#include "qla1.h"

/* patron de 4 pixeles de un solo color: byte par (verde) y byte impar (rojo/azul) */
static u8 pat_e[8], pat_o[8];
/* nibble de 4 pixeles (bit 3 = pixel izquierdo) -> mascara de la palabra (los dos bytes; pixel p = bits 7-2p y 6-2p) */
static u8 nib_mask[16];
static int tablas_ok = 0;

static void tablas(void)
{
    int c, n, p;
    if (tablas_ok) return;
    for (c = 0; c < 8; c++) {
        pat_e[c] = (c & 4) ? 0xAA : 0;
        pat_o[c] = (u8)(((c & 2) ? 0xAA : 0) | ((c & 1) ? 0x55 : 0));
    }
    for (n = 0; n < 16; n++) {
        int m = 0;
        for (p = 0; p < 4; p++)
            if (n & (8 >> p)) m |= 3 << (6 - 2 * p);
        nib_mask[n] = (u8)m;
    }
    tablas_ok = 1;
}

#ifdef SC_ASM
#define hal_rect hal_rect_c             /* T012: referencia en C; hal_rect (abajo) usa el ensamblador en el caso normal */
#endif
int hal_rect(int x, int y, int w, int h, int color)
{
    u8 *fb = hal_fb(), *d;
    u8 e, o;
    int x1 = x + w, y1 = y + h, yy, n;
    tablas();
    if ((x & 3) || (w & 3)) return -1;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > HAL_W) x1 = HAL_W;
    if (y1 > HAL_H) y1 = HAL_H;
    e = pat_e[color & 7]; o = pat_o[color & 7];
    n = (x1 - x) >> 2;                                    /* palabras por fila */
    if (n <= 0) return 0;
    if (e == o) {                                         /* negro / blanco: bytes iguales */
        for (yy = y; yy < y1; yy++) {
            int k = n;
            d = fb + ((long)yy << 7) + (x >> 2) * 2;
            do { *d++ = e; *d++ = e; } while (--k);
        }
        return 0;
    }
    for (yy = y; yy < y1; yy++) {
        int k = n;
        d = fb + ((long)yy << 7) + (x >> 2) * 2;
        do { *d++ = e; *d++ = o; } while (--k);
    }
    return 0;
}

#ifdef SC_ASM
#undef hal_rect
extern void hal_rect_a(u8 *d, long nw, long h, long pat);
extern void hal_blit16_a(u8 *d, const u8 *img, long istride, const u8 *mask, long mstride, long h);
extern void hal_glyph_a(u8 *d, const u8 *g, long h, long xo, long fgw, long bgw);
int hal_rect(int x, int y, int w, int h, int color)
{
    u8 *fb = hal_fb(), *d;
    int x1 = x + w, y1 = y + h;
    tablas();
    if ((x & 3) || (w & 3)) return -1;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > HAL_W) x1 = HAL_W;
    if (y1 > HAL_H) y1 = HAL_H;
    if (x1 <= x || y1 <= y) return 0;
    d = fb + ((long)y << 7) + (x >> 2) * 2;
    if ((long)d & 1) return hal_rect_c(x, y, x1 - x, y1 - y, color);
    hal_rect_a(d, (x1 - x) >> 2, y1 - y, ((long)pat_e[color & 7] << 8) | pat_o[color & 7]);
    return 0;
}
#endif

void hal_clear(int color)
{
    (void)hal_rect(0, 0, HAL_W, HAL_H, color);
}

static int blit_clip(int x, int y, int w, int h, const u8 *img, int istride, const u8 *mask, int mstride)
{
    u8 *fb = hal_fb(), *d;
    int words = w >> 2, row, wd, wx;
    tablas();
    if ((x & 3) || (w & 3)) return -1;
    for (row = 0; row < h; row++, img += istride) {
        const u8 *s = img;
        const u8 *mk;
        if (mask) { mk = mask + (long)row * mstride; }
        else mk = 0;
        if (y + row < 0 || y + row >= HAL_H) continue;
        d = fb + ((long)(y + row) << 7) + (x >> 2) * 2;
        wx = x >> 2;
        for (wd = 0; wd < words; wd++, s += 2, d += 2, wx++) {
            if (wx < 0 || wx >= 64) continue;
            if (!mk) { d[0] = s[0]; d[1] = s[1]; }
            else {
                u8 m = nib_mask[(wd & 1) ? (mk[wd >> 1] & 15) : (mk[wd >> 1] >> 4)];
                d[0] = (u8)((d[0] & ~m) | (s[0] & m));
                d[1] = (u8)((d[1] & ~m) | (s[1] & m));
            }
        }
    }
    return 0;
}

/* T008: sin recorte (el caso normal) cada fila se copia/mezcla sin comprobar nada por palabra; el ancho 16 (tiles y sprites)
 * va desenrollado. Mezcla con mascara: d ^= (d ^ s) & m  ==  (d & ~m) | (s & m). */
#ifdef SC_ASM
#define hal_blit hal_blit_c             /* T012: referencia en C */
#endif
int hal_blit(int x, int y, int w, int h, const u8 *img, int istride, const u8 *mask, int mstride)
{
    u8 *d, *fb = hal_fb();
    int row, words = w >> 2, wd;
    tablas();
    if ((x & 3) || (w & 3)) return -1;
    if (x < 0 || x + w > HAL_W || y < 0 || y + h > HAL_H || w <= 0) return blit_clip(x, y, w, h, img, istride, mask, mstride);
    d = fb + ((long)y << 7) + (x >> 2) * 2;
    if (!mask) {
        if (w == 16) {
            for (row = 0; row < h; row++, img += istride, d += 128) {
                d[0] = img[0]; d[1] = img[1]; d[2] = img[2]; d[3] = img[3];
                d[4] = img[4]; d[5] = img[5]; d[6] = img[6]; d[7] = img[7];
            }
            return 0;
        }
        for (row = 0; row < h; row++, img += istride, d += 128) {
            const u8 *s = img;
            u8 *q = d;
            int n = words * 2;
            while (n--) *q++ = *s++;
        }
        return 0;
    }
    if (w == 16) {
        for (row = 0; row < h; row++, img += istride, mask += mstride, d += 128) {
            u8 m0 = nib_mask[mask[0] >> 4], m1 = nib_mask[mask[0] & 15], m2 = nib_mask[mask[1] >> 4], m3 = nib_mask[mask[1] & 15];
            d[0] ^= (u8)((d[0] ^ img[0]) & m0); d[1] ^= (u8)((d[1] ^ img[1]) & m0);
            d[2] ^= (u8)((d[2] ^ img[2]) & m1); d[3] ^= (u8)((d[3] ^ img[3]) & m1);
            d[4] ^= (u8)((d[4] ^ img[4]) & m2); d[5] ^= (u8)((d[5] ^ img[5]) & m2);
            d[6] ^= (u8)((d[6] ^ img[6]) & m3); d[7] ^= (u8)((d[7] ^ img[7]) & m3);
        }
        return 0;
    }
    for (row = 0; row < h; row++, img += istride, mask += mstride, d += 128) {
        const u8 *s = img, *mk = mask;
        u8 *q = d;
        for (wd = 0; wd < words; wd++, s += 2, q += 2) {
            u8 m = nib_mask[(wd & 1) ? (mk[wd >> 1] & 15) : (mk[wd >> 1] >> 4)];
            q[0] ^= (u8)((q[0] ^ s[0]) & m); q[1] ^= (u8)((q[1] ^ s[1]) & m);
        }
    }
    return 0;
}

#ifdef SC_ASM
#undef hal_blit
/* T012: ancho 16 sin recorte con todo alineado (par) en ensamblador; el resto, por la referencia en C */
int hal_blit(int x, int y, int w, int h, const u8 *img, int istride, const u8 *mask, int mstride)
{
    u8 *d;
    if (w == 16 && h > 0 && x >= 0 && x + w <= HAL_W && y >= 0 && y + h <= HAL_H && !(x & 3)) {
        d = hal_fb() + ((long)y << 7) + (x >> 2) * 2;
        if (!(((long)d | (long)img | (long)mask | (long)istride | (long)mstride) & 1)) {
            hal_blit16_a(d, img, istride, mask, mstride, h);
            return 0;
        }
    }
    return hal_blit_c(x, y, w, h, img, istride, mask, mstride);
}
#endif

int hal_tile(int x, int y, const u8 *tile)
{
    return hal_blit(x, y, HAL_TILE_W, HAL_TILE_H, tile, 8, (const u8 *)0, 0);
}

int hal_sprite(int x, int y, const u8 *img, const u8 *mask)
{
    return hal_blit(x, y, HAL_TILE_W, HAL_TILE_H, img, 8, mask, 2);
}

/* glifo de h filas (8 puntos de ancho, 1 bit/pixel) en cualquier x: la fila se desplaza (x & 3) puntos y ocupa hasta 3 palabras */
static void glyph_clip(int x, int y, const u8 *g, int h, int fg, int bg)
{
    u8 *fb = hal_fb(), *d;
    u8 fe, fo, be = 0, bo = 0;
    int row, k, wx0 = x >> 2, xo = x & 3, nw = xo ? 3 : 2, wx;
    tablas();
    fe = pat_e[fg & 7]; fo = pat_o[fg & 7];
    if (bg >= 0) { be = pat_e[bg & 7]; bo = pat_o[bg & 7]; }
    for (row = 0; row < h; row++) {
        unsigned v = ((unsigned)g[row] << 4) >> xo;       /* 12 bits = 3 nibbles de 4 puntos */
        unsigned vb = bg >= 0 ? (((unsigned)0xFF << 4) >> xo) : 0;   /* puntos que cubre el glifo (fondo solo dentro de sus 8 puntos) */
        if (y + row < 0 || y + row >= HAL_H) continue;
        d = fb + ((long)(y + row) << 7) + wx0 * 2;
        for (k = 0; k < nw; k++, d += 2) {
            int sh = 8 - 4 * k;
            u8 m = nib_mask[(v >> sh) & 15];
            u8 mb = nib_mask[(vb >> sh) & 15];            /* zona que se escribe */
            wx = wx0 + k;
            if (wx < 0 || wx >= 64) continue;
            if (bg >= 0) {
                d[0] = (u8)((d[0] & ~mb) | (fe & m) | (be & mb & ~m));
                d[1] = (u8)((d[1] & ~mb) | (fo & m) | (bo & mb & ~m));
            } else {
                d[0] = (u8)((d[0] & ~m) | (fe & m));
                d[1] = (u8)((d[1] & ~m) | (fo & m));
            }
        }
    }
}

/* T008: camino rapido sin recorte: mascaras de columna del fondo fuera del bucle de filas y sin desplazamientos variables */
#ifdef SC_ASM
#define hal_glyph_h hal_glyph_h_c       /* T012: referencia en C */
#endif
void hal_glyph_h(int x, int y, const u8 *g, int h, int fg, int bg)
{
    u8 *fb = hal_fb(), *d;
    u8 fe, fo, be = 0, bo = 0, mb0, mb1, mb2, m0, m1, m2;
    int row, wx0 = x >> 2, xo = x & 3, nw = xo ? 3 : 2;
    unsigned v;
    tablas();
    if (wx0 < 0 || wx0 + nw > 64 || y < 0 || y + h > HAL_H) { glyph_clip(x, y, g, h, fg, bg); return; }
    fe = pat_e[fg & 7]; fo = pat_o[fg & 7];
    if (bg >= 0) { be = pat_e[bg & 7]; bo = pat_o[bg & 7]; }
    {
        unsigned vb = bg >= 0 ? (((unsigned)0xFF << 4) >> xo) : 0;
        mb0 = nib_mask[(vb >> 8) & 15]; mb1 = nib_mask[(vb >> 4) & 15]; mb2 = nib_mask[vb & 15];
    }
    d = fb + ((long)y << 7) + wx0 * 2;
    if (xo == 0) {                                   /* x multiplo de 4: el glifo ocupa justo 2 palabras */
        if (bg >= 0) {                               /* con fondo: se escribe sin leer la pantalla */
            for (row = 0; row < h; row++, d += 128) {
                m0 = nib_mask[g[row] >> 4]; m1 = nib_mask[g[row] & 15];
                d[0] = (u8)((fe & m0) | (be & ~m0)); d[1] = (u8)((fo & m0) | (bo & ~m0));
                d[2] = (u8)((fe & m1) | (be & ~m1)); d[3] = (u8)((fo & m1) | (bo & ~m1));
            }
        } else {
            for (row = 0; row < h; row++, d += 128) {
                if (!g[row]) continue;
                m0 = nib_mask[g[row] >> 4]; m1 = nib_mask[g[row] & 15];
                if (m0) { d[0] = (u8)((d[0] & ~m0) | (fe & m0)); d[1] = (u8)((d[1] & ~m0) | (fo & m0)); }
                if (m1) { d[2] = (u8)((d[2] & ~m1) | (fe & m1)); d[3] = (u8)((d[3] & ~m1) | (fo & m1)); }
            }
        }
        return;
    }
    for (row = 0; row < h; row++, d += 128) {
        v = ((unsigned)g[row] << 4) >> xo;
        m0 = nib_mask[(v >> 8) & 15]; m1 = nib_mask[(v >> 4) & 15];
        if (bg >= 0) {
            d[0] = (u8)((d[0] & ~mb0) | (fe & m0) | (be & mb0 & ~m0));
            d[1] = (u8)((d[1] & ~mb0) | (fo & m0) | (bo & mb0 & ~m0));
            d[2] = (u8)((d[2] & ~mb1) | (fe & m1) | (be & mb1 & ~m1));
            d[3] = (u8)((d[3] & ~mb1) | (fo & m1) | (bo & mb1 & ~m1));
            if (nw == 3) {
                m2 = nib_mask[v & 15];
                d[4] = (u8)((d[4] & ~mb2) | (fe & m2) | (be & mb2 & ~m2));
                d[5] = (u8)((d[5] & ~mb2) | (fo & m2) | (bo & mb2 & ~m2));
            }
        } else {
            if (m0) { d[0] = (u8)((d[0] & ~m0) | (fe & m0)); d[1] = (u8)((d[1] & ~m0) | (fo & m0)); }
            if (m1) { d[2] = (u8)((d[2] & ~m1) | (fe & m1)); d[3] = (u8)((d[3] & ~m1) | (fo & m1)); }
            if (nw == 3) {
                m2 = nib_mask[v & 15];
                if (m2) { d[4] = (u8)((d[4] & ~m2) | (fe & m2)); d[5] = (u8)((d[5] & ~m2) | (fo & m2)); }
            }
        }
    }
}

#ifdef SC_ASM
#undef hal_glyph_h
void hal_glyph_h(int x, int y, const u8 *g, int h, int fg, int bg)
{
    int wx0 = x >> 2, nw = (x & 3) ? 3 : 2;
    u8 *d;
    tablas();
    if (h > 0 && wx0 >= 0 && wx0 + nw <= 64 && y >= 0 && y + h <= HAL_H) {
        d = hal_fb() + ((long)y << 7) + wx0 * 2;
        if (!((long)d & 1)) {
            hal_glyph_a(d, g, h, x & 3, ((long)pat_e[fg & 7] << 8) | pat_o[fg & 7],
                        bg >= 0 ? (((long)pat_e[bg & 7] << 8) | pat_o[bg & 7]) : -1L);
            return;
        }
    }
    hal_glyph_h_c(x, y, g, h, fg, bg);
}
#endif

void hal_glyph(int x, int y, const u8 *g8, int fg, int bg)
{
    hal_glyph_h(x, y, g8, 8, fg, bg);
}

/* ---- fuente QLA1 128x176 -> 256 glifos de 11 bytes (1 bit/pixel, bit 7 = izquierda) ---- */
static u8 font1[256 * HAL_FONT_H];
static int font_ok = 0;

int hal_font_load(const void *bundle)
{
    const u8 *p;
    QlaImg im;
    long l = qla_bundle_find((const qla_u8 *)bundle, 0x7FFFFFFFL, 0, &p);
    int c, r;
    if (!l || qla_parse(p, l, &im) != 0 || im.w != 128 || im.h != 176 || !im.mask) return -1;
    for (c = 0; c < 256; c++)
        for (r = 0; r < HAL_FONT_H; r++)
            font1[c * HAL_FONT_H + r] = im.mask[(long)((c >> 4) * HAL_FONT_H + r) * im.mstride + (c & 15)];
    font_ok = 1;
    return 0;
}

u8 *hal_font_raw(void) { return font1; }
void hal_font_raw_done(void) { font_ok = 1; }

const u8 *hal_font_glyph(int c) { return font_ok ? font1 + (c & 255) * HAL_FONT_H : (const u8 *)0; }

void hal_text(int x, int y, const char *s, int fg, int bg)
{
    if (!font_ok) return;
    for (; *s; s++, x += 8) {
        if (x >= HAL_W) break;
        hal_glyph_h(x, y, font1 + (u8)*s * HAL_FONT_H, HAL_FONT_H, fg, bg);
    }
}

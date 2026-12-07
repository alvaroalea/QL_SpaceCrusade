/* qla1.c - ver qla1.h. Version de referencia en C89 (sin multiplicaciones en el bucle interno de la fila). */
#include "qla1.h"

static unsigned qla_u16(const qla_u8 *p) { return ((unsigned)p[0] << 8) | p[1]; }
static unsigned long qla_u32(const qla_u8 *p) { return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | p[3]; }

int qla_parse(const qla_u8 *d, long len, QlaImg *im)
{
    unsigned long ps, ms;
    if (len < 32 || d[0] != 'Q' || d[1] != 'L' || d[2] != 'A' || d[3] != '1') return -1;
    if (qla_u16(d + 4) != 32) return -2;
    im->w = (int)qla_u16(d + 8); im->h = (int)qla_u16(d + 10); im->stride = (int)qla_u16(d + 12);
    im->mode = d[14];
    ps = qla_u32(d + 18); ms = qla_u32(d + 22);
    if ((im->mode != 4 && im->mode != 8) || 32L + (long)ps + (long)ms > len) return -2;
    im->scr = d + 32;
    im->mask = (qla_u16(d + 6) & 1) && ms ? d + 32 + ps : (const qla_u8 *)0;
    im->mstride = (im->w + 7) >> 3;
    return 0;
}

long qla_bundle_find(const qla_u8 *bd, long len, int key, const qla_u8 **p)
{
    int n, i;
    if (len < 8 || bd[0] != 'Q' || bd[1] != 'L' || bd[2] != 'B' || bd[3] != 'D') return 0;
    n = (int)qla_u16(bd + 4);
    for (i = 0; i < n; i++) {
        const qla_u8 *e = bd + 8 + 12 * i;
        if ((int)qla_u16(e) == key) {
            unsigned long o = qla_u32(e + 4), l = qla_u32(e + 8);
            if ((long)(o + l) > len) return 0;
            *p = bd + o;
            return (long)l;
        }
    }
    return 0;
}

/* mascara de 1 bit por pixel -> mascara de palabra de pantalla: modo 4 (8 px: el mismo byte en los dos bytes de la palabra),
 * modo 8 (4 px: pixel p en los bits 7-2p y 6-2p de ambos bytes) */
static void qla_wordmask(int mode, unsigned bits, qla_u8 *m0, qla_u8 *m1)
{
    unsigned r = 0, p;
    if (mode == 4) { *m0 = *m1 = (qla_u8)bits; return; }
    for (p = 0; p < 4; p++)
        if (bits & (8u >> p)) r |= 3u << (6 - 2 * p);
    *m0 = *m1 = (qla_u8)r;
}

int qla_blit(const QlaImg *im, qla_u8 *screen, int x, int y)
{
    int ppw = im->mode == 4 ? 8 : 4;            /* pixeles por palabra */
    int words = (im->w + ppw - 1) / ppw, row, wd;
    if (x % ppw) return -3;
    for (row = 0; row < im->h; row++) {
        const qla_u8 *s = im->scr + (long)row * im->stride;
        qla_u8 *d;
        if (y + row < 0 || y + row >= 256) continue;
        d = screen + (long)(y + row) * 128 + (x / ppw) * 2;
        for (wd = 0; wd < words && (x / ppw + wd) < 64; wd++, s += 2, d += 2) {
            if (!im->mask) { d[0] = s[0]; d[1] = s[1]; }
            else {
                unsigned bits = im->mask[(long)row * im->mstride + (wd * ppw >> 3)];
                qla_u8 m0, m1;
                if (ppw == 4) bits = (bits >> ((wd & 1) ? 0 : 4)) & 15;
                qla_wordmask(im->mode, bits, &m0, &m1);
                d[0] = (qla_u8)((d[0] & ~m0) | (s[0] & m0));
                d[1] = (qla_u8)((d[1] & ~m1) | (s[1] & m1));
            }
        }
    }
    return 0;
}

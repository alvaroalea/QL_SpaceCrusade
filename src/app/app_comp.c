/* app_comp.c - compositor QLCP1 (T013). comp.bin se precarga entero en memoria (comp_load) y no se libera; las imagenes de ui.bin tambien de memoria. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "app_comp.h"

#define UI_MAXK 256

static u8 *cm_buf = 0;                /* comp.bin entero (pequeno): se lee una vez y no se libera, para poder quitar el disco */
static long cm_len = 0;
static u8 *ui_buf = 0;
static long ui_len = 0;
static const u8 *ui_p[UI_MAXK];
static long ui_l[UI_MAXK];
static QlaImg ui_tmp;                 /* resultado de comp_ui: valido hasta la siguiente llamada */
static u8 ui_ok[UI_MAXK];
/* forma 1 bit/pixel (ancho <= 8) de una imagen: filas con bit 7 = pixel izquierdo; pixel opaco y no negro */
typedef struct { u8 ok, h; u8 rows[12]; } Shape;
static Shape shp[UI_MAXK];

static u32 be32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
static int be16(const u8 *p) { return (p[0] << 8) | p[1]; }

void comp_unload(void)
{
    if (ui_buf) free(ui_buf);
    ui_buf = 0; ui_len = 0;
    memset(ui_ok, 0, sizeof ui_ok);
    memset(shp, 0, sizeof shp);
}

static int cm_ensure(void)
{
    FILE *f;
    long n;
    u8 *b;
    if (cm_buf) return 0;
    f = fopen(ui_path("comp"), "rb");
    if (!f) return -1;
    fseek(f, 0L, SEEK_END); n = ftell(f); fseek(f, 0L, SEEK_SET);
    b = (n >= 8L) ? (u8 *)malloc((size_t)n) : 0;
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { if (b) free(b); fclose(f); return -2; }
    fclose(f);
    if (memcmp(b, "QLBD", 4) != 0) { free(b); return -3; }
    cm_buf = b; cm_len = n;
    return 0;
}

int comp_load(void)
{
    FILE *f;
    long n;
    int i, cnt;
    TM_BEGIN();
    (void)cm_ensure();                    /* comp.bin: precargado una vez (si falla, comp_draw lo intenta de nuevo) */
    if (ui_buf) return 0;
    f = fopen(ui_path("ui"), "rb");
    if (!f) return -1;
    fseek(f, 0L, SEEK_END); n = ftell(f); fseek(f, 0L, SEEK_SET);
    ui_buf = (u8 *)malloc((size_t)n);
    if (!ui_buf || fread(ui_buf, 1, (size_t)n, f) != (size_t)n) { fclose(f); if (ui_buf) free(ui_buf); ui_buf = 0; return -2; }
    fclose(f);
    ui_len = n;
    memset(ui_ok, 0, sizeof ui_ok); memset(shp, 0, sizeof shp);
    if (n < 8 || memcmp(ui_buf, "QLBD", 4) != 0) { comp_unload(); return -3; }
    cnt = be16(ui_buf + 4);
    for (i = 0; i < cnt; i++) {
        const u8 *e = ui_buf + 8 + 12 * i;
        int k = be16(e);
        u32 o = be32(e + 4), l = be32(e + 8);
        if (k >= UI_MAXK || (long)(o + l) > n) continue;
        ui_p[k] = ui_buf + o; ui_l[k] = (long)l;
        ui_ok[k] = 1;
    }
    TM_END("comp_load(ui.bin)");
    return 0;
}

const QlaImg *comp_ui(int key)
{
    if (key < 0 || key >= UI_MAXK || !ui_ok[key] || qla_parse(ui_p[key], ui_l[key], &ui_tmp) != 0) return (const QlaImg *)0;
    return &ui_tmp;
}

/* color (0..7) del pixel (x,y) de una imagen QL8 (solo para el camino lento de BLOCK fuera de rejilla) */
static int px_color(const QlaImg *im, int x, int y)
{
    const u8 *w = im->scr + (long)y * im->stride + (x >> 2) * 2;
    int s = 2 * (3 - (x & 3));
    return (((w[0] >> (s + 1)) & 1) << 2) | (((w[1] >> (s + 1)) & 1) << 1) | ((w[1] >> s) & 1);
}

static int px_opaque(const QlaImg *im, int x, int y)
{
    if (!im->mask) return 1;
    return (im->mask[(long)y * im->mstride + (x >> 3)] >> (7 - (x & 7))) & 1;
}

/* nibble (bit 3 = pixel izquierdo) de los 4 pixeles de una palabra que no son negros: verde/rojo en el bit s+1 y azul en el bit s */
static u8 nib_nz[256];
static int nib_ok = 0;

static void nib_tablas(void)
{
    int m, k;
    for (m = 0; m < 256; m++) {                       /* m = (e | o | o<<1) & 0xAA */
        int n = 0;
        for (k = 0; k < 4; k++) if (m & (2 << (2 * (3 - k)))) n |= 8 >> k;
        nib_nz[m] = (u8)n;
    }
    nib_ok = 1;
}

/* 8 pixeles (columna cg de 8) de la fila r: bit 7 = izquierdo; puesto si el pixel es opaco y no negro */
static u8 row_bits(const QlaImg *im, int r, int cg)
{
    const u8 *w = im->scr + (long)r * im->stride + cg * 4;
    int n = nib_nz[(w[0] | w[1] | (w[1] << 1)) & 0xAA] << 4;
    if (cg * 8 + 4 < im->w) n |= nib_nz[(w[2] | w[3] | (w[3] << 1)) & 0xAA];
    if (im->mask) n &= im->mask[(long)r * im->mstride + cg];
    if (cg * 8 + 8 > im->w) n &= (0xFF00 >> (im->w - cg * 8)) & 0xFF;
    return (u8)n;
}

static const Shape *shape_of(int key)
{
    Shape *s;
    const QlaImg *im;
    int y;
    if (key < 0 || key >= UI_MAXK) return 0;
    s = &shp[key];
    if (s->ok) return s;
    im = comp_ui(key);
    if (!im || im->w > 8 || im->h > 11) return 0;
    if (!nib_ok) nib_tablas();
    s->h = (u8)im->h;
    for (y = 0; y < im->h; y++) s->rows[y] = row_bits(im, y, 0);
    s->ok = 1;
    return s;
}

/* filas de un glifo de 11 (h == 10: se quita una fila por encima del cuerpo de la letra, asi la base queda a la misma altura que en las filas de 11).
 * Fila 0 en blanco (letras, cifras...): se quita la 0, no se pierde nada y las barras de arriba y de abajo siguen con 2 filas (la S, la E...).
 * Con tinta en la fila 0 (acentos, signos): la primera fila repetida entre la 1 y la 3 (la tilde de 3 filas pasa a 2) o, si no hay, la 1. */
static void glyph_rows(const u8 *g, int h, u8 *out)
{
    int i, k = 0, d = 1;
    if (h >= 11) { for (i = 0; i < 11; i++) out[i] = g[i]; return; }
    if (!g[0]) d = 0;
    else for (i = 1; i <= 3; i++) if (g[i] == g[i + 1]) { d = i; break; }
    for (i = 0; i < 11; i++) if (i != d) out[k++] = g[i];
}

void comp_text(int x, int y, int h, const char *s, int fg, int bg)
{
    u8 t[11];
    const u8 *g;
    cur_hide();
    for (; *s; s++, x += 8) {
        if (x >= HAL_W) break;
        g = hal_font_glyph((u8)*s);
        if (!g) return;
        if (h >= 11) hal_glyph_h(x, y, g, 11, fg, bg);
        else { glyph_rows(g, 10, t); hal_glyph_h(x, y, t, 10, fg, bg); }
    }
}

void comp_text_c(int cx, int y, int h, const char *s, int fg, int bg)
{
    comp_text(cx - 4 * (int)strlen(s), y, h, s, fg, bg);
}

static void shape_draw(const Shape *s, int x, int y, int h, int ink, int skip1)
{
    u8 t[12];
    int i, n = s->h;
    if (skip1 && n > h) { t[0] = s->rows[0]; for (i = 1; i < h; i++) t[i] = s->rows[i + 1]; n = h; }
    else { for (i = 0; i < n; i++) t[i] = s->rows[i]; if (n > h) n = h; }
    hal_glyph_h(x, y, t, n, ink, HAL_TRANSP);
}

static int fill_any(int x, int y, int w, int h, int c)
{
    int i, j;
    if (!((x | w) & 3)) return hal_rect(x, y, w, h, c);
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) ui_px(x + i, y + j, c);
    return 0;
}

static void block(const QlaImg *im, int x, int y, int ink)
{
    int cg, r, c, ncg = (im->w + 7) >> 3;
    u8 t[40];
    if (ink == 255) {
        if (!(x & 3)) { hal_blit(x, y, im->w, im->h, im->scr, im->stride, im->mask, im->mstride); return; }
        for (r = 0; r < im->h; r++) for (c = 0; c < im->w; c++) if (px_opaque(im, c, r)) ui_px(x + c, y + r, px_color(im, c, r));
        return;
    }
    if (!nib_ok) nib_tablas();
    for (cg = 0; cg < ncg; cg++) {
        int h = im->h > 40 ? 40 : im->h;
        for (r = 0; r < h; r++) t[r] = row_bits(im, r, cg);
        hal_glyph_h(x + cg * 8, y, t, h, ink, HAL_TRANSP);
    }
}

static void trama(int x, int y, int w, int h, int papel)
{
    int r, cg;
    for (r = 0; r < h; r++) {
        for (cg = 0; cg < w; cg += 8) {
            int n = w - cg < 8 ? w - cg : 8;
            u8 pat = (u8)(((x + cg + y + r) & 1) ? 0xAA : 0x55);        /* pixel j puesto si (x+cg+j+y+r) es impar */
            if (n < 8) pat = (u8)(pat & (0xFF << (8 - n)));
            hal_glyph_h(x + cg, y + r, &pat, 1, papel, HAL_TRANSP);
        }
    }
}

static int inside(const int *sk, int x, int y) { return sk && x >= sk[0] && y >= sk[1] && x < sk[2] && y < sk[3]; }

int comp_run(const u8 *b, const int *skip)
{
    int n, op, i;
    const u8 *p;
    if (memcmp(b, "QLCP", 4) != 0 || b[4] != 1) return -1;
    n = be16(b + 6); p = b + 8;
    cur_hide();
    for (i = 0; i < n; i++) {
        op = *p++;
        if (op == 0) break;
        if (op == 1 || op == 6) {
            int x = be16(p), y = be16(p + 2), w = be16(p + 4), h = be16(p + 6), c = p[8];
            p += 9;
            if (op == 1) { if (!inside(skip, x, y)) fill_any(x, y, w, h, c); }
            else trama(x, y, w, h, c);
        } else if (op == 2) {
            int x = be16(p), y = be16(p + 2), ink = p[4], ln = p[5], k, h = COMP_HCELL(y);
            u8 t[11];
            p += 6;
            if (!inside(skip, x, y))
                for (k = 0; k < ln; k++) {
                    const u8 *g = hal_font_glyph(p[k]);
                    if (!g) break;
                    glyph_rows(g, h, t);
                    hal_glyph_h(x + 8 * k, y, t, h, ink, HAL_TRANSP);
                }
            p += ln;
        } else if (op >= 3 && op <= 5) {
            int key = be16(p), x = be16(p + 2), y = be16(p + 4), ink = p[6];
            const Shape *s;
            p += 7;
            if (op == 4) { const QlaImg *im = comp_ui(key); if (im) block(im, x, y, ink); }
            else if ((s = shape_of(key)) != 0) {
                if (op == 3) { int h = COMP_HCELL(y); shape_draw(s, x, y, h, ink, h == 10); }
                else shape_draw(s, x, y, 8, ink, 0);
            }
        } else if (op == 7) {
            int w = p[4], h = p[5], nt = p[6], r, c;
            const u8 *keys = p + 7, *cel = keys + 2 * nt, *at = cel + w * h;
            for (r = 0; r < h; r++) {
                int y = (r * 336 + 16) >> 5, hh = COMP_HCELL(y);
                for (c = 0; c < w; c++) {
                    int t = cel[r * w + c], a = at[r * w + c];
                    const Shape *s;
                    if (a >> 4) hal_rect(c * 8, y, 8, hh, a >> 4);       /* el papel va aunque la celda no tenga dibujo (esquina del marco) */
                    if (!t) continue;
                    if ((s = shape_of(be16(keys + 2 * (t - 1)))) != 0) shape_draw(s, c * 8, y, hh, a & 7, hh == 10);
                }
            }
            p = at + w * h;
        } else return -2;
    }
    return 0;
}

int comp_draw(int key, const int *skip)
{
    const u8 *blob = 0;
    long off, len = 0;
    int n, i, r, rc;
    TM_BEGIN();
    rc = cm_ensure();
    if (rc != 0) return rc;
    n = be16(cm_buf + 4);
    for (i = 0; i < n && 8L + 12L * (i + 1) <= cm_len; i++) {
        const u8 *e = cm_buf + 8 + 12 * i;
        if (be16(e) == key) { off = (long)be32(e + 4); len = (long)be32(e + 8); if (off >= 0 && off + len <= cm_len) blob = cm_buf + off; break; }
    }
    if (!blob) return -3;
    cur_hide();
    (void)hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    r = comp_run(blob, skip);
    ui_cursor_reset();
    TM_END("comp_draw");
    return r;
}

/* un bloque de ui.bin con su tinta (255 = colores propios); devuelve 0 si no esta */
int comp_block(int key, int x, int y, int ink)
{
    const QlaImg *im = comp_ui(key);
    if (!im) return -1;
    cur_hide();
    block(im, x, y, ink);
    return 0;
}

/* una tesela mono 8x11 de ui.bin (marco_tiles) en (x,y) con la altura de celda que toca a esa y (11 o 10, como la operacion TILE); 0 = ok */
int comp_tile(int key, int x, int y, int ink)
{
    const Shape *s = shape_of(key);
    int h = COMP_HCELL(y);
    if (!s) return -1;
    cur_hide();
    shape_draw(s, x, y, h, ink, h == 10);
    return 0;
}

int comp_block_size(int key, int *w, int *h)
{
    const QlaImg *im = comp_ui(key);
    if (!im) return -1;
    *w = im->w; *h = im->h;
    return 0;
}

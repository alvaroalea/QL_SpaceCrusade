/* app_ui.c - utilidades de interfaz: carga de assets, cursor con guardado/restauro, texto, entrada (HAL o bot), capturas de prueba. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "qla1.h"
#include "sc_campana.h"
#ifdef PLAT_QL
#include "qlvars.h"
#endif

u32 ui_frames = 0;
static u8 *bnd_tiles = 0, *bnd_u2d = 0;
static const u8 *tile_img[128];
static const u8 *u2d_img_t[U2D_N], *u2d_msk_t[U2D_N];
static char dpre[48];
static char gamef[24] = SC_GAME_FICHERO;            /* game_s_bin / game_e_bin... (ui_prefix) */
static char camdef[24] = SC_CAM_FICHERO;            /* spacecrusade_s_cam / spacecrusade_e_cam... (ui_prefix) */
static char pbuf[96];
static int idioma_fijo = 0, raton_fijo = 0, font_ok = 0;   /* L$ / M$ ya definidas por quien lanza el juego (pruebas, otros arranques): no se pregunta */

/* ---- rutas: QL "flp1_<pkg>_bin" (prefijo en la variable D$ de SuperBASIC), PC "assets/build/<pkg>.bin" ---- */
const char *ui_path(const char *pkg)
{
#ifdef PLAT_QL
    strcpy(pbuf, dpre); strcat(pbuf, pkg); strcat(pbuf, "_bin");
#else
    strcpy(pbuf, dpre); strcat(pbuf, pkg); strcat(pbuf, ".bin");
#endif
    return pbuf;
}

static u8 *load_file(const char *p, long *len)
{
    FILE *f = fopen(p, "rb");
    u8 *b;
    long n;
    if (!f) return 0;
    fseek(f, 0L, SEEK_END); n = ftell(f); fseek(f, 0L, SEEK_SET);
    b = (u8 *)malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = 0; }
    fclose(f);
    *len = n;
    return b;
}

static long be32(const u8 *p) { return ((long)p[0] << 24) | ((long)p[1] << 16) | ((long)p[2] << 8) | (long)p[3]; }
static int be16(const u8 *p) { return (p[0] << 8) | p[1]; }

const char *ui_data_dir(void)
{
#ifdef PLAT_QL
    return dpre;                                  /* D$ ("flp1_", "win1_"...) */
#else
    return "build/final/";                         /* PC: lo deja `make campana` */
#endif
}

const char *ui_cam_defecto(void)
{
    return camdef;
}

const char *ui_game_fichero(void)
{
    return gamef;
}

void ui_set_idioma(char l)                       /* l = 's' (espanol), 'e' (ingles)...: ficheros de textos y de campana por defecto del idioma */
{
    sprintf(camdef, "spacecrusade_%c_cam", l | 32);
    sprintf(gamef, "game_%c_bin", l | 32);
}

int ui_idioma_fijo(void) { return idioma_fijo; }
int ui_raton_fijo(void) { return raton_fijo; }

int ui_font_init(void)                            /* la fuente sola (antes de la pantalla de carga: los menus de arranque la usan); idempotente */
{
    if (font_ok) return 0;
#ifdef PLAT_QL
    {   /* fuente_bin (tools/gen_fuente.py): "QFN1" + 256 glifos de 11 bytes, ya en el formato interno de la HAL; se lee directo, sin buffer de 14 KB */
        FILE *f = fopen(ui_path(PK_FUENTE), "rb");
        u8 mg[4];
        int ok;
        if (!f) return -1;
        ok = fread(mg, 1, 4, f) == 4 && memcmp(mg, "QFN1", 4) == 0 && fread(hal_font_raw(), 1, 256U * HAL_FONT_H, f) == 256U * HAL_FONT_H;
        fclose(f);
        if (!ok) return -1;
        hal_font_raw_done();
    }
#else
    {
        long lf = 0;
        u8 *bf = load_file(ui_path(PK_FUENTE), &lf);
        if (!bf || hal_font_load(bf) != 0) return -1;
        free(bf);                                /* la HAL guarda la fuente ya convertida */
    }
#endif
    font_ok = 1;
    return 0;
}

void ui_prefix(void)                              /* prefijo de los ficheros de datos (QL: D$ de SuperBASIC; PC: assets/build/) */
{
#ifdef PLAT_QL
    char d[40];
    strcpy(dpre, "flp1_");
    if (ql_basic_str("D", d, 40) && d[0] && strlen(d) < 40) strcpy(dpre, d);
    if (ql_basic_str("L", d, 40) && d[0] && d[1] == 0 && d[0] > ' ' && d[0] < 127) { ui_set_idioma(d[0]); idioma_fijo = 1; }   /* L$ = "s" / "e" */
    if (ql_basic_str("M", d, 40) && d[0]) raton_fijo = 1;                  /* M$ = "qimsi" / "qimi" / otra cosa = teclado */
#else
    const char *l = getenv("SC_IDIOMA");
    strcpy(dpre, "assets/build/");
    if (l && l[0] && l[1] == 0 && l[0] > ' ' && l[0] < 127) ui_set_idioma(l[0]);
    idioma_fijo = raton_fijo = 1;                                    /* PC: nunca hay menus de arranque */
#endif
}

int ui_init(void)
{
    long lt = 0, ls = 0;
    int i, k;
    ui_prefix();
    if (ui_font_init() != 0) return -1;
    bnd_tiles = load_file(ui_path(PK_TILES), &lt);
    bnd_u2d = load_file(ui_path(PK_U2D), &ls);
    if (!bnd_tiles || !bnd_u2d) return -2;
    /* tiles: las claves 0..54 corresponden a los ids 0..11, 13, 14, 17..53, 73, 76, 77, 90 (assets/build/tiles.h) */
    for (i = 0; i < 128; i++) tile_img[i] = 0;
    for (k = 0; k < 55; k++) {
        const qla_u8 *p;
        QlaImg im;
        long l = qla_bundle_find(bnd_tiles, lt, k, &p);
        int id = k <= 11 ? k : (k <= 13 ? k + 1 : (k <= 50 ? k + 3 : (k == 51 ? 73 : (k == 52 ? 76 : (k == 53 ? 77 : 90)))));
        if (l && qla_parse(p, l, &im) == 0) tile_img[id] = im.scr;
    }
    for (k = 0; k < U2D_N; k++) {                /* T019: unidades2d = 120 imagenes 16x21 con mascara, clave = fila*8 + giro */
        const qla_u8 *p;
        QlaImg im;
        long l = qla_bundle_find(bnd_u2d, ls, k, &p);
        u2d_img_t[k] = 0; u2d_msk_t[k] = 0;
        if (l && qla_parse(p, l, &im) == 0) { u2d_img_t[k] = im.scr; u2d_msk_t[k] = im.mask; }
    }
    return 0;
}

const u8 *ui_tile_img(int id) { return (id >= 0 && id < 128) ? tile_img[id] : 0; }
const u8 *ui_u2d_img(int k) { return (k >= 0 && k < U2D_N) ? u2d_img_t[k] : 0; }
const u8 *ui_u2d_msk(int k) { return (k >= 0 && k < U2D_N) ? u2d_msk_t[k] : 0; }

/* Pantalla completa de un paquete QLBD (QLA1 256xN, N <= 256, sin mascara; p. ej. bitmaps.bin 256x252): se lee del fichero directamente a la pantalla. */
int ui_load_screen(const char *pkg, int key)
{
    FILE *f = fopen(ui_path(pkg), "rb");
    u8 h[32], e[12];
    long off = -1L;
    int n, i, tc, hh;
    cur_hide();
    if (!f) return -1;
    if (fread(h, 1, 8, f) != 8 || memcmp(h, "QLBD", 4) != 0) { fclose(f); return -2; }
    n = be16(h + 4);
    for (i = 0; i < n; i++) {
        if (fread(e, 1, 12, f) != 12) break;
        if (be16(e) == key) { off = be32(e + 4); break; }
    }
    if (off < 0L || fseek(f, off, SEEK_SET) != 0 || fread(h, 1, 32, f) != 32 || memcmp(h, "QLA1", 4) != 0) { fclose(f); return -3; }
    tc = be16(h + 4);
    if (be16(h + 8) != 256 || be16(h + 10) > 256 || be16(h + 12) != 128) { fclose(f); return -4; }
    hh = be16(h + 10);
    if (hh < 256) (void)hal_rect(0, hh, HAL_W, HAL_H - hh, HAL_NEGRO);
    if (fseek(f, off + (long)tc, SEEK_SET) != 0 || fread(hal_fb(), 1, (size_t)hh * 128U, f) != (size_t)hh * 128U) { fclose(f); return -5; }
    fclose(f);
    ui_cursor_reset();
    return 0;
}

/* ---- cursor: flecha de 8x11 con sombra; guarda las 3 palabras x 12 filas que pisa ---- */
static const u8 cur_shape[11] = { 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE, 0xF8, 0xD8, 0x18, 0x0C };
static u8 cur_save[12 * 6];
static int cur_vis = 0, cur_x = 0, cur_y = 0;

void ui_cursor_reset(void) { cur_vis = 0; }
void ui_warp(int x, int y) { if (hal_mouse_type() == HAL_MOUSE_NONE) hal_cursor_set(x, y); }

void cur_hide(void)
{
    u8 *fb = hal_fb();
    int r, w, wx0 = cur_x >> 2;
    if (!cur_vis) return;
    cur_vis = 0;
    for (r = 0; r < 12; r++) {
        if (cur_y + r >= HAL_H) break;
        for (w = 0; w < 3; w++) {
            u8 *d;
            if (wx0 + w >= 64) break;
            d = fb + ((long)(cur_y + r) << 7) + (wx0 + w) * 2;
            d[0] = cur_save[r * 6 + w * 2]; d[1] = cur_save[r * 6 + w * 2 + 1];
        }
    }
}

static void cur_show(int x, int y)
{
    u8 *fb = hal_fb();
    int r, w, wx0 = x >> 2;
    cur_x = x; cur_y = y;
    for (r = 0; r < 12; r++) {
        if (y + r >= HAL_H) break;
        for (w = 0; w < 3; w++) {
            const u8 *d;
            if (wx0 + w >= 64) break;
            d = fb + ((long)(y + r) << 7) + (wx0 + w) * 2;
            cur_save[r * 6 + w * 2] = d[0]; cur_save[r * 6 + w * 2 + 1] = d[1];
        }
    }
    hal_glyph_h(x + 1, y + 1, cur_shape, 11, HAL_NEGRO, HAL_TRANSP);
    hal_glyph_h(x, y, cur_shape, 11, HAL_BLANCO, HAL_TRANSP);
    cur_vis = 1;
}

/* ---- dibujo con cursor oculto ---- */
void ui_clear(int x, int y, int w, int h, int color) { cur_hide(); (void)hal_rect(x, y, w, h, color); }
void ui_text(int x, int y, const char *s, int fg, int bg) { cur_hide(); hal_text(x, y, s, fg, bg); }
void ui_text_c(int cx, int y, const char *s, int fg) { cur_hide(); hal_text(cx - 4 * (int)strlen(s), y, s, fg, HAL_TRANSP); }

void ui_lines(int x, int y, const char *s, int fg, int pitch)
{
    char buf[48];
    int n;
    cur_hide();
    while (*s) {
        n = 0;
        while (*s && *s != '\n' && n < 40) buf[n++] = *s++;
        buf[n] = 0;
        hal_text(x, y, buf, fg, HAL_TRANSP);
        y += pitch;
        if (*s == '\n') s++;
    }
}

int ui_in(const hal_in *in, int x0, int y0, int x1, int y1) { return in->x >= x0 && in->x < x1 && in->y >= y0 && in->y < y1; }

void ui_dither(int x, int y, int w, int h)
{
    int r, c;
    u8 *d, m;
    cur_hide();
    for (r = y; r < y + h && r < HAL_H; r++) {
        m = (u8)((r & 1) ? 0x33 : 0xCC);
        d = hal_fb() + ((long)r << 7) + (x >> 2) * 2;
        for (c = 0; c < (w >> 2); c++) { d[0] &= m; d[1] &= m; d += 2; }
    }
}

void ui_px(int x, int y, int color)
{
    static const u8 clr[4] = { 0xC0, 0x30, 0x0C, 0x03 }, hi[4] = { 0x80, 0x20, 0x08, 0x02 }, lo[4] = { 0x40, 0x10, 0x04, 0x01 };
    u8 *d;
    int k;
    if (x < 0 || y < 0 || x >= HAL_W || y >= HAL_H) return;
    d = hal_fb() + ((long)y << 7) + (x >> 2) * 2;
    k = x & 3;
    d[0] = (u8)((d[0] & ~clr[k]) | ((color & 4) ? hi[k] : 0));
    d[1] = (u8)((d[1] & ~clr[k]) | ((color & 2) ? hi[k] : 0) | ((color & 1) ? lo[k] : 0));
}

/* ---- entrada / fotograma ---- */
void ui_begin(hal_in *in)
{
#ifdef APP_BOT
    if (bot_input(in)) { ui_frames++; return; }
#endif
    hal_poll(in);
    ui_frames++;
}

static u32 last_tick = 0;

/* espera (hasta 2 s) a que se suelten teclas y botones: la tecla que lanzo el programa no debe contar como pulsacion */
void ui_release(void)
{
    hal_in in;
    int n;
    for (n = 0; n < 100; n++) {
        ui_begin(&in);
        ui_end(&in);
        if (!in.keys && !in.buttons) break;
    }
    for (n = 0; n < 8; n++) { ui_begin(&in); ui_end(&in); }      /* y un margen: un clic de la pantalla anterior no debe llegar a esta */
}

void ui_end(const hal_in *in)
{
    if (!cur_vis || cur_x != in->x || cur_y != in->y) { cur_hide(); cur_show(in->x, in->y); }
    hal_present();
#ifndef APP_BOT
    hal_wait_until(last_tick + 1UL);          /* a lo sumo 50 cuadros por segundo */
#endif
    last_tick = hal_ticks();
}

void ui_wait(int ticks)
{
#ifndef APP_BOT
    u32 t = hal_ticks() + (u32)ticks;
    while (hal_ticks() < t) hal_present();
#else
    (void)ticks;
#endif
}

/* capturas de prueba: PC = volcado .scr en build/test/app/; QL = fichero marcador en flp2 (el ejecutor vuelca la pantalla con SIGUSR1) */
void ui_shot(const char *name)
{
#ifdef APP_SHOT
    char p[96];
    static char seen[100][24];
    static int nseen = 0;
    int i;
    for (i = 0; i < nseen; i++) if (strcmp(seen[i], name) == 0) return;      /* solo la primera vez de cada nombre */
    if (nseen < 100) { strncpy(seen[nseen], name, 23); seen[nseen][23] = 0; nseen++; }
#ifdef PLAT_PC
    { const char *d = getenv("APP_SHOTDIR"); sprintf(p, "%s/%s.scr", d ? d : "build/test/app", name); }
    hal_pc_save(p);
#else
    {
        FILE *f;
        sprintf(p, "flp2_s_%s_txt", name);
        f = fopen(p, "w");
        if (f) { fprintf(f, "%s\n", name); fclose(f); }
        { u32 t = hal_ticks() + 60UL; while (hal_ticks() < t) hal_present(); }     /* 1,2 s: tiempo para el volcado */
    }
#endif
#else
    (void)name;
#endif
}

/* -DAPP_TIMING: tiempos (ticks de 50 Hz = 20 ms) de las operaciones grandes: QL = fichero flp2_tim_txt (se reescribe entero), PC = stderr */
#ifdef APP_TIMING
void ui_timing(const char *name, u32 t0)
{
    static char tb[1024];
    char l[64];
    u32 d = hal_ticks() - t0;
    sprintf(l, "%s %ld ticks = %ld ms\n", name, (long)d, (long)d * 20L);
#ifdef PLAT_PC
    fputs(l, stderr);
#else
    if (strlen(tb) + strlen(l) < sizeof tb) strcat(tb, l);
    { FILE *f = fopen("flp2_tim_txt", "w"); if (f) { fputs(tb, f); fclose(f); } }
#endif
}
#endif

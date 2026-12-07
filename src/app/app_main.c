/* app_main.c - Space Crusade QL (T007): pantallas de menu (titulo, menu principal, grupos, lista de misiones, briefing, informe)
 * y bucle principal. La partida esta en app_game.c. Solo usa hal.h y sc_juego.h (+ textos generados). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "app_comp.h"
#include "app_fx.h"
#include "app_iso.h"
#include "sc_textos.h"
#include "sc_misiones.h"
#include "sc_campana.h"

#ifdef PLAT_QL
long _stack = 12000L;               /* pila de c68: la logica (flood-fill, vision) usa tablas globales; 12 KB de margen */
#endif

int app_state = S_TITULO;
int app_mision = 0;
int app_ngrupos = 1;
long app_seed = -1L;
static int app_rango0[SC_NUM_GRUPOS];         /* rango de cada grupo al empezar la mision (informe: ascenso) */

#define KEY_ESC(in)  ((in)->keys_new & HAL_K_ESC)
#define KEY_OK(in)   ((in)->keys_new & (HAL_K_ENTER | HAL_K_FIRE))
#define CLICK(in)    ((in)->clicked & HAL_B_LEFT)
#define RCLICK(in)   ((in)->clicked & HAL_B_RIGHT)

/* texto con ajuste de linea a maxc caracteres en filas de celdas g, g+1...; devuelve la fila siguiente */
static int wrap(int x, int g, const char *s, int fg, int maxc)
{
    char buf[48];
    int last, i;
    while (*s) {
        while (*s == ' ') s++;
        last = -1;
        for (i = 0; s[i] && i < maxc; i++) { buf[i] = s[i]; if (s[i] == ' ') last = i; }
        if (s[i] && last > 0) i = last;                  /* corta en el ultimo espacio */
        memcpy(buf, s, (size_t)i); buf[i] = 0;
        comp_text(x, COMP_GY(g), COMP_GH(g), buf, fg, HAL_TRANSP);
        s += i; g++;
    }
    return g;
}

/* texto con marcas de tinta {0}..{7} (como los atributos del Spectrum: la tinta se queda hasta la siguiente marca); x en pixeles, h = alto de la fila de celdas.
 * Devuelve la tinta con la que acaba (la siguiente linea del titulo sigue con ella). */
static int marca_ink(const char *s) { return s[0] == '{' && s[1] >= '0' && s[1] <= '7' && s[2] == '}'; }

static int texto_marcado(int x, int y, int h, const char *s, int ink)
{
    char seg[40];
    int n;
    while (*s) {
        if (marca_ink(s)) { ink = s[1] - '0'; s += 3; continue; }
        for (n = 0; *s && !marca_ink(s) && n < 39; n++) seg[n] = *s++;
        seg[n] = 0;
        comp_text(x, y, h, seg, ink, HAL_TRANSP);
        x += 8 * n;
    }
    return ink;
}

static int ancho_marcado(const char *s)         /* columnas visibles (sin las marcas) */
{
    int n = 0;
    while (*s) { if (marca_ink(s)) s += 3; else { s++; n++; } }
    return n;
}

/* espera de una pulsacion (clic, fuego, enter): devuelve 1 = aceptar, 2 = cancelar (esc / boton derecho) */
static int pulsacion(const hal_in *in)
{
    if (CLICK(in) || KEY_OK(in)) return 1;
    if (RCLICK(in) || KEY_ESC(in)) return 2;
    return 0;
}

/* ------------------------------------------------------------------ titulo */
/* Fuego del logotipo: el algoritmo del original (bank0:D9ED-DA59, ver analisis/spacecrusade/05_mecanicas.md); el motor esta en app_fx.c (referencia
 * en C) y src/asm/fx_asm.asm (-DFX_ASM, version del juego en QL). Cambios respecto al primer port (buffer de 1 bit + fx_draw), todos medidos
 * contra el original con el mismo ruido (identico bit a bit, ver doc/asm/fx_asm.md):
 *   - el estado del fuego vive en la propia pantalla (puntos rojos de las filas 0..62): no hay buffer ni fx_draw;
 *   - el logotipo blanco de la pantalla de carga (ya dibujado al arrancar) se convierte una sola vez en la copia "ix" (fx_scan), desplazada
 *     10 filas (8 lineas ZX); la pasada la suma en cada vuelta (| ix) y al pulsar se disuelve sin ella;
 *   - el ruido que el original lee de la ROM del Spectrum se lee aqui de la ROM del QL (fx_noise, app_fx.c): nada que generar. */
static u32 fx_ix_l[FX_IXLEN / 4];               /* copia del logotipo (longs: el ensamblador accede por longs) */
static int app_carga_ok = 0;                    /* la pantalla de carga ya se dibujo en main() */
static u32 fx_rs = 0x1234567UL;

static unsigned fx_rnd16(void)                  /* una vez por pasada */
{
    fx_rs = fx_rs * 1103515245UL + 12345UL;
    return (unsigned)((fx_rs >> 8) & 0xFFFFUL);
}

static void fx_init(void)            /* el logotipo blanco de la pantalla de carga (ya dibujado) -> copia fx_ix; hay que llamarla antes de cargar el titulo */
{
    if (!app_carga_ok) app_carga_ok = (ui_load_screen(PK_BITMAPS, BMP_CARGA) == 0);
    memset(fx_ix_l, 0, sizeof fx_ix_l);
    if (app_carga_ok) FX_SCAN(hal_fb(), (u8 *)fx_ix_l);
}

static void fx_start(void)           /* pantalla del titulo ya cargada y las 63 filas en negro: el logotipo (rojo) en sus filas 0..41 = estado inicial del fuego */
{
    cur_hide();
    memcpy(hal_fb(), fx_ix_l, (size_t)FX_IXLEN);
}

static void fx_pass(int use_ix)      /* una pasada de DA1F, en la pantalla */
{
    const u8 *nz = fx_noise((long)(fx_rnd16() & 0xFFCU));
    cur_hide();                                    /* el cursor guarda lo que hay debajo: se restaura antes de tocar la pantalla */
    FX_PASS(hal_fb(), use_ix ? (const u8 *)fx_ix_l : (const u8 *)0, nz, use_ix);
}

static int pantalla_titulo(void)
{
    hal_in in;
    int n, ink;
    fx_init();                               /* el logotipo de la pantalla de carga (aun en pantalla) es la semilla del fuego */
    ui_clear(0, 0, 256, HAL_H, HAL_NEGRO);
    for (n = 0, ink = HAL_BLANCO; n < SC_TIT_LINEAS; n++)       /* textos del titulo: de la campana, desde la fila de celdas 6 */
        ink = texto_marcado(0, COMP_GY(6 + n), COMP_GH(6 + n), sc_txt_titulo[n], ink);
    fx_start();
    ui_release();
    ui_shot("01_titulo");
    hal_snd_play(HAL_SND_MUSICA);            /* T015: tema del titulo en bucle (silencio sin QSound) */
    for (;;) {
        ui_begin(&in);
        if (pulsacion(&in)) {
            hal_snd_stop(); hal_snd_play(HAL_SND_MENU);
            for (n = 0; n < 20; n++) fx_pass(0);       /* disolucion: 20 pasadas sin ix (el original usa 30; acortado por lentitud en QL) */
            ui_clear(0, 0, 256, FX_ROWS, HAL_NEGRO);
            return S_MENU;
        }
        fx_pass(1);
        ui_end(&in);
    }
}

/* ------------------------------------------------------------------ menu principal */
static int app_listo = 0;                       /* ya se ha leido la descripcion de la mision: aparece START (pantalla grupos_hecho) */
#define K_START 190
#define START_X 112
#define START_Y 179

static const char *menu_pend = 0;               /* aviso pendiente al volver al menu (campana cargada) */

static void menu_aviso_c(const char *aviso, int color)
{
    ui_clear(0, 206, 256, 12, HAL_NEGRO);
    if (aviso) comp_text_c(128, 206, 10, aviso, color, HAL_TRANSP);
}

static int on_start(const hal_in *in)
{
    int w, h;
    return app_listo && comp_block_size(K_START, &w, &h) == 0 && ui_in(in, START_X, START_Y, START_X + w, START_Y + h);
}

/* Marco decorado de los botones del menu, con las teselas marco_tiles de ui.bin (las mismas claves que usa la plantilla del original).
 * x, w en columnas de 8 px (0..31); y, h en filas de celdas (0..23, COMP_GY); c = tinta. Minimo 6 x 2 celdas; se recorta a la pantalla.
 * El interior no se toca. El boton del menu original es draw_rect(4, 5 * k, 23, 5, c). */
#define MK_H      107                           /* borde horizontal (se repite) */
#define MK_V      97                            /* borde vertical (se repite) */
#define MK_STUD   102                           /* remache: junto a los remates de las esquinas y en el centro de los lados */

static void marco_tile(int key, int col, int fila, int ink)
{
    (void)comp_tile(key, 8 * col, COMP_GY(fila), ink);
}

/* marco decorado de w x h celdas con esquina superior izquierda en la celda (x,y), tinta c: esquinas y remates (tablas izq/der), borde horizontal
 * repetido (MK_H) y lados con tramo alto, remaches y tramo bajo. Se recorta a la pantalla; si w < 6 o h < 2 no dibuja nada. El interior no se toca. */
void marco_draw(int x, int y, int w, int h, int ink)
{
    static const int izq[2][3] = { { 95, 105, MK_STUD }, { 104, 108, MK_STUD } };    /* arriba / abajo: esquina, remate, remache */
    static const int der[2][3] = { { MK_STUD, 109, 98 }, { MK_STUD, 110, 101 } };
    int i, j, r, f;
    if (x < 0 || y < 0) return;
    if (x + w > HAL_W / 8) w = HAL_W / 8 - x;
    if (y + h > 24) h = 24 - y;
    if (w < 6 || h < 2) return;
    for (r = 0; r < 2; r++) {                                   /* fila superior e inferior */
        f = y + (r ? h - 1 : 0);
        for (j = 0; j < 3; j++) { marco_tile(izq[r][j], x + j, f, ink); marco_tile(der[r][j], x + w - 3 + j, f, ink); }
        for (j = 3; j < w - 3; j++) marco_tile(MK_H, x + j, f, ink);
    }
    for (i = 1; i < h - 1; i++) {                               /* lados: tramo alto, remache, tramo bajo */
        f = y + i;
        marco_tile(i == 1 ? 96 : (i == h - 2 ? 103 : (i == 2 || i == h - 3) ? MK_STUD : MK_V), x, f, ink);
        marco_tile(i == 1 ? 99 : (i == h - 2 ? 100 : (i == 2 || i == h - 3) ? MK_STUD : MK_V), x + w - 1, f, ink);
    }
}

/* linea horizontal de l celdas desde la celda (x,y), tinta ink: remache MK_STUD al principio y al final, borde MK_H en medio. Se recorta a la pantalla. */
void marco_hline(int x, int y, int l, int ink)
{
    int j, k;
    if (y < 0 || y >= 24) return;
    for (j = 0; j < l; j++) {
        if (x + j < 0 || x + j >= HAL_W / 8) continue;
        k = (j == 0 || j == l - 1) ? MK_STUD : MK_H;
        marco_tile(k, x + j, y, ink);
    }
}

/* linea vertical de l celdas desde la celda (x,y), tinta ink: remache MK_STUD al principio y al final, borde MK_V en medio. Se recorta a la pantalla. */
void marco_vline(int x, int y, int l, int ink)
{
    int i, k;
    if (x < 0 || x >= HAL_W / 8) return;
    for (i = 0; i < l; i++) {
        if (y + i < 0 || y + i >= 24) continue;
        k = (i == 0 || i == l - 1) ? MK_STUD : MK_V;
        marco_tile(k, x, y + i, ink);
    }
}


static int pantalla_menu(void)
{
    static const int fila[3] = { 2, 7, 12 };
    int k;
    hal_in in;
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    for (k = 0; k < 3; k++){
        marco_draw(4,k*5,24,5,HAL_AZUL);
        texto_marcado(132 - 4 * ancho_marcado(sc_txt_menu[k]), COMP_GY(fila[k]), COMP_GH(fila[k]), sc_txt_menu[k], HAL_VERDE);
    }
    if (app_listo) comp_block(K_START, START_X, START_Y, 5);
    if (menu_pend) { menu_aviso_c(menu_pend, HAL_VERDE); menu_pend = 0; }
    ui_cursor_reset();
    ui_shot("02_menu");
    ui_release();
    for (;;) {
        ui_begin(&in);
        if (CLICK(&in)) {
            if (ui_in(&in, 40, 0, 216, 52)) return S_GRUPOS;
            if (ui_in(&in, 40, 52, 216, 105)) return S_LISTA;
            if (ui_in(&in, 40, 105, 216, 158)) return S_CAMPANAS;                      /* MISIONES EXPANSION: campanas del disco */
            if (on_start(&in)) return S_JUEGO;
        }
        if (KEY_ESC(&in)) return S_SALIR;                 /* el boton derecho ya no sale del programa */
        if ((in.keys_new & HAL_K_ENTER) && app_listo) return S_JUEGO;
        ui_end(&in);
    }
}

/* ------------------------------------------------------------------ seleccion de grupos */
/* Equipo seleccionado = icono con sus colores y sus tres botones (SETUP, LOAD, STATUS) en el marco de abajo; no seleccionado = icono tramado en
 * negro y marco vacio. Un clic solo repinta el icono y los botones de ese equipo. */
static int app_gmask = 1;                       /* bit g = equipo g seleccionado */
static const u8 g_key[3] = { 204, 206, 205 };
static const u8 g_ink[3] = { HAL_ROJO, HAL_AMARILLO, HAL_CIAN };
static const u8 b_key[3] = { 187, 191, 188 };   /* SETUP, LOAD, STATUS */
static const u8 b_y[3] = { 126, 158, 189 };
#define G_X(g) (40 + 80 * (g))
#define B_X(g) (32 + 80 * (g))

static void grupo_icono(int g)
{
    int w, h;
    if (comp_block_size(g_key[g], &w, &h) != 0) return;
    ui_clear(G_X(g), 42, (w + 3) & ~3, h, HAL_NEGRO);
    comp_block(g_key[g], G_X(g), 42, g_ink[g]);
    if (!(app_gmask & (1 << g))) ui_dither(G_X(g), 42, (w + 3) & ~3, h);
}

static void grupo_botones(int g)
{
    int k, w, h;
    for (k = 0; k < 3; k++) {
        if (comp_block_size(b_key[k], &w, &h) != 0) continue;
        ui_clear(B_X(g), b_y[k], (w + 3) & ~3, h, HAL_NEGRO);
        if (app_gmask & (1 << g)) comp_block(b_key[k], B_X(g), b_y[k], HAL_CIAN);
    }
}

static void grupos_dibuja(void)
{
    int g;
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0, 0, 32, 24, HAL_VERDE);                         /* marco grande */
    for (g = 0; g < 3; g++) {
        marco_draw(3 + 10 * g, 2, 7, 6, HAL_VERDE);              /* arriba: icono del equipo */
        marco_draw(3 + 10 * g, 11, 7, 10, HAL_VERDE);            /* abajo: botones SETUP / LOAD / STATUS */
    }
    ui_clear(0, COMP_GY(9), 256, COMP_GH(9), HAL_NEGRO);         /* las teselas son transparentes: se borra lo que tapa la linea */
    marco_hline(0, 9, 32, HAL_VERDE);                            /* separa las dos filas de marcos (entre los lados del marco grande) */
    ui_clear(96, COMP_GY(21), 72, COMP_GY(24) - COMP_GY(21), HAL_NEGRO);   /* idem el boton HECHO: tapa el borde inferior del marco grande */
    marco_draw(12, 21, 9, 3, HAL_AMARILLO);                      /* boton HECHO */
    texto_marcado(132 - 4 * ancho_marcado(TXT(TX_HECHO)), COMP_GY(22), COMP_GH(22), TXT(TX_HECHO), HAL_AMARILLO);
    for (g = 0; g < 3; g++) {
        nombre_pq(52 + 80 * g - 5 * (int)strlen(grp_largo(g)) / 2, 87, grp_largo(g), HAL_BLANCO);   /* nombre del capitulo, fuente grande */
        grupo_icono(g); grupo_botones(g);
    }
}

static int pantalla_grupos(void)
{
    hal_in in;
    int g, k, w, h;
    grupos_dibuja();
    ui_shot("03_grupos");
    ui_release();
    for (;;) {
        ui_begin(&in);
        if (CLICK(&in)) {
            if (ui_in(&in, 96, 218, 168, 252)) return S_MENU;                 /* HECHO */
            for (g = 0; g < 3; g++) {
                if (!(app_gmask & (1 << g))) continue;
                for (k = 0; k < 3; k++)
                    if (comp_block_size(b_key[k], &w, &h) == 0 && ui_in(&in, B_X(g), b_y[k], B_X(g) + w, b_y[k] + h)) {
                        if (k == 0) (void)cartas_setup_grupo(g);
                        else if (k == 1) (void)cartas_load(g);
                        else cartas_status(g);
                        grupos_dibuja(); ui_release();
                        goto sigue;
                    }
            }
            for (g = 0; g < 3; g++)
                if (comp_block_size(g_key[g], &w, &h) == 0 && ui_in(&in, G_X(g) - 8, 28, G_X(g) + w + 8, 42 + h + 8)) {
                    if ((app_gmask & (1 << g)) && (app_gmask & ~(1 << g)) == 0) break;      /* siempre queda al menos un equipo */
                    app_gmask ^= 1 << g;
                    grupo_icono(g); grupo_botones(g);
                    break;
                }
        }
sigue:
        if (in.keys_new & HAL_K_ENTER) return S_MENU;
        if (KEY_ESC(&in) || RCLICK(&in)) return S_MENU;
        ui_end(&in);
    }
}

/* Los equipos elegidos pasan a ocupar los primeros huecos de sc_grp para la partida (la logica juega los n primeros) y se devuelven al terminar. */
static sc_grupo gsave[SC_NUM_GRUPOS];
static int gidx[SC_NUM_GRUPOS], gperm = 0;

static void grupos_aplica(void)
{
    int g, n = 0, i;
    if (gperm) return;
    for (g = 0; g < SC_NUM_GRUPOS; g++) gsave[g] = sc_grp[g];
    for (g = 0; g < SC_NUM_GRUPOS; g++) if (app_gmask & (1 << g)) gidx[n++] = g;
    for (g = 0; g < SC_NUM_GRUPOS; g++) if (!(app_gmask & (1 << g))) gidx[n++] = g;
    for (i = 0; i < SC_NUM_GRUPOS; i++) sc_grp[i] = gsave[gidx[i]];
    for (i = 0; i < SC_NUM_GRUPOS; i++) sc_plat_id[i] = (u8)gidx[i];
    gperm = 1;
}

static void grupos_devuelve(void)
{
    int i;
    if (!gperm) return;
    for (i = 0; i < SC_NUM_GRUPOS; i++) gsave[gidx[i]] = sc_grp[i];
    for (i = 0; i < SC_NUM_GRUPOS; i++) { sc_grp[i] = gsave[i]; sc_plat_id[i] = (u8)i; }
    gperm = 0;
}

/* ------------------------------------------------------------------ lista de misiones */
/* filas de la lista: y de cada mision (la composicion las pone en 10,5 px de paso) */
static const u8 row_y[13] = { 53, 63, 74, 84, 95, 105, 116, 126, 137, 147, 158, 168, 179 };

static void lista_fila(int i, int sel)
{
    char b[16];
    int y = row_y[i], h = row_y[i + 1] - row_y[i];
    ui_clear(16, y, 216, h, HAL_NEGRO);
    if (i == sel) ui_clear(40, y, 176, h, HAL_AZUL);
    sprintf(b, "%2d", i + 1);
    comp_text(16, y, h, b, HAL_ROJO, HAL_TRANSP);
    comp_text(40, y, h, sc_txt_mision[i], i == sel ? HAL_BLANCO : HAL_CIAN, HAL_TRANSP);
}

static void lista_sel(int sel)
{
    char b[32];
    int n;
    strncpy(b, sc_txt_mision[sel], 22); b[22] = 0;
    for (n = (int)strlen(b); n < 22; n++) b[n] = ' ';
    b[22] = 0;
    comp_text(32, 210, 11, b, HAL_BLANCO, HAL_NEGRO);
}

static int pantalla_lista(void)
{
/*    static const int skip[4] = { 0, 50, 232, 230 }; */
    hal_in in;
    int sel = app_mision, i, r, ant;

    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0,4,32,14,HAL_CIAN);
    marco_draw(3,19,24,3,HAL_CIAN);
    texto_marcado(132 - 4 * ancho_marcado(sc_txt_menu[1]), COMP_GY(1), COMP_GH(1), sc_txt_menu[1], HAL_VERDE);   /* titulo: SELECCIONA MISION */
    ui_clear(232, 210, 16, 30, HAL_BLANCO);                                                                        /* boton continuar (228,206)-(252,244) */
    comp_block(202, 232, 210, HAL_CIAN);                                                                           /* K_FLECHA de app_cartas.c */
    for (i = 0; i < sc_cam_nmis; i++) lista_fila(i, sel);        /* tantas filas como misiones tiene la campana */
    lista_sel(sel);
    ui_cursor_reset();
    ui_shot("04_lista");
    ui_release();
    for (;;) {
        ui_begin(&in);
        ant = sel;
        if (CLICK(&in)) {
            if (ui_in(&in, 228, 206, 252, 244)) { app_mision = sel; return S_BRIEF; }
            for (i = 0; i < sc_cam_nmis; i++)
                if (ui_in(&in, 12, row_y[i], 244, row_y[i + 1])) {
                    sel = i;                                          /* el clic solo marca; la flecha (o Enter) elige */
                    ui_warp(240, 226);                                /* solo teclado: salta a la flecha para el segundo clic */
                }
        }
        r = 0;
        if (in.keys_new & HAL_K_ENTER) { app_mision = sel; return S_BRIEF; }
        if (hal_mouse_type() != HAL_MOUSE_NONE) {                /* solo teclado: W/S/cursores mueven el cursor, no la seleccion */
            if (in.keys_new & HAL_K_UP) r = -1;
            if (in.keys_new & HAL_K_DOWN) r = 1;
        }
        if (r && sel + r >= 0 && sel + r < sc_cam_nmis) sel += r;
        if (sel != ant) { lista_fila(ant, sel); lista_fila(sel, sel); lista_sel(sel); }
        if (KEY_ESC(&in) || RCLICK(&in)) return S_MENU;
        ui_end(&in);
    }
}

/* ------------------------------------------------------------------ campanas del disco (tercer boton del menu) */
/* Lista los ficheros *_cam del dispositivo de datos (D$); elegir uno carga las 12 misiones y los textos comunes de esa campana
 * (sc_campana_cargar: si algo falla la campana anterior sigue intacta). Misma pantalla que la lista de misiones; mas de 12 campanas = desplazamiento. */
#define CAM_MAX 40
static cam_item cam_lst[CAM_MAX];
static char cam_actual[CAM_NOMBRE];     /* fichero de la campana cargada (en main: ui_cam_defecto) */

static void cam_fila(int v, int idx, int sel, int n)
{
    char b[32];
    int y = row_y[v], h = row_y[v + 1] - row_y[v];
    ui_clear(16, y, 216, h, HAL_NEGRO);
    if (idx >= n) {
        if (n == 0 && idx == 0) comp_text(40, y, h, TXT(TX_NO_HAY_CAMPANAS), HAL_ROJO, HAL_TRANSP);
        return;
    }
    if (idx == sel) ui_clear(40, y, 176, h, HAL_AZUL);
    sprintf(b, "%2d", idx + 1);
    comp_text(16, y, h, b, HAL_ROJO, HAL_TRANSP);
    strncpy(b, cam_lst[idx].titulo, 22); b[22] = 0;
    comp_text(40, y, h, b, idx == sel ? HAL_BLANCO : (strcmp(cam_lst[idx].fich, cam_actual) == 0 ? HAL_VERDE : HAL_CIAN), HAL_TRANSP);
}

static void cam_filas(int top, int sel, int n)
{
    int v;
    for (v = 0; v < 12; v++) cam_fila(v, top + v, sel, n);
}

/* hasta 3 lineas de 26 columnas bajo la lista (el nombre del fichero o el error de carga) */
static void cam_msg(const char *s, int color)
{
    char ln[32];
    int i, k, l;
    for (i = 0; i < 3; i++) {
        l = (int)strlen(s);
        k = l > 26 ? 26 : l;
        memcpy(ln, s, (size_t)k);
        for (; k < 26; k++) ln[k] = ' ';
        ln[26] = 0;
        comp_text(8, COMP_GY(20 + i), COMP_GH(20 + i), ln, color, HAL_NEGRO);
        s += l > 26 ? 26 : l;
    }
}

static int pantalla_campanas(void)
{
    hal_in in;
    int n, sel = 0, top = 0, i, r, ant, cargar;
    n = cam_listar(ui_data_dir(), cam_lst, CAM_MAX);
    if (n < 0) n = 0;
    for (i = 0; i < n; i++) if (strcmp(cam_lst[i].fich, cam_actual) == 0) sel = i;
    top = sel > 11 ? sel - 11 : 0;
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0,4,32,14,HAL_CIAN);
    marco_draw(0,19,28,5,HAL_CIAN);                                       /* 3 lineas de mensaje (filas 20..22) */
    texto_marcado(132 - 4 * ancho_marcado(sc_txt_menu[2]), COMP_GY(1), COMP_GH(1), sc_txt_menu[2], HAL_CIAN);   /* titulo: MISIONES EXPANSION */
    ui_clear(232, 210, 16, 30, HAL_BLANCO);
    comp_block(202, 232, 210, HAL_CIAN);                                  /* boton cargar */
    ui_cursor_reset();
    cam_filas(top, sel, n);
    cam_msg(n ? cam_lst[sel].fich : "", HAL_BLANCO);
    ui_shot("04b_campanas");
    ui_release();
    for (;;) {
        ui_begin(&in);
        ant = sel; cargar = 0;
        if (CLICK(&in)) {
            if (ui_in(&in, 228, 206, 252, 244)) cargar = n > 0;
            for (i = 0; i < 12; i++)
                if (top + i < n && ui_in(&in, 12, row_y[i], 244, row_y[i + 1])) {
                    if (top + i == sel) cargar = 1;
                    sel = top + i;
                }
        }
        r = 0;
        if ((in.keys_new & HAL_K_ENTER) && n > 0) cargar = 1;
        if (in.keys_new & HAL_K_UP) r = -1;
        if (in.keys_new & HAL_K_DOWN) r = 1;
        if (r && sel + r >= 0 && sel + r < n) sel += r;
        if (cargar) {
            cam_msg(TXT(TX_CARGANDO), HAL_AMARILLO);
            if (sc_campana_cargar(ui_data_dir(), cam_lst[sel].fich) == 0) {
                strcpy(cam_actual, cam_lst[sel].fich);
                app_mision = 0; app_listo = 0;                       /* otra campana: hay que volver a elegir y leer la mision */
                menu_pend = TXT(TX_CAMPANA_CARGADA);
                return S_MENU;
            }
            cam_msg(sc_campana_error(), HAL_ROJO);                  /* la campana anterior sigue cargada */
            ui_release();
            continue;
        }
        if (sel != ant) {
            int t0 = top;
            if (sel < top) top = sel;
            if (sel >= top + 12) top = sel - 11;
            if (top != t0) cam_filas(top, sel, n);
            else { cam_fila(ant - top, ant, sel, n); cam_fila(sel - top, sel, sel, n); }
            cam_msg(cam_lst[sel].fich, HAL_BLANCO);
        }
        if (KEY_ESC(&in) || RCLICK(&in)) return S_MENU;
        ui_end(&in);
    }
}

/* ------------------------------------------------------------------ briefing */
static int pantalla_brief(void)
{
    hal_in in;
    const char *t = sc_txt_briefing[app_mision];
    char b[160];                                 /* sc_txt_minimos (hasta 123 caracteres, de la campana) + numero */
    int g = 3, n = 0;
    const char *p;
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0, 0, 32, 24, HAL_CIAN);
    comp_text(8, COMP_GY(1), COMP_GH(1), sc_txt_mision[app_mision], HAL_BLANCO, HAL_TRANSP);
    for (p = t; *p; p++) {
        char ln[40];
        int k = 0;
        for (; *p && *p != '\n' && k < 39; p++) ln[k++] = *p;
        ln[k] = 0;
        comp_text(8, COMP_GY(g), COMP_GH(g), ln, HAL_CIAN, HAL_TRANSP);
        g++; n++;
        if (!*p) break;
    }
    g++;
    sprintf(b, TXT(TX_PUNTOS), sc_txt_minimos, (int)sc_reglas_m[app_mision].pts_min);
    g = wrap(8, g, b, HAL_AMARILLO, 30);
    comp_text(8, COMP_GY(g + 1), COMP_GH(g + 1), TXT(TX_PULSA_FUEGO), HAL_VERDE, HAL_TRANSP);
    ui_shot("05_briefing");
    ui_release();
    for (;;) {
        int r;
        ui_begin(&in);
        r = pulsacion(&in);
        if (r == 1) { app_listo = 1; return S_MENU; }        /* tras leer la descripcion vuelve al menu: aparece START */
        if (r == 2) return S_LISTA;
        ui_end(&in);
    }
}

/* ------------------------------------------------------------------ informe final */
void informe_fondo(void)
{
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0, 0, 32, 24, HAL_ROJO);
    comp_text_c(128, COMP_GY(1), COMP_GH(1), sc_txt_titulo_informe, HAL_AMARILLO, HAL_TRANSP);
    comp_block(204, 224, COMP_GY(1), HAL_ROJO);                  /* emblema (gfx C751, fila 1 col 28) */
    ui_clear(232, 210, 16, 32, HAL_BLANCO);                      /* boton de continuar (gfx C6FF, fila 20 col 29), como flecha() de app_cartas.c */
    comp_block(202, 232, 210, HAL_CIAN);
}

/* las pantallas de informe solo avanzan con un clic sobre la flecha (232,210) */
static int flecha_clic(const hal_in *in)
{
    return (in->clicked & HAL_B_LEFT) && ui_in(in, 228, 206, 252, 252);
}

/* Como el original: por cada equipo que jugo, una pantalla de INFORME (con "SIGUE" si el texto no cabe) y su pantalla de ESTADO (6 pantallas con 3 equipos). */
static void informe_grupo(int g)
{
    hal_in in;
    char b[96];
    int gr, k, kills = 0, rg = sc_res[g].rango > 0 ? sc_res[g].rango - 1 : 0;
    informe_fondo();
    gr = 2;
    if (sc_st.fin == SC_FIN_VICTORIA) gr = wrap(8, gr, sc_txt_ganada, HAL_VERDE, 28);
    else gr = wrap(8, gr, sc_txt_perdida, HAL_MAGENTA, 28);
    for (k = 1; k <= 8; k++) kills += sc_st.muertes[g][k];
    sprintf(b, TXT(TX_TURNOS_ELIM), sc_st.turno, kills);
    comp_text(8, COMP_GY(gr), COMP_GH(gr), b, HAL_BLANCO, HAL_TRANSP);
    gr += 2;
    sprintf(b, TXT(TX_GRUPO_PTS), grp_largo(sc_grp[g].capitulo >= 1 && sc_grp[g].capitulo <= 3 ? sc_grp[g].capitulo - 1 : 0), (long)sc_res[g].puntos);
    comp_text(8, COMP_GY(gr), COMP_GH(gr), b, HAL_AMARILLO, HAL_TRANSP);
    sprintf(b, TXT(TX_OBJ_SEC), sc_res[g].objetivo ? TXT(TX_SI) : TXT(TX_NO), sc_valor_sec(g), (int)sc_res[g].insignias);
    comp_text(8, COMP_GY(gr + 1), COMP_GH(gr + 1), b, sc_res[g].objetivo ? HAL_VERDE : HAL_ROJO, HAL_TRANSP);
    if (sc_res[g].rango > app_rango0[g]) sprintf(b, TXT(TX_ASCENSO), sc_txt_rango[rg]);
    else sprintf(b, TXT(TX_RANGO), sc_txt_rango[rg]);
    comp_text(8, COMP_GY(gr + 2), COMP_GH(gr + 2), b, HAL_CIAN, HAL_TRANSP);
    gr += 3;
    if (sc_res[g].activo && sc_res[g].campana) {         /* rango 5 por primera vez en la sesion (bank2:6B10) / Capitan Supremo (texto 12) */
        comp_text(8, COMP_GY(gr), COMP_GH(gr), TXT(TX_BIEN_HECHO), HAL_VERDE, HAL_TRANSP);
        gr++;
    }
    gr++;
    {   /* texto del informe: lo que no cabe pasa a otras paginas con "SIGUE" y un clic */
        const char *t = sc_txt_informe[sc_res[g].texto <= 12 ? sc_res[g].texto : 0];
        const char *p = t;
        char ln[48];
        int n;
        while (*p) {
            while (*p && gr < 20) {
                n = 0;
                while (*p && *p != '\n' && n < 30) ln[n++] = *p++;
                ln[n] = 0;
                if (*p == '\n') p++;
                comp_text(8, COMP_GY(gr), COMP_GH(gr), ln, HAL_BLANCO, HAL_TRANSP);
                gr++;
            }
            if (!*p) break;
            comp_text(8, COMP_GY(20), COMP_GH(20), TXT(TX_SIGUE), HAL_CIAN, HAL_TRANSP);
            ui_shot("09_informe");
            ui_release();
            for (;;) {
                ui_begin(&in);
                if (flecha_clic(&in)) { ui_end(&in); break; }
                ui_end(&in);
            }
            informe_fondo();                                     /* siguiente pagina */
            gr = 2;
        }
    }
    ui_shot("09_informe");
    ui_release();
    for (;;) {
        ui_begin(&in);
        if (flecha_clic(&in)) { ui_end(&in); return; }
        ui_end(&in);
    }
}

static int pantalla_informe(void)
{
    int g;
    for (g = 0; g < app_ngrupos; g++) {
        informe_grupo(g);
        cartas_status(g);
    }
    return S_MENU;
}

/* ------------------------------------------------------------------ menus de arranque (solo QL): idioma y controles */
#ifdef PLAT_QL
/* Pantalla negra con dos lineas de titulo centradas y las opciones (bloque centrado, alineadas a la izquierda); espera una de las teclas de `teclas`
 * (sin distinguir mayusculas) y devuelve el indice de la opcion. Los textos son bilingues: todavia no se sabe el idioma. */
static int menu_arranque(const char *t1, const char *t2, const char *const *op, int n, const char *teclas)
{
    int i, w = 0, k, y = 128 - (HAL_FONT_H * (n + 3)) / 2;
    for (i = 0; i < n; i++) if ((int)strlen(op[i]) > w) w = (int)strlen(op[i]);
    hal_clear(HAL_NEGRO);
    hal_text(128 - 4 * (int)strlen(t1), y, t1, HAL_AMARILLO, HAL_TRANSP);
    hal_text(128 - 4 * (int)strlen(t2), y + HAL_FONT_H, t2, HAL_AMARILLO, HAL_TRANSP);
    for (i = 0; i < n; i++) hal_text(128 - 4 * w, y + HAL_FONT_H * (3 + i), op[i], HAL_BLANCO, HAL_TRANSP);
    for (;;) {
        k = hal_waitkey();
        if (k < 0) return 0;                       /* sin consola: la primera opcion */
        for (i = 0; i < n; i++) if ((k | 32) == teclas[i]) return i;
    }
}

static void menus_arranque(void)
{
    static const char *const idioma[2] = { "1 - ESPA\205OL / SPANISH", "2 - ENGLISH / INGLES" };
    static const char *const raton[3] = { "Q - Mouse QIMSI", "U - Mouse QIMI", "K - Cursors / Joystick" };
    if (ui_font_init() != 0) return;               /* sin fuente no se puede dibujar: sigue con los valores por defecto (ui_init avisara de lo que falte) */
    if (!ui_idioma_fijo()) ui_set_idioma(menu_arranque("ELIGE IDIOMA", "SELECT LANGUAGE", idioma, 2, "12") == 1 ? 'e' : 's');
    if (!ui_raton_fijo()) {
        int r = menu_arranque("ELIJE CONTROLES", "SELECT CONTROLS", raton, 3, "quk");
        hal_mouse_set(r == 0 ? HAL_MOUSE_QIMSI : (r == 1 ? HAL_MOUSE_QIMI : HAL_MOUSE_NONE));
    }
    hal_clear(HAL_NEGRO);
}
#endif

/* ------------------------------------------------------------------ principal */
int main(int argc, char **argv)
{
    int st = S_TITULO, r;
    long seed;
    (void)argc; (void)argv;
#ifdef APP_SEED
    app_seed = APP_SEED;
#endif
#ifdef PLAT_PC
    if (argc > 1) app_mision = atoi(argv[1]) - 1;
    if (argc > 2) { app_ngrupos = atoi(argv[2]); app_gmask = (1 << (app_ngrupos < 1 ? 1 : app_ngrupos > 3 ? 3 : app_ngrupos)) - 1; }
    if (argc > 3) app_seed = atol(argv[3]);
    if (app_mision < 0 || app_mision > 11) app_mision = 0;
#endif
    sc_grupos_init();
#ifdef APP_PERFQL     /* direccion de main para el perfil de sQLux (ROM 8..11), ver tests/perf_app.sh */
    {
        unsigned long b = (unsigned long)main;
        *(volatile unsigned char *)8 = (unsigned char)(b >> 24); *(volatile unsigned char *)9 = (unsigned char)(b >> 16);
        *(volatile unsigned char *)10 = (unsigned char)(b >> 8); *(volatile unsigned char *)11 = (unsigned char)b;
    }
#endif
    if (hal_init(HAL_MOUSE_AUTO) != 0) return 1;
    ui_prefix();                             /* ruta de los datos (D$): lo primero, para ensenar la pantalla de carga mientras se carga lo demas */
#ifdef PLAT_QL
    menus_arranque();                        /* idioma y controles (si el boot o las pruebas no los fijaron con L$ y M$), antes de la pantalla de carga */
#endif
    app_carga_ok = (ui_load_screen(PK_BITMAPS, BMP_CARGA) == 0);
    if (ui_init() != 0) {
        hal_fin();
        fprintf(stderr, "faltan ficheros de datos (fuente/tiles/sprites)\n");
        return 2;
    }
    if (sc_game_cargar(ui_data_dir(), ui_game_fichero()) != 0) {      /* textos del juego (game_<L>_bin): informes, menu, titulo...; no cambian al cargar otra campana */
        hal_fin();
        fprintf(stderr, "no se pudieron cargar los textos del juego %s%s: %s\n", ui_data_dir(), ui_game_fichero(), sc_campana_error());
        return 3;
    }
    if (sc_campana_cargar(ui_data_dir(), ui_cam_defecto()) != 0) {     /* campana por defecto del idioma de la imagen: misiones y textos, en disco (doc/campanas.md) */
        hal_fin();
        fprintf(stderr, "no se pudo cargar la campana %s%s: %s\n", ui_data_dir(), ui_cam_defecto(), sc_campana_error());
        return 3;
    }
    strcpy(cam_actual, ui_cam_defecto());
    {   /* T015: sonido (tras ui_init: ui_path usa el prefijo D$); ui_path devuelve siempre el mismo buffer */
        char sf[96], mf[96];
        strcpy(sf, ui_path("sonido")); strcpy(mf, ui_path("musica"));
        (void)hal_snd_init(sf, mf);
    }
#ifdef APP_TOUR                              /* T019: arranca las 12 misiones y deja las capturas (2D y 3D) */
    {
        int mi;
        for (mi = 0; mi < 12; mi++) (void)game_run(mi, 1, 226UL);
#ifdef PLAT_QL
        { FILE *f = fopen("flp2_fin_txt", "w"); if (f) { fputs("tour ok\n", f); fclose(f); } }
#endif
        hal_quit();
        return 0;
    }
#endif
    (void)comp_load();                       /* ui.bin (35 KB) para las pantallas de menu; la partida lo libera */
#ifdef APP_ISO_DRAW
    (void)iso_load();                        /* precarga de iso.bin (99 KB, residente): tras la pantalla de carga y los menus de arranque; si falla, game_run lo reintenta */
#endif
    for (;;) {
        app_state = st;
        switch (st) {
        case S_TITULO: st = pantalla_titulo(); break;
        case S_MENU: st = pantalla_menu(); break;
        case S_GRUPOS: st = pantalla_grupos(); break;
        case S_SETUP: {                                 /* solo bot de pruebas */
            int gg;
            st = S_JUEGO;
            for (gg = 0; gg < app_ngrupos; gg++) if (!cartas_setup_grupo(gg)) { st = S_MENU; break; }
            break;
        }
        case S_LISTA: st = pantalla_lista(); break;
        case S_CAMPANAS: st = pantalla_campanas(); break;
        case S_BRIEF: st = pantalla_brief(); break;
        case S_JUEGO:
            seed = app_seed >= 0L ? app_seed : (long)(((u32)hal_ticks() * 2246822519UL + ui_frames * 3266489917UL + 12345UL) & 0x7FFFFFFFUL);
            app_state = S_JUEGO;
            { int gg, c = 0; for (gg = 0; gg < SC_NUM_GRUPOS; gg++) if (app_gmask & (1 << gg)) c++; app_ngrupos = c < 1 ? 1 : c; }
            grupos_aplica();
            { int gg; for (gg = 0; gg < SC_NUM_GRUPOS; gg++) app_rango0[gg] = sc_grp[gg].rango; }
            r = game_run(app_mision, app_ngrupos, (u32)seed);
            (void)comp_load();
            st = r;
            if (st != S_INFORME) grupos_devuelve();
            break;
        case S_INFORME: st = pantalla_informe(); grupos_devuelve(); break;
        default: hal_quit(); return 0;
        }
#ifdef APP_BOT
        if (st == S_MENU && app_state == S_INFORME) {
            {
                char l[220];
#ifdef BOT_SCEN
                sprintf(l, "RESULT mision=%d seed=%ld fin=%d turno=%d pts=%ld obj=%d rango=%d ins=%d vivos=%d ui_hits=%d assists=%d ord=%d/%d eq=%d/%d ticks=%ld frames=%ld\n", app_mision + 1, app_seed,
                        sc_st.fin, sc_st.turno, (long)sc_res[0].puntos, sc_res[0].objetivo, sc_res[0].rango, sc_res[0].insignias, sc_marinos_vivos(), bot_ui_hits, bot_assists,
                        sc_grp[0].c.ord, sc_grp[0].c.ord_sel, sc_grp[0].c.eq, sc_grp[0].c.eq_sel, (long)hal_ticks(), (long)ui_frames);
#else
                sprintf(l, "RESULT seed=%ld fin=%d turno=%d pts=%ld vivos=%d ticks=%ld frames=%ld\n", app_seed, sc_st.fin, sc_st.turno,
                        (long)sc_res[0].puntos, sc_marinos_vivos(), (long)hal_ticks(), (long)ui_frames);
#endif
#ifdef PLAT_PC
                fputs(l, stderr);
#else
                { FILE *f = fopen("flp2_fin_txt", "w"); if (f) { fputs(l, f); fclose(f); } }
#endif
            }
            hal_quit(); return 0;
        }   /* el bot termina tras el informe */
#endif
    }
}

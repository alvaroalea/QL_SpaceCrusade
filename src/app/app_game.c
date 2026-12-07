/* app_game.c - pantalla de partida (tablero): vista 9x9 de tiles 16x21 con redibujo por celdas sucias, panel de estado, minimapa,
 * retratos, iconos de accion y turno alien. Usa SOLO la API C8 de sc_juego.h (lectura de sc_ent/sc_occ/sc_mapa para dibujar). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "sc_textos.h"
#include "sc_dados.h"
#include "app_comp.h"
#include "app_iso.h"
#include "app_fx.h"
#include "app_gfx.h"

#define VX0 8                      /* esquina de la vista */
#define VY0 11
#define VC  9                      /* 9x9 celdas */
#define TW  16
#define TH  21
#define SEL_TILE 11                /* baldosa de la unidad seleccionada */
#define DARK_TILE 13               /* losa oscura (cuadricula punteada) del modo mover */
#define NAVE_TILE 8                /* suelo rojo de la nave / despliegue */
#define MM_X 168                   /* minimapa 2x2 por celda (80x80) */
#define MM_Y 119
#define PX0  168                   /* panel de estado */
#define POR_X 144                  /* retratos */
#define POR_Y 211
#define MK_DX 1                    /* marcador de seleccion bajo cada retrato (la celda H del marco): esquina y tamano, en puntos */
#define MK_Y  233
#define MK_W  6
#define MK_H  8
#define UI_ISOBTN 186
#define UI_BRUJULA 198
#define ISO_X 232
#define BRU_X 224                  /* la brujula (desplazar) vl 8 puntos a la izquierda del boton 3D */
#define ISO_Y 210
static void boton(int key, int x, int y, int on);
#define ICO_X 8                    /* iconos de accion (8 x 16 x 24) */
#define ICO_Y 210

#define CLICK_L(in) ((in)->clicked & HAL_B_LEFT)
#define M_AUTO 0
#define M_MOVER 1
#define M_DISPARAR 2
#define M_MELEE 3
#define M_PUERTA 6
static int app_desp = 0;           /* modo desplazar activo: independiente de app_mode (no cancela mover / disparar) */
#define M_DESP 8                   /* boton de desplazar (brujula): el clic en el tablero centra la celda elegida */
#define M_PESADA 9                 /* orden ARMA PESADA usada: el siguiente clic en un marino (tablero o retrato) lo propone para la orden */
#define M_ESCAN 7                  /* T019: equipo UM ESCAN: el siguiente clic en un blip lo revela */

int app_view_ox = 0, app_view_oy = 0, app_sel = 0, app_view_grp = 0, app_mode = 0;

static u8 reach[SC_MAPA_N];

/* ---- descubrimiento: el radar y el tablero son comunes a los 3 equipos; lo que descubre cualquier marino lo ven todos ----
 * Puertas: no se ven (ni en el tablero ni en el radar) hasta que un marino las ve (dsc 2) o el escaner las alcanza (dsc 1).
 * Entidades (aliens y objetos): ocultas hasta que el escaner las detecta (blip: punto de mira en el tablero, punto rojo en el radar)
 * o un marino las ve (la logica las revela, oculta != 0: sprite real; las rocas pasan a celeste en el radar). */
#define DOOR_MAX 256
static const u8 scan_w[11] = { 11, 11, 11, 10, 10, 9, 8, 7, 6, 5, 2 };     /* escaner (bank0:C84A): semianchura del disco por |dy| (0..10) */
static u8 dsc[SC_MAPA_N];               /* por celda: 0 desconocida, 1 escaneada, 2 vista (solo importa en las puertas) */
static u16 door_idx[DOOR_MAX];          /* puertas cerradas al empezar la mision */
static int door_n = 0;
static u8 ent_det[SC_MAX_ENT];          /* entidad detectada por el escaner */
static u8 ent_vtipo[SC_MAX_ENT];        /* tipo de la entidad cuando se vio (si la ranura se reutiliza para otro alien, deja de valer) */
static u8 ent_vis[SC_MAX_ENT];          /* roca u objeto (tipo 8/9) visto en linea directa por algun marino: se queda con su sprite real */
static u8 scan_used[SC_NUM_GRUPOS];     /* el escaner se usa una vez por equipo y turno */

static void ent_ver(int k) { ent_vis[k] = 1; ent_vtipo[k] = sc_ent[k].tipo; }

static int ent_estado(int k)            /* 0 oculta, 1 blip (detectada), 2 revelada */
{
    const sc_entidad *e = &sc_ent[k];
    if (e->oculta == SC_ENT_LIBRE) { ent_det[k] = 0; ent_vis[k] = 0; return 0; }
    if (e->pad >= 0x11 && e->pad <= 0x13 && e->oculta != 0) return 2;   /* marine renegado (M2): revelado desde el primer turno, siempre con su sprite, y se ve como se mueve */
    if (e->tipo >= 1 && e->tipo <= 7) {      /* alien: la logica lo "revela" tambien cuando ve el a un marino; para el jugador solo cuenta si lo vio un marino (ent_vis) o fue un blip */
        if (ent_vis[k] && ent_vtipo[k] != e->tipo) ent_vis[k] = 0;     /* ranura reutilizada por otro alien */
        if (ent_vis[k]) return 2;
        return ent_det[k] ? 1 : 0;
    }
    if (e->oculta != 0 && e->tipo != 8) return 2;
    if (ent_vis[k]) return 2;
    return ent_det[k] ? 1 : 0;
}
/* Marino que se quedo en la plataforma al acabar el primer turno: fuera de la partida (retrato en sombra, no se puede elegir) */
static int fuera(int m)
{
    return m >= 0 && sc_marino_vivo(m) && sc_mr[m].en_nave && !sc_st.primer_turno;
}
static int reach_ok;
static u32 shadow[VC * VC];
static int mm_dirty, panel_dirty, por_dirty;
static char pl_cache[6][12];
static char msg_cache[2][12];
static u8 mmE[64], mmO[64];

/* medidas de rendimiento (-DAPP_PERF): ticks de 50 Hz acumulados por categoria */
#ifdef APP_PERFQL
/* -DAPP_PERFQL (solo sQLux con SQLUX_PROF): marcas de ciclos exactas (escrituras a la ROM, direcciones 4..11) y perfil por direccion de cada
 * categoria: MARK 100 = inicio, MARK 101+k = fin; DUMP 0 antes (descarta lo anterior) y DUMP 1+k al acabar. Ver tests/perf_app.sh */
#define PQ_MARK(n) (*(volatile unsigned char *)4 = (unsigned char)(n))
#define PQ_DUMP(n) (*(volatile unsigned char *)5 = (unsigned char)(n))
#define PF_BEGIN() do { PQ_DUMP(0); PQ_MARK(100); } while (0)
#define PF_END(k) do { PQ_MARK(101 + (k)); PQ_DUMP(1 + (k)); } while (0)
#define pf_report()
#else
#ifdef APP_PERF
static u32 pf_sum[8], pf_n[8], pf_max[8], pf_t0, pf_cells = 0;
static void pf_begin(void) { pf_t0 = hal_ticks(); }
static void pf_end(int k)
{
    u32 d = hal_ticks() - pf_t0;
    pf_sum[k] += d; pf_n[k]++;
    if (d > pf_max[k]) pf_max[k] = d;
}
#define PF_BEGIN() pf_begin()
#define PF_END(k) pf_end(k)
static void pf_report(void)
{
    static const char *nm[8] = { "view_draw", "mm_draw", "panel_draw", "por_draw", "accion_logica", "sel_refresh", "sc_fin_turno", "ui_end(cursor)" };
    FILE *f;
    int i;
#ifdef PLAT_PC
    f = stderr;
#else
    f = fopen("flp2_perf_txt", "w");
#endif
    if (!f) return;
    for (i = 0; i < 8; i++)
        fprintf(f, "perf %-14s n=%4ld ticks=%5ld media=%ld.%02ld ms max=%ld ms\n", nm[i], (long)pf_n[i], (long)pf_sum[i],
                pf_n[i] ? (long)(pf_sum[i] * 20UL / pf_n[i]) : 0L, pf_n[i] ? (long)((pf_sum[i] * 2000UL / pf_n[i]) % 100UL) : 0L, (long)(pf_max[i] * 20UL));
    fprintf(f, "perf celdas dibujadas=%ld\n", (long)pf_cells);
#ifndef PLAT_PC
    fclose(f);
#endif
}
#else
#define PF_BEGIN()
#define PF_END(k)
#define pf_report()
#endif
#endif

static int ab_i(int v) { return v < 0 ? -v : v; }

/* ------------------------------------------------------------------ mensajes y panel */
/* rellena con espacios hasta 10 caracteres (el texto con fondo opaco borra el resto de la linea sin otra pasada) */
static void pad10(char *s)
{
    int n = (int)strlen(s);
    while (n < 10) s[n++] = ' ';
    s[10] = 0;
}

static void msg_lineas(const char *a, const char *b)
{
    char l[2][12];
    int i;
    strncpy(l[0], a, 10); l[0][10] = 0;
    strncpy(l[1], b, 10); l[1][10] = 0;
    for (i = 0; i < 2; i++) {
        if (strcmp(l[i], msg_cache[i]) == 0) continue;
        strcpy(msg_cache[i], l[i]);
        pad10(l[i]);
        ui_text(PX0, 80 + i * 11, l[i], HAL_AMARILLO, HAL_NEGRO);
    }
}

static void msg(const char *s)
{
    char l[2][12];
    int n = (int)strlen(s), cut, i;
    l[0][0] = 0; l[1][0] = 0;
    if (n <= 10) { strcpy(l[0], s); }
    else {
        cut = 10;
        for (i = 10; i > 0; i--) if (s[i] == ' ') { cut = i; break; }
        memcpy(l[0], s, (size_t)cut); l[0][cut] = 0;
        while (s[cut] == ' ') cut++;
        strncpy(l[1], s + cut, 10); l[1][10] = 0;
    }
    for (i = 0; i < 2; i++) {
        if (strcmp(l[i], msg_cache[i]) == 0) continue;
        strcpy(msg_cache[i], l[i]);
        pad10(l[i]);
        ui_text(PX0, 80 + i * 11, l[i], HAL_AMARILLO, HAL_NEGRO);
    }
}


static int pan_key = -1;
static int turno_grp = 0;                       /* equipo que juega ahora */

/* Bio-Escaner (UM): al empezar el turno del equipo, antes de elegir marino, el icono sale en el panel de arriba y revela hasta 3 blips */
#define SCN_X (PX0 + 4)
#define SCN_Y 30
static int escan_pend(int g)
{
    return g >= 0 && g < SC_NUM_GRUPOS && (sc_grp[g].c.eq & SC_EQ_BIOESCAN) && sc_grp[g].c.escan > 0;
}

/* Panel del marino (como el original): bolitas magentas = vida, nombre, logotipo del equipo arriba a la derecha y dibujo del arma. Solo se repinta
 * si cambia el marino o su vida. */
static void bola(int x, int y)                    /* bolita de vida de 6x6 */
{
    static const u8 w[6] = { 2, 4, 6, 6, 4, 2 };
    int j, i;
    for (j = 0; j < 6; j++)
        for (i = 0; i < w[j]; i++) ui_px(x + (6 - w[j]) / 2 + i, y + j, HAL_MAGENTA);
}

void nombre_pq(int x, int y, const char *s, int ink)     /* letra pequena (fuente_mini 4x8, paso 5) */
{
    for (; *s; s++, x += 5) if (*s >= 0x20 && *s <= 0x7E) comp_block(*s - 0x20, x, y, ink);
}

/* Panel del marino (como el original): bolitas magentas de vida en vertical a la izquierda, nombre en letra pequena, logotipo del equipo arriba a la
 * derecha y dibujo del arma. Solo se repinta si cambia el marino o su vida; los dos mensajes del juego van debajo. */
static void panel_draw(void)
{
    int m = app_sel, key, i, cp, art, viv, esc;
    static const u8 logo[3] = { 204, 206, 205 }, tinta[3] = { HAL_ROJO, HAL_AMARILLO, HAL_CIAN };
    PF_BEGIN();
    viv = m >= 0 && sc_marino_vivo(m);
    esc = !viv && escan_pend(turno_grp);
    key = viv ? 1 + m * 16 + sc_mr[m].vida + 256 * sc_grp[m / 5].marinos[m % 5].arma + 4096 * (int)(sc_grp[m / 5].c.eq & 3) + 16384 * (int)sc_mr[m].bomba : (esc ? 100000 + sc_grp[turno_grp].c.escan : 0);
    if (key != pan_key) {
        pan_key = key;
        ui_clear(PX0, 11, 80, 66, HAL_NEGRO);
        if (viv) {
            cp = sc_grp[m / 5].capitulo;
            cp = cp >= 1 && cp <= 3 ? cp - 1 : 0;
            comp_block(logo[cp], 224, 11, tinta[cp]);
            for (i = 0; i < sc_mr[m].vida && i < 6; i++) bola(170, 21 + i * 8);
            nombre_pq(172, 12, mar_nombre(sc_grp[m / 5].capitulo >= 1 && sc_grp[m / 5].capitulo <= 3 ? sc_grp[m / 5].capitulo - 1 : (m / 5) % 3, m % 5), HAL_BLANCO);
            art = m % 5 == 0 ? (sc_grp[m / 5].marinos[0].arma ? 185 : 0) : arma_art(sc_grp[m / 5].marinos[m % 5].arma);
            if (art) comp_block(art, 180, 34, HAL_CIAN);
            if (m % 5 != 0) {                                                       /* carta de mejora (relanzado) del arma que lleva: a la derecha del arma, como el Spectrum */
                int a = sc_grp[m / 5].marinos[m % 5].arma, g = m / 5;
                if (!sc_mr[m].bomba && (((sc_grp[g].c.eq & SC_EQ_REL1) && sc_grp[g].c.arma_rel[0] == a) || ((sc_grp[g].c.eq & SC_EQ_REL2) && sc_grp[g].c.arma_rel[1] == a)))
                    comp_block(218, 228, 34, HAL_BLANCO);
            }
            if (sc_mr[m].bomba) comp_block(221, 228, 34, HAL_BLANCO);        /* Bomba de Fusion activa (+2 dados pesados en melee hasta el fin del turno): junto al nombre y el arma */
        } else {
            nombre_pq(172, 12, TXT(TX_SELECCIONA_MARINO), HAL_BLANCO);
            if (esc) {
                char b[32];
                comp_block(228, SCN_X, SCN_Y, HAL_CIAN);
                nombre_pq(SCN_X + 20, SCN_Y + 8, TXT(TX_BIO_ESCANER), HAL_BLANCO);
                sprintf(b, TXT(TX_BLIPS), (int)sc_grp[turno_grp].c.escan);
                nombre_pq(SCN_X + 20, SCN_Y + 20, b, HAL_AMARILLO);
            }
        }
    }
    PF_END(2);
}

/* ------------------------------------------------------------------ vista 9x9 */
/* Sprites de unidad (T019): paquete unidades2d (assets/unidades2d.md), clave = fila*8 + giro (giro = orientacion-1, las 8 ya resueltas en la hoja:
 * la app no gira ni espeja). Filas: 0..2 marino BA/IF/UM, 3 blip, 4..9 tipos 1..6 (fila = tipo+3), 10..13 cuadrantes del Acorazado, 14 objeto.
 * Giro: 0 arriba, 1 abajo, 2 izquierda, 3 derecha, 4 arr-izq, 5 arr-der, 6 aba-izq, 7 aba-der (orientacion original 1..8). */
#define U2D_FILA_BLIP 3
#define U2D_FILA_ACOR 10
#define U2D_FILA_OBJ 14
#define GIRO_ABAJO 1
static u8 ent_ori[SC_MAX_ENT], ent_px[SC_MAX_ENT], ent_py[SC_MAX_ENT];
static u8 mar_ori[SC_NUM_MARINOS], mar_px[SC_NUM_MARINOS], mar_py[SC_NUM_MARINOS], mar_fila[SC_NUM_MARINOS];     /* fila de unidades2d = capitulo del grupo (BA/IF/UM) */

/* giro 0..7 segun el ultimo paso (probable: la semantica exacta de bank4:E12F no esta verificada, pero coincide con assets/unidades2d.md) */
static int ori_de(int dx, int dy)
{
    if (dy == 0) return dx < 0 ? 2 : 3;
    if (dx == 0) return dy < 0 ? 0 : 1;
    if (dy < 0) return dx < 0 ? 4 : 5;
    return dx < 0 ? 6 : 7;
}

static void ori_update(void)
{
    int i, dx, dy, x, y;
    for (i = 0; i < SC_MAX_ENT; i++) {
        const sc_entidad *e = &sc_ent[i];
        if (e->oculta == SC_ENT_LIBRE) { ent_px[i] = 255; continue; }
        if (ent_px[i] != 255 && (ent_px[i] != e->x || ent_py[i] != e->y)) {
            dx = e->x - ent_px[i]; dy = e->y - ent_py[i];
            dx = dx < 0 ? -1 : (dx > 0 ? 1 : 0); dy = dy < 0 ? -1 : (dy > 0 ? 1 : 0);
            ent_ori[i] = (u8)ori_de(dx, dy);
        }
        ent_px[i] = (u8)e->x; ent_py[i] = (u8)e->y;
    }
    for (i = 0; i < SC_NUM_MARINOS; i++) {
        if (!sc_marino_vivo(i)) { mar_px[i] = 255; continue; }
        sc_marino_pos(i, &x, &y);
        if (mar_px[i] != 255 && (mar_px[i] != x || mar_py[i] != y)) {
            dx = x - mar_px[i]; dy = y - mar_py[i];
            dx = dx < 0 ? -1 : (dx > 0 ? 1 : 0); dy = dy < 0 ? -1 : (dy > 0 ? 1 : 0);
            mar_ori[i] = (u8)ori_de(dx, dy);
        }
        mar_px[i] = (u8)x; mar_py[i] = (u8)y;
    }
}

static int g_mision = 1;                      /* 1..12 */

/* giro del sprite de objeto segun su papel (la hoja tiene 3 aspectos: escombros 0/1, verde 2/3, panel 4..7; provisional: el original usa
 * (IX+2) de la entidad, que en los datos vale siempre 2 salvo 0 en los objetos de mision) */
static int obj_giro(const sc_entidad *e)
{
    if (e->rd == 1) return (g_mision == 3 || g_mision == 5 || g_mision == 12) ? 4 : (g_mision == 9 ? 2 : 1);
    if (e->rd == 2) return 3;
    return 5;
}

#define SPR_KEY(fila, giro) ((fila) * 8 + (giro))
static int view_xy(int cx, int cy, int *sx, int *sy)
{
    if (cx < app_view_ox || cx >= app_view_ox + VC || cy < app_view_oy || cy >= app_view_oy + VC) return 0;
    *sx = VX0 + ((cx - app_view_ox) << 4);
    *sy = VY0 + (cy - app_view_oy) * TH;
    return 1;
}
#ifdef APP_BOT
void bot_game_cell_screen(int cx, int cy, int *sx, int *sy)
{
    if (!view_xy(cx, cy, sx, sy)) { *sx = -1; *sy = -1; return; }
    *sx += 8; *sy += 10;
}
#endif

/* sg = tile | (clave de sprite + 1) << 8 | banderas << 16  (banderas: 1 alcanzable, 2 a tiro, 4 seleccionado) */
static void cell_draw(int sx, int sy, u32 sg)
{
    int t = (int)(sg & 0xFF), u = (int)((sg >> 8) & 0xFF), fl = (int)((sg >> 16) & 0xFF);
    const u8 *img;
    if (fl & 4) t = SEL_TILE;                                          /* marino seleccionado: su baldosa cambia por la de seleccion */
    img = ui_tile_img(t);
    if (img) hal_tile(sx, sy, img); else hal_rect(sx, sy, TW, TH, HAL_NEGRO);
    if (u == 0) return;
    {
        const u8 *si = ui_u2d_img(u - 1), *sm = ui_u2d_msk(u - 1);
        if (si && sm) hal_sprite(sx, sy, si, sm);
    }
}

static int hide_m = -1;                        /* marino que no se dibuja (animacion de caminar) */
static int iso_mode = 0;       /* modo 3D de la vista (boton del marco) */
static int view_dirty = 1;             /* algo pudo cambiar el aspecto de la vista: hay que recalcular las firmas */

static void view_invalidate(void)
{
    int i;
    for (i = 0; i < VC * VC; i++) shadow[i] = 0xFFFFFFFFUL;
    view_dirty = 1;
    iso_invalidate();                              /* y la copia de la vista 3D ya no es lo que hay en pantalla */
}

/* Firma de aspecto de una celda: tile | unidad<<8 | banderas<<16 (si no cambia no se redibuja). T008: calculada en linea (una llamada
 * por celda costaba 2300 ciclos de 81) con indice lineal. */
static int iso_oculta_ent(int k) { return ent_estado(k) != 2; }                                    /* solo se ven las entidades reveladas (los blips no se dibujan en 3D) */
static int iso_oculta_celda(int idx) { return !dsc[idx] && sc_es_puerta(idx % SC_MAPA_W, idx / SC_MAPA_W); }     /* puerta aun no descubierta: suelo */

static int iso_anim_m = -1, iso_anim_x = 0, iso_anim_y = 0, iso_anim_f = 0;     /* marino que camina (animacion) y su casilla actual; -1 = ninguno */
static int iso_der = 0;                                         /* boton derecho pulsado sobre el icono 3D y aun mantenido: se ve la vista 3D */
static int iso_auto = 0;                                        /* boton 3D iluminado: los movimientos (marinos y aliens) se ven en 3D y despues se vuelve al tablero */

static int expl_x = -1, expl_y = 0, expl_v = 0;                  /* animacion de explosion (bank0:D4EA): celda y valor de celda (0x27..0x29, 0 = nada) */

static void iso_vista(void)
{
    IsoScene sc;
    iso_hide_ent = iso_oculta_ent; iso_hide_celda = iso_oculta_celda;                                 /* la niebla tambien rige en 3D */
    PF_BEGIN();
    iso_scene_make(&sc, app_view_ox + 4, app_view_oy + 4, ent_ori, g_mision);
    iso_scene_marinos(&sc, mar_ori);                                                                   /* cada marino con la pose de su direccion */
    if (iso_anim_m >= 0) {                                                                             /* animacion de caminar: el marino en su paso */
        iso_scene_mover(&sc, iso_anim_m, iso_anim_x, iso_anim_y);
        iso_scene_paso(&sc, iso_anim_m, iso_anim_f);                                                   /* y con su pose de marcha (0 = de pie) */
    }
    if (expl_x >= 0) iso_scene_celda(&sc, expl_x, expl_y, expl_v);                                     /* explosion de una baja */
    if (iso_draw(&sc) != 0) iso_mode = 0;
    else if (iso_memfail()) msg(iso_memfail() == 1 ? "MEM BUF 32K" : "MEM MIR 14K");           /* aviso en el panel de arriba: falta memoria para el doble buffer de la vista */
    PF_END(0);
}

/* Disparo / cuerpo a cuerpo (como el original): el tablero se oscurece salvo las celdas donde se puede apuntar. Disparo: las que ve el marino (arma 6 o IF en modo
 * linea: las 8 rectas hasta un muro); melee: las vecinas en cruz (y las diagonales con la carta BA de 8 direcciones y arma >= 7). */
static u8 lit[SC_MAPA_N];
static int lit_ok = 0, lit_key = -1;

static void lit_update(void)
{
    static const int ddx[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, ddy[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    int m = app_sel, x, y, a, k, nx, ny, key;
    lit_ok = 0;
    if ((app_mode != M_DISPARAR && app_mode != M_MELEE) || m < 0 || !sc_marino_vivo(m) || sc_mr[m].en_nave) { lit_key = -1; return; }
    sc_marino_pos(m, &x, &y);
    a = sc_grp[m / 5].marinos[m % 5].arma;
    key = 1 + app_mode + 16 * m + 1024 * (x + 64 * y);
    lit_ok = 1;
    if (key == lit_key) return;
    lit_key = key;
    memset(lit, 0, sizeof lit);
    if (app_mode == M_MELEE) {
        for (k = 0; k < 8; k++) {
            if (k >= 4 && !(a >= 7 && (sc_grp[m / 5].c.eq & SC_EQ_ESPADA))) break;
            nx = x + ddx[k]; ny = y + ddy[k];
            if (nx >= 0 && ny >= 0 && nx < SC_MAPA_W && ny < SC_MAPA_H) lit[SC_IDX(nx, ny)] = 1;
        }
    } else if (a == 4) {
        for (k = 0; k < 8; k++) {
            nx = x; ny = y;
            for (;;) {
                nx += ddx[k]; ny += ddy[k];
                if (nx < 0 || ny < 0 || nx >= SC_MAPA_W || ny >= SC_MAPA_H || (sc_mapa.celdas[SC_IDX(nx, ny)] & 0x70)) break;
                lit[SC_IDX(nx, ny)] = 1;
            }
        }
    } else {
        (void)sc_vision(x, y);
        memcpy(lit, sc_vis, SC_MAPA_N);
    }
    lit[SC_IDX(x, y)] = 1;
}

/* Modo mover: al calcular el alcance (las celdas a las que no se llega se oscurecen), un objeto oculto sobre el que el marino podria moverse aparece como blip, con aviso */
static void blips_alcance(void)
{
    int k, nb = 0, dx, dy, x, y, d, pm;
    if (app_sel < 0) return;
    pm = sc_mr[app_sel].pm;
    for (k = 0; k < SC_MAX_ENT; k++) {
        const sc_entidad *e = &sc_ent[k];
        if (e->oculta == SC_ENT_LIBRE || e->tipo < 1 || e->tipo > 9 || ent_det[k] || ent_vis[k] || ent_estado(k) != 0) continue;
        for (dy = -1; dy <= 1; dy++)                  /* la casilla de la entidad esta ocupada (no entra en el alcance): vale que se llegue a una vecina con un paso de sobra */
            for (dx = -1; dx <= 1; dx++) {
                x = e->x + dx; y = e->y + dy;
                if (x < 0 || y < 0 || x >= SC_MAPA_W || y >= SC_MAPA_H) continue;
                d = reach[SC_IDX(x, y)];
                if (d != SC_DIST_NO && d < pm && !ent_det[k]) { ent_det[k] = 1; nb = 1; }
            }
    }
    if (nb) hal_snd_play(HAL_SND_DESCUBRE);
}

static void view_draw(void)
{
    int i, j, k = 0, n = 0, idx, t, o, u, fl, r, rok = reach_ok, np = 0, pidx[8], pkey[8], pst[8];
    u32 sg, old;
    const u8 *cel = sc_mapa.celdas, *occ = sc_occ, *ram = sc_rampa;
    if (!view_dirty) return;                       /* T008: sin cambios desde la ultima vez no se recorren las 81 celdas */
    view_dirty = 0;
    if (app_mode == M_MOVER && reach_ok) blips_alcance();
    cur_hide();
    ori_update();
    lit_update();
    if (iso_mode) { iso_vista(); return; }
    PF_BEGIN();
    for (i = 0; i < SC_MAX_ENT && np < 8; i++) {   /* objetos portatiles (rd 2): estan en el suelo y no ocupan celda en sc_occ */
        const sc_entidad *e = &sc_ent[i];
        if (e->oculta != SC_ENT_LIBRE && e->tipo == 9 && e->rd == 2 && (pst[np] = ent_estado(i)) != 0) {
            pidx[np] = SC_IDX(e->x, e->y); pkey[np] = pst[np] == 2 ? SPR_KEY(U2D_FILA_OBJ, obj_giro(e)) : SPR_KEY(U2D_FILA_BLIP, GIRO_ABAJO); np++;
        }
    }
    for (j = 0; j < VC; j++) {
        idx = SC_IDX(app_view_ox, app_view_oy + j);
        for (i = 0; i < VC; i++, k++, idx++) {
            t = cel[idx] & 0x7F; o = occ[idx]; u = 0; fl = 0;
            if (SC_ES_PUERTA(t) && !dsc[idx] && sc_es_puerta(app_view_ox + i, app_view_oy + j)) t = 0x03;   /* puerta aun no descubierta: baldosa normal */
            if (o && o - 1 == hide_m) o = 0;
            if (ram[idx]) t = NAVE_TILE + (sc_zona[idx] ? sc_zona[idx] - 1 : 0);      /* plataforma: rojo / amarillo / cian segun el grupo */
            if (app_mode == M_MOVER && rok && reach[idx] == SC_DIST_NO &&
                (t <= 7 || t == 10 || (SC_ES_PUERTA(t) && sc_es_puerta(app_view_ox + i, app_view_oy + j)))) t = DARK_TILE;   /* modo mover: la losa que no se alcanza (y la puerta cerrada) cambia a la oscura; las franjas de la plataforma (0x22 junto a una zona) no son puertas */
            else if (lit_ok && !lit[idx] &&
                (t <= 7 || t == 10 || (SC_ES_PUERTA(t) && sc_es_puerta(app_view_ox + i, app_view_oy + j)))) t = DARK_TILE;   /* disparo / melee: sin linea de tiro, oscuro */
            if (o) {
                if (o <= SC_NUM_MARINOS) {
                    u = SPR_KEY(mar_fila[o - 1], mar_ori[o - 1]) + 1;
                    if (o - 1 == app_sel) fl = 4;
                } else if (o >= 0x40) {
                    const sc_entidad *e = &sc_ent[o - 0x40];
                    int est = ent_estado(o - 0x40);                       /* oculta: ni sprite ni nada; blip: punto de mira; revelada: su sprite */
                    if (est != 0) {
                        int g = ent_ori[o - 0x40];
                        if (est == 1) u = SPR_KEY(U2D_FILA_BLIP, GIRO_ABAJO) + 1;
                        else if (e->tipo == 9) u = SPR_KEY(U2D_FILA_OBJ, obj_giro(e)) + 1;
                        else if (e->tipo == 7) u = SPR_KEY(U2D_FILA_ACOR + sc_ent_cuadrante(o - 0x40, app_view_ox + i, app_view_oy + j), g > 3 ? (g & 1) : g) + 1;
                        else u = SPR_KEY(e->tipo + 3, g) + 1;
                    }
                }
            } else {
                for (r = 0; r < np; r++) if (pidx[r] == idx) u = pkey[r] + 1;
            }
            sg = (u32)t | ((u32)u << 8) | ((u32)fl << 16);
            old = shadow[k];
            if (sg == old) continue;
            shadow[k] = sg;
            {
                cell_draw(VX0 + (i << 4), VY0 + j * TH, sg);
            }
            n++;
        }
    }
#ifdef APP_PERF
    if (n) { pf_end(0); pf_cells += (u32)n; }
#endif
#ifdef APP_PERFQL
    if (n) PF_END(0);
#endif
    (void)n;
}

static void view_center(int cx, int cy)
{
    int ox = cx - 4, oy = cy - 4;
    if (ox < 0) ox = 0;
    if (ox > SC_MAPA_W - VC) ox = SC_MAPA_W - VC;
    if (oy < 0) oy = 0;
    if (oy > SC_MAPA_H - VC) oy = SC_MAPA_H - VC;
    if (ox != app_view_ox || oy != app_view_oy) { app_view_ox = ox; app_view_oy = oy; if (iso_mode) view_dirty = 1; else view_invalidate(); mm_dirty = 1; }   /* 3D: iso_draw desplaza lo ya pintado */
}

/* Scroll suave: la vista avanza UNA celda por paso hacia el destino (en diagonal si hace falta). La pantalla ya dibujada se desplaza con memmove, las
 * firmas de celda se desplazan igual y view_draw solo pinta la fila / columna que queda al descubierto. */
static void view_shift(int sx, int sy)
{
    u8 *fb = hal_fb(), *base = fb + ((long)VY0 << 7) + (VX0 >> 2) * 2;
    u32 nsh[VC * VC];
    int i, j, y, oi, oj, rows = VC * TH;
    cur_hide();
    if (sy > 0) for (y = 0; y < rows - TH; y++) memcpy(base + ((long)y << 7), base + ((long)(y + TH) << 7), VC * 8);
    else if (sy < 0) for (y = rows - 1; y >= TH; y--) memcpy(base + ((long)y << 7), base + ((long)(y - TH) << 7), VC * 8);
    if (sx > 0) for (y = 0; y < rows; y++) memmove(base + ((long)y << 7), base + ((long)y << 7) + 8, (VC - 1) * 8);
    else if (sx < 0) for (y = 0; y < rows; y++) memmove(base + ((long)y << 7) + 8, base + ((long)y << 7), (VC - 1) * 8);
    for (j = 0; j < VC; j++)
        for (i = 0; i < VC; i++) {
            oi = i + sx; oj = j + sy;
            nsh[j * VC + i] = (oi >= 0 && oi < VC && oj >= 0 && oj < VC) ? shadow[oj * VC + oi] : 0xFFFFFFFFUL;
        }
    for (i = 0; i < VC * VC; i++) shadow[i] = nsh[i];
    app_view_ox += sx; app_view_oy += sy;
    view_dirty = 1;
}

static void view_goto(int cx, int cy)
{
    int ox = cx - 4, oy = cy - 4, sx, sy;
    if (ox < 0) ox = 0;
    if (ox > SC_MAPA_W - VC) ox = SC_MAPA_W - VC;
    if (oy < 0) oy = 0;
    if (oy > SC_MAPA_H - VC) oy = SC_MAPA_H - VC;
    while (ox != app_view_ox || oy != app_view_oy) {
        sx = ox > app_view_ox ? 1 : (ox < app_view_ox ? -1 : 0);
        sy = oy > app_view_oy ? 1 : (oy < app_view_oy ? -1 : 0);
        if (iso_mode) { app_view_ox += sx; app_view_oy += sy; view_dirty = 1; }      /* 3D: una celda por paso; iso_draw desplaza y repinta solo lo que cambia */
        else view_shift(sx, sy);
        view_draw();
        ui_wait(1);
    }
    mm_dirty = 1;
}

static void view_scroll(int dx, int dy)
{
    view_center(app_view_ox + 4 + dx, app_view_oy + 4 + dy);
}

static void desp_toggle(void)                  /* modo desplazar (tecla D o boton de la brujula) */
{
    app_desp = !app_desp;
    msg(app_desp ? TXT(TX_ELIGE_CELDA) : TXT(TX_MODO_AUTO));
}

/* ------------------------------------------------------------------ minimapa 2x2 */
/* T008: el fondo (terreno) se convierte una vez a pantalla (mm_base: 40 filas x 40 bytes = 20 palabras de 2 celdas) y solo se rehace
 * si cambia el numero de puertas abiertas; cada repintado copia el fondo y dibuja encima los marinos y las entidades (<= 80 celdas). */
static u32 mm_baseL[SC_MAPA_N / 4], mm_workL[SC_MAPA_N / 4], mm_lastL[SC_MAPA_N / 4];     /* u32: copias y comparaciones por palabras largas */
#define mm_base ((u8 *)mm_baseL)
#define mm_work ((u8 *)mm_workL)
static int mm_ver = -1, mm_last_ok = 0, mm_last_vx = -1, mm_last_vy = -1;

static int mm_terreno(int idx)
{
    int t = sc_mapa.celdas[idx] & 0x7F;
    if (sc_rampa[idx]) { static const u8 zc[3] = { HAL_ROJO, HAL_AMARILLO, HAL_CIAN }; return zc[sc_zona[idx] ? sc_zona[idx] - 1 : 0]; }
    if (t == 0 || t == 0x20) return HAL_NEGRO;
    if (SC_ES_PUERTA(t) && sc_es_puerta(idx % SC_MAPA_W, idx / SC_MAPA_W)) return dsc[idx] ? HAL_MAGENTA : HAL_NEGRO;      /* puerta cerrada de verdad (magenta solo si se ha descubierto); las franjas 0x22 de la plataforma son barreras (amarillas) */
    if (t >= 0x10) return HAL_AMARILLO;
    return HAL_NEGRO;                                  /* suelo: sin la sombra azul */
}

static void mm_tablas(void)
{
    int a, b;
    for (a = 0; a < 8; a++)
        for (b = 0; b < 8; b++) {
            mmE[a * 8 + b] = (u8)(((a & 4) ? 0xA0 : 0) | ((b & 4) ? 0x0A : 0));
            mmO[a * 8 + b] = (u8)(((a & 2) ? 0xA0 : 0) | ((a & 1) ? 0x50 : 0) | ((b & 2) ? 0x0A : 0) | ((b & 1) ? 0x05 : 0));
        }
    mm_ver = -1; mm_last_ok = 0;
}

static void mm_fondo(void)
{
    int cy, cx, k, a, b, base;
    for (cy = 0; cy < SC_MAPA_H; cy++) {
        base = cy * SC_MAPA_W;
        for (cx = 0, k = base; cx < SC_MAPA_W; cx += 2, k += 2) {
            a = mm_terreno(base + cx); b = mm_terreno(base + cx + 1);
            mm_base[k] = mmE[a * 8 + b]; mm_base[k + 1] = mmO[a * 8 + b];
        }
    }
}

/* una celda de color c en un buffer del radar (2 puntos de ancho: mitad izquierda o derecha de la palabra) */
static void mm_put_b(u8 *buf, int cx, int cy, int c)
{
    u8 *w = buf + cy * 40 + (cx & ~1) * 1;       /* 2 celdas = 1 palabra = 2 bytes; (cx>>1)*2 == cx & ~1 */
    if (cx & 1) {
        w[0] = (u8)((w[0] & 0xF0) | ((c & 4) ? 0x0A : 0));
        w[1] = (u8)((w[1] & 0xF0) | ((c & 2) ? 0x0A : 0) | ((c & 1) ? 0x05 : 0));
    } else {
        w[0] = (u8)((w[0] & 0x0F) | ((c & 4) ? 0xA0 : 0));
        w[1] = (u8)((w[1] & 0x0F) | ((c & 2) ? 0xA0 : 0) | ((c & 1) ? 0x50 : 0));
    }
}

static void mm_put(int cx, int cy, int c) { mm_put_b(mm_work, cx, cy, c); }

static void mm_draw(void)
{
    u8 *fb = hal_fb();
    int cy, k, m, x, y, any = 0, full;
    cur_hide();
    PF_BEGIN();
    if (sc_mapa_version() != mm_ver) { mm_ver = sc_mapa_version(); mm_fondo(); mm_last_ok = 0; }
    for (k = 0; k < SC_MAPA_N / 4; k++) mm_workL[k] = mm_baseL[k];
    for (k = 0; k < SC_MAX_ENT; k++) {                                  /* solo lo detectado o visto; blip = punto rojo; roca vista = celeste */
        const sc_entidad *e = &sc_ent[k];
        int est = ent_estado(k);
        if (est == 0) continue;
        mm_put(e->x, e->y, (e->tipo == 9 && est == 2) ? HAL_CIAN : HAL_ROJO);
    }
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!sc_marino_vivo(m)) continue;
        sc_marino_pos(m, &x, &y);
        mm_put(x, y, m == app_sel ? HAL_VERDE : HAL_BLANCO);
    }
    /* solo se escriben las filas que cambian (la pantalla es lenta); si se movio la vista se repinta todo para borrar el rectangulo viejo */
    full = !mm_last_ok || mm_last_vx != app_view_ox || mm_last_vy != app_view_oy;
    for (cy = 0; cy < SC_MAPA_H; cy++) {
        const u32 *a = mm_workL + cy * 10, *b = mm_lastL + cy * 10;
        if (!full && a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3] && a[4] == b[4] &&
            a[5] == b[5] && a[6] == b[6] && a[7] == b[7] && a[8] == b[8] && a[9] == b[9]) continue;
        memcpy(fb + ((long)(MM_Y + cy * 2) << 7) + (MM_X >> 2) * 2, mm_work + cy * 40, 40);
        memcpy(fb + ((long)(MM_Y + cy * 2 + 1) << 7) + (MM_X >> 2) * 2, mm_work + cy * 40, 40);
        any = 1;
    }
    for (k = 0; k < SC_MAPA_N / 4; k++) mm_lastL[k] = mm_workL[k];
    mm_last_ok = 1; mm_last_vx = app_view_ox; mm_last_vy = app_view_oy;
    if (any || full) {                                                  /* rectangulo de la vista (las filas reescritas lo han borrado) */
        for (k = 0; k < 18; k++) {
            ui_px(MM_X + app_view_ox * 2 + k, MM_Y + app_view_oy * 2, HAL_BLANCO);
            ui_px(MM_X + app_view_ox * 2 + k, MM_Y + app_view_oy * 2 + 17, HAL_BLANCO);
            ui_px(MM_X + app_view_ox * 2, MM_Y + app_view_oy * 2 + k, HAL_BLANCO);
            ui_px(MM_X + app_view_ox * 2 + 17, MM_Y + app_view_oy * 2 + k, HAL_BLANCO);
        }
    }
    PF_END(1);
}

/* ------------------------------------------------------------------ retratos */
static int por_oculto;                          /* turno alien: retratos y marcador en negro hasta que por_paint los repinte */
static void por_draw(void)
{
    int i;
    if (por_oculto) return;
    cur_hide();
    PF_BEGIN();
    for (i = 0; i < 5; i++) {
        int m = app_view_grp * 5 + i, mx, my, col = (sc_marino_vivo(m) && !fuera(m) && m == app_sel) ? HAL_VERDE : HAL_NEGRO;
        /* marcador bajo el retrato: negro, y verde solo en el marino elegido (vivo y en juego); se repinta entero, no depende de lo que hubiera debajo.
         * Punto a punto: hal_rect solo admite x y ancho multiplos de 4 y MK_W no lo es. */
        for (my = 0; my < MK_H; my++)
            for (mx = 0; mx < MK_W; mx++) ui_px(POR_X + i * 16 + MK_DX + mx, MK_Y + my, col);
        if (!sc_marino_vivo(m)) {                 /* marino muerto: calavera (bank0:C663) */
            hal_rect(POR_X + i * 16, POR_Y, 16, 21, HAL_NEGRO);
            if (m / 5 < sc_st.n_grupos) comp_block(197, POR_X + i * 16, POR_Y, HAL_BLANCO);
        }
        else if (fuera(m)) {                      /* fuera de juego: retrato ensombrecido con un tramado de ajedrez */
            int x, y;
            for (y = 0; y < 21; y++)
                for (x = y & 1; x < 16; x += 2) ui_px(POR_X + i * 16 + x, POR_Y + y, HAL_NEGRO);
        }
    }
    PF_END(3);
}

/* ------------------------------------------------------------------ descubrimiento: puertas y escaner */
static void puertas_init(void)                    /* tras sc_juego_iniciar: lista de puertas cerradas; todo desconocido */
{
    int i;
    memset(dsc, 0, sizeof dsc); memset(ent_det, 0, sizeof ent_det); memset(ent_vis, 0, sizeof ent_vis); memset(scan_used, 0, sizeof scan_used);
    door_n = 0;
    for (i = 0; i < SC_MAPA_N && door_n < DOOR_MAX; i++)
        if (SC_ES_PUERTA(sc_mapa.celdas[i] & 0x7F) && sc_es_puerta(i % SC_MAPA_W, i / SC_MAPA_W)) door_idx[door_n++] = (u16)i;
}

static int celda_puerta(int idx)                  /* puerta cerrada de verdad (no las franjas 0x22 de la plataforma) */
{
    return SC_ES_PUERTA(sc_mapa.celdas[idx] & 0x7F) && sc_es_puerta(idx % SC_MAPA_W, idx / SC_MAPA_W);
}

/* nivel 1 = escaneada, 2 = vista; se ve en el radar (magenta) y en el tablero. Una puerta son 2 casillas contiguas: se descubren todas las de la puerta a la vez. */
static void puerta_descubre(int idx, int nivel)
{
    static const int dx[4] = { 0, 0, -1, 1 }, dy[4] = { -1, 1, 0, 0 };
    u16 pila[16];
    int n = 0, k, i, nx, ny;
    if (dsc[idx] >= nivel) return;
    pila[n++] = (u16)idx;
    while (n > 0) {
        i = pila[--n];
        if (dsc[i] >= nivel) continue;
        if (!dsc[i]) mm_put_b(mm_base, i % SC_MAPA_W, i / SC_MAPA_W, HAL_MAGENTA);          /* fondo del radar (si ya esta construido) */
        dsc[i] = (u8)nivel;
        for (k = 0; k < 4; k++) {
            nx = i % SC_MAPA_W + dx[k]; ny = i / SC_MAPA_W + dy[k];
            if (nx < 0 || ny < 0 || nx >= SC_MAPA_W || ny >= SC_MAPA_H) continue;
            if (n < 16 && dsc[SC_IDX(nx, ny)] < nivel && celda_puerta(SC_IDX(nx, ny))) pila[n++] = (u16)SC_IDX(nx, ny);
        }
    }
    view_dirty = 1; mm_dirty = 1;
}

/* linea directa (Bresenham) de (x0,y0) a (x1,y1): 1 si ninguna celda intermedia es muro, puerta o vacio (tile & 0x70) */
static int linea_libre(int x0, int y0, int x1, int y1)
{
    int dx = ab_i(x1 - x0), dy = ab_i(y1 - y0), sx = x1 > x0 ? 1 : -1, sy = y1 > y0 ? 1 : -1, err = dx - dy, e2;
    for (;;) {
        e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
        if (x0 == x1 && y0 == y1) return 1;
        if (sc_mapa.celdas[SC_IDX(x0, y0)] & 0x70) return 0;
    }
}

/* vision directa de las puertas: una puerta se ve si una celda vecina esta en la linea de vision de un marino. La vision es la del original (sc_vision =
 * bank0:94C4, 160 rayos Bresenham hasta el borde): sin limite de distancia, solo la cortan los muros y las puertas (que no marcan). Comun a los tres
 * equipos: la llamada la hace cualquier marino que se mueve o abre una puerta. */
static int desc_nuevo = 0;                  /* vision_en ha revelado un alien nuevo: quien llama hace sonar el aviso (tras el paso, que si no lo corta) */

static void vision_en(int x, int y)
{
    int i, idx, dx, dy, ax, ay;
    sc_vision(x, y);
    sc_revelar_vis();                                        /* lo que cae en la vision deja de ser blip tambien para la logica (si no, un blip tras una puerta recien abierta nunca pasaba a sprite: abrir la puerta no revelaba nada) */
    for (i = 0; i < SC_MAX_ENT; i++) {                       /* rocas, objetos y aliens: se ven (y se quedan vistos) si estan en la vision */
        const sc_entidad *e = &sc_ent[i];
        if (e->oculta == SC_ENT_LIBRE || ent_vis[i] || e->tipo < 1 || e->tipo > 9) continue;
        if (e->tipo <= 7 && e->oculta == 0) continue;                  /* alien aun oculto para la logica: nadie lo ha visto */
        if (sc_vis[SC_IDX(e->x, e->y)] || (e->tipo == 7 && (sc_vis[SC_IDX(e->x + 1, e->y)] || sc_vis[SC_IDX(e->x, e->y + 1)] || sc_vis[SC_IDX(e->x + 1, e->y + 1)])))
            { desc_nuevo = 1; ent_ver(i); view_dirty = 1; mm_dirty = 1; }
    }
    for (i = 0; i < door_n; i++) {
        idx = door_idx[i];
        if (dsc[idx] == 2 || !SC_ES_PUERTA(sc_mapa.celdas[idx] & 0x7F)) continue;
        ax = idx % SC_MAPA_W; ay = idx / SC_MAPA_W;
        if (ab_i(ax - x) <= 1 && ab_i(ay - y) <= 1) { puerta_descubre(idx, 2); continue; }      /* pegada al marino */
        if (linea_libre(x, y, ax, ay)) { puerta_descubre(idx, 2); continue; }                     /* linea directa hasta la puerta, sin muros en medio */
        for (dy = -1; dy <= 1; dy++)
            for (dx = -1; dx <= 1; dx++)
                if (ax + dx >= 0 && ax + dx < SC_MAPA_W && ay + dy >= 0 && ay + dy < SC_MAPA_H && sc_vis[SC_IDX(ax + dx, ay + dy)]) { puerta_descubre(idx, 2); dx = 2; dy = 2; }
    }
}

static void vision_puertas(int m)
{
    int x, y;
    if (m < 0 || !sc_marino_vivo(m)) return;
    sc_marino_pos(m, &x, &y);
    desc_nuevo = 0;
    vision_en(x, y);
    if (desc_nuevo) { desc_nuevo = 0; hal_snd_play(HAL_SND_DESCUBRE); }
}

static void anillo_px(int x, int y)
{
    if (x >= MM_X && x < MM_X + 80 && y >= MM_Y && y < MM_Y + 80) ui_px(x, y, HAL_VERDE);
}

static void anillo(int cx, int cy, int r)         /* circunferencia verde (punto medio) recortada al radar */
{
    int x = r, y = 0, d = 1 - r;
    while (x >= y) {
        anillo_px(cx + x, cy + y); anillo_px(cx - x, cy + y); anillo_px(cx + x, cy - y); anillo_px(cx - x, cy - y);
        anillo_px(cx + y, cy + x); anillo_px(cx - y, cy + x); anillo_px(cx + y, cy - x); anillo_px(cx - y, cy - x);
        y++;
        if (d < 0) d += 2 * y + 1; else { x--; d += 2 * (y - x) + 1; }
    }
}

static int en_disco(int dx, int dy)               /* dentro del disco del escaner (bank0:C84A: radio 11) */
{
    int ax = ab_i(dx), ay = ab_i(dy);
    return ay <= 10 && ax <= scan_w[ay];
}

/* Septimo boton (original bank0:C7C2): una vez por equipo y turno, con el marino fuera de la nave. Sonido 11, cuatro circulos verdes que crecen en el radar
 * (escalas 1/4, 1/2, 3/4 y 1 del radio 11) y, en ese disco, las puertas pasan a conocerse (magenta) y las entidades ocultas se detectan (blips). */
static void escaner(void)
{
    int m = app_sel, g, mx, my, s, i, dx, dy, n = 0;
    if (m < 0 || !sc_marino_vivo(m)) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_SELECCIONA_MARINO)); return; }
    g = m / 5;
    if (scan_used[g]) { msg(TXT(TX_ESCANER_USADO)); return; }                 /* original: RET NZ, sin sonido */
    if (sc_mr[m].en_nave) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_NO_EN_NAVE)); return; }
    scan_used[g] = 1;
    sc_marino_pos(m, &mx, &my);
    cur_hide();
    hal_snd_play(HAL_SND_ESCANER);
    for (s = 1; s <= 4; s++) {
        mm_last_ok = 0; mm_draw();                                       /* radar sin los anillos anteriores */
        cur_hide();
        anillo(MM_X + mx * 2 + 1, MM_Y + my * 2 + 1, 22 * s / 4);
        ui_wait(4);
    }
    for (i = 0; i < door_n; i++) {
        dx = (int)(door_idx[i] % SC_MAPA_W) - mx; dy = (int)(door_idx[i] / SC_MAPA_W) - my;
        if (SC_ES_PUERTA(sc_mapa.celdas[door_idx[i]] & 0x7F) && en_disco(dx, dy)) puerta_descubre(door_idx[i], 1);
    }
    for (i = 0; i < SC_MAX_ENT; i++) {
        const sc_entidad *e = &sc_ent[i];
        if (e->oculta == SC_ENT_LIBRE || ent_det[i]) continue;
        if (en_disco(e->x - mx, e->y - my) && ent_estado(i) == 0) { ent_det[i] = 1; n++; }
    }
    mm_last_ok = 0; mm_dirty = 1; view_dirty = 1;
    msg(n ? TXT(TX_BLIPS_DETECTADOS) : TXT(TX_SIN_BLIPS));
}

/* ------------------------------------------------------------------ seleccion y acciones */
static void sel_refresh(void)
{
    int x, y;
    reach_ok = 0;
    view_dirty = 1;
    PF_BEGIN();
    if (app_sel >= 0 && sc_marino_vivo(app_sel)) {
        const sc_mrt *r = &sc_mr[app_sel];
        sc_marino_pos(app_sel, &x, &y);
        if (r->movs > 0 && (!r->en_nave || sc_st.primer_turno)) {
            sc_alcance_marino(x, y, r->pm);                       /* rampas, por encima de otros marinos y atravesando puertas */
            memcpy(reach, sc_dist, SC_MAPA_N);
            reach_ok = 1;
#ifdef APP_DEBUG
            fprintf(stderr, "reach sel=%d (%d,%d) pm=%d\n", app_sel, x, y, (int)r->pm);
#endif
        }
    }
    PF_END(5);
}

static void select_marino(int m)
{
    int x, y, igual = (m == app_sel);
    app_sel = m;
    app_mode = M_AUTO;
    if (m >= 0) {
        app_view_grp = m / 5;
        sc_marino_pos(m, &x, &y);
        reach_ok = 0;                         /* sin marcas del marino anterior mientras la vista se desplaza */
        if (igual) view_goto(x, y);                       /* solo si ya estaba elegido: scroll suave hasta centrarlo */
    }
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1;      /* el punto verde del radar sigue al marino elegido */
}

static void por_paint(int g)                    /* retratos del equipo: un juego por capitulo (rojo, amarillo, azul); el 1o es el comandante */
{
    static const u8 tinta[3] = { HAL_ROJO, HAL_AMARILLO, HAL_AZUL };
    int i, cp = sc_grp[g].capitulo;
    cp = cp >= 1 && cp <= 3 ? cp - 1 : 0;
    por_oculto = 0;
    for (i = 0; i < 5; i++) {
        ui_clear(POR_X + i * 16, POR_Y, 16, 21, HAL_NEGRO);
        comp_block(i == 0 ? 195 : 196, POR_X + i * 16, POR_Y, tinta[cp]);
    }
    por_draw();                                 /* calaveras, fuera de juego y difuminado ya, antes de que la vista haga scroll */
}

static int primer_vivo_g(int g)
{
    int m;
    for (m = g * 5; m < g * 5 + 5; m++) if (sc_marino_vivo(m) && !fuera(m)) return m;
    return -1;
}

/* Cambio de equipo (original bank0:829C-82D5 y 82D2): el radar se vacia y en 6 cuadros se llena de nieve (cada cuadro: HALT + efecto de sonido 0 + lineas
 * con 10 bytes de ROM aleatorios; llevan nieve las lineas con ((79-n) & 15) < C, C = 0, 1, 3, 6, 10, 16); despues se vacia otra vez y el radar se redibuja. */
static u32 snow_tab_l[256];
static int snow_ok = 0;
static u32 snow_rs = 0x2468ACEUL;

static void radar_nieve(void)
{
    static const u8 cc[6] = { 0, 1, 3, 6, 10, 16 };
    int k;
    u8 *dst;
    if (!snow_ok) { snow_tab_init((u8 *)snow_tab_l); snow_ok = 1; }
    cur_hide();
    (void)hal_rect(MM_X, MM_Y, 80, 80, HAL_NEGRO);
    dst = hal_fb() + ((long)MM_Y << 7) + (MM_X >> 2) * 2;
    for (k = 0; k < 6; k++) {
        ui_wait(1);
        hal_snd_play(HAL_SND_ESTATICA);
        snow_rs = snow_rs * 1103515245UL + 12345UL;
        SNOW(dst, fx_noise((long)((snow_rs >> 12) & 0xFFCUL)), cc[k], (const u8 *)snow_tab_l);
        hal_present();
    }
    ui_wait(1);
    (void)hal_rect(MM_X, MM_Y, 80, 80, HAL_NEGRO);
    mm_last_ok = 0;                                     /* el radar se repinta entero (lo ha borrado la nieve) */
    mm_dirty = 1;
}

/* Ficha de un enemigo (clic sin accion activa, mientras se mantiene el boton): el radar se llena de nieve y muestra el sprite 3D del alien revelado con su nombre
 * debajo, o el hueco vacio y SIN IDENTIFICAR si solo es un blip; al soltar, nieve otra vez y vuelve el radar. */
static void ficha_enemigo(int k, int est)
{
    const sc_entidad *e = &sc_ent[k];
    const char *t;
    radar_nieve();
    mm_dirty = 0;                                         /* el radar no se repinta mientras se mantiene la ficha */
    cur_hide();
    if (est == 2) {
        int ren = e->pad >= 0x11 && e->pad <= 0x13 ? e->pad - 0x10 : 0;
        (void)iso_unidad_dibujar(e->tipo, ent_ori[k], ren, MM_X, MM_Y, 80, 66);
        t = sc_txt_alien[e->tipo];
        nombre_pq(MM_X + (80 - 5 * (int)strlen(t)) / 2, MM_Y + 70, t, HAL_BLANCO);
    } else {
        t = TXT(TX_SIN_IDENTIFICAR);
        nombre_pq(MM_X + (80 - 5 * (int)strlen(t)) / 2, MM_Y + 70, t, HAL_ROJO);
    }
    hal_present();
#ifndef APP_BOT
    {
        hal_in in;
        for (;;) {
            ui_begin(&in);
            if (!(in.buttons & HAL_B_LEFT)) { ui_end(&in); break; }
            ui_end(&in);
        }
    }
#endif
    radar_nieve();
}

static int sel_inicial(int g)                   /* marino con el que empieza el turno: ninguno (las ordenes y el Bio-Escaner se usan antes de elegir marino) */
{
#ifndef APP_BOT
    (void)g;
    return -1;
#else
    return primer_vivo_g(g);
#endif
}

static void scroll_primero(int g)               /* la vista se desplaza hasta el primer marino vivo del equipo sin seleccionarlo */
{
    int m = primer_vivo_g(g), x, y;
    if (m < 0) return;
    sc_marino_pos(m, &x, &y);
    reach_ok = 0;
    view_goto(x, y);
}

static void equipo_activo(int g)
{
    radar_nieve();
    turno_grp = g; app_view_grp = g;
    por_paint(g);
    select_marino(sel_inicial(g));
    if (app_sel < 0) scroll_primero(g);
    por_dirty = 1;
    msg(grp_corto(sc_grp[g].capitulo >= 1 && sc_grp[g].capitulo <= 3 ? sc_grp[g].capitulo - 1 : 0));
}

static int primer_vivo(void)
{
    int m;
    for (m = 0; m < SC_NUM_MARINOS; m++)
        if (sc_marino_vivo(m) && (sc_mr[m].movs > 0 || sc_mr[m].disparos > 0) && !(sc_mr[m].en_nave && !sc_st.primer_turno)) return m;
    for (m = 0; m < SC_NUM_MARINOS; m++) if (sc_marino_vivo(m) && !fuera(m)) return m;
    return -1;
}

static const char *errmsg(int e)
{
    switch (e) {
    case SC_E_FIN: return TXT(TX_ERR_FIN);
    case SC_E_MARINO: return TXT(TX_ERR_MARINO);
    case SC_E_NAVE: return TXT(TX_ERR_NAVE);
    case SC_E_SINACCION: return TXT(TX_ERR_SINACCION);
    case SC_E_ARMA: return TXT(TX_ERR_ARMA);
    case SC_E_AVERIA: return TXT(TX_ERR_AVERIA);
    case SC_E_OBJETIVO: return TXT(TX_ERR_OBJETIVO);
    case SC_E_ALCANCE: return TXT(TX_ERR_ALCANCE);
    case SC_E_CARTA: return TXT(TX_ERR_CARTA);
    case SC_E_RESTO: return TXT(TX_GAT_POCO);
    }
    return TXT(TX_ERROR);
}

/* instantanea para dar feedback tras un disparo / melee */
static void snap(int *vivos, int *obj, int *vida, int *mar)
{
    int i, v = 0, o = 0, s = 0;
    for (i = 0; i < SC_MAX_ENT; i++) {
        const sc_entidad *e = &sc_ent[i];
        if (e->oculta == SC_ENT_LIBRE) continue;
        if (e->tipo == 9) o++; else if (e->tipo >= 1 && e->tipo <= 7) v++;
        s += e->estado;
    }
    *vivos = v; *obj = o; *vida = s; *mar = sc_marinos_vivos();
}

#define A_MOVER 1
#define A_DISPARAR 2
#define A_MELEE 3
#define A_PUERTA 4
#define A_ESCAN 5

static void feedback(int a, int v0, int o0, int s0, int m0)
{
    int v1, o1, s1, m1;
    snap(&v1, &o1, &s1, &m1);
    if (a == A_DISPARAR) hal_snd_play(m1 < m0 || v1 < v0 ? HAL_SND_MUERTE : s1 != s0 ? HAL_SND_IMPACTO : HAL_SND_DISPARO);   /* T015 */
    else if (a == A_MELEE) hal_snd_play(m1 < m0 || v1 < v0 ? HAL_SND_MUERTE : HAL_SND_MELEE);
    else if (a == A_PUERTA) hal_snd_play(HAL_SND_ABRIR);
    if (a == A_MOVER) { msg(sc_mr[app_sel].lleva_obj ? TXT(TX_OBJETO_RECOGIDO) : TXT(TX_MOVIDO)); return; }
    if (a == A_PUERTA) { msg(TXT(TX_PUERTA_ABIERTA)); return; }
    if (a == A_ESCAN) { msg(TXT(TX_BLIP_REVELADO)); return; }
    if (m1 < m0) msg(TXT(TX_MARINO_CAIDO));
    else if (v1 < v0) msg(v0 - v1 > 1 ? TXT(TX_ALIENS_ELIM) : TXT(TX_ALIEN_ELIM));
    else if (o1 < o0) msg(TXT(TX_OBJETIVO_DESTRUIDO));
    else if (s1 != s0) msg(TXT(TX_IMPACTO));
    else msg(TXT(TX_SIN_EFECTO));
}

static int game_over = 0;

static void post_action(void)
{
    int x, y;
    if (app_sel >= 0 && !sc_marino_vivo(app_sel)) app_sel = primer_vivo();
    if (app_sel >= 0) {
        sc_marino_pos(app_sel, &x, &y);
        if (x < app_view_ox || x >= app_view_ox + VC || y < app_view_oy || y >= app_view_oy + VC) view_center(x, y);
        app_view_grp = app_sel / 5;
    }
    {   int k;                                     /* la accion de un marino (baja, puerta abierta...) cambia lo que ven los demas: se recalcula para todos; el elegido el ultimo (deja su sc_vis) */
        for (k = 0; k < SC_NUM_MARINOS; k++) if (k != app_sel && !fuera(k)) vision_puertas(k);
        vision_puertas(app_sel);                   /* lo que ve cualquier marino lo ven los tres equipos; la vision no depende de hacia donde mire */
    }
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1;
    app_mode = M_AUTO;
    if (sc_st.fin) game_over = 1;
}

/* puerta cerrada junto al marino m (4 vecinas); 1 si hay y deja su celda */
static int puerta_ady(int m, int *px, int *py)
{
    static const int dx[4] = { 0, 0, -1, 1 }, dy[4] = { -1, 1, 0, 0 };
    int x, y, k, nx, ny;
    if (m < 0 || !sc_marino_vivo(m)) return 0;
    sc_marino_pos(m, &x, &y);
    for (k = 0; k < 4; k++) {
        nx = x + dx[k]; ny = y + dy[k];
        if (nx < 0 || ny < 0 || nx >= SC_MAPA_W || ny >= SC_MAPA_H) continue;
        if (sc_es_puerta(nx, ny)) { *px = nx; *py = ny; return 1; }
    }
    return 0;
}

/* Movimiento casilla a casilla: el marino ya se ha movido en la logica; se repasa la ruta (de la tabla de alcance anterior) dibujandolo en cada
 * casilla con un sonido por paso, y al final se repinta la vista. */
static int ruta(int tx, int ty, int *px, int *py)
{
    static const int dx[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, dy[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    int n = 0, d, k, nx, ny, x = tx, y = ty, i, t;
    if (!reach_ok || reach[SC_IDX(tx, ty)] == SC_DIST_NO) return 0;
    d = reach[SC_IDX(tx, ty)];
    while (d > 0 && n < 40) {
        px[n] = x; py[n] = y; n++;
        for (k = 0; k < 8; k++) {
            nx = x + dx[k]; ny = y + dy[k];
            if (nx < 0 || ny < 0 || nx >= SC_MAPA_W || ny >= SC_MAPA_H) continue;
            if (reach[SC_IDX(nx, ny)] == d - 1) { x = nx; y = ny; break; }
        }
        if (k == 8) return 0;
        d--;
    }
    for (i = 0, t = n - 1; i < t; i++, t--) { k = px[i]; px[i] = px[t]; px[t] = k; k = py[i]; py[i] = py[t]; py[t] = k; }
    return n;
}

static int tile_de(int x, int y)
{
    int idx = SC_IDX(x, y);
    return sc_rampa[idx] ? NAVE_TILE + (sc_zona[idx] ? sc_zona[idx] - 1 : 0) : (sc_mapa.celdas[idx] & 0x7F);
}

static int pdoor = 0;                           /* la ruta animada viene de sc_mover_puertas (sc_ruta_p valido) */
static u8 dr_pre[SC_MAPA_N];                    /* mapa antes de sc_mover_puertas: la logica abre las puertas de golpe, la animacion las abre al llegar */
static u8 dr_ch[SC_MAPA_N];                     /* 1 = celda de puerta que la logica abrio en ese movimiento */
static int dr_n = 0;                            /* cuantas */

/* abre (a la vista) la puerta de la celda idx y las casillas de puerta contiguas que la logica abrio con ella */
static void dr_abrir(int idx)
{
    static const int ddx[4] = { 0, 0, -1, 1 }, ddy[4] = { -1, 1, 0, 0 };
    int k, nx, ny;
    sc_mapa.celdas[idx] = 0x03;
    for (k = 0; k < 4; k++) {
        nx = idx % SC_MAPA_W + ddx[k]; ny = idx / SC_MAPA_W + ddy[k];
        if (nx < 0 || ny < 0 || nx >= SC_MAPA_W || ny >= SC_MAPA_H) continue;
        if (dr_ch[SC_IDX(nx, ny)] && sc_mapa.celdas[SC_IDX(nx, ny)] != 0x03) dr_abrir(SC_IDX(nx, ny));
    }
}

static void iso_set(int on);
static int pide_3d(void);

/* Un paso de la animacion de caminar. 2D: se borra la casilla anterior y se pinta el marino en la nueva. 3D (se mantiene el boton derecho): la vista iso con el marino en el paso;
 * si el jugador suelta o pulsa el boton a mitad del camino, se cambia de vista sin cortar la animacion. */
static void mover_paso(int m, int px, int py, int fx, int fy, int g, int primero)
{
    int sx, sy;
    iso_set(pide_3d());
    if (iso_mode) {
        iso_anim_m = m; iso_anim_x = fx; iso_anim_y = fy; mar_ori[m] = (u8)g;
        if (!primero) {                                          /* como el Spectrum (bank0:CAE0): en cada casilla, dos poses de marcha (pose + 8, pose + 16) antes de quedar de pie */
            for (iso_anim_f = 1; iso_anim_f <= 2 && iso_mode; iso_anim_f++) {
                hal_snd_play(HAL_SND_PASO);                      /* un paso de sonido por cada pose de marcha */
                iso_anim_x = px; iso_anim_y = py;                /* ... todavia en la casilla de origen */
                view_dirty = 1; view_draw();
                ui_wait(3);
                iso_anim_x = fx; iso_anim_y = fy;
            }
            iso_anim_f = 0;
            hal_snd_play(HAL_SND_PASO);                          /* tercer paso: llega de pie a la casilla */
        }
        view_dirty = 1; view_draw();
        iso_anim_m = -1; iso_anim_f = 0;
        return;
    }
    if (!primero) hal_snd_play(HAL_SND_PASO);                    /* 2D: un paso por casilla */
    cur_hide();
    if (view_dirty) view_draw();                                 /* acaba de volver del 3D (iso_set invalida) o la vision cambio: se repinta el tablero entero */
    if (!primero && view_xy(px, py, &sx, &sy)) {                  /* al dejar la casilla se repinta lo que habia debajo: otro marino al que se atraveso */
        int o = sc_occ[SC_IDX(px, py)];
        u32 sg = (u32)tile_de(px, py);
        if (o >= 1 && o <= SC_NUM_MARINOS && o - 1 != m && sc_marino_vivo(o - 1)) sg |= (u32)(SPR_KEY(mar_fila[o - 1], mar_ori[o - 1]) + 1) << 8;
        cell_draw(sx, sy, sg);
    }
    if (view_xy(fx, fy, &sx, &sy)) cell_draw(sx, sy, (u32)tile_de(fx, fy) | ((u32)(SPR_KEY(mar_fila[m], g) + 1) << 8) | (4UL << 16));
}

static void mover_anim(int m, const int *px, const int *py, int n, int x0, int y0)
{
    int i, fx = x0, fy = y0, g, ex, ey, ei;
    u8 eocc;
    sc_marino_pos(m, &ex, &ey);                                  /* el marino ya esta en su casilla final: su ocupacion no debe tapar la vision desde los pasos intermedios */
    ei = SC_IDX(ex, ey);
    g = ori_de(px[0] - fx, py[0] - fy);
    mover_paso(m, fx, fy, fx, fy, g, 1);
    ui_wait(5);
    for (i = 0; i < n; i++) {
        int ox = fx, oy = fy;
        g = ori_de(px[i] - fx, py[i] - fy);
        if (pdoor && dr_n > 0 && i < sc_ruta_n && sc_ruta_p[i]) {   /* llega junto a la puerta: suena, se redibuja abierta y luego entra en su casilla */
            dr_abrir(SC_IDX(px[i], py[i]));
            hal_snd_play(HAL_SND_ABRIR);
            view_dirty = 1;
            mover_paso(m, fx, fy, fx, fy, g, 1);
            ui_wait(8);
        }
        fx = px[i]; fy = py[i];
        eocc = sc_occ[ei]; if (ei != SC_IDX(fx, fy)) sc_occ[ei] = 0;
        desc_nuevo = 0;
        vision_en(fx, fy); view_dirty = 1;
        sc_occ[ei] = eocc;                                       /* la vision se calcula en cada paso (el tablero se repinta entero solo si hace falta: view_draw) */
        mover_paso(m, ox, oy, fx, fy, g, 0);
        if (desc_nuevo) { desc_nuevo = 0; hal_snd_play(HAL_SND_DESCUBRE); ui_wait(8); }     /* aparece un alien / blip a mitad del movimiento */
        ui_wait(5);
    }
    for (i = 0; i < SC_MAPA_N && dr_n > 0; i++) if (dr_ch[i]) sc_mapa.celdas[i] = 0x03;      /* estado final de la logica */
    dr_n = 0;
    if (n > 0) {                                                 /* queda mirando hacia su ultimo paso (no hacia el desplazamiento neto desde el origen) */
        int ex, ey;
        sc_marino_pos(m, &ex, &ey);
        mar_ori[m] = (u8)g; mar_px[m] = (u8)ex; mar_py[m] = (u8)ey;
    }
}

/* Explosion de las bajas en la vista 3D (original bank0:D478 aliens / D3F4 marinos): la vista se centra en la baja y su celda pasa por los registros graficos
 * de explosion 0x27, 0x28, 0x29, 0x27 y 0 (alien) o 0x28, 0x29, 0x27 y 0 (marino), redibujando la vista en cada uno (rutina D4EA). Sonido 9 (10 el Acorazado),
 * antes el 16 en los marinos. Solo con la vista 3D activa. */
static void bajas_anim(void)
{
    static const u8 sq_a[5] = { 0x27, 0x28, 0x29, 0x27, 0 }, sq_m[4] = { 0x28, 0x29, 0x27, 0 };
    int i, k, n, ox = app_view_ox, oy = app_view_oy, cx, cy;
    if (sc_baja_n <= 0) return;
    if (sc_st.fin || !pide_3d()) { sc_baja_n = 0; return; }
    iso_set(1);
    if (!iso_mode) { sc_baja_n = 0; return; }
    n = sc_baja_n; sc_baja_n = 0;
    for (i = 0; i < n; i++) {
        const u8 *sq = sc_baja_k[i] == 2 ? sq_m : sq_a;
        int ns = sc_baja_k[i] == 2 ? 4 : 5;
        cx = sc_baja_x[i]; cy = sc_baja_y[i];
        view_center(cx, cy);
        if (sc_baja_k[i] == 2) { hal_snd_play(16); ui_wait(1); }
        hal_snd_play(sc_baja_k[i] == 1 ? 10 : 9);
        for (k = 0; k < ns; k++) {
            expl_x = cx; expl_y = cy; expl_v = sq[k];
            view_dirty = 1; view_invalidate(); view_draw();
            ui_wait(1);
        }
        expl_x = -1;
    }
    app_view_ox = ox; app_view_oy = oy;
    view_invalidate();
    iso_set(0);
    view_dirty = 1;
}

/* ------------------------------------------------------------------ dados de combate (bank2:95D4)
 * Como el original: el radar se vacia con nieve y muestra los dados ligeros (verde, hasta 8 en dos filas de 4; en la practica <=3) y pesados (rojo, hasta 4):
 * 8 rondas de 4 cuadros con caras al azar, luego los valores finales y la suma. Un dado de relanzado (carta) se vuelve a tirar tras una pausa
 * (RELANZAR PUNTOS; la eleccion del dado es automatica: el primero que salio 0). Caras = bloques 208..211 de ui.bin (gfx C800..C866, valor 0..3).
 * El azar de la animacion es propio: no toca el de la logica. */
static u32 dado_rs = 0x1357BDFUL;
static int dado_rnd(int n) { dado_rs = dado_rs * 1103515245UL + 12345UL; return (int)((dado_rs >> 16) % (u32)n); }

#define DD_X(i) (MM_X + ((i) & 3) * 20)                    /* X multiplo de 4: hal_rect (ui_clear) rechaza en silencio las demas y la cara anterior no se borraba */
#define DD_YA(i) (MM_Y + 11 + ((i) >> 2) * 21)            /* las caras (bloques 208..211) miden 16x21 */
#define DD_YD (MM_Y + 44)
#define DD_W 16
#define DD_H 21

static void dado_cara(int x, int y, int v, int ink)
{
    ui_clear(x, y, DD_W, DD_H, HAL_NEGRO);
    comp_block(208 + (v & 3), x, y, ink);
}

static void dados_txt(const char *s)                 /* linea de resultado bajo los dados (hasta 10 caracteres) */
{
    ui_clear(MM_X, MM_Y + 69, 80, 10, HAL_NEGRO);
    ui_text(MM_X + (80 - 8 * (int)strlen(s)) / 2, MM_Y + 70, s, HAL_AMARILLO, HAL_NEGRO);
}

static void dados_num(int n)
{
    char b[12];
    sprintf(b, "%d", n);
    dados_txt(b);
}

static int dado_ya = 0;                              /* el gancho de relanzado ya abrio el panel de la primera tirada */
static const char *dado_cap = (const char *)0;       /* rotulo de la tirada del gancho: DISPARO o ATAQUE (cuerpo a cuerpo) */

/* abre el panel y anima la tirada r (nieve, rotulo, 8 rondas y valores finales; un dado relanzado se muestra con su valor anterior) */
static void dados_abrir(const sc_tirada_info *r, const char *cap)
{
    int i, k;
    cur_hide();
    radar_nieve();
    mm_dirty = 0; mm_last_ok = 0;
    nombre_pq(MM_X + (80 - 5 * (int)strlen(cap)) / 2, MM_Y + 2, cap, HAL_BLANCO);
    hal_snd_play(HAL_SND_DADO);                                     /* sonido propio de la tirada de dados */
    for (k = 0; k < 8; k++) {                                       /* animacion: caras al azar */
        ui_wait(4);
        for (i = 0; i < r->nl; i++) dado_cara(DD_X(i), DD_YA(i), dado_rnd(3), HAL_VERDE);
        for (i = 0; i < r->np; i++) dado_cara(DD_X(i), DD_YD, dado_rnd(4), HAL_ROJO);
    }
    ui_wait(4);
    for (i = 0; i < r->nl; i++) dado_cara(DD_X(i), DD_YA(i), (r->rel == 1 && r->ri == i) ? r->antes : r->vl[i], HAL_VERDE);
    for (i = 0; i < r->np; i++) dado_cara(DD_X(i), DD_YD, (r->rel == 2 && r->ri == i) ? r->antes : r->vp[i], HAL_ROJO);
}

/* el dado relanzado vuelve a tirarse (r->rel != 0) y queda su valor final */
static void dados_reroll(const sc_tirada_info *r)
{
    int k, v, ex, ey, ink;
    v = r->rel == 1 ? r->vl[r->ri] : r->vp[r->ri];
    ex = DD_X(r->ri); ey = r->rel == 1 ? DD_YA(r->ri) : DD_YD; ink = r->rel == 1 ? HAL_VERDE : HAL_ROJO;
    msg(TXT(TX_RELANZADO));
    hal_snd_play(HAL_SND_DADO);
    for (k = 0; k < 5; k++) { ui_wait(4); dado_cara(ex, ey, dado_rnd(r->rel == 1 ? 3 : 4), ink); }
    ui_wait(4);
    dado_cara(ex, ey, v, ink);
}

static void dados_mostrar(const sc_tirada_info *r, const char *cap)
{
    dados_abrir(r, cap);
    if (r->rel) {                                                   /* relanzado automatico (sin gancho): pausa y se tira */
        dados_num(r->tot - (r->rel == 1 ? r->vl[r->ri] : r->vp[r->ri]) + r->antes);
        msg(TXT(TX_RELANZADO));
        ui_wait(20);
        dados_reroll(r);
    }
    dados_num(r->tot);
}

/* Relanzado como el original (bank2:9743): tras ver la tirada, TXT(TX_RELANZAR_PUNTOS): un clic en un dado lo vuelve a tirar; cualquier otro clic o tecla lo deja.
 * Devuelve 0..7 (ataque), 8..11 (defensa) o -1. */
static int dado_hook(const sc_tirada_info *t)
{
    int i, c = -1;
    hal_in in;
    dados_abrir(t, dado_cap ? dado_cap : TXT(TX_DISPARO));
    dados_num(t->tot);
    dado_ya = 1;
    msg(TXT(TX_RELANZAR_PUNTOS));
    nombre_pq(MM_X + 12, MM_Y + 2, TXT(TX_RELANZAR), HAL_AMARILLO);
    ui_warp(MM_X + 40, MM_Y + 40);
    ui_release();
    for (;;) {
        ui_begin(&in);
        if (CLICK_L(&in) || (in.keys_new & (HAL_K_ENTER | HAL_K_ESC)) || (in.clicked & ~HAL_B_LEFT)) {
            if (CLICK_L(&in)) {
                for (i = 0; i < t->nl && c < 0; i++) if (ui_in(&in, DD_X(i), DD_YA(i), DD_X(i) + DD_W, DD_YA(i) + DD_H)) c = i;
                for (i = 0; i < t->np && c < 0; i++) if (ui_in(&in, DD_X(i), DD_YD, DD_X(i) + DD_W, DD_YD + DD_H)) c = 8 + i;
            }
            ui_end(&in);
            break;
        }
        ui_end(&in);
    }
    ui_release();
    ui_clear(MM_X, MM_Y + 2, 80, 8, HAL_NEGRO);
    nombre_pq(MM_X + 17, MM_Y + 2, dado_cap ? dado_cap : TXT(TX_DISPARO), HAL_BLANCO);
    return c;
}

#ifndef APP_BOT
/* IF Arma Combinada: el comandante con el bolter pesado (arma 9) elige al disparar entre el bolter pesado y la pistola de plasma. Menu en el radar con los dos
 * dibujos de arma (el nombre sale en la zona de mensajes); devuelve 0 = bolter pesado, 1 = pistola de plasma, -1 = cancelado. */
#define CB_X (MM_X + 14)
#define CB_Y(i) (MM_Y + 8 + (i) * 36)
static void radar_restaurar(void)
{
    radar_nieve();
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1;
}

static int arma_menu(void)
{
    static const int key[2] = { 185, 183 };
    hal_in in;
    int i, h, ho = -2, c = -1;
    cur_hide();
    radar_nieve();
    mm_dirty = 0; mm_last_ok = 0;
    for (i = 0; i < 2; i++) comp_block(key[i], CB_X, CB_Y(i), HAL_CIAN);
    msg(TXT(TX_ELIGE_ARMA));
    ui_warp(MM_X + 40, MM_Y + 40);
    ui_release();
    for (;;) {
        ui_begin(&in);
        h = -1;
        for (i = 0; i < 2; i++) if (ui_in(&in, CB_X, CB_Y(i), CB_X + 52, CB_Y(i) + 33)) h = i;
        if (h != ho) { ho = h; if (h >= 0) msg(h ? TXT(TX_PISTOLA_PLASMA) : TXT(TX_BOLTER_PESADO)); }
        if (CLICK_L(&in) && h >= 0) { c = h; ui_end(&in); break; }
        if ((in.clicked & HAL_B_RIGHT) || (in.keys_new & HAL_K_ESC)) { ui_end(&in); break; }
        ui_end(&in);
    }
    ui_release();
    radar_restaurar();
    return c;
}
#endif

/* tras un disparo / melee del jugador: muestra las tiradas registradas por la logica (melee: ataque del marino, defensa del alien y diferencia) */
static void dados_accion(int melee)
{
    int n = sc_roll_n;
    if (n <= 0) return;
    if (dado_ya) {                                                  /* el gancho ya mostro la tirada: queda el dado relanzado */
        if (sc_roll[0].rel) dados_reroll(&sc_roll[0]);
        dados_num(sc_roll[0].tot);
        dado_ya = 0;
    } else dados_mostrar(&sc_roll[0], melee ? TXT(TX_ATAQUE) : TXT(TX_DISPARO));
    ui_wait(30);
    if (n > 1) {
        char b[16];
        int a = sc_roll[0].tot, d = sc_roll[1].tot;
        dados_mostrar(&sc_roll[1], TXT(TX_DEFENSA));
        ui_wait(20);
        sprintf(b, "%d-%d=%d", a, d, a > d ? a - d : 0);
        dados_txt(b);
        ui_wait(30);
    }
    ui_wait(10);
    radar_nieve();
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1;
}

static int confirmar_pesada(int m);
static void pesada_elegida(int m);

static void do_cell(int cx, int cy)
{
    int pxs[40], pys[40], npath = 0;
    int idx = SC_IDX(cx, cy), o = sc_occ[idx], m = app_sel, a = 0, e, k, mx = 0, my = 0, v0, o0, s0, m0, modo = 0;
    if (app_desp) { view_center(cx, cy); view_invalidate(); return; }      /* desplazar: la celda elegida pasa al centro */
    if (app_mode == M_PESADA) {                               /* ARMA PESADA: el clic elige al marino (si no es un marino, se sigue esperando) */
        if (o >= 1 && o <= SC_NUM_MARINOS) pesada_elegida(o - 1);
        else { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_ELIGE_PESADO)); }
        return;
    }
    if (o >= 1 && o <= SC_NUM_MARINOS && app_mode == M_DISPARAR && sc_gatling_resto(app_sel) > 0 && (o - 1) / 5 == turno_grp && o - 1 != app_sel) {
        sc_gatling_cancelar(); app_mode = M_AUTO;                /* canon de asalto: elegir otro marino cierra el reparto */
    }
    if (o >= 1 && o <= SC_NUM_MARINOS && (app_mode == M_AUTO || app_mode == M_MOVER)) {
        if ((o - 1) / 5 != turno_grp) { msg(TXT(TX_OTRO_EQUIPO)); return; }
        if (fuera(o - 1)) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_FUERA_JUEGO)); return; }
        if (sc_marino_vivo(o - 1)) { sc_escan_bloquear(turno_grp); select_marino(o - 1); msg(TXT(TX_MARINO_SELECC)); }     /* al cambiar de marino se pierde el boton elegido */
        return;
    }
    if (app_mode == M_ESCAN) {                                 /* Bio-Escaner: no hace falta marino elegido; hasta 3 blips por turno */
        e = sc_escanear(turno_grp, cx, cy);
        if (e != SC_OK) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_ELIGE_UN_BLIP)); app_mode = M_AUTO; return; }
        if (o >= 0x40) ent_ver(o - 0x40);
        hal_snd_play(HAL_SND_MENU);
        post_action();
        view_dirty = 1;
        msg(TXT(TX_BLIP_REVELADO));
        if (escan_pend(turno_grp)) app_mode = M_ESCAN;
        return;
    }
#ifndef APP_BOT
    if (app_mode == M_AUTO && o >= 0x40) {                     /* sin accion activa: un clic en un enemigo (o un blip) muestra su ficha en el radar mientras se mantiene */
        int ek = o - 0x40, est = ent_estado(ek);
        if (est == 1 || (est == 2 && sc_ent[ek].tipo >= 1 && sc_ent[ek].tipo <= 7)) { ficha_enemigo(ek, est); return; }
    }
#endif
    if (m < 0 || !sc_marino_vivo(m)) { msg(TXT(TX_SELECCIONA_MARINO)); return; }
    sc_marino_pos(m, &mx, &my);
    switch (app_mode) {
    case M_MOVER: a = A_MOVER; break;
    case M_DISPARAR: a = A_DISPARAR; break;
    case M_MELEE: a = A_MELEE; break;
    case M_PUERTA: a = A_PUERTA; break;
    case M_ESCAN: a = A_ESCAN; break;
    default:
        if (o >= 0x40) {                                    /* un clic en un alien o una roca NO dispara: hay que elegir antes el boton de disparo (o de melee) */
            if (ent_estado(o - 0x40) != 0) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_PULSA_DISPARO)); }
            else msg(TXT(TX_PULSA_MOVER));
            return;
        } else if (sc_es_puerta(cx, cy)) a = A_PUERTA;
        else { msg(TXT(TX_PULSA_MOVER)); return; }                  /* sin el boton de mover no se camina */
    }
#ifndef APP_BOT
    if (a == A_DISPARAR && m % 5 == 0 && sc_grp[m / 5].marinos[0].arma == 9 && (sc_grp[m / 5].c.eq & SC_EQ_COMBINADA)) {
        modo = arma_menu();                                   /* Arma Combinada: bolter pesado o pistola de plasma */
        if (modo < 0) { msg(TXT(TX_DISPARO_CANCELADO)); app_mode = M_AUTO; return; }
    }
#endif
    snap(&v0, &o0, &s0, &m0);
    sc_baja_n = 0;
    PF_BEGIN();
    switch (a) {
    case A_MOVER:
        npath = ruta(cx, cy, pxs, pys); pdoor = 0;
        e = sc_mover(m, cx, cy);
        if (e == SC_E_ALCANCE) {                                   /* al otro lado de una puerta: camina hasta ella, la abre y sigue */
            memcpy(dr_pre, sc_mapa.celdas, SC_MAPA_N);
            e = sc_mover_puertas(m, cx, cy);
            npath = 0; pdoor = 1; dr_n = 0;
            for (k = 0; k < SC_MAPA_N; k++) { dr_ch[k] = (u8)(e == SC_OK && dr_pre[k] != sc_mapa.celdas[k]); if (dr_ch[k]) dr_n++; }
            if (e == SC_OK) for (npath = 0; npath < sc_ruta_n && npath < 40; npath++) { pxs[npath] = sc_ruta_x[npath]; pys[npath] = sc_ruta_y[npath]; }
        }
        break;
    case A_DISPARAR:
#ifndef APP_BOT
        sc_rel_hook = dado_hook; dado_ya = 0; dado_cap = TXT(TX_DISPARO);      /* el relanzado lo elige el jugador (el bot lo deja automatico) */
#endif
        e = sc_disparar_ex(m, cx, cy, modo, 1);
        sc_rel_hook = 0;
        break;        /* T019: relanza un dado 0 si hay carta (no se gasta) */
    case A_ESCAN: e = sc_escanear(m / 5, cx, cy); if (e == SC_OK && o >= 0x40) ent_ver(o - 0x40); break;
    case A_MELEE:
#ifndef APP_BOT
        sc_rel_hook = dado_hook; dado_ya = 0; dado_cap = TXT(TX_ATAQUE);       /* BA Brazo Bionico: el jugador elige el dado a relanzar */
#endif
        e = sc_melee_ex(m, cx, cy, 1);
        sc_rel_hook = 0;
        break;
    default: e = sc_abrir_puerta(m, cx, cy); break;
    }
    PF_END(4);
#ifdef APP_DEBUG
    fprintf(stderr, "do_cell a=%d m=%d (%d,%d)->(%d,%d) e=%d\n", a, m, mx, my, cx, cy, e);
#endif
    view_dirty = 1;                    /* incluso un disparo fallido puede haber revelado blips */
    if (e != SC_OK) { hal_snd_play(HAL_SND_ERROR); msg(errmsg(e)); if (a != A_MOVER && !(a == A_DISPARAR && sc_gatling_resto(m) > 0)) app_mode = M_AUTO; return; }       /* mover sigue elegido hasta un movimiento valido */
    if (a == A_DISPARAR || a == A_MELEE) dados_accion(a == A_MELEE);     /* panel de dados como el original (bank2:95D4) */
    if (a == A_MOVER && npath > 0) {
        for (k = 0; k < SC_MAPA_N && dr_n > 0; k++) if (dr_ch[k]) sc_mapa.celdas[k] = dr_pre[k];     /* las puertas se ven cerradas hasta que el marino llega a ellas */
        hide_m = m;                                             /* como el original: la vista se centra entre el origen y el destino y el marino camina */
        iso_set(pide_3d());
        iso_anim_m = m; iso_anim_x = mx; iso_anim_y = my;          /* si la 3D esta activa, el marino empieza en su casilla de origen */
        view_center((mx + cx) / 2, (my + cy) / 2); view_invalidate(); view_draw();
        iso_anim_m = -1;
        mover_anim(m, pxs, pys, npath, mx, my);
        hide_m = -1; view_invalidate();
        iso_set(0);                                              /* fin del movimiento: vuelve el tablero (si el boton derecho sigue pulsado, el bucle principal la vuelve a poner) */
    }
    post_action();
    bajas_anim();                                               /* explosion 3D de las bajas */
    if (a == A_MOVER && sc_mr[m].movs > 0) { app_mode = M_MOVER; view_dirty = 1; }      /* el boton de mover sigue elegido mientras al marino le queden movimientos */
    feedback(a, v0, o0, s0, m0);
    if (a == A_DISPARAR && !game_over && sc_gatling_resto(m) > 0) {        /* canon de asalto: queda tirada para otros blancos */
        char b[12];
        app_mode = M_DISPARAR; view_dirty = 1;
        sprintf(b, "%s%d", TXT(TX_GAT_RESTO), sc_gatling_resto(m));
        msg_lineas(TXT(TX_GAT_OTRO), b);
    }
}

/* ------------------------------------------------------------------ fin de turno (turno alien) */
/* Aviso del original (bank0:6E53..6E94): el panel de arriba se vacia, TXT(TX_TURNOS_RESTANTES) en letra pequena y debajo, en verde y grande, 40 - turno; a los
 * 30 cuadros cambia a "PULSA FUEGO" y espera un clic (sin limite). Despues se borra todo el panel (se repinta el del marino). Con turno >= 40 no hay aviso. */
static void aviso_turnos(void)
{
    char b[8];
    int n = 40 - sc_st.turno;
    cur_hide();
    ui_clear(PX0, 11, 80, 66, HAL_NEGRO);
    if (n > 0) {
        nombre_pq(PX0, 20, TXT(TX_TURNOS_RESTANTES), HAL_BLANCO);
        sprintf(b, "%d", n);
        ui_text(PX0 + (80 - 8 * (int)strlen(b)) / 2, 40, b, HAL_VERDE, HAL_NEGRO);
        ui_wait(30);
    }
    ui_clear(PX0, 20, 80, 8, HAL_NEGRO);
    nombre_pq(PX0 + 8, 20, TXT(TX_TURNO_ALIEN), HAL_ROJO);
    nombre_pq(PX0 + 2, 30, TXT(TX_PULSA_TECLA), HAL_AMARILLO);
#ifndef APP_BOT
    {                                                          /* siempre hay que pulsar: cualquier tecla, joystick o boton del raton */
        hal_in in;
        ui_release();
        for (;;) {
            ui_begin(&in);
            if (in.clicked || in.keys_new) { ui_end(&in); break; }
            ui_end(&in);
        }
        ui_release();
    }
#endif
    ui_clear(PX0, 11, 80, 66, HAL_NEGRO);
    pan_key = -1; panel_dirty = 1;
}

/* dados de los eventos del turno alien (bank2:95D4 los usa igual): mensaje del evento en la barra y panel de dados pesados en el radar */
static void dados_eventos(void)
{
    int i;
    for (i = 0; i < sc_ev_n && i < 4; i++) {
        msg(sc_txt_msg[sc_ev_log[i].msg]);
        dados_mostrar(&sc_ev_log[i].t, TXT(TX_EVENTO));
        ui_wait(40);
    }
    if (sc_ev_n > 0) {
        radar_nieve();
        sel_refresh();
        panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1;
    }
}

/* cuerpo a cuerpo de la fase alien: primero los dados del alien (ATAQUE), luego los del marino (DEFENSA) y la diferencia, como el jugador ve los suyos */
static void dados_melee_alien(void)
{
    int i;
    for (i = 0; i < sc_mel_n && i < SC_MEL_LOG; i++) {
        char b[16];
        int a = sc_mel_log[i].a.tot, d = sc_mel_log[i].b.tot;
        dados_mostrar(&sc_mel_log[i].a, TXT(TX_ATAQUE));
        ui_wait(30);
        dados_mostrar(&sc_mel_log[i].b, TXT(TX_DEFENSA));
        ui_wait(20);
        sprintf(b, "%d-%d=%d", a, d, a > d ? a - d : 0);
        dados_txt(b);
        ui_wait(30);
    }
    if (sc_mel_n > 0) {
        radar_nieve();
        sel_refresh();
        panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1;
    }
}

/* Aviso de mision secundaria (evento 10, original bank2:8B8D): el radar se llena de nieve y muestra el boton ENTENDIDO, la zona del tablero se borra y la
 * nodriza da su mensaje (cabecera + [secundaria] de la mision, 18 columnas); al pulsar el boton, nieve otra vez y se redibuja todo. Solo sale una vez por mision. */
#define SEC_BX (MM_X + 8)
#define SEC_BY (MM_Y + 30)
#define SEC_BW 64
#define SEC_BH 14

static void aviso_secundaria(void)
{
    hal_in in;
    const char *p = sc_txt_secundaria[app_mision], *bt = TXT(TX_ENTENDIDO);
    char ln[24];
    int g = 2, k, fin = 0;
    radar_nieve();
    mm_dirty = 0;                                                     /* el radar no se repinta mientras se lee el mensaje */
    cur_hide();
    ui_clear(VX0, VY0, VC * TW, VC * TH, HAL_NEGRO);
    comp_text(VX0, COMP_GY(g), COMP_GH(g), TXT(TX_NODRIZA), HAL_MAGENTA, HAL_TRANSP); g++;
    comp_text(VX0, COMP_GY(g), COMP_GH(g), TXT(TX_MISION_SECUNDARIA), HAL_MAGENTA, HAL_TRANSP); g++;
    comp_text(VX0, COMP_GY(g), COMP_GH(g), TXT(TX_MENSAJE_DICE), HAL_MAGENTA, HAL_TRANSP); g += 2;
    while (*p) {
        for (k = 0; *p && *p != '\n' && k < 18; p++) ln[k++] = *p;
        ln[k] = 0;
        comp_text(VX0, COMP_GY(g), COMP_GH(g), ln, HAL_CIAN, HAL_TRANSP);
        g++;
        if (*p == '\n') p++;
    }
    ui_clear(SEC_BX, SEC_BY, SEC_BW, SEC_BH, HAL_AZUL);
    nombre_pq(SEC_BX + (SEC_BW - 5 * (int)strlen(bt)) / 2, SEC_BY + 3, bt, HAL_BLANCO);
    ui_shot("08_secundaria");
    ui_warp(MM_X + 40, MM_Y + 40);
    ui_release();
    for (k = 0; !fin; k++) {
        ui_begin(&in);
        if ((CLICK_L(&in) && ui_in(&in, SEC_BX, SEC_BY, SEC_BX + SEC_BW, SEC_BY + SEC_BH)) || (in.keys_new & (HAL_K_ENTER | HAL_K_FIRE))) fin = 1;
#ifdef APP_BOT
        if (k >= 3) fin = 1;                                          /* el bot no pulsa el boton: sigue */
#endif
        ui_end(&in);
    }
    ui_release();
    ui_clear(VX0, VY0, VC * TW, VC * TH, HAL_NEGRO);
    radar_nieve();                                                    /* nieve y se redibuja el radar (mm_dirty) */
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1; view_invalidate();
}

/* Movimiento de los aliens (turno alien), siempre en 2D y casilla a casilla: un blip (detectado) se ve como blip que se mueve y uno revelado con su sprite.
 * La logica ya los movio de golpe: aqui se reproduce en linea recta (un paso por casilla, todos a la vez) desde su casilla anterior hasta la de ahora, tocando
 * sc_occ de forma temporal (la vista 2D pinta lo que dice sc_occ). Las entidades ocultas no se ven; los saltos (apariciones) no se animan. */
static void aliens_anim(const u8 *x0, const u8 *y0)
{
    int k, i, s, n = 0, steps = 0, first = -1;
    u8 an_k[SC_MAX_ENT];
    u16 curc[SC_MAX_ENT], fin[SC_MAX_ENT];            /* celda de sc_occ que ocupa cada alien en el paso anterior (0xFFFF = ninguna) y su casilla final */
    for (k = 0; k < SC_MAX_ENT; k++) {
        const sc_entidad *e = &sc_ent[k];
        int dx, dy;
        if (e->oculta == SC_ENT_LIBRE || e->tipo == 7 || e->tipo == 8 || e->tipo == 9 || k >= 56 || ent_estado(k) == 0) continue;
        dx = e->x - x0[k]; dy = e->y - y0[k];
        if (dx == 0 && dy == 0) continue;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx > 10 || dy > 10) continue;                          /* salto (aparicion): no se anima */
        an_k[n++] = (u8)k;
        if (dx > steps) steps = dx;
        if (dy > steps) steps = dy;
        if (first < 0) first = k;
    }
    if (n == 0) return;
    iso_set(0);                                                    /* siempre el tablero 2D */
    view_center((x0[first] + sc_ent[first].x) / 2, (y0[first] + sc_ent[first].y) / 2);
    ori_update();
    for (i = 0; i < n; i++) {
        const sc_entidad *e = &sc_ent[an_k[i]];
        fin[i] = (u16)SC_IDX(e->x, e->y); curc[i] = 0xFFFF;
        if (sc_occ[fin[i]] == 0x40 + an_k[i]) sc_occ[fin[i]] = 0;  /* ya no esta en su casilla final: se va poniendo paso a paso */
    }
    for (s = 0; s <= steps; s++) {
        for (i = 0; i < n; i++) {
            const sc_entidad *e = &sc_ent[an_k[i]];
            int dx = e->x - x0[an_k[i]], dy = e->y - y0[an_k[i]], ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            int sx = dx < 0 ? -1 : (dx > 0 ? 1 : 0), sy = dy < 0 ? -1 : (dy > 0 ? 1 : 0);
            int c = SC_IDX(x0[an_k[i]] + sx * (s < ax ? s : ax), y0[an_k[i]] + sy * (s < ay ? s : ay));
            if (curc[i] != 0xFFFF && sc_occ[curc[i]] == 0x40 + an_k[i]) sc_occ[curc[i]] = 0;
            curc[i] = 0xFFFF;
            if (sc_occ[c] == 0) { sc_occ[c] = (u8)(0x40 + an_k[i]); curc[i] = (u16)c; }
            if (s < ax || s < ay) ent_ori[an_k[i]] = (u8)ori_de(s < ax ? sx : 0, s < ay ? sy : 0);
        }
        view_dirty = 1; view_draw();
        ui_wait(8);
    }
    for (i = 0; i < n; i++) {                                      /* cada alien vuelve a su casilla final */
        if (curc[i] != 0xFFFF && sc_occ[curc[i]] == 0x40 + an_k[i]) sc_occ[curc[i]] = 0;
        sc_occ[fin[i]] = (u8)(0x40 + an_k[i]);
    }
    view_dirty = 1; view_draw();
}

static void fin_turno(void)
{
    int m0 = sc_marinos_vivos(), v0 = sc_aliens_vivos(), r, k;
    u8 ex0[SC_MAX_ENT], ey0[SC_MAX_ENT];
    msg(TXT(TX_TURNO_ALIEN));
    cur_hide();
    por_oculto = 1; por_dirty = 0;
    ui_clear(POR_X, POR_Y, 80, 21, HAL_NEGRO);                        /* durante la fase alien los retratos quedan en negro (solo los 21 puntos de alto de los retratos)... */
    { int i, mx, my;                                                  /* ...y el marcador verde de cada marino (6x8, sin tocar el marco que hay entre ambos ni los indicadores de debajo) */
      for (i = 0; i < 5; i++) for (my = 0; my < MK_H; my++) for (mx = 0; mx < MK_W; mx++) ui_px(POR_X + i * 16 + MK_DX + mx, MK_Y + my, HAL_NEGRO); }
    aviso_turnos();
    ui_shot("07_turno_alien");
    hal_snd_play(HAL_SND_FINTURNO);
    for (k = 0; k < SC_MAX_ENT; k++) { ex0[k] = sc_ent[k].x; ey0[k] = sc_ent[k].y; }
    PF_BEGIN();
    r = sc_fin_turno();
    PF_END(6);
    aliens_anim(ex0, ey0);
    dados_melee_alien();
    dados_eventos();
    if (sc_st.sec_aviso) { sc_st.sec_aviso = 0; aviso_secundaria(); }
    bajas_anim();                                                    /* bajas de la fase alien y de los eventos, tras el turno */
    memset(scan_used, 0, sizeof scan_used);                          /* nuevo turno: el escaner vuelve a estar disponible (los blips detectados se mantienen y se mueven con su alien) */
    view_dirty = 1; mm_dirty = 1;
    (void)r;
    app_mode = M_AUTO;
    if (sc_marinos_vivos() < m0) hal_snd_play(HAL_SND_MUERTE);
    if (sc_st.fin) { game_over = 1; return; }
    {   int k;
        for (k = 0; k < SC_NUM_MARINOS; k++) vision_puertas(k);     /* lo que han visto los marinos al moverse los aliens */
    }
    {   /* empieza el primer equipo con marinos vivos */
        int g, x, y;
        for (g = 0; g < sc_st.n_grupos && primer_vivo_g(g) < 0; g++) ;
        if (g >= sc_st.n_grupos) g = 0;
        turno_grp = g; app_view_grp = g; por_paint(g);
        app_sel = sel_inicial(g);
        if (app_sel >= 0) { sc_marino_pos(app_sel, &x, &y); reach_ok = 0; view_goto(x, y); }
        else scroll_primero(g);
    }
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1;
    if (sc_marinos_vivos() < m0) msg(TXT(TX_PERDIDOS_MARINOS));
    else if (sc_aliens_vivos() > v0) msg(TXT(TX_LLEGAN_ALIENS));
    else msg(TXT(TX_TU_TURNO));
}

/* boton 8: pasa al siguiente equipo; tras el ultimo juegan los aliens */
static void fin_de_equipo(void)
{
    int g = turno_grp + 1;
    while (g < sc_st.n_grupos && primer_vivo_g(g) < 0) g++;
    if (g < sc_st.n_grupos) { equipo_activo(g); return; }
    fin_turno();
}

static void ico_refresh(void);

static void refresh(void)
{
    static int last_mode = -1, last_desp = -1;
    if (app_mode == M_MOVER && !reach_ok) app_mode = M_AUTO;      /* sin movimiento disponible el boton de mover se suelta */
    if (app_desp != last_desp) { boton(UI_BRUJULA, BRU_X, ISO_Y + 21, app_desp); last_desp = app_desp; }
    if (app_mode != last_mode) { last_mode = app_mode; view_dirty = 1; }
    view_draw();
    ico_refresh();
    if (panel_dirty) { panel_draw(); panel_dirty = 0; }
    if (mm_dirty) { mm_draw(); mm_dirty = 0; }
    if (por_dirty) { por_draw(); por_dirty = 0; }
}

#ifdef APP_BOT
/* el guion de pruebas cambio el estado de la logica por su cuenta (teletransporte, ayuda): la interfaz debe volver a pintarlo todo */
void game_touch(void)
{
    view_invalidate(); sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1;
    if (sc_st.fin) game_over = 1;
}
#endif

/* ------------------------------------------------------------------ marco del tablero (comp + bloques de ui) */
/* ui.bin: 233 = tira de los 8 iconos de accion (128x32), 195/196 = retratos, 186 = boton del modo iso, 198 = brujula */
#define UI_ICONOS 233
#define UI_RETR0 195
#define UI_RETR1 196

static void marco_dibuja(void)
{
    int i;
    const QlaImg *im;
    u8 *buf;
    if (comp_load() != 0) { (void)hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO); return; }
    buf = (u8 *)malloc((size_t)HAL_FB_BYTES);                      /* se pinta fuera de pantalla y se copia de golpe: no se ve dibujar */
    if (buf) hal_draw_to(buf);
    comp_draw(QLC_TABLERO_MARCO, 0);
    if ((im = comp_ui(UI_ICONOS)) != 0) hal_blit(ICO_X, ICO_Y, im->w, im->h, im->scr, im->stride, im->mask, im->mstride);
    for (i = 0; i < 5; i++)
        if ((im = comp_ui(i == 0 ? UI_RETR0 : UI_RETR1)) != 0) hal_blit(POR_X + i * 16, POR_Y, im->w, im->h, im->scr, im->stride, im->mask, im->mstride);
    if ((im = comp_ui(UI_ISOBTN)) != 0) hal_blit(ISO_X, ISO_Y, im->w, im->h, im->scr, im->stride, im->mask, im->mstride);
    if ((im = comp_ui(UI_BRUJULA)) != 0) hal_blit(BRU_X, ISO_Y + 21, im->w, im->h, im->scr, im->stride, im->mask, im->mstride);
    {
        int r;
        /* La caja del panel (hasta la barra) y la barra que separa el radar salen ya de assets/tablero_marco.ini: aqui no se retocan */
        {   /* esquina superior izquierda (celda 0 del marco, que el original no deja vacia): 8x8 -> 8x11 */
            static const u8 esq[8] = { 0x1F, 0x78, 0x67, 0xDF, 0xDF, 0xBF, 0xBF, 0xBE };
            static const u8 fila[11] = { 0, 0, 1, 2, 3, 3, 4, 5, 6, 7, 7 };
            int x;
            for (r = 0; r < 11; r++)
                for (x = 0; x < 8; x++) ui_px(x, r, (esq[fila[r]] >> (7 - x)) & 1 ? HAL_BLANCO : HAL_NEGRO);
        }
    }
    if (buf) {
        hal_draw_to((u8 *)0);
        cur_hide();
        memcpy(hal_screen(), buf, (size_t)HAL_FB_BYTES);
        free(buf);
        ui_cursor_reset();
    }
}

/* Los 8 iconos de accion se repintan segun su estado: activo = fondo blanco y tinta azul, seleccionable = fondo cian y tinta negra,
 * no seleccionable = fondo azul y tinta negra. La copia del fondo/forma sale de la tira original (el color mas frecuente de cada icono es su fondo). */
static u32 ico_save_l[32 * 16];                   /* tira 128x32 tal como la dibuja el marco (u32: el ensamblador lee longs) */
#define ico_save ((u8 *)ico_save_l)
static u32 ico_eq_l[8][64];                       /* por icono: mascara de fondo (32 filas x 2 longs), ver app_gfx.h */
static u8 ico_bg[8];
static u8 ico_st[8];

static int ico_px(int i, int x, int y)
{
    const u8 *d = ico_save + y * 64 + ((i * 16 + x) >> 2) * 2;
    int s = 2 * (3 - (x & 3));
    return 4 * ((d[0] >> (s + 1)) & 1) + 2 * ((d[1] >> (s + 1)) & 1) + ((d[1] >> s) & 1);
}

static void ico_init(void)
{
    u8 *fb = hal_fb();
    int r, i, x, y, cnt[8], c, best;
    for (r = 0; r < 32; r++) memcpy(ico_save + r * 64, fb + ((long)(ICO_Y + r) << 7) + (ICO_X >> 2) * 2, 64);
    for (i = 0; i < 8; i++) {
        for (c = 0; c < 8; c++) cnt[c] = 0;
        for (y = 0; y < 32; y++) for (x = 0; x < 16; x++) cnt[ico_px(i, x, y)]++;
        best = 0;
        for (c = 1; c < 8; c++) if (cnt[c] > cnt[best]) best = c;
        ico_bg[i] = (u8)best;
        ico_st[i] = 255;
        ICO_MASK(ico_save + i * 8, (u8 *)ico_eq_l[i], best);           /* una vez: despues repintar es solo recolorear la mascara */
    }
}

static int lst_abierta(void);

static int ico_estado(int i)                      /* 2 activo, 1 seleccionable, 0 no */
{
    int m = app_sel, g = app_view_grp;
    int ok = m >= 0 && sc_marino_vivo(m);
    const sc_mrt *r = ok ? &sc_mr[m] : 0;
    switch (i) {
    case 0: return app_mode == M_MOVER ? 2 : (ok && reach_ok) ? 1 : 0;
    case 1: return app_mode == M_DISPARAR ? 2 : (ok && r->disparos > 0 && !r->en_nave) ? 1 : 0;
    case 2: return app_mode == M_MELEE ? 2 : (ok && (r->disparos > 0 || r->melee_gratis) && !r->en_nave) ? 1 : 0;
    case 3: return lst_abierta() == 1 || app_mode == M_PESADA ? 2 : (g < sc_st.n_grupos && sc_grp[g].c.ord && !sc_grp[g].c.actuo && !(ok && m / 5 == g)) ? 1 : 0;      /* ordenes: solo al principio del turno, antes de elegir marino */
    case 4: return lst_abierta() == 2 ? 2 : (g < sc_st.n_grupos && sc_grp[g].c.eq) ? 1 : 0;
    case 5: { int px, py; return puerta_ady(m, &px, &py) ? 1 : 0; }
    case 6: return (ok && !r->en_nave && !scan_used[m / 5]) ? 1 : 0;           /* escaner: una vez por equipo y turno, fuera de la nave */
    default: return 1;
    }
}

static void ico_refresh(void)
{
    int i, e, bg, ink;
    for (i = 0; i < 8; i++) {
        e = ico_estado(i);
        if (e == ico_st[i]) continue;
        ico_st[i] = (u8)e;
        bg = e == 2 ? HAL_BLANCO : e == 1 ? HAL_CIAN : HAL_AZUL;
        ink = e == 2 ? HAL_AZUL : HAL_NEGRO;
        cur_hide();
        ICO_PAINT(hal_fb() + ((long)ICO_Y << 7) + (ICO_X >> 2) * 2 + i * 8, (const u8 *)ico_eq_l[i], bg, ink);      /* 32 filas x 8 bytes de golpe (antes: 512 ui_px) */
    }
}

static void boton(int key, int x, int y, int on)
{
    int w, h;
    if (comp_block_size(key, &w, &h) != 0) return;
    cur_hide();
    ui_clear(x, y, (w + 3) & ~3, h, on ? HAL_AZUL : HAL_NEGRO);
    comp_block(key, x, y, on ? HAL_BLANCO : HAL_CIAN);
}

/* T020: la vista 3D (iso_mode) se ve mientras se mantiene el boton derecho sobre el icono 3D (en el resto de la pantalla el derecho centra la vista). El boton 3D del marco (clic izquierdo) se ilumina (iso_auto) y no cambia la vista: cuando se mueve un marino
 * o un alien la vista pasa sola a 3D, se ve el movimiento y al acabar vuelve el tablero. */
static void iso_set(int on)
{
    if (on == iso_mode) return;
    if (on && iso_load() != 0) { msg(TXT(TX_SIN_MEMORIA_3D)); return; }
    iso_mode = on;
    view_invalidate();
}

#if defined(APP_TOUR) || defined(APP_ISOSHOT)
static void iso_toggle(void) { iso_set(!iso_mode); }
#endif

static void iso_boton(void)
{
    iso_auto = !iso_auto;
    boton(UI_ISOBTN, ISO_X, ISO_Y, iso_auto);
}

/* 1 si ahora toca ver el movimiento en 3D: boton 3D iluminado o boton derecho mantenido (se sondea el raton; el bot no la pide) */
static int pide_3d(void)
{
#ifndef APP_BOT
    hal_in in;
    hal_poll(&in);
    if (!(in.buttons & HAL_B_RIGHT)) iso_der = 0;
    return iso_auto || iso_der;
#else
    return 0;
#endif
}

/* ------------------------------------------------------------------ ordenes y equipo (iconos 4 y 5, T019) */
/* Lista sobre la vista (144x189): una carta por fila, color = estado (verde: se puede usar, rojo: gastada, cian: pasiva). Clic en una fila verde la usa
 * (sc_usar_orden / sc_usar_equipo / sc_escanear), clic en VOLVER o boton derecho / ESC cierra. Las cartas de equipo pasivas solo se muestran. */
#define LST_MAX 12
#define LST_Y0 (VY0 + 20)
#define LST_PITCH 14
typedef struct { u8 kind, idx, modo, est; } lst_t;     /* kind 0 orden 1 equipo; est 0 pasiva, 1 usable, 2 gastada */
static lst_t lst[LST_MAX];
static int lst_n = 0, lst_open = 0, lst_g = 0;
static int lst_abierta(void) { return lst_open; }

static void lst_build(int kind, int g)
{
    const sc_cartas *c = &sc_grp[g].c;
    int k;
    lst_n = 0; lst_g = g;
    if (kind == 0) {
        static const u8 seq[6] = { 0, 1, 2, 3, 5, 4 };               /* orden de pantalla (igual que en la preparacion) */
        int i;
        for (i = 0; i < 6; i++) {
            k = seq[i];
            if (!((c->ord_sel >> k) & 1)) continue;
            lst[lst_n].kind = 0; lst[lst_n].idx = (u8)k; lst[lst_n].modo = 0; lst[lst_n].est = (u8)(((c->ord >> k) & 1) ? 1 : 2); lst_n++;
        }
    } else {
        for (k = 0; k < 14 && lst_n < LST_MAX; k++) {
            u16 b = (u16)(1u << k);                                 /* mascara de la carta k */
            int act = (b & (SC_EQ_GRANADA | SC_EQ_BOMBA | SC_EQ_KIT | SC_EQ_BIOESCAN)) != 0;
            if (!(c->eq_sel & b)) continue;
            lst[lst_n].kind = 1; lst[lst_n].idx = (u8)k; lst[lst_n].modo = 0;
            if (!act) lst[lst_n].est = 0;
            else if (b == SC_EQ_BIOESCAN) lst[lst_n].est = (u8)(c->escan > 0 ? 1 : 2);
            else lst[lst_n].est = (u8)((c->eq & b) ? 1 : 2);
            lst_n++;
        }
    }
}

/* Como el original (bank0:D4F9 / D708): la informacion sale en la pantalla del RADAR (80x80), con nieve al abrir, al cambiar de lista y al cerrar. Solo graficos
 * de carta (16x32, 4 por fila) y un boton VOLVER; el nombre de la carta bajo el cursor sale en la zona de mensajes. Un clic en una carta verde la usa y cierra. */
#define LST_CX(i) (MM_X + 2 + ((i) & 3) * 20)
#define LST_CY(i) (MM_Y + 2 + ((i) >> 2) * 36)
#define LST_VOLVER_Y (MM_Y + 72)
static int lst_hover = -2;

static int lst_key(int i)                         /* grafico de la carta: igual que en la preparacion (por posicion en la baraja del capitulo) */
{
    int k = lst[i].idx;
    if (lst[i].kind == 1) return cartas_eq_key(k);                    /* cada carta de equipo tiene su dibujo */
    return cartas_ord_key(k);                                         /* y cada orden el suyo (ui.bin 212 + k) */
}

static void lst_draw(int kind)
{
    int i, col;
    cur_hide();
    radar_nieve();                                                    /* el radar se vacia con nieve y se queda en negro */
    mm_dirty = 0; mm_last_ok = 0;                                     /* el radar no se repinta mientras la lista esta abierta */
    for (i = 0; i < lst_n && i < 8; i++) {
        col = lst[i].est == 1 ? HAL_VERDE : (lst[i].est == 2 ? HAL_ROJO : HAL_CIAN);
        comp_block(lst_key(i), LST_CX(i), LST_CY(i), col);
    }
    if (lst_n == 0) nombre_pq(MM_X + 10, MM_Y + 30, TXT(TX_SIN_CARTAS), HAL_ROJO);
    nombre_pq(MM_X + 25, LST_VOLVER_Y + 1, TXT(TX_VOLVER), HAL_BLANCO);
    lst_open = kind + 1; lst_hover = -2;
    msg(kind == 0 ? TXT(TX_ORDENES) : TXT(TX_EQUIPO));
}

static void lst_close(void)
{
    lst_open = 0;
    radar_nieve();                                                    /* nieve y el radar se redibuja (mm_dirty) */
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1;
}

static int lst_en(const hal_in *in)               /* carta bajo el cursor (-1 ninguna, 99 = VOLVER) */
{
    int i;
    if (!ui_in(in, MM_X, MM_Y, MM_X + 80, MM_Y + 80)) return -1;
    if (in->y >= LST_VOLVER_Y) return 99;
    for (i = 0; i < lst_n && i < 8; i++) if (ui_in(in, LST_CX(i), LST_CY(i), LST_CX(i) + 16, LST_CY(i) + 32)) return i;
    return -1;
}

static void lst_hover_upd(const hal_in *in)       /* nombre de la carta bajo el cursor */
{
    int h = lst_en(in);
    if (h == lst_hover) return;
    lst_hover = h;
    if (h >= 0 && h < 99) {
        const char *nm = lst[h].kind == 0 ? cartas_ord_nom(lst[h].idx) : cartas_eq_nom(lst[h].idx);
        msg(nm);
    }
}

static void lst_click(const hal_in *in)
{
    int i = lst_en(in), e = SC_OK, g = lst_g;
    if (i == 99) { lst_close(); return; }                              /* VOLVER */
    if (i < 0 || lst[i].est != 1) return;
    if (lst[i].kind == 0) {
        if (lst[i].idx == SC_ORD_PESADA) {                             /* hay que elegir el marino: no se gasta hasta confirmarlo */
            if (sc_grp[g].c.ev & SC_EVG_MALF) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_ORDENES_BLOQ)); return; }
            lst_close();
            app_mode = M_PESADA; hal_snd_play(HAL_SND_MENU); msg(TXT(TX_ELIGE_PESADO));
            return;
        }
        e = sc_usar_orden(g, lst[i].idx, -1, 0);
        if (e == SC_OK) { msg(TXT(TX_ORDEN_USADA)); hal_snd_play(HAL_SND_MENU); }
        else if (e == SC_E_AVERIA) msg(TXT(TX_ORDENES_BLOQ));
        else msg(errmsg(e));
    } else if ((1u << lst[i].idx) == SC_EQ_BIOESCAN) { app_mode = M_ESCAN; msg(TXT(TX_ELIGE_BLIP)); }
    else {
        e = sc_usar_equipo(g, 1 << lst[i].idx, app_sel);
        if (e == SC_OK) { msg((1u << lst[i].idx) == SC_EQ_GRANADA ? TXT(TX_ALIENS_CEGADOS) : ((1u << lst[i].idx) == SC_EQ_KIT ? TXT(TX_CMD_CURADO) : TXT(TX_BOMBA_LISTA))); hal_snd_play(HAL_SND_MENU); }
        else msg(e == SC_E_MARINO ? TXT(TX_SELECCIONA_MARINO) : errmsg(e));
    }
    if (e == SC_OK || lst[i].kind == 1) lst_close();
    else hal_snd_play(HAL_SND_ERROR);
}

/* Confirmacion de abandono (ESC): ventana en el radar con SI / NO. SI (clic o ENTER) cierra la mision con informe de derrota; NO (clic, boton derecho o ESC) sigue. */
#define AB_SI_X (MM_X + 6)
#define AB_NO_X (MM_X + 46)
#define AB_Y (MM_Y + 44)
static int confirmar_abandono(void)
{
    hal_in in;
    int r = -1;
    cur_hide();
    radar_nieve();
    mm_dirty = 0; mm_last_ok = 0;
    nombre_pq(MM_X + 12, MM_Y + 10, TXT(TX_ABANDONAR_LA), HAL_BLANCO);
    nombre_pq(MM_X + 22, MM_Y + 22, TXT(TX_MISION_Q), HAL_BLANCO);
    ui_clear(AB_SI_X, AB_Y, 28, 16, HAL_VERDE);
    ui_text(AB_SI_X + 6, AB_Y + 4, TXT(TX_SI), HAL_NEGRO, HAL_VERDE);
    ui_clear(AB_NO_X, AB_Y, 28, 16, HAL_ROJO);
    ui_text(AB_NO_X + 6, AB_Y + 4, TXT(TX_NO), HAL_NEGRO, HAL_ROJO);
    msg(TXT(TX_ABANDONAR_Q));
    ui_warp(MM_X + 40, MM_Y + 40);
    ui_release();
    while (r < 0) {
        ui_begin(&in);
        if (in.clicked & HAL_B_LEFT) {
            if (ui_in(&in, AB_SI_X, AB_Y, AB_SI_X + 28, AB_Y + 16)) r = 1;
            else if (ui_in(&in, AB_NO_X, AB_Y, AB_NO_X + 28, AB_Y + 16)) r = 0;
        }
        if (in.keys_new & HAL_K_ENTER) r = 1;
        if ((in.clicked & HAL_B_RIGHT) || (in.keys_new & HAL_K_ESC)) r = 0;
        ui_end(&in);
    }
    ui_release();
    radar_nieve();
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1;
    return r;
}

/* ARMA PESADA: ventana en el radar con el marino y su arma y CONFIRMAR / CANCELAR. Devuelve 1 = confirmar. */
#define PS_OK_X (MM_X + 5)
#define PS_NO_X (MM_X + 5)
#define PS_OK_Y (MM_Y + 42)
#define PS_NO_Y (MM_Y + 62)
static int confirmar_pesada(int m)
{
    hal_in in;
    int r = -1, g = m / 5, art;
    cur_hide();
    radar_nieve();
    mm_dirty = 0; mm_last_ok = 0;
    nombre_pq(MM_X + 5, MM_Y + 4, mar_nombre(sc_grp[g].capitulo >= 1 && sc_grp[g].capitulo <= 3 ? sc_grp[g].capitulo - 1 : g % 3, m % 5), HAL_BLANCO);
    art = arma_art(sc_grp[g].marinos[m % 5].arma);
    if (art) comp_block(art, MM_X + 20, MM_Y + 14, HAL_CIAN);
    ui_clear(PS_OK_X, PS_OK_Y, 70, 14, HAL_VERDE);
    nombre_pq(PS_OK_X + 12, PS_OK_Y + 3, TXT(TX_CONFIRMAR), HAL_NEGRO);
    ui_clear(PS_NO_X, PS_NO_Y, 70, 14, HAL_ROJO);
    nombre_pq(PS_NO_X + 12, PS_NO_Y + 3, TXT(TX_CANCELAR), HAL_NEGRO);
    ui_warp(MM_X + 40, MM_Y + 40);
    ui_release();
    while (r < 0) {
        ui_begin(&in);
        if (in.clicked & HAL_B_LEFT) {
            if (ui_in(&in, PS_OK_X, PS_OK_Y, PS_OK_X + 70, PS_OK_Y + 14)) r = 1;
            else if (ui_in(&in, PS_NO_X, PS_NO_Y, PS_NO_X + 70, PS_NO_Y + 14)) r = 0;
        }
        if (in.keys_new & HAL_K_ENTER) r = 1;
        if ((in.clicked & HAL_B_RIGHT) || (in.keys_new & HAL_K_ESC)) r = 0;
        ui_end(&in);
    }
    ui_release();
    radar_nieve();
    sel_refresh();
    panel_dirty = 1; por_dirty = 1; mm_dirty = 1; view_dirty = 1;
    return r;
}

static void pesada_elegida(int m)                 /* el marino m (tablero o retrato) se propone para la orden ARMA PESADA */
{
    int g = turno_grp, e, arma;
    app_mode = M_AUTO;
    if (m / 5 != g) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_OTRO_EQUIPO)); return; }
    if (!sc_marino_vivo(m) || fuera(m)) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_FUERA_JUEGO)); return; }
    arma = sc_grp[g].marinos[m % 5].arma;
    if (arma < 3 || arma > 6) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_SIN_ARMA_PESADA)); return; }      /* la orden no se gasta: hay que volver a elegirla */
    if (!confirmar_pesada(m)) { msg(TXT(TX_DISPARO_CANCELADO)); return; }
    e = sc_usar_orden(g, SC_ORD_PESADA, m, 0);
    if (e != SC_OK) { hal_snd_play(HAL_SND_ERROR); msg(e == SC_E_ARMA ? TXT(TX_SIN_ARMA_PESADA) : (e == SC_E_AVERIA ? TXT(TX_ORDENES_BLOQ) : errmsg(e))); return; }
    hal_snd_play(HAL_SND_MENU);
    sc_escan_bloquear(g);
    select_marino(m);
    msg(TXT(TX_ORDEN_USADA));
}

/* retrato (clic) o tecla 1..5 del marino m */
static void por_elegir(int m)
{
    if (app_mode == M_PESADA) pesada_elegida(m);
    else if (fuera(m)) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_FUERA_JUEGO)); }
    else if (sc_marino_vivo(m)) { sc_escan_bloquear(app_view_grp); select_marino(m); msg(TXT(TX_MARINO_SELECC)); }
}

/* ------------------------------------------------------------------ bucle de la partida */
int game_run(int mision, int ngrupos, u32 semilla)
{
    hal_in in;
    int i, x, y, quit = 0, sel0;
    if (sc_juego_iniciar(mision, ngrupos, semilla) != 0) return S_MENU;
    mm_tablas();
    puertas_init();
    for (i = 0; i < SC_MAX_ENT; i++) { ent_px[i] = 255; ent_ori[i] = GIRO_ABAJO; }
    for (i = 0; i < SC_NUM_MARINOS; i++) {
        int cp = sc_grp[i / 5].capitulo;
        mar_px[i] = 255; mar_ori[i] = GIRO_ABAJO; mar_fila[i] = (u8)(cp >= 1 && cp <= 3 ? cp - 1 : 0);
    }
    marco_dibuja();
    boton(UI_ISOBTN, ISO_X, ISO_Y, 0); boton(UI_BRUJULA, BRU_X, ISO_Y + 21, 0);
    turno_grp = 0; app_view_grp = 0; por_paint(0);
    ico_init(); pan_key = -1;
    iso_mode = 0; iso_auto = 0; iso_der = 0; g_mision = mision + 1;
    for (i = 0; i < 6; i++) pl_cache[i][0] = 0;
    msg_cache[0][0] = 0; msg_cache[1][0] = 0;
    game_over = 0; app_mode = M_AUTO; app_desp = 0; lst_open = 0;
    app_view_ox = 0; app_view_oy = 0; app_view_grp = 0;
    view_invalidate();
    mm_dirty = 1; panel_dirty = 1; por_dirty = 1;
    app_sel = 0;
    sc_marino_pos(0, &x, &y);
    view_center(x, y);
    select_marino(sel_inicial(0));                       /* sin marino elegido (las ordenes de equipo se usan antes); la vista ya esta centrada en el comandante */
    msg(TXT(TX_SAL_NAVE));
    for (i = 0; i < SC_NUM_MARINOS; i++) vision_puertas(i);       /* las puertas que ven los marinos desplegados */
    refresh();
    ui_shot("06_tablero");
#ifdef APP_TOUR
    /* T019: capturas de la mision al arrancar (2D y 3D) y centradas en el objetivo con los aliens revelados */
    {
        char nm[32];
        int k, f = -1;
        sprintf(nm, "tour_%02d_2d", mision + 1); ui_shot(nm);
        iso_toggle(); refresh(); sprintf(nm, "tour_%02d_3d", mision + 1); ui_shot(nm);
        iso_toggle(); refresh();
        for (k = 0; k < SC_MAX_ENT; k++) {
            const sc_entidad *e = &sc_ent[k];
            if (e->oculta == SC_ENT_LIBRE) continue;
            if (e->oculta == 0 && e->tipo != 8) sc_ent_revelar(k);
            if (f < 0 && e->tipo == 7) f = k;
        }
        for (k = 0; k < SC_MAX_ENT && f < 0; k++) if (sc_ent[k].oculta != SC_ENT_LIBRE && sc_ent[k].tipo == 9 && sc_ent[k].rd >= 2) f = k;
        for (k = 0; k < SC_MAX_ENT && f < 0; k++) if (sc_ent[k].oculta != SC_ENT_LIBRE && sc_ent[k].tipo != 8) f = k;
        if (f >= 0) {
            view_center(sc_ent[f].x, sc_ent[f].y); view_invalidate();
            refresh(); sprintf(nm, "tour_%02d_2d_obj", mision + 1); ui_shot(nm);
            iso_toggle(); refresh(); sprintf(nm, "tour_%02d_3d_obj", mision + 1); ui_shot(nm);
        }
        iso_unload();
        return S_MENU;
    }
#endif
#ifdef APP_ISOSHOT
    iso_toggle(); refresh(); ui_shot("06b_tablero_iso"); iso_toggle(); refresh();
#ifdef APP_TIMING
    iso_toggle(); refresh(); iso_toggle(); refresh();           /* segundo dibujo 3D: imagenes ya en memoria */
#endif
#endif
    while (!game_over && !quit) {
        hal_keys_cursor(!app_desp);              /* modo desplazar: las teclas ya no mueven el cursor, desplazan la vista */
        ui_begin(&in);
        if (lst_open) {                                   /* lista de cartas abierta: solo ella reacciona */
            lst_hover_upd(&in);
            if (CLICK_L(&in)) {
                if (ui_in(&in, MM_X, MM_Y, MM_X + 80, MM_Y + 80)) lst_click(&in);
                else if (ui_in(&in, ICO_X, ICO_Y, ICO_X + 128, ICO_Y + 32) && ((in.x - ICO_X) >> 4 == 3 || (in.x - ICO_X) >> 4 == 4)) {
                    int k = (in.x - ICO_X) >> 4 == 3 ? 0 : 1;          /* el mismo icono cierra; el otro cambia de lista (con nieve) */
                    if (lst_open == k + 1) lst_close(); else { lst_build(k, lst_g); lst_draw(k); }
                }
            }
            if ((in.clicked & HAL_B_RIGHT) || (in.keys_new & HAL_K_ESC)) lst_close();
            refresh();
            ui_end(&in);
            continue;
        }
        if (in.clicked & HAL_B_RIGHT) iso_der = ui_in(&in, ISO_X, ISO_Y, ISO_X + 16, ISO_Y + 21);   /* la vista 3D SOLO se ve con el boton derecho sobre el icono 3D, mientras se mantiene */
        if (!(in.buttons & HAL_B_RIGHT)) iso_der = 0;
        iso_set(iso_der);
        sel0 = app_sel;
        if (in.keys_new & HAL_K_D) desp_toggle();
        else if (app_desp) {
            if ((in.keys_new & HAL_K_FIRE) && ui_in(&in, BRU_X, 229, BRU_X + 16, 252)) desp_toggle();      /* disparo sobre la brujula: sale */
            else {
                if (in.keys_new & HAL_K_UP) view_scroll(0, -1);
                if (in.keys_new & HAL_K_DOWN) view_scroll(0, 1);
                if (in.keys_new & HAL_K_LEFT) view_scroll(-1, 0);
                if (in.keys_new & HAL_K_RIGHT) view_scroll(1, 0);
            }
        }
        if (CLICK_L(&in)) {
            if (ui_in(&in, ISO_X, ISO_Y, ISO_X + 16, ISO_Y + 21)) iso_boton();     /* ilumina / apaga el boton 3D: no cambia la vista */
            else if (ui_in(&in, VX0, VY0, VX0 + VC * TW, VY0 + VC * TH)) {
                int cx = app_view_ox + ((in.x - VX0) >> 4), cy = app_view_oy, j = in.y - VY0;
                while (j >= TH) { j -= TH; cy++; }
                do_cell(cx, cy);
                if (hal_mouse_type() == HAL_MOUSE_NONE && (app_mode == M_MOVER || app_mode == M_DISPARAR || app_mode == M_MELEE || app_mode == M_PUERTA)
                    && !(app_sel >= 0 && sc_gatling_resto(app_sel) > 0)) { app_mode = M_AUTO; msg(TXT(TX_MODO_AUTO)); }      /* solo teclado: tras la accion vuelve el modo auto (se ven enemigos y blips) */
            } else if (app_sel < 0 && escan_pend(turno_grp) && ui_in(&in, SCN_X, SCN_Y, SCN_X + 16, SCN_Y + 32)) {
                app_mode = M_ESCAN; hal_snd_play(HAL_SND_MENU); msg(TXT(TX_ELIGE_BLIP));        /* icono del Bio-Escaner en el panel de arriba */
            } else if (ui_in(&in, MM_X, MM_Y, MM_X + 80, MM_Y + 80)) {
                view_center((in.x - MM_X) >> 1, (in.y - MM_Y) >> 1);
            } else if (ui_in(&in, POR_X, POR_Y, POR_X + 80, POR_Y + 24)) {
                por_elegir(app_view_grp * 5 + ((in.x - POR_X) >> 4));
            } else if (ui_in(&in, ICO_X, ICO_Y, ICO_X + 128, ICO_Y + 32)) {
                if ((in.x - ICO_X) >> 4 <= 6 && ico_estado((in.x - ICO_X) >> 4) == 0) { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_NO_DISPONIBLE)); }        /* azul: no se puede elegir */
                else switch ((in.x - ICO_X) >> 4) {
                case 0: app_mode = (app_mode == M_MOVER) ? M_AUTO : M_MOVER; msg(app_mode ? TXT(TX_MODO_MOVER) : TXT(TX_MODO_AUTO)); break;
                case 1: app_mode = (app_mode == M_DISPARAR) ? M_AUTO : M_DISPARAR; msg(app_mode ? TXT(TX_MODO_DISPARO) : TXT(TX_MODO_AUTO)); break;
                case 2: app_mode = (app_mode == M_MELEE) ? M_AUTO : M_MELEE; msg(app_mode ? TXT(TX_MODO_MELEE) : TXT(TX_MODO_AUTO)); break;
                case 3: case 4:
                    if (app_view_grp < sc_st.n_grupos) { lst_build((in.x - ICO_X) >> 4 == 3 ? 0 : 1, app_view_grp); lst_draw((in.x - ICO_X) >> 4 == 3 ? 0 : 1); ui_shot((in.x - ICO_X) >> 4 == 3 ? "t19_ordenes" : "t19_equipo"); }
                    break;
                case 5: {
                    int dxp, dyp;
                    if (puerta_ady(app_sel, &dxp, &dyp)) { app_mode = M_PUERTA; do_cell(dxp, dyp); }
                    else { hal_snd_play(HAL_SND_ERROR); msg(TXT(TX_SIN_PUERTA)); }
                    break;
                }
                case 6: escaner(); break;                  /* el 7o boton es el escaner (abandonar: ESC dos veces) */
                default: fin_de_equipo(); break;
                }
            } else if (ui_in(&in, BRU_X, 229, BRU_X + 16, 252)) {                 /* brujula: modo desplazar */
                desp_toggle();
            } else if (ui_in(&in, 64, 0, 100, 9)) view_scroll(0, -3);
            else if (ui_in(&in, 64, 199, 100, 210)) view_scroll(0, 3);
            else if (ui_in(&in, 0, 86, 9, 122)) view_scroll(-3, 0);
            else if (ui_in(&in, 151, 86, 161, 122)) view_scroll(3, 0);
        }
        if ((in.keys_new & HAL_K_FIRE) && app_sel >= 0 && app_sel != sel0) ui_warp(ICO_X + 8, ICO_Y + 16);      /* solo teclado: marino elegido con espacio, el cursor salta al primer boton */
        if ((in.clicked & HAL_B_RIGHT) && !iso_der) {
            if (ui_in(&in, VX0, VY0, VX0 + VC * TW, VY0 + VC * TH)) {           /* boton derecho en el tablero: esa celda pasa a ser la central */
                int cx = app_view_ox + ((in.x - VX0) >> 4), cy = app_view_oy, j = in.y - VY0;
                while (j >= TH) { j -= TH; cy++; }
                view_goto(cx, cy);
            } else if (ui_in(&in, MM_X, MM_Y, MM_X + 80, MM_Y + 80)) {          /* en el radar: idem */
                view_center((in.x - MM_X) >> 1, (in.y - MM_Y) >> 1);
            } else {                                                            /* en cualquier otro sitio: suelta el boton elegido */
                app_mode = M_AUTO;
                msg(TXT(TX_MODO_AUTO));
            }
        }
        for (i = 0; i < 5; i++)                           /* teclas 1..5: el marino del retrato (la 2a pulsacion centra la vista) */
            if (in.keys_new & (HAL_K_N1 << i)) por_elegir(app_view_grp * 5 + i);
        if (in.keys_new & HAL_K_ENTER) fin_de_equipo();
        if (in.keys_new & HAL_K_ESC) {
            if (confirmar_abandono()) quit = 1;
            else msg(TXT(TX_SIGUE_MISION));
        }
        refresh();
        PF_BEGIN();
        ui_end(&in);
        PF_END(7);
    }
    pf_report();
    hal_keys_cursor(1);
    iso_unload();
    if (quit && !game_over) { (void)sc_abandonar(); game_over = 1; }     /* abandono = derrota con informe (C8) */
    if (game_over) {
        refresh();
        hal_snd_play(sc_st.fin == SC_FIN_VICTORIA ? HAL_SND_VICTORIA : HAL_SND_DERROTA);
        msg(sc_st.fin == SC_FIN_VICTORIA ? TXT(TX_MISION_CUMPLIDA) : TXT(TX_MISION_PERDIDA));
        ui_shot("08_fin_partida");
        ui_wait(75);
        return S_INFORME;
    }
    return S_MENU;
}

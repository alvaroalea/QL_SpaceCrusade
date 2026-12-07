/* app_cartas.c - preparacion del grupo con los bloques originales de ui.bin: ventana 1 (arma del comandante, armas pesadas, cartas de equipo y
 * ordenes), ventana 2 (armeria), Status (registro + codigo de guardado) y Load (teclado hexadecimal).
 * Las pantallas se dibujan con marcos y bloques (marco_draw, comp_block) y cada icono se repinta solo cuando cambia su estado:
 * solido = bloque con su tinta, atenuado = bloque + tramado en negro (la misma operacion TRAMA del original). */
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "app_comp.h"
#include "sc_textos.h"
#include "sc_codigo.h"
#include "sc_campana.h"

/* dibujo (bloque de ui.bin) de cada carta de equipo: las dos de relanzado comparten dibujo */
static const int eq_icono[14] = { 218, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230 };
/* nombres de los marinos de cada capitulo (bank3:9348 del original): BA, IF, UM; 0 = comandante. Los textos estan en game_<L>_bin ([interfaz]) */
/* Las claves de [interfaz] se piden SIEMPRE por nombre (TX_<CLAVE>), nunca por aritmetica sobre la posicion en el .ini: el orden de las lineas del
 * .ini es libre (aqui van agrupadas por capitulo: grp_largo_N, grp_corto_N, mar_N_1..4). */
static const int tx_mar[3][4] = {
    { TX_MAR_0_1, TX_MAR_0_2, TX_MAR_0_3, TX_MAR_0_4 },
    { TX_MAR_1_1, TX_MAR_1_2, TX_MAR_1_3, TX_MAR_1_4 },
    { TX_MAR_2_1, TX_MAR_2_2, TX_MAR_2_3, TX_MAR_2_4 } };
static const int tx_grp_largo[3] = { TX_GRP_LARGO_0, TX_GRP_LARGO_1, TX_GRP_LARGO_2 };
static const int tx_grp_corto[3] = { TX_GRP_CORTO_0, TX_GRP_CORTO_1, TX_GRP_CORTO_2 };
const char *mar_nombre(int cap, int k)
{
    if (k <= 0) return TXT(TX_COMANDANTE);
    if (cap < 0 || cap > 2 || k > 4) return "?";
    return TXT(tx_mar[cap][k - 1]);
}
const char *grp_largo(int cap) { return TXT(tx_grp_largo[(cap >= 0 && cap <= 2) ? cap : 0]); }
const char *grp_corto(int cap) { return TXT(tx_grp_corto[(cap >= 0 && cap <= 2) ? cap : 0]); }
static int nom_g = 0;                            /* grupo de la armeria abierta (indice del capitulo) */

const char *cartas_ord_nom(int k) { return (k >= 0 && k < 6) ? TXT(TX_ORD_0 + k) : "?"; }
const char *cartas_eq_nom(int k) { return (k >= 0 && k < 14) ? TXT(TX_EQ_0 + k) : "?"; }
int cartas_eq_key(int k) { return (k >= 0 && k < 14) ? eq_icono[k] : 218; }

/* bloques de ui.bin (QLA_UI_*) */
#define K_SETUP 187
#define K_STATUS 188
#define K_DEL 189
#define K_START 190
#define K_LOAD 191
#define K_FLECHA 202

/* Las ordenes (bit k = SC_ORD_k) salen en la ventana en este orden: fuego, movimiento, fotones, cuerpo a cuerpo, ARMA PESADA y POR SECCIONES (BA: 0 1 2 3;
 * IF: 0 1 3 4; UM: 0 1 5 4). Cada orden tiene siempre su dibujo (ui.bin 212 + k): 212 fuego, 213 movimiento, 214 fotones, 215 cuerpo a cuerpo,
 * 216 por secciones (icono 34 de ui_bloques.png contando desde 1), 217 arma pesada (el 35). */
int cartas_ord_bit(int mask, int slot)         /* orden (bit) que va en la posicion `slot` (0..3) de la baraja `mask`, -1 si no hay */
{
    static const u8 orden[6] = { 0, 1, 2, 3, 5, 4 };
    int i, n = 0;
    for (i = 0; i < 6; i++)
        if (mask & (1 << orden[i])) { if (n == slot) return orden[i]; n++; }
    return -1;
}
int cartas_ord_key(int k) { return 212 + (k < 0 ? 0 : k > 5 ? 5 : k); }
#define bit_k cartas_ord_bit

/* posicion de las cartas de equipo en la ventana (4 por fila): fila 1 = relanzado A1, Granada, Pistola, Bomba; fila 2 = relanzado A2 y las 3 propias del
 * capitulo. Devuelve el indice de la carta (bit) que va en la posicion `slot` (0..7) de la baraja `mask`, -1 si no hay. */
int cartas_eq_bit(int mask, int slot)
{
    static const u8 orden[14] = { 0, 2, 3, 4, 1, 5, 6, 7, 8, 9, 10, 11, 12, 13 };
    int i, n = 0;
    for (i = 0; i < 14; i++)
        if (mask & (1 << orden[i])) { if (n == slot) return orden[i]; n++; }
    return -1;
}

static int pop(int v)
{
    int n = 0;
    while (v) { n += v & 1; v >>= 1; }
    return n;
}

/* atenua un rectangulo cualquiera (se ajusta a multiplos de 4 en x) */
static void dim(int x, int y, int w, int h)
{
    int x0 = x & ~3, x1 = (x + w + 3) & ~3;
    ui_dither(x0, y, x1 - x0, h);
}

/* pinta el bloque `key` en (x,y) con tinta ink; borra antes su hueco; dm = 1: atenuado */
static void blk(int key, int x, int y, int ink, int dm)
{
    int w, h;
    if (comp_block_size(key, &w, &h) != 0) return;
    ui_clear(x & ~3, y, ((x + w + 3) & ~3) - (x & ~3), h, HAL_NEGRO);
    comp_block(key, x, y, ink);
    if (dm) dim(x, y, w, h);
}

static int on_blk(const hal_in *in, int key, int x, int y)
{
    int w, h;
    if (comp_block_size(key, &w, &h) != 0) return 0;
    return ui_in(in, x, y, x + w, y + h);
}

static void hint(const char *s)                  /* una linea de 20 caracteres como maximo (no pisa la linea roja del fondo) */
{
    char b[24];
    int n;
    strncpy(b, s, 20); b[20] = 0;
    for (n = (int)strlen(b); n < 20; n++) b[n] = ' ';
    b[20] = 0;
    ui_text(8, 105, b, HAL_CIAN, HAL_NEGRO);
}

static void flecha(void)                         /* boton de la esquina inferior derecha */
{
    ui_clear(232, 210, 16, 11, HAL_BLANCO); ui_clear(232, 221, 16, 10, HAL_BLANCO); ui_clear(232, 231, 16, 11, HAL_BLANCO);
    comp_block(K_FLECHA, 232, 210, HAL_CIAN);
}

/* ------------------------------------------------------------------ estado del grupo */
static void sel_cur(int g, int *os, int *es)
{
    int deck_o, deck_e, mo, me, i, s;
    sc_cartas_baraja(g, &deck_o, &deck_e);
    sc_cartas_limites(g, &mo, &me);
    if (sc_grp[g].c.fijado) { *os = sc_grp[g].c.ord_sel & deck_o; *es = sc_grp[g].c.eq_sel & deck_e; return; }
    *os = 0; *es = 0;
    for (i = 0, s = 0; i < 16 && s < me; i++) if (deck_e & (1 << i)) { *es |= 1 << i; s++; }
}

/* ------------------------------------------------------------------ ventana 1: equipo */
static const int cmd_key[3] = { 236, 237, 185 };                 /* iconos del comandante (armas 7, 8, 9) */
static const int cmd_x[3] = { 32, 104, 184 };
static const int hv_key[8] = { 0, 0, 0, 0, 183, 235, 234, 184 };    /* arma 4..7 -> bloque (plasma, lanzamisiles, gatling, bolt) */
static const int hv_y[2] = { 147, 200 };

typedef struct { int cw, hv[2], os, es, deck_o, deck_e, mo, me; } p1_t;

static int heavy_on(const p1_t *p, int i)                 /* la carta de equipo de la izquierda (fila i) esta elegida */
{
    int k = cartas_eq_bit(p->deck_e, i * 4);
    return k >= 0 && (p->es & (1 << k));
}

static void card_xy(int is_eq, int slot, int *x, int *y)
{
    if (is_eq) { *x = 72 + (slot & 3) * 24; *y = slot < 4 ? 147 : 200; }
    else { *x = 184 + (slot & 1) * 24; *y = slot < 2 ? 147 : 200; }
}

static void p1_cmd(const p1_t *p, int i)
{
    int sel = p->cw == 0 || p->cw == i + 1;
    blk(cmd_key[i], cmd_x[i], 42, sel ? HAL_CIAN : HAL_AZUL, !sel);
}

static void p1_header(const p1_t *p)
{
    ui_clear(8, 11, 208, 21, HAL_NEGRO);
    comp_text(24, 21, 11, TXT(TX_CAB_COMANDANTE_ARMA), HAL_ROJO, HAL_TRANSP);
    if (p->cw) dim(8, 11, 208, 21);                          /* hay arma elegida: el texto se atenua */
}

static void p1_heavy(const p1_t *p, int i)
{
    int on = heavy_on(p, i);
    ui_clear(16, hv_y[i], 52, 33, HAL_NEGRO);
    blk(hv_key[p->hv[i]], 16, hv_y[i], HAL_CIAN, !on);
}

static void p1_card(const p1_t *p, int is_eq, int slot)
{
    int x, y, k = is_eq ? cartas_eq_bit(p->deck_e, slot) : bit_k(p->deck_o, slot), on;
    card_xy(is_eq, slot, &x, &y);
    if (k < 0) return;
    on = ((is_eq ? p->es : p->os) & (1 << k)) != 0;
    comp_block(is_eq ? cartas_eq_key(k) : cartas_ord_key(k), x, y, on ? HAL_BLANCO : (is_eq ? HAL_MAGENTA : HAL_VERDE));
}

static void p1_labels(const p1_t *p)
{
    char b[8];
    ui_clear(8, 116, 160, 21, HAL_NEGRO);
    comp_text(24, 126, 11, TXT(TX_CAB_SELECCIONA_EQUIPO), HAL_ROJO, HAL_TRANSP);
    if (pop(p->es) >= p->me) dim(8, 116, 160, 21);          /* 4 elegidas: el texto se atenua */
    ui_clear(176, 116, 72, 21, HAL_NEGRO);                  /* ORDENES sube una linea y debajo va el contador */
    comp_text(184, 116, 10, TXT(TX_ORDENES), HAL_ROJO, HAL_TRANSP);
    if (p->os) dim(176, 116, 72, 10);                       /* con orden elegida: se atenua */
    sprintf(b, "%d/1", p->os ? 1 : 0);
    comp_text(200, 126, 11, b, HAL_ROJO, HAL_TRANSP);
}

static void p1_hint(const p1_t *p)
{
    char b[40];
    if (pop(p->es) >= p->me) { hint(""); return; }          /* completo: sin mensaje */
    sprintf(b, TXT(TX_CLIC_CARTA), pop(p->es), p->me);
    hint(b);
}

/* fondo de la ventana de equipo (antes comp_draw_nt, ya eliminada): marco rojo, cruz de lineas, icono de los marines y flecha */
void pinta_pag_equipo(void)
{
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0, 0, 32, 24, HAL_ROJO);
    ui_clear(0, COMP_GY(9), 8, COMP_GH(9), HAL_NEGRO);           /* las teselas son transparentes: se borra lo que pisa cada remache */
    ui_clear(248, COMP_GY(9), 8, COMP_GH(9), HAL_NEGRO);
    marco_hline(0, 9, 32, HAL_ROJO);
    ui_clear(168, COMP_GY(9), 8, COMP_GH(9), HAL_NEGRO);         /* cruce con la vertical */
    ui_clear(168, COMP_GY(23), 8, COMP_GH(23), HAL_NEGRO);       /* y con el borde inferior */
    marco_vline(21, 9, 15, HAL_ROJO);
    comp_block(204, 224, 11, HAL_ROJO);                          /* icono de los marines */
    flecha();
}

static int pag_equipo(int g)
{
    hal_in in;
    p1_t p;
    int i, s, hov = -1, nh, x, y;
    sc_cartas_baraja(g, &p.deck_o, &p.deck_e);
    sc_cartas_limites(g, &p.mo, &p.me);
    sel_cur(g, &p.os, &p.es);
    p.cw = sc_grp[g].marinos[0].arma >= 7 ? sc_grp[g].marinos[0].arma - 6 : 0;
    p.hv[0] = sc_grp[g].c.arma_rel[0] >= 4 && sc_grp[g].c.arma_rel[0] <= 7 ? sc_grp[g].c.arma_rel[0] : 4;      /* arma de cada carta de relanzado */
    p.hv[1] = sc_grp[g].c.arma_rel[1] >= 4 && sc_grp[g].c.arma_rel[1] <= 7 && sc_grp[g].c.arma_rel[1] != p.hv[0] ? sc_grp[g].c.arma_rel[1] : (p.hv[0] == 5 ? 4 : 5);
    pinta_pag_equipo();
    for (i = 0; i < 3; i++) p1_cmd(&p, i);
    p1_header(&p);
    for (i = 0; i < 2; i++) p1_heavy(&p, i);
    for (s = 0; s < 8; s++) p1_card(&p, 1, s);
    for (s = 0; s < 4; s++) p1_card(&p, 0, s);
    p1_labels(&p);
    p1_hint(&p);
    ui_shot("t19_setup_equipo");
    ui_release();
    for (;;) {
        ui_begin(&in);
        nh = -1;                                                /* carta bajo el cursor: 0..3 orden, 4..11 equipo */
        for (s = 0; s < 4 && nh < 0; s++) { card_xy(0, s, &x, &y); if (ui_in(&in, x, y, x + 16, y + 32)) nh = s; }
        for (s = 0; s < 8 && nh < 0; s++) { card_xy(1, s, &x, &y); if (ui_in(&in, x, y, x + 16, y + 32)) nh = 4 + s; }
        if (nh != hov) {
            hov = nh;
            if (nh < 0) p1_hint(&p);
            else if (nh < 4) { i = bit_k(p.deck_o, nh); hint(i >= 0 ? cartas_ord_nom(i) : "-"); }
            else { i = cartas_eq_bit(p.deck_e, nh - 4); hint(i >= 0 ? cartas_eq_nom(i) : "-"); }
        }
        if (in.clicked & HAL_B_LEFT) {
            if (ui_in(&in, 228, 206, 252, 252)) {                /* flecha: siguiente ventana */
                if (sc_cartas_setup(g, p.os, p.es) == SC_OK) {
                    sc_grp[g].marinos[0].arma = (u8)(p.cw ? p.cw + 6 : 1);
                    for (i = 0; i < 2; i++) (void)sc_cartas_arma_rel(g, i, p.hv[i]);
                    return 1;
                }
                hint(TXT(TX_ELECCION_NO_VALIDA));
            } else if (nh >= 0) {
                int is_eq = nh >= 4, sl = is_eq ? nh - 4 : nh, k = is_eq ? cartas_eq_bit(p.deck_e, sl) : bit_k(p.deck_o, sl), cur = is_eq ? p.es : p.os, lim = is_eq ? p.me : 1;
                if (k >= 0) {
                    int before_h0 = heavy_on(&p, 0), before_h1 = heavy_on(&p, 1), full0 = pop(p.es) >= p.me, os0 = p.os;
                    if (cur & (1 << k)) cur &= ~(1 << k);
                    else if (!is_eq) cur = 1 << k;                                   /* ordenes: solo una, la nueva sustituye */
                    else if (pop(cur) < lim) cur |= 1 << k;
                    else hint(TXT(TX_LIMITE_EQUIPO));
                    if (is_eq) p.es = cur; else p.os = cur;
                    if (p.os != 0 && pop(p.es) >= p.me && !(os0 != 0 && full0)) ui_warp(240, 226);      /* solo teclado: ya completo, el cursor salta a la flecha */
                    if (is_eq) p1_card(&p, 1, sl);
                    else for (i = 0; i < 4; i++) p1_card(&p, 0, i);
                    if (heavy_on(&p, 0) != before_h0) p1_heavy(&p, 0);
                    if (heavy_on(&p, 1) != before_h1) p1_heavy(&p, 1);
                    if ((pop(p.es) >= p.me) != full0 || (p.os != 0) != (os0 != 0)) p1_labels(&p);
                    else if (!is_eq) p1_labels(&p);
                    p1_hint(&p);
                    hov = -2;
                }
            } else {
                for (i = 0; i < 3; i++)
                    if (on_blk(&in, cmd_key[i], cmd_x[i], 42)) {
                        int was = p.cw;
                        p.cw = (p.cw == i + 1) ? 0 : i + 1;
                        for (s = 0; s < 3; s++) p1_cmd(&p, s);
                        if ((was != 0) != (p.cw != 0)) p1_header(&p);
                        break;
                    }
                for (i = 0; i < 2; i++)
                    if (heavy_on(&p, i) && on_blk(&in, hv_key[p.hv[i]], 16, hv_y[i])) {
                        int a = p.hv[i], n;
                        for (n = 0; n < 4; n++) { a = a >= 7 ? 4 : a + 1; if (a != p.hv[1 - i]) break; }
                        p.hv[i] = a; p1_heavy(&p, i);
                    }
            }
        }
        if (in.keys_new & HAL_K_ENTER) {
            if (sc_cartas_setup(g, p.os, p.es) == SC_OK) {
                sc_grp[g].marinos[0].arma = (u8)(p.cw ? p.cw + 6 : 1);
                for (i = 0; i < 2; i++) (void)sc_cartas_arma_rel(g, i, p.hv[i]);
                return 1;
            }
        }
        if ((in.clicked & HAL_B_RIGHT) || (in.keys_new & HAL_K_ESC)) return 0;
        ui_end(&in);
    }
}

/* ------------------------------------------------------------------ ventana 2: armeria (4 marinos, 6 armas fijas) */
/* Las seis armas y sus dibujos son fijos (como en el original): gatling, lanzamisiles, plasma y tres bolt. Las pesadas solo estan disponibles si se
 * eligieron en la ventana anterior (su carta de mejora aparece junto al arma); si no, quedan tramadas y no se pueden coger. */
static const int arm_x[6] = { 16, 88, 16, 88, 16, 88 };
static const int arm_y[6] = { 74, 74, 137, 137, 200, 200 };
static const int arm_key[6] = { 234, 235, 183, 184, 184, 184 };
static const int arm_arma[6] = { 6, 5, 4, 7, 7, 7 };              /* gatling, lanzamisiles, plasma, 3 bolt (arma 7 del original) */
static const int card_x[2] = { 64, 136 };                       /* cartas de mejora junto a las dos primeras armas */
#define NOM_X0 168                                              /* espacio de los nombres: entre la vertical (x=160..167) y el marco (x=248) */
#define NOM_W  80
static const int nom_y[4] = { 74, 116, 158, 200 };

int arma_art(int arma) { return arma >= 4 && arma <= 7 ? hv_key[arma] : (arma ? 185 : 0); }

static void p2_arma(const int *cd, const int *mw, int w)
{
    int i, own = -1;
    for (i = 0; i < 4; i++) if (mw[i] == w) own = i;
    if (own >= 0) blk(arm_key[w], arm_x[w], arm_y[w], HAL_AZUL, 1);          /* equipada: tramada */
    else blk(arm_key[w], arm_x[w], arm_y[w], HAL_CIAN, 0);
    if (w < 2) {                                                              /* carta de mejora (relanzado): solo si se eligio en la ventana 1 */
        int cw, ch;
        if (comp_block_size(218, &cw, &ch) != 0) return;
        if (!cd[w]) ui_clear(card_x[w], 74, (cw + 3) & ~3, ch, HAL_NEGRO);
        else blk(218, card_x[w], 74, own >= 0 ? HAL_AZUL : HAL_BLANCO, own >= 0);
    }
}

static void p2_slot(const int *mw, int i, int cur)
{
    ui_clear(168, 42 + 42 * i, 80, 32, HAL_NEGRO);
    if (mw[i] >= 0) blk(arm_key[mw[i]], 184, 42 + 42 * i, i == cur ? HAL_CIAN : HAL_AZUL, i != cur);
    {   /* nombre centrado en la columna de la derecha (x = 168..247, 10 caracteres de 8 px como mucho); se borra solo su fila de 8 px */
        const char *nm = mar_nombre(nom_g, 1 + i);
        int n = (int)strlen(nm);
        if (n > 10) n = 10;
        ui_clear(NOM_X0, nom_y[i], NOM_W, 8, HAL_NEGRO);
        ui_text(NOM_X0 + (NOM_W - 8 * n) / 2, nom_y[i], nm, i == cur ? HAL_AMARILLO : HAL_MAGENTA, HAL_TRANSP);
    }
}

static void p2_fin(int g, const int *mw)
{
    int i;
    for (i = 0; i < 4; i++) sc_grp[g].marinos[1 + i].arma = (u8)(mw[i] >= 0 ? arm_arma[mw[i]] : 0);        /* sin arma: desarmado */
}

/* fondo de la ventana de armeria (antes comp_draw_nt, ya eliminada): marco rojo, linea vertical, icono de los marines y flecha */
void pinta_pag_armeria(void)
{
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0, 0, 32, 24, HAL_ROJO);
    ui_clear(160, COMP_GY(0), 8, COMP_GH(0), HAL_NEGRO);         /* remaches de la vertical sobre el borde superior e inferior */
    ui_clear(160, COMP_GY(23), 8, COMP_GH(23), HAL_NEGRO);
    marco_vline(20, 0, 24, HAL_ROJO);
    comp_block(204, 224, 11, HAL_ROJO);                          /* icono de los marines */
    flecha();
}


static int todos_armados(const int *mw)
{
    int i;
    for (i = 0; i < 4; i++) if (mw[i] < 0) return 0;
    return 1;
}

static int pag_armeria(int g)
{
    hal_in in;
    int cd[2], mw[4], i, w, cur = 0, k, own, os, es, de, dd, used[6];
    nom_g = sc_grp[g].capitulo >= 1 && sc_grp[g].capitulo <= 3 ? sc_grp[g].capitulo - 1 : g % 3;
    sel_cur(g, &os, &es);
    sc_cartas_baraja(g, &dd, &de);
    for (i = 0; i < 2; i++) { k = cartas_eq_bit(de, i * 4); cd[i] = k >= 0 && (es & (1 << k)); }
    for (w = 0; w < 6; w++) used[w] = 0;
    for (i = 0; i < 4; i++) {                                                 /* reparto actual del grupo (las armas pueden estar repetidas: bolt) */
        mw[i] = -1;
        for (w = 0; w < 6; w++)
            if (!used[w] && arm_arma[w] == sc_grp[g].marinos[1 + i].arma) { mw[i] = w; used[w] = 1; break; }
    }
    pinta_pag_armeria();
    for (w = 0; w < 6; w++) p2_arma(cd, mw, w);
    for (i = 0; i < 4; i++) p2_slot(mw, i, cur);
    ui_shot("t19_setup_marinos");
    ui_release();
    for (;;) {
        ui_begin(&in);
        if (in.clicked & HAL_B_LEFT) {
            if (ui_in(&in, 228, 206, 252, 252)) {                                          /* flecha: hecho (solo con los 4 marinos armados) */
                if (todos_armados(mw)) { p2_fin(g, mw); return 1; }
                hal_snd_play(HAL_SND_ERROR);
            }
            for (i = 0; i < 4; i++)
                if (ui_in(&in, 168, 42 + 42 * i, 248, 84 + 42 * i) && cur != i) { int o = cur; cur = i; p2_slot(mw, o, cur); p2_slot(mw, cur, cur); }
            for (w = 0; w < 6; w++)
                if (on_blk(&in, arm_key[w], arm_x[w], arm_y[w])) {
                    own = -1;
                    for (i = 0; i < 4; i++) if (mw[i] == w) own = i;
                    if (own >= 0) { mw[own] = -1; p2_arma(cd, mw, w); p2_slot(mw, own, cur); }            /* clic sobre un arma equipada: desarma */
                    else {
                        int old = mw[cur], o = cur;
                        mw[cur] = w;
                        p2_arma(cd, mw, w);
                        if (old >= 0) p2_arma(cd, mw, old);
                        for (k = 1; k <= 4; k++) if (mw[(cur + k) % 4] < 0) { cur = (cur + k) % 4; break; }
                        p2_slot(mw, o, cur);
                        if (cur != o) p2_slot(mw, cur, cur);
                        if (todos_armados(mw)) ui_warp(240, 226);                  /* solo teclado: salta a la flecha */
                    }
                    break;
                }
        }
        if (in.keys_new & HAL_K_ENTER) {
            if (todos_armados(mw)) { p2_fin(g, mw); return 1; }
            hal_snd_play(HAL_SND_ERROR);
        }
        if ((in.clicked & HAL_B_RIGHT) || (in.keys_new & HAL_K_ESC)) return 0;
        ui_end(&in);
    }
}

int cartas_setup_grupo(int g)
{
    int st = 0;
    for (;;) {
        if (st == 0) { if (!pag_equipo(g)) return 0; st = 1; }
        else { if (pag_armeria(g)) return 1; st = 0; }
    }
}

/* ------------------------------------------------------------------ Status y Load (marco rojo del informe, boton de la esquina) */
static void fondo(void)
{
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0, 0, 32, 24, HAL_ROJO);
}

static int n_mask(unsigned m)
{
    int i, n = 0;
    for (i = 0; i < sc_cam_nmis; i++) if (m & (1u << i)) n++;
    return n;
}

#define ST_ASC_X 100                                   /* boton: mitad derecha de las 2 lineas libres (filas 4 y 5), 15 puntos de alto: no pisa la fila 6 */
#define ST_ASC_Y (COMP_GY(4) + 3)
#define ST_ASC_W 92
#define ST_ASC_H 15
#define K_INSIGNIA 194                                 /* escudo con cruz (16 de ancho, 21 de alto en QL) */

/* ESTADO del grupo (original bank2:8A12): graduacion, misiones, insignias, victimas, boton de ascenso (4 insignias = 1 rango) y codigo de grabacion */
static void status_draw(int g)
{
    char b[64], c[32], l1[32], l2[32];
    int rg = sc_grp[g].rango >= 1 && sc_grp[g].rango <= 6 ? sc_grp[g].rango - 1 : 0, cp = sc_grp[g].capitulo, ci = cp >= 1 && cp <= 3 ? cp - 1 : 0;
    static const u8 logo[3] = { 204, 206, 205 }, tinta[3] = { HAL_ROJO, HAL_AMARILLO, HAL_CIAN };
    unsigned jug = sc_grp[g].jugadas | sc_grp[g].misiones;
    int i, w, h, n, ex;
    char *sp;
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    marco_draw(0, 0, 32, 24, ci == 0 ? HAL_AZUL : HAL_ROJO);                  /* Blood Angels: azul; los otros dos: rojo */
    if (comp_block_size(logo[ci], &w, &h) == 0) comp_block(logo[ci], 248 - w, COMP_GY(1), tinta[ci]);
    comp_text_c(128, COMP_GY(1), COMP_GH(1), TXT(TX_REGISTRO_GRUPO), HAL_AMARILLO, HAL_TRANSP);
    comp_text_c(128, COMP_GY(2), COMP_GH(2), grp_largo(ci), HAL_VERDE, HAL_TRANSP);
    comp_text_c(128, COMP_GY(3), COMP_GH(3), sc_txt_rango[rg], HAL_CIAN, HAL_TRANSP);
    sprintf(b, TXT(TX_MISIONES_GANADAS), n_mask(jug), n_mask(sc_grp[g].misiones));
    comp_text(16, COMP_GY(6), COMP_GH(6), b, HAL_BLANCO, HAL_TRANSP);
    for (i = 0; i < sc_grp[g].c.insignias && i < 4; i++)                              /* insignias ganadas: amarillas si se pueden canjear por un rango, blancas si no */
        comp_block(K_INSIGNIA, 16 + 20 * i, COMP_GY(4), sc_puede_ascender(g) ? HAL_AMARILLO : HAL_BLANCO);
    if (sc_puede_ascender(g)) {
        ui_clear(ST_ASC_X, ST_ASC_Y, ST_ASC_W, ST_ASC_H, HAL_VERDE);
        ui_text(ST_ASC_X + (ST_ASC_W - 8 * (int)strlen(TXT(TX_ASCENDER))) / 2, ST_ASC_Y + 2, TXT(TX_ASCENDER), HAL_NEGRO, HAL_VERDE);
    }
    for (i = 0, n = 0; i < sc_cam_nmis && i < 12; i++) {                          /* misiones jugadas: * amarillo = ganada, X roja = perdida */
        int y = COMP_GY(8 + n);
        if (!(jug & (1u << i))) continue;
        comp_text(16, y, COMP_GH(8 + n), (sc_grp[g].misiones & (1u << i)) ? "*" : "X", (sc_grp[g].misiones & (1u << i)) ? HAL_AMARILLO : HAL_ROJO, HAL_TRANSP);
        sprintf(b, "%2d", i + 1);
        comp_text(32, y, COMP_GH(8 + n), b, HAL_ROJO, HAL_TRANSP);
        strncpy(b, sc_txt_mision[i], 24); b[24] = 0;
        comp_text(56, y, COMP_GH(8 + n), b, HAL_MAGENTA, HAL_TRANSP);
        n++;
    }
    strncpy(l1, TXT(TX_CODIGO_GUARDADO), 31); l1[31] = 0;                         /* "CODIGO DE" / "GUARDADO": partido por el ultimo espacio */
    l2[0] = 0;
    sp = strrchr(l1, ' ');
    if (sp) { *sp = 0; strcpy(l2, sp + 1); }
    ex = 224 - 88 - 24;                                                                /* los codigos acaban junto a la flecha */
    comp_text(ex - 8 - 8 * (int)(strlen(l1) > strlen(l2) ? strlen(l1) : strlen(l2)), COMP_GY(21), COMP_GH(21), l1, HAL_AMARILLO, HAL_TRANSP);
    comp_text(ex - 8 - 8 * (int)(strlen(l1) > strlen(l2) ? strlen(l1) : strlen(l2)), COMP_GY(22), COMP_GH(22), l2, HAL_AMARILLO, HAL_TRANSP);
    sc_codigo_generar(g, c);
    memcpy(b, c, 11); b[11] = 0;                        /* 21 digitos: los 11 primeros son los del juego original */
    comp_text(ex, COMP_GY(21), COMP_GH(21), b, HAL_BLANCO, HAL_TRANSP);
    memcpy(b, c + 11, 10); b[10] = 0;
    comp_text(ex, COMP_GY(22), COMP_GH(22), b, HAL_BLANCO, HAL_TRANSP);
    w = 8 * (int)strlen(TXT(TX_VICTIMAS));                                       /* BAJAS pegado al borde derecho, en las 2 filas libres; el numero centrado debajo */
    comp_text(248 - w, COMP_GY(4), COMP_GH(4), TXT(TX_VICTIMAS), HAL_AMARILLO, HAL_TRANSP);
    sprintf(b, "%d", (int)sc_grp[g].victimas);
    comp_text(248 - w / 2 - 4 * (int)strlen(b), COMP_GY(5), COMP_GH(5), b, HAL_BLANCO, HAL_TRANSP);
    flecha();
}

void cartas_status(int g)
{
    hal_in in;
    status_draw(g);
    ui_shot("t19_status");
    ui_release();
    for (;;) {
        ui_begin(&in);
        if ((in.clicked & HAL_B_LEFT) && sc_puede_ascender(g) && ui_in(&in, ST_ASC_X, ST_ASC_Y, ST_ASC_X + ST_ASC_W, ST_ASC_Y + ST_ASC_H)) {
            if (sc_ascender(g) == SC_OK) { hal_snd_play(HAL_SND_MENU); status_draw(g); ui_release(); }
        }
        if (((in.clicked & HAL_B_LEFT) && ui_in(&in, 228, 206, 252, 252)) || (in.keys_new & (HAL_K_ENTER | HAL_K_ESC)) || (in.clicked & HAL_B_RIGHT)) return;
        ui_end(&in);
    }
}

/* ------------------------------------------------------------------ Load: teclado hexadecimal
 * Pantalla de 32x24 celdas: fila 0 = titulo; marco magenta de 19x19 celdas (cols 4..22, filas 1..19) con las 16 teclas de 3x3 teselas (24x30 puntos, una
 * celda de separacion); debajo, marco de 21x4 (cols 3..23, filas 20..23) con los dos codigos; DEL a la derecha de ese marco y la flecha de confirmar.
 * La tecla = 9 teselas de marco_tiles (ui_teclas/tecla_00..08, claves K_TECLA..) sobre fondo cian, y el caracter de la fuente a doble tamano.
 * Teclado fisico: 0..9, A..F y SHIFT + cursor izquierdo = borrar (hal_hexkeys). */
#define K_TECLA 239                                  /* QLA_UI_UI_TECLAS_TECLA_00 (esquinas, bordes, centro; 3x3) */
#define LD_COL0 6                                    /* primera columna de teclas (celdas) */
#define LD_ROW0 3                                    /* primera fila de teclas (celdas) */
#define LD_TXT_X 32                                  /* texto de los codigos: columna 7 */
#define LD_TXT_ROW 21                                /* filas 21 y 22 */

static int key_x(int i) { return 8 * (LD_COL0 + 4 * (i & 3)); }
static int key_row(int i) { return LD_ROW0 + 4 * (i >> 2); }

static void key_draw(int i, int pressed)
{
    int x = key_x(i), row = key_row(i), y = COMP_GY(row), h = COMP_GY(row + 3) - y, r, c;
    char t[2];
    ui_clear(x, y, 24, h, HAL_NEGRO);                                /* tecla: tesela cian sobre negro; pulsada: solo el caracter pasa a negro */
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++) (void)comp_tile(K_TECLA + 3 * r + c, x + 8 * c, COMP_GY(row + r), HAL_CIAN);
    t[0] = (char)(i < 10 ? '0' + i : 'A' + i - 10); t[1] = 0;
    ui_text(x + 8, y + (h - 11) / 2, t, pressed ? HAL_NEGRO : HAL_AZUL, HAL_TRANSP);
}

static void del_pos(int *x, int *y)                  /* a la derecha del marco de los codigos, centrado con la flecha (y = 210..242) */
{
    int w = 24, h = 11;
    (void)comp_block_size(K_DEL, &w, &h);
    *x = (232 - 2 - w) & ~3; *y = 226 - h / 2;
}

static void load_display(const char *c, int n)
{
    char b[16];
    int i, j;
    for (j = 1; j >= 0; j--) {
        int len = j == 0 ? SC_COD_LEGACY : SC_COD_EXPANDED - SC_COD_LEGACY;
        for (i = 0; i < len; i++) { int k = j * SC_COD_LEGACY + i; b[i] = k < n ? c[k] : '_'; }
        b[len] = ' '; b[len + 1] = 0;
        ui_text(LD_TXT_X + 56, COMP_GY(LD_TXT_ROW + j), b, HAL_BLANCO, HAL_NEGRO);
    }
}

static void load_title(const char *t, int ink, int cx)   /* sin los espacios finales (el texto del .ini va relleno) para centrarlo bien */
{
    char b[40];
    int n;
    strncpy(b, t, 39); b[39] = 0;
    for (n = (int)strlen(b); n > 0 && b[n - 1] == ' '; n--) b[n - 1] = 0;
    ui_clear(0, COMP_GY(0), 256, COMP_GH(0), HAL_NEGRO);
    comp_text_c(cx, COMP_GY(0), COMP_GH(0), b, ink, HAL_TRANSP);
}

/* 11 digitos = Legacy (codigo del juego original); 21 = Expanded (11 originales + 10 de cartas y armas) */
int cartas_load(int g)
{
    hal_in in;
    char c[32], t[24];
    unsigned long prev = 0UL, now, nw;
    int n = 0, i, ok, dx, dy;
    cur_hide();
    hal_rect(0, 0, HAL_W, HAL_H, HAL_NEGRO);
    load_title(TXT(TX_CARGAR_GRUPO), HAL_AMARILLO, 112);
    marco_draw(4, 1, 19, 19, HAL_MAGENTA);
    marco_draw(3, 20, 21, 4, HAL_MAGENTA);
    for (i = 0; i < 16; i++) key_draw(i, 0);
    sprintf(t, "%-7.7s", TXT(TX_EXPANDED)); ui_text(LD_TXT_X, COMP_GY(LD_TXT_ROW + 1), t, HAL_CIAN, HAL_NEGRO);   /* la de abajo primero: la caja de la de arriba pisa la inferior */
    sprintf(t, "%-7.7s", TXT(TX_LEGACY)); ui_text(LD_TXT_X, COMP_GY(LD_TXT_ROW), t, HAL_CIAN, HAL_NEGRO);
    del_pos(&dx, &dy);
    blk(K_DEL, dx, dy, HAL_CIAN, 0);
    flecha();
    load_display(c, 0);
    ui_shot("t19_load");
    ui_release();
    for (;;) {
        ui_begin(&in);
        now = hal_hexkeys();
        nw = now & ~prev; prev = now;
        for (i = 0; i < 16; i++)                                  /* teclado fisico: una pulsacion nueva = una tecla */
            if ((nw & (1UL << i)) && n < SC_COD_EXPANDED) { c[n++] = (char)(i < 10 ? '0' + i : 'A' + i - 10); key_draw(i, 1); load_display(c, n); ui_wait(3); key_draw(i, 0); if (n == SC_COD_EXPANDED) ui_warp(240, 226); }
        if ((nw & HAL_HEX_DEL) && n > 0) { n--; load_display(c, n); }
        if (in.clicked & HAL_B_LEFT) {
            for (i = 0; i < 16; i++) {
                int x = key_x(i), y = COMP_GY(key_row(i));
                if (ui_in(&in, x, y, x + 24, y + 30) && n < SC_COD_EXPANDED) {
                    c[n++] = (char)(i < 10 ? '0' + i : 'A' + i - 10);
                    key_draw(i, 1); load_display(c, n); ui_wait(3); key_draw(i, 0);
                    if (n == SC_COD_EXPANDED) ui_warp(240, 226);                 /* solo teclado: codigo completo, salta a la flecha */
                }
            }
            if (on_blk(&in, K_DEL, dx, dy) && n > 0) { n--; load_display(c, n); }
        }
        if (((in.clicked & HAL_B_LEFT) && ui_in(&in, 228, 206, 252, 252)) || (in.keys_new & HAL_K_ENTER)) {
            c[n] = 0;
            ok = sc_codigo_aplicar(g, c) != SC_COD_ERROR;
            if (ok) { cartas_status(g); return 1; }
            hal_snd_play(HAL_SND_ERROR);
            load_title(TXT(TX_CODIGO_NO_VALIDO), HAL_ROJO, 128);
            ui_wait(50);
            return 0;
        }
        if ((in.clicked & HAL_B_RIGHT) || (in.keys_new & HAL_K_ESC)) return 0;
        ui_end(&in);
    }
}

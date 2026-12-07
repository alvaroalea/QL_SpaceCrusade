/* sc_ia.c - turno alien (09_reglas_juego.md s5). C89, sin QDOS. Simplificaciones: doc/notas.md. */
#include "sc_ia.h"
#include "sc_juego.h"
#include "sc_dados.h"
#include "sc_rng.h"
#include "sc_reglas.h"

void (*sc_cb_ent_paso)(int e) = 0;      /* aviso tras cada paso de un alien (interfaz); 0 = ninguno */

#define RANGO_ALIEN 12

static const s8 DX[8] = { 0, 0, -1, 1, -1, 1, -1, 1 };
static const s8 DY[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
static const u8 MG[SC_NUM_MARINOS] = { 0,0,0,0,0, 1,1,1,1,1, 2,2,2,2,2 };

#define ES_ALIEN(e)   ((e)->oculta != SC_ENT_LIBRE && (e)->tipo >= 1 && (e)->tipo <= 8)
#define REVELADO(e)   (ES_ALIEN(e) && (e)->oculta != 0 && (e)->tipo <= 7)
#define BLIP(e)       (ES_ALIEN(e) && (e)->oculta == 0)

static int iabs(int v) { return v < 0 ? -v : v; }

/* marino que los aliens pueden ver/atacar (7927); macro: se llama en los bucles calientes de la IA */
#define valido(m) (SC_MV(m) && !sc_mr[m].en_nave)

#define mpos(m, px, py) (*(px) = sc_marp[m]->x, *(py) = sc_marp[m]->y)

/* ------------------------------------------------------------ aparicion (781A) */
static int cerca_de_marino(int x, int y, int r)
{
    int m, mx, my;
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!SC_MV(m)) continue;
        mpos(m, &mx, &my);
        if (iabs(mx - x) < r && iabs(my - y) < r) return 1;
    }
    return 0;
}

int sc_ia_aparecer(int n, int iniciales)
{
    const sc_regla_mision *rm = &sc_reglas_m[sc_st.mision];
    int placed = 0, i, lim, tries, x, y, k, tipo, idx, t;
    sc_entidad *q;
    while (placed < n) {
        if (sc_st.exist[1] + sc_st.exist[2] + sc_st.exist[3] + sc_st.exist[4] + sc_st.exist[5] +
            sc_st.exist[6] + sc_st.exist[7] + sc_st.exist[8] == 0) break;
        lim = iniciales ? rm->slots : SC_MAX_ENT;
        for (i = 0; i < lim; i++) if (sc_ent[i].oculta == SC_ENT_LIBRE) break;
        if (i >= lim) break;
        idx = -1;
        for (tries = 0; tries < 80; tries++) {
            x = rm->vx + sc_rng_n(rm->vw);
            y = rm->vy + sc_rng_n(rm->vh);
            if (x >= SC_MAPA_W || y >= SC_MAPA_H) continue;
            idx = SC_IDX(x, y);
            t = sc_mapa.celdas[idx] & 0x7F;
            if (t == 0 || t >= 0x10 || sc_occ[idx] || sc_rampa[idx] || cerca_de_marino(x, y, 6)) { idx = -1; continue; }
            break;
        }
        if (idx < 0) break;
        tipo = 0;
        for (tries = 0; tries < 10; tries++) {
            k = sc_rng_n(8) + 1;
            if (sc_st.exist[k]) { tipo = k; break; }
        }
        if (!tipo) for (k = 1; k <= 8; k++) if (sc_st.exist[k]) { tipo = k; break; }
        if (!tipo) break;
        q = &sc_ent[i];
        q->x = (u8)x; q->y = (u8)y;
        q->orient = (u8)(sc_rng_n(4) + 1);
        q->estado = sc_aliens_t[tipo].vida;
        q->oculta = 0;               /* blip */
        q->tipo = (u8)tipo; q->rd = 0; q->visible = 0; q->pad = 0;
        q->pv = 0;
        if (tipo == SC_ALIEN_MCAOS || tipo == SC_ALIEN_CCAOS) {   /* 781A: arma {3,5,6,0,0,0}[rand(6)] */
            k = sc_rng_n(6);
            q->pv = (u8)(k == 0 ? 3 : (k == 1 ? 5 : (k == 2 ? 6 : 0)));
        }
        q->r5 = 5; q->r6 = 1; q->r7 = 1;
        sc_occ[idx] = (u8)(0x40 + i);
        sc_st.exist[tipo]--;
        placed++;
    }
    return placed;
}

/* ------------------------------------------------------------ movimiento */
#define mover_ent sc_ent_mover

/* T017: el Acorazado ocupa 2x2 y se mueve en 4 direcciones comprobando las 4 celdas (C574, PM 4). BFS propio sobre la esquina
 * superior izquierda (sc_dist/sc_alcance son del movimiento 1x1 y no se tocan). */
static u8  d2[SC_MAPA_N];
static u16 q2[SC_MAPA_N];
static int q2n;

static int huella_libre(int x, int y, int e)
{
    int k, i;
    if (x < 0 || y < 0 || x + 1 >= SC_MAPA_W || y + 1 >= SC_MAPA_H) return 0;
    for (k = 0; k < 4; k++) {
        i = SC_IDX(x + (k & 1), y + (k >> 1));
        if ((sc_mapa.celdas[i] & 0x7F) >= 0x10) return 0;
        if (sc_occ[i] && sc_occ[i] != 0x40 + e) return 0;
    }
    return 1;
}

static void huella_occ(int e, int val)
{
    const sc_entidad *q = &sc_ent[e];
    int k;
    for (k = 0; k < 4; k++) sc_occ[SC_IDX(q->x + (k & 1), q->y + (k >> 1))] = (u8)val;
}

static int alcance2(int e, int rango)
{
    static const s8 ddx[4] = { 0, 0, -1, 1 }, ddy[4] = { -1, 1, 0, 0 };
    int h = 0, i, ci, cx, cy, k, nx, ny, ni;
    for (i = 0; i < SC_MAPA_N; i++) d2[i] = SC_DIST_NO;
    ci = SC_IDX(sc_ent[e].x, sc_ent[e].y);
    d2[ci] = 0; q2[0] = (u16)ci; q2n = 1;
    while (h < q2n) {
        ci = q2[h++];
        if (d2[ci] >= rango) continue;
        cx = ci % SC_MAPA_W; cy = ci / SC_MAPA_W;
        for (k = 0; k < 4; k++) {
            nx = cx + ddx[k]; ny = cy + ddy[k];
            if (!huella_libre(nx, ny, e)) continue;
            ni = SC_IDX(nx, ny);
            if (d2[ni] != SC_DIST_NO) continue;
            d2[ni] = (u8)(d2[ci] + 1); q2[q2n++] = (u16)ni;
        }
    }
    return q2n;
}

static void ir_hacia2(int e, int tx, int ty)
{
    static const s8 ddx[4] = { 0, 0, -1, 1 }, ddy[4] = { -1, 1, 0, 0 };
    sc_entidad *q = &sc_ent[e];
    int d = d2[SC_IDX(tx, ty)], i, k, cx = tx, cy = ty, nx, ny, found, pasos, px[16], py[16];
    if (d == SC_DIST_NO || d == 0 || d > 15) return;
    px[d - 1] = cx; py[d - 1] = cy;
    for (i = d - 1; i > 0; i--) {
        found = 0;
        for (k = 0; k < 4 && !found; k++) {
            nx = cx + ddx[k]; ny = cy + ddy[k];
            if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
            if (d2[SC_IDX(nx, ny)] == i) { found = 1; cx = nx; cy = ny; }
        }
        px[i - 1] = cx; py[i - 1] = cy;
    }
    pasos = d < q->r5 ? d : q->r5;
    if (pasos <= 0) return;
    {   /* paso a paso (mismo resultado final); la interfaz puede dibujar cada paso y recalcular lo que ven los marinos */
        int j;
        for (j = 0; j < pasos; j++) {
            mover_ent(e, px[j], py[j]);
            if (sc_cb_ent_paso) sc_cb_ent_paso(e);
        }
    }
    q->r5 = (u8)(q->r5 - pasos);
}

/* distancia (Chebyshev) entre el rectangulo 2x2 en (x,y) y la celda (mx,my) <= 1 */
static int ady2(int x, int y, int mx, int my)
{
    int dx = mx < x ? x - mx : (mx > x + 1 ? mx - x - 1 : 0);
    int dy = my < y ? y - my : (my > y + 1 ? my - y - 1 : 0);
    return (dx > dy ? dx : dy) <= 1;
}

static void vagar2(int e)
{
    sc_entidad *q = &sc_ent[e];
    int pm = q->r5, t, tx, ty;
    if (pm <= 0) return;
    alcance2(e, pm);
    for (t = 0; t < 20; t++) {
        tx = q->x + (int)sc_rng_n((u8)(pm + 1)) - (pm >> 1);
        ty = q->y + (int)sc_rng_n((u8)(pm + 1)) - (pm >> 1);
        if (tx < 0 || tx >= SC_MAPA_W || ty < 0 || ty >= SC_MAPA_H) continue;
        if (d2[SC_IDX(tx, ty)] == SC_DIST_NO || d2[SC_IDX(tx, ty)] == 0) continue;
        ir_hacia2(e, tx, ty);
        return;
    }
}

static void acercarse2(int e)
{
    sc_entidad *q = &sc_ent[e];
    int h, m, mx, my, ci, cx, cy, found = 0;
    alcance2(e, RANGO_ALIEN);
    for (h = 0; h < q2n && !found; h++) {         /* el BFS lista las celdas por distancia creciente */
        ci = q2[h]; cx = ci % SC_MAPA_W; cy = ci / SC_MAPA_W;
        for (m = 0; m < SC_NUM_MARINOS; m++) {
            if (!valido(m)) continue;
            mpos(m, &mx, &my);
            if (ady2(cx, cy, mx, my)) { found = 1; if (h > 0) ir_hacia2(e, cx, cy); break; }
        }
    }
    if (!found) vagar2(e);
    q->r6 = 0;
}

/* Camina por la ruta (distancias de sc_dist, calculadas desde la posicion actual) hacia (tx,ty), min(PM,largo) pasos. */
static void ir_hacia(int e, int tx, int ty)
{
    sc_entidad *q = &sc_ent[e];
    int d = sc_dist[SC_IDX(tx, ty)], i, k, cx = tx, cy = ty, nx, ny, found, pasos;
    int px[16], py[16];
    if (d == SC_DIST_NO || d == 0 || d > 15) return;
    px[d - 1] = cx; py[d - 1] = cy;
    for (i = d - 1; i > 0; i--) {
        found = 0;
        for (k = 0; k < 8 && !found; k++) {
            nx = cx + DX[k]; ny = cy + DY[k];
            if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
            if (sc_dist[SC_IDX(nx, ny)] == i) { found = 1; cx = nx; cy = ny; }
        }
        px[i - 1] = cx; py[i - 1] = cy;
    }
    pasos = d < q->r5 ? d : q->r5;
    if (pasos <= 0) return;
    {   /* paso a paso (mismo resultado final); la interfaz puede dibujar cada paso y recalcular lo que ven los marinos */
        int j;
        for (j = 0; j < pasos; j++) {
            mover_ent(e, px[j], py[j]);
            if (sc_cb_ent_paso) sc_cb_ent_paso(e);
        }
    }
    q->r5 = (u8)(q->r5 - pasos);
}

static void vagar(int e)
{
    sc_entidad *q = &sc_ent[e];
    int pm = q->r5, t, tx, ty;
    if (SC_ENT_2X2(q)) { vagar2(e); return; }
    if (pm <= 0) return;
    sc_alcance(q->x, q->y, pm, 0);
    for (t = 0; t < 20; t++) {
        tx = q->x + (int)sc_rng_n((u8)(pm + 1)) - (pm >> 1);
        ty = q->y + (int)sc_rng_n((u8)(pm + 1)) - (pm >> 1);
        if (tx < 0 || tx >= SC_MAPA_W || ty < 0 || ty >= SC_MAPA_H) continue;
        if (sc_dist[SC_IDX(tx, ty)] == SC_DIST_NO || sc_dist[SC_IDX(tx, ty)] == 0) continue;
        ir_hacia(e, tx, ty);
        return;
    }
}

/* Objetivo: celda alcanzable adyacente (8 vecinas) a un marino con menor distancia (7458/7495). */
static void acercarse(int e)
{
    sc_entidad *q = &sc_ent[e];
    int m, mx, my, k, nx, ny, d, bd = 255, bx = -1, by = -1;
    if (SC_ENT_2X2(q)) { acercarse2(e); return; }
    sc_alcance(q->x, q->y, RANGO_ALIEN, 0);
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!valido(m)) continue;
        mpos(m, &mx, &my);
        for (k = 0; k < 8; k++) {
            nx = mx + DX[k]; ny = my + DY[k];
            if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
            d = sc_dist[SC_IDX(nx, ny)];
            if (d != SC_DIST_NO && d < bd) { bd = d; bx = nx; by = ny; }
        }
    }
    if (bx >= 0) { if (bd > 0) ir_hacia(e, bx, by); }
    else vagar(e);
    q->r6 = 0;
}

/* ------------------------------------------------------------ ataques */
/* Marinos validos que se ven desde (ox,oy), en orden de m, en cand[]. Solo se lanzan rayos si algun marino esta en la misma
 * region transparente y, entonces, hasta la distancia del mas lejano de ellos. primero=1: basta saber si hay alguno. */
static int marinos_visibles(int ox, int oy, int *cand, int primero)
{
    int m, mx, my, n = 0, r = -1, d, e, pos[SC_NUM_MARINOS], nc = 0, c[SC_NUM_MARINOS];
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!valido(m)) continue;
        mpos(m, &mx, &my);
        if (!SC_PV(ox, oy, mx, my)) continue;
        d = mx - ox; if (d < 0) d = -d;
        e = my - oy; if (e < 0) e = -e;
        if (e > d) d = e;
        if (d > r) r = d;
        c[nc] = m; pos[nc] = SC_IDX(mx, my); nc++;
    }
    if (nc == 0) return 0;
    sc_vision_r(ox, oy, r);
    for (m = 0; m < nc; m++)
        if (sc_vis[pos[m]]) { cand[n++] = c[m]; if (primero) return n; }
    return n;
}

/* T017: marinos visibles desde cualquiera de las 4 celdas del Acorazado (sin que sus propias celdas tapen los rayos) */
static int marinos_visibles2(int e, int *cand, int primero)
{
    const sc_entidad *q = &sc_ent[e];
    int k, j, nn, n = 0, m, tmp[SC_NUM_MARINOS];
    u8 vis[SC_NUM_MARINOS];
    for (m = 0; m < SC_NUM_MARINOS; m++) vis[m] = 0;
    huella_occ(e, 0);
    for (k = 0; k < 4; k++) {
        nn = marinos_visibles(q->x + (k & 1), q->y + (k >> 1), tmp, primero);
        for (j = 0; j < nn; j++) vis[tmp[j]] = 1;
    }
    huella_occ(e, 0x40 + e);
    for (m = 0; m < SC_NUM_MARINOS; m++) if (vis[m]) cand[n++] = m;
    return n;
}

/* misma tirada que sc_tirada (mismo orden y mismo azar: ligeros y luego pesados) dejando el valor de cada dado en t, para mostrarla */
static int tirada_info(int lig, int pes, sc_tirada_info *t)
{
    int i, v, tot = 0, md = 0;
    if (lig > 8) lig = 8;
    if (pes > 4) pes = 4;
    t->nl = (u8)lig; t->np = (u8)pes; t->rel = 0; t->ri = 0; t->antes = 0;
    for (i = 0; i < lig; i++) { v = sc_dado_ligero(); t->vl[i] = (u8)v; tot += v; }
    for (i = 0; i < pes; i++) { v = sc_dado_pesado(); t->vp[i] = (u8)v; tot += v; if (v > md) md = v; }
    t->tot = (u8)tot; t->maxpes = (u8)md;
    return tot;
}

#define SGN(v) ((v) > 0 ? 1 : ((v) < 0 ? -1 : 0))

/* Eleccion de blanco del alien (DC2C -> 8EF5): hasta 10 sorteos de un marino valido al azar (8EF5: grupo activo al azar y marino 1..5,
 * reintenta si no vale; = uniforme entre los validos), sin los grupos con la carta DEFENSA (+2C b7). Vale el primero marcado en ok[]
 * (visible / adyacente). Si los 10 fallan no hay ataque y no se gasta la accion. -1 = ninguno. */
static int elegir_objetivo(const u8 *ok)
{
    int lst[SC_NUM_MARINOS], n = 0, m, t;
    for (m = 0; m < SC_NUM_MARINOS; m++)
        if (valido(m) && !(sc_grp[MG[m]].c.ev & SC_EVG_DEFENSA)) lst[n++] = m;
    if (n == 0) return -1;
    for (t = 0; t < 10; t++) {
        m = lst[sc_rng_n((u8)n)];
        if (ok[m]) return m;
    }
    return -1;
}

/* Marinos "marcados" desde (ox,oy) segun el patron del arma (E094+4): 0 = vision 94C4; 1 = arma 6, 8 rectas hasta un muro (94E5) */
static void marcar_marinos(int ox, int oy, int lineas, u8 *ok)
{
    int m, mx, my, dx, dy, sx, sy, cx, cy, i, n, t, cand[SC_NUM_MARINOS];
    for (m = 0; m < SC_NUM_MARINOS; m++) ok[m] = 0;
    if (!lineas) {
        n = marinos_visibles(ox, oy, cand, 0);
        for (i = 0; i < n; i++) ok[cand[i]] = 1;
        return;
    }
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!valido(m)) continue;
        mpos(m, &mx, &my);
        dx = mx - ox; dy = my - oy;
        if (dx != 0 && dy != 0 && iabs(dx) != iabs(dy)) continue;
        sx = SGN(dx); sy = SGN(dy); cx = ox; cy = oy;
        for (;;) {
            t = sc_mapa.celdas[SC_IDX(cx, cy)] & 0x70;
            if (t == 0x10 || t == 0x20) break;
            if (cx == mx && cy == my) { ok[m] = 1; break; }
            cx += sx; cy += sy;
        }
    }
}

/* arma del alien (+0B): solo los tipos 4 y 5 la llevan ({3,5,6,0,0,0}, 781A); 0 = dados de la tabla del alien y efecto por defecto (arma 7) */
static int arma_alien(const sc_entidad *q)
{
    return (q->tipo == SC_ALIEN_MCAOS || q->tipo == SC_ALIEN_CCAOS) ? q->pv : 0;
}

/* Un ataque de DB0B ya con blanco m desde el origen (ox,oy): dados (DB35), efecto del arma (E094+6: 5 = D219 explosion, 6 = D244 linea
 * por el signo de dx/dy aunque no este alineado, resto = D274 una celda) y armadura del marino aplicada. */
static void disparo_efecto(int e, int w, int m, int ox, int oy, int lig, int pes)
{
    int sa, sd, md, total, tx, ty;
    sc_tirada(lig, pes, &sa, &sd, &md);
    total = sa + sd;
    mpos(m, &tx, &ty);
    if (w == 5) sc_explosion(tx, ty, total, md, -1, e);
    else if (w == 6) sc_linea_dano(ox, oy, SGN(tx - ox), SGN(ty - oy), total, -1, e);
    else sc_marino_dano(m, total, 0);
}

/* DC4A desde la celda (cx,cy): marca las 4 vecinas ortogonales, elige blanco (DC2C), dados melee de ambos y diferencia (armadura ignorada) */
static int melee_origen(int e, int cx, int cy)
{
    sc_entidad *q = &sc_ent[e];
    const sc_alien_t *t = &sc_aliens_t[q->tipo];
    int k, o, nx, ny, m, A, B, dif, hay = 0;
    u8 ok[SC_NUM_MARINOS];
    sc_marino *p;
    sc_ev_melee tmp, *lg;
    for (m = 0; m < SC_NUM_MARINOS; m++) ok[m] = 0;
    for (k = 0; k < 4; k++) {
        nx = cx + DX[k]; ny = cy + DY[k];
        if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
        o = sc_occ[SC_IDX(nx, ny)];
        if (o >= 1 && o <= SC_NUM_MARINOS && valido(o - 1)) { ok[o - 1] = 1; hay = 1; }
    }
    if (!hay) return 0;
    m = elegir_objetivo(ok);
    if (m < 0) return 0;
    p = &sc_grp[MG[m]].marinos[m - MG[m] * SC_MARINOS_GRUPO];
    lg = sc_mel_n < SC_MEL_LOG ? &sc_mel_log[sc_mel_n++] : &tmp;          /* la interfaz muestra primero la tirada del alien y luego la del marino */
    lg->e = (u8)e; lg->m = (s8)m;
    A = tirada_info(t->lig_m, t->pes_m, &lg->a);
    B = sc_armas[p->arma].pes_m;
    if (sc_mr[m].bomba) B = B + 2 > 4 ? 4 : B + 2;           /* Bomba de Fusion: +2 dados pesados tambien al defender */
    B = tirada_info(sc_armas[p->arma].lig_m, B, &lg->b);
    dif = A - B;
    if (dif > 0) sc_marino_dano(m, dif, 1);
    else if (dif < 0) sc_ent_dano(e, -dif, 1, -1);
    q->r7--;
    return 1;
}

/* 720D: cada alien una vez; el Acorazado (2x2) una vez desde cada una de sus 4 celdas (0,0),(1,0),(1,1),(0,1), cada una gasta 1 ataque */
static int melee(int e)
{
    static const s8 OX[4] = { 0, 1, 1, 0 }, OY[4] = { 0, 0, 1, 1 };
    sc_entidad *q = &sc_ent[e];
    const sc_alien_t *t = &sc_aliens_t[q->tipo];
    int c, n = 0;
    if (t->pes_m + t->lig_m == 0) return 0;
    for (c = 0; c < (SC_ENT_2X2(q) ? 4 : 1); c++) {
        if (!REVELADO(q) || q->r7 == 0 || sc_marinos_vivos() == 0) break;
        n += melee_origen(e, q->x + OX[c], q->y + OY[c]);
    }
    return n;
}

/* DB0B de un alien normal (una vez por pasada). Arma +0B != 0: sus dados de distancia (E094), su patron y su efecto. */
static int dispara(int e)
{
    sc_entidad *q = &sc_ent[e];
    const sc_alien_t *t = &sc_aliens_t[q->tipo];
    int w = arma_alien(q), lig = w ? sc_armas[w].lig_d : t->lig_d, pes = w ? sc_armas[w].pes_d : t->pes_d, m;
    u8 ok[SC_NUM_MARINOS];
    if (lig + pes == 0) return 0;
    marcar_marinos(q->x, q->y, w == 6, ok);
    m = elegir_objetivo(ok);
    if (m < 0) return 0;
    disparo_efecto(e, w, m, q->x, q->y, lig, pes);
    q->r7--;
    return 1;
}

/* Acorazado (71B5/71EA): tantos tandas como ataques le queden (armas 5 explosion, 6 linea, 7 una celda). Cada tanda prueba los origenes
 * (x+1,y), (x+1,y+1), (x,y+1) en ese orden (la celda (x,y) nunca es origen) y dispara UNA vez desde el primero con blanco; la tanda se
 * gasta aunque ninguno lo tenga. */
static void dispara_acor(int e)
{
    static const s8 OX[3] = { 1, 1, 0 }, OY[3] = { 0, 1, 1 };
    sc_entidad *q = &sc_ent[e];
    int tandas = q->r7, w, c, m, ox, oy;
    u8 ok[SC_NUM_MARINOS];
    for (w = 5; w <= 7 && tandas > 0; w++, tandas--) {
        if (!REVELADO(q) || sc_marinos_vivos() == 0) break;
        if (sc_armas[w].lig_d + sc_armas[w].pes_d == 0) continue;
        for (c = 0; c < 3; c++) {
            ox = q->x + OX[c]; oy = q->y + OY[c];
            huella_occ(e, 0);                                 /* el propio cuerpo no tapa los rayos (C228) */
            marcar_marinos(ox, oy, w == 6, ok);
            huella_occ(e, 0x40 + e);
            m = elegir_objetivo(ok);
            if (m < 0) continue;
            disparo_efecto(e, w, m, ox, oy, sc_armas[w].lig_d, sc_armas[w].pes_d);
            q->flags++;                                       /* disparos de este turno */
            break;
        }
    }
    q->r7 = 0;
}

static void ataques(void)
{
    int e;
    sc_entidad *q;
    for (e = 0; e < SC_MAX_ENT; e++) {               /* melee de todos (DC4A) */
        q = &sc_ent[e];
        if (REVELADO(q) && q->r7 > 0 && sc_marinos_vivos() > 0) melee(e);
    }
    for (e = 0; e < SC_MAX_ENT; e++) {               /* disparo de todos (DB0B; el Acorazado por tandas, 71A2) */
        q = &sc_ent[e];
        if (!REVELADO(q) || q->r7 == 0 || sc_marinos_vivos() == 0) continue;
        if (SC_ENT_2X2(q)) dispara_acor(e);
        else if (dispara(e)) { /* una accion */ }
    }
}

/* ------------------------------------------------------------ eventos (9490, tabla 2:8B66; T017: efectos reales de 11 s3) */
/* 8F1A: grupo activo al azar */
static int grupo_azar(void)
{
    int t, g;
    for (t = 0; t < 20; t++) { g = sc_rng_n(3); if (sc_grp[g].activo) return g; }
    for (g = 0; g < SC_NUM_GRUPOS; g++) if (sc_grp[g].activo) return g;
    return -1;
}

/* 8EF5: hasta 40 intentos de grupo + marino al azar vivo, fuera de la nave y de un grupo sin DEFENSA; solo no comandantes si pide */
static int marino_evento(int con_cmd)
{
    int t, m;
    for (t = 0; t < 40; t++) {
        m = sc_rng_n(3) * SC_MARINOS_GRUPO + sc_rng_n(5);
        if (SC_MV(m) && !sc_mr[m].en_nave && !(sc_grp[MG[m]].c.ev & SC_EVG_DEFENSA) && (con_cmd || m % SC_MARINOS_GRUPO)) return m;
    }
    return -1;
}

static int ranuras_libres(void)
{
    int i, n = 0;
    for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta == SC_ENT_LIBRE) n++;
    return n;
}

/* tirada de np dados pesados de un evento (mismo orden de azar que sc_tirada(0, np)); queda registrada en sc_ev_log para la interfaz */
static int ev_tirada(int msg, int m, int np, int *maxpes)
{
    sc_ev_tirada *r = sc_ev_n < 4 ? &sc_ev_log[sc_ev_n++] : 0;
    int i, v, tot = 0, md = 0;
    if (np > 4) np = 4;
    if (r) { r->msg = (u8)msg; r->m = (s8)m; r->t.nl = 0; r->t.np = (u8)np; r->t.rel = 0; r->t.ri = 0; r->t.antes = 0; }
    for (i = 0; i < np; i++) {
        v = sc_dado_pesado();
        tot += v; if (v > md) md = v;
        if (r) r->t.vp[i] = (u8)v;
    }
    if (r) { r->t.tot = (u8)tot; r->t.maxpes = (u8)md; }
    if (maxpes) *maxpes = md;
    return tot;
}

void sc_ia_evento(int k)
{
    int m, e, i, g, x, y, sa, md, a, usada;
    sc_entidad *q;
    switch (k) {
    case 0: case 1: case 2:                  /* banderas del grupo: armas pesadas / ordenes / comandante, hasta el fin de su proximo turno */
        g = grupo_azar();
        if (g >= 0) sc_grp[g].c.ev = (u8)(sc_grp[g].c.ev | (1 << k));
        break;
    case 3:                                  /* androide suicida: el primer Androide revelado estalla al final de la fase alien (una vez) */
        /* Z80 8BF3: sin limite por mision (solo el contador del evento, 1 y luego cada 3.o): marca al primer Androide revelado */
        for (e = 0; e < SC_MAX_ENT; e++)
            if (REVELADO(&sc_ent[e]) && sc_ent[e].tipo == SC_ALIEN_ANDROIDE) { sc_st.and_ent = (u8)(e + 1); sc_st.and_usado = 1; break; }
        break;
    case 4: case 5:                          /* fallo de androide (tipos 6,7) / ataque psiquico (tipos 1,2): pierden mover y atacar */
        for (e = 0; e < SC_MAX_ENT; e++) {
            q = &sc_ent[e];
            if (!REVELADO(q)) continue;
            if (k == 4 ? (q->tipo == 6 || q->tipo == 7) : (q->tipo == 1 || q->tipo == 2)) { q->r6 = 0; q->r7 = 0; }
        }
        break;
    case 6:                                  /* asalto mecanico: PM x2 de los tipos 6 y 7 */
        for (e = 0; e < SC_MAX_ENT; e++)
            if (REVELADO(&sc_ent[e]) && (sc_ent[e].tipo == 6 || sc_ent[e].tipo == 7)) sc_ent[e].r5 = (u8)(sc_ent[e].r5 * 2);
        break;
    case 7:                                  /* autodefensas: 1 dado pesado al marino (puede ser el comandante), con armadura */
        m = marino_evento(1);
        if (m >= 0) sc_marino_dano(m, ev_tirada(7, m, 1, 0), 0);
        break;
    case 8:                                  /* trampa explosion: un no comandante, 2 dados, explosion (centro = total, vecinas = dado maximo) */
        m = marino_evento(0);
        if (m >= 0) {
            mpos(m, &x, &y);
            sa = ev_tirada(8, m, 2, &md);
            sc_explosion(x, y, sa, md, -1, -1);
        }
        break;
    case 9:                                  /* reino del caos: >= 3 ranuras libres; 1 dado pesado, 3 (1/6) = el marino muere y nace un Marino del Caos */
        if (ranuras_libres() < 3) break;
        m = marino_evento(0);
        if (m < 0 || sc_mr[m].lleva_obj) break;
        sa = ev_tirada(21, m, 1, &md);
        if (sa != 3) break;
        mpos(m, &x, &y);
        a = sc_marp[m]->arma;
        sc_marino_dano(m, 99, 1);
        for (i = 0; i < SC_MAX_ENT && sc_ent[i].oculta != SC_ENT_LIBRE; i++) ;
        if (i >= SC_MAX_ENT) break;
        q = &sc_ent[i];
        q->x = (u8)x; q->y = (u8)y; q->orient = 1; q->estado = sc_aliens_t[SC_ALIEN_MCAOS].vida;
        q->oculta = SC_ALIEN_MCAOS; q->tipo = SC_ALIEN_MCAOS; q->visible = 0x80; q->rd = 0; q->flags = 0;
        q->pv = (u8)a;      /* conserva su arma (+0B) */
        q->r5 = (u8)sc_alien_mov(q); q->r6 = 0; q->r7 = 0;
        sc_occ[SC_IDX(x, y)] = (u8)(0x40 + i);
        break;
    case 10:                                 /* aviso de mision secundaria: a partir de aqui puntua. Z80 8B8D: BIT/RES 7,(9DFA); RET Z = de un solo uso;
                                              * si ya salio, el sorteo se pierde (turno sin evento, sin repetir la tirada) */
        if (!sc_st.sec_on) sc_st.sec_aviso = 1;
        sc_st.sec_on = 1;
        break;
    case 11:                                 /* controles principales: bandera 9DF9 (efecto de juego (P): ninguno) */
        sc_st.ctrl_on = 1;
        break;
    case 12:                                 /* sin municion: un no comandante con arma pesada la pierde y recibe la 1a de {7,8,9} libre del grupo */
        for (i = 0; i < 40; i++) {
            m = sc_rng_n(3) * SC_MARINOS_GRUPO + sc_rng_n(5);
            if (SC_MV(m) && m % SC_MARINOS_GRUPO && !(sc_grp[MG[m]].c.ev & SC_EVG_DEFENSA) &&
                sc_marp[m]->arma >= 3 && sc_marp[m]->arma <= 6) break;
        }
        if (i >= 40) break;
        g = MG[m];
        for (a = 7; a <= 9; a++) {
            usada = 0;
            for (e = 0; e < SC_MARINOS_GRUPO; e++) if (SC_MV(g * SC_MARINOS_GRUPO + e) && sc_marp[g * SC_MARINOS_GRUPO + e]->arma == a) usada = 1;
            if (!usada) break;
        }
        sc_marp[m]->arma = (u8)(a <= 9 ? a : 0);
        sc_mr[m].pm = sc_armas[sc_marp[m]->arma].mov;
        break;
    default:
        break;
    }
}

static void evento_aleatorio(void)
{
    int k = sc_rng_n(13);
    if (sc_st.ev_cont[k] > 0) sc_st.ev_cont[k]--;
    if (sc_st.ev_cont[k] == 0) {
        sc_st.ev_cont[k] = 3;
        sc_ia_evento(k);
    }
}

/* final de la fase alien (8C11): el Androide marcado por el evento 3 estalla con 2 dados pesados */
static void androide_explota(void)
{
    int e, x, y, sa, md;
    if (!sc_st.and_ent) return;
    e = sc_st.and_ent - 1;
    sc_st.and_ent = 0;
    if (sc_ent[e].oculta == SC_ENT_LIBRE || sc_ent[e].tipo != SC_ALIEN_ANDROIDE) return;
    x = sc_ent[e].x; y = sc_ent[e].y;
    sa = ev_tirada(13, -1, 2, &md);
    sc_explosion(x, y, sa, md, -1, e);
    sc_ent_dano(e, 99, 1, -1);
}

/* ------------------------------------------------------------ fase completa */
static int ve_marino(int e)
{
    int cand[SC_NUM_MARINOS];
    if (SC_ENT_2X2(&sc_ent[e])) return marinos_visibles2(e, cand, 1) > 0;
    return marinos_visibles(sc_ent[e].x, sc_ent[e].y, cand, 1) > 0;
}

void sc_ia_turno(void)
{
    int e, hay;
    sc_entidad *q;
    sc_ev_n = 0; sc_mel_n = 0;
    if (sc_st.primer_turno) sc_ia_aparecer(sc_reglas_m[sc_st.mision].slots, 1);
    for (e = 0; e < SC_MAX_ENT; e++) {                    /* reinicio (7101) */
        q = &sc_ent[e];
        if (!ES_ALIEN(q)) continue;
        q->r6 = 1; q->r7 = 1; q->flags = 0;
        q->r5 = (u8)(q->oculta == 0 ? 5 : sc_alien_mov(q));
        if (q->tipo == SC_ALIEN_ACORAZ) q->r7 = q->estado;
    }
    if (sc_st.primer_turno) return;                       /* 70A4: sin eventos en el primer turno (P: 09 s5 los pone antes del retorno) */
    evento_aleatorio();
    hay = sc_marinos_vivos() > 0;
    if (hay) {
        for (e = 0; e < SC_MAX_ENT; e++) {                /* blips (7278) */
            q = &sc_ent[e];
            if (!BLIP(q) || q->r6 == 0) continue;
            if (ve_marino(e)) { sc_ent_revelar(e); }      /* se revela y gana PM; actua como revelado abajo */
            else if (q->tipo != 8) { vagar(e); q->r6 = 0; }
        }
        ataques();
        for (e = 0; e < SC_MAX_ENT; e++) {                /* revelados (7282) */
            q = &sc_ent[e];
            if (REVELADO(q) && q->r6 > 0 && sc_marinos_vivos() > 0) acercarse(e);
        }
        ataques();
    }
    sc_ia_aparecer(sc_reglas_m[sc_st.mision].refuerzos, 0);   /* refuerzos (70D6) */
    androide_explota();
}

/* app_bot.c - jugador automatico PARA PRUEBAS (-DAPP_BOT): genera la entrada (posicion del cursor + clic) como lo haria una persona,
 * a partir del estado del juego; la interfaz real procesa cada clic (hit-test, dibujo, logica). No se compila en la version final.
 * Estrategia: cada marino dispara al alien/blip/objeto visible mas cercano; si no, avanza hacia el mas cercano; cuando todos han
 * actuado pulsa FIN DE TURNO. Parametros: BOT_MISION (1..12), BOT_NG (grupos). */
#ifdef APP_BOT
#include <stdio.h>
#include <string.h>
#include "app.h"

#ifndef BOT_NG
#define BOT_NG 1
#endif
#ifndef BOT_MISION
#define BOT_MISION 1
#endif

#ifdef APP_DEBUG
#define DBG(x) x
#else
#define DBG(x)
#endif


#define F_NOFIRE 1
#define F_NOMOVE 2
#define F_DONE   4
#define F_NODOOR 8

static int qx[8], qy[8], qn = 0, qh = 0, idle = 0, bx = 128, by = 128, last_state = -1;
static int phase = 0, menu_n = 0, cur = -1, bturno = 0, stall = 0;
#ifndef BOT_SCEN
static u8 flg[SC_NUM_MARINOS];
static u32 last_hash = 0;
static int pre_door = -1;
static u16 bq[SC_MAPA_N];
static int pre_d, pre_m, pre_x, pre_y, pre_valid = 0, pre_kind = 0;
#endif
static const int gxs[3] = { 24, 104, 184 };
#ifndef BOT_SCEN
static u8 loc_reach[SC_MAPA_N], loc_dt[SC_MAPA_N], loc_los[SC_MAPA_N];
#endif

static int iabs(int v) { return v < 0 ? -v : v; }
static void push(int x, int y) { if (qn < 8) { qx[qn] = x; qy[qn] = y; qn++; } }
#define ROW_Y(i) (53 + (((i) * 32 + 1) / 3))

static void click_cell(int cx, int cy)       /* clic en una celda: si no esta en la vista, antes centra con el minimapa */
{
    int sx, sy;
    bot_game_cell_screen(cx, cy, &sx, &sy);
    if (sx < 0) push(168 + cx * 2 + 1, 96 + cy * 2 + 1);
    else push(sx, sy);
}

static int in_view(int cx, int cy) { int sx, sy; bot_game_cell_screen(cx, cy, &sx, &sy); return sx >= 0; }

static void end_turn_click(void) { push(8 + 7 * 16 + 8, 212 + 12); }

#ifndef BOT_SCEN
static void new_turn(void)
{
    int m;
    for (m = 0; m < SC_NUM_MARINOS; m++) flg[m] = 0;
    cur = -1; stall = 0;
    bturno = sc_st.turno;
}

/* devuelve la celda de la entidad mas cercana (Chebyshev) a (mx,my); -1 si no hay. only_los: solo las marcadas en loc_los */
static int nearest_ent(int mx, int my, int only_los, int rubble, int *tx, int *ty)
{
    int i, best = -1, bd = 999, d;
    for (i = 0; i < SC_MAX_ENT; i++) {
        const sc_entidad *e = &sc_ent[i];
        if (e->oculta == SC_ENT_LIBRE) continue;
        if (rubble ? !(e->tipo == 9 && !e->rd) : (e->tipo == 9 && !e->rd)) continue;
        if (only_los && !loc_los[SC_IDX(e->x, e->y)]) continue;
        d = iabs(e->x - mx); if (iabs(e->y - my) > d) d = iabs(e->y - my);
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) { *tx = sc_ent[best].x; *ty = sc_ent[best].y; }
    return best;
}

/* distancias desde (tx,ty) atravesando puertas (las unidades se ignoran): 255 = inalcanzable */
static void own_bfs(int tx, int ty)
{
    static const int ddx[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, ddy[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    int h = 0, t = 1, k, cx, cy, nx, ny, ni, tt;
    memset(loc_dt, 255, SC_MAPA_N);
    loc_dt[SC_IDX(tx, ty)] = 0; bq[0] = (u16)SC_IDX(tx, ty);
    while (h < t) {
        int c = bq[h++];
        cy = 0; cx = c; while (cx >= 40) { cx -= 40; cy++; }
        for (k = 0; k < 8; k++) {
            nx = cx + ddx[k]; ny = cy + ddy[k];
            if (nx < 0 || nx >= 40 || ny < 0 || ny >= 40) continue;
            ni = SC_IDX(nx, ny);
            if (loc_dt[ni] != 255) continue;
            tt = sc_mapa.celdas[ni] & 0x7F;
            if (!(tt < 0x10 || SC_ES_PUERTA(tt) || sc_rampa[ni])) continue;
            loc_dt[ni] = (u8)(loc_dt[c] + 1);
            bq[t++] = (u16)ni;
        }
    }
}

static int plan_game(void)
{
    int m, mx, my, tx, ty, i, k, bestc, bestd, dcur, n;
    const sc_mrt *r;
    u32 h;
    /* progreso: si el estado no cambia durante muchos pasos, fin de turno */
    h = sc_estado_hash() + (u32)app_sel * 977UL + (u32)app_view_ox * 31UL + (u32)app_view_oy * 7UL + (u32)sc_mr[app_sel < 0 ? 0 : app_sel].movs * 13UL
        + (u32)sc_mr[app_sel < 0 ? 0 : app_sel].disparos * 17UL;
    if (h == last_hash) stall++; else stall = 0;
    last_hash = h;
    if (sc_st.turno != bturno) new_turn();
    if (stall > 6) { end_turn_click(); return 1; }
    /* efecto del ultimo clic de accion: si no cambia nada, marcar el fallo */
    if (pre_valid && cur >= 0) {
        r = &sc_mr[cur];
        sc_marino_pos(cur, &mx, &my);
        if (pre_kind == 1 && r->disparos == pre_d) flg[cur] |= F_NOFIRE;
        if (pre_kind == 2 && r->movs == pre_m && mx == pre_x && my == pre_y) flg[cur] |= F_NOMOVE;
        if (pre_kind == 2 && r->movs != pre_m) flg[cur] &= (u8)~F_NOFIRE;      /* tras moverse puede volver a disparar */
    }
    if (pre_door >= 0) { if (SC_ES_PUERTA(sc_mapa.celdas[pre_door] & 0x7F) && cur >= 0) flg[cur] |= F_NODOOR; pre_door = -1; }
    pre_valid = 0;
    /* elegir marino */
    if (cur < 0 || !sc_marino_vivo(cur) || (flg[cur] & F_DONE)) {
        cur = -1;
        for (m = 0; m < SC_NUM_MARINOS; m++) if (sc_marino_vivo(m) && !(flg[m] & F_DONE)) { cur = m; break; }
        if (cur < 0) { end_turn_click(); return 1; }
    }
    r = &sc_mr[cur];
    sc_marino_pos(cur, &mx, &my);
    if (r->en_nave && !sc_st.primer_turno) { flg[cur] |= F_DONE; return 0; }
    if (app_sel != cur) {
        if (in_view(mx, my)) click_cell(mx, my);
        else { push(168 + mx * 2 + 1, 96 + my * 2 + 1); }
        if (in_view(mx, my)) { /* ya encolado */ }
        return 1;
    }
    /* disparo */
    if (r->disparos > 0 && !r->en_nave && !(flg[cur] & F_NOFIRE)) {
        const sc_arma_t *a = &sc_armas[sc_grp[cur / 5].marinos[cur % 5].arma];
        int can_shoot = (a->pes_d || a->lig_d);
        sc_vision(mx, my);
        memcpy(loc_los, sc_vis, SC_MAPA_N);
        i = nearest_ent(mx, my, 1, 0, &tx, &ty);
        if (i < 0) { i = nearest_ent(mx, my, 1, 1, &tx, &ty); if (i >= 0 && (iabs(tx - mx) > 2 || iabs(ty - my) > 2)) i = -1; }
        if (i >= 0) {
            int adj = (iabs(tx - mx) + iabs(ty - my) == 1);
            if (can_shoot || adj) {
                pre_d = r->disparos; pre_kind = 1; pre_valid = 1;
                if (app_view_ox <= tx && tx < app_view_ox + 9 && app_view_oy <= ty && ty < app_view_oy + 9) click_cell(tx, ty);
                else { push(168 + tx * 2 + 1, 96 + ty * 2 + 1); pre_valid = 0; }
                return 1;
            }
        }
        flg[cur] |= F_NOFIRE;
    }
    /* movimiento */
    if (r->movs > 0 && !(flg[cur] & F_NOMOVE)) {
        n = sc_alcance(mx, my, r->pm, 1);
        memcpy(loc_reach, sc_dist, SC_MAPA_N);
        (void)n;
        if (nearest_ent(mx, my, 0, 0, &tx, &ty) < 0) {      /* sin objetivos: explorar hacia el centro del mapa */
            int bd = 999, d, t;
            for (k = 0; k < SC_MAPA_N; k++) {
                int cy = 0, cx = k;
                while (cx >= 40) { cx -= 40; cy++; }
                t = sc_mapa.celdas[k] & 0x7F;
                if (t == 0 || t >= 0x10 || sc_occ[k] || sc_rampa[k]) continue;
                d = iabs(cx - 20); if (iabs(cy - 20) > d) d = iabs(cy - 20);
                if (d < bd) { bd = d; tx = cx; ty = cy; }
            }
            i = bd < 999 ? 1 : -1;
        } else i = 1;
        if (i >= 0) {
            own_bfs(tx, ty);                  /* distancias desde el objetivo atravesando puertas */
            dcur = loc_dt[SC_IDX(mx, my)];
            bestc = -1; bestd = dcur;
            for (k = 0; k < SC_MAPA_N; k++) {
                if (loc_reach[k] == SC_DIST_NO || loc_reach[k] == 0) continue;
                if (loc_dt[k] < bestd) { bestd = loc_dt[k]; bestc = k; }
            }
            DBG(fprintf(stderr, "bot mov m%d (%d,%d) target (%d,%d) dcur=%d bestd=%d bestc=%d\n", cur, mx, my, tx, ty, dcur, bestd, bestc));
#ifdef APP_DEBUG
            if (bestc < 0) {
                int yy, xx;
                for (yy = my - 4; yy <= my + 4; yy++) {
                    for (xx = mx - 6; xx <= mx + 6; xx++) {
                        if (xx < 0 || yy < 0 || xx > 39 || yy > 39) { fprintf(stderr, "  ."); continue; }
                        fprintf(stderr, " %02x", sc_mapa.celdas[SC_IDX(xx, yy)] & 0x7F);
                    }
                    fprintf(stderr, "   ");
                    for (xx = mx - 6; xx <= mx + 6; xx++) {
                        if (xx < 0 || yy < 0 || xx > 39 || yy > 39) { fprintf(stderr, "  ."); continue; }
                        fprintf(stderr, " %02x", sc_occ[SC_IDX(xx, yy)]);
                    }
                    fprintf(stderr, "   ");
                    for (xx = mx - 6; xx <= mx + 6; xx++) {
                        if (xx < 0 || yy < 0 || xx > 39 || yy > 39) { fprintf(stderr, "  ."); continue; }
                        fprintf(stderr, " %3d", loc_dt[SC_IDX(xx, yy)]);
                    }
                    fprintf(stderr, "\n");
                }
            }
#endif
            if (!(flg[cur] & F_NODOOR) && !r->en_nave) {          /* puerta adyacente en el camino: abrirla (accion gratuita) */
                static const int ddx[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, ddy[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
                for (k = 0; k < 8; k++) {
                    int nx = mx + ddx[k], ny = my + ddy[k], ni;
                    if (nx < 0 || nx >= 40 || ny < 0 || ny >= 40) continue;
                    ni = SC_IDX(nx, ny);
                    if (SC_ES_PUERTA(sc_mapa.celdas[ni] & 0x7F) && loc_dt[ni] < bestd) {
                        pre_door = ni;
                        if (in_view(nx, ny)) click_cell(nx, ny); else { push(168 + nx * 2 + 1, 96 + ny * 2 + 1); pre_door = -1; }
                        return 1;
                    }
                }
            }
            if (bestc >= 0) {
                int cy = 0, cx = bestc;
                if (app_mode != 1) { push(8 + 8, 210 + 12); return 1; }          /* sin el boton de mover (icono 1) no se camina */
                while (cx >= 40) { cx -= 40; cy++; }
                pre_m = r->movs; pre_x = mx; pre_y = my; pre_kind = 2; pre_valid = 1;
                if (app_view_ox <= cx && cx < app_view_ox + 9 && app_view_oy <= cy && cy < app_view_oy + 9) click_cell(cx, cy);
                else { push(168 + cx * 2 + 1, 96 + cy * 2 + 1); pre_valid = 0; }
                return 1;
            }
        }
        flg[cur] |= F_NOMOVE;
    }
    flg[cur] |= F_DONE;
    return 0;
}

#endif /* !BOT_SCEN */

#ifdef BOT_SCEN
/* ---- guion de victoria por mision (T019): como tests/test_t017.c t_victorias, pero con la accion decisiva hecha POR LA INTERFAZ (clics) ----
 * El guion coloca (teletransporta) a un marino junto al objetivo (la unica trampa del escenario, como colocar_marino de test_t017), lo selecciona con un clic,
 * pulsa en el objetivo (disparo, movimiento sobre el objeto o puerta, modo automatico) y, si la tirada no basta, AYUDA con una llamada directa a la logica
 * (bot_assists la cuenta). Al final suma puntos hasta el minimo (victoria_puntos) y pulsa FIN DE TURNO. */
int bot_assists = 0, bot_ui_hits = 0;
#ifndef BOT_WARM
#define BOT_WARM 0                 /* turnos de juego "normal" antes del guion: 3 marinos salen y avanzan y se pulsa FIN DE TURNO (la fase alien real corre) */
#endif
static int sc_cards = 0, sc_pts = 0, sc_att = 0, sc_atg = -1, sc_tele = 0, warm_t = 0;
static u8 warm_done[5];

static int is_tgt(const sc_entidad *e, int mis)
{
    if (e->oculta == SC_ENT_LIBRE) return 0;
    switch (mis) {
    case 1: return e->tipo == SC_ALIEN_ACORAZ;
    case 2: return e->tipo == 4 || e->tipo == 5;
    case 3: case 9: return e->tipo == 9 && e->rd == 1;
    case 4: case 5: case 12: return e->tipo == 9 && e->rd == 2;
    case 10: case 11: return e->tipo == 9 && e->rd == 3;
    }
    return 0;
}

static int cheb(int a, int b, int c, int d) { int x = iabs(a - c), y = iabs(b - d); return x > y ? x : y; }

/* celda libre de suelo junto a la entidad (diag=1: prefiere las diagonales, para que el clic sea un disparo y no un cuerpo a cuerpo) */
static int vecina(int ei, int *ox, int *oy)
{
    static const int ex[8] = { -1, 1, -1, 1, 0, 0, -1, 1 }, ey[8] = { -1, -1, 1, 1, -1, 1, 0, 0 };
    int xs[4], ys[4], n, c, k, nx, ny;
    if (sc_ent[ei].tipo == 9 && sc_ent[ei].rd == 2) { n = 1; xs[0] = sc_ent[ei].x; ys[0] = sc_ent[ei].y; }
    else n = sc_ent_celdas(ei, xs, ys);
    for (k = 0; k < 8; k++)
        for (c = 0; c < n; c++) {
            nx = xs[c] + ex[k]; ny = ys[c] + ey[k];
            if (nx < 0 || nx >= 40 || ny < 0 || ny >= 40) continue;
            if ((sc_mapa.celdas[SC_IDX(nx, ny)] & 0x7F) >= 0x10 || sc_occ[SC_IDX(nx, ny)] || sc_rampa[SC_IDX(nx, ny)]) continue;
            *ox = nx; *oy = ny; return 1;
        }
    return 0;
}

static void teleport(int m, int x, int y)
{
    int ox, oy;
    sc_marino_pos(m, &ox, &oy);
    sc_occ[SC_IDX(ox, oy)] = 0;
    sc_grp[m / 5].marinos[m % 5].x = (u8)x; sc_grp[m / 5].marinos[m % 5].y = (u8)y;
    sc_occ[SC_IDX(x, y)] = (u8)(m + 1);
    sc_mr[m].en_nave = 0;
    sc_vision(x, y);
    sc_revelar_vis();
    sc_tele++;
    game_touch();
}

static void click_icon(int k) { push(8 + k * 16 + 8, 210 + 12); }

static int plan_scen(void)
{
    int mis = BOT_MISION, m, mx, my, i, tgt = -1, tx, ty, k, r;
    if (sc_st.fin) return 0;
    for (m = 0; m < SC_NUM_MARINOS; m++) if (sc_marino_vivo(m)) break;
    if (m >= SC_NUM_MARINOS) { end_turn_click(); return 1; }
    for (k = 1; k < SC_NUM_MARINOS; k++)                       /* el primer marino (no comandante) del grupo 0 con disparo y movimiento por gastar */
        if (sc_marino_vivo(k) && sc_mr[k].disparos > 0 && sc_mr[k].movs > 0 && k < 5) { m = k; break; }
    sc_marino_pos(m, &mx, &my);
    if (!sc_cards) {                    /* usar una orden y un equipo desde las listas de los iconos 4 y 5 (primera carta usable de cada lista) */
        const sc_cartas *c = &sc_grp[0].c;
        int ro = -1, re = -1;
        sc_cards = 1;
        static const int seq[6] = { 0, 1, 2, 3, 5, 4 };           /* orden de pantalla de la lista */
        int q;
        for (q = 0, r = 0; q < 6; q++) {
            k = seq[q];
            if (!((c->ord_sel >> k) & 1)) continue;
            if (ro < 0 && ((c->ord >> k) & 1) && k != SC_ORD_SECCIONES && k != SC_ORD_PESADA) ro = r;
            r++;
        }
        for (k = 0, r = 0; k < 14; k++) {
            if (!((c->eq_sel >> k) & 1)) continue;
            if (re < 0 && ((c->eq >> k) & 1) && (((1u << k) & (SC_EQ_GRANADA | SC_EQ_BOMBA)) != 0)) re = r;
            r++;
        }
        if (ro >= 0) { click_icon(3); push(28, 31 + ro * 14 + 5); }
        if (re >= 0) { click_icon(4); push(28, 31 + re * 14 + 5); }
        DBG(fprintf(stderr, "bot cartas ro=%d re=%d\n", ro, re));
        if (qn) return 1;
    }
    if (sc_atg >= 0 && sc_att > 0 && !is_tgt(&sc_ent[sc_atg], mis)) { bot_ui_hits++; sc_atg = -1; sc_att = 0; }     /* el clic hizo el trabajo */
    if (sc_st.turno <= BOT_WARM) {                              /* turno de calentamiento: marinos 0..2 avanzan a la celda alcanzable mas lejana a la vista */
        if (warm_t != sc_st.turno) { warm_t = sc_st.turno; for (k = 0; k < 5; k++) warm_done[k] = 0; }
        for (k = 0; k < 3; k++) {
            if (warm_done[k] || !sc_marino_vivo(k) || sc_mr[k].movs == 0) continue;
            sc_marino_pos(k, &mx, &my);
            if (!in_view(mx, my)) { push(168 + mx * 2 + 1, 96 + my * 2 + 1); return 1; }
            if (app_sel != k) { click_cell(mx, my); return 1; }
            sc_alcance(mx, my, sc_mr[k].pm, 1);
            {
                int bi = -1, bd = 0, c, cx, cy;
                for (c = 0; c < SC_MAPA_N; c++) {
                    if (sc_dist[c] == SC_DIST_NO || sc_dist[c] == 0 || sc_rampa[c] || sc_occ[c]) continue;
                    cx = c % 40; cy = c / 40;
                    if (!in_view(cx, cy) || (sc_mapa.celdas[c] & 0x7F) >= 0x10) continue;
                    if (sc_dist[c] > bd) { bd = sc_dist[c]; bi = c; }
                }
                warm_done[k] = 1;
                if (bi >= 0) { click_cell(bi % 40, bi / 40); return 1; }
            }
        }
        end_turn_click();
        return 1;
    }
    for (i = 0; i < SC_MAX_ENT; i++) if (is_tgt(&sc_ent[i], mis)) { tgt = i; break; }
    if (mis == 6 && !sc_st.compuerta[0]) {                      /* M6: puerta exterior (con vecino 0x20 = vacio) y suelo contiguo */
        static const int ex[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, ey[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
        int d, found = -1, fx = 0, fy = 0, a;
        for (d = 0; d < SC_MAPA_N && found < 0; d++) {
            int dx, dy, vac = 0;
            if (!SC_ES_PUERTA(sc_mapa.celdas[d] & 0x7F)) continue;
            dx = d % 40; dy = d / 40;
            for (a = 0; a < 4; a++) {
                int nx = dx + ex[a], ny = dy + ey[a];
                if (nx >= 0 && nx < 40 && ny >= 0 && ny < 40 && (sc_mapa.celdas[SC_IDX(nx, ny)] & 0x7F) == 0x20) vac = 1;
            }
            if (!vac) continue;
            for (a = 0; a < 8; a++) {
                int nx = dx + ex[a], ny = dy + ey[a];
                if (nx >= 0 && nx < 40 && ny >= 0 && ny < 40 && (sc_mapa.celdas[SC_IDX(nx, ny)] & 0x7F) < 0x10 && !sc_occ[SC_IDX(nx, ny)] && !sc_rampa[SC_IDX(nx, ny)]) { fx = nx; fy = ny; found = d; break; }
            }
        }
        if (found >= 0) {
            tx = found % 40; ty = found / 40;
            if (cheb(mx, my, tx, ty) > 1) { teleport(m, fx, fy); return 1; }
            if (app_sel != m) { click_cell(mx, my); return 1; }
            if (sc_att == 0 && in_view(tx, ty)) { sc_att = 1; click_cell(tx, ty); return 1; }
            if (sc_att == 0) { push(168 + tx * 2 + 1, 96 + ty * 2 + 1); return 1; }
            if (!sc_st.compuerta[0]) { sc_abrir_puerta(m, tx, ty); bot_assists++; game_touch(); } else bot_ui_hits++;
            sc_att = 0;
            return 1;
        }
        sc_pts = 0;
    }
    if (tgt >= 0 && mis != 6) {
        sc_marino_pos(m, &mx, &my);
        tx = sc_ent[tgt].x; ty = sc_ent[tgt].y;
        if (tgt != sc_atg) { sc_atg = tgt; sc_att = 0; }
        if (mis == 12) {                                  /* el Cubo (portatil) se destruye con una explosion: no hay clic posible, ayuda directa */
            sc_explosion(tx, ty, 3, 3, 0, -1); bot_assists++; game_touch(); return 1;
        }
        {
            int xs[4], ys[4], n, near = 99;
            if (sc_ent[tgt].tipo == 9 && sc_ent[tgt].rd == 2) { n = 1; xs[0] = tx; ys[0] = ty; } else n = sc_ent_celdas(tgt, xs, ys);
            for (k = 0; k < n; k++) if (cheb(mx, my, xs[k], ys[k]) < near) near = cheb(mx, my, xs[k], ys[k]);
            if (near > 1) {
                int nx, ny;
                if (!vecina(tgt, &nx, &ny)) { sc_ent_dano(tgt, 9, 0, 0); bot_assists++; game_touch(); return 1; }
                teleport(m, nx, ny); return 1;
            }
        }
        if (app_sel != m) { if (in_view(mx, my)) click_cell(mx, my); else push(168 + mx * 2 + 1, 96 + my * 2 + 1); return 1; }
        if (sc_att == 0) {
            if (!in_view(tx, ty)) { push(168 + tx * 2 + 1, 96 + ty * 2 + 1); return 1; }
            sc_att = 1; click_cell(tx, ty);
            return 1;
        }
        ui_shot("t19_tras_clic");
        /* el clic ya se proceso y la entidad sigue: ayuda */
        if (mis == 4 || mis == 5) { sc_mr[m].movs = 1; sc_mover(m, tx, ty); }
        else sc_ent_dano(tgt, 9, 0, 0);
        bot_assists++; sc_att = 0; game_touch();
        return 1;
    }
    if (!sc_pts) {
        sc_pts = 1;
        sc_grp[0].contadores[0] = (u16)(sc_grp[0].contadores[0] + 120);       /* victoria_puntos de test_t017 */
        if (mis == 8) sc_grp[0].contadores[2] = (u16)(sc_grp[0].contadores[2] + 4);
        game_touch();
        return 1;
    }
    end_turn_click();
    return 1;
}
#endif /* BOT_SCEN */

int bot_input(hal_in *in)
{
    in->keys = 0; in->keys_new = 0; in->buttons = 0; in->clicked = 0;
    in->x = (s16)bx; in->y = (s16)by;
    if (app_state != last_state) {
        last_state = app_state; qn = qh = 0; idle = 4;
        if (app_state == S_MENU) phase = menu_n++;
        if (app_state == S_JUEGO) {
#ifndef BOT_SCEN
            new_turn(); last_hash = 0; pre_valid = 0;
#endif
        }
    }
    if (idle > 0) { idle--; return 1; }
    if (qh >= qn) {
        qn = qh = 0;
        switch (app_state) {
        case S_TITULO: push(128, 128); break;
        case S_MENU:
            if (phase == 0) push(128, 28); else if (phase == 1) push(128, 80); else push(120, 185);      /* 3a vez: START (aparece tras leer el briefing) */
            break;
        case S_GRUPOS: push(gxs[BOT_NG - 1] + 28, 50); push(130, 238); break;
        case S_SETUP:                       /* T019: pagina de marinos (clic) y pagina de equipo (cambia una orden y una carta de equipo, flecha = aceptar) */
            push(128, 128);
#ifdef BOT_SCEN
            push(190, 160); push(214, 160); push(150, 160); push(80, 215);
#endif
            push(240, 225); break;
        case S_LISTA: push(100, ROW_Y(BOT_MISION - 1) + 4); push(100, ROW_Y(BOT_MISION - 1) + 4); break;
        case S_BRIEF: push(128, 128); break;
        case S_INFORME: push(240, 225); break;
#ifdef BOT_SCEN
        case S_JUEGO: plan_scen(); break;
#else
        case S_JUEGO: if (!plan_game()) { if (!plan_game()) plan_game(); } break;
#endif
        default: break;
        }
        if (qn == 0) { idle = 1; return 1; }
    }
    bx = qx[qh]; by = qy[qh]; qh++;
    DBG(fprintf(stderr, "bot st=%d click (%d,%d) turno=%d sel=%d cur=%d\n", app_state, bx, by, sc_st.turno, app_sel, cur));
    in->x = (s16)bx; in->y = (s16)by;
    in->buttons = HAL_B_LEFT; in->clicked = HAL_B_LEFT;
    idle = (app_state == S_JUEGO) ? 2 : 6;
    return 1;
}
#endif

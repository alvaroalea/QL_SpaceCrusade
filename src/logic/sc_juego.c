/* sc_juego.c - logica de partida (T006). C89, sin QDOS. Ver sc_juego.h y doc/notas.md. */
#include "sc_juego.h"
#include "sc_reglas.h"
#include "sc_dados.h"
#include "sc_rng.h"
#include "sc_misiones.h"
#include "sc_campana.h"
#include "sc_ia.h"

sc_estado sc_st;
sc_mrt    sc_mr[SC_NUM_MARINOS];
sc_resg   sc_res[SC_NUM_GRUPOS];
u8 sc_occ[SC_MAPA_N];
u8 sc_rampa[SC_MAPA_N];
u8 sc_zona[SC_MAPA_N];
u8 sc_plat_id[3] = { 0, 1, 2 };
u8 sc_dist[SC_MAPA_N];
u8 sc_vis[SC_MAPA_N];

static u8 cola_x[SC_MAPA_N];
static u8 cola_y[SC_MAPA_N];

static const s8 DX[8] = { 0, 0, -1, 1, -1, 1, -1, 1 };   /* 0..3 ortogonales */
static const s8 DY[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
static const u8 MG[SC_NUM_MARINOS] = { 0,0,0,0,0, 1,1,1,1,1, 2,2,2,2,2 };
static const u8 MI[SC_NUM_MARINOS] = { 0,1,2,3,4, 0,1,2,3,4, 0,1,2,3,4 };
static const u8 ARMAS_DEF[SC_MARINOS_GRUPO] = { 1, 6, 5, 4, 7 };   /* 09 s0 */
/* baraja por capitulo (T017): 4 ordenes y 8 equipos (11 s4) */
static const u8  ORD_DECK[3] = { 0x0F, 0x1B, 0x33 };                 /* BA: fuego, movimiento, fotones, cuerpo a cuerpo; IF: fuego, movimiento, cuerpo a cuerpo, secciones; UM: fuego, movimiento, secciones, arma pesada (el orden de pantalla esta en app_cartas.c: ORD_SLOT) */
static const u16 EQ_DECK[3]  = { SC_EQ_BARAJA_BA, SC_EQ_BARAJA_IF, SC_EQ_BARAJA_UM };   /* comunes 1E..22 + 3 propias */
/* dados del arma: heavy = armas 3..6 (byte9 b7 de la tabla del Z80) */
#define PESADA(a) ((a) >= 3 && (a) <= 6)

#define MAR(m) (&sc_grp[MG[m]].marinos[MI[m]])
sc_marino *const sc_marp[SC_NUM_MARINOS] = {
    &sc_grp[0].marinos[0], &sc_grp[0].marinos[1], &sc_grp[0].marinos[2], &sc_grp[0].marinos[3], &sc_grp[0].marinos[4],
    &sc_grp[1].marinos[0], &sc_grp[1].marinos[1], &sc_grp[1].marinos[2], &sc_grp[1].marinos[3], &sc_grp[1].marinos[4],
    &sc_grp[2].marinos[0], &sc_grp[2].marinos[1], &sc_grp[2].marinos[2], &sc_grp[2].marinos[3], &sc_grp[2].marinos[4] };
#define ES_ALIEN(e) ((e)->oculta != SC_ENT_LIBRE && (e)->tipo >= 1 && (e)->tipo <= 8)
static int gat_m = -1, gat_r = 0;       /* canon de asalto: marino con tirada sobrante y valor que queda */
/* bajas de la accion en curso (la interfaz anima la explosion iso: bank0:D478 aliens, D3F4 marinos); k: 0 alien, 1 Acorazado, 2 marino */
int sc_baja_n = 0;
u8 sc_baja_x[16], sc_baja_y[16], sc_baja_k[16];
static void baja_reg(int x, int y, int k)
{
    if (sc_baja_n >= 16) return;
    sc_baja_x[sc_baja_n] = (u8)x; sc_baja_y[sc_baja_n] = (u8)y; sc_baja_k[sc_baja_n] = (u8)k;
    sc_baja_n++;
}

#define ES_OBJ(e)   ((e)->oculta != SC_ENT_LIBRE && (e)->tipo == 9)

static int iabs(int v) { return v < 0 ? -v : v; }
static int isgn(int v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }

void sc_occ_limpiar(void)
{
    int i;
    for (i = 0; i < SC_MAPA_N; i++) { sc_occ[i] = 0; sc_rampa[i] = 0; sc_zona[i] = 0; }
}

/* ---------------------------------------------------------------- movimiento (0xC547) */
/* T008: sin camina()/iabs() como funciones (una llamada de c68 cuesta 300-800 ciclos), sin limpiar 1600 bytes por llamada:
 * sc_dist solo se restaura en las celdas que puso la llamada anterior (la cola las lista todas). */
static int alc_n = -1;          /* celdas de la cola de la ultima llamada (-1: sc_dist aun sin inicializar) */

#ifdef SC_ASM
#define sc_alcance sc_alcance_c         /* T012: esta es la referencia en C; sc_alcance (abajo) llama al ensamblador */
#endif
/* capitulo de cada marino (solo se puede atravesar a los del propio capitulo): id 1..3 o 100+grupo si no tiene */
static u8 alc_mcap[SC_NUM_MARINOS + 1];
static u8 alc_ocap;
static int cap_id(int g)
{
    return sc_grp[g].capitulo >= 1 && sc_grp[g].capitulo <= 3 ? sc_grp[g].capitulo : 100 + g;
}

int sc_alcance(int x0, int y0, int rango, int rampa)
{
    int h, t, cx, cy, ci, d, np, ni;
    u8 *dist = sc_dist;
    const u8 *occ = sc_occ, *cel = sc_mapa.celdas, *ram = sc_rampa;
    if (rampa & 2) {
        for (h = 0; h < SC_NUM_MARINOS; h++) alc_mcap[h + 1] = (u8)cap_id(h / SC_MARINOS_GRUPO);
        h = sc_occ[SC_IDX(x0, y0)];
        alc_ocap = (u8)(h >= 1 && h <= SC_NUM_MARINOS ? alc_mcap[h] : 0);
    }
    if (alc_n < 0) for (h = 0; h < SC_MAPA_N; h++) dist[h] = SC_DIST_NO;
    else for (h = 0; h < alc_n; h++) dist[SC_IDX(cola_x[h], cola_y[h])] = SC_DIST_NO;
    dist[SC_IDX(x0, y0)] = 0;
    cola_x[0] = (u8)x0; cola_y[0] = (u8)y0; t = 1; h = 0;
#define ALC_TRY(OFF, NX, NY) \
    ni = ci + (OFF); \
    if (dist[ni] == SC_DIST_NO && (!occ[ni] || ((rampa & 2) && occ[ni] <= SC_NUM_MARINOS && (!alc_ocap || alc_mcap[occ[ni]] == alc_ocap))) && ((cel[ni] & 0x7F) < 0x10 || ((rampa & 1) && ram[ni]))) { \
        dist[ni] = (u8)np; cola_x[t] = (u8)(NX); cola_y[t] = (u8)(NY); t++; }
    while (h < t) {
        cx = cola_x[h]; cy = cola_y[h]; h++;
        ci = SC_IDX(cx, cy);
        d = dist[ci];
        if (d >= rango) continue;
        np = d + 1;
        if (cy > 0) { ALC_TRY(-40, cx, cy - 1) }
        if (cy < SC_MAPA_H - 1) { ALC_TRY(40, cx, cy + 1) }
        if (cx > 0) { ALC_TRY(-1, cx - 1, cy) }
        if (cx < SC_MAPA_W - 1) { ALC_TRY(1, cx + 1, cy) }
        if (cy > 0) {
            if (cx > 0) { ALC_TRY(-41, cx - 1, cy - 1) }
            if (cx < SC_MAPA_W - 1) { ALC_TRY(-39, cx + 1, cy - 1) }
        }
        if (cy < SC_MAPA_H - 1) {
            if (cx > 0) { ALC_TRY(39, cx - 1, cy + 1) }
            if (cx < SC_MAPA_W - 1) { ALC_TRY(41, cx + 1, cy + 1) }
        }
    }
#undef ALC_TRY
    alc_n = t;
    return t;
}
#ifdef SC_ASM
#undef sc_alcance
/* T012: BFS en ensamblador (src/asm/sc_asm.asm). Cola de indices propia (u16) y mascara de direcciones por celda (bordes). */
extern long sc_alcance_a(u8 *dist, const u8 *occ, const u8 *cel, const u8 *ram, u16 *q, const u8 *edge,
                         long x0, long y0, long rango, long rampa, long n_ant);
static u16 alc_q[SC_MAPA_N];
static u8 alc_edge[SC_MAPA_N];
static int alc_edge_ok = 0;
int sc_alcance(int x0, int y0, int rango, int rampa)
{
    int t;
    if (rampa & 2) {                      /* pasar sobre marinos: solo la referencia en C; el siguiente uso del asm vuelve a empezar de cero */
        alc_n = -1;                       /* la cola del asm (alc_q) no es la de la referencia (cola_x/cola_y) */
        t = sc_alcance_c(x0, y0, rango, rampa);
        alc_n = -1;
        return t;
    }
    if (!alc_edge_ok) {
        int i, x, y, m;
        for (i = 0; i < SC_MAPA_N; i++) {
            x = i % SC_MAPA_W; y = i / SC_MAPA_W; m = 0;
            if (y > 0) m |= 0x80;
            if (y < SC_MAPA_H - 1) m |= 0x40;
            if (x > 0) m |= 0x20;
            if (x < SC_MAPA_W - 1) m |= 0x10;
            if (y > 0 && x > 0) m |= 0x08;
            if (y > 0 && x < SC_MAPA_W - 1) m |= 0x04;
            if (y < SC_MAPA_H - 1 && x > 0) m |= 0x02;
            if (y < SC_MAPA_H - 1 && x < SC_MAPA_W - 1) m |= 0x01;
            alc_edge[i] = (u8)m;
        }
        alc_edge_ok = 1;
    }
    t = (int)sc_alcance_a(sc_dist, sc_occ, sc_mapa.celdas, sc_rampa, alc_q, alc_edge, x0, y0, rango, rampa, alc_n);
    alc_n = t;
    return t;
}
#endif

/* ---------------------------------------------------------------- vision (0x94C4) */
/* 160 rayos Bresenham hasta el borde. T008: un rayo recorre solo 3-4 celdas de media, asi que mandaba la sobrecarga
 * (visita() y iabs() como funciones, limpiar y contar 1600 celdas): ahora el rayo vl con indices lineales, el borrado
 * solo toca las celdas marcadas por la vision anterior (lista) y el total se cuenta al marcar. Resultado identico. */
static u16 vis_lista[SC_MAPA_N];
static int vis_n;

#define VIS_MARK(I) if (!vis[I]) { vis[I] = 1; vis_lista[vn++] = (u16)(I); }
#define VIS_RAYO(DX, DY) { \
    int dx_ = (DX), dy_ = (DY), adx_, ady_, sd_, sm_, major_, minor_, err_, i_ = i0, n_; \
    if (dx_ < 0) { adx_ = -dx_; sd_ = -1; } else { adx_ = dx_; sd_ = 1; } \
    if (dy_ < 0) { ady_ = -dy_; sm_ = -40; } else { ady_ = dy_; sm_ = 40; } \
    sd_ += sm_;                                    /* paso diagonal */ \
    if (ady_ < adx_) { major_ = adx_; minor_ = ady_; sm_ = (dx_ < 0) ? -1 : 1; } \
    else { major_ = ady_; minor_ = adx_; } \
    err_ = minor_ >> 1; n_ = major_ < rmax ? major_ : rmax; \
    while (n_ > 0) { \
        n_--; err_ += minor_; \
        if (err_ >= major_) { err_ -= major_; i_ += sd_; } else i_ += sm_; \
        if (occ[i_]) { VIS_MARK(i_) break; } \
        c_ = cel[i_] & 0x70; \
        if (c_ == 0) { VIS_MARK(i_) continue; } \
        if (c_ > 0x20) { VIS_MARK(i_) } \
        break; \
    } }

/* Como sc_vision pero cada rayo se corta a rmax pasos: marca exactamente las celdas a distancia de Chebyshev <= rmax
 * (el paso k de un rayo esta a distancia k). Para consultas que solo miran celdas cercanas. */
#ifdef SC_ASM
#define sc_vision_r sc_vision_r_c       /* T012: referencia en C; sc_vision_r (abajo) llama al ensamblador */
#endif
int sc_vision_r(int ox, int oy, int rmax)
{
    int k, t, vn, i0, c_;
    u8 *vis = sc_vis;
    const u8 *occ = sc_occ, *cel = sc_mapa.celdas;
    for (k = 0; k < vis_n; k++) vis[vis_lista[k]] = 0;
    i0 = SC_IDX(ox, oy);
    vn = 0;
    VIS_MARK(i0)
    for (t = 0; t < SC_MAPA_W; t++) { VIS_RAYO(t - ox, -oy) VIS_RAYO(t - ox, 39 - oy) }
    for (t = 1; t < SC_MAPA_H - 1; t++) { VIS_RAYO(-ox, t - oy) VIS_RAYO(39 - ox, t - oy) }
    vis_n = vn;
    return vn;
}
#ifdef SC_ASM
#undef sc_vision_r
extern long sc_vision_a(u8 *vis, u16 *lista, const u8 *occ, const u8 *cel, long ox, long oy, long rmax, long n_ant);
int sc_vision_r(int ox, int oy, int rmax)
{
    vis_n = (int)sc_vision_a(sc_vis, vis_lista, sc_occ, sc_mapa.celdas, ox, oy, rmax, vis_n);
    return vis_n;
}
#endif
int sc_vision(int ox, int oy) { return sc_vision_r(ox, oy, 99); }
#undef VIS_RAYO
#undef VIS_MARK


/* ---------------------------------------------------------------- regiones transparentes (T008)
 * Componentes 8-conexas de celdas por las que pasa la vision (tile & 0x70 == 0, sin contar ocupantes). Un rayo solo recorre
 * celdas 8-adyacentes: si el origen y el destino (ambos transparentes) estan en regiones distintas, el destino NO puede
 * verse. Se recalcula al iniciar la mision y al abrirse una puerta (unico cambio de tiles). Las consultas internas lo usan
 * para no lanzar los 160 rayos cuando es imposible; sc_vision() sigue siendo la primitiva exacta. */
u16 sc_reg[SC_MAPA_N];
static int mapa_ver = 0;
int sc_mapa_version(void) { return mapa_ver; }

void sc_regiones_calcular(void)
{
    int i, h, t, ci, cx, cy, id = 0;
    const u8 *cel = sc_mapa.celdas;
    for (i = 0; i < SC_MAPA_N; i++) sc_reg[i] = 0;
    for (i = 0; i < SC_MAPA_N; i++) {
        if ((cel[i] & 0x70) || sc_reg[i]) continue;
        id++;
        sc_reg[i] = (u16)id;
        cola_x[0] = (u8)(i % 40); cola_y[0] = (u8)(i / 40); t = 1; h = 0;
        while (h < t) {
            cx = cola_x[h]; cy = cola_y[h]; h++;
            ci = SC_IDX(cx, cy);
#define REG_TRY(OFF, NX, NY) \
            if (!sc_reg[ci + (OFF)] && !(cel[ci + (OFF)] & 0x70)) { sc_reg[ci + (OFF)] = (u16)id; cola_x[t] = (u8)(NX); cola_y[t] = (u8)(NY); t++; }
            if (cy > 0) { REG_TRY(-40, cx, cy - 1) }
            if (cy < SC_MAPA_H - 1) { REG_TRY(40, cx, cy + 1) }
            if (cx > 0) { REG_TRY(-1, cx - 1, cy) }
            if (cx < SC_MAPA_W - 1) { REG_TRY(1, cx + 1, cy) }
            if (cy > 0 && cx > 0) { REG_TRY(-41, cx - 1, cy - 1) }
            if (cy > 0 && cx < SC_MAPA_W - 1) { REG_TRY(-39, cx + 1, cy - 1) }
            if (cy < SC_MAPA_H - 1 && cx > 0) { REG_TRY(39, cx - 1, cy + 1) }
            if (cy < SC_MAPA_H - 1 && cx < SC_MAPA_W - 1) { REG_TRY(41, cx + 1, cy + 1) }
#undef REG_TRY
        }
    }
    alc_n = -1;      /* la cola de sc_alcance se ha usado como pila: sc_dist se reinicializa entera */
    mapa_ver++;
}

/* 0 = (tx,ty) NO puede verse desde (ox,oy); 1 = puede (o no se sabe) */
int sc_puede_ver(int ox, int oy, int tx, int ty)
{
    return SC_PV(ox, oy, tx, ty) ? 1 : 0;
}

/* mayor distancia de Chebyshev de (ox,oy) a un blip oculto de su region; -1 si no hay ninguno (nada que revelar) */
static int rango_blips(int ox, int oy)
{
    int i, r = -1, d, e, ti, k, nk, cx, cy;
    const sc_entidad *q = sc_ent;
    const u8 *cel = sc_mapa.celdas;
    const u16 *reg = sc_reg;
    int oi = SC_IDX(ox, oy), oc = cel[oi] & 0x70, ro = reg[oi];       /* origen: fuera del bucle */
    for (i = 0; i < SC_MAX_ENT; i++, q++) {
        if (q->oculta != 0 || q->tipo < 1 || q->tipo > 8) continue;
        nk = (q->tipo == SC_ALIEN_ACORAZ) ? 4 : 1;                     /* T017: el Acorazado ocupa 2x2 */
        for (k = 0; k < nk; k++) {
            cx = q->x + (k & 1); cy = q->y + (k >> 1);
            ti = SC_IDX(cx, cy);
            if (!(oc || (cel[ti] & 0x70) || reg[ti] == ro)) continue;  /* = !sc_puede_ver */
            d = cx - ox; if (d < 0) d = -d;
            e = cy - oy; if (e < 0) e = -e;
            if (e > d) d = e;
            if (d > r) r = d;
        }
    }
    return r;
}

/* vision del marino en (ox,oy) y revelado de los blips que ve (C29A); sin blips alcanzables no hace nada */
static void revelar_desde(int ox, int oy)
{
    int r = rango_blips(ox, oy);
    if (r < 0) return;
    sc_vision_r(ox, oy, r);
    sc_revelar_vis();
}

/* ---------------------------------------------------------------- consultas */
int sc_marino_vivo(int m)
{
    return SC_MV(m) ? 1 : 0;
}

int sc_marinos_vivos(void)
{
    int m, n = 0;
    for (m = 0; m < SC_NUM_MARINOS; m++) if (SC_MV(m)) n++;
    return n;
}

void sc_marino_pos(int m, int *x, int *y)
{
    sc_marino *p = MAR(m);
    *x = p->x; *y = p->y;
}

int sc_aliens_vivos(void)
{
    int i, n = 0;
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo >= 1 && sc_ent[i].tipo <= 7) n++;
    return n;
}

int sc_reserva_aliens(void)
{
    int k, n = 0;
    for (k = 1; k <= 7; k++) n += sc_st.exist[k];
    return n;
}

static int grupo_activo(int g) { return sc_grp[g].activo; }

static int supervivientes(int g)
{
    int i, n = 0;
    for (i = 0; i < SC_MARINOS_GRUPO; i++) if (SC_MV(g * SC_MARINOS_GRUPO + i)) n++;
    return n;
}

#define CONT(g, k) ((int)sc_grp[g].contadores[k])

/* puntuacion de un grupo sin bonos de objetivo/secundaria (9421 con grupo+3/+4 limpios) */
static u32 puntos_base(int g)
{
    u32 suma = 0;
    int i;
    for (i = 0; i < SC_NUM_CONTADORES; i++) suma += sc_grp[g].contadores[i];
    return sc_regla_puntuacion(suma, supervivientes(g), sc_reglas_m[sc_st.mision].pts_sup, sc_grp[g].marinos[0].pad[0], 0, 0);
}

static int portador(int g)
{
    int i;
    for (i = 0; i < SC_MARINOS_GRUPO; i++) {              /* M4/M5: el objeto cuenta si su portador sigue vivo y ha vuelto a la nave */
        int m = g * SC_MARINOS_GRUPO + i;
        if (SC_MV(m) && sc_mr[m].lleva_obj && sc_mr[m].en_nave) return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- objetivos y fin (T017)
 * Formulas de 11_misiones_cartas.md 2.6: rutinas bank0 DA5A..DAFE (cab[0x65] objetivo, cab[0x67] secundaria). */
int sc_valor_obj(int g)
{
    int one = (sc_st.n_grupos == 1);
    u32 p;
    switch (sc_st.mision) {
    case 0:  return CONT(g, 6);                              /* M1: Acorazado (k6) */
    case 1:  return CONT(g, 9) + CONT(g, 3) + CONT(g, 4);    /* M2: k9 + Marinos y Comandante del Caos */
    case 2:  return CONT(g, 8);                              /* M3: panel (entidad tipo 9) */
    case 3:                                                  /* M4 / M5: objeto recogido Y devuelto a la nave por un portador vivo */
    case 4:  return portador(g) ? 20 : 0;
    case 5:  return sc_st.compuerta[g] ? 0x80 : 0;           /* M6: abrir una compuerta exterior */
    case 6:                                                  /* M7: puntuacion; con 1 grupo 0 si < 30 */
        p = puntos_base(g);
        return (one && p < 30) ? 0 : (int)p;
    case 7:  return CONT(g, 2);                              /* M8: puntos de Robagenes */
    case 8:  return one ? (CONT(g, 8) == 12 ? 12 : 0) : CONT(g, 8);   /* M9: huevos */
    case 9: case 10: case 11: return CONT(g, 7);             /* M10..M12: objeto destruido */
    }
    return 0;
}

int sc_valor_sec(int g)
{
    int one = (sc_st.n_grupos == 1);
    if (!sc_st.sec_on) return 0;                              /* 6CDD: 0 hasta que sale el evento 10 */
    switch (sc_st.mision) {
    case 0:  return CONT(g, 5);                               /* Androide */
    case 1: case 2: case 9: return CONT(g, 6);                /* Acorazado */
    case 3:  return (CONT(g, 3) + CONT(g, 4) == 10) ? 20 : 0; /* 5 Marinos del Caos */
    case 4:  return CONT(g, 8);                               /* paneles de motores */
    case 5:  return CONT(g, 6) + CONT(g, 5);                  /* Acorazado + Androide */
    case 6: case 7: return CONT(g, 7);                        /* fuente / energia nuclear */
    case 8:  return one ? (CONT(g, 2) >= 30 ? CONT(g, 2) : 0) : CONT(g, 2);   /* adultos */
    case 10: return (CONT(g, 5) == 6) ? 20 : 0;               /* 3 Androides */
    case 11: return CONT(g, 8);                               /* autodestruccion */
    }
    return 0;
}

/* BC = max(1, mayor valor entre los grupos activos); ganan los que igualan BC (>= 1) */
static int gana_valor(int g, int sec)
{
    int h, v, mx = 1;
    if (!grupo_activo(g)) return 0;
    for (h = 0; h < SC_NUM_GRUPOS; h++) {
        if (!grupo_activo(h)) continue;
        v = sec ? sc_valor_sec(h) : sc_valor_obj(h);
        if (v > mx) mx = v;
    }
    v = sec ? sc_valor_sec(g) : sc_valor_obj(g);
    return v >= 1 && v == mx;
}

u32 sc_puntos_grupo(int g)
{
    u32 suma = 0;
    int i;
    for (i = 0; i < SC_NUM_CONTADORES; i++) suma += sc_grp[g].contadores[i];
    return sc_regla_puntuacion(suma, supervivientes(g), sc_reglas_m[sc_st.mision].pts_sup, sc_grp[g].marinos[0].pad[0],
                               gana_valor(g, 0), gana_valor(g, 1) ? sc_valor_sec(g) : 0);
}

/* sc_st.obj_ok / obj_grp = alguien cumple el objetivo principal y quien lo hace mejor (el primero si empatan) */
static void obj_comprobar(int g)
{
    int h, v, bv = 0, best = 0;
    (void)g;
    for (h = 0; h < SC_NUM_GRUPOS; h++) {
        if (!grupo_activo(h)) continue;
        v = sc_valor_obj(h);
        if (v > bv) { bv = v; best = h; }
    }
    sc_st.obj_ok = (bv >= 1);
    sc_st.obj_grp = best;
}

static u32 mejor_puntos(int *gm)
{
    int g, b = -1;
    u32 p, bp = 0;
    for (g = 0; g < SC_NUM_GRUPOS; g++) {
        if (!grupo_activo(g)) continue;
        p = sc_puntos_grupo(g);
        if (b < 0 || p > bp) { b = g; bp = p; }
    }
    if (gm) *gm = b;
    return bp;
}

static void marino_baja(int m);

/* Sistema de rangos (bank2:6AB8..6B20, 6B4B..6C45, 6CB1..6CCD, 8A12; analisis 13 s4):
 *  - misiones jugadas (+9/+A) para todo grupo presente; ganadas (+7/+8) para el que logra el objetivo principal (+3 b7).
 *  - insignias (+6) por tramos de puntos, con o sin objetivo: >=81 +3, >=61 +2, >=31 +1, >=51 +1, <31 las pone a 0 (tope 4); +ganadas -> ascenso (+2 b7).
 *  - el grupo de mas puntos (>= minimo de la mision) sube un rango (tope 5); la primera vez que llega a 5 en la sesion: "ganado la Campana".
 *  - Capitan Supremo (6): rango 5 y las 12 misiones ganadas (texto 12).  Comandante muerto: rango 1 (texto 11).
 *  - victimas (+B): aliens eliminados, se acumulan (tope 255). */
void sc_resultado_calcular(void)
{
    int g, texto, ins, gan = -1, k, v;
    u32 mx;
    if (sc_st.res_hecho) return;
    sc_st.res_hecho = 1;
    for (g = 0; g < SC_NUM_MARINOS; g++) if (SC_MV(g) && !sc_mr[g].en_nave) marino_baja(g);   /* los que no estan en la lanzadera se dan por muertos */
    mx = mejor_puntos(&gan);
    if (mx < (u32)sc_reglas_m[sc_st.mision].pts_min) gan = -1;
    for (g = 0; g < SC_NUM_GRUPOS; g++) {
        sc_res[g].activo = (u8)grupo_activo(g);
        sc_res[g].gana = (u8)(g == gan);
        sc_res[g].objetivo = (u8)gana_valor(g, 0);
        sc_res[g].campana = 0; sc_res[g].subio = 0;
        if (!grupo_activo(g)) continue;
        if (g == gan) sc_grp[g].marinos[0].pad[0] = 1;       /* +1 punto al mejor grupo (grupo+5) */
        sc_res[g].puntos = sc_puntos_grupo(g);
        sc_regla_informe(sc_res[g].puntos, &texto, &ins);
        if (!sc_res[g].objetivo) texto = sc_res[g].puntos >= 61 ? 8 : (sc_res[g].puntos >= 20 ? 7 : 6);
        sc_grp[g].jugadas = (u16)(sc_grp[g].jugadas | (1u << sc_st.mision));
        if (sc_res[g].objetivo) sc_grp[g].misiones = (u16)(sc_grp[g].misiones | (1u << sc_st.mision));
        if (ins < 0) sc_grp[g].c.insignias = 0;               /* tramos < 31 puntos: las insignias vuelven a 0 */
        else {
            sc_grp[g].c.insignias = (u8)(sc_grp[g].c.insignias + ins > 4 ? 4 : sc_grp[g].c.insignias + ins);
            sc_grp[g].ascenso = 1;
        }
        if (ins < 0) ins = 0;
        sc_res[g].texto = (u8)texto;
        sc_res[g].insignias = (u8)ins;
        for (k = 1, v = sc_grp[g].victimas; k <= 8; k++) v += sc_st.muertes[g][k];
        sc_grp[g].victimas = (u8)(v > 255 ? 255 : v);
        if (g == gan) {                                       /* 6AE1: rango + 1 (tope 5) */
            int nr = sc_grp[g].rango + 1;
            if (nr == 5 && !sc_campana) { sc_campana = 1; sc_res[g].campana = 1; sc_grp[g].rango = 5; sc_res[g].subio = 1; }
            else if (nr < 6) { sc_grp[g].rango = (u8)nr; sc_res[g].subio = 1; }
        }
        if (sc_grp[g].rango == 5 && (sc_grp[g].misiones & ((1u << sc_cam_nmis) - 1u)) == ((1u << sc_cam_nmis) - 1u)) {      /* 6BFF: Capitan Supremo (todas las misiones de la campana: 12 en la clasica) */
            sc_grp[g].rango = 6; sc_res[g].texto = 12; sc_res[g].subio = 1;
        }
        if (sc_st.cmd_muerto[g]) { sc_grp[g].rango = 1; sc_grp[g].c.insignias = 0; sc_grp[g].ascenso = 0; sc_res[g].texto = 11; sc_res[g].subio = 0; sc_res[g].insignias = 0; }
        sc_res[g].rango = sc_grp[g].rango;
    }
    sc_st.fin = (gan >= 0) ? SC_FIN_VICTORIA : (sc_marinos_vivos() == 0 ? SC_FIN_DERROTA : SC_FIN_TURNOS);
}

int sc_puede_ascender(int g)
{
    return g >= 0 && g < SC_NUM_GRUPOS && sc_grp[g].rango < 4 && sc_grp[g].c.insignias >= 4;
}

/* boton de la pantalla ESTADO (8A4B): rango + 1 y 4 insignias menos */
int sc_ascender(int g)
{
    if (!sc_puede_ascender(g)) return SC_E_CARTA;
    sc_grp[g].rango++;
    sc_grp[g].c.insignias = (u8)(sc_grp[g].c.insignias - 4);
    sc_grp[g].ascenso = 0;
    return SC_OK;
}

static void finalizar(int abandono)
{
    if (sc_st.fin) return;
    sc_resultado_calcular();
    if (sc_st.fin == SC_FIN_TURNOS && (sc_marinos_vivos() == 0 || abandono)) sc_st.fin = SC_FIN_DERROTA;
}

/* Abandono voluntario: cierra la mision con informe (derrota) */
int sc_abandonar(void)
{
    if (sc_st.fin) return sc_st.fin;
    finalizar(1);
    if (!sc_st.fin) sc_st.fin = SC_FIN_DERROTA;
    return sc_st.fin;
}

/* La mision acaba cuando no queda ningun comandante en el tablero (muerto o dentro de la lanzadera); no basta con cumplir el objetivo, hay que volver.
 * Pasado el primer turno nadie vuelve a salir de la nave. */
void sc_comprobar_fin(void)
{
    int m;
    if (sc_st.fin) return;
    if (sc_marinos_vivos() == 0) { finalizar(0); return; }
    if (sc_st.primer_turno) return;
    for (m = 0; m < SC_NUM_MARINOS; m += SC_MARINOS_GRUPO)
        if (SC_MV(m) && !sc_mr[m].en_nave) return;
    obj_comprobar(-1);
    finalizar(0);
}

/* ---------------------------------------------------------------- entidades 2x2 (T017) */
int sc_ent_celdas(int e, int *xs, int *ys)
{
    const sc_entidad *p = &sc_ent[e];
    int n = SC_ENT_2X2(p) ? 4 : 1, k;
    for (k = 0; k < n; k++) { xs[k] = p->x + (k & 1); ys[k] = p->y + (k >> 1); }
    return n;
}

int sc_ent_cuadrante(int e, int x, int y)
{
    return (x - sc_ent[e].x) + 2 * (y - sc_ent[e].y);
}

/* pone o quita la ocupacion de la entidad e (val = 0x40 + e o 0) */
static void ent_occ(int e, int val)
{
    const sc_entidad *p = &sc_ent[e];
    int n = SC_ENT_2X2(p) ? 4 : 1, k;
    for (k = 0; k < n; k++) sc_occ[SC_IDX(p->x + (k & 1), p->y + (k >> 1))] = (u8)val;
}

void sc_ent_mover(int e, int x, int y)
{
    ent_occ(e, 0);
    sc_ent[e].x = (u8)x; sc_ent[e].y = (u8)y;
    ent_occ(e, 0x40 + e);
}

/* ---------------------------------------------------------------- dano */
/* movimiento del alien: el Marino del Caos con arma pesada (arma +0B = 3..6) camina 4 casillas, el de bolter 6 (manual) */
int sc_alien_mov(const sc_entidad *q)
{
    if (q->tipo == SC_ALIEN_MCAOS && q->pv >= 3 && q->pv <= 6) return 4;
    return sc_aliens_t[q->tipo].mov;
}

void sc_ent_revelar(int e)
{
    sc_entidad *p = &sc_ent[e];
    if (p->oculta != 0 || p->tipo < 1 || p->tipo > 9) return;
    if (p->tipo == 9) { p->oculta = 9; p->visible = 0x80; return; }      /* escombros / huevos / panel ocultos */
    if (p->tipo == 8) {            /* falso blip: desaparece */
        sc_occ[SC_IDX(p->x, p->y)] = 0;
        p->oculta = SC_ENT_LIBRE;
        return;
    }
    p->oculta = p->tipo;
    p->visible = 0x80;
    if (p->r5 < sc_alien_mov(p)) p->r5 = (u8)sc_alien_mov(p);
}

void sc_revelar_vis(void)
{
    int i, k, n;
    const sc_entidad *q;
    for (i = 0; i < SC_MAX_ENT; i++) {
        q = &sc_ent[i];
        if (q->oculta != 0 || q->tipo < 1 || q->tipo > 9) continue;
        n = SC_ENT_2X2(q) ? 4 : 1;
        for (k = 0; k < n; k++)
            if (sc_vis[SC_IDX(q->x + (k & 1), q->y + (k >> 1))]) { sc_ent_revelar(i); break; }
    }
}

/* objeto de mision suelto (rd 2: portatil, no ocupa celda) en (x,y); -1 si no hay */
static int obj_suelto_en(int x, int y)
{
    int i;
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 9 && sc_ent[i].rd == 2 && sc_ent[i].x == x && sc_ent[i].y == y) return i;
    return -1;
}

static void soltar_obj(int x, int y)
{
    int i;
    for (i = SC_MAX_ENT - 1; i >= 0; i--) if (sc_ent[i].oculta == SC_ENT_LIBRE) break;
    if (i < 0) return;
    sc_ent[i].x = (u8)x; sc_ent[i].y = (u8)y; sc_ent[i].estado = 1; sc_ent[i].oculta = 9; sc_ent[i].visible = 0x80;
    sc_ent[i].tipo = 9; sc_ent[i].rd = 2;
}

int sc_marino_dano(int m, int dano, int ignora)
{
    sc_mrt *r = &sc_mr[m];
    int vn, muere;
    if (!SC_MV(m) || dano <= 0) return 0;
    muere = sc_regla_dano(dano, r->armadura, r->vida, ignora, &vn);
    if (!muere) { r->vida = (u8)vn; return 0; }
    baja_reg(MAR(m)->x, MAR(m)->y, 2);
    marino_baja(m);
    return 1;
}

/* baja de un marino (muerto en combate o dado por muerto al acabar la mision fuera de la nave) */
static void marino_baja(int m)
{
    sc_marino *p = MAR(m);
    sc_mrt *r = &sc_mr[m];
    r->vida = 0;
    p->activo = 0; p->fuera = 1;
    sc_occ[SC_IDX(p->x, p->y)] = 0;
    if (r->lleva_obj) { r->lleva_obj = 0; soltar_obj(p->x, p->y); }    /* D41A: el objeto se suelta en su celda; llevo_obj queda */
    if (MI[m] == 0) sc_st.cmd_muerto[MG[m]] = 1;
    {
        int g = MG[m];
        sc_grp[g].contadores[9] = (u16)(sc_grp[g].contadores[9] + sc_reglas_m[sc_st.mision].pts_baja);
    }
}

/* gancho de M7 (EEFC): los falsos blips desaparecen y los Orks dejan de puntuar */
static void gancho_destruir(void)
{
    int i;
    if (sc_st.mision != 6) return;
    sc_st.ork0 = 1;
    sc_st.exist[8] = 0;
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 8) { sc_occ[SC_IDX(sc_ent[i].x, sc_ent[i].y)] = 0; sc_ent[i].oculta = SC_ENT_LIBRE; }
}

/* D332: una tirada que cae en el objeto: solo cuenta si dano > umbral (cab[0x35]); un golpe lo destruye.
 * rd 1 = escombros / panel / huevos (tipo 9): umbral = armadura cab[0x2A], puntos cab[0x29] a k8. rd 2/3 = objeto de mision: puntos cab[0x36] a k7. */
static int obj_golpe(int e, int dano, int g)
{
    sc_entidad *p = &sc_ent[e];
    const sc_regla_mision *rm = &sc_reglas_m[sc_st.mision];
    if (p->rd == 2 || p->rd == 3) {
        if (dano <= (int)rm->umbral) return 0;
        baja_reg(p->x, p->y, 0);                  /* explosion en la vista 3D */
        if (p->rd == 3) sc_occ[SC_IDX(p->x, p->y)] = 0;
        p->oculta = SC_ENT_LIBRE;
        if (g >= 0) sc_grp[g].contadores[7] = (u16)(sc_grp[g].contadores[7] + rm->pts_obj);
        gancho_destruir();
    } else {
        if (dano <= (int)rm->arm_t9) return 0;
        baja_reg(p->x, p->y, 0);                  /* explosion en la vista 3D */
        sc_occ[SC_IDX(p->x, p->y)] = 0;
        p->oculta = SC_ENT_LIBRE;
        if (g >= 0) sc_grp[g].contadores[8] = (u16)(sc_grp[g].contadores[8] + rm->pts_t9);
    }
    obj_comprobar(g);
    return 1;
}

int sc_ent_dano(int e, int dano, int ignora, int g)
{
    sc_entidad *p = &sc_ent[e];
    int vn, tipo = p->tipo, pts;
    if (p->oculta == SC_ENT_LIBRE || dano <= 0) return 0;
    if (tipo == 9) return obj_golpe(e, dano, g);
    if (tipo < 1 || tipo > 7) return 0;       /* blips falsos: no son un objetivo */
    if (p->oculta == 0) { p->oculta = (u8)tipo; p->visible = 0x80; }
    if (!sc_regla_dano_alien(tipo, dano, p->estado, ignora, &vn)) { p->estado = (u8)vn; return 0; }
    baja_reg(p->x, p->y, tipo == SC_ALIEN_ACORAZ ? 1 : 0);
    ent_occ(e, 0);
    p->oculta = SC_ENT_LIBRE;
    if (g >= 0) {
        pts = (tipo == 2 && sc_st.ork0) ? 0 : sc_regla_puntos_muerte(sc_st.mision, tipo);
        sc_grp[g].contadores[tipo - 1] = (u16)(sc_grp[g].contadores[tipo - 1] + pts);
        sc_st.muertes[g][tipo]++;
    }
    obj_comprobar(g);
    return 1;
}

/* una entidad grande (2x2) solo se golpea una vez por accion (explosion, linea) */
static u8 hit_lista[SC_MAX_ENT];
static int hit_n = 0;
static int ya_golpeada(int e)
{
    int i;
    for (i = 0; i < hit_n; i++) if (hit_lista[i] == e) return 1;
    hit_lista[hit_n++] = (u8)e;
    return 0;
}

static void dano_celda(int x, int y, int dano, int ignora, int g)
{
    int o, e;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H || dano <= 0) return;
    o = sc_occ[SC_IDX(x, y)];
    if (o == 0) {
        e = obj_suelto_en(x, y);                 /* objeto portatil en el suelo */
        if (e >= 0 && !ya_golpeada(e)) obj_golpe(e, dano, g);
        return;
    }
    if (o <= SC_NUM_MARINOS) sc_marino_dano(o - 1, dano, ignora);
    else if (!ya_golpeada(o - 0x40)) sc_ent_dano(o - 0x40, dano, ignora, g);
}

void sc_explosion(int x, int y, int total, int md, int g, int skip)
{
    int k, nx, ny, t;
    hit_n = 0;
    if (skip >= 0) ya_golpeada(skip);
    dano_celda(x, y, total, 0, g);
    for (k = 0; k < 8; k++) {
        nx = x + DX[k]; ny = y + DY[k];
        if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
        t = sc_mapa.celdas[SC_IDX(nx, ny)] & 0x70;
        if (t >= 0x10 && t < 0x30) continue;
        dano_celda(nx, ny, md, 0, g);
    }
}

void sc_linea_dano(int x, int y, int dx, int dy, int total, int g, int skip)
{
    int cx = x + dx, cy = y + dy, t;
    hit_n = 0;
    if (skip >= 0) ya_golpeada(skip);
    while (cx >= 0 && cx < SC_MAPA_W && cy >= 0 && cy < SC_MAPA_H) {
        t = sc_mapa.celdas[SC_IDX(cx, cy)] & 0x70;
        if (t == 0x10 || t == 0x20) break;
        dano_celda(cx, cy, total, 0, g);
        cx += dx; cy += dy;
    }
}

/* ---------------------------------------------------------------- acciones */
/* el marino m vl a gastar una accion: marca el grupo como "ha actuado" (las ordenes se acaban) y, con POR SECCIONES, fija su eleccion con la primera
 * accion: tipo 0 = movimiento (2 movimientos, sin ataques), tipo 1 = ataque (2 ataques, sin movimientos) */
static void accion_gasta(int m, int ataque)
{
    sc_mrt *r = &sc_mr[m];
    gat_m = -1; gat_r = 0;
    sc_grp[MG[m]].c.actuo = 1;
    if (r->sec == 1) {
        r->sec = 2;
        if (ataque) { r->disparos = 2; r->movs = 0; }
        else { r->movs = 2; r->disparos = 0; }
    }
}

static int chk_accion(int m)
{
    if (sc_st.fin) return SC_E_FIN;
    if (!SC_MV(m)) return SC_E_MARINO;
    if (MI[m] == 0 && (sc_grp[MG[m]].c.ev & SC_EVG_NOCMD)) return SC_E_AVERIA;    /* evento 2: comandante no seleccionable */
    return SC_OK;
}

#define TIENE_EQ(g, k) ((sc_grp[g].c.eq & (k)) != 0)          /* k = mascara SC_EQ_* */
#define CAP(g) (sc_grp[g].capitulo >= 1 && sc_grp[g].capitulo <= 3 ? sc_grp[g].capitulo - 1 : (g))
/* 1 si los marinos a y b son del mismo capitulo (los de otro capitulo se pueden atacar y no se atraviesan) */
static int mismo_cap(int a, int b)
{
    return cap_id(MG[a]) == cap_id(MG[b]);
}
static const u16 REL_CMD[3] = { SC_EQ_BRAZO, SC_EQ_OJO, SC_EQ_DIGITAL };   /* BA: solo cuerpo a cuerpo; IF y UM: al disparar */

/* guarda la tirada en sc_roll (la interfaz la muestra); rel/ri/antes = relanzado */
static void roll_reg(int nl, int np, const int *vl, const int *vp, int rel, int ri, int antes, int tot, int md)
{
    sc_tirada_info *r;
    int i;
    if (sc_roll_n >= 2) return;
    r = &sc_roll[sc_roll_n++];
    r->nl = (u8)nl; r->np = (u8)np;
    for (i = 0; i < nl; i++) r->vl[i] = (u8)vl[i];
    for (i = 0; i < np; i++) r->vp[i] = (u8)vp[i];
    r->rel = (u8)rel; r->ri = (u8)ri; r->antes = (u8)antes; r->tot = (u8)tot; r->maxpes = (u8)md;
}

/* mismo orden de dados que sc_tirada (ligeros y luego pesados) */
static int tirada_total(int n_lig, int n_pes, int *maxpes)
{
    int vl[8], vp[4], i, tot = 0, md = 0;
    if (n_lig > 8) n_lig = 8;
    if (n_pes > 4) n_pes = 4;
    for (i = 0; i < n_lig; i++) { vl[i] = sc_dado_ligero(); tot += vl[i]; }
    for (i = 0; i < n_pes; i++) { vp[i] = sc_dado_pesado(); tot += vp[i]; if (vp[i] > md) md = vp[i]; }
    roll_reg(n_lig, n_pes, vl, vp, 0, 0, 0, tot, md);
    if (maxpes) *maxpes = md;
    return tot;
}

/* M4/M5/M12: un marino que termina su movimiento en la celda del objeto portatil lo recoge (CB5E) */
static void pickup_check(int m)
{
    int e;
    sc_marino *p = MAR(m);
    if (sc_mr[m].lleva_obj) return;
    e = obj_suelto_en(p->x, p->y);
    if (e < 0) return;
    sc_ent[e].oculta = SC_ENT_LIBRE;
    sc_mr[m].lleva_obj = 1;
    sc_mr[m].llevo_obj = 1;
}

int sc_mover(int m, int x, int y)
{
    int e, d, k, i, n, cx, cy, nx, ny, found, ox, oy, pm;
    int px[16], py[16];
    sc_marino *p;
    sc_mrt *r;
    e = chk_accion(m);
    if (e) return e;
    p = MAR(m); r = &sc_mr[m];
    if (r->movs == 0) return SC_E_SINACCION;
    if (r->en_nave && !sc_st.primer_turno) return SC_E_NAVE;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return SC_E_ALCANCE;
    ox = p->x; oy = p->y;
    pm = r->pm;
    sc_alcance(ox, oy, pm, 3);              /* 3 = rampas y se puede pasar por encima de otros marinos */
    d = sc_dist[SC_IDX(x, y)];
    if (d == SC_DIST_NO || d == 0 || sc_occ[SC_IDX(x, y)]) return SC_E_ALCANCE;      /* el destino ha de estar libre */
    /* ruta hacia atras por las distancias (C5E8) */
    n = d; cx = x; cy = y;
    px[n - 1] = cx; py[n - 1] = cy;
    for (i = n - 1; i > 0; i--) {
        found = 0;
        for (k = 0; k < 8 && !found; k++) {
            nx = cx + DX[k]; ny = cy + DY[k];
            if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
            if (sc_dist[SC_IDX(nx, ny)] == i) { found = 1; cx = nx; cy = ny; }
        }
        px[i - 1] = cx; py[i - 1] = cy;
    }
    accion_gasta(m, 0);
    r->movs--;
    {
        u8 debajo = 0;                   /* ocupante de la casilla que se pisa (otro marino): se restaura al salir */
        for (i = 0; i < n; i++) {
            sc_occ[SC_IDX(p->x, p->y)] = debajo;
            p->x = (u8)px[i]; p->y = (u8)py[i];
            debajo = sc_occ[SC_IDX(p->x, p->y)];
            sc_occ[SC_IDX(p->x, p->y)] = (u8)(m + 1);
            revelar_desde(p->x, p->y);       /* tras cada paso: revelado (C29A) */
        }
    }
    r->en_nave = sc_rampa[SC_IDX(p->x, p->y)];
    pickup_check(m);
    obj_comprobar(MG[m]);
    sc_comprobar_fin();
    return SC_OK;
}

/* Tirada del marino m (CE19..CE23): dados del arma (+1 ligero con bolter (arma 1) y SC_EQ_PISTOLA, +2 pesados en cuerpo a cuerpo con SC_EQ_BOMBA
 * activa: no se gasta, dura hasta el fin del turno). Mismo orden de dados que sc_tirada (ligeros y luego pesados). melee = 1 si es cuerpo a cuerpo. relanzar: 1 = disparo, 2 = cuerpo a cuerpo; un dado que salio 0 se vuelve a tirar.
 * Devuelve la suma de todos los dados; *maxpes = mayor dado pesado. */
static int tirada_marino(int m, int nl, int np, int relanzar, int melee, int *maxpes)
{
    int g = MG[m], arma = MAR(m)->arma, i, tot = 0, md = 0, d, rel = 0, ia = -1, id = -1, rk, ri, antes;
    int vl[9], vp[5];
    if (arma == 1 && TIENE_EQ(g, SC_EQ_PISTOLA)) nl++;
    if (melee && sc_mr[m].bomba) np += 2;      /* Bomba de Fusion: +2 dados pesados en cada melee (ataca o defiende) hasta el fin del turno; no se gasta */
    if (nl > 8) nl = 8;
    if (np > 4) np = 4;
    if (relanzar == 1) {
        if (TIENE_EQ(g, SC_EQ_REL1) && sc_grp[g].c.arma_rel[0] == arma) rel = 1;
        if (TIENE_EQ(g, SC_EQ_REL2) && sc_grp[g].c.arma_rel[1] == arma) rel = 1;
        if (MI[m] == 0 && CAP(g) != 0 && TIENE_EQ(g, REL_CMD[CAP(g)])) rel = 1;       /* relanzado del comandante al disparar (IF Ojo, UM Arma Digital) */
    } else if (relanzar == 2) {
        if (MI[m] == 0 && TIENE_EQ(g, SC_EQ_BRAZO)) rel = 1;            /* BA Brazo Bionico: relanzado en cuerpo a cuerpo */
    }
    for (i = 0; i < nl; i++) { vl[i] = sc_dado_ligero(); if (rel && ia < 0 && vl[i] == 0) ia = i; }
    for (i = 0; i < np; i++) { vp[i] = sc_dado_pesado(); if (rel && id < 0 && vp[i] == 0) id = i; }
    rk = 0; ri = 0; antes = 0;
    if (rel && sc_rel_hook) {         /* la interfaz elige el dado (cualquiera, como el original) */
        sc_tirada_info t;
        int c;
        t.nl = (u8)nl; t.np = (u8)np; t.rel = 0; t.ri = 0; t.antes = 0; t.tot = 0; t.maxpes = 0;
        for (i = 0; i < nl; i++) { t.vl[i] = (u8)vl[i]; t.tot = (u8)(t.tot + vl[i]); }
        for (i = 0; i < np; i++) { t.vp[i] = (u8)vp[i]; t.tot = (u8)(t.tot + vp[i]); if (vp[i] > t.maxpes) t.maxpes = (u8)vp[i]; }
        c = sc_rel_hook(&t);
        if (c >= 0 && c < nl) { rk = 1; ri = c; antes = vl[c]; vl[c] = sc_dado_ligero(); }
        else if (c >= 8 && c - 8 < np) { rk = 2; ri = c - 8; antes = vp[ri]; vp[ri] = sc_dado_pesado(); }
    } else if (rel) {                 /* se relanza un dado: primero uno ligero, si no uno pesado */
        if (ia >= 0) { rk = 1; ri = ia; vl[ia] = sc_dado_ligero(); }
        else if (id >= 0) { rk = 2; ri = id; vp[id] = sc_dado_pesado(); }
    }
    for (i = 0; i < nl; i++) tot += vl[i];
    for (i = 0; i < np; i++) { d = vp[i]; tot += d; if (d > md) md = d; }
    roll_reg(nl, np, vl, vp, rk, ri, antes, tot, md);
    if (maxpes) *maxpes = md;
    return tot;
}

/* tirada completa del marino m con el arma que lleva (melee = dados melee, si no a distancia); para pruebas */
int sc_tirada_marino(int m, int melee, int relanzar, int *maxpes)
{
    const sc_arma_t *a = &sc_armas[MAR(m)->arma];
    return tirada_marino(m, melee ? a->lig_m : a->lig_d, melee ? a->pes_m : a->pes_d, relanzar ? (melee ? 2 : 1) : 0, melee, maxpes);
}

/* objetivo (x,y) visible desde (mx,my): vision + revelado de blips (como antes), solo con rayos cuando hay algo que ver */
static int objetivo_visible(int mx, int my, int x, int y)
{
    int r_vis, vis_ok = 0;
    r_vis = rango_blips(mx, my);
    if (SC_PV(mx, my, x, y)) {
        vis_ok = iabs(x - mx); if (iabs(y - my) > vis_ok) vis_ok = iabs(y - my);
        if (vis_ok > r_vis) r_vis = vis_ok;
        vis_ok = 1;
    }
    if (r_vis >= 0) {
        sc_vision_r(mx, my, r_vis);
        sc_revelar_vis();
        if (vis_ok) vis_ok = sc_vis[SC_IDX(x, y)];
    }
    return vis_ok;
}

/* ---- Canon de asalto (arma 6): la tirada se reparte entre varios objetivos visibles. Cada alien eliminado gasta su defensa (armadura + vida actual);
 * lo que sobra permite volver a disparar sin gastar otra accion hasta llegar a 0, hasta que no quede blanco al que alcance, o hasta elegir otro marino. */
static int coste_alien(int e)
{
    const sc_entidad *q = &sc_ent[e];
    return sc_aliens_t[q->tipo].armadura + q->estado;
}

/* 1 si algun alien revelado y visible desde el marino m cuesta <= gat_r */
static int gat_hay_blanco(int m)
{
    int i, k, nk, cx, cy;
    const sc_entidad *q = sc_ent;
    int mx = MAR(m)->x, my = MAR(m)->y;
    for (i = 0; i < SC_MAX_ENT; i++, q++) {
        if (q->oculta == SC_ENT_LIBRE || q->oculta == 0 || q->tipo < 1 || q->tipo > 7) continue;
        if (coste_alien(i) > gat_r) continue;
        nk = (q->tipo == SC_ALIEN_ACORAZ) ? 4 : 1;
        for (k = 0; k < nk; k++) {
            cx = q->x + (k & 1); cy = q->y + (k >> 1);
            if (SC_PV(mx, my, cx, cy) && objetivo_visible(mx, my, cx, cy)) return 1;
        }
    }
    return 0;
}

/* tras eliminar al objetivo queda `rest`: deja pendiente el siguiente disparo si hay a quien alcanzar */
static void gat_fijar(int m, int rest)
{
    gat_m = -1; gat_r = 0;
    if (rest <= 0) return;
    gat_m = m; gat_r = rest;
    if (!gat_hay_blanco(m)) { gat_m = -1; gat_r = 0; }
}

int sc_gatling_resto(int m)
{
    if (gat_m != m || gat_r <= 0 || !SC_MV(m) || sc_st.fin) return 0;
    return gat_r;
}

void sc_gatling_cancelar(void)
{
    gat_m = -1; gat_r = 0;
}

/* siguiente disparo del canon con el resto de la tirada: el objetivo es un alien visible al que alcance el resto */
static int gat_seguir(int m, int x, int y)
{
    int o, e, c;
    sc_marino *p = MAR(m);
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H || (x == p->x && y == p->y)) return SC_E_OBJETIVO;
    if (!objetivo_visible(p->x, p->y, x, y)) return SC_E_OBJETIVO;
    o = sc_occ[SC_IDX(x, y)];
    if (o < 0x40) return SC_E_OBJETIVO;
    e = o - 0x40;
    if (!ES_ALIEN(&sc_ent[e]) || sc_ent[e].tipo < 1 || sc_ent[e].tipo > 7) return SC_E_OBJETIVO;
    c = coste_alien(e);
    if (c > gat_r) return SC_E_RESTO;
    sc_roll_n = 0;
    sc_ent_dano(e, c, 1, MG[m]);              /* ignora=1: el coste ya incluye la armadura */
    gat_fijar(m, gat_r - c);
    obj_comprobar(MG[m]);
    sc_comprobar_fin();
    return SC_OK;
}

int sc_disparar_ex(int m, int x, int y, int modo, int relanzar)
{
    int e, mx, my, dx, dy, total, md, g, vis_ok, linea, ar;
    const sc_arma_t *a;
    sc_marino *p;
    sc_mrt *r;
    e = chk_accion(m);
    if (e) return e;
    p = MAR(m); r = &sc_mr[m]; g = MG[m];
    if (gat_m >= 0 && gat_m != m) sc_gatling_cancelar();
    if (gat_m == m && gat_r > 0) return gat_seguir(m, x, y);
    gat_m = -1; gat_r = 0;
    a = &sc_armas[p->arma];
    if (r->en_nave) return SC_E_NAVE;
    if (r->disparos == 0) return SC_E_SINACCION;
    if (p->arma == 0 || p->arma == 2 || (a->pes_d == 0 && a->lig_d == 0)) return SC_E_ARMA;
    if (p->averia & 7) return SC_E_AVERIA;
    if (PESADA(p->arma) && (sc_grp[g].c.ev & SC_EVG_INTERF)) return SC_E_AVERIA;      /* evento 0: arma interferida */
    linea = (p->arma == 4);                     /* plasma: linea recta (8 direcciones) hasta muro o puerta cerrada */
    if (modo == 1) {                         /* IF Arma Combinada: el comandante con el arma 9 dispara la pistola de plasma (datos del arma 4) */
        if (p->arma != 9 || !TIENE_EQ(g, SC_EQ_COMBINADA)) return SC_E_CARTA;
        a = &sc_armas[4];
        linea = 1;
    }
    mx = p->x; my = p->y;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H || (x == mx && y == my)) return SC_E_OBJETIVO;
    dx = x - mx; dy = y - my;
    if (linea) {                                /* 8 rectas */
        if (dx != 0 && dy != 0 && iabs(dx) != iabs(dy)) return SC_E_OBJETIVO;
    } else {
        vis_ok = objetivo_visible(mx, my, x, y);
        if (!vis_ok) return SC_E_OBJETIVO;
        if (p->arma != 5 && sc_occ[SC_IDX(x, y)] == 0 && obj_suelto_en(x, y) < 0) return SC_E_OBJETIVO;
    }
    if (!linea && p->arma != 5 && sc_occ[SC_IDX(x, y)] >= 1 && sc_occ[SC_IDX(x, y)] <= SC_NUM_MARINOS && mismo_cap(m, sc_occ[SC_IDX(x, y)] - 1)) return SC_E_OBJETIVO;   /* solo se ataca a marinos de otro capitulo */
    ar = p->arma;
    sc_roll_n = 0;
    total = tirada_marino(m, a->lig_d, a->pes_d, relanzar, 0, &md);
    accion_gasta(m, 1);
    r->disparos--;
    if (ar == 5) {                              /* explosion: centro = total, vecinas = max defensa */
        sc_explosion(x, y, total, md, g, -1);
    } else if (linea) {                         /* linea hasta un muro o puerta cerrada: la misma tirada para todos */
        sc_linea_dano(mx, my, isgn(dx), isgn(dy), total, g, -1);
    } else if (ar == 6 && modo == 0 && sc_occ[SC_IDX(x, y)] >= 0x40 && ES_ALIEN(&sc_ent[sc_occ[SC_IDX(x, y)] - 0x40])
               && sc_ent[sc_occ[SC_IDX(x, y)] - 0x40].tipo >= 1 && sc_ent[sc_occ[SC_IDX(x, y)] - 0x40].tipo <= 7) {
        int en = sc_occ[SC_IDX(x, y)] - 0x40, c = coste_alien(en);
        hit_n = 0;
        if (total >= c) {                        /* eliminado: lo que sobra se queda para otros blancos */
            sc_ent_dano(en, c, 1, g);
            gat_fijar(m, total - c);
        } else dano_celda(x, y, total, 0, g);
    } else {
        hit_n = 0;
        dano_celda(x, y, total, 0, g);
    }
    obj_comprobar(g);
    sc_comprobar_fin();
    return SC_OK;
}

int sc_disparar(int m, int x, int y)
{
    return sc_disparar_ex(m, x, y, 0, 0);
}

int sc_melee(int m, int x, int y)
{
    return sc_melee_ex(m, x, y, 0);
}

int sc_melee_ex(int m, int x, int y, int relanzar)
{
    int e, o, A, B, dif, ent, g, ady, nl, np, obj9;
    sc_marino *p;
    sc_mrt *r;
    sc_entidad *q;
    const sc_arma_t *a;
    e = chk_accion(m);
    if (e) return e;
    p = MAR(m); r = &sc_mr[m]; g = MG[m];
    if (r->en_nave) return SC_E_NAVE;
    if (r->disparos == 0 && !(r->melee_gratis && p->arma >= 7)) return SC_E_SINACCION;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return SC_E_OBJETIVO;
    ady = iabs(x - p->x) + iabs(y - p->y);
    if (ady != 1 && !(ady == 2 && iabs(x - p->x) == 1 && p->arma >= 7 && TIENE_EQ(g, SC_EQ_ESPADA))) return SC_E_OBJETIVO;
    o = sc_occ[SC_IDX(x, y)];
    if (o == 0) return SC_E_OBJETIVO;
    if (o <= SC_NUM_MARINOS) {                           /* marino de otro capitulo: cuerpo a cuerpo entre jugadores */
        int t = o - 1;
        if (!SC_MV(t) || sc_mr[t].en_nave || mismo_cap(m, t)) return SC_E_OBJETIVO;
        a = &sc_armas[p->arma];
        accion_gasta(m, 1);
        if (r->melee_gratis && p->arma >= 7) r->melee_gratis = 0;
        else r->disparos--;
        sc_roll_n = 0;
        A = tirada_marino(m, a->lig_m, a->pes_m, relanzar ? 2 : 0, 1, 0);
        B = tirada_marino(t, sc_armas[MAR(t)->arma].lig_m, sc_armas[MAR(t)->arma].pes_m, 0, 1, 0);
        dif = A - B;
        if (dif > 0) sc_marino_dano(t, dif, 1);
        else if (dif < 0) sc_marino_dano(m, -dif, 1);
        obj_comprobar(g);
        sc_comprobar_fin();
        return SC_OK;
    }
    ent = o - 0x40; q = &sc_ent[ent];
    obj9 = (q->oculta != SC_ENT_LIBRE && q->tipo == 9 && q->rd == 1);    /* escombros / panel / huevos: se atacan cuerpo a cuerpo y no tiran dados (defensa 0) */
    if (!ES_ALIEN(q) && !obj9) return SC_E_OBJETIVO;
    if (q->oculta == 0) {
        if (q->tipo == 8) return SC_E_OBJETIVO;
        sc_ent_revelar(ent);
    }
    a = &sc_armas[p->arma];
    accion_gasta(m, 1);
    if (r->melee_gratis && p->arma >= 7) r->melee_gratis = 0;     /* orden +0x1A: no gasta el disparo */
    else r->disparos--;
    sc_roll_n = 0;
    A = tirada_marino(m, a->lig_m, a->pes_m, relanzar ? 2 : 0, 1, 0);
    if (obj9) B = 0;                                       /* sin dados: no hay tirada de defensa que mostrar */
    else {
        nl = sc_aliens_t[q->tipo].lig_m; np = sc_aliens_t[q->tipo].pes_m;
        if (sc_grp[g].c.ev & SC_EVG_FOTONES) { if (np > 0) np--; else if (nl > 0) nl--; }      /* GRANADA DE FOTONES: el alien tira 1 dado menos */
        B = tirada_total(nl, np, 0);
    }
    dif = A - B;
    if (dif > 0) sc_ent_dano(ent, dif, 1, g);
    else if (dif < 0) sc_marino_dano(m, -dif, 1);
    obj_comprobar(g);
    sc_comprobar_fin();
    return SC_OK;
}

/* puerta cerrada de verdad: los tiles 0x22 junto a una plataforma de aterrizaje son sus franjas laterales, no puertas */
int sc_es_puerta(int x, int y)
{
    int t, k;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return 0;
    t = sc_mapa.celdas[SC_IDX(x, y)] & 0x7F;
    if (!SC_ES_PUERTA(t)) return 0;
    if (t == 0x22)
        for (k = 0; k < 4; k++) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx >= 0 && nx < SC_MAPA_W && ny >= 0 && ny < SC_MAPA_H && sc_zona[SC_IDX(nx, ny)]) return 0;
        }
    return 1;
}

static int abre_comp;           /* alguna casilla abierta tiene un vecino 0x20 (vacio exterior): compuerta exterior (C103) */

static void abrir_rec(int x, int y)
{
    int i, k, nx, ny;
    i = SC_IDX(x, y);
    sc_mapa.celdas[i] = 0x03;          /* la puerta abierta pasa a ser suelo normal */
    for (k = 0; k < 4; k++) {
        nx = x + DX[k]; ny = y + DY[k];
        if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
        if ((sc_mapa.celdas[SC_IDX(nx, ny)] & 0x7F) == 0x20) abre_comp = 1;
        if (SC_ES_PUERTA(sc_mapa.celdas[SC_IDX(nx, ny)] & 0x7F)) abrir_rec(nx, ny);
    }
}

int sc_abrir_puerta(int m, int x, int y)
{
    int e;
    sc_marino *p;
    e = chk_accion(m);
    if (e) return e;
    p = MAR(m);
    if (sc_mr[m].en_nave) return SC_E_NAVE;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return SC_E_OBJETIVO;
    if (iabs(x - p->x) > 1 || iabs(y - p->y) > 1) return SC_E_OBJETIVO;
    if (!sc_es_puerta(x, y)) return SC_E_OBJETIVO;
    abre_comp = 0;
    abrir_rec(x, y);              /* una puerta = 2 casillas contiguas de tiles 0x22..0x26 */
    if (abre_comp) sc_st.compuerta[MG[m]] = 1;
    sc_regiones_calcular();
    obj_comprobar(MG[m]);
    sc_comprobar_fin();
    return SC_OK;
}

/* Ruta del ultimo movimiento (para que la interfaz lo anime paso a paso) */
int sc_ruta_n;
u8 sc_ruta_x[40], sc_ruta_y[40], sc_ruta_p[40];

/* Alcance de un marino para la interfaz: como sc_alcance(x, y, rango, 3) pero las puertas cerradas cuentan como paso libre (el marino las abre al pasar,
 * ver sc_mover_puertas), de modo que ni la puerta ni lo que hay al otro lado se marcan como inalcanzables. Devuelve las celdas alcanzadas. */
int sc_alcance_marino(int x, int y, int rango)
{
    int i, np = 0, n;
    static u16 di[256];                /* static: en la pila de c68 se perdian y las puertas quedaban borradas del mapa */
    static u8 dv[256];
    for (i = 0; i < SC_MAPA_N && np < 256; i++)
        if (SC_ES_PUERTA(sc_mapa.celdas[i] & 0x7F) && sc_es_puerta(i % SC_MAPA_W, i / SC_MAPA_W)) { di[np] = i; dv[np] = sc_mapa.celdas[i]; sc_mapa.celdas[i] = 0x03; np++; }
    n = sc_alcance(x, y, rango, 3);
    for (i = 0; i < np; i++) sc_mapa.celdas[di[i]] = dv[i];
    return n;
}

/* Movimiento hasta una celda al otro lado de una o varias puertas cerradas: el marino camina hasta la puerta, la abre (gratis, como sc_abrir_puerta) y
 * sigue; todo dentro de su unico movimiento y de sus puntos de movimiento. Las puertas cuentan como paso libre al buscar la ruta. */
int sc_mover_puertas(int m, int x, int y)
{
    int e, d, k, i, n, cx, cy, nx, ny, found, ox, oy, pm, np = 0;
    int px[32], py[32], mm;
    static u16 di[256];
    static u8 dv[256];
    sc_marino *p;
    sc_mrt *r;
    e = chk_accion(m);
    if (e) return e;
    p = MAR(m); r = &sc_mr[m];
    sc_ruta_n = 0;
    if (r->movs == 0) return SC_E_SINACCION;
    if (r->en_nave && !sc_st.primer_turno) return SC_E_NAVE;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return SC_E_ALCANCE;
    ox = p->x; oy = p->y;
    pm = r->pm;
    for (i = 0; i < SC_MAPA_N && np < 256; i++)                        /* las puertas cerradas se vuelven suelo mientras se busca la ruta */
        if (sc_es_puerta(i % SC_MAPA_W, i / SC_MAPA_W)) { di[np] = i; dv[np] = sc_mapa.celdas[i]; sc_mapa.celdas[i] = 0x03; np++; }
    sc_alcance(ox, oy, 30, 3);
    d = sc_dist[SC_IDX(x, y)];
    for (i = 0; i < np; i++) sc_mapa.celdas[di[i]] = dv[i];
    if (d == SC_DIST_NO || d == 0 || d > 30 || sc_occ[SC_IDX(x, y)]) { sc_alcance(ox, oy, pm, 3); return SC_E_ALCANCE; }
    n = d; cx = x; cy = y;
    px[n - 1] = cx; py[n - 1] = cy;
    for (i = n - 1; i > 0; i--) {
        found = 0;
        for (k = 0; k < 8 && !found; k++) {
            nx = cx + DX[k]; ny = cy + DY[k];
            if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
            if (sc_dist[SC_IDX(nx, ny)] == i) { found = 1; cx = nx; cy = ny; }
        }
        px[i - 1] = cx; py[i - 1] = cy;
    }
    mm = n;
    if (n > pm) {                                                     /* no llega: solo vale si hay una puerta a su alcance; camina hasta ella, la abre y se queda en esa casilla */
        for (i = 0; i < pm; i++) if (sc_es_puerta(px[i], py[i])) break;
        if (i >= pm) { sc_alcance(ox, oy, pm, 3); return SC_E_ALCANCE; }
        mm = i + 1;
    }
    accion_gasta(m, 0);
    r->movs--;
    {
    u8 debajo = 0;                                                    /* ocupante (otro marino) de la casilla pisada */
    for (i = 0; i < mm; i++) {
        sc_ruta_p[i] = 0;
        if (sc_es_puerta(px[i], py[i])) {                              /* puerta cerrada en el camino: se abre (las dos casillas) */
            sc_ruta_p[i] = 1;
            abre_comp = 0;
            abrir_rec(px[i], py[i]);
            if (abre_comp) sc_st.compuerta[MG[m]] = 1;
            sc_regiones_calcular();
        }
        sc_occ[SC_IDX(p->x, p->y)] = debajo;
        p->x = (u8)px[i]; p->y = (u8)py[i];
        debajo = sc_occ[SC_IDX(p->x, p->y)];
        sc_occ[SC_IDX(p->x, p->y)] = (u8)(m + 1);
        revelar_desde(p->x, p->y);
        sc_ruta_x[i] = (u8)px[i]; sc_ruta_y[i] = (u8)py[i];
    }
    }
    sc_ruta_n = mm;
    r->en_nave = sc_rampa[SC_IDX(p->x, p->y)];
    pickup_check(m);
    obj_comprobar(MG[m]);
    sc_comprobar_fin();
    return SC_OK;
}

/* ---------------------------------------------------------------- ordenes y equipo (T017, 11 s4) */
static int popcnt(unsigned v)
{
    int n = 0;
    while (v) { n += (int)(v & 1u); v >>= 1; }
    return n;
}

/* las n primeras cartas (por bit) de la mascara */
static unsigned primeras(unsigned mask, int n)
{
    unsigned r = 0;
    int k;
    for (k = 0; k < 16 && n > 0; k++) if (mask & (1u << k)) { r |= 1u << k; n--; }
    return r;
}

int sc_cartas_baraja(int g, int *ord, int *eq)
{
    if (g < 0 || g >= SC_NUM_GRUPOS) return SC_E_CARTA;
    if (ord) *ord = ORD_DECK[CAP(g)];
    if (eq) *eq = EQ_DECK[CAP(g)];
    return SC_OK;
}

int sc_cartas_limites(int g, int *max_ord, int *max_eq)
{
    int a, b;
    if (g < 0 || g >= SC_NUM_GRUPOS) return SC_E_CARTA;
    a = sc_grp[g].rango < 4 ? sc_grp[g].rango : 4;                 /* ordenes <= min(rango, 4) (7D35) */
    b = sc_grp[g].c.insignias + 4; if (b > 8) b = 8;               /* equipo <= insignias + 4, max 8 (7D6D) */
    if (max_ord) *max_ord = a;
    if (max_eq) *max_eq = b;
    return SC_OK;
}

int sc_cartas_setup(int g, int ord_sel, int eq_sel)
{
    int mo, me;
    if (sc_cartas_limites(g, &mo, &me)) return SC_E_CARTA;
    if ((unsigned)ord_sel & ~(unsigned)ORD_DECK[CAP(g)]) return SC_E_CARTA;
    if ((unsigned)eq_sel & ~(unsigned)EQ_DECK[CAP(g)]) return SC_E_CARTA;
    if (popcnt((unsigned)ord_sel) > mo || popcnt((unsigned)eq_sel) > me) return SC_E_CARTA;
    sc_grp[g].c.ord_sel = (u8)ord_sel; sc_grp[g].c.eq_sel = (u16)eq_sel; sc_grp[g].c.fijado = 1;
    return SC_OK;
}

int sc_cartas_arma_rel(int g, int i, int arma)
{
    if (g < 0 || g >= SC_NUM_GRUPOS || i < 0 || i > 1 || arma < 4 || arma > 7) return SC_E_CARTA;
    sc_grp[g].c.arma_rel[i] = (u8)arma;
    return SC_OK;
}

/* reparto al iniciar la mision: eleccion del jugador (recortada a los limites) o automatica (primeras cartas de la baraja) */
static void cartas_iniciar(int g)
{
    int mo, me;
    sc_cartas *c = &sc_grp[g].c;
    sc_cartas_limites(g, &mo, &me);
    if (!c->fijado) { c->ord_sel = (u8)primeras(ORD_DECK[CAP(g)], mo); c->eq_sel = (u16)primeras(EQ_DECK[CAP(g)], me); }
    else { c->ord_sel = (u8)primeras(c->ord_sel & ORD_DECK[CAP(g)], mo); c->eq_sel = (u16)primeras(c->eq_sel & EQ_DECK[CAP(g)], me); }
    c->ord = c->ord_sel; c->eq = c->eq_sel; c->ev = 0; c->actuo = 0;
    c->escan = (u8)(TIENE_EQ(g, SC_EQ_BIOESCAN) ? 3 : 0);
    if (c->arma_rel[0] < 4 || c->arma_rel[0] > 7) c->arma_rel[0] = 4;
    if (c->arma_rel[1] < 4 || c->arma_rel[1] > 7) c->arma_rel[1] = 5;
}

int sc_usar_orden(int g, int orden, int m, int modo)
{
    int i, a;
    sc_cartas *c;
    (void)modo;
    if (sc_st.fin) return SC_E_FIN;
    if (g < 0 || g >= SC_NUM_GRUPOS || !grupo_activo(g) || orden < 0 || orden > 5) return SC_E_CARTA;
    c = &sc_grp[g].c;
    if (!((c->ord >> orden) & 1)) return SC_E_CARTA;
    if (c->ev & SC_EVG_MALF) return SC_E_AVERIA;                       /* evento 1: ordenes bloqueadas */
    if (c->actuo) return SC_E_SINACCION;                                 /* solo una orden por turno y antes de que actue ningun marino */
    if (orden == SC_ORD_PESADA) {
        if (m < 0 || m >= SC_NUM_MARINOS || MG[m] != g || !SC_MV(m)) return SC_E_MARINO;
        if (orden == SC_ORD_PESADA && !PESADA(MAR(m)->arma)) return SC_E_ARMA;     /* SIN ARMAS PESADAS */
    }
    switch (orden) {
    case SC_ORD_DISP2:
        for (i = 0; i < SC_MARINOS_GRUPO; i++) if (SC_MV(g * SC_MARINOS_GRUPO + i)) sc_mr[g * SC_MARINOS_GRUPO + i].disparos = 2;
        break;
    case SC_ORD_MOV2:
        for (i = 0; i < SC_MARINOS_GRUPO; i++) if (SC_MV(g * SC_MARINOS_GRUPO + i)) sc_mr[g * SC_MARINOS_GRUPO + i].movs = 2;
        break;
    case SC_ORD_MELEE:
        for (i = 0; i < SC_MARINOS_GRUPO; i++) {
            a = g * SC_MARINOS_GRUPO + i;
            if (SC_MV(a) && MAR(a)->arma >= 7) sc_mr[a].melee_gratis = 1;
        }
        break;
    case SC_ORD_SECCIONES:
        for (i = 0; i < SC_MARINOS_GRUPO; i++) if (SC_MV(g * SC_MARINOS_GRUPO + i)) sc_mr[g * SC_MARINOS_GRUPO + i].sec = 1;
        break;
    case SC_ORD_PESADA:
        sc_mr[m].disparos = 2; sc_mr[m].movs = 2;
        break;
    default:                                                            /* SC_ORD_FOTONES */
        c->ev |= SC_EVG_FOTONES;
        break;
    }
    c->ord = (u8)(c->ord & ~(1 << orden));
    c->actuo = 1;                                                        /* solo una orden por turno */
    return SC_OK;
}

int sc_usar_equipo(int g, int carta, int m)
{
    sc_cartas *c;
    if (sc_st.fin) return SC_E_FIN;
    if (g < 0 || g >= SC_NUM_GRUPOS || !grupo_activo(g) || carta <= 0 || carta > SC_EQ_KIT || (carta & (carta - 1))) return SC_E_CARTA;     /* una sola carta (mascara) */
    c = &sc_grp[g].c;
    if (!(c->eq & carta)) return SC_E_CARTA;
    switch (carta) {
    case SC_EQ_GRANADA:
        c->ev |= SC_EVG_DEFENSA;
        break;
    case SC_EQ_BOMBA:
        if (m < 0 || m >= SC_NUM_MARINOS || MG[m] != g || !SC_MV(m)) return SC_E_MARINO;
        sc_mr[m].bomba = 1;
        break;
    case SC_EQ_KIT:
        if (!SC_MV(g * SC_MARINOS_GRUPO)) return SC_E_MARINO;           /* solo si el comandante vive */
        sc_mr[g * SC_MARINOS_GRUPO].vida = 6;
        break;
    default:
        return SC_E_CARTA;                                              /* pasivas */
    }
    c->eq = (u16)(c->eq & ~carta);
    return SC_OK;
}

int sc_escanear(int g, int x, int y)
{
    int o;
    sc_cartas *c;
    if (sc_st.fin) return SC_E_FIN;
    if (g < 0 || g >= SC_NUM_GRUPOS || !grupo_activo(g)) return SC_E_CARTA;
    c = &sc_grp[g].c;
    if (!TIENE_EQ(g, SC_EQ_BIOESCAN) || c->escan == 0) return SC_E_CARTA;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return SC_E_OBJETIVO;
    o = sc_occ[SC_IDX(x, y)];
    if (o <= SC_NUM_MARINOS || sc_ent[o - 0x40].oculta != 0 || sc_ent[o - 0x40].tipo > 9) return SC_E_OBJETIVO;
    sc_ent_revelar(o - 0x40);
    c->escan--;
    return SC_OK;
}

void sc_escan_bloquear(int g)
{
    if (g >= 0 && g < SC_NUM_GRUPOS) sc_grp[g].c.escan = 0;
}

/* ---------------------------------------------------------------- turnos */
static void reset_marinos(void)
{
    int m;
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        sc_mrt *r = &sc_mr[m];
        r->disparos = 1;
        r->bomba = 0;                                                /* la Bomba de Fusion dura hasta el fin del turno (fase alien incluida) */
        r->sec = 0;
        r->movs = (u8)(r->bloq_mov ? 0 : 1);
        r->bloq_mov = 0;
        r->pm = sc_armas[MAR(m)->arma].mov;
        if (TIENE_EQ(MG[m], SC_EQ_ANTIGRAV)) r->pm = 6;                  /* 7067 */
    }
}

int sc_fin_turno(void)
{
    int m, x, fuera = 0;
    gat_m = -1; gat_r = 0;
    if (sc_st.fin) return sc_st.fin;
    for (m = 0; m < SC_NUM_MARINOS; m++) if (SC_MV(m) && !sc_mr[m].en_nave) fuera++;
    if (sc_st.primer_turno && fuera == 0) {      /* abandono: ningun marino salio de la nave */
        finalizar(1);
        return sc_st.fin;
    }
    for (m = 0; m < SC_NUM_MARINOS; m++) {        /* revelado al final del turno (C29A) */
        if (!SC_MV(m) || sc_mr[m].en_nave) continue;
        revelar_desde(MAR(m)->x, MAR(m)->y);
    }
    for (m = 0; m < SC_NUM_MARINOS; m++) MAR(m)->averia = 0;
    for (x = 0; x < SC_NUM_GRUPOS; x++) sc_grp[x].c.ev = (u8)(sc_grp[x].c.ev & SC_EVG_DEFENSA);   /* eventos 0..2: duran hasta el fin del turno del grupo */
    sc_comprobar_fin();
    if (sc_st.fin) return sc_st.fin;
    if (sc_st.turno >= SC_MAX_TURNOS) { finalizar(0); return sc_st.fin; }   /* 6E5C: turno >= 40 acaba la mision antes de la fase alien */
    sc_ia_turno();
    sc_comprobar_fin();
    if (sc_st.fin) return sc_st.fin;
    sc_st.turno++;
    sc_st.primer_turno = 0;
    reset_marinos();
    for (x = 0; x < SC_NUM_GRUPOS; x++) {                       /* DEFENSA dura hasta el inicio del turno del grupo */
        sc_grp[x].c.ev = (u8)(sc_grp[x].c.ev & ~SC_EVG_DEFENSA);
        sc_grp[x].c.actuo = 0;
        sc_grp[x].c.escan = (u8)(TIENE_EQ(x, SC_EQ_BIOESCAN) ? 3 : 0);
    }
    return sc_st.fin;
}

/* ---------------------------------------------------------------- inicio */
static void memset_ent(sc_entidad *q)
{
    u8 *b = (u8 *)q;
    int k;
    for (k = 0; k < (int)sizeof(sc_entidad); k++) b[k] = 0;
}


/* 1 si las 4 celdas de un 2x2 en (x,y) son suelo y estan libres (o las ocupa la entidad own) */
static int libre_2x2(int x, int y, int own)
{
    int k, cx, cy, i;
    if (x < 0 || y < 0 || x + 1 >= SC_MAPA_W || y + 1 >= SC_MAPA_H) return 0;
    for (k = 0; k < 4; k++) {
        cx = x + (k & 1); cy = y + (k >> 1); i = SC_IDX(cx, cy);
        if ((sc_mapa.celdas[i] & 0x7F) >= 0x10) return 0;
        if (sc_occ[i] && sc_occ[i] != 0x40 + own) return 0;
    }
    return 1;
}

int sc_juego_iniciar(int mision, int n_grupos, u32 semilla)
{
    int g, i, m, k, nplaced, x, y, tot;
    u8 cuenta[SC_TIPOS_ALIEN];
    u8 *c;
    sc_marino *p;
    sc_entidad *q;

    if (n_grupos < 1) n_grupos = 1;
    if (n_grupos > 3) n_grupos = 3;
    if (sc_mapa_cargar(mision) != 0) return -1;
    sc_rng_seed(semilla);
    c = (u8 *)&sc_st;
    gat_m = -1; gat_r = 0; sc_baja_n = 0;
    for (i = 0; i < (int)sizeof(sc_estado); i++) c[i] = 0;
    for (g = 0; g < SC_NUM_GRUPOS; g++) { sc_res[g].puntos = 0; sc_res[g].gana = 0; sc_res[g].activo = 0; }
    sc_occ_limpiar();
    sc_st.mision = mision; sc_st.n_grupos = n_grupos; sc_st.turno = 1; sc_st.primer_turno = 1;
    for (i = 0; i < 13; i++) sc_st.ev_cont[i] = 1;
    for (i = 0; i < SC_MAPA_N; i++) if ((sc_mapa.celdas[i] & 0x7F) >= 0x40) sc_mapa.celdas[i] = 0x03; /* unidades dibujadas */
    sc_regiones_calcular();
    for (g = 0; g < SC_NUM_GRUPOS; g++) {
        sc_grp[g].activo = (u8)(g < n_grupos);
        sc_grp[g].presente = sc_grp[g].activo;
        sc_grp[g].flags = 0;
        for (i = 0; i < SC_NUM_CONTADORES; i++) sc_grp[g].contadores[i] = 0;
        for (i = 0; i < SC_MARINOS_GRUPO; i++) {
            p = &sc_grp[g].marinos[i];
            p->activo = (u8)(g < n_grupos); p->fuera = 0; p->comandante = (u8)(i == 0);
            p->averia = 0; p->pad[0] = 0;
            if (p->arma > 9) p->arma = ARMAS_DEF[i];          /* 0 = desarmado (solo cuerpo a cuerpo): valido */
            m = g * SC_MARINOS_GRUPO + i;
            sc_mr[m].vida = (u8)(i == 0 ? 6 : 1); sc_mr[m].armadura = 2;
            sc_mr[m].disparos = 1; sc_mr[m].movs = 1; sc_mr[m].sec = 0; sc_mr[m].bomba = 0; sc_mr[m].pm = sc_armas[p->arma].mov;
            sc_mr[m].en_nave = 1; sc_mr[m].lleva_obj = 0; sc_mr[m].bloq_mov = 0;
        }
    }
    for (g = 0; g < n_grupos; g++) {            /* T017: reparto de ordenes y equipo; BA +0x25: armadura 3 del comandante */
        cartas_iniciar(g);
        if (TIENE_EQ(g, SC_EQ_CAMPO)) sc_mr[g * SC_MARINOS_GRUPO].armadura = 3;
        if (TIENE_EQ(g, SC_EQ_ANTIGRAV)) for (i = 0; i < SC_MARINOS_GRUPO; i++) sc_mr[g * SC_MARINOS_GRUPO + i].pm = 6;
    }
    /* Zonas de aterrizaje (bank0:C000/C068 y 75AB): los datos de plataforma de la mision (9 B por plataforma; salen de las letras r/R, y/Y, b/B del mapa) dan el rectangulo (x,y,w,h) de la plataforma de cada
     * grupo (se pinta con los tiles 8, 9, 10 = rojo, amarillo, cian) y las posiciones de salida: marino 1 en (t1,t2), marino 2 en (t3,t4), el 3 en
     * (t3+1,t4), el 4 en (t3+1,t4+1) y el 5 en (t3,t4+1). Toda la plataforma cuenta como nave. */
    for (g = 0; g < n_grupos; g++) {
        const u8 *rc = sc_misiones[mision].plat + 9 * (sc_plat_id[g] % 3);
        int zx, zy;
        for (zy = rc[1]; zy < rc[1] + rc[3] && zy < SC_MAPA_H; zy++)
            for (zx = rc[0]; zx < rc[0] + rc[2] && zx < SC_MAPA_W; zx++) { sc_rampa[SC_IDX(zx, zy)] = 1; sc_zona[SC_IDX(zx, zy)] = (u8)(sc_plat_id[g] % 3 + 1); }
        {   /* franjas de aviso a los dos lados largos de la plataforma (en el mapa solo vienen hechas las del grupo 0): 0x21 arriba/abajo, 0x22 a los lados */
            int rx = rc[0], ry = rc[1], rw = rc[2], rh = rc[3], q;
            /* las plataformas de los grupos 2 y 3 se apoyan en una fila de muro (0x10..0x1F): la celda lateral de ese extremo tambien lleva barrera (4 por lado) */
#define BARRERA_OK(t) ((t) == 0x20 || (t) == 0 || ((t) >= 0x10 && (t) <= 0x1F))
            for (q = 0; q < (rw >= rh ? rw : rh); q++) {
                int ax, ay, bx, by;
                if (rw >= rh) { ax = rx + q; ay = ry - 1; bx = ax; by = ry + rh; }
                else { ax = rx - 1; ay = ry + q; bx = rx + rw; by = ay; }
                if (ax >= 0 && ay >= 0 && ax < SC_MAPA_W && ay < SC_MAPA_H && BARRERA_OK(sc_mapa.celdas[SC_IDX(ax, ay)] & 0x7F))
                    sc_mapa.celdas[SC_IDX(ax, ay)] = (u8)(rw >= rh ? 0x21 : 0x22);
                if (bx >= 0 && by >= 0 && bx < SC_MAPA_W && by < SC_MAPA_H && BARRERA_OK(sc_mapa.celdas[SC_IDX(bx, by)] & 0x7F))
                    sc_mapa.celdas[SC_IDX(bx, by)] = (u8)(rw >= rh ? 0x21 : 0x22);
            }
#undef BARRERA_OK
        }
        for (k = 0; k < SC_MARINOS_GRUPO; k++) {
            switch (k) {
            case 0: x = rc[5]; y = rc[6]; break;
            case 1: x = rc[7]; y = rc[8]; break;
            case 2: x = rc[7] + 1; y = rc[8]; break;
            case 3: x = rc[7] + 1; y = rc[8] + 1; break;
            default: x = rc[7]; y = rc[8] + 1; break;
            }
            p = &sc_grp[g].marinos[k];
            p->x = (u8)x; p->y = (u8)y;
            if (x < SC_MAPA_W && y < SC_MAPA_H) { sc_occ[SC_IDX(x, y)] = (u8)(g * SC_MARINOS_GRUPO + k + 1); sc_rampa[SC_IDX(x, y)] = 1; }
        }
    }
    /* plataformas de los equipos que no juegan: el mapa ya las trae sin dibujar (minusculas = vacio, MAYUSCULAS = muro; doc/campanas.md) */
    /* entidades fijas */
    sc_entidades_cargar(mision);
    if (mision == 1) {                           /* M2: los 5 infestados solo existen con 1 grupo; con otro capitulo estan en (5..7,19..20) (EADE) */
        static const u8 alt[5][2] = { { 5, 19 }, { 6, 19 }, { 7, 19 }, { 5, 20 }, { 6, 20 } };
        int cap0 = (sc_grp[0].capitulo >= 1 && sc_grp[0].capitulo <= 3) ? sc_grp[0].capitulo : 1;
        int ren_cap = (int)((semilla >> 9) & 1U) ? (cap0 == 3 ? 2 : 3) : (cap0 == 1 ? 2 : 1);     /* uno de los otros dos capitulos (1..3), segun un bit de la semilla: no gasta numeros del generador */
        k = 0;
        for (i = 0; i < SC_MAX_ENT; i++) {
            q = &sc_ent[i];
            if (q->oculta == SC_ENT_LIBRE || q->tipo < SC_ALIEN_MCAOS || q->tipo > SC_ALIEN_CCAOS) continue;
            if (n_grupos > 1) { q->oculta = SC_ENT_LIBRE; continue; }
            q->pad = (u8)(0x10 + ren_cap);                                    /* renegado: se dibuja con los sprites de marinos de otro capitulo (elegido arriba) */
            if (sc_grp[0].capitulo != 1 && k < 5) { q->x = alt[k][0]; q->y = alt[k][1]; }
            k++;
        }
    }
    for (i = 0; i < SC_MAX_ENT; i++) {
        q = &sc_ent[i];
        if (q->oculta == SC_ENT_LIBRE) continue;
        q->estado = 1;
        if (q->tipo >= 1 && q->tipo <= 8) q->estado = sc_aliens_t[q->tipo].vida;
        q->rd = 0; q->flags = 0;
        if (q->tipo == 9) q->rd = 1;             /* escombros / panel / huevos: k8 */
        if (q->tipo == SC_ALIEN_ACORAZ && !libre_2x2(q->x, q->y, i)) q->oculta = SC_ENT_LIBRE;    /* sin hueco 2x2: no se crea */
        else ent_occ(i, 0x40 + i);
    }
    /* Acorazado 2x2 (716A): entidad especial (indice 40 del original), blip oculto en (cab[0x2B], cab[0x2C]) si cab[0x1E] != 0 */
    if (sc_reglas_m[mision].acor_pres) {
        for (i = SC_MAX_ENT - 1; i >= 0 && sc_ent[i].oculta != SC_ENT_LIBRE; i--) ;
        if (i >= 0 && libre_2x2(sc_reglas_m[mision].acor_x, sc_reglas_m[mision].acor_y, i)) {
            q = &sc_ent[i];
            memset_ent(q);
            q->x = sc_reglas_m[mision].acor_x; q->y = sc_reglas_m[mision].acor_y; q->orient = (u8)(sc_rng_n(4) + 1);
            q->oculta = 0; q->tipo = SC_ALIEN_ACORAZ; q->estado = sc_aliens_t[SC_ALIEN_ACORAZ].vida; q->r5 = 5; q->r6 = 1; q->r7 = 1;
            ent_occ(i, 0x40 + i);
        }
    }
    /* objeto de mision (cab[0x31..0x34]): fijo (rd 3, ocupa su celda) o portatil (rd 2, en el suelo: se recoge pisandolo) */
    if (sc_reglas_m[mision].obj_pres) {
        for (i = SC_MAX_ENT - 1; i >= 0 && sc_ent[i].oculta != SC_ENT_LIBRE; i--) ;
        if (i >= 0) {
            q = &sc_ent[i];
            q->x = sc_reglas_m[mision].obj_x; q->y = sc_reglas_m[mision].obj_y; q->oculta = 9; q->visible = 0x80; q->tipo = 9;
            q->estado = 1; q->flags = 0;
            q->rd = (u8)(sc_reglas_m[mision].obj_port ? 2 : 3);
            if (q->rd == 3) sc_occ[SC_IDX(q->x, q->y)] = (u8)(0x40 + i);
        }
    }
    /* reserva de aliens */
    sc_aliens_cuenta(mision, n_grupos, cuenta);
    tot = 0;
    for (k = 0; k < SC_TIPOS_ALIEN; k++) { sc_st.exist[k + 1] = cuenta[k]; tot += cuenta[k]; }
    sc_st.exist[SC_ALIEN_ACORAZ] = 0;      /* T017: el Acorazado es la entidad 2x2 fija (cuenta[6] la incluye); no sale de la reserva */
    nplaced = tot; (void)nplaced;
    return 0;
}

u32 sc_estado_hash(void)
{
    u32 h = 2166136261UL;
    int i;
    h = (h ^ (u32)sc_st.turno) * 16777619UL;
    h = (h ^ (u32)sc_st.fin) * 16777619UL;
    for (i = 0; i < SC_NUM_MARINOS; i++) h = (h ^ (u32)(MAR(i)->x + 64 * MAR(i)->y + 4096 * SC_MV(i))) * 16777619UL;
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE) h = (h ^ (u32)(sc_ent[i].x + 64 * sc_ent[i].y + 4096 * sc_ent[i].tipo + 65536 * sc_ent[i].estado)) * 16777619UL;
    for (i = 0; i < SC_NUM_GRUPOS; i++) h = (h ^ sc_grupo_puntos(&sc_grp[i])) * 16777619UL;
    return h & 0xFFFFFFFFUL;
}

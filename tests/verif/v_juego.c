/* Verificador T006: partidas largas con bot que avanza y dispara, invariantes tras CADA accion y cada turno:
 * ocupacion consistente, nadie fuera de mapa ni sobre muro, turno<=40, determinismo, tipos validos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_rng.h"
#include "sc_mapa.h"
#include "sc_grupos.h"
#include "sc_misiones.h"
#include "sc_reglas.h"
#include "sc_juego.h"
#include "sc_ia.h"
static long fallos = 0, acciones = 0, muertes_tot = 0, revel_tot = 0, mov_ok = 0, disp_ok = 0, melee_ok = 0;
static int cur_mis, cur_ng; static unsigned long cur_seed;
#define BAD(...) do { if (fallos++ < 15) { printf("FALLO M%d g%d seed%lu t%d: ", cur_mis+1, cur_ng, cur_seed, sc_st.turno); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int transitable(int x, int y) { int t = sc_mapa.celdas[SC_IDX(x, y)] & 0x7F; return t < 0x10 || (t >= 0x30 && t <= 0x3F); }
static void inv(const char *donde)
{
    int m, i, c = 0, o = 0, x, y;
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!sc_marino_vivo(m)) continue;
        o++; sc_marino_pos(m, &x, &y);
        if (x < 0 || x > 39 || y < 0 || y > 39) { BAD("%s marino %d fuera (%d,%d)", donde, m, x, y); continue; }
        if (!transitable(x, y)) BAD("%s marino %d sobre muro tile %02X (%d,%d)", donde, m, sc_mapa.celdas[SC_IDX(x,y)] & 0x7F, x, y);
        if (sc_occ[SC_IDX(x, y)] != m + 1) BAD("%s occ marino %d", donde, m);
        if (sc_mr[m].vida == 0) BAD("%s marino vivo con vida 0", donde);
    }
    for (i = 0; i < SC_MAX_ENT; i++) {
        if (sc_ent[i].oculta == SC_ENT_LIBRE) continue;
        if (sc_ent[i].tipo == 9 && sc_ent[i].rd == 2) continue;      /* T017: objeto portatil en el suelo, sin ocupar celda */
        o += SC_ENT_2X2(&sc_ent[i]) ? 4 : 1;                          /* T017: Acorazado 2x2 */
        if (sc_ent[i].x > 39 || sc_ent[i].y > 39) { BAD("%s ent %d fuera (%d,%d)", donde, i, sc_ent[i].x, sc_ent[i].y); continue; }
        if (sc_ent[i].tipo >= 1 && sc_ent[i].tipo <= 8 && !transitable(sc_ent[i].x, sc_ent[i].y))
            BAD("%s alien %d tipo %d sobre muro tile %02X (%d,%d)", donde, i, sc_ent[i].tipo, sc_mapa.celdas[SC_IDX(sc_ent[i].x, sc_ent[i].y)] & 0x7F, sc_ent[i].x, sc_ent[i].y);
        if (sc_ent[i].tipo > 9) BAD("%s ent %d tipo %d", donde, i, sc_ent[i].tipo);
        if (sc_occ[SC_IDX(sc_ent[i].x, sc_ent[i].y)] != 0x40 + i) BAD("%s occ ent %d = %02X", donde, i, sc_occ[SC_IDX(sc_ent[i].x, sc_ent[i].y)]);
    }
    for (i = 0; i < SC_MAPA_N; i++) if (sc_occ[i]) c++;
    if (c != o) BAD("%s celdas ocupadas %d != ocupantes %d", donde, c, o);
    if (sc_st.turno > SC_MAX_TURNOS) BAD("%s turno %d > 40", donde, sc_st.turno);
}
static u32 rs;
static int r(int n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (int)((rs >> 8) % (u32)n); }
static void bot(int m)
{
    int x, y, i, e, bd = 9999, ex = -1, ey = -1, d, best = -1, c, bc = 99999, k;
    static const int dx[4] = {0,0,-1,1}, dy[4] = {-1,1,0,0};
    sc_marino_pos(m, &x, &y);
    if (!sc_mr[m].en_nave) {
        for (k = 0; k < 4; k++) if (sc_melee(m, x+dx[k], y+dy[k]) == SC_OK) { melee_ok++; break; }
        for (e = 0; e < SC_MAX_ENT; e++) {
            if (sc_ent[e].oculta == SC_ENT_LIBRE || sc_ent[e].tipo == 0) continue;
            if (sc_disparar(m, sc_ent[e].x, sc_ent[e].y) == SC_OK) { disp_ok++; break; }
        }
        inv("tras disparo");
        for (k = -1; k <= 1; k++) for (i = -1; i <= 1; i++) if (x+i>=0&&x+i<40&&y+k>=0&&y+k<40) sc_abrir_puerta(m, x+i, y+k);
    }
    sc_marino_pos(m, &x, &y);
    for (e = 0; e < SC_MAX_ENT; e++) {
        if (sc_ent[e].oculta == SC_ENT_LIBRE || sc_ent[e].tipo == 0) continue;
        d = abs(sc_ent[e].x - x) + abs(sc_ent[e].y - y);
        if (d < bd) { bd = d; ex = sc_ent[e].x; ey = sc_ent[e].y; }
    }
    sc_alcance(x, y, sc_mr[m].pm, sc_mr[m].en_nave);
    for (i = 0; i < SC_MAPA_N; i++) {
        if (sc_dist[i] == SC_DIST_NO || sc_dist[i] == 0 || (sc_mr[m].en_nave && sc_rampa[i])) continue;
        c = ex >= 0 ? abs(i % 40 - ex) + abs(i / 40 - ey) : r(100);
        if (c < bc) { bc = c; best = i; }
    }
    if (best >= 0) { int rc = sc_mover(m, best % 40, best / 40); if (rc == SC_OK) mov_ok++; acciones++; }
    inv("tras mover");
}
static u32 jugar(int mis, int ng, unsigned long seed, int *turno_fin)
{
    int m, j, fin = 0, a;
    cur_mis = mis; cur_ng = ng; cur_seed = seed;
    sc_grupos_init();
    if (sc_juego_iniciar(mis, ng, (u32)seed)) { BAD("iniciar"); return 0; }
    rs = (u32)seed * 2654435761u + 1; if (!rs) rs = 1;
    inv("inicio");
    while (!fin) {
        for (j = 0; j < 3; j++) for (a = 0; a < SC_NUM_MARINOS; a++) {
            m = (a + r(15)) % SC_NUM_MARINOS;
            if (sc_marino_vivo(m) && !sc_st.fin) bot(m);
        }
        fin = sc_fin_turno();
        inv("fin turno");
        if (sc_st.turno > 41) { BAD("no termina"); break; }
    }
    sc_resultado_calcular();
    for (m = 0; m < 3; m++) for (j = 1; j <= 8; j++) muertes_tot += sc_st.muertes[m][j];
    *turno_fin = sc_st.turno;
    return sc_estado_hash() ^ ((u32)sc_st.fin << 28);
}
int main(int argc, char **argv)
{
    int mis, ng, s, t, t2, nsem = argc > 1 ? atoi(argv[1]) : 6, cnt[4] = {0,0,0,0}, maxt = 0;
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
    u32 h1, h2;
    for (mis = 0; mis < 12; mis++) for (ng = 1; ng <= 3; ng++) for (s = 0; s < nsem; s++) {
        unsigned long seed = 424200UL + s * 97 + mis * 13 + ng;
        h1 = jugar(mis, ng, seed, &t);
        h2 = jugar(mis, ng, seed, &t2);
        if (h1 != h2 || t != t2) BAD("no determinista %08lX vs %08lX", (unsigned long)h1, (unsigned long)h2);
        if (t > maxt) maxt = t;
        cnt[sc_st.fin]++;
    }
    printf("partidas=%d acciones_mover=%ld mov_ok=%ld disparos_ok=%ld melee_ok=%ld muertes_alien=%ld maxturno=%d fin(curso,vic,der,turn)=%d/%d/%d/%d fallos=%ld\n",
           12*3*nsem*2, acciones, mov_ok, disp_ok, melee_ok, muertes_tot, maxt, cnt[0], cnt[1], cnt[2], cnt[3], fallos);
    return fallos ? 1 : 0;
}

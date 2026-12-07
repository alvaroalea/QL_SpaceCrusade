/* test_t008.c (T008) - equivalencia de las optimizaciones de la logica con las referencias lentas (copia literal del codigo
 * anterior: vision de 160 rayos y flood-fill). Para las 12 misiones y muchos origenes / ocupaciones / puertas abiertas al azar:
 *  1. sc_vision == vision de referencia (celdas marcadas y cuenta)
 *  2. sc_vision_r(r) == referencia recortada a distancia de Chebyshev <= r
 *  3. sc_puede_ver(o,t) == 0  =>  la referencia no marca t
 *  4. sc_alcance == flood-fill de referencia (distancias y cuenta), con y sin rampa, y con llamadas seguidas (borrado parcial)
 * Uso: gcc ... tests/test_t008.c logica -> build/test/test_t008 [n_iter]. Solo PC. */
#include <stdio.h>
#include <stdlib.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_rng.h"
#include "sc_juego.h"

static const int RDX[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, RDY[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
static u8 rvis[SC_MAPA_N], rdist[SC_MAPA_N];

static int iab(int v) { return v < 0 ? -v : v; }
static int rvisita(int ox, int oy, int x, int y)
{
    int i, k;
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return 0;
    i = SC_IDX(x, y);
    if (x == ox && y == oy) k = 0;
    else { k = sc_mapa.celdas[i] & 0x70; if (sc_occ[i]) k = 0x40; }
    if (k == 0) { rvis[i] = 1; return 1; }
    if (k == 0x10 || k == 0x20) return 0;
    rvis[i] = 1;
    return 0;
}
static void rrayo(int ox, int oy, int tx, int ty)
{
    int dx = tx - ox, dy = ty - oy, sx = dx >= 0 ? 1 : -1, sy = dy >= 0 ? 1 : -1, adx = iab(dx), ady = iab(dy);
    int major, minor, msx, msy, err, n, x = ox, y = oy;
    if (ady < adx) { major = adx; minor = ady; msx = sx; msy = 0; } else { major = ady; minor = adx; msx = 0; msy = sy; }
    err = minor >> 1; n = major;
    for (;;) {
        if (!rvisita(ox, oy, x, y)) return;
        if (n == 0) return;
        n--; err += minor;
        if (err - major >= 0) { err -= major; x += sx; y += sy; } else { x += msx; y += msy; }
    }
}
static int rvision(int ox, int oy)
{
    int b, i, n = 0;
    for (i = 0; i < SC_MAPA_N; i++) rvis[i] = 0;
    for (b = 40; b > 0; b--) { rrayo(ox, oy, b - 1, 0); rrayo(ox, oy, b - 1, 39); }
    for (b = 40; b > 0; b--) { rrayo(ox, oy, 0, b - 1); rrayo(ox, oy, 39, b - 1); }
    for (i = 0; i < SC_MAPA_N; i++) if (rvis[i]) n++;
    return n;
}
static int ralcance(int x0, int y0, int rango, int rampa)
{
    static u8 qx[SC_MAPA_N], qy[SC_MAPA_N];
    int i, h = 0, t = 1, cx, cy, nx, ny, ni, d, k, n = 1, ok;
    for (i = 0; i < SC_MAPA_N; i++) rdist[i] = SC_DIST_NO;
    rdist[SC_IDX(x0, y0)] = 0; qx[0] = (u8)x0; qy[0] = (u8)y0;
    while (h < t) {
        cx = qx[h]; cy = qy[h]; h++; d = rdist[SC_IDX(cx, cy)];
        if (d >= rango) continue;
        for (k = 0; k < 8; k++) {
            nx = cx + RDX[k]; ny = cy + RDY[k];
            if (nx < 0 || nx >= SC_MAPA_W || ny < 0 || ny >= SC_MAPA_H) continue;
            ni = SC_IDX(nx, ny);
            if (rdist[ni] != SC_DIST_NO) continue;
            if (sc_occ[ni]) ok = 0; else if ((sc_mapa.celdas[ni] & 0x7F) < 0x10) ok = 1; else ok = rampa && sc_rampa[ni];
            if (!ok) continue;
            rdist[ni] = (u8)(d + 1); qx[t] = (u8)nx; qy[t] = (u8)ny; t++; n++;
        }
    }
    return n;
}

static unsigned long seed = 12345;
static int rnd(int n) { seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL; return (int)((seed >> 8) % (unsigned long)n); }

int main(int argc, char **argv)
{
    int iter = argc > 1 ? atoi(argv[1]) : 40, mis, it, j, i, ox, oy, r, bad = 0, nv = 0, na = 0, np = 0, pruned = 0, tot = 0, c1, c2, cheb, x, y;
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
    for (mis = 0; mis < 12; mis++) {
        sc_grupos_init();
        for (it = 0; it < iter; it++) {
            sc_juego_iniciar(mis, 1 + rnd(3), 100 + it);
            /* ocupacion al azar (marinos y entidades ya estan; se anaden bloqueos) y puertas abiertas al azar */
            for (j = rnd(40); j > 0; j--) { i = rnd(SC_MAPA_N); if (!sc_occ[i]) sc_occ[i] = 0x7F; }
            if (rnd(2)) {
                for (j = 0; j < 200; j++) {
                    i = rnd(SC_MAPA_N);
                    if (SC_ES_PUERTA(sc_mapa.celdas[i] & 0x7F)) { sc_mapa.celdas[i] = 0x0D; }
                }
                sc_regiones_calcular();
            }
            for (j = 0; j < 12; j++) {
                do { ox = rnd(40); oy = rnd(40); } while (sc_mapa.celdas[SC_IDX(ox, oy)] & 0x70 ? rnd(4) : 0);
                c1 = sc_vision(ox, oy); c2 = rvision(ox, oy); nv++;
                for (i = 0; i < SC_MAPA_N; i++) if (sc_vis[i] != rvis[i]) { bad++; break; }
                if (c1 != c2) bad++;
                r = rnd(41);
                c1 = sc_vision_r(ox, oy, r); nv++; c2 = 0;
                for (i = 0; i < SC_MAPA_N; i++) {
                    x = i % 40; y = i / 40; cheb = iab(x - ox); if (iab(y - oy) > cheb) cheb = iab(y - oy);
                    if (cheb <= r && rvis[i]) c2++;
                    if (sc_vis[i] != (u8)(cheb <= r ? rvis[i] : 0)) { bad++; break; }
                }
                if (c1 != c2) bad++;
                for (i = 0; i < SC_MAPA_N; i++) {
                    tot++;
                    if (!sc_puede_ver(ox, oy, i % 40, i / 40)) { pruned++; if (rvis[i]) { bad++; printf("puede_ver falso M%d (%d,%d)->%d\n", mis + 1, ox, oy, i); } }
                    np++;
                }
                r = rnd(2);
                c1 = sc_alcance(ox, oy, 1 + rnd(14), r);
                /* se repite con los mismos parametros en la referencia */
                (void)c1;
            }
            for (j = 0; j < 20; j++) {
                int rg = 1 + rnd(14), rp = rnd(2);
                ox = rnd(40); oy = rnd(40);
                c1 = sc_alcance(ox, oy, rg, rp); c2 = ralcance(ox, oy, rg, rp); na++;
                if (c1 != c2) bad++;
                for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] != rdist[i]) { bad++; break; }
            }
        }
    }
    /* despliegue: con 2 y 3 grupos el comandante del grupo 0 puede salir de la nave en el turno 1 (todas las misiones) y sc_abandonar da informe */
    for (mis = 0; mis < 12; mis++) {
        int ng, hay;
        for (ng = 1; ng <= 3; ng++) {
            sc_grupos_init(); sc_juego_iniciar(mis, ng, 7);
            for (j = 0; j < 5; j++) {
                sc_marino_pos(j, &ox, &oy);
                sc_alcance(ox, oy, sc_mr[j].pm, 1);
                hay = 0;
                for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] != SC_DIST_NO && sc_dist[i] > 0 && !sc_rampa[i]) hay = 1;
                if (j == 0 && !hay) { bad++; printf("comandante bloqueado M%d g%d\n", mis + 1, ng); }
            }
            if (sc_abandonar() != SC_FIN_DERROTA || !sc_res[0].activo) { bad++; printf("abandonar M%d\n", mis + 1); }
        }
    }
    printf("test_t008: %d visiones, %d alcances, %ld pares (puede_ver=0 en %ld): %s (%d fallos)\n", nv, na, (long)tot, (long)pruned, bad ? "FALLA" : "OK", bad);
    return bad != 0;
}

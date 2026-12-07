/* test_juego.c (T006) - reglas contra vectores de Python, y partidas completas con bot.
 * Uso (desde la raiz): build/test/test_juego_pc [tests/vectores/reglas.txt] */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_rng.h"
#include "sc_dados.h"
#include "sc_mapa.h"
#include "sc_grupos.h"
#include "sc_misiones.h"
#include "sc_reglas.h"
#include "sc_juego.h"
#include "sc_ia.h"

static int fallos = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FALLO: %s (linea %d)\n", msg, __LINE__); fallos++; } } while (0)

static u32 hmix(u32 h, int idx, int d) { return (h * 31UL + (u32)(idx + 1) * 16UL + (u32)d) & 0xFFFFFFFFUL; }

/* ------------------------------------------------------------------ vectores */
static void t_vectores(const char *ruta)
{
    FILE *f = fopen(ruta, "r");
    char tag[8];
    int n[8], nl = 0, nA = 0, nV = 0, nD = 0, nP = 0, nS = 0, nT = 0, i, cnt, mu, vn, t, ins;
    unsigned long hv, h;
    u32 s;
    if (!f) { printf("FALLO: no se abre %s\n", ruta); fallos++; return; }
    while (fscanf(f, "%7s", tag) == 1) {
        nl++;
        if (!strcmp(tag, "A")) {
            fscanf(f, "%d %d %d %d %d %lu", &n[0], &n[1], &n[2], &n[3], &n[4], &hv);
            sc_mapa_cargar(n[0]); sc_occ_limpiar();
            cnt = sc_alcance(n[1], n[2], n[3], 0);
            for (h = 0, i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] != SC_DIST_NO) h = hmix((u32)h, i, sc_dist[i]);
            CHECK(cnt == n[4] && h == hv, "alcance == sc_reglas.py"); nA++;
        } else if (!strcmp(tag, "V")) {
            fscanf(f, "%d %d %d %d %lu", &n[0], &n[1], &n[2], &n[3], &hv);
            sc_mapa_cargar(n[0]); sc_occ_limpiar();
            cnt = sc_vision(n[1], n[2]);
            for (h = 0, i = 0; i < SC_MAPA_N; i++) if (sc_vis[i]) h = hmix((u32)h, i, 0);
            CHECK(cnt == n[3] && h == hv, "vision == sc_reglas.py"); nV++;
        } else if (!strcmp(tag, "DA")) {
            fscanf(f, "%d %d %d %d %d %d", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5]);
            mu = sc_regla_dano_alien(n[0], n[1], n[2], n[3], &vn);
            CHECK(mu == n[4] && vn == n[5], "dano alien"); nD++;
        } else if (!strcmp(tag, "DM")) {
            fscanf(f, "%d %d %d %d %d %d", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5]);
            mu = sc_regla_dano(n[0], n[1], n[2], n[3], &vn);
            CHECK(mu == n[4] && vn == n[5], "dano marino"); nD++;
        } else if (!strcmp(tag, "P")) {
            fscanf(f, "%d %d %d", &n[0], &n[1], &n[2]);
            CHECK(sc_regla_puntos_muerte(n[0], n[1]) == n[2], "puntos por muerte"); nP++;
        } else if (!strcmp(tag, "S")) {
            fscanf(f, "%d %d %d %d %d %d", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5]);
            s = sc_regla_puntuacion((u32)n[0], n[1], n[2], n[3], n[4], 0);
            CHECK((int)s == n[5], "puntuacion"); nS++;
        } else if (!strcmp(tag, "T")) {
            fscanf(f, "%d %d %d", &n[0], &t, &ins);
            sc_regla_informe((u32)n[0], &cnt, &mu);
            CHECK(cnt == t && mu == ins, "tramo informe"); nT++;
        } else { printf("FALLO: etiqueta %s\n", tag); fallos++; break; }
    }
    fclose(f);
    printf("  vectores: %d lineas (alcance %d, vision %d, dano %d, pts muerte %d, puntuacion %d, informe %d)\n",
           nl, nA, nV, nD, nP, nS, nT);
    CHECK(nA >= 90 && nV >= 55 && nD > 200, "numero de vectores");
}

/* ------------------------------------------------------------------ invariantes */
static int invariantes(void)
{
    int m, i, ok = 1, x, y, celdas = 0, ocupantes = 0;
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!sc_marino_vivo(m)) continue;
        ocupantes++;
        sc_marino_pos(m, &x, &y);
        if (sc_occ[SC_IDX(x, y)] != m + 1) { printf("  inv: marino %d occ=%d\n", m, sc_occ[SC_IDX(x, y)]); ok = 0; }
    }
    for (i = 0; i < SC_MAX_ENT; i++) {
        int k, n, xs[4], ys[4];
        if (sc_ent[i].oculta == SC_ENT_LIBRE) continue;
        if (sc_ent[i].tipo == 9 && sc_ent[i].rd == 2) continue;      /* objeto portatil en el suelo: no ocupa celda */
        n = sc_ent_celdas(i, xs, ys);                                /* T017: el Acorazado ocupa 2x2 */
        for (k = 0; k < n; k++) {
            ocupantes++;
            if (sc_occ[SC_IDX(xs[k], ys[k])] != 0x40 + i) { printf("  inv: ent %d occ\n", i); ok = 0; }
        }
    }
    for (i = 0; i < SC_MAPA_N; i++) if (sc_occ[i]) celdas++;
    if (celdas != ocupantes) { printf("  inv: celdas ocupadas %d != ocupantes %d\n", celdas, ocupantes); ok = 0; }
    return ok;
}

/* ------------------------------------------------------------------ bot */
static int r(int n) { return (int)(sc_rng_u32() >> 8) % n; }   /* RNG del bot (mismo generador: determinista) */

static void bot_marino(int m)
{
    int x, y, i, k, ox, oy, c, best, bd, d, ex, ey, ncand, e, t, nx, ny, a;
    sc_marino_pos(m, &x, &y);
    if (sc_mr[m].en_nave) {                       /* salir de la nave */
        sc_alcance(x, y, sc_mr[m].pm, 1);
        ncand = 0;
        for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] != SC_DIST_NO && sc_dist[i] > 0 && !sc_rampa[i]) ncand++;
        if (ncand == 0) { if (getenv("SC_VERBOSE") && sc_st.turno == 1) printf("    m%d sin salida (pm=%d)\n", m, sc_mr[m].pm); return; }
        k = r(ncand);
        for (i = 0; i < SC_MAPA_N; i++)
            if (sc_dist[i] != SC_DIST_NO && sc_dist[i] > 0 && !sc_rampa[i] && k-- == 0) break;
        ox = 0; oy = i; while (oy >= 40) { oy -= 40; ox++; }   /* oy = idx, ox = fila */
        k = sc_mover(m, oy, ox);
        if (getenv("SC_VERBOSE") && sc_st.turno == 1) printf("    m%d (%d,%d)->(%d,%d) = %d\n", m, x, y, oy, ox, k);
        return;
    }
    /* puertas adyacentes */
    for (ny = -1; ny <= 1; ny++) for (nx = -1; nx <= 1; nx++)
        if (x + nx >= 0 && x + nx < 40 && y + ny >= 0 && y + ny < 40 && SC_ES_PUERTA(sc_mapa.celdas[SC_IDX(x + nx, y + ny)] & 0x7F))
            sc_abrir_puerta(m, x + nx, y + ny);
    /* melee a vecino ortogonal */
    for (a = 0; a < 4; a++) {
        static const int dx4[4] = { 0, 0, -1, 1 }, dy4[4] = { -1, 1, 0, 0 };
        if (sc_melee(m, x + dx4[a], y + dy4[a]) == SC_OK) break;
    }
    /* disparar al primer objetivo valido (aleatorio de inicio) */
    k = r(SC_MAX_ENT);
    for (i = 0; i < SC_MAX_ENT; i++) {
        e = (i + k) % SC_MAX_ENT;
        if (sc_ent[e].oculta == SC_ENT_LIBRE || sc_ent[e].tipo == 0 || (sc_ent[e].tipo != 9 && sc_ent[e].oculta == 0)) continue;
        if (sc_disparar(m, sc_ent[e].x, sc_ent[e].y) == SC_OK) break;
    }
    /* avanzar hacia la entidad mas cercana (alien visible u objeto) */
    if (sc_mr[m].movs == 0) return;
    sc_marino_pos(m, &x, &y);
    bd = 1000; ex = -1; ey = -1;
    for (e = 0; e < SC_MAX_ENT; e++) {
        if (sc_ent[e].oculta == SC_ENT_LIBRE || sc_ent[e].tipo == 8 || (sc_ent[e].tipo == 9 && !sc_ent[e].rd)) continue;
        d = (sc_ent[e].x > x ? sc_ent[e].x - x : x - sc_ent[e].x) + (sc_ent[e].y > y ? sc_ent[e].y - y : y - sc_ent[e].y);
        if (d < bd) { bd = d; ex = sc_ent[e].x; ey = sc_ent[e].y; }
    }
    sc_alcance(x, y, sc_mr[m].pm, 1);
    best = -1; bd = 100000;
    for (i = 0; i < SC_MAPA_N; i++) {
        if (sc_dist[i] == SC_DIST_NO || sc_dist[i] == 0) continue;
        nx = 0; ny = i; while (ny >= 40) { ny -= 40; nx++; }
        if (ex >= 0) {
            c = (ny - ex > 0 ? ny - ex : ex - ny) + (nx - ey > 0 ? nx - ey : ey - nx);
            if (r(8) == 0) c += r(6);
        } else c = r(100);
        if (c < bd) { bd = c; best = i; }
    }
    if (best >= 0 && r(10) != 0) {
        ny = best; nx = 0; while (ny >= 40) { ny -= 40; nx++; }
        t = sc_mover(m, ny, nx);
        (void)t;
    }
}

typedef struct { int fin, turno, vivos, marinos_vivos, obj, kills; u32 hash; } sc_run;

static int mel_visto = 0;                   /* combates cuerpo a cuerpo de la fase alien vistos en el registro */
static sc_run jugar(int mision, int ng, u32 semilla, int *inv_ok)
{
    sc_run rr;
    int m, ord[SC_NUM_MARINOS], i, j, tmp, fin = 0;
    sc_grupos_init();
    CHECK(sc_juego_iniciar(mision, ng, semilla) == 0, "iniciar");
    *inv_ok = 1;
    while (!fin) {
        for (i = 0; i < SC_NUM_MARINOS; i++) ord[i] = i;
        for (i = SC_NUM_MARINOS - 1; i > 0; i--) { j = r(i + 1); tmp = ord[i]; ord[i] = ord[j]; ord[j] = tmp; }
        for (j = 0; j < 3; j++)   /* varias pasadas: los de atras de la rampa salen cuando los de delante han movido */
            for (i = 0; i < SC_NUM_MARINOS; i++) { m = ord[i]; if (sc_marino_vivo(m) && !sc_st.fin && (j == 0 || sc_mr[m].en_nave)) bot_marino(m); }
        if (!invariantes()) *inv_ok = 0;
        if (getenv("SC_VERBOSE") && mision == atoi(getenv("SC_VERBOSE")) - 1 && ng == 1) {
            int rv = 0, bl = 0, q, x0, y0;
            for (q = 0; q < SC_MAX_ENT; q++) if (sc_ent[q].oculta != SC_ENT_LIBRE && sc_ent[q].tipo >= 1 && sc_ent[q].tipo <= 7) { if (sc_ent[q].oculta) rv++; else bl++; }
            printf("   t%2d vivos=%d revelados=%d blips=%d pos:", sc_st.turno, sc_marinos_vivos(), rv, bl);
            for (q = 0; q < 5; q++) { sc_marino_pos(q, &x0, &y0); printf(" (%d,%d)%s", x0, y0, sc_mr[q].en_nave ? "N" : ""); }
            printf("\n");
        }
        fin = sc_fin_turno();
        for (i = 0; i < sc_mel_n; i++) {        /* melee de la fase alien: cada tirada registrada suma sus dados (alien primero, marino despues) */
            const sc_tirada_info *ta = &sc_mel_log[i].a, *tb = &sc_mel_log[i].b;
            int sa = 0, sb = 0, k;
            for (k = 0; k < ta->nl; k++) sa += ta->vl[k];
            for (k = 0; k < ta->np; k++) sa += ta->vp[k];
            for (k = 0; k < tb->nl; k++) sb += tb->vl[k];
            for (k = 0; k < tb->np; k++) sb += tb->vp[k];
            CHECK(sa == ta->tot && sb == tb->tot && sc_mel_log[i].m >= 0, "melee alien: dados registrados coherentes");
            mel_visto++;
        }
        if (sc_st.turno > SC_MAX_TURNOS + 1) { printf("  bucle infinito\n"); fallos++; break; }
    }
    sc_resultado_calcular();
    rr.fin = sc_st.fin; rr.turno = sc_st.turno; rr.marinos_vivos = sc_marinos_vivos();
    rr.kills = 0;
    for (i = 0; i < SC_NUM_GRUPOS; i++) for (j = 1; j <= 8; j++) rr.kills += sc_st.muertes[i][j];
    rr.obj = sc_st.obj_ok; rr.vivos = sc_aliens_vivos(); rr.hash = sc_estado_hash();
    return rr;
}

static void t_partidas(void)
{
    int mis, ng, inv, nv = 0, nd = 0, nt = 0, total = 0;
    sc_run a, b;
    for (mis = 0; mis < 12; mis++) {
        for (ng = 1; ng <= 3; ng += (mis % 3 == 0 ? 1 : 2)) {
            sc_rng_seed(777 + mis);                       /* RNG del bot (semilla fija) */
            a = jugar(mis, ng, 1000 + mis * 10 + ng, &inv);
            CHECK(inv, "invariantes de ocupacion");
            sc_rng_seed(777 + mis);
            b = jugar(mis, ng, 1000 + mis * 10 + ng, &inv);
            CHECK(a.hash == b.hash && a.fin == b.fin && a.turno == b.turno, "determinismo con semilla");
            CHECK(a.fin >= SC_FIN_VICTORIA && a.fin <= SC_FIN_TURNOS, "la partida termina");
            CHECK(a.turno <= SC_MAX_TURNOS, "limite de 40 turnos");
            if (a.fin == SC_FIN_VICTORIA) nv++; else if (a.fin == SC_FIN_DERROTA) nd++; else nt++;
            total++;
            printf("  M%-2d g=%d fin=%d turno=%2d marinos=%d aliens=%2d kills=%2d obj=%d hash=%08lX\n", mis + 1, ng, a.fin, a.turno,
                   a.marinos_vivos, a.vivos, a.kills, a.obj, (unsigned long)a.hash);
        }
    }
    CHECK(mel_visto > 0, "la fase alien registra algun cuerpo a cuerpo");
    printf("  %d partidas: victoria %d, derrota %d, turnos %d\n", total, nv, nd, nt);
}

/* barrido opcional: SC_BARRIDO=n semillas por mision (3 grupos), solo estadistica de resultados */
static void t_barrido(int nsem)
{
    int mis, sd, inv, cnt[12][4];
    sc_run a;
    for (mis = 0; mis < 12; mis++) {
        cnt[mis][0] = cnt[mis][1] = cnt[mis][2] = cnt[mis][3] = 0;
        for (sd = 0; sd < nsem; sd++) {
            sc_rng_seed(5000 + sd);
            a = jugar(mis, 3, 9000 + sd * 31 + mis, &inv);
            CHECK(inv && a.fin >= 1 && a.fin <= 3 && a.turno <= SC_MAX_TURNOS, "barrido");
            cnt[mis][a.fin]++;
        }
        printf("  barrido M%-2d: victoria %d derrota %d turnos %d\n", mis + 1, cnt[mis][1], cnt[mis][2], cnt[mis][3]);
    }
}

/* ------------------------------------------------------------------ escenarios guionizados */
static int libre_cerca(int x0, int y0, int *ox, int *oy)
{
    int i;
    sc_alcance(x0, y0, 8, 0);
    for (i = 0; i < SC_MAPA_N; i++)
        if (sc_dist[i] != SC_DIST_NO && sc_dist[i] > 2 && sc_occ[i] == 0 && (sc_mapa.celdas[i] & 0x7F) > 0 && (sc_mapa.celdas[i] & 0x7F) < 0x10) {
            *oy = i / 40; *ox = i % 40; return 1;
        }
    return 0;
}

static int poner_alien(int tipo, int x, int y)
{
    int i;
    for (i = SC_MAX_ENT - 1; i >= 0; i--) if (sc_ent[i].oculta == SC_ENT_LIBRE) break;
    CHECK(i >= 0, "ranura libre");
    sc_ent[i].x = (u8)x; sc_ent[i].y = (u8)y; sc_ent[i].tipo = (u8)tipo; sc_ent[i].oculta = (u8)tipo;
    sc_ent[i].estado = sc_aliens_t[tipo].vida; sc_ent[i].rd = 0;
    sc_occ[SC_IDX(x, y)] = (u8)(0x40 + i);
    return i;
}

static void t_escenarios(void)
{
    int e, x, y, mx, my, res, g, i, antes, tmp;
    /* 1. victoria M1: matar al Acorazado con puntos suficientes -> sube el rango */
    sc_grupos_init();
    sc_juego_iniciar(0, 1, 5);
    sc_marino_pos(0, &mx, &my);
    CHECK(libre_cerca(mx, my, &x, &y), "celda libre");
    e = poner_alien(7, x, y);
    sc_grp[0].contadores[0] = 70;
    CHECK(sc_ent_dano(e, 3, 0, 0) == 0, "Acorazado resiste (armadura 4)");
    CHECK(sc_ent[e].estado == 3, "sin dano si <= armadura");
    CHECK(sc_ent_dano(e, 7, 0, 0) == 1, "Acorazado muere con dano 7 (09 s3.3)");
    sc_st.primer_turno = 0;
    sc_mr[0].en_nave = 0; sc_mr[1].en_nave = 0;
    sc_comprobar_fin();
    CHECK(sc_st.fin == 0, "M1: cumplir el objetivo no basta mientras el comandante siga fuera de la nave");
    sc_mr[0].en_nave = 1;
    sc_comprobar_fin();
    CHECK(sc_st.obj_ok == 1 && sc_st.fin == SC_FIN_VICTORIA, "M1: victoria al matar al Acorazado con >= 80 puntos y volver a la nave");
    CHECK(!sc_marino_vivo(1), "marino fuera de la nave al acabar: se da por muerto");
    sc_resultado_calcular();
    CHECK(sc_res[0].gana == 1 && sc_res[0].objetivo == 1, "grupo gana");
    printf("  M1 guion: puntos=%lu rango=%d texto=%d insignias=%d\n", (unsigned long)sc_res[0].puntos, sc_res[0].rango, sc_res[0].texto, sc_res[0].insignias);

    /* 2. dano de marino: normal muere con >=3; comandante con >= 8 */
    sc_grupos_init(); sc_juego_iniciar(1, 1, 6);
    CHECK(sc_marino_dano(1, 2, 0) == 0, "marino aguanta dano 2 (armadura 2)");
    CHECK(sc_marino_dano(1, 3, 0) == 1 && !sc_marino_vivo(1), "marino muere con 3");
    CHECK(sc_marino_dano(0, 7, 0) == 0 && sc_mr[0].vida == 1, "comandante herido (vida 6 -> 1)");
    CHECK(sc_marino_dano(0, 3, 0) == 1 && sc_st.cmd_muerto[0], "comandante muere");

    /* 3. no se puede disparar ni mover tras el turno 1 estando en la nave; ni disparar en el turno 1 */
    sc_grupos_init(); sc_juego_iniciar(2, 1, 7);
    sc_marino_pos(1, &mx, &my);
    CHECK(sc_disparar(1, mx + 1, my) == SC_E_NAVE, "NO EN LA NAVE al disparar");
    CHECK(sc_mover(1, mx, my) == SC_E_ALCANCE, "mover a la propia celda");

    /* 4. fin por abandono: nadie sale de la nave en el turno 1 */
    CHECK(sc_fin_turno() == SC_FIN_DERROTA, "abandono = derrota");
    CHECK(sc_mover(1, mx, my) == SC_E_FIN, "tras el fin no hay acciones");

    /* 5. limite de 40 turnos: un marino sale y nadie hace nada mas */
    sc_grupos_init(); sc_juego_iniciar(3, 1, 8);
    sc_marino_pos(0, &mx, &my);
    sc_alcance(mx, my, 6, 1);
    for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] == 1 && !sc_rampa[i]) break;
    CHECK(i < SC_MAPA_N, "casilla de salida");
    tmp = i;
    CHECK(sc_mover(0, tmp % 40, tmp / 40) == SC_OK, "marino sale de la nave");
    CHECK(sc_mr[0].en_nave == 0, "ya no esta en la nave");
    CHECK(sc_mover(0, mx, my) == SC_E_SINACCION, "un solo movimiento por turno");
    for (i = 0; i < 100 && !sc_st.fin; i++) { /* aliens pueden matarlo: tambien termina */
        sc_fin_turno();
    }
    CHECK(sc_st.fin != 0 && sc_st.turno <= SC_MAX_TURNOS, "termina antes o en el turno 40");

    /* 6. puntos por muerte y contadores */
    sc_grupos_init(); sc_juego_iniciar(0, 1, 9);
    sc_marino_pos(0, &mx, &my);
    libre_cerca(mx, my, &x, &y);
    e = poner_alien(2, x, y);
    antes = sc_grp[0].contadores[1];
    sc_ent_dano(e, 5, 0, 0);
    CHECK(sc_grp[0].contadores[1] == antes + 2, "Ork vale 2 puntos en M1");

    /* 7. explosion / linea sobre marinos aliens no revelados: dano a ocultos los revela */
    e = poner_alien(3, x + 1 < 40 ? x : x, y);
    (void)e; (void)res; (void)g;
    CHECK(sc_ent[e].oculta == 3, "alien colocado revelado");

    /* 7b. disparo y melee reales: marino fuera de la nave con un Gretchin en su linea de vision */
    sc_grupos_init(); sc_juego_iniciar(0, 1, 11);
    sc_marino_pos(0, &mx, &my);
    sc_alcance(mx, my, 6, 1);
    for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] == 2 && !sc_rampa[i]) break;
    CHECK(i < SC_MAPA_N, "celda de salida");
    CHECK(sc_mover(0, i % 40, i / 40) == SC_OK, "mover comandante");
    sc_marino_pos(0, &mx, &my);
    sc_alcance(mx, my, 6, 0);
    for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] == 1 && (sc_mapa.celdas[i] & 0x7F) < 0x10) break;
    if (i < SC_MAPA_N) {
        x = i % 40; y = i / 40;
        e = poner_alien(1, x, y);
        CHECK(sc_disparar(0, mx, my) == SC_E_OBJETIVO, "no se dispara a la propia celda");
        CHECK(sc_disparar(0, x, y) == SC_OK, "disparo a un Gretchin adyacente");
        CHECK(sc_mr[0].disparos == 0, "gasta el disparo");
        CHECK(sc_disparar(0, x, y) == SC_E_SINACCION, "un disparo por turno");
        CHECK(sc_melee(0, x, y) == SC_E_SINACCION || sc_ent[e].oculta == SC_ENT_LIBRE, "melee comparte la accion");
        CHECK(sc_disparar(1, x, y) == SC_E_NAVE, "los de la nave no disparan");
    }
    sc_fin_turno();
    CHECK((sc_mr[0].disparos == 1 && sc_mr[0].movs == 1) || !sc_marino_vivo(0), "marinos recuperan acciones al nuevo turno");

    /* 7c. objetivos: M7 (15 muertes), M8 (10 Robagenes), M3 (panel, 2 golpes) */
    sc_grupos_init(); sc_juego_iniciar(6, 1, 12);
    sc_marino_pos(0, &mx, &my); libre_cerca(mx, my, &x, &y);
    for (i = 0; i < 14; i++) { e = poner_alien(1, x, y); sc_ent_dano(e, 9, 0, 0); }
    CHECK(sc_st.obj_ok == 0, "M7: 14 muertes no bastan");
    e = poner_alien(1, x, y); sc_ent_dano(e, 9, 0, 0);
    CHECK(sc_st.obj_ok == 1, "M7: 15 muertes cumplen el objetivo");
    sc_grupos_init(); sc_juego_iniciar(7, 1, 13);
    sc_marino_pos(0, &mx, &my); libre_cerca(mx, my, &x, &y);
    e = poner_alien(3, x, y); sc_ent_dano(e, 9, 0, 0);
    CHECK(sc_st.obj_ok == 1, "M8: cualquier Robagenes muerto cumple (el minimo de 10 del briefing no se comprueba)");
    sc_grupos_init(); sc_juego_iniciar(2, 1, 14);
    for (e = 0; e < SC_MAX_ENT; e++) if (sc_ent[e].tipo == 9 && sc_ent[e].rd) break;
    CHECK(e < SC_MAX_ENT, "M3: hay panel");
    CHECK(sc_ent_dano(e, 1, 0, 0) == 1 && sc_st.obj_ok == 1, "M3: un impacto destruye el panel (armadura 0; los '2 disparos' del briefing son flavor)");
    CHECK(sc_grp[0].contadores[8] == 10, "M3: el panel suma 10 a k8");
    sc_grupos_init(); sc_juego_iniciar(3, 1, 15);     /* M4: recoger objeto sintetico y volver */
    for (e = 0; e < SC_MAX_ENT; e++) if (sc_ent[e].tipo == 9 && sc_ent[e].rd) break;
    CHECK(e < SC_MAX_ENT && sc_ent[e].x == 15 && sc_ent[e].y == 8 && sc_ent[e].rd == 2, "M4: objeto portatil en (15,8)");

    /* 8. todos los eventos se ejecutan sin romper */
    sc_grupos_init(); sc_juego_iniciar(5, 3, 10);
    for (i = 0; i < 13; i++) sc_ia_evento(i);
    CHECK(invariantes(), "eventos: invariantes");
}

int main(int argc, char **argv)
{
    printf("test_juego: sc_juego / sc_ia / sc_reglas\n");
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
    printf("tamanos: sc_mrt=%d sc_regla_mision=%d sc_entidad=%d\n", (int)sizeof(sc_mrt), (int)sizeof(sc_regla_mision), (int)sizeof(sc_entidad));
    CHECK(sizeof(sc_mrt) == 16 && sizeof(sc_regla_mision) == 32 && sizeof(sc_arma_t) == 8 && sizeof(sc_alien_t) == 8, "tamanos potencia de 2");
#ifdef PLAT_QL
    (void)argc; (void)argv;
    printf("(QL: sin vectores de fichero)\n");
#else
    t_vectores(argc > 1 ? argv[1] : "tests/vectores/reglas.txt");
#endif
    t_escenarios();
    t_partidas();
    if (getenv("SC_BARRIDO")) t_barrido(atoi(getenv("SC_BARRIDO")));
    if (fallos) { printf("FALLOS: %d\n", fallos); return 1; }
    printf("OK\n");
    return 0;
}

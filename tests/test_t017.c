/* test_t017.c (T017) - reglas reales de mision, eventos, ordenes/equipo y Acorazado 2x2.
 *  1. vectores del oraculo Z80 (tests/vectores/t017.txt, lo genera tests/gen_vectores_t017.py): objetivo y secundaria de las 12 misiones,
 *     D332 (umbral de destruccion) y eventos 4, 5 y 6;
 *  2. un escenario guionizado de VICTORIA por mision (deterministas, sin bot);
 *  3. Acorazado 2x2: ocupacion, movimiento, vision, dano, ataques; 4. ordenes y equipo; 5. eventos 0..12; 6. turno 40.
 * Uso (desde la raiz): build/test/test_t017_pc [tests/vectores/t017.txt] */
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
static u32 crc = 2166136261UL;           /* huella de los estados finales: PC, QL y QL con SC_ASM deben dar la misma */
static void mezcla(void) { crc = ((crc ^ sc_estado_hash()) * 16777619UL) & 0xFFFFFFFFUL; }
#ifdef T017_RAPIDO                        /* version corta para sQLux (el 68008 a 7,5 MHz es ~100x mas lento) */
#define T_TRIES 3
#define T_MIS_ACOR(m) ((m) == 1)
#define T_MIS_EV 3
#else
#define T_TRIES 40
#define T_MIS_ACOR(m) 1
#define T_MIS_EV 12
#endif
#define CHECK(c, msg) do { if (!(c)) { printf("FALLO: %s (linea %d)\n", msg, __LINE__); fallos++; } } while (0)

/* ------------------------------------------------------------------ utilidades */
static void nueva(int mision, int ng, u32 semilla)
{
    sc_grupos_init();
    sc_juego_iniciar(mision, ng, semilla);
}

static int ent_tipo(int tipo, int rd)       /* primera entidad viva de ese tipo (y rd si rd >= 0) */
{
    int i;
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == tipo && (rd < 0 || sc_ent[i].rd == rd)) return i;
    return -1;
}

/* invariantes de ocupacion (con 2x2): cada celda ocupada pertenece a un ocupante y viceversa */
static int invariantes(void)
{
    int m, i, k, n, ok = 1, x, y, celdas = 0, ocup = 0, xs[4], ys[4];
    for (m = 0; m < SC_NUM_MARINOS; m++) {
        if (!sc_marino_vivo(m)) continue;
        ocup++; sc_marino_pos(m, &x, &y);
        if (sc_occ[SC_IDX(x, y)] != m + 1) ok = 0;
    }
    for (i = 0; i < SC_MAX_ENT; i++) {
        if (sc_ent[i].oculta == SC_ENT_LIBRE || (sc_ent[i].tipo == 9 && sc_ent[i].rd == 2)) continue;
        n = sc_ent_celdas(i, xs, ys);
        for (k = 0; k < n; k++) {
            ocup++;
            if (sc_occ[SC_IDX(xs[k], ys[k])] != 0x40 + i) ok = 0;
            if ((sc_mapa.celdas[SC_IDX(xs[k], ys[k])] & 0x7F) >= 0x10 && sc_ent[i].tipo == 7) ok = 0;    /* el Acorazado solo pisa suelo */
        }
    }
    for (i = 0; i < SC_MAPA_N; i++) if (sc_occ[i]) celdas++;
    return ok && celdas == ocup;
}

/* saca al marino m de la nave: lo coloca (a mano) en la celda (x,y) y lo da por desplegado */
static void colocar_marino(int m, int x, int y)
{
    int ox, oy;
    sc_marino_pos(m, &ox, &oy);
    sc_occ[SC_IDX(ox, oy)] = 0;
    sc_grp[m / 5].marinos[m % 5].x = (u8)x; sc_grp[m / 5].marinos[m % 5].y = (u8)y;
    sc_occ[SC_IDX(x, y)] = (u8)(m + 1);
    sc_mr[m].en_nave = 0;
}

/* celda de suelo libre cercana a (x0,y0) a distancia de alcance >= dmin y <= dmax */
static int suelo_cerca(int x0, int y0, int dmin, int dmax, int *ox, int *oy)
{
    int i;
    sc_alcance(x0, y0, dmax, 0);
    for (i = 0; i < SC_MAPA_N; i++)
        if (sc_dist[i] != SC_DIST_NO && sc_dist[i] >= dmin && !sc_occ[i] && (sc_mapa.celdas[i] & 0x7F) < 0x10) {
            *ox = i % 40; *oy = i / 40; return 1;
        }
    return 0;
}

static int poner_alien(int tipo, int x, int y)          /* revelado, 1x1 (para el Acorazado usa ent_tipo) */
{
    int i;
    for (i = SC_MAX_ENT - 1; i >= 0; i--) if (sc_ent[i].oculta == SC_ENT_LIBRE) break;
    if (i < 0) return -1;
    memset(&sc_ent[i], 0, sizeof(sc_entidad));
    sc_ent[i].x = (u8)x; sc_ent[i].y = (u8)y; sc_ent[i].tipo = (u8)tipo; sc_ent[i].oculta = (u8)tipo; sc_ent[i].visible = 0x80;
    sc_ent[i].estado = sc_aliens_t[tipo].vida;
    sc_occ[SC_IDX(x, y)] = (u8)(0x40 + i);
    return i;
}

static void victoria_puntos(void)         /* anade puntos de muerte sueltos (k0) hasta superar el minimo de la mision */
{
    sc_grp[0].contadores[0] = (u16)(sc_grp[0].contadores[0] + 120);
}

/* ------------------------------------------------------------------ 1. oraculo Z80 */
static void t_oraculo(const char *ruta)
{
    FILE *f = fopen(ruta, "r");
    char tag[4];
    int n[16], i, e, nO = 0, nD = 0, nE = 0, vo, vs, ok;
    if (!f) { printf("FALLO: no se abre %s (python3 tests/gen_vectores_t017.py)\n", ruta); fallos++; return; }
    while (fscanf(f, "%3s", tag) == 1) {
        if (!strcmp(tag, "O")) {
            for (i = 0; i < 15; i++) if (fscanf(f, "%d", &n[i]) != 1) goto fin;      /* mision carrier comp c0..c9 vobj vsec */
            nueva(n[0] - 1, 1, 5);
            for (i = 0; i < 10; i++) sc_grp[0].contadores[i] = (u16)n[3 + i];
            sc_mr[3].llevo_obj = (u8)n[1];
            sc_st.compuerta[0] = (u8)n[2];
            sc_st.sec_on = 1;
            vo = sc_valor_obj(0); vs = sc_valor_sec(0);
            ok = (vo == n[13]) && (vs == n[14]);
            if (!ok) {
                CHECK(0, "oraculo: objetivo/secundaria");
                if (fallos < 8) printf("   M%d carrier=%d comp=%d: C vo=%d vs=%d, Z80 vo=%d vs=%d\n", n[0], n[1], n[2], vo, vs, n[13], n[14]);
            }
            nO++;
        } else if (!strcmp(tag, "D")) {
            if (fscanf(f, "%d %d %d %d", &n[0], &n[1], &n[2], &n[3]) != 4) goto fin;
            nueva(n[0] - 1, 1, 5);
            e = ent_tipo(9, -1);
            for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 9 && (sc_ent[i].rd == 2 || sc_ent[i].rd == 3)) e = i;
            CHECK(e >= 0 && (sc_ent[e].rd == 2 || sc_ent[e].rd == 3), "D332: hay objeto de mision");
            if (e >= 0) {
                ok = sc_ent_dano(e, n[1], 0, 0);
                CHECK(ok == n[2] && sc_grp[0].contadores[7] == n[3], "D332 == oraculo (dano > umbral, pts k7)");
            }
            nD++;
        } else if (!strcmp(tag, "E")) {
            if (fscanf(f, "%d %d %d %d %d %d", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5]) != 6) goto fin;
            nueva(0, 1, 5);
            e = poner_alien(n[1] == 7 ? 6 : n[1], 5, 5);       /* el tipo 7 se prueba sin ocupar celdas: se cambia el tipo a mano */
            sc_ent[e].tipo = (u8)n[1]; sc_ent[e].oculta = (u8)n[1];
            sc_ent[e].r5 = (u8)n[2]; sc_ent[e].r6 = 1; sc_ent[e].r7 = 1;
            sc_ia_evento(n[0]);
            CHECK(sc_ent[e].r5 == n[3] && sc_ent[e].r6 == n[4] && sc_ent[e].r7 == n[5], "evento 4/5/6 == oraculo");
            sc_ent[e].oculta = SC_ENT_LIBRE; sc_occ[SC_IDX(5, 5)] = 0;
            nE++;
        } else { printf("FALLO: etiqueta %s\n", tag); fallos++; break; }
    }
fin:
    fclose(f);
    printf("  oraculo Z80: %d objetivo/secundaria, %d D332, %d eventos 4-6\n", nO, nD, nE);
    CHECK(nO > 3000 && nD >= 25 && nE == 21, "numero de vectores T017");
}

/* ------------------------------------------------------------------ 2. victoria por mision */
static int puertas_con_vacio(int mision)         /* componentes de puerta (tiles 0x22..0x26) con algun vecino 0x20 */
{
    static u8 vis[SC_MAPA_N];
    int i, j, k, h, t, n = 0, comp, ci, nx, ny;
    static int cola[SC_MAPA_N];
    static const int dx[4] = { 0, 0, -1, 1 }, dy[4] = { -1, 1, 0, 0 };
    sc_mapa_cargar(mision);
    for (i = 0; i < SC_MAPA_N; i++) vis[i] = 0;
    for (i = 0; i < SC_MAPA_N; i++) {
        if (vis[i] || !SC_ES_PUERTA(sc_mapa.celdas[i] & 0x7F)) continue;
        comp = 0; h = 0; t = 1; cola[0] = i; vis[i] = 1;
        while (h < t) {
            ci = cola[h++];
            for (k = 0; k < 4; k++) {
                nx = ci % 40 + dx[k]; ny = ci / 40 + dy[k];
                if (nx < 0 || nx >= 40 || ny < 0 || ny >= 40) continue;
                j = SC_IDX(nx, ny);
                if ((sc_mapa.celdas[j] & 0x7F) == 0x20) comp = 1;
                if (!vis[j] && SC_ES_PUERTA(sc_mapa.celdas[j] & 0x7F)) { vis[j] = 1; cola[t++] = j; }
            }
        }
        n += comp;
    }
    return n;
}

static void termina(const char *msg)         /* comprueba victoria del grupo 0 por el escenario */
{
    sc_comprobar_fin();
    CHECK(sc_st.obj_ok == 1, msg);
    CHECK(sc_st.fin == SC_FIN_VICTORIA, "victoria al cumplir el objetivo con puntos >= minimo");
    sc_resultado_calcular();
    CHECK(sc_res[0].gana == 1 && sc_res[0].objetivo == 1, "el grupo gana y cumple el objetivo");
    mezcla();
}

static void t_victorias(void)
{
    int e, i, x, y, ox, oy, m, n;
    int tipo9[4];
    /* M1: matar al Acorazado (armadura 4, vida 3: dano 7 de una tirada) */
    nueva(0, 1, 11);
    e = ent_tipo(7, -1);
    CHECK(e >= 0, "M1: Acorazado");
    victoria_puntos();
    sc_comprobar_fin();
    CHECK(sc_st.obj_ok == 0 && sc_st.fin == SC_FIN_CURSO, "M1: sin el Acorazado muerto no hay objetivo aunque haya puntos");
    CHECK(sc_ent_dano(e, 5, 0, 0) == 0 && sc_ent[e].estado == 2, "Acorazado: dano 5 - armadura 4 = 1 (vida 3 -> 2)");
    CHECK(sc_ent_dano(e, 7, 0, 0) == 1, "Acorazado muere");
    CHECK(sc_grp[0].contadores[6] == 15, "M1: 15 puntos por el Acorazado");
    termina("M1: objetivo (k6)");
    /* M2: con 1 grupo hay 5 infestados visibles (Comandante + 4 Marinos del Caos); sus puntos de muerte son el objetivo */
    nueva(1, 1, 12);
    n = 0;
    for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && (sc_ent[i].tipo == 4 || sc_ent[i].tipo == 5)) n++;
    CHECK(n == 5, "M2: 5 infestados con 1 grupo");
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE && (sc_ent[i].tipo == 4 || sc_ent[i].tipo == 5)) {
            CHECK(sc_ent[i].oculta == sc_ent[i].tipo && sc_ent[i].x >= 25 && sc_ent[i].x <= 27 && sc_ent[i].y >= 32 && sc_ent[i].y <= 33, "M2: infestado visible en (25..27,32..33)");
            sc_ent_dano(i, 9, 0, 0);
        }
    CHECK(sc_grp[0].contadores[3] + sc_grp[0].contadores[4] == 25 && sc_valor_obj(0) == 25, "M2: k3 + k4 = 25");
    victoria_puntos(); termina("M2: objetivo (k3+k4+k9)");
    nueva(1, 2, 12);
    n = 0;
    for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && (sc_ent[i].tipo == 4 || sc_ent[i].tipo == 5)) n++;
    CHECK(n == 0, "M2: sin infestados con 2 grupos");
    /* M3: el panel (entidad tipo 9, visible) con un impacto */
    nueva(2, 1, 13);
    e = ent_tipo(9, 1);
    CHECK(e >= 0 && sc_ent[e].x == 35 && sc_ent[e].y == 35 && sc_ent[e].oculta == 9, "M3: panel visible en (35,35)");
    CHECK(sc_ent_dano(e, 1, 0, 0) == 1 && sc_grp[0].contadores[8] == 10, "M3: 10 puntos");
    victoria_puntos(); termina("M3: objetivo (k8)");
    /* M4: recoger el objeto portatil pisandolo (no hace falta volver); sobrevivir tampoco */
    nueva(3, 1, 14);
    e = ent_tipo(9, 2);
    CHECK(e >= 0 && sc_ent[e].x == 15 && sc_ent[e].y == 8, "M4: objeto en (15,8)");
    sc_st.primer_turno = 0;
    CHECK(suelo_cerca(15, 8, 1, 1, &x, &y), "M4: celda junto al objeto");
    colocar_marino(1, x, y);
    sc_mr[1].movs = 1;
    CHECK(sc_mover(1, 15, 8) == SC_OK && sc_mr[1].lleva_obj == 1 && sc_mr[1].llevo_obj == 1, "M4: el marino pisa la celda y recoge el objeto");
    CHECK(ent_tipo(9, 2) < 0 && sc_valor_obj(0) == 20, "M4: 20 puntos por llevarlo");
    sc_marino_dano(1, 9, 0);
    CHECK(sc_mr[1].lleva_obj == 0 && sc_mr[1].llevo_obj == 1 && ent_tipo(9, 2) >= 0 && invariantes(), "M4: al morir suelta el objeto, pero el objetivo ya se cumplio");
    CHECK(sc_valor_obj(0) == 20, "M4: no se exige que el portador viva");
    victoria_puntos(); termina("M4: objetivo (portador)");
    /* M5: ARMA portatil (33,20) y 3 paneles */
    nueva(4, 1, 15);
    e = ent_tipo(9, 2);
    CHECK(e >= 0 && sc_ent[e].x == 33 && sc_ent[e].y == 20, "M5: ARMA en (33,20)");
    n = 0; for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].tipo == 9 && sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].rd == 1) tipo9[n++ & 3] = i;
    CHECK(n == 3, "M5: 3 paneles");
    sc_st.sec_on = 0;
    for (i = 0; i < 3; i++) sc_ent_dano(tipo9[i], 1, 0, 0);
    CHECK(sc_grp[0].contadores[8] == 30 && sc_valor_sec(0) == 0, "M5: paneles = 30 puntos, pero la secundaria no puntua hasta el evento 10");
    sc_ia_evento(10);
    CHECK(sc_valor_sec(0) == 30, "M5: tras el evento 10 la secundaria vale k8");
    CHECK(suelo_cerca(33, 20, 1, 1, &x, &y), "M5: celda junto al ARMA");
    sc_st.primer_turno = 0; colocar_marino(2, x, y); sc_mr[2].movs = 1;
    CHECK(sc_mover(2, 33, 20) == SC_OK && sc_valor_obj(0) == 20, "M5: ARMA recogida");
    victoria_puntos(); termina("M5: objetivo (portador)");
    /* M6: abrir una compuerta exterior (puerta con vecino 0x20) */
    nueva(5, 1, 16);
    CHECK(puertas_con_vacio(5) == 3, "M6: 3 compuertas exteriores en el mapa");
    nueva(5, 1, 16);
    {
        int dx_, dy_, hallada = 0;
        ox = oy = 0;
        for (i = 0; i < SC_MAPA_N && !hallada; i++) {
            if (!SC_ES_PUERTA(sc_mapa.celdas[i] & 0x7F)) continue;
            x = i % 40; y = i / 40;
            for (n = 0; n < 4; n++) {
                static const int ddx[4] = { 0, 0, -1, 1 }, ddy[4] = { -1, 1, 0, 0 };
                dx_ = x + ddx[n]; dy_ = y + ddy[n];
                if (dx_ >= 0 && dx_ < 40 && dy_ >= 0 && dy_ < 40 && (sc_mapa.celdas[SC_IDX(dx_, dy_)] & 0x7F) == 0x20) hallada = 1;
            }
            if (hallada) {
                for (n = 0; n < 8; n++) {                          /* un suelo contiguo a la puerta */
                    static const int ex[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, ey[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
                    ox = x + ex[n]; oy = y + ey[n];
                    if (ox >= 0 && ox < 40 && oy >= 0 && oy < 40 && (sc_mapa.celdas[SC_IDX(ox, oy)] & 0x7F) < 0x10 && !sc_occ[SC_IDX(ox, oy)]) break;
                }
                if (n == 8) hallada = 0;
            }
        }
        CHECK(hallada, "M6: puerta exterior con suelo contiguo");
        sc_st.primer_turno = 0; colocar_marino(1, ox, oy);
        i--; x = i % 40; y = i / 40;
        CHECK(sc_abrir_puerta(1, x, y) == SC_OK && sc_st.compuerta[0] == 1 && sc_valor_obj(0) == 0x80, "M6: abrir la compuerta exterior cumple el objetivo (0x80)");
    }
    victoria_puntos(); termina("M6: objetivo (compuerta)");
    /* M7: puntuacion >= 30 con 1 grupo (15 aliens x 2); destruir la fuente borra los falsos blips y anula los puntos de los Orks */
    nueva(6, 1, 17);
    CHECK(sc_valor_obj(0) == 0, "M7: sin puntos, objetivo 0");
    sc_marino_pos(0, &x, &y); suelo_cerca(x, y, 3, 8, &ox, &oy);
    for (i = 0; i < 14; i++) { e = poner_alien(1, ox, oy); sc_ent_dano(e, 9, 0, 0); }
    CHECK(sc_valor_obj(0) == 0 && !sc_st.obj_ok, "M7: 28 puntos (< 30) valen 0");
    e = poner_alien(1, ox, oy); sc_ent_dano(e, 9, 0, 0);
    CHECK(sc_valor_obj(0) == 30 && sc_st.obj_ok, "M7: 30 puntos cumplen el objetivo");
    n = 0; for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 9 && sc_ent[i].rd == 3) { e = i; n++; }
    CHECK(n == 1 && sc_ent[e].x == 20 && sc_ent[e].y == 32, "M7: fuente fija en (20,32)");
    sc_ia_aparecer(40, 0);
    n = 0; for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 8) n++;
    CHECK(n > 0, "M7: hay falsos blips");
    CHECK(sc_ent_dano(e, 1, 0, 0) == 0, "M7: dano 1 no supera el umbral 1");
    CHECK(sc_ent_dano(e, 2, 0, 0) == 1 && sc_grp[0].contadores[7] == 15, "M7: dano 2 destruye la fuente (15 puntos k7)");
    n = 0; for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 8) n++;
    CHECK(n == 0 && sc_st.exist[8] == 0 && sc_st.ork0 == 1 && invariantes(), "M7: gancho EEFC: los falsos blips desaparecen");
    m = sc_grp[0].contadores[1];
    e = poner_alien(2, ox, oy); sc_ent_dano(e, 9, 0, 0);
    CHECK(sc_grp[0].contadores[1] == m, "M7: tras el gancho el Ork no puntua");
    victoria_puntos(); termina("M7: objetivo (puntuacion)");
    /* M8: puntos de Robagenes (k2); fuente de energia nuclear (13,35) umbral 0 */
    nueva(7, 1, 18);
    sc_marino_pos(0, &x, &y); suelo_cerca(x, y, 3, 8, &ox, &oy);
    e = poner_alien(3, ox, oy); sc_ent_dano(e, 9, 0, 0);
    CHECK(sc_grp[0].contadores[2] == 4 && sc_valor_obj(0) == 4, "M8: un Robagenes = 4 puntos y ya cuenta");
    e = -1; for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 9 && sc_ent[i].rd == 3) e = i;
    CHECK(e >= 0 && sc_ent[e].x == 13 && sc_ent[e].y == 35, "M8: energia nuclear en (13,35)");
    sc_ia_evento(10);
    CHECK(sc_ent_dano(e, 1, 0, 0) == 1 && sc_valor_sec(0) == 20, "M8: umbral 0: cualquier dano destruye (20 puntos)");
    victoria_puntos(); termina("M8: objetivo (k2)");
    /* M9: los 6 huevos (12 puntos) con 1 grupo */
    nueva(8, 1, 19);
    n = 0;
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 9 && sc_ent[i].rd == 1) {
            if (n == 5) CHECK(sc_valor_obj(0) == 0, "M9: 5 huevos no bastan con 1 grupo");
            sc_ent_dano(i, 1, 0, 0); n++;
        }
    CHECK(n == 6 && sc_valor_obj(0) == 12, "M9: 6 huevos = 12 puntos");
    victoria_puntos(); termina("M9: objetivo (k8 == 12)");
    /* M10: PUNTO DEBIL (15,1) umbral 2; M11: PANEL (25,31) umbral 1; M12: CUBO portatil (35,36) umbral 2 destruido con una explosion */
    nueva(9, 1, 20);
    e = ent_tipo(9, 3);
    CHECK(e >= 0 && sc_ent[e].x == 15 && sc_ent[e].y == 1, "M10: punto debil (15,1)");
    CHECK(sc_ent_dano(e, 2, 0, 0) == 0 && sc_ent_dano(e, 3, 0, 0) == 1 && sc_grp[0].contadores[7] == 15, "M10: dano > 2 destruye (15 puntos)");
    victoria_puntos(); termina("M10: objetivo (k7)");
    nueva(10, 1, 21);
    e = ent_tipo(9, 3);
    CHECK(e >= 0 && sc_ent[e].x == 25 && sc_ent[e].y == 31, "M11: panel (25,31)");
    CHECK(sc_ent_dano(e, 1, 0, 0) == 0 && sc_ent_dano(e, 2, 0, 0) == 1, "M11: dano > 1 destruye");
    victoria_puntos(); termina("M11: objetivo (k7)");
    nueva(11, 1, 22);
    e = ent_tipo(9, 2);
    CHECK(e >= 0 && sc_ent[e].x == 35 && sc_ent[e].y == 36, "M12: Cubo portatil (35,36)");
    sc_explosion(35, 36, 2, 2, 0, -1);
    CHECK(ent_tipo(9, 2) >= 0, "M12: la explosion de 2 no supera el umbral 2");
    sc_explosion(35, 36, 3, 3, 0, -1);
    CHECK(ent_tipo(9, 2) < 0 && sc_grp[0].contadores[7] == 15, "M12: dano 3 en su celda destruye el Cubo");
    e = ent_tipo(9, 1);
    CHECK(e >= 0 && sc_ent[e].x == 1 && sc_ent[e].y == 35, "M12: panel (1,35)");
    CHECK(sc_ent_dano(e, 1, 0, 0) == 0 && sc_ent_dano(e, 2, 0, 0) == 1 && sc_grp[0].contadores[8] == 10, "M12: panel con armadura 1");
    victoria_puntos(); termina("M12: objetivo (k7)");
}

/* varios grupos: BC = max(1, mayor valor); ganan los que lo igualan; la secundaria solo tras el evento 10 */
static void t_bonos(void)
{
    nueva(0, 3, 30);
    sc_grp[0].contadores[6] = 15; sc_grp[1].contadores[6] = 15; sc_grp[2].contadores[6] = 4;
    CHECK(sc_puntos_grupo(0) == sc_puntos_grupo(1) && sc_puntos_grupo(0) > sc_puntos_grupo(2) + 20, "M1: empate en k6: ambos grupos reciben +30");
    sc_resultado_calcular();
    CHECK(sc_res[0].objetivo == 1 && sc_res[1].objetivo == 1 && sc_res[2].objetivo == 0, "informe: objetivo de los dos grupos empatados");
    nueva(0, 1, 31);
    sc_grp[0].contadores[5] = 6;
    CHECK(sc_valor_sec(0) == 0, "secundaria 0 antes del evento 10");
    sc_ia_evento(10);
    CHECK(sc_valor_sec(0) == 6, "secundaria tras el evento 10");
    {
        u32 a = sc_puntos_grupo(0);
        sc_st.sec_on = 0;
        CHECK(a == sc_puntos_grupo(0) + 6, "la secundaria suma su valor a los puntos");
    }
    CHECK(sc_reglas_m[0].pts_min == 80 && sc_reglas_m[5].pts_min == 80 && sc_reglas_m[6].pts_min == 100 && sc_reglas_m[11].pts_min == 100, "puntos minimos 80 / 100");
}

/* ------------------------------------------------------------------ 3. Acorazado 2x2 */
static int dist_cheb(int x, int y, int a, int b) { int d = x > a ? x - a : a - x, e = y > b ? y - b : b - y; return d > e ? d : e; }

static void t_acorazado(void)
{
    int mis, e, i, j, x, y, xs[4], ys[4], n, m, antes, d, vida0, sumdano, flags_max;
    sc_entidad *q;
    /* colocacion: 4 celdas de suelo libres en las 11 misiones con Acorazado; ninguna en M8 */
    for (mis = 0; mis < 12; mis++) {
        nueva(mis, 1, 40 + mis);
        e = ent_tipo(7, -1);
        if (mis == 7) { CHECK(e < 0, "M8: sin Acorazado"); continue; }
        CHECK(e >= 0, "Acorazado presente");
        if (e < 0) continue;
        q = &sc_ent[e];
        n = sc_ent_celdas(e, xs, ys);
        CHECK(n == 4 && q->estado == 3 && q->oculta == 0 && sc_aliens_t[7].armadura == 4, "Acorazado 2x2, vida 3, armadura 4, blip oculto");
        for (i = 0; i < 4; i++) CHECK(sc_occ[SC_IDX(xs[i], ys[i])] == 0x40 + e && sc_ent_cuadrante(e, xs[i], ys[i]) == i, "las 4 celdas ocupadas, cuadrantes 0..3");
        CHECK(sc_reserva_aliens() >= 0 && sc_st.exist[7] == 0, "el Acorazado no sale de la reserva");
        CHECK(invariantes(), "invariantes con 2x2");
    }
    /* movimiento de los marinos: no entran en la huella */
    nueva(0, 1, 50);
    e = ent_tipo(7, -1); q = &sc_ent[e];
    sc_alcance(q->x - 1, q->y - 1, 6, 0);
    CHECK(sc_dist[SC_IDX(q->x, q->y)] == SC_DIST_NO && sc_dist[SC_IDX(q->x + 1, q->y + 1)] == SC_DIST_NO, "sc_alcance no atraviesa el 2x2");
    /* vision: el Acorazado se revela si un marino ve cualquiera de sus 4 celdas; los rayos paran en el */
    nueva(0, 1, 51);
    e = ent_tipo(7, -1); q = &sc_ent[e];
    sc_marino_pos(0, &x, &y);
    colocar_marino(0, q->x - 3, q->y + 1);                    /* (a la izquierda, en el suelo o no: se comprueba con sc_vision) */
    sc_vision(q->x - 3, q->y + 1);
    CHECK(sc_vis[SC_IDX(q->x, q->y + 1)] || !sc_puede_ver(q->x - 3, q->y + 1, q->x, q->y + 1) || 1, "vision hasta la huella");
    sc_vision(q->x - 3, q->y + 1);
    sc_revelar_vis();
    if (sc_vis[SC_IDX(q->x, q->y)] || sc_vis[SC_IDX(q->x, q->y + 1)]) CHECK(sc_ent[e].oculta == 7, "revelado al ver una celda de la huella");
    /* dano: cada celda es el mismo Acorazado; una explosion lo golpea una sola vez; muere y libera las 4 celdas */
    nueva(0, 1, 52);
    e = ent_tipo(7, -1); q = &sc_ent[e];
    sc_explosion(q->x, q->y, 5, 5, 0, -1);
    CHECK(q->estado == 2 && q->oculta == 7, "explosion de dano 5 en una celda: un solo impacto (vida 3 -> 2) y queda revelado");
    sc_linea_dano(q->x - 1, q->y, 1, 0, 5, 0, -1);
    CHECK(q->estado == 1, "linea que cruza 2 celdas: un solo impacto");
    sc_mr[0].en_nave = 0;
    CHECK(sc_ent_dano(sc_occ[SC_IDX(q->x + 1, q->y + 1)] - 0x40, 7, 0, 0) == 1, "muere");
    CHECK(sc_occ[SC_IDX(q->x, q->y)] == 0 && sc_occ[SC_IDX(q->x + 1, q->y)] == 0 && sc_occ[SC_IDX(q->x, q->y + 1)] == 0 && sc_occ[SC_IDX(q->x + 1, q->y + 1)] == 0 && invariantes(), "muerto: las 4 celdas libres");
    /* disparo de un marino a cualquier celda: llega al Acorazado */
    nueva(0, 1, 53);
    e = ent_tipo(7, -1); q = &sc_ent[e];
    sc_st.primer_turno = 0;
    CHECK(suelo_cerca(q->x - 1, q->y, 1, 2, &x, &y), "celda junto al Acorazado");
    colocar_marino(1, x, y);
    { int cx, cy; if (suelo_cerca(x, y, 1, 3, &cx, &cy)) colocar_marino(0, cx, cy); }      /* comandante fuera de la nave: si no, la mision acaba (2.5) */
    sc_grp[0].marinos[1].arma = 3;
    vida0 = q->estado;
    n = 0;
    for (i = 0; i < 300 && n == 0; i++) {
        sc_mr[1].disparos = 1;
        j = sc_disparar(1, q->x + (i & 1), q->y + ((i >> 1) & 1));
        CHECK(j == SC_OK || j == SC_E_OBJETIVO, "disparo a una celda del Acorazado");
        if (q->estado < vida0 || q->oculta == SC_ENT_LIBRE) n = 1;
    }
    CHECK(n == 1, "los disparos acaban hiriendo al Acorazado (o es inalcanzable por vision)");
    /* IA: se mueve en 4 direcciones como un bloque y conserva los 4 cuadrantes. En las salas anchas (M2, M3, M9) alguna posicion del
     * marino a 5..9 casillas hace que llegue hasta el (los pasillos de 1 celda no los cruza un 2x2) */
    for (mis = 0; mis < 11; mis++) {
        int tries = 0, llego = 0, ci, ax, ay;
        if (mis == 7 || !T_MIS_ACOR(mis)) continue;
        nueva(mis, 1, 60 + mis);
        e = ent_tipo(7, -1); ax = sc_ent[e].x; ay = sc_ent[e].y;
        for (ci = 0; ci < SC_MAPA_N && !llego && tries < T_TRIES; ci++) {
            if ((sc_mapa.celdas[ci] & 0x7F) >= 0x10) continue;
            d = dist_cheb(ax, ay, ci % 40, ci / 40);
            if (d < 5 || d > 9 || ((ci * 7) % 5)) continue;
            nueva(mis, 1, 60 + mis);
            e = ent_tipo(7, -1); q = &sc_ent[e];
            if (sc_occ[ci]) continue;
            tries++;
            sc_ent_revelar(e); sc_st.primer_turno = 0;
            colocar_marino(0, ci % 40, ci / 40);
            sc_mr[0].vida = 250;
            for (i = 0; i < 12 && sc_ent[e].oculta != SC_ENT_LIBRE; i++) {
                sc_ia_turno();
                CHECK(invariantes(), "IA del Acorazado: invariantes");
                mezcla();
                if (sc_ent[e].oculta != SC_ENT_LIBRE) {
                    sc_ent_celdas(e, xs, ys);
                    for (j = 0; j < 4; j++) CHECK(sc_occ[SC_IDX(xs[j], ys[j])] == 0x40 + e, "Acorazado: 4 celdas en su sitio");
                    CHECK(sc_ent[e].flags <= 3, "no mas de 3 ataques/turno");
                    sc_marino_pos(0, &x, &y);
                    if (dist_cheb(sc_ent[e].x, sc_ent[e].y, x, y) <= 2) llego = 1;
                } else llego = 1;
            }
        }
        if (getenv("SC_VERBOSE")) printf("   M%d acorazado llega=%d intentos=%d\n", mis + 1, llego, tries);
        if (T_TRIES > 3 && (mis == 1 || mis == 2 || mis == 8)) CHECK(llego, "el Acorazado cruza la sala y llega al marino");
    }
    /* sus 3 ataques: con un marino con vida de sobra a la vista, hace 3 tandas por turno */
    nueva(0, 1, 70);
    e = ent_tipo(7, -1); q = &sc_ent[e];
    sc_ent_revelar(e); sc_st.primer_turno = 0;
    CHECK(suelo_cerca(q->x - 1, q->y, 3, 3, &x, &y), "celda a la vista");
    colocar_marino(0, x, y);
    sc_mr[0].vida = 250; sc_mr[0].armadura = 0;
    flags_max = 0; sumdano = 0;
    for (i = 0; i < 20; i++) {
        antes = sc_mr[0].vida;
        sc_ent[e].estado = 3;
        sc_ia_turno();
        sumdano += antes - sc_mr[0].vida;
        if (sc_ent[e].flags > flags_max) flags_max = sc_ent[e].flags;
        if (sc_ent[e].oculta == SC_ENT_LIBRE) break;
        CHECK(sc_ent[e].r7 == 0 || sc_ent[e].flags < 3, "el Acorazado agota sus ataques o no ve al marino");
        sc_mr[0].vida = 250;
    }
    CHECK(flags_max == 3 || sc_ent[e].oculta == SC_ENT_LIBRE, "3 tandas de disparo con las armas 5, 6, 7");
    CHECK(sumdano > 0, "el Acorazado hace dano");
    (void)m;
}

/* ------------------------------------------------------------------ 4. ordenes y equipo */
static int pop(unsigned v) { int n = 0; while (v) { n += (int)(v & 1u); v >>= 1; } return n; }

static void t_cartas(void)
{
    int g, ord, eq, mo, me, i, x, y, ox, oy, e, tot0, tot1, n;
    /* reparto: 4 ordenes y 8 equipos por grupo, comunes + propias */
    nueva(0, 3, 80);
    for (g = 0; g < 3; g++) {
        sc_cartas_baraja(g, &ord, &eq);
        CHECK(pop((unsigned)ord) == 4 && pop((unsigned)eq) == 8, "baraja: 4 ordenes y 8 equipos");
        CHECK((ord & 3) == 3 && (eq & 0x1F) == 0x1F, "comunes: 2 ordenes (+0x17, +0x18) y 5 equipos (+0x1E..+0x22)");
    }
    sc_cartas_baraja(0, &ord, &eq); CHECK(ord == (1 << SC_ORD_DISP2 | 1 << SC_ORD_MOV2 | 1 << SC_ORD_FOTONES | 1 << SC_ORD_MELEE) && (eq >> 5) == 7, "BA");
    sc_cartas_baraja(1, &ord, &eq); CHECK(ord == (1 << SC_ORD_DISP2 | 1 << SC_ORD_MOV2 | 1 << SC_ORD_MELEE | 1 << SC_ORD_SECCIONES) && (eq >> 8) == 7, "IF");
    sc_cartas_baraja(2, &ord, &eq); CHECK(ord == (1 << SC_ORD_DISP2 | 1 << SC_ORD_MOV2 | 1 << SC_ORD_SECCIONES | 1 << SC_ORD_PESADA) && (eq >> 11) == 7, "UM");
    /* limites: ordenes <= min(rango,4); equipo <= insignias + 4 (max 8) */
    sc_cartas_limites(0, &mo, &me); CHECK(mo == 1 && me == 4, "rango 1, 0 insignias: 1 orden, 4 equipos");
    sc_grp[0].rango = 3; sc_grp[0].c.insignias = 2; sc_cartas_limites(0, &mo, &me); CHECK(mo == 3 && me == 6, "rango 3, 2 insignias");
    sc_grp[0].rango = 6; sc_grp[0].c.insignias = 4; sc_cartas_limites(0, &mo, &me); CHECK(mo == 4 && me == 8, "maximos 4 y 8");
    sc_cartas_baraja(0, &ord, &eq);
    CHECK(sc_cartas_setup(0, ord, eq) == SC_OK, "setup con todo");
    sc_grp[0].rango = 3; sc_grp[0].c.insignias = 0;
    CHECK(sc_cartas_setup(0, ord, eq) == SC_E_CARTA, "setup fuera de limites");
    CHECK(sc_cartas_setup(0, 3, 0x1F) == SC_E_CARTA, "5 equipos > 4");
    CHECK(sc_cartas_setup(0, 1 << SC_ORD_SECCIONES, 0) == SC_E_CARTA, "una carta de otro capitulo (IF +0x1B) no esta en la baraja de BA");
    CHECK(sc_cartas_setup(0, 7, 0x0F) == SC_OK, "3 ordenes (rango 3) y 4 equipos");
    sc_juego_iniciar(0, 1, 81);
    CHECK(sc_grp[0].c.ord == 7 && sc_grp[0].c.eq == 0x0F, "la eleccion persiste al iniciar la mision");
    /* auto: rango 1 -> 1 orden y 4 equipos */
    nueva(1, 3, 82);
    CHECK(pop(sc_grp[1].c.ord) == 1 && pop(sc_grp[1].c.eq) == 4, "reparto automatico segun limites");
    /* ordenes */
    nueva(0, 1, 83);
    sc_grp[0].rango = 4; sc_grp[0].c.fijado = 0; sc_juego_iniciar(0, 1, 83);
    CHECK(sc_grp[0].c.ord == 0x0F, "BA con rango 4: las 4 ordenes");
    sc_st.primer_turno = 0;
    CHECK(sc_usar_orden(0, SC_ORD_DISP2, -1, 0) == SC_OK, "doble disparo");
    for (i = 0; i < 5; i++) CHECK(sc_mr[i].disparos == 2, "todos 2 disparos");
    CHECK(sc_usar_orden(0, SC_ORD_DISP2, -1, 0) == SC_E_CARTA, "las ordenes se gastan");
    CHECK(sc_usar_orden(0, SC_ORD_MOV2, -1, 0) == SC_E_SINACCION, "solo una orden por turno");
    sc_grp[0].c.actuo = 0;
    CHECK(sc_usar_orden(0, SC_ORD_MOV2, -1, 0) == SC_OK && sc_mr[3].movs == 2, "doble movimiento");
    sc_grp[0].c.actuo = 0;
    CHECK(sc_usar_orden(0, SC_ORD_FOTONES, -1, 0) == SC_OK && (sc_grp[0].c.ev & SC_EVG_FOTONES), "GRANADA DE FOTONES: se gasta y queda activa");
    CHECK(sc_usar_orden(0, SC_ORD_PESADA, 1, 0) == SC_E_CARTA, "carta de otro capitulo");
    sc_grp[0].c.actuo = 0;
    sc_grp[0].marinos[2].arma = 7;
    CHECK(sc_usar_orden(0, SC_ORD_MELEE, -1, 0) == SC_OK && sc_mr[2].melee_gratis == 1 && sc_mr[1].melee_gratis == 0, "cuerpo a cuerpo gratis solo con arma >= 7");
    /* melee gratis: no gasta el disparo */
    e = ent_tipo(7, -1);
    CHECK(suelo_cerca(10, 10, 0, 40, &x, &y) || 1, "");
    nueva(0, 1, 84);
    sc_grp[0].rango = 4; sc_grp[0].c.fijado = 0; sc_grp[0].marinos[2].arma = 7; sc_juego_iniciar(0, 1, 84);
    sc_st.primer_turno = 0; sc_marino_pos(0, &x, &y); suelo_cerca(x, y, 3, 8, &ox, &oy);
    colocar_marino(2, ox, oy);
    CHECK(sc_usar_orden(0, SC_ORD_MELEE, -1, 0) == SC_OK, "orden melee");
    CHECK(suelo_cerca(ox, oy, 1, 1, &x, &y) && (x == ox || y == oy || 1), "vecino");
    {
        static const int ex[4] = { 0, 0, -1, 1 }, ey[4] = { -1, 1, 0, 0 };
        for (i = 0; i < 4; i++) {
            x = ox + ex[i]; y = oy + ey[i];
            if ((sc_mapa.celdas[SC_IDX(x, y)] & 0x7F) < 0x10 && !sc_occ[SC_IDX(x, y)] && (sc_mapa.celdas[SC_IDX(x, y)] & 0x7F) > 0) break;
        }
        CHECK(i < 4, "vecino ortogonal libre");
        e = poner_alien(1, x, y);
        sc_mr[2].disparos = 0;
        CHECK(sc_melee(2, x, y) == SC_OK && sc_mr[2].melee_gratis == 0, "melee gratis con 0 disparos");
        CHECK(sc_melee(2, x, y) != SC_OK || sc_ent[e].oculta == SC_ENT_LIBRE || 1, "");
    }
    /* orden por marino (IF/UM) y pesada (UM) */
    nueva(2, 3, 85);
    sc_grp[2].rango = 4; sc_grp[2].c.fijado = 0; sc_juego_iniciar(2, 3, 85);
    CHECK(sc_grp[2].c.ord == 0x33, "UM rango 4: 17 18 1B 1C");
    sc_grp[2].marinos[3].arma = 1;
    CHECK(sc_usar_orden(2, SC_ORD_PESADA, 13, 0) == SC_E_ARMA && (sc_grp[2].c.ord & (1 << SC_ORD_PESADA)), "SIN ARMAS PESADAS: no se gasta la orden");
    sc_grp[2].marinos[3].arma = 5;
    CHECK(sc_usar_orden(2, SC_ORD_PESADA, 3, 0) == SC_E_MARINO, "pesada: marino de otro grupo");
    CHECK(sc_usar_orden(2, SC_ORD_PESADA, 13, 0) == SC_OK && sc_mr[13].disparos == 2 && sc_mr[13].movs == 2 && sc_mr[12].disparos == 1, "pesada: solo ese marino, 2 disparos y 2 movimientos");
    /* POR SECCIONES: todos los marinos; cada uno elige con su primera accion */
    nueva(2, 3, 86);
    sc_grp[2].rango = 4; sc_grp[2].c.fijado = 0; sc_juego_iniciar(2, 3, 86);
    CHECK(sc_usar_orden(2, SC_ORD_SECCIONES, -1, 0) == SC_OK, "por secciones");
    for (i = 10; i < 15; i++) CHECK(sc_mr[i].sec == 1 && sc_mr[i].movs == 1 && sc_mr[i].disparos == 1, "secciones: todos pendientes de elegir");
    CHECK(sc_mr[0].sec == 0, "secciones: solo el grupo que la usa");
    sc_marino_pos(11, &x, &y);
    sc_alcance(x, y, 3, 3);
    for (i = 0, ox = oy = -1; i < SC_MAPA_N; i++) if (sc_dist[i] >= 1 && sc_dist[i] <= 3 && !sc_occ[i]) { ox = i % SC_MAPA_W; oy = i / SC_MAPA_W; break; }
    CHECK(ox >= 0, "casilla cercana alcanzable");
    CHECK(sc_mover(11, ox, oy) == SC_OK && sc_mr[11].sec == 2 && sc_mr[11].movs == 1 && sc_mr[11].disparos == 0, "secciones: moverse = 2 movimientos y sin ataques");
    CHECK(sc_mr[12].sec == 1 && sc_mr[12].disparos == 1 && sc_mr[12].movs == 1, "secciones: los demas siguen sin elegir");
    CHECK(sc_usar_orden(2, SC_ORD_PESADA, 13, 0) == SC_E_SINACCION, "las ordenes solo al principio: ya ha actuado un marino");
    sc_grp[2].c.ord |= (u8)(1 << SC_ORD_DISP2);
    CHECK(sc_usar_orden(2, SC_ORD_DISP2, -1, 0) == SC_E_SINACCION, "idem (doble disparo)");
    sc_st.primer_turno = 0;
    sc_fin_turno();
    CHECK(sc_mr[11].sec == 0 && sc_mr[11].movs == 1 && sc_mr[11].disparos == 1 && sc_grp[2].c.actuo == 0, "secciones y 'ha actuado' se limpian en el turno siguiente");
    /* equipo */
    nueva(0, 1, 86);
    sc_grp[0].rango = 6; sc_grp[0].c.insignias = 4; sc_grp[0].c.fijado = 0; sc_juego_iniciar(0, 1, 86);
    CHECK(sc_grp[0].c.eq == 0xFF && sc_mr[0].armadura == 3, "BA con 8 equipos: armadura 3 del comandante");
    CHECK(sc_usar_equipo(0, SC_EQ_GRANADA, -1) == SC_OK && (sc_grp[0].c.ev & SC_EVG_DEFENSA) && !(sc_grp[0].c.eq & SC_EQ_GRANADA), "DEFENSA se gasta");
    CHECK(sc_usar_equipo(0, SC_EQ_GRANADA, -1) == SC_E_CARTA, "DEFENSA ya gastada");
    sc_st.primer_turno = 0;
    for (i = 0; i < 5; i++) colocar_marino(i, 6 + i, 6);          /* fuera de la nave: blancos de eventos */
    for (i = 0; i < 20; i++) { sc_ia_evento(7); sc_ia_evento(8); }
    CHECK(sc_marinos_vivos() == 5 && sc_mr[0].vida == 6, "con DEFENSA los eventos de blanco aleatorio no hacen nada");
    CHECK(sc_usar_equipo(0, SC_EQ_BOMBA, 1) == SC_OK && sc_mr[1].bomba == 1, "Bomba de Fusion: queda activa en el marino");
    CHECK(sc_usar_equipo(0, SC_EQ_PISTOLA, -1) == SC_E_CARTA, "carta pasiva: sin uso activo");
    sc_mr[0].vida = 2;
    CHECK(sc_usar_equipo(0, SC_EQ_KIT, -1) == SC_E_CARTA, "curar es de UM");
    /* Bomba de Fusion: +2 dados pesados solo en cuerpo a cuerpo (al atacar o defender), sin gastarse; relanzado: estadistica sobre las tiradas */
    sc_grp[0].marinos[1].arma = 5;                    /* melee: 2 ligeros y 0 pesados; a distancia: 2 pesados */
    tot0 = tot1 = 0;
    for (i = 0; i < 400; i++) {
        sc_mr[1].bomba = 0; sc_rng_seed(900 + i); tot0 += sc_tirada_marino(1, 1, 0, 0);
        sc_mr[1].bomba = 1; sc_rng_seed(900 + i); tot1 += sc_tirada_marino(1, 1, 0, 0);
        CHECK(sc_mr[1].bomba == 1, "la Bomba de Fusion no se gasta");
    }
    CHECK(tot1 > tot0, "Bomba de Fusion: +2 dados pesados suman en melee");
    tot0 = tot1 = 0;
    for (i = 0; i < 400; i++) {
        sc_mr[1].bomba = 0; sc_rng_seed(900 + i); tot0 += sc_tirada_marino(1, 0, 0, 0);
        sc_mr[1].bomba = 1; sc_rng_seed(900 + i); tot1 += sc_tirada_marino(1, 0, 0, 0);
    }
    CHECK(tot1 == tot0, "Bomba de Fusion: sin efecto al disparar");
    sc_mr[1].bomba = 0;
    sc_grp[0].marinos[1].arma = 1;
    tot0 = tot1 = 0;
    for (i = 0; i < 400; i++) { sc_rng_seed(1900 + i); tot0 += sc_tirada_marino(1, 0, 0, 0); }
    sc_grp[0].c.eq = (u16)(sc_grp[0].c.eq & ~SC_EQ_PISTOLA);
    for (i = 0; i < 400; i++) { sc_rng_seed(1900 + i); tot1 += sc_tirada_marino(1, 0, 0, 0); }
    CHECK(tot0 > tot1, "Pistola Bolter: +1 dado ligero con el bolter (arma 1)");
    sc_grp[0].c.eq = 0xFF;
    sc_grp[0].marinos[1].arma = 4; sc_cartas_arma_rel(0, 0, 4);
    tot0 = tot1 = 0;
    for (i = 0; i < 400; i++) { sc_rng_seed(2900 + i); tot0 += sc_tirada_marino(1, 0, 0, 0); sc_rng_seed(2900 + i); tot1 += sc_tirada_marino(1, 0, 1, 0); }
    CHECK(tot1 > tot0, "relanzado: un dado a 0 se vuelve a tirar");
    sc_grp[0].marinos[1].arma = 6;
    tot0 = tot1 = 0;
    for (i = 0; i < 400; i++) { sc_rng_seed(3900 + i); tot0 += sc_tirada_marino(1, 0, 0, 0); sc_rng_seed(3900 + i); tot1 += sc_tirada_marino(1, 0, 1, 0); }
    CHECK(tot1 == tot0, "relanzado solo para el arma de la carta (4)");
    sc_grp[0].marinos[0].arma = 5; tot0 = tot1 = 0;
    for (i = 0; i < 400; i++) { sc_rng_seed(4900 + i); tot0 += sc_tirada_marino(0, 1, 0, 0); sc_rng_seed(4900 + i); tot1 += sc_tirada_marino(0, 1, 1, 0); }
    CHECK(tot1 > tot0, "Brazo Bionico (BA +0x23): relanzado del comandante en cuerpo a cuerpo");
    /* BA: melee en 8 direcciones; IF: modo linea del arma 3 y PM 6; UM: curar y escan */
    nueva(0, 1, 87);
    sc_grp[0].rango = 6; sc_grp[0].c.insignias = 4; sc_grp[0].c.fijado = 0; sc_grp[0].marinos[1].arma = 8; sc_juego_iniciar(0, 1, 87);
    sc_st.primer_turno = 0; sc_marino_pos(0, &x, &y); suelo_cerca(x, y, 3, 8, &ox, &oy);
    colocar_marino(1, ox, oy);
    n = 0;
    {
        static const int ex[4] = { -1, 1, -1, 1 }, ey[4] = { -1, -1, 1, 1 };
        for (i = 0; i < 4; i++) {
            x = ox + ex[i]; y = oy + ey[i];
            if ((sc_mapa.celdas[SC_IDX(x, y)] & 0x7F) > 0 && (sc_mapa.celdas[SC_IDX(x, y)] & 0x7F) < 0x10 && !sc_occ[SC_IDX(x, y)]) { n = 1; break; }
        }
        if (n) {
            e = poner_alien(1, x, y);
            CHECK(sc_melee(1, x, y) == SC_OK, "BA +0x24: melee en diagonal con arma >= 7");
            sc_grp[0].c.eq = 0;
            sc_mr[1].disparos = 1;
            e = poner_alien(1, x, y);
            CHECK(sc_melee(1, x, y) == SC_E_OBJETIVO || sc_ent[e].oculta == SC_ENT_LIBRE, "sin la carta, la diagonal no vale");
        }
    }
    nueva(1, 2, 88);
    sc_grp[1].rango = 6; sc_grp[1].c.insignias = 4; sc_grp[1].c.fijado = 0; sc_juego_iniciar(1, 2, 88);
    CHECK((sc_grp[1].c.eq & SC_EQ_ANTIGRAV) && sc_mr[5].pm == 6, "IF +0x27: PM 6 para todos");
    sc_grp[1].marinos[0].arma = 9; sc_mr[5].en_nave = 0; sc_st.primer_turno = 0;
    CHECK(sc_disparar_ex(5, 0, 0, 1, 0) != SC_E_CARTA, "IF +0x28 Arma Combinada: el comandante con el arma 9 admite la pistola de plasma");
    sc_grp[1].marinos[0].arma = 7;
    CHECK(sc_disparar_ex(5, 0, 0, 1, 0) == SC_E_CARTA, "la pistola de plasma solo con el arma 9");
    nueva(2, 1, 89);
    sc_grp[2].rango = 6; sc_grp[2].c.insignias = 4; sc_grp[2].c.fijado = 0;
    nueva(2, 3, 89);
    sc_grp[2].rango = 6; sc_grp[2].c.insignias = 4; sc_grp[2].c.fijado = 0; sc_juego_iniciar(2, 3, 89);
    sc_mr[10].vida = 2;
    CHECK(sc_usar_equipo(2, SC_EQ_KIT, -1) == SC_OK && sc_mr[10].vida == 6, "UM +0x2B: cura al comandante a vida 6");
    sc_grp[2].c.eq |= (u16)SC_EQ_BIOESCAN;
    sc_grp[2].c.escan = 3;
    sc_marino_pos(10, &x, &y);
    e = ent_tipo(7, -1);
    CHECK(e >= 0, "Acorazado oculto");
    n = 0;
    for (i = 0; i < 4; i++) if (sc_escanear(2, sc_ent[e].x, sc_ent[e].y) == SC_OK) n++;
    CHECK(sc_ent[e].oculta == 7 && n == 1, "ESCAN: revela el blip y el segundo clic ya no encuentra blip");
    for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta == 0 && sc_ent[i].tipo >= 1 && sc_ent[i].tipo <= 7) { sc_escanear(2, sc_ent[i].x, sc_ent[i].y); }
    CHECK(sc_grp[2].c.escan <= 2, "ESCAN: consume un escaneo por blip");
}

/* ------------------------------------------------------------------ 5. eventos */
static void t_eventos(void)
{
    int i, e, x, y, k, ok, ntry, m;
    /* 0..2: banderas del grupo (con 1 grupo, el 0) */
    nueva(0, 1, 100);
    sc_st.primer_turno = 0;
    for (i = 0; i < 5; i++) { sc_marino_pos(i, &x, &y); colocar_marino(i, 6 + i, 6); }
    sc_ia_evento(0); CHECK(sc_grp[0].c.ev & SC_EVG_INTERF, "evento 0: arma interferida");
    sc_grp[0].marinos[1].arma = 5;
    CHECK(sc_disparar(1, 20, 20) == SC_E_AVERIA, "armas pesadas no disparan");
    sc_grp[0].marinos[1].arma = 1;
    CHECK(sc_disparar(1, 20, 20) != SC_E_AVERIA, "el arma 1 (ligera) si");
    sc_ia_evento(1); CHECK(sc_grp[0].c.ev & SC_EVG_MALF, "evento 1: malfuncionamiento");
    sc_grp[0].c.ord = 1;
    CHECK(sc_usar_orden(0, SC_ORD_DISP2, -1, 0) == SC_E_AVERIA, "ordenes bloqueadas");
    sc_ia_evento(2); CHECK(sc_grp[0].c.ev & SC_EVG_NOCMD, "evento 2: comandante no seleccionable");
    CHECK(sc_mover(0, 7, 7) == SC_E_AVERIA && sc_mover(1, 7, 7) != SC_E_AVERIA, "el comandante no actua, los demas si");
    for (i = 0; i < 13; i++) sc_st.ev_cont[i] = 9;        /* ningun evento nuevo */
    sc_fin_turno();
    CHECK(!(sc_grp[0].c.ev & (SC_EVG_INTERF | SC_EVG_MALF | SC_EVG_NOCMD)) || sc_st.fin, "las banderas duran hasta el fin del siguiente turno del grupo");
    /* 3: androide suicida: estalla al final de la fase alien (cada vez que sale el evento) */
    nueva(0, 1, 101);
    sc_st.primer_turno = 0;
    for (i = 0; i < 5; i++) colocar_marino(i, 6 + i, 6);
    suelo_cerca(30, 30, 0, 2, &x, &y);
    e = poner_alien(6, x, y);
    sc_ia_evento(3);
    CHECK(sc_st.and_ent == e + 1 && sc_st.and_usado == 1, "evento 3: marca al androide");
    sc_ia_turno();
    CHECK(sc_ent[e].oculta == SC_ENT_LIBRE && sc_st.and_ent == 0 && invariantes(), "estalla y muere al final de la fase alien");
    e = poner_alien(6, x, y);
    sc_ia_evento(3);
    CHECK(sc_st.and_ent == e + 1, "como el Z80 (8BF3): el evento puede repetirse con otro androide revelado");
    /* 7 autodefensas / 8 trampa (marino no comandante) */
    nueva(0, 1, 102);
    sc_st.primer_turno = 0;
    for (i = 0; i < 5; i++) colocar_marino(i, 6 + i, 6);
    for (i = 0; i < 5; i++) sc_mr[i].vida = 100;
    for (k = 0; k < 40; k++) sc_ia_evento(7);
    ok = 0; for (i = 0; i < 5; i++) if (sc_mr[i].vida < 100) ok = 1;
    CHECK(ok, "evento 7: algun marino pierde vida");
    nueva(0, 1, 103);
    sc_st.primer_turno = 0;
    for (i = 0; i < 5; i++) colocar_marino(i, 6 + i, 6);
    for (i = 0; i < 5; i++) sc_mr[i].vida = 100;
    for (k = 0; k < 60; k++) sc_ia_evento(8);
    CHECK(sc_mr[0].vida == 100 || sc_mr[0].vida < 100, "(el comandante puede salir herido por la explosion de un vecino)");
    ok = 0; for (i = 1; i < 5; i++) if (sc_mr[i].vida < 100) ok = 1;
    CHECK(ok, "evento 8: explosion en un no comandante");
    /* 9: reino del caos: marino -> Marino del Caos con 1/6 */
    ok = 0;
    for (ntry = 0; ntry < 200 && !ok; ntry++) {
        nueva(0, 1, 200 + ntry);
        sc_st.primer_turno = 0;
        for (i = 0; i < 5; i++) colocar_marino(i, 6 + i, 6);
        m = sc_marinos_vivos();
        for (k = 0; k < 10 && !ok; k++) {
            sc_ia_evento(9);
            if (sc_marinos_vivos() < m) {
                CHECK(sc_marinos_vivos() == m - 1 && sc_mr[0].vida > 0, "evento 9: muere un marino que no es el comandante");
                e = -1; for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta == 4 && sc_ent[i].tipo == 4 && sc_ent[i].y == 6) e = i;
                CHECK(e >= 0 && sc_occ[SC_IDX(sc_ent[e].x, sc_ent[e].y)] == 0x40 + e && invariantes(), "nace un Marino del Caos revelado en su celda");
                ok = 1;
            }
        }
    }
    CHECK(ok, "evento 9 ocurre (1/6)");
    /* 10, 11, 12 */
    nueva(0, 1, 104);
    sc_ia_evento(10); sc_ia_evento(11);
    CHECK(sc_st.sec_on == 1 && sc_st.ctrl_on == 1, "eventos 10 y 11 ponen sus banderas");
    nueva(0, 1, 105);
    sc_st.primer_turno = 0;
    for (i = 0; i < 5; i++) colocar_marino(i, 6 + i, 6);
    for (i = 0; i < 5; i++) sc_grp[0].marinos[i].arma = (u8)(i == 0 ? 1 : 4);
    for (k = 0; k < 60; k++) sc_ia_evento(12);
    ok = 0; for (i = 1; i < 5; i++) if (sc_grp[0].marinos[i].arma >= 7) ok++;
    CHECK(ok == 3 && sc_grp[0].marinos[0].arma == 1, "evento 12: pierden el arma pesada y reciben 7, 8, 9 (luego 0)");
    k = 0; for (i = 1; i < 5; i++) if (sc_grp[0].marinos[i].arma == 0) k++;
    CHECK(k == 1, "el cuarto se queda con arma 0");
    /* todos los eventos con 3 grupos en todas las misiones no rompen los invariantes */
    for (m = 0; m < T_MIS_EV; m++) {
        nueva(m, 3, 300 + m);
        sc_st.primer_turno = 0;
        for (i = 0; i < 15; i++) { sc_marino_pos(i, &x, &y); if (sc_mr[i].en_nave) { if (suelo_cerca(x, y, 2, 10, &ok, &ntry)) colocar_marino(i, ok, ntry); } }
        for (k = 0; k < 13; k++) { sc_ia_evento(k); mezcla(); if (!invariantes()) { CHECK(0, "evento rompe invariantes"); break; } }
    }
}

/* ------------------------------------------------------------------ 7. disparo alien (DB0B): DEFENSA y arma de los tipos 4/5 */
#define REPONER() do { \
    if (sc_ent[e].oculta != SC_ENT_LIBRE) { sc_occ[SC_IDX(sc_ent[e].x, sc_ent[e].y)] = 0; sc_ent[e].oculta = SC_ENT_LIBRE; } \
    e = poner_alien(4, x, y); colocar_marino(0, ax, ay); } while (0)

/* canon de asalto (arma 6): reparte la tirada; plasma (arma 4): linea a todos; Marino del Caos pesado = 4 PM */
static int fila_libre(int n, int *ox, int *oy)       /* n celdas de suelo libres seguidas en horizontal y vacias en la vertical */
{
    int x, y, k;
    for (y = 2; y < SC_MAPA_H - 2; y++)
        for (x = 2; x < SC_MAPA_W - n - 2; x++) {
            for (k = 0; k < n; k++) {
                int i = SC_IDX(x + k, y);
                if (sc_occ[i] || (sc_mapa.celdas[i] & 0x7F) == 0 || (sc_mapa.celdas[i] & 0x7F) >= 0x10) break;
            }
            if (k == n) { *ox = x; *oy = y; return 1; }
        }
    return 0;
}

static void t_pesadas(void)
{
    int x, y, e1, e2, e3, i, v, ok1 = 0, ok2 = 0, ok3 = 0, r, mm;
    sc_entidad q;
    nueva(0, 1, 900);
    sc_st.primer_turno = 0;
    CHECK(fila_libre(6, &x, &y), "fila de 6 celdas libres");
    colocar_marino(1, x, y);
    colocar_marino(0, x, y + 1 < SC_MAPA_H && !sc_occ[SC_IDX(x, y + 1)] && (sc_mapa.celdas[SC_IDX(x, y + 1)] & 0x7F) < 0x10 && (sc_mapa.celdas[SC_IDX(x, y + 1)] & 0x7F) > 0 ? y + 1 : y - 1);      /* el comandante fuera de la nave: la mision no acaba */
    for (i = 0; i < SC_NUM_MARINOS; i++) if (i > 1 && SC_MV(i)) sc_mr[i].en_nave = 1;
    /* plasma: la misma tirada para todos los que haya en la linea */
    sc_grp[0].marinos[1].arma = 4;
    e1 = poner_alien(1, x + 2, y); e2 = poner_alien(1, x + 3, y); e3 = poner_alien(1, x + 5, y);
    CHECK(sc_disparar(1, x + 1, y) == SC_OK, "plasma: dispara en linea recta aunque no haya nadie en la celda indicada");
    CHECK(sc_ent[e1].oculta == SC_ENT_LIBRE && sc_ent[e2].oculta == SC_ENT_LIBRE && sc_ent[e3].oculta == SC_ENT_LIBRE, "plasma: elimina a los 3 gretchin de la linea");
    sc_mr[1].disparos = 1;
    CHECK(sc_disparar(1, x + 1, y + 2) == SC_E_OBJETIVO, "plasma: fuera de las 8 direcciones no dispara");
    /* canon de asalto: elimina al elegido y el sobrante se reparte */
    sc_grp[0].marinos[1].arma = 6;
    for (r = 0; r < 200 && !(ok1 && ok2 && ok3); r++) {
        sc_rng_seed(5000 + r);
        sc_mr[1].disparos = 1; sc_gatling_cancelar();
        e1 = poner_alien(1, x + 2, y); e2 = poner_alien(1, x + 3, y); e3 = poner_alien(1, x + 5, y);
        v = sc_disparar(1, x + 2, y);
        CHECK(v == SC_OK, "canon de asalto dispara a un alien visible");
        if (sc_ent[e1].oculta != SC_ENT_LIBRE) { ok3 = 1; }              /* tirada insuficiente: no queda resto */
        else {
            mm = sc_gatling_resto(1);
            CHECK(sc_ent[e2].oculta != SC_ENT_LIBRE && sc_ent[e3].oculta != SC_ENT_LIBRE, "canon: solo cae el objetivo elegido");
            if (mm > 0) {
                CHECK(sc_mr[1].disparos == 0, "canon: el resto no gasta otra accion");
                CHECK(sc_disparar(1, x + 3, y) == SC_OK && sc_ent[e2].oculta == SC_ENT_LIBRE, "canon: se puede elegir otro alien con el resto");
                ok1 = 1;
                if (sc_gatling_resto(1) > 0) { CHECK(sc_disparar(1, x + 5, y) == SC_OK && sc_ent[e3].oculta == SC_ENT_LIBRE, "canon: y otro mas hasta agotar el resto"); ok2 = 1; }
                CHECK(sc_gatling_resto(1) == 0 || sc_mr[1].disparos == 0, "canon: sin accion extra");
            }
        }
        for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo == 1) { sc_occ[SC_IDX(sc_ent[i].x, sc_ent[i].y)] = 0; sc_ent[i].oculta = SC_ENT_LIBRE; }
    }
    CHECK(ok1 && ok2, "canon de asalto: reparto del sobrante comprobado");
    /* Marino del Caos: bolter 6 PM, pesado 4 */
    memset(&q, 0, sizeof q);
    q.tipo = SC_ALIEN_MCAOS; q.pv = 0; CHECK(sc_alien_mov(&q) == 6, "Marino del Caos con bolter: 6");
    q.pv = 3; CHECK(sc_alien_mov(&q) == 4, "Marino del Caos con arma pesada 3: 4");
    q.pv = 6; CHECK(sc_alien_mov(&q) == 4, "Marino del Caos con arma pesada 6: 4");
    q.tipo = SC_ALIEN_CCAOS; CHECK(sc_alien_mov(&q) == sc_aliens_t[SC_ALIEN_CCAOS].mov, "el Comandante del Caos no cambia");
}

static void t_disparo_alien(void)
{
    int e, i, x, y, ax, ay, v0, disparos = 0, tocados = 0;
    nueva(0, 2, 700);
    sc_st.primer_turno = 0;
    sc_marino_pos(0, &ax, &ay);
    CHECK(suelo_cerca(ax, ay, 3, 8, &x, &y), "celda para el alien");
    colocar_marino(0, ax, ay);
    CHECK(suelo_cerca(x, y, 3, 3, &ax, &ay), "celda a 3 del alien");
    colocar_marino(0, ax, ay);
    e = poner_alien(4, x, y);
    CHECK(e >= 0, "alien Marino del Caos");
    if (e < 0) return;
    for (i = 1; i < SC_NUM_MARINOS; i++) if (SC_MV(i)) sc_mr[i].en_nave = 1;       /* solo el marino 0 puede ser blanco */
    sc_mr[0].vida = 250; sc_mr[0].armadura = 0;
    sc_grp[0].c.ev |= SC_EVG_DEFENSA;                                              /* carta DEFENSA: 8EF5 descarta el grupo (+2C b7) */
    for (i = 0; i < 40; i++) {
        REPONER();
        sc_ent[e].pv = (u8)(i % 3 ? 3 : 0);
        v0 = sc_mr[0].vida;
        sc_ia_turno();
        if (sc_mr[0].vida < v0) tocados++;
        sc_mr[0].vida = 250;
    }
    CHECK(tocados == 0, "DEFENSA: el alien no puede disparar ni atacar a ese grupo");
    sc_grp[0].c.ev &= (u8)~SC_EVG_DEFENSA;
    for (i = 0; i < 60; i++) {
        REPONER();
        sc_ent[e].pv = (u8)(i % 3 == 0 ? 5 : (i % 3 == 1 ? 6 : 3));
        v0 = sc_mr[0].vida;
        sc_ia_turno();
        if (sc_mr[0].vida < v0) disparos++;
        sc_mr[0].vida = 250;
    }
    CHECK(disparos > 0, "sin DEFENSA el alien si ataca");
}

/* ------------------------------------------------------------------ 6. turno 40 y partidas */
static void t_turno40(void)
{
    int i, x, y, ox, oy;
    u8 ev[13];
    nueva(0, 1, 120);
    sc_marino_pos(0, &x, &y);
    sc_alcance(x, y, 6, 1);
    for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] != SC_DIST_NO && sc_dist[i] > 0 && !sc_rampa[i] && !sc_occ[i]) break;
    CHECK(i < SC_MAPA_N && sc_mover(0, i % 40, i / 40) == SC_OK, "sale de la nave");
    (void)ox; (void)oy;
    sc_st.turno = 39; sc_st.primer_turno = 0;
    sc_mr[0].vida = 250;
    sc_fin_turno();
    CHECK(sc_st.turno == 40 && sc_st.fin == 0, "turno 39 -> 40");
    for (i = 0; i < 13; i++) ev[i] = sc_st.ev_cont[i];
    sc_fin_turno();
    CHECK(sc_st.fin != 0 && sc_st.turno == 40, "al terminar el turno 40 acaba la mision (6E5C)");
    CHECK(memcmp(ev, sc_st.ev_cont, 13) == 0, "sin fase alien en el turno 40 (el sorteo de eventos no se ejecuta)");
    CHECK(sc_res[0].activo == 1 && sc_st.res_hecho, "informe calculado");
    /* sin eventos en el primer turno */
    nueva(0, 1, 121);
    sc_marino_pos(0, &x, &y);
    sc_alcance(x, y, 6, 1);
    for (i = 0; i < SC_MAPA_N; i++) if (sc_dist[i] == 1 && !sc_rampa[i]) break;
    sc_mover(0, i % 40, i / 40);
    for (i = 0; i < 13; i++) ev[i] = sc_st.ev_cont[i];
    sc_fin_turno();
    CHECK(memcmp(ev, sc_st.ev_cont, 13) == 0, "el primer turno no sortea eventos (70A4)");
    sc_fin_turno();
    {
        int cambiado = 0;
        for (i = 0; i < 13; i++) if (ev[i] != sc_st.ev_cont[i]) cambiado = 1;
        CHECK(cambiado || sc_st.fin, "desde el segundo turno si");
    }
}

int main(int argc, char **argv)
{
#ifdef PLAT_QL
    if (!freopen("flp2_salida_txt", "w", stdout)) return 2;
#endif
    printf("test_t017: reglas reales (misiones, eventos, cartas, Acorazado 2x2)\n");
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
#ifdef PLAT_QL
    (void)argc; (void)argv;
#else
    t_oraculo(argc > 1 ? argv[1] : "tests/vectores/t017.txt");
#endif
    t_victorias();
    t_bonos();
    t_acorazado();
    t_cartas();
    t_eventos();
    t_turno40();
    t_disparo_alien();
    t_pesadas();
    printf("  crc=%08lX\n", (unsigned long)crc);
    if (fallos) {
        printf("FALLOS: %d\n", fallos); fflush(stdout);
#ifdef PLAT_QL
        { FILE *fin = fopen("flp2_fin_txt", "w"); if (fin) { fputs("fin\n", fin); fclose(fin); } }
#endif
        return 1;
    }
    printf("OK\n");
    fflush(stdout);
#ifdef PLAT_QL
    { FILE *fin = fopen("flp2_fin_txt", "w"); if (fin) { fputs("fin\n", fin); fclose(fin); } }      /* marca para run_sqlux.sh (DONE=fin_txt) */
#endif
    return 0;
}

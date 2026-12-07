/* test_logica.c - pruebas PC (y QL) de sc_rng, sc_dados, sc_mapa, sc_grupos. */
#include <stdio.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_rng.h"
#include "sc_dados.h"
#include "sc_mapa.h"
#include "sc_grupos.h"
#include "sc_misiones.h"

static int fallos = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FALLO: %s (linea %d)\n", msg, __LINE__); fallos++; } } while (0)

/* referencia xorshift32 independiente (valores calculados con python) */
static void t_rng(void)
{
    int i, h[256];
    u32 a, b;
    sc_rng_seed(1);
    a = sc_rng_u32();
    CHECK(a == 270369UL, "xorshift32(1) primer valor");
    b = sc_rng_u32();
    CHECK(b == 67634689UL, "xorshift32 segundo valor");
    sc_rng_seed(0);
    CHECK(sc_rng_u32() != 0, "seed 0 no bloquea");
    sc_rng_seed(12345);
    for (i = 0; i < 256; i++) h[i] = 0;
    for (i = 0; i < 25600; i++) h[sc_rng_u8()]++;
    for (i = 0; i < 256; i++) CHECK(h[i] > 40 && h[i] < 170, "u8 uniforme");
    for (i = 0; i < 256; i++) h[i] = 0;
    for (i = 0; i < 13000; i++) { u8 v = sc_rng_n(13); CHECK(v < 13, "rand(13) rango"); h[v]++; }
    for (i = 0; i < 13; i++) CHECK(h[i] > 800 && h[i] < 1200, "rand(13) uniforme");
    CHECK(sc_rng_n(0) == 0, "rand(0)");
}

static void t_dados(void)
{
    long a[3], d[4];
    /* esperado exacto de rand(6) = (r7*6)>>7: cubos de 22,21,21,22,21,21 /128
       (mismo sesgo que el original); ideal 4/6.. dentro de la ventana +-1200 */
    static const long ea[3] = { 40313L, 9844L, 9844L };
    static const long ed[4] = { 30000L, 9844L, 9844L, 10313L };
    int i, n = 60000, sa, sd, md;
    for (i = 0; i < 3; i++) a[i] = 0;
    for (i = 0; i < 4; i++) d[i] = 0;
    sc_rng_seed(2024);
    for (i = 0; i < n; i++) { u8 v = sc_dado_ligero(); CHECK(v < 3, "ligero rango"); a[v]++; }
    for (i = 0; i < n; i++) { u8 v = sc_dado_pesado(); CHECK(v < 4, "pesado rango"); d[v]++; }
    printf("  ligero  %ld %ld %ld (esperado 40000 10000 10000)\n", a[0], a[1], a[2]);
    printf("  pesado %ld %ld %ld %ld (esperado 30000 x3 10000)\n", d[0], d[1], d[2], d[3]);
    /* ventana +-1200 (>= 5 sigma) */
    for (i = 0; i < 3; i++) CHECK(a[i] > ea[i] - 1200 && a[i] < ea[i] + 1200, "ligero 4/6,1/6,1/6");
    for (i = 0; i < 4; i++) CHECK(d[i] > ed[i] - 1200 && d[i] < ed[i] + 1200, "pesado 3/6,1/6,1/6,1/6");
#ifndef PLAT_QL
    {
        double x2 = 0, e, df;
        for (i = 0; i < 3; i++) { e = ea[i]; df = a[i] - e; x2 += df * df / e; }
        printf("  chi2 ligero = %.2f\n", x2); CHECK(x2 < 16.0, "chi2 ligero");
        x2 = 0;
        for (i = 0; i < 4; i++) { e = ed[i]; df = d[i] - e; x2 += df * df / e; }
        printf("  chi2 pesado = %.2f\n", x2); CHECK(x2 < 18.0, "chi2 pesado");
    }
#endif

    CHECK(sc_dano(3, 5) == 0 && sc_dano(5, 3) == 2 && sc_dano(4, 4) == 0, "dano");
    for (i = 0; i < 2000; i++) {
        sc_tirada(8, 4, &sa, &sd, &md);
        CHECK(sa >= 0 && sa <= 16 && sd >= 0 && sd <= 12 && md <= sd && md <= 3, "tirada rangos");
    }
    sc_tirada(20, 9, &sa, &sd, 0);
    CHECK(sa <= 16 && sd <= 12, "tirada limita 8/4");
}

static u32 suma(const u8 *p, int n) { u32 s = 0; int i; for (i = 0; i < n; i++) s = (s * 31 + p[i]) & 0xFFFFFFFFUL; return s; }

static void t_mapa(void)
{
    int n, ox, oy;
    u8 *c;
    CHECK(sc_mapa_cargar(-1) == -1 && sc_mapa_cargar(12) == -1, "mision fuera de rango");
    for (n = 0; n < SC_NUM_MISIONES; n++) {
        CHECK(sc_mapa_cargar(n) == 0, "carga");
        CHECK(sc_mapa.mision == n, "mision actual");
        CHECK(suma(sc_mapa.celdas, SC_MAPA_N) == suma(sc_misiones[n].celdas, SC_MAPA_N), "copia mapa");
        CHECK(sc_misiones[n].plat[2] > 0 && sc_misiones[n].plat[3] > 0, "plataforma 0 con rectangulo");
        c = sc_celda_ptr(0, 0); CHECK(c == &sc_mapa.celdas[0], "ptr 0,0");
        c = sc_celda_ptr(39, 39); CHECK(c == &sc_mapa.celdas[1599], "ptr 39,39");
        c = sc_celda_ptr(7, 3); CHECK(c == &sc_mapa.celdas[3 * 40 + 7], "ptr 7,3");
        CHECK(sc_celda_ptr(-1, 0) == 0 && sc_celda_ptr(40, 0) == 0 && sc_celda_ptr(0, 40) == 0 && sc_celda_ptr(0, -1) == 0, "ptr fuera");
        /* hay casillas de aterrizaje de los 3 grupos (informativo) */
    }
    /* M1: referencias conocidas (mision_01.json: fila 0 celda 6 = 0x16? ver json) */
    sc_mapa_cargar(0);
    CHECK(*sc_celda_ptr(0, 0) == 0x20, "M1 (0,0)=0x20");
    CHECK(*sc_celda_ptr(6, 0) == 0x16, "M1 (6,0)=0x16");
    CHECK(SC_ES_PUERTA(0x23) && !SC_ES_PUERTA(0x27) && SC_ES_ATERRIZAJE(0x30) && SC_ES_UNIDAD(0x40), "clases");
    CHECK(SC_ATERRIZAJE_GRUPO(0x34) == 0 && SC_ATERRIZAJE_GRUPO(0x35) == 1 && SC_ATERRIZAJE_GRUPO(0x3F) == 2, "grupo aterrizaje");
    sc_vista_origen(0, 0, &ox, &oy); CHECK(ox == 0 && oy == 0, "vista 0");
    sc_vista_origen(39, 20, &ox, &oy); CHECK(ox == 31 && oy == 16, "vista max");
}

static void t_grupos(void)
{
    u8 cnt[SC_TIPOS_ALIEN], cm[SC_TIPOS_ALIEN];
    static const u8 m1g1[8] = { 14, 8, 1, 4, 1, 1, 1, 0 };
    static const u8 m1g0[8] = { 20, 2, 2, 6, 3, 4, 6, 15 };
    static const u8 m7g1[8] = { 28, 16, 1, 4, 1, 4, 1, 100 };
    int k, n, i, tot, ok;
    CHECK(sizeof(sc_entidad) == 16, "sizeof entidad");
    sc_grupos_init();
    CHECK(sc_grupos_activos() == 1 && sc_grp[0].marinos[0].comandante == 1, "init grupos");
    sc_grp[1].activo = 1;
    CHECK(sc_grupos_activos() == 2, "grupos activos");
    sc_grp[0].contadores[0] = 3; sc_grp[0].contadores[9] = 4;
    CHECK(sc_grupo_puntos(&sc_grp[0]) == 7, "puntos");

    sc_aliens_cuenta(0, 1, cnt);
    for (k = 0; k < 8; k++) CHECK(cnt[k] == m1g1[k], "M1 g=1");
    sc_aliens_cuenta(0, 0, cnt);
    for (k = 0; k < 8; k++) CHECK(cnt[k] == m1g0[k], "M1 g=0");
    sc_aliens_cuenta(6, 1, cnt);
    for (k = 0; k < 8; k++) CHECK(cnt[k] == m7g1[k], "M7 g=1");

    for (n = 0; n < SC_NUM_MISIONES; n++) {
        sc_mapa_cargar(n);
        sc_rng_seed(100 + n);
        i = sc_entidades_cargar(n);
        CHECK(i == sc_misiones[n].n_ent, "entidades cargadas");
        sc_aliens_cuenta(n, 1, cm);
        tot = 0; for (k = 0; k < 8; k++) tot += cm[k];
        k = sc_aliens_colocar(cm);
        {
            int libres = 0;
            ok = 1;
            for (i = 0; i < SC_MAX_ENT; i++) libres += (sc_ent[i].oculta == SC_ENT_LIBRE);
            for (i = sc_misiones[n].n_ent; i < SC_MAX_ENT; i++) {
                if (sc_ent[i].oculta == SC_ENT_LIBRE) continue;
                if (!SC_CELDA_LIBRE(*sc_celda_ptr(sc_ent[i].x, sc_ent[i].y))) ok = 0;
                if (sc_ent[i].tipo < 1 || sc_ent[i].tipo > 8) ok = 0;
            }
            CHECK(ok, "aliens en celdas libres");
            CHECK(k == tot || libres == 0, "colocados todos o sin huecos");
            printf("  M%02d: %d aliens pedidos, %d colocados, %d ent. fijas\n", n + 1, tot, k, sc_misiones[n].n_ent);
        }
    }
}

int main(void)
{
#ifdef PLAT_QL
    /* salida a fichero (tests/run_sqlux.sh la recoge de la unidad FLP2); la consola del QL no es capturable */
    if (!freopen("flp2_salida_txt", "w", stdout)) return 2;
#endif
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
    printf("sc_rng\n");   t_rng();
    printf("sc_dados\n"); t_dados();
    printf("sc_mapa\n");  t_mapa();
    printf("sc_grupos\n"); t_grupos();
    printf(fallos ? "RESULTADO: %d FALLOS\n" : "RESULTADO: OK\n", fallos);
#ifdef PLAT_QL
    printf("sizeof(sc_entidad)=%d sizeof(long)=%d sizeof(int)=%d\n", (int)sizeof(sc_entidad), (int)sizeof(long), (int)sizeof(int));
    fclose(stdout);
#endif
    return fallos != 0;
}

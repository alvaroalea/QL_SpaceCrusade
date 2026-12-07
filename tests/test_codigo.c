/* test_codigo.c - codigo de grabacion de grupo y sistema de rangos (PC, C89).
 * Los 11 primeros digitos se comparan con los vectores sacados del Z80 original (tests/vectores/codigo_grupo.txt, ver
 * analisis/spacecrusade/herramientas/sc_codigo_vectores.py). Uso: test_codigo [ruta_vectores] */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "sc_juego.h"
#include "sc_campana.h"
#include "sc_codigo.h"

static int fallos = 0, total = 0;
#define CHECK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLA l.%d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void mayus(char *s) { for (; *s; s++) *s = (char)toupper((unsigned char)*s); }

static void vectores(const char *ruta)
{
    FILE *f = fopen(ruta, "r");
    int r, i, v, m, n = 0;
    char code[32], gen[32], up[32];
    if (!f) { CHECK(0, "no se abre %s", ruta); return; }
    while (fscanf(f, "%d %d %d %d %31s", &r, &i, &v, &m, code) == 5) {
        sc_grupos_init();
        sc_grp[0].rango = (u8)r; sc_grp[0].c.insignias = (u8)i; sc_grp[0].victimas = (u8)v; sc_grp[0].misiones = (u16)m;
        sc_codigo_original(0, gen);
        strcpy(up, code); mayus(up);
        CHECK(strcmp(gen, up) == 0, "generar r=%d i=%d v=%d m=%03X: %s != %s (Z80)", r, i, v, m, gen, up);
        sc_grupos_init();
        CHECK(sc_codigo_aplicar(1, code) == SC_COD_F_LEGACY, "cargar original %s", code);
        CHECK(sc_grp[1].rango == r && sc_grp[1].c.insignias == i && sc_grp[1].victimas == v && sc_grp[1].misiones == m,
              "campos de %s: %d %d %d %03X", code, sc_grp[1].rango, sc_grp[1].c.insignias, sc_grp[1].victimas, sc_grp[1].misiones);
        n++;
    }
    fclose(f);
    printf("vectores del Z80: %d\n", n);
    CHECK(n >= 100, "pocos vectores (%d)", n);
}

static void nuevo(void)
{
    char c[32], o[16], c2[32];
    int g = 2, deck_o, deck_e, os = 0, es = 0, i, s, mo, me;
    sc_grupos_init();
    sc_grp[g].rango = 3; sc_grp[g].c.insignias = 2; sc_grp[g].victimas = 77; sc_grp[g].misiones = 0x0A5; sc_grp[g].jugadas = 0x0FF;
    sc_cartas_baraja(g, &deck_o, &deck_e); sc_cartas_limites(g, &mo, &me);
    for (i = 0, s = 0; i < 8 && s < mo; i++) if (deck_o & (1 << i)) { os |= 1 << i; s++; }
    for (i = 15, s = 0; i >= 0 && s < me; i--) if (deck_e & (1 << i)) { es |= 1 << i; s++; }
    CHECK(sc_cartas_setup(g, os, es) == SC_OK, "setup de cartas");
    sc_grp[g].marinos[0].arma = 8;
    sc_grp[g].marinos[1].arma = 6; sc_grp[g].marinos[2].arma = 0; sc_grp[g].marinos[3].arma = 7; sc_grp[g].marinos[4].arma = 4;
    sc_cartas_arma_rel(g, 0, 6); sc_cartas_arma_rel(g, 1, 7);
    CHECK(sc_codigo_generar(g, c) == 21 && strlen(c) == 21, "longitud nueva");
    sc_codigo_original(g, o);
    CHECK(strncmp(c, o, 11) == 0, "los 11 primeros digitos son los del original: %s / %s", c, o);
    /* otro grupo limpio recibe todo */
    sc_grupos_init();
    CHECK(sc_codigo_aplicar(g, c) == SC_COD_F_EXPANDED, "cargar nuevo %s", c);
    CHECK(sc_grp[g].rango == 3 && sc_grp[g].c.insignias == 2 && sc_grp[g].victimas == 77 && sc_grp[g].misiones == 0x0A5, "campos originales");
    CHECK(sc_grp[g].c.ord_sel == os && sc_grp[g].c.eq_sel == es && sc_grp[g].c.fijado, "cartas %02X/%04X", sc_grp[g].c.ord_sel, sc_grp[g].c.eq_sel);
    CHECK(sc_grp[g].marinos[0].arma == 8 && sc_grp[g].marinos[1].arma == 6 && sc_grp[g].marinos[2].arma == 0 &&
          sc_grp[g].marinos[3].arma == 7 && sc_grp[g].marinos[4].arma == 4, "armas");
    CHECK(sc_grp[g].c.arma_rel[0] == 6 && sc_grp[g].c.arma_rel[1] == 7, "armas de relanzado");
    sc_codigo_generar(g, c2);
    CHECK(strcmp(c, c2) == 0, "ida y vuelta: %s / %s", c, c2);
    /* minusculas */
    strcpy(c2, c); for (i = 0; c2[i]; i++) c2[i] = (char)tolower((unsigned char)c2[i]);
    CHECK(sc_codigo_aplicar(g, c2) == SC_COD_F_EXPANDED, "minusculas");
    /* un digito alterado de los 11 originales se rechaza (control del juego); en la extension (1 bit de control) puede dar otro equipo valido; un rechazo no toca el grupo */
    for (i = 0; i < 21; i++) {
        sc_grupos_init();
        strcpy(c2, c); c2[i] = (char)(c2[i] == '7' ? '8' : '7');
        s = sc_codigo_aplicar(0, c2);
        CHECK(s == SC_COD_ERROR || i >= 11, "digito %d alterado aceptado como %d", i, s);
        if (s == SC_COD_ERROR) CHECK(sc_grp[0].rango == 1 && sc_grp[0].victimas == 0, "el grupo cambio tras un error");
    }
    /* longitudes y basura */
    CHECK(sc_codigo_aplicar(0, "") == SC_COD_ERROR, "vacio");
    CHECK(sc_codigo_aplicar(0, "12345") == SC_COD_ERROR, "corto");
    CHECK(sc_codigo_aplicar(0, "0123456789ABCDEF012345") == SC_COD_ERROR, "22 digitos");
    CHECK(sc_codigo_aplicar(0, "0123456789AB") == SC_COD_ERROR, "12 digitos (formato antiguo ya no se admite)");
    CHECK(sc_codigo_aplicar(0, "0123456789ABCDEF0123456") == SC_COD_ERROR, "23 digitos");
    CHECK(sc_codigo_aplicar(0, "01234567890G") == SC_COD_ERROR, "no hex");
}

static void rangos(void)
{
    int g;
    sc_grupos_init();
    sc_grp[0].rango = 3; sc_grp[0].c.insignias = 4; sc_grp[0].ascenso = 1;
    CHECK(sc_puede_ascender(0) && sc_ascender(0) == SC_OK, "ascender");
    CHECK(sc_grp[0].rango == 4 && sc_grp[0].c.insignias == 0 && !sc_grp[0].ascenso, "ascenso: %d %d", sc_grp[0].rango, sc_grp[0].c.insignias);
    CHECK(sc_ascender(0) == SC_E_CARTA, "no hay mas insignias");
    sc_grupos_init(); sc_codigo_aplicar(0, "5A10B1AC5C804017ECD90"); CHECK(sc_puede_ascender(0), "con 4 insignias y rango < 4 el boton esta siempre disponible (decision del usuario; el original exigia ademas la marca de ascenso)");
    sc_grp[0].rango = 4; sc_grp[0].c.insignias = 4; sc_grp[0].ascenso = 1;
    CHECK(!sc_puede_ascender(0), "el canje solo llega a rango 4");
    /* final de mision sin victoria: jugadas, victimas, insignias a 0, comandante muerto -> rango 1 */
    CHECK(sc_juego_iniciar(0, 1, 5UL) == 0, "iniciar");
    sc_grp[0].rango = 4; sc_grp[0].c.insignias = 3; sc_grp[0].victimas = 250;
    sc_st.muertes[0][1] = 4; sc_st.muertes[0][2] = 3;
    sc_abandonar();
    CHECK(sc_grp[0].jugadas & 1, "mision jugada");
    CHECK(sc_grp[0].victimas == 255, "victimas saturadas %d", sc_grp[0].victimas);
    CHECK(sc_grp[0].c.insignias == 0, "puntos bajos: insignias a 0 (%d)", sc_grp[0].c.insignias);
    CHECK(sc_grp[0].rango == 4 && !sc_res[0].gana, "sin victoria no sube");
    for (g = 0; g < 1; g++) ;
    CHECK(sc_juego_iniciar(0, 1, 5UL) == 0, "iniciar 2");
    sc_grp[0].rango = 5; sc_st.cmd_muerto[0] = 1;
    sc_abandonar();
    CHECK(sc_grp[0].rango == 1 && sc_res[0].texto == 11, "comandante muerto: Sargento");
}

int main(int argc, char **argv)
{
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
    vectores(argc > 1 ? argv[1] : "tests/vectores/codigo_grupo.txt");
    nuevo();
    rangos();
    printf("%d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}

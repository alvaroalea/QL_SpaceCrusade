#include "sc_grupos.h"
#include "sc_mapa.h"
#include "sc_misiones.h"
#include "sc_rng.h"

sc_grupo   sc_grp[SC_NUM_GRUPOS];
u8 sc_campana = 0;
sc_entidad sc_ent[SC_MAX_ENT];

void sc_grupos_init(void)
{
    int g, i, k;
    u8 *p;
    sc_campana = 0;
    for (g = 0; g < SC_NUM_GRUPOS; g++) {
        p = (u8 *)&sc_grp[g];
        for (k = 0; k < (int)sizeof(sc_grupo); k++) p[k] = 0;
        sc_grp[g].capitulo = (u8)(g + 1);
        sc_grp[g].rango = 1;
        sc_grp[g].activo = (u8)(g == 0);
        sc_grp[g].presente = (u8)(g == 0);
        /* configuracion por defecto de los grupos (bank3:DC3C, 486 B): 1 orden (doble disparo), 4 cartas de equipo y armas del comandante + 6,5,4,7 (orden de la armeria) */
        {
            /* cada capitulo empieza con sus cartas, siempre dentro de su baraja (AND con ella) */
            static const u16 eq_def[3] = { SC_EQ_INI_BA & SC_EQ_BARAJA_BA, SC_EQ_INI_IF & SC_EQ_BARAJA_IF, SC_EQ_INI_UM & SC_EQ_BARAJA_UM };
            static const u8 arm_def[SC_MARINOS_GRUPO] = { 9, 6, 5, 4, 7 };   /* marinos 1..4 en el orden de la armeria: gatling, lanzamisiles, plasma, bolter (quedan libres los 2 bolter de abajo) */
            sc_grp[g].c.fijado = 1; sc_grp[g].c.ord_sel = 1; sc_grp[g].c.eq_sel = eq_def[g];
            sc_grp[g].c.arma_rel[0] = 4; sc_grp[g].c.arma_rel[1] = 5;
            for (i = 0; i < SC_MARINOS_GRUPO; i++) sc_grp[g].marinos[i].arma = arm_def[i];
        }
        for (i = 0; i < SC_MARINOS_GRUPO; i++) {
            sc_grp[g].marinos[i].activo = 1;
            sc_grp[g].marinos[i].rango = 1;
            sc_grp[g].marinos[i].comandante = (u8)(i == 0);
        }
    }
}

int sc_grupos_activos(void)
{
    int g, n = 0;
    for (g = 0; g < SC_NUM_GRUPOS; g++) if (sc_grp[g].activo) n++;
    return n;
}

u32 sc_grupo_puntos(const sc_grupo *g)
{
    u32 s = 0;
    int i;
    for (i = 0; i < SC_NUM_CONTADORES; i++) s += g->contadores[i];
    return s;
}

void sc_aliens_cuenta(int mision, int n_grupos, u8 out[SC_TIPOS_ALIEN])
{
    int k;
    const u8 *h;
    if (n_grupos < 0) n_grupos = 0;
    if (n_grupos > 3) n_grupos = 3;
    h = sc_misiones[mision].aliens;
    for (k = 0; k < SC_TIPOS_ALIEN; k++) out[k] = h[(k << 2) + n_grupos];
}

int sc_entidades_cargar(int mision)
{
    int i, j, n;
    const u8 *s;
    u8 *d;
    for (i = 0; i < SC_MAX_ENT; i++) {
        d = (u8 *)&sc_ent[i];
        for (j = 0; j < 16; j++) d[j] = 0;
        sc_ent[i].oculta = SC_ENT_LIBRE;
    }
    n = sc_misiones[mision].n_ent;
    if (n > SC_MAX_ENT) n = SC_MAX_ENT;
    s = sc_misiones[mision].entidades;
    for (i = 0; i < n; i++, s += 15) {
        d = (u8 *)&sc_ent[i];
        for (j = 0; j < 15; j++) d[j] = s[j];
    }
    return n;
}

static int ent_libre(void)
{
    int i;
    for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta == SC_ENT_LIBRE) return i;
    return -1;
}

static int celda_ocupada(int x, int y)
{
    int i;
    for (i = 0; i < SC_MAX_ENT; i++)
        if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].x == x && sc_ent[i].y == y) return 1;
    return 0;
}

int sc_aliens_colocar(const u8 cuenta[SC_TIPOS_ALIEN])
{
    u8 exist[SC_TIPOS_ALIEN + 1];
    int intentos, t, k, x, y, i, placed = 0, restantes = 0, tipo;
    u8 *c;
    static const u8 pvs[3] = { 3, 5, 6 };

    exist[0] = 0;
    for (k = 0; k < SC_TIPOS_ALIEN; k++) { exist[k + 1] = cuenta[k]; restantes += cuenta[k]; }

    /* Un alien por iteracion: hasta 80 celdas aleatorias y 10 intentos de tipo
     * (0x781A). Desviacion: el original rechaza el tipo 6 (androide) en el
     * sorteo; aqui se admite para que se coloquen todos. */
    while (restantes > 0) {
        i = ent_libre();
        if (i < 0) break;
        tipo = 0;
        for (intentos = 0; intentos < 80 && !tipo; intentos++) {
            x = sc_rng_n(SC_MAPA_W);
            y = sc_rng_n(SC_MAPA_H);
            c = sc_celda_ptr(x, y);
            if (!c || *c == SC_TILE_VACIO || !SC_CELDA_LIBRE(*c) || celda_ocupada(x, y)) continue;
            for (t = 0; t < 10; t++) {
                k = sc_rng_n(8) + 1;
                if (exist[k]) { tipo = k; break; }
            }
        }
        if (!tipo) break;
        sc_ent[i].x = (u8)x; sc_ent[i].y = (u8)y;
        sc_ent[i].orient = (u8)(sc_rng_n(4) + 1);
        sc_ent[i].estado = 1;
        sc_ent[i].oculta = 0x80;
        sc_ent[i].tipo = (u8)tipo;
        sc_ent[i].pad = 0;
        sc_ent[i].activo = 0x80;
        if (tipo == SC_ALIEN_MCAOS || tipo == SC_ALIEN_CCAOS) sc_ent[i].pv = pvs[sc_rng_n(3)];
        exist[tipo]--; restantes--; placed++;
    }
    return placed;
}

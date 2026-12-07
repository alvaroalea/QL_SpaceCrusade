/* test_iso.c - genera escenarios del modo isometrico (12 misiones, varios centros, aliens revelados, marinos en el mapa, giros al azar)
 * y escribe, por escenario, la escena y el mapa ZX de claves que calcula iso_walk (app_iso.c). tests/iso_oracle.py repite los mismos
 * escenarios con sc_iso.py (renderizador verificado contra el original) y compara byte a byte. Uso: test_iso salida.txt */
#include <stdio.h>
#include <stdlib.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_rng.h"
#include "sc_juego.h"
#include "app_iso.h"
#include "iso_tab.h"

/* receptor que guarda la secuencia de claves dibujadas */
static int seq[4096], nseq;
static void sink_seq(void *ud, int key, int xb, int top, int mo, int rows, int w, int h)
{
    (void)ud; (void)xb; (void)top; (void)mo; (void)rows; (void)w; (void)h;
    if (nseq < 4096) seq[nseq++] = key;
}
static int hay_par(int a, int b)                 /* a dibujada justo antes que b */
{
    int i;
    for (i = 0; i + 1 < nseq; i++) if (seq[i] == a && seq[i + 1] == b) return 1;
    return 0;
}

/* deja en sc solo la celda de la unidad v (0x30 + m marino, 0x40 + k entidad): las demas pasan a suelo 0x03 (la prueba mira que se dibuja una unidad, no sus vecinas) */
static u8 solo_cel[SC_MAPA_N];
static void aislar(IsoScene *sc, int v)
{
    int i;
    for (i = 0; i < SC_MAPA_N; i++) solo_cel[i] = (u8)(sc->cell[i] >= 0x30 && sc->cell[i] != v ? 0x03 : sc->cell[i]);
    sc->cell = solo_cel;
}

/* Renegados y comandantes (hojas de marinos de 12 x 8: juego 0 = superpuesto del comandante, 1..3 = capitulos). Devuelve el numero de fallos. */
static int comprobar_marinos(void)
{
    int bad = 0, i, k, nren, cap;
    u32 sem;
    u8 face[SC_MAX_ENT];
    IsoScene sc;
    for (cap = 1; cap <= 3; cap++) {                      /* mision 2, un solo grupo: el bit 9 de la semilla elige entre los otros dos capitulos */
        int vistos[4];
        vistos[0] = vistos[1] = vistos[2] = vistos[3] = 0;
        for (sem = 0; sem < 2; sem++) {
            sc_grp[0].capitulo = (u8)cap;
            if (sc_juego_iniciar(1, 1, sem << 9) != 0) return 1;
            nren = 0;
            for (k = 0; k < SC_MAX_ENT; k++) {
                if (sc_ent[k].oculta == SC_ENT_LIBRE || sc_ent[k].pad == 0) continue;
                nren++;
                if (sc_ent[k].pad < 0x11 || sc_ent[k].pad > 0x13 || sc_ent[k].pad - 0x10 == cap) { printf("FALLA renegado %d: pad %d con el capitulo %d en juego\n", k, sc_ent[k].pad, cap); bad++; }
                else vistos[sc_ent[k].pad - 0x10]++;
            }
            if (nren != 5) { printf("FALLA: %d renegados (se esperaban 5)\n", nren); bad++; }
        }
        for (k = 1; k <= 3; k++)
            if (k != cap && !vistos[k]) { printf("FALLA: con el capitulo %d en juego, el %d nunca sale para los renegados\n", cap, k); bad++; }
    }
    sc_grp[0].capitulo = 1;
    /* un renegado revelado (clase 4 / 5) se dibuja con el juego de su capitulo, y el de clase 5 ademas con el superpuesto */
    sc_juego_iniciar(1, 1, 0UL);
    for (i = 0; i < SC_MAX_ENT; i++) face[i] = 0;
    for (k = 0; k < SC_MAX_ENT; k++) {
        const sc_entidad *e = &sc_ent[k];
        int o, key, ren;
        if (e->oculta == SC_ENT_LIBRE || e->pad == 0 || (e->tipo != 4 && e->tipo != 5)) continue;
        sc_ent[k].oculta = e->tipo;
        iso_scene_make(&sc, e->x, e->y, face, 2);
        aislar(&sc, 0x40 + k);
        nseq = 0; iso_walk(&sc, sink_seq, 0);
        o = sc.ori[k]; ren = sc.ren[k];
        key = iso_marinkey[o - 1][ren];
        if (!hay_par(key, key) && !hay_par(key, iso_marinkey[o - 1][0]) && (e->tipo == 5)) { printf("FALLA: el Comandante del Caos %d no se dibuja con capitulo + superpuesto\n", k); bad++; }
        if (e->tipo == 4) { for (i = 0; i < nseq && seq[i] != key; i++) ; if (i == nseq) { printf("FALLA: el renegado %d no usa el sprite del capitulo %d\n", k, ren); bad++; } }
        else if (!hay_par(key, iso_marinkey[o - 1][0])) { printf("FALLA: el Comandante del Caos %d no lleva el superpuesto\n", k); bad++; }
        if (nseq && e->tipo == 4 && hay_par(key, iso_marinkey[o - 1][0])) { printf("FALLA: el marino renegado %d lleva superpuesto\n", k); bad++; }
    }
    /* el comandante de un grupo (marino 0): su capitulo y encima el juego 0; los demas, solo su capitulo */
    sc_juego_iniciar(0, 1, 7UL);
    {
        int x, y, team;
        sc_marino_pos(0, &x, &y);
        iso_scene_make(&sc, x, y, face, 1);
        iso_scene_marinos(&sc, face);
        aislar(&sc, 0x30);
        team = sc.mteam[0];
        nseq = 0; iso_walk(&sc, sink_seq, 0);
        if (!hay_par(iso_marinkey[sc.mpose[0] - 1][team], iso_marinkey[sc.mpose[0] - 1][0])) { printf("FALLA: el comandante no se pinta con su capitulo y el superpuesto encima\n"); bad++; }
        sc_marino_pos(1, &x, &y);
        iso_scene_make(&sc, x, y, face, 1);
        iso_scene_marinos(&sc, face);
        aislar(&sc, 0x31);
        nseq = 0; iso_walk(&sc, sink_seq, 0);
        if (hay_par(iso_marinkey[sc.mpose[1] - 1][sc.mteam[1]], iso_marinkey[sc.mpose[1] - 1][0])) { printf("FALLA: un marino normal lleva el superpuesto\n"); bad++; }
    }
    printf("marinos: %s\n", bad ? "FALLA" : "renegados y comandantes OK");
    return bad;
}

int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "scen.txt", "w");
    static const int cen[9][2] = { { 20, 20 }, { 5, 5 }, { 34, 8 }, { 10, 33 }, { 33, 33 }, { 20, 3 }, { 14, 2 }, { 0, 0 }, { 39, 39 } };
    int m, c, i, n = 0, v;
    u8 face[SC_MAX_ENT], zx[144 * 18];
    IsoScene sc;
    if (!f) return 1;
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
    for (m = 1; m <= 12; m++)
        for (v = 0; v < 3; v++) {
            sc_rng_seed((u32)(m * 7919 + v));
            if (sc_juego_iniciar(m - 1, 3, (u32)(m * 31 + v)) != 0) { fprintf(stderr, "mision %d no inicia\n", m); return 2; }
            for (i = 0; i < SC_MAX_ENT; i++) face[i] = (u8)(sc_rng_u8() & 7);
            if (v >= 1)                                   /* aliens revelados */
                for (i = 0; i < SC_MAX_ENT; i++) if (sc_ent[i].oculta != SC_ENT_LIBRE && sc_ent[i].tipo != 9 && sc_ent[i].tipo != 8) sc_ent[i].oculta = sc_ent[i].tipo;   /* T019: revelado = oculta != 0 */
            for (c = 0; c < 9; c++) {
                int cx = cen[c][0], cy = cen[c][1];
                if (v == 2 && c >= 3) { int x, y; sc_marino_pos(c - 3, &x, &y); cx = x; cy = y; }
                iso_scene_make(&sc, cx, cy, face, m);
                iso_zxmap(&sc, zx);
                fprintf(f, "S %d %d %d\n", m, cx, cy);
                for (i = 0; i < 1600; i++) fprintf(f, "%02x", sc.cell[i]);
                fprintf(f, "\n");
                for (i = 0; i < SC_MAX_ENT; i++) fprintf(f, "%d,%d,%d ", sc.cls[i], sc.ori[i], sc.vis[i]);
                fprintf(f, "\nZ ");
                for (i = 0; i < 144 * 18; i++) fprintf(f, "%02x", zx[i]);
                fprintf(f, "\nT ");
                for (i = 0; i < 15; i++) fprintf(f, "%d", sc.mteam[i]);
                fprintf(f, "\n");
                n++;
            }
        }
    fclose(f);
    printf("%d escenarios\n", n);
    return comprobar_marinos() ? 3 : 0;
}

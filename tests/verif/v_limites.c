/* Limites de puntos minimos y umbral de objetivo (huecos que dejaban vivos mutantes). */
#include <stdio.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_rng.h"
#include "sc_mapa.h"
#include "sc_grupos.h"
#include "sc_reglas.h"
#include "sc_juego.h"
#include "sc_ia.h"
static int f = 0;
#define CK(c, m) do { if (!(c)) { printf("FALLO: %s\n", m); f++; } } while (0)
int main(void)
{
    int mis, e, p, ok_lo, ok_hi, mx, my, i, minp;
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
    for (mis = 0; mis < 12; mis++) {
        for (p = 0; p < 2; p++) {     /* p=0: justo en el minimo; p=1: uno menos */
            sc_grupos_init(); sc_juego_iniciar(mis, 1, 3);
            minp = sc_reglas_m[mis].pts_min;
            for (i = 0; i < SC_NUM_CONTADORES; i++) sc_grp[0].contadores[i] = 0;
            /* T017: objetivo ya hecho (formulas reales, 11 s2.6): solo cuenta la puntuacion */
            switch (mis) {
            case 0: sc_grp[0].contadores[6] = 1; break;
            case 1: sc_grp[0].contadores[3] = 1; break;
            case 2: case 8: sc_grp[0].contadores[8] = 12; break;
            case 3: case 4: sc_mr[0].llevo_obj = 1; break;
            case 5: sc_st.compuerta[0] = 1; break;
            case 6: sc_grp[0].contadores[1] = 30; break;
            case 7: sc_grp[0].contadores[2] = 1; break;
            default: sc_grp[0].contadores[7] = 1; break;
            }
            CK(sc_valor_obj(0) >= 1, "objetivo cumplido");
            { u32 base = sc_puntos_grupo(0); sc_grp[0].contadores[0] = (u16)(minp - (int)base - p); }
            CK(sc_puntos_grupo(0) == (u32)(minp - p), "ajuste de puntos");
            sc_comprobar_fin();
            if (p == 0) CK(sc_st.fin == SC_FIN_VICTORIA, "victoria justo con pts_min");
            else CK(sc_st.fin != SC_FIN_VICTORIA, "sin victoria con pts_min-1");
            sc_resultado_calcular();
            CK(sc_res[0].gana == (p == 0), "gana == (puntos >= pts_min)");
        }
    }
    (void)e; (void)mx; (void)my; (void)ok_lo; (void)ok_hi;
    /* turno 40: la partida acaba en el 40 sin pasar al 41 */
    sc_grupos_init(); sc_juego_iniciar(8, 1, 4);
    sc_st.turno = 39; CK(sc_fin_turno() == SC_FIN_CURSO || sc_st.fin, "t39");
    if (!sc_st.fin) { CK(sc_st.turno == 40, "turno 40"); sc_fin_turno(); CK(sc_st.fin != 0 && sc_st.turno == 40, "fin en el 40"); }
    printf("limites: %s (%d fallos)\n", f ? "FALLA" : "OK", f);
    return f ? 1 : 0;
}

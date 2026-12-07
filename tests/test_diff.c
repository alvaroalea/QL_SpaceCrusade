/* test_diff.c (T008) - huella de muchas partidas del bot (12 misiones x 1..3 grupos x N semillas): imprime una linea por partida.
 * Se compila con la logica actual y con una copia anterior y se comparan las salidas con diff: deben ser identicas. Solo PC. */
#include <stdio.h>
#include <stdlib.h>
#define main juego_main
#include "test_juego.c"
#undef main
int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 10, mis, ng, sd, inv;
    sc_run a;
    for (mis = 0; mis < 12; mis++)
        for (ng = 1; ng <= 3; ng++)
            for (sd = 0; sd < n; sd++) {
                sc_rng_seed(31337 + sd * 7 + mis);
                a = jugar(mis, ng, 4000 + sd * 13 + mis * 3 + ng, &inv);
                printf("M%d g%d s%d fin=%d t=%d vivos=%d kills=%d obj=%d inv=%d hash=%08lX\n", mis + 1, ng, sd, a.fin, a.turno, a.marinos_vivos, a.kills, a.obj, inv, (unsigned long)a.hash);
            }
    return fallos != 0;
}

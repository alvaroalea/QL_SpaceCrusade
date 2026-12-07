/* test_comp.c (PC) - dibuja con el compositor (app_comp.c) las pantallas de comp.bin y las vuelca a build/test/comp/NN.scr.
 * tests/comp_ref.py las compara con el renderizador de referencia en Python (assets/comp_verificar.py, ops + imagenes de ui.bin). */
#include <stdio.h>
#include "app.h"
#include "app_comp.h"

int main(void)
{
    int k;
    char p[64];
    if (hal_init(HAL_MOUSE_NONE) != 0) return 1;
    if (ui_init() != 0) { fprintf(stderr, "faltan datos\n"); return 2; }
    if (comp_load() != 0) return 3;
    for (k = 0; k < 1; k++) {
        if (comp_draw(k, 0) != 0) { fprintf(stderr, "comp_draw %d falla\n", k); return 4; }
        sprintf(p, "build/test/comp/%02d.scr", k);
        hal_pc_save(p);
    }
    return 0;
}

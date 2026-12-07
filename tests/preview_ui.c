/* preview_ui.c - vista previa en PC de las pantallas de menu/preparacion (sin interaccion): dibuja cada una, guarda .scr con ui_shot y sigue.
 * gcc -DPLAT_PC -DAPP_SHOT ... tests/preview_ui.c (ver Makefile.app: make preview-ui). Solo pruebas. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
static jmp_buf jb;
static void preview_shot(const char *n);
#define ui_shot(n) preview_shot(n)
#define main app_main_sin_uso
#include "../src/app/app_main.c"
#undef main
#include "../src/app/app_cartas.c"
#include "../src/app/app_game.c"
#include "../src/app/app_fx.c"
#undef ui_shot
static void preview_shot(const char *n) { ui_shot(n); longjmp(jb, 1); }

int main(void)
{
    sc_grupos_init();
    hal_init(HAL_MOUSE_NONE);
    if (ui_init() != 0) { fprintf(stderr, "faltan datos\n"); return 1; }
    sc_grp[0].activo = 1;
    comp_load();
    fx_init();
    {   int n, r; FILE *f = fopen("tmp/prev/fx.txt", "w");
        fx_start();
        for (n = 0; n < 60; n++) fx_pass(1);
        for (r = 0; r < 24; r++) { int x; for (x = 0; x < 128; x++) fputc((hal_fb()[r * 128 + (x >> 2) * 2 + 1] >> (2 * (3 - (x & 3)) + 1)) & 1 ? '#' : '.', f); fputc('\n', f); }
        fclose(f);
    }
    sc_grp[0].marinos[1].arma = 6; sc_grp[0].marinos[2].arma = 4;
    app_gmask = 3;
    if (!setjmp(jb)) pantalla_menu();
    app_listo = 1;
    if (!setjmp(jb)) pantalla_menu();
    if (!setjmp(jb)) pantalla_grupos();
    if (!setjmp(jb)) (void)pag_equipo(0);
    if (!setjmp(jb)) (void)pag_armeria(0);
    if (!setjmp(jb)) cartas_status(0);
    if (!setjmp(jb)) (void)cartas_load(0);
    if (!setjmp(jb)) (void)game_run(2, 2, 226UL);
    return 0;
}

/* app_comp.h - compositor de pantallas QLCP1 (T013, ver assets/COMPOSICION.md). C89, solo usa hal.h y qla1.h. */
#ifndef APP_COMP_H
#define APP_COMP_H
#include "hal.h"
#include "qla1.h"

/* claves de comp.bin (assets/build/comp.h) */
#define QLC_TABLERO_MARCO 0

/* carga ui.bin (35 KB) en memoria; 0 = ok. queda residente toda la partida (la fuente pequena y los bloques graficos y grandes se usan en juego); comp_unload existe pero no se llama. */
int  comp_load(void);
void comp_unload(void);
/* imagen de ui.bin por clave (QLA1 ya analizado); 0 si no esta cargado o no existe */
const QlaImg *comp_ui(int key);
/* dibuja la pantalla `key` de comp.bin sobre negro (borra 256x256). skip = {x0,y0,x1,y1} o NULL: se omiten los TEXT y FILL con origen dentro. 0 = ok */
int  comp_draw(int key, const int *skip);
int  comp_block(int key, int x, int y, int ink);        /* bloque de ui.bin (clave QLA_UI_*) con tinta; 255 = sus colores */
int  comp_block_size(int key, int *w, int *h);
int  comp_tile(int key, int x, int y, int ink);         /* tesela 8x11 mono de ui.bin con tinta; la altura (11/10) la da y como en la operacion TILE */
/* variante para PC/pruebas: dibuja un blob QLCP1 ya en memoria (sin borrar) */
int  comp_run(const u8 *blob, const int *skip);
/* alto de una fila de celdas segun su y (regla 11/10 de la composicion) */
#define COMP_HCELL(y) (((y) % 21) == 0 ? 11 : 10)
/* texto con la fuente 8x11 recortada a h filas (10: se omite la fila 1) */
void comp_text(int x, int y, int h, const char *s, int fg, int bg);
/* texto centrado en cx */
void comp_text_c(int cx, int y, int h, const char *s, int fg, int bg);
/* fila de celdas g (0..23) -> y (floor(10,5 g + 0,5)) y su alto (11 o 10). Las lineas de texto van en filas de celdas. */
#define COMP_GY(g) ((21 * (g) + 1) >> 1)
#define COMP_GH(g) (COMP_GY((g) + 1) - COMP_GY(g))
#endif

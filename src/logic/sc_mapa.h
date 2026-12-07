/* sc_mapa.h - tablero 40x40 (04_estructuras §1). Compilar con -Isrc/logic -Isrc/data. */
#ifndef SC_MAPA_HDR
#define SC_MAPA_HDR
#include "types.h"

#define SC_MAPA_W 40
#define SC_MAPA_H 40
#define SC_MAPA_N 1600

/* Byte de celda: bits 0-6 tile, bit 7 flag (revelada/dano). */
#define SC_CELDA_TILE(c)   ((c) & 0x7F)
#define SC_CELDA_FLAG(c)   ((c) & 0x80)

/* Clases de tile (rangos *(P)* de 04 §1). */
#define SC_TILE_VACIO        0x00
#define SC_TILE_SUELO        0x03
#define SC_ES_PUERTA(t)      ((t) >= 0x22 && (t) <= 0x26)
#define SC_ES_ATERRIZAJE(t)  ((t) >= 0x30 && (t) <= 0x3F)
#define SC_ES_UNIDAD(t)      ((t) >= 0x40 && (t) <= 0x7F)
/* Grupo (0 Blood Angels, 1 Imperial Fists, 2 Ultra Marines) de una casilla de aterrizaje. */
#define SC_ATERRIZAJE_GRUPO(t) (((t) & 0x0F) < 5 ? 0 : (((t) & 0x0F) < 10 ? 1 : 2))
/* Celda libre para colocar aliens (0x781A): tile & 0xF0 == 0 (y bit 7 limpio). */
#define SC_CELDA_LIBRE(c)    (((c) & 0xF0) == 0)

typedef struct {
    u8 celdas[SC_MAPA_N];
    int mision;            /* 0..11, -1 = sin cargar */
} sc_mapa_t;

extern sc_mapa_t sc_mapa;

/* Carga la mision n (0..11). 0 = ok, -1 = error. */
int sc_mapa_cargar(int n);
/* Puntero a la celda (x,y) o NULL si fuera de 0..39 (rutina 9B9E). */
u8 *sc_celda_ptr(int x, int y);
/* Origen de vista 9x9 recortado a 0..31 (9579) a partir del centro (cx,cy):
 * origen = centro - 4, limitado a 0..31. */
void sc_vista_origen(int cx, int cy, int *ox, int *oy);

#endif

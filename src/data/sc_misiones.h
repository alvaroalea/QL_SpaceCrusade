/* sc_misiones.h - datos de las 12 misiones de la campana cargada (sc_campana.c los lee de los ficheros spacecrusade_s_scX: nada de esto esta en el codigo).
 * Los punteros apuntan a memoria estatica; solo lectura para el resto del programa. */
#ifndef SC_MISIONES_H
#define SC_MISIONES_H
#include "types.h"

#define SC_NUM_MISIONES 12

typedef struct {
    const u8 *celdas;      /* 1600 B, fila mayor, mapa_tiles_40x40 */
    const u8 *aliens;      /* 32 B: aliens del tipo t (1..8) con g grupos de marinos (0..3) en [4 * (t - 1) + g] */
    const u8 *plat;        /* 27 B: 3 plataformas (rojos, amarillos, cian) de 9 B: x, y, w, h, lado, comandante x, y, marinos x, y; ceros si no hay */
    const u8 *entidades;   /* n_ent * 15 B (A9A2) */
    int n_ent;
} sc_mision_def;

extern sc_mision_def sc_misiones[SC_NUM_MISIONES];

#endif

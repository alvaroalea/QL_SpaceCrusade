/* GENERADO por gen_reglas.py (cabecera fija). Tablas de reglas (09_reglas_juego.md). */
#ifndef SC_TABLAS_H
#define SC_TABLAS_H
#include "types.h"
#define SC_NUM_ARMAS 10
#define SC_NUM_TIPOS_T 9
#define SC_REGLAS_MISIONES 12
/* dados: pes = nº de dados pesados (rojos, 0..3), lig = de ligeros (verdes, 0..2); la tirada suma TODOS (09 s0) */
typedef struct { u8 pes_m, lig_m, pes_d, lig_d, mov, p0, p1, p2; } sc_arma_t;                /* 8 B */
typedef struct { u8 pes_m, lig_m, pes_d, lig_d, armadura, mov, vida, p0; } sc_alien_t;       /* 8 B */
typedef struct {
    u8 slots, refuerzos, vx, vy, vw, vh;
    u8 pts_muerte[7];
    u8 umbral, pts_obj, pts_sup, pts_baja, pts_min;
    u8 pts_t9, arm_t9, obj_pres, obj_port, obj_x, obj_y;   /* T017: entidades tipo 9 (cab 29,2A) y objeto de mision (cab 31..34) */
    u8 acor_pres, acor_x, acor_y;                          /* T017: Acorazado 2x2 (cab 1E, 2B, 2C): esquina superior izquierda */
    u8 pad[5];                                                                               /* 32 B */
} sc_regla_mision;
extern const sc_arma_t sc_armas[SC_NUM_ARMAS];
extern const sc_alien_t sc_aliens_t[SC_NUM_TIPOS_T];
extern sc_regla_mision sc_reglas_m[SC_REGLAS_MISIONES];   /* datos de la campana cargada (sc_campana.c) */
extern const u8 sc_tramos_u[6];
extern const u8 sc_tramos_texto[6];
extern const s8 sc_tramos_insig[6];
#endif

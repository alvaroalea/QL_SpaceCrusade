#!/usr/bin/env python3
"""Genera src/data/sc_tablas.c/.h desde analisis/spacecrusade/assets/json/reglas_tablas.json. No editar los .c/.h a mano.
Uso: python3 -I src/data/gen_reglas.py   (desde la raiz del proyecto)"""
import json, os
R = os.path.dirname(os.path.abspath(__file__))
J = os.path.join(R, '..', '..', 'analisis', 'spacecrusade', 'assets', 'json', 'reglas_tablas.json')
d = json.load(open(J))
# Las reglas por mision (sc_reglas_m) ya no se generan aqui: viven en los ficheros de la campana (tools/campana.py, doc/campanas.md).
o = ['/* GENERADO por gen_reglas.py desde reglas_tablas.json. No editar. */', '#include "sc_tablas.h"', '']
o.append('const sc_arma_t sc_armas[SC_NUM_ARMAS] = {')
for a in d['armas']:
    o.append('    { %d, %d, %d, %d, %d, 0, 0, 0 },  /* arma %d */' % (a['melee_dados_def'], a['melee_dados_atq'], a['dist_dados_def'], a['dist_dados_atq'], a['movimiento'], a['arma']))
o.append('};'); o.append('')
o.append('const sc_alien_t sc_aliens_t[SC_NUM_TIPOS_T] = {')
for t, a in enumerate(d['aliens']):
    o.append('    { %d, %d, %d, %d, %d, %d, %d, 0 },  /* %s */' % (a['melee_dados_def'], a['melee_dados_atq'], a['dist_dados_def'], a['dist_dados_atq'], a['armadura'], a['movimiento'], d['aliens_vida_inicial'][t], d['aliens_nombres'][t]))
o.append('};'); o.append('')
o.append('const u8 sc_tramos_u[6] = { 81, 61, 51, 31, 20, 0 };')
o.append('const u8 sc_tramos_texto[6] = { 5, 4, 3, 2, 1, 0 };')
o.append('const s8 sc_tramos_insig[6] = { 3, 2, 1, 1, -1, -1 };  /* -1 = reset */')
open(os.path.join(R, 'sc_tablas.c'), 'w').write('\n'.join(o) + '\n')
open(os.path.join(R, 'sc_tablas.h'), 'w').write('''/* GENERADO por gen_reglas.py (cabecera fija). Tablas de reglas (09_reglas_juego.md). */
#ifndef SC_TABLAS_H
#define SC_TABLAS_H
#include "types.h"
#define SC_NUM_ARMAS 10
#define SC_NUM_TIPOS_T 9
#define SC_REGLAS_MISIONES 12
/* dados: def = nº de dados de defensa, atq = de ataque (la tirada suma TODOS, 09 s0) */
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
''')
print('ok')

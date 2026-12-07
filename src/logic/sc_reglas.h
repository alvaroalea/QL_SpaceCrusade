/* sc_reglas.h - reglas puras (dano, puntuacion, informe). Referencia: herramientas/sc_reglas.py
 * (09_reglas_juego.md s3, s6). Sin estado: se prueba contra vectores de Python (tests/vectores). */
#ifndef SC_REGLAS_H
#define SC_REGLAS_H
#include "types.h"
#include "sc_tablas.h"

/* Resolucion de dano (D42C / D370): muere si dano - armadura >= vida.
 * Devuelve 1 si muere. *vida_nueva = vida restante (0 si muere). ignora_armadura: melee / trampas. */
int sc_regla_dano(int dano, int armadura, int vida, int ignora_armadura, int *vida_nueva);
int sc_regla_dano_alien(int tipo, int dano, int vida, int ignora_armadura, int *vida_nueva);
/* Puntos por muerte de alien (D477): cab[9+4*(tipo-1)]; tipo 8 no puntua. mision 0..11. */
int sc_regla_puntos_muerte(int mision, int tipo);
/* Puntuacion de un grupo (9421). */
u32 sc_regla_puntuacion(u32 suma_contadores, int supervivientes, int pts_sup, int extra5, int objetivo, int bonus);
/* Tramo de informe (6C81): texto (0..5) e insignias (-1 = reset). */
void sc_regla_informe(u32 puntos, int *texto, int *insignias);

#endif

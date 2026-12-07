/* sc_ia.h - turno alien (09_reglas_juego.md s5): blips, revelado, movimiento al hueco adyacente a un marino,
 * melee y disparo, eventos y refuerzos. */
#ifndef SC_IA_H
#define SC_IA_H
#include "types.h"

/* Fase completa de aliens (la llama sc_fin_turno). */
void sc_ia_turno(void);
/* Coloca hasta n blips nuevos de la reserva sc_st.exist en la ventana de aparicion. Primera fase:
 * solo ranuras libres entre las primeras cab[0] entidades. Devuelve los colocados. */
int  sc_ia_aparecer(int n, int solo_ranuras_iniciales);
/* Ejecuta el evento k (0..12) de forma directa (para pruebas). */
void sc_ia_evento(int k);

#endif

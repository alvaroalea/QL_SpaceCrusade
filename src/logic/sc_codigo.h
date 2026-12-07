/* sc_codigo.h - codigo de grabacion de grupo (analisis/spacecrusade/13_expansion_y_pendientes.md s4).
 * LEGACY (11 digitos hexadecimales): el del Space Crusade original del Spectrum (rango, insignias, victimas y misiones ganadas, con su control y su
 * mezcla; bank2:9D08). EXPANDED (21 digitos): esos mismos 11 digitos seguidos de 10 propios con ordenes y equipo elegidos, armas del comandante, de los
 * 4 marinos y de las cartas de relanzado (39 bits) y 1 bit de control que tambien cubre los 11 primeros. No se acepta ninguna otra longitud. */
#ifndef SC_CODIGO_H
#define SC_CODIGO_H
#include "types.h"

#define SC_COD_LEGACY   11
#define SC_COD_EXPANDED 21

#define SC_COD_ERROR    0
#define SC_COD_F_LEGACY   1
#define SC_COD_F_EXPANDED 2

/* escribe en out (>= 22 bytes) el codigo Expanded de 21 digitos (mayusculas) del grupo g; devuelve la longitud */
int sc_codigo_generar(int g, char *out);
/* solo los 11 digitos Legacy (los del original) (para compararlos con el juego del Spectrum); out >= 12 bytes */
int sc_codigo_original(int g, char *out);
/* carga un codigo en el grupo g (todo o nada). Devuelve SC_COD_F_* o SC_COD_ERROR. Admite mayusculas y minusculas. */
int sc_codigo_aplicar(int g, const char *c);
void sc_codigo_armas_def(int g);                 /* armas por defecto de los marinos 1..4 (orden de la armeria: 6,5,4,7) */

#endif

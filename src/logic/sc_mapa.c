#include "sc_mapa.h"
#include "sc_misiones.h"

sc_mapa_t sc_mapa = { {0}, -1 };

int sc_mapa_cargar(int n)
{
    int i;
    const u8 *s;
    if (n < 0 || n >= SC_NUM_MISIONES) return -1;
    s = sc_misiones[n].celdas;
    for (i = 0; i < SC_MAPA_N; i++) sc_mapa.celdas[i] = s[i];
    sc_mapa.mision = n;
    return 0;
}

u8 *sc_celda_ptr(int x, int y)
{
    if (x < 0 || x >= SC_MAPA_W || y < 0 || y >= SC_MAPA_H) return (u8 *)0;
    /* y*40 = (y<<5)+(y<<3): evita la multiplicacion de biblioteca */
    return &sc_mapa.celdas[(y << 5) + (y << 3) + x];
}

void sc_vista_origen(int cx, int cy, int *ox, int *oy)
{
    int x = cx - 4, y = cy - 4;
    if (x < 0) x = 0;
    if (x > 31) x = 31;
    if (y < 0) y = 0;
    if (y > 31) y = 31;
    *ox = x;
    *oy = y;
}

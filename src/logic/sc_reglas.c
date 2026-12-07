#include "sc_reglas.h"

int sc_regla_dano(int dano, int armadura, int vida, int ignora_armadura, int *vida_nueva)
{
    int a;
    if (ignora_armadura) armadura = 0;
    a = armadura - dano;
    if (a >= 0) { if (vida_nueva) *vida_nueva = vida; return 0; }
    a += vida;
    if (a >= 1) { if (vida_nueva) *vida_nueva = a; return 0; }
    if (vida_nueva) *vida_nueva = 0;
    return 1;
}

int sc_regla_dano_alien(int tipo, int dano, int vida, int ignora_armadura, int *vida_nueva)
{
    if (tipo < 0 || tipo >= SC_NUM_TIPOS_T) tipo = 0;
    return sc_regla_dano(dano, sc_aliens_t[tipo].armadura, vida, ignora_armadura, vida_nueva);
}

int sc_regla_puntos_muerte(int mision, int tipo)
{
    if (tipo < 1 || tipo > 7 || mision < 0 || mision >= SC_REGLAS_MISIONES) return 0;
    return sc_reglas_m[mision].pts_muerte[tipo - 1];
}

u32 sc_regla_puntuacion(u32 suma_contadores, int supervivientes, int pts_sup, int extra5, int objetivo, int bonus)
{
    u32 p = suma_contadores;
    /* supervivientes <= 5: sin multiplicar */
    while (supervivientes-- > 0) p += (u32)pts_sup;
    p += (u32)extra5;
    if (objetivo) p += 30;
    p += (u32)bonus;
    return p;
}

void sc_regla_informe(u32 puntos, int *texto, int *insignias)
{
    int i;
    for (i = 0; i < 5; i++) if (puntos >= (u32)sc_tramos_u[i]) break;
    *texto = sc_tramos_texto[i];
    *insignias = sc_tramos_insig[i];
}

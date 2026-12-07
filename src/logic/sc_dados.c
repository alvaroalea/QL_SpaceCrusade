#include "sc_dados.h"
#include "sc_rng.h"

u8 sc_dado_ligero(void)
{
    u8 r = sc_rng_n(6);
    return (u8)(r < 3 ? r : 0);
}

u8 sc_dado_pesado(void)
{
    u8 r = sc_rng_n(6);
    return (u8)(r < 4 ? r : 0);
}

void sc_tirada(int n_lig, int n_pes, int *suma_lig, int *suma_pes, int *max_pes)
{
    int i, sa = 0, sd = 0, md = 0, d;
    if (n_lig > 8) n_lig = 8;
    if (n_pes > 4) n_pes = 4;
    for (i = 0; i < n_lig; i++) sa += sc_dado_ligero();
    for (i = 0; i < n_pes; i++) {
        d = sc_dado_pesado();
        sd += d;
        if (d > md) md = d;
    }
    if (suma_lig) *suma_lig = sa;
    if (suma_pes) *suma_pes = sd;
    if (max_pes) *max_pes = md;
}

int sc_dano(int suma_a, int suma_b)
{
    int d = suma_a - suma_b;
    return d > 0 ? d : 0;
}

sc_tirada_info sc_roll[2];
int sc_roll_n = 0;
int (*sc_rel_hook)(const sc_tirada_info *r) = 0;
sc_ev_tirada sc_ev_log[4];
int sc_ev_n = 0;
sc_ev_melee sc_mel_log[SC_MEL_LOG];
int sc_mel_n = 0;

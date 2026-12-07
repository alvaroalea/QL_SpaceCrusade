/* sc_dados.h - dados de combate (contrato C4; oraculo 05_mecanicas.md §3). */
#ifndef SC_DADOS_H
#define SC_DADOS_H
#include "types.h"

u8 sc_dado_ligero(void);   /* dado ligero (verde): 0/1/2 con prob 4/6,1/6,1/6 (en el Z80 97CA, `dado_ataque`) */
u8 sc_dado_pesado(void);  /* dado pesado (rojo): 0..3 con prob 3/6,1/6,1/6,1/6 (en el Z80 97D4, `dado_defensa`) */
/* Ligero y pesado son tipos de dado, no roles: cualquier combatiente (marino o alien, con arma o a mano) tira ligeros, pesados o ambos. */

/* Tirada de combate (0x95D4): n_lig (<=8) dados ligeros, n_pes (<=4) dados
 * pesados. Devuelve en *suma_lig la suma de los ligeros, en *suma_pes la suma de los
 * pesados (9DF4 = las dos) y en *max_pes el mayor dado pesado (9DF5). Punteros opcionales (NULL). */
void sc_tirada(int n_lig, int n_pes, int *suma_lig, int *suma_pes, int *max_pes);

/* Dano = max(0, suma de una tirada - suma de la contraria) (contrato C4; melee: marino contra alien). */
int  sc_dano(int suma_a, int suma_b);

/* Registro de las tiradas de la ultima accion del jugador (disparo / melee / evento), para que la interfaz las muestre como el original
 * (bank2:95D4: dados ligeros arriba, pesados debajo, suma). Rellenado por sc_juego.c; no altera la secuencia de azar. */
typedef struct {
    u8 nl, np;          /* dados ligeros (<=8) y pesados (<=4) */
    u8 vl[8], vp[4];    /* valores finales */
    u8 rel;             /* 0 = sin relanzado, 1 = se relanzo un dado ligero, 2 = uno pesado */
    u8 ri;              /* indice del dado relanzado */
    u8 antes;           /* valor que tenia antes de relanzarlo */
    u8 tot, maxpes;     /* suma de todos los dados y mayor dado pesado */
} sc_tirada_info;
extern sc_tirada_info sc_roll[2];
extern int sc_roll_n;
/* Tiradas de los eventos (autodefensas, trampa explosion, reino del caos, androide suicida): se registran durante sc_fin_turno para que la interfaz las muestre
 * despues (msg = indice de sc_txt_msg, m = marino afectado o -1). No cambian la secuencia de azar. */
typedef struct { u8 msg; s8 m; sc_tirada_info t; } sc_ev_tirada;
extern sc_ev_tirada sc_ev_log[4];
extern int sc_ev_n;
/* Cuerpo a cuerpo de la fase alien: el alien ataca a un marino. Se registran las dos tiradas (a = alien, b = marino, en este orden) para que la interfaz las muestre
 * despues, como el jugador ve las suyas. Solo las primeras SC_MEL_LOG de la fase; no cambian la secuencia de azar. e = entidad del alien, m = marino. */
#define SC_MEL_LOG 6
typedef struct { u8 e; s8 m; sc_tirada_info a, b; } sc_ev_melee;
extern sc_ev_melee sc_mel_log[SC_MEL_LOG];
extern int sc_mel_n;

/* Relanzado interactivo (bank2:9743): si hay carta aplicable y la interfaz pone este gancho, se le pasa la tirada ya hecha (rel = 0) y devuelve el dado a
 * relanzar (0..7 = ligero, 8..11 = pesado) o -1 = no relanzar. Sin gancho el relanzado es automatico (primer dado que salio 0). */
extern int (*sc_rel_hook)(const sc_tirada_info *r);   /* tiradas registradas desde el ultimo sc_roll_n = 0 (maximo 2) */

#endif

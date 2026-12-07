/* test_perf.c (T008) - perfil de la logica: juega partidas deterministas del bot de test_juego.c y marca los tiempos.
 * PC:  gcc -DPLAT_PC ... (sin marcas; imprime hashes y numero de llamadas)  -> sirve para comprobar que el resultado no cambia.
 * QL:  qcc -DPLAT_QL -DPERF_QL ... ; en sQLux con SQLUX_PROF=fichero escribe MARK/DUMP (escrituras a ROM, direcciones 4..11).
 *   MARK n: 2k = inicio, 2k+1 = fin de la llamada de clase k (1 fin_turno, 2 mover, 3 disparar, 4 melee, 5 abrir puerta).
 *   DUMP k (tras la llamada) = perfil de ciclos por direccion de ESA llamada; DUMP 0 antes la descarta (limpia lo del bot).
 * Partidas (PERF_GAMES, defecto 1): 0 = M1 1 grupo, 1 = M5 3 grupos, 2 = M10 3 grupos. Hash final por partida a flp2_perf_txt (QL) o stdout. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_juego.h"

#ifdef PERF_QL
#define PF_MARK(n) (*(volatile unsigned char *)4 = (unsigned char)(n))
#define PF_DUMP(n) (*(volatile unsigned char *)5 = (unsigned char)(n))
static void pf_base(void *p)
{
    unsigned long b = (unsigned long)p;
    *(volatile unsigned char *)8 = (unsigned char)(b >> 24);
    *(volatile unsigned char *)9 = (unsigned char)(b >> 16);
    *(volatile unsigned char *)10 = (unsigned char)(b >> 8);
    *(volatile unsigned char *)11 = (unsigned char)b;
}
#else
#define PF_MARK(n) ((void)0)
#define PF_DUMP(n) ((void)0)
#endif
#ifndef PERF_N
#define PERF_N 1
#endif
static long pf_calls[8];

static int pf_mover(int m, int x, int y)
{ int r; PF_DUMP(0); PF_MARK(4); r = sc_mover(m, x, y); PF_MARK(5); PF_DUMP(2); pf_calls[2]++; return r; }
static int pf_disparar(int m, int x, int y)
{ int r; PF_DUMP(0); PF_MARK(6); r = sc_disparar(m, x, y); PF_MARK(7); PF_DUMP(3); pf_calls[3]++; return r; }
static int pf_melee(int m, int x, int y)
{ int r; PF_DUMP(0); PF_MARK(8); r = sc_melee(m, x, y); PF_MARK(9); PF_DUMP(4); pf_calls[4]++; return r; }
static int pf_puerta(int m, int x, int y)
{ int r; PF_DUMP(0); PF_MARK(10); r = sc_abrir_puerta(m, x, y); PF_MARK(11); PF_DUMP(5); pf_calls[5]++; return r; }
static int pf_fin_turno(void)
{ int r; PF_DUMP(0); PF_MARK(2); r = sc_fin_turno(); PF_MARK(3); PF_DUMP(1); pf_calls[1]++; return r; }
#define sc_mover(a, b, c) pf_mover(a, b, c)
#define sc_disparar(a, b, c) pf_disparar(a, b, c)
#define sc_melee(a, b, c) pf_melee(a, b, c)
#define sc_abrir_puerta(a, b, c) pf_puerta(a, b, c)
#define sc_fin_turno() pf_fin_turno()
#define main juego_main
#include "test_juego.c"
#undef main

int main(void)
{
    int inv, ng, mis, n, g;
    sc_run a;
    FILE *f;
    static const int MIS[3] = { 0, 4, 9 }, NG[3] = { 1, 3, 3 };
    n = PERF_N;
    if (sc_campana_defecto()) return 99;               /* la campana clasica la deja `make campana` en build/final/ */
#ifndef PERF_QL
    if (getenv("PERF_GAMES")) n = atoi(getenv("PERF_GAMES"));
#endif
#ifdef PERF_QL
    pf_base((void *)juego_main);
    f = fopen("flp2_perf_txt", "w");
#else
    f = stdout;
#endif
    if (!f) return 1;
    PF_DUMP(0);
    for (g = 0; g < n && g < 3; g++) {
        mis = MIS[g]; ng = NG[g];
        sc_rng_seed(777 + mis);
        a = jugar(mis, ng, 1000 + mis * 10 + ng, &inv);
        fprintf(f, "game M%d g=%d fin=%d turno=%d vivos=%d hash=%08lX inv=%d\n", mis + 1, ng, a.fin, a.turno, a.marinos_vivos, (unsigned long)a.hash, inv);
    }
    fprintf(f, "calls fin_turno=%ld mover=%ld disparar=%ld melee=%ld puerta=%ld fallos=%d\n", pf_calls[1], pf_calls[2], pf_calls[3], pf_calls[4], pf_calls[5], fallos);
    fprintf(f, "fin\n");
    if (f != stdout) fclose(f);
    return fallos ? 1 : 0;
}

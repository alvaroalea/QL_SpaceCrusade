/* test_snd.c - PC: reproduce con hal_snd.c cada flujo de sonido_bin/musica_bin y vuelca el estado de los 14 registros tras cada cuadro
 * (lineas "S <flujo> <cuadro> r0..r13 en hex") a la salida; tests/snd_oracle.py las compara con los .psg originales.
 * Uso: test_snd DIR_SCS1 > traza.txt (DIR con sonido_bin y musica_bin) */
#include <stdio.h>
#include <string.h>
#include "hal.h"
extern unsigned char hal_snd_pc_log[65536L][2];
extern long hal_snd_pc_n;
extern void hal_snd_pc_tick(void);

static void run(const char *name, int id, int frames)
{
    unsigned char st[14];
    int f, r;
    long i;
    memset(st, 0, sizeof st); st[7] = 0x3F;
    hal_snd_stop();
    hal_snd_pc_n = 0;
    hal_snd_play(id);
    for (f = 0; f < frames; f++) {
        hal_snd_pc_tick();
        for (i = 0; i < hal_snd_pc_n; i++) st[hal_snd_pc_log[i][0]] = hal_snd_pc_log[i][1];
        hal_snd_pc_n = 0;
        printf("S %s %d", name, f);
        for (r = 0; r < 14; r++) printf(" %02X", st[r]);
        printf("\n");
    }
}

int main(int argc, char **argv)
{
    char a[200], b[200], nm[16];
    int i;
    int n[25] = { 5, 9, 5, 5, 11, 12, 29, 29, 29, 43, 122, 163, 4, 29, 15, 17, 71, 11, 29, 84, 29, 56, 12, 17, 163 };
    if (argc < 2) return 2;
    sprintf(a, "%s/sonido_bin", argv[1]); sprintf(b, "%s/musica_bin", argv[1]);
    if (hal_snd_init(a, b) != 0) { fprintf(stderr, "init fallo\n"); return 1; }
    for (i = 0; i < 25; i++) { sprintf(nm, "sfx%d", i); run(nm, i, n[i]); }
    run("musica", HAL_SND_MUSICA, 9990 + 3);          /* 9990 cuadros + bucle */
    hal_snd_fin();
    return 0;
}

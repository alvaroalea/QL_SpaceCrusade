/* hal_snd.c - sonido de Space Crusade QL (T015, contrato C6). Reproduce los volcados de registros del AY del Spectrum, ya convertidos
 * offline a formato SCS1 (tools/gen_snd.py, ver su cabecera) y reescalados al reloj de la QSound (750 kHz).
 * QL (-DPLAT_QL -DHAL_SND): placa por psg_search() de qlsound (src/lib/qlsound); solo se usa con reloj 750 kHz (QSound, PiStorm);
 *   sin placa = silencio sin error. El cuadro se reproduce en una tarea de 50 Hz (psg_irq_on): el codigo de tick no llama al sistema,
 *   a la libreria de C ni multiplica. Datos: efectos (sonido_bin, residentes ~3 KB) y musica del titulo (musica_bin ~52 KB, solo en memoria
 *   mientras suena).
 * PC (-DPLAT_PC -DHAL_SND): sin chip; los registros escritos se guardan en hal_snd_pc_log para las pruebas (tests/test_snd.c) y
 *   hal_snd_pc_tick() avanza un cuadro.
 * El programa principal y la tarea se sincronizan solo con snd_req (la tarea lo consume al empezar el cuadro). */
#ifdef HAL_SND
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hal.h"
#ifdef PLAT_QL
#include "psg.h"
#include "psg_irq.h"
#endif

#define SND_NREG 14
#define SND_MAX_SFX 25
#define SND_QCLK 750000UL

typedef void (*snd_wr_t)(int reg, int val);

static const u8 *snd_p;                          /* siguiente cuadro del flujo en curso (0 = nada) */
static const u8 *snd_start;
static int snd_loop, snd_empty;
static volatile int snd_req;                     /* 0 nada; 1 = arrancar (snd_rp, snd_rl); 2 = parar */
static const u8 *snd_rp;
static int snd_rl;
static snd_wr_t snd_wr;

static u8 *sfx_buf;                              /* sonido_bin completo */
static u8 *mus_buf;                              /* musica_bin completo (solo mientras suena) */
static int snd_on;                               /* hay salida de sonido */
static char sfx_name[96], mus_name[96];
static int mus_playing;

static void snd_silence(void)
{
    int r;
    for (r = 0; r < SND_NREG; r++) snd_wr(r, r == 7 ? 0x3F : 0);
}

/* Un cuadro. Sin libreria, sin multiplicar ni dividir: vale desde la interrupcion. */
static void snd_tick(void)
{
    const u8 *p;
    int m1, m2, r, k;
    if (snd_req) {
        int rq = snd_req;
        snd_req = 0;
        snd_silence();
        snd_empty = 0;
        if (rq == 1) { snd_p = snd_rp; snd_start = snd_rp; snd_loop = snd_rl; } else snd_p = 0;
    }
    p = snd_p;
    if (!p) return;
    if (snd_empty) { snd_empty--; return; }
    m1 = *p++;
    if (m1 == 0) {
        k = *p++;
        if (k) { snd_empty = k - 1; snd_p = p; return; }
        snd_silence();                           /* fin del flujo */
        snd_p = snd_loop ? snd_start : 0;
        return;
    }
    m2 = 0;
    if (m1 & 0x80) m2 = *p++;
    for (r = 0, k = 1; r < 7; r++, k <<= 1)
        if (m1 & k) snd_wr(r, *p++);
    for (r = 7, k = 1; r < 14; r++, k <<= 1)
        if (m2 & k) snd_wr(r, *p++);
    snd_p = p;
}

static u8 *snd_load(const char *name)
{
    FILE *f;
    u8 *b;
    long n;
    if (!name[0]) return 0;
    f = fopen(name, "rb");
    if (!f) return 0;
    fseek(f, 0L, SEEK_END); n = ftell(f); fseek(f, 0L, SEEK_SET);
    b = (n > 16L) ? (u8 *)malloc((size_t)n) : 0;
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = 0; }
    fclose(f);
    if (b && memcmp(b, "SCS1", 4) != 0) { free(b); b = 0; }
    return b;
}

/* flujo i del fichero (NULL si no existe) */
static const u8 *snd_stream(const u8 *b, int i)
{
    int n = (b[4] << 8) | b[5];
    const u8 *t;
    if (i < 0 || i >= n) return 0;
    t = b + 8 + 4 * i;
    return b + (((u32)t[0] << 24) | ((u32)t[1] << 16) | ((u32)t[2] << 8) | t[3]);
}

#ifdef PLAT_QL
static const psg_desc_t *snd_d;
static int snd_irq;
static void snd_wr_ql(int reg, int val) { snd_d->write(snd_d, reg, val); }
static void snd_wait(void)                       /* espera a que la tarea atienda la peticion (max. 4 cuadros) */
{
    u32 t = hal_ticks() + 4UL;
    while (snd_req && hal_ticks() < t) { }
}
#else
unsigned char hal_snd_pc_log[65536L][2];         /* (reg, valor) de cada escritura, en orden */
long hal_snd_pc_n;
static void snd_wr_pc(int reg, int val)
{
    if (hal_snd_pc_n < 65536L) { hal_snd_pc_log[hal_snd_pc_n][0] = (unsigned char)reg; hal_snd_pc_log[hal_snd_pc_n][1] = (unsigned char)val; hal_snd_pc_n++; }
}
void hal_snd_pc_tick(void) { snd_tick(); }
static void snd_wait(void) { snd_tick(); }       /* sin tarea: atiende la peticion aqui */
#endif

int hal_snd_init(const char *sfx_file, const char *mus_file)
{
    strncpy(sfx_name, sfx_file, sizeof sfx_name - 1); sfx_name[sizeof sfx_name - 1] = 0;
    strncpy(mus_name, mus_file, sizeof mus_name - 1); mus_name[sizeof mus_name - 1] = 0;
    if (snd_on) return 0;
#ifdef PLAT_QL
    snd_d = psg_search();
    if (!snd_d || snd_d->clock != SND_QCLK) { snd_d = 0; return -1; }      /* sin placa (o reloj distinto: los datos son para 750 kHz) */
    snd_wr = snd_wr_ql;
    snd_silence();
    sfx_buf = snd_load(sfx_name);
    snd_on = 1;
    psg_irq_on(snd_tick); snd_irq = 1;
#else
    snd_wr = snd_wr_pc;
    sfx_buf = snd_load(sfx_name);
    snd_on = 1;
#endif
    return sfx_buf ? 0 : -2;
}

void hal_snd_stop(void)
{
    if (!snd_on) return;
    snd_req = 2;
    snd_wait();
    if (mus_buf) { free(mus_buf); mus_buf = 0; }
    mus_playing = 0;
}

void hal_snd_play(int id)
{
    const u8 *s;
    if (!snd_on) return;
    if (id == HAL_SND_MUSICA) {
        if (mus_playing) return;
        hal_snd_stop();
        mus_buf = snd_load(mus_name);
        if (!mus_buf) return;
        snd_rp = snd_stream(mus_buf, 0); snd_rl = 1; snd_req = 1; mus_playing = 1;
        return;
    }
    if (!sfx_buf || id < 0 || id >= SND_MAX_SFX) return;
    if (mus_playing) hal_snd_stop();
    s = snd_stream(sfx_buf, id);
    if (!s) return;
    snd_rp = s; snd_rl = 0; snd_req = 1;
}

void hal_snd_fin(void)
{
    if (!snd_on) return;
    snd_on = 0;
#ifdef PLAT_QL
    if (snd_irq) { psg_irq_off(); snd_irq = 0; }   /* la tarea esta en nuestro codigo: fuera antes de salir */
    snd_silence();
    snd_d = 0;
#endif
    snd_p = 0;
    if (mus_buf) { free(mus_buf); mus_buf = 0; }
    if (sfx_buf) { free(sfx_buf); sfx_buf = 0; }
    mus_playing = 0;
}
#endif

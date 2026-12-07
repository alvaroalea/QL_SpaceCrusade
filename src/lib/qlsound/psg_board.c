/*
 * psg_board.c -- deteccion de la placa PSG y writers por placa (api_sound, secciones 2 y 5).
 *
 * Solo la deteccion (bajo PLAT_QL) lee direcciones fijas del QL; en PC psg_search() devuelve NULL. Los writers son base-relativos y se
 * prueban en PC contra memoria simulada (tests/psg_test.c).
 * Fuentes: tabla de la seccion 2 del documento (codigo de Marble Madness QL) y, para la QSound, docs/qsound_detection.md de QL_XCom
 * (que sustituye a la regla simplificada del documento: SV.AYJMP + RAMTOP). Contrastar todo en hardware real.
 *
 * Base de las variables del sistema: se pide al sistema con MT.INF (mt_inf de la biblioteca de c68), porque no siempre esta en $28000
 * (Minerva arrancada con F3/F4 la mueve a $30000). Si falla, 0x28000. -DPSG_SYSVARS_FN=f la sustituye por una funcion propia.
 */
#include "psg.h"

#ifdef PLAT_QL
#ifdef PSG_SYSVARS_FN
extern long PSG_SYSVARS_FN(void);
#define PSG_SYSVARS() PSG_SYSVARS_FN()
#else
#include <qdos.h>
static long psg_sysvars(void)
{
    char *sv = 0;
    long ver;

    mt_inf(&sv, &ver);
    return sv ? (long)sv : 0x28000L;
}
#define PSG_SYSVARS() psg_sysvars()
#endif
#define SV_RAMT  0x74L                      /* RAMTOP */
#define SV_AYJMP 0x164L                     /* lo deja la ROM de la QSound */

#endif

#define QLION_SIGN   0x80001EL              /* identidad: palabra "L0" ($4C30) o "N1".."N3" ($4E31..33), leida por bytes */
#define PISTORM_BASE 0x1C140L               /* seleccion en +0, dato en +1 */
#define PISTORM_SIGN 0x1C0C8L               /* larga "QLPS" */
#define QIMSI_BASE   0x1C440L               /* registro n en +4n */
#define QIMSI_SIGN   0x1C000L               /* byte = 2, estable */

/* QLiont / core Next QL: el AY esta mapeado en memoria, SIN PIA: el registro se escribe en $80002A y el dato en $800028 (2 accesos por
 * registro; mapa de QL_Mac/src/drivers/s_qliont.c, sin probar en hardware). base = $800028: dato en +0, registro en +2. Reloj fijo 2,5 MHz.
 * -DPSG_QLION_LEGACY usa en su lugar la secuencia de 8 accesos del documento (codigo de Marble Madness): latch 5,5,0 y valor 4,4,0
 * sobre el control en +2. */
#define QLION_BASE   0x800028L

/* ---- writers (base-relativos: compilan en PC para probarlos contra memoria simulada) ---- */
static void w_qsound(const psg_desc_t *d, int reg, int val)
{
    volatile psg_u8 *p = d->base;

    p[0] = (psg_u8)reg;                     /* registro al puerto A */
    p[2] = 0x0F;                            /* BC1 = BDIR = 1: fija la direccion */
    p[2] = 0x0A;                            /* inactivo */
    p[0] = (psg_u8)val;
    p[2] = 0x0E;                            /* BDIR = 1: escribe el dato */
    p[2] = 0x0A;
}

static void w_qimsi(const psg_desc_t *d, int reg, int val)
{
    d->base[reg << 2] = (psg_u8)val;        /* 1 acceso */
}

static void w_pistorm(const psg_desc_t *d, int reg, int val)
{
    volatile psg_u8 *p = d->base;

    p[0] = (psg_u8)reg;
    p[1] = (psg_u8)val;
}

#ifndef PSG_QLION_LEGACY
static void w_qlion(const psg_desc_t *d, int reg, int val)
{
    volatile psg_u8 *p = d->base;

    p[2] = (psg_u8)reg;                     /* $80002A: registro elegido */
    p[0] = (psg_u8)val;                     /* $800028: dato */
}
#else
static void w_qlion(const psg_desc_t *d, int reg, int val)
{
    volatile psg_u8 *p = d->base;

    p[0] = (psg_u8)reg;                     /* latch: 5, 5, 0 */
    p[2] = 5; p[2] = 5; p[2] = 0;
    p[0] = (psg_u8)val;                     /* valor: 4, 4, 0 */
    p[2] = 4; p[2] = 4; p[2] = 0;
}
#endif

static void w_none(const psg_desc_t *d, int reg, int val)
{
    (void)d; (void)reg; (void)val;
}

psg_u32 psg_board_clock(int id)
{
    switch (id) {
    case PSG_ID_QSOUND: case PSG_ID_PISTORM: return PSG_CLOCK_QSOUND;
    case PSG_ID_QIMSI: return PSG_CLOCK_QIMSI;
    case PSG_ID_QLION: return PSG_CLOCK_QLION;
    default: return 0;
    }
}

void psg_desc_make(psg_desc_t *d, int id, psg_u32 clock, volatile psg_u8 *base)
{
    d->id = id;
    d->clock = clock ? clock : psg_board_clock(id);     /* 0 = el de la placa; QSound en otras placas: 2000000 */
    d->base = base;
    d->write = w_none;
    switch (id) {
    case PSG_ID_QSOUND:  d->write = w_qsound; break;
    case PSG_ID_QIMSI:   d->write = w_qimsi;   if (!base) d->base = (volatile psg_u8 *)QIMSI_BASE;   break;
    case PSG_ID_PISTORM: d->write = w_pistorm; if (!base) d->base = (volatile psg_u8 *)PISTORM_BASE; break;
    case PSG_ID_QLION:   d->write = w_qlion;   if (!base) d->base = (volatile psg_u8 *)QLION_BASE;   break;
    default: break;
    }
}

/* ---- deteccion ---- */
#ifdef PLAT_QL
static int sig_qsound(long a)               /* cabecera de ROM de expansion $4AFB0001 en el byte 0 y "QSound" (sin mayusculas) entre el 8 y el 44 */
{
    static const char cad[6] = { 'q', 's', 'o', 'u', 'n', 'd' };
    const volatile psg_u8 *b = (const volatile psg_u8 *)a;
    int i, j;

    if (b[0] != 0x4A || b[1] != 0xFB || b[2] != 0x00 || b[3] != 0x01) return 0;
    for (i = 8; i <= 44; i++) {
        for (j = 0; j < 6 && (b[i + j] | 0x20) == cad[j]; j++) { }
        if (j == 6) return 1;
    }
    return 0;
}

/* Base del bloque de 16 KB de la QSound (el PIA esta en +$2000), o 0. Primero SV.AYJMP (v1.32: la rutina dentro de la ROM; v1.94:
 * bloque de RAM que empieza por JMP abs.L a la ROM) con mascara de 16 KB; si no sirve, barrido: $10000, $14000 y desde RAMTOP hasta
 * RAMTOP + 256 KB o el limite fisico (1, 2, 4 u 8 MB), sin dar la vuelta. */
static long find_qsound(void)
{
    long ramtop = *(const volatile long *)(PSG_SYSVARS() + SV_RAMT);
    long x = *(const volatile long *)(PSG_SYSVARS() + SV_AYJMP);
    long a = x, lim, phys;

    if (x >= 0x20000L) {                    /* en RAM: v1.94 */
        const volatile psg_u8 *b = (const volatile psg_u8 *)x;

        if (b[0] == 0x4E && b[1] == 0xF9)
            a = ((long)b[2] << 24) | ((long)b[3] << 16) | ((long)b[4] << 8) | (long)b[5];
    }
    a &= ~0x3FFFL;
    if (a && sig_qsound(a)) return a;

    for (phys = 0x100000L; phys < ramtop && phys < 0x800000L; phys <<= 1) { }
    lim = ramtop + 0x40000L;
    if (lim > phys) lim = phys;
    if (sig_qsound(0x10000L)) return 0x10000L;
    if (sig_qsound(0x14000L)) return 0x14000L;
    for (a = (ramtop + 0x3FFFL) & ~0x3FFFL; a < lim; a += 0x4000L)
        if (sig_qsound(a)) return a;
    return 0;
}
#endif

const psg_desc_t *psg_search(void)
{
#ifdef PLAT_QL
    static psg_desc_t found;
    long a;
    int i;

    /* QLiont / Next: identidad en $80001E/$80001F ("L0" = $4C30, "N1".."N3" = $4E31..33). Se lee por bytes; en un 68008 (bus de 20 bits)
     * la lectura cae en la ROM y no coincide. La QLiont va a 2,5 MHz sin PIA (writer directo); el core Next se supone igual. */
    {
        unsigned h = *(const volatile psg_u8 *)QLION_SIGN, l = *(const volatile psg_u8 *)(QLION_SIGN + 1);

        if ((h == 0x4C && l == 0x30) || (h == 0x4E && l >= 0x31 && l <= 0x33)) {
            psg_desc_make(&found, PSG_ID_QLION, 0, 0);
            return &found;
        }
    }
    if (*(const volatile psg_u32 *)PISTORM_SIGN == 0x514C5053UL) {      /* "QLPS" */
        psg_desc_make(&found, PSG_ID_PISTORM, 0, 0);
        return &found;
    }
    a = find_qsound();
    if (a) {
        psg_desc_make(&found, PSG_ID_QSOUND, 0, (volatile psg_u8 *)(a + 0x2000L));
        return &found;
    }
    for (i = 0; i < 8 && *(const volatile psg_u8 *)QIMSI_SIGN == 2; i++) { }      /* 8 lecturas seguidas */
    if (i == 8) {
        psg_desc_make(&found, PSG_ID_QIMSI, 0, 0);
        return &found;
    }
#endif
    return 0;
}

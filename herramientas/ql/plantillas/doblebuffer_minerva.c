/* Extracto de QL_SCUMM/src/game3.c: doble buffer con Minerva (F3/F4). Detecta por la direccion de las variables del sistema (>= $30000), alterna con el bit 7 de $18063 y guarda el valor en SV_MCSTA (sysv[0x34]) para que el sistema no lo pise. Fuera de la plantilla: u8, sysv (= MT.INF A0), screen_flip. */
/* prueba en un QL sin segunda pantalla (sQLux no la emula): dos buffers de memoria y al voltear se copia el visible a $20000 */
static u8 *sim0, *sim1;
#define SCR0        sim0
#define SCR1        sim1
#else
#define SCR0        ((u8 *)0x20000L)
#define SCR1        ((u8 *)0x28000L)             /* segunda pantalla de Minerva (arranque con F3/F4): doble buffer */
#endif
#define SCR         scr_back                     /* donde se pinta; el puntero va en scr_front (lo que se ve) */

    scr_back = scr_front = SCR0;
    memset(SCR0, 0, 32768L);
#ifndef NODBUF
    if ((long)sysv >= 0x30000L) {                /* Minerva con dos pantallas: las variables del sistema se van a $30000 */
        dbuf = 1;
        memset(SCR1, 0, 32768L);
        scr_back = SCR1;
    }
#endif
#endif
}

/* escribe en el hardware la pantalla que se ve (bit 7 de $18063; sv_mcsta lo guarda el sistema, que lo vuelve a escribir) */
static void screen_show(u8 *scr)
{
#ifdef DBUF_SIM
    memcpy((u8 *)0x20000L, scr, 32768L);
#else
    u8 v = (u8)((sysv[0x34] & 0x7F) | (scr == SCR1 ? 0x80 : 0));

    sysv[0x34] = (char)v;
    *(volatile u8 *)0x18063L = v;
#endif
}

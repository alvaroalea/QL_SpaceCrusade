/*
 * psg_irq.h -- gancho OPCIONAL a la interrupcion de 50 Hz del QL (src/psg_irq.s, as68). Solo para el QL con QDOS.
 *
 *   psg_init(d); psg_play(song, 1);
 *   psg_irq_on(psg_tick);        psg_tick() se llama solo, 50 veces por segundo (MT.LPOLL)
 *   ...
 *   psg_irq_off();               SIEMPRE antes de salir (si no, QDOS seguiria llamando a codigo que ya no existe)
 *   psg_stop();
 *
 * fn corre en modo supervisor con una pila propia de 2 KB y todos los registros guardados: no puede llamar al sistema operativo ni
 * a la biblioteca de C. Puedes enganchar otra funcion tuya (que llame a psg_tick) en lugar de psg_tick. Un solo gancho por programa.
 * Si el programa ya tiene su propio gancho de 50 Hz (p. ej. QL_SCUMM, QL_XCom), llama a psg_tick() desde el y no uses este.
 */
#ifndef PSG_IRQ_H
#define PSG_IRQ_H

void psg_irq_on(void (*fn)(void));   /* engancha fn; si ya hay gancho, solo cambia fn */
void psg_irq_off(void);              /* lo quita (no hace nada si no hay) */

#endif

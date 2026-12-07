/*
 * psg.h -- api_sound: motor de musica de 3 canales para PSG tipo AY-3-8910 en Sinclair QL (68000/68008).
 * Libreria para incluir en otros programas: psg_board.c (deteccion de placa y writers) y psg_play.c (player en C).
 * Sigue "api_sound - API de sonido para juegos en Sinclair QL.md" (secciones 2, 5-9). C89 estricto (xtc68/qcc: int = 4 bytes).
 *
 *   const psg_desc_t *d = psg_search();   placa detectada, o NULL si no hay PSG
 *   if (d) { psg_init(d); psg_play(song, 1); }
 *   psg_tick();                           50/60 Hz: interrupcion o bucle del juego (el API no se apropia de la interrupcion)
 *   psg_pause(PSG_MUTE); ...; psg_resume();
 *
 * Supuestos propios (spec en BORRADOR o PENDIENTE), todos marcados "SUPUESTO" en el codigo:
 *   - Formato de cancion y macros de instrumento: ver mas abajo.
 *   - Volumen = macro - (15 - VOLMAX) - fade, saturado a 0 (resta saturada, sin multiplicar).
 *   - psg_play(song, loop = 0): un JMP del stream se trata como STOP; con loop = 1 se respeta.
 *   - Writer en C: void w(const psg_desc_t *, int reg, int val) (en vez de d0/d2 de la ABI de ensamblador).
 */
#ifndef PSG_H
#define PSG_H

typedef unsigned char  psg_u8;
typedef signed char    psg_s8;
typedef unsigned short psg_u16;
#if defined(__LP64__)                       /* herramientas de PC de 64 bits */
typedef unsigned int   psg_u32;
#else                                       /* C68: long = 32 bits */
typedef unsigned long  psg_u32;
#endif

/* ---- configuracion de compilacion ---- */
#ifndef PSG_RES
#define PSG_RES 4                           /* pasos por semitono (1, 2, 4 u 8); la cabecera de la cancion lo repite */
#endif
#ifndef PSG_OPT_NOISE
#define PSG_OPT_NOISE 1                     /* compilar ruido (R6 y bit de ruido del mezclador) */
#endif
#ifndef PSG_OPT_ENV
#define PSG_OPT_ENV 1                       /* compilar envolvente hardware relativa al tono (R11-R13) */
#endif
#define PSG_NOTES 96                        /* notas 0..95; nota 0 = do de 32,70 Hz, nota 45 = la de 440 Hz */
#define PSG_TABLE_LEN (PSG_NOTES * PSG_RES) /* palabras de la tabla de periodos */

/* ---- placas (seccion 2) ---- */
enum { PSG_ID_NONE = 0, PSG_ID_QLION, PSG_ID_PISTORM, PSG_ID_QSOUND, PSG_ID_QIMSI, PSG_ID_USER };

/* reloj por defecto de cada placa; el reloj no se puede medir: sale de la placa o de quien llama a psg_desc_make */
#define PSG_CLOCK_QSOUND 750000UL           /* QSound (y PiStorm); con 2 MHz en otras placas: psg_desc_make(.., 2000000UL, ..) */
#define PSG_CLOCK_QIMSI  2000000UL
#define PSG_CLOCK_QLION  2500000UL          /* QLiont y core Next QL: fijo */

struct psg_desc;
typedef void (*psg_writer_t)(const struct psg_desc *d, int reg, int val);   /* escribe UN registro (0..13) */

typedef struct psg_desc {
    int            id;                      /* PSG_ID_* */
    psg_u32        clock;                   /* Hz del PSG: 750000, 2000000, 2500000...; no se puede medir, sale de la placa */
    psg_writer_t   write;
    volatile psg_u8 *base;                  /* direccion de E/S de la placa (QSound: PIA; otras: fija) */
} psg_desc_t;

/* Detecta la placa solo con lecturas, en el orden QLion/Next, PiStorm, QSound, QIMSI Gold; NULL si no hay PSG o fuera del QL.
 * El descriptor es estatico (no hay que liberarlo). Sondea solo las direcciones documentadas. */
const psg_desc_t *psg_search(void);

psg_u32 psg_board_clock(int id);            /* reloj por defecto de la placa (0 si no es una placa) */

/* Descriptor a mano (clock = 0: el de la placa) (forzar placa o reloj, como Deteccion=Siempre). id = PSG_ID_QLION..QIMSI usa el writer de esa placa (base = NULL: la fija de la placa;
 * QSound exige base = direccion del PIA, bloque + $2000; QLiont: base = $800028). Para otro writer (PC, pruebas): id = PSG_ID_USER y d->write a mano. */
void psg_desc_make(psg_desc_t *d, int id, psg_u32 clock, volatile psg_u8 *base);

/* ---- API (seccion 9) ---- */
enum { PSG_HOLD = 0, PSG_MUTE = 1 };

int  psg_init(const psg_desc_t *d);         /* 0 ok; calcula tablas de periodo y ruido para d->clock y deja el chip en silencio */
int  psg_play(const unsigned char *song, int loop);   /* 0 ok; -1 cabecera invalida, RES distinto o usa lo que no se compilo */
void psg_stop(void);
void psg_pause(int mode);                   /* PSG_HOLD o PSG_MUTE */
void psg_resume(void);
void psg_tick(void);                        /* no llama al sistema operativo; solo toca el chip por el writer */
void psg_fade(int speed);                   /* baja el volumen un paso cada `speed` ticks hasta callar y parar; 0 = cancela el fade */
int  psg_mark(void);                        /* ultimo MARK n ejecutado (0..255) o -1 si ninguno */
int  psg_playing(void);                     /* 1 si hay cancion en marcha (aunque este en pausa) */
int  psg_sfx(const unsigned char *sfx, int loop);   /* efecto: el flujo A de una cancion PSG1 suena en el canal C (la musica no debe usarlo); 0 ok. loop = 1 respeta el JMP */
void psg_sfx_stop(void);
int  psg_sfx_playing(void);                 /* 1 si hay un efecto sonando */

/* tabla de periodos (solo lectura): para pruebas contra el oraculo */
const psg_u16 *psg_period_table(void);      /* PSG_TABLE_LEN palabras */
unsigned psg_noise_period(int n);           /* periodo de ruido (0..31) ya escalado al reloj */

/* ==========================================================================
 * FORMATO DE CANCION (todo en bytes; los valores de 16 bits van big-endian y se leen byte a byte; offsets desde el inicio)
 *   +0  "PSG1"            +4 version (1)   +5 RES   +6 flags (PSG_F_*)   +7 ticks/s (informativo)
 *   +8  off16 flujo A  +10 off16 flujo B  +12 off16 flujo C  +14 off16 tabla de instrumentos     (16 bytes)
 * Tabla de instrumentos: 64 off16 (puede acortarse: solo hay que tener los usados) -> registro de instrumento:
 *   [0] dlen (bytes de datos)  [1] ls  [2] le  (desplazamientos en los datos; ls < le = bucle de sustain; ls == le = sin bucle)
 *   datos: entradas de longitud variable, una por tick
 *     base: bits 0-3 volumen, bit4 envolvente (el volumen del canal pasa a modo envolvente), bit5 tono, bit6 ruido, bit7 hay extras
 *     extras (si bit7): byte ext con bits 0 = pitch (s8, en 1/RES de semitono), 1 = ruido (byte, 5 bits), 2 = env (byte: forma 0-3 en
 *       bits 0-3, desplazamiento k 0-7 en bits 4-6, bit 7 = disparar R13 en este tick); los bytes siguen en ese orden
 *   Mientras la nota esta viva y hay bucle, al llegar a le se vuelve a ls. Al soltar (silencio) se salta a le (si hay bucle y se esta
 *   antes). Al acabar los datos el canal calla. Una nota nueva reinicia la macro.
 * Flujo de cada canal:
 *   $00-$5F nota  $60 silencio  $61 mantener  $80-$BF duracion (op-$80)+1  $C0-$FF instrumento (op-$C0)
 *   $62 CALL off16  $63 RET  $64 JMP off16  $65 LOOP n  $66 ENDLOOP  $67 STOP  $68 TRANSP s8 (en pasos de 1/RES de semitono, no en semitonos: asi un modulo con la tabla desafinada se lleva a su tono real)  $69 VOLMAX n  $6A MARK n  $6B DUR16 hi lo
 *   Pila compartida de 4 niveles (CALL y LOOP). Resto de opcodes reservados (se ignoran sin argumentos).
 * ========================================================================== */
#define PSG_F_NOISE 1
#define PSG_F_VIB   2                       /* reservado: SLIDE/vibrato aun sin definir */
#define PSG_F_ENV   4
#define PSG_F_LOOP  8                       /* informativo: la cancion o el efecto acaba en JMP (hay que tocarlo con loop = 1); el player no lo mira */

#define PSG_OP_REST 0x60
#define PSG_OP_HOLD 0x61
#define PSG_OP_CALL 0x62
#define PSG_OP_RET  0x63
#define PSG_OP_JMP  0x64
#define PSG_OP_LOOP 0x65
#define PSG_OP_ENDLOOP 0x66
#define PSG_OP_STOP 0x67
#define PSG_OP_TRANSP 0x68
#define PSG_OP_VOLMAX 0x69
#define PSG_OP_MARK 0x6A
#define PSG_OP_DUR16 0x6B
#define PSG_DUR(n)  (0x80 + (n) - 1)        /* n = 1..64 */
#define PSG_INS(n)  (0xC0 + (n))            /* n = 0..63 */

#define PSG_E_VOL(v)   (v)
#define PSG_E_ENV      0x10
#define PSG_E_TONE     0x20
#define PSG_E_NOISE    0x40
#define PSG_E_EXT      0x80
#define PSG_X_PITCH    1
#define PSG_X_NOISE    2
#define PSG_X_ENV      4

#endif

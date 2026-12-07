/* sc_grupos.h - grupos de marinos, entidades (aliens/objetos) y despliegue.
 * Las estructuras son logicas (NO byte-exactas con el Z80: la disposicion de
 * marinos no esta cerrada en el analisis, 04 §6). Entidad = 16 B (15 + pad). */
#ifndef SC_GRUPOS_H
#define SC_GRUPOS_H
#include "types.h"

#define SC_MAX_ENT        64
#define SC_ENT_LIBRE      0xFF   /* valor de oculta (+8) = hueco libre */
#define SC_NUM_GRUPOS     3
#define SC_MARINOS_GRUPO  5      /* comandante + 4 marinos */
#define SC_NUM_CONTADORES 10
#define SC_TIPOS_ALIEN    8

/* tipos de alien (04 §4) */
#define SC_ALIEN_GRETCHIN 1
#define SC_ALIEN_ORK      2
#define SC_ALIEN_ABSORB   3
#define SC_ALIEN_MCAOS    4
#define SC_ALIEN_CCAOS    5
#define SC_ALIEN_ANDROIDE 6
#define SC_ALIEN_ACORAZ   7
#define SC_ENT_MARCADOR   9

typedef struct {
    u8 x, y;        /* +0,+1 */
    u8 orient;      /* +2 1..5 */
    u8 flags;       /* +3 */
    u8 estado;      /* +4 1 = activa */
    u8 r5, r6, r7;  /* +5..+7 (?) */
    u8 oculta;      /* +8 bit7 = oculta; 0xFF = hueco libre */
    u8 tipo;        /* +9 */
    u8 indice;      /* +A */
    u8 pv;          /* +B */
    u8 activo;      /* +C */
    u8 rd;          /* +D */
    u8 visible;     /* +E bit7 = visible */
    u8 pad;         /* 0x11..0x13 = marine renegado (mision 2 con 1 solo capitulo: los 5 Marinos/Comandante del Caos fijos que controla la IA); se dibuja en 3D con los sprites del capitulo 1..3 que sc_juego_iniciar elige entre los otros dos; solo cambia el dibujo 3D */
} sc_entidad;

typedef struct {
    u8 x, y;
    u8 arma;        /* 0..9 */
    u8 equipo;
    u8 rango;
    u8 activo;      /* 1 = en juego */
    u8 fuera;       /* 1 = fuera de juego (muerto) */
    u8 comandante;
    u8 averia;      /* bit0 malfunc., bit1 arma interferida, bit2 sin municion */
    u8 pad[3];
} sc_marino;

/* Cartas de equipo: una mascara de bit por carta (bit k = carta +0x1E+k), para combinarlas con | y comprobarlas con &. Dibujo y nombre: app_cartas.c */
#define SC_EQ_REL1       0x0001u   /* +0x1E relanzar un dado con el arma sc_cartas.arma_rel[0] */
#define SC_EQ_REL2       0x0002u   /* +0x1F idem arma_rel[1] */
#define SC_EQ_GRANADA    0x0004u   /* +0x20 Granada Cegadora: los aliens NO atacan al grupo hasta su proximo turno (se gasta) */
#define SC_EQ_PISTOLA    0x0008u   /* +0x21 Pistola Bolter: +1 dado ligero a los marinos con bolter (arma 1) (pasivo) */
#define SC_EQ_BOMBA      0x0010u   /* +0x22 Bomba de Fusion: +2 dados pesados en los cuerpo a cuerpo (ataca o defiende) del marino elegido hasta el fin del turno (se muestra en el panel de estado) */
#define SC_EQ_BRAZO      0x0020u   /* +0x23 BA Brazo Bionico: el comandante relanza un dado en combate cuerpo a cuerpo */
#define SC_EQ_ESPADA     0x0040u   /* +0x24 BA Espada de Asalto: cuerpo a cuerpo en 8 direcciones (armas >= 7) */
#define SC_EQ_CAMPO      0x0080u   /* +0x25 BA Campo de Fuerza: armadura 3 del comandante */
#define SC_EQ_OJO        0x0100u   /* +0x26 IF Ojo Bionico: relanzado del comandante al disparar */
#define SC_EQ_ANTIGRAV   0x0200u   /* +0x27 IF Antigrav: movimiento 6 para todos */
#define SC_EQ_COMBINADA  0x0400u   /* +0x28 IF Arma Combinada: el comandante con el arma 9 (bolter pesado) elige al disparar entre ella y la pistola de plasma */
#define SC_EQ_BIOESCAN   0x0800u   /* +0x29 UM Bio-Escaner: antes de elegir marino, revela hasta 3 blips por turno */
#define SC_EQ_DIGITAL    0x1000u   /* +0x2A UM Arma Digital: relanzado del comandante al disparar */
#define SC_EQ_KIT        0x2000u   /* +0x2B UM Kit Medico: cura al comandante a vida 6 (se gasta) */
#define SC_EQ_N          14        /* numero de cartas (bits 0..13) */
/* baraja de cada capitulo: las 5 comunes + 3 propias */
#define SC_EQ_COMUNES    (SC_EQ_REL1 | SC_EQ_REL2 | SC_EQ_GRANADA | SC_EQ_PISTOLA | SC_EQ_BOMBA)
#define SC_EQ_BARAJA_BA  (SC_EQ_COMUNES | SC_EQ_BRAZO | SC_EQ_ESPADA | SC_EQ_CAMPO)
#define SC_EQ_BARAJA_IF  (SC_EQ_COMUNES | SC_EQ_OJO | SC_EQ_ANTIGRAV | SC_EQ_COMBINADA)
#define SC_EQ_BARAJA_UM  (SC_EQ_COMUNES | SC_EQ_BIOESCAN | SC_EQ_DIGITAL | SC_EQ_KIT)
/* cartas con las que empieza cada capitulo (4 cada uno) */
#define SC_EQ_INI_BA     (SC_EQ_REL1 | SC_EQ_REL2 | SC_EQ_GRANADA | SC_EQ_BOMBA)
#define SC_EQ_INI_IF     (SC_EQ_GRANADA | SC_EQ_OJO | SC_EQ_ANTIGRAV | SC_EQ_COMBINADA)
#define SC_EQ_INI_UM     (SC_EQ_GRANADA | SC_EQ_BOMBA | SC_EQ_BIOESCAN | SC_EQ_KIT)

/* T017: ordenes y equipo del grupo (11_misiones_cartas.md s4). Bit k de ord = carta 0x17+k; bit k de eq = carta 0x1E+k. */
typedef struct {
    u8  ord_sel;      /* ordenes elegidas en el setup (persisten con el grupo) */
    u8  ord;          /* ordenes disponibles ahora (se gastan al usarse; = ord_sel al iniciar la mision) */
    u16 eq_sel;       /* equipo elegido */
    u16 eq;           /* equipo disponible ahora */
    u8  insignias;    /* 0..4: limite de equipo = insignias + 4 (max 8) */
    u8  fijado;       /* 1 = el jugador eligio con sc_cartas_setup; 0 = reparto automatico al iniciar */
    u8  ev;           /* banderas de evento del grupo (SC_EVG_*) */
    u8  escan;        /* escaneos de nodriza que quedan este turno */
    u8  arma_rel[2];  /* armas (4..7) de las cartas de relanzado +0x1E / +0x1F */
    u8  actuo;        /* 1 = algun marino del grupo ya se ha movido / atacado este turno o ya se uso una orden (no se pueden usar mas ordenes) */
    u8  pad[1];
} sc_cartas;

typedef struct {
    u8 capitulo;    /* 1..3 */
    u8 rango;       /* 1..6 */
    u8 flags;       /* bit7 mision cumplida, bit6 objetivo logrado */
    u8 activo;      /* participa en la mision */
    u8 presente;
    u8 victimas;    /* (IX+0B) "Vict.": aliens eliminados en toda la campana (satura en 255) */
    u8 ascenso;     /* (IX+2 b7) hay insignias ganadas sin canjear: con 4 se puede subir de rango en ESTADO (sc_ascender) */
    u8 pad;
    u16 misiones;   /* mascara de misiones con objetivo principal logrado (bit k = mision k; (IX+7/8) del original, que usa el bit k+1) */
    u16 jugadas;    /* mascara de misiones jugadas ((IX+9/10) del original) */
    u16 contadores[SC_NUM_CONTADORES];
    sc_marino marinos[SC_MARINOS_GRUPO];
    sc_cartas c;    /* T017 */
} sc_grupo;

extern sc_grupo   sc_grp[SC_NUM_GRUPOS];
extern sc_entidad sc_ent[SC_MAX_ENT];

extern u8 sc_campana;   /* sesion: ya se mostro "has ganado la Campana" (IY+0x23 b7 del original) */

/* Grupos por defecto (rango 1, 5 marinos activos, comandante = marino 0). */
void sc_grupos_init(void);
int  sc_grupos_activos(void);
/* Puntos: suma de contadores (9421, sin el multiplicador de mision). */
u32  sc_grupo_puntos(const sc_grupo *g);

/* Nº de aliens por tipo (1..8 -> out[0..7]) segun los datos de la mision
 * y el nº de grupos activos g (0..3): hdr[5 + 4*k + g]. */
void sc_aliens_cuenta(int mision, int n_grupos, u8 out[SC_TIPOS_ALIEN]);

/* Vacia las entidades y carga las fijas de la mision. Devuelve cuantas. */
int  sc_entidades_cargar(int mision);
/* Coloca aliens segun cuenta[] sobre celdas libres del mapa cargado (0x781A:
 * hasta 80 celdas aleatorias; aliens ocultos). Devuelve los colocados. */
int  sc_aliens_colocar(const u8 cuenta[SC_TIPOS_ALIEN]);

#endif

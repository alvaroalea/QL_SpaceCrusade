/* sc_juego.h - logica de partida (T006, T017). API sin HAL: acciones como funciones, para simular
 * partidas completas con un bot en PC. Reglas: analisis/spacecrusade/09_reglas_juego.md y 11_misiones_cartas.md (T017: objetivos reales,
 * eventos reales, ordenes/equipo y Acorazado 2x2).
 * Marino = id m = grupo*5 + indice (0..14); comandante = indice 0. Coordenadas de celda 0..39.
 * Simplificaciones respecto al original: ver doc/notas.md (seccion T006). */
#ifndef SC_JUEGO_H
#define SC_JUEGO_H
#include "types.h"
#include "sc_mapa.h"
#include "sc_grupos.h"
#include "sc_tablas.h"

#define SC_MAX_TURNOS 40
#define SC_NUM_MARINOS (SC_NUM_GRUPOS * SC_MARINOS_GRUPO)
#define SC_IDX(x, y) (((y) << 5) + ((y) << 3) + (x))   /* y*40+x sin multiplicar */
#define SC_DIST_NO 0xFF

/* codigos de retorno de las acciones (0 = ok) */
#define SC_OK           0
#define SC_E_FIN       (-1)  /* la mision ya termino */
#define SC_E_MARINO    (-2)  /* marino inexistente o muerto */
#define SC_E_NAVE      (-3)  /* sigue en la nave (no puede mover tras el turno 1 ni disparar) */
#define SC_E_SINACCION (-4)  /* sin movimientos / disparos este turno */
#define SC_E_ARMA      (-5)  /* el arma no sirve para esto */
#define SC_E_AVERIA    (-6)  /* malfuncionamiento / interferida / sin municion */
#define SC_E_OBJETIVO  (-7)  /* celda objetivo no valida (fuera de vista, vacia, lejos) */
#define SC_E_ALCANCE   (-8)  /* celda no alcanzable */
#define SC_E_RESTO     (-10) /* canon de asalto: lo que queda de la tirada no basta para ese alien */
#define SC_E_CARTA     (-9)  /* carta no disponible, ya gastada o fuera de los limites del setup (T017) */

#define SC_FIN_CURSO    0
#define SC_FIN_VICTORIA 1    /* hay grupo ganador (puntos >= minimo y maximos) */
#define SC_FIN_DERROTA  2    /* sin marinos / abandono sin ganador */
#define SC_FIN_TURNOS   3    /* limite de 40 turnos sin ganador */

/* T017: los objetivos reales (11_misiones_cartas.md 2.6) son formulas sobre los contadores del grupo (k = tipo-1 muertes,
 * k7 objeto destruido, k8 entidades tipo 9, k9 bajas); ver sc_valor_obj / sc_valor_sec. Los SC_OBJ_* antiguos desaparecen. */

/* ordenes (bit k de sc_cartas.ord; carta +0x17+k) */
#define SC_ORD_DISP2     0   /* +0x17 FUEGO! / FIRE!: doble disparo (todos los marinos) */
#define SC_ORD_MOV2      1   /* +0x18 MOVIMIENTO! / MOVE IT!: doble movimiento (todos) */
#define SC_ORD_FOTONES   2   /* +0x19 (BA) GRANADA DE FOTONES!: los aliens atacados cuerpo a cuerpo por cualquier marino del grupo este turno tiran 1 dado menos */
#define SC_ORD_MELEE     3   /* +0x1A (BA, IF) CUERPO A CUERPO!: cuerpo a cuerpo gratis con arma >= 7 */
#define SC_ORD_SECCIONES 4   /* +0x1B (IF, UM) POR SECCIONES!: todos los marinos; cada uno elige con su primera accion 2 ataques (disparo / cuerpo a cuerpo, en cualquier combinacion) o 2 movimientos */
#define SC_ORD_PESADA    5   /* +0x1C (UM) ARMA PESADA!: un marino con arma pesada (3..6): 2 disparos y 2 movimientos */
/* banderas de grupo (sc_cartas.ev) puestas por eventos; INTERF/MALF/NOCMD duran hasta el fin del siguiente turno del grupo */
#define SC_EVG_INTERF    1   /* armas pesadas (3..6) no disparan */
#define SC_EVG_MALF      2   /* ordenes bloqueadas */
#define SC_EVG_NOCMD     4   /* el comandante no se puede seleccionar */
#define SC_EVG_DEFENSA   8   /* carta DEFENSA activa */
#define SC_EVG_FOTONES  16   /* orden GRANADA DE FOTONES activa: dura hasta el fin del turno del grupo */

typedef struct {         /* estado dinamico de un marino (16 B, potencia de 2) */
    u8 vida, armadura, disparos, movs, pm, en_nave, lleva_obj, bloq_mov;
    u8 llevo_obj;        /* T017: ha llevado el objeto alguna vez (no se limpia al morir: lo lee el objetivo de M4/M5) */
    u8 bomba;        /* equipo +0x22 Bomba de Fusion activa: +2 dados pesados en sus cuerpo a cuerpo (ataque y defensa) hasta el fin del turno */
    u8 melee_gratis;     /* orden +0x1A: un cuerpo a cuerpo que no gasta el disparo */
    u8 sec;              /* orden POR SECCIONES: 1 = aun puede elegir (2 ataques o 2 movimientos con su primera accion), 2 = ya eligio */
    u8 pad[4];
} sc_mrt;

typedef struct {
    int mision, turno, n_grupos, primer_turno, fin;
    int obj_ok, obj_grp, res_hecho;
    u8  exist[SC_TIPOS_ALIEN + 1];   /* reserva de aliens por tipo (1..8) aun no colocados */
    u8  ev_cont[13];
    u8  cmd_muerto[SC_NUM_GRUPOS];
    u8  sec_on;                      /* T017: el evento 10 ya salio: la secundaria puntua */
    u8  sec_aviso;                   /* el evento 10 acaba de salir por primera vez: la interfaz debe mostrar el mensaje de la nodriza (y la pone a 0) */
    u8  ctrl_on;                     /* T017: evento 11 (controles principales) ya salio (P: sin mas efecto) */
    u8  and_usado, and_ent;          /* T017: evento 3 hecho / entidad+1 del androide que estallara al final de la fase alien */
    u8  ork0;                        /* T017: gancho de M7: los Orks ya no puntuan */
    u8  compuerta[SC_NUM_GRUPOS];    /* T017: M6, el grupo abrio una compuerta exterior */
    u16 muertes[SC_NUM_GRUPOS][SC_TIPOS_ALIEN + 1];  /* aliens matados por grupo y tipo */
    u32 hash_log;                    /* acumulador para tests de determinismo */
} sc_estado;

typedef struct {         /* resultado por grupo tras sc_resultado_calcular() */
    u32 puntos;
    u8 activo, gana, objetivo, insignias, texto, rango;
    u8 campana;          /* 1 = este grupo llego a Capitan Senior por primera vez en la sesion: "has ganado la Campana" */
    u8 subio;            /* 1 = el rango subio en esta mision */
} sc_resg;

extern sc_estado sc_st;
extern sc_mrt    sc_mr[SC_NUM_MARINOS];
extern sc_resg   sc_res[SC_NUM_GRUPOS];
extern u8 sc_occ[SC_MAPA_N];     /* 0 libre; 1..15 marino m+1; 0x40+i entidad i */
extern u8 sc_plat_id[3];      /* plataforma (0..2) de cada hueco de grupo de la partida; la fija la aplicacion antes de sc_juego_iniciar */
extern u8 sc_zona[SC_MAPA_N];    /* 1..3 = plataforma de aterrizaje del grupo (g+1) segun el rectangulo de la plataforma de la mision */
extern u8 sc_rampa[SC_MAPA_N];   /* 1 = casilla de la nave (aterrizaje / despliegue) */
extern u8 sc_dist[SC_MAPA_N];    /* resultado de sc_alcance (0xFF = no alcanzable) */
extern u8 sc_vis[SC_MAPA_N];     /* resultado de sc_vision (1 = marcada) */

/* Prepara partida: carga mapa y entidades, despliega los grupos 0..n_grupos-1 (1..3), siembra el RNG.
 * Los grupos conservan rango/mascara de misiones; llama antes a sc_grupos_init() una vez. */
int  sc_juego_iniciar(int mision, int n_grupos, u32 semilla);

/* --- primitivas (se prueban contra Python) --- */
/* Flood-fill de 8 direcciones (0xC547). Rellena sc_dist; devuelve celdas alcanzadas (incluye el origen).
 * rampa: bit 0 = las casillas sc_rampa libres son transitables (marinos); bit 1 = se puede pasar por encima de otros marinos (se cruzan,
 * pero un marino ocupado no es un destino valido: sc_mover lo rechaza). Los marinos llaman con 3, los aliens con 0. */
int  sc_alcance(int x, int y, int rango, int rampa);
/* Alcance de un marino para la interfaz: rampas, por encima de otros marinos y las puertas cerradas cuentan como paso libre (se abren al pasar). */
int  sc_alcance_marino(int x, int y, int rango);
/* Rayos Bresenham a las 160 celdas del borde (0x94C4). Rellena sc_vis; devuelve celdas marcadas. */
int  sc_vision(int ox, int oy);
/* T008: vision recortada a distancia de Chebyshev <= rmax (marca exactamente las celdas de sc_vision a esa distancia o menos) */
int  sc_vision_r(int ox, int oy, int rmax);
/* T008: 0 = el destino NO puede verse desde el origen (regiones transparentes distintas); 1 = puede o no se sabe. Solo vale tras sc_juego_iniciar */
int  sc_puede_ver(int ox, int oy, int tx, int ty);
/* T013: versiones en macro de sc_marino_vivo y sc_puede_ver para los bucles calientes de la logica y de la IA (una llamada a funcion pequena
 * cuesta 300-800 ciclos en c68 sobre el 68008; eran el 25-45 % de disparar/mover). Mismo resultado que las funciones (tests/test_t008.c).
 * Los argumentos se evaluan varias veces: pasar variables o expresiones sin efectos. SC_MV vale 0/1. */
extern sc_marino *const sc_marp[SC_NUM_MARINOS];     /* marino m -> &sc_grp[m/5].marinos[m%5] (sin multiplicar) */
extern u16 sc_reg[SC_MAPA_N];                        /* regiones transparentes (sc_regiones_calcular) */
#define SC_MV(m) ((unsigned)(m) < SC_NUM_MARINOS && sc_marp[m]->activo && !sc_marp[m]->fuera)
#define SC_PV(ox, oy, tx, ty) ((((sc_mapa.celdas[SC_IDX(ox, oy)] | sc_mapa.celdas[SC_IDX(tx, ty)]) & 0x70) != 0) || sc_reg[SC_IDX(ox, oy)] == sc_reg[SC_IDX(tx, ty)])
void sc_regiones_calcular(void);
int  sc_mapa_version(void);           /* cambia cada vez que cambian los tiles del mapa (inicio de mision, puerta abierta) */      /* se llama sola al iniciar y al abrir puertas */
void sc_occ_limpiar(void);       /* para pruebas de primitivas sobre el mapa puro */

/* --- acciones del jugador --- */
int  sc_mover(int m, int x, int y);
int  sc_gatling_resto(int m);                 /* canon de asalto (arma 6): lo que queda de la tirada tras eliminar blancos (0 = nada pendiente); sc_disparar_ex con ese marino sigue repartiendolo sin gastar accion */
void sc_gatling_cancelar(void);
extern int sc_baja_n;                         /* bajas de la accion (alien, Acorazado, marino) para la animacion de explosion de la interfaz; la interfaz la pone a 0 */
extern u8 sc_baja_x[16], sc_baja_y[16], sc_baja_k[16];     /* k: 0 alien, 1 Acorazado, 2 marino */
int  sc_mover_puertas(int m, int x, int y);   /* idem, atravesando puertas cerradas (camina, abre y sigue); la ruta queda en sc_ruta_* */
int  sc_es_puerta(int x, int y);               /* puerta cerrada (no las franjas 0x22 de una plataforma) */
extern int sc_ruta_n;
extern u8 sc_ruta_x[40], sc_ruta_y[40], sc_ruta_p[40];     /* ruta del ultimo movimiento; p = 1 donde se abrio una puerta */
int  sc_disparar(int m, int x, int y);   /* arma a distancia; efecto segun arma (1 objetivo/explosion/linea) */
int  sc_melee(int m, int x, int y);      /* celda ortogonal adyacente */
int  sc_abrir_puerta(int m, int x, int y);
/* Termina la fase de marinos (todos los grupos): turno alien, eventos, fin de mision, siguiente turno. Devuelve sc_st.fin. */
int  sc_fin_turno(void);
/* Abandona la mision: calcula el informe (sc_res) y deja sc_st.fin = SC_FIN_DERROTA (o VICTORIA si ya se cumplian las condiciones). Devuelve sc_st.fin. */
int  sc_abandonar(void);

/* --- T017: valores de objetivo (cab[0x65]) y secundaria (cab[0x67]) del grupo g, formulas de 11_misiones_cartas.md 2.6.
 * sc_valor_sec devuelve 0 mientras no haya salido el evento 10 (6CDD). Los grupos con valor == max(1, maximo) ganan +30 / +valor_sec. */
int  sc_valor_obj(int g);
int  sc_valor_sec(int g);

/* --- T017: ordenes y equipo (11 s4) --- */
int  sc_cartas_baraja(int g, int *ord, int *eq);            /* cartas del grupo segun su capitulo: 4 ordenes y 8 de equipo (mascaras) */
int  sc_cartas_limites(int g, int *max_ord, int *max_eq);   /* min(rango,4) y min(insignias+4,8) */
int  sc_cartas_setup(int g, int ord_sel, int eq_sel);        /* elige cartas (subconjuntos de la baraja dentro de los limites); SC_OK / SC_E_CARTA */
int  sc_cartas_arma_rel(int g, int i, int arma);             /* arma (4..7) de la carta de relanzado i (0/1) */
/* Usa una orden (SC_ORD_*) del grupo g; m = marino (solo SC_ORD_PESADA), modo sin uso (0). Se gasta. Bloqueada por el evento 1 y una vez que algun marino del grupo
 * ha actuado este turno o ya se uso otra orden (solo una por turno) (SC_E_SINACCION); escanear con el bioescaner no cuenta como actuar. */
int  sc_usar_orden(int g, int orden, int m, int modo);
/* Usa la carta de equipo `carta` (una mascara SC_EQ_*): SC_EQ_GRANADA, SC_EQ_BOMBA (m = marino), SC_EQ_KIT (se gastan). Los demas son pasivos. */
int  sc_usar_equipo(int g, int carta, int m);
int  sc_escanear(int g, int x, int y);                        /* SC_EQ_BIOESCAN: revela el blip de (x,y); 3 por turno */
/* Disparo con opciones: modo 1 = pistola de plasma (comandante con el arma 9 y SC_EQ_COMBINADA; usa los dados del arma 4); relanzar = 1 usa una carta de
 * relanzado aplicable (relanza un dado que salio 0) */
int  sc_disparar_ex(int m, int x, int y, int modo, int relanzar);
int  sc_melee_ex(int m, int x, int y, int relanzar);        /* como sc_melee; relanzar = 1 admite el Brazo Bionico (relanzado del comandante BA) */
void sc_escan_bloquear(int g);                              /* el grupo ya eligio marino: el Bio-Escaner no se puede usar hasta el siguiente turno */
int  sc_tirada_marino(int m, int melee, int relanzar, int *maxpes);   /* suma de dados de la tirada del marino, a distancia o melee (para pruebas) */

/* --- T017: entidades 2x2 (Acorazado, tipo 7: celdas (x,y),(x+1,y),(x,y+1),(x+1,y+1)) --- */
#define SC_ENT_2X2(e)   ((e)->tipo == SC_ALIEN_ACORAZ)
int  sc_ent_celdas(int e, int *xs, int *ys);                 /* celdas que ocupa (1 o 4) */
int  sc_ent_cuadrante(int e, int x, int y);                  /* 0 = arriba-izq, 1 = arriba-der, 2 = abajo-izq, 3 = abajo-der (celdas 0x78..0x7B) */
extern void (*sc_cb_ent_paso)(int e);                        /* la IA llama aqui tras cada paso de un alien (turno alien); 0 = no hay aviso */
void sc_ent_mover(int e, int x, int y);                      /* mueve la entidad y su ocupacion */
/* dano de area / linea para la IA: ya golpeadas no repiten (una entidad grande se golpea una vez); skip = entidad que no se toca (-1 ninguna) */
void sc_explosion(int x, int y, int total, int md, int g, int skip);
void sc_linea_dano(int x, int y, int dx, int dy, int total, int g, int skip);

/* --- consultas --- */
int  sc_marino_vivo(int m);
int  sc_marinos_vivos(void);
void sc_marino_pos(int m, int *x, int *y);
int  sc_aliens_vivos(void);              /* aliens (tipos 1..7, ocultos o no) en el tablero */
int  sc_reserva_aliens(void);            /* aun sin colocar (tipos 1..7) */
u32  sc_puntos_grupo(int g);             /* puntuacion provisional */
int  sc_ascender(int g);                  /* ESTADO del grupo: canjea 4 insignias por un rango (rango < 4); SC_OK o SC_E_CARTA */
int  sc_puede_ascender(int g);           /* 1 si sc_ascender haria algo */
void sc_resultado_calcular(void);        /* rellena sc_res y actualiza rangos (idempotente por mision) */
u32  sc_estado_hash(void);               /* resumen del estado para tests de determinismo */

/* --- usadas por sc_ia / pruebas --- */
int  sc_marino_dano(int m, int dano, int ignora_armadura);        /* 1 si muere */
int  sc_ent_dano(int e, int dano, int ignora_armadura, int g);    /* g = grupo que puntua (-1 ninguno); 1 si muere/destruye */
void sc_ent_revelar(int e);
int  sc_alien_mov(const sc_entidad *q);      /* PM del alien por turno (Marino del Caos con arma pesada: 4) */
void sc_revelar_vis(void);               /* revela los blips marcados en sc_vis */
void sc_comprobar_fin(void);

#endif

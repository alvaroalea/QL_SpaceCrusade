/* app_iso.h - vista isometrica 3D (T013). Nucleo de colocacion (iso_walk, C89 sin HAL) = transcripcion de bank1:DFBE verificada contra
 * analisis/spacecrusade/herramientas/sc_iso.py (tests/iso_oracle.py); el dibujo QL (iso_draw) escala las posiciones ZX por 21/16. */
#ifndef APP_ISO_H
#define APP_ISO_H
#include "types.h"

/* escena: lo que ve la vista iso */
typedef struct {
    int cx, cy;              /* centro (celda), se recorta a 0..39 */
    const u8 *cell;          /* 1600 valores de celda v: terreno, 0x30+m marino m, 0x40+k entidad k */
    const u8 *cls;           /* por entidad (64): clase 1..7, 9 (0 = no se dibuja) */
    const u8 *ori;           /* por entidad: orientacion 1..4 */
    const u8 *vis;           /* por entidad: 1 = visible */
    int mision;              /* 1..12 (objeto de la celda 0x0F) */
    const u8 *flr;           /* por celda (1600): 0 = sin suelo, 1 + n = loseta n (0..7) de iso_fondo (solo iso_draw; NULL = sin suelo) */
    const u8 *ren;           /* por entidad (64): 0 = no; 1..3 = marine renegado (clase 4 / 5 dibujada con los sprites de marino de ese capitulo; la clase 5 es comandante); NULL = ninguno */
    const u8 *mteam;         /* por marino (15): juego de sprites de iso_marinos (1..3 = capitulo del grupo); NULL = 1. El comandante (m % 5 == 0) se pinta ademas con el juego 0 encima */
    const u8 *mpose;         /* por marino (15): pose 1..24 de iso_marinos (NULL = pose 1); la pone iso_scene_marinos */
} IsoScene;

/* receptor de cada dibujo ya recortado: clave de iso.bin, columna de byte de inicio en el buffer (E >> 3, 0..31),
 * fila superior (0..142), filas ocultas arriba del registro (mo) y filas visibles; w = ancho en bytes. */
typedef void (*IsoSink)(void *ud, int key, int xb, int top, int mo, int rows, int w, int h);
void iso_walk(const IsoScene *sc, IsoSink fn, void *ud);

/* Niebla (opcional, la pone la interfaz): iso_hide_ent(k) != 0 -> la entidad k no se dibuja; iso_hide_celda(idx) != 0 -> la puerta de esa celda se ve como suelo.
 * Con NULL (pruebas contra el original) la escena es la de siempre. */
extern int (*iso_hide_ent)(int k);
extern int (*iso_hide_celda)(int idx);

/* escena de la partida actual (face8 = giro 0..7 de cada entidad o NULL; mision 1..12) */
void iso_scene_make(IsoScene *sc, int cx, int cy, const u8 *face8, int mision);

/* T020: giro 2D (0..7) de cada marino (15) -> pose iso; y, para la animacion de caminar, el marino m se ve en (x, y) (modifica la escena ya hecha) */
void iso_scene_marinos(IsoScene *sc, const u8 *giro8);
void iso_scene_paso(IsoScene *sc, int m, int f);                /* pose de caminar f = 0..2 (pose base + 8 f; poses 9..24 de iso_marinos = columnas +1 y +2 de cada juego); tras iso_scene_marinos */
void iso_scene_mover(IsoScene *sc, int m, int x, int y);
void iso_scene_celda(IsoScene *sc, int x, int y, int v);       /* fija el valor de celda de (x, y) (animacion de explosion) */
void iso_scene_ent(IsoScene *sc, int k, int x, int y);          /* idem para una entidad alien (< 56); x < 0 = solo quitarla de su casilla */

/* PC/pruebas: buffer ZX de 144 lineas x 18 bytes (columnas 4..21 del original) donde cada byte guarda (clave+1) de la ultima imagen que lo toca */
#ifdef ISO_ZXMAP
void iso_zxmap(const IsoScene *sc, u8 *out /* 144*18 */);
#endif

#ifdef APP_ISO_DRAW
/* dibujo QL: vista de 144x189 (todo el hueco del tablero en (8,11); sprites del Spectrum sin escalar, rejilla 16x8), pintada fuera de pantalla; a la pantalla solo va lo que cambia
 * (si el centro se mueve, lo ya dibujado se desplaza). 0 = ok; -1 sin memoria/fichero */
int  iso_load(void);          /* precarga iso.bin entero en un bloque (una vez; 0 = ok, tambien si ya estaba) */
void iso_unload(void);
int  iso_draw(const IsoScene *sc);
int  iso_unidad_dibujar(int cl, int o, int ren, int bx, int by, int bw, int bh);   /* sprite de una unidad (clase 1..7/9, orientacion 1..4, ren 0..3) centrado y pegado abajo en la caja (bx 4 multiplo): 0 = dibujado, -1 = sin sprite */
int  iso_memfail(void);      /* 0 = ok; 1 = sin memoria para iso_buf (32 KB); 2 = sin memoria para iso_mir (13,6 KB): iso_draw pinta directo en pantalla, sin doble buffer */
void iso_invalidate(void);    /* la pantalla de la vista ya no es la del ultimo dibujo (se pinto otra cosa encima): el proximo iso_draw la copia entera */
#endif
#endif

/* hal.h - capa de abstraccion de hardware de Space Crusade QL (contrato C3/C5/C6).
 * C89. Dos implementaciones: hal_pc.c (framebuffer en memoria, para tests; -DPLAT_PC) y hal_ql.c (-DPLAT_QL).
 * Las rutinas de dibujo (hal_draw.c) son comunes y escriben en hal_fb(); es la referencia en C de futuras versiones en ensamblador.
 *
 * PANTALLA: Mode 8, 256x256, 128 bytes por linea (32 KB). Una palabra (2 bytes) = 4 pixeles; pixel k (0 = izquierda) con s = 2*(3-k):
 *   byte par: verde = bit s+1, flash = bit s (se deja a 0); byte impar: rojo = bit s+1, azul = bit s.
 *   Color = 4*G + 2*R + B (HAL_NEGRO .. HAL_BLANCO). El mismo formato en memoria en el PC (los buffers son big-endian de facto: bytes).
 * Todas las x y los anchos de las rutinas de bloques son MULTIPLOS DE 4 pixeles (una palabra). Se recorta a 256x256.
 * BUFFERS (formato QLA1 de ql-graficos, sin cabecera):
 *   imagen: filas de (w/4)*2 bytes en palabras de pantalla;  mascara: 1 bit por pixel, bit 7 = pixel izquierdo, 1 = opaco,
 *   filas de (w+7)/8 bytes (se puede dar otro paso). Tile 16x21 = 168 bytes (8 por fila). Sprite 16x21 = 168 + 42 de mascara.
 * X NO MULTIPLO DE 4 (o ancho no multiplo de 4) en hal_rect/hal_blit/hal_tile/hal_sprite: no dibuja y devuelve -1 (0 = ok).
 *   hal_glyph/hal_text aceptan CUALQUIER x (desplazan el glifo entre palabras).
 * Mapa y tiles en el original: 9x9 tiles de 16x16 (contrato C1).
 */
#ifndef HAL_INCLUIDO_H
#define HAL_INCLUIDO_H
#include "types.h"

#define HAL_W 256
#define HAL_H 256
#define HAL_STRIDE 128
#define HAL_FB_BYTES 32768L
#define HAL_TILE_W 16
#define HAL_TILE_H 21            /* los tiles y sprites reales de ql-graficos son 16x21 */
#define HAL_TILE_BYTES 168       /* 21 filas x 8 bytes */
#define HAL_SPR_MASK_BYTES 42    /* 21 filas x 2 bytes */
#define HAL_FONT_W 8
#define HAL_FONT_H 11

#define HAL_NEGRO 0
#define HAL_AZUL 1
#define HAL_ROJO 2
#define HAL_MAGENTA 3
#define HAL_VERDE 4
#define HAL_CIAN 5
#define HAL_AMARILLO 6
#define HAL_BLANCO 7
#define HAL_TRANSP (-1)

/* teclas (mascara de bits en hal_in.keys). W/S/O/P y los cursores dan las cuatro direcciones; espacio = fuego */
#define HAL_K_UP 0x0001
#define HAL_K_DOWN 0x0002
#define HAL_K_LEFT 0x0004
#define HAL_K_RIGHT 0x0008
#define HAL_K_FIRE 0x0010
#define HAL_K_ENTER 0x0020
#define HAL_K_ESC 0x0040
#define HAL_K_D 0x0080                 /* tecla D (modo desplazar) */
#define HAL_K_N1 0x0100                /* teclas 1..5 (retratos de los marinos): HAL_K_N1 << (n-1) */
#define HAL_K_N2 0x0200
#define HAL_K_N3 0x0400
#define HAL_K_N4 0x0800
#define HAL_K_N5 0x1000
/* teclado hexadecimal (pantalla de codigo de grupo): bits 0..15 = teclas 0..9, A..F mantenidas; HAL_HEX_DEL = SHIFT + cursor izquierdo. Lee las 8 filas del IPC: usar solo en esa pantalla. */
#define HAL_HEX_DEL 0x10000UL
unsigned long hal_hexkeys(void);
/* raton: botones (hal_in.buttons) */
#define HAL_B_LEFT 1
#define HAL_B_RIGHT 2

/* tipo de raton elegido en hal_init (HAL_MOUSE_AUTO: en QL lee la variable M$ de SuperBASIC: "qimsi" | "qimi" | otra cosa = teclado) */
#define HAL_MOUSE_AUTO 0
#define HAL_MOUSE_NONE 1
#define HAL_MOUSE_QIMSI 2
#define HAL_MOUSE_QIMI 3

typedef struct {
    s16 x, y;          /* cursor, 0..255 (puntos de pantalla de 256 de ancho) */
    u8 buttons;        /* HAL_B_* mantenidos */
    u8 clicked;        /* HAL_B_* pulsados desde la llamada anterior (flanco de subida) */
    u16 keys;          /* HAL_K_* mantenidas */
    u16 keys_new;      /* HAL_K_* pulsadas desde la llamada anterior */
} hal_in;

/* ---- ciclo de vida ---- */
int  hal_init(int mouse);        /* 0 = ok. QL: modo 8, consola completa negra sin cursor, reloj 50 Hz, atexit(hal_fin) */
void hal_fin(void);              /* idempotente: quita interrupciones, limpia consola */
void hal_quit(void);             /* hal_fin + salir sin "Press a key" (QL: MT.FRJOB); PC: exit(0) */
int  hal_mouse_type(void);       /* tipo realmente activo (HAL_MOUSE_*) */
void hal_mouse_set(int mouse);   /* cambia el tipo de raton tras hal_init (HAL_MOUSE_NONE/QIMSI/QIMI): quita el anterior y activa el nuevo */
int  hal_waitkey(void);          /* espera una tecla de la consola y devuelve su codigo ASCII (QL: IO.FBYTE sin limite de tiempo; PC: -1 sin esperar) */

/* ---- pantalla ---- */
u8  *hal_fb(void);
void hal_draw_to(u8 *buf);       /* redirige todo el dibujo a un buffer de 32 KB (NULL = pantalla): se pinta fuera de vista y se copia de golpe */
u8  *hal_screen(void);           /* la pantalla real, aunque haya redireccion */               /* puntero al framebuffer de 32 KB (en el QL es la pantalla real, $20000) */
void hal_clear(int color);
int  hal_rect(int x, int y, int w, int h, int color);                         /* x, w multiplos de 4; -1 si no */
int  hal_blit(int x, int y, int w, int h, const u8 *img, int istride, const u8 *mask, int mstride);   /* idem */
int  hal_tile(int x, int y, const u8 *tile);                                  /* 16x21 opaco */
int  hal_sprite(int x, int y, const u8 *img, const u8 *mask);                 /* 16x21 con mascara */
void hal_glyph(int x, int y, const u8 *g8, int fg, int bg);                   /* 8x8 1 bit/pixel (bit 7 = izquierda), cualquier x; bg = HAL_TRANSP o color */
void hal_glyph_h(int x, int y, const u8 *g, int h, int fg, int bg);           /* como hal_glyph con h filas (la fuente es 8x11) */
/* Fuente: QLBD de assets/build/fuente.bin (clave 0 = QLA1 128x176, glifos 8x11, glifo c en x=(c%16)*8, y=(c/16)*11; la mascara da la forma).
 * hal_font_load la convierte a 1 bit por pixel (256 x 11 bytes). 0 = ok, <0 = error. */
int  hal_font_load(const void *bundle);
/* Carga directa (QL): hal_font_raw() da el buffer interno (256 x 11 bytes, ya convertido por tools/gen_fuente.py); tras rellenarlo, hal_font_raw_done() la activa. */
u8  *hal_font_raw(void);
void hal_font_raw_done(void);
const u8 *hal_font_glyph(int c);                                              /* 11 bytes (filas, bit 7 = izquierda) del glifo c; NULL sin fuente */
void hal_text(int x, int y, const char *s, int fg, int bg);                   /* 8 puntos por caracter; sin fuente cargada no dibuja */
void hal_present(void);          /* fin de fotograma: QL vacia la cola de teclado de la consola; PC no hace nada */

/* ---- entrada ---- */
void hal_cursor_set(int x, int y); /* salta el cursor (solo QL; en PC no hace nada) */
void hal_keys_cursor(int on);     /* 0 = las teclas (cursores, W/S/O/P, espacio) dejan de mover el cursor y de hacer de boton izquierdo; siguen en keys/keys_new. El raton no se toca */
void hal_poll(hal_in *in);       /* una vez por fotograma: teclado (4 filas IPC), raton, cursor (el teclado lo mueve 2 puntos por llamada) */

/* ---- reloj ---- */
u32  hal_ticks(void);            /* cuadros de 50 Hz desde hal_init */
void hal_wait_until(u32 t);      /* espera (activa) a que hal_ticks() >= t */

/* ---- sonido (T015, C6): QSound/PSG via qlsound; sin placa = silencio sin error. Solo si se compila con -DHAL_SND (+ src/hal/hal_snd.c);
 * si no, hal_snd_play/stop son stubs.
 * id 0..24 = efecto del original (indice de la rutina 89E9); HAL_SND_MUSICA = tema del titulo (bucle; carga musica_bin). Un efecto corta la musica. */
#define HAL_SND_MUSICA 32
/* uso de cada efecto en el original (deducido de los puntos de llamada de 89E9; 'sin confirmar' = no se oyo el original) */
#define HAL_SND_ESTATICA 0       /* nieve del radar al cambiar de equipo (bank0:82B3: E=0, 6 veces) */
#define HAL_SND_ESCANER 11       /* escaner del radar, septimo boton (bank0:C7C2: E=0x0B) */
#define HAL_SND_ERROR 1          /* accion no valida / mensaje de error */
#define HAL_SND_PASO 17          /* cada paso de un marino (bank0:CB31: (IY+0x50)=0x11 + 9914) */
#define HAL_SND_ABRIR 15         /* abrir una puerta (bank0:D1C8/D1E0: (IY+0x50)=0x0F) */
#define HAL_SND_DESCUBRE 11      /* un alien se descubre (a mitad de un movimiento); mismo efecto que el escaner (sin original confirmado) */
#define HAL_SND_MENU 2           /* seleccion de menu */
#define HAL_SND_DADO 3           /* tirada de dados */
#define HAL_SND_MUERTE 4         /* baja (marino o alien) */
#define HAL_SND_FINTURNO 12      /* fin de turno / evento alien */
#define HAL_SND_IMPACTO 13
#define HAL_SND_DISPARO 14
#define HAL_SND_MELEE 1          /* D4F9 usa el 1; sin confirmar */
#define HAL_SND_PUERTA 20        /* compuerta exterior (bank0:CB9A: E=0x14) */
#define HAL_SND_DERROTA 11       /* efecto largo (163 cuadros); sin confirmar */
#define HAL_SND_VICTORIA 24      /* efecto largo (163 cuadros); sin confirmar */
int  hal_snd_init(const char *sfx_file, const char *mus_file);   /* ficheros SCS1; 0 ok, <0 sin sonido (sin placa/sin fichero); idempotente */
void hal_snd_play(int id);
void hal_snd_stop(void);
void hal_snd_fin(void);          /* silencia y quita la tarea (hal_fin ya lo llama en QL) */

#ifdef PLAT_PC
/* solo PC (tests): inyeccion de entrada y volcados */
void hal_pc_inject_hex(unsigned long m);                     /* valor que devolvera hal_hexkeys */
void hal_pc_inject(int dx, int dy, int buttons, int keys);   /* se aplica en el siguiente hal_poll */
void hal_pc_advance(u32 ticks);
int  hal_pc_save(const char *path);                           /* volcado crudo de 32 KB (igual que SQLUX_DUMP) */
int  hal_pc_save_ppm(const char *path);
#endif
#endif

/* app.h - aplicacion jugable de Space Crusade QL (T007). Declaraciones comunes de la UI.
 * Usa SOLO hal.h (pantalla/entrada/reloj) y sc_juego.h (C8). C89; en PC se compila con hal_pc.c (-DPLAT_PC) para pruebas
 * y capturas; en QL con hal_ql.c (-DPLAT_QL). */
#ifndef APP_H
#define APP_H
#include "hal.h"
#include "sc_juego.h"

/* estados de la aplicacion */
#define S_TITULO  0
#define S_MENU    1
#define S_GRUPOS  2
#define S_LISTA   3
#define S_BRIEF   4
#define S_JUEGO   5
#define S_INFORME 6
#define S_SALIR   7
#define S_SETUP   8                 /* solo bot de pruebas: ventanas de preparacion de todos los grupos */
#define S_CAMPANAS 9                /* lista de campanas (*_cam) del disco: tercer boton del menu */

/* paquetes de assets (ficheros flp1_<n>_bin / assets/build/<n>.bin) y claves de pantalla (QLBD) */
#define PK_BITMAPS "bitmaps"
#define PK_ISO     "iso"
#define PK_TILES   "tiles"
#define PK_U2D     "unidades2d"
#define PK_FUENTE  "fuente"
#define BMP_CARGA    0                  /* claves de bitmaps.bin (solo la pantalla de carga: el titulo se dibuja con texto de la campana) */

/* estado global de la aplicacion (lo leen las pantallas y el bot de pruebas) */
extern int app_state;          /* S_* de la pantalla activa */
extern int app_mision;         /* 0..11 */
extern int app_ngrupos;        /* 1..3 */
extern long app_seed;          /* semilla fija de pruebas (-1 = por reloj) */

/* ---- app_ui.c ---- */
const char *ui_data_dir(void);                       /* directorio/dispositivo de los ficheros de campana (QL: D$; PC: build/final/) */
const char *ui_path(const char *pkg);                /* ruta del paquete (QL: <D$><pkg>_bin; PC: assets/build/<pkg>.bin) */
const char *ui_game_fichero(void);                   /* fichero de los textos del juego del idioma de la imagen: game_<L>_bin */
void ui_set_idioma(char l);                           /* idioma de los textos y la campana por defecto: 's' o 'e' (game_<L>_bin, spacecrusade_<L>_cam) */
int  ui_idioma_fijo(void);                            /* 1 si L$ ya venia definida (no se pregunta el idioma) */
int  ui_raton_fijo(void);                             /* 1 si M$ ya venia definida (no se pregunta el raton) */
int  ui_font_init(void);                              /* carga solo la fuente (lo hace tambien ui_init) */
const char *ui_cam_defecto(void);                    /* fichero de la campana por defecto del idioma de la imagen: spacecrusade_<L>_cam (QL: L$ de SuperBASIC; PC: SC_IDIOMA; por defecto "s") */
void ui_prefix(void);                                /* fija el prefijo de los ficheros de datos (ui_init lo llama; main() antes, para la pantalla de carga) */
int  ui_init(void);                                  /* carga fuente, tiles y unidades2d; 0 = ok */
int  ui_load_screen(const char *pkg, int key);       /* paquete QLBD -> pantalla completa (lee del fichero, 32 KB, sin cabecera) */
void ui_begin(hal_in *in);                           /* una vez por fotograma: entrada (HAL o bot) */
void ui_release(void);                               /* espera a que se suelten teclas y botones */
void ui_end(const hal_in *in);                       /* dibuja el cursor (si hace falta), vacia colas, espera al siguiente cuadro */
void cur_hide(void);                                 /* quita el cursor de la pantalla (llamar antes de dibujar en ella) */
void ui_warp(int x, int y);                           /* ayuda solo teclado: el cursor salta a (x,y); con raton no hace nada */
void ui_cursor_reset(void);                          /* tras repintar la pantalla entera: el cursor ya no esta dibujado */
void marco_draw(int x, int y, int w, int h, int ink);                 /* marco decorado de w x h celdas (app_main.c) */
void marco_hline(int x, int y, int l, int ink);                      /* linea de l celdas con remaches en los extremos (app_main.c) */
void marco_vline(int x, int y, int l, int ink);                      /* idem vertical */
void nombre_pq(int x, int y, const char *s, int ink);                   /* fuente grande 4x8 (ui.bin, claves 0..94), paso 5 (app_game.c) */
void informe_fondo(void);                                              /* marco rojo + titulo del informe */
void ui_clear(int x, int y, int w, int h, int color);                    /* hal_rect con cursor oculto */
void ui_text(int x, int y, const char *s, int fg, int bg);               /* cursor oculto */
void ui_text_c(int cx, int y, const char *s, int fg);                     /* centrado en x = cx (transparente) */
void ui_lines(int x, int y, const char *s, int fg, int pitch);           /* texto con '\n' */
int  ui_in(const hal_in *in, int x0, int y0, int x1, int y1);            /* cursor dentro de [x0,x1) x [y0,y1) */
void ui_dither(int x, int y, int w, int h);                               /* tramado en negro (x, w multiplos de 4): se conserva 1 de cada 2 puntos */
void ui_px(int x, int y, int color);                                      /* un punto */
void ui_wait(int ticks);                                                  /* espera ticks sin perder la cola; el bot no espera */
void ui_shot(const char *name);                                           /* captura de pruebas (solo APP_SHOT) */
const u8 *ui_tile_img(int id);                                            /* imagen 16x21 del tile (id = celda & 0x7F) o NULL */
#define U2D_N 120                                                          /* unidades2d: clave = fila*8 + giro (assets/unidades2d.md) */
const u8 *ui_u2d_img(int k);                                              /* imagen 16x21 (o NULL) */
const u8 *ui_u2d_msk(int k);                                              /* mascara 1 bit (2 B por fila) */
#ifdef APP_TIMING
void ui_timing(const char *name, u32 t0);
#define TM_BEGIN() u32 tm_t0 = hal_ticks()
#define TM_END(n) ui_timing(n, tm_t0)
#else
#define TM_BEGIN()
#define TM_END(n)
#endif
extern u32 ui_frames;                                                     /* cuadros procesados */

/* ---- app_campana.c: ficheros *_cam del disco ---- */
#define CAM_NOMBRE 40
#define CAM_TITULO 48
typedef struct { char fich[CAM_NOMBRE]; char titulo[CAM_TITULO]; } cam_item;
int  cam_listar(const char *dir, cam_item *out, int max);   /* campanas validas de dir, ordenadas por nombre; <0 = no se pudo leer el directorio */

/* ---- app_cartas.c (T019) ---- */
int  cartas_setup_grupo(int g);                      /* las 2 ventanas de un grupo; 1 = hecho, 0 = atras */
void cartas_status(int g);                           /* registro, graduacion y codigo de guardado */
int  cartas_load(int g);                             /* teclado hexadecimal; 1 = codigo valido (ya mostrado el status), 0 = malo */
int  arma_art(int arma);                             /* bloque de ui.bin (183..185, 234, 235) con el dibujo del arma */
const char *mar_nombre(int cap, int k);                 /* nombre del marino k (0 = COMANDANTE) del capitulo cap (0..2) */
const char *grp_largo(int cap);                           /* nombre largo / corto del capitulo cap (0..2), por clave TX_GRP_*_N */
const char *grp_corto(int cap);
const char *cartas_ord_nom(int k);                   /* nombre de la orden SC_ORD_k / de la carta de equipo de bit k */
const char *cartas_eq_nom(int k);
int cartas_ord_bit(int mask, int slot);                /* orden (bit SC_ORD_*) de la posicion `slot` (0..3) de la baraja `mask` (orden de pantalla), -1 si no hay */
int cartas_ord_key(int k);                             /* bloque de ui.bin con el dibujo de la orden SC_ORD_k */
int cartas_eq_key(int k);                              /* bloque de ui.bin con el dibujo de la carta de equipo k */
int cartas_eq_bit(int mask, int slot);                 /* carta de equipo que va en la posicion slot (0..7) de la ventana (fila 1: 0,2,3,4; fila 2: 1 y las 3 propias) */

/* ---- app_game.c ---- */
int  game_run(int mision, int ngrupos, u32 semilla);  /* partida completa; devuelve S_INFORME o S_MENU (abandono) */
/* ---- app_bot.c (solo -DAPP_BOT) ---- */
#ifdef APP_BOT
int  bot_input(hal_in *in);                          /* 1 si el bot ha rellenado la entrada de este cuadro */
void bot_game_cell_screen(int cx, int cy, int *sx, int *sy);
extern int bot_assists, bot_ui_hits;
void game_touch(void);                               /* T019: repinta todo tras cambios de la logica hechos por el guion */
extern int app_view_ox, app_view_oy, app_sel, app_view_grp, app_mode;
#endif
#endif

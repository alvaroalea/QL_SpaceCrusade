/* sc_campana.h - campanas en disco: las 12 misiones (mapa, aliens y plataformas, entidades, reglas y textos) y los textos comunes se leen de ficheros,
 * no estan en el codigo. Formato: doc/campanas.md. Los ficheros los genera tools/campana.py desde los txt de campanas/<nombre>/.
 *   spacecrusade_s_cam            campana: titulo, autor, idioma, descripcion, numero de misiones (N) y nombres de los N ficheros de mision
 *   spacecrusade_s_sc1 .. scC     una mision cada uno (X = numero de la mision en hexadecimal, 1 digito)
 *   game_s_bin                    textos del juego (informes, mensajes, rangos, menu, titulo...): del idioma, no de la campana (assets/game_es.ini)
 * Codigo portable (C89, solo stdio): lo usan la aplicacion QL, los tests de PC y las herramientas. */
#ifndef SC_CAMPANA_H
#define SC_CAMPANA_H
#include "types.h"
#include "sc_misiones.h"

#define SC_CAM_FICHERO "spacecrusade_s_cam"     /* campana por defecto */
#define SC_GAME_FICHERO "game_s_bin"            /* textos del juego por defecto (la aplicacion elige game_<L>_bin segun L$) */
#ifndef SC_CAM_DIR
#ifdef PLAT_QL
#define SC_CAM_DIR "flp1_"                      /* tests en QL (la aplicacion usa el prefijo D$ de SuperBASIC) */
#else
#define SC_CAM_DIR "build/final/"               /* directorio de los tests de PC */
#endif
#endif

/* Carga la campana `cam` (nombre de fichero, p. ej. "spacecrusade_s_cam") del directorio/dispositivo `dir` (con su separador final:
 * "flp1_", "win1_", "build/final/"). Antes de tocar nada comprueba la campana entera: si falla, la campana que hubiera cargada sigue intacta.
 * 0 = ok; <0 = error (sc_campana_error() da el texto). */
int  sc_campana_cargar(const char *dir, const char *cam);
/* Carga los textos del juego (game_<L>_bin: informes, mensajes, rangos, menu, titulo...): se hace una vez al arrancar y no cambia al cargar otra campana. Atomica como la campana. 0 = ok. */
int  sc_game_cargar(const char *dir, const char *fich);
/* Atajo para los tests: carga los textos SC_GAME_FICHERO y la campana SC_CAM_FICHERO de SC_CAM_DIR; si falla escribe el error en stderr. */
int  sc_campana_defecto(void);
const char *sc_campana_error(void);
/* Titulo de la campana de un fichero _cam sin cargarla (lista de campanas). 0 = ok. */
int  sc_campana_titulo(const char *dir, const char *cam, char *tit, int max);

/* datos de la campana cargada */
extern char sc_cam_titulo[48], sc_cam_autor[48], sc_cam_idioma[16], sc_cam_desc[256];
extern int  sc_cam_cargada;                     /* 1 = hay una campana cargada */
extern int  sc_cam_nmis;                        /* misiones de la campana cargada (1..12; "misiones = N" de la ficha) */

#endif

/* sc_textos.h - textos del juego. Ya no estan en el codigo: los carga sc_campana.c de la campana en disco (doc/campanas.md); acentos = codigos 0x80..0x85
 * de la fuente. Los punteros apuntan a memoria estatica de sc_campana.c y valen hasta la siguiente carga; antes de cargar nada son cadenas vacias. */
#ifndef SC_TEXTOS_H
#define SC_TEXTOS_H
#include "sc_ui_ids.h"                   /* TX_<CLAVE>: indices de los textos de la interfaz (generado por tools/campana.py desde assets/game_es.ini) */
#define SC_TXT_FRASE 124
extern const char *sc_txt_mision[12];            /* nombre de cada mision */
extern const char *sc_txt_briefing[12];          /* lineas separadas por \n, <= 30 caracteres */
extern const char *sc_txt_secundaria[12];        /* texto de la mision secundaria (mensaje de la nodriza) */
extern const char *sc_txt_objeto[12];            /* nombre del objeto del objetivo principal ("" si no hay) */
extern const char *sc_txt_entidad9[12];          /* nombre de las entidades de tipo 9 de la mision (escombros, panel, huevos) */
extern const char *sc_txt_informe[13];           /* textos del informe final (indice sc_resg.texto) */
extern const char *sc_txt_msg[22];               /* mensajes de la barra de estado del original */
extern const char *sc_txt_rango[6];              /* Sargento .. Capitan Supremo */
extern const char *sc_txt_alien[9];              /* 0 blip, 1..7 tipos, 8 escombros */
#define SC_TIT_LINEAS 18
extern const char *sc_txt_menu[3];               /* botones del menu principal: grupos, mision, expansion (con marcas de tinta {N}) */
extern const char *sc_txt_titulo[SC_TIT_LINEAS]; /* pantalla del titulo: una linea por fila de celdas desde la 6 (marcas de tinta {N}, que siguen valiendo en las lineas siguientes) */
extern char sc_txt_ganada[SC_TXT_FRASE], sc_txt_perdida[SC_TXT_FRASE], sc_txt_titulo_informe[SC_TXT_FRASE], sc_txt_minimos[SC_TXT_FRASE];
/* textos de la interfaz ([interfaz] de game_<L>.ini): TXT(TX_...) devuelve la cadena del idioma cargado ("" antes de cargar o si el indice no vale); valen hasta la siguiente carga */
const char *sc_ui(int k);
#define TXT(k) sc_ui(k)
#endif

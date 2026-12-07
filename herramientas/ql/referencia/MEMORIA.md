# Memoria de QMac justo despues de arrancar (6-nov-2026)

Medido en sQLux (Minerva 1.98 + TK2, imagen completa, QIMSI, sin abrir nada). Nota de analisis, sin cambios de codigo.

## Configuracion de la medida
- El QL base de este proyecto tiene **640 Kb de RAM** = 32 video + 96 internos + 512 de ampliacion. En sQLux eso es **`RAMTOP = 768`**
  (RAMTOP es la direccion del tope de la RAM, no la cantidad; la RAM empieza en `$20000`).
- `make memtest` usa por defecto `RAMTOP = 640` (512 Kb de RAM: 128 Kb menos que el QL real). Para medir como el QL real:
  `make memtest MEMINI="'RAMTOP = 768'"`.
- Resultados: RAMTOP 640 = **166 Kb libres**; RAMTOP 768 = **292 Kb libres** (el usuario ve 283 Kb en Acerca de; los 9 Kb de diferencia no
  se han explicado: seguramente otro .INI/drivers). Las cifras de `docs/DRIVERS.md` (177 Kb) son de la RAM de 512 Kb.
- **Toolkit II es necesario** (el nivel 2 de ficheros con directorios esta en TK2, no en la ROM). Ocupa 19 104 bytes residentes.

## Desglose (RAMTOP 640, bytes)
| Concepto | Bytes | Origen |
|---|---|---|
| Pantalla | 32 768 | fijo |
| QDOS + SuperBASIC + driver WIN | ~20 800 | `FREE_MEM` con solo el BOOT y TK2 (451 584 libres) |
| Toolkit II | 19 104 | `tk2_bin` |
| QMDesk (trabajo) | ~240 000 | libre al entrar en `main`: 210 944 |
| Fuentes `_fnt` (montón) | 40 960 | `qm_fonts_load` |
| Libre | 169 984 | |

El resto del arranque (INI, iconos, drivers, sonido, primera pantalla) no mueve el contador: cabe en el hueco del monton de las fuentes.

QMDesk, por el mapa de `qld -ms`: codigo ~136 Kb (`qm_wm` 30, `qm_gfx` 10, `qm_ctl` 9,5, `qm_fs` 8,7, `qm_desk` 8,6, `qm_dlg` 6, `qm_table` 5,
`qm_drv` 4,7, `qm_gfxa` 4, `qm_list` 4, libc ~15), datos 8,5 Kb, variables sin inicializar ~66 Kb (`qm_wm` 29 de los que 16 son `savebuf`;
`qm_desk` 8,4; `qm_fs` 8; `qm_ctl` 6,1; `qm_gfx` 4,3; `qf` 3; `qf_gfx` 3), pila 8 Kb, ~16 Kb sin desglosar (cabecera del trabajo, canales, arranque).

## Fuentes: los 40 Kb
Cada `_fnt` es UN bloque de `malloc` = tabla de 224 glifos x 8 bytes (1792) + filas de bits + 2 + cabecera de malloc (4, redondeo a 8).
12 fuentes en la imagen (SanFrancisco 18 no va): tablas 21 504 + filas 19 238 + cabeceras/redondeo 98 = **40 840** (medido 40 960).
Por fuente: Helvetica 8/10/12/14 = 2984/3296/3552/4104; Times 8/10/12/14 = 2848/3112/3640/3968; Courier 10/12 = 3032/3312; Century 10/12 = 3256/3736.
Solo se usan 189 de los 224 codigos de cada fuente.

## Ideas estudiadas y descartadas (no merece la pena)
- **Tabla de glifos compacta (6 bytes)**: ahorra ~5 Kb pero cuesta ciclos por caracter en `ql_fstr`/`ql_fblit` (multiplicar por 6 en vez de `lsl #3`,
  extraer `rb` de `roff`, o 7 bytes = direcciones impares = error de direccion en 68008). Descartada: el texto es lo que mas se pinta.
- **Quitar los 35 codigos sin glifo** (~3 Kb): necesita una tabla de indices = un acceso mas por caracter.
- **Carga de fuentes bajo demanda** (hasta ~40 Kb libres en el arranque): QMDesk **no usa ninguna fuente que no sea la del sistema**
  (handle 0, dentro de QMDesk); las 12 `_fnt` solo las piden aplicaciones (`qm_font_find`/`qm_text_font`: QWord, QPaint, Bloc, QSysInfo...).
  Diseno pensado: unidad = un tamano (un fichero `_fnt`), al arrancar solo las cabeceras de 48 bytes (~600 B) para los menus de familias/tamanos,
  cuerpo al primer uso (`qm_font_width`, `gfx_ptext`, `qm_font_render`), sin liberar; si `malloc` falla, `qm_font_find` devuelve la mas cercana cargada.
  Riesgo: huecos de fragmentacion (las fuentes no se liberan y quedarian intercaladas con otros `malloc` de QMDesk) y `malloc` de c68 crece
  probablemente en trozos de `_memincr` = 4096 (inferido: 40 960 = 10 x 4096; no verificado, no se tiene el codigo de la libc). Descartada por poco beneficio.
- **Otros recortes posibles** (no hechos): `savebuf` de 16 Kb (`qm_wm.c`, si no cabe el fondo se repinta con `QE_UPDATE`), pool de 64 controles
  `Ctl` (~100 B cada uno = ~6 Kb; son etiquetas, botones, casillas, listas, paletas y barras sueltas de TODAS las ventanas, no controladores de hardware),
  lista de 100 ficheros del selector (`FC_MAX`), `printf/scanf` de libc (~4 Kb).

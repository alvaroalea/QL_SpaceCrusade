# COMPOSICION.md — pantallas de interfaz como datos (paquete `comp`)

`build/comp.bin` (QLBD, 1 785 B) + `build/comp.h` (`QLC_<PANTALLA>` = clave). Cada clave es un blob **QLCP1** con
las operaciones de dibujo de una pantalla. **Hoy solo se empaqueta `tablero_marco`** (`PANT = []` en `comp.py`): las demas pantallas
(menu_principal, seleccion_grupos, capitulo_menu, setup_equipo, setup_marinos, grupos_hecho, lista_misiones, briefing_m1, informe_mision) las dibuja
la aplicacion con `marco_draw`/`comp_block` y se quitaron de comp.bin; para recuperarlas, anadir sus nombres a `PANT`. Lectura con `qla_bundle_find` (el directorio QLBD es el
mismo; el blob NO es QLA1). Todo big-endian. Pantalla = 256x252 (Spectrum 256x192 x 21/16); las 4 ultimas lineas quedan libres.
Dibuja con las imagenes de `ui.bin` (`ui.h`: `QLA_UI_*`) y la fuente `fuente.bin` (clave 0: imagen 128x176 = 16x16 celdas de 8x11; codigo c -> celda (c&15, c>>4)).
La pantalla empieza en negro (CLS = 0); la primera op no es un borrado.

## Conversion de coordenadas (ya aplicada en los datos)
x_QL = x_ZX (px; las celdas siguen midiendo 8 de ancho). **Y_QL = round(Y_ZX*21/16)**, mitades hacia arriba (fila de celdas r -> y = floor(10,5*r + 0,5): 0, 11, 21, 32, 42...).
Alto de una fila de celdas: 11 si `y % 21 == 0`, 10 si no (paso alterno 11/10). Las teselas de 8x8 estan guardadas a 8x11:
**con paso 11 se dibujan las 11 filas; con paso 10 se omite una fila** (en TILE/TILEMAP la 1, duplicada por la reduccion 8->11). En `TEXT` y en el texto de la aplicacion la fila omitida es la 0 si esta en blanco (letras, cifras: las barras de arriba y de abajo de la S o la E siguen con 2 filas) y, si el glifo tiene tinta en la fila 0 (acentos, signos), la primera repetida entre la 1 y la 3 (`glyph_rows` en `app_comp.c`, `rows_texto` en `tests/comp_ref.py`).
Es la misma regla para `TEXT`, `TILE` y `TILEMAP`. Los glifos grandes (`BIG`, 4x6 -> 4x8) y los bloques se dibujan enteros en la y dada.

## Formato QLCP1
`'QLCP'`, u8 version (=1), u8 0, u16 nops, nops operaciones, u8 0 (fin). Colores = indice QL (0 negro, 1 azul, 2 rojo, 3 magenta, 4 verde, 5 cian, 6 amarillo, 7 blanco);
el brillo ZX se descarta y el color de cada elemento es el **atributo final** de su celda (ya resuelto; el programa no emula atributos).
| op | bytes | significado |
|---|---|---|
| 1 FILL | u16 x, y, w, h; u8 color | rectangulo de papel (celdas con papel no negro). Hoy ninguna pantalla lo usa |
| 2 TEXT | u16 x, y; u8 tinta; u8 n; n codigos | n glifos de `fuente.bin` contiguos, paso 8 px; mascara 1 bit: pixel puesto = tinta, el resto no se toca |
| 3 TILE | u16 clave `ui`, x, y; u8 tinta | tesela mono 8x11 de `marco_tiles` (cajas/botones); como TEXT |
| 4 BLOCK | u16 clave `ui`, x, y; u8 tinta | bloque de `ui_bloques*` con su mascara. Tinta 255 = colores de la imagen tal cual; otro valor = pixeles no negros -> esa tinta |
| 5 BIG | u16 clave `ui`, x, y; u8 tinta | glifo `fuente_mini` (4x8 QL); x multiplo de 4 (comprobado); tinta como TEXT |
| 6 TRAMA | u16 x, y, w, h; u8 papel | tablero de ajedrez: pixeles con (x+y) impar pasan a `papel` (oscurece botones inactivos) |
| 7 TILEMAP | u16 x0, y0 (=0); u8 w, h, nt; nt x u16 clave `ui`; w*h u8 indice (0 = vacio, k = clave k-1); w*h u8 atributo (bits 0-2 tinta, 4-6 papel) | marco del tablero 32x24 (`tablero_marco_tileset`); fila r en y = Y_QL(8r); papel != 0 = rellenar la celda antes |
Las operaciones van en el orden de dibujo (los glifos que sobreescriben a otros elementos ya estan podados; lo que se solapa se pinta despues).
El tablero NO incluye la vista 9x9, el minimapa ni las unidades (se dibujan por codigo con `tiles.bin`/`sprites.bin`); sustituye a `juego.bin` (solo el marco).
Textos largos (briefing/informe) estan solo para la mision 1: el resto sale de `sc_textos` con la misma fuente.

## Verificacion hecha (`make -C assets verificar`, `comp.py`, `comp_verificar.py`)
1. Replay de las ops originales a resolucion ZX == PNG del analisis (0 px distintos en las 9 pantallas; el marco del tablero difiere solo en vista/minimapa dinamicos).
2. Las ops compiladas (con el color resuelto) reconstruyen, en ZX, exactamente el replay: 0 px distintos en las 10 pantallas.
3. Los bytes empaquetados (`comp.bin` + `ui.bin` + `fuente.bin`, QLA1 reales) se reconstruyen a 256x252 y se comparan con la pantalla del analisis escalada: 0,6-4,4 % de px distintos (reescalado por celdas 8->10/11 frente a escalado global; sin diferencias de color ni de contenido).

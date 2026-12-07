# assets/ — hojas editables y paquetes QL

Flujo (todo lo genera `make -C assets`; `hojas.py` es el motor, `qlgfx` el conversor):
```
Original/<hoja>.png        UNA hoja por conjunto, resolucion ORIGINAL del Spectrum (editable)
        + hojas/<hoja>.json   geometria: celda, columnas, separador (1 px negro), nombres, tam, escala_y, paquete
QL-PNG/QL8/<hoja>.png      la MISMA hoja adaptada al QL (factor vertical 21/16; 8 colores), AUTOMATICA, no editar
QL-Manual/QL8/<hoja>.png   retoques del usuario sobre la hoja QL-PNG (misma geometria); si existe, MANDA al empaquetar
build/<paquete>.bin/.h/.json  paquetes QLBD (tiles sprites fuente ui iso comp bitmaps unidades2d; menus y juego = transitorios)
```
Hojas: celdas separadas por 1 px negro opaco (tambien arriba/izquierda). Celda QL = (ancho a multiplo de 4, alto x escala_y):
tiles/sprites 16x21, fuente 8x11 (1,375), marco_tiles 8x11, fuente_mini 4x8, bloques/iso a 21/16 (altura redondeada).
No hay PNG sueltos por sprite: las celdas se cortan en `assets/.work/` (temporal) durante la construccion.

## Editar
1. Retoque en origen: editar `Original/<hoja>.png` dentro de las celdas (no tocar las lineas negras) y `make -C assets`.
2. Retoque en QL: copiar `QL-PNG/QL8/<hoja>.png` a `QL-Manual/QL8/<hoja>.png` y pintar solo con los 8 colores del QL
   (azul, rojo, magenta, verde, cian, amarillo, blanco, negro; alfa 0 = transparente). Misma medida que la de QL-PNG (si no, error). `make -C assets`.
   Una hoja con retoque sustituye entera a la automatica: si luego cambias `Original/`, rehaz el retoque. Bitmaps/pantallas: `QL-Manual/QL8/bitmaps|pantallas/<nombre>.png`.
3. `python3 -I hojas.py construir` (sin `--aceptar`) no toca `build/` si algun fichero ya existente cambia de bytes (comprobacion de regresion); el Makefile usa `--aceptar`.
Otras ordenes: `hojas.py dividir <hoja> <dir>` (hoja -> celdas, inspeccion), `hojas.py componer <hoja> <dir>` (celdas -> `Original/<hoja>.png`),
`importar_analisis.py <analisis/.../assets>` (UI e iso de `zx-analizador` -> Original + hojas/*.json).
`make -C assets verificar` reconstruye las pantallas de `comp` desde los bytes empaquetados (PNG en `tmp-comp/`) y las compara.

## Paquetes (bytes)
tiles 11 668 (55) · sprites 9 322 (37) · fuente 14 132 · **ui 34 993** (239) · **iso 99 552** (166; marinos 12x8: juego 0 = superpuesto del comandante, 1..3 capitulos) · **comp 18 230** (10 pantallas, `COMPOSICION.md`) · **bitmaps 64 608** (titulo y pantalla de carga 256x252) · **unidades2d 30 404** (120 imagenes 16x21 con mascara, clave = fila*8+giro; ver `unidades2d.md`).
Transitorios (los sustituye comp+ui+bitmaps+tablero): menus 360 940, juego 65 632. Claves y nombres en `build/<paquete>.h/.json`.

## Regresion (T011)
tiles, sprites, fuente, menus y juego (.bin/.h/.json) siguen siendo identicos byte a byte a los de antes de reorganizar (md5 tiles f1475628, sprites cb033b7c, fuente f5f716e6, menus b2f4e2448, juego 9b78d848).
La escala vertical de tiles/sprites/fuente se mantiene en `assets.json` (1,3333 / 1,375) para no cambiar esos bytes; las hojas nuevas usan 21/16 (u 11/8 en las de celdas 8x8).
`Original/sprites_regenerar.py` regenera PNG sueltos del extractor antiguo (solo historico: la fuente de verdad son las hojas).
Los binarios son derivados de juegos originales: no se distribuyen (`Original/`, `QL-PNG/`, `build/`).

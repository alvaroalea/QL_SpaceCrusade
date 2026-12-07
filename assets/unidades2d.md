# unidades2d — sprites 2D de unidades (paquete `unidades2d`)

`build/unidades2d.bin` (QLBD, 30 404 B, 120 imagenes QLA1 de 16x21 Mode 8 con mascara de 1 bit: 242 B cada una) + `unidades2d.h`
(`QLA_UNIDADES2D_UNIDADES2D_F<ff>_G<g>` = clave) + `unidades2d.json`. Fuente: `Original/unidades2d.png` (hoja 137x256 de T014, 8 columnas x 15 filas,
celda 16x16, separador 1 px, alfa = mascara), geometria en `hojas/unidades2d.json`, hoja QL en `QL-PNG/QL8/unidades2d.png` (retoque: `QL-Manual/QL8/unidades2d.png`).

## Clave = fila*8 + giro
giro = orientacion-1 (0..7). Orientacion = `(IX+2)` del original: 1 arriba, 2 abajo, 3 izquierda, 4 derecha, 5 arriba-izq, 6 arriba-der, 7 abajo-izq, 8 abajo-der.
Filas: 0 marino BA (rojo) · 1 marino IF (amarillo) · 2 marino UM (cian) · 3 blip · 4 Gretchin · 5 Ork · 6 Robagenes · 7 Marino del Caos · 8 Comandante del Caos ·
9 Androide · 10..13 Acorazado cuadrantes 0..3 · 14 objeto tipo 9 (huevo/panel). Para aliens: **fila = k + 3**, con k = indice de conjunto de `(IX+8)` (0 blip, 1..6 tipos, 7..10 Acorazado, 11 objeto tipo 9).
Fila 3 (blip): el original fuerza orientacion 2.

## Regla de giro y espejo (T014, `bank4:E0FC`)
La hoja ya contiene las 8 orientaciones **resueltas** (sprite base + espejo H + volteo V aplicados): el programa NO gira ni espeja, solo indexa la clave.
Por si se quisiera ahorrar memoria (3 sprites base por conjunto, 68 B): orient. 1 = sprite 0 + volteo V; 2 = sprite 0; 3 = sprite 1 + espejo H; 4 = sprite 1;
5 = sprite 2; 6 = sprite 2 + espejo H; 7 = sprite 2 + volteo V; 8 = sprite 2 + V + H. Las filas blip y Acorazado solo usan las orientaciones validas del conjunto (el resto es relleno).
Aviso: espejar/voltear los QLA1 en ejecucion en Mode 8 exige reordenar pixeles dentro de la palabra; por eso se entregan precalculados.

## Color de grupo de los marinos
Los 5 marinos de un grupo son el mismo sprite `4:CE08` y solo cambia el atributo: BA=2 (rojo), IF=6 (amarillo), UM=5 (cian) (original `E0B2`: C=2 si n<5, 6 si n<10, 5 si no).
Se entregan **variantes precoloreadas** (filas 0, 1, 2): el programa elige fila = indice de grupo; no hace falta paleta ni recoloreado.

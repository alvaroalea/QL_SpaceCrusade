# 08 - Notas para el port a QL

## 1. HAL (Spectrum) frente a logica pura

| Parte | Tipo | Detalle |
|---|---|---|
| Pantalla `0x4000` entrelazada + atributos 8x8 | **HAL** | todo se dibuja con tiles de 8x8/16x16 y atributos por celda; en QL no hay atributos: hay que **resolver el color en los PNG** (ya hechos) y dibujar en Mode 8 (256x256, 8 colores) o Mode 4 (512x256). El juego usa 7 colores + brillo. Las rutinas `84BC` (texto), `8392` (rectangulos), `bank4:E000/E026` (tile 16x16), `E1E0` (sprite con mascara), `893E/894D` (direccion de pantalla), `8587/8857/886F/873F` (limpieza) son HAL puro. |
| Teclado / joystick (`0x9815`, `0x9825`, `0x98A8`) | **HAL** | 8 semifilas + Kempston; sustituir por IPC/QIMI: 5 acciones (arriba/abajo/izq/der/fuego) + Q. El cursor del menu ES un raton con aceleracion: usar raton QL. |
| Interrupcion IM2 `0x9101`, contador `0x9E6D`, `HALT` como temporizador | **HAL** | los retardos son multiplos de 1/50 s (`HALT` x N); en QL usar el contador de 50 Hz de QDOS (o el reloj). |
| Paginacion `0x7FFD` (`922E..9242`) | **HAL** | desaparece (memoria plana). |
| Reproductor AY + datos (bank 6) | **HAL** | sin AY: reproducir los volcados `*.psg` con `QL_GamesAPI/qlsound` (formato **PSG1**; hay que convertir: ver §5). |
| Descompresor LZ `0x7FD4` | HAL/utilidad | portable casi tal cual (C ya hecho en `herramientas/sc_unpack.py` como referencia); **mejor descomprimir offline** (los assets ya estan extraidos) |
| Cargador / turbo / BASIC | HAL | descartar |
| Tablero 40x40, entidades, grupos, misiones, dados, eventos, puntuacion | **logica pura** | memoria plana (`0x9EBD`, `0xA745`, `0xA7BC`, `0xA9A2`); direccionamiento por `IX` a registros de 15/162 B -> `struct` en C. |
| Rutinas "para cada" (`778B/78BD/78EA`) que reciben un puntero a rutina | logica | patron de callbacks por entidad: en C, punteros a funcion o `switch` por tipo de turno. |
| RNG (`95A3`) | logica (dependencia del hardware) | usa el registro **R**; sustituir por un PRNG de 8/16 bits. |
| ROM | -- | **no se usa** (solo el cargador y el texto "This is the 128k Version") |
| Atributos / attribute clash | HAL | no reproducir: los tiles ya tienen 4 atributos propios; convertir a paleta fija. |

Memoria plana: no hay dependencias de contencion ni de timing mas alla de los `HALT`.

## 2. Modulos recomendados y orden de implementacion (6 modulos de logica + 3 de HAL)

Orden (de menor a mayor riesgo; cada uno puede probarse en PC con C89 y el oraculo Z80):

1. **`sc_rng` + `sc_dados`** (95A3/95C5/97CA/97D4/96D3): dados y sumas; verificable por distribucion y con el oraculo (`Sys.call`). Muy pequeno.
2. **`sc_datos`** (cargador de assets): tiles/sprites/fuente (PNG -> QL via `ql-graficos`), textos (`assets/json/textos.json`), 12 misiones (`misiones/mision_NN.json`: `mapa_tiles_40x40`, cabecera 119 B, entidades). Sin logica.
3. **`sc_mapa`** (tablero 40x40 + vista 9x9 + minimapa): `celda_ptr`, scroll, dibujo de tiles; comparable con `assets/graficos/pantallas/mapa_mision_NN.png` y con las capturas `juego_mNN.png`.
4. **`sc_grupos`** (registros de grupo/marinos, rangos, puntuacion, codigo de grabacion, `67A1`/`6705`/`9421`/informe): estructuras de 04 §6; **la disposicion de marinos no esta cerrada** (revisar con el oraculo antes de implementar).
5. **`sc_juego`** (turno de marinos: seleccion, movimiento (casillas cian), disparo (`CD80`), cuerpo a cuerpo (`CE45`), eventos `9490`, creacion de aliens `781A/7860`, objetivos/victoria): **el modulo con mas incertidumbre** (§4).
6. **`sc_ia`** (turno de aliens): **no analizado**; requiere un analisis adicional (puntos de partida en 05 §7). Si el port debe ser jugable antes, una IA simple propia (mover hacia el marino mas cercano / disparar con los dados de la tabla `E0FF`) y marcarla como no fiel.
HAL: `hal_pantalla` (tiles Mode 8, texto con fuente 8x8 de `fuente.png`, cajas de interfaz), `hal_entrada` (raton QIMI + teclas), `hal_sonido` (qlsound: efectos y titulo).

Dependencias entre modulos: datos -> mapa -> grupos -> juego -> ia; dados independiente.

## 3. Memoria necesaria en un QL de 640 KB (estimacion, Mode 8 = 0,5 byte/pixel)

| Recurso | Tamano |
|---|---|
| Tiles (55 usados de 128; 16x16 px -> 128 B; 128 -> 16 KB) | 7-16 KB |
| Sprites (33 x (128 B imagen + 128 B mascara) o 33 x 256 con alfa) | 8,5 KB |
| Fuente (256 x 8 B o glifos de 8x8 en Mode 8: 32 B -> 8 KB) | 2-8 KB |
| Pantallas de interfaz (si se guardan como bitmaps Mode 8 de 256x192: 24 KB cada una; mejor recomponerlas con tiles 8x8 + tilemap `bank4:DD5A` 32x24 como hace el original: ~1,5 KB) | 2-30 KB (hasta ~200 KB si se guardan 8 pantallas completas) |
| Mapas de 12 misiones (1600 B x 12) + cabeceras y registros (3 KB) | 22 KB |
| Textos (cadenas, briefings, informes) | ~12 KB |
| Datos de sonido: 25 efectos PSG (~9 KB como .psg) + tema de titulo (210 KB como .psg; ~6 KB si se porta el reproductor/datos originales o se convierte a PSG1 con notas) | 10-220 KB |
| Estado de juego (mapa vivo 1,6 KB + entidades 0,6 KB + grupos 0,5 KB) | ~3 KB |
| Pantalla QL (Mode 8) x2 (doble buffer opcional con Minerva F3) | 32 KB (+32 KB) |
| Codigo C compilado (c68; logica + HAL) | 60-120 KB |
| **Total** | **~150-300 KB** sin doble buffer ni tema largo; cabe de sobra en 640 KB e incluso en 256 KB; en un QL de 128 KB (BBQL) quedaria justo (pantalla 32 KB + sistema) y habria que streamear los mapas. |
Rendimiento: el original corre en un Z80 a 3,5 MHz con redibujados completos de 9x9 tiles (81 llamadas a `E000` por refresco); un 68008 a 7,5 MHz en C89 deberia bastar con redibujado por tiles sucios (la vista es pequena: 144x144 px).

## 4. Que es fiable y que no (para decidir el alcance del port)
* **Fiable (verificado con el oraculo / volcado)**: carga y mapa de memoria, formato y contenido de tiles/sprites/fuente/pantallas/textos, mapas y cabeceras de las 12 misiones, tabla de aliens por mision y numero de grupos, RNG y dados, tabla de eventos (estructura), musica y efectos (PSG), flujo de menus y controles.
* **Probable (leido, sin probar aislado)**: interpretacion de campos de cabecera/entidades/grupos, resolucion de dano (`A - 9DF4`), eventos concretos, puntuacion.
* **No analizado**: IA de aliens, reglas de movimiento y vision, cartas de equipo y de ordenes, calculo exacto de puntos/rangos, codigo de grabacion, cara B 48K.
Para esas partes: bien se amplia el analisis (candidatos en 05 §7, con `PySys` + ganchos + `call`) o bien se toma la regla del juego de mesa Space Crusade como especificacion y se implementa sin fidelidad al Z80.

## 5. Formatos de salida propuestos (contratos; NO se toca `doc/contratos.md`)
* **Tiles/sprites**: PNG RGBA 1 px = 1 punto, aspecto 1,0, tiles 16x16 (`assets/graficos/tiles/tile_NNN.png`, indice = valor de celda & 0x7F), sprites 16x16 con alfa (mascara original = transparencia; interior sin tinta en negro); `tiles.json`/`sprites.json` con direccion y atributos originales. Color ya resuelto por celda 8x8 (attribute clash conservado). Recomendado a `ql-graficos`: paleta fija de 8 colores (Mode 8) con los 7 colores ZX + brillo mapeado a los mismos 8 (se pierde el brillo).
* **Mapas**: `assets/json/misiones/mision_NN.json` -> `mapa_tiles_40x40` (1600 enteros, fila mayor; bit 7 = flag) + `layout_celdas_40x40` + `cabecera_A745_119B` (hex) + `entidades_A9A2`. Propuesta de contrato binario: `u8 w=40, h=40; u8 celdas[1600]`.
* **Sonido**: `.psg` estandar (cuadros de 1/50 s: pares reg/valor, `FF` fin de cuadro, `FE n` = 4n cuadros vacios); **conversion a PSG1 de `qlsound` pendiente** (no hay PT3: el reproductor es propio de Imagitec; los valores AY por cuadro permiten un conversor tono/volumen -> notas, p. ej. leyendo `R0-R1,R2-R3,R4-R5` (tono), `R6` (ruido), `R7` (mezcla), `R8-R10` (volumen), `R11-R13` (envolvente)). Efectos: 25 PSG de 5 a 163 cuadros (0,1-3,3 s). Titulo: bucle de 9984 cuadros.
* **Texto**: UTF-8 en `textos.json`; en QL mapear `á é í ó ú ñ` al juego de caracteres de QDOS (o al `fuente.png`/`qltext`).

## 6. Riesgos
1. IA de aliens y reglas de movimiento no extraidas (mayor riesgo).
2. El Mode 8 del QL pierde el brillo del Spectrum: hay que rediseñar contrastes (verde de pared brillante vs cian de suelo).
3. Titulo largo (200 s): considerar recortar a la primera repeticion (~60 s) o reescribir.
4. Sin raton en el original: el "raton" es un cursor por teclas; en QL con QIMI la experiencia mejora pero cambian las zonas pulsables (rectangulos de 8x8 px, tabla 04 §9).

# 01 - Carga, bloques, bancos y mapa de memoria

Origen: `ref/Space Crusade - Side 1 - 128K (Dro Soft).tzx` (70 793 bytes, TZX de Vicente Torres, edicion espanola Dro Soft 1992).
Todo lo marcado **(confirmado)** se ha ejecutado en el simulador Z80 de SkoolKit 10.1 (`herramientas/sc_sim.py`); *(probable)* = leido del codigo.

## 1. Cinta (Side 1, 128K) - `tzxlist`

| Bloque TZX | Tipo | Bytes (datos) | Contenido |
|---|---|---|---|
| 2 | 0x10 cabecera | 17 | BASIC `"< CRUSADE>"` LINE 10, 44 bytes |
| 3 | 0x10 datos | 44 | `10 CLEAR 49999 : LOAD "" CODE : RANDOMIZE USR 44544` (BASIC de arranque; `0xAE00` = 44544) |
| 4/5 | 0x10 | 17 / 409 | CODE `"SPACE CODE"` en **0xAE00**, 409 bytes: cargador turbo propio |
| 6/7 | 0x11 turbo | 5 / 6914 | cabecera + **pantalla de carga** (6912 bytes ZX estandar, flag FF) |
| 8/9 | 0x11 | 5 / 14273 | **codigo+datos fijos** -> 0x6600 (bytes 0x6600-0x9DBF aprox.) |
| 10/11 | 0x11 | 5 / 13034 | **banco 0** -> 0xC000 |
| 12/13 | 0x11 | 5 / 13016 | **banco 1** -> 0xC000 |
| 14/15 | 0x11 | 5 / 7716 | **banco 3** -> 0xC000 |
| 16/17 | 0x11 | 5 / 9046 | **banco 4** -> 0xC000 |
| 18/19 | 0x11 | 5 / 5661 | **banco 6** -> **0xE000** (comprimido; 0xC000-0xDFFF queda vacio hasta descomprimir) |

Turbo: piloto 2165 T, sync 714/714, bit0 650 T, bit1 1301 T (cargador propio, ver abajo). Cada bloque de datos lleva una "cabecera" de 5 bytes `00 L H FF cs` previa (L,H = ~longitud-2... ver `sc_tzx2z80.py`).

### Cargador propio (0xAE00, 409 bytes) **(confirmado, desensamblado)**
* `DI`, borra atributos a `0x12`, pone borde 0, lee por `IN A,(0xFE)` con rutina de carga turbo propia (0xAEF7.. : espera piloto, sync y mide los umbrales 156/198/201/212 ciclos; XOR de paridad).
* Paso 1: carga la pantalla a 0x8000 (`IX=0x8000`), la copia a 0x4000 (6912 B).
* Paso 2: tabla en 0xAE76 `[banco][lo][hi]`: `(0,0x6600)(0,0xC000)(1,0xC000)(3,0xC000)(4,0xC000)(6,0xE000) FF`. Para cada entrada pagina el banco (`0x7FFD`, variable de sistema `0x5B5C`), carga la cabecera de 5 bytes y despues el bloque a la direccion indicada (longitud = ~(bytes 0,1 de la cabecera)).
* Sin proteccion de copia, sin cifrado. Acaba con `JP 0x6600` (**entry point**), banco 0 paginado en 0xC000, ROM 1 (`0x7FFD`=0x10).
* Test de 128K: escribe `0x7FFD` y comprueba que se pagina la memoria en 0xC000 (`LD E,(HL); ... OUT (C),A; LD A,E; CP (HL)`); si no, imprime por `RST 16` el texto **"This is the 128k Version"** y se queda en bucle (en 48K hay que usar la cara B).

Reconstruccion: `herramientas/sc_tzx2z80.py` -> `tmp/.../carga/s1.z80` (snapshot Z80 v3 128K, PC=0x6600, SP=0x5F00, IM1, DI), + `bank0..7.bin`. **Verificado**: el snapshot arranca y muestra la pantalla de titulo en el simulador (captura `assets/graficos/pantallas/titulo.png`).

## 2. Mapa de memoria (128K) **(confirmado salvo donde se indica)**

```
0x0000-0x3FFF  ROM (128K ROM 1 = 48K BASIC): el juego casi no la usa (sin RST/CALL a ROM; solo el cargador)
0x4000-0x57FF  pantalla (banco 5).  Se usa 0x4000.. tambien como buffer temporal (la tabla de mapas se descomprime ahi)
0x5800-0x5AFF  atributos
0x5B00-0x65FF  libre (0x5B5C = copia de 0x7FFD en el sistema 128K)
0x6600-0x9DBE  CODIGO + tablas del juego (memoria fija, banco 2 y 5)   [14273 bytes cargados]
0x9000-0x9100  tabla IM2: 257 bytes 0x91 (ISR en 0x9191 -> JP 0x9101)
0x9DBF         base de IY (flags/variables del juego, IY+0..0x56): 0x9DBF-0x9EBC
0x9EBD-0xA4FC  MAPA del tablero: 40x40 bytes (fila*40+col)
0xA4FD-0xA55F  temporal 36 B (tile compuesto), 0xA561 temporal 68 B (sprite)
0xA745-0xA7BB  cabecera de mision (119 B) copiada de bank0
0xA7BC-0xA99D  3 registros de grupo (capitulos) de 162 B
0xA9A2-0xABF9  40 entidades de 15 B ; 0xABFA entidad especial (objetivo)
0xAE00-0xBFFF  buffer de 4608 B (descompresion de textos/pantallas; originalmente sobre el cargador)
0xC000-0xFFFF  banco paginado por OUT 0x7FFD (bits 0-2): 0,1,3,4,6 usados; 7 sin usar; 2 y 5 fijos
```

Paginacion (rutinas en 0x9219-0x9247, **confirmado**): `0x922E` banco 0, `0x9233` banco 1, `0x9238` banco 3, `0x923D` banco 4, `0x9242` banco 6 (todas ROM 1, pantalla normal; mantienen `0x5B5C`). La ISR guarda/restaura el banco actual.

| Banco | Contenido (confirmado ejecutando) |
|---|---|
| 0 | **logica del juego**: biblioteca de callbacks por entidad (0xC000-0xC4A0), combate/disparo (0xCD80-0xD480), informes, **tabla de misiones** (0xE1A8: 12 punteros u16; registros 0xE98D-0xF2E7), tablas de armas (0xE094) y aliens (0xE0FF), tabla de capas de mapa comprimida 0xE1C0 (4800 B -> 12 mapas de 400 B) |
| 1 | codigo/datos de dibujo de unidades y efectos (0xE208 `draw`, 0xE297); se pagina con `0x9233` al iniciar mision y al dibujar |
| 3 | **textos** (0xC000-0xCDB5, mensajes de 19 B en 0xC568, nombres, misiones), flujos comprimidos de informes (0xCDB6) y briefings (0xD214), **fuente** (0xD75A, 2 KB) y grupos por defecto (0xDC3C, 486 B) |
| 4 | **graficos**: iconos, tiles (tabla 0xCD9C -> bloques de 36 B), sprites 16x16 con mascara (0xD378, 33x68 B), mapa del interfaz comprimido (0xDD5A 32x24 + atributos 0xDF96) y **codigo de dibujo del tablero** (0xDFC1-0xEAAC, almacenado como "literal" de 2796 B) |
| 6 | **sonido**: reproductor AY + datos. Se descomprime en tiempo de ejecucion a 0xC000: desde 0xE7EB (5684 B, reproductor+tema de titulo) y mas tarde desde 0xE000 (2588 B, reproductor+25 efectos, resto de la partida) |
| 5, 2 | pantalla / memoria fija 0x8000-0xBFFF |
| 7 | no se usa (sin pantalla alternativa) |

## 3. Compresion **(confirmado)**
Un unico descompresor LZ (rutina fija `0x7FD4`, entrada `HL`=origen, `DE`=destino, termina en byte 0). Codigos: `01-1F` literales; `20-3F` literales largos; `40-5F` relleno corto; `60-7F` relleno largo; `80-9F`/`A0-BF` copia de 2/3 bytes a distancia corta; `C0-FF` copia larga. Reimplementado y validado byte a byte contra la rutina original en `herramientas/sc_unpack.py` (las 19 diferencias frente a la memoria viva son variables del reproductor de musica).
Flujos usados: `bank6:E7EB`->0xC000, `bank6:E000`->0xC000, `bank0:E1C0`->0x4000 (4800 B, mapas), `bank3:CDB6`/`D214`->0xAE00, `bank4:DD5A`->0xAE00, `bank4:DF96`->0x5800.

## 4. Cara B (48K, contraste) **(confirmado: bloques y cargador; resto no analizado)**
`SPACE CODE` en 0xEF00 (270 B; mismo cargador), pantalla, **un solo bloque de 34 833 B en 0x66D0** (entry 0x68B6; pila en 0x0000), y despues **11 bloques de mision de 425-786 B** (cabecera `[n_mision] 0f ..` = la cabecera de 119 B de 128K + el mapa de 400 B de esa mision) y bloques de 3 bytes de relleno. El codigo no es identico al de 128K (reubicado, sin bancos; graficos/fuente en otra disposicion; no se hallan las mismas tablas de tiles/sprites en los mismos bytes). Los textos si coinciden (`SELECCIONA MARINO`, `ACORAZADO`...). En 48K faltaria la mision 12 en cinta (hay 11 bloques, la 12 puede cargarse en otro lugar; sin verificar). Util solo como segunda referencia de datos; **no se ha portado su logica**.

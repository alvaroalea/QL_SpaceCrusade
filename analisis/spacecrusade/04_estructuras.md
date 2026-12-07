# 04 - Estructuras de datos

Marcas: **(C)** confirmado ejecutando/volcando; *(P)* probable (leido del codigo o inferido de valores); *(?)* desconocido. Direcciones `banco:dir` solo en 0xC000+; el resto es memoria fija. Todos los datos extraidos estan en `assets/json/` y `assets/musica/`.

## 1. Tablero (mapa) **(C)**
* RAM `0x9EBD`, **40 x 40 bytes**, fila mayor (`idx = y*40 + x`, rutina `0x9B9E`: `E`=x, `D`=y, devuelve `HL`=direccion y CF=dentro). 1600 bytes (`LDIR` de 0x063F en `0x7626`).
* Byte de celda: **bits 0-6 = tile** (indice en la tabla de tiles `bank4:CD9C`, 128 punteros), **bit 7 = flag de celda** (visible/revelada *(P)*: en `0x7681` se recorre una lista y se pone `RES 7`; el panel `0x9A4A..` fija celdas a `0x0F|bit7`). Rangos de valor (inferidos de `bank4:E000/E0B2/E1AA` y de las renders de `assets/graficos/pantallas/mapa_mision_NN.png`) *(P)*: `0x00` vacio (negro), `0x01-0x1F` suelo/pared/esquinas (`0x03` suelo, `0x15,0x1A` muros), `0x22-0x26` **puertas** (las `0x23-0x26` pasan por `E1AA`: se convierten a `0x0D` si el flag `(IY+0x42)`), `0x30-0x3F` **casillas de aterrizaje coloreadas**: `valor & 0x0F` < 5 rojo (Blood Angels, 5 casillas = comandante+4 marinos), 5-9 amarillo (Imperial Fists), 10-15 cian (Ultra Marines) (`E0B2`: el atributo de los 4 cuartos del tile se sustituye por 2/6/5), `0x40-0x7F` unidad dibujada (`E14F`), `0x8F` celda vacia especial. El tile se pinta con la tabla `CD9C` (valor & 0x7F).
* Valores usados en las 12 misiones (confirmado en `assets/json/misiones/mision_NN.json`): 0x00-0x08, 0x11-0x1F, 0x20, 0x22-0x26, 0x30-0x34... (ver tiles abajo). 0x00 = vacio/negro (fuera de casco), 0x03 = suelo, 0x15/0x1A = pared.
* **Capa base comprimida** (bank0:E1C0, 4800 B = 12 x 400 B; `0x765D-0x7676`): 4 celdas por byte, 2 bits cada una leidos de izquierda a derecha: `00`->0x20, `01`->0x00, `10`/`11`->0x10. Se escribe en 0x9EBD y despues el codigo (`0x8857`, `0x886B` y el codigo de mision) genera los tiles de pared/puerta sobre ella. En `assets/json/misiones/mision_NN.json`: `layout_2bits_400B_bank0_E1C0` y `layout_celdas_40x40`; **la tabla final lista para usar es `mapa_tiles_40x40`** (RAM tras empezar la mision, antes de mover nada).
* Vista: ventana de **9 x 9 tiles de 16x16** px, origen `(9E45)` = (x,y) recortado a 0..31 (`bank4:DFC1`: `HL -= (4,4)`; `9579` limita a 32x32); cursor/scroll con flechas en los bordes del marco.

## 2. Tiles del tablero **(C)** (`assets/json/tiles.json`, `assets/graficos/tiles/`)
`bank4:CD9C` = 128 punteros u16 -> bloque de **36 bytes**: `attr_TL, attr_TR`, 16 bytes de la mitad superior (2 bytes por linea, 8 lineas), 16 bytes de la inferior, `attr_BL, attr_BR`. Color por celda 8x8 (4 atributos por tile). El dibujo (`bank4:E026`) hace `LDI` de los atributos + 32 bytes. 55 tiles validos (0..0x?? ver json). Los celdas con bit6 (`E14F`) son **unidades**: `A = valor & 0x3F`, `9974` -> indice de sprite; si >= 0x38 se toma de la tabla `0x9970+(A-0x38)`.

## 3. Sprites **(C)** (`assets/json/sprites.json`)
33 bloques de **68 bytes** en `bank4:D378`: `attr(2) | mascara(32) | imagen(32) | attr(2)`; 16x16 px. Composicion (`bank4:E1E0`): `fondo = (fondo AND mascara) OR imagen`; del atributo del sprite se toma ink+flash, **el paper y el brillo vienen del fondo** (mascara 1 = transparente). Conjuntos por tipo de unidad: `bank4:CDF0` (12 punteros: `D378, D668, D404, D800, D59C, D734, D4D0, D8CC, D954, D9DC, DA64, DC4A`); cada tipo usa hasta 3 imagenes (offsets 0x00/0x44/0x88) y la tabla `bank4:E12F` (8 entradas de 4 B: `offset16, flags, 0`; `flags` bit0/bit1 = espejo horizontal/vertical *(P)*) para obtener las 4-8 orientaciones. Sprite 0 = cursor/mira; 1 = rejilla de movimiento.

## 4. Mision (cabecera de 119 B en 0xA745) **(C valores; P semantica)**
Copiada desde el registro de la mision por `0x67A1` (`HL = bank0:E1A8 + 2*n` -> puntero; `LDIR 0x77` a 0xA745; `n` = indice 0-11 en `0x9E04`). Registros en `bank0:E98D, EA67, EB79, EC4B, ECFA, EDBA, EE57, EF14, EFE6, F0AC, F155, F214` (longitud 157-274 B; el resto del registro = **codigo de inicializacion propio de la mision + listas de coordenadas**).
| Offset | Contenido |
|---|---|
| +0x00 | 0x0F (M1..M8), 0x14 (M9..M12) *(?; probable limite de turnos: coincide con "TURNOS RESTANTES")* |
| +0x01..0x04 | 04 / 06 / 05 ... y 00,14,28.. *(?)* |
| **+0x05..+0x24** | **8 grupos de 4 bytes** = nº de aliens del tipo k (k=1..8) segun el nº de grupos de marinos desplegados `g` (0..3): byte = `hdr[5+4k+g]`. Lo lee `0x750F` (`C = 0x6705()` = nº de grupos activos; `LDI` x8 con paso 4 a la tabla viva `0x9E8F`, decrementada al colocar aliens en `0x7860`). M1: g=1 -> `[14,8,1,4,1,1,1,0]` **(C)** |
| +0x2A (A76F) | valor que se escribe en la tabla de aliens (tipo 9, campo 4) *(P)* |
| +0x31 (A776) | palabra -> (IY+0x1F/0x20) *(?)* |
| +0x33 (A778) | -> `0x9DDD` *(?)* |
| +0x37 (A77C) | multiplicador de puntos por nº de grupos (`9421`: `HL = n_grupos * L + suma(contadores)`) *(P)* |
| +0x39..0x4D (A77E..A792) | 3 rectangulos `(x,y)+(w,h)` (uno por grupo) = **zonas de aterrizaje/despliegue** (se pintan con `bank0:C068` y el tile 0x12 rojo) *(P)* |
| +0x3D (A782) | 3 registros de 9 B por grupo: `[flags, x0,y0, x1,y1 ...]` zona/entrada del grupo (usado en `0x75AB`) *(P)* |
| +0x5D (A7A2) | puntero a lista de celdas (pares x,y terminados en 0xFF) que se marcan como muros/rubble *(P)* |
| +0x5F (A7A4) | puntero (bank3) al texto de la **mision secundaria** (se imprime tras "MISION SECUNDARIA:" `bank3:C176`) **(C: los 12 punteros apuntan a textos coherentes, ver 06)** |
| +0x61 (A7A6) | puntero a **rutina de inicializacion de la mision** (p. ej. `bank0:EA04` M1), llamada con `CALL (HL)` en `0x7556` **(C)** |
| +0x65 (A7AA..) | punteros a datos/recursos de la mision *(?)* |
| +0x69 (A7AE) | puntero (bank0:DC4A..) usado por `0x92C3` para imprimir el nombre del objetivo *(P)* |
| +0x6B (A7B0) / +0x71 (A7B6) | parches de 2 bytes a `bank1:E264/E266` y `E268/E26A` (colores/animacion de la mision) *(P)* |
| +0x6F (A7B4) | 2 bytes a `bank4:CE06` (**atributos de los tiles de pared**: colores distintos por mision) *(P)* |
| +0x6D (A7B2) | puntero (bank3:C70A..C78A) a la cadena de 16 B del **objeto del objetivo principal** ("RECIP. CEREBRO" M4, "ARMA" M5, "RADIACTIVO" M7, "ENERGIA NUCLEAR" M8, "PUNTO DEBIL" M10, "PANEL" M11, "CUBO DEL CAOS" M12; 0 en M1,2,3,6,9) **(C)** |
| +0x73 (A7B8) | puntero a una cadena de 16 B que `0x74DB` **copia a `bank3:C8D2`** (nombre de la entidad tipo 8): "ESCOMBROS" (M1,M2), "PANEL" (M3,M5,M12), "HUEVOS" (M8,M9); 0 = ninguna **(C)** |
| +0x75 (A7BA) | puntero a nombre/numero de mision (se imprime tras `INFORME DE MISION`) *(P)* |
Tabla de aliens por mision (confirmada, `assets/json/misiones.json`, clave `aliens_por_tipo_segun_numero_de_grupos`):

| M | 1 grupo (g=1) tipos 1..8 | M | 1 grupo |
|---|---|---|---|
| 1 | 14,8,1,4,1,1,1,0 | 7 | 28,16,1,4,1,4,1,**100** |
| 2 | 14,8,1,0,0,4,1,0 | 8 | 14,8,32,3,2,3,0,0 |
| 3 | 28,16,1,4,1,4,1,0 | 9 | 14,0,32,3,2,0,1,0 |
| 4 | 28,16,1,4,1,4,1,0 | 10 | 14,8,3,7,3,3,1,0 |
| 5 | 28,16,1,4,1,4,1,0 | 11 | 28,16,0,4,1,3,1,0 |
| 6 | 28,16,1,4,1,4,1,0 | 12 | 28,16,32,4,1,3,1,0 |
Correspondencia tipo -> nombre *(P; de la tabla de nombres bank3:C842: GRETCHIN, ORK, ROBAGENES, MARINO DEL CAOS, COMANDANTE CAOS, ANDROIDE, ACORAZADO, NO IDENTIFICADO)*: 1 Gretchin, 2 Ork, 3 Robagenes (huevos/adultos: 32 en M8/9/12), 4 Marino del Caos, 5 Comandante del Caos, 6 Androide, 7 Acorazado, 8/9 objeto especial (ESCOMBROS...). M7 "100" = fuente radiactiva (falsos blips).

## 5. Entidades **(C estructura 15 B; P campos)**
`0xA9A2`, **40 entradas de 15 bytes** (iteradas en `0x77AB`: `B=0x28`, paso `0x0F`) + entrada **especial** `0xABFA` (indice 40, objetivo de la mision: en M1 `11 22 01 00 03 00 00 00 00 07 28` = tipo 7 Acorazado en (17,34)).
`+0 x, +1 y` (celda), `+2` orientacion/frame (1..5), `+3` flags/ultima celda leida, `+4` estado (1 = activa), `+5..+7` *(?)*, `+8` bit7 = oculta/ no revelada (0xFF = libre), `+9` **tipo** (1..8; 9 = marcador fijo, 12 en M1; `7` = acorazado), `+0A` indice, `+0B` puntos de vida/valor *(P; aleatorio `{3,5,6}` ... `0x78AF` al crear tipo 4/5)*, `+0C` bit7 = activo, `+0E` bit7 = visible/revelado.
Entidades de tipo 9 (12 en M1, posiciones fijas: p. ej. (7,10),(7,11),(8,11),(31,10),(32,10),(32,11),(7,29),(8,29),(7,30),(32,29),(31,30),(32,30)) *(?)*: funcion sin confirmar.
Creacion aleatoria de aliens: `0x781A`: elige hasta 80 veces una celda aleatoria (`rand` con `(9DE6),(9DE7)` + offset `(IY+25/26)`) cuyo tile `& 0xF0 == 0` y, para esa celda, hasta 10 intentos de tipo `C = rand(8)+1` (rechaza 6) con existencias en `9E8F[C]`; fija `(IX+2)=rand(4)+1`, `(IX+0B)` de `{3,5,6,..}` si tipo 4/5.

## 6. Registro de grupo (capitulo) 162 B x3 **(C tamanio/valores; P campos)**
`0xA7BC` Blood Angels, `0xA85E` Imperial Fists, `0xA900` Ultra Marines (por defecto desde `bank3:DC3C`, 486 B). Persisten entre misiones y se codifican en el **codigo de grabacion de grupo** (ver 05).
`+0` id capitulo (1..3), `+1` **rango** 1..6 (Sargento, Teniente Junior, Teniente Senior, Capitan Junior, Capitan Senior, Capitan Supremo; textos `bank3:C7C9..`), `+3` flags: bit7 = mision cumplida, bit6 = objetivo logrado, `+4` bit7 = bonificacion *(P)*, `+5` contador, `+7/+8` mascara de misiones superadas (1 bit por mision, `6B3A`), `+9/+A` idem para la 2a pasada, `+0C` bit7 = grupo activo en esta mision, `+0D` bit7 = grupo presente (seleccionado), `+0E`, `+0x16..` copia de estado, `+0x30..+0x39` **10 contadores** (bajas por categoria; sumados en `9421` para la puntuacion y acumulados en `946E` desde la tabla viva `0x9E35`), `+0x3C,+0x3D` posicion (x,y) del marino actual, `+0x3E` ... , `+0x3F` **tipo de arma** del marino actual (0..9), `+0x41` bit7 = marino activo, `+0x42` rango del marino, `+0x45/46` municion/ordenes, `+0x4A..+0x4C` flags (bit7 de `+0x4A` = fuera de juego; `+0x4C` = comandante), y **6 subregistros de 19 B** desde `+0x30+...` (comandante + 4 marinos + 1) con `[x,y,arma,equipo,...]`.
Nombres: ENGEL, O'CONNELL, DAILEY, SIMPSON (Blood Angels, `setup_marinos.png`); resto en `bank3:C842+`. **La disposicion exacta byte a byte de los marinos no se ha completado (?).**

## 7. Armas y combate (tablas de bank0) **(C valores; P semantica)**
* `bank0:E094` (stride **10**, indice por tipo de arma/unidad `0..9`; accesible con `0x9594`: `HL = base + D*stride + E`): `[pes_dados, lig_dados, e2,e3, ptr_rutina_A(16), ptr_rutina_B(16), cuenta, ...]`. Datos (hex):
```
E094: 00 02 00 00 A494 9566 06 00 | 02 00 00 02 C494 74D2 06 00 | 02 02 00 00 A494 9566 06 00 | ...
```
Los dos primeros bytes se cargan en `(9DF1)` (dados pesados) y `(9DF2)` (dados ligeros) antes de llamar a `0x95D4` **(C)** (`0x8C35/0x8C39`: `lig=0, pes=2`, `0x8C8A`: `lig=0, pes=1`...). Vuelcos completos en `assets/json/misiones/` (registros) y en 04 anexo.
* `bank0:E0FF` (stride **6**, indice = tipo de alien 1..7): `[a b c d e f]`: 1: `00 01 00 02 00 08`; 2: `00 02 00 02 01 06`; 3: `02 00 00 00 03 08`; 4: `00 02 00 02 02 06`; 5: `00 02 02 00 02 06`; 6: `02 00 00 03 02 04`; 7: `02 02 02 00 04 04` *(P: los dos primeros bytes = dados pesados/ligeros del alien, `CE54-CE5E`; el resto = movimiento / puntos de vida / valor; sin confirmar)*.

## 8. Eventos de alien **(C)** tabla en `0x8B65`
Byte `0x03` (reinicio del contador) + 13 entradas de 3 bytes `[contador=1, handler16]`: `8BDB 8BE3 8BEB 8BF3 8D2B 8D4B 8D71 8D8D 8DF4 8C70 8B8D 8BCC 8E55`. `0x9490` elige `rand(13)`, decrementa el contador de esa entrada y, si llega a 0, lo reinicia a 3 y **ejecuta el handler**. Mensajes (`bank3:C568`, 19 B por mensaje, indice en `A` de `0x93ED`): 7 AUTODEFENSAS (`8D8D`), 8 TRAMPA EXPLOSION (`8DF4`), 11 CONTROLES PRINCIP. (`8BCC`), 13 ANDROIDE SUICIDA, 14 FALLO DE ANDROIDE (`8D2B`), 15 ASALTO MECANICO (`8D71`), 16 ATAQUE PSIQUICO (`8D4B`), 21 REINO DEL CAOS (`8C70`), 4 MALFUNCIONAMIENTO / 6 ARMA INTERFERIDA / 9 SIN MUNICION (`8BDB/8BE3/8BEB`: ponen el bit7 de `(IX+0x2D/2E/2F)` del marino elegido por `0x8EF5`), 10 DEFENSA, 12 SELECC. COMPUERTA.

## 9. Variables globales (IY = 0x9DBF) **(P salvo las marcadas)**
`9DDE/9DDF` posicion objetivo, `9DEE` arma actual, `9DF1` dados pesados **(C)**, `9DF2` dados ligeros **(C)**, `9DF3`, `9DF4` suma de todos los dados tras `95D4` **(C)**, `9DF5` maximo de pesados **(C)**, `9E04` mision (0-11) **(C)**, `9E0A` capitulo/turno?, `9E0B` ?, `9E2A/9E2B` estado del RNG **(C)**, `9E2D..9E34` 8 resultados de dados ligeros, `9E31..9E34` 4 de pesados **(C)**, `9E35..9E3E` 10 contadores de la mision, `9E43` coordenadas, `9E45` origen de vista, `9E47/9E49` cursor **(C)**, `9E4D..` cola de teclado/estados, `9E6D` contador de cuadros **(C)**, `9E8F..` existencias de aliens por tipo **(C)**, `9E9C..9EA3` teclas (8 semifilas) **(C)**, `9EBB` puntero a la tabla de zonas pulsables de la pantalla **(C)** (registros de 10 B: `handler16, 4 bytes de parametros, x, y, w, h` en celdas de 8 px; ej. en `bank4:DD43`), `9DBF+0x56` atributo actual de texto, `9DBF+0x39` flag "terminado".

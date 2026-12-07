# 10 - Interfaz como composicion y modo isometrico 3D (T010)

Marcas: **(C)** confirmado ejecutando el original (oraculo Z80) y comparando byte a byte; *(P)* probable. Regenerar y verificar: `herramientas/verificar_t010.sh` (~1 min).
Herramientas nuevas: `sc_iso.py` (renderizador iso en Python), `sc_iso_verif.py`, `sc_iso_extract.py`, `sc_hoja.py` (hojas con separadores), `sc_ui_traza.py` (ganchos en las primitivas de dibujo), `sc_ui_replay.py` (reconstructor), `sc_ui_extract.py`.

## 1. Modo isometrico 3D

### 1.1 Boton y cuando se ve **(C)**
* Boton **(29,20) 2x2 celdas** = zona `bank4:DD93` de la tabla `9EBB` (10 B: handler `C7AB`, x=29,y=20,w=2,h=2). Handler `bank0:C7AB`: alterna el **bit 7 de `(IY+0x11)` = `0x9DD0`** (modo iso on/off; se dibuja con atributo `0x45` apagado y `0x4F` encendido, `fija:81AE`). Ojo: con un marino seleccionado el primer clic puede no registrarse (hay que repetirlo hasta que `9DD0` bit 7 = 1).
* El modo **no cambia el tablero de forma permanente**. Solo se usa para mostrar una vista puntual: `(IY+0x10)` bit 7 (`0x9DCF`) = "dibujar la vista en isometrica". `fija:9924` (dibujo de la vista) hace `BIT 7,(IY+0x10)`: 1 -> `JP 9B7A` (pagina bank1 y llama a `bank1:DFBE`), 0 -> vista 9x9 plana (`bank4:DFBF`). Quien lo activa:
  * `bank0:CF79` (clic en el **minimapa** (21,9) 10x10 celdas): fija el centro `(9DCC)=(x,y)` = (pixel_x-168)/2, (pixel_y-72)/2; si `9DD0` bit 7: `SET 7,(IY+0x10)`, redibuja (iso), espera a soltar el fuego (`9802`) y `98EC` lo borra y redibuja la vista plana. **Mientras se mantiene el fuego pulsado se ve la isometrica.**
  * `bank0:CA31` (animacion de disparo): `(9DCF) := (9DD0)`: si el modo esta activo, el disparo se anima en isometrica centrado en el punto medio atacante/objetivo.
  * `fija:8CAC` (resolucion de bajas) y `fija:6FEC` activan `(IY+0x10)` directamente.
* La vista iso ocupa **18x18 celdas de pantalla = 144x144 px en (1,1)** (la misma ventana que la vista plana de 9x9 tiles) y es **monocroma**: se rellena con atributo `0x47` (tinta blanca brillante sobre negro), `bank1:DFF4`.

### 1.2 Renderizador `bank1:DFBE` **(C: Python == original en 84+35+8 capturas, 0 bytes distintos)**
1. `E2D1` limpia el buffer de trabajo `0xAE00` (**32 B/linea, 144 lineas**, hasta `BFFF`): desde el byte 2 de cada linea replica 20 B del **patron de suelo** `bank1:E309` (4 B x 16 lineas = mosaico 32x16 px de la rejilla del suelo). `BFE0..BFFF` = 0.
2. Centro `(9DCC)` recortado a 0..39 (`9579`). `E = x-7`, `D = y-2` (8 bit; fuera de 0..39 = "fuera de mapa"). Posicion de pantalla `(H=y_px=8, L=x_px=0)`.
3. 12 repeticiones de: **tira de 6 celdas** (`E03A`: por cada celda `(x+1,y-1)` -> `L+=0x20`, misma `H`), luego `H+=8; L+=0x10; x+=1`; **tira de 5**; `H+=8; L-=0x10; y+=1`.
   Equivale a proyeccion 2:1: **x+1 -> (+16 px, +8 px)**, **y+1 -> (-16 px, +8 px)**; celda (cx,cy) del mapa -> `X_px = 16*(c - r0)`, `Y_px = 8*(...)` (orden de pintado = de atras adelante; cada tira es una diagonal).
4. Por celda (`bank1:E050`), `v` = byte del mapa (bit 7 = flag): fuera de mapa -> registro `DF3B`; bit 6 (0x40-0x77) -> **unidad** (`E09D`: entidad por `9974`, dibuja solo si `(IX+0E)` bit 7 = visible); `v&0x7F==0x0F` -> registro de mision `(A7B0)`; `v&0x70==0` nada (el suelo es el patron de fondo); `0x30` -> **marino** (`E0C5`); resto -> registro `bank1:E3DA[((v-0x10)*2)&0xFF]` (**el bit 7 de la celda se pierde por el `ADD A,A` de 8 bit**; 0x24 y 0xA4 son lo mismo).
5. **Registro grafico** `bank1:E349` (dibujo) / `E297` (decodificacion): `[w bytes][h filas][flags][mascara w*h][imagen w*h]`. Con `w|0x80`: `[w|80][h][flags][len16][RLE]` y el flujo (PackBits: `n<0x80` literales, `n>=0x80` repite el byte siguiente `256-n` veces) esta **ordenado por columnas**, cada columna = `h` bytes de mascara + `h` de imagen. Composicion: `buf = (buf AND mascara) OR imagen`.
   `flags`: bit7 = x+8 px, bit6 = x-8 px, bit5 = y+8, bits 0-4 = "levanta" la base (`y_sup = y_base - flags&0x1F - h`). Recorte superior (y_sup<0) y **inferior en la linea 143: la ultima linea (143) nunca se dibuja** (`CP 0x8F`). x en pixeles multiplo de 8 (se usa x>>3).
6. Copia final `E000`: 144 lineas de 18 B desde `AE04` a pantalla (columnas de buffer 4..21).
* **Fondo y colores**: pixel 1 = blanco, 0 = negro (atributo 0x47). Mascara 1 = transparente.

### 1.3 Graficos extraidos (todos los de bank1:C000-F2D6; la zona F2D6-FFFF son ceros)
| Hoja (`assets/graficos/iso/`) | Contenido | JSON (`assets/json/iso/`) |
|---|---|---|
| `iso_celdas.png` | 24 registros de celdas (bloques de muro 32x40, losas 32x16, puertas, vacio `DF3B`) + valores de celda que los usan | `iso_celdas.json` |
| `iso_unidades.png` | clases 1-7 y 9 x orientaciones 1-4, ya orientadas (espejo aplicado) | `iso_unidades.json` |
| `iso_marinos.png` | 16 filas x 12 columnas: filas 0..7 marinos normales y 8..15 comandante (8 direcciones); columnas = equipo (0 renegados de la mision 2, 1..3 capitulos) x 3 animaciones (pose +0/+8/+16). Cuerpos de `bank1:E130`; el comandante de cada capitulo lleva el parche de insignia, el resto son copias | `iso_marinos.json`, `iso_marino_parches.json` |
| `iso_objetos_mision.png` | registros propios de cada mision (cabecera +0x6B y +0x71) | `iso_objetos_mision.json` |
| `iso_fondo.png` | patron de suelo 32x16 | `iso_fondo.json` |
Hojas: celda fija (max w x max h de la hoja) con linea negra de 1 px de separacion (tambien arriba/izquierda); origen del contenido `x=1+c*(cw+1)`, `y=1+f*(ch+1)`; el JSON da `x,y,w,h`, direccion, flags, `valores_de_celda` y uso.
* **Unidades**: indice `(IX+8)` (clase) en la tabla `bank1:E244` (4 B: puntero "normal", "alterno"; entradas 0..9: 0 = vacio `CE3E`, 8 = parche de mision A7B0, 9 = parche A7B6). Orientacion `(IX+2)` -> `C = bank1:E23A[ori]` (ori 1..4 -> 3,2,1,0): **bit0=1 usa el puntero "normal", 0 el "alterno"; bit1 = espejo horizontal** (`E26C`, invierte bytes y bits de cada fila). *(P)* clase 1 Gretchin, 2 Ork, 3 Robagenes (alas), 4 Marino del Caos, 5 Comandante, 6 Androide, 7 Acorazado, 9 objeto (huevo/panel) segun el dibujo.
* **Marinos** (celda `0x30+m`, m = 0..14): `(9E16+2m)` = `(IX+3E)` indice 1..24 -> fila `E130+9*(i-1)`: `[flag(bit0=espejo), ptr cuerpo, ptr parche grupo0, grupo1, grupo2]`; solo el comandante de cada grupo (m = 0, 5, 10) aplica su parche `[offset, longitud, datos]` sobre mascara+imagen (A500+offset). La semantica de `(IX+3E)` (direccion x arma, 24 poses) es *(P)*.
* **Marcadores de aterrizaje**: las celdas 0x30-0x3F son marinos aun en la rampa; en el iso se ven como marinos (no hay marca de grupo en iso).
* **Scroll/centro**: el mapa se centra en `(9DCC)` (el mismo centro de la vista plana, sin scroll propio): la celda `(x-7+?...)` se calcula con `E=x-7, D=y-2` como celda de la esquina superior de la primera tira; no hay tabla de transformacion, solo la regla 2:1 de arriba. La celda central cae aproximadamente en el centro de los 144x144 px.

### 1.4 Verificacion **(C)**
`sc_iso_verif.py` pulsa el boton y el minimapa en el original (simulador C), y compara el buffer `0xAE00` (columnas 4..21) con `sc_iso.Iso.render`: 12 misiones x 7 centros (84), 5 misiones con marino desplegado (35) y 2 misiones con 32 entidades inyectadas por POKE (clases 1-7,9 x 4 orientaciones, visibles) (8): **0 bytes distintos**. Ojo: la vista tarda ~50 cuadros en dibujarse; capturar antes de tiempo da diferencias en las ultimas lineas.
No verificado: unidades con `(IY+1A)`/celdas >= 0x78 (no modeladas), dibujo durante la animacion de disparo (CA31), otros fondos de patron.

## 2. Interfaz como composicion

### 2.1 Primitivas (memoria fija) y formato de operaciones **(C)**
Todas las pantallas de menu se construyen con estas rutinas; `sc_ui_traza.py` las engancha y `sc_ui_replay.py` las reimplementa:
| Op (JSON) | Rutina | Argumentos / efecto |
|---|---|---|
| `borra_pixeles` | `8857` | pone a 0 los 6144 B de pixeles |
| `attr_todo A` | `8874` (`886F` = borra+A=5, `886B`) | rellena los 768 atributos |
| `borra_rect A,fila,col,alto,ancho` | `8882` (`8881`: A=0) | borra pixeles del rectangulo y, si A!=0, rellena atributos |
| `attr A,fila,col,alto,ancho` | `88B0` | atributos del rectangulo |
| `trama A,...` | `88E2` | oscurece (AND 0xAA/0x55 alternando) |
| `gfx HL,fila,col,attr` | `8745` | bloque grafico de bank4: `[w celdas|bit7=RLE col][h px|bit7=LZ 7FD4]` + datos fila a fila; atributo `(9E15)` sobre `ceil(h/8)` x `w` celdas |
| `tilemap HL,fila,col` | `86F5` | mapa de tiles con tileset embebido: `[w][h][w*h indices POR COLUMNAS][tiles de 8 B]` |
| `glifo ptr,fila,col,attr` | `8552` (via `8526`/`84BC`/`84D6`) | celda 8x8 de la fuente `bank3:D75A+8*c` con atributo `(9E15)`; codigos 1..0x0C de una cadena = fijan el atributo, 0x0D = salto de linea |
| `tile_marco idx,fila,col,attr` | `844B` (via `8392` rect_fill, `841A`, `8430`) | tile `bank4:E2D4+8*idx`, `idx = fija:848C[A+B]` |
| `texto_grande ch,x,y` | `87DA` (via `84A8`) | caracter 4x6 de `bank3:DB8B`, desplazado `x&7` px, sprite 16x6 con mascara |
| `sprite8788` | `8788` | sprite con mascara `[w][h][flags(bits0-3 = y hot spot)][mascara][imagen]` en (x px, y px); el **cursor** se ignora (se restaura con `8587` antes de capturar) |
| `unpack HL,DE,banco` | `7FD4` | LZ a RAM/pantalla (p. ej. atributos del tablero a `0x5800`) |
La pantalla de **titulo** = pantalla de carga (SCREEN$ estandar del bloque TZX 5, **sin comprimir**, 6912 B) + textos; las 5-6 filas superiores se **disuelven al azar** (`bank0:D9F0-DA59`, usa R): no reproducible pixel a pixel (149 celdas distintas, solo esa zona). Las demas pantallas "bitmap" no existen: todo es composicion.
Los textos largos (briefings/informes) se descomprimen con `7FD4` a `0xAE00` (`6D4F`) y se imprimen con `84BC`.

### 2.2 Pantallas **(C: 0 celdas distintas en 10 de 12; ver tabla)**
Cada pantalla: `assets/json/ui/pantallas/<n>.json` (ops completas desde el ultimo `borra_pixeles`, lineas de texto, verificacion) y `assets/graficos/ui/pantallas/<n>.png` (reconstruida solo con ops+datos del original).
| Pantalla | Elementos | Diferencias vs original |
|---|---|---|
| menu_principal, seleccion_grupos, capitulo_menu, setup_equipo, setup_marinos, grupos_hecho, lista_misiones, briefing_m1, informe_mision | `tile_marco` (cajas), `glifo` (textos), `texto_grande`, `gfx` (botones/iconos/insignias), `attr` | **0 celdas** de 768 (pixeles y atributos) |
| titulo | pantalla de carga + `borra_rect`/`glifo` | 149 celdas (disolucion aleatoria superior) |
| juego_m1 / juego_marino (tablero) | marco: **tilemap `bank4:DD5A`** (LZ, 32x24, indices por columnas, tileset embebido) con `86F5` en (0,0) + **atributos `bank4:DF96`** (LZ -> 0x5800) + `gfx` (botones, retratos, flechas) + `glifo`; vista 9x9 = tiles `bank4:CD9C` (replicado) | 110 celdas de pixeles y 20 de atributos: **minimapa (21,9)-(30,18)** y **casillas de aterrizaje/unidades** de la vista (`E0B2/E14F`, composicion `E1E0` = ya documentada en 03) no replicados; vista plana con tiles normales exacta |
Tamanos comprimidos: tilemap del tablero y atributos: ver `assets/json/ui/tablero_marco.json` (`tamano_comprimido_*`). Las pantallas de menu no usan bitmaps comprimidos propios; solo `gfx` de bank4 (algunos RLE `C4E8,C565,C5AF,C6FF,...`).
No capturadas: seleccion con Imperial Fists/Ultra Marines, LOAD/STATUS, pantallas de cartas de equipo (parte del setup ya cubierto), tableros de misiones 2-12 (mismo marco; cambian el mapa y atributos de pared `CE06`).

### 2.3 Hojas de la interfaz (`assets/graficos/ui/`, JSON en `assets/json/ui/`)
`fuente_hoja.png` (256 glifos 8x8, 16 por fila, `fuente.json` con codigo/caracter), `fuente_grande_hoja.png` (95 glifos 4x6), `marco_tiles_hoja.png` (tiles de caja `E2D4` + `tabla_848C`), `ui_bloques_hoja.png` (50 bloques <=40x32 px: botones SETUP/STATUS/DEL/START/LOAD, iconos de orden, insignias/rangos/retratos en colores) y `ui_bloques_grandes_hoja.png` (6 bloques: marco/cartas), `tablero_marco_tileset_hoja.png` (tileset del marco del tablero + indices y atributos en el JSON). Los bloques con `visto_en_pantallas=false` se localizaron por recorrido de la cadena de bank4 (cabecera plausible) y se pintan con atributo 0x47 *(P)*; `C727`, `C800..C866` y los posteriores a `CB3D` no se han visto en ninguna captura.
Hojas, atributos y que bloque es cada insignia/rango/retrato: sin etiquetar (no se ha jugado un informe por rango); se identifican por direccion.

## 3. Pendiente / incertidumbres
* Minimapa (`bank0/fija 99DE-9A4A`), composicion de aterrizaje (`E0B2`) y unidades 2D (`E14F`) no replicados en el reconstructor del tablero.
* Texto/iconos de las pantallas de capitulos 2-3, LOAD/STATUS y cartas no capturados.
* Etiquetado semantico de bloques `gfx` e `iso` (clases de unidad, poses de marino) *(P)*.

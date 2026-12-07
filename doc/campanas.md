# Campañas: misiones en ficheros

Las misiones (mapa, aliens, plataformas, entidades, reglas, título, briefing...) y los textos del juego **no están en el código**: se leen del disco al arrancar.
Se escriben como texto (mapa en ASCII art), `tools/campana.py` los convierte a binario y el juego los carga con `src/data/sc_campana.c`.

```
campanas/clasica_es/              texto fuente de la campaña clásica en español (las 12 misiones del original)
campanas/classic_en/              ídem en inglés (textos de la edición inglesa del original, `ref/Space Crusade - 128k.tzx`); mismos mapas y reglas
    spacecrusade_s_cam.txt        ficha de la campaña: título, autor, idioma, descripción, número de misiones y nombres de sus ficheros (en `classic_en`: spacecrusade_e_cam.txt)
    mision_01.txt .. mision_12.txt
        │   python3 -I tools/campana.py build campanas/clasica_es build/final        (make campana; el nombre del binario sale del *_cam.txt de la carpeta)
        ▼
build/final/spacecrusade_s_cam    campaña (binario)
build/final/spacecrusade_s_sc1 .. spacecrusade_s_scC      una misión cada uno (X = número en hexadecimal, 1 dígito: 1-9, A, B, C)

assets/game_es.ini                textos del juego en español (informes, mensajes, rangos, menú, título...): del idioma, no de la campaña
assets/game_en.ini                ídem en inglés
        │   python3 -I tools/campana.py juego assets/game_es.ini build/final        (make campana)
        ▼
build/final/game_s_bin            textos del juego (binario SCG1; game_e_bin el inglés)
```

`make app` hace `make campana` (las dos campañas) y mete los 13 ficheros de cada una (y `game_<L>_bin`) en la imagen única `spacecrusade.img` / `.win`.
El idioma se elige al arrancar el juego (menú «ELIGE IDIOMA / SELECT LANGUAGE», antes de la pantalla de carga) y carga `game_<L>_bin` y `spacecrusade_<L>_cam`; si `L$` ya está definida en SuperBASIC no pregunta (en PC: variable de entorno `SC_IDIOMA`, por defecto `s`).
El juego carga `game_<L>_bin` (los textos del juego del idioma) **una vez al arrancar**, antes que la campaña, y no cambian al cargar otra campaña desde el tercer botón.
Los textos fijos del programa están en `[interfaz]` de `game_*.ini`; solo siguen en la imagen las pantallas y botones dibujados en `comp.bin`.

## Cargar una campaña en el juego

* Al arrancar se carga `spacecrusade_s_cam` del dispositivo de datos (`D$`: `flp1_`, `win1_`; en PC `build/final/`). Si falta o está mal, el juego no arranca y dice por qué.
* Menú principal → **tercer botón** (MISIONES EXPANSIÓN): lista todos los ficheros `*_cam` del disco (nombre del fichero abajo, título de la campaña en la lista; en verde la cargada).
  Clic o ENTER sobre una campaña la carga; vuelve al menú con «CAMPAÑA CARGADA» y hay que volver a elegir misión. Si la carga falla se enseña el error y **sigue la campaña anterior**
  (se validan los 13 ficheros antes de tocar nada).
* Para añadir una campaña: copia al disco su `xxx_cam` y los 12 ficheros que nombra (los nombres los fija la campaña, así que dos campañas pueden convivir si usan nombres distintos).

## La ficha de campaña: `spacecrusade_s_cam.txt`

Secciones `[nombre]`; las líneas que empiezan por `#` son comentarios.

| Sección | Contenido |
|---|---|
| `[campana]` | `titulo` (≤47), `autor` (≤47), `idioma` (≤15), `misiones` = número de misiones de la campaña (1..12), `descripcion` (≤255). `\n` = salto de línea |
| `[misiones]` | `N = fichero_binario  fuente.txt` para N = 1..`misiones` (nombre QDOS: letras, cifras y `_`, ≤36). Ni más ni menos entradas que `misiones` |

La ficha ya no lleva los textos del juego (informes, mensajes, rangos, menú, título...): si aparece alguna de esas secciones da error. Con menos de 12 misiones la lista de misiones, los contadores del
registro del grupo (`x/N`) y el ascenso a Capitán Supremo (todas las misiones ganadas) usan N.

## Los textos del juego: `assets/game_es.ini` y `assets/game_en.ini`

Son del juego y del idioma, no de la campaña: se cargan una vez al empezar (`game_<L>_bin`, `L` = `s`/`e` según el `boot`) y siguen igual al cambiar de campaña. Mismo formato de secciones.

| Sección | Contenido |
|---|---|
| `[juego]` | `idioma` y `fichero` = nombre del binario (`game_s_bin`, `game_e_bin`) |
| `[informe]` | los 13 textos del informe final (índice `sc_resg.texto`), separados por una línea `---`; 30 columnas como máximo por línea |
| `[mensajes]` | 22 mensajes de la barra de estado (18 columnas), uno por línea |
| `[rangos]` · `[aliens]` | 6 rangos · 9 nombres de alien (0 blip, 1..7 tipos, 8 escombros), uno por línea (≤40) |
| `[menu]` | los 3 botones del menú principal: grupos, misión, expansión. Van centrados en el botón |
| `[titulo]` | texto de la pantalla del título: hasta 18 líneas, una por fila de celdas desde la 6 (bajo el logotipo); las líneas vacías cuentan. Máximo 32 columnas |
| `[frases]` | `ganada`, `perdida`, `titulo_informe`, `minimos` (≤120) |
| `[interfaz]` | ~150 textos fijos de la interfaz (cartas, nombres de marinos, registro del grupo, mensajes de la partida, informe...) como `clave = texto` (≤47 bytes; entre comillas dobles si empieza o acaba en espacios; `%d`/`%s` los rellena el juego, mismo orden). Las claves son las mismas en todos los idiomas, en cualquier orden de líneas: el índice sale de `assets/ui_claves.txt`, de donde `make campana` genera `src/data/sc_ui_ids.h` (`TX_<CLAVE>`, uso `TXT(TX_...)`) y con el que comprueba cada `.ini`. Al añadir un texto: añade la clave a `assets/ui_claves.txt`, la línea en **todos** los ini y usa `TXT(TX_NUEVA)` en el código; nunca sumes a un `TX_` para llegar a otro (usa una tabla de claves) |

**Para traducir una campaña**: copia `campanas/clasica_es` a `campanas/<idioma>`, cambia `[campana]`, los nombres de fichero de `[misiones]` si quieres que convivan
(p. ej. `spacecrusade_en_sc1`), y traduce los textos de la ficha y de cada misión (`titulo`, `objeto`, `entidad9`, `[briefing]` y `[secundaria]`). El mapa no se toca.
**Marcas de color** (`[menu]` y `[titulo]`): `{N}` con N = 0..7 cambia la tinta (0 negro, 1 azul, 2 rojo, 3 magenta, 4 verde, 5 cian, 6 amarillo, 7 blanco) y, como los atributos del Spectrum, vale también en las líneas siguientes. No cuentan para las 32 columnas.

Los textos van en UTF-8: se admiten ASCII y `á é í ó ú ñ ©` (códigos 0x80..0x85 y 0x7F de la fuente del juego); cualquier otro carácter da error.
Luego `python3 -I tools/campana.py build campanas/<idioma> build/final`. **Para traducir el juego**: copia `assets/game_es.ini` a `assets/game_<idioma>.ini` y cambia `[juego]` (nuevo `fichero`), `python3 -I tools/campana.py juego assets/game_<idioma>.ini build/final`.

## Una misión: `mision_NN.txt`

| Sección | Contenido |
|---|---|
| `[mision]` | `numero` (1..12, el de su sitio en la campaña), `titulo` (≤40), `objeto` (≤24, nombre del objeto del objetivo), `entidad9` (≤24: ESCOMBROS, PANEL, HUEVOS) |
| `[briefing]` | líneas del briefing tal cual (≤30 caracteres por línea; 700 en total) |
| `[secundaria]` | mensaje de la nodriza de la misión secundaria, una línea de texto por línea (≤18 columnas, 12 líneas como máximo, 300 en total). Es el texto que el juego muestra en la zona del tablero cuando sale el evento 10 (aviso con cabecera `nodriza` / `mision_secundaria` / `mensaje_dice` de `[interfaz]` y botón `entendido`); solo sale una vez por misión |
| `[reglas]` | `ranuras`, `refuerzos`, `aparicion` (x y ancho alto), `puntos_muerte` (tipos 1..7), `umbral`, `puntos_objetivo`, `puntos_superviviente`, `puntos_baja`, `puntos_minimos`, `puntos_tipo9`, `armadura_tipo9` (los de `sc_regla_mision`) |
| `[aliens]` | `g0..g3`: 8 números (tipos 1..8) = aliens que salen con 0..3 grupos de marinos (`g0` guarda en el original los puntos por muerte: informativo) |
| `[entidades]` | *(opcional)* `orden = x,y x,y ...` (índice de las entidades fijas) y `x,y = 13 bytes` con los datos a mano |
| `[parches]` | *(opcional)* `x,y = 0xNN`: tiles que el generador no deduce del dibujo (se aplican sobre el suelo antes de pintar las unidades) |
| `[mapa]` | el dibujo: 40 líneas de 40 columnas (las líneas que empiezan por `#` son la regla de columnas y no cuentan) |

### Leyenda del mapa

| Carácter | Significado | Tile |
|---|---|---|
| ` ` (espacio) | vacío (fuera de la nave) | `0x20` |
| `.` | suelo normal; el sombreado (paredes al norte / oeste / noroeste) lo pone el generador | `0x00..0x07` |
| `,` | suelo especial (sala de máquinas, sin sombreado) | `0x0E` |
| `+` `-` `|` | pared. Los tres valen igual: el tile (esquina, T, cruz, recta) se deduce de las paredes vecinas | `0x13..0x1F` |
| `d` | puerta: **dos** `d` juntas, en horizontal (`-dd-`) o en vertical. A los lados debe haber pared: pasan a ser los extremos de la puerta | `0x23 0x24` / `0x25 0x26` |
| `r` `R` | plataforma de aterrizaje de los **rojos** (Blood Angels): un bloque de 4×2 o 2×4 letras. Las **minúsculas** son el cuerpo (en el mapa base son vacío) y las **2 mayúsculas** el extremo pegado a la nave (en el mapa base son muro: se deduce el tile como en `+ - |`). Ver «Plataformas» | `0x20` / muro |
| `y` `Y` · `b` `B` | idem para los **amarillos** (Imperial Fists) y los **cian** (Ultra Marines) | `0x20` / muro |
| `g` `O` `S` `C` `c` `A` | entidad fija: Gretchin, Orco, Robagenes (S), Marino del Caos, Comandante del Caos, Androide (tipos 1, 2, 3, 4, 5, 6). Salen dibujadas en el mapa | `0x40 + índice` |
| `X` | marcador de tipo 9 (escombros / panel / huevos según la misión), sin dibujar | suelo |
| `1` | **evento** Acorazado: aquí empieza (esquina superior izquierda del 2×2, oculto) | suelo |
| `2` · `3` | **evento** objeto de la misión: `2` fijo, `3` portátil. Solo uno por misión | `0x0F` |
| `*` | tile `0x0F` suelto (en el original solo aparece bajo el objeto) | `0x0F` |

Los eventos de alien de las cartas (13 tipos, al azar en cada turno) son comunes a todas las misiones y no se dibujan; los números del mapa son los **puntos de misión**
que el original colocaba con el código de inicialización de cada misión (Acorazado, objeto).

Las entidades se numeran en orden de lectura (fila a fila) salvo que `[entidades] orden` diga otra cosa. Máximo 62 fijas.
Los aliens sueltos (la reserva de `[aliens]`) los coloca el juego al azar dentro de `aparicion`.

### Plataformas

Las plataformas de aterrizaje **no forman parte del plano inicial**: el mapa solo dice dónde caben. El juego las pinta al empezar la misión, y solo las de los capitulos que juegan
(rectángulo, franjas de aviso a los lados largos y salidas de los 5 marinos). Las de los capítulos que no juegan quedan como las dibuja el mapa base: las minúsculas, vacío, y las mayúsculas, muro.

```
   rr |..+---+..|  yy  |..+---+..| bb      r/R rojos · y/Y amarillos · b/B cian (uno por capítulo, como mucho)
   rr |..|...|..|  yy  |..|...|..| bb      bloque de 4×2 o 2×4 letras: las minúsculas son el cuerpo y
   rr |..d...d..|  yy  |..|...|..| bb      las 2 MAYÚSCULAS son el extremo pegado a la nave (una fila o una columna),
+--RR-+..d...d..+--YY--+..d...d..+-BB--+   donde sale el comandante. Alrededor de ese extremo va muro.
```
El **lado** (el extremo con las mayúsculas) fija las posiciones de salida (`x, y` = esquina superior izquierda del bloque; marinos = esquina superior izquierda de su 2×2):

| mayúsculas | lado | comandante | marinos |
|---|---|---|---|
| arriba (2×4) | 1 | (x, y) | (x, y+1) |
| abajo (2×4) | 2 | (x, y+3) | (x, y+1) |
| izquierda (4×2) | 3 | (x, y) | (x+1, y) |
| derecha (4×2) | 4 | (x+3, y) | (x+1, y) |

Ya no hay `[plataformas]` ni `[cabecera]` (ni los 119 bytes del Spectrum). Las posiciones extrañas del original (p. ej. el comandante de la misión 1 una fila antes del muro) se normalizan a esta tabla.

## Formato binario (todo big-endian, sin relleno)

Todos los ficheros llevan **índice de offsets + datos**: el programa mira el índice y lee la cadena o la sección por su offset, así que el orden en que van los datos en el fichero (y el de las líneas del `.ini`) no importa.
Una **tabla de cadenas** es: `u16 n`, `n × u16` (offset de cada cadena desde el inicio de la tabla) y las cadenas terminadas en 0. Los índices (números de cadena) los fija el formato, nunca la posición de una línea de texto.

**Misión `spacecrusade_s_scX`** (estructuras del Spectrum: mapa en RAM `0x9EBD`, entidades `0xA9A2`; de la cabecera `0xA745` solo se guarda lo que usa el juego; ver `analisis/spacecrusade/04_estructuras.md`)

| Offset | Bytes | Contenido |
|---|---|---|
| 0 | 4 | `"SCM1"` |
| 4 | 1 | versión (2) |
| 5 | 1 | número de misión (1..12) |
| 6 | 1 | nº de entidades fijas (≤62) |
| 7 | 1 | nº de textos (5) |
| 8 | 10 | directorio: 5 × `u16` con el offset (desde el inicio del fichero) de cada sección, en este orden: celdas, cabecera, reglas, entidades, textos |

Secciones (cada una donde diga el directorio):

| Sección | Bytes | Contenido |
|---|---|---|
| celdas | 1600 | celdas del tablero 40×40, fila a fila (bits 0-6 tile, bit 7 flag) |
| cabecera | 59 | cabecera reducida: 32 B de aliens (`[4k+g]` = tipo k+1 con g grupos) y 3 plataformas de 9 B (`x y ancho alto lado comandante(2) marinos(2)`, ceros si no hay). Se guarda tal cual en memoria (`sc_misiones[m].aliens` y `.plat`) |
| reglas | 32 | `sc_regla_mision` (`src/data/sc_tablas.h`) |
| entidades | n×15 | `+0 x, +1 y, +2 orient, +3 tile bajo, +4 estado, +8 oculta, +9 tipo, +A índice, +B pv, +E visible` |
| textos | | tabla de 5 cadenas: título, briefing, secundaria, objeto, entidad9 (códigos de la fuente del juego, saltos de línea = 10) |

**Campaña `spacecrusade_s_cam`**: `"SCC1"`, versión 4, N (nº de misiones, 1..12), 2 bytes a 0, y una tabla de 4 + N cadenas: título, autor, idioma, descripción y los N nombres de fichero.
(Las versiones anteriores se rechazan con «no es un fichero de campaña».)

**Textos del juego `game_s_bin`**: `"SCG1"`, versión 3, 3 bytes a 0, y una tabla de cadenas con estos índices: 13 informes, 22 mensajes, 6 rangos, 9 aliens, 3 botones del menú, 18 líneas del título,
los textos de `[interfaz]` (152 hoy) y las 4 frases. Los índices de `[interfaz]` son `TX_<CLAVE>` y salen de `assets/ui_claves.txt` (una clave por línea, en el orden de sus índices; `make campana` genera
`src/data/sc_ui_ids.h` desde ahí). En los `.ini` las líneas de `[interfaz]` pueden ir en cualquier orden: `campana.py` las busca por nombre y falla si falta una clave o sobra una desconocida.
Una clave nueva se añade a `assets/ui_claves.txt` y a todos los `.ini`. El código pide los textos por clave (`TX_...`) y nunca por la posición de una línea en el `.ini`: los grupos y marinos se resuelven con tablas de claves (`app_cartas.c`: `grp_largo`, `grp_corto`, `mar_nombre`).
Dentro de `[informe]`, `[mensajes]`, `[rangos]`, `[aliens]`, `[menu]` y `[titulo]` el número de cada texto es su posición en la lista (informe 0..12, tipo de alien...): son listas numeradas del original, no claves.

## La pantalla del título

Ya no es un bitmap (`titulo.png` ha salido de `bitmaps.bin`, que ahora solo lleva la pantalla de carga). El logotipo en fuego sale de la pantalla de carga que sigue en pantalla
(`fx_init` copia sus filas, deja solo los puntos blancos como semilla roja del fuego), y el resto son las 18 líneas de `[titulo]` escritas con la fuente del juego. Los textos de los
tres botones del menú se escriben igual (`menu_botones` en `app_main.c`) encima del marco de `comp.bin`, cuyo texto fijo se omite con `menu_skip`.

Lo que **no** es idéntico al Spectrum: el original guarda el mapa como una capa base de 2 bits (400 B) y genera paredes, puertas y sombreados con código de cada misión
(que es Z80 y no se puede portar tal cual). Aquí el fichero lleva el mapa ya hecho (`mapa_tiles_40x40` del análisis) y `campana.py` lo genera con las mismas reglas
deducidas de las 12 misiones. Los textos del original van comprimidos; aquí van sin comprimir.

## Campaña inglesa

`campanas/classic_en` se generó una vez con `analisis/spacecrusade/herramientas/sc_campana_en.py` a partir de `campanas/clasica_es` (mapas, reglas, entidades y cabeceras idénticos) y de los textos de
`ref/Space Crusade - 128k.tzx` extraídos con `sc_textos_en.py` (`analisis/spacecrusade/assets/json_en/textos.json`). En la edición inglesa los textos están en otras direcciones de bank3:
cadenas `C000..CCE7` (los 22 mensajes de la barra de estado son las cadenas 34..55, sin tabla aparte), informes comprimidos en `CCE8` y briefings en `D12D`. Nombres propios del original inglés:
Soul Sucker (Robagenes), Dreadnought (Acorazado), rangos Lieutenant Primus/Senioris, Captain Primus/Senioris/Supremus. La cadena inglesa de «escombros» (alien 8) está en blanco: se usa `RUBBLE`.
Desde entonces los `.txt` se editan a mano.

## Verificación hecha

* Los `.txt` se generaron una vez desde el análisis del Spectrum (mapas, entidades y cabeceras idénticos byte a byte; la importación ya no existe) y después se pasaron al formato de plataformas en el mapa:
  al compilar, los tiles solo difieren de los originales en el rectángulo de la plataforma roja y sus franjas (la roja estaba dibujada en el plano base) y el sombreado del suelo bajo el muro nuevo.
* Volcado de las 12 misiones, reglas y todos los textos hecho con los datos antiguos compilados en el código y con los ficheros cargados: **idénticos** (280 líneas).
* `make campana-test`: carga de la campaña clásica, cargas con ficheros truncados / de otra misión / que no son de misión (error y la campaña anterior sigue intacta) y
  casos del conversor (mapa pequeño, errores de formato con su mensaje).
* Sin probar en QL / sQLux: la lista de campañas (`opendir`/`readdir` de c68 sobre `flp1_`/`win1_`) y la pantalla nueva. Compila con qcc sin avisos.

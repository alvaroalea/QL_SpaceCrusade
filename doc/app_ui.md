# Aplicacion jugable (T007, T013): interfaz, coordenadas y pruebas

Codigo: `src/app/` (`app_main.c` pantallas de menu y bucle, `app_game.c` tablero, `app_ui.c` utilidades, `app_comp.c` compositor QLCP1,
`app_iso.c` vista isometrica, `app_bot.c` solo pruebas, `app.h`). Textos: de la campaña en disco (`doc/campanas.md`, `src/data/sc_campana.c`); el tercer botón del menú lista las campañas `*_cam` del disco (`pantalla_campanas` en app_main.c).
Tablas del modo 3D: `tools/gen_iso.py` -> `src/data/iso_tab.c/.h`. La app usa SOLO `hal.h` y `sc_juego.h`.

## Flujo
Titulo (clic/fuego) -> menu principal (Selecciona Grupos / Selecciona Mision / Misiones Expansion = aviso) -> grupos (clic en el marco de un
capitulo = 1, 2 o 3 grupos jugando; HECHO -> **preparacion de cartas, T019**, y despues vuelve al menu) -> lista de 12 misiones (clic = seleccionar, segundo clic o flecha = briefing) -> briefing ->
tablero -> informe final (rango, insignias, puntos, texto) -> menu. ESC / boton derecho = atras; en el menu = salir (`hal_quit`).

## Pantallas compuestas (T013): ya no hay volcados de pantalla completa
Paquetes en disco (`<D$><n>_bin`): `tiles sprites fuente ui comp bitmaps iso` (ya NO `menus` ni `juego`: 361 KB + 66 KB menos).
- **Pantalla de carga** = `bitmaps` clave 0 (QLA1 256x256, se lee del fichero directo a `$20000`; `ui_load_screen`); es lo unico que lleva `bitmaps.bin`. El titulo se dibuja con texto de la campana (`doc/campanas.md`).
- **Menu, grupos, lista, briefing, informe, tablero** = blobs QLCP1 de `comp.bin` (1,7 KB, precargado entero en `comp_load` y residente: `comp_draw` ya no abre el fichero; `comp_unload` no lo libera) dibujados por `comp_draw(QLC_*, skip)` (app_comp.c) con las
  imagenes de `ui.bin` (35,8 KB, residentes toda la partida: `comp_load` los carga y nadie llama a `comp_unload`; en juego se usan la fuente pequena y los bloques graficos y grandes) y la fuente.
  `skip = {x0,y0,x1,y1}` omite los TEXT/FILL de la plantilla cuyo origen cae dentro (zona de texto variable: briefing/informe/lista); el
  programa escribe encima su texto (`comp_text`, `COMP_GY(fila)`/`COMP_GH(fila)`: fila de celdas -> y y alto 11/10; las lineas van en filas
  de celdas para respetar el paso 10,5; con alto 10 se omite la fila 1 del glifo, igual que el compositor).
- El compositor es la transcripcion de `assets/comp_verificar.py`: `make comp-test` dibuja las 10 pantallas y compara con la referencia
  (`tests/comp_ref.py`): **0 px distintos**. Trampa: el verificador de assets pinta el papel de las celdas de TILEMAP con `ink=0` (negro) en vez
  de con el color de papel; `tests/comp_ref.py` lo corrige (afecta a las flechas del marco del tablero, 60 px). Avisar a `ql-graficos`.
- Mapa de zonas (puntos de pantalla de 256x256; Y_QL = round(Y_ZX*21/16)):
  - Menu: botones x 40..216, y 0..52 / 52..105 / 105..158 (la ultima, expansion = aviso). Info propia en filas 16-22.
  - Grupos: marcos de capitulo x = 24, 104, 184 (ancho 56), y 14..96 y 100..216; HECHO x 96..168, y 218..252. La seleccion se marca con un
    contorno amarillo sobre el marco de arriba y los datos (JUEGA/RANGO/MIS.) se escriben con fondo opaco en los marcos de abajo.
  - Lista: fila i en y = {53,63,74,84,95,105,116,126,137,147,158,168} (alto 10/11), numero rojo x=16, texto x=40; recuadro inferior (32,210);
    flecha x 228..252, y 206..244.
  - Briefing: titulo en la fila 1, cuerpo desde la fila 3 (30 caracteres/linea), puntos minimos y «Pulsa fuego.» (rellena filas 3..22).
  - Informe: titulo y emblema de la plantilla; texto desde la fila 2 (skip y >= 21); flecha del recuadro inferior derecho.
  - Tablero: vista 9x9 de 16x21 en (8,11) (144x189); panel de estado x 168..248, y 12..83 (6 lineas de 10 caracteres, paso 12); minimapa
    2x2 por celda en (168,96) (80x80) con el rectangulo blanco de la vista; mensajes en (168,178) y (168,189); tira de 8 iconos (`ui` 233,
    128x32) en (8,210); 5 retratos (`ui` 195/196) en (144,211) con marcador de seleccion en y=237; boton 3D (`ui` 186) en (232,210) y
    brujula (`ui` 198) = siguiente grupo en (232,231); flechas de scroll en los bordes (3 celdas por clic) y clic en el minimapa = centrar.
- Iconos: 1 mover, 2 disparar, 3 cuerpo a cuerpo, 6 puertas (modos de un solo uso; sin modo = automatico), 4 ordenes y 5 equipo (T019: lista
  sobre la vista, ver abajo), 7 escaner (abandonar: ESC -> confirmacion SI/NO; `sc_abandonar` cierra con informe de derrota), 8 fin de turno.
  Teclado: W/S/O/P mueven el cursor, espacio = clic, ENTER = fin de turno, ESC = atras / abandonar.
- Modo automatico (clic en una celda): marino propio = seleccionar; alien o blip adyacente en cruz = `sc_melee`, si no `sc_disparar`;
  puerta adyacente = `sc_abrir_puerta`; casilla libre = `sc_mover` (alcanzables marcadas con un punto amarillo; objetivos a tiro con
  una barra roja al pie).

## Sprites de unidad (T019; sustituye a los de T013 y a `sprites.bin`)
Paquete `unidades2d` (`assets/unidades2d.md`; 120 imagenes 16x21 con mascara, clave = fila*8 + giro, las 8 orientaciones ya resueltas: la app no gira ni
espeja). Filas: 0..2 marino BA/IF/UM (fila = capitulo-1 del grupo, color de grupo ya en la imagen), 3 blip, 4..9 aliens tipos 1..6 (fila = tipo+3),
10..13 cuadrantes del Acorazado, 14 objetos. Giro 0 arriba, 1 abajo, 2 izq, 3 der, 4 arr-izq, 5 arr-der, 6 aba-izq, 7 aba-der: se deduce del ultimo paso de
cada marino y entidad (`ori_update`; **probable**: la semantica de `bank4:E12F` no esta verificada). Blip y falso blip = fila 3 giro 1; los giros 4..7 del
Acorazado se reducen a 0/1 (solo tiene 4 giros validos). Marino seleccionado = barras verdes arriba y abajo de la celda; objetivo a tiro = barra roja al pie.
- **Acorazado 2x2**: `sc_occ` repite `0x40+e` en sus 4 celdas; cada celda pide `sc_ent_cuadrante(e, x, y)` y dibuja la fila 10 + cuadrante.
- **Objetos de mision**: la hoja tiene tres aspectos (escombros 0/1, anillo verde 2/3, panel cian 4..7) y la entidad no dice cual (`orient` vale 2 en todas
  las de tipo 9 salvo 0 en los de mision): decision provisional en `obj_giro` (rd 1 = escombros, panel en M3/M5/M12, huevos de M9; rd 2 portatil = anillo verde;
  rd 3 fijo = panel cian). Los portatiles (`rd == 2`) no estan en `sc_occ`: la vista los busca en `sc_ent` (hasta 8) y los pinta en su celda.
- Memoria: `unidades2d.bin` se lee entero (30 404 B) frente a los 9 322 B de `sprites.bin` (+21 KB de montón, solo en la ventana donde ya vive `tiles`).
  `sprites.bin` ya no esta en `APPASSETS` ni en el disco (sigue en `assets/build/` por los tests de la HAL).

## Modo isometrico 3D (T013)
Boton del marco (232,210): alterna la vista 9x9 plana por la vista 3D de 144x189 centrada en el centro de la vista actual (clic en el
minimapa o scroll la mueven; los clics en la vista no actuan: mensaje). Se ve la proyeccion 2:1 de `bank1:DFBE` (celdas, marinos, aliens
revelados, objetos de mision) en blanco sobre negro, con el suelo de rejilla (`iso` clave 21, fase x+16).
- `iso_walk` (app_iso.c) es la transcripcion de la colocacion de `bank1:DFBE/E03A/E050/E349` (orden de las tiras, recorte por arriba y por la
  linea 143, flags de desplazamiento). **Oraculo en PC** (`make iso-test`): `tests/test_iso.c` genera 324 escenarios (12 misiones x 27 casos:
  centros, aliens revelados, marinos en el mapa, giros al azar) y calcula el mapa ZX de claves (144x18 bytes); `tests/iso_oracle.py` repite cada
  escenario con `analisis/spacecrusade/herramientas/sc_iso.py` (verificado contra el original) con registros sinteticos (la clave+1 como
  imagen): **0 bytes distintos** (3 mutaciones de `place`/`iso_walk` detectadas; una cuarta, flag 0x40 = x-8, no existe en ninguna imagen).
  Lo que NO verifica: las imagenes ya orientadas de las hojas de `iso` (decision de ql-graficos) ni la eleccion de pose de marino
  (`IX+3E`, se usa la pose 1) ni la orientacion de las unidades (derivada del ultimo paso; probable).
- Dibujo QL: las posiciones ZX se escalan 21/16 (pie de la imagen en `round((top+h)*21/16)`, linea ZX 143 = QL 188 negra), x multiplo de 8 (recorte
  horizontal por columnas de 8 puntos). `iso.bin` se **precarga entero** (99 KB) en un unico bloque con `iso_load`, una vez al arrancar el menu
  (tras la pantalla de carga y los menus de idioma/controles; `app_main.c`), y queda residente: `iso_unload` no hace nada. Cada imagen va en posicion par del bloque y las mascaras de paso impar se copian
  tambien a el. El bloque es un malloc de arranque, aparte de los datos de campana (estaticos y de tamano fijo): cargar otra campana no lo mueve. (Antes se leia cada imagen del fichero la primera vez que se dibujaba: <= 15 KB por escena.) Mascaras de anchura 24 se copian a paso par y los blits
  se parten en trozos de 16 puntos para usar `hal_blit16_a` (2,7 s -> 0,74 s por dibujo con ASM=1).
- **T019**: (a) `iso_scene_make` marcaba como visibles las entidades con `oculta == 0` (semantica anterior a T017: ahora 0 = blip y revelado = `oculta != 0`): la
  vista 3D dibujaba los blips como unidades y ocultaba los aliens revelados; corregido (y `tests/test_iso.c` genera los "revelados" con `oculta = tipo`; `make iso-test`:
  324 escenarios, 0 bytes distintos). (b) Los codigos de celda `0x78..0x7F` son los cuadrantes del Acorazado en el original y `iso_walk` los ignora: el Acorazado
  vive en la ranura 63 (`0x40+63 = 0x7F`) y no se dibujaba; las entidades visibles con indice >= 56 se presentan a la escena con una ranura libre < 56. (c) El Acorazado
  se dibuja con UNA imagen iso (clase 7, ~ 2 celdas de ancho) en su celda de abajo (x+1,y+1); los objetos portatiles se anaden en su celda. (d) `face_ori` pasa de los
  giros de T013 a los de `unidades2d`.
- El original solo muestra la vista iso mientras se mantiene el fuego tras pulsar el minimapa y durante la animacion de disparo; aqui es un modo
  conmutable (T013).

## Preparacion de cartas, ordenes y equipo (T019, `app_cartas.c` y `app_game.c`)
- **Setup** (boton SETUP de cada grupo en la pantalla de grupos; `cartas_setup_grupo`): pagina 1 = `setup_equipo` (arma del comandante: la de serie o las armas 7/8/9; las dos
  cartas de relanzado con sus armas pesadas; ordenes 2x2 y equipo 4x2 como zonas de clic, contador `ORD n/max EQUIPO n/max` de `sc_cartas_limites`, flecha = siguiente);
  pagina 2 = **armeria** (`pag_armeria`, `setup_marinos`): los 4 marinos (nombres reales por capitulo: BA Engel/O'Connell/Bailey/Simpson, IF Stevens/Roberts/Norcross/Bell,
  UM Foster/Gibson/Varley/Shaw, `mar_nombre(cap,k)`, por claves `TX_MAR_*` mediante tablas, no por aritmetica) y 6 armas fijas (gatling, lanzamisiles, plasma y tres bolt): clic en un marino lo selecciona, clic en un arma se la da (salta al
  siguiente sin arma), clic sobre un arma ya equipada la quita (marino desarmado: solo cuerpo a cuerpo). La flecha acepta y escribe `sc_grp[g].marinos[1..4].arma`; `sc_juego_iniciar`
  conserva las armas (solo repone las de serie 1,4,5,6,7 si el valor no es valido). Sin pasar por el setup rigen las de serie. Las cartas de la baraja del capitulo ocupan los
  huecos de la ventana en este orden: fila 1 = bit 0, 2, 3, 4; fila 2 = bit 1 y las 3 propias (`cartas_eq_bit`); cada carta tiene su dibujo (`cartas_eq_key`, bloques 218..230); el nombre de la carta bajo el cursor sale en la franja (8,105). Las imagenes de las cartas son las de la plantilla (Blood Angels).
- **Iconos 4 y 5**: lista sobre la vista 9x9 (144x189) del grupo del marino seleccionado (`app_view_grp`): una carta de las elegidas por fila, color = estado
  (verde usable, rojo gastada, cian pasiva); clic en una fila verde: orden -> `sc_usar_orden` (SC_ORD_MARINO se ofrece como dos filas, modo 0 = 2 disparos, modo 1 = 2 movimientos;
  usa el marino seleccionado, tambien SC_ORD_PESADA), equipo GRANADA / BOMBA / KIT -> `sc_usar_equipo(g, mascara, m)` (los `SC_EQ_*` son mascaras de bit, en `sc_grupos.h`), BIOESCAN -> modo escan (el siguiente clic en un blip llama a
  `sc_escanear`; no hace falta marino elegido). **Bio-Escaner**: si el equipo lo lleva, su turno empieza sin marino elegido y el panel superior muestra el icono con `BLIPS: n`; un clic en el icono activa el modo escan (hasta 3 blips); elegir un marino (clic en el tablero o en un retrato) llama a `sc_escan_bloquear`. **Arma Combinada**: al disparar el comandante con el arma 9 y la carta, `arma_menu` abre en el radar la eleccion bolter pesado / pistola de plasma (`modo` 0 / 1; boton derecho o ESC cancelan). Los disparos de la UI llaman siempre a `sc_disparar_ex(m, x, y, modo, 1)` y el cuerpo a cuerpo a `sc_melee_ex(m, x, y, 1)` (Brazo Bionico): el relanzado
  de un dado es interactivo cuando hay carta aplicable (gancho `sc_rel_hook`, panel de dados en el radar: tras ver la tirada, `RELANZAR PUNTOS?` y un clic en cualquier dado lo vuelve a tirar; otro clic o tecla lo deja; no se gasta la carta); el bot lo deja automatico (primer dado a 0). Melee: panel ATAQUE, DEFENSA y `A-B=dano`. Eventos con dados (autodefensas, trampa explosion, reino del caos, androide suicida): `sc_ev_log` -> panel "EVENTO" tras el turno alien. Turno alien: siempre hay que pulsar una tecla/boton (`TURNO ALIEN / PULSA UNA TECLA`). Feedback: mensajes de 10 caracteres del panel
  (`ORDEN USADA`, `ALIENS CEGADOS`, `BOMBA LISTA`, `SIN ARMA PESADA`, `ORDENES BLOQ.`...). VOLVER, boton derecho o ESC cierran.
- **Informe**: por grupo tres lineas (puntos totales de `sc_res`, `Obj.SI/NO Sec.n Ins.n` con `sc_valor_sec`, y `ASCENSO: <rango>` si el rango subio respecto al de inicio de mision
  o `RANGO: <rango>`).

## Redibujo
La vista guarda una firma por celda (tile | unidad | banderas | giro) y solo repinta las que cambian; el panel solo reescribe las lineas cuyo
texto cambia; el minimapa y los retratos solo cuando algo se mueve. En modo 3D se redibuja entera cuando algo cambia (`view_dirty`). El cursor
(flecha 8x11 con sombra) guarda los 3x12 palabras que pisa y se quita antes de cualquier dibujo (`cur_hide`), se vuelve a poner en `ui_end`.

## Pruebas
- PC: `make app-bot-pc` (bot que juega mision 1, 1 grupo, semilla 226, hasta el informe; capturas `build/test/app/*.scr`; el resultado sale por
  stderr: `RESULT seed=226 fin=3 turno=40 ...` tras T017 la mision de 40 turnos ya no se gana al azar). `BOTFLAGS=-DAPP_ISOSHOT` captura ademas `06b_tablero_iso.scr`. Convertir:
  `tests/scr2png.py` (`tests/scr_sheet.py` hace hojas de contacto). `make comp-test`, `make iso-test` (ver arriba).
- **T019, guion de victoria por mision** (`BOT_SCEN`, `app_bot.c`): `make app-scen-pc M=<1..12> [NG=1..3] [WARM=n]` (capturas en `build/test/app/scen/m<M>`, resultado `RESULT mision=.. ui_hits assists`).
  El bot hace TODO con clics (titulo, menu, grupos, setup: cambia una orden y una carta de equipo, lista, briefing, tablero, uso de una orden y un equipo desde los iconos 4/5, fin de turno,
  informe) salvo la accion decisiva, que es la de `tests/test_t017.c`: coloca (teletransporta) a un marino junto al objetivo (`colocar_marino`), lo selecciona con un clic y pulsa el
  objetivo (disparo en modo automatico, pisar el objeto portatil, abrir la compuerta); si el clic no basta (la tirada no mata), **ayuda** con una llamada directa a la logica
  (`bot_assists`; `bot_ui_hits` cuenta los objetivos cumplidos por el clic) y al final suma 120 puntos (`victoria_puntos`) y pulsa FIN DE TURNO. M7/M8 solo suman puntos; M12 (Cubo portatil) se destruye por
  ayuda (`sc_explosion`: el disparo de la UI no apunta a una celda sin ocupante). `WARM=n` juega n turnos reales antes (3 marinos avanzan con clics y corre la fase alien).
- **Recorrido de las 12 misiones** (`APP_TOUR`): `make app-tour-pc` / `tests/app_sqlux_run.sh tour`: arranca cada mision y captura el tablero 2D y 3D al empezar, y centrado en el Acorazado/objeto
  con los aliens revelados (`tour_NN_{2d,3d,2d_obj,3d_obj}.scr`).
- QL: `make app-bot-ql` + `tests/app_sqlux_run.sh bot|perf|keys|mouse|scen|tour` (`ASM=1` en el entorno compila con ensamblador; `scen` usa `MIS=<mision>` y `WARM=<n>`; `BOTF="-DAPP_SHOT
  -DAPP_ISOSHOT -DAPP_TIMING"` con `keys` deja capturas y `flp2/tim_txt` con los tiempos de `comp_draw`, `iso_draw`...). Con `-DAPP_PERF` la
  app escribe `flp2_perf_txt` con ticks por categoria.
- Resultado QL == PC: misma semilla, mismo resultado y capturas identicas byte a byte (titulo, menu, lista, briefing, tablero 2D y 3D; T019: 48 de 48 capturas del recorrido).

## Medidas T013 (sQLux, SPEED 1.0, Minerva 1.98 + TK2, 640 KB; ticks de 20 ms)
- Dibujo de pantallas (ASM=1 / sin ASM): menu 0,66 / 1,2 s, grupos 1,3 / 2,0 s, lista 0,54 / 1,1 s, briefing 0,5 / 1,0 s, marco del tablero 2,0 / 2,6 s
  (768 celdas de TILEMAP; la memoria de pantalla es lenta), lectura de `ui.bin` 0,18 s. El volcado anterior (32 KB leidos del disco) no se midio: la composicion es mas lenta que leer un fichero.
- Partida completa del bot con ASM=1 (M1, 1 grupo, semilla 226, 17 turnos): `view_draw` media 113 ms (max 300 ms, 152 llamadas), `mm_draw` 97 ms,
  `panel_draw` 37 ms, `sc_fin_turno` media 283 ms (max 500 ms), accion logica 59 ms.
- Modo 3D: 1,0 s el primer dibujo (con lecturas), 0,74 s los siguientes.
- Inlining C (`SC_MV`, `SC_PV` en `sc_juego.h`, `rango_blips` con el origen fuera del bucle, `valido`/`mpos` de la IA): ver T013 informe;
  `sc_fin_turno` de la partida de pruebas M1: media 4,21 -> 2,86 Mciclos (562 -> 382 ms), max 6,78 -> 4,52 M (904 -> 603 ms); `sc_mover` 300k ->
  156k ciclos; `sc_disparar` 109k -> 67k. Mismos hashes de partida (BF91D7B7, 051422E9, 9C3D91FA) y salida identica de `test_juego`, `test_t008`,
  7 partidas del bot (resultado final) con y sin cambio.

## Trampas encontradas
- `qcc`/`qcpp` no admite macros variadicas (`#define DBG(...)`); usar `DBG(x)` con la llamada completa como argumento.
- `hal_rect` exige x y ancho multiplos de 4 y devuelve -1 sin dibujar.
- Las cabeceras QLA1: ancho en +8, alto en +10, paso en +12 (no +12/+14/+16).
- En el Makefile, `qcc` compila desde el directorio de salida: la profundidad de las rutas relativas depende de ese directorio
  (`build/test/app/ql_x` = 4 niveles, `build/final/obj` = 3).
- Un `rm -f $(VAR)` dentro de un Makefile bloquea la ejecucion en el entorno del agente: se usa `: > fichero` + `truncate` (tests/mkimg.sh).
- (T013) `qla_bundle_find` recorre el directorio: con 239 imagenes de `ui.bin` una busqueda por operacion costaba segundos; el compositor
  indexa el directorio una vez. Y el calculo pixel a pixel de las formas (funciones por pixel) era ~5 veces mas lento que por palabras (`row_bits`).
- (T013) `hal_blit16_a` exige direcciones y pasos pares: las mascaras de 3 bytes por fila (ancho 24) hay que copiarlas a paso 4.
- (T013) Los sprites de `sprites.bin` ya no son siluetas negras (ids 2..27 = conjuntos de 3 imagenes de 8 clases); no hay sprites de marino.
- (T019) `ui_shot` guarda solo la primera vez de cada nombre (hasta 100); en PC `APP_SHOTDIR` cambia el directorio.
- (T019) Un hueco de la ficha era silencioso: `iso_scene_make` usaba `oculta == 0` como "revelado" desde T017 (ver Modo isometrico). Al cambiar la semantica de un campo de la logica hay que
  buscar sus lectores en `src/app` (la lectura de `sc_ent` es la unica dependencia que el compilador no ve).
- (T019) Las ranuras de entidad 56..63 no caben en los codigos de celda `0x40..0x77` de la escena iso; el Acorazado vive en la 63.
- (T019) El nombre de variable `M` del entorno choca con el modo en `tests/app_sqlux_run.sh` (la mision va en `MIS`).

## Pantalla de titulo: arranque y fuego (resuelto)
Antes, tras elegir el raton el logotipo de carga se veia 3-4 s mientras `fx_init` generaba 4096 numeros con `fx_rnd` y escaneaba 63x256 puntos con `fb_color`, y el fuego (`fx_pass` + `fx_draw`) iba a unos pocos cuadros por segundo.
Ahora: la pantalla de carga se dibuja en `main()` justo tras `hal_init()` (se ve mientras se cargan fuente, tiles, sonido y `ui.bin`), el ruido sale de la ROM del QL, el escaneo y la pasada estan en ensamblador y el fuego trabaja
directamente sobre la pantalla (sin `fx_draw`). La disolucion al pulsar usa 20 pasadas (el original, 30). Detalle, contrato, verificacion y medidas: `doc/asm/fx_asm.md`.

## Descubrimiento, escaner y movimiento (radar y tablero comunes a los 3 equipos)
- **Radar y tablero comunes**: lo que descubre cualquier marino lo ven los tres equipos (`dsc`, `ent_det` globales en `app_game.c`).
- **Puertas**: no se ven (tablero: baldosa normal `0x03`; radar: negro) hasta que un marino las ve: pegada al marino, en linea directa (Bresenham sin muros en medio, `linea_libre`) o vecina de una celda de `sc_vision` (la vision del original, bank0:`$94C4`, 160 rayos hasta el borde; sin limite de distancia, solo la cortan muros y puertas). Al descubrir una casilla se descubren todas las de la puerta (son 2 contiguas) o las alcanza el escaner (magenta en el radar, tile de puerta en el tablero). Las franjas `0x22` de la plataforma no son puertas (amarillas en el radar).
- **Entidades** (aliens y objetos/rocas): ocultas por defecto. Escaner: blip (tablero: sprite del punto de mira; radar: punto rojo). Vision directa (la logica las revela, `oculta != 0`): sprite real y, si son rocas, celeste en el radar. Un blip detectado se mantiene para siempre y, si el alien se mueve, se ve moverse en el tablero y en el radar (`ent_det` sigue a la entidad).
- **Escaner (septimo boton, original bank0:`$C7C2`)**: una vez por equipo y turno, con el marino fuera de la nave; sonido 11; 4 circulos verdes crecientes (escalas 1/4, 1/2, 3/4, 1 de radio 11); el disco (semianchura por |dy|: 11 11 11 10 10 9 8 7 6 5 2, de la tabla `$C84A`) descubre puertas y detecta entidades. Salir de la partida: ESC abre una ventana ABANDONAR LA MISION? en el radar (SI: clic o ENTER; NO: clic, boton derecho o ESC); SI cierra con el informe de derrota.
- **Modo mover**: el alcance (`sc_alcance_marino`) atraviesa las puertas cerradas (las abre `sc_mover_puertas`) y a otros marinos; la puerta dentro del alcance y lo que hay detras ya no se oscurecen. Los marinos pasan por encima de otros marinos pero no acaban encima (`sc_alcance(.., rampa = 3)`: bit 0 rampas, bit 1 marinos).
- Elegir otra vez al marino ya elegido centra la vista en el.
- **Vista 3D**: respeta la niebla (`iso_hide_ent` / `iso_hide_celda` de `app_iso.c`, que pone la interfaz; con NULL la escena es la de siempre para las pruebas contra el original): solo se dibujan las entidades reveladas (los blips no se dibujan en 3D) y las puertas no descubiertas se ven como suelo.
- `tests/test_t017.c` "sale de la nave" fallaba ya antes de estos cambios.

- **Barreras de la plataforma**: la logica (`sc_juego_iniciar`) las coloca en los 4 tiles de cada lado largo; si el extremo se apoya en un muro (`0x10..0x1F`, caso de los grupos 2 y 3) tambien se sustituye por la barrera (antes solo se pisaba `0x20`/`0` y salian 3).

## Cambios de interfaz (diciembre 2026, analisis en `analisis/spacecrusade/12_ui_equipo_turnos.md`)
- **Marino fuera de juego**: el que sigue en la plataforma al acabar el primer turno (`en_nave && !primer_turno`, `fuera()` en `app_game.c`) lleva el retrato con tramado de ajedrez (como `bank2:8073`), no se elige (retrato ni tablero: "FUERA DE JUEGO") y no cuenta para elegir el primer marino del equipo.
- **Iconos 4 y 5**: la informacion sale en el radar (80x80), con nieve (`radar_nieve`) al abrir, al cambiar entre ordenes y equipo (pulsando el otro icono) y al cerrar. Solo graficos de carta 16x32 (verde usable, rojo gastada, cian pasiva), nombre bajo el cursor en los mensajes y boton VOLVER; el tablero queda visible.
- **Aviso de turnos**: al acabar el ultimo equipo, antes de la fase alien, el panel superior muestra "TURNOS RESTANTES" y 40 - turno en verde; a los 30 cuadros "PULSA FUEGO" y espera un clic/ENTER (`aviso_turnos`; en `APP_BOT` no espera). Con turno >= 40 no hay aviso.
- **Orientacion**: al caminar el marino queda mirando hacia su ultimo paso (`mover_anim`).
- **Scroll suave** (`view_goto`/`view_shift`): al elegir marino, cambiar de equipo o empezar el turno la vista avanza una celda por paso (memmove de la pantalla + firmas desplazadas; solo se pinta la fila/columna nueva). El radar se actualiza al final.
- **Aliens ocultos**: la logica "revela" un alien cuando el ve a un marino; para el jugador solo cuenta `ent_vis` (visto por un marino, tambien tras el turno alien) o `ent_det` (era un blip). Si no, no sale ni en el radar ni en el tablero.
- **Disparo**: un clic en un alien o roca en modo automatico no dispara ni hace melee ("PULSA DISPARO"); hay que elegir antes el boton de disparo (o melee). `app_bot.c` aun hace esos clics en automatico: hay que actualizarlo antes de usar el bot.

## Rangos y codigo de grupo (ver analisis/spacecrusade/13_expansion_y_pendientes.md s4)
- **Rangos** (`sc_resultado_calcular`, `sc_juego.c`): al acabar la mision cada grupo presente suma la mision a `jugadas`; el que logra el objetivo principal la suma a `misiones` (ganadas). Insignias por puntos
  (>=81 +3, >=61 +2, >=31/51 +1, menos: a 0; tope 4; con o sin objetivo, como el original) y `ascenso`. El grupo de mas puntos (>= minimo de la mision) sube un rango (tope 5); la primera vez que
  alguien llega a 5 en la sesion el informe dice "BIEN HECHO: CAMPANA GANADA". **Capitan Supremo (6)** = rango 5 + las 12 misiones ganadas (texto 12 del informe). Comandante muerto: rango 1 (texto 11).
  `victimas` acumula los aliens eliminados (tope 255). Pantalla ESTADO: boton ASCENDER (`sc_ascender`: 4 insignias = +1 rango, solo con rango < 4).
- **Codigo de guardado** (`sc_codigo.[ch]`, `tests/test_codigo.c`): dos formatos y ninguno mas.
  **Legacy** = 11 digitos hex, el del Space Crusade original (rango, insignias, victimas, misiones ganadas; identicos al Spectrum, verificados con 200 vectores del Z80; carga sin cartas ni armas).
  **Expanded** = 21 digitos: los 11 Legacy + 10 propios (40 bits): ordenes 6, equipo 14, arma del comandante 2, armas de los 4 marinos (base 10) x par de armas de relanzado (12) en 17 bits, y 1 bit de control que cubre tambien los 11 primeros (es el minimo que contiene todos los datos). Una alteracion en los 11 primeros siempre se rechaza (control del juego); en la extension el control de 1 bit detecta la mitad, el resto se valida (cartas dentro de la baraja y limites, armas 0..9). Todo o nada.
  `CARGAR GRUPO` admite hasta 21 digitos; ESTADO muestra el codigo en dos lineas (11 + 10).
- **Rangos** (`sc_resultado_calcular`, `sc_juego.c`): al acabar la mision cada grupo presente suma la mision a `jugadas`; el que logra el objetivo principal la suma a `misiones` (ganadas). Insignias por puntos
  (>=81 +3, >=61 +2, >=31/51 +1, menos: a 0; tope 4; con o sin objetivo, como el original) y `ascenso`. El grupo de mas puntos (>= minimo de la mision) sube un rango (tope 5); la primera vez que
  alguien llega a 5 en la sesion el informe dice "BIEN HECHO: CAMPANA GANADA". **Capitan Supremo (6)** = rango 5 + las 12 misiones ganadas (texto 12 del informe). Comandante muerto: rango 1 (texto 11).
  `victimas` acumula los aliens eliminados (tope 255). Pantalla ESTADO: boton ASCENDER (`sc_ascender`: 4 insignias = +1 rango, solo con rango < 4).
- **Codigo de guardado** (`sc_codigo.[ch]`, `tests/test_codigo.c`): 23 digitos hex = los 11 del juego original (rango, insignias, victimas, misiones ganadas; identicos al Spectrum, verificados con 200
  vectores sacados del Z80) + 12 propios (ordenes y equipo elegidos, armas del comandante, de los 4 marinos y de las cartas de relanzado, control de 6 bits que cubre tambien los 11 primeros).
  Al cargar (`CARGAR GRUPO`, hasta 23 digitos) se acepta: 11 (original puro, sin cartas ni armas), 12 (formato anterior del port) y 23 (nuevo). Todo o nada. ESTADO lo muestra en dos lineas (12 + 11).

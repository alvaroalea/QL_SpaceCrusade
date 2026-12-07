# Contratos — Space Crusade QL (orquestador)

## C1. Pantalla
Mode 8 (256x256, 8 colores), pantalla 0 (`$20000`) vía QDOS/GamesAPI; doble buffer solo con Minerva F3 si se mide ganancia. Aspecto corregido (píxel Mode 8 = 0,75 de alto): el Spectrum 256x192 se escala a 256x256 (factor vertical 4/3, ocupa toda la pantalla) y los tiles de 16x16 pasan a **16x21** (21,33 redondeado a 21; la vista 9x9 mide 144x189). Los sprites, 16x21; la fuente 8x8 pasa a 8x11 (o 8x10/8x11 alternando) — decide ql-graficos y lo documenta. Posiciones Y de la interfaz = round(y*4/3). Paso del tile en pantalla = 21 px verticales. Paleta fija: 0 negro, 1 azul, 2 rojo, 3 magenta, 4 verde, 5 cian, 6 amarillo, 7 blanco (brillo ZX se descarta; el graficador reajusta contrastes).

## C2. Assets (los empaqueta `ql-graficos` en `assets/build/`)
Cabeceras `.h` + `.bin` con formato QLA1 (ver `assets/`), tiles y sprites 16x16 con máscara, fuente 8x8, pantallas de interfaz. Los mapas NO los hace ql-graficos. Las misiones (mapa, cabecera, entidades, reglas, textos) ya no estan en el codigo: son ficheros `spacecrusade_s_cam` + `spacecrusade_s_sc1..scC` que genera `tools/campana.py` desde `campanas/<nombre>/*.txt` (mapa en ASCII art) y carga `src/data/sc_campana.c`; formato en `doc/campanas.md`.

## C3. Capas de código (`src/`)
- `src/logic/` (C89 puro, `-std=c89 -pedantic`, tipos `u8 u16 u32 s8 s16 s32` en `src/logic/types.h`, sin QDOS): `sc_rng`, `sc_dados`, `sc_mapa`, `sc_grupos`, `sc_juego`, `sc_ia`.
- `src/hal/`: interfaz `hal.h` (pantalla, entrada, reloj 50 Hz, sonido) con `hal_pc.c` (stub/SDL-less, para tests) y `hal_ql.c`.
- `src/data/`: tablas generadas.
- `tests/`: PC (gcc) y QL (sQLux).

## C4. API lógica mínima
`sc_rng_seed(u32)`, `u8 sc_rng_u8(void)`; `u8 sc_dado_ligero(void)` (dado ligero, verde: 0/1/2 con prob 4/6,1/6,1/6), `u8 sc_dado_pesado(void)` (dado pesado, rojo: 0..3 con 3/6,1/6,1/6,1/6); son tipos de dado, no roles: cualquier combatiente tira ligeros, pesados o ambos; resolución: daño = max(0, suma de una tirada - suma de la contraria) (melee: ambos bandos tiran). El RNG original usa el registro R; se sustituye por un PRNG propio (decisión D6).

## C5. Entrada
Ratón QIMSI/QIMI o teclado (W/S/O/P + espacio). Cursor tipo ratón con hit-test por rectángulos como el original.

## C6. Sonido
QSound en `$C0000` vía `QL_GamesAPI/qlsound` (si no está, silencio sin error). Los `.psg` se convierten offline a formato PSG1.

## C7. Salidas
`build/final/spacecrusade.img` (720 KB, español e inglés; si no cupiera, `spacecrusade_1.img`, `_2.img`...), `build/final/spacecrusade.win`, ejecutable `spacecrusade` + `boot` (único: el juego pregunta idioma y controles al arrancar, salvo que `L$` / `M$` ya estén definidas; carga `game_<L>_bin` y `spacecrusade_<L>_cam`).

## C8. API de partida
Definida por `src/logic/sc_juego.h` (marino `m = grupo*5 + índice`; `sc_mover`, `sc_disparar`, `sc_melee`, `sc_abrir_puerta`, `sc_fin_turno` cierra la fase de todos los grupos; `sc_ia` ejecuta el turno alien dentro de `sc_fin_turno`). La UI usa SOLO esta API; no toca `sc_grp/sc_ent` salvo lectura.

## C1b. Factor de aspecto (corrección del usuario)
Factor vertical = **21/16 = 1,3125** (8 px → 10,5 px; 16 px → 21 px), no 4/3. El Spectrum 256x192 ocupa por tanto 256x252 líneas del QL (4 líneas libres). Y_QL = round(Y_ZX × 21/16). Tiles 16x21 (exacto). Texto: línea de 8 px = 10,5 px: posiciones por redondeo, glifos de 8x10 u 8x11 (la fuente guarda 8x11 y se recorta a 10 si la línea siguiente empieza a +10).
Estructura de assets: `assets/Original/` = hojas PNG a resolución ORIGINAL del Spectrum; `assets/QL-PNG/` = hojas ya adaptadas al QL (factor 21/16, 8 colores del QL), generadas automáticamente; `assets/QL-Manual/` = retoques manuales del usuario sobre esas hojas (tienen prioridad sobre QL-PNG al empaquetar).

## C8b. API añadida en T008
`sc_abandonar()` (cierra la misión con informe de derrota), `sc_vision_r`, `sc_puede_ver`, `sc_regiones_calcular` (regiones transparentes 8-conexas; se recalculan al abrir puertas), `sc_mapa_version`. Ver `src/logic/sc_juego.h`.

## C9. Composición e isométrico
`comp.bin` formato QLCP1 (ver `assets/COMPOSICION.md`; ops TEXT, TILE, BIG, BLOCK, TRAMA, FILL, TILEMAP; paso de filas 10/11). `iso.bin` (QLBD) y `comp.bin` se precargan enteros al arrancar el menu y quedan residentes (no hace falta el disco para dibujar). El botón de vista 3D (232,210) conmuta la vista 9x9 entre 2D (16x21 por celda) y 3D isométrica (144x189). Oráculo del 3D: `analisis/spacecrusade/herramientas/sc_iso.py`.

## C6b. Formato de sonido SCS1
Diferencias por cuadro a 50 Hz con máscara de registros y cuadros vacíos comprimidos; periodos reescalados a 750 kHz (QSound). `sonido_bin` residente, `musica_bin` bajo demanda. Ver cabecera de `tools/gen_snd.py`.

## C8c. API añadida en T017
`sc_cartas_setup`, `sc_usar_orden`, `sc_usar_equipo` (la carta es una máscara `SC_EQ_*` de `sc_grupos.h`), `sc_escanear`, `sc_escan_bloquear`, `sc_disparar_ex` (modo 1 = pistola de plasma del Arma Combinada; relanzado automático de un dado 0), `sc_melee_ex` (relanzado del Brazo Biónico), `sc_ent_cuadrante(e)` (0..3, para dibujar el Acorazado 2x2), `rd==2` = objeto portátil sin celda en `sc_occ`, estado de cartas en `sc_grp[g].c`. La UI debe: pantalla de setup de cartas, iconos 4/5 → órdenes/equipo, Acorazado por cuadrantes, objetos de misión (fijos/portátiles).

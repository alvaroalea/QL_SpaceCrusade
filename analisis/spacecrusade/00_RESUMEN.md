# 00 - RESUMEN: Space Crusade (Gremlin / Hasbro Bradley, 1992; ZX Spectrum 128K, edicion Dro Soft)

**Leer primero.** Analisis de la cara A (128K) del TZX `ref/Space Crusade - Side 1 - 128K (Dro Soft).tzx`; la cara B (48K) solo se ha contrastado a nivel de bloques/cargador (01 §4). Herramientas: SkoolKit 10.1 (`tmp/zx/venv`) + un oraculo Z80 propio (`herramientas/sc_sim.py`) que ejecuta rutinas originales y juega con un bot de menus.

## Estado por fases
| Fase | Estado | Verificacion |
|---|---|---|
| 1 Carga (`01_carga.md`) | **completa** | snapshot `.z80` 128K reconstruido y ejecutado; titulo identico a SkoolKit |
| 2 Desensamblado (`02_codigo/`) | **completo y reensamblable**; **cobertura parcial** (~6,5 k instrucciones ejecutadas; ver `trazas/`) | `skool2bin` reproduce **byte a byte** las 7 regiones (fija 32 KB, bancos 0,1,3,4, reproductores 6 in-game/titulo): `02_codigo/verificacion_reensamblado.txt` |
| 3 Rutinas (`03_rutinas.md`) | parcial: arranque, ISR, utilidades, dados, RNG, mapa, misiones, eventos, dibujo, sonido | rutinas marcadas **(C)** ejecutadas aisladas |
| 4 Mecanicas (`05_mecanicas.md`) | **parcial**: flujo, controles, RNG, dados, eventos (estructura), generacion de aliens, campana | dados y RNG por estadistica con el codigo original |
| 5 Solucion (`06_solucion.md`) | objetivos de las 12 misiones (textos + datos), secundarias, aliens por mision | datos extraidos; **no** se han jugado misiones completas |
| 6 Assets | **completa** (ver abajo) | regeneracion determinista (`herramientas/verificar.sh`) |
| 7 Verificacion | `herramientas/verificar.sh` | regenera y compara assets, reensamblado, oraculo (descompresor/dados) |

## Que es el juego (para el portador)
Adaptacion por turnos del juego de mesa. 3 capitulos (Blood Angels, Imperial Fists, Ultra Marines) de 5 marinos cada uno, 12 misiones, tablero de **40x40 celdas de 16x16 px** (vista 9x9 + minimapa), aliens ocultos que se revelan, 13 eventos aleatorios, dados propios (valores 0-2 / 0-3, **no** los del juego de mesa), rangos e insignias, codigo de grabacion. Interfaz con cursor (teclado/joystick) sobre botones de 8x8 px; solo efectos AY y un tema de titulo de 3 min 20 s. No hay ROM ni 7FFD mas alla de 5 bancos; **el juego completo son ~14 KB fijos + 5 bancos de 16 KB (~100 KB en total, descomprimido ~140 KB)**.

## Datos clave (todos regenerables)
* **Mapas de las 12 misiones** (40x40, tiles ya resueltos): `assets/json/misiones/mision_NN.json` (+ PNG `mapa_mision_NN.png`). **Cabeceras** de 119 B con la tabla de aliens por tipo y numero de grupos (04 §4).
* **Tiles 16x16 (55)**, **sprites 16x16 con mascara (33)**, **fuente 8x8 (256)**, **~25 pantallas** capturadas (titulo, menus, setup, lista de misiones, briefings, tablero, informes, mapas), todo en `assets/graficos/` (+ `indice.txt`, `tiles.json`, `sprites.json`). Color por atributo de celda 8x8 (attribute clash conservado), pixel 1x1, aspecto 1,0.
* **Textos** (briefings, informes, mensajes, nombres): `assets/json/textos.json` (charset: 0x80-0x85 = áíéóúñ).
* **Musica/efectos**: `assets/musica/titulo.psg` (bucle de 9984 cuadros) y **25 efectos** `sfx_NN.psg`, mas los datos originales descomprimidos del reproductor (`bank6_*.bin`). **PT3 no es posible**: reproductor propio de Imagitec (formato de patrones/instrumentos distinto, no PT3).
* **Dados y RNG** verificados (05 §2-3).

## Mecanicas y solucion en 5 lineas
1. Cada turno el jugador mueve (casillas cian) y dispara con los 5 marinos de su(s) grupo(s) desde fuera de la rampa de aterrizaje; despues juegan los aliens y se sortea 1 de 13 eventos (con contador).
2. Dados: ligero 0/1/2 (4/6,1/6,1/6) y pesado 0/1/2/3 (3/6,1/6,1/6,1/6), tipos de dado que cualquier combatiente tira; la tirada es la suma y el dano se guarda en la celda (`A` menos la suma de la tirada contraria en melee).
3. Aliens por mision y numero de grupos: tabla en la cabecera de mision; se colocan al azar sobre celdas libres (excepto el Acorazado, que fija la mision).
4. Victoria: objetivo principal de cada una de las 12 misiones (06) con minimo de puntos y turnos; fin = informe con rango (Sargento ... Capitan Supremo) e insignias.
5. Campana: rango/insignias persisten por grupo y se guardan con una clave de 8 hex; la cara B (48K) carga las misiones desde cinta.

## Incertidumbres (resumen; detalle en 05 §7, 04 y 07)
* **IA de aliens y reglas de movimiento/vision**: no extraidas (el bot no alcanzo un turno alien completo).
* Disposicion exacta de los registros de marino (6 x 19 B), puntos/rangos, formula de la clave de grabacion, limites de turnos (cabecera +0).
* Cartas de equipo/ordenes (iconos 4/5): no analizadas.
* Semantica de varios campos de cabecera/entidad marcados *(P)* o *(?)* en 04.
* Cara B (48K): solo bloques y cargador.
* Cobertura de codigo parcial (partidas de bot en 4 misiones): el resto del codigo esta desensamblado pero no confirmado.

## Reglas del juego (T002)
`09_reglas_juego.md` (movimiento, vision, combate, turno alien, puntos, rangos; marcado C/O/P), tablas en `assets/json/reglas_tablas.json`, referencia ejecutable `herramientas/sc_reglas.py`, verificacion `herramientas/verificar_reglas.sh`. Corrige: cabecera +0 no es el limite de turnos (el limite es 40); puntos por muerte = `cab[9+4*(tipo-1)]`.

## T010: UI como composicion e isometrico
`10_ui_iso.md`: modo isometrico 3D (boton `bank4:DD93`, renderizador `bank1:DFBE` reimplementado en `herramientas/sc_iso.py` y verificado 0 bytes distintos en 127 capturas), hojas `assets/graficos/iso/` y `assets/graficos/ui/` (+ JSON en `assets/json/{iso,ui}`), reconstruccion de pantallas desde las primitivas del original (10 de 12 pantallas exactas). Verificar: `herramientas/verificar_t010.sh`. `sc_extract.py` corregido (37 sprites: D378, D3BC, D404+68k, DAF6+68k).

## T014: sprites 2D, misiones, eventos y cartas
`11_misiones_cartas.md`: sprites 2D de marinos/aliens (hoja `assets/graficos/2d/unidades2d_hoja.png`, regla de giro `bank4:E0FC` verificada contra el original), **objetivo real de las 12 misiones** (rutinas `DA5A..DAFE` ejecutadas: umbrales, objetos, compuertas, ganchos), 13 eventos, ordenes/equipo por grupo y reglas de setup, Acorazado 2x2. Datos: `assets/json/{misiones_reglas,cartas_eventos,unidades2d}.json`. Verificar: `herramientas/verificar_t014.sh`. **Corrige a T006/06**: M2 sin antidoto, M4/M5 solo exigen recoger el objeto, M6 = abrir puerta con vecino 0x20, secundaria solo puntua tras el evento 10.

## Que leer despues
`08_port_notas.md` (HAL vs logica, modulos y orden, memoria QL), `04_estructuras.md` (formatos), `05_mecanicas.md`, `07_hallazgos.md`, `03_rutinas.md`.

## Regenerar todo
`herramientas/build.sh` (con `COBERTURA=1` repite la cobertura, ~40 min) y `herramientas/verificar.sh` (~2 min). Requiere `tmp/zx/` (SkoolKit) ya instalado (`source tmp/zx/env.sh`).

## Contenido
```
00_RESUMEN.md 01_carga.md 03_rutinas.md 04_estructuras.md 05_mecanicas.md 06_solucion.md 07_hallazgos.md 08_port_notas.md
02_codigo/    spacecrusade_{fija,b0,b1,b3,b4,b6g,b6t}.{ctl,skool,asm} + verificacion_reensamblado.txt
notas/        notas_<region>.txt  (pasada manual del .ctl; sobrevive a regenerar)
assets/graficos/{tiles,sprites,pantallas}  indice.txt  fuente.png  *_hoja.png
assets/json/  tiles, sprites, textos, misiones(+/mision_NN), ESQUEMA.md
assets/musica/ titulo.psg sfx_00..24.psg resumen.json bank6_*.bin
herramientas/ sc_tzx2z80 sc_sim sc_sesion sc_unpack sc_extract sc_cobertura sc_bot sc_dis sc_png sc_psg sc_mem sc_verifica_oraculo build.sh verificar.sh
trazas/       cobertura.txt (banco dir) + README
```

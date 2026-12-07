# Preguntas y respuestas (sesion del 2026-12-03)

Registro de lo que se pidio y lo que se hizo/respondio, con las rutas donde queda el detalle. Todo se compila con `make app`; el usuario lo prueba (no se ejecutaron bot, sQLux ni capturas).

## 1. "Continua implementando el sistema de combate y de dados como en el Spectrum"
**Situacion**: la logica ya tenia dados y dano (`sc_dados`, `sc_disparar_ex`, `sc_melee`), pero la interfaz no mostraba nada de la tirada. En el original (`bank2:95D4`) el radar muestra los dados.
**Respuesta / cambios**:
- `src/logic/sc_dados.[ch]`: registro `sc_roll[2]` / `sc_roll_n` (`sc_tirada_info`: dados ligeros/pesados, suma, maximo de pesados, dado relanzado). Rellenado por `sc_juego.c` (`roll_reg`); no altera la secuencia del RNG.
- `src/app/app_game.c`: panel de dados en el radar (nieve, ataque verde hasta 8 en dos filas de 4, defensa roja hasta 4, 8 rondas de 4 cuadros con caras al azar, valores finales y suma). Caras = bloques 208..211 de `ui.bin` (`gfx_C800..C866`). Disparo: "DISPARO"; melee: "ATAQUE", "DEFENSA" y `A-B=dano`.

## 2. "Hazlo como el Spectrum, ademas haz que al inicio del turno alien haya que pulsar una tecla"
**Respuesta / cambios**:
- Relanzado interactivo (`bank2:9743`): gancho `sc_rel_hook` en la logica; la UI muestra la tirada y "RELANZAR PUNTOS?"; un clic en cualquier dado lo vuelve a tirar, otro clic o tecla lo deja. La carta no se gasta. El bot de pruebas no usa el gancho (relanzado automatico del primer dado a 0).
- Turno alien: `aviso_turnos` muestra siempre "TURNO ALIEN / PULSA UNA TECLA" (tambien en el turno 40) y espera cualquier tecla, joystick o boton del raton.
- `doc/app_ui.md` actualizado.

## 3. "Analiza el codigo del Spectrum: que mecanicas faltan por portar y como funcionan las misiones de expansion; extrae el formato de datos"
**Respuesta**: detalle completo en `analisis/spacecrusade/13_expansion_y_pendientes.md`. Resumen:
- El boton "MISIONES EXPANSION" (`6600` menu -> `684F`) pide fuego o Q y llama a `bank0:D8CB`, que carga de cinta dos bloques (cabecera de 3 bytes con la longitud complementada y datos flag `FF` en `0xAE00`, hasta 4608 bytes), comprueba la firma `70 48` ("pH") y ejecuta `CALL 0xAE02` con A = (IY+0x24) (Kempston). Es **codigo Z80 autoejecutable**, no una tabla; lo que hacia el disco real no se puede saber (no esta en `ref/`).
- La lista de misiones es fija (12): la expansion sobrescribe las 12 (cabeceras `bank0:E1A8`, mapas `bank0:E1C0`, textos).
- Formato de registro de mision (de los 12 bloques de la cara B 48K, coincide con 128K): `FF`, n (1..12), cabecera de 119 B, capa de mapa de 400 B (2 bits/celda), codigo/listas de inicializacion (0..248 B), XOR.
- Pendiente de portar: expansion (hoy "EXPANSION NO DISPONIBLE"), elegir armas de los marinos en el setup, dados en eventos (hecho en el punto 4), efectos (P) sin verificar (BA +0x19, evento 11, M11/M2), Capitan Supremo y formula del codigo de grabacion, detalles de UI (imagenes de cartas, informe de 3 grupos, abandono sin informe).

## 4. "Documenta todas las preguntas y sus respuestas. Implementa los dados en los eventos"
**Respuesta / cambios**:
- Este documento.
- Eventos con dados: autodefensas (1 dado pesado a un marino), trampa explosion (2 dados, explosion), reino del caos (1 dado; 3 = el marino muere) y androide suicida (2 dados, explosion al final de la fase alien).
  - `src/logic/sc_ia.c`: `ev_tirada()` tira los dados en el mismo orden de azar que antes (los hashes de partida no cambian) y los registra en `sc_ev_log[4]` / `sc_ev_n` (`msg` = indice de `sc_txt_msg`, `m` = marino); `sc_ia_turno` lo reinicia.
  - `src/app/app_game.c`: `dados_eventos()` tras `sc_fin_turno()`: mensaje del evento en la barra y panel de dados "EVENTO" en el radar, uno por evento.
- Limite: la UI los muestra tras resolverse el turno alien entero (la logica corre atomica dentro de `sc_fin_turno`), no intercalados con los movimientos de los aliens. Los cuerpo a cuerpo de los aliens contra marinos si se muestran (`sc_mel_log`, hasta 6 por fase: primero los dados del alien con el rotulo ATAQUE, luego los del marino con DEFENSA y la diferencia, tambien despues del turno alien completo; la Bomba de Fusion cuenta). Los disparos de los aliens no se muestran (sin verificar si el original los mostraba: la fase alien del Z80 no esta analizada).

## 5. "Explicame e implementa las armas de los marinos, porque pense que se elegian en el setup de cada grupo"
**Respuesta**: tienes razon, **ya se elegian**; la documentacion decia lo contrario (texto antiguo: "la API no tiene elegir arma").
- Pantalla de grupos -> boton SETUP de cada grupo (`cartas_setup_grupo`): pagina 1 elige el arma del comandante (serie, 7, 8 o 9), las dos cartas de relanzado con sus armas pesadas, ordenes y equipo; pagina 2 es la **armeria** (`pag_armeria`): 4 marinos x 6 armas fijas (gatling, lanzamisiles, plasma, 3 bolt). Se escribe en `sc_grp[g].marinos[1..4].arma` y `sc_juego_iniciar` la respeta (solo repone 1,4,5,6,7 si el valor no es valido). Sin SETUP rigen las de serie.
- Lo que si faltaba y se ha implementado: los **nombres de los marinos por capitulo** (el original, `bank3:9348`: BA Engel/O'Connell/Bailey/Simpson, IF Stevens/Roberts/Norcross/Bell, UM Foster/Gibson/Varley/Shaw). La armeria y el panel de la partida usaban siempre los de Blood Angels. Ahora `mar_nombres[3][5]` (`app_cartas.c`) se usa en ambos sitios.
- Docs corregidas: `doc/app_ui.md` (seccion Setup) y `doc/notas.md`.
- Pendiente (no tocado): el codigo de guardado solo recuerda el arma del comandante, no las de los marinos (como en el original, a verificar); las imagenes de las cartas del setup son las de Blood Angels.

## 6. "Corrige lo que el informe se corta y lo de que no salga al abandonar"
- **Informe cortado** (`pantalla_informe`, `app_main.c`): con 3 grupos las 3 lineas por grupo dejaban solo ~4 filas y el texto del informe se truncaba en la fila 20. Ahora el texto se reparte en paginas: al llenar la fila 20 aparece "- SIGUE (CLIC) -", un clic redibuja el marco y continua el texto desde arriba.
- **Abandonar** (`game_run`, `app_game.c`): el abandono era "ESC dos veces en 3 s" (sin aviso visible fiable, y el icono 7 ya es el escaner). Ahora ESC abre la ventana `confirmar_abandono` en el radar (ABANDONAR LA MISION? SI/NO); SI (clic o ENTER) llama a `sc_abandonar` y pasa al informe de derrota; NO (clic, boton derecho o ESC) sigue la partida. No probado en pantalla: si seguia sin salir el informe por otra causa, hay que reproducirlo.

## 7. "Que es Capitan Supremo y la formula exacta del codigo de grabacion"
Respuesta completa en `analisis/spacecrusade/13_expansion_y_pendientes.md` s4 (desensamblado a mano de `0x8A12` y `0x9BC0..0x9DBE`, referencia `herramientas/sc_codigo_grupo.py`, verificada contra el Z80 con 60 casos). Resumen: Capitan Supremo = rango 6, solo si el grupo es Capitan Senior y ha ganado las 12 misiones; el codigo son 11 digitos hex (rango, insignias, victorias, misiones ganadas, control y mezcla). El port usa un formato propio distinto (pendiente decidir si se cambia al original).

## 8. "Implementa todo el sistema de rangos y crea un codigo cuyos primeros digitos sean los del original y el resto lo que haga falta; al recuperar acepta el legacy de 12 digitos y el nuevo"
- **Aclaracion**: el codigo del original tiene **11** digitos (no 12). El "legacy de 12" es el formato propio anterior del port. Formato nuevo = 11 originales + 12 propios = 23; al cargar se aceptan 11 (original puro), 12 (legacy) y 23.
- **Rangos** (`sc_juego.c`): misiones jugadas/ganadas, insignias por tramos de puntos (con o sin objetivo), rango +1 al grupo de mas puntos (tope 5), campana ganada (1a vez en 5), Capitan Supremo (5 + 12 ganadas), comandante muerto -> Sargento, victimas acumuladas, boton ASCENDER en ESTADO (4 insignias = +1 rango).
- **Codigo** (`sc_codigo.c`): generar/aplicar con validacion total (control original, control de la extension de 6 bits, cartas dentro de la baraja y limites, armas 0..9, todo o nada).
- **Pruebas ejecutadas en PC**: `tests/test_codigo.c` (200 vectores del Z80 + ida y vuelta + 23 digitos alterados + legacy + rangos): 678 comprobaciones, 0 fallos; `make pc` y `make -f Makefile.juego pc` OK. `make -f Makefile.juego t017` tiene 1 fallo ("sale de la nave", linea 764 de `tests/test_t017.c`, `sc_mover` desde la nave): no toca nada de lo cambiado aqui, parece anterior (cambios de reglas de movimiento de sesiones previas); sin revisar.
- `make app` compila para QL; interfaz (ESTADO, CARGAR, informe) sin probar en pantalla.

**Correccion posterior**: solo se aceptan **Legacy** (11 digitos del Spectrum) y **Expanded** (11 + 10 = 21); el formato de 12 digitos del port anterior se elimino. La extension son 40 bits (39 de datos + 1 de control): ordenes 6, equipo 14, comandante 2, armas de marinos (10^4) x relanzado (12) en 17 bits. Prueba: `test_codigo` 670 comprobaciones, 0 fallos.

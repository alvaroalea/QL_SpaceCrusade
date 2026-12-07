# Space Crusade para Sinclair QL

[![English](https://img.shields.io/badge/Language-English-blue)](README.en.md)
[![Español](https://img.shields.io/badge/Language-Español-red)](README.md)

Port **no oficial y sin ánimo de lucro** del videojuego de estrategia por turnos *Space Crusade* (Gremlin Graphics / Hasbro, 1992, basado en el juego de mesa) del ZX Spectrum 128K al **Sinclair QL** (68008 a 7,5 MHz, Mode 8, 256x256, 8 colores).

> **Estado: en desarrollo.** Jugable de principio a fin en el emulador sQLux; **no probado en un QL real**. Consulta [`doc/pasos.md`](doc/pasos.md) para el estado detallado.

## Capturas

<table>
<tr>
<td align="center"><img src="doc/img/01_carga.png" width="384" alt="Pantalla de carga"><br><sub>Pantalla de carga</sub></td>
<td align="center"><img src="doc/img/02_cartas.png" width="384" alt="Menú de selección de cartas de equipo"><br><sub>Menú de selección de cartas de equipo</sub></td>
</tr>
<tr>
<td align="center"><img src="doc/img/03_tablero_2d.png" width="384" alt="Tablero en vista 2D"><br><sub>Tablero en vista 2D</sub></td>
<td align="center"><img src="doc/img/04_tablero_3d.png" width="384" alt="Tablero en vista isométrica 3D"><br><sub>Tablero en vista isométrica 3D</sub></td>
</tr>
</table>

## Qué incluye
- Lógica del juego en **C89** portable (compila en PC con `gcc -std=c89 -pedantic` y en QL con xtc68): 12 misiones, 3 capítulos de 5 marinos, combate con los dados del original, visión, movimiento, turno de los aliens, puntuación y rangos.
- Interfaz con ratón (QIMI/QIMSI) o teclado (W/S/O/P, espacio, ENTER = fin de turno, ESC = atrás), vista del tablero 2D y **vista isométrica 3D** conmutable.
- Menús y pantallas **compuestas** a partir de tiles, iconos y texto (no volcados de pantalla) para ahorrar memoria y disco.
- Rutinas críticas en **ensamblador 68000** (con la versión en C como referencia y tests de equivalencia).
- Sonido para la tarjeta **QSound** (música del título y 25 efectos); silencio sin error si no está.
- Imágenes de distribución: disco `.img` (720 KB) y disco duro `.win`.

## Requisitos de la máquina objetivo
QL con 640 KB de RAM, Minerva recomendado, y **disco duro `.win` o disquetera de 720 KB** (ambos soportados). Opcionales: tarjeta de sonido QSound en `$C0000` y ratón QIMSI/QIMI.

## Aviso legal importante
Este repositorio **no contiene** el juego original: los ficheros de `ref/` (TZX) no se distribuyen y debes aportarlos tú. Los gráficos y datos se **extraen en tu máquina** a partir de tu copia. Las imágenes `.img`/`.win` generadas contienen material derivado del original: **no las distribuyas**. *Space Crusade* es marca de sus propietarios; este proyecto no está afiliado a ellos.

## Cómo construir
```sh
herramientas/ql/instalar.sh     # compilador xtc68, qltools, qxltool, sQLux en tmp/ql/
herramientas/zx/instalar.sh     # SkoolKit, ZEsarUX en tmp/zx/ (solo para el análisis)
source tmp/ql/env.sh
# coloca tus TZX en ref/ ; el análisis y los assets se regeneran con:
analisis/spacecrusade/herramientas/build.sh
make -C assets                  # gráficos a Mode 8
make dist                       # ejecutable + build/final/spacecrusade.img / .win (única, con español e inglés)
```
Pruebas en PC: `make pc`, `make -f Makefile.juego pc`, `make hal-pc`. Pruebas en sQLux: `tests/*_sqlux.sh` (una instancia a la vez).

## Cómo jugar
Arranca `build/final/spacecrusade.img` (o `.win`) en sQLux o en un QL: `LRUN flp1_boot` / `LRUN win1_boot`. Instrucciones en [`build/final/LEEME.txt`](tools/LEEME.txt).

### Controles
- **Ratón:** QIMI o QIMSI, con el botón izquierdo para elegir y actuar.
- **Sin ratón (solo teclado):** el puntero se mueve con las teclas **W** (arriba), **S** (abajo), **O** (izquierda) y **P** (derecha), o con los **cursores**. La tecla **espacio** hace de botón izquierdo (clic). En este modo W/S y los cursores no cambian la misión en la lista de misiones: mueven el puntero.
- **Ayuda del puntero:** si no hay ratón activo, el puntero salta a veces a la zona donde estará el siguiente clic (la flecha de confirmar, el primer botón de acción al elegir un marino, el centro del radar ante un aviso...).
- **Teclas 1 a 5:** eligen el marino del retrato correspondiente (una segunda pulsación centra la vista en él).
- **Tecla D** (o clic en el botón de desplazamiento, bajo el 3D): activa y desactiva el modo desplazamiento. Mientras está activo, las teclas de movimiento del puntero desplazan la vista una casilla en el tablero y no se pierde el movimiento o disparo elegido, así que se puede mirar hasta dónde llega el alcance o la cobertura. Se sale con D, o con espacio sobre el botón de desplazamiento. Con ratón sigue funcionando normal.
- **Botón derecho** sobre el tablero o el radar: desplaza la vista a ese punto. Sobre el icono 3D, mantenido, muestra la vista 3D.
- **Enter:** fin de turno del equipo. **Esc:** abandonar la misión (con confirmación).

## Estructura
`src/logic` (reglas, IA), `src/hal` (pantalla, entrada, sonido), `src/app` (interfaz), `src/asm` (generado), `assets/` (hojas editables `Original/`, `QL-PNG/`, `QL-Manual/`), `analisis/` (ingeniería inversa del original), `doc/` (pasos, decisiones, notas técnicas, contratos, mejoras de agentes), `tareas/` (fichas).

## Documentación
[`doc/pasos.md`](doc/pasos.md) · [`doc/decisiones.md`](doc/decisiones.md) · [`doc/technical.md`](doc/technical.md) · [`doc/notas.md`](doc/notas.md) · [`doc/mejorar_agentes.md`](doc/mejorar_agentes.md)

## Limitaciones conocidas
Ver [`doc/notas.md`](doc/notas.md): cartas, algunos objetivos de misión y eventos son simplificaciones donde el análisis del original no llegó; sonido no oído en hardware real.

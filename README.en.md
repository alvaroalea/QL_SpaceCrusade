# Space Crusade for the Sinclair QL

[![English](https://img.shields.io/badge/Language-English-blue)](README.en.md)
[![Español](https://img.shields.io/badge/Language-Español-red)](README.md)

An **unofficial, non-commercial** port of the turn-based strategy game *Space Crusade* (Gremlin Graphics / Hasbro, 1992, based on the board game) from the ZX Spectrum 128K to the **Sinclair QL** (68008 @ 7.5 MHz, Mode 8, 256x256, 8 colours).

> **Status: work in progress.** Playable from start to finish in the sQLux emulator; **not tested on real QL hardware**. See [`doc/pasos.md`](doc/pasos.md) (Spanish) for the detailed log.

## Screenshots

<table>
<tr>
<td align="center"><img src="doc/img/01_carga.png" width="384" alt="Loading screen"><br><sub>Loading screen</sub></td>
<td align="center"><img src="doc/img/02_cartas.png" width="384" alt="Equipment card selection menu (Spanish UI)"><br><sub>Equipment card selection menu (Spanish UI)</sub></td>
</tr>
<tr>
<td align="center"><img src="doc/img/03_tablero_2d.png" width="384" alt="Board, 2D view"><br><sub>Board, 2D view</sub></td>
<td align="center"><img src="doc/img/04_tablero_3d.png" width="384" alt="Board, isometric 3D view"><br><sub>Board, isometric 3D view</sub></td>
</tr>
</table>

## Features
- Game logic in portable **C89** (builds on a PC with `gcc -std=c89 -pedantic` and on the QL with xtc68): 12 missions, 3 chapters of 5 marines, combat with the original's dice, line of sight, movement, alien turn, scoring and ranks.
- Mouse (QIMI/QIMSI) or keyboard (W/S/O/P, space, ENTER = end turn, ESC = back), 2D board view and a switchable **isometric 3D view**.
- Menus and screens are **composed** from tiles, icons and text (no full-screen dumps) to save RAM and disk.
- Critical routines in **68000 assembly** (the C version is kept as reference, with equivalence tests).
- **QSound** support (title music and 25 effects); silent, without error, if the card is absent.
- Distribution images: `.img` floppy (720 KB) and `.win` hard disk.

## Target machine
QL with 640 KB RAM, Minerva recommended, and a **`.win` hard disk or a 720 KB floppy drive** (both supported). Optional: QSound card at `$C0000` and a QIMSI/QIMI mouse.

## Important legal notice
This repository **does not contain** the original game: the files in `ref/` (TZX) are not distributed and you must supply them. Graphics and data are **extracted on your machine** from your own copy. The generated `.img`/`.win` images contain material derived from the original: **do not redistribute them**. *Space Crusade* is a trademark of its owners; this project is not affiliated with them.

## Building
```sh
herramientas/ql/instalar.sh     # xtc68 compiler, qltools, qxltool, sQLux into tmp/ql/
herramientas/zx/instalar.sh     # SkoolKit, ZEsarUX into tmp/zx/ (analysis only)
source tmp/ql/env.sh
# put your TZX files in ref/ ; analysis and assets are regenerated with:
analisis/spacecrusade/herramientas/build.sh
make -C assets                  # graphics to Mode 8
make dist                       # executable + build/final/spacecrusade.img / .win (single image, Spanish and English)
```
PC tests: `make pc`, `make -f Makefile.juego pc`, `make hal-pc`. sQLux tests: `tests/*_sqlux.sh` (one instance at a time).

## Playing
Boot `build/final/spacecrusade.img` (or `.win`) in sQLux or on a QL: `LRUN flp1_boot` / `LRUN win1_boot`. See [`tools/LEEME.txt`](tools/LEEME.txt) (Spanish).

### Controls
- **Mouse:** QIMI or QIMSI, left button to choose and act.
- **No mouse (keyboard only):** the pointer moves with **W** (up), **S** (down), **O** (left) and **P** (right), or with the **cursor keys**. The **space bar** acts as the left button (click). In this mode W/S and the cursor keys do not change the mission in the mission list: they move the pointer.
- **Pointer help:** when no mouse is active, the pointer sometimes jumps to where the next click will be (the confirm arrow, the first action button after choosing a marine, the centre of the radar on a prompt...).
- **Keys 1 to 5:** choose the marine of the matching portrait (pressing again centres the view on it).
- **Key D** (or clicking the scroll button below 3D): turns scroll mode on and off. While it is on, the pointer keys scroll the view one square on the board, and the chosen move or shot is not cancelled, so you can check how far the movement or cover reaches. Leave it with D, or with space over the scroll button. With a mouse it keeps working normally.
- **Right button** on the board or the radar: moves the view to that point. Held over the 3D icon, it shows the 3D view.
- **Enter:** end the squad's turn. **Esc:** abandon the mission (with confirmation).

## Layout
`src/logic` (rules, AI), `src/hal` (screen, input, sound), `src/app` (UI), `src/asm` (generated), `assets/` (editable sheets `Original/`, `QL-PNG/`, `QL-Manual/`), `analisis/` (reverse engineering of the original), `doc/` (log, decisions, technical notes, contracts, agent improvements), `tareas/` (task sheets).

## Known limitations
See [`doc/notas.md`](doc/notas.md): cards, some mission objectives and events are simplifications where the analysis of the original did not reach; sound has not been heard on real hardware.

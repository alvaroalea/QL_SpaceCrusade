# herramientas/ql — kit del programador en C para QL

No incluye programas de terceros: los descarga y compila `instalar.sh` la primera vez que se usa el agente en un proyecto, en `tmp/ql/` (borrable).

| Herramienta | Origen | Para qué |
|---|---|---|
| **xtc68** (`qcc`, `c68`, `as68`, `qld`, `qcpp`, `qdos-ar`) | https://codeberg.org/stronnag/xtc68 (mirror GitHub stronnag/xtc68 `71cef91`) | compilador C89 y ensamblador |
| Runtime C68 4.24 (cabeceras y libc) | https://github.com/xXorAa/c68-support `0c194ce` (alternativa: https://dilwyn.qlforums.co.uk/c/ `424frun1.zip`) | `stdio.h`, `qdos.h`, `libc.a`... se instala con `sdk-install.sh` |
| **qltools** | https://github.com/NormanDunbar/qltools | imágenes de disco `.img` (720 KB) |
| **qxltool** | https://github.com/xXorAa/qxltool (rev fijada, sin parches; necesita zlib y ncurses) | volúmenes `.win` (QXL.WIN) |
| **sQLux** | https://github.com/SinclairQL/sQLux (+ parches) | emulador (Minerva 1.98, TK2) |
| mdvtool (opcional) | https://github.com/xxoraa/mdvtool | imágenes de microdrive `.mdv` |
| vasm (opcional) | http://sun.hasenbraten.de/vasm/ | ensamblador 68000 sintaxis Motorola (la cadena C usa `as68`) |

**`recursos/Hermes2_20_rom`** (2048 bytes, sha256 `1c610053…1060`; firmware del IPC 8049 para `IPC_ROM`) es un fichero binario copiado de una instalación local de sQLux (no se ha localizado su origen público); `instalar.sh` lo copia junto a las ROM de sQLux. Sin él sQLux arranca con el IPC de alto nivel y las medidas de teclado/BEEP no valen. Cualquier otro fichero de `recursos/` se copia igual.

Uso: `herramientas/ql/instalar.sh && source tmp/ql/env.sh` (con `QL_SQLUX_SRC=~/src/sQLux` sQLux se construye desde su rama `profile`) (pone `qcc`, `QLINC`, `QLLIB`, `qltools`, `qxltool`, `sqlux` en el entorno). Necesita `git gcc make meson ninja cmake` y `libsdl2-dev` para sQLux; sin ellos el agente lo dice y sigue con lo que pueda.
- `parches/`: parches propios sobre los fuentes originales (ver su README).
- `plantillas/`: código que funciona en proyectos anteriores y se **copia y adapta** (no se compila desde aquí): `qlvars.h` (leer variables de SuperBASIC), `ql_envsetup.c` (`_envsetup` seguro para Minerva sin TK2), `plat_ql_xcom.c` (consola, teclado, reloj, salida), `ql_ipc.asm` (trap #1/#3, IPC), `qdos68k.s` (KEYROW, MT.DMODE, tarea de 50 Hz, pila alta), `platform_ql.c` (RAM alta con «tapón»), `doblebuffer_minerva.c` (F3/F4).
- `referencia/`: `HARDWARE_QL.md` (pantalla, consola, IPC, ratones QIMSI/QIMI/PE), `MEMORIA.md` (qué ocupa la memoria de un QL de 640 KB), `qsound_detection.md`, `QSOUND.md`.

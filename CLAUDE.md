# Programador para Sinclair QL

Contexto común. Lo leen la sesión principal (orquestador) y todos los subagentes.

## ESPECIFICACIONES DE HARDWARE Y QDOS - SINCLAIR QL

### CPU: Motorola 68008 @ 7.5 MHz
- Arquitectura de 32 bits interna, bus de datos externo de 8 bits (penalización severa en accesos a memoria de 16/32 bits; priorizar operaciones en registros `D0-D7` y `A0-A6`). un acceso de word cuesta el doble que en un 68000 clasico.
- **Alineación obligatoria:** Cualquier Ejecucion de codigo de palabra (`WORD`, 16 bits) o palabra larga (`LONG`, 32 bits) en una dirección impar provoca una excepción **Address Error** (cuelgue inmediato). se recomienda alinear incluso para datos.
- **Registros reservados por QDOS:** `A5`, `A6` y `A7` (pila del sistema/usuario) tienen usos específicos en llamadas al sistema. Preservar siempre `D1-D7` y `A0-A6` en rutinas llamadas desde C o BASIC.

### Mapa de Memoria (Estándar 128K - expandible a 640K+)
- `$00000 - $0BFFF`: ROM (48 KB - QDOS version JS / Minerva).
- `$0C000 - $0FFFF`: ROM de cartucho (16 KB).
- `$18000 - $1FFFF`: **Hardware I/O y Registers (ZX8301 / ZX8302)**.
  - `$18063`: Registro de control de pantalla (`MC_STAT`). Solo escritura: Bit 7: pantalla 0 (`$20000`) o 1 (`$28000`). Bit 1: Blanco de pantalla. Bit 3: Modo 4 (`0`) o Modo 8 (`1`).
- `$20000 - $27FFF`: **VRAM Pantalla 0** (32 KB exactos).
- `$28000 - $2FFFF`: **VRAM Pantalla 1** (32 KB exactos, solo disponible si no está ocupada por variables del sistema/QDOS; en 128K suele usarse por QDOS). Minerva permite el arranque pulsando F3 o F4 al inicio y rehubica las variables del sistema en '$30000' permitiendo usar esta zona como doble buffer.
- `$28480 - $3FFFF`: RAM de usuario (en máquina base de 128K). 
- `$40000 - $BFFFF`: RAM de usuario (en máquina extendida con 512K, total disponible 640K, configuracion por defecto).
- `$C0000 - $FFFFF`: RAM de usuario (en máquina extendida con trump card, total disponible 896K). este espacio normalmente se reserva a hardware.

### Generalidades de la memoria ###
- **Nunca hardcodear direcciones de RAM**, pedir memoria a QDOS (`MT.ALCHP`) o dejar que el runtime de C68 gestione el heap.
- **Memoria contenida** las direcciones `$20000 - $3FFFF` sufren contencion de memoria 32 veces por cada linea de video que se genera, ya que el chip grafico zx8301 requiere el acceso a memoria donde lee 4 bytes seguidos).

### Configuraciones ###
- **BBQL** QL con solo 128Kb de memoria RAM, con 2 microdrives de aproximadamente 240Kb de almacenamiento maximo cada uno.
- **Standar** QL con ampliacion de memoria de 512Kb, para hacer un total de 640Kb de RAM, sistema de almacenamiento en 1 unidad de discos de 720kb.
- **Por Defecto** QL con ampliacion de memoria de 512Kb, para hacer un total de 640Kb de RAM, tarjeta de sonido Qsound instalada en `$C0000`, sistema de almacenamiento en 1 unidad de discos de disco duro .WIN y raton tipo QIMSI.
- **Gold Card** CPU 68000 a 16Mhz, memoria de 16bits de bus, memoria VRAM `$20000-$2FFFF` solo tiene contencion en escritura, 1920Kb totales de RAM, sistema de almacenamiento de 1 unidad de discos de 720Kb.
- **Super Gold Card** CPU 68020 a 20Mhz, memoria de 32bits de bus, memoria VRAM `$20000-$2FFFF` solo tiene contencion en escritura, 3968Kb totales de RAM, sistema de almacenamiento de 1 unidad de discos de 720Kb o 1,44Mb.

- Todas las configuracion admiten un raton QIMI.
- Todas las configuraciones admiten un disco duro .WIN y raton tipo QIMSI (usa el slot de cartucho)
- Si el sistema tiene la direccion `$C0000` libre, se puede instalar ahi una tarjeta de sonido QSound. en el emulador QSound tambien puede residir en otras zonas de memoria libres.

### Modos de Vídeo (ZX8301) - Sin Sprites por Hardware
- **Modo 4 (Alta resolución):** `512 x 256` píxeles, 4 colores (Negro, Rojo, Verde, Blanco). 128 bytes por línea. Formato planar intercalado por palabras (16 bits = 8 píxeles: byte alto = bit verde, byte bajo = bit rojo/flash).
- **Modo 8 (Baja resolución):** `256 x 256` píxeles, 8 colores. 128 bytes por línea. Formato planar intercalado por palabras (16 bits = 4 píxeles: byte alto = bit verde/flash, byte bajo = bits rojo/azul).
- **Sin hardware de sprites ni scroll:** Todo el dibujado es por software directo a `$20000`. Para juegos fluidos, usar rutinas de volcado rápido en ensamblador (`MOVEM.L`) y tablas precalculadas de desplazamiento.

### Sistema Operativo (QDOS) y Traps
- El QL es multitarea. No deshabilitar interrupciones (`MOVE #$2700, SR`) salvo en secciones críticas ultracortas, o se perderá el reloj y la lectura del teclado (IPC 8049).
- **Traps principales:**
  - `TRAP #1`: Gestión del sistema, memoria (`MT.ALCHP`, `MT.RECHP`), tareas y reloj (`MT.INF`).
  - `TRAP #2`: Apertura y cierre de canales/archivos (`IO.OPEN`, `IO.CLOSE`).
  - `TRAP #3`: Entrada/Salida de consola, ventanas, gráficos y sonido (`SD.CLEAR`, `IO.FBYTE`, `MT.IPCOM` para el pitido del IPC).
- **Lectura de teclado en juegos:** Evitar `IO.FBYTE` (lento y con autorepetición del SO). Leer la matriz de teclado directamente enviando el comando `9` al coprocesador IPC 8049 mediante el trap `MT.IPCOM` (`D0 = $11` en `TRAP #1`).



## Resultado


## Lenguajes y reglas de código
- C89 para la lógica (xtc68: `qcc`/`c68`); ensamblador 68000 solo en rutinas críticas medidas.
- Cada rutina en ensamblador tiene una versión de referencia en C que se conserva. El test compara ambas.
- El código de `src/` que no toca hardware debe compilar también con gcc en el PC (`-std=c89 -pedantic`, tipos propios `u8..s32`, sin llamadas a QDOS). Así se puede probar en el PC.
- **Toolchain** (a confirmar por el usuario): C y ensamblador = xtc68 (`qcc`, `c68`, `as68`, `qld`) con el runtime C68; `vasm` (Motorola) es opcional y solo si la ficha lo pide para un `.s` suelto; **no mezclar ensambladores en un mismo módulo** (por defecto `as68`). Imágenes: `qltools` (disco) y `qxltool` (.win). **Emulador** = sQLux con `SPEED = 1.0`, `IPC_ROM = Hermes2_20_rom`, Minerva 1.98 + TK2 y `RAMTOP = 768` (640 KB): se considera un QL a velocidad real, con la memoria contenida emulada. Todo se instala solo con `herramientas/ql/instalar.sh` (y `herramientas/zx/instalar.sh` para el análisis de Spectrum) en `tmp/`; **no hay programas de terceros copiados en el repositorio**, solo URL, revisiones y parches (`herramientas/*/parches/`); la única excepción son los ficheros binarios de `herramientas/ql/recursos/` (ROM `Hermes2_20_rom` del IPC), que `instalar.sh` copia junto a las ROM de sQLux.
- El proyecto solo tiene acceso a esta carpeta y, en lectura, a `../QL_GamesAPI/` (ql3d, qlsound, qltext): úsala antes de escribir lo mismo. Perfilado: rama `profile` de `~/src/sQLux` (reproducida en los parches).
- Reglas de seguridad para todos: **no usar git** salvo petición expresa (ni stash/checkout); **no `rm` con comodines ni variables tras `cd`**; las pruebas escriben en directorios nuevos de `tmp/` o `build/test/`, nunca en datos que edita el usuario; no distribuir assets ni código del juego original.

## Estructura
- `doc/contratos.md`: formatos e interfaces compartidas. **Solo el orquestador lo modifica.**
- `tareas/`: una ficha por tarea (Txxx-nombre.md), con criterios de aceptación.
- `src/`: código. `assets/`: datos y conversores. `tests/`: pruebas. `campanas/<nombre>/`: misiones y textos en texto plano (mapas en ASCII art); `tools/campana.py` los convierte a los ficheros binarios del juego (`make campana`, `doc/campanas.md`).
- `ref/`: originales del juego (no se modifican ni se distribuyen). `analisis/<juego>/`: informes, desensamblado y assets extraídos (salida de `zx-analizador`).
- `doc/z80/`, `doc/asm/`: documentación de las traducciones Z80→68000 y C→68000. `doc/tecnico/`: documentación técnica (`documentador`). `assets/`: proyecto de gráficos (`Original/`, `QL-PNG/`, `QL-Manual/`, `GIMP/`, `QL/`, `build/`, `assets.json`, `Makefile` generado por `ql-graficos`).
- `herramientas/zx/`, `herramientas/ql/`: kits de instalación (URL, parches, plantillas, referencia). `tmp/`: descargas, compilaciones y temporales (borrable). `build/`: resultados (`build/test/` pruebas, `build/final/` producción).

## Agentes
| Agente | Para qué | Entrada | Salida |
|---|---|---|---|
| `zx-analizador` | Analiza un juego de ZX Spectrum (TZX/TAP/DSK/Z80/SNA): desensamblado comentado, rutinas, mecánicas, solución, assets (PNG, JSON, PSG/PT3) | fichero original en `ref/`, nombre corto | `analisis/<juego>/` (empieza por `00_RESUMEN.md`) |
| `ql-programador` | C89 y asm 68000 para QL (c68, memoria, consola, BASIC, hardware, Minerva F3, GamesAPI); implementa y porta | ficha + `analisis/` + contratos | `src/`, `tests/`, informe |
| `z80-a-68k` | Traduce rutinas Z80 concretas a 68000 (fiel, con oráculo en el simulador Z80) | rutinas de `analisis/.../02_codigo`, contrato de la rutina | `src/asm/`, `doc/z80/`, tests |
| `c-a-68k` | Convierte a mano rutinas críticas de C a 68000, con el C como referencia y medida de la ganancia | rutina C + perfil | `src/asm/`, `doc/asm/`, tests |
| `ql-graficos` | PNG → Mode 4 / Mode 8 con aspecto correcto, tramados, QL-PNG, QL-Manual, binarios QLA1, `.xcf/.ora` de GIMP con capas, escalado isométrico y Makefile que empaqueta los binarios para los demás agentes | `analisis/<juego>/assets/graficos/` u otros PNG, ficha | `assets/` (`build/*.bin` + `.h`, `Makefile`, `assets.mk`) |
| `verificador` | Verifica cualquier entrega (C, asm, gráficos, análisis) contra ficha y contrato; ejecuta tests y emulador; amplía casos; no arregla | ficha + rutas entregadas | informe APROBADO / FALLA |
| `documentador` | Documenta lo ya hecho y medido (`doc/tecnico/`, CHANGELOG) sin inventar datos | ficha + informes de los agentes | `doc/tecnico/` |

Todos los agentes son **genéricos** (sirven para cualquier proyecto QL que reciba esta carpeta). Los agentes originales del simulador de vuelo QFS están archivados en `doc/qfs-agentes-originales/` (ya no se cargan); `tareas/T001-horizonte.md` y `doc/contratos.md` son de ese proyecto: sustitúyelos por los del proyecto nuevo.

## Cómo orquestar (sesión principal)
1. Lee la ficha de tarea y `doc/contratos.md`. Si es la primera vez en el proyecto: `herramientas/ql/instalar.sh` (y `herramientas/zx/instalar.sh` si hay análisis) — lo hacen los agentes, pero comprueba que `tmp/ql/` existe antes de lanzar varios en paralelo (no dos instalaciones a la vez).
2. Si la tarea necesita una interfaz nueva, escríbela primero en `contratos.md` (los agentes proponen, tú decides).
3. **Elige el flujo según la tarea:**
   - **Portar un juego de Spectrum:** `zx-analizador` (todo el juego; revisa su `00_RESUMEN.md` y las incertidumbres) → define los módulos y los contratos con el informe de `08_port_notas.md` (qué es HAL, qué es lógica) → `ql-graficos` (PNG de `analisis/<juego>/assets/graficos/` → QL, paquetes y `assets.mk`; en paralelo con el C si no usan el mismo emulador) → por módulo: `ql-programador` (C verificado contra el oráculo Z80 de `analisis/`, usando los `.h` y `.bin` de `assets/build/`) → `verificador` → perfilado → si hay rutinas calientes medidas: `c-a-68k` (o `z80-a-68k` para las que convenga traducir directamente del Z80) → `verificador` → `documentador`.
   - **Código nuevo para QL (no es port):** `ql-programador` → `verificador` → (si el perfil lo justifica) `c-a-68k` → `verificador` → `documentador`.
   - **Optimizar:** perfilar primero (sQLux `SPEED = 1.0`, `SQLUX_PROF`, o contador de 50 Hz); `c-a-68k` solo con una rutina concreta y la medida de partida.
   - **Gráficos:** los que salen de un juego original los extrae `zx-analizador` (PNG); `ql-graficos` los convierte (aspecto, 4 y 8 colores, tramados, GIMP, paquetes y Makefile). Tras un retoque en GIMP: `make -C assets manual paquetes`. Los isométricos pasan antes por `qlgfx iso` (plan de escala). Tablas y datos que no son imagen: `ql-programador` (genera `.c/.h` desde un script) o `zx-analizador` (JSON/PSG).
4. Delega en este orden: implementación, verificación (`verificador`), documentación (`documentador`). Regla del asm: **primero correcto en C, medido, luego asm** (`c-a-68k`); un `.s` sin versión C y test de equivalencia no se acepta. La traducción directa de Z80 (`z80-a-68k`) exige oráculo Z80 y mutación; sin ellos queda como `transcripción`, no `verificada`.
5. Si `verificador` falla, devuelve el informe completo al agente que implementó. Máximo 3 vueltas; luego para y pregunta al usuario.
6. Los agentes no comparten estado: pásales siempre la ruta de la ficha y de los ficheros relevantes (`analisis/<juego>/00_RESUMEN.md` y los informes que toquen, `doc/contratos.md`, rutas de `src/` ya hechos). Lanza en paralelo solo tareas que no escriban los mismos ficheros ni usen a la vez el emulador (una instancia de sQLux cada vez; tareas pesadas de una en una).
7. Cada agente informa qué se ejecutó de verdad (PC / sQLux / solo compila / sin probar en QL real). Transmítelo en el resumen de la ficha; no lo infles. Lo que sQLux no emula (QIMI, Pointer Environment, QL real) queda anotado como «sin probar».
8. Los hallazgos de los agentes (trampas de c68, comportamientos del original, parches de sQLux) se reparten: trampas de herramientas → su agente (`.claude/agents/`); comportamientos del original → `analisis/<juego>/07_hallazgos.md`; parches → `herramientas/*/parches/` y propuesta al usuario (la rama `profile` de sQLux).
9. Al terminar, marca la ficha como HECHA, con un resumen de 3 líneas y los ciclos medidos si los hay.

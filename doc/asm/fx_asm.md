# Fuego del logotipo del titulo (app_fx.c + fx_asm.asm)

Fuente: `src/asm/fx_asm.asm` (as68, escrito a mano) y la referencia en C `src/app/app_fx.c` (`fx_scan_c`, `fx_pass_c`; se conserva y se compila siempre).
Activo en QL con `-DFX_ASM` (por defecto en `Makefile.app`; `make app FXASM=0` usa solo el C). En PC solo existe el C.
Integracion (estado, ruido, cursor, pantalla de carga): `src/app/app_main.c` (`fx_init`, `fx_start`, `fx_pass`, `pantalla_titulo`).

## Que se cambio y por que
| Antes | Ahora |
|---|---|
| `ui_load_screen(CARGA)` dentro de `pantalla_titulo`, tras cargar fuente, tiles, sonido y `ui.bin` | `main()` la dibuja justo despues de `hal_init()` + `ui_prefix()`; el logotipo se ve mientras se carga todo lo demas |
| escaneo pixel a pixel: 63 x 256 llamadas a `fb_color()` en C | `fx_scan`: 42 x 32 longs, 8 puntos por long, sin bucle por punto (ver abajo) |
| 4096 llamadas a `fx_rnd()` (LCG de 32 bits, multiplicacion de libreria) para llenar `fx_noise` | el ruido se lee de la ROM del QL (`$1000`+), como el original lee la ROM del Spectrum; PC: tabla fija |
| estado en `fx_scr` (1 bit por punto, 2 KB) + `fx_ix` (2 KB) + `fx_draw` (expande 63x32 bytes a pantalla en cada pasada) | el estado vive en la pantalla (formato Mode 8); `fx_draw` desaparece; solo queda la copia del logotipo `fx_ix_l` (5376 B) |
| `fx_pass` en C (bytes) | `fx_pass_a` en ensamblador, por longs |

`fx_draw` solo se usaba en `pantalla_titulo` (una vez por cuadro y 20-30 veces en la disolucion): convertia el estado de 1 bit a los 4 bytes de pantalla de cada byte.
Como cada operacion de la pasada es bit a bit e independiente por punto, se puede hacer directamente sobre el formato de pantalla: un long de pantalla = 8 puntos = un byte del original.

## Formato
Un punto rojo de Mode 8 = bit impar (7, 5, 3, 1) del byte impar de cada palabra (d1); los bytes pares (d0, verde/flash) quedan a 0. Un long = `[0][puntos 0..3][0][puntos 4..7]`.
El encadenado `a` del original (un byte, por columnas de 8 puntos) son dos "carriles" independientes: byte 1 y byte 3 del long. Al empezar la fila k, `a` = numero de fila:
`[0][tab[k>>4]][0][tab[k&15]]` (`tab` expande un nibble a bits impares).

## Contrato
- `void fx_scan_a(const u8 *fb, u8 *ix)`: lee 42 filas de pantalla (`fb`, par) y escribe `FX_IXLEN` = 5376 bytes (`ix`, par). Punto blanco (verde & rojo & azul) -> punto rojo:
  `ix = ((L >> 8) & 0x00AA00AA) & L & ((L & 0x00550055) << 1)`. Equivale a `fb_color(...) == 7` del primer port.
- `void fx_pass_a(u8 *fb, const u8 *ix, const u8 *nz, long use_ix)`: para k = 1..62, fila k-1 := `((a ^ n0) | n1) & fila k [| ix]`; `n0`/`n1` = longs consecutivos de `nz`
  (`FX_NZLEN` = 7940 bytes; el n1 de un long es el n0 del siguiente: se lee cada long una vez). `ix` = filas 10..51 (solo se usa con `use_ix`). `fb`, `ix`, `nz`: direcciones PARES.
  La fila 0 no se calcula: el original la escribe en k = 0 y la pasada de la fila 1 la sobrescribe sin haberla leido (no cambia el resultado).
- Registros: conserva d2-d7/a2-a3. No usa multiplicaciones ni instrucciones 68020. No es para interrupciones.
- Cursor: `fx_pass` (C de app_main) llama antes a `cur_hide()`; el cursor se vuelve a dibujar en `ui_end`.

## Ruido desde la ROM
`$1000..$3FFF` de la ROM (JS/Minerva: codigo 68000, densidad de bits ~0,39; la de ruido ideal seria 0,5, el original tampoco es aleatorio). Cada pasada elige un desplazamiento
multiplo de 4 en 0..4092 (`fx_rnd16`, una llamada por pasada): ventana maxima 4092 + 7940 < 12 KB. Accesos de long en direcciones pares; la ROM no tiene contencion.

## Verificacion
1. **Oraculo (PC)**: el algoritmo del primer port (`fx_pass` + `fx_draw`, copiados) frente a `fx_pass_c` alimentados con el mismo ruido expandido, estado inicial y logotipo aleatorios: 20 tandas x 40 pasadas
   (30 con logotipo y 10 sin), pantalla identica en cada pasada. Encontro un fallo en la primera version (la `a` inicial de la fila k es k, no k+1). Script de la comprobacion: fuera del repositorio (scratchpad); se puede rehacer con `app_fx.c` y el `app_main.c` anterior.
2. **Equivalencia C <-> ensamblador** (`tests/test_fx.c`, `tests/fx_sqlux.sh`): casos aleatorios con semilla fija, densidades de bits distintas, bytes pares a 0 y a basura, guardas de 8 longs antes y despues
   de la pantalla; se compara todo el buffer. CRC de la referencia (`crc_ref`) igual en gcc (PC) y c68 (QL).
3. Mutacion: `move.l d0,-132(a0)` -> `-136(a0)` en `fx_pass_a`: el test falla (4 de 4 casos, primer fallo en el long 7 de la fila de guarda).

## Riesgos
- Alineacion: todos los accesos son de long; `fb` ($20000), `nz` (ROM + multiplo de 4) y `fx_ix_l` (u32) son pares. Un `ix`/`nz` impar daria Address Error en un QL real (sQLux no lo detecta).
- Si `fb` no es la pantalla (doble buffer) el codigo funciona igual (solo usa el puntero), pero el estado debe estar en el mismo buffer en todas las pasadas.
- El ruido depende de la ROM instalada: otra ROM = otro dibujo del fuego (misma estadistica). En un QL con la ROM remapeada (Gold Card) `$1000` sigue siendo ROM.
- Las 3 puntos blancos sueltos que el logotipo de carga tiene en las filas 42..62 ya no entran en el estado inicial (el original los tomaba); desaparecian en la primera pasada.
- Con la pantalla de carga en `main()`: si algo dibuja sobre la pantalla antes de `pantalla_titulo` (hoy nada), el logotipo escaneado seria otro.

## Resultados (sQLux, Minerva 1.98 + TK2, Hermes2_20_rom, SPEED = 1.0; ticks de 50 Hz de `tests/test_fx.c`)
Equivalencia C <-> asm: 0 fallos en 30 escaneos + 60 pasadas (TDIV=20) y 2 + 4 (TDIV=300), con `SPEED=20`. `crc_ref` de la referencia identico en gcc y en c68 (TDIV=20: `001BF571`; TDIV=300: `67728DE6`;
los buffers se escriben en big-endian en el test para que PC y QL vean los mismos bytes). **No se ejecuto el conjunto completo (600 + 1200 casos; la C compilada con c68 tarda ~0,5 s por pasada)**: cobertura real = 92 casos.
Oraculo contra el algoritmo original del primer port: identico en 20 x 40 pasadas (PC).

| Rutina | Referencia C (c68) | Ensamblador | Ganancia |
|---|---|---|---|
| `fx_pass` en pantalla ($20000, contendida) | 532 ms | **54 ms** | 9,9x |
| `fx_pass` en RAM | 528 ms | 41 ms | 12,9x |
| `fx_scan` leyendo la pantalla | 196 ms | **36 ms** | 5,4x |

Una pasada de la animacion = 54 ms (~18 cuadros/s; antes `fx_pass` + `fx_draw` en C; sin medir en esta sesion, ver abajo). La disolucion de 20 pasadas = ~1,1 s.
**No medido**: el tiempo del primer port (`fx_pass` + `fx_draw` + escaneo con `fb_color` + 4096 `fx_rnd`). El banco para medirlo (fuera del repositorio) no termino en sQLux (cuelgue sin diagnosticar), asi que
la comparacion "antes/despues" de la pantalla de titulo completa esta sin cifras; las de arriba son C de referencia nueva frente a ensamblador. El tiempo total desde que se ve el logotipo hasta el titulo
tampoco se ha medido de extremo a extremo. Pendiente: la prueba visual en sQLux de `pantalla_titulo` (cursor sobre el fuego, ruido de la ROM de Minerva); solo se ha comprobado en PC y que enlaza para QL.

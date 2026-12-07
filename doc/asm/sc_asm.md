# T012 - Ensamblador 68000 de las rutinas calientes (sc_asm)

Fuente: `tools/gen_asm.py` genera `src/asm/sc_asm.asm` (as68). No editar el `.asm`; regenerar con `make asm`.
Se activa con `-DSC_ASM` (`make app ASM=1`, `PERF_CFLAGS=-DSC_ASM`, `tests/bench_hal.sh` con `HALASM=1`). Sin `SC_ASM` el codigo C es el original.
Con `SC_ASM` el C original se conserva renombrado (`#define f f_c`): `sc_alcance_c`, `sc_vision_r_c`, `hal_rect_c`, `hal_blit_c`, `hal_glyph_h_c`;
los nombres publicos son envoltorios que comprueban el caso rapido y llaman al ensamblador (si no, a `*_c`).

## Rutinas y contrato (convencion c68: args por pila de 4 bytes, resultado en d0, se conservan d2-d7/a2-a6; sin libc ni mul/div)
| Rutina asm | Sustituye | Contrato |
|---|---|---|
| `sc_alcance_a(dist,occ,cel,ram,q,edge,x0,y0,rango,rampa,n_ant)` | `sc_alcance` | BFS 8 direcciones. `q` = cola u16 de indices; `edge[i]` = mascara de direcciones validas (bordes; se calcula una vez en el envoltorio); `n_ant` = celdas de la llamada anterior (-1 = rellenar 1600). `rango` se acota a 0..255. Devuelve celdas alcanzadas. Usa `d8(An,Dn.w)`: sin multiplicar ni calcular indices vecinos. |
| `sc_vision_a(vis,lista,occ,cel,ox,oy,rmax,n_ant)` | `sc_vision_r` | 160 rayos Bresenham cortados a `rmax`; mismo formato de lista que el C (se pueden mezclar). |
| `hal_blit16_a(d,img,istride,mask,mstride,h)` | `hal_blit` (w=16) | Solo si x multiplo de 4, sin recorte, y `d`,`img`,`mask`,strides PARES; si no, cae en `hal_blit_c`. Tile: `movem.l`; sprite: `d ^= (d ^ s) & m` en longs con tabla `_hal_mlut` (byte de mascara -> 2 palabras). |
| `hal_glyph_a(d,g,h,xo,fgw,bgw)` | `hal_glyph_h` | Sin recorte, `d` par. Tablas `_hal_glm` (mascaras por desplazamiento y byte del glifo). Fondo: sin leer pantalla (xo=0) o leyendo solo las palabras de borde. |
| `hal_rect_a(d,nw,h,pat)` | `hal_rect` | Relleno por longs. `d` par, nw>=1, h>=1. |

Riesgos: accesos de palabra/long solo a direcciones pares (comprobado en los envoltorios, con caida al C); `dbra` con contadores < 65536 (filas <= 256, celdas <= 1600); el
envoltorio de `sc_alcance` reserva 3200+1600 bytes; `edge` y `alc_q` son estaticos. Sin instrucciones 68020. No se usan en interrupciones.

## Tests
`tests/test_asm.c` (+ `tests/asm_sqlux.sh`, `make asm-test`, `make asm-pc`): casos aleatorios con semilla fija, las 12 misiones reales y mapas aleatorios, ocupantes/rampas aleatorios,
rangos limite (0, 1, 255, 256, 1000, negativos), origenes en bordes/esquinas; HAL: x/y/w/h dentro y fuera de pantalla, x no multiplo de 4, punteros e strides impares,
fb impar, mascara nula, glifos con filas 0 y 0xFF, h = 0. Compara dist/vis completos y retornos, filas alrededor del dibujo y cada 64 casos los 32 KB + guardas.

## Resultados (sQLux, Minerva 1.98 + TK2, Hermes2_20_rom; ciclos de SQLUX_PROF; ms = ciclos/7500)
Test de equivalencia completo (`make asm-test`, 25 min): alcance 2980, vision 4755, rect 1500, blit 3000, glyph 3000 casos, 0 fallos; CRC de la referencia C
identico en gcc (PC) y c68 (QL): `BECBDE1E`. Mutaciones (8, todas detectadas con TDIV=30): alcance nd+2 y diagonal SE, vision err inicial y umbral opaco, blit mascara OR,
rect stride, glyph fondo xo=0 y glyph transparente. Las partidas del bot dan el mismo hash con y sin SC_ASM (BF91D7B7, 051422E9, 9C3D91FA).

HAL (`tests/bench_hal.sh`, `HALASM=1`; pantalla $20000 / RAM): rect 58260/34612 -> 16920/7212; tile 22882/14383 -> 16450/12042; sprite 65096/57600 -> 26374/19151;
glifo fondo 29235/25166 -> 14422/12775; glifo transp. x%4=0 27581/16786 -> 8842/12720; transp. x%4=2 30439/21463 -> 13244/13783.
Logica (`tests/perf_run.sh`, `PERF_CFLAGS=-DSC_ASM PERF_ASM=<ruta>/src/asm/sc_asm.asm`): ver el informe del orquestador / tabla en T012.

Descartado/pendiente: `sc_puede_ver`, `rango_blips` y `sc_marino_vivo` (C, llamadas de funcion) son ahora el 25-45 % de disparar/mover: candidatos a mejora en C (inlining), no a ensamblador.
El resultado en RAM del glifo transparente es peor que en pantalla (12720 vs 8842): no investigado (la pantalla es el caso real).

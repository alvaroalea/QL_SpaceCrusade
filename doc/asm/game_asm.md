# Iconos de accion y nieve del radar (app_gfx.c + game_asm.asm)

Fuente: `src/asm/game_asm.asm` (as68, a mano) y las referencias en C `src/app/app_gfx.c` (`ico_mask_c`, `ico_paint_c`, `snow_c`, `snow_tab_init`; se conservan).
Activas en QL con `-DFX_ASM` (por defecto en `Makefile.app`, junto con el fuego del titulo; `make app FXASM=0` usa solo el C). Integracion: `src/app/app_game.c`.

## Cambios de la pantalla de partida
| Cambio | Donde |
|---|---|
| Modo mover: la puerta cerrada (tiles `0x22..0x26` que `sc_es_puerta` da por puerta) que no se alcanza pasa a la baldosa oscura, como el suelo | `view_draw` |
| Radar: las franjas laterales de la plataforma (`0x22` junto a una zona de aterrizaje; las `0x21` ya salian amarillas) en amarillo, no magenta (el radar usaba la macro `SC_ES_PUERTA` en vez de `sc_es_puerta`) | `mm_terreno` |
| Iconos: se recolorean con `ICO_PAINT` (32 filas x 8 bytes de golpe) a partir de una mascara de fondo calculada una sola vez (`ICO_MASK` en `ico_init`) | `ico_init`, `ico_refresh` |
| Cambio de equipo: efecto de sonido 0 (`HAL_SND_ESTATICA`) + nieve en el radar + redibujado | `radar_nieve`, `equipo_activo` |

## Nieve (original bank0:`$829C`-`$82D5`, rutina `$82D2`)
El original: vacia el radar (80x80) y repite 6 veces `HALT` (un cuadro) + `sfx(0)` + `$82D2`. `$82D2` recorre las 80 lineas; la linea `n` recibe 10 bytes de la ROM
(pagina aleatoria con el registro `R`, `LDIR`) solo si `((79 - n) & 15) < C`. `C` empieza en 0 y en cada vuelta hace `C = C + 1; C = C + C/2`: usa 0, 1, 3, 6, 10, 16 (la ultima vuelta, todo nieve).
Despues vuelve a vaciar el radar y se redibuja. El port lo repite igual: 10 bytes de ROM por linea (`fx_noise`, el mismo ruido del fuego) expandidos a 40 bytes de pantalla (80 puntos blanco/negro; `snow_tab`:
byte de ruido -> 2 palabras), y al acabar `mm_last_ok = 0` fuerza el repintado entero del radar. La nieve es siempre blanca sobre negro (el original usa el atributo del radar).

## Contrato
- `ico_mask_a(const u8 *src, u8 *eq, long bgold)`: `src` = tira de iconos (paso 64, par; el icono i empieza en `src + 8*i`), `eq` = 256 bytes (par). Por cada 8 puntos, `eq = [0][b1][0][b3]` con los bits 7,5,3,1 de `b1`/`b3` a 1 si el punto
  tiene el color `bgold` (verde, rojo y azul iguales; el flash se ignora): `eq = ((L>>8)&M ^ Xg) & (L&M ^ Xr) & (((L&0x00550055)<<1) ^ Xb)`, `M = 0x00AA00AA`, `Xk` = M si el bit k de `bgold` es 0.
- `ico_paint_a(u8 *dst, const u8 *eq, long bgnew, long inknew)`: `dst` par, paso 128, 32 filas x 8 bytes; `eq = 1` -> `bgnew`, `eq = 0` -> `inknew`; el flash sale a 0 (como el `ui_px` anterior). Los bits de `eq` fuera de las posiciones validas se ignoran.
  `out = P ^ (eq&Dr) ^ ((eq&Dg)<<8) ^ ((eq&Db)>>1)`.
- `snow_a(u8 *dst, const u8 *nz, long c, const u8 *tab)`: `dst` y `tab` pares; el ruido de la linea n es siempre `nz[10n..10n+9]`, se use o no. `nz`: 800 bytes.
- Registros: conservan d2-d7/a2-a6. Sin multiplicaciones ni 68020. No para interrupciones.

## Verificacion (sQLux, Minerva 1.98 + TK2, `tests/game_asm_sqlux.sh`, `tests/test_game_asm.c`)
- Equivalencia C <-> asm: **128 mascaras + 128 pinturas (todas las 64 parejas de colores, con y sin basura en `eq`) + 100 cuadros de nieve (`c` = 0..18): 0 fallos**, guardas de 8 longs a cada lado.
  CRC de la referencia identico en gcc y c68 (TDIV=16: `7D7A91CE`, TDIV=4: `25593B39`). **No se ejecuto el conjunto completo (512 + 512 + 400)** por tiempo (la C compilada es lenta).
- Mutaciones, todas detectadas: salto de fila de `ico_paint_a` 120 -> 124, comparacion de la nieve `bge` -> `bgt`, desplazamiento del azul `lsr #1` -> `#2`.
- Comprobacion visual en PC (no en QL): capturas del tablero en modo mover con puertas oscuras, radar con las barreras amarillas y los cuadros de nieve (c=3 y c=16).

## Tiempos (SPEED = 1.0, pantalla $20000)
| | Referencia C (c68) | Ensamblador |
|---|---|---|
| mascara de 8 iconos (una vez al empezar) | 726 ms | 21 ms |
| pintar 8 iconos (peor caso: cambian todos) | 553 ms | 21 ms (2,6 ms por icono) |
| un cuadro de nieve con todas las lineas (c = 16) | 160 ms | 16 ms |

**No medido**: el tiempo del `ico_refresh` anterior (512 `ui_px` por icono); la referencia C nueva (`ico_paint_c`) no es el codigo viejo. Sin probar en pantalla de QL: el aspecto de la nieve y el sonido (efecto 0 con QSound).

## Riesgos
- Alineacion: `dst`, `eq`, `src` y `tab` deben ser pares (`ico_save_l`, `ico_eq_l`, `snow_tab_l` son `u32`; `ICO_X = 8` + 8 por icono, `MM_X = 168`: pares).
- `ico_bg` (color de fondo de cada icono) sigue calculandose con un histograma en C pixel a pixel al empezar cada mision (4096 puntos): no se ha optimizado.
- La nieve usa la ROM del QL como ruido (igual que el fuego); con otra ROM cambia el dibujo, no la estadistica.

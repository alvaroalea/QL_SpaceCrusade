# Dibujo de la vista isometrica (app_iso.c + app_isoa.c + iso_asm.asm)

Fuente: `src/asm/iso_asm.asm` (as68, a mano). Referencias en C (se conservan): `src/app/app_isoa.c` (`iso_*_c`). Activas en QL con `-DFX_ASM` (por defecto en `Makefile.app`; `make app FXASM=0` usa solo el C).
Se usa **sin** `ASM=1` (no depende de `sc_asm.asm`).

## Que cambia en `iso_draw`
| Antes | Ahora |
|---|---|
| cada sprite en trozos de 16 puntos por `hal_blit`; el trozo de 8 puntos de los sprites de 24 puntos iba por el camino general en C (y sin `ASM=1` todo iba en C) | una llamada a `iso_blit_a` por imagen (cualquier ancho multiplo de 8, con o sin mascara) |
| `hal_rect` de toda la vista + 60 trozos de suelo en cada dibujo | el suelo (una loseta `iso_fondo` 0..7 por celda: 6 pasillos, 1/3/4 plataformas de rojos/amarillos/cian) se compone una vez por centro y mapa y se guarda (`iso_fl`, 13,6 KB); mientras no cambie, cada dibujo lo copia con `iso_floor_a` (`movem.l`) |
| comparacion con la copia (`iso_mir`) y copia a pantalla en C (longs con c68) | `iso_diff_a` (primera y ultima diferencia) + `iso_cpy2_a` (a pantalla y a la copia a la vez) |
| desplazamiento al mover el centro con `memmove` | `iso_rowmov_a` |

## Contrato (convencion c68: args por la pila de 4 bytes, resultado en d0, se conservan d2-d7/a2-a6; solo 68000)
- `iso_blit_a(d, img, istride, mask, mstride, h, w8, lut)`: `d` (paso 128), `img`, `istride` pares; `w8` grupos de 8 puntos (= 1 long); `mask` = 0 copia; con mascara `d ^= (d ^ s) & lut[byte]`.
  `lut` = `iso_mlut_init` (byte de mascara -> 2 palabras con la mascara de cada nibble). El llamador (`iso_blit` en `app_iso.c`) comprueba paridad y limites y si no cuadra usa `hal_blit`.
- `iso_floor_a(dst, src, rows)`: `rows` filas de 72 bytes de `src` (contiguas) a `dst` (paso 128). Pares.
- `iso_diff_a(a, b, k0, k1)`: longs `k0..k1-1`; -1 = iguales; si no `(primera*4) | ((ultima+1)*4) << 16`.
- `iso_cpy2_a(src, d1, d2, n)`: `n` multiplo de 4 (>= 4). `iso_rowmov_a(d, o, n)`: memmove, `n` multiplo de 4.

## Verificacion
`tests/test_iso_asm.c` + `tests/iso_asm_sqlux.sh` (equivalencia C <-> asm con casos aleatorios y guardas). **Escrito y compilado para QL, pero NO ejecutado en sQLux todavia**; la referencia C si se ejecuto en PC (OK).
Sin medir en ciclos. Tampoco probado el aspecto en QL: el dibujo debe ser identico al anterior (el suelo es el mismo mosaico; solo desaparece el borrado previo).

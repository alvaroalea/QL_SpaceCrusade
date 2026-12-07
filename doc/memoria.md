# Memoria del juego en el QL (6 dic 2026)

**Comprobado por el usuario (6 dic 2026): en un QL con 640 KB de RAM el juego ya cabe entero, con la vista iso a pleno rendimiento.** Las cifras de abajo siguen siendo una estimacion estatica, no una medida del heap libre.

Estimacion **estatica** (mapa del enlazador `qld -M`, tamanos de `build/final/`, `malloc` del codigo). No esta medida en sQLux ni en un QL real: no incluye lo que se queda QDOS/Minerva/TK2/Pointer Environment ni la fragmentacion del heap. Unidades: bytes, y KiB (1024) entre parentesis.

## 1. Resumen en partida (vista isometrica activa)

| Zona | Que es | Bytes | KiB |
|---|---|---:|---:|
| Codigo + datos iniciales | ejecutable `spacecrusade` (C68, 32 modulos + libc) | 151 370 | 147,8 |
| Dataspace | datos estaticos, bss y pila (`_stack = 12000`); `qcc` lo declara | 137 478 | 134,3 |
| Heap residente | `iso.bin` 99 552 · `unidades2d` 30 404 · `tiles` 11 668 · `ui.bin` 35 829 · `comp.bin` 1 785 · `sonido` 2 929 | 182 167 | 177,9 |
| Heap de la vista iso | `iso_buf` 32 768 · `iso_mir` 13 612 · `iso_fl` 13 612 (opcional) | 59 992 | 58,6 |
| **Total estable** | | **531 007** | **518,6** |
| Temporales | `marco_dibuja` 32 768 (se libera tras pintar) · lectura de campana 12 288 (solo al cargar) · `musica_bin` 51 922 (solo en el titulo) | hasta +32 768 | pico ≈ 550 KiB |

Antes de los cambios de hoy el total estable era 600 179 B (586 KiB): **−69 172 B (−67,5 KiB)**.

## 2. Que ha cambiado y cuanto ahorra

| Cambio | Ahorro |
|---|---:|
| `iso.bin` sin las 96 imagenes de comandante (hoja `iso_marinos` 12x8; la tabla `iso_im` del dataspace tambien baja unos 3 KB) | 54 004 en heap + 3 166 en dataspace |
| Buffer de lectura de campana (`fb`, 12 288) pasa de estatico a temporal | 12 288 en dataspace |
| `fuente_bin` ya convertida (`tools/gen_fuente.py`, 2 820 B): no hay buffer de 14 KB en el arranque | 14 132 de pico en el arranque (el dataspace casi no cambia) |
| Los tres buffers de la vista iso se piden de forma ordenada y "todo o nada" (primero `iso_buf`, luego `iso_mir`, `iso_fl` al final) | evita dejar reservados 32 KB sin usar |

## 3. Dataspace (137 478 B)

Los tamanos por modulo son aproximados (el mapa solo da los simbolos exportados).

| Modulo | Contenido principal | bss aprox. |
|---|---|---:|
| `sc_campana.c` | `cel` 19 200 · `ent` 11 160 · `mtxt` 13 200 · `cpool` 14 336 · cabeceras (la lectura `fb` ya no es estatica) | ≈ 60 000 |
| `sc_juego.c`, `sc_ia.c`, `sc_grupos.c` | mapas de ocupacion, vision y distancias, colas, entidades | ≈ 26 000 |
| `app_game.c` | iconos (`ico_eq_l`, `ico_save_l`), `mm_lastL`, `reach`... | ≈ 18 000 |
| `app_iso.c` | `iso_im[]` (166 entradas), `sv`, `sfl`, `iso_fkey` | ≈ 12 000 |
| `app_main.c` | `fx_ix_l`, `cam_lst`, `gsave` | ≈ 9 000 |
| `app_comp.c` | `shp`, `ui_p`, `ui_l` | ≈ 6 000 |
| `hal_draw.c`, `psg_irq`, stdio | `font1` 2 816 · 2 048 · 2 048 | ≈ 7 000 |
| Pila de C68 | `long _stack = 12000` | 12 000 |

## 4. Heap: quien reserva y cuando

| Bloque | Tamano | Cuando | Se libera |
|---|---:|---|---|
| `tiles` y `unidades2d` | 11 668 + 30 404 | `ui_init` | no: las imagenes apuntan dentro del bloque |
| `ui.bin` | 35 829 | `comp_load` (menus) | **no** (en juego se usan la fuente pequena y los bloques graficos y grandes) |
| `comp.bin` | 1 785 | `comp_load` | no |
| `iso.bin` | 99 552 | `iso_load`, tras la pantalla de carga y los menus | no (`iso_unload` no hace nada) |
| `sonido_bin` | 2 929 | `hal_snd_init` | no |
| `musica_bin` | 51 922 | pantalla de titulo | al salir del titulo |
| `iso_buf` / `iso_mir` | 32 768 / 13 612 | primer `iso_draw` | no; todo o nada: si falta sitio para `iso_mir` se libera `iso_buf` y se pinta directo |
| `iso_fl` | 13 612 | solo si ya existen `iso_buf` e `iso_mir` | no; opcional (sin el, el suelo se recompone en cada dibujo) |
| `marco_dibuja` | 32 768 | al pintar el marco del tablero | al terminar |
| Lectura de campana (`fb`) | 12 288 | `sc_game_cargar` / `sc_campana_cargar` | al terminar; si no hay sitio, error -5 |

## 5. Aviso de falta de memoria en la vista iso

Si `iso_draw` no consigue sus buffers, pinta directo en pantalla (se ve regenerarse todo) y escribe en el panel de mensajes de arriba:
- `MEM BUF 32K`: no hay un bloque libre de 32 KB para `iso_buf`.
- `MEM MIR 14K`: falta sitio para `iso_mir` (13,6 KB).
Se reintenta en cada dibujo. `iso_memfail()` (app_iso.h) devuelve 0, 1 o 2.

## 6. Donde queda margen

1. `iso.bin` (99,5 KB) sigue siendo lo mayor: se podria cargar solo lo de la mision en curso.
2. `iso_buf` (32 KB) guarda una pantalla entera para pintar un recuadro de 144x189 (13,6 KB): reducirlo exige adaptar la HAL.
3. `sc_campana.c` reserva en estatico las 12 misiones (60 KB aprox.) aunque la campana tenga menos.
4. `unidades2d` y `tiles` (42 KB) se quedan residentes; solo compensaria copiar las imagenes usadas si muchas quedan sin uso (no medido).

## 7. Como medirlo de verdad

`SQLUX_PROF` o un contador del heap libre (MT.INF / `mt.free`) antes y despues de cada `*_load`; comparar con esta tabla. Hasta entonces las cifras de la seccion 1 son una estimacion.

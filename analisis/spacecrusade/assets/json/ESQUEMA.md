# Esquema de los JSON (generados por `herramientas/sc_extract.py`)

* `tiles.json`: `{descripcion, tiles:[{id, bank:4, ptr:"hex", bytes:36, png, w:16, h:16, attrs:[TL,TR,BL,BR]}]}`. `id` = valor de celda del mapa & 0x7F. Origen: `bank4:CD9C` (128 punteros u16 LE) -> bloque de 36 B.
* `sprites.json`: `{descripcion, sprites:[{id, bank:4, addr, bytes:68, png, w:16, h:16, attrs}], sets_tabla_CDF0:[12 punteros hex]}`. Origen: `bank4:D378` + 68*id.
* `textos.json`: `{charset, cadenas_bank3_C000_CDB5:[{addr,texto}], mensajes_barra_estado_C568_19B:[...], informes_fin_mision_bank3_CDB6_comprimido:[13 textos], briefings_bank3_D214_comprimido:[12 textos]}`. `\n` = 0x0D.
* `misiones.json`: resumen de las 12 misiones: `{n, indice, bank0_registro (hex), bytes_registro, cabecera_A745_119B (hex), aliens_por_tipo_segun_numero_de_grupos:{"0_grupos".."3_grupos":[8 enteros]}, entidades_A9A2:[{idx,x,y,raw}]}`.
* `misiones/mision_NN.json`: lo anterior + `layout_2bits_400B_bank0_E1C0` (hex), `layout_celdas_40x40` (1600 enteros: 0x20 suelo, 0x00 vacio, 0x10 pared base), **`mapa_tiles_40x40`** (1600 enteros = RAM 0x9EBD al empezar la mision; `fila*40+col`; bit 7 = flag; bits 0-6 = id de tile).
* `misiones/mision_NN_registro_bank0_XXXX.bin`: registro crudo de la mision (cabecera de 119 B + codigo Z80 de inicializacion + listas de coordenadas), `bank0:XXXX`.
* `bank3_CDB6_informes.bin`, `bank3_D214_briefings.bin`: flujos descomprimidos (tabla de offsets u16 LE + textos terminados en 0).
* No hay `animaciones.json`: el juego no tiene animaciones por tablas (los sprites cambian de orientacion con la tabla `bank4:E12F`; el cursor/mira son sprites 0/1; sin duraciones).

## T010 (iso/ui) - ver 10_ui_iso.md
* Hojas: `{descripcion, png, celda_w, celda_h, separador:1, columnas, filas, ancho, alto, items:[{id,nombre,col,fila,x,y,w,h, ...}]}`; contenido en `x=1+col*(celda_w+1)`, `y=1+fila*(celda_h+1)`.
* `iso/*.json`: items con `bank:1, addr, w_bytes, h_filas, flags, comprimido, valores_de_celda | clase,orientacion,espejo | fila,variante,parche | usada_por`.
* `ui/pantallas/<n>.json`: `{nombre, ancho, alto, tipos_de_op, verificacion_vs_original, lineas_de_texto, estado_dinamico, ops:[[op, args...]]}` (ops en 10_ui_iso.md 2.1; posiciones en celdas 8x8 fila,col).

## T014 - ver 11_misiones_cartas.md
* `misiones_reglas.json`: `{descripcion, misiones:[{mision, registro, puntos_minimos, aliens_por_tipo_y_grupos{tipo:[g1,g2,g3]}, puntos_por_muerte_tipo, puntos_por_destruir_tipo9, armadura_tipo9, acorazado{presente,x,y}, zona_objetivo_rect, objeto{presente,x,y,portatil,umbral_dano,puntos_al_destruir,nombre,gancho_destruir_o_soltar,sprite_bank4}, objetivo_principal{formula,detalle}, secundaria{formula,detalle}, secundaria_texto, puertas_listas, puertas_exteriores_vecino_0x20, entidades_iniciales_1_grupo_BA}]}` (generado por `herramientas/sc_t014_json.py`).
* `cartas_eventos.json`: eventos (13), ordenes y equipo por grupo (flags grupo+0x17..0x2B), reglas de setup (`sc_t014_cartas.py`).
* `unidades2d.json` + `graficos/2d/unidades2d_hoja.json`: sprites 2D (regla de giro bank4:E12F, filas = unidades, columnas = orientaciones 1..8).

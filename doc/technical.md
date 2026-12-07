# technical

# Tripas del programa
## Lógica base (T004)
- `src/logic/sc_rng.c`: xorshift32; `sc_rng_n(n)=((r&0x7F)*n)>>7` equivale al `rand(n)` original (95A3, que usaba el registro R).
- `sc_dados.c`: dado ligero 0..2 (verde) y dado pesado 0..3 (rojo) con el sesgo del original (son tipos de dado, no roles: cualquier combatiente tira ligeros, pesados o ambos; en la tabla del Z80 las columnas `atq/def` son ligeros/pesados); `sc_tirada` suma (máx 8 ligeros / 4 pesados; con los datos reales no pasa de 3 ligeros y 4 pesados); `sc_dano = max(0, suma de una tirada - suma de la contraria)` (melee: ambos bandos tiran y se comparan las sumas).
- `sc_mapa.c`: tablero 40x40 u8 (bit7 = flag, tile = &0x7F), `sc_celda_ptr`, `sc_vista_origen` (ventana 9x9 recortada a 0..31).
- `sc_grupos.c`: `sc_entidad` (16 B), 64 entidades, 3 grupos; `sc_aliens_cuenta` usa `hdr[5+4k+g]`; `sc_aliens_colocar` sigue 0x781A.
- Misiones y textos: ficheros de campaña (`spacecrusade_s_cam`, `spacecrusade_s_sc1..scC`) generados por `tools/campana.py` desde `campanas/clasica_es/*.txt (y `campanas/classic_en`, `spacecrusade_e_*`)` y cargados por `src/data/sc_campana.c` (ver `doc/campanas.md`); ya no hay `mision_NN.c`.
- Formato de datos de texto (`doc/campanas.md`): todos los ficheros (misión SCM1 v2, campaña SCC1 v4, textos del juego SCG1 v3) llevan índice de offsets + datos; el programa lee cada cadena/sección por su offset, así que el orden de los datos no importa. Los textos del juego (`game_<L>_bin`) se guardan enteros en `cpool` y `ui_txt[]`/`sc_txt_*` apuntan dentro. El índice `TX_<CLAVE>` de la interfaz sale de `assets/ui_claves.txt` (genera `src/data/sc_ui_ids.h`), no de la posición de la línea en `assets/game_<L>.ini`: las líneas pueden ir en cualquier orden y `campana.py` falla si falta una clave o sobra otra. El código no hace aritmética de posiciones sobre `TX_`, salvo `TX_ORD_0+k` y `TX_EQ_0+k` (claves contiguas en `ui_claves.txt`); grupos y marinos van por tablas de claves (`app_cartas.c`: `grp_largo`, `grp_corto`, `mar_nombre`).
- Precarga y memoria (menú): tras la pantalla de carga y los menús de idioma/controles se cargan `ui.bin` (35,8 KB, residente toda la partida), `comp.bin` (1,7 KB, residente) e `iso.bin` (99 KB, un solo bloque residente con cada imagen en posición par). Campañas y textos del juego van en memoria estática de tamaño fijo, aparte de esos bloques. Música: se lee de disco solo en la pantalla de título y se libera al salir; efectos de sonido residentes. Quedan lecturas de disco: pantalla de carga (antes del menú) y el tercer botón (otras campañas).

## Formato de gráficos
Paquete QLBD: `QLBD`,u16 n,u16 1, n×(u16 clave,u16 0,u32 offset,u32 len), luego blobs QLA1 (cabecera 32 B, píxeles Mode 8 a 4 px/palabra, stride 128 B, máscara 1 bit/px opcional). Lector `herramientas/ql/plantillas/qla1.c`. blit: x múltiplo de 4. Fuente: hoja 128x128 (glifo c en (c%16)*8,(c/16)*8).

## Reglas (T002, ver analisis/spacecrusade/09_reglas_juego.md)
- Movimiento: flood-fill 8 direcciones, coste 1, rango = PM (6; 4 con armas 4/5/6), transitable `(celda&0x7F)<0x10`.
- Visión: Bresenham hasta el borde (160 celdas); muro/puerta cortan; sin límite de alcance.
- Combate: tirada = suma de todos los dados; a distancia el daño resta armadura; melee ignora armadura (tirada enfrentada). Muerte marino: `daño-armadura >= vida` (armadura 2, vida 1; comandante vida 6). Umbrales: Gretchin ≥1, Ork ≥2, Robagenes ≥4, Marino/Cmdte Caos/Androide ≥3, Acorazado ≥7.
- Turno alien: blips se mueven → melee/disparo → revelados se mueven → melee/disparo → refuerzos (hasta cab[1]). Límite 40 turnos.
- Puntuación grupo: `suma(10 contadores)+supervivientes*cab[0x37]+grupo[+5]+30 si objetivo`; mínimo 80 (M1-6) / 100 (M7-12); rangos por tramos ≥81,≥61,≥51,≥31,≥20,<20.

## HAL (T005)
`src/hal/hal.h`: `hal_init/fin/quit`, dibujo (`hal_fb, clear, rect, blit, tile, sprite, glyph, text, present`), entrada `hal_poll(hal_in*)` (cursor 0..255, botones, `clicked` por flanco, teclas Q/A/O/P/cursores/espacio/Enter/Esc), reloj 50 Hz (`hal_ticks`, `hal_wait_until`), sonido stub. x y anchos múltiplos de 4 px; recorte 256x256. Teclado por KEYROW (fila=7−código/8). `hal_draw.c` es la referencia C común PC/QL. Pruebas: `make hal-pc hal-ql hal-sqlux`; volcado `SQLUX_DUMP` comparado con `cmp`.

## Juego e IA (T006)
- `sc_juego.c`: despliegue en rampa, flood-fill (cola x/y), visión Bresenham, `sc_mover/disparar/melee/abrir_puerta`, `sc_fin_turno` (fase de marinos → `sc_ia`), objetivos, puntuación y rango.
- `sc_ia.c`: aparición, blips → revelado → movimiento al hueco adyacente → melee/disparo, 13 eventos con contador, refuerzos `cab[1]`/turno.
- Tiles `0x40+` en M2/M3/M5 (unidades dibujadas) se ponen a `0x03` al iniciar. Entidades tipo 9 con +8==0 son obstáculos destruibles; con +8==9 objetivo (panel M3, arma M5).
- Índice de celda `(y<<5)+(y<<3)+x` (macro `SC_IDX`).

## Optimización (T008)
Visión: `sc_vision_r` con índices lineales y rayos cortados al radio útil; `sc_puede_ver` consulta regiones transparentes 8-conexas (`sc_regiones_calcular`, rehecha al abrir puertas, ≈350 ms). `sc_alcance` borra por cola. App: minimapa con fondo en caché y filas modificadas, vista solo si cambia `sc_mapa_version`, panel sin sprintf. Coste de dibujo (ciclos, pantalla/RAM): rect 16x21 58k/35k, tile 23k/14k, sprite 65k/58k, glifo 8x11 ≈28k/17-25k (contención de memoria $20000-$3FFFF). Medir con `SQLUX_PROF` (ciclos/7500 = ms).

## Modo isométrico y UI del original (T010)
Botón iso: zona `bank4:DD93` (29,20), handler `bank0:C7AB` (alterna bit 7 de `0x9DD0`). Renderizador `bank1:DFBE`: buffer `0xAE00`, vista 144x144 px en (1,1), proyección 2:1; la vista iso solo se dibuja mientras se mantiene el fuego tras pulsar el minimapa (`bank0:CF79`) y en la animación de disparo. Pantallas de menú = tilemap 32x24 de celdas 8x8 con atributos; marco del tablero = tilemap `bank4:DD5A` (LZ, por columnas) + atributos `bank4:DF96` (LZ). Referencia: `analisis/spacecrusade/10_ui_iso.md`.

## Ensamblador (T012, ver doc/asm/sc_asm.md)
`src/asm/sc_asm.asm` (generado): `sc_alcance_a` (cola de índices + tabla de bordes), `sc_vision_a`, `hal_blit16_a` (longs), `hal_glyph_a`, `hal_rect_a`. Accesos word/long exigen direcciones pares: los envoltorios en C comprueban y caen al C. Ciclos (pantalla): rect 16x21 17k, tile 16k, sprite mask 26k, glifo 8x11 14k. Test: `make asm-test` (~25 min a SPEED=20).

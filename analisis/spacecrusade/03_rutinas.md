# 03 - Inventario de rutinas

Convenciones: direccion de memoria fija sin banco; `bN:ADDR` = banco N paginado en 0xC000. Entradas/salidas en registros Z80. **(C)** = ejecutada en el oraculo y comportamiento comprobado; *(P)* = leida del desensamblado (`02_codigo/`), sin comprobar de forma aislada. "quien la llama" solo para las relevantes. IY = `0x9DBF` en todo el juego (flags/variables); IX = registro de grupo/entidad en las rutinas "por entidad".

## Arranque, interrupcion y utilidades (memoria fija)
| Dir | Nombre | Descripcion |
|---|---|---|
| 6600 | `inicio` | DI, borde 0, `CALL 687F` (init), IM2, titulo, creditos, disolucion, bucle de menu **(C)** |
| 687F | `init_sistema` | descomprime reproductor+tema bank6:E7EB -> 0xC000, limpia 0x9DBF..0xA807, `I=0x90`, IM2, copia 486 B de bank3:DC3C a 0xA7BC (3 grupos) **(C)** |
| 9101 / 9191 | `isr` | vector IM2 (257 bytes `0x91` en 0x9000): guarda registros, IY=0x9DBF, lee teclado `9815`, joystick `9825`, combina `98A8`, incrementa el contador de cuadros `9E6D`, **llama al reproductor** (`bank 6`, `A=0`, `CALL 0xC000`), restaura banco **(C)** |
| 7FD4 | `unpack` | descompresor LZ (`HL`=origen, `DE`=destino) **(C, validado en `sc_unpack.py`)** |
| 9202 | `mul8` | `HL = H * L` (8x8 -> 16), destruye nada **(C)** |
| 922E,9233,9238,923D,9242 | `page0/1/3/4/6` | paginan el banco en 0xC000 (ROM1, `0x5B5C`) **(C)** |
| 9548 | `add_hl_a` | `HL += A` ; 954F `jp (hl)`, 9550 `jp (de)` ; 955B `HL += A*[HL-1]` (stride en el byte anterior) ; 9594 `HL = HL + D*[HL-1] + E` ; 8F34 `HL = [HL]` **(C)** |
| 95A3 / 95C5 | `rnd`, `rand(n)` | PRNG (usa R); `A=n` -> `A in [0,n)` **(C)** |
| 97CA / 97D4 | `dado_ataque`, `dado_defensa` | distribucion verificada (05 §3) **(C)** |
| 95D4 | `tirada_combate` | tira `9DF2` dados ligeros y `9DF1` pesados (animacion, relanzado) -> `9DF4` suma, `9DF5` max **(C)** |
| 9B9E | `celda_ptr` | `E`=x, `D`=y (<40) -> `HL = 0x9EBD + y*40 + x`, CF=1 si valido **(C)**; 9B96 / 9B9B = igual con la posicion de la entidad / del cursor |
| 893E | `scr_attr_addr` | `D,E` celdas -> `HL` direccion de pantalla; 894D = direccion de atributo *(P)* |
| 8372 | `rects` | recorre una lista `[x,y,w,h]` (fin con bit7) y llama a 8392 |
| 8392 | `rect_fill` | rellena rectangulo `DE`=(fila,col), `BC`=(alto,ancho) con el atributo `(IY+0x56)` *(P)* |
| 84BC | `print_str` | imprime la cadena (0 final) en `HL` en `DE`=(fila,col) con la fuente de bank3:D75A y el atributo `(IY+0x56)` *(P)* ; 84D6 imprime numero; 8526 imprime digito; 84A8 / 8745 dibujan cajas/cartas *(P)* |
| 8587 / 8857 / 886F / 873F / 8881 | pantalla | limpiar/borrar zonas de interfaz *(P)* |
| 860E / 862D | `menu_cursor` | bucle de cursor: lee direcciones, mueve `9E47/9E49` con aceleracion (`9E4B`), hace hit-test contra la tabla `9EBB` (registro de 10 B) y llama al handler; `BIT 7,(IY+4)` = fuego **(C)** |
| 7A75/7ADF/7A20 | pantalla de grupos | pinta los 3 capitulos, activa/desactiva grupo *(P)* |
| 6D7F.. | menus de titulo | *(P)* |
| 6B4B | `informe_mision` | pantalla de informe (rango, puntos, textos bank3:CDB6) **(C visualmente)** |
| 6CD2 / 6CDD / 9421 | puntuacion | 9421 = puntos del grupo `IX` (suma de 10 contadores + bonos) *(P)* |
| 6705 | `n_grupos` | `A` = nº de grupos activos (suma de bit7 de `+0D` de los 3 registros) **(C)** |
| 67A1 | `cargar_mision(A)` | `A` = 0..11 (si >=12 -> 0); copia 119 B de la cabecera desde `bank0:E1A8[A]` a 0xA745, guarda `9E04` **(C)** |
| 7626 | `mapa_desde_capa` | prepara 0x9EBD, descomprime `bank0:E1C0` a 0x4000 y expande 2 bits/celda al mapa **(C)** |
| 75xx-7600 | `iniciar_mision` | calcula aliens por tipo (`750F`), llama a la rutina de la mision (`(A7A6)`) y a `78BD/778B` *(C)* |
| 781A / 7860 | `colocar_aliens` / `crear_alien` | colocacion aleatoria y alta de una entidad **(C lectura; P ejecucion)** |
| 778B / 78BD / 78EA | `para_cada_*` | aplican la rutina `HL` a las 40 entidades (+objetivo) / a los 3x5 marinos / a los 5 marinos del grupo `IX` (usan `bank0:C3CD` para seleccionar marino `A`) **(C)** |
| 9490 | `evento_alien` | sortea 1 de 13 eventos (04 §8) **(C)** |
| 8EF5 / 8F1A | `marino_aleatorio` | elige grupo y marino activos al azar; Z=1 si no hay *(P)* |
| 93ED | `mensaje(A)` | muestra el mensaje `A` (bank3:C568, 19 B) en la barra de estado con temporizador `(IY+5)` **(C)** |
| 89E9 | `sfx(E)` | lanza el efecto `E` (0..24) en el reproductor AY (bank 6, `A=4`) **(C)** |
| 8B66.. | tabla de eventos | ver 04 §8 |

## Banco 0 (logica por entidad) *(P; rutinas con coste/uso confirmado por cobertura en `trazas/cobertura.txt`)*
| Dir | Descripcion |
|---|---|
| bank0:C000 | `refrescar_zonas`: dibuja las 3 zonas de aterrizaje coloreadas (llama a C068 con los rectangulos de la mision) **(C)** |
| C068/C099 | `rect_celdas(DE,BC)` aplica una rutina (HL) sobre un rectangulo del mapa |
| C0A1 | recorre la lista de celdas de la mision `(A7A2)` y llama a las rutinas de puerta/rubble |
| C197 | aplica `DE` a todo el mapa (1600 celdas) |
| C1B3/C223 | visibilidad/oculta de una entidad (`IX+8`, `IX+0E`) |
| C326 / C380 / C36B | direccion/vecindad de celda |
| C388 / C38F / C3A5 / C3CD / C3F6 | **seleccion de marino** (`C3CD`: A=1..5 -> carga x,y,arma,estado en `IX+3C..`), guardar/escribir de vuelta (`C3F6`) |
| bank0:CD80 | **disparo** (marino `IX`): `CF20` fija dados desde la tabla de armas (`E094`), `CDFA` ajusta por bonos (`+49`,`CE23` marino tipo>=7), `95D4` tirada, aplica dano en el mapa (`CE9F..CEAD`) |
| bank0:CFAD | **tirada de dados + efecto del arma** (tabla de punteros de la tabla de armas `E094+6`) |
| bank0:D05F..D285 | resolucion visual de la tirada y bajas (mensajes DEFENSA / INFORMANDO) |
| bank0:D9F0-DA53 | disolucion aleatoria de pantalla **(C)** |
| bank0:E1A8 | tabla de 12 punteros a los registros de mision **(C)**; E98D..F2E7 registros |

## Banco 4 (dibujo) **(C)**
| Dir | Descripcion |
|---|---|
| bank4:DFC1/DFBE | **dibuja la vista 9x9**: `HL`=(y,x) centro; recorta a 0..31; para cada fila llama a `DFFE` (9 celdas) |
| bank4:E000 | dibuja 1 tile 16x16 (celda `[HL]`, `DE`=direccion de pantalla; `B`=nº de celdas consecutivas): decide tile / unidad / casilla de aterrizaje **(C)** |
| bank4:E026 | copia un bloque de 36 B (2 atributos + 2x16 B + 2 atributos) a la pantalla |
| bank4:E0B2 | casillas 0x30-0x3F (color por `v&0x0F`) |
| bank4:E14F | unidades (celda 0x40-0x7F) |
| bank4:E1BC | copia el sprite/tile de la tabla `CD9C` a `0xA4FD` |
| bank4:E1E0 | **composicion con mascara** `fondo = (fondo AND mascara) OR imagen`, mezclando atributos con `0x78` |
| bank4:CD9C | tabla de 128 punteros de tiles; CDF0 de 12 sets de sprites; E12F tabla de orientaciones |
| bank1:E208 / E297 | dibujo de unidades/efectos *(P)* |

## Banco 6 (sonido) **(C)**
Reproductor AY propio (Imagitec) con entrada `0xC000`: `A=0` avanza un cuadro (se llama desde la ISR), `A=4` y `DE`=n lanza el efecto n (puntero en la tabla `0xC578`+2n; 25 efectos), `A>=5` silencia; `A=1..3` sin efecto. Variables en `C1BE..C1CC`, estado de los 3 canales en `C542+`, datos de efectos desde `C5AA`. Escribe `OUT 0xFFFD/0xBFFD`. **No es PT3** (ver `assets/musica/`).

## Rutinas de utilidad para el oraculo
`herramientas/sc_sim.py`: `Sys(snapshot)` (simulador C, rapido) / `PySys` (Python puro, con ganchos y cobertura exacta por banco y **`call(addr, bank=, A=, HL=...)`**, que es la forma segura de ejecutar una rutina aislada: **con el simulador C la paginacion hecha desde Python no se propaga**).

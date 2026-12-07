# 07 - Hallazgos, rarezas y bugs del original (decisiones para el port)

Cada punto: que pasa, evidencia (**C** = comprobado en el oraculo / *P* = leido), y recomendacion (R = reproducir, N = no reproducir, D = decidir).

1. **Combate distinto al juego de mesa (C)**: el dado ligero da 0/1/2 con probabilidad 4/6, 1/6, 1/6 y el pesado 0/1/2/3 con 3/6, 1/6, 1/6, 1/6 (`0x97CA`, `0x97D4`, 6000 tiradas; el desensamblado los llama `dado_ataque`/`dado_defensa`, pero son tipos de dado que cualquier combatiente tira, no roles). El resultado de una tirada es la **suma** de los valores (no un recuento de calaveras/escudos). **D**: si se quiere fidelidad con el Spectrum, R; si se quiere la regla de Games Workshop, usar dados de calavera/escudo.
2. **Buffers de dados solapados (C)**: ligeros en `9E2D..9E34` (8 bytes) y pesados en `9E31..9E34` (4 bytes) comparten los 4 ultimos bytes; `0x96D3` suma los **8 bytes** (`9DF4` = ligeros + pesados) y toma el **maximo solo de los 4 pesados** (`9DF5`). Comprobado con tiradas inyectadas: `[1,2,0,0,3,0,0,0]` -> suma 6, max 3. Con <=4 dados ligeros no hay solape; con 5+ ligeros el 5.º..8.º pisan la zona de pesados. En la practica no ocurre: las armas dan <=2 ligeros (+1 con pistola/item = 3) y <=2 pesados (4 con la Bomba de Fusion). **D** (probablemente R tal cual).
3. **Resolucion cuerpo a cuerpo / contraataque (P, `bank0:CE45-CEAD`, `CEC6-CF0D`)**: se guarda `A = 9DF4` (total del atacante), se pone `(IY+0x35)=(9DF4)=0`, el otro bando tira los dados de su fila de `E0FF` (los dos primeros bytes se copian a `9DF1/9DF2`: pesados y/o ligeros, lectura del codigo `CE5x`; antes se anotaba como "solo defensa") y se calcula `A - 9DF4`: `0` nada, `>0` dano en la celda del objetivo (`valor | 0x80` en el mapa: **el dano se guarda como numero en la propia celda del tablero**), `<0` `NEG` y dano en la celda del atacante.
4. **RNG ligado al registro R (C)**: `0x95A3` mezcla `LD A,R`; un port no puede (ni debe) reproducir secuencias. Distribucion de `rand(13)` verificada uniforme. Una mision "reproducible" no es posible sin sustituir el RNG (los diferentes bucles de HALT cambian R).
5. **Eventos con contador (C)**: la tabla de 13 eventos tiene un contador por entrada (1 y luego 3); si el sorteo cae en un evento con contador > 1 **no ocurre nada** ("evento perdido"), asi que la probabilidad real de que ocurra un evento es < 100 %. R.
6. **START hay que pulsarlo dos veces (C)**: la primera pulsacion resalta el boton (se dibuja corrupto si el puntero esta encima) y la segunda arranca. UX del original; N (usar una sola pulsacion).
7. **Icono 8 con ningun marino fuera de la nave aborta la mision (C)** con "INFORME DE MISION - Mala suerte, has perdido esta mision". Mensajes "¡NO EN LA NAVE!" al intentar disparar desde la rampa (C).
8. **El tablero se usa tambien como almacenamiento de estado/dano (P)**: el bit 7 y el valor de la celda del mapa (`0x9EBD`) guardan marcas y puntos de dano (`CEAA-CEAC`: `OR 0x80`). Un port con el mapa de tiles separado de las capas de estado evita errores.
9. **Pantalla como buffer (C)**: `0x4000-0x5AFF` se usa como memoria temporal para descomprimir la tabla de mapas (4800 B) en `0x7642`: durante el arranque de mision la pantalla muestra basura (se oculta con el menu). N.
10. **Doble tabla de joystick autocopiada (C)**: las teclas 1/2 de la pantalla de titulo **sobrescriben en RAM** la tabla de lectura (`0x9869` <- `0x987E`/`0x9893`): codigo automodificable (datos). `3`/teclado deja la tabla por defecto Sinclair 2 + teclado.
11. **Teclado siempre activo (C)**: K/M/Z/X/ESPACIO funcionan siempre, aunque se elija joystick.
12. **Cursor de menu con aceleracion (P/C)**: velocidad 8..40 (`9E4B`, `>>2`), mas rapido cuanto mas se mantiene la tecla; limites 0..248 x 0..184. R en la medida de lo posible (el QL tiene raton: usar raton).
13. **Descompresor LZ con solapamiento (C)**: las copias de 2-3 bytes y las largas pueden solaparse con la escritura (como LDIR). El decodificador de `sc_unpack.py` lo respeta.
14. **El texto de la cara 128K en español incluye caracteres no ASCII (C)**: 0x80=á 0x81=í 0x82=é 0x83=ó 0x84=ú 0x85=ñ 0x7F=©; erratas del original: "bacteriólogicas" (briefing 2) y "abosrbealmas" (cadena de la mision 8, `bank3`). N.
15. **Musica de titulo de 3 min 20 s (C)**: bucle exacto de 9984 cuadros (el volcado PSG pesa 210 KB). El resto del juego solo usa efectos (25).
16. **El juego no usa la ROM ni las interrupciones de la ROM (C)**: IM2 con tabla de 257 bytes `0x91` en 0x9000-0x9100; la tabla de 257 bytes ocupa `0x9000-0x9100`. N (en QL no existe).
17. **Cara B (48K, C)**: trae 11 bloques de mision en cinta (numerados 1..11); el 12 no se ha localizado (sin verificar).
18. **Bytes de datos dentro del codigo (C)**: tablas de cadenas, el vector de eventos `0x8B65`, las dos tablas de joystick y las cadenas de nombres de marinos (`0x9348`) estan intercaladas con codigo; ver `notas/notas_fija.txt`.
19. **Sin proteccion (C)**: carga turbo normal; sin comprobaciones de cinta fuera del test de 128K.
20. **El tipo 7 (Acorazado) nunca sale del sorteo aleatorio (P)**: `0x7847-0x7850` hace `A = rand(8); C = A+1; si A == 6 repetir`, es decir se rechaza el tipo 7; el acorazado lo coloca la rutina de la mision (entidad objetivo `0xABFA`).

## T014 (ver 11_misiones_cartas.md)
* Los briefings ("dos o mas disparos", "retirate del vacio", "devuelvelo al dique", "al menos 10 Robagenes") **no se comprueban tal cual**: el codigo solo mira umbrales de dano de una tirada (`cab[0x35]`), banderas (`+0x4C` portador, `grupo+0x0E` compuerta) y contadores de puntos.
* M4/M5: el flag de portador no se borra al morir el portador y no se exige estar en la nave. M2: `k9` (bajas propias) siempre 0 (`cab[0x38]`=0), el "otro grupo" no cuenta.
* M7: el gancho `EEFC` pone a 0 los puntos del tipo 2 (`A752`) ademas de eliminar los falsos blips (probable error de indexacion del original).
* La bonificacion secundaria vale 0 hasta que sale el evento 10 (flag `9DFA`): si no sale en 40 turnos nunca se cobra.
* `.skool` de bank0: `D190-D4F9`, `D4F9-D9ED`, `DA5A-DD3F` estan como `DEFB` aunque son codigo (sin cobertura).

## Cartas de equipo (corregidas por el usuario, dic 2026)
* Las descripciones de `+0x20`, `+0x21`, `+0x23`, `+0x28` y `+0x29` que salian de la lectura del Z80 (11_misiones_cartas.md s4) eran aproximadas; las vigentes son las de la tabla de equipo de ese fichero (Granada Cegadora, Pistola Bolter, Brazo Bionico, Arma Combinada, Bio-Escaner).
* Los dibujos no van por posicion en la baraja: cada carta tiene el suyo (bloques 218..230 de `ui.bin`; las dos de relanzado comparten el 218). El orden en la ventana es 0,2,3,4 / 1 + 3 propias.
* "Ligero" (verde, 0..2) y "pesado" (rojo, 0..3) son tipos de dado, no ataque/defensa: la columna `atq` de las tablas del Z80 cuenta ligeros y `def` cuenta pesados (las armas pesadas 3..6 disparan con 2 pesados, el bolter con 2 ligeros). El rotulo DEFENSA de la segunda tirada del melee es del original.
* Supuesto sin confirmar: la pistola de plasma del Arma Combinada usa los datos del arma 4 (2 dados pesados a distancia).

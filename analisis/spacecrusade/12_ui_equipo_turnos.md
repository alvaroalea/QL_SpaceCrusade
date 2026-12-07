# 12 - UI de equipo/ordenes (iconos 5 y 4), aviso de turnos y marinos en la nave

Marcas: **(C)** confirmado ejecutando el original en el oraculo (`sc_sim.PySys`, snapshot `juego_m1.z80`, ganchos en las rutinas); **(L)** leido del desensamblado; **(P)** probable.
Desensamblado de `bank0:D190-D9ED` obtenido con `sna2skool -s` (el `.skool` lo deja como DEFB). Scripts de captura: `tmp/sc/t12/{turno,eq1,port}.py` (temporales).
Convenciones: celdas (fila,col) de 8 px; `gfx` = rutina `8745` (bloque de bank4, atributo `(9E15)`); atributos Spectrum.

## 1. Iconos 5 (equipo, `bank0:D4F9`) y 4 (ordenes, `D708`)

**La informacion NO se muestra en el tablero sino en la zona del radar/minimapa**: rectangulo **(fila 9, col 21), 10x10 celdas** (80x80 px). No hay texto: solo graficos de carta y un boton. **No hay navegacion siguiente/anterior**: todas las cartas se ven a la vez, **un clic en una carta la usa y cierra** la pantalla; el unico otro boton es "volver" (C).

### 1.1 Precondiciones (L, parte C)
* Equipo `D4F9`: `SET 7,(IY+06)` (refrescar panel); `7913` (nº de marinos utilizables) = 0 -> nada; ninguna carta con uso activo (`(IX+20)|(IX+22)|(IX+2B)` sin bit7) -> nada; en ambos casos solo `9802` (espera a soltar el fuego), **sin sonido ni mensaje** (C: icono atenuado con attr 01 en `8164`).
* Ordenes `D708`: bloqueado si `(IY+4D)` b7 (ya se uso una orden este turno), `(IX+16)`=0 (sin ordenes), `7913`=0; si `(IX+2E)` b7 (evento "malfuncionamiento"): sfx 1 + mensaje 4 y no abre (`D782`).

### 1.2 Efecto de nieve (C): es el mismo que `bank2:829C`
`829C` (nieve) se ejecuta **al abrir y al cerrar**, sin parametros, sobre el rectangulo (9,21) 10x10:
1. `HALT`; restaura el fondo del cursor (`8587`); `8882` borra pixeles y pone atributo **0x46** (amarillo brillante sobre negro; es tambien el atributo del minimapa).
2. 6 cuadros (`HALT` cada uno) con `C` = 0,1,3,6,10,16 (`INC C; C += C>>1`): cada cuadro llama a **sfx 0** (`89E9`, E=0; efecto de 5 cuadros, se relanza cada cuadro) y a `82D2`, que para cada una de las 80 lineas de pixel del rectangulo copia **10 bytes de la ROM** (origen = `((R & 0x31) << 8) | L`, es decir ruido pseudoaleatorio de ROM) si `(linea & 15) < C`. Cobertura: 0/16, 1/16, 3/16, 6/16, 10/16, 16/16 de las lineas (entrelazadas cada 16).
3. `HALT` final y `8882` con A=0x46 de nuevo (rectangulo en negro, attr 0x46).
Total ~8 cuadros (0,16 s) desde la llamada. Es la misma rutina que el cambio de equipo (`829C-82D5`) (C, se llama desde `D511` y `D565`/`D773`/`D628`/`D66E`). Un port: ruido blanco amarillo creciente 6 pasos + sfx 0.

### 1.3 Orden de dibujado al abrir (cuadros medidos desde el clic, C)
**Equipo (`D4F9`)**: f0 nieve; f1-f8 ruido; f8 `C425` con tabla `DE12` (4 zonas; sin gfx propio); `D601` dibuja el boton **volver** y lo hace destellar (f8-f11); `C449` x3 deshabilita las 3 zonas de carta (bit7 del byte x del registro) y `C45C` rehabilita las que el grupo posee; cada carta poseida se dibuja con `D5E2` (destello: gfx con attr **0x47** 1 cuadro, `HALT`, gfx con attr **0x05** definitivo, 2 `HALT`; ~3 cuadros por carta): f12-14 carta 0, f15-17 carta 1, etc. Luego el cursor se coloca en (x=208, y=126) px (`860E` con datos en linea `68 3F`; `9E47/9E49`) y entra el bucle `862D`.
* Cartas en **fila 11**, 2x3 celdas (16x24 px), **ranuras fijas** (no se compactan): col **22** `+0x20` DEFENSA (gfx `bank4:CA5B`), col **25** `+0x22` Bomba de Fusion, +2 dados pesados (gfx `CAB6`), col **28** `+0x2B` curar (gfx `CC61`, no visto en capturas). Solo se dibujan las que tienen bit7. Atributo final 0x05 (cian sin brillo). Tabla de zonas `bank0:DE12`: (22,11,2x3) `D57A`, (25,11,2x3) `D591`, (28,11,2x3) `D5B4`, (22,16,8x2) `D601`.
**Ordenes (`D708`)**: f0 nieve; cartas primero: se listan **compactadas a la izquierda**, solo las ordenes con flag b7 (`+0x17..+0x1C`, `D78E` busca la siguiente), una cada 2 columnas desde **col 22** en fila 11 (max 4 = cols 22..29), 16x24 px, mismo destello 0x47->0x05 (`D7E8`, 3 cuadros cada una); gfx por indice de orden (tabla `D7F7`): C8FD, C92F, C961, C993, C9C5, C9F7 (orden 0 doble disparo, 1 doble mov., 2 BA `+0x19`, 3 `+0x1A`, 4 `+0x1B`, 5 `+0x1C`). Despues tabla `DE3D` (zona de cartas (22,11,8x3) `D7A3` + volver (22,16,8x2) `D601`) y boton volver con destello.
* **Boton volver**: gfx `bank4:C888` (64x15 px, barra decorada sin texto) en **(fila 16, col 22), 8x2 celdas**, attr final 0x05, destello 0x47. Su handler `D601` solo pone `SET 7,(IY+39)` (bandera de salida) (C).
* Atributos del resto de la pantalla: no se tocan (iconos del panel inferior y marco quedan como estaban; el icono pulsado queda resaltado, attr 0x57).

### 1.4 Seleccion y uso (L, destello C)
* Navegacion: solo el cursor normal (`862D`: teclado/joystick, aceleracion) y fuego sobre la zona; clic fuera de zonas o en ranura deshabilitada = nada. No hay tecla de cancelar (L, `862D` no lee otras) .
* Equipo: `D57A` DEFENSA: `+0x2C` b7=1, `+0x20` b7=0, `(IX+1D)--`, destello carta 0; `D591`: destello, si `(9E0A)`=0 (sin marino seleccionado) sfx 1 y error `C9D9`, si no `+0x49` b7=1 y `+0x22` b7=0; `D5B4`: requiere `+0x53`(vida)!=0, vida=6. Todas ponen `(IY+39)` b7 -> salir.
* Ordenes `D7A3`: `indice = (x_px - 176) >> 4`; debe ser `< (IX+16)`; calcula la orden real, destello, `(IX+16)--`, `SET 7,(IY+4D)` (salida y bloqueo), y salta por la tabla `D7DC` a `D803, D819, D82F, D83D, D859, D88D` (efectos ver `11_misiones_cartas.md` s4).
* **Cierre**: nieve `829C` (otros 8 cuadros), `9802` (esperar soltar fuego: 3 `HALT` minimo + hasta soltar), `C425` con la tabla principal `DD43` (redibuja los botones con gfx, attr 0x45), restaurar cursor (se apila `9E47/9E49` al abrir), **`(IY+08)` b7 estaba puesto -> el bucle principal llama a `82FF` y se redibuja el minimapa** (C: f55 tras cerrar), y `80CF` refresca los iconos (attr 01 en los no disponibles) unos cuadros despues. Orden exacto: equipo = nieve, `9802`, `DD43`; ordenes = `DD43`, nieve, `9802` (C).

## 2. Turno alien: aviso "TURNOS RESTANTES" (C, ejecutado desde `6E53`)
Se ejecuta en `6E53-6E94` **al terminar el ultimo grupo y antes de `fase_alien` (`7095`)**:
1. `8587`; `8290`: `HALT`, borra el **panel superior derecho (fila 1, col 21, 7 filas x 10 cols)** con attr **0x07** (blanco sobre negro).
2. `6E5C`: si `(9E08)` >= 40 (`0x28`): `RET` (fin de mision, **no** se muestra nada). Si no, `(9E08)++`.
3. `93ED` con A=0x11: mensaje de `bank3:C568 + 19*A` = **" TURNOS RESTANTES "** (con un espacio a cada lado, 18 car.), dibujado con la fuente 4x6 (`87DA`, `bank3:DB8B`) en **x=176, y=57 px** (fila 7, columnas 22-30; 4 px por caracter), atributo de la zona = 0x07. (f1)
4. Numero: `HL = 0x28 - (9E08) + 1` = **40 - turno completado** (primer aviso: 39; ultimo: 1; al terminar el turno 40 no hay aviso). Se imprime con `84D6` (decimal, **sin ceros a la izquierda, alineado a la izquierda**) con fuente 8x8 en **(fila 5, col 26)** con atributo `(9E15)=0x44` (verde brillante sobre negro; 2 celdas, col 26-27) (f3).
5. `97DE`: 30 `HALT` (0,6 s); luego mensaje `0x12` = **"   PULSA FUEGO    "** en el mismo sitio (y=57; la fuente 4x6 borra su celda, sustituye al texto anterior); `97F0`: espera soltar fuego (`9802`) y luego **espera a que se pulse fuego** (sin limite de tiempo).
6. `9418`: borra los pixeles de la fila 7, cols 22-30 (`8881`, solo la linea de texto); luego `8290` limpia todo el panel (el numero verde desaparece), `9AA2` x `(IY+53)` (revelado/actualizacion del mapa), `98F0`, `82FF` (minimapa) y `7095` (fase alien). El panel queda vacio (negro, attr 0x07) durante la fase alien.
Sin sonido en este aviso (C: sin llamadas a `89E9`). Captura de referencia: ver `tmp/sc/t12/turno_f020.png` (temporal).

## 3. Marinos que se quedan en la plataforma tras el primer turno (L + C visual)
* Bandera: `(IY+43)` b7 = primer turno (0x80 en el snapshot); `+0x4A` b7 del marino = sigue en la casilla de aterrizaje.
* Retratos: fila 20, 2x2 celdas (16x16 px), cols 18,20,22,24,26 (marino 1..5). Al empezar el turno de un grupo (`6EBE-6ED1`) se dibujan: `C61F` (comandante) y 4x `C641`, con el atributo de grupo de `E153` (tabla `bank0:E166`: BA 0x42, IF 0x06, UM 0x05).
* `bank2:8073` (se llama tras seleccionar marino `C8E2`, `CB89`, `98E9`, `6F6E`) hace, por marino: **si NO es primer turno y `+0x4A` b7: `88E2` con A=0 sobre (fila 20, col, 2x2)** = tramado de **tablero de ajedrez al 50 %**: AND con 0xAA / 0x55 alternando por linea de pixel (16 lineas), **solo pixeles, el atributo no cambia** (C: bytes 05/0A, 15/2A... en la captura). Es idempotente. Despues, si el marino esta muerto (`+0x41` b7=0) se dibuja encima `C663` (calavera, attr 0x07). Bajo cada retrato (fila 22, cols 18..26) se dibuja el gfx `DAEC` 8x8 con attr 0x67 (seleccionado) o 0x07.
* Al terminar el turno del grupo (`6F6E-6F79`) la zona (20,18) 2 filas x 10 cols se borra con attr 0x28.
* Imposible seleccionarlos (L): `bank0:C871` (clic en retrato, zona `DD7F` (18,20,10x3)): `idx = (x_px-144)>>4`; si el marino no esta activo (`+0x41` b7=0) o (**no primer turno y `+0x4A` b7**) se restituye la seleccion anterior (`LD A,B`, `C8B9/C8C6`) y no cambia. Ademas `C973`/`CBC0` rechazan mover/disparar ("NO EN LA NAVE") y `7927` los ignora para los aliens y para `7913` (cuenta de iconos 4/5), y el icono se atenua en `80CF`. Evento 2 (`+0x2F` b7) tambien impide seleccionar al marino 1 (sfx 1).

## 4. Incertidumbres
* Que carta es cada grafico (CA5B/CAB6/CC61, C8FD..C9F7) solo se conoce por indice de flag, no hay nombre en pantalla. *(P)*
* Origen exacto del ruido (ROM) y de `L` en `82D2`; un port puede usar azar propio. *(P)*
* No se probo la carta `+0x2B` (curar) ni las 6 ordenes dibujadas con 4 simultaneas; ni la ruta "malfuncionamiento" ejecutada.
* Efecto sonoro: sfx 0 (`assets/musica/sfx_00.psg`, 5 cuadros) por cuadro de nieve, confirmado por llamadas `89E9` con E=0.

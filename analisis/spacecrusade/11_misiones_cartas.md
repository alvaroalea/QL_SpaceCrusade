# 11 - Sprites 2D de unidades, reglas propias de mision, eventos, cartas y Acorazado (T014)

Marcas: **(C)** ejecutado en el oraculo Z80 (`herramientas/sc_t014_*.py`, `verificar_t014.sh`), **(L)** leido del desensamblado (no ejecutado), **(P)** probable.
Direcciones sin banco = memoria fija; `0:XXXX` = bank0 (0xC000), `4:XXXX` = bank4, `2:XXXX` = bank 2 (0x8000, codigo en memoria fija). Los desensamblados de las zonas no cubiertas
(bank0 `D190-D4F9`, `D4F9-D9ED`, `DA5A-DD3F`, etc., que el `.skool` deja como `DEFB`) se obtuvieron con `sna2skool` sobre el volcado de banco y estan descritos aqui.
Datos regenerables: `assets/json/misiones_reglas.json`, `assets/json/cartas_eventos.json`, `assets/json/unidades2d.json`, `assets/graficos/2d/`.

## 1. Sprites 2D de las unidades en el tablero (bank4:E000 `dibuja_tile`)

La vista 9x9 pinta cada celda con `bank4:E000`; segun `celda & 0x70`: `0x30` -> `E0B2` (marino), bit 6 (`0x40-0x7F`) -> `E14F` (alien/objeto), resto -> tile (`CD9C`).
Todos componen **tile de fondo + sprite 16x16 con mascara** con `E1E0` (paper/brillo del fondo, tinta del sprite; ver 04 §3) en el buffer `A4FD` y luego lo copian a pantalla (`E026`).

### 1.1 Marinos (comandante y 4 marinos son el MISMO sprite) (C)
* `E0B2`: `n = celda & 0x0F` (0..14 = grupo*5 + marino-1). Color de grupo `C = 2` (n<5, **Blood Angels, rojo**), `6` (n<10, **Imperial Fists, amarillo**), `5` (resto, **Ultra Marines, cian**).
  Escribe `C` en los **6 bytes de atributo** de los 3 sprites de `bank4:CE08` (`CE08, CE4A, CE4C, CE8E, CE90, CED2`) y los pinta. Un unico conjunto de **3 sprites de 68 B** (`4:CE08`, `CE4C`, `CE90`).
* Orientacion y fondo: `9937` copia por cada marino a `9E16 + 2n` el par **(orientacion `+0x3E`, celda original bajo el marino `+0x4B`)** (si `&0x7F >= 0x10` el fondo es 0). `E0B2` lee ese par: `A = orientacion`, fondo = tile `(HL)`.
* **No hay sprites distintos por arma, comandante ni pose en el tablero 2D**: el arma/rango no cambia el dibujo (el comandante se distingue por el parche de insignia solo en la vista isometrica, 10 §2). Las poses 9..24 (`(IX+0x3E) + 8`, `bank0:CAE0`) solo existen en la vista iso.

### 1.2 Aliens y objetos (`E14F`) (C)
* `E14F`: `A = celda & 0x3F` -> `9974` (entidad `A9A2 + 15*A`; si `A >= 0x38` la entidad es el Acorazado `ABFA` y el fondo viene de `9970 + (A-0x38)`).
* Solo se dibuja la unidad si `(IX+0x0E)` b7 (visible). **Indice de conjunto** `k = (IX+8)` (tipo revelado): `0` = blip, `1..6` = tipos 1..6, `7` Acorazado -> `k = (celda & 0x7F) - 0x71` = 7..10 (**cuatro cuadrantes**, celdas `0x78..0x7B`), `9` -> `0x0B`; `8` se queda en 8 (falso blip: se elimina al revelarse). Orientacion `(IX+2)`; si `k == 0` (blip) se fuerza `2`.
* `bank4:CDF0` (12 punteros): `D378` (blip), `D668` (1 Gretchin), `D404` (2 Ork), `D800` (3 Robagenes), `D59C` (4 Marino del Caos), `D734` (5 Comandante del Caos), `D4D0` (6 Androide), `D8CC/D954/D9DC/DA64` (cuadrantes del Acorazado, **2 sprites cada uno**), `DC4A` (objeto tipo 9).
  *(El orden 1..6 esta permutado respecto al orden en memoria; la hoja lo resuelve.)* Los conjuntos de aliens tienen 3 sprites (`+0, +0x44, +0x88`).

### 1.3 Regla de giro `bank4:E0FC` (A = orientacion 1..8, BC = base del conjunto) (C: 64 casos, 0 diferencias frente al original)
`HL = BC + E12F[(A-1)*4]` (offset16) copia 68 B a `A561`; `flags = E12F[(A-1)*4+2]`: **bit 1 = espejo horizontal** (`898E`), **bit 0 = volteo vertical** (`89BB`); despues `E1E0` compone sobre el fondo.

| orient. | direccion de paso (`bank0:C339`) | sprite | flags |
|---|---|---|---|
| 1 | arriba | 0 | volteo V |
| 2 | abajo | 0 | - |
| 3 | izquierda | 1 | espejo H |
| 4 | derecha | 1 | - |
| 5 | arriba-izq | 2 | - |
| 6 | arriba-der | 2 | espejo H |
| 7 | abajo-izq | 2 | volteo V |
| 8 | abajo-der | 2 | V + H |

La orientacion del marino se pone en cada paso con la direccion 1..8 (`CA7E: LD (IX+3E),A`); la del alien es `rand(4)+1` al crearlo (`781A`) y cambia al moverse.
**Entregado**: `assets/graficos/2d/unidades2d_hoja.png` (137x256, 8 columnas = orientaciones 1..8, 15 filas = marino BA/IF/UM + los 12 conjuntos de `CDF0`; celda 16x16, separador 1 px, alfa por mascara, pixel 1:1) y `unidades2d_hoja.json` (por celda: unidad, orientacion, direccion `banco:addr`), `assets/json/unidades2d.json` (regla). Las filas "blip" y "Acorazado" solo usan las orientaciones validas del conjunto (las demas celdas son relleno de datos vecinos y no se usan).

## 2. Mecanismos comunes de las misiones

### 2.1 Cabecera de mision (`A745..`, 0x77 B desde el registro `0:E1A8[n]`) - campos confirmados por uso (C salvo indicacion)
`+5+4k+g`: fila `k=0..7`; **numero de aliens del tipo `k+1` con `g` grupos = `fila[k][g]` (g=1..3)** y **puntos por matar el tipo `t` = `fila[t][0]`** (`D477` lee `cab[9+4(t-1)]`; la columna `fila[0][0]` (20,30,9,18,15) no se lee).
`+0x1E` = nº de Acorazados (g=1), `+0x29` puntos al destruir una entidad de tipo 9, `+0x2A` **armadura de las entidades tipo 9** (se copia a `0:E139`, fila del tipo 9 de la tabla de aliens), `+0x2B,+0x2C` **(x,y) del Acorazado** (`716A`), `+0x2D..+0x30` **rectangulo (x,y,w,h) de zona del objetivo** (se pinta con el tile `0x0E`, `9A2F`),
`+0x31,+0x32` **(x,y) del objeto de mision**, `+0x33` b7 = hay objeto (`9DDD`), `+0x34` b7 = **portatil** (si no, la celda del objeto se convierte en `0x20` bloqueante, `C4C3`), `+0x35` **umbral de dano** (`D332`), `+0x36` puntos al destruirlo (contador k7), `+0x37` multiplicador por superviviente, `+0x38` puntos por baja propia (0 en las 12 misiones),
`+0x39..` 3 rectangulos de aterrizaje + 3x9 B (`75AB`), `+0x5D` puntero a **listas de puertas**, `+0x5F` texto de mision secundaria (bank3), `+0x61` rutina de inicializacion, `+0x63` gancho (destruir/soltar el objeto), **`+0x65` rutina de valoracion del objetivo principal** (`6CD2`), **`+0x67` rutina de valoracion de la secundaria** (`6CDD`), `+0x69` sprite del objeto (bank4), `+0x6B` parche de color iso, `+0x6D` nombre del objeto (bank3), `+0x6F` atributos de pared, `+0x71` parche iso, `+0x73` nombre de la entidad tipo 9, `+0x75` puntos minimos (80 / 100).
*(Correccion a 04 §4: las etiquetas `+0x63/+0x65/+0x67` estaban desplazadas; el codigo `6CD4`/`6CE7` lee `A7AA`/`A7AC` = `+0x65`/`+0x67`.)*

### 2.2 Entidades de tipo 9 (escombros, paneles, huevos) (C, snapshots de las 12 misiones)
Son entidades normales (15 B) con `+9 = 9`: bloquean movimiento y vision como unidades (celda `0x40+idx`), **vida 1** y armadura `cab[0x2A]` (0 salvo **M12 = 1**), mueren con `dano - armadura >= 1` y suman `cab[0x29]` al contador k8 (`D477`, `9E3D`). Se crean en la inicializacion de cada mision (`7860` + `78B5`). Hay dos estados: `+8 = 0` (blip oculto, se revela al verlo, `C29A`) o `+8 = 9` (visible desde el principio).

| M | entidades tipo 9 al empezar (1 grupo) | nombre (`A7B8`) | pts/uno |
|---|---|---|---|
| 1 | 12 ocultas: (7,10)(7,11)(8,11)(31,10)(32,10)(32,11)(7,29)(8,29)(7,30)(32,29)(31,30)(32,30) (lista `EA20`) | ESCOMBROS | 4 |
| 2 | 17 ocultas (lista `EB30`) | ESCOMBROS | 1 |
| 3 | **1 visible** en (35,35) (`EBF0`) | PANEL | 10 |
| 5 | **3 visibles** en (27,30),(27,31),(27,32) (`ED71`) | PANEL | 10 |
| 8 | 4 ocultas en (18,34),(20,34),(22,34),(24,34) (`EF8B`) | HUEVOS | 0 |
| 9 | 6 ocultas (19,20)(20,28)(25,31)(27,24)(23,25)(31,22) (`F05D`) | HUEVOS | 2 |
| 12 | 1 oculta en (1,35) (`F28B`), armadura 1 | PANEL | 10 |
M4, M6, M7, M10, M11 no tienen (sin rutina de inicializacion salvo M7/M10/M11 sin rutina).

### 2.3 Objeto de mision "en el mapa" (M4, M5, M7, M8, M10, M11, M12) (C datos, L comportamiento)
Posicion `9DDE/9DDF` = `cab[0x31..0x32]`, presente si `9DDD` b7. Se dibuja con el sprite `cab[0x69]` (`9A4E`).
* **Recoger** (`+0x34` b7 = portatil: M4, M5, M12): un marino que **termina su movimiento en esa celda** (`CB5E-CB67`) pone `9DDD` b7 = 0 y `(IX+0x4C)` b7 = 1 ("lleva el objeto", se ve en el panel del marino `92AE`). Si ese marino muere, el objeto se suelta en su celda (`D41A`: `9DDE/F` = su posicion, presente otra vez) y se llama al gancho `+0x63`. `+0x4C` se limpia solo al empezar la mision (`777C`); **no se limpia al morir** el portador.
* **Destruir** (todas las misiones con objeto): `D332` (llamada cuando una celda con dano pendiente coincide con `9DDE/F`): exige **`dano > cab[0x35]`** (`RET Z/C` si no); entonces el sobrante es `dano - umbral`, `9DDD` b7 = 0, la celda pasa a `0x27` y luego `0x00` (animacion `D4EA`), contador **k7 (`9E3C`) = cab[0x36]** y se llama al gancho `+0x63` si existe. Si el objeto no es portatil, antes (`C4C3`) su celda vale `0x20` (bloquea paso y vision).
  Umbrales (C, ejecutado `D332`): **M7 1** (dano >= 2), **M8 0** (cualquier dano), **M10 2** (>= 3), **M11 1** (>= 2), **M12 2** (>= 3), M4/M5 0. Los "N o mas disparos" de los briefings son aproximaciones: el umbral es sobre el *dano de una tirada* (suma de dados) y no sobre disparos.
* Ganchos: **M7 `0:EEFC`** (C): `A752 = 0` (puntos de muerte del tipo 2 = 0) y **todos los falsos blips (tipo 9=8) quedan libres (`+8` b7)**: destruir la fuente radiactiva elimina los falsos escaneos. **M11 `0:F1CC`** (C): la celda del panel pasa a `0x20` (vacio) y `9E12 = 4` (el bucle de refresco del final de turno `6E84` da 4 pasadas en vez de 2: solo visual).

### 2.4 Puertas y compuertas (L; lista C)
La lista `cab[0x5D]` contiene **dos listas de pares (x,y) terminadas en `0xFF`**: 1a = puertas horizontales (celdas `(x,y),(x+1,y)`), 2a = verticales (`(x,y),(x,y+1)`); **bit 7 de x = puerta abierta**. M1: 8+14 puertas, ... (todas en `misiones_reglas.json`). `7626` las deja cerradas al cargar (`7681` borra el bit 7).
Pintado (`C14A` via `C0A1`): cerrada -> tiles `0x23..0x26` en las vecinas-muro, abierta -> suelo `0x00` (si no es `0x20`). Abrir: icono 6 (msg 12 "SELECC. COMPUERTA", `D1E8`), el jugador marca una puerta contigua y `C0FB/C103` voltea su bit 7 (`C13E`: `XOR 0x80` sobre la lista).
**Compuerta exterior** = puerta con una celda vecina de valor `0x20` (vacio): `C103` pone `(IY+51)` y, **la primera vez por mision** (`9E11`), `(grupo)+0x0E` b7 = 1 (`C139`). Es lo que lee la valoracion de **M6** (`DA99`). Puertas con vecino `0x20` por mision (L, calculado sobre el mapa): M5 3, **M6 3** (`(18,38)H (37,32)V (1,32)V`, las "tres compuertas exteriores" del briefing), M7 3, M8 1, resto 0; solo M6 usa la condicion.
**No se comprueba "retirarse del vacio"** (M6, M10): ninguna rutina mira que el marino vuelva a la nave; basta abrir la puerta / abrir el agujero (ver 2.6).

### 2.5 Evaluacion (resumen de 09 §6, con los contenidos reales)
Al terminar, para cada grupo activo se calcula `v_obj = cab[0x65](grupo)` y `v_sec = cab[0x67](grupo)` (`6CDD` devuelve **0 mientras `9DFA` b7 = 1**, o sea hasta que el evento 10 "MISION SECUNDARIA" ha salido al menos una vez). `BC = max(1, v_obj)`: los grupos con `v_obj == BC` ganan `grupo+3` b7 (+30 puntos); igual con `v_sec` -> `grupo+4` b7 (+`v_sec` puntos). Ganar = puntos >= minimo y maxima puntuacion. Los contadores son `grupo+0x30+k`: `k = tipo-1` (muertes, `fila[tipo][0]` puntos cada una), `k7` objeto destruido, `k8` entidades tipo 9, `k9` bajas propias (siempre 0 aqui).

### 2.6 Las 12 misiones (objetivo principal = `cab[0x65]`, secundaria = `cab[0x67]`)
Verificado en el oraculo (`sc_t014_eventos.py`): cada rutina devuelve lo indicado (contadores sinteticos; umbrales M4/M6/M7/M9/M11 probados a ambos lados).

| M | Principal (rutina -> formula) | Secundaria (texto -> formula) | Objeto / entidades / Acorazado | Notas reales |
|---|---|---|---|---|
| 1 Buscar y Destruir | `DA5A` = k6: **matar al Acorazado** (15 pts) | Androide solitario: `DA60` = k5 (6 pts) | 12 escombros (4 pts c/u, no puntuan para el objetivo); Acorazado (17,34) | los escombros solo estorban |
| 2 Eliminar y Sobrevivir | `DA66` = k3+k4+k9 | Acorazado: `DA5A` = k6 | 17 escombros; Acorazado (24,13); **con 1 grupo**: 5 "infestados" visibles: Comandante del Caos + 4 Marinos del Caos a (25..27,32..33) si juega Blood Angels (`+0x0C` b7 del grupo 1) o a (5..7,19..20) si no (`EADE`, C) | **No hay antidoto ni objeto.** El "otro grupo" del briefing no se trata en el codigo: solo cuentan los puntos de muerte de tipos 4 y 5 (el texto es flavor). Con 2-3 grupos no se crean infestados |
| 3 Desactivar nave | `DA76` = k8: **destruir el PANEL** (10 pts) | Acorazado `DA5A` | PANEL tipo 9 visible (35,35), armadura 0 (muere con dano >= 1); zona (33,33,6,6); Acorazado (30,30) | "2 o mas disparos" = flavor |
| 4 Localizar y Rescatar | `DA7C`: **20 si algun marino lleva el objeto** (`+0x4C` b7) | 5 Marinos del Caos: `DAA8` = (k3+k4 == 10) -> 20 | objeto **RECIP. CEREBRO** portatil en (15,8); Acorazado (20,5) | **No se exige devolverlo al dique ni que el portador viva**; bastaba haberlo recogido |
| 5 Localizar y Recuperar | `DA7C` igual (ARMA, portatil en (33,20)) | panel de motores: `DA76` = k8 (3 PANELES, 10 pts c/u) | zona (27,28,8,7); Acorazado (31,18) | idem M4 |
| 6 Liquidar y Retirarse | `DA99`: **0x80 si se abrio una compuerta exterior** (`grupo+0x0E`) | Acorazado + Androide: `DAB8` = k6+k5 | 3 compuertas: (18,38)H (37,32)V (1,32)V; Acorazado (18,31) | no hay que "retirarse" |
| 7 Detencion | `DAC3`: **puntuacion del grupo; con 1 grupo 0 si < 30** (15 aliens x 2 pts) | fuente radiactiva: `DA93` = k7 (15) | RADIACTIVO no portatil (20,32), umbral 1; 100 falsos blips tipo 8 (`fila[7]`); Acorazado (18,37) | destruir la fuente borra los falsos blips y pone a 0 los puntos del Ork (gancho `EEFC`) |
| 8 Exterminar | `DAA2` = k2 (puntos de Robagenes, 4 c/u) | energia nuclear: `DA93` = k7 (20) | ENERGIA NUCLEAR no portatil (13,35) umbral 0; 4 "HUEVOS" tipo 9 (0 pts); **sin Acorazado** | **El minimo de 10 Robagenes del briefing no se comprueba**: cualquier muerte de Robagenes da el +30; ademas hacen falta 100 puntos |
| 9 Localizar y Exterminar | `DAD8` = k8; **con 1 grupo solo si == 12** | adultos: `DAEB` = k2; 1 grupo: >= 30 (10 x 3) | 6 huevos (2 pts c/u) en (19,20)... ; Acorazado (24,22); sin objeto | con 2-3 grupos basta tener el mayor k8 |
| 10 Sabotaje y Retirada | `DA93` = k7: **destruir el PUNTO DEBIL** (15) | Acorazado `DA5A` | PUNTO DEBIL no portatil en (15,1), umbral 2; Acorazado (15,4) | no hay "retirada" |
| 11 Destruir nave alien | `DA93` = k7: **destruir el PANEL** (15) | 3 Androides: `DAFE` = (k5 == 6) -> 20 | PANEL no portatil (25,31) umbral 1; zona (22,26,4,10); Acorazado (15,28) | el aviso "no deben salir de la nave" no se comprueba; gancho `F1CC` |
| 12 Destruir Cubo | `DA93` = k7: **destruir el CUBO DEL CAOS** (15) | autodestruccion: `DA76` = k8 (PANEL (1,35), armadura 1, 10 pts) | CUBO **portatil** (35,36) umbral 2; zona (1,31,7,8); Acorazado (25,30) | el Cubo se puede recoger (flag) pero solo cuenta destruirlo |

Los puntos minimos son 80 (M1-6) y 100 (M7-12). Limite de turnos 40. Tabla completa de aliens y puntos por tipo en `misiones_reglas.json` (`aliens_por_tipo_y_grupos`, `puntos_por_muerte_tipo`).

## 3. Eventos de alien (tabla `2:8B66`, 13 x [contador, handler]) (C estructura; C = efecto ejecutado; L = leido)
`9490`: `i = rand(13)`; `contador[i]--`; si llega a 0: `contador = 3` y se ejecuta (primer sorteo de un evento dispara siempre, luego cada 3er sorteo). Se llama una vez por fase alien (`70A4`, no en el primer turno).
Seleccion de blanco: `8F1A` = grupo activo al azar; `8EF5` = (hasta 40 intentos) grupo + marino al azar (1..5) que este **vivo, fuera de la nave y cuyo grupo no tenga `+0x2C` b7 (carta DEFENSA)**.

| i | handler | msg | efecto |
|---|---|---|---|
| 0 | `8BDB` | - | grupo al azar: `+0x2D` b7 hasta fin de su proximo turno: las armas con byte9 b7 (3,4,5,6) no disparan (msg 6 ARMA INTERFERIDA) (L) |
| 1 | `8BE3` | - | `+0x2E` b7: icono ORDENES bloqueado (msg 4 MALFUNCIONAMIENTO) (L) |
| 2 | `8BEB` | - | `+0x2F` b7: no se puede seleccionar al marino 1 (msg 1) (L) |
| 3 | `8BF3` | 13 | primer Androide revelado -> `+0x0D` b7; al final de la fase alien (`8C11`) estalla: 2 dados pesados en su celda (centro = total, 8 vecinas = dado max), muere, dana a aliens y marinos (L) |
| 4 | `8D2B` | 14 | **tipos 6 y 7: pierden mover y atacar (C)** |
| 5 | `8D4B` | 16 | **tipos 1 y 2: pierden mover y atacar (C)** |
| 6 | `8D71` | 15 | **tipos 6 y 7: PM x2 (C)** |
| 7 | `8D8D` | 7 | marino al azar (puede ser comandante): 1 dado pesado de dano (con armadura) (L) |
| 8 | `8DF4` | 8 | marino no comandante: 2 dados, explosion de 3x3 (L) |
| 9 | `8C70` | 21 | si hay >= 3 ranuras de entidad libres y marino valido no comandante sin objeto: 1 dado; si **total == 3** (1/6) el marino muere y aparece un **Marino del Caos** revelado en su celda con su arma (`8D04`) (L) |
| 10 | `8B8D` | - | primera vez: pantalla "MISION SECUNDARIA" (texto `cab[0x5F]`, pausa 50 HALT); **activa el bonus de la secundaria** (borra `9DFA` b7). Desensamblado del snapshot (bank 2, `8B8D`): `BIT 7,(IY+3B); RES 7,(IY+3B); RET Z`; `9DFA` = `$80` al inicio (m01, m07). Las veces siguientes no hace nada y el sorteo se pierde (no se repite la tirada) (C estructura) |
| 11 | `8BCC` | 11 | una vez: `9DF9` b7 = 1 (lo lee `C0FB`); efecto de juego *(P)* |
| 12 | `8E55` | 9 | marino no comandante con arma pesada pierde el arma y recibe la 1a de {7,8,9} libre del grupo, o 0 (L) |
Detalles en `assets/json/cartas_eventos.json`.

## 4. Ordenes y equipo (cartas): reparto, uso y efecto
**Estado**: `grupo+0x16` = nº de ordenes elegidas, `+0x17..+0x1C` flags de orden (b7); `+0x1D` = nº de cartas de equipo elegidas, `+0x1E..+0x2B` equipo (b7). La asignacion por grupo sale de `7DE1` (ordenes) y `7DEB` (equipo) **(C, ejecutadas con los 3 grupos)**.
**Setup** (`7AD8..7FA1`, L; defaults C del snapshot): **no hay costes en puntos, solo limites**: ordenes elegidas <= `min(rango, 4)` (`7D35`: `rango == (IX+16)` -> error sonoro), equipo <= `insignias + 4` (maximo 8, `7D6D`). Arma del comandante: icono `0x0D..0x11` -> arma 1..5 (`(IX+0x50)`; defecto BA 1, IF/UM 3). Marinos 2..5: por defecto armas 4,5,6,7; una misma arma no se repite en el grupo y todos deben tener arma (`7EF1`) *(P)*.
La carta de equipo `+0x1E/+0x1F` guarda `0x80 | arma(4..7)` (se cicla `7DCD`: 4,5,6,7).

**Ordenes** (4 por grupo; icono 4 `D708`, se gastan al usarse y no pueden usarse con `+0x2E`; efecto sobre los 5 marinos):
* comunes: `+0x17` **doble disparo** (disparos = 2, `D803`), `+0x18` **doble movimiento** (`D819`);
* BA: `+0x19` (flag 9E0E: sin efecto hallado *(P)*), `+0x1A` **cuerpo a cuerpo gratis** con arma >= 7 (`+0x45`, no gasta el disparo);
* IF: `+0x1A`, `+0x1B` **por marino: 2 disparos en vez de mover o 2 movimientos en vez de disparar** (`+0x44`: `C99E->D86F`, `CBDF->D87E`);
* UM: `+0x1C` marino seleccionado con arma pesada (3..6): 2 disparos y 2 movimientos (si no, msg 2 SIN ARMAS PESADAS), `+0x1B` igual que IF.
**Equipo** (8 por grupo; 14 cartas `+0x1E..+0x2B`, bit k = carta `+0x1E+k`; cada capitulo tiene las 5 comunes y 3 propias). **Nombres, dibujos y reglas corregidos por el usuario jugando al original** (los efectos que daba la lectura del Z80 y no coinciden quedan indicados):
| bit | carta | nombre | regla | dibujo (ui.bin) |
|---|---|---|---|---|
| 0 | `+0x1E` | relanzar dado, arma A1 | relanza un dado al disparar con el arma elegida (`CC5D`, msg 3 RELANZAR PUNTOS?) | 218 |
| 1 | `+0x1F` | relanzar dado, arma A2 | idem con la 2a arma | 218 |
| 2 | `+0x20` | **Granada Cegadora** | los aliens NO atacan al grupo en el siguiente turno (se gasta) *(antes: "inmune a eventos de blanco aleatorio")* | 219 |
| 3 | `+0x21` | **Pistola Bolter** | +1 dado "ligero" (ataque) para los marinos equipados con bolter (arma 1) *(antes: armas >= 7)* | 220 |
| 4 | `+0x22` | **Bomba de Fusion** | 2 dados pesados en el proximo ataque del marino elegido (se gasta) | 221 |
| 5 | `+0x23` | BA **Brazo Bionico** | el comandante relanza un dado en combate cuerpo a cuerpo *(antes: al disparar)* | 222 |
| 6 | `+0x24` | BA **Espada de Asalto** | cuerpo a cuerpo en 8 direcciones (armas >= 7) | 223 |
| 7 | `+0x25` | BA **Campo de Fuerza** | armadura 3 del comandante | 224 |
| 8 | `+0x26` | IF **Ojo Bionico** | relanzado del comandante al disparar | 225 |
| 9 | `+0x27` | IF **Antigrav** | movimiento 6 para todos aunque lleven arma pesada | 226 |
| 10 | `+0x28` | IF **Arma Combinada** | el comandante con el bolter pesado (arma 9) elige al disparar, en el menu del radar, entre el bolter pesado y la pistola de plasma *(antes: modo linea del arma 3)* | 227 |
| 11 | `+0x29` | UM **Bio-Escaner** | icono en el panel superior al empezar el turno del capitulo, antes de elegir marino; permite revelar hasta 3 blips haciendo clic en ellos (el blip pasa a su sprite real); al elegir un marino ya no se puede usar hasta el siguiente turno | 228 |
| 12 | `+0x2A` | UM **Arma Digital** | relanzado del comandante al disparar | 229 |
| 13 | `+0x2B` | UM **Kit Medico** | cura al comandante a vida 6 (se gasta) | 230 |
**Posicion en la ventana de preparacion** (4x2): fila 1 = bit 0, 2, 3, 4 (relanzar A1, Granada, Pistola, Bomba); fila 2 = bit 1 (relanzar A2) y las 3 propias del capitulo en 2a, 3a y 4a posicion. El icono 5 `D4F9` lista solo las que tienen uso activo (`+0x20,+0x22,+0x2B`; el Bio-Escaner se usa desde el panel).
Todo (L) salvo la asignacion por grupo (C). Los efectos exactos de `+0x19` y `+0x1B/+0x44` en partidas reales no se ejecutaron.

## 5. Acorazado 2x2 (L, con datos C)
* Entidad especial `0xABFA` (indice 40, `+9 = 7`, vida `+4 = 3`, `+0x0A = 40`), creada en el inicio de cada mision si `cab[0x1E] != 0` (todas menos M8) en `(cab[0x2B], cab[0x2C])` con orientacion `rand(4)+1` (C: snapshots). Es un blip oculto hasta revelarse.
* Ocupa **(x,y),(x+1,y),(x,y+1),(x+1,y+1)**; `(IY+0x19)` b7 activa el modo 2x2 en `C228/C24F/C277/778B` (cada rutina se aplica a las 4 celdas con desplazamientos `(IY+1C),(IY+1D)`). Su dibujo usa cuatro conjuntos de sprites (`CDF0[7..10]`, celdas `0x78..0x7B`, 1.1) *(P para el reparto exacto de codigos)*.
* Movimiento: el alcance (`C625`) usa **4 direcciones** y comprueba las 4 celdas (`C574`, `(IY+0x13)=4`), PM 4. Ataques: 3 por turno (`+7 = +4` al reiniciar, `7101`): `71B5` fija el arma `+0x0B = 5,6,7` en cada tanda (explosion, linea, un objetivo) y lanza `DB0B` con los 4 desplazamientos `(IY+1C/1D)` (`71EA`); cuerpo a cuerpo `720D` igual. Armadura 4, vida 3 (muere con dano acumulado >= 7 en una resolucion o 3 impactos efectivos: `dano-armadura >= vida` por resolucion, la vida restante persiste).
* Puntuacion: `fila[7][0]` (M1 15, M2 4...). Es el objetivo de M1 y secundaria de M2, M3, M6, M10.

## 6. Correcciones a lo que T006 simplifico/invento (para el portador)
1. **M2**: no hay antidoto: con 1 grupo aparecen 5 infestados visibles (Comandante + 4 Marinos del Caos) lejos de la zona del grupo; con 2-3 grupos no aparecen. Objetivo = puntos de muerte de tipos 4 y 5 (+ k9 = 0).
2. **M3/M5/M12**: el panel es una **entidad tipo 9** (no un "objeto"); M5 tiene **3** paneles y su principal es el objeto portatil ARMA.
3. **M4/M5**: el principal es **haber recogido** el objeto; no se exige devolverlo al dique ni sobrevivir.
4. **M6**: principal = abrir una de 3 puertas con vecino `0x20`; **M10**: destruir el objeto (umbral 2) en (15,1); no hay "retirada".
5. **M7**: umbral de puntuacion 30 con 1 grupo; destruir la fuente borra los 100 falsos blips. **M8/M9/M11** umbrales reales en 2.6.
6. La secundaria **solo puntua tras el evento 10**; los eventos 0-2 son banderas por grupo (no daño); evento 9 puede convertir marinos en Marinos del Caos.
7. Limites y costes de cartas: ver 4 (ordenes <= min(rango,4), equipo <= insignias+4, sin puntos).

## 7. Incertidumbres
* (P) `+0x19` BA y `+0x1B` en partida real; evento 11 `9DF9`; reparto exacto de codigos de celda del Acorazado; armas elegibles por los marinos en el setup (solo defaults en snapshot).
* (L) eventos 0-3, 7-10, 12 no ejecutados completos (los handlers dependen de rutinas de dibujo con HALT); las rutinas de valoracion si estan ejecutadas.
* No se jugo ninguna mision completa; limites de "disparos" de los briefings no reproducibles (umbral = suma de dados).
* Cobertura: el `.skool` de bank0 deja como `DEFB` rutinas ejecutables (`D190-D4F9`, `D4F9-D9ED`, `DA5A-DD3F`...): el reensamblado byte a byte sigue siendo valido, pero para leerlas hay que usar este documento o `sna2skool -s`.

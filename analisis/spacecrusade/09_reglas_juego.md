# 09 - Reglas del juego (turno marino, movimiento, vision, combate, turno alien, puntos)

Resultado de la tarea T002. Todo sale del Z80 original (128K, cara A). Marcas: **(C)** confirmado ejecutando la rutina original en el oraculo
(`herramientas/sc_reglas.py --verificar` compara una implementacion de referencia con el Z80; ver 7), **(O)** observado ejecutando el turno alien
completo en el oraculo (una o pocas muestras, el RNG usa R), **(P)** probable (leido del desensamblado, no ejecutado). Direcciones fijas sin
banco; `bank0:XXXX` = banco 0 en 0xC000. Tablas numericas: `assets/json/reglas_tablas.json` (se regenera con `sc_reglas.py --json`).
Correcciones a 04/05 (confirmadas aqui): la cabecera +0 (0x0F/0x14) **no** es el limite de turnos (ver 2.1 y 6); los puntos por muerte de alien
salen de la columna "grupos=0" de la fila siguiente (3.4).

## 0. Estructuras que usan las reglas
* **Celda** (`0x9EBD + y*40 + x`): bits 0-6 = tile/unidad, bit 7 = marca temporal (casilla alcanzable, visible, objetivo, o *dano pendiente*).
  Clases por `celda & 0x70`: `0x00` suelo (tambien valor 0x00-0x0F), `0x10/0x20` muro/puerta, `0x30` casilla de aterrizaje / marino
  (`0x2F + (grupo-1)*5 + n_marino`), `0x40-0x7F` alien/entidad (`0x40 + indice`). **Transitable por movimiento** = `(celda & 0x7F) < 0x10` (`0xC36B`) **(C)**.
* **Marino** = registro de **17 bytes**, 5 marinos + una copia de trabajo en `grupo+0x3C` (`SELECCIONAR_MARINO bank0:C3CD(A=1..5)`: copia `grupo+0x3C+17*A` -> `grupo+0x3C`;
  `C3F6` la guarda de vuelta) **(C)**. Campos (offset en el registro / `IX+0x3C+off`):

| off | IX+ | significado |
|---|---|---|
| 0,1 | 3C,3D | x, y |
| 2 | 3E | orientacion 1..8 |
| 3 | 3F | **arma** 0..9 (`bank0:E094`) |
| 4 | 40 | **armadura** (2; 3 si el comandante tiene el item `grupo+0x25` b7; `7081`) **(C)** |
| 5 | 41 | b7 = marino vivo/activo |
| 6 | 42 | **vida**: 1 (comandante = marino 1: 6) **(C)** (`76A5`) |
| 7 | 43 | b7 = "muerto" pendiente de retirar (`D3BC`) |
| 8,9 | 44,45 | b7 = efectos de carta/evento de este turno (`D87E`, accion extra de disparo) *(P)* |
| 10 | 46 | **disparos disponibles** (1 por turno; `703E`) **(C)** |
| 11 | 47 | **movimientos disponibles** (1 por turno) **(C)** |
| 12 | 48 | **puntos de movimiento** = `E094[arma*10+8]`: **6**, o **4** para armas 4,5,6; 6 si el grupo tiene el item `grupo+0x27` b7 (`7052-706D`) **(C)** |
| 13 | 49 | b7 = bonus +2 dados pesados en el proximo ataque (Bomba de Fusion) (`CDFA`) *(P)* |
| 14 | 4A | b7 = **todavia en la nave** (sobre la casilla de aterrizaje); se recalcula tras cada movimiento (`CB6A..CB7A`) **(C)** |
| 15 | 4B | celda original bajo el marino (se restaura al moverse) |
| 16 | 4C | b7 = comandante muerto/objetivo del informe *(P)* |

  Registro de grupo (162 B): +0 id, +1 rango, +3 b7 objetivo cumplido / b6 mision ganada, +4 b7 bonus, +5 +1 punto al mejor grupo, +6 insignias (0..4), +0x0C b7 activo, +0x0D b7 presente,
  +0x1E/+0x1F armas "con relanzado" (`CC56`), +0x20..+0x2F **flags de equipo/cartas** (b7), +0x30..+0x39 **10 contadores de puntos**, +0x3C.. marinos.
* **Entidad alien** (15 B, 40 + objetivo `0xABFA`, ver 04 s5): `+5` PM restantes, `+6` acciones de movimiento (1), `+7` ataques (1; Acorazado: = vida),
  `+8` **0 = blip oculto, tipo 1-7 = revelado, 0xFF = libre/muerto**, `+9` tipo real, `+0B` indice de arma (tipos 4/5: sorteo `{3,5,6}`), `+4` **vida** (1; Acorazado 3), `+0C` b7 muerto, `+0E` b7 visible en el mapa.
  Reinicio por turno (`0x7101`) **(C)**: `+6=+7=1`, `+5 = 4` (o la tabla, tabla[tipo][5], si `+0B==0`), Acorazado `+7=+4`.
* **Tabla de aliens** `bank0:E0FF` (6 B por tipo 0..8) **(C valores; semantica C por uso: ver 3)**: `[pes_melee, lig_melee, pes_dist, lig_dist, armadura, movimiento]`:

| tipo | nombre | melee def/atq | distancia def/atq | armadura | PM |
|---|---|---|---|---|---|
| 1 | Gretchin | 0/1 | 0/2 | 0 | 8 |
| 2 | Ork | 0/2 | 0/2 | 1 | 6 |
| 3 | Robagenes | 2/0 | 0/0 (no dispara) | 3 | 8 |
| 4 | Marino del Caos | 0/2 | 0/2 | 2 | 6 |
| 5 | Comandante del Caos | 0/2 | 2/0 | 2 | 6 |
| 6 | Androide | 2/0 | 0/3 | 2 | 4 |
| 7 | Acorazado (2x2, vida 3, entidad `0xABFA`) | 2/2 | 2/0 | 4 | 4 |
| 0 | blip (sin revelar) | - | - | - | 5 |

* **Tabla de armas** `bank0:E094` (10 B por arma 0..9) **(C valores)**: `[pes_melee, lig_melee, pes_dist, lig_dist, ptrA, ptrB, mov, bonus]` (pes = dados pesados, lig = dados ligeros). `ptrA` = patron de objetivos
  (`0x94A4` ninguno, `0x94C4` lineas de vision, `0x94E5` 8 lineas rectas), `ptrB` = efecto (`0x9566` nada, `0xD274` un objetivo, `0xD219` explosion, `0xD244` linea).

| arma | melee pes/lig | dist pes/lig | objetivos | efecto | PM | notas |
|---|---|---|---|---|---|---|
| 0 | 0/2 | 0/0 | - | - | 6 | solo melee (no puede disparar: `CBC0` sale) |
| 1 | 2/0 | 0/2 | LOS | un objetivo | 6 | arma por defecto del comandante |
| 2 | 2/2 | 0/0 | - | - | 6 | solo melee (2+2 dados) |
| 3 | 0/2 | 2/0 | LOS | un objetivo | 6 | |
| 4 | 0/2 | 2/0 | LOS | un objetivo | 4 | pesada |
| 5 | 0/2 | 2/0 | LOS | **explosion** | 4 | pesada: centro = total, 8 vecinas = max. dado pesado |
| 6 | 0/2 | 2/0 | 8 lineas rectas | **linea** | 4 | pesada: dano a todas las celdas de la linea hasta un muro |
| 7,8,9 | 0/2 | 0/2 | LOS | un objetivo | 6 | armas de comandante; con item `+0x21` +1 dado y con `+0x24` melee en 8 direcciones |

  Los nombres de las armas son graficos (no hay texto); no se asigna nombre. Marinos por defecto: armas 1 (comandante), 4, 5, 6, 7.
* **Dados (C)**: dado ligero 0/1/2 con p = 4/6, 1/6, 1/6; dado pesado 0/1/2/3 con p = 3/6, 1/6, 1/6, 1/6 (tipos de dado, no roles: cualquiera puede tirar de uno o de ambos; en melee ambos bandos tiran y se comparan las sumas). **Una tirada suma los valores de *todos* los dados**
  (ligeros y pesados; `0x96D3`) y ademas guarda el maximo de los dados pesados (`9DF4` total, `9DF5` max).

## 1. Turno del marino (bucle `0x6E0E`, grupo `0x6E9E`, marino `bank0:C8xx..`)
```
mision:  turno = 1 (9E08) ; primer_turno = 1 (IY+43)                  ; 6E06
bucle:   para cada grupo g activo en orden BA, IF, UM: turno_grupo(g)  ; 6E0E
         si primer_turno==0: si ningun marino vivo -> fin de mision    ; 76C4 (IY+44)
         si turno >= 40 -> fin de mision ; si no turno++               ; 6E5C (cmp 0x28) (C: constante en el codigo)
         fase_alien() ; primer_turno = 0                               ; 7095, 6E97
turno_grupo: 701F: reinicio de marinos (703E):  disparos=1 ; mover=1 ; flags b7 de +0x44,+0x45,+0x49 = 0 ;
             mov = E094[arma].mov (6 o 4) ; si item +0x27: mov = 6 ; (comandante) si item +0x25: armadura = 3
             el jugador elige iconos hasta pulsar icono 8 (SET (IY+46)) ; 6F10-6F30
```
* El jugador puede actuar con los marinos **en cualquier orden**; cada uno tiene **1 movimiento y 1 disparo/melee** por turno (contadores `+0x47`, `+0x46`, independientes) **(C estructura, P orden libre)**.
* Iconos (handlers de la tabla `0xDD43`, `9EBB`) **(C direcciones)**: 1 `C973` mover, 2 `CBC0` disparar (distancia), 3 `CCB8` cuerpo a cuerpo, 4 `D708` ordenes, 5 `D4F9` equipo, 6 `D152` (puertas/compuerta: marca las 4 vecinas, `IY+3A`), 7 `C7C2` mira/scan, 8 `CF64` fin del turno del grupo.
* **Despliegue (primer turno, `(IY+43)=1`)**: los marinos empiezan sobre su casilla de aterrizaje (`+0x4A` b7=1). **Despues del primer turno un marino que sigue en la nave no puede mover ni disparar**
  (`C973`/`CBC0`: `BIT 7,(IX+4A)` -> "NO EN LA NAVE" o `RET`) y los aliens lo ignoran (`7927`) **(P por lectura; "NO EN LA NAVE" al disparar es C)**.

## 2. Movimiento
### 2.1 Alcance (flood-fill) **(C, `0xC547`, 12 casos aleatorios identicos al Z80)**
```c
/* devuelve las casillas cian: BFS de 8 direcciones (4 si la unidad es 2x2), coste 1 por paso, rango = pm del marino */
alcance(g[40][40], x, y, pm):  dist[(x,y)]=0; cola=[(x,y)]
  mientras cola: (cx,cy)=pop; si dist==pm continuar
     para (dx,dy) en 8 vecinas (ortogonales y diagonales, SIN restriccion de esquinas):
        si dentro del tablero y no visitada y (g[ny][nx] & 0x7F) < 0x10:   /* suelo; muros, puertas cerradas y unidades bloquean */
            dist=dist+1 ; marcar celda (bit7) ; push
```
  La celda origen tambien queda marcada. Las unidades (marinos 0x3x, aliens 0x4x) son **obstaculos** (el codigo las quita del mapa con `C2F4/C228` solo para pintar).
  Unidad 2x2 (Acorazado, `(IY+19)`): comprueba 4 celdas y usa 4 direcciones (`C574`).
* PM = `E094[arma*10+8]` (6 normal; 4 armas pesadas 4,5,6) o 6 con el item `+0x27`; **no hay dados de movimiento**.
### 2.2 Ejecucion **(P)**
Handler de clic `bank0:C9FC`: la celda pulsada debe tener el bit 7 (casilla cian), si no cancela (`D05F`). `+0x47--`. La ruta se reconstruye hacia atras por las distancias (`C5E8`, lista de direcciones 1..8
en `9E7F`) y se anima paso a paso (orientacion `+0x3E`); tras **cada paso** se recalcula la vision (`94B7` + `C29A`, ver 4) y las puertas (`C103`). Al final: `+0x4A` b7 = (la celda destino es la casilla de aterrizaje del grupo);
se guarda la celda original (`+0x4B`) y se escribe el codigo de unidad en el mapa.

## 3. Disparo, cuerpo a cuerpo y dano
### 3.1 Disparo a distancia (icono 2, `bank0:CBC0 -> CC0E`, clic `CFAD`) **(P flujo, C numeros)**
```
requisitos: marino vivo, no en la nave, disparos>0 (+0x46), arma != 0 y != 2, sin MALFUNCIONAMIENTO (+0x2D b7) ni ARMA INTERFERIDA (IY+2E)
objetivos: ptrA(arma): 94C4 = lineas de vision (4.), 94E5 = 8 rectas ; el clic debe caer en una celda marcada (bit7) si no -> cancela
dados:   (def,atq) = E094[arma][2..3]  (+ modificadores CDFA/CE23/CF32: item +0x21 -> +1 dado atq si arma>=7 ; evento: -1 dado)
         (total, max_def) = tirar(def, atq)            ; 95D4 ; relanzar UN dado si el grupo tiene el item de relanzado (+0x1E/+0x1F/+0x26/+0x2A)
efecto:  ptrB(arma):  D274: celda_objetivo = total | 0x80              (dano acumulado en el mapa)
                      D219: celda_objetivo = total|0x80 ; 8 vecinas libres = max_def|0x80
                      D244: desde el marino hacia la celda pulsada, paso (sign dx, sign dy), cada celda hasta un muro = total|0x80
         disparos-- ; D285 -> resolucion de dano (3.3)
```
**El dano a distancia no tiene tirada de defensa del objetivo**: solo resta la armadura.
### 3.2 Cuerpo a cuerpo (icono 3, `CCB8 -> CD80`) **(P flujo, C numeros)**
Objetivos: las 4 vecinas ortogonales (las 8 si el grupo tiene el item `+0x24` y el arma es >= 7; `CD25-CD49`). Dados del atacante = `E094[arma][0..1]`. El clic en una celda con unidad llama a:
```
atacante_total = total (9DF4)                                   ; CDFA/95D4
defensor (alien: bank0:CE45 ; marino amigo: CEAE): tira sus dados melee = tabla[tipo][0..1] (alien) o E094[arma][0..1] (marino)
dif = atacante_total - defensor_total
dif > 0 : celda del defensor = dif | 0x80 ; dif < 0 : celda del ATACANTE = (-dif) | 0x80 ; dif == 0: nada
SET (IY+2D) -> D285 : el dano de melee IGNORA la armadura
```
### 3.3 Resolucion de dano (`bank0:D285 -> D2BE`, todas las unidades) **(C, aliens `D42C` y marinos `D370`)**
```c
/* dano = celda & 0x7F cuando celda & 0x80 ; ignora_armadura = (IY+2D) */
alien : arm = ignora ? 0 : tabla[tipo].armadura ; a = arm - dano ; si a>=0: nada (absorbido)
        a += vida ; si a>=1: vida = a (herido) ; si no: muerto, sobrante = -a ; (+0C b7 = 1)
marino: arm = ignora ? 0 : armadura(+0x40) ; idem con vida(+0x42) ; muerto -> (+0x43) b7 = 1
```
En terminos simples: muere si `dano - armadura >= vida`. Marino normal: armadura 2, vida 1 -> muere con dano >= 3; comandante: vida 6 -> muere con dano >= 8 (3 con el item +0x25: 9).
Gretchin muere con dano >= 1, Ork 2, Robagenes 4, Marino/Comandante Caos/Androide 3, Acorazado 7 acumulable (vida 3, armadura 4). **(C: 7 tipos x 12 danos, flag armadura aplicada/ignorada)**.
Tras el dano: `D477` retira el alien (`+8=0xFF`, celda restaurada) y suma puntos (3.4); `D3BC` retira el marino (`+0x41` b7=0), suma `cab[0x38]` (0 en las 12 misiones) y, si era el comandante, activa el aviso "nuevo Sargento".
### 3.4 Puntos por muerte **(C)**
`contador[tipo-1] += cab[9 + 4*(tipo-1)]` (`D477`; tipo 8 no puntua): es la **columna "grupos=0" de la fila del tipo siguiente** de la tabla de la cabecera (04 s4).
M1: Gretchin 2, Ork 2, Robagenes 6, Marino Caos 3, Comandante 4, Androide 6, Acorazado 15. Las 12 misiones en `reglas_tablas.json` (`puntos_por_muerte_tipo_1_7`). (La columna g0 de la fila 1 = 20, etc. no se usa; es posible que el original pretendiera otra indexacion: el codigo hace esto.)

## 4. Linea de vision y revelado **(C)**
```c
/* 0x94C4: desde (ox,oy) -- la celda origen se pone a 0 antes -- se lanza un rayo Bresenham a cada una de las 160 celdas del borde del tablero (40x40) */
visita(x,y): fuera -> parar ; k = celda & 0x70 ;
     k==0x00 : marcar (bit7) y seguir ;  k==0x10 o 0x20 (muro/puerta) : parar SIN marcar ;  otro (unidad, casilla 0x3x) : marcar y parar
bresenham: mayor = max(|dx|,|dy|), menor = min ; err = menor>>1 ; repetir mayor veces: err += menor ; si err >= mayor {err -= mayor; paso diagonal} sino paso en eje mayor
```
**Rango ilimitado** (solo lo corta un muro/puerta cerrada o una unidad). `sc_reglas.py: linea_de_vision` es identica al Z80 en 12 posiciones aleatorias. `94E5` (arma 6) marca 8 rectas hasta un muro.
**Revelado** (`bank0:C29A`, tras cada paso de marino y al final del turno, `94B7` lanza los rayos de los marinos vivos fuera de la nave): un alien oculto (`+8==0`) cuya celda esta marcada pasa a `+8 = tipo`
(sfx 4); si su tipo es 8 (falso blip / "fuente radiactiva" de M7) **desaparece** (`+8=0xFF`) **(P por lectura; revelado concreto no ejecutado)**. Escaner de nodriza (`9501`, mensaje "ESCAN DE NODRIZA") muestra blips a distancia (`+0E` b7) segun
`((|dx|+|dy|) - 0x5F)>>1` *(P)*.

## 5. Turno alien (`0x7095`) **(C estructura; O comportamiento)**
```
fase_alien():                                                       ; 7095
  [primer_turno]: crear alien (781A) en las primeras cab[0] ranuras de entidad que esten libres (+8 bit7)       ; 7149 (C: en M1 solo 3 de 15, las 12 primeras son puertas)
  para cada entidad: reinicio (6=7=1, PM)                                                                        ; 7101 (C)
  94A4 ; evento aleatorio (sec. 5.4)                                                                             ; 9490
  si primer_turno: volver
  ventana de aparicion = cab[2..5]  (x0,y0,w,h)                                                                  ; 70AC
  4 pasadas: cada blip (+8==0) con +6>0 actua (7278)                                                              ; 7239
  melee de todos (DC4A) ; disparo de todos (DB0B / 71A2: Acorazado en 3 tandas con las armas 5,6,7)              ; 720D, 71A2
  4 pasadas: cada alien revelado (+8 1..7) con +6>0 actua (7282)                                                   ; 7255
  melee de todos ; disparo de todos                                                                              ; 720D, 71A2
  refuerzos: hasta cab[1] aliens nuevos (blips) en celdas libres al azar (cella&0xF0==0) de la ventana, con stock  ; 70D6, 7133 -> 781A
```
### 5.1 Movimiento del alien (`728E`) **(O: 3 pruebas; P detalle)**
Solo actuan los visibles (`+0E` b7) con `tipo < 8`, `+6>0` y **al menos un marino "valido"** (vivo, no en la nave tras el primer turno). Se calcula el flood-fill del alien con **rango 12** (igual que 2.1); el objetivo es la celda alcanzable
**adyacente (8 vecinas) a un marino** con menor distancia (`7458/7495`); si no hay ninguna, hasta 20 intentos de celda aleatoria a +-PM/2 que sea alcanzable. Camina `min(PM, longitud)` pasos por la ruta (un paso consume 1 PM); si es un **blip** y ve a un marino
(`7443`) se **revela** (`C2C1`) y su PM pasa a tabla[tipo][5] (suma la diferencia con 5) y gana otra accion.
Prueba (oraculo): Ork a 2 y 5 celdas de un comandante: se coloca adyacente (pasos 1 y 4), `+6=0`, y ataca en melee ese mismo turno **(O)**.
### 5.2 Ataque cuerpo a cuerpo del alien (`DC4A`) **(O + P)**
Condiciones: visible, hay marinos, revelado (`1..7`), `+7>0`, `tabla[tipo][0..1]` no ambos cero. Marca las **4 vecinas ortogonales**, elige un marino **al azar** (`DC2C`: hasta 10 sorteos de grupo/marino activo; vale si su celda esta marcada), tira sus dados melee y compara con los dados melee del marino (`CEAE`): igual que 3.2 pero con `SET (IY+2D)` (armadura ignorada). `+7--`.
Observado: comandante (arma 1: melee 2 dados pesados) mata a un Ork que le ataca; un Ork herido al comandante (vida 6 -> 5).
### 5.3 Disparo del alien (`DB0B`) y eleccion de objetivo **(L: desensamblado completo de `DB0B-DC4A`, `71A2-71EA`, `8EF5`, `D219-D274`, `94E5`, `781A`; no ejecutado en el oraculo)**
* **Una llamada por alien y pasada** (`778B` recorre las 40 entidades y luego el Acorazado). Condiciones: visible, hay marino valido (`7908`), revelado `1..7`, `+7 > 0`. Una accion (`+7`, = 1 al reiniciar `7101`) se gasta en melee **o** disparo, y solo si el ataque se realiza (`DEC (IX+7)` tras encontrar blanco).
* **Arma (`+0B`)**: solo los tipos 4 y 5; en `781A` `+0B = {3,5,6,0,0,0}[rand(6)]` (el evento 9 conserva el arma del marino). Con arma, los dados son los de distancia de `E094[arma]` (`byte 2` defensa, `byte 3` ataque; las armas 3/5/6 = 2 de defensa, 0 de ataque; sin distancia = no dispara), el patron de vision `E094+4` (arma 6 = `94E5`, 8 rectas hasta un muro; el resto `94C4`) y el efecto `E094+6` (5 = `D219` explosion, 6 = `D244` linea, resto/0 = `D274` una celda). Sin arma: dados `E0FF[tipo][2..3]` y `D274`.
* **Linea (`D244`)**: avanza desde el origen con el **signo** de dx y dy hasta un muro, sin exigir que el blanco este alineado. Explosion (`D219`): centro = total, 8 vecinas = dado maximo de defensa.
* **Eleccion de blanco (`DC2C`)**: hasta **10** sorteos de `8EF5` (grupo activo al azar + marino `rand(5)+1`, reintentando si no vale: uniforme entre los marinos validos); el marino vale si esta vivo, fuera de la nave **y su grupo no tiene `+0x2C` b7 (carta DEFENSA)**, y si su celda esta marcada (visible/adyacente). Con 10 fallos no hay ataque y no se gasta la accion. Con varios grupos no hay preferencia por cercania ni por grupo: es azar uniforme sobre los validos que el alien ve. La carta DEFENSA protege tambien del melee y de los disparos del alien.
* **Acorazado (`71B5/71EA`)**: la pasada generica lo salta (`+7 = 0`); despues hace una **tanda** por ataque que le quede (`+7`, max 3) con las armas 5, 6, 7. Cada tanda llama a `DB0B` con `+7 = 1` desde los origenes `(x+1,y)`, `(x+1,y+1)`, `(x,y+1)` **en ese orden** (la celda `(x,y)` nunca es origen); el primero con blanco dispara una vez y los demas retornan; la tanda se gasta aunque ninguno vea blanco. Melee (`720D`): un `DC4A` desde cada celda `(0,0),(1,0),(1,1),(0,1)`, 1 ataque cada uno.
### 5.4 Eventos **(C estructura / P efectos)**: ver 05 s4 y 04 s8 (13 eventos; contador 1 la primera vez y 3 despues; solo se ejecutan cuando el contador llega a 0, de modo que muchos sorteos no hacen nada).
### 5.5 Reglas del Acorazado y objetivos
Entidad `0xABFA` (2x2, solo si `cab` lo pide: `716A`): sus 3 ataques por turno usan las armas 5 (explosion), 6 (linea) y 7 (`71B5-71E9`) **(P)**. Objeto del objetivo: dano minimo `cab[0x35]`: `D332` exige `dano > cab[0x35]` (M7 1, M10 2, M11 1, M12 2; resto 0) y entonces suma `cab[0x36]` puntos (`9E3C`) y llama a la rutina propia de la mision `(A7A8)` **(P)**.

## 6. Fin de mision, puntos y rangos
* **Limite de turnos = 40** para todas las misiones: `6E5C: LD A,(9E08); CP 0x28; RET NC` (el aviso "TURNOS RESTANTES" muestra `40 - turno`) **(C constante)**. La cabecera +0 (15/20) es el nº de ranuras de entidad con las que se intenta la aparicion inicial.
* Fin tambien si no queda ningun marino (`76C4` -> `(IY+44)`), o si se pulsa el icono 8 sin ningun marino fuera de la nave (informe de derrota) **(C visual, P codigo)**.
* **Puntuacion de un grupo** (`0x9421`) **(C, 10 casos aleatorios)**:
  `puntos = suma(10 contadores grupo+0x30..0x39) + supervivientes * cab[0x37] + grupo[+5] + (30 si grupo+3 b7: objetivo cumplido) + (valor de la rutina de bonus `cab[0x67]` si grupo+4 b7)`
  con `supervivientes` = marinos del grupo vivos (`791D`), `cab[0x37]` = 2 (M1,2,6,8,10,11), 1 (3,4,5,9,12), 0 (M7). Los 10 contadores acumulan los puntos de muerte (3.4) por tipo (idx 0..6), `cab[0x36]` al destruir el objetivo (idx 7) y `cab[0x38]` por baja (idx 9).
* **Evaluacion** (`0x68EB-0x69B0`): se calcula por grupo el valor de la rutina de objetivo `cab[0x65]` (`6CD2`; M1: puntos de muertes de Acorazado; M2: c3+c4+c9; M3/M5/M12: c8; M7/M8/M10/M11: variantes sobre los contadores, `bank0:DA5A-DAFE`) y el bonus `cab[0x67]`:
  gana el **primer** grupo cuyo valor sea maximo (>=1) -> `grupo+3` b7 (objetivo cumplido, +30); igual para `grupo+4` b7 (bonus). `BC = cab[0x75]` (**puntos minimos: 80 en M1-6, 100 en M7-12**) subido a la mejor puntuacion; el grupo cuya puntuacion es igual a `BC` (>= minimo)
  gana la mision (`grupo+3` b6) y `grupo+5 = 1`. Mision "ganada" = puntos >= minimo **y** puntuacion maxima entre los grupos.
* **Informe** (`0x6B4B`, tabla `0x6C81`): tramos de puntos -> texto de `bank3:CDB6` e insignias: **>=81: texto 5, +3**; **>=61: texto 4, +2**; **>=51: texto 3, +1**; **>=31: texto 2, +1**; **>=20: texto 1, insignias = 0**; **<20: texto 0, insignias = 0** (insignias 0..4). Si no se cumplio el objetivo: texto 6/7/8 segun puntos (<20 / >=20 / >=61).
  Ganar la mision sube el rango en 1 (Sargento -> Teniente Junior -> Teniente Senior -> Capitan Junior -> Capitan Senior); **Capitan Supremo** solo si ya es Capitan Senior y se han ganado las 12 misiones (mascara `+7/+8`) (`6BFF`, texto 12) **(P)**.
  Comandante muerto: texto 11 y nuevo Sargento; muerte "como un heroe": texto 10.

## 7. Verificacion y limites
* `herramientas/sc_reglas.py <carga> <analisis> --verificar` ejecuta en el oraculo (PySys): movimiento `C547` (12 casos), vision `94C4` (12), dano alien `D42C` (84 + 32 melee), dano marino `D370` (24), puntos de muerte `D477` (8 tipos),
  puntuacion `9421` (10 casos aleatorios), aparicion inicial `7149`: **todo coincide con las implementaciones de referencia del propio script** (`herramientas/verificar_reglas.sh`).
* Turno alien: ejecutado completo (`7095`) con interrupciones activadas y fuego pulsado cada 10 fotogramas (`herramientas/sc_turno_alien.py`, ~15 s por caso; recetas en 8). Solo 3 muestras, la politica de objetivo y el disparo (`DB0B`) se obtuvieron por **lectura completa** del desensamblado (5.3), sin ejecutarlos en el oraculo.
* **No analizado / (P)**: efectos exactos de las 13 cartas de equipo (flags `grupo+0x20..0x2F`) y de los 13 eventos, rutinas propias de las 12 misiones (puertas, escombros, huevos, compuertas, objetivo destruido), reglas de la nave del Acorazado, revelado de blips en juego real, escaner, formula del codigo de grabacion, politica del Z80 al tener varios grupos.

## 8. Recetas del oraculo (para repetir/ampliar)
* Cargar `work/juego_m1.z80` en `PySys`, `s.call(addr, bank=0, DE=y*256+x, IX=0xA7BC, IY=0x9DBF)` ejecuta una rutina aislada **con interrupciones desactivadas** (los `HALT` se saltan).
* Para ejecutar **rutinas largas con espera de entrada** (turno alien): poner `JR $` en `0x60F0`, apilar `0x60F0`, `reg[24]=0x7095`, `reg[26]=1` y llamar `s.frames(1, ['0'])` alternando fuego; marino desplegado = `+0x4A` b7 = 0, celda `0x30`, `(IY+43)=0`.
* Marino cargado en la copia de trabajo: `call(0xC3CD, A=k, IX=grupo)`; guardar: `call(0xC3F6)`.

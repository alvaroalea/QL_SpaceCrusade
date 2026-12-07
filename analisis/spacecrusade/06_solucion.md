# 06 - Solucion / camino del juego

Space Crusade es un juego tactico por turnos (no una aventura): no hay un camino unico. Lo que **si esta verificado** son los objetivos, los textos y el numero de aliens por mision; las estrategias de juego son orientativas y **no se han verificado jugando** (el turno de aliens no se ha podido alcanzar con el bot; ver 05 §7). Todo el texto original (español) esta en `assets/json/textos.json` (`briefings_bank3_D214_comprimido`).

## Estructura de la campana (confirmada)
* 3 grupos (capitulos) de marinos con rango propio (1 Sargento, 2 Teniente Junior, 3 Teniente Senior, 4 Capitan Junior, 5 Capitan Senior, 6 **Capitan Supremo**); se puede jugar con 1, 2 o 3 grupos (**mas grupos = mas aliens**, tabla 04 §4).
* 12 misiones libres (se elige cualquiera desde "Selecciona Mision"). El resultado (informe de fin de mision, 13 textos) concede 0-3 **insignias de honor** segun puntos y logro del objetivo; si muere el comandante, el siguiente es **Sargento**; completar todos los objetivos principales da **Capitan Supremo**.
* Persistencia entre sesiones: "Cod. Grab. Grupo" (clave de 8 hex) o grabar en disco/cinta (LOAD/SAVE en el menu del capitulo).

## Misiones (objetivo, objeto especial, aliens con 1 grupo [tipos 1..8])
| M | Titulo | Objetivo principal (briefing) | Objeto especial | Aliens (1 grupo) |
|---|---|---|---|---|
| 1 | Buscar y Destruir | destruir al **Acorazado**; pasillos bloqueados con **escombros** (se despejan con 1+ disparos); minimo **80 puntos** (C: texto) | ESCOMBROS | 14,8,1,4,1,1,1,0 |
| 2 | Eliminar y Sobrevivir | eliminar todos los aliens y a los marinos de **otro grupo** (solo hay un antidoto); con 1 grupo: los 5 Marinos del Caos infestados | - | 14,8,1,0,0,4,1,0 |
| 3 | Desactivar nave alien | destruir el **panel de control** en la sala de maquinas (2+ disparos) | PANEL | 28,16,1,4,1,4,1,0 |
| 4 | Localizar y Rescatar | recuperar el **recipiente del cerebro** y devolverlo al dique | RECIP. CEREBRO | 28,16,1,4,1,4,1,0 |
| 5 | Localizar y Recuperar | recuperar el **arma experimental** y llevarla al dique | ARMA | 28,16,1,4,1,4,1,0 |
| 6 | Liquidar y Retirarse | abrir una de las 3 **compuertas exteriores** y retirarse del vacio | (compuertas) | 28,16,1,4,1,4,1,0 |
| 7 | Detencion | destruir tantos aliens como sea posible (1 grupo: >= 15); **fuente radiactiva** falsea el escaner | RADIACTIVO | 28,16,1,4,1,4,1,100 |
| 8 | Exterminar | eliminar a los **Robagenes** (1 grupo: >= 10) | - | 14,8,32,3,2,3,0,0 |
| 9 | Localizar y Exterminar | localizar la **incubadora** y destruir los **huevos** (1 grupo: todos; 1+ disparo) | HUEVOS | 14,0,32,3,2,0,1,0 |
| 10 | Sabotaje y Retirada | abrir un agujero en el **punto debil del casco** (3+ disparos) y retirarse del vacio | PUNTO DEBIL | 14,8,3,7,3,3,1,0 |
| 11 | Destruir nave alien | activar la **autodestruccion**: panel de la sala de control (2+ disparos) | PANEL / ENERGIA NUCLEAR | 28,16,0,4,1,3,1,0 |
| 12 | Destruir Cubo de Caos | destruir el **Cubo del Caos** (3+ disparos) antes de que abra el reino del Caos | CUBO DEL CAOS | 28,16,32,4,1,3,1,0 |
(Los nombres de tipo de alien son *probables*: 1 Gretchin, 2 Ork, 3 Robagenes, 4 Marino del Caos, 5 Comandante del Caos, 6 Androide, 7 Acorazado; las posiciones de las zonas de aterrizaje y de los objetivos estan en `assets/json/misiones/mision_NN.json` y se ven en `assets/graficos/pantallas/mapa_mision_NN.png` y `juego_mNN.png`.)

* **Misiones secundarias** (el juego imprime "MISION SECUNDARIA:" `bank3:C176`; textos en `textos.json` -> `cadenas_bank3_C000_CDB5`): destruir el Androide solitario (M1), el Acorazado, 5 Marinos del Caos infestados, el panel de control de motores, Acorazado + Androide, la fuente radiactiva (2+ disparos), el paquete de energia nuclear (2+ disparos), matar Robagenes adultos (>=10 con 1 grupo), 3 Androides infestados por un virus que no deben salir de la nave, activar la autodestruccion (panel, 2+ disparos). *(asignacion **confirmada** con el puntero `A7A4` de cada cabecera, ver tabla)*

| M | Mision secundaria (texto de la cabecera) |
|---|---|
| 1 | Androide solitario |
| 2 | Acorazado |
| 3 | Acorazado |
| 4 | 5 Marinos del Caos infestados |
| 5 | panel de control de motores |
| 6 | Acorazado y un Androide |
| 7 | fuente radiactiva (2+ disparos) |
| 8 | paquete de energia nuclear (2+ disparos) |
| 9 | Robagenes adultos (>=10 con 1 grupo) |
| 10 | Acorazado |
| 11 | 3 Androides infestados (no deben salir de la nave) |
| 12 | autodestruccion (panel de control, 2+ disparos) |

## Reglas generales de partida (confirmado / probable)
* Despliegue: los 5 marinos de cada grupo empiezan sobre las casillas de la **rampa de aterrizaje** (casillas rojas / amarillas / cian segun el grupo); **no pueden disparar hasta salir de la nave** (C).
* Turno de marino: seleccionar marino -> mover (casillas cian alcanzables, C) -> disparar/cuerpo a cuerpo (icono 2/3/7) -> equipo/ordenes (iconos 4/5). Al terminar los marinos actuan los aliens y se roba **evento de alien** (13 eventos, 05 §4).
* Dados: ver 05 §3 y 07 (distribucion verificada).

## Trucos / hallazgos utiles (verificados)
* El texto del briefing de la mision se ve antes de empezar; "Pulsa fuego" y START (dos veces).
* Salir con un marino de la rampa en el primer turno evita el fallo inmediato por abandonar (icono 8) y habilita los disparos.
* No hay vidas ni continues: el progreso es el rango/insignias del grupo (codigo de grabacion).

## Estado de verificacion
Verificado en el simulador: flujo de menus, lista y textos de las 12 misiones, arranque de las 12 misiones (capturas `juego_mNN.png`), movimiento de un marino fuera de la rampa, dados. **No verificado**: resolucion de combates completos, turno de aliens, condiciones exactas de victoria/derrota por mision, formulas de puntos (80 puntos en M1 = valor del briefing), "TURNOS RESTANTES" (limite de turnos).

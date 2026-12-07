# Informe: manual `ref/SpaceCrusade(MULTI-LANG).pdf` frente al port QL

Fecha: 2026-12-05. Fuente: el manual (partes inglesa y francesa; la francesa es traducción de la inglesa y no se ha usado) contrastado con `src/logic/*`, `src/app/*`, `analisis/spacecrusade/09..13` y `doc/notas.md`.

**Método y límites.** Lectura estática de manual y código. No se ha ejecutado ni probado nada (el proyecto ya está compilado y el usuario prueba por su cuenta). Cada punto indica su certeza:
**[V]** verificado leyendo el código, **[A]** tomado de los informes de `analisis/`, **[?]** a confirmar jugando.
Idea clave: el port no sigue el manual sino el **código Z80 del Spectrum** (reglas de `09_reglas_juego.md`), así que casi todas las diferencias son entre el manual y el juego original, más algunas decisiones propias del usuario.

> **NOTA (conocida, no es un fallo).** Las órdenes de equipo de Imperial Fists (amarillos) y Ultramarines (azules/cian) están intercambiadas respecto al manual.
> Manual: IF = Arma pesada, Por secciones, Fuego, Movimiento. UM = Fuego, Movimiento, Cuerpo a cuerpo, Por secciones.
> Port (`ORD_DECK` en `sc_juego.c:29`): IF = Fuego, Movimiento, Cuerpo a cuerpo, Secciones. UM = Fuego, Movimiento, Secciones, Arma pesada.
> Las cartas de **equipo** de ambos capítulos sí coinciden con el manual.

---

## 1. Mecánicas ya aplicadas (coinciden con el manual)

| Área | Manual | Port |
|---|---|---|
| Estructura | 3 jugadores marinos + alien por IA; orden BA → IF → UM; luego evento y turno alien | Igual [A] |
| Turno de marino | 1 mover + 1 disparar/melee por marino, en cualquier orden | `disparos=1`, `movs=1` [V] |
| Movimiento | 6 casillas (comandante y bolter), 4 con arma pesada, 8 direcciones, Suspensores = 6 | `sc_armas[].mov`, Antigrav = 6 [V] |
| Puertas | Se abren pegado a ellas o al pasar; no cuenta como movimiento; no se cierran | Igual (`sc_abrir_puerta`, `sc_mover_puertas`) [V] |
| Escáner | 1 vez por turno y equipo; los blips solo salen si no están a la vista | Igual (radio 11 por decisión del usuario) |
| Línea de visión | De centro a centro, sin alcance máximo; unidades solo bloquean el disparo, no el revelado | Bresenham a 160 celdas [A] |
| Impacto | Total de dados > armadura; pierde 1 vida por punto de diferencia | `dano − armadura >= vida` [A] |
| Tabla de aliens | Armadura/movimiento/dados de Gretchin, Ork, Androide, Marino y Comandante del Caos, Robagenes (Soulsucker), Acorazado | Coinciden todas las filas (salvo Marino del Caos con arma pesada, ver 2.7) [V] |
| Armas pesadas | Lanzamisiles: centro = suma, vecinas = dado mayor, no cruza paredes | `arma 5` explosión [V] |
| Cuerpo a cuerpo | 4 casillas ortogonales, gana el mayor, pierde la diferencia, sin armadura | `sc_melee_ex`, daño ignora armadura [V] |
| Relanzado de dados | Elegir el dado o cancelar | Panel de dados interactivo [A] |
| Acorazado | 2x2, no diagonal, 3 vidas, armadura 4, 3 ataques, pierde armas al perder vida | `attack = vida` [V] |
| Refuerzos | Al final del turno alien, según misión | `sc_ia_aparecer` [V] |
| Nave de aterrizaje | Marino en la nave tras el 1.er turno queda fuera de juego; aliens no entran | `en_nave`, `sc_rampa` [V] |
| Misiones | 12 misiones, +30 puntos por la principal, secundaria solo si la anuncia el evento, puntos mínimos 80/100 | Hecho (T017) [A] |
| Eventos | Los 13 eventos existen y casi todos hacen lo que dice el manual (ver 2.8) | Hecho [V] |
| Rangos y campaña | 6 rangos; órdenes = min(rango, 4); equipo = 4 + insignias (máx. 8); canje de 4 insignias por rango (solo hasta Capitán Primus); Capitán Supremo con las 12 principales; comandante con 6 vidas | `sc_cartas_limites`, `sc_ascender`, `sc_resultado_calcular` [V] |
| Código de grupo | Guardar/cargar el grupo con código | `sc_codigo` (11 dígitos originales + 21 ampliados) [A] |
| Cartas de equipo | Todas las del manual: Brazo biónico, Granada cegadora, Espada de asalto, Bomba de fusión, Pistola bolter, Targeter, Campo de fuerza, Suspensores, Arma combinada, Ojo biónico, Bio-escáner, Arma digital, Kit médico | Las 14 cartas implementadas |
| Órdenes | Fuego, Mover, Granada de fotones, Cuerpo a cuerpo, Por secciones, Arma pesada; una por turno, al inicio, una vez por partida | `sc_usar_orden` [V] |
| Setup | Arma del comandante (3 opciones), cartas, armas de los 4 marinos | `app_cartas.c` [V] |
| Interfaz | Teclas 1-5, doble clic centra, botón 3D, panel de dados, turnos restantes (40 − turno), calavera al morir, informe de misión, estado del grupo, abandonar misión | Hecho [A] |

---

## 2. Reglas implementadas de forma distinta al manual

### 2.1 Armas pesadas: asalto y plasma — **RESUELTO (2026-12-06, decisión del usuario)**
- **Plasma** (arma 4, y la pistola de plasma de la Arma combinada): dispara en cualquiera de las 8 direcciones y **la misma tirada** se aplica a todos los objetivos de la línea (aliens, objetos y marinos) hasta el siguiente muro o puerta cerrada, aunque no sean visibles (`sc_linea_dano`).
- **Cañón de asalto** (gatling, arma 6): la tirada se reparte. Se dispara a un alien visible; si la tirada alcanza su defensa (armadura + vida actual) muere y lo que sobra queda como **resto**; el panel muestra «VOLVER A DISPARAR: n» y se puede pulsar otro alien visible al que alcance el resto (muere y se descuenta), sin gastar otra acción, hasta llegar a 0, hasta que no quede ningún alien alcanzable, o hasta elegir otro marino (`sc_gatling_resto`, `sc_gatling_cancelar`; `SC_E_RESTO` si el resto no basta). Si la tirada no alcanza al primero, se aplica como daño normal y no hay resto.
- Los aliens (Marino/Comandante del Caos con arma 6) siguen disparando en línea como en el original (`sc_ia.c`). Tests: `tests/test_t017.c` (`t_pesadas`). Sin probar jugando ni en QL real.

### 2.2 Movimiento y ataque entre marinos de distinto capítulo — **RESUELTO (2026-12-06, decisión del usuario)**
Se atraviesa solo a los marinos del propio capítulo (`sc_alcance` con `rampa & 2`); los de otro capítulo bloquean el paso. Los marinos de otro capítulo se pueden atacar: cuerpo a cuerpo (`sc_melee_ex`: tirada de melee de ambos, la diferencia daña al perdedor, sin armadura) y disparo directo; no se puede apuntar a un marino del propio capítulo (el fuego en línea o explosión sí daña a cualquiera). Las puertas cerradas siguen contando como paso libre. Sin probar jugando.

### 2.3 Equipo
| Carta | Manual | Port |
|---|---|---|
| Espada de asalto (Close Assault Blades) | Ataque diagonal; el rival tira **1 dado menos** | Ataque en 8 direcciones (arma ≥7) pero **sin** el −1 dado [V] |
| Bomba de fusión (Melta) | +2 dados pesados **solo en cuerpo a cuerpo** | Igual que el manual: +2 dados pesados en **cada cuerpo a cuerpo**, tanto al atacar como al defender (fase alien incluida), sin gastarse, hasta el fin del turno; no afecta a los disparos (`bomba` en `sc_mrt`, `tirada_marino` y `sc_ia.c`). El panel de estado muestra el icono 221 junto al nombre y el arma [V] |
| Pistola bolter | +1 dado ligero **en cuerpo a cuerpo** para marinos con bolter | +1 dado ligero en **cualquier tirada** y solo para el **arma 1**; los bolters que reparte la armería son arma 7 [V]. Efecto práctico dudoso [?] |
| Arma digital (UM) | Relanza un dado al disparar **o en cuerpo a cuerpo** | Solo al disparar; en melee solo relanza el Brazo biónico [V] |
| Granada cegadora | Solo al final del turno propio | Se puede usar en cualquier momento (el efecto, hasta el inicio del siguiente turno, es el mismo) [V] |

### 2.4 Armas del setup [A, V]
Manual: cada grupo lleva obligatoriamente **un arma pesada y un bolter**; los otros dos, a elegir. Port: **RESUELTO (2026-12-06)** la armería no deja salir (flecha ni Intro, suena el error) hasta que cada uno de los 4 marinos tiene un arma; el botón derecho/Esc sigue volviendo a la ventana de equipo. Sigue sin imponerse "al menos un pesado y un bolter" (a confirmar).

### 2.5 Puntuación y final de misión
- Manual: los marinos eliminados **restan puntos** (más si llevaban arma pesada o era el comandante). Port: no resta nada (en las 12 misiones `cab[0x38] = 0`, igual que el original) [A].
- ~~Manual: los marinos que queden fuera se dan por eliminados.~~ **RESUELTO (2026-12-06, decisión del usuario).** `sc_resultado_calcular` da por muertos (`marino_baja`) a todo marino vivo que no esté en la nave en ese momento, también al abandonar o al llegar al turno 40. Así `supervivientes()` y los puntos solo cuentan a los que han vuelto; un comandante dado por muerto activa `cmd_muerto` (rango 1) [V].
- ~~Manual: aunque se cumpla el objetivo hay que volver a la nave.~~ **RESUELTO (2026-12-06, decisión del usuario).** `sc_comprobar_fin` ya no cierra al cumplir el objetivo: la misión acaba cuando, pasado el primer turno, **no queda ningún comandante en el tablero** (muertos o en la lanzadera), o con 0 marinos, abandono o turno 40. Cumplir el objetivo sigue puntuando en el cálculo final. Tests: `tests/test_juego.c` (escenario M1). Diferencia que queda con el manual: no hay "última vuelta" propia tras el turno 40; ahí los que siguen fuera mueren sin más (ver 3.6) [V].
- ~~Manual: si muere el comandante, el siguiente juego empieza de Sargento y pierde las insignias.~~ **RESUELTO (2026-12-06).** Con `cmd_muerto`: rango 1, `insignias = 0`, `ascenso = 0` y `sc_res[g].insignias = 0` (informe) [V].

### 2.6 Misiones: el port sigue el Z80, no el texto del manual [A: `11_misiones_cartas.md` §6]
- **M2**: manual = eliminar marinos de otros capítulos (antídoto para uno solo); con un jugador, los 5 Marinos del Caos infectados. Port = puntos de muerte de tipos 4/5; con 2-3 grupos no aparecen infectados. El melee contra un marino amigo/rival se rechaza (`SC_E_OBJETIVO` en `sc_melee_ex`), así que el cuerpo a cuerpo entre jugadores no existe [V].
- ~~**M4 y M5** (cerebro y arma experimental): manual = devolver el objeto a la nave.~~ **RESUELTO (2026-12-06).** `sc_valor_obj` (`portador`) exige un marino **vivo, con el objeto y en la nave**; con la regla de fin de 2.5 hay que volver para acabar [V].
- **M6 y M10** (escotilla y casco): manual = abrir/perforar y **volver a la nave** antes de que se extienda el vacío. Port = el objetivo sigue siendo abrir una compuerta / destruir el objeto; la vuelta a la nave ya se exige por la regla general de fin (2.5), pero **sigue pendiente** comprobar si existe el vacío que se extiende (no revisado) [?].
- Umbrales de daño de los objetos: coinciden con el manual (el código exige daño **mayor** que `cab[0x35]`, es decir ≥2 en M3/M11, ≥3 en M10/M12).

### 2.7 Aliens
- ~~**Marino del Caos con arma pesada**: movimiento 4 (6 con bolter).~~ **RESUELTO (2026-12-06)**: `sc_alien_mov` da 4 PM si su arma (+0B) es 3..6 y 6 si lleva bolter; el Comandante del Caos no cambia [V].
- **Refuerzos**: manual = no aparecen en casillas visibles para un marino. Port: ventana de la misión, a **6 o más casillas** (Chebyshev) de cualquier marino, sin comprobar la línea de visión (`cerca_de_marino`) [V].
- **Androide suicida (evento 13)**: manual = "cualquier androide puede autodestruirse tras moverse". Revisado el Z80 (`8BF3`, `8C11`): marca al **primer androide revelado** (`oculta == 6`) y estalla al final de la fase alien (2 dados pesados, centro = total, 8 vecinas = dado máximo, muere). El original **no limita** el evento a una vez por misión (solo el contador 1 y luego cada 3.º); el port sí lo limitaba: **corregido** (`and_usado` ya no bloquea). Sigue sin mostrar los dados en pantalla (3.3) [V].

### 2.8 Eventos
- El manual dice que **antes de cada turno alien se juega un evento**. Port (como el original): se sortea 1 de 13 con contadores; el primer sorteo de un evento actúa y luego solo cada 3.º, así que muchos turnos pasan **sin evento** [A].
- **Evento 11 "Weapons Jammed"**: manual = armas pesadas **y bolter pesado**. Port: solo armas 3-6; el bolter pesado del comandante (arma 9) no se bloquea [V].
- **Evento 5 "Master Controls"**: ver 3.1 (sin efecto).
- **Evento 8 "Report In"**: manual = el comandante no puede mover ni atacar; port = el comandante no se puede seleccionar (efecto equivalente).

### 2.9 Interfaz y flujo
- **Explosión de bajas en 3D** (2026-12-06): como el Z80 (`bank0:D478` aliens, `D3F4` marinos, secuencia en `D4E4`/`D415` con la rutina `D4EA`), con la vista 3D activa la vista se centra en la baja y su celda pasa por los registros 0x27, 0x28, 0x29, 0x27 y 0 (alien) o 0x28, 0x29, 0x27 y 0 (marino), con sonido 9 (10 el Acorazado; 16 antes en marinos). Bajas registradas en `sc_baja_*` y animadas en `bajas_anim` (`app_game.c`), tras la acción y tras el turno alien. Sin probar jugando.
- Guardar el grupo: manual (disco) = ranuras con nombre; port = **solo código** (estilo cinta) [?].
- Vista 3D: manual = se ve mientras se mantiene el botón sobre el minimapa; port = interruptor conmutable (decisión propia, ya documentada).
- "Misiones de expansión": manual = cargar otra cinta/disco con misiones. Port = el tercer botón lista las campañas `*_cam` del disco. Mecanismo distinto, función equivalente.

---

## 3. Mecánicas que faltan

1. **Master Controls (evento 5)**: el manual dice que se pueden abrir **y cerrar** todas las puertas que se quiera, desde cualquier distancia, durante el resto de la misión, con el icono de puerta permanentemente activo. Port: solo guarda una bandera (`ctrl_on`) sin efecto [V].
2. ~~Reparto del cañón de asalto entre objetivos~~ hecho (ver 2.1).
3. **Dados visibles en eventos y turno alien**: el original los muestra en trampa, autodefensa, androide, etc.; el port solo muestra los del jugador [A: pendiente nº 3 de `13_...`].
4. **Modo de scroll con la tecla S / icono de scroll**: el manual lo tiene como icono "a" y tecla S. Port: scroll por flechas de borde, clic en el minimapa y teclas W/S/O/P que mueven el cursor [?].
5. **Mantener clic sobre un alien revelado** para verlo en 3D con su nombre en el minimapa [?, no he encontrado soporte].
6. **Última vuelta de retirada** como fase propia con aviso ("marinos fuera = eliminados" ya está hecho, ver 2.5).
7. **Penalización por bajas** (el manual la describe, el original la deja a 0).
8. ~~PvP real~~ hecho en cuerpo a cuerpo y disparo (ver 2.2).
9. **Pendientes ya anotados en `13_expansion_y_pendientes.md` §3**: efecto de la carta BA `+0x19`, evento 11, "otro grupo" de M2 y aviso de M11 (solo texto); misiones de expansión como formato de cinta (descartado a favor de campañas); no probado en QL real ni QIMI/Pointer Environment.
10. **Cintas, Commodore y Amstrad**: controles y cargadores del manual no aplican al QL.

---

## 4. Orden sugerido para atacar las diferencias
1. ~~2.1: plasma = línea, gatling = reparto~~ hecho; falta probarlo jugando.
2. ~~Decisión de diseño: terminar al cumplir el objetivo o exigir volver a la nave~~ — decidido: hay que volver (2.5, 2.6). Pendiente: M6/M10 (vacío) y enseñar al bot a volver a la nave (hoy en M4/M5 acaba por turnos).
3. Cambios pequeños y seguros: Master Controls, −1 dado de la Espada, Melta solo en melee, Arma digital en melee, Marino del Caos pesado a 4.
4. Comprobar la Pistola bolter (¿sobre qué arma actúa en la práctica?).

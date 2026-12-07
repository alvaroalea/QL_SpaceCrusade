# 13 - Misiones de expansion (formato esperado) y mecanicas pendientes de portar

Marcas: **(C)** confirmado en los bytes/desensamblado de esta sesion; **(P)** deducido; **(?)** no se puede saber sin un disco/cinta de expansion (no esta en `ref/`).
Rutinas desensambladas a mano del banco 0 (`bank0:D800-D9F0`, que `02_codigo/spacecrusade_b0.skool` deja como DEFB).

## 1. Flujo del boton "MISIONES EXPANSION" (C)
Menu principal: texto `bank3:C000` en (fila 12, col 7); su handler (`0x684F`):
1. sfx 2, limpia pantalla, imprime `bank3:C34F` = "Pulsa fuego para cont., Q para salir."
2. Bucle: tecla **Q** (`9E9D` bit 0 = 0) -> sale sin cargar; **fuego** -> `CALL bank0:D8CB`; luego `SET 7,(IY+39)` (salida del menu).
3. `D8CB` ("cargar expansion"): imprime `bank3:C0D6` "INSERTA CINTA DATOS y pulsa fuego" en (0,0), espera fuego (`97F0`), `DI`, y con el cargador de cinta ROM-compatible del propio juego (`D920`/`D932`/`D94B`, mismos umbrales que el turbo del cargador):
   * **bloque 1 (cabecera)**: flag `0x00`, **3 bytes** -> `0xAE00..0xAE02`. Los bytes 0 y 1 son la **longitud complementada**: `len = ~(b0 b1)` en 16 bits (`D932` hace `CPL` de cada byte a D,E); el byte 2 es el byte de paridad/relleno (se devuelve en A y no se usa);
   * **bloque 2 (datos)**: flag `0xFF`, `len` bytes cargados en `0xAE00` (pisa la cabecera). Buffer disponible: `0xAE00..0xBFFF` = 4608 bytes (`6625` lo pone a 0 antes; es el mismo buffer del descompresor), mas el byte de paridad XOR.
4. **Validacion**: `(0xAE00) == 0x70 ('p')` y `(0xAE01) == 0x48 ('H')`; si no, **error**: `bank3:C0FE` "ERROR EN CARG" y espera fuego. Si no hay error de lectura (carry) tampoco.
5. Si la firma es valida: **`CALL 0xAE02` con A = (IY+0x24) = 0x9DE3** (bit 7 = joystick Kempston elegido, ver `9849`), y vuelve al menu (el menu se redibuja con `6671`).

=> **El formato de datos de expansion es un programa Z80 autoejecutable**, no una tabla: `[70 48] [codigo Z80 desde 0xAE02 ... RET]`, relativo a `0xAE00`, <= 4608 bytes, en un bloque estandar de cinta (flag FF) precedido de uno de 3 bytes con la longitud complementada. El codigo hace lo que quiera; no hay otra interfaz ni validacion (ni checksum propio mas alla del XOR de cinta).
Textos no usados por ningun codigo del 128K (restos de otra version): `C084` "INSERTA DIS.CARG/GRAB", `CA1B/CA2F/CA3B` "Rebobina/Pulsa Play/Error de cinta" (carga/grabacion de grupos de la version de cinta).

## 2. Que puede/debe contener (P)
La lista de misiones es fija: 12 entradas (`67C3: LD B,0C`; `67A1: CP 0C -> 0`), nombres en `bank3:C8E3`, cabeceras en el vector `bank0:E1A8` (12 punteros), capas de mapa en `bank0:E1C0` (12 x 400 B) y briefings comprimidos `bank3:D214`. Como `bank0`/`bank3` estan paginados en RAM, el codigo de la expansion **sobrescribe esas 12 misiones** (o los punteros). Por tanto "expansion" = 12 misiones nuevas que sustituyen a las originales (carga) sin cambiar el limite.
Formato de **registro de mision** que el motor espera (C, comparado con los 12 bloques de la **cara B 48K**, que carga cada mision de cinta con el mismo formato):

| Offset | Tam | Contenido |
|---|---|---|
| 0 | 1 | `0xFF` flag de bloque (cinta) |
| 1 | 1 | numero de mision 1..12 |
| 2 | 119 | **cabecera** (`0xA745`, ver `04_estructuras.md` s4). Entre 128K y 48K solo cambian los punteros reubicables (+0x5D..0x62, +0x65..0x68, +0x6F..0x74) |
| 121 | 400 | **capa de mapa**: 1600 celdas x 2 bits (`00`->0x20, `01`->0x00, `10`/`11`->0x10), izquierda a derecha (`bank0:E1C0`, ver `04` s1) (C: coincide byte a byte en M1) |
| 521 | n | codigo de inicializacion propio de la mision (`+0x61`, `CALL (HL)` en `7556`) y listas de coordenadas (pares x,y terminados en `0xFF`, `+0x5D`); n = 0 (M6, M10) .. 248 bytes |
| fin | 1 | XOR de cinta |
Longitudes reales de los 12 bloques 48K: 655, 730, 570, 651, 770, 427, 611, 759, 724, 466, 680, 786 (tras la cabecera TZX de 5 bytes `00 L H FF cs`).
Cabecera de 119 B (resumen, completo en `04` s4): `+0` (0x0F/0x14), `+5..+0x24` aliens por tipo y numero de grupos (8 x 4), `+0x39..` rectangulos de aterrizaje, `+0x5D` lista de escombros, `+0x5F` texto de mision secundaria, `+0x61` rutina de inicializacion, `+0x6D/+0x73` nombres de objeto/entidad 8, `+0x75` nombre de la mision.
Para el port QL (decision pendiente): tomar este registro como formato de **fichero de mision** y quitar el codigo Z80 (sustituir las rutinas `+0x61`/objetivo por datos: tabla de objetivo `assets/json/misiones_reglas.json`); (?) lo que hacia el `AE02` del disco real no se puede saber.

## 3. Mecanicas / cosas que faltan por portar al QL
Hecho: movimiento, vision, dados y combate (panel de dados y relanzado interactivo), melee, IA alien, 12 misiones con objetivos reales, 13 eventos, ordenes/equipo (cartas), Acorazado 2x2, escaner, puntos/rangos/insignias/informe, codigo de grupo (`cartas_load`), vista 2D y 3D, sonido.
Resuelto (T020+, lectura de `DB0B`, ver `09` s5.3): disparo alien, eleccion de objetivo con varios grupos (10 sorteos, DEFENSA lo excluye, arma +0B de los tipos 4/5) y tandas del Acorazado (origenes `(x+1,y)`,`(x+1,y+1)`,`(x,y+1)`; la celda `(x,y)` nunca dispara).
Falta o es parcial:
1. **Misiones de expansion**: boton "EXPANSION NO DISPONIBLE" (`app_main.c`); hace falta formato de mision en fichero + cargador (seccion 2).
2. **Setup de armas de los marinos**: la API no tiene setter (`app_ui.md`, solo comandante/por defecto).
3. **Dados en eventos y turno alien**: el original muestra `95D4` en los eventos con dados (trampa, autodefensas, androide...); el port solo los muestra en disparo/melee del jugador.
4. Efectos (P) leidos pero sin verificar contra Z80: carta BA `+0x19` (sin efecto), evento 11, reparto de armas elegibles, animacion/gancho de M11, "otro grupo" de M2 y aviso de M11 (solo texto).
5. Rango **Capitan Supremo** (todas las misiones principales; mascara `+7/+8`) y formula exacta del codigo de grabacion (P).
6. UI: imagenes de las cartas de setup son las de Blood Angels (una carta por bit pendiente de graficos), informe de 3 grupos se corta en la fila 20, aspecto de objetos de mision por heuristica, abandono sin informe (no hay `sc_abandonar`).
7. Cara B 48K / seleccion de control Sinclair-Kempston: no aplican al QL.

## 4. Rango "Capitan Supremo" y codigo de grabacion de grupo (C: ejecutado en el oraculo Z80)
Desensamblado a mano de `0x8A12-0x8B64` (pantalla ESTADO del grupo) y `0x9BC0-0x9DBE` (teclear/mostrar/verificar el codigo), que el `.skool` deja como DEFB. Referencia Python y verificacion: `herramientas/sc_codigo_grupo.py`.

### 4.1 Rangos y Capitan Supremo (L + C)
Registro de grupo (IX): `+1` rango 1..6 (Sargento, Teniente Junior, Teniente Senior, Capitan Junior, Capitan Senior, **Capitan Supremo**), `+6` insignias acumuladas (0..4), `+7/+8` palabra de **misiones ganadas** (bit k+1 = mision k, `6B3A`: `1 << (mision+1)`), `+9/+A` misiones jugadas (mismo formato), `+0B` **victorias** ("Vict.:", `6D24`; se suma en `9486`), `+3` b7 mision completada / b6 grupo ganador.
* Tras cada mision (`6AB8..6B20`): el grupo de mas puntos (`9421 == BC`, maximo) recibe `SET 6,(IX+3)` y **rango+1** (tope 5 por esta via; al llegar a 5 la primera vez sale "Bien hecho, has ganado la Campaña", `C265`).
* Insignias (`6CB6/6CBA/6CBE/6CB1`, tabla `6C81` por puntos): >=81 `+3`, >=61 `+2`, >=31 `+1`, >=20 y <20 -> **ponen las insignias a 0**; tope 4 y `SET 7,(IX+2)`. En la pantalla ESTADO (`8A4B..`) con rango < 4, insignias >= 4 y `(IX+2)` b7 hay un boton que canjea 4 insignias por **un rango** (`(IX+1)++`, `(IX+6) -= 4`).
* **Capitan Supremo (rango 6)**: en el informe (`6BFF..6C41`) si el rango es 5 (Capitan Senior) **y la palabra `+7/+8` tiene los 12 bits de mision a 1** (`((IX+7)|1)&((IX+8)|0xE0) == 0xFF`), se pone `(IX+1)=6` y se muestra el texto 12 ("...completando todos sus objetivos principales"). O sea: ser Capitan Senior y haber **ganado las 12 misiones** (objetivo principal) con ese grupo; es el rango maximo y no se sube por puntos.

### 4.2 Formato del codigo (C)
Se muestra y se teclea como **11 digitos hexadecimales en minusculas** (tabla `0x9DA3` = `"0123456789abcdef "`) en el buffer `0x9DB4..0x9DBE` (11 nibbles; el ultimo = control). Texto "Cód. Grab. Grupo:" (`C337`) / "Teclea Cód. Grupo:" (`C320`); la entrada es una cuadricula de 4x4 digitos (`9BC0`). No incluye el capitulo: se carga en el grupo elegido.
Campos (bits) y orden de generacion (`0x9D08`):
1. 8 bits intercalados `rango` (E) e `insignias` (D) -> nibbles 0,1 (solo bits 0..3 de cada uno: **rango y insignias 0..15**).
2. `victorias` (E, 8 bits) con D = constante `12` (`0b1100`) -> nibbles 2..5.
3. `mascara >> 1` (12 bits: E = bits 0..7, D = bits 8..11) -> nibbles 6..9 (los 4 bits altos de D van a 0).
Intercalado (`40259/40262`): cada nibble = `e_a d_a e_b d_b` (bit3..bit0), tomando de E y D bits de 2 en 2 desde el menos significativo (`RRC`); un par de llamadas a `40248` consume 4 bits de E y D y da 2 nibbles; la segunda llamada, los 4 bits siguientes.
4. **Control** (`0x9D52`): `A=0; para cada uno de los 10 nibbles: A ^= n; A = rol(A,1)`; control = `((A << 4 | A >> 4) ^ A) & 15` (nibble 10).
5. **Mezcla** (`0x9D66`, involutiva): `C = control * 0x11; para i = 0..9: C = C-1; n[i] ^= C & 15; C = rol8(C,1)`. El nibble de control queda en claro.
Carga (`0x9CB7`): deshace la mezcla con el control tecleado, recalcula el control (si no coincide: queda `(IY+57)` b7 = error), desintercala de atras adelante, **exige los 4 bits altos de la mascara a 0** (`AND 0xF0`), guarda `+7/+8 = (D:E) << 1`, `+0B` victorias, `+1` rango, `+6` insignias. Tras cargar bien se muestra la pantalla ESTADO (`8A12`); si hay error se hace `RES 7,(IX+12)` y `RES 7,(IX+13)` (el grupo deja de estar activo/presente) y se vuelve al menu sin mensaje (`9CC5..9CDA`, L). **No valida** el rango/insignias (hasta 15), ni los 8 bits de victorias, ni la constante `12`.
Verificado: 60 codigos aleatorios idénticos entre `sc_codigo_grupo.py` y el Z80 (generar y cargar), y un codigo con un nibble alterado se rechaza.
Diferencias con el port actual (`app_cartas.c`, `code_make/code_apply`): el port usa un formato propio de **12 cifras** (rango, insignias, misiones, ordenes, equipo, arma del comandante, suma) no compatible con el original; el original **no guarda cartas ni armas** (solo rango, insignias, victorias y misiones ganadas) y no hay `victorias` en el port. Guardar tambien el equipo/ordenes (como hace el port) es una extension.

## 5. Implementado en el port (T020/rangos y codigo)
`src/logic/sc_codigo.[ch]` (Legacy = 11 digitos del original; Expanded = 21 = 11 + 10 propios; solo se aceptan esas dos longitudes), sistema de rangos en `sc_resultado_calcular`, `sc_ascender`, campos nuevos de `sc_grupo` (`victimas`, `ascenso`, `jugadas`) y `sc_campana`. Vectores: `tests/vectores/codigo_grupo.txt` (generados con `herramientas/sc_codigo_vectores.py` desde el Z80), prueba `tests/test_codigo.c`.
Nota: el codigo original tiene **11** digitos (10 de datos + 1 de control), no 12; los "12 digitos" del port anterior eran un formato propio incompatible.

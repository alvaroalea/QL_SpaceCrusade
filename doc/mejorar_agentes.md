# mejorar_agentes

## zx-analizador (informe T001)
- Plantillas HQ no sirven tal cual: `tzx_to_z80.py` solo soporta bloques 0x10 (aquí turbo 0x11 + cargador propio). Falta plantilla genérica TZX 0x11 / snapshot 128K.
- Añadir a plantillas los módulos reutilizables creados: sc_sim.py (simulador con ganchos y cobertura por banco), sc_png.py (PNG sin PIL), sc_psg.py, sc_dis.py, sc_bot.py (bot de UI con cursor por POKE).
- Trampas SkoolKit: el simulador C no propaga `mem.out7ffd()` desde Python (usar Simulator Python); trace.py sin ganchos por instrucción; skool2bin ensambla secuencialmente (cortes ctl en límites de instrucción); skool2asm exige @start/@org; venv sin Pillow; no hay xxd.
- Prompt sin guía de presupuesto/prioridad: fijar "alcance de reglas" desde el orquestador (activos+datos+oráculo primero, IA/reglas después). El agente no llegó al turno alien completo.
- Guardar snapshots por checkpoint para que el siguiente agente salte a gameplay.

## ql-programador (T004)
- qcc busca `#include "..."` en el directorio actual, no en el del fuente: usar `-I` por carpeta.
- Comprobar siempre que el binario de qcc existe y es nuevo (qcc puede no dar error).
- Tests estadísticos con `rand(n)` de 7 bits: usar la distribución exacta, no la teórica.
- `sed` sobre plantillas Python con comillas escapadas falla en silencio: verificar con `grep`.
- Guardas de cabecera que colisionan con constantes (`SC_MAPA_H`).
- `make l32` falla por no haber libs de 32 bits en el PC (el agente lo sustituyó por máscaras).

## ql-graficos (T003)
- `make` por defecto convierte ql4 y mapas 640x640 (>2 min, supera timeout): falta `modos` en assets.json o objetivo solo ql8.
- Macros con directorio repetido (`QLA_TILES_TILES_TILE_000`) y clave = ordinal alfabético, no el número del tile: falta clave explícita por patrón.
- Sin recorte de hoja de fuente (paquete "tira de celdas"); `importar-zx` copia todo y falta lista de exclusión.
- No miró la salida completa de `tests/test_graficos.py` (lanzado en segundo plano).
- ql-graficos / qlgfx: propuesto (no aplicado, permiso denegado sobre `herramientas/ql/graficos/qlgfx.py`) añadir `excluir` y `modos` en assets.json. Workaround: `assets/ql8.mk`.
- ql-graficos: no repitió ida y vuelta ni `tests/test_graficos.py` tras el cambio de escala; la regla 21 px/tile vs 4/3 de pantalla puede dar 3 px de desfase en el marco.

## zx-analizador (T002)
- `Sys.call` desactiva interrupciones y salta `HALT`: el turno alien necesitó un runner propio (`sc_turno_alien.py`); integrar en `sc_sim.py`.
- El `.asm` de la región fija carece de direcciones y casi todo `0x70xx` es DEFB (cobertura incompleta): falta un `sc_dis` por rango bajo demanda.
- Hooks por PC de `PySys` solo en `frames()`, no en `call()`. Acotar `max_t` (una prueba se colgó con 400 M T-states).
- Pendiente de análisis: cartas, 13 eventos, rutinas propias de misión (puertas, escombros, objetivos DA5A..DAFE).
## Orquestador (yo)
- sed masivo sin excluir `doc/` rompió las propias notas; excluir rutas de registro.

## ql-programador (T005, sQLux)
- Documentar en el agente: (1) en `.ini` de sQLux `qdos-fs`/`native` = imagen de disco, sin flag = carpeta; (2) `qltools` no crea la imagen: `truncate -s 737280` antes de `-fdd`; (3) `SDL_VIDEODRIVER=dummy` falla; usar `offscreen` + `SDL_RENDER_DRIVER=software`, volcado por SIGUSR1; (4) la consola no se captura: salida a FLP2 (carpeta); (5) disparar el volcado por fichero (`DUMP_ON`), no por tiempo; (6) QIMSI y TK2 comparten puerto de ROM (quitar ROMIM); (7) `pkill -f` puede matar la propia shell: usar PID; (8) guardas de cabecera que chocan con constantes (`HAL_H`).
- Incluir `run_sqlux.sh` y `scr2png.py` como plantillas en `herramientas/ql/`.
- Corregir la afirmación de que sQLux no emula QIMI: este build emula QIMI y QIMSI (`SQLUX_MOUSE`).
- Hay otros sQLux de otro proyecto en ejecución (no tocar).
- ql-programador (T005): no actualizó la HAL cuando el contrato C1 pasó a 16x21 (dibujaba con tiles de prueba 16x16 generados por él). Mejora: pedirle que pruebe siempre con los assets reales de `assets/build/` y que relea el contrato al empezar. El orquestador debió avisar del cambio de tamaño al lanzar T005 (se lanzó antes del cambio).
- verificador: eficaz (mutación en hal_blit, comparación contra PNG).

## ql-programador (T006)
- Añadir invariantes de ocupación al test de lógica por turnos desde el principio (encontró un bug propio).
- `make l32` necesita multilib: comprobarlo en `instalar.sh`.
- Un bot aleatorio no gana: pedir guion de victoria por misión.
- Trampas c68: structs a potencias de 2 (32/8 B) para evitar `.Xulmul`; no dividir; colas x/y separadas.

## ql-programador (T007)
- `qcpp` no admite macros variádicas; usar `DBG(x)`.
- Cabecera QLA1: ancho +8, alto +10, paso +12.
- qcc compila desde el directorio de salida: profundidad de rutas relativas según directorio.
- El sandbox bloquea `rm -f $(VAR)` incluso en Makefile/heredoc: usar `: > fichero` y `truncate`.
- Botón de SQLUX_KEYS: código=(fila^7)*8+bit (espacio 54, Q 11, ENTER 48, ESC 51). La pulsación que lanza el programa cuenta como clic: `ui_release()`.
- Patrón reutilizable: bot a nivel de UI + capturas por fichero marcador.
- Mejora: perfilar la lógica ANTES de construir la UI encima; T006 no midió el coste en 68008 (9,3 s por turno alien).
## ql-graficos
- Los sprites 2..19 salieron como siluetas negras (pérdida de tinta en la conversión): el agente no los revisó uno a uno ("a ojo" solo hoja de tiles). Mejora: verificar cada sprite contra el PNG original (píxeles no transparentes con color).
- zx-analizador: el extractor de sprites (sc_extract.py) estaba mal (bloques desplazados) y el analizador no lo detectó; los sprites 2..19 eran basura con atributos 0. Mejora: comprobar los assets extraídos contra capturas reales del juego (comparación de pantalla con sprites dibujados) antes de darlos por buenos.
- ql-graficos: sí resolvió el diagnóstico remontando a la causa raíz, pero por la regla de escribir solo en assets/ dejó el extractor sin arreglar.
- Orquestador/ql-graficos: el requisito «una hoja única por conjunto con cuadrícula» no estaba en la ficha T003 ni en el agente; se entregó con PNG sueltos y volcados de pantalla. Mejora del agente `ql-graficos`: salida por defecto = hojas únicas editables; las pantallas de UI se descomponen en tiles+tilemap.
- zx-analizador (T001): no detectó el modo isométrico 3D (botón del marco), ni extrajo fuente/iconos de menús como assets aparte; el criterio de aceptación de T001 debía listar «todos los botones del marco y sus acciones» y «todas las vistas».
- ql-graficos (T011-A): cumplió bien la regresión byte a byte y la escritura atómica de `build/`. Pendiente: el Makefile se retocó a mano y `qlgfx makefile` lo pisaría; incorporar el modo «hojas» a la herramienta (requiere permiso sobre `herramientas/ql/graficos/`).

## ql-programador (T008)
- Escribió en `herramientas/ql/parches/` (fuera del ámbito indicado) y lo avisó; correcto. No escribió en doc/ por instrucción: el orquestador debe pasar la tabla a doc (hecho).
- `qcc -S` escribe el `.s` junto al fuente y falla con rutas absolutas en `-o`: compilar en copia.
- Buen método: equivalencia por hash de fotograma/partida contra versión anterior + mutación; medir con `SQLUX_PROF` por ciclos (SPEED 20-40) en lugar de ticks.

## zx-analizador (T010)
- Buen patrón: enganchar primitivas de dibujo y reconstruir cada pantalla (0 celdas de diferencia) y comparar el renderizador iso con 127 capturas; documentarlo en el agente.
- `sc_sim.Sys.call()` usa SP=0x5F00 y corrompe la pila tras una pausa de `frames()`; ganchos de `PySys.frames` no disparan en `call()`.
- No re-ejecutó `sc_extract.py` entero: los sprites guardados en `analisis/` siguen siendo los antiguos (mejora: regenerar y diffear).
- La vista iso tarda ~50 cuadros en dibujarse: capturar tras esperar.
## Orquestador
- Confundí los IDs de agentes (T010 vs T011): anotar siempre el nombre del agente junto al ID al lanzar.
- ql-graficos (T011): bien resuelto (generación en `.work/` y copia atómica, verificación por reconstrucción). Mejora: soportar el modo hojas en `qlgfx` (Makefile ya no regenerable con `qlgfx makefile`).

## c-a-68k (T012)
- Bien: C intacto + envoltorios con fallback, tests con mutación (8/8), CRC de referencia gcc==c68.
- Se añadió `hal_rect_a` fuera de la ficha (aceptable, medido). No investigó por qué glifo transparente en RAM sale peor que en pantalla.
- Mejora: no midió `view_draw` en la app (perf_app tarda ~10 min): hacerlo en el cierre de la tarea.

## ql-programador (T013)
- Bien: oráculos en PC (comp_ref.py, sc_iso.py) con mutaciones, hitos con capturas.
- `assets/comp_verificar.py` pinta el papel de TILEMAP en negro (ink=0): avisar a ql-graficos.
- c68: `qla_bundle_find` por operación y formas calculadas por píxel cuestan segundos: indexar una vez y calcular por palabras. `hal_blit16_a` exige direcciones y pasos pares.
- Los sprites de marino no estaban en `sprites.bin`: el análisis T010 no los identificó (están en otro bloque / son parte de iso_marinos).

## ql-programador (T015)
- Bien: oráculo cuadro a cuadro y verificación de escrituras con `SQLUX_QSLOG`. Mejora: documentar en el agente cómo montar QSound en sQLux (`QSROM` + `ROMDIR`). La ROM `Qsound_V1.94.rom` se toma de la copia local de ZEsarUX (no está en el repositorio).
- `ui_path()` devuelve siempre el mismo buffer.
- Los efectos en partida solo se compilaron, no se ejecutaron: añadir al flujo de verificación un bot que dispare cada efecto.
- ql-programador (T016): trampas boot SuperBASIC: Minerva lo ejecuta con LRUN → necesita números de línea; `WHEN ERRor`/`END WHEN` en líneas separadas. No ejecutó `make dist` completo ni miró el PNG de la diferencia de 34 bytes (suposición sin verificar).

## zx-analizador (T014)
- Muy bueno: verificación `verificar_t014.sh`, marcas (C)/(L)/(P), corrige errores de T006 y del propio análisis anterior (etiquetas de cabecera desplazadas).
- El `.skool` de bank0 deja como DEFB rutinas que son código (D190-D9ED, DA5A-DD3F): mejorar el .ctl.
- Lección para el flujo: el análisis de reglas de misión debió hacerse ANTES de implementar T006 (se inventaron objetivos). El orquestador debe exigir cobertura de reglas completa antes de portar.
- ql-programador (T017): excelente: oráculo Z80 vía vectores generados (4 409), escenario de victoria por misión, regresión con golden anterior conservado. Instaló skoolkit en tmp/zx por su cuenta (aceptable). Mejora: el bot de pruebas de la app ya no gana M1: necesita un guion de victoria por UI.
- ql-programador (T019): honesto sobre la limitación del bot guionizado. Trampas: al cambiar la semántica de un campo hay que buscar sus lectores en `src/app` (el compilador no los ve); en `tests/app_sqlux_run.sh` `M` es el modo y la misión va en `MIS`.
- Orquestador: faltaba una prueba de «jugabilidad real» (misiones ganables a tiradas); se encarga en T020.

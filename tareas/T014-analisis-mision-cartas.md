# T014 — Análisis: sprites 2D de marinos, reglas propias de misión, cartas y eventos
Continuar `analisis/spacecrusade/` (leer 00, 04, 09, 10_ui_iso, doc/notas.md sección T006/T013). Entregar `11_misiones_cartas.md` (+ JSON, + hojas PNG únicas con separadores si hay gráficos nuevos) verificado con el oráculo Z80 donde se pueda:
1. Sprites 2D de marinos (comandante y 4 marinos, 8 giros, poses, armas) en el tablero 2D: ¿dónde están en bank4 y cómo los elige `bank4:CDF0`/E12F? Extraer en hoja única y dar la regla de selección.
2. Rutinas propias de misión `DA5A..DAFE` y puertas/escombros/huevos: para las 12 misiones, objetivo principal, secundario, condiciones de victoria reales (M4, M6, M10, M11 y los objetos de M2/M3/M5 que T006 inventó), qué hacen compuerta de M6 y antídoto de M2.
3. Los 13 eventos (efecto real) y las cartas de equipo/órdenes (flags `grupo+0x20..0x2F`): efecto, cuándo se usan, cómo se reparten, setup_equipo/setup_marinos (pantalla de elección de armas/equipo: reglas y costes).
4. Acorazado 2x2 y cualquier regla de tamaño/movimiento que T006 simplificó.
Marcar (C) confirmado / (P) probable. Usa `sc_sim.py`/`sc_turno_alien.py` (cuidado con SP en call()). Presupuesto: prioriza 2, 3, 1, 4. No tocar assets/ ni src/. Informe ≤40 líneas.

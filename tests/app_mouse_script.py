#!/usr/bin/env python3
"""Genera el guion SQLUX_MOUSE ("ms:dx,dy,b;...") para la prueba de la aplicacion con raton QIMSI: titulo -> menu -> 3 grupos y luego 1 -> HECHO ->
mision -> lista -> briefing -> tablero (mover el comandante, seleccionar otro marino, fin de turno).
El cursor de la HAL empieza en (128,128) y el raton es relativo: se lleva a cada posicion absoluta con desplazamientos de <= 100 puntos.
Variables: T0 (ms del primer clic, por defecto 12000), W (ms de espera tras cada cambio de pantalla, por defecto 5000)."""
import os
T0 = int(os.environ.get("T0", "12000"))
W = int(os.environ.get("W", "5000"))
ev = []
t = T0
cx, cy = 128, 128


def move(x, y):
    global t, cx, cy
    dx, dy = x - cx, y - cy
    while dx or dy:
        sx = max(-100, min(100, dx)); sy = max(-100, min(100, dy))
        ev.append((t, sx, sy, 0)); t += 250
        dx -= sx; dy -= sy
    cx, cy = x, y


def click(x=None, y=None, wait=W):
    global t
    if x is not None:
        move(x, y)
    ev.append((t, 0, 0, 1)); t += 700
    ev.append((t, 0, 0, 0)); t += wait


click(wait=W)                       # titulo -> menu
click(128, 28)                      # Selecciona Grupos
click(212, 50, wait=3000)           # marco de Ultra Marines = 3 grupos
click(52, 50, wait=3000)            # marco de Blood Angels = 1 grupo (queda 1)
click(130, 238, wait=3000)          # HECHO -> preparacion de cartas (T019): pagina de marinos
click(128, 128, wait=3000)          # -> pagina de equipo
click(214, 160, wait=1500)          # orden: carta 2 (supera el limite de 1: aviso)
click(190, 160, wait=1500)          # quita la orden 1
click(214, 160, wait=1500)          # elige la orden 2
click(240, 225, wait=3000)          # flecha: aceptar -> menu
click(128, 80)                      # Selecciona Mision
click(100, 57)                      # fila 1 (ya marcada) -> briefing
click(wait=W + 2000)                # briefing -> tablero
click(64, 222, wait=3000)           # icono 4: lista de ordenes
click(28, 36, wait=2500)            # usa la primera orden de la lista
click(80, 165, wait=4000)           # comandante: mover a una celda alcanzable bajo la nave
click(80, 60, wait=3000)            # seleccionar otro marino (celda 4,3)
click(128, 224, wait=22000)         # icono 8: fin de turno (turno alien: ~10 s en el 68008)
click(96, 60, wait=3000)            # turno 2: seleccionar otro marino
print(";".join("%d:%d,%d,%d" % e for e in ev))

"""Sesion guiada de Space Crusade (128K, bot de menus): del arranque a una mision.
Los menus usan un cursor (variables 0x9E47 x, 0x9E49 y, en pixeles); el bot lo coloca con POKE y pulsa fuego ('0' = Sinclair 2).
Uso:  from sc_sesion import *; s=iniciar(PySys); ...; ir_a_mision(s,1)"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import *
CX, CY = 0x9E47, 0x9E49

def click(s, x, y, w=40, f=8):
    s.mem[CX] = x; s.mem[CY] = y
    s.frames(3); s.frames(f, ['0']); s.frames(w)

def iniciar(cls, snap):
    s = cls(snap)
    s.frames(150); s.frames(30, ['SPACE']); s.frames(60)
    s.frames(30, ['1']); s.frames(100)       # '1' = joystick Sinclair 2: 9/8/6/7 + 0 fuego
    return s

def ir_a_mision(s, n=1, grupo=(45, 35), ckpt=None):
    """Desde el menu principal: Selecciona grupos -> grupo (Blood Angels) -> SETUP -> 3 pantallas (siguiente) -> HECHO ->
    Selecciona mision n -> (fuego en la descripcion) -> START. ckpt: prefijo para guardar .z80 intermedios."""
    sv = (lambda nm: s.save('%s_%s.z80' % (ckpt, nm))) if ckpt else (lambda nm: None)
    click(s, 125, 27, 60)             # Selecciona grupos
    click(s, grupo[0], grupo[1], 60)  # chapter
    click(s, 50, 100, 60)             # SETUP
    click(s, 45, 42, 40)              # arma del comandante (primera)
    click(s, 235, 160, 40)            # siguiente -> marinos
    click(s, 235, 160, 40)            # siguiente -> grupos
    click(s, 120, 172, 80)            # HECHO
    sv('grupo')
    click(s, 120, 58, 60)             # Selecciona mision
    click(s, 100, 34 + 8 * n, 40)
    sv('mision')
    click(s, 235, 160, 40)            # aceptar mision
    s.frames(30, ['0']); s.frames(90)  # fuego en la descripcion
    sv('start')
    click(s, 125, 142, 100)           # primer clic (resalta START)
    s.mem[CX] = 125; s.mem[CY] = 140; s.frames(10)
    s.frames(40, ['0']); s.frames(400)
    sv('juego')
    return s

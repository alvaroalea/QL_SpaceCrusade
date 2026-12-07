#!/usr/bin/env python3
"""Ejecuta el turno alien COMPLETO del Z80 (0x7095) en el oraculo con un marino desplegado y un Ork revelado a distancia dada.
Uso: sc_turno_alien.py <dir_carga con juego_m1.z80> [tipo=2] [dist=1,2,5] [semilla_R: no aplica, el RNG usa R]  (~15 s por caso)
Imprime la entidad alien y el marino tras el turno (ver 09_reglas_juego.md s5). El RNG depende del registro R: cada ejecucion puede variar."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import PySys
M = 0x9EBD; G = 0xA7BC
carga = sys.argv[1]; tipo = int(sys.argv[2]) if len(sys.argv) > 2 else 2
dists = [int(x) for x in sys.argv[3].split(',')] if len(sys.argv) > 3 else [1, 2, 5]
snap = os.path.join(carga, 'juego_m1.z80')
if not os.path.exists(snap): snap = os.path.join(carga, '..', 'juego_m1.z80')

def preparar(adx):
    s = PySys(snap); m = s.mem; mx, my = 10, 14
    b = G + 0x3C + 17
    m[b] = mx; m[b + 1] = my
    s.call(0xC3CD, bank=0, A=1, IX=G, IY=0x9DBF)             # marino 1 (comandante) a la copia de trabajo
    m[G + 0x3C] = mx; m[G + 0x3D] = my; m[M + my * 40 + mx] = 0x30; m[G + 0x4B] = 0; m[G + 0x4A] &= 0x7F   # desplegado
    s.call(0xC3F6, bank=0, IX=G, IY=0x9DBF)
    a = 0xA9A2 + 15 * 12
    for j in range(15): m[a + j] = 0
    ax = mx + adx
    m[a] = ax; m[a + 1] = my; m[a + 2] = 1; m[a + 4] = 1; m[a + 5] = 6; m[a + 6] = 1; m[a + 7] = 1
    m[a + 8] = tipo; m[a + 9] = tipo; m[a + 0xA] = 12; m[a + 0xE] = 0x80; m[M + my * 40 + ax] = 0x40 + 12
    m[0x9DBF + 0x43] = 0; m[0x9E0A] = 0                       # no es el primer turno
    return s, m, a

for adx in dists:
    s, m, a = preparar(adx); r = s.sim.registers
    m[0x60F0] = 0x18; m[0x60F1] = 0xFE; m[0x5F00] = 0xF0; m[0x5F01] = 0x60   # retorno a un bucle JR $
    r[12] = 0x5F00; r[24] = 0x7095; r[26] = 1
    for f in range(400):
        s.frames(1, ['0'] if (f // 10) % 2 == 0 else [], cov=False)
    print('tipo %d a %d celdas: alien %s' % (tipo, adx, [m[a + j] for j in range(15)]))
    print('   marino1 %s' % [m[G + 0x3C + 17 + j] for j in range(17)], 'vida', m[G + 0x3C + 17 + 6])

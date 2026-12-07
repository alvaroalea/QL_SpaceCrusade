#!/usr/bin/env python3
"""Verificaciones contra el codigo original (oraculo): descompresor LZ (sc_unpack) y dados. Uso: sc_verifica_oraculo.py <dir_carga con s1.z80>"""
import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import Sys, PySys
from sc_sesion import iniciar, ir_a_mision
from sc_unpack import unpack
carga = sys.argv[1]
# 1) descompresor: bank6:E000 -> 0xC000 frente a la memoria viva en partida (salvo variables del reproductor)
b6 = open(os.path.join(carga, 'bank6.bin'), 'rb').read()
s = iniciar(Sys, os.path.join(carga, 's1.z80')); ir_a_mision(s, 1); s.save(os.path.join(carga, 'juego_m1.z80'))
vivo = bytes(s.mem.banks[6])
o, n = unpack(b6, 0x2000)
dif = sum(1 for i in range(len(o)) if o[i] != vivo[i])
print('unpack bank6:E000 ->', len(o), 'bytes, diferencias frente a RAM viva en partida:', dif, '(esperado <= 25: variables del reproductor)')
assert dif <= 25
# 2) dados
p = PySys(os.path.join(carga, 'juego_m1.z80')); p.frames(3)
for nombre, addr, esp in (('ataque', 0x97CA, {0: 4 / 6, 1: 1 / 6, 2: 1 / 6}), ('defensa', 0x97D4, {0: 3 / 6, 1: 1 / 6, 2: 1 / 6, 3: 1 / 6})):
    c = collections.Counter(p.call(addr, bank=0)['A'] for _ in range(6000))
    for k, v in esp.items(): assert abs(c[k] / 6000 - v) < 0.03, (nombre, k, c)
    print('dado', nombre, {k: round(c[k] / 6000, 3) for k in sorted(c)}, 'OK (tol 3%)')
# 3) suma de la tirada
for buf, suma, mx in (([1, 2, 0, 0, 0, 0, 0, 0], 3, 0), ([1, 2, 0, 0, 3, 0, 0, 0], 6, 3)):
    for i, v in enumerate(buf): p.mem[0x9E2D + i] = v
    p.call(0x96D3, bank=0)
    assert (p.mem[0x9DF4], p.mem[0x9DF5]) == (suma, mx), (buf, p.mem[0x9DF4], p.mem[0x9DF5])
print('suma/max de la tirada (0x96D3) OK')

#!/usr/bin/env python3
"""Genera tests/vectores/codigo_grupo.txt ejecutando el codigo ORIGINAL (bank2:9D08) en el oraculo Z80.
Cada linea: rango insignias victimas mascara12 codigo(11 digitos hex, minusculas del juego).  mascara12: bit k = mision k.
Uso (entorno tmp/zx): python3 sc_codigo_vectores.py <juego_m1.z80> <salida.txt> [n]"""
import sys, os, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import PySys
snap, out = sys.argv[1], sys.argv[2]
N = int(sys.argv[3]) if len(sys.argv) > 3 else 200
G = 0xA7BC; B = 0x9DB4; H = '0123456789abcdef'
random.seed(1992)
casos = [(1, 0, 0, 0), (6, 4, 255, 0xFFF), (5, 4, 255, 0xFFF), (3, 2, 10, 0x0A4)]
while len(casos) < N:
    casos.append((random.randint(1, 6), random.randint(0, 4), random.randint(0, 255), random.randint(0, 0xFFF)))
with open(out, 'w') as f:
    for r, i, v, m in casos:
        s = PySys(snap); mm = s.mem
        w = m << 1
        mm[G + 1] = r; mm[G + 6] = i; mm[G + 11] = v; mm[G + 7] = w & 255; mm[G + 8] = w >> 8
        s.call(0x9D08, bank=0, IX=G, IY=0x9DBF)
        f.write('%d %d %d %d %s\n' % (r, i, v, m, ''.join(H[mm[B + k]] for k in range(11))))
print(len(casos), 'vectores ->', out)

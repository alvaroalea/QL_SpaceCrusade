#!/usr/bin/env python3
"""Cobertura de codigo (banco, direccion) ejecutando una sesion con el simulador Python puro (instruccion a instruccion).
Uso: python3 sc_cobertura.py <snapshot s1.z80> <salida cov.txt> [misiones=1,2,..12]
El fichero sale ordenado: 'banco direccion_hex' (banco -1 = memoria fija 0x4000-0xBFFF; 0,1,3,4,6 = banco paginado en 0xC000)."""
import sys, os, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sesion import *
snap, out = sys.argv[1:3]
mis = [int(x) for x in (sys.argv[3] if len(sys.argv) > 3 else '1').split(',')]
cov = set()
for n in mis:
    s = iniciar(PySys, snap); ir_a_mision(s, n)
    # acciones en el tablero: seleccionar marino, modo mover, mover, mostrar paneles de equipo/ordenes
    click(s, 63, 47, 40); click(s, 15, 172, 30); click(s, 52, 112, 60)
    for x in (32, 48, 64, 80, 96, 112): click(s, x, 172, 30); click(s, 100, 150, 10)
    for x in (247, 5): click(s, x, 100, 10, 6)
    cov |= s.cov
    print('mision', n, len(cov), flush=True)
with open(out, 'w') as f:
    for b, a in sorted(cov): f.write('%d %04X\n' % (b, a))

#!/usr/bin/env python3
"""T014: genera un .z80 por mision (12) al empezar la partida con el chapter Blood Angels (1 grupo) para ejecutar rutinas en el oraculo.
Uso: sc_t014_snaps.py <dir_carga con s1.z80> <dir_salida>   (usa el simulador C, ~40 s por mision)"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import Sys
from sc_sesion import iniciar, ir_a_mision
carga, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True)
for n in (range(int(sys.argv[3]), int(sys.argv[4]) + 1) if len(sys.argv) > 4 else range(1, 13)):
    s = iniciar(Sys, os.path.join(carga, 's1.z80')); ir_a_mision(s, n)
    s.save(os.path.join(out, 'm%02d.z80' % n)); print('mision', n, 'ok', flush=True)

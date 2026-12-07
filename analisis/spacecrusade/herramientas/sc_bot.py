#!/usr/bin/env python3
"""Bot aleatorio acotado para ampliar la cobertura de codigo en partida (mision n): evita el icono 8 (abandonar) y las pulsaciones fuera
del tablero/iconos 1-7/retratos. Semilla fija (reproducible). Uso: sc_bot.py <s1.z80> <mision> <n_clics> <salida cov.txt> [semilla]"""
import sys, os, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sesion import *
snap, mis, nclic, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
random.seed(int(sys.argv[5]) if len(sys.argv) > 5 else 7)
s = iniciar(PySys, snap); ir_a_mision(s, mis)
click(s, 63, 47, 40); click(s, 15, 172, 30); click(s, 52, 112, 60)       # un marino sale de la nave
for i in range(nclic):
    r = random.random()
    if r < 0.5: x, y = random.randint(10, 150), random.randint(10, 150)          # tablero
    elif r < 0.75: x, y = random.choice((16, 32, 48, 64, 80, 96, 112)), 172      # iconos 1-7
    elif r < 0.9: x, y = random.randint(142, 232), random.randint(168, 182)      # retratos
    else: x, y = random.randint(160, 245), random.randint(70, 150)               # minimapa
    click(s, x, y, random.randint(8, 50), random.randint(4, 12))
    if i % 20 == 0: print(i, len(s.cov), flush=True)
with open(out, 'w') as f:
    for b, a in sorted(s.cov): f.write('%d %04X\n' % (b, a))
s.png(out + '.png')

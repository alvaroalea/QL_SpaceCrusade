#!/usr/bin/env python3
"""Genera tests/vectores/reglas.txt con la referencia ejecutable analisis/spacecrusade/herramientas/sc_reglas.py
(movimiento, vision, dano, puntos, puntuacion, informe) sobre los mapas reales de las 12 misiones. Semilla fija.
Los vectores los consume tests/test_juego.c (compara sc_alcance, sc_vision y sc_reglas.c contra ellos).
Formato (una linea por caso, enteros):
  A mision x y rango n hash     alcance (casillas de rampa 0x3x NO transitables, como el Z80)
  V mision x y n hash           vision
  DA tipo dano vida ign muere vida_nueva
  DM dano armadura vida ign muere vida_nueva
  P mision tipo puntos
  S suma sup pts_sup extra5 obj total
  T puntos texto insignias(-1 = reset)
hash = FNV-like sobre celdas (y,x ascendente): h = (h*31 + (idx+1)*16 + d) mod 2^32 (d = distancia, 0 en vision)."""
import sys, os, json, random
R = os.path.dirname(os.path.abspath(__file__))
A = os.path.join(R, '..', 'analisis', 'spacecrusade')
sys.path.insert(0, os.path.join(A, 'herramientas'))
import sc_reglas as S

tablas = json.load(open(os.path.join(A, 'assets', 'json', 'reglas_tablas.json')))
aliens = tablas['aliens']
out = []
rnd = random.Random(2024)

def hsh(cells):               # cells: dict {(x,y): d}
    h = 0
    for y in range(40):
        for x in range(40):
            if (x, y) in cells:
                h = (h * 31 + (y * 40 + x + 1) * 16 + cells[(x, y)]) & 0xFFFFFFFF
    return h

for n in range(1, 13):
    m = json.load(open(os.path.join(A, 'assets', 'json', 'misiones', 'mision_%02d.json' % n)))
    # el mapa sale de la campana compilada (make campana), no del Spectrum: las plataformas de aterrizaje ya no estan en el plano base (doc/campanas.md)
    flat = list(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'build', 'final', 'spacecrusade_s_sc%X' % n), 'rb').read()[8:1608])
    g = [flat[y * 40:(y + 1) * 40] for y in range(40)]
    cab = bytes.fromhex(m['cabecera_A745_119B'])
    cand = [(x, y) for y in range(40) for x in range(40) if g[y][x] & 0x70 == 0]
    for (x, y) in rnd.sample(cand, 8):
        r = rnd.choice((3, 4, 6, 8, 12))
        d = S.alcance_movimiento(g, x, y, r)
        out.append('A %d %d %d %d %d %d' % (n - 1, x, y, r, len(d), hsh(d)))
    for (x, y) in rnd.sample(cand, 5):
        v = S.linea_de_vision(g, x, y)
        out.append('V %d %d %d %d %d' % (n - 1, x, y, len(v), hsh({c: 0 for c in v})))
    for t in range(1, 9):
        out.append('P %d %d %d' % (n - 1, t, S.puntos_muerte_alien(cab, t)))

for t in range(1, 8):
    for dano in range(0, 12):
        for ign in (0, 1):
            vida = S.VIDA_ALIEN[t]
            mu, vn, _ = S.dano_alien(t, dano, vida, bool(ign), aliens)
            out.append('DA %d %d %d %d %d %d' % (t, dano, vida, ign, int(mu), vn))
for vida, arm in ((1, 2), (6, 2), (6, 3)):
    for dano in range(0, 12):
        for ign in (0, 1):
            mu, vn, _ = S.dano_marino(dano, arm, vida, bool(ign))
            out.append('DM %d %d %d %d %d %d' % (dano, arm, vida, ign, int(mu), vn))
for _ in range(40):
    cnt = [rnd.randint(0, 20) for _ in range(10)]; sup = rnd.randint(0, 5); ps = rnd.choice((0, 1, 2))
    e5 = rnd.choice((0, 1)); obj = rnd.choice((0, 1))
    out.append('S %d %d %d %d %d %d' % (sum(cnt), sup, ps, e5, obj, S.puntuacion_grupo(cnt, sup, ps, e5, bool(obj))))
for p in list(range(0, 100, 3)) + [19, 20, 30, 31, 50, 51, 60, 61, 80, 81, 120]:
    t, h = S.tramo_informe(p)
    out.append('T %d %d %d' % (p, t, -1 if h == 'reset' else int(h)))
os.makedirs(os.path.join(R, 'vectores'), exist_ok=True)
open(os.path.join(R, 'vectores', 'reglas.txt'), 'w').write('\n'.join(out) + '\n')
print(len(out), 'vectores')

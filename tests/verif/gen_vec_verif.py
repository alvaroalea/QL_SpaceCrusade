#!/usr/bin/env python3
"""Vectores NUEVOS del verificador (semilla distinta, bordes/esquinas, rangos 1..14) con sc_reglas.py.
Mismo formato que tests/vectores/reglas.txt. Uso: python3 -I gen_vec_verif.py salida.txt"""
import sys, os, json, random
R = os.path.dirname(os.path.abspath(__file__))
A = os.path.join(R, '..', '..', 'analisis', 'spacecrusade')
sys.path.insert(0, os.path.join(A, 'herramientas'))
import sc_reglas as S
tablas = json.load(open(os.path.join(A, 'assets', 'json', 'reglas_tablas.json'))); aliens = tablas['aliens']
rnd = random.Random(31337); out = []
def hsh(c):
    h = 0
    for y in range(40):
        for x in range(40):
            if (x, y) in c: h = (h*31 + (y*40+x+1)*16 + c[(x, y)]) & 0xFFFFFFFF
    return h
for n in range(1, 13):
    m = json.load(open(os.path.join(A, 'assets', 'json', 'misiones', 'mision_%02d.json' % n)))
    f = m['mapa_tiles_40x40']; g = [f[y*40:(y+1)*40] for y in range(40)]
    cab = bytes.fromhex(m['cabecera_A745_119B'])
    cand = [(x, y) for y in range(40) for x in range(40) if g[y][x] & 0x70 == 0]
    borde = [(x, y) for (x, y) in cand if x in (0, 1, 38, 39) or y in (0, 1, 38, 39)]
    esq = [(0,0),(39,0),(0,39),(39,39)]
    pts = rnd.sample(cand, 30) + borde[:40] + [c for c in esq]  # esquinas aunque sean muro
    for (x, y) in pts:
        r = rnd.choice((1, 2, 5, 7, 9, 12, 14))
        d = S.alcance_movimiento(g, x, y, r)
        out.append('A %d %d %d %d %d %d' % (n-1, x, y, r, len(d), hsh(d)))
        v = S.linea_de_vision(g, x, y)
        out.append('V %d %d %d %d %d' % (n-1, x, y, len(v), hsh({c: 0 for c in v})))
    for t in range(1, 9): out.append('P %d %d %d' % (n-1, t, S.puntos_muerte_alien(cab, t)))
for t in range(1, 8):
    for dano in range(0, 15):
        for ign in (0, 1):
            for vida in (1, 2, 3, 7):
                mu, vn, _ = S.dano_alien(t, dano, vida, bool(ign), aliens)
                out.append('DA %d %d %d %d %d %d' % (t, dano, vida, ign, int(mu), vn))
for vida in (1, 2, 6):
    for arm in (0, 2, 3):
        for dano in range(0, 14):
            for ign in (0, 1):
                mu, vn, _ = S.dano_marino(dano, arm, vida, bool(ign))
                out.append('DM %d %d %d %d %d %d' % (dano, arm, vida, ign, int(mu), vn))
for _ in range(300):
    cnt = [rnd.randint(0, 40) for _ in range(10)]; sup = rnd.randint(0, 5); ps = rnd.choice((0,1,2)); e5 = rnd.choice((0,1)); obj = rnd.choice((0,1))
    out.append('S %d %d %d %d %d %d' % (sum(cnt), sup, ps, e5, obj, S.puntuacion_grupo(cnt, sup, ps, e5, bool(obj))))
for p in range(0, 200):
    t, h = S.tramo_informe(p); out.append('T %d %d %d' % (p, t, -1 if h == 'reset' else int(h)))
open(sys.argv[1], 'w').write('\n'.join(out) + '\n'); print(len(out), 'vectores')

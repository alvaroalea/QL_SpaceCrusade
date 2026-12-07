#!/usr/bin/env python3
"""snd_oracle.py TRAZA - compara la traza de tests/test_snd.c con el estado de registros esperado de los .psg originales
(decodificados aqui, reescalados 1773400 -> 750000 Hz). El ultimo cuadros de la musica (+3) debe ser el bucle: igual a los primeros."""
import sys
MUS = "analisis/spacecrusade/assets/musica"
def frames(path):
    d = open(path, "rb").read(); assert d[:4] == b"PSG\x1a"
    i, out, cur = 16, [], []
    while i < len(d):
        b = d[i]
        if b == 0xFF: out.append(cur); cur = []; i += 1
        elif b == 0xFE: out += [[] for _ in range(d[i+1]*4)]; i += 2
        else: cur.append((b, d[i+1])); i += 2
    return out
def rs(p, hi=0xFFFF): return min(hi, (p*750000 + 886700)//1773400)
def expect(fr):
    z = [0]*14; z[7] = 0x3F; res = []
    for f in fr:
        for r, v in f:
            if r < 14: z[r] = v
        t = [z[0] | ((z[1] & 15) << 8), z[2] | ((z[3] & 15) << 8), z[4] | ((z[5] & 15) << 8)]
        e = list(z)
        for k, p in enumerate(t): q = rs(p); e[2*k] = q & 255; e[2*k+1] = q >> 8
        n = z[6] & 31; e[6] = max(1, rs(n, 31)) if n else 0
        e[1] &= 15; e[3] &= 15; e[5] &= 15; e[13] &= 15
        ep = z[11] | (z[12] << 8); q = max(1, rs(ep)) if ep else 0; e[11] = q & 255; e[12] = q >> 8
        res.append(e)
    return res
got = {}
for l in open(sys.argv[1]):
    w = l.split()
    if w and w[0] == "S": got.setdefault(w[1], []).append([int(x, 16) for x in w[3:17]])
bad = 0
for name, g in got.items():
    fr = frames("%s/%s.psg" % (MUS, "titulo" if name == "musica" else "sfx_%02d" % int(name[3:])))
    ex = expect(fr)
    n = len(ex)
    ndif = sum(1 for i in range(n) if g[i] != ex[i])
    if name == "musica":  # tras el ultimo cuadro: 1 cuadro de silencio (fin) y el bucle repite el cuadro 0
        loop_ok = g[n+1] == ex[0]
        ndif += 0 if loop_ok else 1
    if ndif: bad += 1; print("FALLA", name, ndif, "cuadros distintos")
print("flujos: %d, fallos: %d" % (len(got), bad))
sys.exit(1 if bad else 0)

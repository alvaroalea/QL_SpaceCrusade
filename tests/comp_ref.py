#!/usr/bin/env python3
"""comp_ref.py DIR_SCR - compara los volcados de tests/test_comp.c (modo 8, 256x256) con la referencia: las mismas operaciones QLCP1 de
assets/build/comp.bin interpretadas con PIL (copia de render() de assets/comp_verificar.py). Pixeles distintos por pantalla (se espera 0)."""
import os, sys, struct
sys.dont_write_bytecode = True
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(R, 'herramientas', 'ql', 'graficos'))
from PIL import Image
from qlassets import core as qc
B = os.path.join(R, 'assets', 'build')
def bundle(f):
    d = open(os.path.join(B, f), 'rb').read(); n = struct.unpack('>H', d[4:6])[0]; r = {}
    for i in range(n):
        k, _, o, l = struct.unpack('>HHII', d[8 + 12 * i: 20 + 12 * i]); r[k] = d[o:o + l]
    return r
PAL = [(0, 0, 0), (0, 0, 255), (255, 0, 0), (255, 0, 255), (0, 255, 0), (0, 255, 255), (255, 255, 0), (255, 255, 255)]
def idx(p): return (1 if p[2] > 127 else 0) | (2 if p[0] > 127 else 0) | (4 if p[1] > 127 else 0)
def img(d): im, _ = qc.decode_ql_asset(d); return im.convert('RGBA')
UI = {k: img(v) for k, v in bundle('ui.bin').items()}
FU = img(bundle('fuente.bin')[0])
def yq(y): return (y * 21 * 2 + 16) // 32
def rows_texto(g):   # las mismas filas que glyph_rows (app_comp.c) con h = 10: se quita la 0 si esta en blanco; si no, la primera repetida entre 1 y 3, o la 1
    m = [tuple(1 if g.getpixel((x, r))[3] else 0 for x in range(8)) for r in range(11)]
    d = 0 if not any(m[0]) else next((i for i in (1, 2, 3) if m[i] == m[i + 1]), 1)
    return [r for r in range(11) if r != d]
def put(C, im, x, y, ink, hmax=None, skip1=False, rows=None):
    rows = rows or list(range(im.height))
    if rows != list(range(im.height)): pass
    elif hmax is not None and hmax < im.height and skip1: rows = [0] + list(range(2, 2 + hmax - 1))
    elif hmax is not None: rows = rows[:hmax]
    for dy, sy in enumerate(rows):
        for sx in range(im.width):
            p = im.getpixel((sx, sy))
            if p[3] == 0: continue
            if ink is None: c = idx(p)
            else:
                if not (p[0] or p[1] or p[2]): continue
                c = ink
            if 0 <= y + dy < 252 and 0 <= x + sx < 256: C[y + dy][x + sx] = c
def render(blob):
    _, _, n = struct.unpack('>BBH', blob[4:8]); p = 8; C = [[0] * 256 for _ in range(252)]
    hcell = lambda y: 11 if y % 21 == 0 else 10
    for _ in range(n):
        op = blob[p]; p += 1
        if op == 0: break
        if op in (1, 6):
            x, y, w, h, c = struct.unpack('>HHHHB', blob[p:p + 9]); p += 9
            for j in range(y, y + h):
                for i in range(x, x + w):
                    if op == 1 or (i + j) & 1: C[j][i] = c
        elif op == 2:
            x, y, ink, ln = struct.unpack('>HHBB', blob[p:p + 6]); p += 6
            for k in range(ln):
                code = blob[p + k]; g = FU.crop(((code & 15) * 8, (code >> 4) * 11, (code & 15) * 8 + 8, (code >> 4) * 11 + 11))
                hh = hcell(y); put(C, g, x + 8 * k, y, ink, hh, hh == 10, rows_texto(g) if hh == 10 else None)
            p += ln
        elif op in (3, 4, 5):
            key, x, y, ink = struct.unpack('>HHHB', blob[p:p + 7]); p += 7
            g = UI[key]
            if op == 3: hh = hcell(y); put(C, g, x, y, ink, hh, hh == 10)
            else: put(C, g, x, y, None if ink == 255 else ink)
        elif op == 7:
            _, _, w, h, nt = struct.unpack('>HHBBB', blob[p:p + 7]); p += 7
            keys = [struct.unpack('>H', blob[p + 2 * i:p + 2 * i + 2])[0] for i in range(nt)]; p += 2 * nt
            cel = blob[p:p + w * h]; p += w * h; at = blob[p:p + w * h]; p += w * h
            for r in range(h):
                for c in range(w):
                    t = cel[r * w + c]; a = at[r * w + c]
                    if t:
                        y = yq(r * 8); hh = hcell(y)
                        if a >> 4: put(C, Image.new('RGBA', (8, hh), (255, 255, 255, 255)), c * 8, y, a >> 4)   # papel (la referencia de assets/ pinta ink=0 aqui: negro; es un fallo de su verificador)
                        put(C, UI[keys[t - 1]], c * 8, y, a & 7, hh, hh == 10)
    return C
def scr(d):
    C = [[0] * 256 for _ in range(256)]
    for y in range(256):
        for w in range(64):
            e = d[y * 128 + w * 2]; o = d[y * 128 + w * 2 + 1]
            for k in range(4):
                s = 2 * (3 - k); C[y][w * 4 + k] = (((e >> (s + 1)) & 1) << 2) | (((o >> (s + 1)) & 1) << 1) | ((o >> s) & 1)
    return C
tot = 0
bl = bundle('comp.bin')
for k in sorted(bl):
    ref = render(bl[k]); got = scr(open(os.path.join(sys.argv[1], '%02d.scr' % k), 'rb').read())
    dif = sum(1 for y in range(252) for x in range(256) if ref[y][x] != got[y][x]) + sum(1 for y in range(252, 256) for x in range(256) if got[y][x])
    print('pantalla %d: %d px distintos' % (k, dif)); tot += dif
print('TOTAL', tot); sys.exit(1 if tot else 0)

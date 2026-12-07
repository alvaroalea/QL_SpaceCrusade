#!/usr/bin/env python3 -I
"""Lee build/comp.bin + build/ui.bin + build/fuente.bin (bytes empaquetados, QLA1 reales), reconstruye cada pantalla
a 256x252 (QL) y la compara con la pantalla del analisis escalada (fila QL y <- fila ZX floor((y+0.5)*16/21)).
Uso: python3 -I comp_verificar.py [directorio_build] [dir_salida_png]"""
import os, sys, struct, json
AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, '..', 'herramientas', 'ql', 'graficos'))
from PIL import Image
from qlassets import core as qc
B = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, 'build')
OUT = sys.argv[2] if len(sys.argv) > 2 else None
PAL = [(0, 0, 0), (0, 0, 255), (255, 0, 0), (255, 0, 255), (0, 255, 0), (0, 255, 255), (255, 255, 0), (255, 255, 255)]
def bundle(f):
    d = open(os.path.join(B, f), 'rb').read(); n = struct.unpack('>H', d[4:6])[0]; r = {}
    for i in range(n):
        k, _, o, l = struct.unpack('>HHII', d[8 + 12 * i: 20 + 12 * i]); r[k] = d[o:o + l]
    return r
def idx(p): return (1 if p[2] > 127 else 0) | (2 if p[0] > 127 else 0) | (4 if p[1] > 127 else 0)
def img(d):
    im, _ = qc.decode_ql_asset(d); return im.convert('RGBA')
UI = {k: img(v) for k, v in bundle('ui.bin').items()}
FU = img(bundle('fuente.bin')[0])
def yq(y): return (y * 21 * 2 + 16) // 32
def put(C, im, x, y, ink, hmax=None, skip1=False):
    rows = list(range(im.height))
    if hmax is not None and hmax < im.height and skip1: rows = [0] + list(range(2, 2 + hmax - 1))
    elif hmax is not None: rows = rows[:hmax]
    for dy, sy in enumerate(rows):
        for sx in range(im.width):
            p = im.getpixel((sx, sy))
            if p[3] == 0: continue
            if ink is None: c = idx(p)
            else:
                if not (p[0] or p[1] or p[2]): c = 0 if im.mode == 'RGBA' and False else None
                else: c = ink
                if c is None: continue
            if 0 <= y + dy < 252 and 0 <= x + sx < 256: C[y + dy][x + sx] = c
def render(blob):
    assert blob[:4] == b'QLCP'; _, _, n = struct.unpack('>BBH', blob[4:8]); p = 8; C = [[0] * 256 for _ in range(252)]
    def hcell(y): return 11 if y % 21 == 0 else 10     # alto de la fila de celdas segun su y (regla del paso 11/10)
    for _ in range(n):
        op = blob[p]; p += 1
        if op == 0: break
        if op in (1, 6):
            x, y, w, h, c = struct.unpack('>HHHHB', blob[p:p + 9]); p += 9
            for j in range(y, y + h):
                for i in range(x, x + w):
                    if op == 1: C[j][i] = c
                    elif (i + j) & 1: C[j][i] = c
        elif op == 2:
            x, y, ink, ln = struct.unpack('>HHBB', blob[p:p + 6]); p += 6
            for k in range(ln):
                code = blob[p + k]; g = FU.crop(((code & 15) * 8, (code >> 4) * 11, (code & 15) * 8 + 8, (code >> 4) * 11 + 11))
                hh = hcell(y); put(C, g, x + 8 * k, y, ink, hh, hh == 10)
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
                        if (a >> 4): put(C, Image.new('RGBA', (8, hh), PAL[(a >> 4) & 7] + (255,)), c * 8, y, None)  # papel (colores propios, no tinta)
                        put(C, UI[keys[t - 1]], c * 8, y, a & 7, hh, hh == 10)
    return C

def main():
    J = json.load(open(os.path.join(B, 'comp.json'))); bl = bundle('comp.bin'); A = os.path.join(AQUI, '..', 'analisis', 'spacecrusade', 'assets', 'graficos', 'ui', 'pantallas')
    tot = 0
    for e in J['pantallas']:
        C = render(bl[e['clave']]); nom = e['nombre']; ref = os.path.join(A, nom + '.png')
        if nom == 'tablero_marco': print('%-16s (solo marco; sin pantalla de referencia completa)' % nom); R = None
        else:
            z = Image.open(ref).convert('RGB'); R = [[idx(z.getpixel((x, min(191, ((2 * y + 1) * 16) // 42)))) for x in range(256)] for y in range(252)]
        if R:
            dif = sum(1 for y in range(252) for x in range(256) if C[y][x] != R[y][x] and y < 252)
            print('%-16s px distintos vs ZX escalado: %5d de %d (%.2f %%)' % (nom, dif, 256 * 252, 100.0 * dif / (256 * 252)))
        if OUT:
            os.makedirs(OUT, exist_ok=True); o = Image.new('RGB', (256, 252))
            o.putdata([PAL[c] for r in C for c in r]); o.save(os.path.join(OUT, nom + '.png'))
main()

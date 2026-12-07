#!/usr/bin/env python3
"""iso_oracle.py ESCENARIOS.txt - repite cada escenario de tests/test_iso.c con sc_iso.py (analisis/spacecrusade/herramientas, verificado
contra el original: 0 bytes distintos en 127 capturas) y compara el mapa ZX de claves (144 lineas x 18 bytes) con el de iso_walk (C).
sc_iso.py se usa tal cual (Iso.render/cell/draw: orden de las tiras, recorte, direcciones del buffer); solo se sustituyen las lecturas de la
ROM por registros sinteticos (geometria de analisis/.../json/iso/*.json) cuya imagen es el numero de clave+1 y mascara 0 (opaca), de modo
que el buffer resultante dice que imagen pinto cada byte. Las unidades y marinos se eligen por clase/orientacion/pose (sus hojas ya estan
orientadas por assets); la logica de la ROM que lo decide (E23A/E244/E130) no se re-verifica aqui."""
import sys, os, json, re
sys.dont_write_bytecode = True
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(R, 'analisis', 'spacecrusade', 'herramientas'))
import sc_iso
J = os.path.join(R, 'analisis', 'spacecrusade', 'assets', 'json', 'iso')
H = {h: json.load(open(os.path.join(J, 'iso_%s.json' % h)))['items'] for h in ('celdas', 'unidades', 'marinos', 'objetos_mision')}
KEY = {e['nombre']: e['clave'] for e in json.load(open(os.path.join(R, 'assets', 'build', 'iso.json')))['imagenes']}
class Stub: pass
def stub(name, w, h, fl):
    r = sc_iso.Rec(); r.w = w; r.h = h; r.flags = fl; r.mask = bytes(w * h); r.img = bytes([(KEY[name] + 1) & 255]) * (w * h); r.name = name
    return r
def item(hoja, x, nombre): return stub('iso_%s/%s' % (hoja, nombre), x['w_bytes'], x['h_filas'], int(x['flags'], 16))
CEL = {}                           # valor de celda -> direccion de registro
ADDR = {}; ADDRO = {}
for x in H['celdas']:
    if not x['nombre'].startswith('fuera'): ADDR[int(x['addr'], 16)] = x
    for v in x['valores_de_celda']:
        if re.fullmatch(r'[0-9A-Fa-f]{2}', v): CEL[int(v, 16)] = int(x['addr'], 16)
OBJ = {}
for x in H['objetos_mision']:
    ADDRO[int(x['addr'], 16)] = x
    for u in x['usada_por']:
        m = re.match(r'M(\d+) A7B0 \(celda 0x0F\)', u)
        if m: OBJ[int(m.group(1))] = int(x['addr'], 16)
UNI = {(x['clase'], x['orientacion']): x for x in H['unidades']}
MAR = {}
for x in H['marinos']: MAR[(x['indice_IX3E'], x['equipo'], x['rol'])] = x       # pose, juego (0 = superpuesto del comandante, 1..3 capitulo), rol
MISION = [0]; TEAM = [1] * 15
class FMem:
    def __init__(self): pass
    def b(self, a, bank=1): return 0
    def w(self, a, bank=1):
        for v, p in CEL.items():
            if a == 0xE3DA + (((v - 0x10) * 2) & 255): return p
        return 0
class Oracle(sc_iso.Iso):
    outside = False; objmode = False
    def init_buf(self): pass
    def cell(self, E, D, Hy, Lx, mapa, ent, a7b0, e16):
        self.outside = (E & 255) >= 40 or (D & 255) >= 40
        self.objmode = (not self.outside) and (mapa[(D & 255) * 40 + (E & 255)] & 0x7F) == 0x0F
        return super().cell(E, D, Hy, Lx, mapa, ent, a7b0, e16)
    def unit_sprite(self, e):
        x = UNI.get((e[8], e[2]))
        if x is None: return stub('iso_celdas/celda_C000', 0, 0, 0)
        return item('unidades', x, x['nombre'])
    def marine_sprite(self, v, e16):
        mi = v - 0x30; sel = e16[2 * mi]
        x = MAR[(sel, 0 if mi % 5 == 0 else TEAM[mi], 'normal')]        # el comandante se pinta dos veces (capitulo y encima el juego 0, misma geometria y opaco en la prueba): el resultado son las claves del juego 0
        return item('marinos', x, x['nombre'])
def fake_decode(m, a):
    if a == 0xDF3B and ORA.outside: x = [i for i in H['celdas'] if i['nombre'].startswith('fuera')][0]
    elif ORA.objmode: return item('objetos_mision', ADDRO[a], ADDRO[a]['nombre'])
    else: x = ADDR[a]
    return item('celdas', x, x['nombre'])
sc_iso.decode = fake_decode
ORA = Oracle(FMem())
def main():
    L = open(sys.argv[1]).read().split('\n'); i = 0; bad = 0; n = 0
    while i < len(L) and L[i].startswith('S '):
        _, mi, cx, cy = L[i].split(); mi = int(mi); cx = int(cx); cy = int(cy)
        mapa = bytes.fromhex(L[i + 1]); ents = []
        for t in L[i + 2].split():
            c, o, v = (int(q) for q in t.split(',')); e = bytearray(15); e[2] = o; e[8] = c; e[0x0E] = 0x80 if v else 0; ents.append(bytes(e))
        zc = bytes.fromhex(L[i + 3][2:]); TEAM[:] = [int(ch) for ch in L[i + 4][2:].strip()]; MISION[0] = mi; i += 5
        ORA.buf = bytearray(0x1200)
        ORA.render((cx, cy), mapa, lambda k: ents[k] if k < len(ents) else None, OBJ.get(mi, 0), [1, 0] * 15, None)
        py = bytes(ORA.buf[y * 32 + 4 + x] for y in range(144) for x in range(18))
        n += 1
        if py != zc:
            bad += 1
            d = sum(1 for a, b in zip(py, zc) if a != b)
            if bad <= 5: print('DIFIERE escenario %d (mision %d centro %d,%d): %d bytes' % (n, mi, cx, cy, d))
    print('%d escenarios, %d distintos' % (n, bad))
    sys.exit(1 if bad else 0)
main()

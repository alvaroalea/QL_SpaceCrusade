#!/usr/bin/env python3
"""T017: genera tests/vectores/t017.txt con el ORACULO Z80 (SkoolKit, sc_sim.PySys) sobre los snapshots de mision de T014:
valoracion del objetivo principal y de la secundaria de las 12 misiones (cab[0x65] / cab[0x67]), umbral de destruccion del objeto (D332)
y eventos 4, 5 y 6 (8D2B, 8D4B, 8D71). Los consume tests/test_t017.c.
Uso (desde la raiz):  tmp/zx/venv/bin/python -I tests/gen_vectores_t017.py [dir_snaps]   (por defecto tmp/sc/t014/snaps; los crea
analisis/spacecrusade/herramientas/sc_t014_snaps.py, ver verificar_t014.sh). Semilla fija. Formato (enteros):
  O mision carrier comp c0..c9 vobj vsec   objetivo / secundaria con los 10 contadores del grupo 1 (carrier: marino con el objeto, comp: compuerta)
  D mision dano destruido pts_k7           D332 con 'dano' sobre el objeto de mision (M4/M5/M12 portatiles se prueban igual)
  E evento tipo pm_in pm_out r6_out r7_out evento 4/5/6 sobre un alien revelado de ese tipo (r5=pm_in, r6=r7=1)"""
import sys, os, random
R = os.path.dirname(os.path.abspath(__file__))
A = os.path.join(R, '..', 'analisis', 'spacecrusade')
sys.path.insert(0, os.path.join(A, 'herramientas'))
from sc_sim import PySys
SN = sys.argv[1] if len(sys.argv) > 1 else os.path.join(R, '..', 'tmp', 'sc', 't014', 'snaps')
G = 0xA7BC; A9 = 0xA9A2
rnd = random.Random(2017)
out = []

def val(s, addr, cont, carrier, comp):
    m = s.mem
    for k, v in enumerate(cont): m[G + 0x30 + k] = v
    m[G + 0x3C + 17 * 3 + 0x10] = 0x80 if carrier else 0
    m[G + 0x0E] = 0x80 if comp else 0
    return s.call(addr, bank=0, IX=G, IY=0x9DBF)['HL']

for n in range(1, 13):
    s = PySys(os.path.join(SN, 'm%02d.z80' % n)); m = s.mem
    obj = m[0xA7AA] | m[0xA7AB] << 8; bon = m[0xA7AC] | m[0xA7AD] << 8
    sets = []
    for k in range(10):                                   # un contador cada vez
        for v in (1, 2, 3, 6, 10, 12, 30, 31):
            c = [0] * 10; c[k] = v; sets.append(c)
    for _ in range(40):                                   # combinaciones aleatorias (sin desbordar 8 bits)
        sets.append([rnd.choice((0, 0, 1, 2, 3, 4, 5, 6, 10, 12, 15, 20, 30, 45)) for _ in range(10)])
    sets.append([0] * 10)
    for c in sets:
        for carrier, comp in ((0, 0), (1, 0), (0, 1)):
            vo = val(s, obj, c, carrier, comp) & 0xFFFF; vs = val(s, bon, c, carrier, comp) & 0xFFFF
            out.append('O %d %d %d %s %d %d' % (n, carrier, comp, ' '.join(str(x) for x in c), vo, vs))
    print('M%d objetivo %04X secundaria %04X' % (n, obj, bon), file=sys.stderr)

# D332: destruccion del objeto de mision (solo las misiones con objeto)
G0 = 0x9DBF
def destruir(n, dmg):
    s = PySys(os.path.join(SN, 'm%02d.z80' % n)); m = s.mem
    x, y = m[0x9DDE], m[0x9DDF]; hl = 0x9EBD + y * 40 + x
    m[hl] = 0x80 | dmg; m[0x9DF4] = dmg
    s.call(0xD332, bank=0, HL=hl, DE=y * 256 + x, IX=G, IY=G0)
    return (0 if (m[0x9DDD] & 0x80) else 1), m[0x9E3C]
for n in (4, 5, 7, 8, 10, 11, 12):
    umb = PySys(os.path.join(SN, 'm%02d.z80' % n)).mem[0xA77A]
    for dmg in range(max(0, umb - 1), umb + 4):
        d, pts = destruir(n, dmg)
        out.append('D %d %d %d %d' % (n, dmg, d, pts))

# eventos 4, 5, 6
def ent(m, i, tipo, pm=5):
    a = A9 + 15 * i
    for j in range(15): m[a + j] = 0
    m[a + 4] = 1; m[a + 5] = pm; m[a + 6] = 1; m[a + 7] = 1; m[a + 8] = tipo; m[a + 9] = tipo; m[a + 0xE] = 0x80
    return a
for k, addr in ((4, 0x8D2B), (5, 0x8D4B), (6, 0x8D71)):
    s = PySys(os.path.join(SN, 'm01.z80')); m = s.mem
    for i in range(40): m[A9 + 15 * i + 8] = 0xFF
    As = {t: ent(m, t, t) for t in range(1, 8)}
    s.call(addr, bank=None, DE=0x0A0A, IX=G, IY=0x9DBF)
    for t, a in As.items():
        out.append('E %d %d 5 %d %d %d' % (k, t, m[a + 5], m[a + 6], m[a + 7]))
open(os.path.join(R, 'vectores', 't017.txt'), 'w').write('\n'.join(out) + '\n')
print(len(out), 'vectores T017')

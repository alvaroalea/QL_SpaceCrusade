#!/usr/bin/env python3
"""T014: verifica en el oraculo Z80 los eventos de alien 4,5,6 (8D2B fallo de androide, 8D4B ataque psiquico, 8D71 asalto mecanico),
la valoracion de objetivo/bonus de las 12 misiones (cab[0x65]/cab[0x67]) y el reparto de tarjetas (7DE1/7DEB).
Uso: sc_t014_eventos.py <dir con snaps mNN.z80 (sc_t014_snaps.py)>"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import PySys
d = sys.argv[1]
A9 = 0xA9A2; G = 0xA7BC
def ent(m, i, tipo, pm=5):
    a = A9 + 15 * i
    for j in range(15): m[a + j] = 0
    m[a + 4] = 1; m[a + 5] = pm; m[a + 6] = 1; m[a + 7] = 1; m[a + 8] = tipo; m[a + 9] = tipo; m[a + 0xE] = 0x80
    return a
# --- eventos 4,5,6 ---
for nombre, addr, esp in (('4 FALLO DE ANDROIDE 8D2B', 0x8D2B, lambda t, pm, a6, a7: (pm, 0, 0) if t in (6, 7) else (pm, 1, 1)),
                          ('5 ATAQUE PSIQUICO 8D4B', 0x8D4B, lambda t, pm, a6, a7: (pm, 0, 0) if t in (1, 2) else (pm, 1, 1)),
                          ('6 ASALTO MECANICO 8D71', 0x8D71, lambda t, pm, a6, a7: (pm * 2, 1, 1) if t in (6, 7) else (pm, 1, 1))):
    s = PySys(os.path.join(d, 'm01.z80')); m = s.mem
    for i in range(40): m[A9 + 15 * i + 8] = 0xFF
    A = {t: ent(m, t, t) for t in range(1, 8)}
    s.call(addr, bank=None, DE=0x0A0A, IX=G, IY=0x9DBF)
    res = {t: (m[a + 5], m[a + 6], m[a + 7]) for t, a in A.items()}
    ok = all(res[t] == esp(t, 5, 1, 1) for t in res)
    print('evento', nombre, 'tipos 1..7 (PM,acc.mov,ataques):', res, 'OK' if ok else 'DISTINTO'); assert ok
# --- valoracion de objetivo/bonus por mision ---
b0 = None
def val(s, addr, cont, ix=G):
    for k, v in enumerate(cont): s.mem[ix + 0x30 + k] = v
    r = s.call(addr, bank=0, IX=ix, IY=0x9DBF)
    return r['HL']
for n in range(1, 13):
    s = PySys(os.path.join(d, 'm%02d.z80' % n)); m = s.mem
    p = None
    # cabecera de mision en A745 (copia): +0x65 objetivo, +0x67 bonus
    obj = m[0xA7AA] | m[0xA7AB] << 8; bon = m[0xA7AC] | m[0xA7AD] << 8
    pr = []
    for k in range(10):
        c = [0] * 10; c[k] = 3
        pr.append((val(s, obj, c), val(s, bon, c)))
    print('M%d obj %04X bonus %04X  (valor al poner contador k=3; k=0..9): obj %s bonus %s' % (n, obj, bon, [p[0] for p in pr], [p[1] for p in pr]))
# --- casos con umbral (1 grupo activo en los snapshots) ---
print('--- casos con umbral (1 grupo) ---')
def caso(n, addr, cont=None, marcar=None):
    s = PySys(os.path.join(d, 'm%02d.z80' % n)); m = s.mem
    for k, v in (cont or {}).items(): m[G + 0x30 + k] = v
    if marcar: marcar(m)
    return s.call(addr, bank=0, IX=G, IY=0x9DBF)['HL']
print('M4 bonus DAA8 c3+c4=10 ->', caso(4, 0xDAA8, {3: 6, 4: 4}), '; =9 ->', caso(4, 0xDAA8, {3: 5, 4: 4}))
def carga(m): m[G + 0x3C + 17 * 3 + 0x10] = 0x80          # marino 3: +0x4C b7 (lleva el objeto)
print('M4/M5 obj DA7C sin objeto ->', caso(4, 0xDA7C), '; marino 3 con +0x4C b7 ->', caso(4, 0xDA7C, None, carga))
print('M6 obj DA99 grupo+0E b7: ->', caso(6, 0xDA99, None, lambda m: m.__setitem__(G + 0x0E, 0x80)), 'sin ->', caso(6, 0xDA99))
print('M7 obj DAC3 (puntos de muerte 14 -> puntuacion<30?) ->', caso(7, 0xDAC3, {0: 14}), '; 30 ->', caso(7, 0xDAC3, {0: 30}))
print('M9 obj DAD8 c8=12 ->', caso(9, 0xDAD8, {8: 12}), '; c8=10 ->', caso(9, 0xDAD8, {8: 10}))
print('M9 bonus DAEB c2=30 ->', caso(9, 0xDAEB, {2: 30}), '; c2=27 ->', caso(9, 0xDAEB, {2: 27}))
print('M11 bonus DAFE c5=6 ->', caso(11, 0xDAFE, {5: 6}), '; c5=4 ->', caso(11, 0xDAFE, {5: 4}))
# --- objeto de mision: destruccion (D332) y ganchos EEFC (M7) / F1CC (M11) ---
print('--- objeto de mision ---')
def destruir(n, dmg):
    s = PySys(os.path.join(d, 'm%02d.z80' % n)); m = s.mem
    x, y = m[0x9DDE], m[0x9DDF]; hl = 0x9EBD + y * 40 + x
    m[hl] = 0x80 | dmg; m[0x9DF4] = dmg
    s.call(0xD332, bank=0, HL=hl, DE=y * 256 + x, IX=G, IY=0x9DBF)
    return dict(umbral=m[0xA77A], pts=m[0xA77B], presente=bool(m[0x9DDD] & 0x80), contador_k7=m[0x9E3C], celda=m[hl], sobrante=m[0x9DF4])
for n in (7, 8, 10, 11, 12):
    umb = PySys(os.path.join(d, 'm%02d.z80' % n)).mem[0xA77A]
    print('M%d dano=umbral(%d):' % (n, umb), destruir(n, umb), '| dano=umbral+1:', destruir(n, umb + 1))
s = PySys(os.path.join(d, 'm07.z80')); m = s.mem
for i in range(5): a = A9 + 15 * i; m[a + 8] = 0; m[a + 9] = 8 if i < 3 else 2; m[a] = 5 + i; m[a + 1] = 5
print('M7 antes: A752=%d, +8 de 5 entidades: %s' % (m[0xA752], [m[A9 + 15 * i + 8] for i in range(5)]))
s.call(0xEEFC, bank=0, IX=G, IY=0x9DBF)
print('M7 tras gancho EEFC: A752=%d, +8: %s (bit7 = libre)' % (m[0xA752], [m[A9 + 15 * i + 8] for i in range(5)]))
s = PySys(os.path.join(d, 'm11.z80')); m = s.mem
s.call(0xF1CC, bank=0, IX=G, IY=0x9DBF); x, y = m[0x9DDE], m[0x9DDF]
print('M11 gancho F1CC: celda del objeto = %02X, (IY+53)=9E12=%d' % (m[0x9EBD + y * 40 + x], m[0x9E12]))

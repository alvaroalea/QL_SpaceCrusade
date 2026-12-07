#!/usr/bin/env python3
"""T014 punto 1: sprites 2D de unidades del tablero (bank4:E0B2 marinos, E14F aliens, E0FC orientacion/giro).
Uso: sc_t014_sprites.py <dir_carga con juego_m1.z80> <dir_analisis> [--verificar]
Salida: assets/graficos/2d/unidades2d_hoja.png (+ .json) y assets/json/unidades2d.json.
Regla (C: oraculo): E0FC(A=orientacion 1..8, BC=base del conjunto) copia 68 B de base+E12F[(A-1)*4] a A561, flags: bit1 -> espejo H (898E), bit0 -> volteo V (89BB)."""
import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import PySys
from sc_png import Canvas, attr_colors
from sc_hoja import guardar
carga, aq = sys.argv[1], sys.argv[2]; verif = '--verificar' in sys.argv
snap = os.path.join(carga, 'juego_m1.z80')
s = PySys(snap); B = [bytes(b) for b in s.mem.banks]
def rd(a, n, bank=4):
    return bytes(B[5][a-0x4000+i] if 0x4000 <= a+i < 0x8000 else B[2][a+i-0x8000] if 0x8000 <= a+i < 0xC000 else B[bank][a+i-0xC000] for i in range(n))
def w16(a, bank=4): d = rd(a, 2, bank); return d[0] | d[1] << 8
ORI = rd(0xE12F, 32)                      # 8 x [off16, flags, 0]
ORI_T = [(ORI[4*i] | ORI[4*i+1] << 8, ORI[4*i+2]) for i in range(8)]
def mirror_h(d):                           # 898E: 32 filas (16 mascara + 16 imagen) de 2 bytes: se intercambian invirtiendo bits
    o = bytearray(d)
    rev = lambda b: int('{:08b}'.format(b)[::-1], 2)
    for r in range(32):
        a, c = d[2+2*r], d[3+2*r]; o[2+2*r] = rev(c); o[3+2*r] = rev(a)
    return bytes(o)
def flip_v(d):                             # 89BB: volteo vertical de mascara (16 filas) e imagen (16 filas)
    o = bytearray(d)
    for base in (2, 34):
        for r in range(16):
            o[base+2*r:base+2*r+2] = d[base+2*(15-r):base+2*(15-r)+2]
    return bytes(o)
def orientar(base_bytes, ori):             # base_bytes: bytes desde 'base' (>= off+68)
    off, fl = ORI_T[ori-1]
    d = base_bytes[off:off+68]
    if fl & 2: d = mirror_h(d)
    if fl & 1: d = flip_v(d)
    return d
def sprite_png(d):
    a = [d[0], d[1], d[66], d[67]]; mask = d[2:34]; img = d[34:66]
    cv = Canvas(16, 16, (0, 0, 0, 0))
    for cy in range(2):
        for cx in range(2):
            ink = attr_colors(a[cy*2+cx])[0]
            for y in range(8):
                for x in range(8):
                    bi = cy*16 + y*2 + cx
                    if (mask[bi] >> (7-x)) & 1: continue
                    cv.set(cx*8+x, cy*8+y, (ink+(255,)) if (img[bi] >> (7-x)) & 1 else (0, 0, 0, 255))
    return cv
# --- conjuntos ---
CDF0 = [w16(0xCDF0 + 2*i) for i in range(12)]
NOMBRES = {0: 'blip (oculto)', 1: 'Gretchin', 2: 'Ork', 3: 'Robagenes', 4: 'Marino del Caos', 5: 'Comandante del Caos', 6: 'Androide',
           7: 'Acorazado cuadrante 0', 8: 'Acorazado cuadrante 1', 9: 'Acorazado cuadrante 2', 10: 'Acorazado cuadrante 3', 11: 'objeto tipo 9 (huevo/panel)'}
# tabla CDF0 indexada por 'tipo' (+8) salvo tipo 7 -> (celda&0x7F)-0x71 (7..10) y tipo 9 -> 11 (E176-E17D).  Los indices 1..6 estan permutados respecto al orden de memoria.
items = []; meta = []
def ficha(nombre, base, nspr_ori, atrib=None, bank=4):
    data = rd(base, 68*3)
    if atrib is not None:
        data = bytearray(data)
        for k in range(3):
            data[68*k] = data[68*k+1] = atrib; data[68*k+66] = data[68*k+67] = atrib
        data = bytes(data)
    for ori in range(1, 9):
        items.append(('%s o%d' % (nombre, ori), sprite_png(orientar(data, ori)), dict(unidad=nombre, orientacion=ori, base='4:%04X' % base)))
for g, (nom, col) in enumerate((('marino BA (rojo)', 2), ('marino IF (amarillo)', 6), ('marino UM (cian)', 5))):
    ficha(nom, 0xCE08, 3, atrib=col)
for t in range(12):
    ficha(NOMBRES[t], CDF0[t], 3 if t < 7 else 2)
if verif:
    # verificacion con el original: E0FC con BC=base, A=ori compone sobre A4FD (tile de fondo conocido) -> comparar con Python
    import random
    random.seed(1); malos = 0; n = 0
    for base in [0xCE08] + CDF0[:7]:
        for ori in range(1, 9):
            bg = bytes(random.randrange(256) for _ in range(36))
            for i, v in enumerate(bg): s.mem[0xA4FD+i] = v
            # el banco 4 debe estar paginado en C000: sc.call(bank=4) lo hace
            r = s.call(0xE0FC, bank=4, A=ori, BC=base)
            got = bytes(s.mem[0xA4FD+i] for i in range(36))
            sp = orientar(rd(base, 68*3), ori); exp = bytearray(bg)
            for k in (0, 1): exp[k] = (bg[k] ^ sp[k]) & 0x78 ^ sp[k]
            for i in range(32): exp[2+i] = bg[2+i] & sp[2+i]
            for i in range(32): exp[2+i] |= sp[34+i]
            for k in (0, 1): exp[34+k] = (bg[34+k] ^ sp[66+k]) & 0x78 ^ sp[66+k]
            n += 1
            if got != bytes(exp): malos += 1
    print('verificacion E0FC (original) vs Python: %d casos, %d distintos' % (n, malos)); assert malos == 0
if '--sin-salida' in sys.argv: sys.exit()
G = os.path.join(aq, 'assets', 'graficos', '2d'); J = os.path.join(aq, 'assets', 'json')
geo = guardar(os.path.join(G, 'unidades2d_hoja.png'), os.path.join(G, 'unidades2d_hoja.json'), items, 8,
              '15 filas x 8 orientaciones (1..8) de las unidades del tablero 2D (bank4: marinos CE08 x3 colores de grupo, aliens CDF0). Fila = unidad; columna = orientacion (1 arriba, 2 abajo, 3 izquierda, 4 derecha, 5 arriba-izq, 6 arriba-der, 7 abajo-izq, 8 abajo-der). Celda 16x16, separador 1 px, alfa por mascara, pixel 1:1 aspecto 1,0.')
json.dump(dict(
    marinos=dict(base='4:CE08', sprites=3, bytes_por_sprite=68, atributo_grupo={'BA': 2, 'IF': 6, 'UM': 5}, nota='E0B2: C=2 si n<5, 6 si n<10, 5 si no; escribe C en los 6 bytes de atributo (CE08,CE4A,CE4C,CE8E,CE90,CED2)'),
    CDF0=['%04X' % x for x in CDF0], nombres=NOMBRES,
    orientacion=dict(tabla='4:E12F', entradas=[dict(orientacion=i+1, offset_sprite=ORI_T[i][0], espejo_h=bool(ORI_T[i][1] & 2), volteo_v=bool(ORI_T[i][1] & 1)) for i in range(8)]),
    hoja=geo), open(os.path.join(J, 'unidades2d.json'), 'w'), indent=1)
print('ok', len(items), 'sprites')

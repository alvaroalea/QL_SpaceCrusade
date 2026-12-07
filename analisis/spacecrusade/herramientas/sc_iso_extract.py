#!/usr/bin/env python3
"""Extrae todos los graficos del modo isometrico (bank1:C000-F2D6) a hojas PNG + JSON.
Uso: sc_iso_extract.py <snapshot_juego.z80> <dir_analisis>     (snapshot con la mision 1 en curso; bank1 es identico en todas)
Salida: assets/graficos/iso/{iso_celdas,iso_unidades,iso_marinos,iso_objetos_mision,iso_marino_parches,iso_fondo}.png  +  assets/json/iso/*.json
Pixel: tinta (imagen=1) = blanco brillante (atributo 0x47: la vista se rellena con ink 7 paper 0 brillante), imagen=0 = negro, mascara=1 -> alfa 0."""
import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import Sys
from sc_iso import *
from sc_png import Canvas
from sc_hoja import guardar

snap, AQ = sys.argv[1], sys.argv[2]
G = os.path.join(AQ, 'assets', 'graficos', 'iso'); J = os.path.join(AQ, 'assets', 'json', 'iso')
m = Mem(Sys(snap))
WHITE = (255, 255, 255, 255); BLACK = (0, 0, 0, 255)

def canvas(r):
    cv = Canvas(r.w * 8, r.h, (0, 0, 0, 0))
    for y in range(r.h):
        for x in range(r.w * 8):
            bi = y * r.w + x // 8; bit = 7 - x % 8
            if (r.mask[bi] >> bit) & 1: continue
            cv.set(x, y, WHITE if (r.img[bi] >> bit) & 1 else BLACK)
    return cv
def meta(r, **k):
    d = dict(bank=1, addr='%04X' % r.addr, w_bytes=r.w, h_filas=r.h, flags='%02X' % r.flags, comprimido=r.comp, bytes_en_rom=r.end - r.addr)
    d.update(k); return d

# ---- 1. celdas del tablero (tabla bank1:E3DA indexada por (valor-0x10)*2) + celda vacia DF3B ----
usos = {}
for v in range(0x11, 0x2A):
    usos.setdefault(m.w(0xE3DA + 2 * (v - 0x10)), []).append('%02X' % v)
items = []
for p in sorted(usos):
    r = decode(m, p); items.append(('celda_%04X' % p, canvas(r), meta(r, valores_de_celda=usos[p])))
r = decode(m, 0xDF3B); items.append(('fuera_de_mapa_DF3B', canvas(r), meta(r, valores_de_celda=['(fuera del mapa 40x40)'])))
g = guardar(os.path.join(G, 'iso_celdas.png'), os.path.join(J, 'iso_celdas.json'), items, 6,
    'Registros de celda de la vista isometrica. Valor de celda v (0x11..0x29, sin bit 7) -> puntero en la tabla bank1:E3DA[(v-0x10)*2 & 0xFF]. 0x00-0x0E,0x10: no dibujan (suelo = fondo); 0x0F: registro de mision (iso_objetos_mision, A7B0); 0x30-0x3F: marinos (iso_marinos); 0x40-0x77: unidades (iso_unidades). Origen del dibujo: ver 10_ui_iso.md (posicion = baja-izquierda, flags: bit7 +8 px x, bit6 -8 px x, bit5 +8 y, bits0-4 sube la base).')
print('celdas', g)

# ---- 2. unidades (tabla bank1:E244, indice (IX+8) = clase; orientacion (IX+2) -> E23A) ----
CL = {}
for cl in (1, 2, 3, 4, 5, 6, 7, 9):
    CL[cl] = (m.w(0xE244 + 4 * cl), m.w(0xE246 + 4 * cl))
items = []
for cl, (p0, p1) in CL.items():
    for ori in (1, 2, 3, 4):
        C = m.b(0xE23A + ori)
        p = p0 if C & 1 else p1
        r = decode(m, p); rr = mirror(r) if C & 2 else r
        items.append(('clase%d_ori%d' % (cl, ori), canvas(rr), meta(r, clase=cl, orientacion=ori, ptr_normal='%04X' % p0, ptr_alterno='%04X' % p1, usa='normal' if C & 1 else 'alterno', espejo=bool(C & 2), codigo_E23A=C)))
g = guardar(os.path.join(G, 'iso_unidades.png'), os.path.join(J, 'iso_unidades.json'), items, 4,
    'Unidades (aliens, androide, acorazado, objeto clase 9) ya orientadas: fila = clase (IX+8) 1,2,3,4,5,6,7,9; columna = orientacion (IX+2) 1..4. Registro: bank1:E244[4*clase + (0|2)]; C=bank1:E23A[orientacion]: bit0 -> puntero normal (1) o alterno (0); bit1 -> espejo horizontal. Clase 0: vacio (CE3E), 8: ninguno (mision), 9: E268/E26A (parche de mision, aqui el de la mision 1).')
print('unidades', g)

# ---- 3. marinos (tabla bank1:E130, filas de 9 B: flag, cuerpo, 3 parches de comandante) ----
base = {}; pat = {}; parches = {}
for k in range(24):
    row = 0xE130 + 9 * k
    flag = m.b(row); body = decode(m, m.w(row + 1))
    base[k] = (mirror(body) if flag & 1 else body, body, flag)
    for gi in range(3):
        pp = m.w(row + 3 + 2 * gi)
        if pp:
            rp = patch(body, m, pp)
            pat[(k, gi)] = (mirror(rp) if flag & 1 else rp, pp)
            parches['%04X' % pp] = [m.b(pp), m.b(pp + 1)]
# Hoja de 16 filas x 12 columnas: fila = rol * 8 + direccion (0..7 = marinos normales, 8..15 = comandante; direcciones 1 N, 2 S, 3 O, 4 E, 5 NE, 6 NO, 7 SE, 8 SO),
# columna = equipo * 3 + animacion (animacion 0..2 = pose IX+3E + 8 * animacion), equipo 0 = renegados (mision 2), 1..3 = capitulos 0..2 (grupo 0..2 del original).
# El Spectrum solo tiene un cuerpo por pose y la insignia del comandante de cada grupo (parche): el cuerpo es la copia de partida de los marinos normales de todos los
# equipos y del comandante de los renegados; el comandante de cada capitulo lleva su insignia. Cada copia se retoca despues por separado.
items = []
for rol in range(2):
    for d in range(8):
        for team in range(4):
            for anim in range(3):
                k = d + 8 * anim
                rb, body, flag = base[k]
                cv, pp = rb, None
                if rol == 1 and team >= 1 and (k, team - 1) in pat: cv, pp = pat[(k, team - 1)]
                ex = dict(fila=k, indice_IX3E=k + 1, espejo=bool(flag & 1), equipo=team, rol='comandante' if rol else 'normal')
                if pp: ex['parche'] = '%04X' % pp
                items.append(('eq%d_%s_p%02d' % (team, 'cmd' if rol else 'nor', k + 1), canvas(cv), meta(body, **ex)))
g = guardar(os.path.join(G, 'iso_marinos.png'), os.path.join(J, 'iso_marinos.json'), items, 12,
    'Marinos (cuerpo 3x27 .. 5x28 bytes). Fila k de bank1:E130 (9 B: flag, ptr cuerpo, 3 ptr parche); k = (IX+3E del marino)-1 (valores de 9E16+2m). flag bit0 = espejo horizontal. El comandante (m=0,5,10 de cada grupo = grupo 0,1,2) aplica el parche [offset, longitud, datos] sobre mascara+imagen (A500+offset) -> insignia. Celda 0x30+m en el tablero. Hoja reorganizada: 16 filas (0..7 marinos normales, 8..15 comandante; direccion = pose 1..8: 1 N, 2 S, 3 O, 4 E, 5 NE, 6 NO, 7 SE, 8 SO) x 12 columnas (equipo 0 = renegados de la mision 2, 1..3 = capitulos 0..2; 3 animaciones por equipo: pose +0, +8, +16). Las celdas que el Spectrum no tiene son COPIAS del cuerpo.')
print('marinos', g)

# ---- 4. objetos de mision (punteros por mision) ----
mj = json.load(open(os.path.join(AQ, 'assets', 'json', 'misiones.json')))['misiones']
usos = {}
for mm in mj:
    h = bytes.fromhex(mm['cabecera_A745_119B'])
    for off, quien in ((0x6B, 'A7B0 (celda 0x0F)'), (0x71, 'A7B6 (unidad clase 9, E268/E26A)')):
        p = h[off] | h[off + 1] << 8
        if p: usos.setdefault(p, []).append('M%d %s' % (mm['n'], quien))
items = []
for p in sorted(usos):
    r = decode(m, p); items.append(('mision_%04X' % p, canvas(r), meta(r, usada_por=usos[p])))
g = guardar(os.path.join(G, 'iso_objetos_mision.png'), os.path.join(J, 'iso_objetos_mision.json'), items, 5,
    'Registros graficos propios de mision: cabecera +0x6B (A7B0) = registro de la celda 0x0F, +0x71 (A7B6) = registro de la unidad clase 9 (se escriben en bank1:E264/E266 y E268/E26A al iniciar la mision).')
print('mision', g)

# ---- 5. parches de marino (lista [offset,len,datos]) y fondo ----
pat = bytes(m.b(0xE309 + i) for i in range(64))
cv = Canvas(32, 16, (0, 0, 0, 255))
for y in range(16):
    for x in range(32):
        if (pat[y * 4 + x // 8] >> (7 - x % 8)) & 1: cv.set(x, y, WHITE)
nota = 'patron de 4 B x 16 lineas (mosaico del suelo); el buffer 0xAE00 (32 B/linea) se rellena desde la columna de byte 2 con repeticion de 4 B; la vista usa bytes 4..21'
# 8 copias identicas (2 filas x 4 columnas): la vista 3D usa una loseta por tipo de suelo (pasillo, plataformas de desembarco...) y cada una se retoca por separado
guardar(os.path.join(G, 'iso_fondo.png'), os.path.join(J, 'iso_fondo.json'), [('suelo_%d' % i, cv, dict(bank=1, addr='E309', bytes=64, nota=nota)) for i in range(8)], 4,
    'Patron de fondo (suelo en rejilla) replicado por bank1:E2D1 en todo el buffer; blanco = bit 1. Ocho copias identicas (2 filas x 4 columnas, losetas 0..7).')

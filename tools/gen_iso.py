#!/usr/bin/env python3
"""gen_iso.py - genera src/data/iso_tab.c/.h (tablas del modo isometrico, T013) a partir de assets/build/iso.json (claves del paquete iso)
y de analisis/spacecrusade/assets/json/iso/*.json (geometria ZX: ancho en bytes, filas y flags de cada registro grafico de bank1).
Uso: python3 -I tools/gen_iso.py   (desde la raiz del proyecto)."""
import json, os, re
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
J = os.path.join(R, 'analisis', 'spacecrusade', 'assets', 'json', 'iso')
iso = json.load(open(os.path.join(R, 'assets', 'build', 'iso.json')))['imagenes']
hojas = {h: json.load(open(os.path.join(J, h + '.json')))['items'] for h in ('iso_celdas', 'iso_unidades', 'iso_marinos', 'iso_objetos_mision', 'iso_fondo')}
n = len(iso)
key = {}                       # 'hoja/item' -> clave
meta = [(0, 0, 0)] * n
for e in iso:
    hoja, it = e['nombre'].split('/')
    key[e['nombre']] = e['clave']
    for x in hojas[hoja]:
        if x['nombre'] == it:
            if hoja == 'iso_fondo': meta[e['clave']] = (4, 16, 0)
            else: meta[e['clave']] = (x['w_bytes'], x['h_filas'], int(x['flags'], 16))
NONE = 65535                  # sin imagen (las claves pasan de 255)
cell = [NONE] * 128
for x in hojas['iso_celdas']:
    if x['nombre'].startswith('fuera'): continue
    for v in x['valores_de_celda']:
        if re.fullmatch(r'[0-9A-Fa-f]{2}', v): cell[int(v, 16) & 0x7F] = key['iso_celdas/' + x['nombre']]
unit = [[NONE] * 4 for _ in range(8)]
for x in hojas['iso_unidades']:
    ci = x['clase'] - 1 if x['clase'] <= 7 else 7
    unit[ci][x['orientacion'] - 1] = key['iso_unidades/' + x['nombre']]
mar = [[NONE] * 4 for _ in range(24)]       # [pose][juego]: juego 0 = superpuesto del comandante, 1..3 = capitulos 0..2 (la hoja ya no lleva filas de comandante)
for x in hojas['iso_marinos']:
    if x['rol'] != 'normal': continue
    mar[x['indice_IX3E'] - 1][x['equipo']] = key['iso_marinos/' + x['nombre']]
assert all(v != NONE for r in mar for v in r), 'faltan marinos en iso.json'
for r in mar:     # el superpuesto va justo encima del cuerpo: misma geometria (ancho, filas, flags) en los 4 juegos
    assert len(set(meta[k] for k in r)) == 1, 'geometria distinta entre juegos de marinos'
obj = [NONE] * 12
for x in hojas['iso_objetos_mision']:
    for u in x['usada_por']:
        m = re.match(r'M(\d+) A7B0 \(celda 0x0F\)', u)
        if m: obj[int(m.group(1)) - 1] = key['iso_objetos_mision/' + x['nombre']]
def arr(a): return ', '.join(str(v) for v in a)
assert [key['iso_fondo/suelo_%d' % i] for i in range(8)] == list(range(key['iso_fondo/suelo_0'], key['iso_fondo/suelo_0'] + 8)), 'las 8 losetas del suelo deben tener claves consecutivas'
c = ['/* GENERADO por tools/gen_iso.py: no editar. Tablas del modo isometrico (T013). */', '#include "iso_tab.h"', '',
     '/* geometria ZX de cada imagen de iso.bin (clave): ancho en bytes, filas, flags del registro grafico de bank1 */',
     'const unsigned char iso_meta[ISO_NKEYS][3] = {']
c += ['    { %d, %d, %d },' % m for m in meta]
c += ['};', '', '/* valor de celda (v & 0x7F) -> clave de la imagen (65535 = nada) */', 'const unsigned short iso_cellkey[128] = {']
c += ['    ' + arr(cell[i:i + 16]) + ',' for i in range(0, 128, 16)]
c += ['};', '', '/* [clase 1..7 -> 0..6, 9 -> 7][orientacion-1] -> clave (ya orientadas) */', 'const unsigned short iso_unitkey[8][4] = {']
c += ['    { %s },' % arr(r) for r in unit]
c += ['};', '', '/* [pose IX+3E - 1][juego] -> clave; juego 0 = superpuesto del comandante (se pinta encima del cuerpo), 1..3 = capitulo 0..2 */', 'const unsigned short iso_marinkey[24][4] = {']
c += ['    { %s },' % arr(r) for r in mar]
c += ['};', '', '/* mision 1..12 -> clave del objeto de la celda 0x0F (65535 = ninguno) */', 'const unsigned short iso_objkey[12] = { %s };' % arr(obj), '']
open(os.path.join(R, 'src', 'data', 'iso_tab.c'), 'w').write('\n'.join(c))
h = ['/* GENERADO por tools/gen_iso.py: no editar. */', '#ifndef ISO_TAB_H', '#define ISO_TAB_H', '#define ISO_NKEYS %d' % n,
     '#define ISO_KEY_FUERA 20', '#define ISO_KEY_FONDO %d' % key['iso_fondo/suelo_0'], '#define ISO_NFONDO 8', '#define ISO_NONE 65535',
     'extern const unsigned char iso_meta[ISO_NKEYS][3];', 'extern const unsigned short iso_cellkey[128];',
     'extern const unsigned short iso_unitkey[8][4];', 'extern const unsigned short iso_marinkey[24][4];', 'extern const unsigned short iso_objkey[12];', '#endif', '']
open(os.path.join(R, 'src', 'data', 'iso_tab.h'), 'w').write('\n'.join(h))
print('iso_tab.c: %d imagenes, %d celdas, obj %s' % (n, sum(1 for v in cell if v != NONE), obj))

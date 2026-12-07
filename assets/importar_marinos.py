#!/usr/bin/env python3 -I
"""Importa la hoja de marinos isometricos (8 filas x 12 columnas: solo marinos normales; el comandante se pinta dos veces, sin filas propias; ver sc_iso_extract.py) a Original/iso_marinos.png + hojas/iso_marinos.json.
Las celdas van pegadas al pie (la hoja tiene "alinear": "abajo"). Uso: python3 -I importar_marinos.py ../analisis/spacecrusade/assets
(importar_analisis.py pega arriba-izquierda y no sirve para esta hoja)."""
import json, os, sys
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, AQUI)
import hojas
from PIL import Image
A = sys.argv[1]
j = json.load(open(os.path.join(A, 'json', 'iso', 'iso_marinos.json')))
png = Image.open(os.path.join(A, 'graficos', 'iso', 'iso_marinos.png')).convert('RGBA')
its = [i for i in j['items'] if i['rol'] == 'normal']        # filas 0..7 de la hoja del analisis (las 8..15 son el comandante: ya no se usan)
cel = [png.crop((i['x'], i['y'], i['x'] + i['w'], i['y'] + i['h'])) for i in its]
hj = json.load(open(os.path.join(AQUI, 'hojas', 'iso_marinos.json')))
hj.update(descripcion=j['descripcion'], columnas=j['columnas'], nombres=['iso_marinos/%s' % i['nombre'] for i in its], tam=[[i['w'], i['h']] for i in its])
hojas.componer_hoja(hj, cel, j['celda_w'], j['celda_h']).save(os.path.join(AQUI, 'Original', 'iso_marinos.png'))
json.dump(hj, open(os.path.join(AQUI, 'hojas', 'iso_marinos.json'), 'w'), indent=1)
print('iso_marinos', len(cel), 'celdas')

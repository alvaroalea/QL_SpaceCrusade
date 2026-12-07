#!/usr/bin/env python3 -I
"""Importa las hojas de UI e iso de analisis/<juego>/assets a Original/<hoja>.png + hojas/<hoja>.json.
Uso: python3 -I importar_analisis.py ../analisis/spacecrusade/assets"""
import json, os, shutil, sys
AQUI = os.path.dirname(os.path.abspath(__file__))
A = sys.argv[1]
SETS = [  # (subdir, png, json, nombre, paquete, escala_y)
    ('ui', 'marco_tiles_hoja.png', 'marco_tiles.json', 'marco_tiles', 'ui', 11 / 8),
    ('ui', 'fuente_grande_hoja.png', 'fuente_grande.json', 'fuente_mini', 'ui', 21 / 16),
    ('ui', 'ui_bloques_hoja.png', 'ui_bloques.json', 'ui_bloques', 'ui', 21 / 16),
    ('ui', 'ui_bloques_grandes_hoja.png', 'ui_bloques_grandes.json', 'ui_bloques_grandes', 'ui', 21 / 16),
    ('ui', 'tablero_marco_tileset_hoja.png', 'tablero_marco.json', 'tablero_marco_tileset', 'ui', 11 / 8),
    ('iso', 'iso_celdas.png', 'iso_celdas.json', 'iso_celdas', 'iso', 21 / 16),
    ('iso', 'iso_unidades.png', 'iso_unidades.json', 'iso_unidades', 'iso', 21 / 16),
    ('iso', 'iso_marinos.png', 'iso_marinos.json', 'iso_marinos', 'iso', 21 / 16),
    ('iso', 'iso_objetos_mision.png', 'iso_objetos_mision.json', 'iso_objetos_mision', 'iso', 21 / 16),
    ('iso', 'iso_fondo.png', 'iso_fondo.json', 'iso_fondo', 'iso', 21 / 16)]
for sub, png, js, nom, paq, sy in SETS:
    j = json.load(open(os.path.join(A, 'json', sub, js)))
    it = j['items']
    cfg = dict(descripcion=j['descripcion'], origen='analisis/%s/%s' % (sub, png), celda=[j['celda_w'], j['celda_h']],
               columnas=j['columnas'], separador=j['separador'], salida='celdas', paquete=paq, escala_y=sy,
               nombres=['%s/%s' % (nom, i['nombre']) for i in it], tam=[[i['w'], i['h']] for i in it])
    json.dump(cfg, open(os.path.join(AQUI, 'hojas', nom + '.json'), 'w'), indent=1)
    shutil.copyfile(os.path.join(A, 'graficos', sub, png), os.path.join(AQUI, 'Original', nom + '.png'))
    print(nom, len(it), 'celdas')

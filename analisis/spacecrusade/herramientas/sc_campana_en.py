#!/usr/bin/env python3
"""OBSOLETO (los textos del juego ya van en assets/game_en.ini y la ficha solo lleva la cabecera): genera campanas/classic_en (campana inglesa) a partir de campanas/clasica_es (mapas, reglas y entidades, que no cambian) y de los
textos de la edicion inglesa del original (assets/json_en/textos.json, salida de sc_textos_en.py desde ref/Space Crusade - 128k.tzx).
Solo hace falta una vez: despues los .txt de campanas/classic_en se editan a mano.
Uso (desde la raiz): python3 -I analisis/spacecrusade/herramientas/sc_campana_en.py"""
import json, os, re, sys

R = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
ES, EN = os.path.join(R, 'campanas', 'clasica_es'), os.path.join(R, 'campanas', 'classic_en')
J = lambda *p: json.load(open(os.path.join(R, 'analisis', 'spacecrusade', 'assets', *p), encoding='utf-8'))
tes, ten = J('json', 'textos.json'), J('json_en', 'textos.json')
ces, cen = [x['texto'] for x in tes['cadenas_bank3_C000_CDB5']], [x['texto'] for x in ten['cadenas_bank3_C000_CCE7']]

def limpia(s):
    s = re.sub(r'\\x[0-9a-fA-F]{2}', '', s)
    return re.sub(r'(?i)abo?sr?o?r?bealmas', 'Robagenes', s)
L = lambda s: limpia(s).strip()
assert len(ces) == 110 and len(cen) == 106

# indices de las cadenas del original: la espanola tiene 4 cadenas mas (mensajes de la barra de estado de 19 B con tabla propia y alguna cinta) en el
# bloque de las misiones secundarias; las de 0..99 coinciden salvo ese desplazamiento (comprobado abajo con los textos de cada mision)
SEC_ES, SEC_EN = 100, 96
def sec(i): return i - SEC_ES + SEC_EN

os.makedirs(EN, exist_ok=True)
for n in range(1, 13):
    t = open(os.path.join(ES, 'mision_%02d.txt' % n), encoding='utf-8').read()
    def val(k): return re.search(r'^%s = (.*)$' % k, t, re.M).group(1)
    s_es = val('secundaria').replace('\\n', '\n')
    i = [k for k in range(SEC_ES, 110) if L(ces[k]) == s_es.strip()]
    assert len(i) == 1, (n, s_es)
    nuevo = {'titulo': re.sub(r'\d+$', '', L(cen[83 + n])),
             'secundaria': L(cen[sec(i[0])]).replace('\n', '\\n')}
    for k in ('objeto', 'entidad9'):
        v = val(k).strip()
        if v:
            j = [x for x in range(56, 65) if L(ces[x]) == v]
            assert len(j) == 1, (n, k, v)
            v = L(cen[j[0]])
        nuevo[k] = v
    for k, v in nuevo.items():
        t = re.sub(r'^%s = .*$' % k, lambda m: '%s = %s' % (k, v), t, flags=re.M)
    brief = limpia(ten['briefings_bank3_D214_comprimido'][n - 1]).strip('\n')
    t = re.sub(r'(\[briefing\]\n).*?(\n\n\[reglas\])', lambda m: m.group(1) + brief + m.group(2), t, flags=re.S)
    t = t.replace('campanas/clasica_es', 'campanas/classic_en').replace('spacecrusade_s_', 'spacecrusade_e_')
    open(os.path.join(EN, 'mision_%02d.txt' % n), 'w', encoding='utf-8').write(t)

informes = [re.sub(r'\n\n+', '\n', limpia(x)).strip('\n') for x in ten['informes_fin_mision_bank3_CDB6_comprimido']]
msg = [L(x) for x in ten['mensajes_barra_estado_C568_19B']]
rango = [L(cen[i]) for i in range(68, 74)]
grupo = [L(cen[65]), L(cen[66]), L(cen[67])]
alien = [L(cen[74])] + [L(cen[i]) for i in range(75, 82)] + ['RUBBLE']          # 8 (escombros): la cadena 83 inglesa esta en blanco
menu = ['{4}' + ' '.join(L(cen[2]).split()), '{4}' + ' '.join(L(cen[1]).split()), '{5}' + ' '.join(L(cen[0]).split())]
titulo = [re.sub(r'\\x0([0-7])', r'{\1}', l).rstrip() for l in cen[33].split('\n')]
# 18 lineas: la inglesa trae 17 (con "Programming by" etc. sin la linea de la version QL): se anade como en la campana espanola
k = [i for i, l in enumerate(titulo) if 'Programming' in l][0]
while not titulo[k - 1].strip(): k -= 1
titulo[k:] = ['{3}  QL version   -{5} A.Alea & Claude', '{3}  Programming  -{5} Paul Hiley', '{3}  Graphics by  -{5} Ade Carless',
              '{3}  Produced by  -{5} Peter J. Cook', '{3}  Music by     -{5} IMAGITEC']
frases = ['ganada = ' + ' '.join(L(cen[16]).split()), 'perdida = ' + ' '.join(L(cen[17]).split()), 'titulo_informe = ' + L(cen[15]),
          'minimos = ' + ' '.join(L(cen[26]).split()).rstrip()]
O = ['# Space Crusade QL - campaign. Format: doc/campanas.md (in Spanish)', '', '[campana]', 'titulo = Space Crusade - Classic campaign',
     'autor = Space Crusade QL', 'idioma = en', 'descripcion = The 12 missions of the original game (English edition).', '', '[misiones]',
     '# N = binary_file  source_text']
O += ['%d = spacecrusade_e_sc%X mision_%02d.txt' % (n, n, n) for n in range(1, 13)]
O += ['', '[informe]', '# the 13 end-of-mission texts, separated by a line with ---, 30 columns at most', '\n---\n'.join(informes)]
O += ['', '[mensajes]', '# status bar (18 columns)'] + msg
O += ['', '[rangos]'] + rango + ['', '[grupos]'] + grupo + ['', '[aliens]', '# 0 unknown, 1..7 types, 8 rubble'] + alien
O += ['', '[menu]', '# the three main menu buttons (chapters, mission, expansion); {N} = ink (4 green, 5 cyan...), 26 columns at most'] + menu
O += ['', '[titulo]', '# title screen text, one line per cell row from row 6 (below the logo); {N} changes the ink and lasts for the following lines'] + titulo
O += ['', '[frases]'] + frases
open(os.path.join(EN, 'spacecrusade_e_cam.txt'), 'w', encoding='utf-8').write('\n'.join(O) + '\n')
print('campanas/classic_en generada')

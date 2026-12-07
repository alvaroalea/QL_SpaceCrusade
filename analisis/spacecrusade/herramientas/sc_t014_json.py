#!/usr/bin/env python3
"""T014: genera assets/json/misiones_reglas.json y assets/json/cartas_eventos.json.
Datos de mision: del registro de bank0 (E1A8 -> cabecera de 0x77 B + codigo + listas) y de un snapshot por mision (sc_t014_snaps.py).
Semantica: escrita a mano en este fichero a partir de 11_misiones_cartas.md (cada entrada marca C = confirmado en oraculo, L = lectura de codigo).
Uso: sc_t014_json.py <dir_carga (bank*.bin)> <dir_snaps mNN.z80> <dir_analisis>"""
import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import PySys
carga, snaps, aq = sys.argv[1:4]
B0 = open(os.path.join(carga, 'bank0.bin'), 'rb').read(); B3 = open(os.path.join(carga, 'bank3.bin'), 'rb').read()
g = lambda a: B0[a - 0xC000]; w = lambda a: g(a) | g(a + 1) << 8
def cstr(a):
    if not a: return None
    o = a - 0xC000; e = B3.index(b'\0', o); return B3[o:e].decode('latin-1').strip()
OBJ = {0xDA5A: ('c6', 'puntos de muerte del Acorazado (contador k6 = grupo+0x36)'), 0xDA60: ('c5', 'puntos de muerte del Androide (k5 = +0x35)'),
       0xDA66: ('c9+c3+c4', 'k9 (+0x39, bajas propias; cab[0x38]=0 siempre) + k3 (Marino del Caos) + k4 (Comandante del Caos)'),
       0xDA76: ('c8', 'k8 (+0x38): puntos acumulados por destruir entidades de tipo 9 (cab[0x29] cada una)'),
       0xDA7C: ('portador', '20 si algun marino del grupo tiene +0x4C b7 (lleva el objeto; no se comprueba posicion ni que siga vivo)'),
       0xDA93: ('c7', 'k7 (+0x37): cab[0x36] puntos al destruir el objeto de mision (D332)'),
       0xDA99: ('compuerta', '0x80 si grupo+0x0E b7 (se abrio una puerta contigua a casilla 0x20 = vacio exterior)'),
       0xDAA2: ('c2', 'puntos de muerte de Robagenes (k2 = +0x32)'), 0xDAA8: ('c3+c4==10', '20 si k3+k4 == 10 (cinco Marinos del Caos muertos con 2 pts cada uno)'),
       0xDAB8: ('c6+c5', 'Acorazado + Androide'),
       0xDAC3: ('puntuacion>=30 (1 grupo)', 'valor = puntuacion del grupo (9421); con 1 grupo activo 0 si < 30'),
       0xDAD8: ('c8==12 (1 grupo)', 'k8; con 1 grupo solo vale si == 12 (6 huevos x 2 pts)'),
       0xDAEB: ('c2>=30 (1 grupo)', 'k2; con 1 grupo solo vale si >= 30 (10 Robagenes x 3 pts)'), 0xDAFE: ('c5==6', '20 si k5 == 6 (3 Androides x 2 pts)')}
M = []
for n in range(1, 13):
    p = w(0xE1A8 + 2 * (n - 1)); h = B0[p - 0xC000:p - 0xC000 + 0x77]
    s = PySys(os.path.join(snaps, 'm%02d.z80' % n)); m = s.mem
    ents = []
    for i in range(41):
        a = 0xA9A2 + 15 * i if i < 40 else 0xABFA
        e = [m[a + j] for j in range(15)]
        if e[8] != 0xFF or i == 40: ents.append(dict(idx=i, x=e[0], y=e[1], tipo_real=e[9], estado_tipo=e[8], vida=e[4], orientacion=e[2], visible=bool(e[14] & 0x80)))
    obj, bon = w(p + 0x65), w(p + 0x67)
    pts = {t: h[5 + 4 * t] for t in range(1, 8)}; cnt = {t: [h[5 + 4 * (t - 1) + gg] for gg in (1, 2, 3)] for t in range(1, 9)}
    puertas = []
    for k in (0, 1):
        pass
    lst = []; a = w(p + 0x5D); cur = []; 
    body = B0[a - 0xC000:p - 0xC000 + 0x200]
    i = 0; listas = [[], []]; li = 0
    while li < 2 and i + 1 < len(body):
        if body[i] == 0xFF: li += 1; i += 1; continue
        listas[li].append((body[i], body[i + 1])); i += 2
    def cel(x, y): return m[0x9EBD + y * 40 + x] & 0x7F if 0 <= x < 40 and 0 <= y < 40 else None
    ext = []
    for tipo, lt in (('H', listas[0]), ('V', listas[1])):
        for (x, y) in lt:
            x &= 0x7F; cs = [(x, y), (x + 1, y)] if tipo == 'H' else [(x, y), (x, y + 1)]
            if any(cel(cx + dx, cy + dy) == 0x20 for cx, cy in cs for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))): ext.append(dict(tipo=tipo, x=x, y=y))
    M.append(dict(mision=n, puertas_exteriores_vecino_0x20=ext, registro='0:%04X' % p, cab_bytes_0_4=h[:5].hex(),
        puntos_minimos=w(p + 0x75), limite_turnos=40,
        aliens_por_tipo_y_grupos={str(t): cnt[t] for t in cnt}, puntos_por_muerte_tipo={str(t): pts[t] for t in pts}, puntos_por_destruir_tipo9=h[0x29], armadura_tipo9=h[0x2A],
        acorazado=dict(presente=bool(h[0x1E]), x=h[0x2B], y=h[0x2C]) ,
        zona_objetivo_rect=dict(x=h[0x2D], y=h[0x2E], w=h[0x2F], h=h[0x30]) if h[0x2F] or h[0x30] else None,
        objeto=dict(presente=bool(h[0x33] & 0x80), x=h[0x31], y=h[0x32], portatil=bool(h[0x34] & 0x80), umbral_dano=h[0x35], puntos_al_destruir=h[0x36],
                    nombre=cstr(w(p + 0x6D)), gancho_destruir_o_soltar='0:%04X' % w(p + 0x63) if w(p + 0x63) else None, sprite_bank4='4:%04X' % w(p + 0x69) if w(p + 0x69) else None),
        multiplicador_supervivientes=h[0x37], puntos_por_baja_propia=h[0x38],
        nombre_entidad_tipo9=cstr(w(p + 0x73)),
        objetivo_principal_rutina='0:%04X' % obj, objetivo_principal=dict(zip(('formula', 'detalle'), OBJ[obj])),
        secundaria_rutina='0:%04X' % bon, secundaria=dict(zip(('formula', 'detalle'), OBJ[bon])), secundaria_texto=cstr(w(p + 0x5F)).replace('\n', ' '),
        init_rutina='0:%04X' % w(p + 0x61) if w(p + 0x61) else None,
        puertas_listas=dict(horizontales_xy=listas[0], verticales_xy=listas[1], nota='pares (x,y) de la lista A7A2; 1a lista: la puerta ocupa (x,y),(x+1,y); 2a: (x,y),(x,y+1); bit 7 de x = abierta'),
        entidades_iniciales_1_grupo_BA=[e for e in ents if e['tipo_real'] in (7, 9, 4, 5) or e['estado_tipo'] in (4, 5, 9)]))
J = os.path.join(aq, 'assets', 'json')
json.dump(dict(descripcion='Reglas propias de cada mision (T014). Origen: registro bank0 E1A8[n] (cabecera 0x77 B + listas) y snapshot de mision (oraculo Z80, 1 grupo Blood Angels). Ver 11_misiones_cartas.md.', misiones=M),
          open(os.path.join(J, 'misiones_reglas.json'), 'w'), indent=1, ensure_ascii=False)
print('misiones_reglas.json', len(M))

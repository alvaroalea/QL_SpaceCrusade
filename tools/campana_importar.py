"""OBSOLETO (formato anterior de plataformas y fichas): campana_importar.py - genera la campana clasica (campanas/clasica_es/*.txt) a partir de los JSON del analisis del Spectrum
(analisis/spacecrusade/assets/json) y comprueba la ida y vuelta: texto -> binario == datos originales, byte a byte.
Lo usa campana.py (orden `importar`). Solo hace falta una vez; despues se edita el texto."""
import json
import os
import re

N = 40


def limpia(s):
    s = re.sub(r'\\x[0-9a-fA-F]{2}', '', s)                         # codigos de color/posicion del original
    return re.sub(r'(?i)abo?sr?o?r?bealmas', 'Robagenes', s)       # glosario del proyecto (doc/glosario.md)


def importar(jdir, dst, C):
    J = lambda *p: json.load(open(os.path.join(jdir, *p), encoding='utf-8'))
    tx, rt, mr = J('textos.json'), J('reglas_tablas.json'), J('misiones_reglas.json')['misiones']
    cad = tx['cadenas_bank3_C000_CDB5']
    por_dir = dict((x['addr'], x['texto']) for x in cad)

    def por_ptr(cab, off):
        p = cab[off] | (cab[off + 1] << 8)
        if not p:
            return ''
        t = por_dir.get('%04X' % p)
        if t is None:
            return ''
        return limpia(t).strip()

    titulos = [limpia(re.sub(r'^\\x[0-9a-fA-F]{2}', '', cad[i]['texto'])).strip() for i in range(84, 96)]
    titulos = [re.sub(r'\d+$', '', t) for t in titulos]
    briefs = [limpia(x) for x in tx['briefings_bank3_D214_comprimido']]
    os.makedirs(dst, exist_ok=True)
    originales = []
    for n in range(1, 13):
        d = J('misiones', 'mision_%02d.json' % n)
        cab = bytes.fromhex(d['cabecera_A745_119B'])
        mapa = d['mapa_tiles_40x40']
        ents = [bytes.fromhex(e['raw']) for e in d['entidades_A9A2']]
        rg = [m for m in rt['misiones'] if m['mision'] == n][0]
        rx = mr[n - 1]
        originales.append((mapa, cab, ents))
        # ---- reglas ----
        v, p = rg['ventana_aparicion_x0_y0_w_h_cab2_5'], rg['puntos_por_muerte_tipo_1_7']
        ob, ac = rx['objeto'], rx['acorazado']
        reglas = {'ranuras': [rg['ranuras_entidad_iniciales_cab0']], 'refuerzos': [rg['refuerzos_por_turno_cab1']], 'aparicion': v,
                  'puntos_muerte': p, 'umbral': [rg['umbral_dano_objetivo_cab35']], 'puntos_objetivo': [rg['puntos_objetivo_cab36']],
                  'puntos_superviviente': [rg['puntos_por_superviviente_cab37']], 'puntos_baja': [rg['puntos_por_baja_cab38']],
                  'puntos_minimos': [rg['puntos_minimos_cab75']], 'puntos_tipo9': [rx['puntos_por_destruir_tipo9']],
                  'armadura_tipo9': [rx['armadura_tipo9']]}
        # ---- arte ----
        base = list(mapa)
        for e in ents:                                              # unidades dibujadas en el mapa: el tile de abajo esta en +3
            if e[14] & 0x80:
                pass
        for i, e in enumerate(ents):
            if e[14] & 0x80:
                if base[e[1] * N + e[0]] != 0x40 + i:
                    raise C.Error('M%d: entidad %d dibujada pero el mapa tiene %02X' % (n, i, base[e[1] * N + e[0]]))
                base[e[1] * N + e[0]] = e[3]
        g0 = list(cab[0x39:0x39 + 4])
        g = [[' '] * N for _ in range(N)]
        for y in range(N):
            for x in range(N):
                t = base[y * N + x]
                if t in (0x20, 0x21, 0x22):
                    ch = ' '
                elif t <= 0x07:
                    ch = '.'
                elif t == 0x0E:
                    ch = C.SUELO_E
                elif t == 0x0F:
                    ch = C.SUELO_F
                elif t in (0x08, 0x30, 0x31, 0x32, 0x33, 0x34):
                    ch = 'R'
                elif t in (0x15, 0x11, 0x14):
                    ch = '|'
                elif t in (0x1A, 0x18, 0x12):
                    ch = '-'
                elif 0x10 <= t <= 0x1F:
                    ch = '+'
                elif 0x23 <= t <= 0x26:
                    ch = 'd'
                else:
                    raise C.Error('M%d: tile %02X en (%d,%d) sin letra' % (n, t, x, y))
                g[y][x] = ch
        rx0, ry0, rw, rh = g0
        for y in range(N):
            for x in range(N):
                if g[y][x] == 'R' and not (rx0 <= x < rx0 + rw and ry0 <= y < ry0 + rh):
                    raise C.Error('M%d: casilla de plataforma roja fuera de su rectangulo en (%d,%d)' % (n, x, y))
        plat = {}
        for k, ch in ((1, 'Y'), (2, 'U')):
            x0, y0, w, h = cab[0x39 + 9 * k:0x39 + 9 * k + 4]
            if all(0 <= x0 + i < N and 0 <= y0 + j < N and g[y0 + j][x0 + i] == ' ' for i in range(w) for j in range(h)):
                for j in range(h):
                    for i in range(w):
                        g[y0 + j][x0 + i] = ch
            else:
                plat[ch] = {'rect': [x0, y0, w, h]}
        for i in range(rw):
            for j in range(rh):
                g[ry0 + j][rx0 + i] = 'R'
        if ob['presente']:
            g[ob['y']][ob['x']] = '3' if ob['portatil'] else '2'
        if ac['presente']:
            g[ac['y']][ac['x']] = '1'
        for e in ents:
            t = e[9]
            if t not in C.LETRA:
                raise C.Error('M%d: entidad de tipo %d sin letra' % (n, t))
            g[e[1]][e[0]] = C.LETRA[t]
        # ---- texto ----
        modelo = {'donde': 'mision_%02d.txt' % n, 'numero': n, 'titulo': titulos[n - 1], 'briefing': briefs[n - 1],
                  'secundaria': por_ptr(cab, 0x5F), 'objeto': por_ptr(cab, 0x6D), 'entidad9': por_ptr(cab, 0x73),
                  'reglas': reglas, 'aliens': [[cab[5 + 4 * k + gg] for k in range(8)] for gg in range(4)], 'plat': plat,
                  'ents': {'raw': {}}, 'parches': {}, 'cab': cab, 'art': C.Mapa([''.join(r).rstrip() for r in g], 'importar')}
        # plataformas: lo que no coincide con el valor por defecto se escribe a mano
        mod_rects = {}
        for k, ch in enumerate('RYU'):
            x0, y0, w, h = cab[0x39 + 9 * k:0x39 + 9 * k + 4]
            fl, cmd, mar = cab[0x39 + 9 * k + 4], tuple(cab[0x39 + 9 * k + 5:0x39 + 9 * k + 7]), tuple(cab[0x39 + 9 * k + 7:0x39 + 9 * k + 9])
            lado, dcmd, dmar = C.plat_por_defecto(k, [x0, y0, w, h], modelo['art'])
            cfg = modelo['plat'].setdefault(ch, {})
            if fl != lado:
                cfg['flag'] = fl
            if cmd != dcmd:
                cfg['cmd'] = cmd
            if mar != dmar:
                cfg['marinos'] = mar
        # primera compilacion: parches y entidades que no salen por defecto
        orden = [(e[0], e[1]) for e in ents]
        filas = sorted(orden, key=lambda p: (p[1], p[0]))
        if orden != filas:
            modelo['ents']['orden'] = orden
        for it in range(3):
            T, rects, cfgs, ents2, ev = C.compilar_mapa(modelo['art'], modelo['parches'], modelo['ents'], modelo['plat'], modelo['donde'])
            malo = False
            for i, e in enumerate(ents):
                if ents2[i] != e:
                    modelo['ents']['raw'][(e[0], e[1])] = e[2:]
                    malo = True
            if len(ents2) != len(ents):
                raise C.Error('M%d: %d entidades generadas y %d originales' % (n, len(ents2), len(ents)))
            for idx in range(N * N):
                if T[idx] != mapa[idx]:
                    x, y = idx % N, idx // N
                    if any(e[0] == x and e[1] == y and e[14] & 0x80 for e in ents) and T[idx] == mapa[idx]:
                        continue
                    modelo['parches'][(x, y)] = base[idx]
                    malo = True
            if not malo:
                break
        else:
            dif = [(i % N, i // N, hex(T[i]), hex(mapa[i])) for i in range(N * N) if T[i] != mapa[i]]
            raise C.Error('M%d: no converge: %s ; ents %s' % (n, dif[:12], [(e[0], e[1], e[2:].hex(), ents2[i][2:].hex()) for i, e in enumerate(ents) if ents2[i] != e][:3]))
        escribe_mision(os.path.join(dst, 'mision_%02d.txt' % n), modelo, g, C)
        print('mision_%02d.txt: %d parches, %d entidades con datos a mano' % (n, len(modelo['parches']), len(modelo['ents']['raw'])))
    # ---- campana ----
    informes = [limpia(x) for x in tx['informes_fin_mision_bank3_CDB6_comprimido']]
    msg = [limpia(x).strip() for x in tx['mensajes_barra_estado_C568_19B']]
    rango = [limpia(cad[i]['texto']).strip() for i in range(68, 74)]
    grupo = [cad[65]['texto'].strip(), cad[66]['texto'].strip(), cad[67]['texto'].strip()]
    grupo[0] = re.sub(r'^\\x[0-9a-fA-F]{2}\s*', '', grupo[0])
    alien = [cad[74]['texto'].strip()] + [cad[i]['texto'].strip() for i in range(75, 82)] + [cad[83]['texto'].strip()]
    alien[0] = re.sub(r'^\\x[0-9a-fA-F]{2}', '', alien[0])
    # pantalla del titulo (cad[33]): \x0N = tinta N, que sigue valiendo en las lineas siguientes (como los atributos del Spectrum)
    titulo = [re.sub(r'\\x0([0-7])', r'{\1}', l).rstrip() for l in cad[33]['texto'].split('\n')]
    sin_cod = lambda t: re.sub(r'^\\x[0-9a-fA-F]{2}', '', t).strip()            # quita el codigo de color del principio del texto original
    menu = ['{4}' + sin_cod(cad[2]['texto']), '{4}' + sin_cod(cad[1]['texto']), '{5}' + sin_cod(cad[0]['texto'])]
    escribe_campana(os.path.join(dst, 'spacecrusade_s_cam.txt'), informes, msg, rango, grupo, alien, menu, titulo,
                    cad[16]['texto'].replace('\n', ' ').strip(), cad[17]['texto'].replace('\n', ' ').strip(), cad[15]['texto'].strip(), C)
    # ---- ida y vuelta: del texto escrito al binario ----
    cam = C.parsea_campana(os.path.join(dst, 'spacecrusade_s_cam.txt'))
    for i, (nom, fte) in enumerate(cam['fich']):
        m = C.parsea_mision(os.path.join(dst, fte))
        _, (cel, cab, reg, ent) = C.construye_mision(m)
        mapa, cab0, ents0 = originales[i]
        assert cel == bytes(mapa), 'mapa M%d' % (i + 1)
        assert ent == b''.join(ents0), 'entidades M%d' % (i + 1)
        dif = [k for k in range(len(cab)) if cab[k] != cab0[k]]
        assert not dif, 'cabecera M%d: %s' % (i + 1, dif)
    print('ida y vuelta OK: mapas, entidades y cabeceras de las 12 misiones identicos a los originales')


def escribe_mision(ruta, m, g, C):
    L = ['# Space Crusade QL - mision %d. Formato y leyenda: doc/campanas.md' % m['numero'],
         '# Se compila con: python3 -I tools/campana.py build campanas/clasica_es build/final', '',
         '[mision]', 'numero = %d' % m['numero'], 'titulo = %s' % m['titulo'],
         'secundaria = %s' % m['secundaria'].replace('\n', '\\n'), 'objeto = %s' % m['objeto'], 'entidad9 = %s' % m['entidad9'], '',
         '[briefing]'] + m['briefing'].split('\n') + ['', '[reglas]',
         '# ranuras: entidades iniciales; aparicion: x y ancho alto de la zona donde aparecen aliens; puntos_muerte: tipos 1..7',
         '# umbral: dano minimo contra el objeto; puntos_*: ver doc/campanas.md']
    for k in ('ranuras', 'refuerzos', 'aparicion', 'puntos_muerte', 'umbral', 'puntos_objetivo', 'puntos_superviviente', 'puntos_baja',
              'puntos_minimos', 'puntos_tipo9', 'armadura_tipo9'):
        L.append('%s = %s' % (k, ' '.join(str(x) for x in m['reglas'][k])))
    L += ['', '[aliens]', '# aliens de cada tipo (1 Gretchin, 2 Orco, 3 Robagenes, 4 Marino Caos, 5 Comandante Caos, 6 Androide, 7 Acorazado, 8 -)',
          '# segun el numero de grupos de marinos (g1..g3); g0 guarda en el Spectrum los puntos por muerte (informativo)']
    for gg in range(4):
        L.append('g%d = %s' % (gg, ' '.join('%2d' % x for x in m['aliens'][gg])))
    pl = []
    for ch in 'RYU':
        cfg = m['plat'].get(ch, {})
        if cfg:
            t = [ch]
            if 'rect' in cfg:
                t.append('rect=%s' % ','.join(str(v) for v in cfg['rect']))
            if 'flag' in cfg:
                t.append('flag=%d' % cfg['flag'])
            if 'cmd' in cfg:
                t.append('cmd=%d,%d' % tuple(cfg['cmd']))
            if 'marinos' in cfg:
                t.append('marinos=%d,%d' % tuple(cfg['marinos']))
            if len(t) > 1:
                pl.append(' '.join(t))
    if pl:
        L += ['', '[plataformas]', '# solo lo que no sale por defecto: rect (si el bloque no cabe en el mapa), flag (lado de la nave 1 S 2 N 3 E 4 O), cmd, marinos'] + pl
    en = m['ents']
    if en.get('orden') or en['raw']:
        L += ['', '[entidades]', '# orden: indice de las entidades fijas (por defecto, en orden de lectura del mapa); x,y = 13 bytes: datos a mano']
        if en.get('orden'):
            L.append('orden = ' + ' '.join('%d,%d' % p for p in en['orden']))
        for (x, y), raw in sorted(en['raw'].items()):
            L.append('%d,%d = %s' % (x, y, ' '.join('%d' % b for b in raw)))
    if m['parches']:
        L += ['', '[parches]', '# x,y = tile: lo que el generador de tiles no deduce del dibujo']
        for (x, y), t in sorted(m['parches'].items()):
            L.append('%d,%d = 0x%02X' % (x, y, t))
    L += ['', '[cabecera]', '# 119 bytes de la cabecera del Spectrum (0xA745), copia del original; el juego solo usa [aliens] y las plataformas']
    h = m['cab'].hex().upper()
    for i in range(0, len(h), 64):
        L.append(h[i:i + 64])
    L += ['', '[mapa]', '#' + ''.join(str(i // 10 % 10) if i % 10 == 0 else ' ' for i in range(N)), '#' + ''.join(str(i % 10) for i in range(N))]
    # (las dos reglas empiezan por '#': son comentarios; el mapa son las 40 lineas siguientes)
    for y in range(N):
        L.append(''.join(g[y]).rstrip())
    open(ruta, 'w', encoding='utf-8').write('\n'.join(L) + '\n')


def escribe_campana(ruta, informes, msg, rango, grupo, alien, menu, titulo, ganada, perdida, tit, C):
    L = ['# Space Crusade QL - campana. Formato: doc/campanas.md', '', '[campana]', 'titulo = Space Crusade - Campaña clásica',
         'autor = Space Crusade QL', 'idioma = es',
         'descripcion = Las 12 misiones del juego original.', '', '[misiones]',
         '# N = fichero_binario  fuente_texto']
    for n in range(1, 13):
        L.append('%d = spacecrusade_s_sc%X mision_%02d.txt' % (n, n, n))
    L += ['', '[informe]', '# 13 textos del informe final separados por una linea con ---, 30 columnas como maximo']
    L.append('\n---\n'.join(x.strip('\n') for x in informes))
    L += ['', '[mensajes]', '# barra de estado (18 columnas)'] + msg
    L += ['', '[rangos]'] + rango + ['', '[grupos]'] + grupo + ['', '[aliens]', '# 0 desconocido, 1..7 tipos, 8 escombros'] + alien
    L += ['', '[menu]', '# textos de los tres botones del menu principal (grupos, mision, expansion); {N} = tinta (4 verde, 5 cian...), 26 columnas como maximo'] + menu
    L += ['', '[titulo]', '# texto de la pantalla del titulo, una linea por fila de celdas desde la 6 (bajo el logotipo); {N} cambia la tinta y vale tambien en las lineas siguientes'] + titulo
    L += ['', '[frases]', 'ganada = %s' % ganada, 'perdida = %s' % perdida, 'titulo_informe = %s' % tit,
          'minimos = Los puntos mínimos necesarios para la misión son']
    open(ruta, 'w', encoding='utf-8').write('\n'.join(L) + '\n')

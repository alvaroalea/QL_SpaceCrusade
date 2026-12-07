#!/usr/bin/env python3 -I
"""Hojas editables -> QL-PNG (hojas QL) -> QL-Manual (retoques) -> paquetes QLBD. Ver README.md.
Uso (desde assets/):
  hojas.py construir [--aceptar]        todo: Original/<hoja>.png -> QL-PNG/QL8/<hoja>.png -> build/*.bin
  hojas.py dividir  <hoja> <dir>        hoja de Original -> celdas PNG (inspeccion)
  hojas.py componer <hoja> <dir>        celdas -> Original/<hoja>.png
Sin --aceptar, los ficheros de build/ que ya existen solo se sustituyen si los bytes son identicos."""
import json, os, sys, shutil, subprocess
from PIL import Image
AQUI = os.path.dirname(os.path.abspath(__file__))
HOJAS = os.path.join(AQUI, 'hojas')
ORIG = os.path.join(AQUI, 'Original')
QLPNG = os.path.join(AQUI, 'QL-PNG', 'QL8')
QLMAN = os.path.join(AQUI, 'QL-Manual', 'QL8')
QLGFX = os.path.join(AQUI, '..', 'herramientas', 'ql', 'graficos', 'qlgfx.py')
SY_DEF = 21 / 16
ALT_SY = 20 / 16               # hojas iso _alt: reescalado vertical del sprite del Spectrum (rombo 32x16 -> 32x20)
BITMAPS = ['pantalla_carga']      # solo la pantalla de carga: el titulo (logotipo en fuego + textos) se dibuja por codigo, ver doc/campanas.md
NEGRO = (0, 0, 0, 255)

def nombres_hojas():
    return [f[:-5] for f in sorted(os.listdir(HOJAS)) if f.endswith('.json')]

def cfg(c):
    return json.load(open(os.path.join(HOJAS, c + '.json')))

def caja(s, w, h, cols, i):
    x = s + (i % cols) * (w + s); y = s + (i // cols) * (h + s)
    return (x, y, x + w, y + h)

def tam_celda(j, i):
    t = j.get('tam')
    return tuple(t[i]) if t else tuple(j['celda'])

def recorte(cel, j, cw, ch):
    """parte real (cw x ch) de una celda de hoja: arriba-izquierda, o abajo-izquierda si la hoja tiene "alinear": "abajo" (sprites pegados al pie de la celda = punto base del tablero)"""
    y0 = cel.height - ch if j.get('alinear') == 'abajo' else 0
    return cel.crop((0, y0, cw, y0 + ch))

def componer_hoja(j, celdas, w, h):
    """celdas: lista de imagenes RGBA (<= w x h), pegadas arriba-izquierda en su celda; separadores negros opacos."""
    s = j['separador']; cols = j['columnas']; filas = (len(celdas) + cols - 1) // cols
    im = Image.new('RGBA', (s + cols * (w + s), s + filas * (h + s)), NEGRO)
    for i, c in enumerate(celdas):
        x0, y0, x1, y1 = caja(s, w, h, cols, i)
        im.paste(Image.new('RGBA', (w, h), (0, 0, 0, 0)), (x0, y0))
        im.paste(c, (x0, y0 + (h - c.height if j.get('alinear') == 'abajo' else 0)))
    return im

def cortar_hoja(im, j, w, h, n):
    s = j['separador']; cols = j['columnas']
    return [im.crop(caja(s, w, h, cols, i)) for i in range(n)]

def guardar_si_cambia(im, ruta):
    os.makedirs(os.path.dirname(ruta), exist_ok=True)
    tmp = ruta + '.tmp.png'; im.save(tmp)
    if os.path.exists(ruta) and open(ruta, 'rb').read() == open(tmp, 'rb').read():
        os.remove(tmp); return False
    os.replace(tmp, ruta); return True

def dividir(c, d):
    j = cfg(c); im = Image.open(os.path.join(ORIG, c + '.png')).convert('RGBA')
    w, h = j['celda']
    for i, (n, cel) in enumerate(zip(j['nombres'], cortar_hoja(im, j, w, h, len(j['nombres'])))):
        cw, ch = tam_celda(j, i); q = os.path.join(d, n + '.png')
        os.makedirs(os.path.dirname(q), exist_ok=True); recorte(cel, j, cw, ch).save(q)

def componer(c, d):
    j = cfg(c); w, h = j['celda']
    cel = [Image.open(os.path.join(d, n + '.png')).convert('RGBA') for n in j['nombres']]
    componer_hoja(j, cel, w, h).save(os.path.join(ORIG, c + '.png'))

def paquete_de(c):
    return cfg(c).get('paquete', c)

def construir(aceptar):
    W = os.path.join(AQUI, '.work')
    if os.path.isdir(W): shutil.rmtree(W)
    for d in ('Original', 'QL-Manual'): os.makedirs(os.path.join(W, d))
    full = json.load(open(os.path.join(AQUI, 'assets.json')))
    hs = nombres_hojas(); J = {c: cfg(c) for c in hs}
    # 1. celdas originales (recortadas a su tamano real)
    for c in hs:
        j = J[c]; im = Image.open(os.path.join(ORIG, c + '.png')).convert('RGBA'); w, h = j['celda']; n = len(j['nombres'])
        cel = cortar_hoja(im, j, w, h, n)
        if j['salida'] == 'celdas':
            for i, nm in enumerate(j['nombres']):
                cw, ch = tam_celda(j, i); p = os.path.join(W, 'Original', nm + '.png'); os.makedirs(os.path.dirname(p), exist_ok=True)
                cc = recorte(cel[i], j, cw, ch); rl = j.get('relleno_arriba', 0)
                if rl:                      # hojas iso: sprite del Spectrum tal cual, pegado abajo, con rl filas libres arriba
                    cp = Image.new('RGBA', (cw, ch + rl), (0, 0, 0, 0)); cp.paste(cc, (0, rl)); cc = cp
                cc.save(p)
        else:
            cols = j['columnas']; filas = (n + cols - 1) // cols
            out = Image.new('RGBA', (cols * w, filas * h), (0, 0, 0, 0))
            for i in range(n): out.paste(cel[i], ((i % cols) * w, (i // cols) * h))
            out.save(os.path.join(W, 'Original', j['nombres'][0] + '.png'))
    # pantallas bitmap (menus, juego, bitmaps) y sus retoques
    pant = sorted({f for p in full['paquetes'].values() for f in p['incluye'] if f.startswith('pantallas/')} |
                  {f for c in hs for f in J[c].get('pantallas', [])})
    for f in pant:
        os.makedirs(os.path.dirname(os.path.join(W, 'Original', f)), exist_ok=True)
        shutil.copyfile(os.path.join(ORIG, f), os.path.join(W, 'Original', f))
        m = os.path.join(QLMAN, f)
        if os.path.exists(m):
            os.makedirs(os.path.dirname(os.path.join(W, 'QL-Manual', 'QL8', f)), exist_ok=True)
            shutil.copyfile(m, os.path.join(W, 'QL-Manual', 'QL8', f))
    for b in BITMAPS:   # pantalla de carga: bitmap completo (256x192 -> 256x252, factor 21/16)
        os.makedirs(os.path.join(W, 'Original', 'bitmaps'), exist_ok=True)
        shutil.copyfile(os.path.join(ORIG, 'pantallas', b + '.png'), os.path.join(W, 'Original', 'bitmaps', b + '.png'))
        m = os.path.join(QLMAN, 'bitmaps', b + '.png')
        if os.path.exists(m):
            os.makedirs(os.path.join(W, 'QL-Manual', 'QL8', 'bitmaps'), exist_ok=True)
            shutil.copyfile(m, os.path.join(W, 'QL-Manual', 'QL8', 'bitmaps', b + '.png'))
    # assets.json de trabajo
    asset = full['assets']; paq = {}; extra_fin = {}
    for k, p in full['paquetes'].items():
        if k in ('menus', 'juego', 'bitmaps'): paq[k] = p
    for c in hs:
        j = J[c]; pk = j.get('paquete', c)
        if j['salida'] == 'celdas':
            dirs = []
            for nm in j['nombres']:
                if os.path.dirname(nm) not in dirs: dirs.append(os.path.dirname(nm))
            for d in dirs:
                if d + '/*' not in asset: asset[d + '/*'] = {'perfil': 'pixelart', 'escala': [1, j.get('escala_y', SY_DEF)]}
            inc = [dirs[0] + '/*']
            # carpetas adicionales de la misma hoja (p.e. teclas/ en marco_tiles): van al FINAL del paquete para no mover las claves de las demas imagenes
            extra_fin.setdefault(pk, []).extend(d + '/*' for d in dirs[1:])
        else:
            inc = [j['nombres'][0] + '.png']
            asset.setdefault(inc[0], {'perfil': 'pixelart', 'escala': [1, j.get('escala_y', 1.375)],
                                      'grid': {'columns': j['columnas'], 'rows': (len(j['nombres']) + j['columnas'] - 1) // j['columnas'], 'separator': 0}})
        paq.setdefault(pk, {'modo': 'ql8', 'incluye': [], 'salida': 'build/%s.bin' % pk})['incluye'] += inc
    for pk, l in extra_fin.items(): paq[pk]['incluye'] += l
    asset['bitmaps/*'] = {'perfil': 'pixelart', 'escala': [1, SY_DEF]}
    paq['bitmaps'] = {'modo': 'ql8', 'incluye': ['bitmaps/*'], 'salida': 'build/bitmaps.bin'}
    full['assets'] = asset; full['paquetes'] = paq
    json.dump(full, open(os.path.join(W, 'assets.json'), 'w'), indent=2)
    run = lambda o, *x: subprocess.check_call([sys.executable, '-I', QLGFX, o, '--root', W] + list(x))
    run('convertir', '--mode', 'ql8')
    # 2. hojas QL-PNG (automaticas) y desmontaje de QL-Manual
    ql = os.path.join(W, 'QL-PNG', 'QL8'); manual = []
    for c in hs:
        j = J[c]; n = len(j['nombres']); s = j['separador']; cols = j['columnas']
        if j['salida'] == 'celdas':
            conv = [Image.open(os.path.join(ql, nm + '.png')).convert('RGBA') for nm in j['nombres']]
        else:
            big = Image.open(os.path.join(ql, j['nombres'][0] + '.png')).convert('RGBA'); filas = (n + cols - 1) // cols
            cw, ch = big.width // cols, big.height // filas
            conv = [big.crop(((i % cols) * cw, (i // cols) * ch, (i % cols) * cw + cw, (i // cols) * ch + ch)) for i in range(n)]
        qw = max(x.width for x in conv); qh = max(x.height for x in conv)
        hoja = componer_hoja(j, conv, qw, qh)
        if guardar_si_cambia(hoja, os.path.join(QLPNG, c + '.png')): print('QL-PNG/QL8/%s.png actualizada' % c)
        rl = j.get('relleno_arriba', 0); alt = None
        if rl:      # version _alt: el sprite del Spectrum reescalado en vertical (x ALT_SY: el rombo 32x16 pasa a 32x20), sin filas libres
            alt = [x.crop((0, rl, x.width, x.height)).resize((x.width, max(1, int(round((x.height - rl) * ALT_SY)))), Image.NEAREST) for x in conv]
            aw = max(x.width for x in alt); ah = max(x.height for x in alt); hoja_alt = componer_hoja(j, alt, aw, ah)
            if guardar_si_cambia(hoja_alt, os.path.join(QLPNG, c + '_alt.png')): print('QL-PNG/QL8/%s_alt.png actualizada' % c)
        mp = os.path.join(QLMAN, c + '.png')
        if os.path.exists(mp):
            mi = Image.open(mp).convert('RGBA'); cv = conv; cw_, ch_ = qw, qh
            if alt and mi.size == hoja_alt.size and mi.size != hoja.size: cv = alt; cw_, ch_ = aw, ah      # retoque hecho sobre la hoja _alt
            elif mi.size != hoja.size:
                if rl: print('AVISO: QL-Manual/%s.png mide %s y la hoja QL mide %s (o %s la _alt): se IGNORA el retoque' % (c, mi.size, hoja.size, hoja_alt.size)); continue
                sys.exit('QL-Manual/%s.png mide %s y debe medir %s (como QL-PNG)' % (c, mi.size, hoja.size))
            mc = cortar_hoja(mi, j, cw_, ch_, n); manual.append(c)
            if j['salida'] == 'celdas':
                for i, nm in enumerate(j['nombres']):
                    p = os.path.join(W, 'QL-Manual', 'QL8', nm + '.png'); os.makedirs(os.path.dirname(p), exist_ok=True)
                    recorte(mc[i], j, *cv[i].size).save(p)
            else:
                cw, ch = conv[0].size; filas = (n + cols - 1) // cols; out = Image.new('RGBA', (cols * cw, filas * ch), (0, 0, 0, 0))
                for i in range(n): out.paste(mc[i].crop((0, 0, cw, ch)), ((i % cols) * cw, (i // cols) * ch))
                os.makedirs(os.path.join(W, 'QL-Manual', 'QL8'), exist_ok=True); out.save(os.path.join(W, 'QL-Manual', 'QL8', j['nombres'][0] + '.png'))
    print('hojas con QL-Manual:', manual or 'ninguna')
    run('codificar', '--mode', 'ql8'); run('paquetes')
    if os.path.exists(os.path.join(AQUI, 'comp.py')):
        subprocess.check_call([sys.executable, '-I', os.path.join(AQUI, 'comp.py'), W])
    # 3. instalar en build/ (solo identico, o --aceptar)
    nuevo = os.path.join(W, 'build'); viejo = os.path.join(AQUI, 'build'); os.makedirs(viejo, exist_ok=True)
    fich = [f for f in sorted(os.listdir(nuevo)) if not f.startswith('.')]
    ok = True; cambios = []
    for f in fich:
        b = os.path.join(viejo, f); a = os.path.join(nuevo, f)
        if not os.path.exists(b): st = 'NUEVO'
        elif open(a, 'rb').read() == open(b, 'rb').read(): st = 'identico'
        else: st = 'DIFIERE'; ok = False
        if st != 'identico': cambios.append(f)
        print('%-16s %s' % (f, st))
    if ok or aceptar:
        for f in cambios:
            shutil.copyfile(os.path.join(nuevo, f), os.path.join(viejo, f) + '.new'); os.replace(os.path.join(viejo, f) + '.new', os.path.join(viejo, f))
        pq = os.path.join(W, 'QL-PNG', 'QL8')
        for r, _, fs in os.walk(pq):
            if os.path.relpath(r, pq).split(os.sep)[0] not in ('pantallas', 'bitmaps'): continue
            for f in fs:
                d = os.path.join(QLPNG, os.path.relpath(os.path.join(r, f), pq)); os.makedirs(os.path.dirname(d), exist_ok=True)
                if not os.path.exists(d) or open(d, 'rb').read() != open(os.path.join(r, f), 'rb').read(): shutil.copyfile(os.path.join(r, f), d)
        print('build/ actualizado (%d ficheros)' % len(cambios) if cambios else 'build/ sin cambios')
        shutil.rmtree(W)
    else:
        print('build/ NO tocado: hay diferencias (use --aceptar); trabajo en .work/'); sys.exit(1)

if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['dividir']: dividir(a[1], a[2])
    elif a[:1] == ['componer']: componer(a[1], a[2])
    elif a[:1] == ['construir']: construir('--aceptar' in a)
    else: print(__doc__); sys.exit(2)

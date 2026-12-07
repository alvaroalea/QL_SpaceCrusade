#!/usr/bin/env python3 -I
"""Compila las pantallas de interfaz (ops del original) a datos de composicion QL: paquete QLBD `comp`.
Uso: comp.py <raiz_trabajo>   (lee Original/ del proyecto, lee <raiz>/build/ui.json y <raiz>/QL-PNG/QL8, escribe <raiz>/build/comp.*)
     comp.py verificar        (reconstruye cada pantalla y la compara; ver README/COMPOSICION.md)
Formato: ver COMPOSICION.md."""
import json, os, struct, sys, glob
from PIL import Image
AQUI = os.path.dirname(os.path.abspath(__file__))
ORIG = os.path.join(AQUI, 'Original')
PANT = []   # pantallas del original que se compilan a comp.bin. Vacio: la aplicacion dibuja las demas con marco_draw/comp_block (src/app) y solo usa el marco del tablero.
            # Para recuperarlas: 'menu_principal', 'seleccion_grupos', 'capitulo_menu', 'setup_equipo', 'setup_marinos', 'grupos_hecho', 'lista_misiones', 'briefing_m1', 'informe_mision'

def yql(y):                       # Y_QL = round(Y_ZX * 21 / 16), mitades hacia arriba
    return (y * 21 * 2 + 16) // 32

# ---------------------------------------------------------------- fuentes de bits (Original) ----
def hoja(c):
    j = json.load(open(os.path.join(AQUI, 'hojas', c + '.json'))); im = Image.open(os.path.join(ORIG, c + '.png')).convert('RGBA')
    w, h = j['celda']; s = j['separador']; cols = j['columnas']; out = {}
    for i, n in enumerate(j['nombres']):
        x = s + (i % cols) * (w + s); y = s + (i // cols) * (h + s); cw, ch = (j['tam'][i] if 'tam' in j else (w, h))
        out[n] = [[im.getpixel((x + a, y + b)) for a in range(cw)] for b in range(ch)]
    return out
def mono(cel):    # blanco sobre alfa
    return [[1 if p[3] > 0 else 0 for p in r] for r in cel]
def color(cel):   # color: bit = pixel opaco no negro
    return [[1 if p[3] > 0 and (p[0] or p[1] or p[2]) else 0 for p in r] for r in cel]
class Fuentes:
    def __init__(s):
        f = hoja('fuente'); s.font = {i: mono(f[n]) for i, n in enumerate(sorted(f))}
        s.font = {}
        j = json.load(open(os.path.join(AQUI, 'hojas', 'fuente.json')))
        for i, n in enumerate(j['nombres']): s.font[i] = mono(f[n]) if n in f else None
        s.marco = {int(n.split('_')[-1]): mono(v) for n, v in hoja('marco_tiles').items()}
        s.big = {int(n.split('_')[-1], 16): mono(v) for n, v in hoja('fuente_mini').items()}
        s.gfx = {}
        for c in ('ui_bloques', 'ui_bloques_grandes'):
            for n, v in hoja(c).items(): s.gfx[int(n.split('_')[-1], 16)] = (n, color(v))
        s.ts = {int(n.split('_')[-1]): mono(v) for n, v in hoja('tablero_marco_tileset').items()}
        s.nombre = {}   # clave logica -> nombre en el paquete ui
        for c in ('marco_tiles', 'fuente_mini', 'ui_bloques', 'ui_bloques_grandes', 'tablero_marco_tileset'):
            for n in json.load(open(os.path.join(AQUI, 'hojas', c + '.json')))['nombres']: s.nombre[n] = n
        s.fnt_ok = None

# ---------------------------------------------------------------- replay a resolucion ZX ----
class Scr:
    def __init__(s): s.px = [[0] * 256 for _ in range(192)]; s.at = [[0] * 32 for _ in range(24)]
    def put(s, x, y, b):
        for j, r in enumerate(b):
            for i, v in enumerate(r):
                if 0 <= y + j < 192 and 0 <= x + i < 256: s.px[y + j][x + i] = v
    def seta(s, f, c, h, w, a):
        for r in range(f, f + h):
            for q in range(c, c + w):
                if 0 <= r < 24 and 0 <= q < 32: s.at[r][q] = a
    def vacio(s, x, y, w, h):
        return not any(s.px[j][i] for j in range(y, min(192, y + h)) for i in range(x, min(256, x + w)))

def compilar(nombre, F):
    """-> (ops, S) ; ops en unidades ZX (celdas / px). S = estado final de la reconstruccion."""
    d = json.load(open(os.path.join(ORIG, 'json', 'ui', 'pantallas', nombre + '.json'))); S = Scr(); el = []
    own = {}                                       # celda -> indice de elemento en `el`
    def claim(i, cells):
        for c in cells: own[c] = i
    for o in d['ops']:
        k = o[0]
        if k == 'borra_pixeles': S.px = [[0] * 256 for _ in range(192)]; el = []; own = {}
        elif k == 'attr_todo': S.at = [[o[1]] * 32 for _ in range(24)]
        elif k == 'borra_rect':
            _, a, f, c, h, w = o; S.put(c * 8, f * 8, [[0] * (w * 8) for _ in range(h * 8)])
            if a: S.seta(f, c, h, w, a)
            for r in range(f, f + h):
                for q in range(c, c + w): own.pop((r, q), None)
        elif k == 'attr': _, a, f, c, h, w = o; S.seta(f, c, h, w, a)
        elif k == 'trama':
            _, a, f, c, h, w = o
            for y in range(f * 8, (f + h) * 8):
                for x in range(c * 8, (c + w) * 8):
                    if (x + y) & 1: S.px[y][x] = 0
            if a: S.seta(f, c, h, w, a)
            el.append(['trama', f, c, h, w]); claim(len(el) - 1, [])
        elif k == 'gfx':
            n, b = F.gfx[o[1]]; hh = (len(b) + 7) // 8; ww = (len(b[0]) + 7) // 8
            S.put(o[3] * 8, o[2] * 8, b); S.seta(o[2], o[3], hh, ww, o[4])
            el.append(['block', n, o[2], o[3], hh, ww]); claim(len(el) - 1, [(r, q) for r in range(o[2], o[2] + hh) for q in range(o[3], o[3] + ww)])
        elif k in ('glifo', 'tile_marco'):
            code = (o[1] - 0xD75A) // 8 if k == 'glifo' else o[1]
            fila, col, a = o[2], o[3], o[4]
            b = F.font[code] if k == 'glifo' else F.marco[code]
            if b is None: b = [[0] * 8 for _ in range(8)]
            if not any(any(r) for r in b) and S.vacio(col * 8, fila * 8, 8, 8): S.at[fila][col] = a; own.pop((fila, col), None); continue
            S.put(col * 8, fila * 8, b); S.at[fila][col] = a
            el.append(['glifo' if k == 'glifo' else 'tile', code, fila, col]); claim(len(el) - 1, [(fila, col)])
        elif k == 'texto_grande':
            S.put(o[3], o[5], F.big[o[1]]); el.append(['big', o[1], o[3], o[5], o[6]]); claim(len(el) - 1, [])
        elif k == 'unpack': pass
        else: raise SystemExit('op no soportada %s' % k)
    vivos = set(own.values())
    ops = []
    for i, e in enumerate(el):
        if e[0] in ('glifo', 'tile', 'block') and i not in vivos: continue
        ops.append(e)
    return ops, S

def leer_marco(ruta):
    """Lee tablero_marco.ini: devuelve (celdas[24][32] = numero de tesela, atributos[24][32] = tinta | papel << 3). Formato en la cabecera del propio .ini."""
    sec = None; tes = {}; filas = {'mapa': [], 'tinta': [], 'papel': []}
    for n, l in enumerate(open(ruta, encoding='utf-8').read().split('\n'), 1):
        if not l.strip() or l.startswith('#'): continue
        if l.startswith('['):
            sec = l.strip()[1:-1]
            if sec not in ('teselas', 'mapa', 'tinta', 'papel'): sys.exit('%s:%d: seccion desconocida [%s]' % (ruta, n, sec))
            continue
        if sec == 'teselas':
            k, _, v = l.partition('=')
            k = k.strip(); v = v.strip()
            if len(k) != 1 or not v.isdigit() or k in tes: sys.exit('%s:%d: tesela mal definida o repetida: %r' % (ruta, n, l))
            tes[k] = int(v)
        elif sec in filas:
            l = l[1:] if l.startswith(' ') else l            # un espacio inicial alinea las lineas con la regla de columnas
            if len(l) != 32: sys.exit('%s:%d: la linea de [%s] debe tener 32 caracteres (tiene %d)' % (ruta, n, sec, len(l)))
            filas[sec].append(l)
        else: sys.exit('%s:%d: linea fuera de seccion' % (ruta, n))
    for k in filas:
        if len(filas[k]) != 24: sys.exit('%s: [%s] debe tener 24 lineas (tiene %d)' % (ruta, k, len(filas[k])))
    cel = []; at = []
    for r in range(24):
        for ch in filas['mapa'][r]:
            if ch not in tes: sys.exit('%s: caracter %r de [mapa] sin definir en [teselas]' % (ruta, ch))
        for ch in filas['tinta'][r] + filas['papel'][r]:
            if ch not in '01234567': sys.exit('%s: color invalido %r en [tinta]/[papel]' % (ruta, ch))
        cel.append([tes[ch] for ch in filas['mapa'][r]])
        at.append([int(filas['tinta'][r][c]) | int(filas['papel'][r][c]) << 3 for c in range(32)])
    return cel, at

def tablero(F):
    S = Scr(); cel, S.at = leer_marco(os.path.join(AQUI, 'tablero_marco.ini'))
    for r in range(24):
        for c in range(32):
            if cel[r][c] not in F.ts: sys.exit('tablero_marco.ini: la tesela %d no existe en tablero_marco_tileset' % cel[r][c])
            S.put(c * 8, r * 8, F.ts[cel[r][c]])
    return [['tilemap', cel]], S

def ink(S, f, c): return S.at[f][c] & 7
def paper(S, f, c): return (S.at[f][c] >> 3) & 7

def agrupar(ops, S):
    """Resuelve color final y agrupa glifos contiguos en TEXT. -> lista de ops con color; bloques con ink o None."""
    sal = []; fills = []
    for r in range(24):                          # papel no negro: rectangulos por filas
        c = 0
        while c < 32:
            p = paper(S, r, c)
            if p:
                c2 = c
                while c2 < 32 and paper(S, r, c2) == p: c2 += 1
                fills.append(('fill', r, c, 1, c2 - c, p)); c = c2
            else: c += 1
    sal += fills; i = 0
    while i < len(ops):
        e = ops[i]
        if e[0] == 'glifo':
            f, c = e[2], e[3]; col = ink(S, f, c); codes = [e[1]]; j = i + 1
            while j < len(ops) and ops[j][0] == 'glifo' and ops[j][2] == f and ops[j][3] == c + len(codes) and ink(S, f, ops[j][3]) == col and len(codes) < 255:
                codes.append(ops[j][1]); j += 1
            sal.append(('text', f, c, col, codes)); i = j; continue
        if e[0] == 'tile': sal.append(('tile', e[1], e[2], e[3], ink(S, e[2], e[3])))
        elif e[0] == 'block':
            _, n, f, c, hh, ww = e; inks = {ink(S, f + a, c + b) for a in range(hh) for b in range(ww)}
            sal.append(('block', n, f, c, inks.pop() if len(inks) == 1 else 0x100 + len(inks)))
        elif e[0] == 'big': sal.append(('big', e[1], e[2], e[3], ink(S, e[3] // 8, e[2] // 8)))
        elif e[0] == 'trama': sal.append(('trama', e[1], e[2], e[3], e[4], paper(S, e[1], e[2])))
        elif e[0] == 'tilemap': sal.append(('tilemap', e[1], S))
        i += 1
    return sal

# ---------------------------------------------------------------- render ZX (referencia exacta) ----
def render_zx(sal, F, S0):
    S = Scr(); S.at = [[0] * 32 for _ in range(24)]; out = Image.new('RGB', (256, 192)); P = {}
    R = [[0] * 256 for _ in range(192)]; C = [[0] * 256 for _ in range(192)]   # pixel set + color
    for r in range(24):                                       # papel
        pass
    def setpix(x, y, v, col):
        if 0 <= x < 256 and 0 <= y < 192: R[y][x] = v; C[y][x] = col
    pap = [[0] * 256 for _ in range(192)]
    for e in sal:
        k = e[0]
        if k == 'fill':
            _, f, c, h, w, p = e
            for y in range(f * 8, (f + h) * 8):
                for x in range(c * 8, (c + w) * 8): pap[y][x] = p
        elif k == 'text':
            _, f, c, col, codes = e
            for n, code in enumerate(codes):
                b = F.font[code] or [[0] * 8] * 8
                for y in range(8):
                    for x in range(8): setpix((c + n) * 8 + x, f * 8 + y, b[y][x], col)
        elif k == 'tile':
            _, code, f, c, col = e
            for y in range(8):
                for x in range(8): setpix(c * 8 + x, f * 8 + y, F.marco[code][y][x], col)
        elif k == 'block':
            _, n, f, c, col = e
            b = [v for (nn, v) in F.gfx.values() if nn == n][0]
            for y, rr in enumerate(b):
                for x, v in enumerate(rr):
                    cc = col if col < 8 else S0.at[(f * 8 + y) // 8][(c * 8 + x) // 8] & 7
                    setpix(c * 8 + x, f * 8 + y, v, cc)
        elif k == 'big':
            _, ch, x0, y0, col = e
            for y, rr in enumerate(F.big[ch]):
                for x, v in enumerate(rr): setpix(x0 + x, y0 + y, v, col)
        elif k == 'tilemap':
            for r in range(24):
                for c in range(32):
                    for y in range(8):
                        for x in range(8): setpix(c * 8 + x, r * 8 + y, F.ts[e[1][r][c]][y][x], S0.at[r][c] & 7)
        elif k == 'trama':
            _, f, c, h, w, p = e
            for y in range(f * 8, (f + h) * 8):
                for x in range(c * 8, (c + w) * 8):
                    if (x + y) & 1: R[y][x] = 0
    return [[C[y][x] if R[y][x] else pap[y][x] for x in range(256)] for y in range(192)]

def ref_idx(S):
    return [[(S.at[y // 8][x // 8] & 7) if S.px[y][x] else (S.at[y // 8][x // 8] >> 3) & 7 for x in range(256)] for y in range(192)]

# ---------------------------------------------------------------- serializacion ----
def claves(raiz):
    j = json.load(open(os.path.join(raiz, 'build', 'ui.json')))
    return {i['nombre']: i['clave'] for i in j['imagenes']}

def serializar(sal, K, F):
    b = bytearray(); n = 0
    for e in sal:
        k = e[0]; n += 1
        if k == 'fill':
            _, f, c, h, w, p = e; b += struct.pack('>BHHHHB', 1, c * 8, yql(f * 8), w * 8, yql((f + h) * 8) - yql(f * 8), p)
        elif k == 'text':
            _, f, c, col, codes = e; b += struct.pack('>BHHBB', 2, c * 8, yql(f * 8), col, len(codes)) + bytes(codes)
        elif k == 'tile':
            _, code, f, c, col = e; b += struct.pack('>BHHHB', 3, K['marco_tiles/marco_%02d' % code], c * 8, yql(f * 8), col)
        elif k == 'block':
            _, nn, f, c, col = e; b += struct.pack('>BHHHB', 4, K[nn], c * 8, yql(f * 8), 255 if col >= 8 else col)
        elif k == 'big':
            _, ch, x, y, col = e; b += struct.pack('>BHHHB', 5, K['fuente_mini/big_%02X' % ch], x, yql(y), col)
        elif k == 'trama':
            _, f, c, h, w, p = e; b += struct.pack('>BHHHHB', 6, c * 8, yql(f * 8), w * 8, yql((f + h) * 8) - yql(f * 8), p)
        elif k == 'tilemap':
            cel = e[1]; usados = sorted({v for r in cel for v in r if v}); tab = {v: i for i, v in enumerate(usados)}
            b += struct.pack('>BHHBBB', 7, 0, 0, 32, 24, len(usados)) + b''.join(struct.pack('>H', K['tablero_marco_tileset/tile_%03d' % v]) for v in usados)
            for r in range(24):
                for c in range(32): b += bytes([tab[cel[r][c]] + 1 if cel[r][c] else 0])
            for r in range(24):
                for c in range(32): b += bytes([e[2].at[r][c] & 7 | ((e[2].at[r][c] >> 3) & 7) << 4])
    b += b'\x00'
    return b'QLCP' + struct.pack('>BBH', 1, 0, n) + bytes(b)

def escribir_bundle(blobs, ruta):
    n = len(blobs); cab = bytearray(b'QLBD' + struct.pack('>HH', n, 1)); off = 8 + 12 * n; cuerpo = b''
    for k, (_, d) in enumerate(blobs):
        cab += struct.pack('>HHII', k, 0, off + len(cuerpo), len(d)); cuerpo += d
    open(ruta, 'wb').write(bytes(cab) + cuerpo)
    return len(cab) + len(cuerpo)

def main(raiz):
    F = Fuentes(); K = claves(raiz); blobs = []; info = []
    for nom in PANT + ['tablero_marco']:
        if nom == 'tablero_marco': ops, S = tablero(F)
        else: ops, S = compilar(nom, F)
        sal = agrupar(ops, S)
        mixto = [e for e in sal if e[0] == 'block' and e[4] > 0xFF]
        d = serializar(sal, K, F); blobs.append((nom, d)); info.append((nom, len(sal), len(d), len(mixto)))
        got = render_zx(sal, F, S); ref = ref_idx(S)
        mal = sum(1 for y in range(192) for x in range(256) if got[y][x] != ref[y][x])
        info[-1] += (mal,)
    blobs.sort(key=lambda x: x[0])
    tam = escribir_bundle(blobs, os.path.join(raiz, 'build', 'comp.bin'))
    macro = 'QLC_'
    h = ['/* Generado por comp.py: no editar. Paquete comp (QLBD de pantallas QLCP), %d bytes. Ver assets/COMPOSICION.md */' % tam, '#ifndef QLC_COMP_H\n#define QLC_COMP_H']
    for k, (n, _) in enumerate(blobs): h.append('#define QLC_%s %d' % (n.upper(), k))
    h.append('#define QLC_COUNT %d\n#endif' % len(blobs))
    open(os.path.join(raiz, 'build', 'comp.h'), 'w').write('\n'.join(h) + '\n')
    json.dump({'paquete': 'comp', 'formato': 'QLBD1/QLCP1', 'bytes': tam, 'pantallas': [{'clave': k, 'nombre': n, 'longitud': len(d)} for k, (n, d) in enumerate(blobs)]},
              open(os.path.join(raiz, 'build', 'comp.json'), 'w'), indent=1)
    for i in info: print('comp %-16s ops=%4d bytes=%5d bloques_color_mixto=%d dif_ZX_vs_replay=%d' % i)
    print('paquete comp: %d bytes' % tam)
    if any(i[4] for i in info): sys.exit('FALLA: la reconstruccion ZX de comp no coincide con el replay')

if __name__ == '__main__':
    main(sys.argv[1])

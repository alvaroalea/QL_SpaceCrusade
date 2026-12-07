#!/usr/bin/env python3
"""Extrae la interfaz de Space Crusade como composicion: para cada pantalla (traza de primitivas del original + oraculo de reconstruccion),
hojas unicas de graficos (fuente, fuente grande, tiles de marco, bloques graficos de bank4) y JSON de pantallas.
Uso: sc_ui_extract.py <snapshot_s1.z80> <snapshot_juego.z80> <dir_analisis> [traza.json]
Si no se da traza.json se ejecuta sc_ui_traza (PySys, ~20 s). Salida:
  assets/graficos/ui/{fuente_hoja,fuente_grande_hoja,marco_tiles_hoja,ui_bloques_hoja,ui_bloques_grandes_hoja,tablero_marco_tileset_hoja}.png (+ assets/json/ui/*.json)
  assets/graficos/ui/pantallas/<nombre>.png  = reconstruccion desde ops;  assets/json/ui/pantallas/<nombre>.json = ops + texto + verificacion"""
import sys, os, json, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sim import Sys
from sc_png import Canvas, draw_cell, attr_colors
from sc_hoja import guardar
from sc_unpack import unpack
from sc_ui_replay import *

snap, snapj, AQ = sys.argv[1:4]
G = os.path.join(AQ, 'assets', 'graficos', 'ui'); J = os.path.join(AQ, 'assets', 'json', 'ui')
os.makedirs(os.path.join(G, 'pantallas'), exist_ok=True); os.makedirs(os.path.join(J, 'pantallas'), exist_ok=True)
tr = sys.argv[4] if len(sys.argv) > 4 else None
if not tr:
    tr = os.path.join(os.environ.get('TMPDIR_SC', '/tmp'), 'traza_ui.json')
    subprocess.run([sys.executable, '-I', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'sc_ui_traza.py'), snap, tr], check=True)
pant = json.load(open(tr))
banks = [bytes(b) for b in Sys(snapj).mem.banks]
b3, b4 = banks[3], banks[4]

def cell_canvas(rows8, attr, alpha_paper=False):
    cv = Canvas(8, 8, (0, 0, 0, 0)); draw_cell(cv, 0, 0, rows8, attr, None, alpha_paper); return cv
BL = 0x47

# ---------- 1. fuente 8x8 (bank3:D75A) y fuente grande (bank3:DB8B) ----------
fb = b3[0xD75A - 0xC000: 0xD75A - 0xC000 + 2048]
CH = {0x80: 'a_acento', 0x81: 'i_acento', 0x82: 'e_acento', 0x83: 'o_acento', 0x84: 'u_acento', 0x85: 'enie', 0x7F: 'copyright'}
items = []
for c in range(256):
    cv = Canvas(8, 8, (0, 0, 0, 0))
    for y in range(8):
        for x in range(8):
            if fb[c * 8 + y] >> (7 - x) & 1: cv.set(x, y, (255, 255, 255, 255))
    ch = CH.get(c, chr(c) if 0x21 <= c < 0x7F else None)
    items.append(('chr_%02X' % c, cv, dict(codigo=c, caracter=ch, bank=3, addr='%04X' % (0xD75A + 8 * c))))
guardar(os.path.join(G, 'fuente_hoja.png'), os.path.join(J, 'fuente.json'), items, 16,
        'Fuente 8x8 de bank3:D75A (8 B/caracter, 256 caracteres, bit 7 = pixel izquierdo). Blanco sobre alfa (el color lo da el atributo de celda). Codigos 0x01-0x0C se usan en las cadenas como CAMBIO DE ATRIBUTO (no se dibujan), 0x0D = salto de linea (8526).')
ng = (0xE000 - 0xDB8B) // 3 if False else 0x60
bg_items = []
for c in range(0x20, 0x20 + 0x5F):
    g = b3[0xDB8B - 0xC000 + 3 * (c - 0x20): 0xDB8B - 0xC000 + 3 * (c - 0x20) + 3]
    nib = []
    for v in g: nib += [v >> 4, v & 15]
    cv = Canvas(4, 6, (0, 0, 0, 0))
    for y in range(6):
        for x in range(4):
            if nib[y] >> (3 - x) & 1: cv.set(x, y, (255, 255, 255, 255))
    bg_items.append(('big_%02X' % c, cv, dict(codigo=c, caracter=chr(c) if 0x21 <= c < 0x7F else None, bank=3, addr='%04X' % (0xDB8B + 3 * (c - 0x20)))))
guardar(os.path.join(G, 'fuente_grande_hoja.png'), os.path.join(J, 'fuente_grande.json'), bg_items, 16,
        'Fuente pequena de 4x6 px (87DA, "texto grande"): 3 bytes por caracter (6 nibbles = 6 lineas de 4 px) desde bank3:DB8B para c=0x20.. Se dibuja con sprite de mascara 2x6 B desplazado (x&7) en pixeles.')

# ---------- 2. tiles de marco (bank4:E2D4, tabla bank4/fija 848C) ----------
tab = [None] * 0
fixed = lambda a: Sys.__new__(Sys) if False else None
snapmem = Sys(snapj).mem
tabla848C = bytes(snapmem[0x848C + i] for i in range(28))
nt = max(tabla848C) + 1
items = []
for t in range(nt):
    d8 = b4[0xE2D4 - 0xC000 + 8 * t: 0xE2D4 - 0xC000 + 8 * t + 8]
    cv = Canvas(8, 8, (0, 0, 0, 0))
    for y in range(8):
        for x in range(8):
            if d8[y] >> (7 - x) & 1: cv.set(x, y, (255, 255, 255, 255))
    items.append(('marco_%02d' % t, cv, dict(indice=t, bank=4, addr='%04X' % (0xE2D4 + 8 * t))))
guardar(os.path.join(G, 'marco_tiles_hoja.png'), os.path.join(J, 'marco_tiles.json'), items, 8,
        'Tiles 8x8 de los marcos/cajas (rect_fill 8392 via 844B): indice = fija:848C[A+B] (tabla de %d bytes: ver "tabla_848C"); datos bank4:E2D4+8*indice. Blanco sobre alfa.' % len(tabla848C),
        extra=dict(tabla_848C=list(tabla848C)))

# ---------- 3. bloques graficos de bank4 (8745) ----------
def blen(a):
    o = a - 0xC000; c, h = b4[o], b4[o + 1]
    if h & 0x80:
        dd, n = unpack(b4, o + 2); return 2 + n, 'LZ', c & 0x7F, h & 0x7F
    if c & 0x80: return 2 + (b4[o + 2] | b4[o + 3] << 8), 'RLE', c & 0x7F, h
    return 2 + c * h, 'raw', c, h
vistos = {}
for p in pant:
    for o in p['ops_total']:
        if o[0] == 'gfx' and o[5] is None: vistos.setdefault(o[1], set()).add(o[4])
bloques = {}
for a in sorted(vistos):
    bloques[a] = True
# prolongacion de la cadena: tras un bloque visto, los siguientes contiguos con cabecera plausible
for a in sorted(vistos):
    x = a
    while True:
        l, t, w, h = blen(x); x += l
        if x >= 0xCD9C or not (1 <= b4[x - 0xC000] & 0x7F <= 16 and 1 <= b4[x - 0xC000 + 1] & 0x7F <= 64): break
        if x not in bloques: bloques[x] = False
        if b4[x - 0xC000 + 1] & 0x80: break
def render_block(a, attr):
    P = Pantalla(banks); w, h, data = P.decode_gfx(a)
    cv = Canvas(w * 8, h, (0, 0, 0, 255))
    ink, paper = attr_colors(attr)
    for cy in range((h + 7) // 8):
        for cx in range(w):
            rows = [data[(cy * 8 + r) * w + cx] if cy * 8 + r < h else 0 for r in range(8)]
            draw_cell(cv, cx * 8, cy * 8, rows, attr)
    return cv, w, h
peq = []; gra = []
for a in sorted(bloques):
    attrs = sorted(vistos.get(a, []))
    attr = attrs[0] if attrs else BL
    cv, w, h = render_block(a, attr)
    l, t, _, _ = blen(a)
    it = ('gfx_%04X' % a, cv, dict(bank=4, addr='%04X' % a, formato=t, w_celdas=w, h_px=h, bytes_en_rom=l, atributos_usados=['%02X' % x for x in attrs] or None,
                                  visto_en_pantallas=bool(attrs), nota=None if attrs else 'no aparece en las capturas: atributo 0x47 por defecto'))
    (peq if w * 8 <= 40 and h <= 32 else gra).append(it)
for nm, lst, cols in (('ui_bloques_hoja', peq, 8), ('ui_bloques_grandes_hoja', gra, 4)):
    guardar(os.path.join(G, nm + '.png'), os.path.join(J, nm.replace('_hoja', '') + '.json'), lst, cols,
            'Bloques graficos de interfaz de bank4:C000.. (rutina 8745: [w celdas|bit7=RLE col][h px|bit7=LZ] + datos fila a fila). Color: atributo con el que se dibujo (9E15). Ver 10_ui_iso.md.')
# ---------- 4. marco del tablero: tilemap bank4:DD5A (LZ, 32x24) + atributos bank4:DF96 (LZ) ----------
tm, _ = unpack(b4, 0xDD5A - 0xC000); at, _ = unpack(b4, 0xDF96 - 0xC000)
w, h = tm[0], tm[1]; idx = tm[2:2 + w * h]; tiles = tm[2 + w * h:]
nti = len(tiles) // 8
items = []
for t in range(nti):
    cv = Canvas(8, 8, (0, 0, 0, 0))
    for y in range(8):
        for x in range(8):
            if tiles[8 * t + y] >> (7 - x) & 1: cv.set(x, y, (255, 255, 255, 255))
    items.append(('tile_%03d' % t, cv, dict(indice=t)))
guardar(os.path.join(G, 'tablero_marco_tileset_hoja.png'), os.path.join(J, 'tablero_marco.json'), items, 16,
        'Pantalla del tablero (6DD3): bank4:DD5A (LZ 7FD4) -> [w=%d][h=%d][%d indices, ORDEN POR COLUMNAS: indice[col*h+fila]][%d tiles de 8 B]; se pinta con 86F5 en (0,0). Atributos: bank4:DF96 (LZ) -> 768 B -> 0x5800. Tile 0 = vacio.' % (w, h, w * h, nti),
        extra=dict(w=w, h=h, indices_por_columnas=list(idx), atributos_32x24=list(at[:768]), origen_tilemap='bank4:DD5A', origen_atributos='bank4:DF96',
                   tamano_comprimido_tilemap=unpack(b4, 0xDD5A - 0xC000)[1], tamano_comprimido_atributos=unpack(b4, 0xDF96 - 0xC000)[1]))

# ---------- 5. pantallas: reconstruccion y verificacion ----------
def render_png(P, path):
    cv = Canvas(256, 192, (0, 0, 0, 255))
    for cy in range(24):
        for cx in range(32):
            rows = [P.pix[scr_off(cy * 8 + r, cx)] for r in range(8)]
            draw_cell(cv, cx * 8, cy * 8, rows, P.at[cy * 32 + cx])
    cv.save(path)
carga = None
for cand in (os.path.join(os.path.dirname(snap), 'blk05.bin'), os.path.join(os.path.dirname(snap), 'work', 'carga', 'blk05.bin')):
    if os.path.exists(cand): carga = open(cand, 'rb').read()[1:-1][:6912]; break    # pantalla de carga (bloque TZX 5, SCREEN$ estandar sin comprimir)
resumen = []
for p in pant:
    ops = desde_ultimo_borrado(p['ops_total'])
    P = Pantalla(banks)
    omit = []
    if p['nombre'] == 'titulo' and carga: P.pix[:] = carga[:6144]; P.at[:] = carga[6144:]; ops = p['ops_total']
    for o in ops: P.aplicar(o)
    if p['estado']: omit = vista9x9(P, p['estado'])
    scr = bytes.fromhex(p['scr']); dp, da = comparar(scr, P)
    # texto reconstruido: glifos consecutivos en la misma fila
    txt = {}
    for o in ops:
        if o[0] == 'glifo':
            c = (o[1] - 0xD75A) // 8
            txt.setdefault(o[2], {})[o[3]] = c
    def ch(c):
        return chr(c) if 0x20 <= c < 0x7F else {0x80: 'a', 0x81: 'i', 0x82: 'e', 0x83: 'o', 0x84: 'u', 0x85: 'n', 0x7F: '(c)'}.get(c, '?')
    lineas = [dict(fila=r, col=min(cs), texto=''.join(ch(cs[k]) if k in cs else ' ' for k in range(min(cs), max(cs) + 1))) for r, cs in sorted(txt.items())]
    nombre = p['nombre']
    render_png(P, os.path.join(G, 'pantallas', nombre + '.png'))
    ops_json = [[o[0]] + [v for v in o[1:] if not (isinstance(v, str) and len(v) > 64)] for o in ops]
    tipos = {}
    for o in ops: tipos[o[0]] = tipos.get(o[0], 0) + 1
    ver = dict(celdas_pixeles_distintas=len(dp), celdas_atributo_distintas=len(da), celdas_8x8_totales=768,
               nota='' if nombre != 'titulo' and not omit else ('las 5-6 filas superiores se disuelven al azar sobre la pantalla de carga (DA1F con R)' if nombre == 'titulo' else 'tablero: faltan minimapa (21,9)-(30,18) y casillas de aterrizaje/unidades de la vista (dibujo dinamico E0B2/E14F), %d celdas de mapa omitidas' % len(omit)))
    json.dump(dict(nombre=nombre, descripcion=p['descripcion'], ancho=256, alto=192, tipos_de_op=tipos, verificacion_vs_original=ver, lineas_de_texto=lineas,
                   estado_dinamico=p['estado'] and dict(origen_vista=p['estado']['origen'], celdas_omitidas=omit),
                   ops=ops_json, formato_ops='ver 10_ui_iso.md (primitivas y argumentos); posiciones en celdas 8x8 (fila,col)'),
              open(os.path.join(J, 'pantallas', nombre + '.json'), 'w'), ensure_ascii=False)
    resumen.append((nombre, len(ops), len(dp), len(da)))
    print('%-16s ops=%4d  celdas pix dif=%3d  attr dif=%3d' % (nombre, len(ops), len(dp), len(da)))

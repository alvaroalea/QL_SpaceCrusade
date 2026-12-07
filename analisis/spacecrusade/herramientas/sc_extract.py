#!/usr/bin/env python3
"""Extrae todos los assets y datos de Space Crusade 128K (Side 1) a analisis/spacecrusade/.
Uso: (con `source tmp/zx/env.sh` activado)  python3 sc_extract.py <tzx_side1> <dir_trabajo> <dir_salida>
Pasos: 1) TZX->snapshot (sc_tzx2z80)  2) sesion guiada (sc_sesion) -> volcados de bancos por mision y capturas de pantalla
       3) fuentes, tiles, sprites, textos, misiones, musica (title + 25 efectos) -> PNG/JSON/PSG/BIN."""
import sys, os, json, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_tzx2z80 import construir
from sc_sim import Sys, PySys
from sc_sesion import iniciar, ir_a_mision, click
from sc_unpack import unpack
from sc_png import Canvas, attr_colors, draw_cell, zxcol, png_write
from sc_psg import psg_write

tzx, work, out = sys.argv[1:4]
os.makedirs(work, exist_ok=True)
G = os.path.join(out, 'assets', 'graficos'); J = os.path.join(out, 'assets', 'json'); Mu = os.path.join(out, 'assets', 'musica')
for d in (G, J, Mu, os.path.join(G, 'tiles'), os.path.join(G, 'sprites'), os.path.join(G, 'pantallas'), os.path.join(J, 'misiones')): os.makedirs(d, exist_ok=True)
snap = construir(tzx, os.path.join(work, 'carga'))

def banks_de(s): return [bytes(b) for b in s.mem.banks]
def get(banks, a, bank=0):
    return banks[5][a-0x4000] if 0x4000 <= a < 0x8000 else banks[2][a-0x8000] if 0x8000 <= a < 0xC000 else banks[bank][a-0xC000]
def rd(banks, a, n, bank=0): return bytes(get(banks, a+i, bank) for i in range(n))
def w16(banks, a, bank=0): return get(banks, a, bank) | get(banks, a+1, bank) << 8

# ---------- 1. pantallas (ZX 256x192 con atributos) ----------
def pantalla(banks, nombre, screen_bank=5):
    sc = banks[screen_bank]
    cv = Canvas(256, 192, (0, 0, 0, 255))
    for cy in range(24):
        for cx in range(32):
            rows = []
            for r in range(8):
                y = cy * 8 + r
                off = ((y & 0xC0) << 5) | ((y & 7) << 8) | (((y >> 3) & 7) << 5) | cx
                rows.append(sc[off])
            draw_cell(cv, cx * 8, cy * 8, rows, sc[6144 + cy * 32 + cx])
    cv.save(os.path.join(G, 'pantallas', nombre + '.png'))
    open(os.path.join(G, 'pantallas', nombre + '.scr'), 'wb').write(sc[:6912])

pantallas = []
def captura(s, nombre, desc):
    pantalla(banks_de(s), nombre); pantallas.append((nombre, desc))

# pantalla de carga (bloque TZX 5: 6912 bytes a 0x4000, ZX estandar)
b5 = open(os.path.join(work, 'carga', 'blk05.bin'), 'rb').read()[1:-1]
fake = [bytes(16384) for _ in range(8)]; fake[5] = b5 + bytes(16384 - len(b5))
pantalla(fake, 'pantalla_carga'); pantallas.append(('pantalla_carga', 'Pantalla de carga (bloque TZX 5, 6912 bytes)'))
s = Sys(snap)
s.frames(150); captura(s, 'titulo', 'Pantalla de titulo/creditos del juego (tras el cargador; la imagen de carga es el bloque TZX 5)')
s.frames(30, ['SPACE']); s.frames(60); s.frames(30, ['1']); s.frames(100); captura(s, 'menu_principal', 'Menu principal (3 botones)')
click(s, 125, 27, 60); captura(s, 'seleccion_grupos', 'Seleccion de capitulo (Blood Angels / Imperial Fists / Ultra Marines)')
click(s, 45, 35, 60); captura(s, 'capitulo_menu', 'Capitulo elegido: SETUP / LOAD / STATUS')
click(s, 50, 100, 60); captura(s, 'setup_equipo', 'SETUP: arma del comandante, equipo y ordenes (cartas)')
click(s, 45, 42, 40); click(s, 235, 160, 40); captura(s, 'setup_marinos', 'SETUP: marinos y armas')
click(s, 235, 160, 40); click(s, 120, 172, 80); captura(s, 'grupos_hecho', 'Vuelta a seleccion de grupos')
click(s, 120, 58, 60); captura(s, 'lista_misiones', 'Lista de 12 misiones')
click(s, 100, 42, 40); click(s, 235, 160, 40); s.frames(5); captura(s, 'briefing_m1', 'Briefing de la mision 1')
# mision 1 jugable
s = iniciar(Sys, snap)
ir_a_mision(s, 1)
captura(s, 'juego_m1', 'Tablero: vista 9x9 tiles de 16x16, minimapa, panel de marino, iconos de accion, retratos')
click(s, 63, 47, 60); captura(s, 'juego_marino', 'Marino seleccionado (nombre, arma, carta de equipo)')
click(s, 128, 172, 100); captura(s, 'informe_mision', 'Informe de mision (al abandonar/terminar)')

# ---------- 2. volcados por mision ----------
dumps = {}
for n in range(1, 13):
    s = iniciar(Sys, snap); ir_a_mision(s, n)
    dumps[n] = banks_de(s)
    captura(s, 'juego_m%02d' % n, 'Tablero de la mision %d al empezar' % n) if n != 1 else None
B = dumps[1]
os.makedirs(os.path.join(work, 'volcados'), exist_ok=True)
for i, b in enumerate(B): open(os.path.join(work, 'volcados', 'bank%d.bin' % i), 'wb').write(b)

# ---------- 3. fuente (bank3:D75A, 8 bytes/caracter, 256 caracteres) ----------
fuente = rd(B, 0xD75A, 2048, 3)
open(os.path.join(G, 'fuente_bank3_D75A.bin'), 'wb').write(fuente)
cv = Canvas(16 * 8, 16 * 8)
for c in range(256):
    for y in range(8):
        for x in range(8):
            if fuente[c * 8 + y] >> (7 - x) & 1: cv.set((c % 16) * 8 + x, (c // 16) * 8 + y, (255, 255, 255, 255))
cv.save(os.path.join(G, 'fuente.png'))

# ---------- 4. tiles del tablero (bank4:CD9C tabla de 128 punteros a bloques de 36 bytes) ----------
tiles = []
sheet = Canvas(16 * 17, 8 * 17, (0, 0, 0, 0))
for i in range(128):
    p = w16(B, 0xCD9C + 2 * i, 4)
    if not (0xC000 <= p < 0xFF00): continue
    d = rd(B, p, 36, 4)
    cv = Canvas(16, 16, (0, 0, 0, 255))
    for cy, (rows, a2) in enumerate(((d[2:18], (d[0], d[1])), (d[18:34], (d[34], d[35])))):
        for cx in range(2): draw_cell(cv, cx * 8, cy * 8, [rows[2 * r + cx] for r in range(8)], a2[cx])
    cv.save(os.path.join(G, 'tiles', 'tile_%03d.png' % i))
    sheet.blit(cv, (i % 16) * 17, (i // 16) * 17)
    tiles.append(dict(id=i, bank=4, ptr='%04X' % p, bytes=36, png='tiles/tile_%03d.png' % i, w=16, h=16, attrs=[d[0], d[1], d[34], d[35]]))
sheet.save(os.path.join(G, 'tiles_hoja.png'))
json.dump(dict(descripcion='Tiles 16x16 del tablero. Indice = valor de celda & 0x7F. Origen: bank4:CD9C (128 punteros u16 LE) -> 36 bytes: attr TL,TR, 16 bytes superiores (2 por linea), 16 inferiores, attr BL,BR. Color por celda 8x8 (attribute clash).', tiles=tiles), open(os.path.join(J, 'tiles.json'), 'w'), indent=1)

# ---------- 5. sprites (bank4: 37 bloques de 68 bytes: attr2, mascara32, imagen32, attr2) ----------
# Tabla de bloques REAL (T009/T010): D378, D3BC, D404+68k (k=0..25), DAF6+68k (k=0..8). NO son 33 contiguos desde D378.
SPR_DIRS = [0xD378, 0xD3BC] + [0xD404 + 68 * k for k in range(26)] + [0xDAF6 + 68 * k for k in range(9)]
spr = []
sh = Canvas(11 * 17, 4 * 17, (0, 0, 0, 0))
for k, ad in enumerate(SPR_DIRS):
    d = rd(B, ad, 68, 4)
    a = [d[0], d[1], d[66], d[67]]; mask = d[2:34]; img = d[34:66]
    cv = Canvas(16, 16, (0, 0, 0, 0))
    for cy in range(2):
        for cx in range(2):
            ink = attr_colors(a[cy * 2 + cx])[0]
            for y in range(8):
                for x in range(8):
                    bi = cy * 16 + y * 2 + cx
                    if (mask[bi] >> (7 - x)) & 1: continue            # mascara 1 = transparente
                    cv.set(cx * 8 + x, cy * 8 + y, (ink + (255,)) if (img[bi] >> (7 - x)) & 1 else (0, 0, 0, 255))
    cv.save(os.path.join(G, 'sprites', 'sprite_%02d.png' % k))
    sh.blit(cv, (k % 11) * 17, (k // 11) * 17)
    spr.append(dict(id=k, bank=4, addr='%04X' % ad, bytes=68, png='sprites/sprite_%02d.png' % k, w=16, h=16, attrs=a))
sh.save(os.path.join(G, 'sprites_hoja.png'))
sets = [w16(B, 0xCDF0 + 2 * i, 4) for i in range(12)]
json.dump(dict(descripcion='Sprites 16x16 con mascara (mascara 1 = fondo; imagen 1 = tinta con el ink del atributo; interior con imagen 0 = negro). 37 bloques de 68 B en bank4: D378, D3BC, D404+68k (k=0..25), DAF6+68k (k=0..8) (id = orden de esta lista). sets: tabla bank4:CDF0 de 12 punteros a conjuntos de imagenes (0x44 bytes cada una; direccion/giro por la tabla bank4:E12F: offset16,flags,0). Tipo->id: id=(dir-D404)/68+2 si dir<DAEC; (dir-DAF6)/68+28 si dir>=DAF6.',
               sprites=spr, sets_tabla_CDF0=['%04X' % x for x in sets]), open(os.path.join(J, 'sprites.json'), 'w'), indent=1)

# ---------- 6. textos ----------
CH = {0x80: 'á', 0x81: 'í', 0x82: 'é', 0x83: 'ó', 0x84: 'ú', 0x85: 'ñ', 0x7F: '©'}
def txt(b): return ''.join(CH.get(c, chr(c)) if c >= 0x20 or c in (0x0d,) else '\\x%02x' % c for c in b).replace('\r', '\n')
b3 = B[3]
def zstrs(lo, hi):
    out = []; i = lo
    cur = bytearray(); st = i
    for a in range(lo, hi):
        c = b3[a - 0xC000]
        if c == 0:
            if cur: out.append(dict(addr='%04X' % st, texto=txt(cur)))
            cur = bytearray(); st = a + 1
        else: cur.append(c)
    return out
cadenas = zstrs(0xC000, 0xCDB6)
mensajes = [txt(b3[0xC568 - 0xC000 + 19 * k: 0xC568 - 0xC000 + 19 * k + 18]).rstrip(' ') for k in range(22)]
def tabla_textos(data, n):
    offs = [data[2 * i] | data[2 * i + 1] << 8 for i in range(n)]
    return [txt(data[offs[i]: (offs[i + 1] if i + 1 < n else len(data))].rstrip(b'\0')) for i in range(n)]
deb, _ = unpack(b3, 0xCDB6 - 0xC000); bri, _ = unpack(b3, 0xD214 - 0xC000)
open(os.path.join(Mu, '..', 'json', 'bank3_CDB6_informes.bin'), 'wb').write(deb); open(os.path.join(Mu, '..', 'json', 'bank3_D214_briefings.bin'), 'wb').write(bri)
informes = tabla_textos(deb, deb[0] // 2); briefings = tabla_textos(bri, bri[0] // 2)
json.dump(dict(charset='ASCII + 0x80=á 0x81=í 0x82=é 0x83=ó 0x84=ú 0x85=ñ 0x7F=©; 0x0D = salto de linea; fuente bank3:D75A',
               cadenas_bank3_C000_CDB5=cadenas, mensajes_barra_estado_C568_19B=mensajes, informes_fin_mision_bank3_CDB6_comprimido=informes,
               briefings_bank3_D214_comprimido=briefings), open(os.path.join(J, 'textos.json'), 'w'), indent=1, ensure_ascii=False)

# ---------- 7. misiones ----------
b0 = B[0]
ptrs = [w16(B, 0xE1A8 + 2 * i, 0) for i in range(12)]
layout_all, _ = unpack(b0, 0xE1C0 - 0xC000)
nombres_alien = ['Gretchin?', 'Ork?', 'Robagenes?', 'Marino del Caos?', 'Comandante Caos?', 'Androide?', 'Acorazado?', '(8: sin usar?)']
miss = []
for n in range(1, 13):
    D = dumps[n]
    ini = ptrs[n - 1]; fin = ptrs[n] if n < 12 else 0xF2E8
    reg = rd(D, ini, fin - ini, 0)
    hdr = rd(D, 0xA745, 0x77)
    mapa = rd(D, 0x9EBD, 1600)
    lay = layout_all[400 * (n - 1): 400 * n]
    cel = []
    for byte in lay:
        c = byte
        for _ in range(4):
            cel.append(0x20 if not (c & 0xC0) else (0x00 if (c & 0xC0) == 0x40 else 0x10)); c = (c << 2) & 0xFF
    ents = [dict(idx=i, x=r[0], y=r[1], raw=r.hex()) for i, r in enumerate(rd(D, 0xA9A2 + 15 * i, 15) for i in range(40)) if any(r[:8])]
    miss.append(dict(n=n, indice=n - 1, bank0_registro='%04X' % ini, bytes_registro=len(reg), cabecera_A745_119B=hdr.hex(),
                     aliens_por_tipo_segun_numero_de_grupos={'%d_grupos' % g: [hdr[5 + 4 * k + g] for k in range(8)] for g in range(4)},
                     layout_2bits_400B_bank0_E1C0=lay.hex(), layout_celdas_40x40=cel, mapa_tiles_40x40=list(mapa), entidades_A9A2=ents))
    open(os.path.join(J, 'misiones', 'mision_%02d.json' % n), 'w').write(json.dumps(miss[-1]))
    open(os.path.join(J, 'misiones', 'mision_%02d_registro_bank0_%04X.bin' % (n, ini)), 'wb').write(reg)
    # PNG del mapa completo (tiles originales)
    cache = {}
    def tile(i):
        if i not in cache:
            try: cache[i] = Canvas.__new__(Canvas); from sc_png import png_read; w, h, px = png_read(os.path.join(G, 'tiles', 'tile_%03d.png' % i)); c = Canvas(w, h); c.px = bytearray(px); cache[i] = c
            except Exception: cache[i] = Canvas(16, 16, (60, 0, 60, 255))
        return cache[i]
    mp = Canvas(640, 640, (0, 0, 0, 255))
    for y in range(40):
        for x in range(40): mp.blit(tile(mapa[y * 40 + x] & 0x7F), x * 16, y * 16)
    mp.save(os.path.join(G, 'pantallas', 'mapa_mision_%02d.png' % n))
json.dump(dict(descripcion='12 misiones. mapa_tiles_40x40: bytes de RAM 0x9EBD (fila*40+col) al empezar la mision (bit7 = flag de celda, 0..6 = tile bank4:CD9C). Ver 04_estructuras.md', misiones=[dict((k, v) for k, v in m.items() if k not in ('mapa_tiles_40x40', 'layout_celdas_40x40', 'layout_2bits_400B_bank0_E1C0')) for m in miss]), open(os.path.join(J, 'misiones.json'), 'w'), indent=1)

# ---------- 8. musica ----------
frames = {}
import collections
s = Sys(snap); s.frames(10200)
fr = collections.defaultdict(list)
for f, r, v in s.t.aylog: fr[f].append((r, v))
tit = [fr.get(f, []) for f in range(0, 6 + 9984)]
psg_write(os.path.join(Mu, 'titulo.psg'), tit)
sB = Sys(snap); sB.frames(20)
b6, _ = unpack(banks_de(Sys(snap))[6], 0xE7EB - 0xC000); open(os.path.join(Mu, 'bank6_E7EB_titulo_jugador_y_tema.bin'), 'wb').write(b6)
b6g, _ = unpack(banks_de(Sys(snap))[6], 0xE000 - 0xC000); open(os.path.join(Mu, 'bank6_E000_ingame_jugador_y_sfx.bin'), 'wb').write(b6g)
p = PySys(os.path.join(work, 'sesion_juego.z80')) if False else None
# efectos: se ejecutan con el reproductor del juego (PySys, paginacion correcta)
s = iniciar(Sys, snap); ir_a_mision(s, 1); s.save(os.path.join(work, 'juego_m1.z80'))
p = PySys(os.path.join(work, 'juego_m1.z80')); p.frames(3)
sfx = {}
for e in range(25):
    p.call(0xC000, bank=6, A=5); p.call(0xC000, bank=6, A=0); p.call(0xC000, bank=6, A=4, DE=e, max_t=2_000_000)
    fl = []; quiet = 0
    for k in range(3000):
        n1 = len(p.t.aylog); p.call(0xC000, bank=6, A=0, max_t=2_000_000)
        fl.append([(r, v) for f, r, v in p.t.aylog[n1:]])
        quiet = quiet + 1 if [p.t.ay[8], p.t.ay[9], p.t.ay[10]] == [0, 0, 0] else 0
        if quiet >= 10: break
    fl = fl[:-9] if quiet >= 10 else fl
    sfx[e] = len(fl)
    psg_write(os.path.join(Mu, 'sfx_%02d.psg' % e), fl)
json.dump(dict(titulo=dict(archivo='titulo.psg', cuadros=len(tit), bucle='todo el volcado salvo los primeros ~6 cuadros de inicializacion; periodo exacto 9984 cuadros (199,68 s)'),
               sfx={str(k): dict(archivo='sfx_%02d.psg' % k, cuadros=v, puntero_bank6_C578_tabla=None) for k, v in sfx.items()}), open(os.path.join(Mu, 'resumen.json'), 'w'), indent=1)

# ---------- 9. indices ----------
with open(os.path.join(G, 'indice.txt'), 'w') as f:
    f.write('# Graficos de Space Crusade (ZX Spectrum 128K). Pixel original 1x1 (relacion de aspecto 1,0). Color por atributo de celda 8x8 (PNG ya resuelto; paleta ZX normal/brillo).\n')
    f.write('# fuente.png: 16x16 caracteres de 8x8, blanco sobre alfa (bank3:D75A)\n# tiles/tile_NNN.png 16x16 (celda de hoja tiles_hoja.png: 17x17, 16 por fila) -> tiles.json\n# sprites/sprite_NN.png 16x16 con alfa (hoja sprites_hoja.png: 17x17, 11 por fila) -> sprites.json\n')
    for nm, ds in pantallas: f.write('pantallas/%s.png 256 192 %s\n' % (nm, ds))
    for n in range(1, 13): f.write('pantallas/mapa_mision_%02d.png 640 640 mapa completo de la mision %d (40x40 celdas de 16x16, tiles originales)\n' % (n, n))
print('OK')

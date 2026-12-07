#!/usr/bin/env python3
"""campana.py - campanas de Space Crusade QL: texto (ASCII art) <-> binarios del juego.

Uso (desde la raiz del proyecto):
  python3 -I tools/campana.py build   campanas/clasica_es build/final  txt -> spacecrusade_s_cam + spacecrusade_s_sc1..scC
  (campanas/classic_en -> spacecrusade_e_cam + spacecrusade_e_sc1..scC: el nombre sale del *_cam.txt de la carpeta)
  python3 -I tools/campana.py check   campanas/clasica_es                  comprueba los txt sin escribir nada
  python3 -I tools/campana.py juego   assets/game_es.ini build/final       textos del juego (informes, mensajes, rangos, menu, titulo...) -> game_s_bin
  python3 -I tools/campana.py ids     src/data/sc_ui_ids.h                 TX_<CLAVE> desde assets/ui_claves.txt (orden de los indices; el orden de las lineas de los .ini no importa)

Formato de los ficheros de texto y de los binarios: doc/campanas.md. Solo biblioteca estandar de Python 3.
"""
import os
import re
import struct
import sys

N = 40                                    # el tablero es de 40 x 40
NMIS = 12
CAB_LEN = 59                              # datos de cabecera en el fichero: 32 de aliens (cab[5+4k+g] del Spectrum) + 3 plataformas de 9 B (+0x39)
ENT_LEN = 15                              # entidad (Spectrum 0xA9A2)
MAX_ENT = 62                              # SC_MAX_ENT (64) menos dos huecos para el Acorazado y el objeto de mision
REG_LEN = 32                              # sc_regla_mision
LIM_TIT, LIM_BRIEF, LIM_SEC, LIM_OBJ, LIM_E9 = 40, 700, 300, 24, 24
SEC_COL, SEC_LIN = 18, 12                    # [secundaria]: la zona del tablero (9 celdas de 16 puntos = 18 columnas de 8) y las lineas que caben bajo la cabecera
MAGIC_M, MAGIC_C, MAGIC_G = b'SCM1', b'SCC1', b'SCG1'
VER_CAM = 4                               # 4: textos en tabla de indices (offsets) + datos; 3: cadenas seguidas
VER_GAME = 3                              # 3: tabla de indices + datos (el orden de los datos en el fichero no importa)
VER_MIS = 2                               # 2: directorio de secciones (offsets) en vez de secciones consecutivas fijas
NSEC_MIS = 5                              # celdas, cabecera, reglas, entidades, textos
R_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLAVES = os.path.join(R_ROOT, 'assets', 'ui_claves.txt')     # claves de [interfaz] en el orden de sus indices (TX_<CLAVE>)
TIT_LINEAS = 18                           # lineas de texto de la pantalla del titulo (filas de celdas 6..23)

# ---- letras del mapa ---------------------------------------------------------------------------------------------------
TIPOS = {'g': 1, 'O': 2, 'S': 3, 'C': 4, 'c': 5, 'A': 6, 'X': 9}      # letra -> tipo de entidad (04_estructuras 5; S = Robagenes / Soul Sucker)
LETRA = dict((v, k) for k, v in TIPOS.items())
PLAT = {'r': 0, 'y': 1, 'b': 2}                                       # plataformas de aterrizaje: minuscula = cuerpo (vacio si el capitulo no juega), MAYUSCULA = su extremo pegado a la nave (muro si no juega); rojos, amarillos, cian
PLAT_MAY = 'RYB'
EVENTOS = {'1': 'acorazado', '2': 'objeto_fijo', '3': 'objeto_portatil'}
PARED = '+-|'
SUELO_E = ','                                                         # suelo especial (tile 0x0E, sin sombreado)
SUELO_F = '*'                                                         # tile 0x0F suelto (en el original: solo bajo el objeto de mision)
ESPECIALES = set(TIPOS) | set(PLAT) | set(PLAT_MAY) | set(EVENTOS)

# ---- tiles (04_estructuras 1) ----------------------------------------------------------------------------------------------
T_VACIO, T_B_H, T_B_V, T_RELL = 0x20, 0x21, 0x22, 0x08
T_PARED = {  # (N, E, S, W) = vecino con pared o puerta -> tile
    (0, 0, 0, 0): 0x1A, (0, 0, 0, 1): 0x1A, (0, 0, 1, 0): 0x15, (0, 0, 1, 1): 0x1C, (0, 1, 0, 0): 0x1A, (0, 1, 0, 1): 0x1A,
    (0, 1, 1, 0): 0x16, (0, 1, 1, 1): 0x1E, (1, 0, 0, 0): 0x15, (1, 0, 0, 1): 0x19, (1, 0, 1, 0): 0x15, (1, 0, 1, 1): 0x1D,
    (1, 1, 0, 0): 0x13, (1, 1, 0, 1): 0x1B, (1, 1, 1, 0): 0x17, (1, 1, 1, 1): 0x1F}
CAP = {'izq': 0x18, 'der': 0x12, 'arr': 0x11, 'aba': 0x14}           # extremos de pared junto a una puerta
PUERTA_H = (0x24, 0x23)                                               # puerta horizontal: 2 celdas, de izquierda a derecha
PUERTA_V = (0x26, 0x25)                                               # puerta vertical: de arriba abajo

ACENTOS = {'á': 0x80, 'í': 0x81, 'é': 0x82, 'ó': 0x83, 'ú': 0x84, 'ñ': 0x85, '©': 0x7F}
ACENTOS_INV = dict((v, k) for k, v in ACENTOS.items())


class Error(Exception):
    pass


def codifica(s, donde):
    """texto UTF-8 -> bytes con los codigos de la fuente del juego (a, i, e, o, u acentuadas = 0x80..0x84, enie = 0x85, (c) = 0x7F)"""
    o = bytearray()
    for ch in s:
        if ch == '\n':
            o.append(10)
        elif ch in ACENTOS:
            o.append(ACENTOS[ch])
        elif 32 <= ord(ch) < 127:
            o.append(ord(ch))
        else:
            raise Error('%s: caracter sin codigo en la fuente: %r (permitidos ASCII y %s)' % (donde, ch, ''.join(sorted(ACENTOS))))
    return bytes(o)


def decodifica(b):
    return ''.join(ACENTOS_INV.get(c, chr(c)) for c in b)


def cstr(s, limite, donde):
    b = codifica(s, donde)
    if len(b) > limite:
        raise Error('%s: texto demasiado largo (%d > %d bytes)' % (donde, len(b), limite))
    return b + b'\0'


def tabla(textos, lims, donde):
    """bloque de cadenas indexado: u16 n, n x u16 (offset de cada cadena desde el inicio del bloque), y las cadenas con su NUL.
    El programa solo mira el indice: el orden en que van las cadenas despues no importa."""
    n = len(textos)
    base = 2 + 2 * n
    offs, datos = [], b''
    for i, (t, l) in enumerate(zip(textos, lims)):
        offs.append(base + len(datos))
        datos += cstr(t, l, '%s %d' % (donde, i + 1)) if isinstance(t, str) else (t + b'\0')
    if base + len(datos) > 0xFFFF:
        raise Error('%s: tabla de textos demasiado grande' % donde)
    return struct.pack('>H', n) + b''.join(struct.pack('>H', o) for o in offs) + datos


def lee_claves(ruta=None):
    """assets/ui_claves.txt: una clave por linea (# = comentario); su posicion es el indice TX_<CLAVE>"""
    r = []
    for l in open(ruta or CLAVES, encoding='utf-8').read().split('\n'):
        l = l.split('#')[0].strip()
        if not l:
            continue
        if not re.match(r'^[a-z0-9_]+$', l) or l in r:
            raise Error('%s: clave no valida o repetida: %r' % (ruta or CLAVES, l))
        r.append(l)
    return r


# ---- lectura del texto de una mision ----------------------------------------------------------------------------------------
def secciones(ruta):
    """fichero -> {seccion: [lineas]} (las lineas sin tocar salvo el salto; '#' al inicio = comentario, salvo en [mapa]/[briefing])"""
    sec, cur, orden = {}, None, []
    for n, linea in enumerate(open(ruta, encoding='utf-8').read().split('\n'), 1):
        linea = linea.rstrip('\r')
        m = re.match(r'^\[([a-z0-9_]+)\]\s*$', linea)
        if m:
            cur = m.group(1)
            if cur in sec:
                raise Error('%s:%d: seccion repetida [%s]' % (ruta, n, cur))
            sec[cur] = []
            orden.append(cur)
        elif cur is not None:
            sec[cur].append(linea)
        elif linea.strip() and not linea.lstrip().startswith('#'):
            raise Error('%s:%d: texto fuera de una seccion' % (ruta, n))
    return sec


def pares(lineas, donde):
    """lineas 'clave = valor' (comentarios con # y lineas vacias fuera) -> dict"""
    d = {}
    for l in lineas:
        t = l.split('#')[0].strip() if not l.lstrip().startswith('#') else ''
        if not t:
            continue
        if '=' not in t:
            raise Error('%s: se esperaba clave = valor: %r' % (donde, l))
        k, v = t.split('=', 1)
        d[k.strip()] = v.strip()
    return d


def enteros(v, n, donde):
    try:
        r = [int(x, 0) for x in re.split(r'[\s,]+', v.strip()) if x]
    except ValueError:
        raise Error('%s: se esperaban enteros: %r' % (donde, v))
    if len(r) != n:
        raise Error('%s: se esperaban %d valores y hay %d' % (donde, n, len(r)))
    for x in r:
        if not 0 <= x <= 255:
            raise Error('%s: valor fuera de 0..255: %d' % (donde, x))
    return r


def esc(s):
    return s.replace('\\n', '\n')


# ---- compilacion del mapa ----------------------------------------------------------------------------------------------------
class Mapa:
    """arte ASCII 40x40 -> tiles. Ver doc/campanas.md."""

    def __init__(self, lineas, donde):
        self.donde = donde
        lineas = [l.rstrip('\r') for l in lineas if not l.startswith('#')]       # las lineas que empiezan por # son comentarios (regla)
        while lineas and not lineas[-1].strip():
            lineas.pop()
        if len(lineas) > N:
            raise Error('%s: el mapa tiene %d filas (maximo %d)' % (donde, len(lineas), N))
        self.g = []
        for y in range(N):
            l = lineas[y] if y < len(lineas) else ''
            if len(l) > N:
                raise Error('%s: fila %d del mapa con %d columnas (maximo %d)' % (donde, y, len(l), N))
            self.g.append(l.ljust(N))
        for y in range(N):
            for x in range(N):
                c = self.g[y][x]
                if not (c in ' .' or c in PARED or c in 'd' or c in SUELO_E + SUELO_F or c in ESPECIALES):
                    raise Error('%s: caracter %r no valido en (%d,%d)' % (donde, c, x, y))

    def c(self, x, y):
        return self.g[y][x] if 0 <= x < N and 0 <= y < N else ' '


def compilar_mapa(art, parches, ents_cfg, donde):
    """devuelve (celdas[1600], plataformas[3] (dict rect/flag/cmd/marinos o None), entidades[list de bytes 15], eventos{nombre:(x,y)})"""
    c = art.c
    T = [T_VACIO] * (N * N)
    # puertas: pares 'dd' (horizontal si el de la derecha es 'd', si no vertical)
    usada = set()
    caps = {}
    for y in range(N):
        for x in range(N):
            if c(x, y) != 'd' or (x, y) in usada:
                continue
            if c(x + 1, y) == 'd' and (x + 1, y) not in usada:
                usada |= {(x, y), (x + 1, y)}
                T[y * N + x], T[y * N + x + 1] = PUERTA_H
                caps[(x - 1, y)], caps[(x + 2, y)] = CAP['izq'], CAP['der']
            elif c(x, y + 1) == 'd' and (x, y + 1) not in usada:
                usada |= {(x, y), (x, y + 1)}
                T[y * N + x], T[(y + 1) * N + x] = PUERTA_V
                caps[(x, y - 1)], caps[(x, y + 2)] = CAP['arr'], CAP['aba']
            else:
                raise Error('%s: puerta "d" suelta en (%d,%d): una puerta son dos "d" juntas, en horizontal o en vertical' % (donde, x, y))
    # paredes por conectividad
    def pared(x, y):
        return c(x, y) in PARED or c(x, y) in PLAT_MAY or (x, y) in usada
    for y in range(N):
        for x in range(N):
            if c(x, y) in PARED or c(x, y) in PLAT_MAY:                  # la mayuscula de una plataforma es muro: el juego la sustituye por la plataforma si el capitulo juega
                T[y * N + x] = caps.get((x, y)) or T_PARED[(int(pared(x, y - 1)), int(pared(x + 1, y)), int(pared(x, y + 1)), int(pared(x - 1, y)))]
    for (x, y), t in caps.items():
        if 0 <= x < N and 0 <= y < N and c(x, y) not in PARED and c(x, y) not in PLAT_MAY:
            raise Error('%s: junto a la puerta en (%d,%d) debe haber pared (+ - |), hay %r' % (donde, x, y, c(x, y)))
    plats = plataformas(c, donde)
    # suelo (sombreado segun paredes al norte, al oeste y al noroeste) y marcas
    def es_pared_tile(x, y):
        return 0 <= x < N and 0 <= y < N and 0x10 <= T[y * N + x] <= 0x1F
    for y in range(N):
        for x in range(N):
            ch = c(x, y)
            if ch == SUELO_E:
                T[y * N + x] = 0x0E
            elif ch == SUELO_F:
                T[y * N + x] = 0x0F
            elif ch == '.' or ch in TIPOS or ch in EVENTOS:
                T[y * N + x] = int(es_pared_tile(x, y - 1)) | (int(es_pared_tile(x - 1, y)) << 2) | (int(es_pared_tile(x - 1, y - 1)) << 1)
                if ch in '23':
                    T[y * N + x] = 0x0F                   # objeto de mision: tile 0x0F
    # parches manuales (sobre la capa base, antes de dibujar las unidades)
    for (x, y), t in parches.items():
        T[y * N + x] = t
    # eventos
    ev = {}
    for y in range(N):
        for x in range(N):
            if c(x, y) in EVENTOS:
                nom = EVENTOS[c(x, y)]
                if nom in ev or (nom.startswith('objeto') and ('objeto_fijo' in ev or 'objeto_portatil' in ev)):
                    raise Error('%s: el evento %r (%s) aparece mas de una vez' % (donde, c(x, y), nom))
                ev[nom] = (x, y)
    # entidades
    pos = [(x, y, TIPOS[c(x, y)]) for y in range(N) for x in range(N) if c(x, y) in TIPOS]
    orden = ents_cfg.get('orden')
    if orden:
        rk = dict((p, i) for i, p in enumerate(orden))
        pos.sort(key=lambda e: rk.get((e[0], e[1]), 10 ** 6))      # sort estable: los que no estan en la lista, en orden de lectura
    if len(pos) > MAX_ENT:
        raise Error('%s: demasiadas entidades fijas (%d, maximo %d)' % (donde, len(pos), MAX_ENT))
    ents = []
    for i, (x, y, t) in enumerate(pos):
        bajo = T[y * N + x]
        if (x, y) in ents_cfg.get('raw', {}):
            cola = bytearray(ents_cfg['raw'][(x, y)])
            cola[8] = i
        elif t == 9:
            cola = bytearray([2, 0, 1, 0, 0, 0, 0, 9, i, 0, 0, 0, 0])
        else:
            cola = bytearray([2, bajo, 1, 0, 0, 0, t, t, i, 0, 0, 0, 0x80])
        if cola[12] & 0x80:
            cola[1] = bajo                                     # +3 = tile que hay debajo de la unidad dibujada
        e = bytes([x, y]) + bytes(cola)
        assert len(e) == ENT_LEN
        ents.append(e)
        if cola[12] & 0x80:                                    # dibujada: el tile de la celda es la unidad 0x40 + indice
            T[y * N + x] = 0x40 + i
    return T, plats, ents, ev


def plataformas(c, donde):
    """Plataformas de aterrizaje del mapa: por capitulo (r rojos, y amarillos, b cian) un bloque de 4x2 o 2x4 de letras; las minusculas son el cuerpo y las 2 MAYUSCULAS
    el extremo pegado a la nave (la fila o columna de muro donde sale el comandante). De ahi salen el rectangulo, el lado y las posiciones de salida:
      lado 1 (mayusculas arriba):    comandante (x, y)    marinos (x, y+1)   |  lado 3 (izquierda): comandante (x, y)    marinos (x+1, y)
      lado 2 (mayusculas abajo):     comandante (x, y+3)  marinos (x, y+1)   |  lado 4 (derecha):   comandante (x+3, y)  marinos (x+1, y)
    (marinos = esquina superior izquierda del 2x2). Si el capitulo no juega, el juego deja las minusculas vacias y las mayusculas como muro."""
    out = [None, None, None]
    for lo, k in PLAT.items():
        up = lo.upper()
        pts = [(x, y) for y in range(N) for x in range(N) if c(x, y) in (lo, up)]
        if not pts:
            continue
        x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
        y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
        w, h = x1 - x0 + 1, y1 - y0 + 1
        if len(pts) != w * h or sorted((w, h)) != [2, 4]:
            raise Error('%s: la plataforma "%s/%s" debe ser un rectangulo de 4x2 o 2x4 (hay %d celdas en %dx%d)' % (donde, lo, up, len(pts), w, h))
        ups = sorted((x, y) for (x, y) in pts if c(x, y) == up)
        if h > w:
            ext = {1: [(x0, y0), (x0 + 1, y0)], 2: [(x0, y1), (x0 + 1, y1)]}
        else:
            ext = {3: [(x0, y0), (x0, y0 + 1)], 4: [(x1, y0), (x1, y0 + 1)]}
        lado = [l for l, v in ext.items() if sorted(v) == ups]
        if not lado:
            raise Error('%s: las 2 mayusculas "%s" de la plataforma deben ser un extremo del bloque (la fila o columna pegada a la nave)' % (donde, up))
        lado = lado[0]
        x, y = x0, y0
        cmd, mar = {1: ((x, y), (x, y + 1)), 2: ((x, y + 3), (x, y + 1)), 3: ((x, y), (x + 1, y)), 4: ((x + 3, y), (x + 1, y))}[lado]
        out[k] = {'rect': [x0, y0, w, h], 'flag': lado, 'cmd': cmd, 'marinos': mar}
    return out


# ---- una mision completa -----------------------------------------------------------------------------------------------------
def parsea_mision(ruta):
    sec = secciones(ruta)
    donde = os.path.basename(ruta)
    for s in ('mision', 'briefing', 'secundaria', 'reglas', 'aliens', 'mapa'):
        if s not in sec:
            raise Error('%s: falta la seccion [%s]' % (donde, s))
    m = {'donde': donde}
    d = pares(sec['mision'], donde + ' [mision]')
    for k in ('numero', 'titulo'):
        if k not in d:
            raise Error('%s [mision]: falta %s' % (donde, k))
    m['numero'] = int(d['numero'])
    m['titulo'] = d['titulo']
    m['objeto'] = d.get('objeto', '')
    m['entidad9'] = d.get('entidad9', '')
    b = sec['briefing']
    while b and not b[-1].strip():
        b.pop()
    m['briefing'] = '\n'.join(l.rstrip() for l in b if not l.lstrip().startswith('#'))
    b = sec['secundaria']                                           # mensaje de la nodriza: se ve en el tablero (18 columnas x 12 lineas como maximo)
    while b and not b[-1].strip():
        b.pop()
    ls = [l.rstrip() for l in b if not l.lstrip().startswith('#')]
    if not ls or len(ls) > SEC_LIN or any(len(l) > SEC_COL for l in ls):
        raise Error('%s [secundaria]: hacen falta 1..%d lineas de %d columnas como maximo' % (donde, SEC_LIN, SEC_COL))
    m['secundaria'] = '\n'.join(ls)
    r = pares(sec['reglas'], donde + ' [reglas]')
    esperado = {'ranuras': 1, 'refuerzos': 1, 'aparicion': 4, 'puntos_muerte': 7, 'umbral': 1, 'puntos_objetivo': 1,
                'puntos_superviviente': 1, 'puntos_baja': 1, 'puntos_minimos': 1, 'puntos_tipo9': 1, 'armadura_tipo9': 1}
    for k, n in esperado.items():
        if k not in r:
            raise Error('%s [reglas]: falta %s' % (donde, k))
    for k in r:
        if k not in esperado:
            raise Error('%s [reglas]: clave desconocida %r' % (donde, k))
    m['reglas'] = dict((k, enteros(r[k], n, '%s [reglas] %s' % (donde, k))) for k, n in esperado.items())
    al = pares(sec['aliens'], donde + ' [aliens]')
    m['aliens'] = []
    for g in range(4):
        if 'g%d' % g not in al:
            raise Error('%s [aliens]: falta g%d (8 valores: tipos 1..8 para ese numero de grupos)' % (donde, g))
        m['aliens'].append(enteros(al['g%d' % g], 8, '%s [aliens] g%d' % (donde, g)))
    for obsoleta in ('plataformas', 'cabecera'):
        if obsoleta in sec:
            raise Error('%s: la seccion [%s] ya no existe: las plataformas van en [mapa] (r/R, y/Y, b/B, ver doc/campanas.md) y la cabecera del Spectrum no se guarda' % (donde, obsoleta))
    m['ents'] = {'raw': {}}
    for l in sec.get('entidades', []):
        t = l.split('#')[0].strip()
        if not t:
            continue
        k, _, v = t.partition('=')
        k = k.strip()
        if k == 'orden':
            m['ents']['orden'] = [tuple(int(a) for a in p.split(',')) for p in v.split()]
        else:
            xy = tuple(int(a) for a in k.split(','))
            m['ents']['raw'][xy] = bytes(enteros(v, 13, donde + ' [entidades] ' + k))
    m['parches'] = {}
    for l in sec.get('parches', []):
        t = l.split('#')[0].strip()
        if not t:
            continue
        k, _, v = t.partition('=')
        x, y = (int(a) for a in k.split(','))
        m['parches'][(x, y)] = int(v, 0)
    m['art'] = Mapa(sec['mapa'], donde + ' [mapa]')
    return m


def construye_mision(m):
    donde = m['donde']
    T, plats, ents, ev = compilar_mapa(m['art'], m['parches'], m['ents'], donde)
    cab = bytearray(CAB_LEN)
    for g in range(4):                                              # cab[4k + g] (en el Spectrum cab[5 + 4k + g]): aliens del tipo k+1 con g grupos
        for k in range(8):
            cab[4 * k + g] = m['aliens'][g][k]
    for k in range(3):                                              # 3 registros de 9 B (en el Spectrum +0x39): x, y, w, h, lado, comandante, marinos
        if plats[k] is None:
            continue
        o = 32 + 9 * k
        cab[o:o + 9] = bytes(plats[k]['rect'] + [plats[k]['flag']] + list(plats[k]['cmd']) + list(plats[k]['marinos']))
    r = m['reglas']
    obj = ev.get('objeto_fijo') or ev.get('objeto_portatil')
    reg = bytes(r['ranuras'] + r['refuerzos'] + r['aparicion'] + r['puntos_muerte'] + r['umbral'] + r['puntos_objetivo'] +
                r['puntos_superviviente'] + r['puntos_baja'] + r['puntos_minimos'] + r['puntos_tipo9'] + r['armadura_tipo9'] +
                [int(obj is not None), int('objeto_portatil' in ev)] + list(obj or (0, 0)) +
                [int('acorazado' in ev)] + list(ev.get('acorazado', (0, 0))) + [0] * 5)
    assert len(reg) == REG_LEN, len(reg)
    cel = bytes(T)
    ent = b''.join(ents)
    if not 1 <= m['numero'] <= NMIS:
        raise Error('%s: numero de mision %d fuera de 1..12' % (donde, m['numero']))
    tx = tabla([m['titulo'], m['briefing'], m['secundaria'], m['objeto'], m['entidad9']], [LIM_TIT, LIM_BRIEF, LIM_SEC, LIM_OBJ, LIM_E9], donde + ' texto')
    secc = [cel, bytes(cab), reg, ent, tx]
    off, o = [], 8 + 2 * NSEC_MIS
    for x in secc:                                                  # directorio: offset de cada seccion desde el inicio del fichero
        off.append(o)
        o += len(x)
    return (MAGIC_M + bytes([VER_MIS, m['numero'], len(ents), 5]) + b''.join(struct.pack('>H', x) for x in off) + b''.join(secc)), (cel, bytes(cab), reg, ent)


# ---- la campana --------------------------------------------------------------------------------------------------------------
LISTAS = [('informe', 13), ('mensajes', 22), ('rangos', 6), ('aliens', 9), ('menu', 3), ('titulo', TIT_LINEAS)]
FRASES = ['ganada', 'perdida', 'titulo_informe', 'minimos']


def parsea_campana(ruta):
    """ficha de campana: [campana] (titulo, autor, idioma, descripcion, misiones = N) y [misiones] (N entradas). Los textos del juego no van aqui: ver parsea_juego"""
    sec = secciones(ruta)
    donde = os.path.basename(ruta)
    c = {'donde': donde}
    for obsoleta in [n for n, _ in LISTAS] + ['frases']:
        if obsoleta in sec:
            raise Error('%s: la seccion [%s] ya no va en la campana: son textos del juego (assets/game_<idioma>.ini, ver doc/campanas.md)' % (donde, obsoleta))
    d = pares(sec.get('campana', []), donde + ' [campana]')
    for k in ('titulo', 'autor', 'idioma', 'descripcion'):
        c[k] = esc(d.get(k, ''))
    if not c['titulo']:
        raise Error('%s [campana]: falta titulo' % donde)
    if 'misiones' not in d:
        raise Error('%s [campana]: falta misiones = N (numero de misiones de la campana, 1..%d)' % (donde, NMIS))
    try:
        n = int(d['misiones'])
    except ValueError:
        raise Error('%s [campana]: misiones debe ser un numero: %r' % (donde, d['misiones']))
    if not 1 <= n <= NMIS:
        raise Error('%s [campana]: misiones = %d, debe estar entre 1 y %d' % (donde, n, NMIS))
    c['n'] = n
    f = pares(sec.get('misiones', []), donde + ' [misiones]')
    for k in f:
        if not k.isdigit() or not 1 <= int(k) <= n:
            raise Error('%s [misiones]: la mision %s sobra (misiones = %d)' % (donde, k, n))
    c['fich'] = []
    for i in range(1, n + 1):
        if str(i) not in f:
            raise Error('%s [misiones]: falta la mision %d (formato: N = fichero_binario fuente.txt)' % (donde, i))
        t = f[str(i)].split()
        if len(t) != 2:
            raise Error('%s [misiones] %d: se esperaba "fichero_binario fuente.txt"' % (donde, i))
        if not re.match(r'^[A-Za-z0-9_]{1,36}$', t[0]):
            raise Error('%s [misiones] %d: nombre de fichero no valido: %r' % (donde, i, t[0]))
        c['fich'].append((t[0], t[1]))
    return c


def parsea_juego(ruta, claves=None):
    """textos del juego (assets/game_es.ini, game_en.ini): [juego] (idioma, fichero) y las listas de LISTAS + [frases]"""
    sec = secciones(ruta)
    donde = os.path.basename(ruta)
    c = {'donde': donde}
    d = pares(sec.get('juego', []), donde + ' [juego]')
    c['idioma'] = d.get('idioma', '')
    c['fichero'] = d.get('fichero', '')
    if not re.match(r'^[A-Za-z0-9_]{1,36}$', c['fichero']):
        raise Error('%s [juego]: falta fichero = nombre del binario (p. ej. game_s_bin; letras, cifras y _)' % donde)
    c['listas'] = {}
    for nom, n in LISTAS:
        if nom not in sec:
            raise Error('%s: falta la seccion [%s]' % (donde, nom))
        if nom == 'titulo':                                        # lineas tal cual (las vacias cuentan); las que faltan hasta TIT_LINEAS, vacias
            lista = [l.rstrip() for l in sec[nom] if not l.startswith('#')]
            while lista and not lista[-1]:
                lista.pop()
            if len(lista) > n:
                raise Error('%s [titulo]: %d lineas y el maximo es %d' % (donde, len(lista), n))
            lista += [''] * (n - len(lista))
        elif nom == 'informe':                                       # textos largos separados por una linea con ---
            blq, cur = [], []
            for l in sec[nom]:
                if l.startswith('#'):
                    continue
                if l.strip() == '---':
                    blq.append(cur); cur = []
                else:
                    cur.append(l)
            blq.append(cur)
            lista = ['\n'.join(b).strip('\n') for b in blq]
        else:
            lista = [l for l in sec[nom] if l.strip() and not l.lstrip().startswith('#')]
        if len(lista) != n:
            raise Error('%s [%s]: hay %d textos y deben ser %d' % (donde, nom, len(lista), n))
        c['listas'][nom] = [esc(t.strip('\n')) if nom == 'informe' else esc(t) for t in lista]
        if nom in ('menu', 'titulo'):                              # texto con marcas de color {0}..{7}: 32 columnas visibles como maximo (pantalla de 256 px)
            for i, t in enumerate(c['listas'][nom]):
                vis = re.sub(r'\{[0-7]\}', '', t)
                if len(vis) > 32 or re.search(r'[{}]', vis):
                    raise Error('%s [%s] %d: mas de 32 columnas o llaves sin sentido (solo {0}..{7} = tinta): %r' % (donde, nom, i + 1, t))
    ini = parsea_interfaz(sec.get('interfaz'), donde)
    claves = claves or lee_claves()
    d = dict(ini)
    falta = [k for k in claves if k not in d]
    sobra = [k for k, _ in ini if k not in claves]
    if falta or sobra:
        raise Error('%s [interfaz]: claves que faltan: %s; claves desconocidas (no estan en assets/ui_claves.txt): %s' % (donde, ', '.join(falta) or '-', ', '.join(sobra) or '-'))
    c['interfaz'] = [(k, d[k]) for k in claves]                # en el orden de los indices; el orden de las lineas del .ini es libre
    fr = pares(sec.get('frases', []), donde + ' [frases]')
    for k in FRASES:
        if k not in fr:
            raise Error('%s [frases]: falta %s' % (donde, k))
    c['frases'] = [esc(fr[k]) for k in FRASES]
    return c


def parsea_interfaz(lineas, donde):
    """[interfaz]: lineas 'clave = texto' en cualquier orden (el indice TX_<CLAVE> lo da assets/ui_claves.txt, no la posicion de la linea). El texto es lo que hay tras '= ' tal cual; entre comillas dobles
    si empieza o acaba en espacios. Solo se ignoran las lineas vacias y las que empiezan por #. -> lista de (clave, texto)"""
    if lineas is None:
        raise Error('%s: falta la seccion [interfaz]' % donde)
    r, vistas = [], set()
    for l in lineas:
        if not l.strip() or l.lstrip().startswith('#'):
            continue
        if '=' not in l:
            raise Error('%s [interfaz]: se esperaba clave = texto: %r' % (donde, l))
        k, v = l.split('=', 1)
        k = k.strip()
        v = v[1:] if v.startswith(' ') else v
        if len(v) >= 2 and v[0] == '"' and v[-1] == '"':
            v = v[1:-1]
        if not re.match(r'^[a-z0-9_]+$', k) or k in vistas:
            raise Error('%s [interfaz]: clave no valida o repetida: %r' % (donde, k))
        vistas.add(k)
        r.append((k, esc(v)))
    return r


def cabecera_interfaz(claves):
    """src/data/sc_ui_ids.h: un TX_<CLAVE> por clave de assets/ui_claves.txt, en el orden de ese fichero"""
    o = ['/* sc_ui_ids.h - GENERADO por tools/campana.py (make campana) desde assets/ui_claves.txt; no se edita a mano. */',
         '#ifndef SC_UI_IDS_H', '#define SC_UI_IDS_H', 'enum {']
    o += ['    TX_%s,' % k.upper() for k in claves]
    o += ['    SC_UI_N', '};', '#endif', '']
    return '\n'.join(o)


def construye_campana(c):
    textos = [c['titulo'], c['autor'], c['idioma'], c['descripcion']] + [nom for nom, _ in c['fich']]
    lims = [47, 47, 15, 255] + [36] * len(c['fich'])
    return MAGIC_C + bytes([VER_CAM, c['n'], 0, 0]) + tabla(textos, lims, c['donde'])


def construye_juego(c):
    textos, lims = [], []
    for nom, n in LISTAS:
        textos += c['listas'][nom]
        lims += [400 if nom == 'informe' else (80 if nom == 'titulo' else 40)] * n
    textos += [t for _, t in c['interfaz']]
    lims += [48] * len(c['interfaz'])
    textos += c['frases']
    lims += [120] * len(c['frases'])
    return MAGIC_G + bytes([VER_GAME, 0, 0, 0]) + tabla(textos, lims, c['donde'])


def ficha(src):
    """(ruta de la ficha de campana, nombre del binario): el unico *_cam.txt de la carpeta (spacecrusade_s_cam.txt -> spacecrusade_s_cam)"""
    f = sorted(x for x in os.listdir(src) if x.endswith('_cam.txt'))
    if len(f) != 1:
        raise Error('%s: tiene que haber un unico *_cam.txt y hay %d' % (src, len(f)))
    return os.path.join(src, f[0]), f[0][:-4]


def cmd_build(src, dst):
    fcam, bcam = ficha(src)
    cam = parsea_campana(fcam)
    os.makedirs(dst, exist_ok=True)
    vistos = set()
    for i, (nom, fte) in enumerate(cam['fich']):
        if nom in vistos:
            raise Error('nombre de fichero repetido: ' + nom)
        vistos.add(nom)
        m = parsea_mision(os.path.join(src, fte))
        if m['numero'] != i + 1:
            raise Error('%s: [mision] numero = %d pero es la mision %d de la campana' % (fte, m['numero'], i + 1))
        b, _ = construye_mision(m)
        if dst:
            open(os.path.join(dst, nom), 'wb').write(b)
    b = construye_campana(cam)
    open(os.path.join(dst, bcam), 'wb').write(b)
    cam['binario'] = bcam
    return cam


def main(a):
    if len(a) >= 3 and a[0] == 'build':
        cam = cmd_build(a[1], a[2])
        print('campana "%s": %d misiones + %s -> %s' % (cam['titulo'], cam['n'], cam['binario'], a[2]))
    elif len(a) >= 3 and a[0] == 'juego':
        g = parsea_juego(a[1])
        os.makedirs(a[2], exist_ok=True)
        open(os.path.join(a[2], g['fichero']), 'wb').write(construye_juego(g))
        print('textos del juego (%s) -> %s' % (g['idioma'], os.path.join(a[2], g['fichero'])))
    elif len(a) >= 2 and a[0] == 'ids':
        h = cabecera_interfaz(lee_claves())
        if not os.path.exists(a[1]) or open(a[1]).read() != h:
            open(a[1], 'w').write(h)
        print('claves de la interfaz -> %s' % a[1])
    elif len(a) >= 2 and a[0] == 'check':
        cam = parsea_campana(ficha(a[1])[0])
        for i, (nom, fte) in enumerate(cam['fich']):
            construye_mision(parsea_mision(os.path.join(a[1], fte)))
        construye_campana(cam)
        print('ok: %s' % cam['titulo'])
    elif a and a[0] == 'importar':
        print('OBSOLETO: la importacion desde el Spectrum (campana_importar.py) no vale con el formato de plataformas en el mapa; los .txt ya se editan a mano.', file=sys.stderr)
        return 2
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except Error as e:
        print('ERROR: %s' % e, file=sys.stderr)
        sys.exit(1)

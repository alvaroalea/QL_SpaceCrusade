#!/usr/bin/env python3
"""Reglas de Space Crusade (128K): implementaciones de referencia en Python (movimiento, linea de vision, dano, puntos, puntuacion,
rango) + verificacion contra el codigo Z80 original ejecutado en el oraculo (sc_sim.PySys) + generacion de assets/json/reglas_tablas.json.

Uso:  sc_reglas.py <dir_carga> <dir_analisis> [--verificar] [--json]
  <dir_carga>   contiene bank0.bin... y juego_m1.z80 (lo deja sc_verifica_oraculo.py / sc_extract.py en work/ o carga/)
  --json        escribe <dir_analisis>/assets/json/reglas_tablas.json  (tablas de armas, aliens, misiones, puntuacion)
  --verificar   compara las implementaciones de referencia con el Z80 (aleatorio con semilla fija; ~1 min)
Cada funcion indica la direccion Z80 que reimplementa. (C) = confirmada con el oraculo en --verificar."""
import sys, os, json, random, collections
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)

# ------------------------------------------------------------------ tablas (bank0)
def cargar_banco0(carga):
    return open(os.path.join(carga, 'bank0.bin'), 'rb').read()

def tabla_armas(b0):
    """bank0:E094, 10 armas x 10 bytes: [pes_melee, lig_melee, pes_dist, lig_dist, ptrA(16) objetivos, ptrB(16) efecto, movimiento, bonus]"""
    out = []
    for w in range(10):
        r = b0[0xE094 - 0xC000 + 10 * w: 0xE094 - 0xC000 + 10 * w + 10]
        out.append(dict(arma=w, melee_dados_def=r[0], melee_dados_atq=r[1], dist_dados_def=r[2], dist_dados_atq=r[3],
                        ptrA='%04X' % (r[4] | r[5] << 8), ptrB='%04X' % (r[6] | r[7] << 8), movimiento=r[8], byte9='%02X' % r[9]))
    return out

def tabla_aliens(b0):
    """bank0:E0FF, 9 filas (tipo 0..8) x 6 bytes: [pes_melee, lig_melee, pes_dist, lig_dist, armadura, movimiento]"""
    out = []
    for t in range(9):
        r = b0[0xE0FF - 0xC000 + 6 * t: 0xE0FF - 0xC000 + 6 * t + 6]
        out.append(dict(tipo=t, melee_dados_def=r[0], melee_dados_atq=r[1], dist_dados_def=r[2], dist_dados_atq=r[3], armadura=r[4], movimiento=r[5]))
    return out

NOMBRES_ALIEN = ['NO IDENTIFICADO (blip)', 'GRETCHIN', 'ORK', 'ROBAGENES', 'MARINO DEL CAOS', 'COMANDANTE CAOS', 'ANDROIDE', 'ACORAZADO', 'NO IDENTIFICADO (falso/objeto)']
# vida inicial (+4 de la entidad, 0x787E / 0x717C): 1 para todos, 3 el Acorazado (entidad objetivo 0xABFA)
VIDA_ALIEN = [0, 1, 1, 1, 1, 1, 1, 3, 1]

# ------------------------------------------------------------------ dados (0x97CA / 0x97D4, ver 05 s3)
DADO_ATQ = {0: 4 / 6, 1: 1 / 6, 2: 1 / 6}
DADO_DEF = {0: 3 / 6, 1: 1 / 6, 2: 1 / 6, 3: 1 / 6}
def tirar(rnd, n_def, n_atq):
    """95D4/96D3: (total = suma de dados atq + def, max_def). rnd(n) -> 0..n-1 (0x95C5)."""
    atq = [(lambda r: r if r < 3 else 0)(rnd(6)) for _ in range(n_atq)]
    dfn = [(lambda r: r if r < 4 else 0)(rnd(6)) for _ in range(n_def)]
    return sum(atq) + sum(dfn), max(dfn) if dfn else 0

# ------------------------------------------------------------------ mapa
W = 40
def libre(v):          # 0xC36B: transitable por movimiento = (celda & 0x7F) < 0x10
    return (v & 0x7F) < 0x10

def alcance_movimiento(g, x, y, rango, diag=True):
    """0xC547 (flood-fill 8 direcciones, coste 1, 'diag' = no 2x2). Devuelve {(x,y): distancia}. g[y][x] = byte de celda."""
    d = {(x, y): 0}; q = collections.deque([(x, y)])
    dirs = [(0, -1), (0, 1), (-1, 0), (1, 0)] + ([(-1, -1), (1, -1), (-1, 1), (1, 1)] if diag else [])
    while q:
        cx, cy = q.popleft()
        if d[(cx, cy)] == rango: continue
        for dx, dy in dirs:
            nx, ny = cx + dx, cy + dy
            if 0 <= nx < W and 0 <= ny < W and (nx, ny) not in d and libre(g[ny][nx]):
                d[(nx, ny)] = d[(cx, cy)] + 1; q.append((nx, ny))
    return d

def _visita(g, vis, x, y):          # 0xC72A: True = el rayo continua
    if not (0 <= x < W and 0 <= y < W): return False
    k = g[y][x] & 0x70
    if k == 0: vis.add((x, y)); return True
    if k in (0x10, 0x20): return False       # muro/puerta: corta sin marcar
    vis.add((x, y)); return False            # unidad / casilla 0x3x: marca y corta

def _rayo(g, vis, ox, oy, tx, ty):  # 0xC6D0 (Bresenham)
    dx, dy = tx - ox, ty - oy
    sx = 1 if dx >= 0 else -1; sy = 1 if dy >= 0 else -1
    adx, ady = abs(dx), abs(dy)
    if ady < adx: major, minor, ms = adx, ady, (sx, 0)
    else: major, minor, ms = ady, adx, (0, sy)
    err = minor >> 1; n = major; x, y = ox, oy
    while True:
        if not _visita(g, vis, x, y): return
        if n == 0: return
        n -= 1; err += minor
        if err - major >= 0: err -= major; x += sx; y += sy
        else: x += ms[0]; y += ms[1]

def linea_de_vision(g, ox, oy):
    """0x94C4: rayos desde (ox,oy) a las 160 celdas del borde del tablero 40x40. La celda origen se pone a 0 antes (lo hace el llamador).
    Devuelve el conjunto de celdas marcadas (bit 7). Orden de los rayos: 0x94C6 (x=B-1,y=0 / y=39) y 0x94D6 (x=0 / x=39, y=B-1)."""
    g = [r[:] for r in g]; g[oy][ox] = 0
    vis = set()
    for b in range(40, 0, -1): _rayo(g, vis, ox, oy, b - 1, 0); _rayo(g, vis, ox, oy, b - 1, 39)
    for b in range(40, 0, -1): _rayo(g, vis, ox, oy, 0, b - 1); _rayo(g, vis, ox, oy, 39, b - 1)
    return vis

# ------------------------------------------------------------------ dano
def dano_alien(tipo, dano, vida, ignora_armadura, tabla):
    """0xD42C. -> (muere, vida_restante, sobrante). armadura = tabla[tipo]['armadura'] (0 si 'ignora_armadura' = melee o trampa)"""
    arm = 0 if ignora_armadura else tabla[tipo]['armadura']
    a = arm - dano
    if a >= 0: return False, vida, 0
    a += vida
    if a >= 1: return False, a, 0
    return True, 0, -a

def dano_marino(dano, armadura, vida, ignora_armadura):
    """0xD370. armadura = +0x40 (2, o 3 con item +0x25 del comandante), vida = +0x42 (1; comandante 6). -> (muere, vida, sobrante)"""
    arm = 0 if ignora_armadura else armadura
    a = arm - dano
    if a >= 0: return False, vida, 0
    a += vida
    if a >= 1: return False, a, 0
    return True, 0, -a

def puntos_muerte_alien(cabecera, tipo):
    """0xD477: contador[tipo-1] += cabecera[9 + 4*(tipo-1)]  (columna 'grupos=0' de la fila tipo+1; tipo 8 no puntua)"""
    return 0 if tipo == 8 else cabecera[9 + 4 * (tipo - 1)]

def puntuacion_grupo(contadores10, supervivientes, bonus_sup, extra5, objetivo, bonus_flag_valor=0):
    """0x9421: suma(10 contadores) + supervivientes*cab[0x37] + (IX+5) + 30 si objetivo + valor(rutina 0x6CDD) si (IX+4).bit7"""
    return sum(contadores10) + supervivientes * bonus_sup + extra5 + (30 if objetivo else 0) + bonus_flag_valor

TRAMOS_INFORME = [(81, 5, '+3'), (61, 4, '+2'), (51, 3, '+1'), (31, 2, '+1'), (20, 1, 'reset'), (0, 0, 'reset')]   # 0x6C81 (umbral, texto, insignias)
def tramo_informe(p):
    for u, t, h in TRAMOS_INFORME:
        if p >= u: return t, h

# ------------------------------------------------------------------ JSON de tablas
def json_tablas(carga, analisis):
    b0 = cargar_banco0(carga)
    miss = []
    for n in range(1, 13):
        d = json.load(open(os.path.join(analisis, 'assets/json/misiones/mision_%02d.json' % n)))
        h = d['cabecera_A745_119B']
        if isinstance(h, str): h = list(bytes.fromhex(h.replace(' ', '')))
        filas = {t: h[5 + 4 * (t - 1): 9 + 4 * (t - 1)] for t in range(1, 9)}       # [col0, g=1, g=2, g=3]
        miss.append(dict(
            mision=n,
            ranuras_entidad_iniciales_cab0=h[0], refuerzos_por_turno_cab1=h[1],
            ventana_aparicion_x0_y0_w_h_cab2_5=h[2:6],
            aliens_por_tipo_y_grupos={str(t): dict(zip(['g0_no_usado_como_cuenta', 'g1', 'g2', 'g3'], f)) for t, f in filas.items()},
            puntos_por_muerte_tipo_1_7=[puntos_muerte_alien(h, t) for t in range(1, 8)],
            umbral_dano_objetivo_cab35=h[0x35], puntos_objetivo_cab36=h[0x36], puntos_por_superviviente_cab37=h[0x37],
            puntos_por_baja_cab38=h[0x38], puntos_minimos_cab75=h[0x75],
            rutina_objetivo_cab65='%04X' % (h[0x65] | h[0x66] << 8), rutina_bonus_cab67='%04X' % (h[0x67] | h[0x68] << 8),
            rutina_objetivo_destruido_cab63='%04X' % (h[0x63] | h[0x64] << 8)))
    j = dict(
        _origen='bank0:E094 (armas), bank0:E0FF (aliens), cabeceras de mision 0xA745 (assets/json/misiones), fija:0x6C81 (informe). Regenerar: sc_reglas.py --json',
        armas=tabla_armas(b0), aliens=tabla_aliens(b0), aliens_nombres=NOMBRES_ALIEN, aliens_vida_inicial=VIDA_ALIEN,
        marino=dict(registro_bytes=17, armadura=2, armadura_comandante_con_item_0x25=3, vida=1, vida_comandante=6,
                    movimiento='arma.movimiento (6; 4 para armas 4,5,6); 6 si el grupo tiene el item +0x27',
                    acciones_por_turno=dict(mover=1, disparar=1)),
        dados=dict(ataque=DADO_ATQ, defensa=DADO_DEF, total='suma de todos los dados (ataque y defensa); max_def = maximo de dados de defensa'),
        informe_tramos=[dict(puntos_min=u, texto_informe=t, insignias=h) for u, t, h in TRAMOS_INFORME],
        turnos_maximos=40, mision_distinta_si_fallo_texto_por_puntos=[dict(puntos_min=61, texto=8), dict(puntos_min=20, texto=7), dict(puntos_min=0, texto=6)],
        rangos=['Sargento', 'Teniente Junior', 'Teniente Senior', 'Capitan Junior', 'Capitan Senior', 'Capitan Supremo'],
        misiones=miss)
    p = os.path.join(analisis, 'assets/json/reglas_tablas.json')
    json.dump(j, open(p, 'w'), indent=1, ensure_ascii=False); print('escrito', p)

# ------------------------------------------------------------------ verificacion con el oraculo
def verificar(carga, analisis):
    from sc_sim import PySys
    snap = os.path.join(carga, 'juego_m1.z80')
    if not os.path.exists(snap): snap = os.path.join(carga, '..', 'juego_m1.z80')
    M = 0x9EBD; G = 0xA7BC
    b0 = cargar_banco0(carga); aliens = tabla_aliens(b0)
    s0 = PySys(snap); g0 = [[s0.mem[M + y * 40 + x] for x in range(40)] for y in range(40)]
    fallos = 0
    def ok(nombre, cond):
        nonlocal fallos
        print(('OK    ' if cond else 'FALLA ') + nombre); fallos += (not cond)
    random.seed(1)
    cand = [(x, y) for y in range(40) for x in range(40) if g0[y][x] & 0x70 == 0]
    # 1. movimiento
    todos = True
    for (x, y), r in [(c, random.choice((3, 4, 6, 8))) for c in random.sample(cand, 12)]:
        s = PySys(snap); s.mem[0x9DD1] = r
        s.call(0xC547, bank=0, DE=y * 256 + x, IX=G, IY=0x9DBF)
        marc = {(xx, yy) for yy in range(40) for xx in range(40) if s.mem[M + yy * 40 + xx] & 0x80 and not g0[yy][xx] & 0x80}
        ref = set(alcance_movimiento(g0, x, y, r))
        todos &= (marc == ref)
    ok('movimiento C547 == flood-fill 8 dir. (12 casos)', todos)
    # 2. linea de vision
    todos = True
    for (x, y) in random.sample(cand, 12):
        s = PySys(snap); s.mem[M + y * 40 + x] = 0
        s.call(0x94C4, bank=0, DE=y * 256 + x, IX=G, IY=0x9DBF)
        marc = {(xx, yy) for yy in range(40) for xx in range(40) if s.mem[M + yy * 40 + xx] & 0x80 and not g0[yy][xx] & 0x80}
        todos &= (marc == linea_de_vision(g0, x, y))
    ok('linea de vision 94C4 == Bresenham a 160 celdas de borde (12 casos)', todos)
    # 3. dano a aliens (D42C)
    todos = True
    for t in range(1, 8):
        for d in range(0, 12):
            s = PySys(snap); m = s.mem; a = 0xA9A2 + 15 * 12
            for j in range(15): m[a + j] = 0
            m[a] = 10; m[a + 1] = 14; m[a + 4] = VIDA_ALIEN[t]; m[a + 8] = t; m[a + 9] = t
            m[M + 14 * 40 + 10] = 0x80 | d; m[0x9DBF + 0x2D] = 0
            s.call(0xD42C, bank=0, IX=a, IY=0x9DBF)
            muere, vida, sob = dano_alien(t, d, VIDA_ALIEN[t], False, aliens)
            todos &= (bool(m[a + 0xC] & 0x80) == muere) and (muere or m[a + 4] == vida) and (not muere or m[0x9DF4] == sob)
    ok('dano a aliens D42C == dano_alien (7 tipos x 12 danos, armadura aplicada)', todos)
    # 3b. con flag IY+2D (melee / trampa): armadura ignorada
    todos = True
    for t_ in (1, 2, 3, 7):
        for d in range(0, 8):
            s = PySys(snap); m = s.mem; a = 0xA9A2 + 15 * 12
            for j in range(15): m[a + j] = 0
            m[a] = 10; m[a + 1] = 14; m[a + 4] = VIDA_ALIEN[t_]; m[a + 8] = t_; m[a + 9] = t_
            m[M + 14 * 40 + 10] = 0x80 | d; m[0x9DBF + 0x2D] = 0x80
            s.call(0xD42C, bank=0, IX=a, IY=0x9DBF)
            muere, vida, sob = dano_alien(t_, d, VIDA_ALIEN[t_], True, aliens)
            todos &= (bool(m[a + 0xC] & 0x80) == muere) and (muere or m[a + 4] == vida)
    ok('dano melee/trampa (flag IY+2D) ignora la armadura del alien', todos)
    # 4. dano a marinos (D370)
    todos = True
    for k, vida0 in ((1, 6), (2, 1)):
        for d in range(0, 12):
            s = PySys(snap); m = s.mem
            s.call(0xC3CD, bank=0, A=k, IX=G, IY=0x9DBF)
            m[G + 0x3C] = 10; m[G + 0x3D] = 14; m[M + 14 * 40 + 10] = 0x80 | d
            s.call(0x76A5, bank=0, IX=G, IY=0x9DBF); m[0x9DBF + 0x2D] = 0
            arm, vida = m[G + 0x40], m[G + 0x42]
            s.call(0xD370, bank=0, IX=G, IY=0x9DBF)
            muere, v, sob = dano_marino(d, arm, vida, False)
            todos &= (bool(m[G + 0x43] & 0x80) == muere) and (muere or m[G + 0x42] == v) and arm == 2 and vida == vida0
    ok('dano a marinos D370 == dano_marino (comandante vida 6, marino vida 1, armadura 2)', todos)
    # 5. puntos por muerte
    import json as _j
    h = list(s0.mem[0xA745 + i] for i in range(119)); todos = True
    for t in range(1, 9):
        s = PySys(snap); m = s.mem; a = 0xA9A2 + 15 * 12
        for j in range(15): m[a + j] = 0
        m[a] = 10; m[a + 1] = 14; m[a + 8] = t; m[a + 9] = t; m[a + 0xC] = 0x80
        for i in range(10): m[0x9E35 + i] = 0
        s.call(0xD477, bank=0, IX=a, IY=0x9DBF)
        cont = [m[0x9E35 + i] for i in range(10)]
        todos &= (sum(cont) == puntos_muerte_alien(h, t))
    ok('puntos por muerte D477 == cab[9+4*(tipo-1)] (M1, tipos 1..8)', todos)
    # 6. puntuacion 9421
    todos = True
    for _ in range(10):
        cnt = [random.randint(0, 20) for _ in range(10)]; sup = random.randint(0, 5); e5 = random.choice((0, 1)); obj = random.random() < .5
        s = PySys(snap); m = s.mem
        for i in range(10): m[G + 0x30 + i] = cnt[i]
        for k in range(1, 6): m[G + 0x3C + 17 * k + 5] = 0x80 if k <= sup else 0
        m[G + 5] = e5; m[G + 3] = 0x80 if obj else 0; m[G + 4] = 0
        r = s.call(0x9421, bank=0, IX=G, IY=0x9DBF)['HL']
        todos &= (r == puntuacion_grupo(cnt, sup, m[0xA77C], e5, obj))
    ok('puntuacion 9421 == suma + supervivientes*cab[0x37] + (IX+5) + 30 si objetivo', todos)
    # 7. arranque: aliens iniciales = ranuras libres entre las primeras cab[0] entidades
    s = PySys(snap); m = s.mem; m[0x9DBF + 0x43] = 0x80
    s.call(0x7149, bank=0, IY=0x9DBF)
    libres0 = sum(1 for i in range(h[0]) if (s0.mem[0xA9A2 + 15 * i + 8] == 0xFF))
    creados = sum(1 for i in range(h[0]) if m[0xA9A2 + 15 * i + 8] != 0xFF and m[0xA9A2 + 15 * i + 9] not in (0, 9))
    ok('aparicion inicial 7149 = ranuras libres de las primeras cab[0] entidades (%d == %d)' % (creados, libres0), creados == libres0)
    print('RESULTADO:', 'TODO OK' if not fallos else '%d FALLOS' % fallos)
    return fallos

if __name__ == '__main__':
    carga, analisis = sys.argv[1], sys.argv[2]
    if '--json' in sys.argv: json_tablas(carga, analisis)
    if '--verificar' in sys.argv: sys.exit(1 if verificar(carga, analisis) else 0)

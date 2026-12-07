#!/usr/bin/env python3
"""Convierte las melodias de Hero Quest (ZX Spectrum 128K, banco 4) a ficheros ProTracker 3 (.pt3, Vortex Tracker II).

Como se hace: el motor de src/music.c (traduccion verificada del reproductor original) se compila para el PC con un gancho en nota()
(tools/hq_musica_trace.c) y se ejecuta una pasada completa de cada melodia: sale, para cada nota, el instante, el instrumento, la nota,
la duracion y el maximo de volumen, y fotograma a fotograma el periodo, el volumen, el ruido y el mezclador de cada canal.
Con eso se construye el PT3:
  * 1 fila = 1 tic del original (la velocidad del PT3 = fotogramas por tic: 12, 7 y 6); una nota empieza siempre en un tic.
  * cada instrumento del original es una muestra (volumen, ruido, mezclador y vibrato por fotograma) y un ornamento (arpegio);
    el vibrato depende de la nota, asi que un instrumento puede dar varias muestras (se descartan las raras si no caben 31).
  * los instrumentos con envolvente de volumen larga (mas de lo que cabe en las 64 lineas de una muestra) llevan el volumen por filas:
    la muestra va a volumen 15 y cada fila fija el volumen del canal (comandos Cx), con el valor medio de esa fila.
  * un maximo de volumen < 15 se traduce al volumen de canal de la nota.
Tabla de notas del PT3: la 1 (Sound Tracker, 1,7734 MHz), la mas cercana a la del original (error medio 6 centesimas de semitono).
Despues se reproduce el PT3 con un reproductor propio y se compara con la traza (ver --verificar).
Uso: hq_musica_pt3.py [-o dir] [--verificar]   (por defecto asset/musica/pt3/melodia_N.pt3, N = 1, 2, 3)"""
import sys, os, re, subprocess, collections, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = ROOT + '/build/pt3'
CAP = 64                      # lineas maximas de una muestra o de un ornamento
MAXRUN_A = 56                 # un instrumento es "exacto" si su volumen se estabiliza antes de esta linea

# ---------------------------------------------------------------- tabla de notas PT3 (tabla 1, Sound Tracker)
def pt3_tabla():
    hi = [0x0E, 0x0E, 0x0D, 0x0C, 0x0B, 0x0B, 0x0A, 0x09, 0x09, 0x08, 0x08, 0x07]
    lo = [0xF8, 0x10, 0x60, 0x80, 0xD8, 0x28, 0x88, 0xF0, 0x60, 0xE0, 0x58, 0xE0]
    t = [hi[i] << 8 | lo[i] for i in range(12)]
    for i in range(12, 96): t.append(t[i - 12] >> 1)
    t[23] = (t[23] & 0xFF00) | 0xFD
    t[46] = (t[46] & 0xFF00) | ((t[46] & 0xFF) - 1)
    return t
PT3PER = pt3_tabla()

# ---------------------------------------------------------------- traza del motor
def traza(cancion, P, dest):
    os.makedirs(BUILD, exist_ok=True)
    src = open(ROOT + '/src/music.c').read()
    assert src.count('c->cnt = c->dur;') == 1
    open(BUILD + '/music_h.c', 'w').write(src.replace('c->cnt = c->dur;', 'c->cnt = c->dur; nota_hook(c);'))
    exe = BUILD + '/trace'
    subprocess.check_call(['gcc', '-std=gnu89', '-w', '-I' + ROOT + '/src', '-I' + BUILD, '-DHOST', '-o', exe, ROOT + '/tools/hq_musica_trace.c'])
    dat = BUILD + '/musica_zx.bin'
    subprocess.check_call([sys.executable, ROOT + '/tools/hq_musica_empaquetar.py', '--zx', '-o', dat], stdout=subprocess.DEVNULL)
    out = subprocess.check_output([exe, str(cancion), str(P), dat]).decode().split('\n')
    N = []; F = []
    for l in out:
        if not l: continue
        p = l.split()
        v = list(map(int, p[1:] if p[0] == 'N' else p[2:]))
        (N if p[0] == 'N' else F).append(v)
    d = open(dat, 'rb').read()
    eng = [d[5002 + 2 * i] | d[5003 + 2 * i] << 8 for i in range(128)]
    return N, F, eng

def longitud_pasada(cancion):
    t = open(ROOT + '/asset/musica/psg/resumen_psg.txt').read()
    m = re.search(r'melodia %d: .*?vuelve a empezar tras (\d+) fotogramas' % cancion, t)
    return int(m.group(1))

# ---------------------------------------------------------------- utilidades de secuencias
def compactar(seq, maxp=24):
    """(k, p): seq[i] == seq[i+p] para i >= k, con k+p minimo; p = 0 si no hay repeticion"""
    L = len(seq); best = (L, 0)
    for p in range(1, min(maxp, L) + 1):
        k = L - p
        while k > 0 and seq[k - 1] == seq[k - 1 + p]: k -= 1
        if k + p < L and (best[1] == 0 or k + p < best[0] + best[1]): best = (k, p)
    return best

def prefijo(a, b):
    """a es prefijo de b"""
    return len(a) <= len(b) and tuple(b[:len(a)]) == tuple(a)

def fusionar(secuencias):
    """lista de secuencias unicas, sin las que son prefijo de otra; devuelve (maestras, mapa secuencia -> indice de maestra)"""
    uni = sorted(set(secuencias), key=lambda s: (-len(s), s))
    maest = []
    for s in uni:
        if not any(prefijo(s, m) for m in maest): maest.append(s)
    mapa = {}
    for s in uni:
        for i, m in enumerate(maest):
            if prefijo(s, m): mapa[s] = i; break
    return maest, mapa

# ---------------------------------------------------------------- analisis de una melodia
class Nota:
    pass

def analizar(cancion):
    P = longitud_pasada(cancion)
    N, F, eng = traza(cancion, P, None)
    tempo = N[0][4 + 1]
    notas = []
    for c in range(3):
        ns = [n for n in N if n[1] == c]
        for k, n in enumerate(ns):
            a = Nota(); a.canal = c; a.ini = n[0]
            fin = ns[k + 1][0] if k + 1 < len(ns) else P
            a.n = fin - a.ini
            assert a.ini % tempo == 0 and a.n % tempo == 0 and a.n > 0, (cancion, c, a.ini, fin)
            a.inst = n[2]; a.base = n[3] & 0x7F; a.maxvol = n[6]; a.gliss = n[7]
            fr = []
            for f in range(a.ini, fin):
                q = F[f]; per, vol, nz, nt, pp = q[5 * c:5 * c + 5]; r7 = q[15]
                fr.append((per, vol, nz, nt & 0x7F, not (r7 >> c) & 1, not (r7 >> (3 + c)) & 1))
            a.fr = fr
            notas.append(a)
    return notas, tempo, P, eng

def clip(x, lo=0, hi=95): return max(lo, min(hi, x))

def construir(cancion):
    notas, tempo, P, eng = analizar(cancion)
    # referencia por instrumento: volumen, ruido y mezclador sin recorte de maxvol ni deslizamiento
    ref = {}
    for a in notas:
        if a.maxvol == 15 and not a.gliss:
            r = [(f[1], f[2] if f[5] else 0, f[4], f[5]) for f in a.fr]
            if a.inst not in ref or len(r) > len(ref[a.inst]): ref[a.inst] = r
    # clasifica cada instrumento: exacto (el volumen se estabiliza pronto) o largo (volumen por filas)
    modo = {}
    for i, r in ref.items():
        vs = [x[0] for x in r]
        k, p = compactar([x for x in r], 1)           # tramo final constante
        k = k if p else len(r)
        modo[i] = 'exacto' if k <= MAXRUN_A else 'largo'
    for a in notas:
        if a.inst not in modo: modo[a.inst] = 'exacto'
        a.mudo = all(f[1] == 0 for f in a.fr) or not any((f[4] or f[5]) for f in a.fr)
        a.O = tuple(clip(f[3]) - clip(a.base) for f in a.fr)
        a.T = tuple(f[0] - eng[clip(f[3])] for f in a.fr)
        a.modo = modo[a.inst]
    return notas, tempo, P, eng, ref, modo

# ---------------------------------------------------------------- muestras y ornamentos
def lineas_cola(seq):
    """recorta seq a CAP lineas con bucle: devuelve (lineas, bucle)"""
    k, p = compactar(seq)
    if p and k + p <= CAP: return list(seq[:k + p]), k
    if len(seq) <= CAP: return list(seq), len(seq) - 1
    return list(seq[:CAP]), CAP - 1

def preparar(cancion):
    notas, tempo, P, eng, ref, modo = construir(cancion)
    # ----- ornamentos (se comparten entre instrumentos)
    sec_o = [a.O for a in notas if not a.mudo and any(a.O)]
    maest_o, mapa_o = fusionar(sec_o)
    cont = collections.Counter(mapa_o[a.O] for a in notas if not a.mudo and any(a.O))
    orden = [i for i, _ in cont.most_common()]
    keep_o = orden[:15]                               # el ornamento 0 es el vacio
    id_o = {m: i + 1 for i, m in enumerate(keep_o)}
    def ornamento(a):
        if a.mudo or not any(a.O): return 0
        m = mapa_o[a.O]
        if m in id_o: return id_o[m]
        # ornamento descartado: el mas parecido (misma longitud de inicio)
        mejor = min(keep_o, key=lambda j: sum(1 for x, y in zip(maest_o[j], a.O) if x != y)) if keep_o else None
        return id_o[mejor] if mejor is not None else 0
    # ----- muestras: (instrumento, variante de tono)
    varian = collections.defaultdict(list)            # inst -> lista de T de las notas
    for a in notas:
        if not a.mudo: varian[a.inst].append(a)
    muestras = []                                     # dicts: inst, T maestra, nusos
    asign = {}                                        # id(nota) -> indice de muestra
    for inst, L in sorted(varian.items()):
        sec = [a.T for a in L]
        maest, mapa = fusionar(sec)
        cnt = collections.Counter(mapa[t] for t in sec)
        for j, m in enumerate(maest):
            muestras.append({'inst': inst, 'T': m, 'uso': cnt[j], 'j': j})
        for a in L: asign[id(a)] = (inst, mapa[a.T])
    # ----- reducir a 31 descartando las variantes mas raras de instrumentos con otras variantes
    def vivos(): return [m for m in muestras if not m.get('muerta')]
    while len(vivos()) > 31:
        porinst = collections.Counter(m['inst'] for m in vivos())
        cand = [m for m in vivos() if porinst[m['inst']] > 1]
        m = min(cand, key=lambda m: m['uso'])
        m['muerta'] = True
    idx = {}
    for m in vivos(): idx[(m['inst'], m['j'])] = None
    sample_list = vivos()
    for i, m in enumerate(sample_list): m['id'] = i + 1; idx[(m['inst'], m['j'])] = m
    def muestra_de(a):
        inst, j = asign[id(a)]
        m = idx.get((inst, j))
        if m is not None: return m
        # variante descartada: la del mismo instrumento con el vibrato mas parecido
        cands = [x for x in sample_list if x['inst'] == inst]
        amp = lambda T: max(map(abs, T)) if T else 0
        mine = amp(a.T)
        return min(cands, key=lambda x: abs(amp(x['T']) - mine))
    # ----- contenido de las lineas de cada muestra
    for m in sample_list:
        inst = m['inst']; r = ref.get(inst)
        T = m['T']
        if r is None:                                 # instrumento solo con notas recortadas: se usan sus datos
            a0 = next(a for a in varian[inst])
            r = [(f[1], f[2] if f[5] else 0, f[4], f[5]) for f in a0.fr]
        n = max(len(T), 1)
        if modo[inst] == 'exacto':
            seqA = [r[i] if i < len(r) else r[-1] for i in range(max(n, len(r)))]
            sig = [(T[i] if i < len(T) else None) for i in range(len(seqA))]
            Tl = list(T) + [None] * (len(seqA) - len(T))
            tail_T, tail_p = compactar([t for t in T]) if len(T) else (0, 0)
            # longitud = max(estabilizacion del volumen, inicio del vibrato periodico) + periodo
            kA, pA = compactar(seqA, 1)
            kA = kA if pA else len(seqA)
            kT, pT = (tail_T, tail_p) if tail_p else (len(T), 0)
            ini = max(kA, kT); per = max(pT, 1)
            largo = min(max(len(T), ini + per), CAP) if pT else min(max(len(T), kA + 1), CAP)
            lines = []
            for i in range(largo):
                a_, nz_, tn_, nn_ = seqA[i] if i < len(seqA) else seqA[-1]
                t_ = T[i] if i < len(T) else (T[kT + (i - kT) % pT] if pT else (T[-1] if T else 0))
                lines.append((t_, a_, nz_, tn_, nn_))
            m['lineas'] = lines
            m['bucle'] = ini if (pT and ini + per <= CAP) else largo - 1
            if pT and ini + per <= CAP: m['lineas'] = lines[:ini + per]
        else:
            lines = []
            Tl, bucle = lineas_cola(list(T))
            for i, t_ in enumerate(Tl):
                a_, nz_, tn_, nn_ = r[i] if i < len(r) else r[-1]
                lines.append((t_, 15 if a_ > 0 else 0, nz_, tn_, nn_))
            m['lineas'] = lines; m['bucle'] = bucle
        m['A_last'] = m['lineas'][-1][1]
    orn_data = [([0], 0)] + [(lineas_cola(list(maest_o[j]))[0], lineas_cola(list(maest_o[j]))[1]) for j in keep_o]
    return notas, tempo, P, modo, sample_list, muestra_de, orn_data, ornamento

# ---------------------------------------------------------------- escritura del PT3
def pt3_muestra(m):
    out = bytearray([m['bucle'], len(m['lineas'])])
    for t, a, nz, tn, nn in m['lineas']:
        b0 = (((nz & 31) << 1) if nn else 0) | 1
        b1 = (a & 15) | (0 if tn else 0x10) | (0 if nn else 0x80)
        out += bytes([b0, b1, t & 255, (t >> 8) & 255])
    return bytes(out)

def pt3_orn(o):
    lin, bucle = o
    return bytes([bucle, len(lin)]) + bytes(x & 255 for x in lin)

def eventos(notas, tempo, P, modo, muestra_de, ornamento):
    """por canal: lista de (fila, bytes_de_comandos, terminador) con terminador 'nota'/'off'"""
    filas = P // tempo
    ev = [dict() for _ in range(3)]                   # fila -> (muestra, ornamento, volumen, terminador|None)
    for a in notas:
        c = a.canal; r0 = a.ini // tempo; nf = a.n // tempo
        if a.mudo:
            ev[c][r0] = ('off',)
            continue
        m = muestra_de(a)
        vol0 = a.maxvol if a.maxvol < 15 else 15
        vols = []
        if a.modo == 'largo':
            for r in range(nf):
                v = [f[1] for f in a.fr[r * tempo:(r + 1) * tempo]]
                vols.append(int(round(sum(v) / float(len(v)))))
            vol0 = vols[0] if vols[0] > 0 else 1
        ev[c][r0] = ('nota', m['id'], ornamento(a), vol0, clip(a.base))
        if a.modo == 'largo':
            cur = vol0
            for r in range(1, nf):
                v = vols[r]
                resto0 = all(x == 0 for x in vols[r:])
                if resto0:
                    ev[c][r0 + r] = ('off',); break
                v = max(v, 1)
                if v != cur: ev[c][r0 + r] = ('vol', v); cur = v
    return ev, filas

def codificar(ev, filas, tempo, rows_pat=64):
    """devuelve (lista de patrones, cada uno 3 bytearrays)"""
    npat = (filas + rows_pat - 1) // rows_pat
    pats = []
    estado = [dict(len=None, vol=15, mue=None, orn=None) for _ in range(3)]
    for p in range(npat):
        r0 = p * rows_pat; r1 = min(filas, r0 + rows_pat)
        ch = []
        for c in range(3):
            e = ev[c]; b = bytearray(); st = estado[c]
            rows = sorted(r for r in e if r0 <= r < r1)
            if not rows or rows[0] != r0: rows = [r0] + rows; e = dict(e); e.setdefault(r0, ('fill',))
            for i, r in enumerate(rows):
                nxt = rows[i + 1] if i + 1 < len(rows) else r1
                ln = nxt - r
                x = e[r]
                if x[0] == 'nota':
                    _, mid, oid, vol, nota = x
                    if st['mue'] != mid: b.append(0xD0 + mid); st['mue'] = mid
                    if st['orn'] != oid: b.append(0x40 + oid); st['orn'] = oid
                    if st['vol'] != vol: b.append(0xC0 + vol); st['vol'] = vol
                    if st['len'] != ln: b += bytes([0xB1, ln]); st['len'] = ln
                    b.append(0x50 + nota)
                elif x[0] == 'off':
                    if st['len'] != ln: b += bytes([0xB1, ln]); st['len'] = ln
                    b.append(0xC0)
                elif x[0] == 'vol':
                    if st['vol'] != x[1]: b.append(0xC0 + x[1]); st['vol'] = x[1]
                    if st['len'] != ln: b += bytes([0xB1, ln]); st['len'] = ln
                    b.append(0xD0)
                else:
                    if st['len'] != ln: b += bytes([0xB1, ln]); st['len'] = ln
                    b.append(0xD0)
            b.append(0x00)
            ch.append(b)
        pats.append(ch)
    return pats

def escribir_pt3(titulo, tempo, pats, sample_list, orn_data):
    npat = len(pats)
    head = bytearray(0xC9)
    cab = b'ProTracker 3.5 compilation of '
    head[0:len(cab)] = cab
    head[0x1E:0x3E] = titulo.encode('ascii').ljust(32)[:32]
    head[0x3E:0x42] = b' by '
    head[0x42:0x62] = b'Hero Quest ZX 128K (port QL)'.ljust(32)[:32]
    head[0x63] = 1                                     # tabla de notas 1
    head[0x64] = tempo
    head[0x65] = npat
    head[0x66] = 0                                     # bucle: posicion 0
    pos = bytes(3 * i for i in range(npat)) + b'\xff'
    cuerpo = bytearray()
    base = 0xC9 + len(pos)
    ptr_pat = base + len(cuerpo)
    tabla = bytearray(6 * npat); cuerpo += tabla
    for i, ch in enumerate(pats):
        for c in range(3):
            d = base + len(cuerpo)
            tabla[6 * i + 2 * c] = d & 255; tabla[6 * i + 2 * c + 1] = d >> 8
            cuerpo += ch[c]
    cuerpo[0:len(tabla)] = tabla
    dir_s = [None] * 32
    for m in sample_list:
        dir_s[m['id']] = base + len(cuerpo); cuerpo += pt3_muestra(m)
    vacia = base + len(cuerpo); cuerpo += bytes([0, 1, 1, 0x90, 0, 0])      # muestra de relleno (silencio) para los huecos de la tabla
    for i in range(32):
        if dir_s[i] is None: dir_s[i] = dir_s[1] if dir_s[1] else vacia
    dir_o = []
    for o in orn_data:
        dir_o.append(base + len(cuerpo)); cuerpo += pt3_orn(o)
    while len(dir_o) < 16: dir_o.append(dir_o[0])
    head[0x67] = ptr_pat & 255; head[0x68] = ptr_pat >> 8
    for i in range(32): head[0x69 + 2 * i] = dir_s[i] & 255; head[0x6A + 2 * i] = dir_s[i] >> 8
    for i in range(16): head[0xA9 + 2 * i] = dir_o[i] & 255; head[0xAA + 2 * i] = dir_o[i] >> 8
    assert base + len(cuerpo) < 65536
    return bytes(head) + pos + bytes(cuerpo)

# ---------------------------------------------------------------- reproductor PT3 (solo para verificar)
VOLT = [[(v * a * 2 + 15) // 30 if v < 15 else a for a in range(16)] for v in range(16)]
def reproducir(data, nfram):
    w = lambda o: data[o] | data[o + 1] << 8
    speed = data[0x64]; tab = PT3PER
    tp = w(0x67); posl = []
    o = 0xC9
    while data[o] != 0xFF: posl.append(data[o] // 3); o += 1
    chs = [dict(addr=0, cnt=0, len=1, note=0, en=False, vol=15, smp=1, orn=0, sp=0, op=0) for _ in range(3)]
    def muestra(n): s = w(0x69 + 2 * n); return s, data[s], data[s + 1]
    def ornam(n): s = w(0xA9 + 2 * n); return s, data[s], data[s + 1]
    pi = 0; fila_en_pat = 0; res = []
    ptrs = None
    def set_pat():
        nonlocal ptrs
        e = tp + 6 * posl[pi]
        for c in range(3): chs[c]['addr'] = w(e + 2 * c); chs[c]['cnt'] = 0
    set_pat(); frame = 0; sub = 0
    done_pat = False
    while frame < nfram:
        if sub == 0:
            for c in range(3):
                ch = chs[c]
                ch['cnt'] -= 1
                if ch['cnt'] > 0: continue
                while True:
                    b = data[ch['addr']]; ch['addr'] += 1
                    hi = b & 0xF0; lo = b & 15
                    if b == 0: done_pat = True; ch['cnt'] = 1; break
                    elif hi == 0x10: raise Exception('envolvente no usada')
                    elif hi in (0x20, 0x30): pass
                    elif hi == 0x40: ch['orn'] = lo
                    elif 0x50 <= b <= 0xAF:
                        ch['note'] = b - 0x50; ch['en'] = True; ch['sp'] = 0; ch['op'] = 0; ch['cnt'] = ch['len']; break
                    elif hi == 0xB0:
                        if lo == 1: ch['len'] = data[ch['addr']]; ch['addr'] += 1
                        else: raise Exception('B%x' % lo)
                    elif hi == 0xC0:
                        if lo == 0: ch['en'] = False; ch['sp'] = 0; ch['op'] = 0; ch['cnt'] = ch['len']; break
                        ch['vol'] = lo
                    elif b == 0xD0: ch['cnt'] = ch['len']; break
                    elif 0xD1 <= b <= 0xEF: ch['smp'] = b - 0xD0
                    else: raise Exception('byte %02x' % b)
            if done_pat:
                # fin de patron: A leyo 0; los tres canales empiezan el siguiente
                done_pat = False
                pi += 1
                if pi >= len(posl): pi = 0
                set_pat()
                # el reproductor real lee en esta misma fila el principio del siguiente patron
                for c in range(3):
                    ch = chs[c]
                    ch['cnt'] = 1 if False else 0
                for c in range(3):
                    ch = chs[c]
                    ch['cnt'] = 0
                    while True:
                        b = data[ch['addr']]; ch['addr'] += 1
                        hi = b & 0xF0; lo = b & 15
                        if hi == 0x40: ch['orn'] = lo
                        elif 0x50 <= b <= 0xAF: ch['note'] = b - 0x50; ch['en'] = True; ch['sp'] = 0; ch['op'] = 0; ch['cnt'] = ch['len']; break
                        elif b == 0xB1: ch['len'] = data[ch['addr']]; ch['addr'] += 1
                        elif hi == 0xC0:
                            if lo == 0: ch['en'] = False; ch['sp'] = 0; ch['op'] = 0; ch['cnt'] = ch['len']; break
                            ch['vol'] = lo
                        elif b == 0xD0: ch['cnt'] = ch['len']; break
                        elif 0xD1 <= b <= 0xEF: ch['smp'] = b - 0xD0
                        else: raise Exception('byte %02x en patron nuevo' % b)
        mix = 0; regs = []
        noise_add = 0
        for c in range(3):
            ch = chs[c]
            if not ch['en']:
                regs.append((0, 0)); mix |= 9 << c; continue
            s, loop, ln = muestra(ch['smp'])
            l = s + 2 + 4 * ch['sp']
            b0, b1 = data[l], data[l + 1]; tone = data[l + 2] | data[l + 3] << 8
            if tone & 0x8000: tone -= 0x10000
            os_, oloop, oln = ornam(ch['orn'])
            on = data[os_ + 2 + ch['op']]
            if on > 127: on -= 256
            n = max(0, min(95, ch['note'] + on))
            per = (tone + tab[n]) & 0xFFF
            amp = VOLT[ch['vol']][b1 & 15]
            if b1 & 0x10: mix |= 1 << c
            if b1 & 0x80: mix |= 8 << c
            else: noise_add = (b0 >> 1) & 31
            regs.append((per, amp))
            ch['sp'] += 1
            if ch['sp'] >= ln: ch['sp'] = loop
            ch['op'] += 1
            if ch['op'] >= oln: ch['op'] = oloop
        res.append((regs, mix, noise_add))
        frame += 1; sub += 1
        if sub >= speed: sub = 0
    return res

def verificar(cancion, pt3, N_F=None):
    notas, tempo, P, eng = analizar(cancion)
    N, F, _ = traza(cancion, P, None)
    rr = reproducir(pt3, P)
    tot = 0; vol_ok = 0; vol_dif = 0; cents = []; mix_ok = 0
    for f in range(P):
        q = F[f]; regs, mix, nz = rr[f]
        for c in range(3):
            per, vol, nzc, nt, pp = q[5 * c:5 * c + 5]
            tone_on = not (q[15] >> c) & 1
            tot += 1
            vol_dif += abs(vol - regs[c][1]); vol_ok += (vol == regs[c][1])
            if tone_on and vol > 0 and regs[c][0] > 0:
                cents.append(abs(1200 * math.log2((per & 0xFFF) / regs[c][0]))) if (per & 0xFFF) else None
        mix_ok += ((q[15] & 0x3F) == (mix & 0x3F))
    cents.sort()
    return dict(frames=P, vol_exacto=vol_ok / float(tot), vol_dif_media=vol_dif / float(tot),
                mix_igual=mix_ok / float(P), cents_mediana=cents[len(cents) // 2] if cents else 0,
                cents_p95=cents[int(len(cents) * .95)] if cents else 0, cents_max=cents[-1] if cents else 0)

def main():
    dest = ROOT + '/asset/musica/pt3'
    if '-o' in sys.argv: dest = sys.argv[sys.argv.index('-o') + 1]
    os.makedirs(dest, exist_ok=True)
    for cancion in (1, 2, 3):
        notas, tempo, P, modo, sl, muestra_de, orn_data, ornamento = preparar(cancion)
        ev, filas = eventos(notas, tempo, P, modo, muestra_de, ornamento)
        pats = codificar(ev, filas, tempo)
        data = escribir_pt3('Hero Quest melodia %d' % cancion, tempo, pats, sl, orn_data)
        nom = '%s/melodia_%d.pt3' % (dest, cancion)
        open(nom, 'wb').write(data)
        print('%s: %d bytes, velocidad %d, %d filas, %d patrones, %d muestras, %d ornamentos' %
              (nom, len(data), tempo, filas, len(pats), len(sl), len(orn_data) - 1))
        if '--verificar' in sys.argv: print('   ', verificar(cancion, data))

if __name__ == '__main__':
    main()

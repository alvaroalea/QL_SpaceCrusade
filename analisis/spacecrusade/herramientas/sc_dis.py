#!/usr/bin/env python3
"""Genera el desensamblado comentado (.ctl en dos pasadas -> .skool -> .asm) y verifica que se reensambla a bytes identicos.
Pasada 1 (automatica): bloques de codigo = zonas con cobertura (trazas/cobertura.txt; huecos < GAP se tratan como codigo no ejecutado
contiguo), huecos largos = datos 'b'.  Pasada 2 (manual): notas/notas_<region>.txt (lineas 'dir tipo [titulo]' y '@ dir label=NOMBRE')
que se superponen sin perderse al regenerar.
Uso: python3 sc_dis.py <dir_carga> <cobertura.txt> <dir_salida_02_codigo> <dir_notas>
Regiones: fija (org 0x4000, 32 KB de bank5+bank2), b0, b1, b3, b4 (org 0xC000 cada una)."""
import sys, os, subprocess, re
carga, covf, outd, notasd = sys.argv[1:5]
work = sys.argv[5] if len(sys.argv) > 5 else os.path.join(carga, 'dis_work')   # los .bin (copia del original) NO se guardan en el entregable
os.makedirs(work, exist_ok=True)
GAP = 160
cov = {}
for l in open(covf):
    b, a = l.split(); cov.setdefault(int(b), set()).add(int(a, 16))

def regiones():
    r = {}
    fijo = open(os.path.join(carga, 'bank5.bin'), 'rb').read() + open(os.path.join(carga, 'bank2.bin'), 'rb').read()
    r['fija'] = (fijo, 0x4000, cov.get(-1, set()), 0x6600, 0x9DBF)           # zona de codigo cargada
    for b in (0, 1, 3, 4):
        d = open(os.path.join(carga, 'bank%d.bin' % b), 'rb').read()
        ult = max(i for i, x in enumerate(d) if x) + 0xC000 + 1
        r['b%d' % b] = (d, 0xC000, cov.get(b, set()), 0xC000, ult)
    mus = os.path.join(outd, '..', 'assets', 'musica')
    if not os.path.isdir(mus): mus = os.path.join(notasd, '..', 'assets', 'musica')
    for nom, f in (('b6g', 'bank6_E000_ingame_jugador_y_sfx.bin'), ('b6t', 'bank6_E7EB_titulo_jugador_y_tema.bin')):
        pth = os.path.join(mus, f)
        if os.path.exists(pth):
            d = open(pth, 'rb').read()
            r[nom] = (d, 0xC000, set(), 0xC000, 0xC000)   # sin cobertura asociada (dos jugadores distintos comparten el banco 6): solo notas manuales
    return r

def fin_instruccion(binf, org, ini, ult):
    """direccion siguiente a la instruccion que empieza en 'ult' (desensamblando linealmente desde 'ini')"""
    r = subprocess.run(['sna2skool.py', '-H', '-c', '0', '-s', '0x%X' % ini, '-e', '0x%X' % (ult + 8), '-o', '0x%X' % org, binf], capture_output=True, text=True)
    dirs = [int(m.group(1), 16) for m in re.finditer(r'^[*c ]?\$([0-9A-F]{4}) ', r.stdout, re.M)]
    sig = [a for a in dirs if a > ult]
    return sig[0] if sig else ult + 1

def ctl_auto(nombre, data, org, cs, lo, hi, binf=None):
    """bloques por cobertura: clusters con separacion < GAP (o 4 si fuera del rango de codigo)"""
    cs = sorted(a for a in cs if lo <= a < hi)
    lines = []
    if not cs: return [('b', org, 'sin cobertura')]
    clusters = []; ini = cs[0]; prev = cs[0]
    for a in cs[1:]:
        if a - prev > GAP: clusters.append((ini, prev + 1)); ini = a
        prev = a
    clusters.append((ini, prev + 1))
    clusters = [(a, fin_instruccion(binf, org, a, z - 1)) for a, z in clusters]
    pos = org; end = org + len(data)
    out = []
    for i, (a, z) in enumerate(clusters):
        if a > pos: out.append(('b', pos, 'datos o codigo no cubierto'))
        out.append(('c', a, 'codigo cubierto (auto)')); pos = z
    if pos < end: out.append(('b', pos, 'datos o codigo no cubierto'))
    return out

def leer_notas(nombre):
    p = os.path.join(notasd, 'notas_%s.txt' % nombre)
    ents = []
    if os.path.exists(p):
        for l in open(p, encoding='utf-8'):
            l = l.rstrip('\n')
            if not l.strip() or l.startswith('#'): continue
            ents.append(l)
    return ents

os.makedirs(outd, exist_ok=True)
res = []
for nombre, (data, org, cs, lo, hi) in regiones().items():
    binf = os.path.join(work, 'spacecrusade_%s.bin' % nombre); open(binf, 'wb').write(data)
    auto = ctl_auto(nombre, data, org, cs, lo, hi, binf)
    # la pasada manual manda: sus direcciones sustituyen a bloques automaticos que empiezan en la misma
    notas = leer_notas(nombre)
    man = {}; labels = []
    for l in notas:
        if l.startswith('@'): labels.append(l); continue
        t = l.split(None, 2); man[int(t[0], 16)] = (t[1], t[2] if len(t) > 2 else '')
    bloques = {a: (t, d) for t, a, d in auto}
    for a, (t, d) in man.items(): bloques[a] = (t, d)
    ctl = os.path.join(outd, 'spacecrusade_%s.ctl' % nombre)
    with open(ctl, 'w', encoding='utf-8') as f:
        f.write('; Space Crusade (ZX 128K) region %s. Generado por sc_dis.py (auto: cobertura; manual: notas/notas_%s.txt)\n' % (nombre, nombre))
        f.write('; Primera linea = org %04X, tamano %d\n' % (org, len(data)))
        for a in sorted(bloques):
            t, d = bloques[a]; f.write('%s $%04X %s\n' % (t, a, d))
        
        f.write('@ $%04X start\n@ $%04X org\n' % (org, org))
        for l in labels:
            t = l.split(None, 2); f.write('@ $%s %s\n' % (t[1], t[2]))
    skool = os.path.join(outd, 'spacecrusade_%s.skool' % nombre)
    with open(skool, 'w') as sf:
        r = subprocess.run(['sna2skool.py', '-H', '-c', ctl, '-o', '0x%X' % org, binf], stdout=sf, stderr=subprocess.PIPE, text=True)
    asm = os.path.join(outd, 'spacecrusade_%s.asm' % nombre)
    with open(asm, 'w') as af:
        subprocess.run(['skool2asm.py', '-H', skool], stdout=af, stderr=subprocess.DEVNULL)
    # reensamblado a bytes (skool2bin escribe desde la direccion 0 salvo -S; se compara la ventana org..org+len)
    r2 = subprocess.run(['skool2bin.py', '-w', '-S', '0x%X' % org, '-E', '0x%X' % min(0x10000, org + len(data)), skool, '/dev/stdout'], capture_output=True)
    nuevo = r2.stdout
    cand = [nuevo[org:org + len(data)], nuevo[:len(data)]]
    ok = any(c == data for c in cand)
    if not ok:
        c = max(cand, key=lambda c: sum(1 for x, y in zip(c, data) if x == y))
        dif = [i for i in range(min(len(c), len(data))) if c[i] != data[i]]
        sys.stderr.write('  %s: %d bytes difieren (primero en %04X)\n' % (nombre, len(dif), org + (dif[0] if dif else 0)))
    res.append((nombre, len(data), len(nuevo), ok, len(bloques)))
for r in res: print('region %-5s bytes %6d reensamblados %6d %s  bloques %d' % (r[0], r[1], r[2], 'IDENTICO' if r[3] else 'DIFIERE', r[4]))
open(os.path.join(outd, 'verificacion_reensamblado.txt'), 'w').write('\n'.join('region %s bytes %d reensamblado %d %s bloques %d' % (r[0], r[1], r[2], 'IDENTICO' if r[3] else 'DIFIERE', r[4]) for r in res) + '\n')

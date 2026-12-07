#!/usr/bin/env python3
"""perf_report.py EXE MAP SDIR PROF [PROD]  (T008) - perfil por funcion de una ejecucion en sQLux con SQLUX_PROF.
EXE = ejecutable QL, MAP = su .MAP (qcc -ms), SDIR/orden.txt = .s de los modulos en orden de enlace (qcc -S), PROF = salida de sQLux.
Las direcciones del fichero de perfil son absolutas: se resta (direccion de juego_main en la linea DUMP - la del MAP).
Se suman SOLO los DUMP cuya clase esta en la lista PROD (por defecto 1,2,3,4,5) y se atribuye a cada funcion de la logica."""
import sys, re, collections
exe, mapf, sdir, prof = sys.argv[1:5]
classes = set(int(x) for x in (sys.argv[5] if len(sys.argv) > 5 else "1,2,3,4,5").split(','))
ENTRY = sys.argv[6] if len(sys.argv) > 6 else 'juego_main'      # funcion cuya direccion escribe el programa en la ROM (8..11)
MODO = sys.argv[7] if len(sys.argv) > 7 else 'logica'            # logica: marcas 2k/2k+1 ; app: marcas 100 / 101+k
d = open(exe, 'rb').read()
mods = []; syms = {}
for l in open(mapf).read().split('\n'):
    m = re.match(r'^(\S.{0,11}):\s+TEXT=([0-9A-F]+)\s+DATA=([0-9A-F]+)\s+UDATA', l)
    if m: mods.append((m.group(1).strip(), int(m.group(2), 16)))
    m = re.match(r'^(\S+)\s+([0-9A-F]{8})\*?\s+TEXT\s+(\S+)', l)
    if m: syms[m.group(1)] = int(m.group(2), 16)
orden = [x.strip() for x in open(sdir + '/orden.txt') if x.strip()]
starts = []; a = 0
for n, sz in mods: starts.append(a); a += sz
funcs = []   # (addr, name)
warn = 0
for i, sname in enumerate(orden):
    base = starts[1 + i]; size = mods[1 + i][1]
    labs = []; intext = False
    if sname == '-':
        continue
    for l in open(sdir + '/' + sname).read().split('\n'):
        if l.startswith('\t.sect\t.text'): intext = True
        elif re.match(r'^\t\.sect\t\.(data|bss|rom)', l): intext = False
        m = re.match(r'^(_[A-Za-z0-9_]+):', l)
        if m and intext: labs.append(m.group(1))
    links = [o for o in range(base, base + size, 2) if d[o:o + 2] == b'\x4e\x56']
    if len(links) != len(labs):
        warn += 1; print("AVISO: %s: %d funciones en .s, %d 'link' en binario" % (sname, len(labs), len(links)), file=sys.stderr)
    for nm, ad in zip(labs, links):
        u = nm.upper()
        if u in syms and syms[u] != ad: print("AVISO: %s: MAP %x != %x" % (nm, syms[u], ad), file=sys.stderr)
        funcs.append((ad, nm[1:] if not nm.startswith('_sc_') else nm[1:]))
    funcs.append((base + size, '<fin ' + sname + '>'))
funcs.sort()
import bisect
fa = [f[0] for f in funcs]
# bloques de biblioteca: lo que no esta en los modulos del programa
progend = starts[1 + len(orden)]
def fname(addr):
    if addr < 0: return '?'
    if addr >= progend: return 'LIB'
    k = bisect.bisect_right(fa, addr) - 1
    return funcs[k][1] if k >= 0 else 'crt'
# --- perfil
tot = collections.Counter(); delta = None
cur = None; marks = []; sumcycles = collections.defaultdict(int); calls = collections.Counter()
mark_t = {}
for l in open(prof):
    p = l.split()
    if not p: continue
    if p[0] == 'MARK': marks.append((int(p[1]), int(p[2])))
    elif p[0] == 'DUMP':
        cur = (int(p[1]), int(p[2]), int(p[3])); base_rt = cur[1]
        if delta is None and 'juego_main' in syms: delta = base_rt - syms['JUEGO_MAIN'] if False else None
        calls[cur[0]] += 1
    elif p[0] == 'END': cur = None
    elif cur and cur[0] in classes:
        tot[(cur[0], int(p[0]))] += int(p[1])
# base: direccion de juego_main en runtime (xc_prof_base) frente a su posicion en el MAP
# juego_main es 'main' renombrado: main de test_juego.c esta en el modulo test_juego; se localiza por la etiqueta _juego_main
mainaddr = None
for ad, nm in funcs:
    if nm == ENTRY: mainaddr = ad
cur_base = None
for l in open(prof):
    if l.startswith('DUMP'): cur_base = int(l.split()[2]); break
off = cur_base - mainaddr
byfun = collections.Counter(); byclass = collections.Counter()
for (c, ad), cy in tot.items():
    byfun[(c, fname(ad - off))] += cy; byclass[c] += cy
# marcas -> ciclos por clase
mc = collections.Counter(); mn = collections.Counter(); mmax = collections.defaultdict(int)
for i in range(0, len(marks) - 1):
    a_, b_ = marks[i], marks[i + 1]
    if MODO == 'app':
        if a_[0] == 100 and b_[0] > 100:
            k = b_[0] - 100; dc = b_[1] - a_[1]; mc[k] += dc; mn[k] += 1; mmax[k] = max(mmax[k], dc)
    elif a_[0] % 2 == 0 and b_[0] == a_[0] + 1 and a_[0] >= 2:
        k = a_[0] // 2; dc = b_[1] - a_[1]; mc[k] += dc; mn[k] += 1; mmax[k] = max(mmax[k], dc)
names = {1: 'sc_fin_turno', 2: 'sc_mover', 3: 'sc_disparar', 4: 'sc_melee', 5: 'sc_abrir_puerta'}
if MODO == 'app':
    names = {1: 'view_draw', 2: 'mm_draw', 3: 'panel_draw', 4: 'por_draw', 5: 'accion_logica', 6: 'sel_refresh', 7: 'sc_fin_turno', 8: 'ui_end'}
print("Clase            n   ciclos medios   max   (7.5 MHz: ms = ciclos/7500)")
for k in sorted(mc):
    print("%-16s %5d %12d %10d  media %.1f ms  max %.1f ms" % (names.get(k, k), mn[k], mc[k] // max(mn[k], 1), mmax[k], mc[k] / max(mn[k], 1) / 7500.0, mmax[k] / 7500.0))
for c in sorted(byclass):
    print("\n== %s: %d ciclos en perfil (%d llamadas)" % (names.get(c, c), byclass[c], calls[c]))
    for (cc, fn), cy in sorted(byfun.items(), key=lambda x: -x[1]):
        if cc == c and cy * 1000 >= byclass[c]: print("   %-22s %5.1f %%  %d" % (fn, 100.0 * cy / byclass[c], cy))

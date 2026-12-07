#!/usr/bin/env python3
"""snd_qslog_check.py sqlux.log musica_bin sonido_bin - comprueba que las escrituras "QS reg val" que registro sQLux contienen, en orden,
las del tema (musica_bin decodificado) y despues las del efecto de menu (sfx 2) tras pararla."""
import sys, struct
def flujo(b, i):
    n = struct.unpack(">H", b[4:6])[0]; o = struct.unpack(">I", b[8+4*i:12+4*i])[0]; return b[o:]
def writes(s, maxw=None):
    p = 0; out = []; sil = [(r, 0x3F if r == 7 else 0) for r in range(14)]
    while True:
        m1 = s[p]; p += 1
        if m1 == 0:
            k = s[p]; p += 1
            if k == 0: return out, sil
            continue
        m2 = 0
        if m1 & 0x80: m2 = s[p]; p += 1
        for r in range(7):
            if m1 >> r & 1: out.append((r, s[p])); p += 1
        for r in range(7):
            if m2 >> r & 1: out.append((r + 7, s[p])); p += 1
        if maxw and len(out) >= maxw: return out, sil
log = [tuple(map(int, l.split()[1:3])) for l in open(sys.argv[1]) if l.startswith("QS ")]
mus = open(sys.argv[2], "rb").read(); sfx = open(sys.argv[3], "rb").read()
w, sil = writes(flujo(mus, 0))
exp = sil + w                                    # silencio de arranque + tema (la silencia el hal antes de empezar)
# busca el inicio: la primera secuencia de 14 escrituras de silencio seguida del primer bloque del tema
i = next(i for i in range(len(log)) if log[i:i+len(sil)+8] == (sil + w[:8]))
n = 0
while n < len(w) and i + len(sil) + n < len(log) and log[i + len(sil) + n] == w[n]: n += 1
print("tema: %d/%d escrituras coinciden desde el indice %d del log (%d escrituras QS en total)" % (n, len(w), i, len(log)))
ok = n > 1000
w2, _ = writes(flujo(sfx, 2))
# tras el tema, parada = silencio y efecto de menu
tail = log[i + len(sil) + n:]
found = any(tail[j:j+len(sil)+len(w2)] == sil + w2 for j in range(len(tail)))
print("efecto de menu (sfx 2) tras parar la musica: %s" % ("SI" if found else "NO"))
sys.exit(0 if ok and found else 1)

#!/usr/bin/env python3
"""gen_snd.py - convierte los volcados .psg del Spectrum (analisis/spacecrusade/assets/musica) al formato SCS1 del QL.

  python3 -I tools/gen_snd.py [SALIDA_DIR] [--musica-max CUADROS]

Genera SALIDA_DIR/sonido_bin (25 efectos) y SALIDA_DIR/musica_bin (tema del titulo) (por defecto build/final).
Los periodos (tono R0-R5, ruido R6, envolvente R11-R12) se reescalan del reloj del AY del Spectrum (1,7734 MHz)
al de la QSound (750 kHz). El resto de registros no se toca.

Formato SCS1 (big-endian): "SCS1", u16 n, u16 flags (bit0 = bucle), (n+1) x u32 desplazamientos (el ultimo = fin), flujos.
Flujo = cuadros consecutivos (50 Hz). Estado inicial = silencio (R0-R13 = 0, R7 = $3F).
  cuadro con cambios: m1 (bits 0-6 = R0-R6 cambiados; bit 7 = sigue m2), [m2 (bits 0-6 = R7-R13)], un byte por registro cambiado
  (en orden de registro). R13 siempre cuenta como cambiado si se escribio (reinicia la envolvente).
  m1 = 0 (no puede ir con m2): le sigue k; k > 0 = k cuadros sin cambios; k = 0 = fin del flujo.
"""
import os, sys, struct, json

ZX_CLK, QL_CLK = 1773400, 750000
MUS = "analisis/spacecrusade/assets/musica"

def parse_psg(path):
    d = open(path, "rb").read()
    assert d[:4] == b"PSG\x1a", path
    i, frames, cur = 16, [], []
    while i < len(d):
        b = d[i]
        if b == 0xFF: frames.append(cur); cur = []; i += 1
        elif b == 0xFE: frames.extend([[] for _ in range(d[i + 1] * 4)]); i += 2
        else: cur.append((b, d[i + 1])); i += 2
    assert not cur, path
    return frames

def scale(p, lo=0, hi=0xFFFF):
    return max(lo, min(hi, (p * QL_CLK + ZX_CLK // 2) // ZX_CLK))

def states(frames):
    """Estado de registros QL por cuadro: lista de (regs[14], escritos_R13)."""
    zx = [0] * 14; zx[7] = 0x3F
    out = []
    for fr in frames:
        w13 = False
        for r, v in fr:
            if r < 14:
                zx[r] = v & (0x0F if r in (1, 3, 5, 13) else 0xFF)
                if r == 13: w13 = True
        q = list(zx)
        for k in (0, 2, 4):
            p = scale(zx[k] | (zx[k + 1] << 8), 0, 0xFFF); q[k] = p & 255; q[k + 1] = p >> 8
        q[6] = scale(zx[6] & 31, 1, 31)  if zx[6] & 31 else 0
        p = scale(zx[11] | (zx[12] << 8), 1, 0xFFFF) if (zx[11] | zx[12]) else 0
        q[11] = p & 255; q[12] = p >> 8
        out.append((q, w13))
    return out

def encode(frames):
    st = states(frames)
    prev = [0] * 14; prev[7] = 0x3F
    b = bytearray(); empty = 0
    def flush():
        nonlocal empty
        while empty:
            k = min(empty, 255); b.extend([0, k]); empty -= k
    for q, w13 in st:
        ch = [r for r in range(14) if q[r] != prev[r] or (r == 13 and w13)]
        if not ch: empty += 1; continue
        flush()
        m1 = sum(1 << r for r in ch if r < 7); m2 = sum(1 << (r - 7) for r in ch if r >= 7)
        if m2: b.extend([m1 | 0x80, m2])
        else: b.append(m1)
        b.extend(q[r] for r in ch)
        prev = q
    flush(); b.extend([0, 0])
    return bytes(b)

def pack(streams, loop):
    n = len(streams); off = 8 + 4 * (n + 1); offs = []
    for s in streams: offs.append(off); off += len(s)
    offs.append(off)
    return b"SCS1" + struct.pack(">HH", n, 1 if loop else 0) + b"".join(struct.pack(">I", o) for o in offs) + b"".join(streams)

def main():
    a = [x for x in sys.argv[1:]]
    mx = None
    if "--musica-max" in a:
        i = a.index("--musica-max"); mx = int(a[i + 1]); del a[i:i + 2]
    out = a[0] if a else "build/final"
    os.makedirs(out, exist_ok=True)
    sfx = [encode(parse_psg("%s/sfx_%02d.psg" % (MUS, i))) for i in range(25)]
    open(out + "/sonido_bin", "wb").write(pack(sfx, False))
    fr = parse_psg(MUS + "/titulo.psg")
    if mx: fr = fr[:mx]
    mus = encode(fr)
    open(out + "/musica_bin", "wb").write(pack([mus], True))
    print("sonido_bin %d bytes (25 efectos), musica_bin %d bytes (%d cuadros)" % (8 + 4 * 26 + sum(map(len, sfx)), len(mus) + 16, len(fr)))

if __name__ == "__main__":
    main()

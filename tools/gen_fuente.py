#!/usr/bin/env python3
"""gen_fuente.py - convierte assets/build/fuente.bin (QLBD, clave 0 = QLA1 128x176) al formato interno de la HAL, para que el QL lo cargue
directamente sin pasar por un buffer de 14 KB ni convertir al arrancar (hal_font_load hace lo mismo en el PC).

  python3 -I tools/gen_fuente.py [ENTRADA.bin] [SALIDA]       (por defecto assets/build/fuente.bin -> build/final/fuente_bin)

Formato QFN1: "QFN1" + 256 glifos x 11 bytes (1 bit/pixel, bit 7 = izquierda) = 2820 bytes. Glifo c, fila r =
mascara[((c>>4)*11 + r) * 16 + (c&15)] de la imagen, igual que hal_font_load (src/hal/hal_draw.c)."""
import os, struct, sys

H = 11

def mascara(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'QLBD', 'no es un QLBD'
    n = struct.unpack('>H', d[4:6])[0]
    for i in range(n):
        k, _, o, l = struct.unpack('>HHII', d[8 + 12 * i: 20 + 12 * i])
        if k == 0:
            q = d[o:o + l]
            break
    else:
        raise SystemExit('falta la clave 0')
    assert q[:4] == b'QLA1' and struct.unpack('>H', q[4:6])[0] == 32, 'no es QLA1'
    w, h = struct.unpack('>HH', q[8:12])
    flags = struct.unpack('>H', q[6:8])[0]
    ps, ms = struct.unpack('>II', q[18:26])
    assert (w, h) == (128, 176) and flags & 1 and ms, 'se esperaba 128x176 con mascara'
    return q[32 + ps: 32 + ps + ms], (w + 7) >> 3

def main():
    ent = sys.argv[1] if len(sys.argv) > 1 else 'assets/build/fuente.bin'
    sal = sys.argv[2] if len(sys.argv) > 2 else 'build/final/fuente_bin'
    m, ms = mascara(ent)
    out = bytearray(b'QFN1')
    for c in range(256):
        for r in range(H):
            out.append(m[((c >> 4) * H + r) * ms + (c & 15)])
    assert len(out) == 4 + 256 * H
    open(sal, 'wb').write(out)
    print('%s: %d bytes' % (sal, len(out)))

main()

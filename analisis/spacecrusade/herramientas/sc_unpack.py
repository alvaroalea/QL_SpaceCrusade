"""Descompresor LZ de Space Crusade (rutina original 0x7FD4, memoria fija). Reimplementacion en Python.
unpack(buf, off) -> (bytes, consumidos).  Fin de flujo = byte 0.
Codigos (op = primer byte):
  00            fin
  01..1F        literales: n = op
  20..3F        literales: n = ((op&31)<<8 | sig) + 32
  40..5F        relleno de un byte: n = (op&31)+3, valor = sig
  60..7F        relleno largo: n = ((op&31)<<8 | sig) + 36, valor = sig2   (el original escribe BC+1 bytes con BC=cuenta+35)
  80..9F        copia 2 bytes desde out[-2-(op&31)]
  A0..BF        copia 3 bytes desde out[-3-(op&31)]
  C0..FF        copia n=((op&63)>>2)+4 bytes desde out[-(((op&3)<<8|sig)+n)]
"""
def unpack(buf, off=0, maxout=1 << 20):
    out = bytearray(); i = off
    while True:
        op = buf[i]; i += 1
        if op == 0: break
        if op & 0x80:
            if not op & 0x40:
                n = 3 if op & 0x20 else 2
                d = n + (op & 31)
            else:
                n = ((op & 63) >> 2) + 4
                d = n + ((op & 3) << 8 | buf[i]); i += 1
            s = len(out) - d
            for k in range(n): out.append(out[s + k])
        elif op & 0x40:
            if op & 0x20:
                n = ((op & 31) << 8 | buf[i]) + 36; i += 1
            else:
                n = (op & 31) + 3
            out += bytes([buf[i]]) * n; i += 1
        else:
            if op & 0x20:
                n = ((op & 31) << 8 | buf[i]) + 32; i += 1
            else:
                n = op
            out += buf[i:i + n]; i += n
        if len(out) > maxout: raise ValueError('salida excesiva')
    return bytes(out), i - off

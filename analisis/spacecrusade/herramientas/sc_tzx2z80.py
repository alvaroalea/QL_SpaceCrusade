#!/usr/bin/env python3
"""Space Crusade 128K (Side 1): TZX -> bloques -> snapshot .z80 de 128K listo para ejecutar en el simulador.
El cargador propio (CODE 'SPACE CODE' en 0xAE00, 409 bytes) usa una tabla de 6 destinos (banco, direccion):
   (0,0x6600) (0,0xC000) (1,0xC000) (3,0xC000) (4,0xC000) (6,0xE000)   y antes la pantalla de carga (6914 bytes) a 0x4000.
Cada bloque turbo de datos va precedido de una cabecera de 5 bytes (flag 00, 3 bytes, paridad) y su flag es 0xFF.
Uso: sc_tzx2z80.py 'ref/Space Crusade - Side 1 - 128K (Dro Soft).tzx' directorio_salida"""
import sys, os, struct

def bloques(d):
    i = 10; out = []
    while i < len(d):
        t = d[i]; i += 1
        if t == 0x10:
            l = struct.unpack('<H', d[i+2:i+4])[0]; out.append((t, d[i+4:i+4+l])); i += 4 + l
        elif t == 0x11:
            l = d[i+15] | d[i+16] << 8 | d[i+17] << 16; out.append((t, d[i+18:i+18+l])); i += 18 + l
        elif t == 0x32: i += 2 + struct.unpack('<H', d[i:i+2])[0]
        elif t == 0x30: i += 1 + d[i]
        else: raise SystemExit('bloque TZX no soportado %02x' % t)
    return out

def construir(tzx, outdir):
    os.makedirs(outdir, exist_ok=True)
    bl = [b for t, b in bloques(open(tzx, 'rb').read())]
    for n, b in enumerate(bl): open(os.path.join(outdir, 'blk%02d.bin' % n), 'wb').write(b)
    dat = lambda n: bl[n][1:-1]            # sin flag ni paridad
    scr = dat(5)
    ram = [bytearray(16384) for _ in range(8)]
    mem = bytearray(65536)
    mem[0x4000:0x4000+len(scr)] = scr
    def put(a, d, banco=None):
        if banco is None: mem[a:a+len(d)] = d
        else: ram[banco][a-0xC000:a-0xC000+len(d)] = d
    put(0x6600, dat(7))
    for blk, banco, a in ((9, 0, 0xC000), (11, 1, 0xC000), (13, 3, 0xC000), (15, 4, 0xC000), (17, 6, 0xE000)): put(a, dat(blk), banco)
    ram[5][:] = mem[0x4000:0x8000]; ram[2][:] = mem[0x8000:0xC000]
    for i in range(8): open(os.path.join(outdir, 'bank%d.bin' % i), 'wb').write(bytes(ram[i]))
    h = bytearray(30); h[8:10] = struct.pack('<H', 0x5F00); h[29] = 1      # SP, IM1
    ext = bytearray(57); ext[0:2] = struct.pack('<H', 55); ext[2:4] = struct.pack('<H', 0x6600); ext[4] = 4; ext[5] = 0x10
    body = b''.join(struct.pack('<HB', 0xFFFF, i + 3) + bytes(ram[i]) for i in range(8))
    open(os.path.join(outdir, 's1.z80'), 'wb').write(bytes(h) + bytes(ext) + body)
    return os.path.join(outdir, 's1.z80')

if __name__ == '__main__':
    print(construir(sys.argv[1], sys.argv[2]))

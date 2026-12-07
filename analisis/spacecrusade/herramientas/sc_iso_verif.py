#!/usr/bin/env python3
"""Verifica sc_iso.py contra el original: para misiones dadas, activa el modo iso (boton 29,20), pulsa el minimapa en varios puntos
y compara la vista isometrica (buffer 0xAE00, columnas 4..21 = pantalla) del original con la renderizada en Python.
Uso: sc_iso_verif.py <snapshot_s1.z80> <salida_dir> [misiones separadas por coma] [--marino]   Guarda PNG de captura/Python."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sesion import *
from sc_iso import *
from sc_png import png_write

def buf_to_rgba(buf, fg=(255, 255, 255), bg=(0, 0, 0)):
    o = bytearray()
    for y in range(144):
        for x in range(144):
            v = (buf[y * 32 + 4 + x // 8] >> (7 - x % 8)) & 1
            o += bytes(fg if v else bg) + b'\xff'
    return bytes(o)

def estado(s):
    mem = s.mem
    return dict(centre=(mem[0x9DCC], mem[0x9DCD]), mapa=bytes(mem[0x9EBD + i] for i in range(1600)),
                ent=lambda i: bytes(mem[0xA9A2 + 15 * i + k] for k in range(15)),
                a7b0=mem[0xA7B0] | mem[0xA7B1] << 8, e16=[mem[0x9E16 + i] for i in range(30)])

def comparar(s, nombre, out):
    st = estado(s); m = Mem(s)
    buf = Iso(m).render(st['centre'], st['mapa'], st['ent'], st['a7b0'], st['e16'], None)
    real = bytes(s.mem[0xAE00 + i] for i in range(0x1200))
    d = sum(1 for y in range(144) for x in range(4, 22) if buf[y * 32 + x] != real[y * 32 + x])
    png_write(os.path.join(out, nombre + '_original.png'), 144, 144, buf_to_rgba(real))
    png_write(os.path.join(out, nombre + '_python.png'), 144, 144, buf_to_rgba(buf))
    return d

def main():
    snap, out = sys.argv[1], sys.argv[2]
    mis = [int(x) for x in sys.argv[3].split(',')] if len(sys.argv) > 3 and not sys.argv[3].startswith('--') else [1]
    marino = '--marino' in sys.argv
    os.makedirs(out, exist_ok=True)
    tot = 0; n = 0
    for mi in mis:
        s = iniciar(Sys, snap); ir_a_mision(s, mi)
        if marino:
            click(s, 63, 47, 40); click(s, 15, 172, 30); click(s, 52, 112, 60)
        for _ in range(8):                      # el boton alterna el bit 7 de 9DD0; reintenta hasta activarlo
            if s.mem[0x9DD0] & 0x80: break
            click(s, 236, 164, 40, 12)
        if '--revelar' in sys.argv:        # POKE: pone visibles (bit 7 de IX+0E) todas las entidades para dibujar aliens/objetos
            for i in range(41 + 15):
                s.mem[0xA9A2 + 15 * i + 0x0E] |= 0x80
        if '--unidades' in sys.argv:       # POKE: 32 entidades (clases 1-7,9 x orientaciones 1-4) sobre celdas de suelo (0x03), visibles
            suelo = [(i % 40, i // 40) for i in range(1600) if s.mem[0x9EBD + i] & 0x7F == 0x03]
            suelo.sort(key=lambda p: (abs(p[0] - 20) + abs(p[1] - 20)))
            k = 0
            for cl in (1, 2, 3, 4, 5, 6, 7, 9):
                for ori in (1, 2, 3, 4):
                    x, y = suelo[k * 2]
                    a = 0xA9A2 + 15 * k
                    for j in range(15): s.mem[a + j] = 0
                    s.mem[a] = x; s.mem[a + 1] = y; s.mem[a + 2] = ori; s.mem[a + 4] = 1; s.mem[a + 8] = cl; s.mem[a + 9] = cl
                    s.mem[a + 0x0E] = 0x80
                    s.mem[0x9EBD + y * 40 + x] = 0x40 + k
                    k += 1
            cen = suelo[0]
        pts = [(20, 20), (5, 5), (34, 8), (10, 33), (33, 33), (20, 3), (14, 2)]
        if '--revelar' in sys.argv:       # centros sobre las primeras entidades de la mision
            pts = [(s.mem[0xA9A2 + 15 * i] // 1, s.mem[0xA9A2 + 15 * i + 1]) for i in range(0, 40, 4) if s.mem[0xA9A2 + 15 * i + 8] != 0xFF and s.mem[0xA9A2 + 15 * i] < 40]
        if '--unidades' in sys.argv: pts = [cen, suelo[16], suelo[40], suelo[60]]
        for (mx, my) in pts:
            s.mem[CX] = 168 + mx * 2 + 1; s.mem[CY] = 72 + my * 2 + 1; s.frames(3)
            s.frames(70, ['0'])
            if s.mem[0x9DCF] & 0x80 == 0: print('aviso: modo iso no activo'); 
            d = comparar(s, 'm%02d_%d_%d%s' % (mi, mx, my, '_marino' if marino else ''), out)
            print('mision %d centro (%d,%d)%s: bytes distintos = %d' % (mi, mx, my, ' [marino]' if marino else '', d), flush=True)
            tot += d; n += 1
            s.frames(40); s.frames(5)
    print('TOTAL capturas %d, bytes distintos %d' % (n, tot))
    sys.exit(1 if tot else 0)
if __name__=="__main__": main()

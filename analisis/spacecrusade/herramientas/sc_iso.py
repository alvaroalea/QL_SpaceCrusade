#!/usr/bin/env python3
"""Vista isometrica 3D de Space Crusade (bank1:DFBE) reimplementada en Python a partir del Z80 y verificada contra el original.
Formato de registro grafico (bank1): [w bytes][h filas][flags][mascara w*h][imagen w*h]  (compresion: w|0x80, tras flags len16 y
flujo RLE columna a columna con mascara+imagen apiladas). Composicion: buf = (buf AND mascara) OR imagen. Buffer 0xAE00, 32 B/linea.
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

class Mem:
    """Vista de memoria: 0x4000-0xBFFF fijo; bank (0xC000+) por banco."""
    def __init__(self, sysobj=None, banks=None):
        self.banks = banks if banks is not None else [bytes(b) for b in sysobj.mem.banks]
    def fixed(self, a):
        return self.banks[5][a - 0x4000] if a < 0x8000 else self.banks[2][a - 0x8000]
    def b(self, a, bank=1):
        return self.fixed(a) if a < 0xC000 else self.banks[bank][a - 0xC000]
    def w(self, a, bank=1): return self.b(a, bank) | self.b(a + 1, bank) << 8

class Rec: pass

def decode(m, a):
    """Decodifica el registro grafico en bank1:a (como bank1:E297). Devuelve Rec(w,h,flags,mask,img,end,comp)."""
    c, h, f = m.b(a), m.b(a + 1), m.b(a + 2)
    r = Rec(); r.addr = a; r.h = h; r.flags = f
    if not c & 0x80:
        r.w = c; r.comp = False; n = c * h
        r.mask = bytes(m.b(a + 3 + i) for i in range(n)); r.img = bytes(m.b(a + 3 + n + i) for i in range(n)); r.end = a + 3 + 2 * n
        return r
    w = c & 0x7F; r.w = w; r.comp = True
    ln = m.w(a + 3); en = a + 3 + ln; i = a + 5; d = []
    while i < en:
        x = m.b(i); i += 1
        if x & 0x80: d += [m.b(i)] * (256 - x); i += 1
        else: d += [m.b(i + k) for k in range(x)]; i += x
    col = 2 * h; out = [0] * (w * col)
    for k, v in enumerate(d[:w * col]):
        cc, rr = divmod(k, col); out[rr * w + cc] = v
    r.mask = bytes(out[:w * h]); r.img = bytes(out[w * h:]); r.end = en
    return r

def rev8(v): return int('{:08b}'.format(v)[::-1], 2)
def mirror(r):
    """bank1:E26C: espejo horizontal de mascara e imagen (cada fila: invierte orden de bytes e invierte bits)."""
    o = Rec(); o.__dict__.update(r.__dict__)
    def f(buf):
        out = bytearray()
        for y in range(r.h):
            row = buf[y * r.w:(y + 1) * r.w]
            out += bytes(rev8(v) for v in row[::-1])
        return bytes(out)
    o.mask = f(r.mask); o.img = f(r.img)
    return o

def patch(r, m, p):
    """Sobrescribe la zona de A500 (mascara+imagen contiguas) con la lista [offset,len,datos] en p (bank1:E0F0 ... E125)."""
    if not p: return r
    o = Rec(); o.__dict__.update(r.__dict__)
    buf = bytearray(r.mask + r.img)
    off = m.b(p); n = m.b(p + 1)
    for i in range(n): buf[off + i] = m.b(p + 2 + i)
    o.mask = bytes(buf[:r.w * r.h]); o.img = bytes(buf[r.w * r.h:])
    return o

class Iso:
    def __init__(self, m):
        self.m = m
        self.buf = bytearray(0x1200)  # 0xAE00..0xBFFF
        self.pat = bytes(m.b(0xE309 + i) for i in range(64))
    def init_buf(self):
        # bank1:E2D1: 9 x 16 lineas; cada linea: 4 B de patron replicados hasta 20 B (stride 32); resto no se toca
        for y in range(144):
            p = self.pat[(y % 16) * 4:(y % 16) * 4 + 4]
            for x in range(20): self.buf[y * 32 + 2 + x] = p[x % 4]
        for i in range(32): self.buf[0x1200 - 32 + i] = 0  # BFE0..BFFF (linea 143)
    def draw(self, r, D, E):
        """bank1:E349: dibuja registro r en posicion (D=y, E=x en px, 8 bit)."""
        w, h, A = r.w, r.h, r.flags
        D &= 255; E &= 255
        if A & 0x80: E = (E + 8) & 255
        if A & 0x40: E = (E - 8) & 255
        if A & 0x20: D = (D + 8) & 255
        top = (-((A & 0x1F) - D) - h) & 255      # D - f - h
        mo = 0  # filas ocultas arriba
        rows = h
        if top >= 0xC7:
            hidden = (-top) & 255
            mo = hidden; rows = h - hidden
            if rows <= 0: return
            top = 0
        else:
            if top >= 0x8F: return
            if top + h >= 0x8F: rows = 0x8F - top
        # direccion buffer: ((top<<8)|E)>>3
        addr = ((top << 8) | E) >> 3
        for ry in range(rows):
            lo = addr & 255; hi = addr >> 8
            for bx in range(w):
                a = (hi << 8) | ((lo + bx) & 255)   # INC E de 8 bit (puede dar la vuelta dentro de la pagina)
                i = a
                if i >= 0x1200: continue
                bi = (ry + mo) * w + bx
                self.buf[i] = (self.buf[i] & r.mask[bi]) | r.img[bi]
            addr += 32
    # ----- celdas -----
    def rec_at(self, p):
        return decode(self.m, p)
    def unit_rec(self, ix):
        m = self.m
        ori = m.b(ix + 2, 1) if False else None
    def render(self, centre, mapa, ent, a7b0, e16, gettable):
        """centre=(x,y) de (9DCC); mapa=1600 bytes; ent(idx)->bytes de 15 B de la entidad (0..40); a7b0=ptr celda 0x0F; e16=tabla 9E16 (30 B)"""
        m = self.m; self.init_buf()
        cx, cy = centre
        cx = min(max(cx, 0), 39); cy = min(max(cy, 0), 39)
        E = (cx - 7) & 255; D = (cy - 2) & 255
        Hy, Lx = 8, 0
        self.log = []
        def strip(Ee, Dd, Hy, Lx, n):
            for _ in range(n):
                self.cell(Ee, Dd, Hy, Lx, mapa, ent, a7b0, e16)
                Lx += 0x20; Dd -= 1; Ee += 1
        for _ in range(12):
            strip(E, D, Hy, Lx, 6); Hy += 8
            Lx += 0x10; E += 1
            strip(E, D, Hy, Lx, 5); Hy += 8
            Lx -= 0x10; D += 1
        return self.buf
    def cell(self, E, D, Hy, Lx, mapa, ent, a7b0, e16):
        m = self.m
        E &= 255; D &= 255
        if E >= 40 or D >= 40:
            self.draw(decode(m, 0xDF3B), Hy, Lx); return
        v = mapa[D * 40 + E]
        if v & 0x40:
            a = v & 0x7F
            if a >= 0x78: return        # (IY+1A) especial: no modelado
            e = ent(a & 0x3F)
            if e is None or not (e[0x0E] & 0x80): return
            self.draw(self.unit_sprite(e), Hy, Lx); return
        a = v & 0x7F
        if a == 0x0F:
            self.draw(decode(m, a7b0), Hy, Lx) if a7b0 else None; return
        t = v & 0x70
        if t == 0: return
        if t == 0x30:
            self.draw(self.marine_sprite(v & 0x7F, e16), Hy, Lx); return
        p = m.w(0xE3DA + (((v - 0x10) * 2) & 255))   # ADD A,A de 8 bit: el bit 7 de la celda se pierde
        if p == 0: return
        self.draw(decode(m, p), Hy, Lx)
    def unit_sprite(self, e):
        m = self.m
        C = m.b(0xE23A + e[2])
        ptrs = m.w(0xE244 + 4 * e[8]), m.w(0xE246 + 4 * e[8])
        p = ptrs[0] if C & 1 else ptrs[1]
        r = decode(m, p)
        return mirror(r) if C & 2 else r
    def marine_sprite(self, v, e16):
        m = self.m
        mi = v - 0x30
        sel = e16[2 * mi]
        row = 0xE130 + 9 * (sel - 1)
        flag = m.b(row)
        r = decode(m, m.w(row + 1))
        grp = mi // 5
        if mi % 5 == 0:
            ov = m.w(row + 3 + 2 * grp) if grp < 3 else 0
            if ov: r = patch(r, m, ov)
        if flag & 1: r = mirror(r)
        return r

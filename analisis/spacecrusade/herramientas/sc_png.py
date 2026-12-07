"""Utilidades PNG RGBA y paleta ZX Spectrum (sin dependencias; solo zlib/struct)."""
import zlib, struct

def png_write(path, w, h, rgba):
    """rgba: bytes/bytearray w*h*4"""
    raw = b''.join(b'\x00' + bytes(rgba[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))

def png_read(path):
    d = open(path, 'rb').read(); i = 8; idat = b''
    while i < len(d):
        n = struct.unpack('>I', d[i:i+4])[0]; t = d[i+4:i+8]; b = d[i+8:i+8+n]; i += 12 + n
        if t == b'IHDR': w, h = struct.unpack('>II', b[:8]); ct = b[9]; bd = b[8]
        elif t == b'PLTE': plte = b
        elif t == b'IDAT': idat += b
    raw = zlib.decompress(idat)
    if ct == 3:                                   # paleta (p. ej. las de sna2img): se expande a RGBA
        stride = (w * bd + 7) // 8; out = bytearray(); prev = bytearray(stride); p = 0
        for y in range(h):
            f = raw[p]; line = bytearray(raw[p+1:p+1+stride]); p += 1 + stride
            for x in range(stride):
                a = line[x-1] if x >= 1 else 0; b_ = prev[x]; c = prev[x-1] if x >= 1 else 0
                if f == 1: line[x] = (line[x] + a) & 255
                elif f == 2: line[x] = (line[x] + b_) & 255
                elif f == 3: line[x] = (line[x] + ((a + b_) >> 1)) & 255
                elif f == 4:
                    pa, pb, pc = abs(b_ - c), abs(a - c), abs(a + b_ - 2 * c)
                    pr = a if pa <= pb and pa <= pc else (b_ if pb <= pc else c)
                    line[x] = (line[x] + pr) & 255
            prev = line
            for x in range(w):
                bit = x * bd; v = (line[bit // 8] >> (8 - bd - (bit % 8))) & ((1 << bd) - 1)
                out += plte[3*v:3*v+3] + b'\xff'
        return w, h, bytes(out)
    bpp = {6: 4, 2: 3}[ct]; stride = w * bpp
    out = bytearray(); prev = bytearray(stride); p = 0
    for y in range(h):
        f = raw[p]; line = bytearray(raw[p+1:p+1+stride]); p += 1 + stride
        for x in range(stride):
            a = line[x-bpp] if x >= bpp else 0; b_ = prev[x]; c = prev[x-bpp] if x >= bpp else 0
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + b_) & 255
            elif f == 3: line[x] = (line[x] + ((a + b_) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b_ - c), abs(a - c), abs(a + b_ - 2 * c)
                pr = a if pa <= pb and pa <= pc else (b_ if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        out += line; prev = line
    if bpp == 3:
        o2 = bytearray()
        for i in range(0, len(out), 3): o2 += out[i:i+3] + b'\xff'
        out = o2
    return w, h, bytes(out)

def zxcol(idx, bright):
    v = 0xFF if bright else 0xCD
    return ((v if idx & 2 else 0), (v if idx & 4 else 0), (v if idx & 1 else 0))

class Canvas:
    def __init__(self, w, h, bg=(0, 0, 0, 0)):
        self.w, self.h = w, h
        self.px = bytearray(bytes(bg) * (w * h))
    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            i = (y * self.w + x) * 4; self.px[i:i+4] = bytes(c)
    def save(self, path): png_write(path, self.w, self.h, self.px)
    def blit(self, other, ox, oy):
        for y in range(other.h):
            for x in range(other.w):
                i = (y * other.w + x) * 4
                if other.px[i+3]: self.set(ox + x, oy + y, other.px[i:i+4])

def attr_colors(a):
    br = (a >> 6) & 1
    return zxcol(a & 7, br), zxcol((a >> 3) & 7, br)   # ink, paper

def draw_cell(cv, ox, oy, rows8, attr, mask8=None, alpha_paper=False):
    """Dibuja 8x8 con atributo ZX. mask8 (bits a 1 = opaco) opcional; alpha_paper: paper transparente."""
    ink, paper = attr_colors(attr)
    for y in range(8):
        b = rows8[y]; m = mask8[y] if mask8 else 0xFF
        for x in range(8):
            if not (m >> (7 - x)) & 1: continue
            on = (b >> (7 - x)) & 1
            if on: cv.set(ox + x, oy + y, ink + (255,))
            elif not alpha_paper: cv.set(ox + x, oy + y, paper + (255,))

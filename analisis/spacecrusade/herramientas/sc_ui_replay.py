#!/usr/bin/env python3
"""Reconstruye pantallas de la interfaz de Space Crusade a partir de la lista de operaciones (sc_ui_traza) usando SOLO datos del original
(bank3:D75A fuente, bank4: bloques graficos / mapas de tiles / tiles de marco). Sirve de oraculo: compara con la captura byte a byte."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_unpack import unpack

def scr_off(y, cx): return ((y & 0xC0) << 5) | ((y & 7) << 8) | (((y >> 3) & 7) << 5) | cx

class Pantalla:
    def __init__(self, banks, attr0=None):
        self.b = banks; self.pix = bytearray(6144); self.at = bytearray(attr0 or bytes(768))
    def fixed(self, a): return None
    def b4(self, a, n): return self.b[4][a - 0xC000: a - 0xC000 + n]
    def b3(self, a, n): return self.b[3][a - 0xC000: a - 0xC000 + n]
    def cell8(self, row, col, data8):
        if row > 23 or col > 31: return
        for l in range(8): self.pix[scr_off(row * 8 + l, col)] = data8[l]
    def fill_attr(self, a, row, col, h, w):
        for r in range(h):
            for c in range(w):
                if row + r < 24 and col + c < 32: self.at[(row + r) * 32 + col + c] = a
    def lines(self, row, col, w, hpx, data):
        """copia hpx lineas de w bytes empezando en celda (row,col) con el avance de linea del Spectrum (897B)"""
        y = row * 8
        for l in range(hpx):
            for k in range(w):
                if (col + k) < 32 and y + l < 192: self.pix[scr_off(y + l, col + k)] = data[l * w + k]
    def decode_gfx(self, hl, ram=None):
        """bank4:hl -> (w_bytes, h_px, datos) segun 890D: bit7 de B = LZ (7FD4); bit7 de C = RLE columna a columna (91A1)"""
        b4 = self.b[4]; o = hl - 0xC000
        if ram is not None: b4 = ram; o = 0
        c, h = b4[o], b4[o + 1]
        if h & 0x80:
            w = c & 0x7F; h &= 0x7F
            d, _ = unpack(b4, o + 2)
            return w, h, d
        if c & 0x80:
            w = c & 0x7F
            ln = b4[o + 2] | b4[o + 3] << 8; i = o + 4; en = o + 2 + ln; d = []
            while i < en:
                x = b4[i]; i += 1
                if x & 0x80: d += [b4[i]] * (256 - x); i += 1
                else: d += list(b4[i:i + x]); i += x
            out = [0] * (w * h)
            for k, v in enumerate(d[:w * h]):
                cc, rr = divmod(k, h); out[rr * w + cc] = v
            return w, h, bytes(out)
        return c, h, b4[o + 2: o + 2 + c * h]
    def sprite(self, x, y, w, h, flags, mask, img):
        y -= flags & 0x0F
        col = x >> 3
        for r in range(h):
            for k in range(w):
                if 0 <= y + r < 192 and col + k < 32:
                    o = scr_off(y + r, col + k)
                    self.pix[o] = (self.pix[o] & mask[r * w + k]) | img[r * w + k]
    def aplicar(self, op):
        n = op[0]
        if n == 'borra_pixeles': self.pix[:] = bytes(6144)
        elif n == 'attr_todo': self.at[:] = bytes([op[1]]) * 768
        elif n in ('borra_rect', 'trama'):
            _, a, d, e, bb, cc = op
            if a: self.fill_attr(a, d, e, bb, cc)
            m = 0xAA
            for l in range(bb * 8):
                for k in range(cc):
                    if d * 8 + l < 192 and e + k < 32:
                        o = scr_off(d * 8 + l, e + k)
                        self.pix[o] = 0 if n == 'borra_rect' else (self.pix[o] & m)
                m = ((m << 1) | (m >> 7)) & 255
        elif n == 'attr': self.fill_attr(op[1], op[2], op[3], op[4], op[5])
        elif n == 'gfx':
            _, hl, d, e, at = op[:5]
            w, h, data = self.decode_gfx(hl, bytes.fromhex(op[5]) if len(op) > 5 and op[5] else None)
            self.fill_attr(at, d, e, (h + 7) // 8, w)
            self.lines(d, e, w, h, data)
        elif n == 'tilemap':
            _, hl, d, e = op[:4]
            b4 = self.b[4]; o = hl - 0xC000
            if len(op) > 4 and op[4]: b4 = bytes.fromhex(op[4]); o = 0
            w, h = b4[o], b4[o + 1]
            base = o + 2 + w * h
            idx = b4[o + 2: o + 2 + w * h]
            for c in range(w):
                for r in range(h):
                    t = idx[c * h + r]
                    self.cell8(d + r, e + c, b4[base + 8 * t: base + 8 * t + 8])
        elif n == 'texto_grande':
            _, ch, bb, cc, dd, ee, at = op
            g = self.b[3][0xDB8B - 0xC000 + 3 * (ch - 0x20): 0xDB8B - 0xC000 + 3 * (ch - 0x20) + 3]
            mask = [[0x0F, 0xFF] for _ in range(6)]; img = [[0, 0] for _ in range(6)]
            nib = []
            for b_ in g: nib += [b_ & 0xF0, (b_ & 0x0F) << 4]
            for r in range(6): img[r][0] = nib[r]
            for _ in range(cc & 7):
                for arr, fill in ((mask, 1), (img, 0)):
                    for r in range(6):
                        c0 = arr[r][0] & 1; arr[r][0] = (fill << 7) | (arr[r][0] >> 1)
                        arr[r][1] = (c0 << 7) | (arr[r][1] >> 1)
            self.sprite(cc, ee, 2, 6, 0, [v for r in mask for v in r], [v for r in img for v in r])
        elif n == 'sprite8788':
            _, hl, bc, de, ramh = op
            b = bytes.fromhex(ramh); w, h, f = b[0], b[1], b[2]
            self.sprite(bc & 255, de & 255, w, h, f, b[3:3 + w * h], b[3 + w * h:3 + 2 * w * h])
        elif n == 'unpack':
            _, hl, de, bank = op
            if de in (0x5800, 0x4000):
                src = self.b[bank] if hl >= 0xC000 else None
                if src is None: return False
                d, _ = unpack(src, hl - 0xC000)
                if de == 0x5800: self.at[:len(d)] = d[:768]
                else: self.pix[:len(d)] = d[:6144]
        elif n == 'glifo':
            _, hl, d, e, at = op
            if d <= 23 and e <= 31:
                self.cell8(d, e, self.b3(hl, 8)); self.at[d * 32 + e] = at
        elif n == 'tile_marco':
            _, t, d, e, at = op
            if d <= 23 and e <= 31:
                self.cell8(d, e, self.b4(0xE2D4 + 8 * t, 8)); self.at[d * 32 + e] = at
        else: return False
        return True

def desde_ultimo_borrado(ops):
    i = max([k for k, o in enumerate(ops) if o[0] == 'borra_pixeles'] or [0])
    return ops[i:]

def comparar(scr, pant):
    """scr: 6912 B (pixeles en orden de pantalla + atributos). devuelve (celdas con pixeles distintos, celdas con atributo distinto)"""
    dp = set(); da = set()
    for cy in range(24):
        for cx in range(32):
            for l in range(8):
                o = scr_off(cy * 8 + l, cx)
                if scr[o] != pant.pix[o]: dp.add((cy, cx))
            if scr[6144 + cy * 32 + cx] != pant.at[cy * 32 + cx]: da.add((cy, cx))
    return dp, da

def vista9x9(P, estado):
    """bank4:DFC1/E000: 9x9 tiles de 16x16 desde la celda origen (x,y) del mapa 40x40, en las celdas de pantalla (1,1)..(18,18).
    Tile = tabla bank4:CD9C[v&0x7F] -> 36 B (attr TL,TR; 16 B sup; 16 B inf; attr BL,BR). v&0x70==0x30 (casillas de aterrizaje), bit 6 (unidades) y v==0x8F
    no se replican aqui (dibujo dinamico E0B2/E14F): se devuelven como lista de celdas omitidas."""
    mapa = bytes.fromhex(estado['mapa']); x0, y0 = estado['origen']; b4 = P.b[4]
    omit = []
    for r in range(9):
        for c in range(9):
            v = mapa[(y0 + r) * 40 + x0 + c]
            if v & 0x70 == 0x30 or v & 0x40:
                omit.append((x0 + c, y0 + r, v)); continue
            if v & 0x70 == 0x20 and 0x23 <= (v & 0x7F) <= 0x26 and estado['flag42'] and not v & 0x80: v = 0x0D
            i = (2 * (v & 0xFF)) & 0xFF if False else 2 * (v & 0x7F)
            p = b4[0xCD9C - 0xC000 + i] | b4[0xCD9C - 0xC000 + i + 1] << 8
            t = b4[p - 0xC000: p - 0xC000 + 36]
            for k in range(2):
                P.at[(1 + 2 * r) * 32 + 1 + 2 * c + k] = t[k]
                P.at[(2 + 2 * r) * 32 + 1 + 2 * c + k] = t[34 + k]
                for l in range(8):
                    P.pix[scr_off((1 + 2 * r) * 8 + l, 1 + 2 * c + k)] = t[2 + 2 * l + k]
                    P.pix[scr_off((2 + 2 * r) * 8 + l, 1 + 2 * c + k)] = t[18 + 2 * l + k]
    return omit

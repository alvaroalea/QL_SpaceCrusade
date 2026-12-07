#!/usr/bin/env python3
"""scr2png.py: volcado de pantalla del QL (32 KB, 128 bytes/linea) -> PNG. Uso: scr2png.py [-m 4|8] in.scr out.png
Modo 8 (por defecto): palabra = 4 pixeles; pixel k: G = bit 7-2k del byte par, R = bit 7-2k del impar, B = bit 6-2k del impar (flash ignorado)."""
import sys
from PIL import Image
def decode8(d):
    px = bytearray(256 * 256 * 3)
    for y in range(256):
        for w in range(64):
            e = d[y * 128 + w * 2]; o = d[y * 128 + w * 2 + 1]
            for k in range(4):
                s = 2 * (3 - k)
                g = (e >> (s + 1)) & 1; r = (o >> (s + 1)) & 1; b = (o >> s) & 1
                i = (y * 256 + w * 4 + k) * 3
                px[i] = 255 * r; px[i + 1] = 255 * g; px[i + 2] = 255 * b
    return Image.frombytes("RGB", (256, 256), bytes(px))
def decode4(d):
    px = bytearray(512 * 256 * 3)
    for y in range(256):
        for w in range(64):
            e = d[y * 128 + w * 2]; o = d[y * 128 + w * 2 + 1]
            for k in range(8):
                g = (e >> (7 - k)) & 1; r = (o >> (7 - k)) & 1
                i = (y * 512 + w * 8 + k) * 3
                px[i] = 255 * r; px[i + 1] = 255 * g; px[i + 2] = 255 * (r & g)
    return Image.frombytes("RGB", (512, 256), bytes(px))
if __name__ == "__main__":
    a = sys.argv[1:]; m = 8
    if a and a[0] == "-m": m = int(a[1]); a = a[2:]
    d = open(a[0], "rb").read()
    (decode8 if m == 8 else decode4)(d).save(a[1])

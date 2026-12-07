"""Acceso a la memoria del juego 128K desde un volcado de bancos (directorio con bank0..7.bin y fixed48.bin)."""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
class Mem:
    def __init__(self, d):
        self.b = [open(os.path.join(d, 'bank%d.bin' % i), 'rb').read() for i in range(8)]
    def get(self, a, bank=0):
        if a < 0x4000: return 0
        if a < 0x8000: return self.b[5][a - 0x4000]
        if a < 0xC000: return self.b[2][a - 0x8000]
        return self.b[bank][a - 0xC000]
    def w(self, a, bank=0): return self.get(a, bank) | self.get(a + 1, bank) << 8
    def rd(self, a, n, bank=0): return bytes(self.get(a + i, bank) for i in range(n))

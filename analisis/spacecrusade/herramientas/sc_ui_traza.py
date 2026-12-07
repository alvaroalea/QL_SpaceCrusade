#!/usr/bin/env python3
"""Traza las primitivas de dibujo de interfaz del original (oraculo Z80, PySys con ganchos) durante la sesion guiada y guarda,
para cada pantalla, la lista de operaciones de dibujo (ops) + la captura de referencia (pixeles+atributos, sin cursor).
Uso: sc_ui_traza.py <snapshot_s1.z80> <salida.json>
Primitivas enganchadas (memoria fija): 8857 borra pixeles | 8874 rellena todos los atributos | 8882 borra rectangulo | 88B0 atributos |
88E2 trama (oscurecer) | 8745 bloque grafico (bank4) | 86F5 mapa de tiles con tileset embebido (bank4) | 8552 glifo 8x8 (fuente bank3:D75A) |
844B tile de marco (bank4:E2D4, tabla 848C) | 87DA texto grande | 8788 sprite con mascara (cursor: se ignora, se restaura con 8587 antes de capturar)."""
import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_sesion import *
from skoolkit.simulator import A, B, C, D, E, H, L

class Traza:
    def __init__(self, s):
        self.s = s; self.ops = []; self.cursor_next = False
        r = s.sim.registers; m = s.mem
        def reg(): return dict(A=r[A], B=r[B], C=r[C], D=r[D], E=r[E], H=r[H], L=r[L])
        def hk(nombre, f):
            def h(sy):
                x = reg(); x['attr'] = m[0x9E15]
                o = f(x)
                if o is not None: self.ops.append(o)
            return h
        hs = s.hooks
        hs[0x8857] = hk('', lambda x: ['borra_pixeles'])
        hs[0x8874] = hk('', lambda x: ['attr_todo', x['A']])
        hs[0x8882] = hk('', lambda x: ['borra_rect', x['A'], x['D'], x['E'], x['B'], x['C']])
        hs[0x88B0] = hk('', lambda x: ['attr', x['A'], x['D'], x['E'], x['B'], x['C']])
        hs[0x88E2] = hk('', lambda x: ['trama', x['A'], x['D'], x['E'], x['B'], x['C']])
        def ram(hl, n):
            return bytes(m[(hl + i) & 0xFFFF] for i in range(n)).hex() if hl < 0xC000 else None   # datos en RAM fija: se copian
        def f_gfx(x):
            hl = x['H'] << 8 | x['L']
            n = 2 + (m[hl] & 0x7F) * (m[hl + 1] & 0x7F) if hl < 0xC000 else 0
            return ['gfx', hl, x['D'], x['E'], x['attr'], ram(hl, n)]
        def f_tm(x):
            hl = x['H'] << 8 | x['L']
            if hl < 0xC000:
                w, h = m[hl], m[hl + 1]
                mx = max(m[hl + 2 + i] for i in range(w * h)) + 1
                return ['tilemap', hl, x['D'], x['E'], ram(hl, 2 + w * h + 8 * mx)]
            return ['tilemap', hl, x['D'], x['E'], None]
        hs[0x8745] = hk('', f_gfx)
        hs[0x86F5] = hk('', f_tm)
        hs[0x8552] = hk('', lambda x: ['glifo', x['H'] << 8 | x['L'], x['D'], x['E'], x['attr']] if x['D'] <= 0x17 and x['E'] <= 0x1F else None)
        hs[0x844B] = hk('', lambda x: ['tile_marco', (m[0x848C + ((x['A'] + x['B']) & 255)]), x['D'], x['E'], x['attr']])
        hs[0x87DA] = hk('', lambda x: ['texto_grande', x['A'], x['B'], x['C'], x['D'], x['E'], x['attr']])
        def h7fd4(sy):
            if 0x7FD4 <= sy.prev < 0x8073: return          # salto interno del propio descompresor
            x = reg(); self.ops.append(['unpack', x['H'] << 8 | x['L'], x['D'] << 8 | x['E'], sy.t.out7ffd & 7])
        hs[0x7FD4] = h7fd4
        def h85de(sy): self.cursor_next = True
        hs[0x85DE] = h85de
        def h8788(sy):
            if self.cursor_next: self.cursor_next = False; return
            x = reg(); hl = x['H'] << 8 | x['L']
            if hl == 0x9EA0: return                      # sprite temporal de 87DA (ya registrado como texto_grande)
            w, hh = m[hl], m[hl + 1]
            self.ops.append(['sprite8788', hl, x['B'] << 8 | x['C'], x['D'] << 8 | x['E'], bytes(m[(hl + i) & 0xFFFF] for i in range(3 + 2 * w * hh)).hex()])
        hs[0x8788] = h8788

def llamar(s, addr, max_t=2_000_000):
    """Ejecuta la rutina original 'addr' sin tocar la pila viva: usa SP-0x80 y un RET centinela en la ROM de la pagina 0x0000 (no se escribe RAM del juego)."""
    import io, contextlib
    r = s.sim.registers
    sp0, pc0, iff0 = r[12], r[24], r[26]
    sent = 0x5B00                                  # direccion centinela: se detecta por PC, nunca se ejecuta
    sp = (sp0 - 0x80) & 0xFFFF
    s.mem[sp] = sent & 255; s.mem[sp + 1] = sent >> 8
    guardados = (s.mem[sp], s.mem[sp + 1])
    r[12] = sp; r[24] = addr; r[26] = 0
    with contextlib.redirect_stdout(io.StringIO()):
        s.t.run(addr, sent, 0, max_t, False, None, None, None, None, '$', '02X', '04X')
    r[12], r[24], r[26] = sp0, pc0, iff0

def captura(s):
    """Pixeles (6144 B, orden de pantalla) + atributos (768 B) con el cursor restaurado (8587)."""
    if s.mem[0x9DC6] & 0x80:           # (IY+7) bit 7 = cursor dibujado
        banco = s.t.out7ffd
        sp = (s.sim.registers[12] - 0x80) & 0xFFFF
        guard = [s.mem[sp + i] for i in range(4)]
        llamar(s, 0x8587)
        for i, v in enumerate(guard): s.mem[sp + i] = v
        s.mem.out7ffd(banco); s.t.out7ffd = banco
    return bytes(s.mem[0x4000 + i] for i in range(6912))

def main():
    snap, out = sys.argv[1], sys.argv[2]
    s = PySys(snap); tz = Traza(s)
    pantallas = []
    def cap(nombre, desc):
        ini = len(tz.ops)
        scr = captura(s)
        est = None
        if nombre.startswith('juego'):                  # estado dinamico del tablero (vista 9x9, minimapa)
            m = s.mem
            est = dict(mapa=bytes(m[0x9EBD + i] for i in range(1600)).hex(), origen=[m[0x9E45], m[0x9E46]], flag42=m[0x9E01] >> 7,
                       iy42=m[0x9DBF + 0x42], centro=[m[0x9DCC], m[0x9DCD]], ent=bytes(m[0xA9A2 + i] for i in range(15 * 41)).hex())
        pantallas.append(dict(nombre=nombre, descripcion=desc, ops_total=list(tz.ops), n_ops=len(tz.ops), scr=scr.hex(), estado=est))
    s.cov = set()
    s.frames(150, cov=False)
    cap('titulo', 'Titulo/creditos (tras el cargador)')
    s.frames(30, ['SPACE'], cov=False); s.frames(60, cov=False); s.frames(30, ['1'], cov=False); s.frames(100, cov=False)
    cap('menu_principal', 'Menu principal (3 botones)')
    def cl(x, y, w=40, f=8):
        s.mem[CX] = x; s.mem[CY] = y; s.frames(3, cov=False); s.frames(f, ['0'], cov=False); s.frames(w, cov=False)
    cl(125, 27, 60); cap('seleccion_grupos', 'Seleccion de capitulo')
    cl(45, 35, 60); cap('capitulo_menu', 'Capitulo elegido: SETUP / LOAD / STATUS')
    cl(50, 100, 60); cap('setup_equipo', 'SETUP: arma del comandante, equipo y ordenes')
    cl(45, 42, 40); cl(235, 160, 40); cap('setup_marinos', 'SETUP: marinos y armas')
    cl(235, 160, 40); cl(120, 172, 80); cap('grupos_hecho', 'Vuelta a seleccion de grupos')
    cl(120, 58, 60); cap('lista_misiones', 'Lista de 12 misiones')
    cl(100, 42, 40); cl(235, 160, 40); s.frames(5, cov=False); cap('briefing_m1', 'Briefing de la mision 1')
    s.frames(30, ['0'], cov=False); s.frames(90, cov=False)
    cl(125, 142, 100); s.mem[CX] = 125; s.mem[CY] = 140; s.frames(10, cov=False); s.frames(40, ['0'], cov=False); s.frames(400, cov=False)
    cap('juego_m1', 'Tablero (mision 1, inicio)')
    cl(63, 47, 60); cap('juego_marino', 'Marino seleccionado')
    cl(128, 172, 100); cap('informe_mision', 'Informe de mision (al abandonar)')
    json.dump(pantallas, open(out, 'w'))
    for p in pantallas: print(p['nombre'], p['n_ops'])
if __name__ == '__main__': main()

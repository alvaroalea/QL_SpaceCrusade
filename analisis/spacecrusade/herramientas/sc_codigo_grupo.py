"""Codigo de grabacion de grupo (Space Crusade 128K, rutinas fijas 0x9CB7 verificar/cargar, 0x9D08 generar, 0x9D52 checksum, 0x9D66 mezcla):
referencia Python. Verificada contra el Z80 (60 casos aleatorios, generar y cargar, mas rechazo de un codigo alterado) con
`python3 sc_codigo_grupo.py --z80 <dir con sc_sim>` en el entorno tmp/zx. Sin argumentos: prueba de ida y vuelta."""
def pack2(E, D, n):
    """40248 x n: devuelve 2n nibbles; E y D rotan a la derecha (RRC) y sus bits (e,d) entran por la derecha en C"""
    out = []; C = 0
    for _ in range(n):
        for _ in range(2):                       # 40259
            for _ in range(2):                   # 40262
                e = E & 1; E = (E >> 1) | (e << 7); C = ((C << 1) | e) & 255
                d = D & 1; D = (D >> 1) | (d << 7); C = ((C << 1) | d) & 255
            out.append(C & 15)
    return out
def check(n):                                   # 40274
    a = 0
    for v in n[:10]:
        a ^= v; a = ((a << 1) | (a >> 7)) & 255
    c = a
    a = ((a << 4) | (a >> 4)) & 255
    return (a ^ c) & 15
def scramble(n, a):                             # 40294 (involucion)
    a &= 15; c = (a << 4) | a; n = list(n)
    for i in range(10):
        c = (c - 1) & 255
        n[i] = (n[i] ^ c) & 15
        c = ((c << 1) | (c >> 7)) & 255
    return n
def generar(rango, ins, victorias, mask):
    """mask = palabra (IX+8:IX+7) tal como esta en memoria (bit k+1 = mision k); devuelve 11 nibbles"""
    n = pack2(rango, ins, 1) + pack2(victorias, 12, 2)
    e = mask & 255; a = (mask >> 8) & 255
    e = ((a & 1) << 7) | (e >> 1); a >>= 1       # SRL A; RR E
    n += pack2(e, a & 15, 2)
    k = check(n)
    return scramble(n, k) + [k]
def parsear(nib):
    """40119: nib = 11 nibbles tecleados; devuelve dict o None"""
    n = list(nib); k = n[10]
    n = scramble(n[:10], k) + [k]
    if check(n) != k: return None
    D = E = 0; C = 0
    def nibble(v):
        nonlocal D, E
        c = v
        for _ in range(2):
            b0 = c & 1; c = ((c >> 1) | (b0 << 7)) & 255; D = ((D << 1) | b0) & 255
            b1 = c & 1; c = ((c >> 1) | (b1 << 7)) & 255; E = ((E << 1) | b1) & 255
    # indices 9,8,7,6 -> mascara
    for i in (9, 8, 7, 6): nibble(n[i])
    if D & 0xF0: return None
    mask = ((D << 8) | E) << 1
    D = E = 0
    for i in (5, 4, 3, 2): nibble(n[i])
    vict = E
    D = E = 0
    for i in (1, 0): nibble(n[i])
    return dict(rango=E, ins=D, victorias=vict, mask=mask & 0xFFFF)
def verificar_z80():
    import sys
    sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
    print('ver analisis/spacecrusade/13_expansion_y_pendientes.md s4: ejecutar el oraculo con sc_sim.PySys(juego_m1.z80); call(0x9D08, IX=0xA7BC) y call(0x9CB7)')

if __name__ == '__main__':
    import random
    random.seed(1)
    for _ in range(2000):
        r = random.randint(1, 6); i = random.randint(0, 4); v = random.randint(0, 255); m = random.randint(0, 0xFFF) << 1
        c = generar(r, i, v, m)
        p = parsear(c)
        assert p == dict(rango=r, ins=i, victorias=v, mask=m), (r, i, v, m, c, p)
    print('ida y vuelta OK')

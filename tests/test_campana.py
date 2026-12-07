"""test_campana.py - pruebas de tools/campana.py: compilacion determinista de la campana clasica, el arte ASCII de un mapa pequeno y los errores de formato.
Uso: make campana-test (o python3 -I tests/test_campana.py desde la raiz)."""
import os
import sys

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, 'tools'))
import campana as C

fallos = 0


def check(c, msg):
    global fallos
    if not c:
        print('FALLO:', msg)
        fallos += 1


def lanza(f, *a):
    try:
        f(*a)
    except C.Error as e:
        return str(e)
    return None


D = os.path.join(R, 'build', 'test', 'campana_py')
os.makedirs(D, exist_ok=True)

# 1. la campana clasica se compila igual cada vez y coincide con build/final (lo que usa el juego)
C.cmd_build(os.path.join(R, 'campanas', 'clasica_es'), D)
for n in ['spacecrusade_s_cam'] + ['spacecrusade_s_sc%X' % i for i in range(1, 13)]:
    a = open(os.path.join(D, n), 'rb').read()
    b = open(os.path.join(R, 'build', 'final', n), 'rb').read()
    check(a == b, 'el binario %s de build/final no es el de los txt (haz make campana)' % n)

# 1b. la campana inglesa (campanas/classic_en): compila y coincide con build/final; mismos mapas, cabeceras y reglas que la espanola (solo cambian los textos)
D2 = os.path.join(R, 'build', 'test', 'campana_py_en')
os.makedirs(D2, exist_ok=True)
C.cmd_build(os.path.join(R, 'campanas', 'classic_en'), D2)
for n in ['spacecrusade_e_cam'] + ['spacecrusade_e_sc%X' % i for i in range(1, 13)]:
    a = open(os.path.join(D2, n), 'rb').read()
    b = open(os.path.join(R, 'build', 'final', n), 'rb').read()
    check(a == b, 'el binario %s de build/final no es el de los txt (haz make campana)' % n)
for i in range(1, 13):
    e = open(os.path.join(D2, 'spacecrusade_e_sc%X' % i), 'rb').read()
    s_ = open(os.path.join(D, 'spacecrusade_s_sc%X' % i), 'rb').read()
    ot = (e[8 + 8] << 8) | e[8 + 9]                                  # directorio de secciones: la 5a (textos) es la ultima
    check(e[:ot] == s_[:ot], 'mision %d: la parte numerica (mapa, cabecera, reglas) difiere entre es y en' % i)

# 1c. los textos del juego (assets/game_*.ini) se compilan igual que build/final; la ficha de campana: misiones = N y sin textos del juego
for ini in ('game_es.ini', 'game_en.ini'):
    g = C.parsea_juego(os.path.join(R, 'assets', ini))
    check(C.construye_juego(g) == open(os.path.join(R, 'build', 'final', g['fichero']), 'rb').read(), '%s no es el de build/final (haz make campana)' % g['fichero'])
FICHA = """[campana]
titulo = Prueba
%s
[misiones]
%s"""
def ficha_txt(extra, n):
    p = os.path.join(D, 'prueba_cam.txt')
    open(p, 'w', encoding='utf-8').write(FICHA % (extra, ''.join('%d = f%d m%d.txt\n' % (i, i, i) for i in range(1, n + 1))))
    return C.parsea_campana(p)
check(ficha_txt('misiones = 3\n', 3)['n'] == 3, 'misiones = 3 con 3 entradas')
e = lanza(ficha_txt, '', 3)
check(e is not None and 'misiones = N' in e, 'falta misiones = N: ' + str(e))
e = lanza(ficha_txt, 'misiones = 13\n', 13)
check(e is not None and 'entre 1 y 12' in e, 'misiones = 13')
e = lanza(ficha_txt, 'misiones = 3\n', 4)
check(e is not None and 'sobra' in e, 'mas entradas que misiones')
e = lanza(ficha_txt, 'misiones = 4\n', 3)
check(e is not None and 'falta la mision 4' in e, 'menos entradas que misiones')
e = lanza(ficha_txt, 'misiones = 3\n[informe]\nx\n', 3) if False else None
b2 = open(os.path.join(D, 'prueba_cam.txt'), encoding='utf-8').read() + '\n[informe]\nx\n'
open(os.path.join(D, 'prueba_cam.txt'), 'w', encoding='utf-8').write(b2)
e = lanza(C.parsea_campana, os.path.join(D, 'prueba_cam.txt'))
check(e is not None and 'textos del juego' in e, 'seccion de texto del juego en la campana: ' + str(e))

# 2. una mision pequena
BASE = """[mision]
numero = 1
titulo = Prueba
[briefing]
Una linea.
[reglas]
ranuras = 15
refuerzos = 4
aparicion = 0 0 40 40
puntos_muerte = 1 1 1 1 1 1 1
umbral = 0
puntos_objetivo = 0
puntos_superviviente = 2
puntos_baja = 0
puntos_minimos = 80
puntos_tipo9 = 0
armadura_tipo9 = 0
[aliens]
g0 = 0 0 0 0 0 0 0 0
g1 = 1 2 3 4 5 6 0 0
g2 = 1 2 3 4 5 6 0 0
g3 = 1 2 3 4 5 6 0 0
[mapa]
"""


def mision(mapa, extra=''):
    p = os.path.join(D, 'm.txt')
    open(p, 'w', encoding='utf-8').write(BASE.replace('[mapa]\n', extra + '[mapa]\n') + mapa)
    return C.construye_mision(C.parsea_mision(p))


MAPA = ('+--------+\n'
        '|........|\n'
        '|.g..X..O|\n'
        '+-dd-----+\n'
        '|..1.....|\n'
        '|rrrR.2..|\n'
        '|rrrR....|\n'
        '+--------+\n')
b, (cel, cab, reg, ent) = mision(MAPA)
T = lambda x, y: cel[y * 40 + x]
check(b[:4] == b'SCM1' and len(cel) == 1600 and len(cab) == 59 and len(reg) == 32, 'tamanos del binario')
check([T(0, 0), T(1, 0), T(9, 0), T(0, 1)] == [0x16, 0x1A, 0x1C, 0x15], 'esquinas y paredes por conectividad')
check([T(1, 1), T(2, 1), T(1, 2), T(3, 2)] == [0x07, 0x03, 0x06, 0x00], 'sombreado del suelo (pared al norte, al oeste, al noroeste)')
check([T(1, 3), T(2, 3), T(3, 3), T(4, 3)] == [0x18, 0x24, 0x23, 0x12], 'puerta horizontal con sus extremos')
check(T(0, 0) != 0x20 and T(11, 3) == 0x20, 'vacio fuera')
check(T(1, 5) == 0x20 and T(3, 6) == 0x20 and 0x10 <= T(4, 5) <= 0x1F and 0x10 <= T(4, 6) <= 0x1F, 'plataforma roja sin jugar: minusculas vacio, mayusculas muro')
check(cab[32:41] == bytes([1, 5, 4, 2, 4, 4, 5, 2, 5]), 'plataforma roja: rectangulo, lado 4 (mayusculas a la derecha), comandante y marinos')
check(cab[41:59] == bytes(18), 'plataformas amarilla y cian ausentes')
check(T(6, 5) == 0x0F, 'objeto de mision (evento 2): tile 0x0F')
check(reg[20:24] == bytes([1, 0, 6, 5]), 'objeto fijo en las reglas (presente, portatil, x, y)')
check(reg[24:27] == bytes([1, 3, 4]), 'acorazado (evento 1) en las reglas')
check(len(ent) == 3 * 15, 'tres entidades fijas')
check(ent[0:2] == bytes([2, 2]) and ent[9] == 1 and ent[14] == 0x80 and T(2, 2) == 0x40, 'gretchin: entidad 0 dibujada en el mapa como 0x40')
check(ent[15 + 9] == 9 and ent[15 + 14] == 0 and T(5, 2) == 0x00 and ent[30 + 9] == 2 and ent[30 + 14] == 0x80 and T(8, 2) == 0x42, 'X = tipo 9 sin dibujar; O = orco (tipo 2) dibujado como 0x42')
check(cab[4 * 0 + 1] == 1 and cab[4 * 5 + 3] == 6, 'tabla de aliens en la cabecera')

# 3. errores claros
e = lanza(mision, '+-dd\n')
check(e is not None and 'puerta' in e, 'dd junto a nada: ' + str(e))
e = lanza(mision, '|..d..|\n')
check(e is not None and 'puerta "d" suelta' in e, 'd suelta')
e = lanza(mision, '|.?.|\n')
check(e is not None and 'no valido' in e, 'caracter no valido')
e = lanza(mision, 'rrr\nrrr\nrrR\n')
check(e is not None and '4x2 o 2x4' in e, 'bloque r de 3x3')
e = lanza(mision, 'rrrr\nrRRr\n')
check(e is not None and 'extremo' in e, 'las mayusculas deben ser un extremo del bloque')
e = lanza(mision, '+----+\n|....|\n')
check(e is None, 'sin plataformas es valido')
e = lanza(mision, '..1.1.\n')
check(e is not None and 'mas de una vez' in e, 'evento repetido')
e = lanza(mision, '\n' * 41 + '.\n')
check(e is not None and 'filas' in e, 'mas de 40 filas')
e = lanza(mision, '.' * 41 + '\n')
check(e is not None and 'columnas' in e, 'mas de 40 columnas')
p = os.path.join(D, 'm.txt')
open(p, 'w', encoding='utf-8').write(BASE.replace('Una linea.', 'x' * 800) + '..\n')
e = lanza(lambda: C.construye_mision(C.parsea_mision(p)))
check(e is not None and 'demasiado largo' in e, 'briefing demasiado largo')
open(p, 'w', encoding='utf-8').write(BASE.replace('Prueba', 'Prußba') + '..\n')
e = lanza(lambda: C.construye_mision(C.parsea_mision(p)))
check(e is not None and 'sin codigo' in e, 'caracter que la fuente no tiene')
open(p, 'w', encoding='utf-8').write(BASE.replace('Prueba', 'Misión ñ').replace('[mapa]\n', '[mapa]\n..\n'))
b, _ = C.construye_mision(C.parsea_mision(p))
check(b'Misi\x83n \x85' in b, 'acentos a los codigos de la fuente (0x83, 0x85)')

print('RESULTADO: %s' % ('OK' if not fallos else '%d FALLOS' % fallos))
sys.exit(1 if fallos else 0)

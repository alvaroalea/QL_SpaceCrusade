#!/usr/bin/env python3
"""T014: genera assets/json/cartas_eventos.json (eventos de alien, ordenes y equipo, reglas de setup). Contenido escrito a mano (ver 11_misiones_cartas.md);
las direcciones y la asignacion por grupo se VERIFICAN contra el original en sc_t014_eventos.py / verificar_t014.sh (7DE1/7DEB, eventos 4-6).
Marcas: C = ejecutado en el oraculo, L = leido del desensamblado, P = probable.  Uso: sc_t014_cartas.py <dir_analisis>"""
import sys, os, json
EV = [
 dict(i=0, handler='8BDB', msg=None, nombre='ARMA INTERFERIDA (efecto)', efecto='grupo activo al azar (8F1A): grupo+0x2D b7 = 1 hasta que termine SU proximo turno (6F5D lo borra). Con el flag, las armas con byte9 b7 (3,4,5,6 = pesadas) no pueden disparar (CBE6 -> CC9C, msg 6 ARMA INTERFERIDA)', conf='L'),
 dict(i=1, handler='8BE3', msg=None, nombre='MALFUNCIONAMIENTO (efecto)', efecto='grupo al azar: grupo+0x2E b7 = 1 hasta fin de su proximo turno. Bloquea el icono ORDENES (D721 -> D782: sonido + msg 4 MALFUNCIONAMIENTO)', conf='L'),
 dict(i=2, handler='8BEB', msg=None, nombre='COMANDANTE NO SELECCIONABLE', efecto='grupo al azar: grupo+0x2F b7 = 1 (fin de su proximo turno). Al elegir el marino 1 (C89D) se muestra msg 1 y se mantiene el marino anterior', conf='L'),
 dict(i=3, handler='8BF3', msg=13, nombre='ANDROIDE SUICIDA', efecto='primer alien revelado de tipo 6 (+8==6): +0x0D b7 = 1 (una sola vez, flag 9DF8 b7). Al final de la fase alien (8C11): el androide estalla en su celda con 2 dados de defensa (centro = total, 8 vecinas = dado maximo; hiere tambien a aliens), muere (+0C b7) y se cuenta en 9E94', conf='L'),
 dict(i=4, handler='8D2B', msg=14, nombre='FALLO DE ANDROIDE', efecto='aliens revelados de tipo 6 y 7 (Androide, Acorazado): +6 = +7 = 0 (pierden mover y atacar este turno)', conf='C'),
 dict(i=5, handler='8D4B', msg=16, nombre='ATAQUE PSIQUICO', efecto='aliens revelados de tipo 1 y 2 (Gretchin, Ork): +6 = +7 = 0 este turno', conf='C'),
 dict(i=6, handler='8D71', msg=15, nombre='ASALTO MECANICO', efecto='tipos 6 y 7: PM (+5) x 2 este turno', conf='C'),
 dict(i=7, handler='8D8D', msg=7, nombre='AUTODEFENSAS', efecto='marino al azar valido (vivo, fuera de la nave, grupo sin DEFENSA; puede ser el comandante): 1 dado de defensa de dano en su celda; se aplica armadura (D285)', conf='L'),
 dict(i=8, handler='8DF4', msg=8, nombre='TRAMPA EXPLOSION', efecto='marino valido al azar que NO sea el comandante (8 intentos): 2 dados de defensa; explosion D220 (centro = total, 8 vecinas = dado maximo, dana tambien a vecinos), con armadura', conf='L'),
 dict(i=9, handler='8C70', msg=21, nombre='REINO DEL CAOS', efecto='solo si hay >= 3 ranuras de entidad libres (7082 cuenta las de +8 b7 = 1) porque hace falta una para el nuevo alien; marino valido no comandante y que no lleve el objeto (+4C): tira 1 dado de defensa; si total == 3 (1/6) el marino muere y su celda pasa a un Marino del Caos (tipo 4) revelado con su arma en +0B', conf='L'),
 dict(i=10, handler='8B8D', msg=None, nombre='MISION SECUNDARIA (aviso)', efecto='solo la primera vez (flag 9DFA b7, puesto al empezar): pantalla COMODORO NODRIZA / MISION SECUNDARIA con el texto cab[0x5F]. Mientras el flag siga puesto la rutina de bonus (secundaria) vale 0 (6CDD)', conf='L'),
 dict(i=11, handler='8BCC', msg=11, nombre='CONTROLES PRINCIP.', efecto='una vez por mision: 9DF9 b7 = 1 (lo lee C0FB: las puertas ya abiertas tambien entran en la comprobacion de compuerta/vacio). Efecto de juego (P)', conf='P'),
 dict(i=12, handler='8E55', msg=9, nombre='SIN MUNICION', efecto='marino al azar no comandante con arma pesada (byte9 b7: armas 3..6): pierde esa arma y recibe la primera de {7,8,9} que no tenga otro marino del grupo (si no, arma 0)', conf='L'),
]
ORD = {'BA': [('+0x17', 'doble disparo: disparos de todos los marinos = 2 (D803)'), ('+0x18', 'doble movimiento: movimientos = 2 (D819)'), ('+0x19', 'activa 9E0E b7 (copiado a 9DEF antes de la resolucion cuerpo a cuerpo; no se lee en ningun sitio hallado) (P: sin efecto)'), ('+0x1A', 'un cuerpo a cuerpo gratis (+0x45 b7) para marinos con arma >= 7: no gasta el disparo (D83D, CCE3/CD94)')],
       'IF': [('+0x17', 'doble disparo'), ('+0x18', 'doble movimiento'), ('+0x1A', 'cuerpo a cuerpo gratis (arma >= 7)'), ('+0x1B', 'por marino a elegir: o 2 disparos en vez de mover (CBDF->D87E) o 2 movimientos en vez de disparar (C99E->D86F) (D859 pone +0x44 b7)')],
       'UM': [('+0x17', 'doble disparo'), ('+0x18', 'doble movimiento'), ('+0x1C', 'marino seleccionado con arma pesada (E094[arma*10+9] b7): 2 disparos y 2 movimientos; si no, msg 2 SIN ARMAS PESADAS (D88D)'), ('+0x1B', 'igual que IF +0x1B')]}
EQ = {'comunes': [('+0x1E', 'relanzado para el arma n (valor = 0x80 | arma 4..7; se cicla 4,5,6,7): permite RELANZAR PUNTOS? un dado al disparar con esa arma (CC5D)'), ('+0x1F', 'segunda carta de relanzado (distinta arma)'),
                  ('+0x20', 'DEFENSA (icono 5): el grupo es inmune a eventos con blanco aleatorio (8EF5 salta grupos con +0x2C b7) hasta el inicio de su turno; se consume (D57A)'),
                  ('+0x21', '+1 dado de ataque (9DF2) con armas >= 7 (CE23), pasivo'), ('+0x22', '+2 dados de defensa en el proximo ataque del marino seleccionado (+0x49 b7), se consume (D591, CDFA)')],
      'BA': [('+0x23', 'comandante: RELANZAR PUNTOS? (CE19 -> 9DF3 b7)'), ('+0x24', 'armas >= 7: cuerpo a cuerpo en las 8 direcciones (CD25)'), ('+0x25', 'comandante: armadura 3 en vez de 2 (7077)')],
      'IF': [('+0x26', 'comandante: relanzado (CC76)'), ('+0x27', 'todos los marinos: 6 puntos de movimiento aunque lleven arma pesada (7067)'), ('+0x28', 'arma 3: al disparar se elige el modo (normal E0F8 o linea E0D2 = datos del arma 6) (CC07 -> D621/D671)')],
      'UM': [('+0x29', 'ESCAN DE NODRIZA: al empezar el turno, hasta 3 clics sobre un blip lo revelan (6EEE -> D6B7); pasivo, no se consume'), ('+0x2A', 'comandante: relanzado (CC70) y 9DF3 b7'), ('+0x2B', 'curar: si el comandante vive, vida = 6; se consume (D5B4; icono 5)')]}
REGLAS = dict(
 ordenes_max='min(rango, 4) (7B9C/7D35); 4 cartas por grupo: 2 comunes + 2 propias',
 equipo_max='insignias + 4 (hasta 8) (7BBD/7D6D); 8 cartas por grupo: 5 comunes (+0x1E..0x22) + 3 propias',
 arma_comandante='icono 0x0D..0x11 -> (IX+0x3F) = 1..5 (7D0A..7D19), (IX+0x50) = elegida; por defecto BA 1, IF/UM 3 (snapshot)',
 armas_marinos='marinos 2..5: por defecto 4,5,6,7; 7F39: A+3; un arma ya usada por otro marino del grupo no se puede repetir (7F0D) *(P)*; todos deben tener arma (7EF1)',
 coste='no hay puntos de coste: solo limites de cantidad por rango/insignias',
 reasignacion='las tarjetas elegidas son flags b7 del registro de grupo y persisten con el grupo (guardado)')
d = dict(descripcion='Eventos de alien (tabla bank2:8B65), ordenes y equipo (flags grupo+0x17..0x2B), reglas de setup. Verificacion: sc_t014_eventos.py.',
         eventos_tabla='8B66: 13 entradas [contador, handler]; 9490: i = rand(13) (95C5); contador--; si 0 -> contador = 3 y ejecutar. Contador inicial 1 (primer sorteo dispara) y 3 despues (cada 3er sorteo).',
         eventos=EV, ordenes_por_grupo=ORD, equipo_por_grupo=EQ, reglas_setup=REGLAS)
json.dump(d, open(os.path.join(sys.argv[1], 'assets', 'json', 'cartas_eventos.json'), 'w'), indent=1, ensure_ascii=False); print('cartas_eventos.json')

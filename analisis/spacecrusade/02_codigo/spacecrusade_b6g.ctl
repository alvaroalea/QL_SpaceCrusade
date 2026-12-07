; Space Crusade (ZX 128K) region b6g. Generado por sc_dis.py (auto: cobertura; manual: notas/notas_b6g.txt)
; Primera linea = org C000, tamano 2588
c $C000 entrada_reproductor: A=0 cuadro, A=4 efecto DE, A>=5 silencio
c $C0C3 escribe_ay
c $C1D7 lanza_efecto: DE = n (puntero en C578+2n)
c $C279 avanza_cuadro
b $C542 estado de los canales (IY base del reproductor)
w $C578 tabla de 25 punteros a efectos
b $C5AA datos de los efectos
@ $C000 start
@ $C000 org

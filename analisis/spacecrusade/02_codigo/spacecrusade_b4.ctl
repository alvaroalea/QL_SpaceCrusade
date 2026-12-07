; Space Crusade (ZX 128K) region b4. Generado por sc_dis.py (auto: cobertura; manual: notas/notas_b4.txt)
; Primera linea = org C000, tamano 16384
b $C000 iconos y graficos de interfaz
w $CD9C tabla de 128 punteros a tiles (36 bytes)
w $CDF0 12 punteros a conjuntos de sprites
b $CED4 datos de tiles (36 bytes cada uno)
b $D378 33 sprites de 68 bytes (attr, mascara, imagen, attr)
b $DD43 tabla de zonas pulsables del juego
b $DD5A mapa del interfaz comprimido (flujo LZ)
b $DF96 atributos del interfaz comprimidos
b $DFBF cabecera del flujo literal (2A CC = 2796 bytes literales)
c $DFC1 dibujo de la vista 9x9
c $E000 dibuja_tile
c $E0B2 casillas_aterrizaje
b $E12F orientaciones de sprites
c $E14F dibuja_unidad
c $E1E0 compone_mascara
b $E206 datos o codigo no cubierto
@ $C000 start
@ $C000 org
@ $E000 label=DIBUJA_TILE

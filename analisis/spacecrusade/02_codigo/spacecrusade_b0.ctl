; Space Crusade (ZX 128K) region b0. Generado por sc_dis.py (auto: cobertura; manual: notas/notas_b0.txt)
; Primera linea = org C000, tamano 16384
c $C000 refrescar_zonas: dibuja zonas de aterrizaje de los 3 grupos
c $C068 rect_celdas: aplica rutina sobre rectangulo del mapa
c $C3CD seleccionar_marino: A=1..5
c $C3F6 guardar_marino
b $CCE3 datos o codigo no cubierto
c $CD80 disparo
c $CF64 codigo cubierto (auto)
c $CFAD tirada_y_efecto
b $D190 datos o codigo no cubierto
c $D4F9 codigo cubierto (auto)
b $D819 datos o codigo no cubierto
c $D9ED codigo cubierto (auto)
c $D9F0 disolucion_pantalla
b $DA5A datos o codigo no cubierto
b $E094 tabla de armas (stride 10)
b $E0FF tabla de tipos de alien (stride 6)
b $E12F (parte de la tabla de aliens / orientaciones)
c $E13B codigo cubierto (auto)
b $E166 datos o codigo no cubierto
w $E1A8 tabla de 12 punteros a registros de mision
b $E1C0 mapas comprimidos (flujo LZ de 4800 bytes -> 12 x 400)
c $EA04 codigo cubierto (auto)
b $EA20 datos o codigo no cubierto
c $EADE codigo cubierto (auto)
b $EB30 datos o codigo no cubierto
c $EBF0 codigo cubierto (auto)
b $EC09 datos o codigo no cubierto
c $ED71 codigo cubierto (auto)
b $ED94 datos o codigo no cubierto
c $EF8B codigo cubierto (auto)
b $EFA4 datos o codigo no cubierto
c $F05D codigo cubierto (auto)
b $F079 datos o codigo no cubierto
c $F28B codigo cubierto (auto)
b $F29C datos o codigo no cubierto
@ $C000 start
@ $C000 org
@ $C3CD label=SELECCIONAR_MARINO

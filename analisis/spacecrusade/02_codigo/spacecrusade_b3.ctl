; Space Crusade (ZX 128K) region b3. Generado por sc_dis.py (auto: cobertura; manual: notas/notas_b3.txt)
; Primera linea = org C000, tamano 16384
t $C000 cadenas de interfaz
t $C568 mensajes de la barra de estado (19 bytes)
b $CDB6 informes de fin de mision (flujo LZ)
b $D214 briefings (flujo LZ)
b $D75A fuente de 256 caracteres de 8 bytes
b $DC3C grupos por defecto (486 bytes = 3 x 162)
@ $C000 start
@ $C000 org

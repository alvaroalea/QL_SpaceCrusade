; Space Crusade (ZX 128K) region fija. Generado por sc_dis.py (auto: cobertura; manual: notas/notas_fija.txt)
; Primera linea = org 4000, tamano 32768
b $4000 datos o codigo no cubierto
c $6600 inicio: DI, borde 0, init, titulo, creditos, disolucion y menu de control
c $6705 n_grupos_activos: A = numero de grupos con bit7 de (IX+0D)
c $67A1 cargar_mision: A = 0..11; copia la cabecera de 119 bytes de bank0:E1A8[A] a 0xA745
c $687F init_sistema: descomprime reproductor de titulo (bank6:E7EB), limpia variables, IM2 (I=0x90), grupos por defecto
c $68BB reset_marino: pone a cero el registro de entidad IX (162 bytes)
c $6B4B informe_mision: pantalla de resultados, rango, puntos
c $6D47 codigo cubierto (auto)
b $7082 datos o codigo no cubierto
c $716A codigo cubierto (auto)
b $71A2 datos o codigo no cubierto
c $74AB codigo cubierto (auto)
c $7626 mapa_desde_capa: limpia 0x9EBD, descomprime bank0:E1C0 y expande 2 bits/celda
c $778B para_cada_entidad: aplica HL a las 40 entidades y al objetivo
c $781A colocar_aliens_aleatorio
c $7860 crear_alien: alta de entidad (IX) con tipo C en (E,D)
c $78BD para_cada_marino_todos: aplica HL a los 3 grupos x 5 marinos
c $78EA para_cada_marino_grupo: aplica HL a los 5 marinos del grupo IX
b $7D25 datos o codigo no cubierto
c $7DE1 codigo cubierto (auto)
c $7FD4 unpack: descompresor LZ (HL origen, DE destino, fin en byte 0)
c $8372 rects: lista de rectangulos [x,y,w,h] -> rect_fill
c $8392 rect_fill: DE=(fila,col) BC=(alto,ancho) atributo (IY+0x56)
c $84BC print_str: HL cadena, DE=(fila,col)
c $860E menu_cursor_inicio
c $862D menu_cursor_paso: cursor y hit-test (tabla 0x9EBB)
b $8A12 datos o codigo no cubierto
b $8B65 tabla de eventos de alien: byte 3 + 13 x [contador, handler16]
c $8B8D handlers de eventos de alien
c $8F34 codigo cubierto (auto)
b $8F3B datos o codigo no cubierto
b $9000 tabla de vectores IM2 (257 bytes 0x91)
c $9101 isr: ISR IM2 (teclado, joystick, musica, contador de cuadros)
c $9191 isr_vector: JP 0x9101
c $9202 mul8: HL = H*L
c $9219 cambia_banco: A=valor bajo; (0x5B5C) y OUT 0x7FFD
c $922E page0
c $9233 page1
c $9238 page3
c $923D page4
c $9242 page6
b $9347 datos o codigo no cubierto
t $9348 nombres de marinos de cada grupo (texto con terminador 0)
c $93ED mensaje: A=indice de mensaje (bank3:C568)
c $9421 puntos_grupo: HL = puntuacion del grupo IX
c $9490 evento_alien: sortea 1 de 13 eventos
c $9548 add_hl_a
c $954F jp_hl
c $9550 jp_de
c $955B tabla_stride_a: HL += A*[HL-1]
c $9594 tabla_stride_de: HL = HL + D*[HL-1] + E
c $95A3 rnd: A aleatorio 0..255 (usa R)
c $95C5 rand_n: A=n -> A in [0,n)
c $95D4 tirada_combate
w $9727 caras de los dados (3 punteros a graficos)
c $972F mostrar_suma_dados
c $9743 clic_en_dado_relanzar
c $97CA dado_ataque
c $97D4 dado_defensa
c $97F0 codigo cubierto (auto)
c $9815 leer_teclado: 8 semifilas -> 0x9E98..
c $9825 leer_joystick: 5 registros [puerto, mascara] -> IY+0..4
c $98A8 combinar_teclas: tabla 0x98CC
b $9AA2 datos o codigo no cubierto
c $9B7A codigo cubierto (auto)
c $9B9E celda_ptr: E=x D=y -> HL = 0x9EBD + y*40 + x, CF = valido
b $9BC0 datos o codigo no cubierto
b $9DBF variables del juego (IY = 0x9DBF) y mapa 0x9EBD..0xA4FC, entidades, grupos
@ $4000 start
@ $4000 org
@ $6600 label=INICIO
@ $687F label=INIT_SISTEMA
@ $7FD4 label=UNPACK
@ $9101 label=ISR
@ $95A3 label=RND
@ $95C5 label=RAND_N
@ $95D4 label=TIRADA_COMBATE
@ $9B9E label=CELDA_PTR
@ $93ED label=MENSAJE
@ $9490 label=EVENTO_ALIEN

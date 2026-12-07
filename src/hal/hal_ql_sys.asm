! hal_ql_sys.asm - enlace con QDOS para la HAL (as68 de XTC68; adaptado de herramientas/ql/plantillas/ql_ipc.asm, sin musica/PE/directorios).
! Convencion de c68: argumentos en la pila (derecha a izquierda), resultado en D0; el que llama pierde D0-D2/A0-A1; se conservan D3-D7 y A2-A6.
	.sect	.text
	.align	2
	.extern	_ql_trap1
	.extern	_ql_trap3
	.extern	_ql_ipc
	.extern	_ql_sysvars
	.extern	_ql_tick_on
	.extern	_ql_tick_off
	.extern	_ql_ticks
	.extern	_ql_qimi_on
	.extern	_ql_qimi_off
	.extern	_ql_qimi_take

! long ql_trap1(long d0, long d1, long d2, long d3)   -> D0 (error QDOS)
_ql_trap1:
	movem.l	d2-d3,-(sp)
	move.l	12(sp),d0
	move.l	16(sp),d1
	move.l	20(sp),d2
	move.l	24(sp),d3
	trap	#1
	movem.l	(sp)+,d2-d3
	rts

! long ql_trap3(long d0, long d1, long d2, long d3, long a0, long a1)   -> D0
_ql_trap3:
	movem.l	d2-d3/a2,-(sp)
	move.l	16(sp),d0
	move.l	20(sp),d1
	move.l	24(sp),d2
	move.l	28(sp),d3
	move.l	32(sp),a0
	move.l	36(sp),a1
	trap	#3
	movem.l	(sp)+,d2-d3/a2
	rts

! long ql_sysvars(void): MT.INF, A0 = variables del sistema
_ql_sysvars:
	moveq	#0,d0
	trap	#1
	move.l	a0,d0
	rts

! long ql_ipc(char *blk): MT.IPCOM; devuelve D1.B (respuesta del IPC) o un error negativo
_ql_ipc:
	move.l	a3,-(sp)
	move.l	8(sp),a3
	moveq	#0x11,d0
	trap	#1
	tst.l	d0
	bmi	ipc_fin
	moveq	#0,d0
	move.b	d1,d0
ipc_fin:
	move.l	(sp)+,a3
	rts

! Contador de cuadros de 50 Hz: tarea de la lista de sondeo (MT.LPOLL = $1C / MT.RPOLL = $1D). enlace: +0 siguiente, +4 rutina
_ql_tick_on:
	move.l	a0,-(sp)
	clr.l	tick_cnt
	clr.l	tick_link
	lea	tick_rut,a0
	move.l	a0,tick_link+4
	lea	tick_link,a0
	moveq	#0x1c,d0
	trap	#1
	move.l	(sp)+,a0
	rts

_ql_tick_off:
	move.l	a0,-(sp)
	lea	tick_link,a0
	moveq	#0x1d,d0
	trap	#1
	move.l	(sp)+,a0
	rts

_ql_ticks:
	move.l	tick_cnt,d0
	rts

! rutina de la lista: modo supervisor, 50 veces por segundo (sin libc, sin pila propia: solo suma)
tick_rut:
	addq.l	#1,tick_cnt
	rts

! Raton QIMI: lista de interrupciones externas (MT.LXINT = $1A, MT.RXINT = $1B). $1BFBC: bit 2 = pulso en X, bit 4 = X a la derecha,
! bit 5 = pulso en Y, bit 0 = Y hacia arriba; leer $1BFBE lo da por atendido y rearma. Suma +-1 en qimi_dx / qimi_dy (+x derecha, +y abajo).
_ql_qimi_on:
	move.l	a0,-(sp)
	clr.l	qimi_dx
	clr.l	qimi_dy
	clr.l	qimi_link
	lea	qimi_rut,a0
	move.l	a0,qimi_link+4
	lea	qimi_link,a0
	moveq	#0x1a,d0
	trap	#1
	move.b	0x1bfbe,d1
	move.l	(sp)+,a0
	rts

_ql_qimi_off:
	move.l	a0,-(sp)
	lea	qimi_link,a0
	moveq	#0x1b,d0
	trap	#1
	move.l	(sp)+,a0
	rts

! void ql_qimi_take(long *dx, long *dy): entrega las cuentas y las resta (sub.l a memoria no se parte con la interrupcion)
_ql_qimi_take:
	move.l	4(sp),a0
	move.l	qimi_dx,d0
	sub.l	d0,qimi_dx
	move.l	d0,(a0)
	move.l	8(sp),a0
	move.l	qimi_dy,d0
	sub.l	d0,qimi_dy
	move.l	d0,(a0)
	rts

qimi_rut:
	movem.l	d0/a0,-(sp)
	move.l	#0x1bfbc,a0
	move.b	(a0),d0
	btst	#2,d0
	beq	qimi_y
	btst	#4,d0
	beq	qimi_xl
	addq.l	#1,qimi_dx
	bra	qimi_y
qimi_xl:
	subq.l	#1,qimi_dx
qimi_y:
	btst	#5,d0
	beq	qimi_fin
	btst	#0,d0
	beq	qimi_yd
	subq.l	#1,qimi_dy
	bra	qimi_fin
qimi_yd:
	addq.l	#1,qimi_dy
qimi_fin:
	move.b	2(a0),d0
	movem.l	(sp)+,d0/a0
	rts

	.sect	.data
	.align	2
tick_link:
	.data4	0
	.data4	0
tick_cnt:
	.data4	0
qimi_link:
	.data4	0
	.data4	0
qimi_dx:
	.data4	0
qimi_dy:
	.data4	0

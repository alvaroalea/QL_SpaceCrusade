! game_asm.asm - iconos de accion y nieve del radar en ensamblador 68000 (as68 de XTC68). Escrito a mano.
! Referencias en C (se conservan; el test las compara): ico_mask_c / ico_paint_c / snow_c en src/app/app_gfx.c. Contrato: doc/asm/game_asm.md.
! Convencion c68: argumentos en pila de 4 bytes, se conservan d2-d7/a2-a6. Sin libc ni multiplicaciones. Solo 68000.
	.sect	.text
	.align	2
	.globl	_ico_mask_a
	.globl	_ico_paint_a
	.globl	_snow_a

! void ico_mask_a(const u8 *src, u8 *eq, long bgold)     src (paso 64) y eq: direcciones PARES.  32 filas x 2 longs.
!   Por cada long L = [g0 rb0 g1 rb1] (8 puntos): punto == bgold  <=>  verde, rojo y azul coinciden (el flash se ignora):
!       eq = ((L >> 8) & M ^ Xg) & (L & M ^ Xr) & (((L & 0x00550055) << 1) ^ Xb)        con M = 0x00AA00AA, Xk = (bit k de bgold ? 0 : M)
!   (x ^ Xk deja a 1, en las posiciones de M, los puntos cuya componente es igual a la del color buscado). Registros: d7 = M, d4/d5/d6 = Xg/Xr/Xb.
_ico_mask_a:
	movem.l	d2-d7/a2,-(sp)
	move.l	32(sp),a0		! src
	move.l	36(sp),a1		! eq
	move.l	40(sp),d0		! bgold
	move.l	#0x00AA00AA,d7
	move.l	d7,d4
	btst	#2,d0
	beq.b	mk1
	moveq	#0,d4			! verde en el color buscado: Xg = 0
mk1:	move.l	d7,d5
	btst	#1,d0
	beq.b	mk2
	moveq	#0,d5			! rojo
mk2:	move.l	d7,d6
	btst	#0,d0
	beq.b	mk3
	moveq	#0,d6			! azul
mk3:	moveq	#31,d3			! 32 filas
mk_row:	moveq	#1,d2			! 2 longs por fila
mk_lng:	move.l	(a0)+,d0
	move.l	d0,d1
	lsr.l	#8,d1
	and.l	d7,d1
	eor.l	d4,d1			! verde igual
	move.l	d0,a2			! (a2 de temporal: ahorra un registro de datos; se guarda y restaura)
	and.l	d7,d0
	eor.l	d5,d0			! rojo igual
	and.l	d0,d1
	move.l	a2,d0
	and.l	#0x00550055,d0
	add.l	d0,d0
	eor.l	d6,d0			! azul igual
	and.l	d0,d1
	move.l	d1,(a1)+
	dbra	d2,mk_lng
	lea	56(a0),a0		! siguiente fila de la tira (paso 64, ya avanzados 8)
	dbra	d3,mk_row
	movem.l	(sp)+,d2-d7/a2
	rts

! void ico_paint_a(u8 *dst, const u8 *eq, long bgnew, long inknew)     dst (paso 128) y eq: direcciones PARES.  32 filas x 2 longs.
!   out = P ^ (eq & Dr) ^ ((eq & Dg) << 8) ^ ((eq & Db) >> 1)
!   P  = (inkG << 8) | inkR | (inkB >> 1)  con inkX = (bit X de inknew ? M : 0);   DX = M si el bit X de bgnew y de inknew difieren, si no 0.
!   (donde eq = 1 sale el color bgnew, donde eq = 0 el inknew; el flash sale a 0; la basura de eq fuera de M se descarta al enmascarar)
!   d7 = P, d4 = Dr, d5 = Dg, d6 = Db
_ico_paint_a:
	movem.l	d2-d7/a2,-(sp)
	move.l	32(sp),a0		! dst
	move.l	36(sp),a1		! eq
	move.l	40(sp),d0		! bgnew
	move.l	44(sp),d1		! inknew
	moveq	#0,d7
	btst	#2,d1
	beq.b	pa1
	or.l	#0xAA00AA00,d7		! verde de la tinta (en d0 de la palabra)
pa1:	btst	#1,d1
	beq.b	pa2
	or.l	#0x00AA00AA,d7		! rojo
pa2:	btst	#0,d1
	beq.b	pa3
	or.l	#0x00550055,d7		! azul (bits pares de d1)
pa3:	eor.l	d1,d0			! bits que difieren entre fondo y tinta
	moveq	#0,d4
	btst	#1,d0
	beq.b	pa4
	move.l	#0x00AA00AA,d4		! Dr
pa4:	moveq	#0,d5
	btst	#2,d0
	beq.b	pa5
	move.l	#0x00AA00AA,d5		! Dg
pa5:	moveq	#0,d6
	btst	#0,d0
	beq.b	pa6
	move.l	#0x00AA00AA,d6		! Db
pa6:	moveq	#31,d3
pa_row:	moveq	#1,d2
pa_lng:	move.l	(a1)+,d0
	move.l	d0,d1
	and.l	d4,d1			! eq & Dr
	move.l	d0,a2
	and.l	d5,d0
	lsl.l	#8,d0			! (eq & Dg) << 8
	eor.l	d0,d1
	move.l	a2,d0
	and.l	d6,d0
	lsr.l	#1,d0			! (eq & Db) >> 1
	eor.l	d0,d1
	eor.l	d7,d1			! ^ P
	move.l	d1,(a0)+
	dbra	d2,pa_lng
	lea	120(a0),a0		! siguiente fila de pantalla (128 - 8)
	dbra	d3,pa_row
	movem.l	(sp)+,d2-d7/a2
	rts

! void snow_a(u8 *dst, const u8 *nz, long c, const u8 *tab)     dst y tab: direcciones PARES.
!   Linea n = 0..79: si ((79 - n) & 15) < c, 10 bytes de ruido nz[10n..] -> 10 longs de tab (4 bytes por byte de ruido) = 40 bytes de pantalla;
!   si no, se salta (el ruido de la linea n es siempre nz[10n..], se use o no).   d4 = (79 - n) & 15, d3 = c, d2 = contador de lineas
_snow_a:
	movem.l	d2-d4/a2,-(sp)
	move.l	20(sp),a0		! dst
	move.l	24(sp),a1		! nz
	move.l	28(sp),d3		! c
	move.l	32(sp),a2		! tab
	moveq	#15,d4
	moveq	#79,d2
sn_ln:	cmp.w	d3,d4
	bge.b	sn_skip			! (79-n)&15 >= c: linea sin nieve
	moveq	#9,d1
sn_by:	moveq	#0,d0
	move.b	(a1)+,d0
	add.w	d0,d0
	add.w	d0,d0			! *4
	move.l	0(a2,d0.w),(a0)+
	dbra	d1,sn_by
	lea	88(a0),a0		! 128 - 40
	bra.b	sn_nx
sn_skip:
	lea	10(a1),a1
	lea	128(a0),a0
sn_nx:	subq.w	#1,d4
	bpl.b	sn_ok
	moveq	#15,d4
sn_ok:	dbra	d2,sn_ln
	movem.l	(sp)+,d2-d4/a2
	rts

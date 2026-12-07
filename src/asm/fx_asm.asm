! fx_asm.asm - fuego del logotipo del titulo en ensamblador 68000 (as68 de XTC68). Escrito a mano.
! Referencias en C (se conservan; el test las compara): fx_scan_c / fx_pass_c en src/app/app_fx.c. Contrato y medidas: doc/asm/fx_asm.md.
! Convencion c68: argumentos en pila de 4 bytes, se conservan d2-d7/a2-a6. Sin libc ni multiplicaciones. Solo 68000.
	.sect	.text
	.align	2
	.globl	_fx_scan_a
	.globl	_fx_pass_a

! void fx_scan_a(const u8 *fb, u8 *ix)     fb, ix: direcciones PARES.  42 filas x 32 longs.
!   Por cada long de pantalla (g0 rb0 g1 rb1 = dos palabras de 4 puntos): punto blanco = verde & rojo & azul, y se deja como punto rojo
!       ix = ((L >> 8) & 0x00AA00AA)  &  L  &  ((L & 0x00550055) << 1)
!   verde y rojo estan en los bits impares (7,5,3,1) de g y rb; el azul en los pares de rb (se sube un bit); (L >> 8) alinea g con rb;
!   los bytes pares de ix (d0) salen a 0 porque la mascara 0x00AA00AA los pone a 0.
_fx_scan_a:
	movem.l	d2-d4,-(sp)
	move.l	16(sp),a0		! fb
	move.l	20(sp),a1		! ix
	move.l	#0x00AA00AA,d2
	move.l	#0x00550055,d3
	move.w	#1343,d4		! 42 * 32 - 1
sc_lp:	move.l	(a0)+,d0		! L
	move.l	d0,d1
	lsr.l	#8,d1
	and.l	d2,d1			! verde alineado con rojo/azul
	and.l	d0,d1			! & rojo
	and.l	d3,d0
	add.l	d0,d0			! azul subido a los bits impares
	and.l	d0,d1			! & azul
	move.l	d1,(a1)+
	dbra	d4,sc_lp
	movem.l	(sp)+,d2-d4
	rts

! void fx_pass_a(u8 *fb, const u8 *ix, const u8 *nz, long use_ix)    fb, ix, nz: direcciones PARES.
!   Para k = 1..62:  fila k-1 := ((a ^ n0) | n1) & fila k [| ix]     (a, n0, n1, fila, ix = longs; 1 long = 8 puntos del original)
!   d0 = a (encadenado de long a long; al empezar la fila = [0][tab[k>>4]][0][tab[k&15]])
!   d1/d2 = n0/n1 (el n1 de un long es el n0 del siguiente: se lee cada long de ruido una sola vez; el bucle esta desenrollado x2 y alterna d1/d2)
!   a0 = fila k (post-incremento; el destino es -128 respecto a la posicion ya incrementada: -132(a0))   a1 = ix (filas 10..51 si use_ix)
!   a2 = nz   a3 = fx_tab   d4 = use_ix   d5 = contador   d6 = k   d3 = temporal
_fx_pass_a:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),a0		! fb
	lea	128(a0),a0		! fila 1
	move.l	40(sp),a1		! ix
	move.l	44(sp),a2		! nz
	move.l	48(sp),d4		! use_ix
	lea	fx_tab,a3
	move.l	(a2)+,d1		! n0 del primer long
	moveq	#1,d6			! k
fp_row:	moveq	#0,d0
	move.w	d6,d3
	lsr.w	#4,d3
	move.b	0(a3,d3.w),d0		! tab[k>>4]
	swap	d0			! -> byte 1 del long (puntos 0..3)
	moveq	#15,d3
	and.w	d6,d3
	move.b	0(a3,d3.w),d3
	or.w	d3,d0			! tab[k&15] -> byte 3 (puntos 4..7)
	moveq	#15,d5			! 16 vueltas de 2 longs = 32
	tst.l	d4
	beq.b	fp_pl
	cmp.w	#10,d6
	blt.b	fp_pl
	cmp.w	#51,d6
	bgt.b	fp_pl
fp_ix:	move.l	(a2)+,d2		! n1
	eor.l	d1,d0
	or.l	d2,d0
	and.l	(a0)+,d0
	or.l	(a1)+,d0
	move.l	d0,-132(a0)
	move.l	(a2)+,d1		! n1 (ahora n0 = d2)
	eor.l	d2,d0
	or.l	d1,d0
	and.l	(a0)+,d0
	or.l	(a1)+,d0
	move.l	d0,-132(a0)
	dbra	d5,fp_ix
	bra.b	fp_nx
fp_pl:	move.l	(a2)+,d2
	eor.l	d1,d0
	or.l	d2,d0
	and.l	(a0)+,d0
	move.l	d0,-132(a0)
	move.l	(a2)+,d1
	eor.l	d2,d0
	or.l	d1,d0
	and.l	(a0)+,d0
	move.l	d0,-132(a0)
	dbra	d5,fp_pl
fp_nx:	addq.w	#1,d6
	cmp.w	#62,d6
	ble	fp_row
	movem.l	(sp)+,d2-d7/a2-a3
	rts

	.sect	.data
	.align	2
fx_tab:
	.data1	0x00,0x02,0x08,0x0A,0x20,0x22,0x28,0x2A,0x80,0x82,0x88,0x8A,0xA0,0xA2,0xA8,0xAA

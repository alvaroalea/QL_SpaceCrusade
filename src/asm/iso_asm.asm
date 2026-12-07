! iso_asm.asm - dibujo de la vista isometrica en ensamblador 68000 (as68 de XTC68). Escrito a mano.
! Referencias en C (se conservan; el test las compara): iso_*_c en src/app/app_isoa.c. Contrato y medidas: doc/asm/iso_asm.md.
! Convencion c68: argumentos en pila de 4 bytes, resultado en d0, se conservan d2-d7/a2-a6 (d0, d1, a0, a1 son libres). Sin libc ni multiplicaciones. Solo 68000.
! Formato de pantalla: Mode 8, 128 bytes por fila; 8 puntos = 4 bytes = 1 long.
	.sect	.text
	.align	2
	.globl	_iso_blit_a
	.globl	_iso_floor_a
	.globl	_iso_diff_a
	.globl	_iso_cpy2_a
	.globl	_iso_rowmov_a

! void iso_blit_a(u8 *d, const u8 *img, long istride, const u8 *mask, long mstride, long h, long w8, const u32 *lut)
!   d (paso 128), img, istride PARES; h >= 1, w8 >= 1 (grupos de 8 puntos). mask = 0: copia.  Con mascara: d ^= (d ^ s) & M, M = lut[byte de mascara].
!   a0 = d, a1 = img, a2 = mascara, a3 = lut.   d1 = istride - 4*w8, d4 = mstride - w8, d5 = 128 - 4*w8, d6 = contador de longs, d7 = filas.
!   El ancho (w8 - 1) se guarda en la pila (0(sp)) para recargar d6 en cada fila.
_iso_blit_a:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),a0		! d
	move.l	40(sp),a1		! img
	move.l	44(sp),d1		! istride
	move.l	48(sp),a2		! mask
	move.l	52(sp),d4		! mstride
	move.l	56(sp),d7		! h
	move.l	60(sp),d6		! w8
	move.l	64(sp),a3		! lut
	move.l	d6,d2
	lsl.l	#2,d2			! 4 * w8
	sub.l	d2,d1			! istride - 4*w8
	sub.l	d6,d4			! mstride - w8
	move.l	#128,d5
	sub.l	d2,d5			! 128 - 4*w8
	subq.w	#1,d6			! w8 - 1
	subq.w	#1,d7			! h - 1
	move.w	d6,-(sp)		! w8 - 1 (para recargar)
	move.l	a2,d0
	beq.b	ib_cp			! sin mascara: copia
ib_r:	move.w	(sp),d6
ib_l:	moveq	#0,d0
	move.b	(a2)+,d0		! byte de mascara (8 puntos)
	lsl.w	#2,d0
	move.l	0(a3,d0.w),d0		! M
	move.l	(a1)+,d2		! S
	move.l	(a0),d3			! D
	eor.l	d3,d2			! S ^ D
	and.l	d0,d2			! & M
	eor.l	d2,d3			! D ^ ((S ^ D) & M)
	move.l	d3,(a0)+
	dbra	d6,ib_l
	adda.l	d5,a0
	adda.l	d1,a1
	adda.l	d4,a2
	dbra	d7,ib_r
	bra.b	ib_x
ib_cp:	move.w	(sp),d6
ib_c:	move.l	(a1)+,(a0)+
	dbra	d6,ib_c
	adda.l	d5,a0
	adda.l	d1,a1
	dbra	d7,ib_cp
ib_x:	addq.l	#2,sp
	movem.l	(sp)+,d2-d7/a2-a3
	rts

! void iso_floor_a(u8 *dst, const u8 *src, long rows)     dst (paso 128) y src (paso 72) PARES; rows >= 1.  18 longs por fila en dos movem de 9 registros.
_iso_floor_a:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a0		! dst
	move.l	44(sp),a1		! src
	move.l	48(sp),d6		! rows
	subq.w	#1,d6
fl_r:	movem.l	(a1)+,d0-d5/a2-a4
	movem.l	d0-d5/a2-a4,(a0)
	movem.l	(a1)+,d0-d5/a2-a4
	movem.l	d0-d5/a2-a4,36(a0)
	lea	128(a0),a0
	dbra	d6,fl_r
	movem.l	(sp)+,d2-d7/a2-a4
	rts

! long iso_diff_a(const u32 *a, const u32 *b, long k0, long k1)     a, b PARES. Devuelve -1 si a[k0..k1-1] == b[k0..k1-1]; si no, (primera diferencia * 4) | ((ultima + 1) * 4) << 16.
_iso_diff_a:
	movem.l	d2-d3,-(sp)
	move.l	12(sp),a0		! a
	move.l	16(sp),a1		! b
	move.l	20(sp),d2		! k0
	move.l	24(sp),d3		! k1
	sub.l	d2,d3			! cuenta
	ble.b	df_no
	lsl.l	#2,d2
	adda.l	d2,a0
	adda.l	d2,a1
	subq.w	#1,d3
df_f:	cmpm.l	(a0)+,(a1)+
	dbne	d3,df_f
	beq.b	df_no			! se acabo la cuenta sin diferencias
	move.l	a0,d0
	sub.l	12(sp),d0
	subq.l	#4,d0			! primera diferencia (bytes)
	move.l	24(sp),d1
	lsl.l	#2,d1
	move.l	12(sp),a0
	adda.l	d1,a0			! a + 4*k1
	move.l	16(sp),a1
	adda.l	d1,a1			! b + 4*k1
df_b:	move.l	-(a0),d2
	cmp.l	-(a1),d2
	beq.b	df_b			! hay una diferencia por lo menos (la primera): termina
	move.l	a0,d1
	sub.l	12(sp),d1
	addq.l	#4,d1			! (ultima + 1) en bytes
	swap	d1
	clr.w	d1
	or.l	d1,d0
	bra.b	df_x
df_no:	moveq	#-1,d0
df_x:	movem.l	(sp)+,d2-d3
	rts

! void iso_cpy2_a(const u8 *src, u8 *d1, u8 *d2, long n)     n multiplo de 4, >= 4; direcciones PARES.
_iso_cpy2_a:
	move.l	a2,-(sp)
	move.l	8(sp),a0		! src
	move.l	12(sp),a1		! d1
	move.l	16(sp),a2		! d2
	move.l	20(sp),d1		! n
	lsr.l	#2,d1
	subq.w	#1,d1
cp_l:	move.l	(a0)+,d0
	move.l	d0,(a1)+
	move.l	d0,(a2)+
	dbra	d1,cp_l
	move.l	(sp)+,a2
	rts

! void iso_rowmov_a(u8 *d, const u8 *o, long n)     memmove: n multiplo de 4, >= 0; d y o PARES (se solapan o no).
_iso_rowmov_a:
	move.l	4(sp),a0		! d
	move.l	8(sp),a1		! o
	move.l	12(sp),d1		! n
	lsr.l	#2,d1
	beq.b	rm_x
	subq.w	#1,d1
	cmpa.l	a1,a0
	bhi.b	rm_b			! d > o: de atras adelante
rm_f:	move.l	(a1)+,(a0)+
	dbra	d1,rm_f
rm_x:	rts
rm_b:	move.l	12(sp),d0
	adda.l	d0,a0
	adda.l	d0,a1
rm_l:	move.l	-(a1),-(a0)
	dbra	d1,rm_l
	rts

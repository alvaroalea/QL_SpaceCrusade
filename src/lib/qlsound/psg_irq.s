! psg_irq.s -- gancho OPCIONAL a la interrupcion de 50 Hz del QL (as68). Version de QL_SCUMM (ql_tick_on/ql_tick_off, que viene de
! xc_tick_on de QL_XCom) con los registros guardados alrededor de los trap #1, y con proteccion contra enganchar dos veces.
!
!   void psg_irq_on(void (*fn)(void));   enlaza fn en la lista de interrupciones sincronizadas (MT.LPOLL = $1C)
!   void psg_irq_off(void);              la quita (MT.RPOLL = $1D); llamar SIEMPRE antes de que el programa desaparezca
!
! fn se llama 50 veces por segundo (60 en NTSC) en modo supervisor, con una pila propia de 2 KB y todos los registros guardados.
! Dentro de fn no se puede llamar al sistema operativo ni a la biblioteca de C (psg_tick() no lo hace). Uso tipico:
!     psg_init(d); psg_play(song, 1); psg_irq_on(psg_tick); ... psg_irq_off(); psg_stop();
! Si se llama a psg_irq_on con el gancho ya puesto solo cambia fn. Un solo gancho por programa (estado estatico).
! Convenio de c68: argumento en la pila, d0/d1/a0/a1 libres, d2-d7/a2-a6 se conservan.
	.sect	.text
	.align	2

	.extern	_psg_irq_on
_psg_irq_on:
	movem.l	d2-d7/a2-a6,-(a7)
	move.l	48(a7),pirq_fn
	tst.w	pirq_up
	bne.b	pirq_on_end
	clr.l	pirq_link
	lea	pirq_rut,a0
	move.l	a0,pirq_link+4
	lea	pirq_link,a0
	moveq	#$1c,d0
	trap	#1
	move.w	#1,pirq_up
pirq_on_end:
	movem.l	(a7)+,d2-d7/a2-a6
	rts

	.extern	_psg_irq_off
_psg_irq_off:
	movem.l	d2-d7/a2-a6,-(a7)
	tst.w	pirq_up
	beq.b	pirq_off_end
	lea	pirq_link,a0
	moveq	#$1d,d0
	trap	#1
	clr.w	pirq_up
pirq_off_end:
	movem.l	(a7)+,d2-d7/a2-a6
	rts

pirq_rut:
	movem.l	d0-d7/a0-a6,-(a7)
	move.l	a7,pirq_sp
	lea	pirq_stk,a0
	adda.l	#2048,a0
	movea.l	a0,a7
	movea.l	pirq_fn,a0
	jsr	(a0)
	movea.l	pirq_sp,a7
	movem.l	(a7)+,d0-d7/a0-a6
	rts

	.sect	.data
	.align	2
pirq_link:
	.data4	0
	.data4	0
pirq_fn:
	.data4	0
pirq_sp:
	.data4	0
pirq_up:
	.data2	0

	.sect	.bss
	.align	2
pirq_stk:
	.space	2048

	.sect	.text
	.align	2

	.section .vectors,"ax"
	.long 0xFFFD00, _boot
	.rept 26
	.long _rte
	.endr
	.long _rte, _rte, _vint, _rte
	.space 0x80, 0
	.text
	.global _boot
_boot:	move.w #0x2700,%sr
	lea _sdata,%a1
	lea _etext,%a0
	lea _edata,%a2
1:	cmpa.l %a2,%a1
	bcc.s 2f
	move.w (%a0)+,(%a1)+
	bra.s 1b
2:	lea _ebss,%a2
3:	cmpa.l %a2,%a1
	bcc.s 4f
	clr.w (%a1)+
	bra.s 3b
4:	move.w #0x0100,0xA11100
	move.w #0x0100,0xA11200
	move.w #0x2300,%sr
	jsr main
5:	bra.s 5b
_vint:	movem.l %d0-%d1/%a0-%a1,-(%sp)
	addq.w #1,vbl_count
	move.l vblank_cb,%d0
	beq.s 6f
	movea.l %d0,%a0
	jsr (%a0)
6:	movem.l (%sp)+,%d0-%d1/%a0-%a1
_rte:	rte
	.global __mulsi3,__udivsi3,__umodsi3,__divsi3,__modsi3,memcpy,memset
__mulsi3: move.w 4(%sp),%d0
	mulu.w 10(%sp),%d0
	move.w 6(%sp),%d1
	mulu.w 8(%sp),%d1
	add.w %d1,%d0
	swap %d0
	clr.w %d0
	move.w 6(%sp),%d1
	mulu.w 10(%sp),%d1
	add.l %d1,%d0
	rts
udm:	movem.l %d2-%d3,-(%sp)
	moveq #0,%d2
	moveq #31,%d3
1:	add.l %d0,%d0
	addx.l %d2,%d2
	cmp.l %d1,%d2
	bcs.s 2f
	sub.l %d1,%d2
	addq.w #1,%d0
2:	dbra %d3,1b
	move.l %d2,%d1
	movem.l (%sp)+,%d2-%d3
	rts
__udivsi3: move.l 4(%sp),%d0
	move.l 8(%sp),%d1
	bra udm
__umodsi3: move.l 4(%sp),%d0
	move.l 8(%sp),%d1
	bsr udm
	move.l %d1,%d0
	rts
__divsi3: move.l 4(%sp),%d0
	move.l 8(%sp),%d1
	move.l %d0,-(%sp)
	eor.l %d1,(%sp)
	tst.l %d0
	bpl.s 1f
	neg.l %d0
1:	tst.l %d1
	bpl.s 2f
	neg.l %d1
2:	bsr udm
	tst.l (%sp)+
	bpl.s 3f
	neg.l %d0
3:	rts
__modsi3: move.l 4(%sp),%d0
	move.l 8(%sp),%d1
	move.l %d0,-(%sp)
	bpl.s 1f
	neg.l %d0
1:	tst.l %d1
	bpl.s 2f
	neg.l %d1
2:	bsr udm
	move.l %d1,%d0
	tst.l (%sp)+
	bpl.s 3f
	neg.l %d0
3:	rts
memcpy:	movea.l 4(%sp),%a1
	movea.l 8(%sp),%a0
	move.l 12(%sp),%d0
	bra.s 2f
1:	move.b (%a0)+,(%a1)+
2:	subq.l #1,%d0
	bcc.s 1b
	move.l 4(%sp),%d0
	movea.l %d0,%a0
	rts
memset:	movea.l 4(%sp),%a0
	move.l 8(%sp),%d1
	move.l 12(%sp),%d0
	bra.s 2f
1:	move.b %d1,(%a0)+
2:	subq.l #1,%d0
	bcc.s 1b
	move.l 4(%sp),%d0
	movea.l %d0,%a0
	rts

; Sub CPU program, loaded to $6000 by the console.
	org	$6000
SubPrg:	dc.b	'MAIN-EXAMPL',0
	dc.w	$0100,0
	dc.l	0,SubEnd-SubPrg,Table-SubPrg,0
Table:	dc.w	Init-Table,Main-Table,Int2-Table,User-Table,0
Init:	clr.w	count
	rts
Main:	move.w	count,d0
	lsr.w	#2,d0
	and.w	#$00E,d0
	move.w	d0,d1
	lsl.w	#8,d1
	eor.w	#$E0E,d0
	or.w	d1,d0
	move.w	d0,$FF8020
	bra.s	Main
Int2:	addq.w	#1,count
User:	rts
count:	dc.w	0
SubEnd:

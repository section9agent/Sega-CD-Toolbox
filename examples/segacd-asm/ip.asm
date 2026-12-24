; Main CPU program. Sega CD Toolbox adds the boot block; IP_BASE is where this code lands in RAM.
	org	IP_BASE
VDPC	equ	$C00004
	move.w	#$2700,sr
	move.w	#$8174,VDPC
loop:	btst	#3,(VDPC+1)
	bne.s	loop
wait:	btst	#3,(VDPC+1)
	beq.s	wait
	move.b	#1,$A12000		; keep the sub CPU's BIOS ticking
	move.l	#$C0000000,VDPC
	move.w	$A12020,$C00000		; background colour comes from the sub CPU
	bra.s	loop

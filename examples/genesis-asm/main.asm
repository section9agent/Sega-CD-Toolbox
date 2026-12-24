; Bouncing-star demo. An ordinary Genesis cartridge program: Sega CD Toolbox rebuilds it for disc.
VDPC	equ	$C00004
VDPD	equ	$C00000
	org	0
	dc.l	$FFFE00,Start
	dcb.l	26,IntNull
	dc.l	IntNull,IntNull,VBlank,IntNull
	dcb.l	32,IntNull
	dc.b	'SEGA GENESIS    (C)DEMO 2026.DEC'
	dc.b	'BOUNCING STAR                                   '
	dc.b	'BOUNCING STAR                                   '
	dc.b	'GM 00000000-00'
	dc.w	0
	dc.b	'J               '
	dc.l	0,RomEnd-1,$FF0000,$FFFFFF
	dcb.b	64,' '
	dc.b	'U               '
	org	$200
; copy cartridge graphics to video memory with DMA
dma	macro	source,length,dest
	move.l	#(($9400+(((length)>>9)&$FF))<<16)+$9300+(((length)>>1)&$FF),VDPC
	move.l	#(($9600+(((source)>>9)&$FF))<<16)+$9500+(((source)>>1)&$FF),VDPC
	move.w	#$9700+(((source)>>17)&$7F),VDPC
	move.w	#$4000+((dest)&$3FFF),VDPC
	move.w	#$80+(((dest)&$C000)>>14),VDPC
	endm
Start:	move.w	#$2700,sr
	lea	$FF0000,a0		; clear all of RAM, like most games do
	move.w	#$3FFF,d0
.clr:	clr.l	(a0)+
	dbra	d0,.clr
	lea	VDPRegs(pc),a0
	moveq	#18,d0
	move.w	#$8000,d1
.reg:	move.b	(a0)+,d1
	move.w	d1,VDPC
	add.w	#$100,d1
	dbra	d0,.reg
	move.l	#$C0000000,VDPC
	lea	Palette(pc),a0
	moveq	#15,d0
.pal:	move.w	(a0)+,VDPD
	dbra	d0,.pal
	dma	Tiles,TilesEnd-Tiles,$20
	move.l	#$40000003,VDPC		; checker background on plane A
	move.w	#64*32-1,d0
.map:	move.w	d0,d1
	move.w	d0,d2
	lsr.w	#6,d2
	eor.w	d2,d1
	and.w	#1,d1
	addq.w	#1,d1
	move.w	d1,VDPD
	dbra	d0,.map
	move.w	#40,posx
	move.w	#30,posy
	move.w	#2,velx
	move.w	#1,vely
	move.w	#$2300,sr
.loop:	tst.b	flag
	beq.s	.loop
	clr.b	flag
	move.w	posx,d0
	add.w	velx,d0
	cmp.w	#304,d0
	bhs.s	.fx
	move.w	d0,posx
	bra.s	.dy
.fx:	neg.w	velx
.dy:	move.w	posy,d0
	add.w	vely,d0
	cmp.w	#208,d0
	bhs.s	.fy
	move.w	d0,posy
	bra.s	.loop
.fy:	neg.w	vely
	bra.s	.loop
VBlank:	movem.l	d0-d1,-(sp)
	move.l	#$70000003,VDPC		; sprite table at $F000
	move.w	posy,d0
	add.w	#128,d0
	move.w	d0,VDPD
	move.w	#$0500,VDPD
	move.w	#$8003,VDPD
	move.w	posx,d0
	add.w	#128,d0
	move.w	d0,VDPD
	st	flag
	movem.l	(sp)+,d0-d1
IntNull:	rte
VDPRegs:	dc.b	$04,$74,$30,$00,$07,$78,$00,$00,$00,$00,$FF,$00,$81,$37,$00,$02,$01,$00,$00
	even
Palette:	dc.w	$000,$402,$604,$EEE,$0EE,$08E,$04C,$000,$000,$000,$000,$000,$000,$000,$000,$000
Tiles:	dcb.l	8,$11111111
	dcb.l	8,$22222222
	dc.l	$00000003,$00000034,$00000034,$00000344,$00000344,$33333445,$34444455,$03444555
	dc.l	$00344555,$00034555,$00034555,$00345556,$00345565,$03455630,$03563000,$03300000
	dc.l	$30000000,$43000000,$43000000,$44300000,$44300000,$54433333,$55444443,$55544430
	dc.l	$55544300,$55543000,$55543000,$65554300,$56554300,$03655430,$00036530,$00000330
TilesEnd:
RomEnd:
posx	equ	$FFFF8000
posy	equ	$FFFF8002
velx	equ	$FFFF8004
vely	equ	$FFFF8006
flag	equ	$FFFF8008

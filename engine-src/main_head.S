/* Main-CPU resident program: linked at $FF1000, entered from the IP. */
	.section .header,"ax"
	.long _main_size
	bra.w start
	.global toc_patch
toc_patch: .long 0,0
	.text
start:	move.w #0x2700,%sr
	lea 0xFFFD00,%sp
	lea __bss_start,%a0
	lea _end,%a1
1:	clr.w (%a0)+
	cmpa.l %a1,%a0
	bcs.s 1b
	move.w #0x4EF9,0xFFFD06
	move.l #vint,0xFFFD08
	move.w #0x4EF9,0xFFFD0C
	move.l #hint,0xFFFD0E
	move.l #hint,%d0
	move.w %d0,0xA12006
	jmp cmain
	.balign 2
vint:	movem.l %d0-%d1/%a0-%a1,-(%sp)
	move.b #1,0xA12000		/* INT2 to the sub CPU: its CD BIOS needs this */
	addq.w #1,vticks
	tst.b music_on
	beq.s 1f
	jsr music_vint
1:	movem.l (%sp)+,%d0-%d1/%a0-%a1
	rte
hint:	tst.b music_on
	beq.s 2f
	movem.l %d0-%d1/%a0-%a1,-(%sp)
	jsr music_hint
	movem.l (%sp)+,%d0-%d1/%a0-%a1
2:	rte
/* void dma_vram(u32 src,u16 dst,u16 words) */
	.global dma_vram
dma_vram:
	movem.l %d2-%d5,-(%sp)
	move.l 20(%sp),%d0
	move.l 24(%sp),%d1
	move.l 28(%sp),%d2
	moveq #0,%d5
	move.l %d0,%d3
	swap %d3
	andi.w #0x00FC,%d3
	cmpi.w #0x0020,%d3		/* source in word RAM? */
	bne.s 1f
	moveq #1,%d5
	movea.l %d0,%a1
	addq.l #2,%d0			/* hardware quirk: word-RAM DMA lags one word */
1:	lea 0xC00004,%a0
	move.w #0x8F02,(%a0)
	move.w #0x8114,%d3
	or.w vdp_disp,%d3
	move.w %d3,(%a0)
	move.w #0x9300,%d3
	move.b %d2,%d3
	move.w %d3,(%a0)
	lsr.w #8,%d2
	move.w #0x9400,%d3
	move.b %d2,%d3
	move.w %d3,(%a0)
	lsr.l #1,%d0
	move.w #0x9500,%d3
	move.b %d0,%d3
	move.w %d3,(%a0)
	lsr.l #8,%d0
	move.w #0x9600,%d3
	move.b %d0,%d3
	move.w %d3,(%a0)
	lsr.l #8,%d0
	andi.w #0x7F,%d0
	ori.w #0x9700,%d0
	move.w %d0,(%a0)
	move.w %d1,%d3
	andi.w #0x3FFF,%d3
	ori.w #0x4000,%d3
	move.w %d3,(%a0)
	move.w %d1,%d4
	rol.w #2,%d4
	andi.w #3,%d4
	move.w %d4,%d0
	ori.w #0x80,%d0
	move.w %d0,dmatrig
	move.w dmatrig,(%a0)
	tst.w %d5
	beq.s 2f
	move.w %d3,(%a0)
	move.w %d4,(%a0)
	move.w (%a1),-4(%a0)
2:	movem.l (%sp)+,%d2-%d5
	rts
	.global copy_long
copy_long:
	movea.l 4(%sp),%a1
	movea.l 8(%sp),%a0
	move.l 12(%sp),%d0
	bra.s 2f
1:	move.l (%a0)+,(%a1)+
2:	dbra %d0,1b
	rts
	.global sr_set
sr_set:	move.w %sr,%d0
	move.w 6(%sp),%sr
	rts
	.global __mulsi3,__udivsi3,__umodsi3,memcpy,memset
__mulsi3:
	move.w 4(%sp),%d0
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
__udivsi3:
	move.l 4(%sp),%d0
	move.l 8(%sp),%d1
	bra udm
__umodsi3:
	move.l 4(%sp),%d0
	move.l 8(%sp),%d1
	bsr udm
	move.l %d1,%d0
	rts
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
	.bss
dmatrig: .ds.w 1
	.global vdp_disp,vticks
vdp_disp: .ds.w 1
vticks:	.ds.w 1

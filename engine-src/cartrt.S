/* Runtime that travels with a converted cartridge game. Position independent; sits in word RAM next to the game.
   Slots are jumped to by rewritten game code. */
	.text
	.global _start
_start:	bra.w vint			/* +0  field interrupt */
	bra.w vectors			/* +4  put the console's interrupt jumps back (games wipe memory at start) */
	bra.w vdpw			/* +8  graphics control write, word on the stack */
	bra.w vdpl			/* +12 graphics control write, long on the stack */
	bra.w music			/* +16 music command word on the stack */
	bra.w fixptr			/* +20 long on the stack: cartridge address -> where it is now */
	bra.w boot			/* +24 the disc starts the game here */
	bra.w fetch			/* +28 address, length on the stack: wakes a sleeping piece */
h_vint:	.long 0				/* +32 filled in by the converter */
h_hint:	.long 0				/* +28 */
romend:	.long 0				/* +32 */
base:	.long 0				/* +36 */
flags:	.word 0				/* +48 bit0: game uses the line interrupt */
nmap:	.word 0				/* +50 number of entries in the map */
map:	.long 0				/* +52 start, end, new place: word RAM address, or program RAM offset with bit 31 set */
ring:	.long 0,0,0			/* +56 start, end, next free */
h_entry: .long 0			/* +68 */
ring2:	.long 0,0,0			/* +72 the same for pieces that are used up at once */
	/* +84: program RAM is a set of 16 KB pages; games too big for it leave the rest on the CD */
lens:	.long 0				/* +84 list of address, length for pieces whose size is known; ends with 0 */
delta:	.long 0				/* +88 how far the last large piece was moved, for loops that look for its end */
	bra.w frame			/* +92 table address, entry offset on the stack: one picture out of a sleeping list */
frbase:	.long 0				/* +96 where the last 32 of those are kept */
frsize:	.word 0				/* +100 room for each */
frcap:	.word 0				/* +102 the largest one */
	bra.w voice			/* +104 sound command (word) on the stack */
vport:	.long 0				/* +108 where the game puts it */
nslot:	.word 32			/* +112 */
vseq:	.word 0
zbox:	.long 0				/* +116 */
	bra.w leaf			/* +120 address on the stack: a small thing that is looked at and forgotten */
lfbase:	.long 0				/* +124 where the last 32 of those are kept */
lfsize:	.word 0				/* +128 room for each */
lfcap:	.word 0				/* +130 the largest one */
vfirst:	.word 0xC0			/* +132 first sound command that is a recording */
vcount:	.word 32			/* +134 how many */
pgtab:	.space 256			/* page -> where it is now (page number in program RAM), 0 = still on the CD */
slotpg:	.space 32			/* the other way round */
slotuse: .space 64			/* when each was last used */
into:	.long 0
frtag:	.space 128
lftag:	.space 128
useclk:	.word 0
seq:	.word 0
	.balign 4
sh:	.space 64			/* +44 copies of the graphics chip registers */
half:	.word 0
cmd1:	.word 0

boot:	moveq #0,%d0			/* the console's own start-up leaves the pads set up; games take that for a press of RESET and skip their defaults */
	move.b %d0,0xA10009
	move.b %d0,0xA1000B
	move.b %d0,0xA1000D
	movea.l base(%pc),%a0		/* like the console does with a cartridge: stack first, then go */
	movea.l (%a0),%sp
	movea.l h_entry(%pc),%a0
	jmp (%a0)

vint:	addq.b #1,0xA1200E
	ori.w #0x0100,0xA12000		/* the CD side needs a tick every field; as a word, so a copy in progress keeps the bus everywhere */
	move.l %d0,-(%sp)
	move.l zbox(%pc),%d0
	movem.l (%sp)+,%d0
	beq.s 1f
	bsr.w mailbox
1:	move.l h_vint(%pc),-(%sp)
	rts

vectors: move.w %sr,-(%sp)
	move.w #0x4EF9,0xFFFD06
	pea _start(%pc)
	move.l (%sp)+,0xFFFD08
	btst #0,flags+1(%pc)
	beq.s 1f
	move.w #0x4EF9,0xFFFD0C
	move.l h_hint(%pc),0xFFFD0E
	move.w #0xFD0C,0xA12006
1:	move.w (%sp)+,%ccr
	rts

/* find: d0 = cartridge address -> a0 = map entry, or 0 */
find:	lea nmap(%pc),%a0
	move.w (%a0),%d1
	move.l map(%pc),%a0
1:	subq.w #1,%d1
	bcs.s 3f
	cmp.l (%a0),%d0
	bcs.s 2f
	cmp.l 4(%a0),%d0
	bcs.s 4f
2:	lea 16(%a0),%a0
	bra.s 1b
3:	suba.l %a0,%a0
4:	rts

fixptr:	move.w %sr,-(%sp)		/* sr, return, value */
	movem.l %d0-%d1/%a0,-(%sp)
	move.l 18(%sp),%d0
	andi.l #0xFFFFFF,%d0
	cmpi.l #0x200,%d0
	bcs.s 1f
	cmp.l romend(%pc),%d0
	bcc.s 1f
	bsr.w find
	move.l %a0,%d1
	beq.s 1f
	move.l 8(%a0),%d1
	bmi.s 1f			/* asleep: stays a cartridge address until someone reads it */
	sub.l (%a0),%d0
	add.l %d1,%d0
	move.b 18(%sp),%d1		/* keep the top byte */
	move.l %d0,18(%sp)
	move.b %d1,18(%sp)
1:	movem.l (%sp)+,%d0-%d1/%a0
	move.w (%sp)+,%ccr
	rts

fetch:	move.w %sr,-(%sp)
	move.l %a6,-(%sp)
	movea.l %sp,%a6			/* a6: saved a6, sr, return, address at 10, length at 14 */
	move.l %a6,-(%sp)
	cmpi.b #0x24,1(%sp)		/* already on our own stack (an interrupt in the middle of a fetch)? */
	bcs.s 1f
	lea pstack(%pc),%sp		/* games leave very little room on theirs */
	bra.s 2f
1:	addq.l #4,%sp
2:	movem.l %d0-%d7/%a0-%a4,-(%sp)
	move.l 10(%a6),%d0
	andi.l #0xFFFFFF,%d0		/* games like to keep a number in the unused top byte */
	move.l %d0,10(%a6)
	bsr.w find
	move.l %a0,%d1
	beq.w 9f
	move.l 8(%a0),%d2
	bmi.s 1f
	sub.l (%a0),%d0			/* it was awake all along */
	add.l %d2,%d0
	move.l %d0,10(%a6)
	bra.w 9f
1:	move.l 14(%a6),%d3		/* length (bit 31: used up at once), kept inside this sleeping stretch */
	bclr #31,%d3
	bclr #30,%d3			/* bit 30: several sizes, look this one up */
	beq.s 13f
	movea.l lens(%pc),%a1
14:	move.l (%a1)+,%d4
	beq.s 13f
	cmp.l %d4,%d0
	beq.s 15f
	addq.l #4,%a1
	bra.s 14b
15:	move.l (%a1),%d3
13:	move.l 12(%a0),%d4		/* may reach past the stretch, into a copy of what follows */
	sub.l %d0,%d4
	cmp.l %d4,%d3
	bls.s 2f
	move.l %d4,%d3
2:	addq.l #7,%d3
	andi.b #0xFC,%d3
	bclr #31,%d2
	add.l %d0,%d2
	sub.l (%a0),%d2			/* place in program RAM */
	moveq #3,%d5
	and.l %d2,%d5			/* start copying at a multiple of four */
	sub.l %d5,%d2
	move.w %sr,%d6
	ori.w #0x0700,%sr
	lea into(%pc),%a1		/* the caller knows where it wants it */
	move.l (%a1),%d1
	beq.s 17f
	clr.l (%a1)
	bra.s 18f
17:	lea ring(%pc),%a1
	btst #7,14(%a6)
	beq.s 12f
	lea ring2(%pc),%a1
12:	move.l 8(%a1),%d1
	move.l %d1,%d4
	add.l %d3,%d4
	cmp.l 4(%a1),%d4
	bls.s 3f
	move.l (%a1),%d1
	move.l %d1,%d4
	add.l %d3,%d4
3:	move.l %d4,8(%a1)
18:	move.w %d6,%sr
	movea.l %d1,%a2			/* where it goes */
	add.l %d5,%d1
	move.l 10(%a6),%d0
	andi.l #0xFFFFFF,%d0
	move.l %d1,10(%a6)
	btst #7,14(%a6)
	bne.s 16f
	sub.l %d1,%d0
	neg.l %d0
	lea delta(%pc),%a3
	move.l %d0,(%a3)
16:	bsr.w need			/* every page this piece touches must be here first */
	lea 0xA12000,%a3
	move.b 3(%a3),%d6		/* an interrupt may do this in the middle of another copy */
	move.b 1(%a3),%d7
	btst #1,%d7
	bne.s 5f
4:	bset #1,1(%a3)
	btst #1,1(%a3)
	beq.s 4b
5:	move.l %d2,%d0			/* page, bank */
	lsr.l #8,%d0
	lsr.w #6,%d0
	lea pgtab(%pc),%a4
	move.b (%a4,%d0.w),%d0
	andi.l #0xFF,%d0
	lsl.l #8,%d0
	lsl.l #6,%d0
	move.l %d2,%d1
	andi.l #0x3FFF,%d1
	move.l #0x4000,%d4
	sub.l %d1,%d4			/* left in this page */
	or.l %d0,%d1
	swap %d0
	lsr.w #1,%d0
	ror.b #2,%d0
	andi.b #0xC0,%d0
	move.b %d0,3(%a3)
	andi.l #0x1FFFF,%d1
	addi.l #0x20000,%d1
	movea.l %d1,%a4
	cmp.l %d3,%d4
	bls.s 6f
	move.l %d3,%d4
6:	add.l %d4,%d2
	sub.l %d4,%d3
	lsr.l #2,%d4
	move.w %d4,%d0
	lsr.w #3,%d4
	andi.w #7,%d0
	bra.s 8f
7:	move.l (%a4)+,(%a2)+
8:	dbra %d0,7b
	bra.s 11f
10:	.rept 8
	move.l (%a4)+,(%a2)+
	.endr
11:	dbra %d4,10b
	tst.l %d3
	bne.s 5b
	andi.b #0xC0,%d6
	move.b %d6,3(%a3)
	btst #1,%d7
	bne.s 9f
	bclr #1,1(%a3)
9:	movem.l (%sp)+,%d0-%d7/%a0-%a4
	movea.l %a6,%sp
	movea.l (%sp)+,%a6
	move.w (%sp)+,%ccr
	rts

/* frame: a list of 16-bit offsets followed by small pictures, all of it asleep. Return, entry offset (word), list address (long)
   on the stack; both come back so that  lea (list,offset),An  finds the picture. The last 32 stay in memory: most repeat. */
frame:	movem.l %d0-%d4/%a0-%a2,-(%sp)
	move.l 38(%sp),%d1
	andi.l #0xFFFFFF,%d1
	move.w 36(%sp),%d0
	ext.l %d0
	add.l %d1,%d0
	cmpi.l #0x200000,%d1
	bcc.s 5f
	move.l %d0,%d2
	lsr.l #1,%d2
	move.l %d2,%d3
	lsr.l #5,%d3
	add.w %d3,%d2
	andi.w #31,%d2
	move.w %d2,%d3
	lsl.w #2,%d3
	lea frtag(%pc),%a0
	mulu.w frsize(%pc),%d2
	movea.l frbase(%pc),%a1
	adda.l %d2,%a1
	cmp.l (%a0,%d3.w),%d0
	bne.s 2f
1:	move.w (%a1),%d4
	move.w 2(%a1),%d2
	lea (%a1,%d2.w),%a2
	move.w %d4,36(%sp)
	ext.l %d4
	suba.l %d4,%a2
	move.l %a2,38(%sp)
	movem.l (%sp)+,%d0-%d4/%a0-%a2
	rts
5:	movea.l %d0,%a0			/* this list is awake */
	move.w (%a0),36(%sp)
	movem.l (%sp)+,%d0-%d4/%a0-%a2
	rts
2:	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	clr.l (%a0,%d3.w)
	move.l #0x80000004,-(%sp)
	move.l %d0,-(%sp)
	bsr.w fetch
	movea.l (%sp)+,%a2
	addq.l #4,%sp
	move.w (%a2),%d4
	moveq #0,%d2
	move.w 2(%a2),%d2		/* the next one starts where this one ends, normally */
	sub.w %d4,%d2
	bls.s 3f
	cmp.w frcap(%pc),%d2
	bls.s 4f
3:	move.w frcap(%pc),%d2
4:	bset #31,%d2
	move.l %d2,-(%sp)
	move.w %d4,%d2
	ext.l %d2
	add.l %d1,%d2
	move.l %d2,-(%sp)
	lea into(%pc),%a2
	move.l %a1,(%a2)
	addq.l #4,(%a2)
	bsr.w fetch
	move.l (%sp)+,%d2
	addq.l #4,%sp
	sub.l %a1,%d2
	cmpi.l #0x1000,%d2
	bcc.s 6f
	move.w %d4,(%a1)
	move.w %d2,2(%a1)
	move.l %d0,(%a0,%d3.w)
	move.w (%sp)+,%sr
	bra.w 1b
6:	add.l %a1,%d2			/* this one was awake: nothing to keep */
	lea into(%pc),%a2
	clr.l (%a2)
	move.w (%sp)+,%sr
	move.w %d4,36(%sp)
	ext.l %d4
	sub.l %d4,%d2
	move.l %d2,38(%sp)
	movem.l (%sp)+,%d0-%d4/%a0-%a2
	rts

/* leaf: address (long) on the stack, replaced by where a copy is. The last 32 stay in memory */
leaf:	movem.l %d0-%d3/%a0-%a2,-(%sp)
	move.l 32(%sp),%d1
	andi.l #0xFFFFFF,%d1
	cmpi.l #0x200000,%d1
	bcc.s 3f
	move.l %d1,%d2
	lsr.l #1,%d2
	move.l %d2,%d3
	lsr.l #5,%d3
	eor.w %d3,%d2
	andi.w #31,%d2
	move.w %d2,%d3
	lsl.w #2,%d3
	lea lftag(%pc),%a0
	mulu.w lfsize(%pc),%d2
	movea.l lfbase(%pc),%a1
	adda.l %d2,%a1
	cmp.l (%a0,%d3.w),%d1
	bne.s 2f
1:	moveq #0,%d2
	move.w (%a1),%d2
	add.l %a1,%d2
	move.l %d2,32(%sp)
3:	movem.l (%sp)+,%d0-%d3/%a0-%a2
	rts
2:	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	clr.l (%a0,%d3.w)
	moveq #0,%d2
	move.w lfcap(%pc),%d2
	bset #31,%d2
	move.l %d2,-(%sp)
	move.l %d1,-(%sp)
	lea into(%pc),%a2
	move.l %a1,(%a2)
	addq.l #4,(%a2)
	bsr.w fetch
	move.l (%sp)+,%d2
	addq.l #4,%sp
	clr.l (%a2)
	sub.l %a1,%d2
	cmpi.l #0x1000,%d2
	bcc.s 4f
	move.w %d2,(%a1)
	move.l %d1,(%a0,%d3.w)
	move.w (%sp)+,%sr
	bra.s 1b
4:	add.l %a1,%d2			/* it was awake */
	move.w (%sp)+,%sr
	move.l %d2,32(%sp)
	bra.s 3b

/* voice: sound commands $C0-$DF are recordings; the CD side plays them. The rest goes to the sound processor as always */
/* the sound processor asks for a recording by leaving its number in a spare byte of its memory */
mailbox: movem.l %d0-%d1/%a0-%a1,-(%sp)
	movea.l zbox(%pc),%a0
	lea 0xA11100,%a1
	move.w (%a1),%d1
	btst #8,%d1			/* 0: somebody had already stopped it */
	beq.s 2f
	move.w #0x100,(%a1)
	moveq #100,%d0
1:	btst #0,(%a1)
	dbeq %d0,1b
	beq.s 2f
	moveq #0,%d0			/* it is being held in reset: next time */
	bra.s 3f
2:	moveq #0,%d0
	move.b (%a0),%d0
	beq.s 3f
	clr.b (%a0)
3:	btst #8,%d1
	beq.s 4f
	move.w #0,(%a1)
4:	tst.b %d0
	beq.s 5f
	move.w %d0,-(%sp)
	bsr.s voice
	addq.l #2,%sp
5:	movem.l (%sp)+,%d0-%d1/%a0-%a1
	rts

voice:	movem.l %d0/%a0,-(%sp)
	move.w 12(%sp),%d0
	andi.w #0xFF,%d0
	sub.w vfirst(%pc),%d0
	cmp.w vcount(%pc),%d0
	bcc.s 1f
	lea vseq(%pc),%a0
	addq.b #1,(%a0)
	move.b %d0,1(%a0)
	move.w (%a0),0xA12016
	bra.s 2f
1:	move.w 12(%sp),%d0
	movea.l vport(%pc),%a0
	move.b %d0,(%a0)
2:	movem.l (%sp)+,%d0/%a0
	rts

/* need: d2 = place, d3 = length in the sleeping half. Loads what is missing from the CD; the music makes room for that. */
need:	movem.l %d0-%d7/%a0-%a4,-(%sp)
	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	move.l %d2,%d5
	add.l %d3,%d5
	subq.l #1,%d5
	moveq #14,%d0
	lsr.l %d0,%d2			/* first page */
	lsr.l %d0,%d5			/* last page */
	lea pgtab(%pc),%a0
	lea slotpg(%pc),%a1
	lea slotuse(%pc),%a2
	lea useclk(%pc),%a4
	addq.w #1,(%a4)
	bcc.s 1f
	moveq #15,%d0			/* the clock went round: everybody starts again */
	movea.l %a2,%a3
2:	clr.l (%a3)+
	dbra %d0,2b
	move.w #1,(%a4)
1:	moveq #0,%d4
	move.b (%a0,%d2.w),%d4
	bne.s 5f
	moveq #-1,%d1			/* throw out the one nobody used for longest */
	moveq #2,%d0
3:	move.w %d0,%d6
	add.w %d6,%d6
	cmp.w (%a2,%d6.w),%d1
	bls.s 4f
	move.w (%a2,%d6.w),%d1
	move.w %d0,%d4
4:	addq.w #1,%d0
	cmp.w nslot(%pc),%d0
	bcs.s 3b
	moveq #0,%d0
	move.b (%a1,%d4.w),%d0
	clr.b (%a0,%d0.w)
	move.b %d2,(%a1,%d4.w)
	move.b %d4,(%a0,%d2.w)
	bsr.s load
5:	add.w %d4,%d4
	move.w (%a4),(%a2,%d4.w)
	addq.w #1,%d2
	cmp.w %d5,%d2
	bls.s 1b
	move.w (%sp)+,%sr
	movem.l (%sp)+,%d0-%d7/%a0-%a4
	rts

/* load: page d2 into slot d4. The CD side needs its tick every field, and the bus back if we were holding it */
load:	lea 0xA12000,%a3
	move.w 2(%a3),%d6
	move.b 1(%a3),%d7
	bclr #1,1(%a3)
	move.w %d2,0x18(%a3)
	move.w %d4,0x1A(%a3)
	lea seq(%pc),%a3
	addq.w #1,(%a3)
	bne.s 1f
	addq.w #1,(%a3)
1:	move.w (%a3),%d0
	lea 0xA12000,%a3
	move.w %d0,0x1C(%a3)
2:	move.b 0xC00008,%d1		/* line counter: one tick each time it passes the bottom of the picture */
	cmpi.b #0xE0,%d1
	bcc.s 4f
3:	cmp.w 0x28(%a3),%d0
	beq.s 5f
	move.b 0xC00008,%d1
	cmpi.b #0xE0,%d1
	bcs.s 3b
	addq.b #1,0xE(%a3)
	ori.w #0x0100,(%a3)
4:	cmp.w 0x28(%a3),%d0
	beq.s 5f
	move.b 0xC00008,%d1
	cmpi.b #0xE0,%d1
	bcc.s 4b
	bra.s 3b
5:	btst #1,%d7
	beq.s 7f
6:	bset #1,1(%a3)
	btst #1,1(%a3)
	beq.s 6b
7:	move.b %d6,3(%a3)
	rts

music:	move.w %sr,-(%sp)		/* value at 6 */
	movem.l %d0-%d1/%a0,-(%sp)
	lea 0xA12000,%a0
	move.w #0x2000,%d1
1:	tst.b 0x20(%a0)
	beq.s 2f
	dbra %d1,1b
2:	move.w 18(%sp),0x10(%a0)
	addq.b #1,0x1F(%a0)
	movem.l (%sp)+,%d0-%d1/%a0
	move.w (%sp)+,%ccr
	rts

/* both run on their own little stack with interrupts off; games leave very little room on theirs */
	.macro enter
	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	move.l %a6,-(%sp)
	movea.l %sp,%a6			/* a6: saved a6, sr, return, value at 10 */
	lea vstack(%pc),%sp
	movem.l %d0-%d5/%a0-%a2,-(%sp)
	lea 0xC00004,%a0
	.endm
	.macro leave
	movem.l (%sp)+,%d0-%d5/%a0-%a2
	movea.l %a6,%sp
	movea.l (%sp)+,%a6
	move.w (%sp)+,%sr
	rts
	.endm
vdpl:	enter
	move.w 10(%a6),%d0
	bsr.s one
	move.w 12(%a6),%d0
	bsr.s one
	leave
vdpw:	enter
	move.w 10(%a6),%d0
	bsr.s one
	leave
one:	lea half(%pc),%a1
	tst.w (%a1)
	bne.s second
	move.w %d0,%d1
	andi.w #0xC000,%d1
	cmpi.w #0x8000,%d1
	bne.s first
	move.w %d0,%d1			/* register write */
	lsr.w #7,%d1
	andi.w #0x3E,%d1
	lea sh(%pc),%a2
	move.w %d0,(%a2,%d1.w)
	move.w %d0,(%a0)
	rts
first:	move.w #1,(%a1)
	move.w %d0,2(%a1)		/* held back: the chip takes both halves together */
	rts
second:	clr.w (%a1)
	btst #7,%d0
	beq.w plain
	lea sh+42(%pc),%a2		/* registers 21 22 23 */
	move.w 4(%a2),%d1
	btst #7,%d1
	bne.w plain
	moveq #0,%d2
	move.b %d1,%d2
	swap %d2
	move.b 3(%a2),%d2
	lsl.w #8,%d2
	move.b 1(%a2),%d2
	add.l %d2,%d2			/* source address */
	cmp.l romend(%pc),%d2
	bcc.s 5f
	bsr.w words
	move.l %d3,%d1
	add.l %d1,%d1
	move.l ring2+4(%pc),%d4
	sub.l ring2(%pc),%d4
	lsr.l #1,%d4
	cmp.l %d4,%d1
	bcc.s 4f
	bset #31,%d1
4:	move.l %d1,-(%sp)
	move.l %d2,-(%sp)
	bsr.w fetch
	move.l (%sp)+,%d2
	addq.l #4,%sp
5:	cmpi.l #0x200000,%d2
	bcs.w plain
	cmpi.l #0x240000,%d2
	bcc.w plain
	bsr.w words
6:	move.l %d2,%d4			/* the chip cannot copy across a 128 KB line: do that in two goes */
	andi.l #0x1FFFF,%d4
	neg.l %d4
	addi.l #0x20000,%d4
	lsr.l #1,%d4
	cmp.l %d3,%d4
	bls.s 7f
	move.l %d3,%d4
7:	sub.l %d4,%d3
	movea.l %d2,%a1
	move.w #0x9300,%d1
	move.b %d4,%d1
	move.w %d1,(%a0)
	move.w %d4,%d1
	lsr.w #8,%d1
	ori.w #0x9400,%d1
	move.w %d1,(%a0)
	move.l %d2,%d5
	addq.l #2,%d5			/* copies out of word RAM arrive one word late on the real console */
	lsr.l #1,%d5
	move.w #0x9500,%d1
	move.b %d5,%d1
	move.w %d1,(%a0)
	lsr.l #8,%d5
	move.w #0x9600,%d1
	move.b %d5,%d1
	move.w %d1,(%a0)
	lsr.w #8,%d5
	move.w #0x9700,%d1
	move.b %d5,%d1
	move.w %d1,(%a0)
	move.w cmd1(%pc),(%a0)
	move.w %d0,-(%sp)
	move.w (%sp),(%a0)		/* start it, from main memory as the manual asks */
	move.w cmd1(%pc),(%a0)
	move.w (%sp)+,%d0
	move.w %d0,%d1
	andi.w #0xFF7F,%d1
	move.w %d1,(%a0)
	move.w (%a1),-4(%a0)		/* first word by hand */
	tst.l %d3
	beq.s 9f
	add.l %d4,%d2			/* the rest: move on in both places */
	add.l %d4,%d2
	moveq #0,%d1
	move.b sh+31(%pc),%d1
	mulu.w %d1,%d4
	lea cmd1(%pc),%a2
	move.w (%a2),%d1
	andi.w #0x3FFF,%d1
	move.w %d0,%d5
	ror.w #2,%d5
	andi.w #0xC000,%d5
	or.w %d5,%d1
	add.w %d4,%d1
	move.w %d1,%d5
	andi.w #0x3FFF,%d1
	andi.w #0xC000,(%a2)
	or.w %d1,(%a2)
	rol.w #2,%d5
	andi.w #3,%d5
	andi.w #0xFFFC,%d0
	or.w %d5,%d0
	bra.w 6b
9:	rts
words:	moveq #0,%d3			/* length registers 19, 20 */
	move.w sh+40(%pc),%d3
	lsl.w #8,%d3
	move.b sh+39(%pc),%d3
	tst.w %d3
	bne.s 1f
	move.l #0x10000,%d3
1:	rts
plain:	move.w cmd1(%pc),(%a0)
	move.w %d0,(%a0)
	rts
	.balign 4
	.space 640
pstack:
	.space 200
vstack:
rt_end:

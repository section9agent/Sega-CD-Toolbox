/* Boots a Genesis program that was rebuilt to run from word RAM at $200000. */
	.text
	.global _start
_start:	move.w #0x2700,%sr
	lea 0xFFFD00,%sp
	lea 0xC00004,%a5
	move.w (%a5),%d0
5:	bset #1,0xA12003		/* give word RAM to the sub CPU so it can load the program */
	btst #1,0xA12003
	beq.s 5b
	move.w #0x8174,(%a5)
1:	btst #3,1(%a5)
	bne.s 1b
2:	btst #3,1(%a5)
	beq.s 2b
	move.b #1,0xA12000
	btst #0,0xA12003		/* RET: word RAM is ours */
	beq.s 1b
	tst.w 0xA12022
	beq.s 1b
	move.w #0x8104,(%a5)
	move.w #0x8F02,(%a5)
	move.l #0x40000000,(%a5)	/* clear VRAM like a cold cartridge boot */
	move.w #0x7FFF,%d0
3:	move.w #0,-4(%a5)
	dbra %d0,3b
	lea 0x200000,%a0
	move.l (%a0),%d0
	move.l %d0,%d1
	subq.l #1,%d1
	andi.l #0xFFFF,%d1
	cmpi.l #0xFD00,%d1
	bcs.s 4f
	move.l #0xFFFD00,%d0		/* keep the stack below the console's jump table */
4:	movea.l %d0,%sp
	move.w #0x4EF9,0xFFFD06
	move.l 0x78(%a0),0xFFFD08
	move.w #0x4EF9,0xFFFD0C
	move.l 0x70(%a0),0xFFFD0E
	move.w #0xFD0C,0xA12006
	movea.l 4(%a0),%a0
	jmp (%a0)

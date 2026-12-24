/* Initial program: runs after the console's licence screen, waits for the sub CPU to load MAIN.BIN. */
	.text
	.global _start
_start:	move.w #0x2700,%sr
	lea 0xFFFD00,%sp
	lea 0xC00004,%a5
	move.w (%a5),%d0
	move.w #0x8174,(%a5)		/* display + vint so the vblank flag runs; interrupts stay masked */
	move.w #0x0100,0xA11100		/* hold the Z80 so we can own the FM chip */
	move.w #0x0100,0xA11200
	clr.w 0xA12010
	clr.w 0xA1201E
1:	btst #3,1(%a5)
	bne.s 1b
2:	btst #3,1(%a5)
	beq.s 2b
	move.b #1,0xA12000
	tst.w 0xA12022
	beq.s 1b
	lea 0x208000,%a0
	lea 0xFF1000,%a1
	move.l (%a0),%d0
	addq.l #3,%d0
	lsr.l #2,%d0
	bra.s 4f
3:	move.l (%a0)+,(%a1)+
4:	dbra %d0,3b
	move.w 0xA12022,0xA1201E	/* give the bank back */
	jmp 0xFF1004

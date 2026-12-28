/* Sub-CPU program header + BIOS glue. Lives in the disc's system area, loaded by the console to $6000. */
	.section .header,"ax"
sp_header:
	.ascii "MAIN-SCDTB"
	.byte 0,0
	.word 0x0100,0
	.long 0
	.long _sp_size
	.long sp_jmp-sp_header
	.long 0
sp_jmp:	.word sp_init-sp_jmp, sp_main-sp_jmp, sp_int2-sp_jmp, sp_user-sp_jmp, 0
	.balign 4
	.global patch
patch:	.ascii "SCDT"			/* patched by the disc builder */
	.long 0,0,0,0
	.text
sp_init:
	lea __bss_start,%a0
	lea _end,%a1
1:	clr.w (%a0)+
	cmpa.l %a1,%a0
	bcs.s 1b
	rts
sp_main:
	jmp submain
sp_int2:
#ifdef CART
	move.l %d0,-(%sp)		/* count what the game's side counted: some machines raise this interrupt for other reasons as well */
	move.b 0xFF800E,%d0
	or.b lastf,%d0
	bne.s 1f
	addq.w #1,ticks			/* the game is not running yet */
	bra.s 2f
1:	move.b 0xFF800E,%d0
	sub.b lastf,%d0
	add.b %d0,lastf
	andi.w #0xFF,%d0
	add.w %d0,ticks
2:	move.l (%sp)+,%d0
#else
	addq.w #1,ticks
#endif
sp_user:
	rts

	.set BIOS,0x5F22
/* int bios(int fn, const void *a0)  returns carry (0/1) */
	.global bios
bios:	movem.l %d2-%d7/%a2-%a6,-(%sp)
	move.l 48(%sp),%d0
	movea.l 52(%sp),%a0
	moveq #0,%d1
	jsr BIOS
	movem.l (%sp)+,%d2-%d7/%a2-%a6
	bcs.s 1f
	moveq #0,%d0
	rts
1:	moveq #1,%d0
	rts
/* int cdc_read(u32 *hdr) : CDCREAD, stores header; returns carry */
	.global cdc_read
cdc_read:
	movem.l %d2-%d7/%a2-%a6,-(%sp)
	move.w #0x8B,%d0
	jsr BIOS
	movem.l (%sp)+,%d2-%d7/%a2-%a6
	bcs.s 1b
	movea.l 4(%sp),%a0
	move.l %d0,(%a0)
	moveq #0,%d0
	rts
/* int cdc_trn(void *dst, u32 *hdr) */
	.global cdc_trn
cdc_trn:
	movem.l %d2-%d7/%a2-%a6,-(%sp)
	movea.l 48(%sp),%a0
	movea.l 52(%sp),%a1
	move.w #0x8C,%d0
	jsr BIOS
	movem.l (%sp)+,%d2-%d7/%a2-%a6
	bcs.s 1b
	moveq #0,%d0
	rts
/* u16 bios_status(void): first word of CDBSTAT */
	.global bios_status
bios_status:
	movem.l %d2-%d7/%a2-%a6,-(%sp)
	move.w #0x81,%d0
	jsr BIOS
	moveq #0,%d0
	move.w (%a0),%d0
	movem.l (%sp)+,%d2-%d7/%a2-%a6
	rts

/* void copy_long(void *dst,const void *src,u32 longs) */
	.global copy_long
copy_long:
	movea.l 4(%sp),%a1
	movea.l 8(%sp),%a0
	move.l 12(%sp),%d0
	move.w %d0,%d1
	andi.w #7,%d1
	lsr.l #3,%d0
	bra.s 2f
1:	.rept 8
	move.l (%a0)+,(%a1)+
	.endr
2:	dbra %d0,1b
	bra.s 4f
3:	move.l (%a0)+,(%a1)+
4:	dbra %d1,3b
	rts

/* void pcm_copy(u8 *odd_dst,const u8 *src,u16 groups_of_4) */
	.global pcm_copy
pcm_copy:
	movea.l 4(%sp),%a1
	movea.l 8(%sp),%a0
	move.l 12(%sp),%d1
	bra.s 2f
1:	move.l (%a0)+,%d0
	movep.l %d0,0(%a1)
	addq.l #8,%a1
2:	dbra %d1,1b
	rts

/* const u8 *decode_row(u8 *dst,const u8 *src,const u8 *attr,u16 tiles)
   12-byte tiles: two 4-line halves of {cc left, cc right, 4 mask bytes}; attr nibble bit2 = raw 32-byte tile. */
	.global decode_row
decode_row:
	movem.l %d2-%d7/%a2-%a5,-(%sp)
	movea.l 44(%sp),%a1
	movea.l 48(%sp),%a0
	movea.l 52(%sp),%a5
	move.l 56(%sp),%d7
	lea tab_mask,%a2
	lea tab_xor,%a3
	lea tab_b,%a4
	moveq #0,%d6
	moveq #0,%d5		/* nibble toggle */
	bra .Lnext
.Ltile:
	tst.b %d5
	bne.s 1f
	move.b (%a5)+,%d4
	moveq #1,%d5
	btst #6,%d4
	bra.s 2f
1:	moveq #0,%d5
	btst #2,%d4
2:	bne .Lraw
	.rept 2
	moveq #0,%d3
	move.b (%a0)+,%d3
	add.w %d3,%d3
	move.w (%a3,%d3.w),%d1
	move.w (%a4,%d3.w),%d2
	swap %d1
	swap %d2
	moveq #0,%d3
	move.b (%a0)+,%d3
	add.w %d3,%d3
	move.w (%a3,%d3.w),%d1
	move.w (%a4,%d3.w),%d2
	.rept 4
	moveq #0,%d0
	move.b (%a0)+,%d0
	add.w %d0,%d0
	add.w %d0,%d0
	move.l (%a2,%d0.w),%d0
	and.l %d1,%d0
	eor.l %d2,%d0
	move.l %d0,(%a1)+
	.endr
	.endr
.Lnext:	dbra %d7,.Ltile
	move.l %a0,%d0
	movem.l (%sp)+,%d2-%d7/%a2-%a5
	movea.l %d0,%a0
	rts
.Lraw:	.rept 8
	move.l (%a0)+,(%a1)+
	.endr
	bra.s .Lnext

/* minimal 68000-safe math helpers for gcc */
	.global __mulsi3,__udivsi3,__umodsi3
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
udm:	/* d0/d1 -> d0 quot, d1 rem */
	movem.l %d2-%d3,-(%sp)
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
	bsr udm
	rts
__umodsi3:
	move.l 4(%sp),%d0
	move.l 8(%sp),%d1
	bsr udm
	move.l %d1,%d0
	rts
	.global memcpy,memset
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
#ifdef CART
	.align 2
lastf:	.word 0
#endif

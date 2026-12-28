! Start-up and interrupts for both SH-2s
	.section .text.start,"ax"
	.global _vec_m,_vec_s,_start_m,_start_s
	.align 2
_vec_m:	.long _start_m,_stack_m,_start_m,_stack_m
	.rept 60
	.long bad
	.endr
	.long bad,bad,bad,irq_pwm_m,irq_cmd_m,irq_h,irq_v_m,irq_vres
	.rept 8
	.long bad
	.endr
_vec_s:	.long _start_s,_stack_s,_start_s,_stack_s
	.rept 60
	.long bad
	.endr
	.long bad,bad,bad,irq_pwm_s,irq_cmd_s,irq_h,irq_v_s,irq_vres
	.rept 8
	.long bad
	.endr
	.align 2
_start_m:
	mov.l 1f,r15
	mov.l 2f,r0
	ldc r0,gbr
	mov.l 3f,r0
	ldc r0,vbr
	mov.l 4f,r0
	jmp @r0
	nop
	.align 2
1:	.long _stack_m
2:	.long 0x20004000
3:	.long _vec_m
4:	.long _master
_start_s:
	mov.l 1f,r15
	mov.l 2f,r0
	ldc r0,gbr
	mov.l 3f,r0
	ldc r0,vbr
	mov.l 4f,r0
	jmp @r0
	nop
	.align 2
1:	.long _stack_s
2:	.long 0x20004000
3:	.long _vec_s
4:	.long _slave
bad:	bra bad
	nop
	.macro IRQ name,fn
	.align 2
\name:	mov.l r0,@-r15
	mov.l r1,@-r15
	mov.l r2,@-r15
	mov.l r3,@-r15
	mov.l r4,@-r15
	mov.l r5,@-r15
	mov.l r6,@-r15
	mov.l r7,@-r15
	sts.l pr,@-r15
	sts.l mach,@-r15
	sts.l macl,@-r15
	mov.l 9f,r0
	jsr @r0
	nop
	lds.l @r15+,macl
	lds.l @r15+,mach
	lds.l @r15+,pr
	mov.l @r15+,r7
	mov.l @r15+,r6
	mov.l @r15+,r5
	mov.l @r15+,r4
	mov.l @r15+,r3
	mov.l @r15+,r2
	mov.l @r15+,r1
	mov.l @r15+,r0
	rte
	nop
	.align 2
9:	.long \fn
	.endm
	IRQ irq_cmd_m,_on_cmd
	IRQ irq_v_m,_on_vint_m
	IRQ irq_pwm_s,_on_pwm
	IRQ irq_v_s,_on_vint_s
	IRQ irq_cmd_s,_on_cmd_s
	IRQ irq_pwm_m,_on_pwm_m
	IRQ irq_h,_on_hint
	IRQ irq_vres,_on_vres
	.global _set_sr
	.align 2
_set_sr: ldc r4,sr
	rts
	nop
! copy r6 longs from r5 to r4 (16 byte groups, count in groups)
	.global _copy16
	.align 2
_copy16:
1:	mov.l @r5+,r0
	mov.l @r5+,r1
	mov.l @r5+,r2
	mov.l @r5+,r3
	mov.l r0,@r4
	mov.l r1,@(4,r4)
	mov.l r2,@(8,r4)
	mov.l r3,@(12,r4)
	dt r6
	bf/s 1b
	add #16,r4
	rts
	nop
! put 320 bytes at r5 on screen line r4
	.global _put320
	.align 2
_put320: mov #10,r6
1:	mov.l @r5+,r0
	mov.l @r5+,r1
	mov.l @r5+,r2
	mov.l @r5+,r3
	mov.l r0,@r4
	mov.l r1,@(4,r4)
	mov.l r2,@(8,r4)
	mov.l r3,@(12,r4)
	mov.l @r5+,r0
	mov.l @r5+,r1
	mov.l @r5+,r2
	mov.l @r5+,r3
	mov.l r0,@(16,r4)
	mov.l r1,@(20,r4)
	mov.l r2,@(24,r4)
	mov.l r3,@(28,r4)
	dt r6
	bf/s 1b
	add #32,r4
	rts
	nop

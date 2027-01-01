@ Fast.s
@
@ This file is part of "Stunt Car Racer in C".
@
@ This project recreates the Commodore Amiga version of the racing game
@ "Stunt Car Racer" in portable C code. It is free software provided without
@ warranty in the interests of education and software preservation.
@
@ The original game and design is copyright (c) 1989 Geoff Crammond.
@ The recreated version is copyright (c) 2026-2027 David Thomas.

@ The game's inner loops for the ARM2, in place of Engine/Fast.c, and unsigned
@ division. Fast.h says what each routine does.
@
@ Safe in 26-bit modes: no MRS, MSR, BX or halfword instructions.

	.arch	armv2
	.text

	.equ	ROW_BYTES, 160
	.equ	VIEW_WIDTH, 256

@ Fill from pixel r6 up to pixel r7 of the row at r0. r3, r11, r12 and lr hold
@ the colour. Corrupts r6 to r10. Goes to the next SPAN_WORD if both ends are in
@ one word.
	.macro	SPAN
	mov	r8, r6, lsr #3
	add	r8, r0, r8, lsl #2	@ word with the left end
	mov	r9, r7, lsr #3
	add	r9, r0, r9, lsl #2	@ word with the right end
	and	r7, r7, #7
	cmp	r8, r9
	beq	2f
	ands	r6, r6, #7
	beq	1f
	ldr	r10, [r8]		@ keep r6 pixels of the first word
	rsb	r6, r6, #8
	mov	r6, r6, lsl #2
	eor	r10, r10, r3
	mov	r10, r10, lsl r6
	eor	r10, r3, r10, lsr r6
	str	r10, [r8], #4
1:	sub	r10, r9, r8		@ whole words, in bytes
	movs	r6, r10, lsl #29
	strmi	r3, [r8], #4
	stmcsia	r8!, {r3, r11}
	bic	r10, r10, #15
	rsb	r10, r10, #ROW_BYTES
	add	pc, pc, r10, lsr #2
	nop
	.rept	ROW_BYTES / 16
	stmia	r8!, {r3, r11, r12, lr}
	.endr
	cmp	r7, #0
	beq	3f
	ldr	r10, [r8]		@ change r7 pixels of the last word
	mov	r7, r7, lsl #2
	eor	r10, r10, r3
	mov	r10, r10, lsr r7
	eor	r10, r3, r10, lsl r7
	str	r10, [r8]
3:
	.endm

	.macro	SPAN_WORD
2:	and	r6, r6, #7
	mov	r6, r6, lsl #2
	mov	r7, r7, lsl #2
	mvn	r10, #0
	mov	r9, r10, lsl r6
	bic	r9, r9, r10, lsl r7
	ldr	r10, [r8]
	eor	r6, r10, r3
	and	r6, r6, r9
	eor	r10, r10, r6
	str	r10, [r8]
	.endm

@ void fill_span(u32 *row, int left, int right, u32 colour)
	.global	fill_span
fill_span:
	stmfd	sp!, {r6-r12, lr}
	mov	r6, r1
	mov	r7, r2
	mov	r11, r3
	mov	r12, r3
	mov	lr, r3
	SPAN
	ldmfd	sp!, {r6-r12, pc}
	SPAN_WORD
	ldmfd	sp!, {r6-r12, pc}

@ void fill_block(u32 *row, int rows, u32 colour)
	.global	fill_block
fill_block:
	subs	r1, r1, #1
	movmi	pc, lr
	stmfd	sp!, {r4-r9, lr}
	mov	r3, r2
	mov	r4, r2
	mov	r5, r2
	mov	r6, r2
	mov	r7, r2
	mov	r8, r2
	mov	r9, r2
block_row:
	.rept	VIEW_WIDTH / 64
	stmia	r0!, {r2-r9}
	.endr
	add	r0, r0, #ROW_BYTES - VIEW_WIDTH / 2
	subs	r1, r1, #1
	bpl	block_row
	ldmfd	sp!, {r4-r9, pc}

@ int fill_sides(u32 *row, const int **sides, int rows, u32 colour)
	.global	fill_sides
fill_sides:
	stmfd	sp!, {r1, r2, r4-r12, lr}
	ldmia	r1, {r4, r5}
	mov	r11, r3
	mov	r12, r3
	mov	lr, r3
	b	fill_row
fill_some:
	SPAN
fill_next:
	sub	r0, r0, #ROW_BYTES
fill_row:
	subs	r2, r2, #1
	bmi	fill_done
	ldr	r6, [r4], #4
	ldr	r7, [r5], #4
	cmp	r6, #0
	rsbges	r8, r6, r7		@ width
	bgt	fill_some
	beq	fill_next
fill_stop:
	sub	r4, r4, #4
	sub	r5, r5, #4
fill_done:
	add	r2, r2, #1		@ rows not filled
	ldmfd	sp!, {r1, r3}
	stmia	r1, {r4, r5}
	sub	r0, r3, r2
	ldmfd	sp!, {r4-r12, pc}
	SPAN_WORD
	b	fill_next

@ Lay the word \reg over the one at r0 + \offset. Corrupts \reg, r11 and r12.
	.macro	OVERLAY reg, offset
	eors	r12, \reg, r9
	beq	1f
	orr	r12, r12, r12, lsr #2	@ make a mask of the solid pixels
	orr	r12, r12, r12, lsr #1
	and	r12, r12, r9
	rsb	r12, r12, r12, lsl #4
	cmn	r12, #1
	ldrne	r11, [r0, #\offset]
	andne	\reg, \reg, r12
	bicne	r11, r11, r12
	orrne	\reg, \reg, r11
	str	\reg, [r0, #\offset]
1:
	.endm

@ void overlay_block(u32 *to, const u32 *from, int words, int rows)
	.global	overlay_block
overlay_block:
	cmp	r3, #0
	movle	pc, lr
	stmfd	sp!, {r4-r12, lr}
	ldr	r9, =0x11111111		@ transparent pixels
	rsb	r8, r2, #ROW_BYTES / 4
	mov	r8, r8, lsl #2		@ from one row to the next
overlay_row:
	subs	r10, r2, #4
	bmi	overlay_few
overlay_four:
	ldmia	r1!, {r4-r7}
	cmp	r4, r9
	cmpeq	r5, r9
	cmpeq	r6, r9
	cmpeq	r7, r9
	beq	overlay_next
	OVERLAY	r4, 0
	OVERLAY	r5, 4
	OVERLAY	r6, 8
	OVERLAY	r7, 12
overlay_next:
	add	r0, r0, #16
	subs	r10, r10, #4
	bpl	overlay_four
overlay_few:
	adds	r10, r10, #4
	beq	overlay_end
overlay_word:
	ldr	r4, [r1], #4
	OVERLAY	r4, 0
	add	r0, r0, #4
	subs	r10, r10, #1
	bne	overlay_word
overlay_end:
	add	r0, r0, r8
	add	r1, r1, r8
	subs	r3, r3, #1
	bne	overlay_row
	ldmfd	sp!, {r4-r12, pc}
	.ltorg

@ int draw_steps(u32 *row, const int *p, int *x, int rows, u32 colour)
	.global	draw_steps
draw_steps:
	stmfd	sp!, {r2-r11, lr}
	ldr	r6, [r2]		@ place in the row below
	ldr	r5, [sp, #44]		@ colour
	mvn	lr, #0
	mov	r2, #0x80000000
	orr	r2, r2, #7		@ a pixel's bits, rotated right by 1
	b	step_row
step_pixel:
	mvn	r7, r4, lsl #2
	mov	r8, r2, ror r7		@ the bits of pixel r4
	ldr	r10, [r0, r9, lsl #2]
	mov	r6, r4
	bic	r10, r10, r8
	and	r8, r8, r5
	orr	r10, r10, r8
	str	r10, [r0, r9, lsl #2]
	sub	r0, r0, #ROW_BYTES
step_row:
	subs	r3, r3, #1
	bmi	step_done
	ldr	r4, [r1], #4
	sub	r7, r4, #1
	cmp	r7, #VIEW_WIDTH - 1
	bhs	step_done
	mov	r9, r4, lsr #3
	sub	r7, r6, r4
	add	r7, r7, #1
	cmp	r7, #2
	bls	step_pixel
	cmp	r6, r4
	mov	r7, r4			@ left end
	mov	r8, r4			@ right end
	addlt	r7, r6, #1
	subgt	r8, r6, #1
	mov	r6, r4
	mov	r9, r7, lsr #3
	cmp	r9, r8, lsr #3
	bne	step_long
	ldr	r10, [r0, r9, lsl #2]
	and	r7, r7, #7
	mov	r7, r7, lsl #2
	mvn	r8, r8
	and	r8, r8, #7
	mov	r8, r8, lsl #2
	eor	r11, r10, r5
	and	r11, r11, lr, lsl r7
	and	r11, r11, lr, lsr r8
	eor	r10, r10, r11
	str	r10, [r0, r9, lsl #2]
	sub	r0, r0, #ROW_BYTES
	b	step_row
step_long:
	stmfd	sp!, {r1-r3}
	mov	r1, r7
	add	r2, r8, #1
	mov	r3, r5
	bl	fill_span		@ keeps r0
	ldmfd	sp!, {r1-r3}
	mvn	lr, #0
	sub	r0, r0, #ROW_BYTES
	b	step_row
step_done:
	add	r3, r3, #1		@ rows not drawn
	ldmfd	sp!, {r2, r4}
	str	r6, [r2]
	sub	r0, r4, r3
	ldmfd	sp!, {r4-r11, pc}

@ Go on to the run that lr describes.
	.macro	NEXT_RUN
	and	r12, lr, #255
	add	r0, r0, r12
	cmp	r0, r2
	addlo	pc, r11, lr, lsr #8
	ldmfd	sp!, {r4-r11, pc}
	.endm

@ void overlay_runs(u32 *to, const u32 *runs, int rows)
	.global	overlay_runs
overlay_runs:
	stmfd	sp!, {r4-r11, lr}
	add	r2, r2, r2, lsl #2
	add	r2, r0, r2, lsl #5	@ place after the last row
	adr	r11, run_kinds
	ldr	lr, [r1], #4
	NEXT_RUN
	.p2align 6
run_kinds:				@ 64 bytes for each number of words
	ldmia	r1!, {r3, r4, lr}
	ldr	r5, [r0]
	and	r5, r5, r4
	orr	r5, r5, r3
	str	r5, [r0]
	NEXT_RUN
	.p2align 6
	ldmia	r1!, {r3, lr}
	str	r3, [r0]
	NEXT_RUN
	.irp	last, r4, r5, r6, r7, r8, r9, r10
	.p2align 6
	ldmia	r1!, {r3-\last, lr}
	stmia	r0, {r3-\last}
	NEXT_RUN
	.endr

@ Follow a line with four instructions for each step and eight steps in each
@ loop. r12 is the error.
	.macro	FOLLOW major, minor, before, after
	stmfd	sp!, {r4, r5, lr}
	ldr	r5, [sp, #12]		@ rows to go
	subs	lr, \major, #1
	ldmmifd	sp!, {r4, r5, pc}
	mov	r4, \major		@ steps left
	mvn	r12, \major, asr #1
	and	lr, lr, #7
	rsb	lr, lr, #7		@ steps to miss the first time
	add	pc, pc, lr, lsl #4
	nop
1:	.rept	8
	\before
	adds	r12, r12, \minor
	subpl	r12, r12, \major
	\after
	.endr
	subs	r4, r4, #8
	bgt	1b
	ldmfd	sp!, {r4, r5, pc}
	.endm

@ int *line_across(int *p, int x, int step, int across, int down)
	.global	line_across
line_across:
	FOLLOW	r3, r5, "add r1, r1, r2", "strpl r1, [r0], #4"

@ int *line_down(int *p, int x, int step, int across, int down)
	.global	line_down
line_down:
	FOLLOW	r5, r3, "str r1, [r0], #4", "addpl r1, r1, r2"

@ Divide r0 by r1. Returns the quotient in r0 and the remainder in r1. Corrupts
@ r2 and r3. Division by 0 gives 0.
	.global	__aeabi_uidiv
	.global	__aeabi_uidivmod
__aeabi_uidiv:
__aeabi_uidivmod:
	cmp	r1, #0
	moveq	r1, r0
	moveq	r0, #0
	moveq	pc, lr
	mov	r2, #31			@ 31 less the quotient's highest bit
	mov	r3, r0
	.irp	bits, 16, 8, 4, 2, 1
	cmp	r1, r3, lsr #\bits
	movls	r3, r3, lsr #\bits
	subls	r2, r2, #\bits
	.endr
	add	r2, r2, r2, lsl #1
	mov	r3, #0
	add	pc, pc, r2, lsl #2	@ three instructions for each bit
	nop
	.set	bit, 31
	.rept	32
	cmp	r0, r1, lsl #bit
	adc	r3, r3, r3
	subcs	r0, r0, r1, lsl #bit
	.set	bit, bit - 1
	.endr
	mov	r1, r0
	mov	r0, r3
	mov	pc, lr

@ Minimal start-up for a RISC OS absolute file (type &FF8) loaded at &8000.
@ 26-bit safe: no MRS, MSR, BX or halfword instructions.
	.arch	armv2
	.section .init, "ax"
	.global	_start
_start:
	swi	0x10			@ OS_GetEnv: r1 = end of application space
	mov	sp, r1
	ldr	r0, =__bss_start
	ldr	r1, =__bss_end
	mov	r2, #0
1:	cmp	r0, r1
	strlo	r2, [r0], #4
	blo	1b
	ldr	r0, =memory_end
	str	sp, [r0]
	bl	main
	mov	r2, r0			@ return code
	ldr	r1, =0x58454241		@ "ABEX"
	mov	r0, #0
	swi	0x11			@ OS_Exit
	.ltorg

	.comm	memory_end, 4

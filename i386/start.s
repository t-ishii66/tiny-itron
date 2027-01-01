# Copyright (c) 2000 by t-ishii66. All rights reserved. -----------------#
# start.s -- Real mode -> 32-bit protected mode, then call main()
#
# This is the first code of the kernel image.  kernel.ld places it at
# linear 0x3000, and both CPUs arrive here in 16-bit real mode with
# CS:IP = 0x0300:0000:
#
#   CPU 0 (BSP): from boot.s (ljmp $0x0300, $0)
#   CPU 1 (AP) : from the SIPI sent by smp.c (vector 3 -> 0x3000)
#
#   1. Enable the A20 line (so addresses above 1 MB do not wrap)
#   2. Load the GDT defined at the bottom of this file
#   3. Set CR0.PE and far jump into the 32-bit kernel code segment
#   4. Load the data segment registers
#   5. CPU 0 only: clear .bss
#   6. Pick this CPU's stack and call main()
#
# Addressing in the 16-bit part:
#   The linker assigns every label its final linear address (0x3000 and
#   up), but in real mode an address is segment * 16 + offset.  We set
#   DS = 0, so a data reference "label" means linear 0 * 16 + label =
#   label, which is correct.  CS stays 0x0300; that is harmless because
#   all 16-bit jumps/calls below are IP-relative, and the one far jump
#   names its target explicitly.

# GDT selectors (index * 8).  Keep in sync with the table at gdt: below.
.equ SEL_KCODE, 0x08		# kernel code, ring 0
.equ SEL_KDATA, 0x10		# kernel data/stack, ring 0

# Initial kernel stack tops, one per CPU (the stack grows down from here).
# They only need to be far from the kernel image and from each other;
# QEMU is started with 16 MB (-m 16 in run.sh), so both fit easily.
.equ CPU0_STACK, 0x7a0000
.equ CPU1_STACK, 0x770000

.section .start, "ax"
.code16
.globl start
start:
		cli			# no interrupts until the kernel has an IDT
		xorw	%ax, %ax
		movw	%ax, %ds	# DS = 0: data labels are linear addresses
		movw	%ax, %ss
		movw	$0x3000, %sp	# real-mode stack 0x0500-0x2FFF, just below us

# --- 1. Enable A20 ----------------------------------------------------------#
# For 8086 compatibility, address bit 20 starts forced to 0, so 0x100000
# aliases 0x000000.  Bit 1 of system control port 0x92 ("fast A20")
# releases it.  (Older PCs did this through the keyboard controller
# at ports 0x64/0x60; QEMU and every PC since the PS/2 support 0x92.)
		inb	$0x92, %al
		orb	$0x02, %al	# bit 1 = A20 enable
		outb	%al, $0x92

# --- 2. Load the GDT --------------------------------------------------------#
# lgdt reads a 6-byte pseudo-descriptor: 16-bit limit, 32-bit base.
		lgdt	gdt_desc

# --- 3. Enter protected mode ------------------------------------------------#
# Setting CR0.PE switches the CPU to protected mode, but CS still holds
# a real-mode value.  The far jump loads CS with SEL_KCODE (a 32-bit
# segment, base 0) and EIP with the linear address of start32.
# ljmpl = far jump with a 32-bit offset (0x66 operand-size prefix).
		movl	%cr0, %eax
		orl	$0x00000001, %eax	# CR0.PE = 1
		movl	%eax, %cr0
		ljmpl	$SEL_KCODE, $start32

.code32
start32:
# --- 4. Data segment registers ----------------------------------------------#
# All data segments use the flat ring-0 data descriptor (base 0, 4 GB),
# so from here on every address is simply the linear address.
		movw	$SEL_KDATA, %ax
		movw	%ax, %ds
		movw	%ax, %es
		movw	%ax, %fs
		movw	%ax, %gs
		movw	%ax, %ss

# --- 5. Which CPU is this? --------------------------------------------------#
# cpu_num (defined below, inside the loaded image, so it is 0 when the
# BSP first gets here) is set to 1 by the BSP just before it wakes the
# AP.  It cannot live in .bss: .bss is not part of the image and is
# only cleared a few lines below, after this test.
		cmpl	$0, cpu_num
		jne	ap_entry

# CPU 0: clear .bss (zero-initialised C globals).  The binary written to
# the floppy stops at the end of .data, so the bytes from __bss_start
# to __bss_end hold whatever was in RAM.  Both symbols come from kernel.ld.
		movl	$__bss_start, %edi	# EDI = destination
		movl	$__bss_end, %ecx
		subl	%edi, %ecx		# ECX = byte count
		xorl	%eax, %eax		# AL = 0 (the fill byte)
		cld
		rep	stosb			# store AL at EDI, ECX times

		movl	$CPU0_STACK, %esp
		call	main			# never returns
		jmp	halt

# --- 6. CPU 1 ---------------------------------------------------------------#
# .bss was cleared long ago by CPU 0 and must not be cleared again.
ap_entry:
		movl	$CPU1_STACK, %esp
		call	ap_main			# main.c, never returns

halt:
		hlt
		jmp	halt

# --- cpu_num ----------------------------------------------------------------#
# 0 = the CPU running this code is the BSP, 1 = it is the AP.
.globl cpu_num
.align 4
cpu_num:	.long	0

# --- GDT --------------------------------------------------------------------#
# Each descriptor is 8 bytes.  With a flat memory model every segment
# has base 0 and limit 0xFFFFF in 4 KB units (= 4 GB); only the access
# byte differs:
#
#   access 0x9A = present, DPL 0, code, readable
#   access 0x92 = present, DPL 0, data, writable
#   access 0xFA = present, DPL 3, code, readable
#   access 0xF2 = present, DPL 3, data, writable
#
#   flags  0xC  = G (limit in 4 KB units) | D/B (32-bit segment)
#
# Byte layout of one descriptor:
#   limit[15:0], base[15:0], base[23:16], access, flags<<4 | limit[19:16],
#   base[31:24]
.align 8
.globl gdt
gdt:
		# 0x00: null descriptor (the CPU requires entry 0 to be unused)
		.quad	0

		# 0x08: SEL_KCODE -- kernel code, ring 0
		.word	0xffff, 0x0000
		.byte	0x00, 0x9a, 0xcf, 0x00

		# 0x10: SEL_KDATA -- kernel data and stack, ring 0
		.word	0xffff, 0x0000
		.byte	0x00, 0x92, 0xcf, 0x00

		# 0x18: user code, ring 3 (selector 0x1B with RPL 3)
		.word	0xffff, 0x0000
		.byte	0x00, 0xfa, 0xcf, 0x00

		# 0x20: user data and stack, ring 3 (selector 0x23 with RPL 3)
		.word	0xffff, 0x0000
		.byte	0x00, 0xf2, 0xcf, 0x00

		# 0x28, 0x30: TSS of CPU 0 and CPU 1.  Left zero here and
		# filled in by tss_init() (interrupt.c): a descriptor splits
		# its base address into three pieces, and the assembler cannot
		# split the address of a C variable that the linker assigns.
		.quad	0
		.quad	0
gdt_end:

gdt_desc:
		.word	gdt_end - gdt - 1	# limit = size - 1
		.long	gdt			# base (linear)

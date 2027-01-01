# Copyright (c) 2000 by t-ishii66. All rights reserved. -----------------#
# intr.s -- Interrupt and exception entry points
#
# When an interrupt or exception arrives, the CPU looks up its vector in
# the IDT (built by idt_init() in interrupt.c) and jumps to the address
# stored there: one of the labels in this file.  Before jumping, the CPU
# itself pushes a small frame onto the stack:
#
#      (from ring 3 only)  SS, ESP     <- the interrupted task's stack
#                          EFLAGS
#                          CS          <- CS & 3 = privilege level we came from
#                          EIP         <- where to resume
#      (some exceptions)   error code
#
# "From ring 3 only": if the CPU was already in ring 0, it keeps using the
# same stack and pushes neither SS nor ESP.
#
# Entry points in this file:
#   intr_irq0        IRQ 0, PIT timer           -> c_intr_irq0()
#   intr_gp          #GP, general protection    -> c_intr_fault(13, ...)
#   intr_pf          #PF, page fault            -> c_intr_fault(14, ...)
#   intr_unexpected  every other vector         -> c_intr_unexpected()

.text

# --- SAVE_ALL / RESTORE_ALL -------------------------------------------------#
# SAVE_ALL pushes the general registers and DS/ES on top of the CPU's frame,
# so the interrupted code's complete register state is on the stack.
# Afterwards ESP points to this layout (struct pt_regs in interrupt.h):
#
#   ESP+0x00  ES        pushed by SAVE_ALL
#   ESP+0x04  DS          |
#   ESP+0x08  EDI         |
#   ESP+0x0C  ESI         |
#   ESP+0x10  EBP         |
#   ESP+0x14  EBX         |
#   ESP+0x18  EDX         |
#   ESP+0x1C  ECX         |
#   ESP+0x20  EAX         v
#   ESP+0x24  EIP       pushed by the CPU
#   ESP+0x28  CS          |
#   ESP+0x2C  EFLAGS      |
#   ESP+0x30  ESP       (from ring 3 only)
#   ESP+0x34  SS        (from ring 3 only)
#
# DS and ES are then loaded with the kernel data selector, because the
# interrupted code may have been running with the user selector.
.macro SAVE_ALL
	pushl	%eax
	pushl	%ecx
	pushl	%edx
	pushl	%ebx
	pushl	%ebp
	pushl	%esi
	pushl	%edi
	pushl	%ds
	pushl	%es
	movw	$0x10, %ax		# SEL_KDATA
	movw	%ax, %ds
	movw	%ax, %es
.endm

# RESTORE_ALL pops what SAVE_ALL pushed, in reverse order.  ESP is left
# pointing at the CPU's frame (EIP, CS, EFLAGS, ...), ready for iret.
.macro RESTORE_ALL
	popl	%es
	popl	%ds
	popl	%edi
	popl	%esi
	popl	%ebp
	popl	%ebx
	popl	%edx
	popl	%ecx
	popl	%eax
.endm

# --- IRQ 0: PIT timer -------------------------------------------------------#
.globl intr_irq0
intr_irq0:
	SAVE_ALL
	call	c_intr_irq0		# count the tick, send EOI to the PIC
	RESTORE_ALL
	iret				# pop EIP, CS, EFLAGS: resume the interrupted code

# --- #GP and #PF --------------------------------------------------------------#
# Both exceptions push an error code, so the stack at entry is
#   ESP+0 error code, ESP+4 EIP, ESP+8 CS, ESP+12 EFLAGS, ...
# c_intr_fault(vector, frame) prints these and stops the CPU; it never
# returns, so there is no SAVE_ALL/RESTORE_ALL here.
# "pushl %esp" pushes the value ESP had before the push, i.e. the address
# of the error code, which becomes the frame argument.
.globl intr_gp
intr_gp:
	pushl	%esp			# arg 2: frame (points at the error code)
	pushl	$13			# arg 1: vector
	call	c_intr_fault		# never returns

.globl intr_pf
intr_pf:
	pushl	%esp			# arg 2: frame (points at the error code)
	pushl	$14			# arg 1: vector
	call	c_intr_fault		# never returns

# --- Every other vector -------------------------------------------------------#
# The kernel never expects these.  One shared entry cannot tell which
# vector fired (the CPU does not push it), so it only reports and stops.
.globl intr_unexpected
intr_unexpected:
	call	c_intr_unexpected	# never returns
